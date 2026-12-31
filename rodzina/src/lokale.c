/* Wnętrza domów nowego miasta. Kiedy gracz podchodzi do budynku, moduł spisuje jego okna i drzwi, urządza za nimi pokoje, stawia kolizje, a na końcu
 * zamienia obrazki okien w elewacji na prawdziwe otwory. Nie ma zmiany mapy ani ekranu ładowania: drzwi się otwiera i po prostu wchodzi.
 * Prace idą po kawałku na klatkę, a dom, od którego gracz odszedł, zamyka się i oddaje pamięć. */
#include "lokale_int.h"
#include "kx_prof.h"
#include <stddef.h>

struct LokStan Lk = {.in = -1};
static MB Mb, Gl; static u8 *nieMa; static int rzut; /* rzut: podgląd planu z góry bez dachów */
static int widac(V3 oko); static int naraz; /* naraz: trwa lok_sync, kamera może być jeszcze w starym miejscu */
static V3 skad(void) { return naraz || g_headless ? v3(W.px, W.gy + 0.78f, W.pz) : r_eye(); }
static const M4 *ident(void) { static M4 m; static int ok; if (!ok) { m = m4_translate(0, 0, 0); ok = 1; } return &m; }

/* ---------------------------------------------------------------- pomoc */
static float dom_dist(const CBld *b, float x, float z) { float c = cosf(b->yaw), s = sinf(b->yaw), dx = x - b->cx, dz = z - b->cz, a = fabsf(dx * c - dz * s) - b->fw * 0.5f, e = fabsf(dx * s + dz * c) - b->fd * 0.5f; a = fmaxf(a, 0); e = fmaxf(e, 0); return sqrtf(a * a + e * e); }
static Pietro *pie(const Dom *D, int f) { for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D == D && Lk.pie[i]->f == f) return Lk.pie[i]; return NULL; }
static void do_swiata(const Dom *D, MB *m, int n0) { const CBld *b = lok_b(D); float c = cosf(b->yaw), s = sinf(b->yaw); for (int i = n0; i < m->n; i++) { Vert *v = &m->v[i]; float x = v->p[0], z = v->p[2], nx = v->n[0], nz = v->n[2]; v->p[0] = b->cx + x * c + z * s; v->p[1] += b->y; v->p[2] = b->cz - x * s + z * c; v->n[0] = nx * c + nz * s; v->n[2] = -nx * s + nz * c; } }
static int widno(const Pietro *F, int r) { for (int i = 0; i < F->P.no; i++) { const KxhoHole *o = &F->P.o[i]; if ((o->r0 == r && o->r1 < 0 && o->kind != KXHO_BLIND && o->kind != KXHO_DOOR) || 0) return 2; } for (int i = 0; i < F->P.no; i++) { const KxhoHole *o = &F->P.o[i]; if ((o->r0 == r || o->r1 == r) && o->r1 >= 0 && o->kind == KXHO_ARCH) return 1; } return 0; }

/* ---------------------------------------------------------------- stawianie piętra */
/* jak mocno świeci teraz lampa w pokoju r (0..1): w domach gasną, gdy lokatorzy idą spać, w sklepach po zamknięciu; bez okien palą się i w dzień */
static float pali(const Pietro *F, int r) {
  static const float DOM[3] = {0.75f, 0.60f, 0}, PUB[3] = {0.85f, 0.7f, 0.5f}; int noc = g_nightK > 0.12f, t = F->P.r[r].type, h = clock_hour(), prog = F->D->prog; if (!noc) { int w = widno(F, r); return prog >= PR_SKLEPY ? PUB[w] : DOM[w]; }
  if (t == PK_KLATKA || t == PK_KORYTARZ || t == PK_LOBBY || t == PK_KOMISARIAT || t == PK_CHORYCH || t == PK_POCZEKALNIA || t == PK_CELA) return 0.8f;
  unsigned q = lok_h(F->D->h, (unsigned)F->flat[r] * 31u + (unsigned)F->f); if (F->zapal[r]) return F->zapal[r] == 1;
  if (prog <= PR_KAMIENICA || prog == PR_HOTEL) { int spi = 21 + (int)(q % 4), wst = 5 + (int)(q >> 4 & 1); if (mz_pokoj(F, r)) spi = 24; /* mieszkanie z fabuły: ktoś zawsze czeka do późna */ int czuwa = h >= 12 ? h < spi : h < spi - 24 || h >= wst; return !czuwa ? 0 : lok_h(q, (unsigned)r) % 5 == 0 && t != PK_SALON && t != PK_KUCHNIA ? 0 : 1; }
  int do_ = t == PK_BAR || t == PK_BILARD ? 26 : t == PK_RESTAURACJA ? 23 : t == PK_WIDOWNIA ? 24 : prog >= PR_BIURO ? 19 : 20, hh = h < 6 ? h + 24 : h; return hh < do_ ? 1 : t == PK_MAGAZYN || t == PK_FABRYKA || t == PK_WARSZTAT ? 0.5f /* nocna zmiana i stróż */ : 0.12f;
}
static unsigned podpis(const Pietro *F) { unsigned s = 7; for (int r = 0; r < F->P.nr; r++) s = s * 31u + (unsigned)(pali(F, r) * 20 + 0.5f); return s | 1; }
static void oprawy(Pietro *F) { /* lampy, które widać: rodzaj zależy od pokoju */
  static KxbtBuild B; kxbt_begin(&B); if (F->klosz.full) kxbt_free(&F->klosz); memset(&F->klosz, 0, sizeof F->klosz); F->nzyr = 0; Mb.n = 0; int kl = F->kl; const CBld *b = lok_b(F->D); M4 dom = m4_mul(m4_translate(b->cx, b->y, b->cz), m4_roty(b->yaw));
  for (int i = 0; i < F->P.nl; i++) {
    const KxhoLamp *l = &F->P.l[i]; if (l->room == F->winR || l->y - F->P.y < 1.0f /* lampa stojąca albo kinkiet: ma swój model */) continue; int r = l->room, t = F->P.r[r].type; float h = F->P.r[r].h, yc = F->P.y + h, on = pali(F, r); unsigned q = lok_h(F->D->h, (unsigned)F->flat[r] * 7u + (unsigned)t); int k; float d = h > 1.9f ? h * 0.34f : 0.27f; uint32_t me = kl >= 2 ? 0xFFC8A048 : 0xFF3A3632, sh = 0xFFFFF0D8; int lm = kl >= 2 ? L_BRASS : L_METAL;
    if (t == PK_MAGAZYN || t == PK_FABRYKA || t == PK_WARSZTAT || t == PK_BILARD || t == PK_CELA || t == PK_STODOLA) { k = KXHO_L_CONE; sh = t == PK_BILARD ? 0xFF2A6A4A : 0xFF3E5A4A; me = 0xFF2A2A2A; lm = L_METAL; if (t == PK_CELA) k = KXHO_L_BULB; }
    else if (t == PK_ZAPLECZE || t == PK_SPIZARNIA || (kl == 0 && t != PK_KORYTARZ)) { k = KXHO_L_BULB; d = 0.20f; }
    else if (t == PK_LAZIENKA || t == PK_WC || t == PK_KORYTARZ || t == PK_KLATKA || t == PK_CHORYCH || t == PK_ZABIEGOWY) k = KXHO_L_DOME;
    else if (kl >= 3 && (t == PK_SALON || t == PK_JADALNIA || t == PK_RESTAURACJA || t == PK_NAWA)) k = KXHO_L_ARMS;
    else if (t == PK_NAWA || t == PK_BANK) k = KXHO_L_ARMS; else if (t == PK_LOBBY || t == PK_RESTAURACJA || t == PK_BAR || t == PK_SALON || t == PK_JADALNIA || t == PK_SYPIALNIA || t == PK_HOTELOWY) k = q & 1 ? KXHO_L_BOWL : KXHO_L_GLOBE; else k = KXHO_L_GLOBE;
    /* bogate domy, restauracje, banki i kościoły: prawdziwe żyrandole ze skanów */
    const int zy = mz_oprawa(F, r); if (zy >= 0) k = KXHO_L_ARMS; else if (zy == -2) k = KXHO_L_BULB, d = 0.20f;
    if ((k == KXHO_L_ARMS || (k == KXHO_L_BOWL && kl >= 2 && (t == PK_LOBBY || t == PK_RESTAURACJA))) && h > 1.25f) {
      int md = zy >= 0 ? zy : t == PK_NAWA ? MD_ZYR_L : t == PK_LOBBY || t == PK_BANK || (kl >= 3 && q >> 3 & 1) ? MD_ZYR_S : q >> 4 & 1 ? MD_ZYR_K : MD_ZYR_L, n0 = B.nv; float sk = fminf(h > 1.9f ? h * 0.62f : 1.0f, (h - 0.92f) / 0.46f); if (sk < 0.72f) sk = 0.72f;
      if (h * 1.0f > 1.9f) { mb_paint(0xFF3A2E22, L_METAL); mb_cyl(&Mb, v3(l->x, yc - h * 0.16f, l->z), 0.006f, 0.006f, h * 0.16f, 6, 0); }
      M4 m = m4_mul(dom, m4_mul(m4_translate(l->x, yc - (h > 1.9f ? h * 0.16f : 0), l->z), m4_scale(sk, sk, sk))); kxbt_add(&B, kxbt_model(&MODEL_MB[md], 0.014f), &m, 0); for (int v = n0; v < B.nv; v++) { Vert *w = &B.v[v]; if (!w->c[3]) continue; int szk = w->c[3] < 200; w->uv[2] = (float)L_PAINT; w->bone = 0; w->c[0] = 255; w->c[1] = szk ? 214 : 240; w->c[2] = szk ? 150 : 214; w->c[3] = (u8)(w->c[3] * on); /* klosz i żarówka: mleczne szkło zamiast szarej faktury skanu */ } F->nzyr++;
      continue;
    }
    kxho_fixture(&Mb, k, l->x, yc, l->z, k == KXHO_L_BOWL ? fmaxf(d - 0.03f, 0.2f) : d, on, me, sh, lm, L_PAINT);
  }
  if (Mb.n) kxbt_mb_lod(&B, &Mb, &dom, 0.035f); if (B.nv) F->klosz = kxbt_upload(&B);
}
/* Cięższe liczenie piętra robi wątek w tle, po jednym piętrze naraz: sklejanie siatki ścian i rozchodzenie się światła. Gra tylko wysyła wynik na kartę. */
static struct { KxTask t; Pietro *F; int tag, co; /* 1 ściany, 2 światło */ MB mb; GmPrep prep; int mk[KXHO_NROOM + 2], mk2[KXHO_NROOM + 2]; KxhoPlan Q; u8 g[R_ROOMN * R_ROOMN * 4]; } Tlo;
static void tlo_licz(void *p) { (void)p; if (Tlo.co & 1) { mb_split_small(&Tlo.mb, 0, 0.05f, Tlo.mk, Tlo.mk2, Tlo.Q.nr + 2); Tlo.prep.keep = 1; gm_prep(&Tlo.prep, &Tlo.mb, 0, 1 << 30); } if (Tlo.co & 2) kxho_light(&Tlo.Q, Tlo.Q.x0 - 0.1f, Tlo.Q.z0 - 0.1f, Tlo.Q.x1 + 0.1f, Tlo.Q.z1 + 0.1f, 1, 1, Tlo.g); }
static int tlo_odbierz(int czekaj) { /* 1 = wolne */
  if (!Tlo.F) return 1; if (czekaj) kx_task_wait(&Tlo.t); if (!kx_task_done(&Tlo.t)) return 0; Pietro *F = Tlo.F; Tlo.F = NULL; if (!F->D || F->tag != Tlo.tag) return 1;
  if (Tlo.co & 1) { F->shell = gm_prep_upload(&Tlo.prep); F->hasShell = 1; memcpy(F->mk, Tlo.mk, sizeof F->mk); memcpy(F->mk2, Tlo.mk2, sizeof F->mk2); } if (Tlo.co & 2) r_room_light(F->slot, Tlo.g); return 1;
}
static void swiatlo(Pietro *F, int co) { /* siatka światła: dzień z okien i lampy, które teraz się palą; Tlo musi być wolne */
  F->swiatlo = podpis(F); KxhoPlan *Q = &Tlo.Q; *Q = F->P; oprawy(F);
  for (int i = 0; i < Q->nl; i++) { float k = pali(F, Q->l[i].room); if (g_nightK > 0.12f && k < 0.1f) k = 0.05f; Q->l[i].r *= k; Q->l[i].g *= k; Q->l[i].b *= k; }
  Tlo.F = F; Tlo.tag = F->tag; Tlo.co = co; kx_task_start(&Tlo.t, tlo_licz, NULL);
}
static void kolizje(Pietro *F) {
  Dom *D = F->D; const CBld *b = lok_b(D); KxhoPlan *P = &F->P; float y = P->y; kxho_solid(P, Lk.lv, F->tag, b->cx, b->y, b->cz, b->yaw, 0, 0, F->did); P->y += b->y;
  for (int i = 0; i < F->nsch; i++) { LokSch *s = &F->sch[i]; kxho_stair_solid(P, Lk.lv, F->tag, b->cx, b->cz, b->yaw, s->x0, s->z0, s->x1, s->z1, s->dir, P->y, s->rise, s->rail & 3, s->base); }
  P->y = y; float wx, wz;
#define SCIANA(X0, Z0, X1, Z1, Y0, Y1) do { lok_wsp(D, ((X0) + (X1)) * 0.5f, ((Z0) + (Z1)) * 0.5f, &wx, &wz); kxlv_wall(Lk.lv, 0, F->tag, wx, wz, fabsf((X1) - (X0)) * 0.5f, fabsf((Z1) - (Z0)) * 0.5f, b->yaw, b->y + (Y0), b->y + (Y1)); } while (0)
#define PODLOGA(X0, Z0, X1, Z1, Y) do { lok_wsp(D, ((X0) + (X1)) * 0.5f, ((Z0) + (Z1)) * 0.5f, &wx, &wz); kxlv_floor(Lk.lv, 0, F->tag, wx, wz, fabsf((X1) - (X0)) * 0.5f, fabsf((Z1) - (Z0)) * 0.5f, b->yaw, b->y + (Y), b->y + (Y)); } while (0)
  for (int i = 0; i < F->npor; i++) SCIANA(F->por[i].x0 - 0.02f, F->por[i].z0 - 0.02f, F->por[i].x1 + 0.02f, F->por[i].z1 + 0.02f, P->y - 0.1f, P->y + 0.5f);
  if (!F->f) {
    for (int i = 0; i < D->nblok; i++) SCIANA(D->blok[i].x0, D->blok[i].z0, D->blok[i].x1, D->blok[i].z1, -1.0f, D->hh);
    for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (F->opk[k] < 0 || o->kind != KXHO_DOOR || o->side != KXHO_FRONT) continue; float p = P->z1 + 0.16f; PODLOGA(o->a - 0.12f, p - 0.05f, o->b + 0.12f, p + 0.24f, fminf(P->y, 0.105f)); if (P->y > 0.09f) PODLOGA(o->a - 0.18f, p + 0.24f, o->b + 0.18f, p + 0.44f, 0.05f); }
    float X = b->fw * 0.5f, Z = b->fd * 0.5f, dx = D->dx; uint32_t h = H32(b->seed, 7, 61);
    if (b->style == BS_BUNGALOW) { PODLOGA(-X, P->z1, X, Z, 0.10f); SCIANA(-X, P->z1, -X + 0.08f, Z, -0.2f, 1.4f); SCIANA(X - 0.08f, P->z1, X, Z, -0.2f, 1.4f); SCIANA(-X, Z - 0.14f, dx - 0.5f, Z, -0.2f, 0.55f); SCIANA(dx + 0.5f, Z - 0.14f, X, Z, -0.2f, 0.55f); }
    if (b->style == BS_FARMHOUSE || (b->style == BS_COTTAGE && (h >> 6) % 3)) { int cal = b->style == BS_FARMHOUSE; float a = cal ? -X : fmaxf(dx - 1.3f, -X), e = cal ? X : fminf(dx + 1.3f, X), m = (a + e) * 0.5f; PODLOGA(a, Z, e, Z + 1.15f, 0.10f); SCIANA(a, Z + 1.05f, m - 0.4f, Z + 1.15f, -0.2f, 0.55f); SCIANA(m + 0.4f, Z + 1.05f, e, Z + 1.15f, -0.2f, 0.55f); PODLOGA(m - 0.4f, Z + 1.15f, m + 0.4f, Z + 1.37f, 0.05f); }
  }
#undef SCIANA
#undef PODLOGA
  for (int k = 0; k < P->no; k++) if (F->did[k] >= 0) kxlv_enable(Lk.lv, F->did[k], fabsf(F->ang[k]) < 0.6f); rk_kolizje(F); mz_kolizje(F);
}
static void siatka(Pietro *F) {
  Dom *D = F->D; Mb.n = Gl.n = 0; float u = mb_uvXZ; mb_uvXZ = 1; kxho_mesh_rooms(&F->P, F->st, &Mb, &Gl, Tlo.mk);
  if (F->winR >= 0) { int a = Tlo.mk[F->winR], b = Tlo.mk[F->winR + 1], d = b - a; memmove(&Mb.v[a], &Mb.v[b], sizeof(Vert) * (size_t)(Mb.n - b)); Mb.n -= d; for (int r = F->winR + 1; r <= F->P.nr; r++) Tlo.mk[r] -= d; } /* szyb rysuje winda.c */
  static const uint32_t TR[4] = {0xFF8A5E3A, 0xFF7A4E30, 0xFFA87848, 0xFF6A4630}; unsigned h = D->h >> 7;
  for (int i = 0; i < F->nsch; i++) { LokSch *s = &F->sch[i]; int kam = D->prog >= PR_BIURO; kxho_stairs(&Mb, s->x0, s->z0, s->x1, s->z1, s->dir, F->P.y, s->rise, 14, s->rail, kam ? 0xFFD8D0C0 : TR[h & 3], kam ? 0xFFC8C0B0 : F->kl >= 3 ? 0xFFE8E0D0 : TR[(h + 1) & 3], kam ? L_MARBLE : L_WOOD, 0xFF8A3434, F->kl >= 3 && !kam ? L_CARPET : -1); }
  const CBld *b = lok_b(D);
  if (!F->f) for (int k = 0; k < F->P.no; k++) { /* kamienny próg od lica ściany po skrzydło i słupki między skrzydłami stojącymi obok siebie */
    const KxhoHole *o = &F->P.o[k]; if (o->r0 < 0 || o->r1 >= 0 || F->opk[k] < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_GATE)) continue;
    const float sg = o->side & 1 ? 1 : -1, E = o->dep < 0 ? -o->dep : 0, zew = sg * ((o->side < 2 ? b->fd : b->fw) * 0.5f + 0.034f), we = o->p - sg * (E + 0.03f), y = o->y0 + 0.010f; float c = fminf(zew, we), d = fmaxf(zew, we), l = o->a - 0.05f, r = o->b + 0.05f;
    mb_paint(o->kind == KXHO_GATE ? 0xFFA8A49C : 0xFFC4BCAC, o->kind == KXHO_GATE ? L_CONCRETE : L_STONE); P_.uvs = 0.7f; if (o->side < 2) mb_box(&Mb, v3(l, y - 0.25f, c), v3(r, y, d)); else mb_box(&Mb, v3(c, y - 0.25f, l), v3(d, y, r));
    for (int j = 0; j < F->P.no; j++) { const KxhoHole *q = &F->P.o[j]; if (q->r0 < 0 || q->r1 >= 0 || F->opk[j] < 0 || q->side != o->side || q->kind != o->kind || q->a < o->b - 0.005f || q->a > o->b + 0.12f) continue; const float t = D->op[F->opk[k]].p; mb_paint(0xFF4A3424, L_WOOD); P_.uvs = 1;
      if (o->side < 2) mb_box(&Mb, v3(o->b - 0.012f, o->y0, t - 0.035f), v3(q->a + 0.012f, o->y1, t + 0.03f)); else mb_box(&Mb, v3(t - 0.035f, o->y0, o->b - 0.012f), v3(t + 0.03f, o->y1, q->a + 0.012f)); }
  }
  lok_ekstra(F, &Mb); mb_uvXZ = u; do_swiata(D, &Mb, 0); do_swiata(D, &Gl, 0);
  memset(&F->szyb, 0, sizeof F->szyb);
  { static MB q; q.n = 0; float y0 = F->P.y + F->P.h, y1 = y0 + FLO; const KxhoStyle *s = F->P.nr ? &F->st[F->P.r[0].style] : NULL; for (int r = 0; r < F->P.nr; r++) if (F->P.r[r].type == PK_KLATKA || F->P.r[r].type == PK_HOL) s = &F->st[F->P.r[r].style];
    for (int i = 0; i < F->P.nv; i++) if (F->P.v[i].ceil && s && !(F->win >= 0 && F->P.v[i].x0 > F->P.r[F->winR].x0 - 0.01f && F->P.v[i].x1 < F->P.r[F->winR].x1 + 0.01f && F->P.v[i].z1 < F->P.r[F->winR].z1 + 0.01f && F->P.v[i].z0 > F->P.r[F->winR].z0 - 0.01f)) { float a = F->P.v[i].x0 - 0.02f, b = F->P.v[i].x1 + 0.02f, c = F->P.v[i].z0 - 0.02f, d = F->P.v[i].z1 + 0.02f; mb_paint(s->wallC, s->wall); mb_quad_world(&q, v3(a, y0, c), v3(b, y0, c), v3(b, y1, c), v3(a, y1, c)); mb_quad_world(&q, v3(b, y0, d), v3(a, y0, d), v3(a, y1, d), v3(b, y1, d)); mb_quad_world(&q, v3(a, y0, d), v3(a, y0, c), v3(a, y1, c), v3(a, y1, d)); mb_quad_world(&q, v3(b, y0, c), v3(b, y0, d), v3(b, y1, d), v3(b, y1, c)); mb_paint(s->ceilC, s->ceil); mb_quad_world(&q, v3(a, y1, c), v3(b, y1, c), v3(b, y1, d), v3(a, y1, d)); }
    if (q.n) { do_swiata(D, &q, 0); F->szyb = gm_upload(&q); } }
  if (Gl.n) F->glass = gm_upload(&Gl); else memset(&F->glass, 0, sizeof F->glass); Tlo.mk[F->P.nr + 1] = Mb.n; MB t = Tlo.mb; Tlo.mb = Mb; Mb = t; swiatlo(F, 3);
}
static Pietro *nowe(Dom *D, int f) {
  for (int i = 0; i < NPIE; i++) if (!Lk.pie[i] || !Lk.pie[i]->D) { if (!Lk.pie[i]) Lk.pie[i] = (Pietro *)calloc(1, sizeof(Pietro)); Pietro *F = Lk.pie[i]; if (!F) return NULL; F->D = D; F->f = f; F->slot = i; F->krok = 0; F->gotowe = 0; F->mebRoom = -1; F->byl = 0; F->tag = ++Lk.tagn; return F; }
  return NULL;
}
static void koniec(Pietro *F) { kxlv_drop(Lk.lv, F->tag); r_room_off(F->slot); if (F->hasShell) gm_free(&F->shell); if (F->glass.n) gm_free(&F->glass); if (F->szyb.n) gm_free(&F->szyb); memset(&F->glass, 0, sizeof F->glass); memset(&F->szyb, 0, sizeof F->szyb); kxbt_free(&F->klosz); F->hasShell = 0; lok_meble_free(F); F->D = NULL; F->gotowe = 0; F->P.nr = F->P.no = 0; }
static float dol(const Pietro *F) { float d = 0; for (int k = 0; k < F->P.nv; k++) if (F->P.v[k].floor) d = fmaxf(d, rk_dol(F, (F->P.v[k].x0 + F->P.v[k].x1) * 0.5f, (F->P.v[k].z0 + F->P.v[k].z1) * 0.5f)); return d; } /* najgłębsze wgłębienie w podłodze */
static int krok(Pietro *F) { /* jeden kawałek pracy; 1 = piętro gotowe, 2 = trzeba zaczekać na wątek w tle */
  Dom *D = F->D; const CBld *b = lok_b(D);
  if (F->krok == 0) { if (!lok_plan(D, F, F->f)) { F->krok = -1; return 1; } F->krok = 1; return 0; }
  int r = F->krok - 1; if (r < F->P.nr) { lok_meble(F, r); F->krok++; return 0; }
  r -= F->P.nr;
  if (r == 0) { kolizje(F); F->krok++; return 0; }
  if (g_render && r == 1) { if (!tlo_odbierz(0)) return 2; siatka(F); F->krok++; return 0; }
  if (g_render && r == 2) { if (!F->hasShell && Tlo.F == F && !tlo_odbierz(0)) return 2; F->krok++; return 0; }
  float cx, cz, hx = (F->P.x1 - F->P.x0) * 0.5f + 0.1f, hz = (F->P.z1 - F->P.z0) * 0.5f + 0.1f; lok_wsp(D, (F->P.x0 + F->P.x1) * 0.5f, (F->P.z0 + F->P.z1) * 0.5f, &cx, &cz);
  r_room(F->slot, cx, cz, b->yaw, hx, hz, b->y + F->P.y - 0.12f - dol(F), b->y + F->P.y + F->P.h + 0.06f); { float w[R_ROOMOUT][5]; int n = kxho_porches(&F->P, hx, hz, b->y, w, R_ROOMOUT); r_room_out(F->slot, (const float (*)[5])w, n); }
  F->gotowe = 1; lok_zamki(F); D->mask |= 1u << F->f; if (!F->f) kxc_hollow(city_coll(), b->cx, b->cz, 1); r_shadow_dirty(0); return 1;
}

/* ---------------------------------------------------------------- elewacja pyta, które otwory są prawdziwe */
static const u8 *otwarte(int i, const BldOpen **v, int *n) {
  for (int k = 0; k < NDOM; k++) { Dom *D = &Lk.dom[k]; if (!D->on || D->b != i) continue; D->sent = D->mask; if (!D->mask) return NULL;
    memset(D->use, 0, (size_t)D->nop); for (int f = 0; f < D->nfl; f++) if (D->mask >> f & 1) { const Pietro *F = pie(D, f); if (!F) continue; for (int q = 0; q < F->P.no; q++) { const KxhoHole *o = &F->P.o[q]; int e = q < KXHO_NHOLE ? F->opk[q] : -1; if (e < 0 || o->kind == KXHO_BLIND || o->kind == KXHO_FROST) continue; D->use[e] = 1; } }
    *v = D->op; *n = D->nop; return D->use; }
  return NULL;
}
/* grunt pod otwartym domem się wycina: obrys w środku murów */
int lok_hole(int k, float o[6]) { for (int i = 0, n = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || !F->D || F->f || !F->gotowe || !(F->D->mask & 1)) continue; if (n++ < k) continue; float x, z; lok_wsp(F->D, (F->P.x0 + F->P.x1) * 0.5f, (F->P.z0 + F->P.z1) * 0.5f, &x, &z); const CBld *b = lok_b(F->D); o[0] = x; o[1] = z; o[2] = cosf(b->yaw); o[3] = sinf(b->yaw); o[4] = (F->P.x1 - F->P.x0) * 0.5f + 0.06f; o[5] = (F->P.z1 - F->P.z0) * 0.5f + 0.06f; return 1; } return 0; }

/* ---------------------------------------------------------------- wybór domów */
static void otworz(int b) {
  for (int k = 0; k < NDOM; k++) if (!Lk.dom[k].on) { Dom *D = &Lk.dom[k]; memset(D, 0, offsetof(Dom, op)); D->mask = D->want = D->sent = D->face = 0; D->b = b; D->nop = bld_open_scan(b, D->op, BLD_NOPEN); lok_program(D); if (D->prog == PR_NIC) { nieMa[b] = 1; return; } D->on = 1; D->want = 1; return; }
}
static void wybor(float x, float z) { /* najbliższe domy; te, które już stoją, mają pierwszeństwo */
  enum { ILE_D = NDOM - 2 }; struct { int b; float d; } c[NDOM]; int n = 0; int cx = (int)(x / 16), cz = (int)(z / 16), lo = g_cfg.detail < 0.7f; float R = W.ride || car_player() >= 0 ? (lo ? 14 : 22) : lo ? 18 : 28; const float R0 = 13;
  for (int j = cz - 4; j <= cz + 4; j++) for (int i = cx - 4; i <= cx + 4; i++) { if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue;
    for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0; b = Mi->bnext[b]) { if (nieMa[b]) continue; const CBld *q0 = &G->b[b]; float d = dom_dist(q0, x, z); int on = 0; for (int k = 0; k < NDOM; k++) on |= Lk.dom[k].on && Lk.dom[k].b == b; if (d > (on ? R + 7 : R)) continue;
      if (d > R0 + on * 3) { float co = cosf(q0->yaw), si = sinf(q0->yaw), dx = x - q0->cx, dz = z - q0->cz, lx = dx * co - dz * si, lz = dx * si + dz * co; if (!(lz > q0->fd * 0.5f || (q0->ul & 2 && lx < -q0->fw * 0.5f) || (q0->ul & 8 && lx > q0->fw * 0.5f) || (q0->ul & 4 && lz < -q0->fd * 0.5f))) continue; } /* z daleka tylko te, które stoją do gracza witryną */
      if (on) d -= 3; if (Lk.in >= 0 && Lk.dom[Lk.in].b == b) d = -99;
      int q = n < ILE_D ? n++ : (d < c[ILE_D - 1].d ? ILE_D - 1 : -1); if (q < 0) continue; for (; q > 0 && c[q - 1].d > d; q--) c[q] = c[q - 1]; c[q].b = b; c[q].d = d; } }
  for (int k = 0; k < NDOM; k++) if (Lk.dom[k].on) { int ok = 0; for (int i = 0; i < n; i++) if (c[i].b == Lk.dom[k].b) { ok = 1; Lk.dom[k].dist = c[i].d; } if (!ok) Lk.dom[k].want = 0; else if (Lk.in != k) Lk.dom[k].want = 1; }
  for (int i = 0; i < n; i++) { int on = 0; for (int k = 0; k < NDOM; k++) on |= Lk.dom[k].on && Lk.dom[k].b == c[i].b; if (!on) { otworz(c[i].b); return; } } /* jeden nowy na raz */
}
static void gdzie(void) { /* w którym domu i na którym piętrze stoi gracz */
  Lk.in = -1; Lk.inf = 0; int k = lok_room(W.px, W.gy + 0.5f, W.pz, NULL); if (k < 0) return; const Pietro *F = Lk.pie[k]; Lk.in = (int)(F->D - Lk.dom); Lk.inf = F->f; Dom *D = &Lk.dom[Lk.in]; unsigned w = 0; for (int f = Lk.inf - 1; f <= Lk.inf + 1; f++) if (f >= 0 && f < D->nfl) w |= 1u << f; unsigned q = winda_chce(D); D->want = q ? q : w;
}
int lok_room(float x, float y, float z, int *room) {
  { int i = winda_pokoj(x, y - 0.3f, z, room); if (i >= 0) return i; } /* w kabinie windy, także między piętrami */
  for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; const CBld *b = lok_b(F->D); if (y < b->y + F->P.y - 1.2f || y > b->y + F->P.y + FLO * (F->f + 1 < F->D->nfl ? 1 : 4)) continue; float lx, lz; lok_lok(F->D, x, z, &lx, &lz); if (y < b->y + F->P.y - 0.2f - rk_dol(F, lx, lz)) continue; if (lx < F->P.x0 - 0.05f || lx > F->P.x1 + 0.05f || lz < F->P.z0 - 0.05f || lz > F->P.z1 + 0.05f) continue; if (room) *room = kxho_at(&F->P, CLAMP(lx, F->P.x0, F->P.x1), CLAMP(lz, F->P.z0, F->P.z1)); return i; }
  return -1;
}
static void drzwi_ruch(void) {
  for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; for (int k = 0; k < F->P.no; k++) { if (F->ang[k] == F->tgt[k] || k == F->win) continue; float d = F->tgt[k] - F->ang[k], v = mz_regal(F, k) ? 0.022f /* regał pełen książek */ : 0.075f; F->ang[k] = fabsf(d) <= v ? F->tgt[k] : F->ang[k] + (d > 0 ? v : -v); if (F->did[k] >= 0) kxlv_enable(Lk.lv, F->did[k], fabsf(F->ang[k]) < 0.6f); if (F->ang[k] == F->tgt[k] && F->tgt[k] == 0) sfx_play(SFX_DOORSHUT); } }
}
/* meble robią się po pokoju na klatkę, od najbliższych; z daleka wystarcza wersja uproszczona */
static float pok_odl(const Pietro *F, int r, V3 oko) { const KxhoRoom *q = &F->P.r[r]; float x, z; lok_lok(F->D, oko.x, oko.z, &x, &z); float dx = fmaxf(fmaxf(q->x0 - x, x - q->x1), 0), dz = fmaxf(fmaxf(q->z0 - z, z - q->z1), 0); return sqrtf(dx * dx + dz * dz); }
static int meb_poziom(float d, int ma) { if (rzut) return 3; float h = ma ? 2.0f : 0; return d < 8.0f + (ma == 3 ? 12 : 0) ? 3 : d < 16 + h ? 2 : 1; } /* dokładne zostają dłużej, żeby nie robić ich w kółko */
static int meble_czeka(const Dom *D) { /* elewacja otwiera się dopiero, gdy za szybą naprawdę coś stoi */
  if (rzut) return 0; for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || F->D != D || !F->gotowe || !(D->mask >> F->f & 1) || D->sent >> F->f & 1) continue; if (!F->byl) return 1; for (int r = 0; r < F->P.nr; r++) if (F->vis[r] && !F->mebOk[r]) return 1; } return 0;
}
static void meble_praca(int ile) {
  V3 oko = skad(); for (; ile > 0; ile--) { Pietro *B = NULL; int br = 0, bp = 0; float bd = 1e9f;
    for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe || !F->byl) continue; int blisko = F->D->dist < 5 || (Lk.in >= 0 && F->D == &Lk.dom[Lk.in]); for (int r = 0; r < F->P.nr; r++) { if (!F->vis[r] && (!blisko || F->mebOk[r])) continue; float d = pok_odl(F, r, oko); int p = meb_poziom(d, F->mebOk[r]); if (!F->vis[r]) { d += 30; p = 2; } /* za zamkniętymi drzwiami też: zanim ktoś je otworzy */ if (p == F->mebOk[r]) continue; if (p < F->mebOk[r]) d += 100; if (d < bd) { bd = d; B = F; br = r; bp = p; } } }
    if (!B) return; lok_meble_siatka(B, br, bp); }
}
static int praca(float ms) { /* 1 = coś jeszcze zostało */
  double t0 = kx_time_now(); int zost = 0;
  for (int k = 0; k < NDOM; k++) { Dom *D = &Lk.dom[k]; if (!D->on) continue; const CBld *b = lok_b(D);
    for (int f = 0; f < D->nfl && f < 32; f++) { Pietro *F = pie(D, f); int w = D->want >> f & 1;
      if (w && !F) { F = nowe(D, f); if (!F) continue; }
      if (F && w && !F->gotowe) { for (;;) { int q = krok(F); if (q == 1) break; if (q == 2) { if (ms < 20) break; tlo_odbierz(1); } if ((kx_time_now() - t0) * 1000 > ms) return 1; } if (!F->gotowe && F->krok >= 0) { zost = 1; continue; } if (F->krok < 0) { koniec(F); D->want &= ~(1u << f); if (!f) { nieMa[D->b] = 1; } } }
      if (F && !w) { D->mask &= ~(1u << f); if (!g_render || !mi_loaded(b->cx, b->cz)) D->sent = D->face = D->mask; if (!(D->face >> f & 1) && !(D->sent >> f & 1)) { if (!f) kxc_hollow(city_coll(), b->cx, b->cz, 0); koniec(F); } else zost = 1; } }
    if (!g_render || !mi_loaded(b->cx, b->cz)) D->sent = D->face = D->mask;
    int st = mi_stale(b->cx, b->cz); if (st == 2) D->face |= D->sent; /* podmiana trwa: otwarte jest już widać, a zamykane jeszcze */ else if (!st) { if (D->sent != D->face) { D->face = D->sent; r_shadow_dirty(0); } if (D->mask != D->sent && !meble_czeka(D)) { if ((D->mask ^ D->sent) & 1) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { float x, z; lok_wsp(D, i * b->fw * 0.5f, j * b->fd * 0.5f, &x, &z); mi_rebuild(x, z); } mi_rebuild(b->cx, b->cz); } }
    if (D->mask != D->face) zost = 1;
    if (!D->want && !D->mask && !D->face) { int any = 0; for (int i = 0; i < NPIE; i++) any |= Lk.pie[i] && Lk.pie[i]->D == D; if (!any) D->on = 0; }
    if ((kx_time_now() - t0) * 1000 > ms) return 1; }
  return zost;
}
static struct { Pietro *F; const CBld *b; float r; } Bramy[8]; static int nbram; /* partery z bramą: tylko w nich mogą być auta */
static void bramy(void) { nbram = 0; if (Lk.lv) for (int i = 0; i < NPIE && nbram < 8; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe || F->f) continue; for (int k = 0; k < F->P.no; k++) if (F->P.o[k].kind == KXHO_GATE && F->P.o[k].r0 >= 0 && F->P.o[k].r1 < 0 && F->opk[k] >= 0) { Bramy[nbram].F = F; Bramy[nbram].b = lok_b(F->D); Bramy[nbram].r = hypotf(F->P.x1 - F->P.x0, F->P.z1 - F->P.z0) * 0.5f + 2.5f; nbram++; break; } } }
void lok_reset(void) { winda_reset(); rk_reset(); lok_akcje_reset(); for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D) koniec(Lk.pie[i]); for (int k = 0; k < NDOM; k++) { if (Lk.dom[k].on && G) kxc_hollow(city_coll(), lok_b(&Lk.dom[k])->cx, lok_b(&Lk.dom[k])->cz, 0); Lk.dom[k].on = 0; } Lk.in = -1; }
void lok_update(void) {
  if (!Mi) return;
  static int t; if (!Lk.lv) Lk.lv = kxlv_create((float)Mi->w, (float)Mi->h, 3); if (!nieMa) nieMa = (u8 *)calloc((size_t)G->nb + 1, 1); if (!Lk.lv || !nieMa) return;
  bld_open_set(otwarte); if (t++ % 4 == 0) wybor(W.px, W.pz); gdzie(); winda_update(1 / 60.0f); drzwi_ruch(); bramy(); rk_update(1 / 60.0f); mz_update(); if (!g_render) { praca(1.0f); return; }
  int wolne = tlo_odbierz(0); praca(1.0f); meble_praca(1);
  if (t % 10 == 0 && wolne && !Tlo.F) for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (F && F->D && F->gotowe && F->swiatlo != podpis(F)) { swiatlo(F, 2); break; } }
}
void lok_sync(float x, float z) { /* po przeniesieniu gracza: wszystko w pobliżu od razu */
  if (!Mi) return; naraz = 1; lok_update(); for (int i = 0; i < 40; i++) { wybor(x, z); gdzie(); int q = praca(50); if (g_render) { widac(skad()); meble_praca(NPIE * 4); } if (!q && i > 20) break; }
  naraz = 0; 
}

/* ---------------------------------------------------------------- chodzenie, kule, dach nad głową */
int lok_ground(float x, float y, float z, float *g) { if (!Lk.lv || !kxlv_count(Lk.lv)) return 0; KxlvHit h; if (!kxlv_ground(Lk.lv, x, y, z, 0.34f, &h) || y - h.y > 2.6f) return 0; *g = h.y; return 1; }
int lok_inside(float x, float y, float z) { return lok_room(x, y + 0.3f, z, NULL) >= 0; }
int lok_resolve(float *x, float *z, float y, float r) { return Lk.lv ? kxlv_resolve(Lk.lv, x, z, y + 0.33f, y + 0.95f, r) | kxlv_resolve(Lk.lv, x, z, y + 0.08f, y + 0.34f, r * 0.8f) * 0 : 0; }
int lok_auto(V3 c, V3 p, V3 *n, float *gl) {
  for (int i = 0; i < nbram; i++) {
    Pietro *F = Bramy[i].F; const CBld *b = Bramy[i].b; float dx = p.x - b->cx, dz = p.z - b->cz; if (dx * dx + dz * dz > Bramy[i].r * Bramy[i].r || !F->D || !F->gotowe) continue;
    const float y = b->y + F->P.y; if (p.y < y - 0.6f || p.y > y + 2.2f) continue; const KxhoPlan *P = &F->P; float x, z, cx, cz; lok_lok(F->D, p.x, p.z, &x, &z); lok_lok(F->D, c.x, c.z, &cx, &cz);
    if (x < P->x0 - 0.5f || x > P->x1 + 0.5f || z < P->z0 - 0.5f || z > P->z1 + 0.5f) continue;
    int w = cx > P->x0 && cx < P->x1 && cz > P->z0 && cz < P->z1, g = x > P->x0 + 0.25f && x < P->x1 - 0.25f && z > P->z0 + 0.25f && z < P->z1 - 0.25f; /* środek auta już w hali; punkt dawno za ścianą */
    for (int k = 0; k < P->no && !w; k++) { const KxhoHole *o = &P->o[k]; if (o->kind != KXHO_GATE || o->r0 < 0 || o->r1 >= 0 || F->opk[k] < 0 || F->ang[k] < 0.8f) continue; if (g) w = 1; float u = o->side < 2 ? x : z, v = o->side < 2 ? z : x; if (u > o->a - 0.04f && u < o->b + 0.04f && fabsf(v - o->p) < 0.9f) w = 1; }
    if (!w) return 0;
    float qx = p.x, qz = p.z; lok_people_push(&qx, &qz, y, 0.02f); rk_auto_stop(F, &qx, &qz); kxlv_resolve(Lk.lv, &qx, &qz, p.y - 0.05f, p.y + 0.05f, 0.07f); float ex = qx - p.x, ez = qz - p.z, d = sqrtf(ex * ex + ez * ez); if (d > 1e-5f) { *n = v3(ex / d, 0, ez / d); *gl = fminf(d, 0.25f); } return 1;
  }
  return 0;
}
int lok_hala(float x, float y, float z, float *g) { for (int i = 0; i < nbram; i++) { const Pietro *F = Bramy[i].F; const CBld *b = Bramy[i].b; const float fy = b->y + F->P.y; if (!F->D || fabsf(x - b->cx) + fabsf(z - b->cz) > Bramy[i].r * 1.5f || y < fy - 0.8f || y > fy + 2.4f) continue; float lx, lz; lok_lok(F->D, x, z, &lx, &lz); if (lx > F->P.x0 && lx < F->P.x1 && lz > F->P.z0 && lz < F->P.z1) { *g = fy; return 1; } } return 0; }
void lok_klakson(float x, float z) {
  for (int i = 0; i < nbram; i++) { Pietro *F = Bramy[i].F; if (!F->D || !lok_otwarte(PK_WARSZTAT, F->D->prog, NULL, NULL)) continue; float lx, lz; lok_lok(F->D, x, z, &lx, &lz); int bk = -1; float bd = 5.0f; for (int k = 0; k < F->P.no; k++) { const KxhoHole *o = &F->P.o[k]; if (o->kind != KXHO_GATE || o->r1 >= 0 || o->r0 < 0 || F->opk[k] < 0 || F->tgt[k] > 0.5f) continue; float m = (o->a + o->b) * 0.5f, d = o->side < 2 ? hypotf(lx - m, lz - o->p) : hypotf(lx - o->p, lz - m); if (d < bd) { bd = d; bk = k; } }
    if (bk >= 0) { F->tgt[bk] = 1.0f; sfx_play_at(SFX_DOOR, bd); return; } }
}
int lok_ray(V3 a, V3 b, KxRayHit *h) { if (!Lk.lv || !kxlv_count(Lk.lv)) return 0; float t, p[3] = {a.x, a.y, a.z}, q[3] = {b.x, b.y, b.z}; if (!kxlv_ray(Lk.lv, p, q, &t)) return 0; memset(h, 0, sizeof *h); h->t = t; return 1; }
int lok_roof(float x, float y, float z) { return lok_room(x, y + 0.3f, z, NULL) >= 0; }

/* ---------------------------------------------------------------- drzwi */
static int drzwi_blisko(Pietro **FF) { /* drzwi, na które patrzy gracz */
  float best = 1.25f; int bk = -1; float fx = sinf(W.yaw), fz = cosf(W.yaw);
  for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; const CBld *b = lok_b(F->D); if (fabsf(b->y + F->P.y - W.gy) > 0.5f) continue;
    for (int k = 0; k < F->P.no; k++) { const KxhoHole *o = &F->P.o[k]; if ((o->kind != KXHO_DOOR && o->kind != KXHO_GATE) || k == F->win || o->r0 < 0 || (o->r1 < 0 && F->opk[k] < 0)) continue; float m = (o->a + o->b) * 0.5f, x, z; if (o->side < 2) lok_wsp(F->D, m, o->p, &x, &z); else lok_wsp(F->D, o->p, m, &x, &z); float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz); if (d > (o->kind == KXHO_GATE ? 2.0f : 1.0f)) continue; float c = d > 0.12f ? (dx * fx + dz * fz) / d : 1; if (c < 0.35f) continue;
      { float px, pz, qx, qz; lok_lok(F->D, W.px, W.pz, &px, &pz); lok_lok(F->D, W.px + fx, W.pz + fz, &qx, &qz); qx -= px; qz -= pz; float pr = o->side < 2 ? o->p - pz : o->p - px, qr = o->side < 2 ? qz : qx, t = fabsf(qr) > 0.05f ? pr / qr : fabsf(pr) < 0.3f ? 0 : -1, u = (o->side < 2 ? px + qx * t : pz + qz * t), zp = o->kind == KXHO_GATE ? 0.5f : 0.20f; if (t < 0 && fabsf(pr) > 0.3f) continue; if (t > 0 && (u < o->a - zp || u > o->b + zp)) continue; } /* wzrok musi trafić w światło drzwi, a nie w ścianę obok */
      float s = d + (1 - c) * 0.8f; if (s < best) { best = s; bk = k; *FF = F; } } }
  return bk;
}
int lok_door(void) { Pietro *F = NULL; int k = drzwi_blisko(&F); if (k < 0) return 0; if (fabsf(F->tgt[k]) > 0.1f) return 2; return lok_zamkniete(F, k) ? 3 : 1; }
Pietro *lok_drzwi_teraz(int *kk) { Pietro *F = NULL; int k = drzwi_blisko(&F); if (kk) *kk = k; return k < 0 ? NULL : F; }
int lok_prog(float *x, float *z, float *yaw) { if (!Mi || Lk.in < 0) return 0; const Dom *D = &Lk.dom[Lk.in]; const CBld *b = lok_b(D); lok_wsp(D, D->dx, b->fd * 0.5f + 1.0f, x, z); *yaw = b->yaw; return 1; }
int lok_door_use(void) {
  Pietro *F = NULL; int k = drzwi_blisko(&F); if (k < 0) return 0; F->samo[k] = 0; if (fabsf(F->tgt[k]) <= 0.1f && lok_zamkniete(F, k)) return lok_pukaj(F, k); const KxhoHole *o = &F->P.o[k];
  float lx, lz; lok_lok(F->D, W.px, W.pz, &lx, &lz); float q = (o->side < 2 ? lz : lx) - o->p, out = o->side & 1 ? 1.0f : -1.0f; /* q * out > 0: gracz po zewnętrznej stronie pokoju r0 */
  if (fabsf(F->tgt[k]) > 0.1f) { float m = (o->a + o->b) * 0.5f, a = o->side < 2 ? lx : lz; if (fabsf(q) < 0.30f && fabsf(a - m) < 0.4f) return 1; if (o->kind == KXHO_GATE) { float gx, gz; if (o->side < 2) lok_wsp(F->D, m, o->p, &gx, &gz); else lok_wsp(F->D, o->p, m, &gx, &gz); if (cars_stand_at(gx, gz, 0.3f)) { ui_toast("Auto stoi w bramie."); return 1; } } F->tgt[k] = 0; }
  else { F->tgt[k] = o->kind == KXHO_GATE ? 1.0f : q * out > 0 ? 1.45f : -1.45f; sfx_play(SFX_DOOR); } /* skrzydło ucieka od gracza: dodatni kąt do środka pokoju r0 */
  return 1;
}
static GMesh skrz[3], pokojowe[KXHO_D_N][2], okucie[3]; static int skrzOk; /* 0 drzwi z szybą, 2 brama; pokojowe[wzór][drewno albo farba] i okucia: mosiądz, porcelana, czarne żelazo */
static void skrzydla(void) {
  if (skrzOk) return; skrzOk = 1; static MB m; const float t = 0.018f; float u = mb_uvXZ; mb_uvXZ = 1;
  m.n = 0; mb_paint(0xFFFFFFFF, L_DOOR); mb_quad(&m, v3(0, 0, t), v3(1, 0, t), v3(1, 1, t), v3(0, 1, t), 0, 0, 1, 1); mb_quad(&m, v3(1, 0, -t), v3(0, 0, -t), v3(0, 1, -t), v3(1, 1, -t), 1, 0, 0, 1);
  mb_paint(0xFF4A3420, L_WOOD); mb_box_faces(&m, v3(0, 0, -t), v3(1, 1, t), 15); mb_paint(0xFFC8A040, L_BRASS); for (int s = -1; s <= 1; s += 2) { mb_box(&m, v3(0.86f, 0.44f, s > 0 ? t : -t - 0.006f), v3(0.93f, 0.52f, s > 0 ? t + 0.006f : -t)); mb_sphere(&m, v3(0.895f, 0.487f, s * (t + 0.03f)), 0.042f, 0.02f, 0.02f, 9); } skrz[0] = gm_upload(&m);
  /* drzwi pokojowe w wymiarach naturalnych, sprowadzone do 1 x 1, bo każde skrzydło ma własną szerokość i wysokość */
  static const struct { uint32_t p, g; int lp, lg; } OK[3] = {{0xFFC8B070, 0xFFD8C084, L_BRASS, L_BRASS}, {0xFFB8A878, 0xFFF4F0E8, L_BRASS, L_PAINT}, {0xFF2E2C2A, 0xFF242220, L_PAINT, L_PAINT}}; const float W0 = 0.46f, H0 = 1.10f;
  for (int k = 0; k < KXHO_D_N; k++) for (int f = 0; f < 2; f++) { m.n = 0; kxho_leaf(&m, k, W0, H0, t, 0xFFFFFFFF, f ? L_PAINT : L_WOOD); for (int i = 0; i < m.n; i++) { m.v[i].p[0] /= W0; m.v[i].p[1] /= H0; } pokojowe[k][f] = gm_upload(&m); }
  for (int k = 0; k < 3; k++) { m.n = 0; kxho_knob(&m, W0, H0, t, OK[k].p, OK[k].lp, OK[k].g, OK[k].lg); for (int i = 0; i < m.n; i++) { m.v[i].p[0] /= W0; m.v[i].p[1] /= H0; } okucie[k] = gm_upload(&m); }
  m.n = 0; mb_paint(0xFFFFFFFF, L_GARAGE); mb_quad(&m, v3(0, 0, t), v3(1, 0, t), v3(1, 1, t), v3(0, 1, t), 0, 0, 1, 1); mb_quad(&m, v3(1, 0, -t), v3(0, 0, -t), v3(0, 1, -t), v3(1, 1, -t), 1, 0, 0, 1); mb_paint(0xFF4A4440, L_WOOD); mb_box_faces(&m, v3(0, 0, -t), v3(1, 1, t), 15); skrz[2] = gm_upload(&m); mb_uvXZ = u;
}
static void drzwi_rysuj(const Pietro *F, V3 oko) {
  const Dom *D = F->D; const CBld *b = lok_b(D); static const uint32_t KOL[6] = {0xFFB89070, 0xFF9A6E4C, 0xFFC8A47C, 0xFF7A5238, 0xFFA87850, 0xFF5E3E2C};
  for (int k = 0; k < F->P.no; k++) {
    const KxhoHole *o = &F->P.o[k]; if ((o->kind != KXHO_DOOR && o->kind != KXHO_GATE) || o->r0 < 0 || k == F->win || mz_regal(F, k)) continue; int e = F->opk[k]; if (o->r1 < 0 && (e < 0 || (!(D->face >> F->f & 1) && !rzut))) continue;
    float w = o->b - o->a, h = o->y1 - o->y0, p = e >= 0 ? D->op[e].p : o->p, out = o->side & 1 ? 1.0f : -1.0f; int zaw = F->kier[k] < 0; /* zawias przy b */
    float hx = o->side < 2 ? (zaw ? o->b : o->a) : p, hz = o->side < 2 ? p : (zaw ? o->b : o->a), s = zaw ? -1.0f : 1.0f, ca = cosf(F->ang[k]), sa = sinf(F->ang[k]); if (o->kind == KXHO_GATE) { ca = 1; sa = 0; }
    float dx = o->side < 2 ? s * ca : -out * sa, dz = o->side < 2 ? -out * sa : s * ca, x, z, c = cosf(b->yaw), sn = sinf(b->yaw); lok_wsp(D, hx, hz, &x, &z); float wx = dx * c + dz * sn, wz = -dx * sn + dz * c; V3 q = {x, b->y + o->y0, z}; if (v3len(v3sub(q, oko)) > 24) continue;
    if (o->kind == KXHO_GATE) q.y += F->ang[k] * h * 0.93f; M4 m = m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(m4_roty(atan2f(-wz, wx)), m4_scale(w, h, 1)));
    if (o->kind == KXHO_GATE || e >= 0) { r_draw(&skrz[o->kind == KXHO_GATE ? 2 : 0], &m, o->kind == KXHO_GATE ? 0xFFB0A090 : D->op[e].col ? D->op[e].col : 0); continue; }
    if (!F->vis[o->r0] && (o->r1 < 0 || !F->vis[o->r1])) continue; /* wzór i okucia jednakowe w całym mieszkaniu; malowana stolarka: skrzydło w barwie futryny */
    int m1 = F->flat[o->r0], m2 = o->r1 >= 0 ? F->flat[o->r1] : m1; unsigned hd = lok_h(D->h, 40u + (unsigned)(D->wieza && (!m1 || !m2) ? 0 : m1 > m2 ? m1 : m2)); int biuro = D->prog >= PR_BIURO, bied = F->kl <= 0; const KxhoStyle *st = &F->st[F->P.r[o->r0].style], *s2 = o->r1 >= 0 ? &F->st[F->P.r[o->r1].style] : st;
    int farba = !biuro && st->trim == L_PAINT && s2->trim == L_PAINT && hd % 5 < 3, wz_ = biuro ? KXHO_D_DWIE : F->kl >= 3 ? (hd >> 4 & 1 ? KXHO_D_SZESC : KXHO_D_DWIE) : (int)(hd >> 4 & 3) == 3 ? KXHO_D_CZTERY : (int)(hd >> 4 & 3); const int reczne = mz_pokoj(F, o->r0) || (o->r1 >= 0 && mz_pokoj(F, o->r1)); if (reczne) { farba = 0; wz_ = F->recz == MZ_MATKA ? KXHO_D_CZTERY : KXHO_D_DWIE; }
    r_draw(&pokojowe[wz_][farba], &m, farba ? st->trimC : reczne ? F->recz == MZ_MATKA ? 0xFF8A7252 : 0xFF6E4830 : KOL[biuro ? 4 : F->kl >= 3 ? 3 + (int)(hd >> 8 & 1) * 2 : (int)(hd >> 8) % 5]); if (v3len(v3sub(q, oko)) < 9) r_draw(&okucie[bied ? 2 - (int)(hd >> 12 & 1) : farba && hd >> 12 & 1 ? 1 : 0], &m, 0);
  }
}

/* ---------------------------------------------------------------- rysowanie */
int lok_any(void) { if (!Mi) return 0; for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D && Lk.pie[i]->gotowe) return 1; return 0; }
int lok_rzut(void) { return rzut; }
int lok_os(float *yaw) { if (Lk.in < 0) return 0; *yaw = lok_b(&Lk.dom[Lk.in])->yaw; return 1; } /* kierunek ścian domu, w którym stoi gracz */
/* meble, drobiazgi i ludzie tylko w pokojach, które widać: przez okna z ulicy, przez otwarte drzwi w środku, przez klatkę między piętrami */
static int widac(V3 oko) { /* zwraca dom, w którym jest oko, albo -1 */
  int dom = -1; for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; float x, z; if (!F || !F->D || !F->gotowe) continue; lok_lok(F->D, oko.x, oko.z, &x, &z); if (x > F->P.x0 - 0.1f && x < F->P.x1 + 0.1f && z > F->P.z0 - 0.1f && z < F->P.z1 + 0.1f && oko.y < lok_b(F->D)->y + F->D->hh + 0.2f) dom = (int)(F->D - Lk.dom); }
  for (int i = 0; i < NPIE; i++) {
    Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; if (rzut) { memset(F->vis, 1, sizeof F->vis); F->byl = 1; continue; }
    u8 shut[KXHO_NHOLE]; const float y = lok_b(F->D)->y + F->P.y; int tu = dom == (int)(F->D - Lk.dom), nasze; float x, z; lok_lok(F->D, oko.x, oko.z, &x, &z); nasze = tu && oko.y > y - 0.1f - rk_dol(F, x, z) && oko.y < y + (F->f + 1 < F->D->nfl ? FLO - 0.05f : 9);
    for (int k = 0; k < F->P.no; k++) shut[k] = F->P.o[k].r1 >= 0 && F->P.o[k].kind == KXHO_DOOR && fabsf(F->ang[k]) < 0.02f;
    kxho_visible(&F->P, x, z, nasze || !tu, shut, F->vis); F->byl = 1;
  }
  lok_ludzie_widac(); return dom;
}
static void sciany(const Pietro *F, int cien, int blisko) { /* z ulicy: pokoje, które widać przez szyby, z daleka bez cienkich listew */
  int nr = F->P.nr; if (cien) { r_draw_range(&F->shell, 0, F->mk[nr + 1]); return; }
  for (int q = 0; q < 1 + blisko; q++) { const int *m = q ? F->mk2 : F->mk; for (int r = 0, od = -1; r <= nr + 1; r++) { int on = r == nr || (r < nr && F->vis[r]); if (on && od < 0) od = r; if (!on && od >= 0) { if (m[r] > m[od]) r_draw_range(&F->shell, m[od], m[r] - m[od]); od = -1; } } }
}
void lok_draw(void) {
  if (!Mi) return; int cien = r_shadow_active(); skrzydla(); V3 oko = r_eye(); fit_oko(&oko); r_rooms_use(1); static int dom = -1; if (!cien) dom = widac(oko);
  for (int i = 0; i < NPIE; i++) {
    Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe || !F->hasShell) continue; const CBld *b = lok_b(F->D); float x, z, R = hypotf(F->P.x1 - F->P.x0, F->P.z1 - F->P.z0) * 0.5f; lok_wsp(F->D, (F->P.x0 + F->P.x1) * 0.5f, (F->P.z0 + F->P.z1) * 0.5f, &x, &z);
    int wDomu = dom == (int)(F->D - Lk.dom); if (!wDomu && !rzut && !(F->D->face >> F->f & 1)) continue; /* zasłania je jeszcze malowana elewacja */
    if (!r_visible_sphere(x, b->y + F->P.y + 0.7f, z, R + 0.8f)) continue; float od = dom_dist(b, oko.x, oko.z); if (wDomu || rzut) r_draw(&F->shell, ident(), 0); else sciany(F, cien, od < 9); if (F->szyb.n && !rzut) { const Pietro *g = pie(F->D, F->f + 1); if (!g || !g->gotowe) r_draw(&F->szyb, ident(), 0); } drzwi_rysuj(F, oko); if (cien) continue; if (F->klosz.full) kxbt_draw(&F->klosz, F->nzyr > 14 || !wDomu);
    for (int r = 0; r < F->P.nr; r++) { const KxhoRoom *q = &F->P.r[r]; if (!F->vis[r] || !F->mebOk[r] || !F->meb[r].low) continue; float hx = (q->x1 - q->x0) * 0.5f, hz = (q->z1 - q->z0) * 0.5f; lok_wsp(F->D, q->x0 + hx, q->z0 + hz, &x, &z); float rr = hypotf(hx, hz); if (!r_visible_sphere(x, b->y + F->P.y + q->h * 0.5f, z, rr + 0.5f)) continue; kxbt_draw(&F->meb[r], pok_odl(F, r, oko) > (wDomu ? 5.0f : 2.6f)); }
    if (F->glass.n) r_draw_glass(&F->glass, ident(), 0x1CFFFFFF);
  }
  r_rooms_use(0); rk_draw(); mz_draw(); winda_draw();
}
void lok_lights(void) { /* poświata przy lampach */ }

/* sprawdzenie układu: czy do każdego pokoju da się dojść z ulicy; b < 0: wszystkie domy w mieście */
static const char *const PN[PK_N] = {"-", "klatka", "hol", "korytarz", "salon", "jadalnia", "kuchnia", "sypialnia", "dzieci", "lazienka", "gabinet", "spizarnia", "hotelowy", "sklep", "odziez", "restauracja", "bar", "fryzjer", "pralnia", "bilard", "zaplecze", "wc", "lobby", "recepcja", "biuro", "archiwum", "klasa", "chorych", "zabiegowy", "komisariat", "cela", "bank", "skarbiec", "poczekalnia", "magazyn", "fabryka", "warsztat", "auta", "nawa", "widownia", "targ", "stodola", "palmy", "sala", "winda"};
/* test widoczności: promień, który naprawdę dochodzi do pokoju przez otwory, musi go zastać na liście widocznych */
static int promien(const KxhoPlan *P, const u8 *shut, float ax, float az, float bx, float bz) { float L = hypotf(bx - ax, bz - az); int n = (int)(L / 0.01f) + 1, bylo = kxho_at(P, ax, az); for (int i = 1; i <= n; i++) { float x = ax + (bx - ax) * i / n, z = az + (bz - az) * i / n; int jest = kxho_at(P, x, z), ok = 0; if (jest == bylo) continue; for (int k = 0; k < P->no && !ok; k++) { const KxhoHole *o = &P->o[k]; if (shut[k] || o->kind == KXHO_FROST || o->kind == KXHO_BLIND || !((o->r0 == bylo && o->r1 == jest) || (o->r0 == jest && o->r1 == bylo))) continue; float u = o->side < 2 ? x : z, v = o->side < 2 ? z : x; ok = u > o->a && u < o->b && fabsf(v - o->p) < 0.14f; } if (!ok) return 0; bylo = jest; } return 1; }
static void test_widoku(const Pietro *F, unsigned h, long *prob, long *brak, long *widac_, long *razem) {
  const KxhoPlan *P = &F->P; u8 shut[KXHO_NHOLE], vis[KXHO_NROOM]; for (int k = 0; k < P->no; k++) shut[k] = P->o[k].r1 >= 0 && P->o[k].kind == KXHO_DOOR && lok_h(h, (unsigned)k) & 1;
  for (int e = 0; e < 14; e++) { unsigned q = lok_h(h, 700u + (unsigned)e); float x, z; if (e & 1) { int r = (int)(q % (unsigned)P->nr); x = P->r[r].x0 + (P->r[r].x1 - P->r[r].x0) * (0.04f + (q >> 8 & 255) / 277.0f); z = P->r[r].z0 + (P->r[r].z1 - P->r[r].z0) * (0.04f + (q >> 16 & 255) / 277.0f); } else { float a = (q & 1023) * 0.0061359f, d = 0.6f + (q >> 12 & 7); x = (P->x0 + P->x1) * 0.5f + cosf(a) * ((P->x1 - P->x0) * 0.5f + d); z = (P->z0 + P->z1) * 0.5f + sinf(a) * ((P->z1 - P->z0) * 0.5f + d); }
    *widac_ += kxho_visible(P, x, z, 1, shut, vis); *razem += P->nr;
    for (int t = 0; t < 40; t++) { unsigned w = lok_h(q, (unsigned)t); int r = (int)(w % (unsigned)P->nr); if (vis[r]) continue; float bx = P->r[r].x0 + (P->r[r].x1 - P->r[r].x0) * (0.04f + (w >> 8 & 255) / 277.0f), bz = P->r[r].z0 + (P->r[r].z1 - P->r[r].z0) * (0.04f + (w >> 16 & 255) / 277.0f); ++*prob; if (promien(P, shut, x, z, bx, bz)) { if (++*brak <= 5) { fprintf(stderr, "pominiety pokoj %d z %.3f %.3f (pokoj %d) cel %.3f %.3f, budynek %d pietro %d\n", r, x, z, kxho_at(P, x, z), bx, bz, F->D ? F->D->b : -1, F->f); } } } }
}
static void plany(int nr, int pf) {
  long prob = 0, brakW = 0, wid = 0, raz = 0, nadS = 0, sciO = 0, oknW = 0; int sciS[64] = {0}; float najS = 0; int wDom = 0, wBez = 0, wZle = 0, wWie = 0;
  static Pietro F; static Dom D; static int zle[64], ile[64], brak[64], pok[64]; double worst = 0, sum = 0; int n = 0; memset(zle, 0, sizeof zle); memset(ile, 0, sizeof ile); memset(brak, 0, sizeof brak); memset(pok, 0, sizeof pok); static int typ[PK_N]; memset(typ, 0, sizeof typ); int pokazane = 0;
  for (int i = nr < 0 ? 0 : nr; i < (nr < 0 ? G->nb : nr + 1); i++) {
    D.b = i; D.nop = bld_open_scan(i, D.op, BLD_NOPEN); lok_program(&D); int st = G->b[i].style; ile[st]++; if (D.prog == PR_NIC) { brak[st]++; continue; } int wn = 0; float wx = 0, wz = 0; wWie += D.wieza;
    for (int f = 0; f < D.nfl; f++) { if (nr >= 0 && f != pf) continue; double t = kx_time_now(); F.h = 0; int ok = lok_plan(&D, &F, f); t = kx_time_now() - t; if (t > worst) worst = t; sum += t; n++; if (!ok) { brak[st]++; continue; }
      if (F.win >= 0) { const KxhoRoom *R = &F.P.r[F.winR]; float x = (R->x0 + R->x1) * 0.5f, z = R->z1; if (wn++ && fabsf(x - wx) + fabsf(z - wz) > 0.002f && wZle++ < 5) fprintf(stderr, "szyb przesuniety: budynek %d pietro %d\n", i, f); wx = x; wz = z; }
      if (nr < 0 && n % 37 == 0 && F.P.nr) test_widoku(&F, lok_h((unsigned)i, (unsigned)f), &prob, &brakW, &wid, &raz);
      const KxhoPlan *P = &F.P; u8 s[KXHO_NROOM] = {0}; int zm = 1; for (int k = 0; k < P->no; k++) if (P->o[k].r1 < 0 && P->o[k].r0 >= 0 && (P->o[k].kind == KXHO_DOOR || P->o[k].kind == KXHO_GATE)) s[P->o[k].r0] = 1; if (f) for (int r = 0; r < P->nr; r++) if (P->r[r].type == PK_KLATKA || (P->r[r].type == PK_HOL && !D.wieza)) s[r] = 1;
      while (zm) { zm = 0; for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (o->r1 < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH)) continue; if (s[o->r0] != s[o->r1]) { s[o->r0] = s[o->r1] = 1; zm = 1; } } }
      for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (o->r1 >= 0 || o->r0 < 0 || o->kind == KXHO_BLIND || o->kind == KXHO_FROST || F.opk[k] < 0) continue; float nad = o->y1 - (P->y + P->r[o->r0].h); if (nad > 0.03f) { nadS++; if (nad > najS) najS = nad; if (nr >= 0 || nadS < 6) fprintf(stderr, "okno ponad sufitem: budynek %d pietro %d styl %d pokoj %s okno %.2f..%.2f sufit %.2f rodzaj %d\n", i, f, st, PN[P->r[o->r0].type], o->y0, o->y1, P->y + P->r[o->r0].h, o->kind); } }
      for (int k = 0; k < P->no; k++) { /* ścianka działowa dochodząca do fasady w środku okna: kxho_assign rozcina takie okno na dwa, z przerwą grubości ścianki */
        const KxhoHole *o = &P->o[k]; if (o->r1 >= 0 || o->r0 < 0 || o->kind == KXHO_BLIND || o->kind == KXHO_GATE) continue; oknW++; for (int j = 0; j < P->no; j++) { const KxhoHole *q = &P->o[j]; if (q->r1 >= 0 || q->r0 < 0 || q->r0 == o->r0 || q->side != o->side || q->kind != o->kind || fabsf(q->p - o->p) > 0.01f || fabsf(q->y0 - o->y0) > 0.01f || fabsf(q->a - o->b - P->t - 0.04f) > 0.004f) continue; sciS[st & 63]++; if (nr >= 0 || sciO < 8 || getenv("KX_OKNA")) fprintf(stderr, "sciana w oknie: budynek %d pietro %d styl %d prog %d, %s i %s przy %.2f, okno %.2f..%.2f strona %d\n", i, f, st, D.prog, PN[P->r[o->r0].type], PN[P->r[q->r0].type], (o->b + q->a) * 0.5f, o->a, q->b, o->side); sciO++; } }
      int bad = 0; for (int r = 0; r < P->nr; r++) { bad |= !s[r]; typ[P->r[r].type]++; pok[st]++; if (P->r[r].x1 - P->r[r].x0 < 0.65f || P->r[r].z1 - P->r[r].z0 < 0.65f) bad |= 2; for (int q = 0; q < r; q++) if (fminf(P->r[r].x1, P->r[q].x1) - fmaxf(P->r[r].x0, P->r[q].x0) > 0.03f && fminf(P->r[r].z1, P->r[q].z1) - fmaxf(P->r[r].z0, P->r[q].z0) > 0.03f) bad |= 4; /* pokoje zachodzą na siebie */ } if (bad) { zle[st]++; if (nr < 0 && (pokazane++ < 6 || (zle[st] < 4 && st != 28))) fprintf(stderr, "zly plan: budynek %d pietro %d styl %d (%d)\n", i, f, st, bad); }
      if (nr >= 0) { fprintf(stderr, "budynek %d styl %d prog %d pietro %d/%d obrys %.2f %.2f %.2f %.2f y %.2f h %.2f\n", i, st, D.prog, f, D.nfl, P->x0, P->z0, P->x1, P->z1, P->y, P->h); for (int r = 0; r < P->nr; r++) fprintf(stderr, "  %2d %-11s x %.2f..%.2f z %.2f..%.2f lok %d %s\n", r, PN[P->r[r].type], P->r[r].x0, P->r[r].x1, P->r[r].z0, P->r[r].z1, F.flat[r], s[r] ? "" : "ODCIETY"); for (int k = 0; k < P->no; k++) fprintf(stderr, "  otwor %d: %d-%d strona %d rodzaj %d %.2f..%.2f p %.2f y %.2f..%.2f dep %.2f\n", k, P->o[k].r0, P->o[k].r1, P->o[k].side, P->o[k].kind, P->o[k].a, P->o[k].b, P->o[k].p, P->o[k].y0, P->o[k].y1, P->o[k].dep); }
    }
    if (nr < 0 && D.winda && wn) wDom++; if (nr < 0 && D.winda && wn != D.nfl && (wn ? wZle++ < 8 : wBez++ < 8)) fprintf(stderr, "winda: budynek %d styl %d prog %d, drzwi na %d z %d pieter, %.1f x %.1f\n", i, st, D.prog, wn, D.nfl, F.P.x1 - F.P.x0, F.P.z1 - F.P.z0);
  }
  if (raz) fprintf(stderr, "widocznosc: %ld promieni, pominietych pokoi %ld, srednio widac %.0f%% pokoi\n", prob, brakW, 100.0 * wid / raz);
  if (nr < 0) fprintf(stderr, "windy: %d domow (w tym %d wiezowcow z mieszkaniami), bez miejsca na szyb %d, zlych %d\n", wDom, wWie, wBez, wZle);
  fprintf(stderr, "okna ponad sufitem: %ld (najwyzej o %.2f)\n", nadS, najS);
  fprintf(stderr, "sciany w oknach: %ld z %ld;", sciO, oknW); for (int s = 0; s < 64; s++) if (sciS[s]) fprintf(stderr, " styl %d: %d,", s, sciS[s]); fprintf(stderr, "\n");
  int suma = 0; for (int s = 0; s < 64; s++) { suma += zle[s]; if (nr < 0 && ile[s]) fprintf(stderr, "plany: styl %d: %d domow, pokoi %d, bez wnetrza %d, zlych %d\n", s, ile[s], pok[s], brak[s], zle[s]); }
  if (nr < 0) { fprintf(stderr, "plany: %d pieter, srednio %.3f ms, najgorsze %.2f ms, zlych %d\n", n, sum * 1000 / (n ? n : 1), worst * 1000, suma); for (int k = 1; k < PK_N; k++) if (typ[k]) fprintf(stderr, "%s %d, ", PN[k], typ[k]); fprintf(stderr, "\n"); }
}
void lok_debug(const char *a, const char *b, const char *c) {
  if (winda_debug(a, b)) return;
  if (!strcmp(a, "modele")) for (int i = 0; i < MD_COUNT; i++) { const float *q = model_bb(i); float y0 = 9, y1 = -9; int sw = 0; for (int k = 0; k < MODEL_MB[i].n; k++) { float y = MODEL_MB[i].v[k].p[1]; sw += MODEL_MB[i].v[k].c[3] > 0; if (y < y0) y0 = y; if (y > y1) y1 = y; } fprintf(stderr, "MODEL %d n %d swieci %d x %.2f %.2f z %.2f %.2f y %.2f %.2f\n", i, MODEL_MB[i].n, sw, q[0], q[2], q[1], q[3], y0, y1); }
  if (!strcmp(a, "progi")) {
    int h[14] = {0}; for (int i = 0; i < G->nb; i++) { const CBld *q = &G->b[i]; float s = sinf(q->yaw), c = cosf(q->yaw), w = 0; for (int k = -1; k <= 1; k++) { float lx = k * q->fw * 0.3f, lz = q->fd * 0.5f + 0.45f, x = q->cx + lx * c + lz * s, z = q->cz - lx * s + lz * c, d = mi_ground(x, 50, z) - q->y; if (fabsf(d) > fabsf(w)) w = d; } int k = (int)floorf(w / 0.05f + 0.5f) + 7; h[k < 0 ? 0 : k > 13 ? 13 : k]++; }
    for (int k = 0; k < 14; k++) fprintf(stderr, "prog %.2f: %d\n", (k - 7) * 0.05f, h[k]);
  }
  if (!strcmp(a, "rzut")) { rzut = atoi(b); return; }
  if (!strcmp(a, "styl")) { /* n-ty budynek danego rodzaju: gracz staje przed drzwiami */
    int s = atoi(b), n = atoi(c), k = -1; for (int i = 0; i < G->nb; i++) if (G->b[i].style == s && n-- == 0) { k = i; break; } if (k < 0) return; char q[16]; snprintf(q, sizeof q, "%d", k); lok_debug("przed", q, "1.6"); return; }
  if (!strcmp(a, "przed")) { static Dom D; D.b = atoi(b); D.nop = bld_open_scan(D.b, D.op, BLD_NOPEN); lok_program(&D); float d = c && *c ? (float)atof(c) : 1.6f, x, z, p = D.dop >= 0 ? D.op[D.dop].p : lok_b(&D)->fd * 0.5f; lok_wsp(&D, D.dx, fmaxf(p, lok_b(&D)->fd * 0.5f) + d, &x, &z);
    W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = lok_b(&D)->yaw + PI_F; W.pitch = 0; W.gy = world_ground_at(x, lok_b(&D)->y + 1, z); W.vx = W.vz = W.jumpY = 0; city_stream(x, z, 1); fprintf(stderr, "budynek %d styl %d przy %.1f %.1f\n", D.b, lok_b(&D)->style, x, z); return; }
  if (!strcmp(a, "miejsce")) { const MPlace *m = mi_place(b); if (!m || m->idx < 0) { fprintf(stderr, "BŁĄD: miejsce %s\n", b); return; } char q[16]; snprintf(q, sizeof q, "%d", m->idx); lok_debug("przed", q, c && *c && strcmp(c, "0") ? c : "1.0"); return; }
  if (!strcmp(a, "drzwi")) { int on = atoi(b); for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D) for (int k = 0; k < Lk.pie[i]->P.no; k++) if ((Lk.pie[i]->P.o[k].kind == KXHO_DOOR && k != Lk.pie[i]->win) || Lk.pie[i]->P.o[k].kind == KXHO_GATE) Lk.pie[i]->tgt[k] = on ? (Lk.pie[i]->P.o[k].kind == KXHO_GATE ? 1 : 1.45f) : 0; return; }
  if (!strcmp(a, "krok")) { float d = (float)atof(b); for (int i = 0; i < 8; i++) { float x = W.px + sinf(W.yaw) * d * i, z = W.pz + cosf(W.yaw) * d * i, ax = x, az = z, bx = x, bz = z, g = -99, lx = 0, lz = 0; int q = lok_ground(x, W.gy, z, &g), r = lok_resolve(&ax, &az, W.gy, 0.19f), r2 = kxc_resolve(city_coll(), &bx, &bz, 0.22f, KXC_SOLID | KXC_INSIDE); if (Lk.dom[0].on) lok_lok(&Lk.dom[0], x, z, &lx, &lz); fprintf(stderr, "krok %d: %.2f %.2f, podloga %d %.3f (%.3f) sciana %d %.3f %.3f bryla %d %.3f %.3f srodek %d\n", i, lx, lz, q, g - W.gy, world_ground_at(x, W.gy, z) - W.gy, r, ax - x, az - z, r2, bx - x, bz - z, lok_inside(x, W.gy, z)); } return; }
  if (!strcmp(a, "pokoj")) { /* gracz w środku pokoju danego rodzaju (piętro, rodzaj) najbliższego domu; patrzy na najdalszy róg */
    int f = atoi(b), k = -1; float bd = 1e9f; for (int i = 0; i < NDOM; i++) if (Lk.dom[i].on) { float d = Lk.in == i ? -1 : dom_dist(lok_b(&Lk.dom[i]), W.px, W.pz); if (d < bd) { bd = d; k = i; } } if (k < 0) return; Dom *D = &Lk.dom[k]; if (f >= D->nfl) f = D->nfl - 1;
    for (int i = 0; i < 40; i++) { D->want |= 1u << f; praca(50); } Pietro *F = pie(D, f); if (!F) return; int r = -1; for (int i = 0; i < F->P.nr; i++) if (!strcmp(PN[F->P.r[i].type], c)) { r = i; break; } if (r < 0) { fprintf(stderr, "brak pokoju %s\n", c); return; }
    float x0, z0, x1, z1, bx = 0, bz = 0, bs = -1; kxho_clear(&F->P, r, &x0, &z0, &x1, &z1); for (int j = 0; j < 12; j++) for (int i = 0; i < 12; i++) { float x = x0 + 0.2f + (x1 - x0 - 0.4f) * i / 11, z = z0 + 0.2f + (z1 - z0 - 0.4f) * j / 11; int ok = 1; for (int q = 0; q < F->P.nb; q++) { const KxhoBox *o = &F->P.b[q]; if (o->room == r && !o->zone && x > o->x0 - 0.19f && x < o->x1 + 0.19f && z > o->z0 - 0.19f && z < o->z1 + 0.19f) ok = 0; } float s = hypotf(x - (x0 + x1) * 0.5f, z - (z0 + z1) * 0.5f); if (ok && s > bs) { bs = s; bx = x; bz = z; } }
    float wx, wz, tx, tz; lok_wsp(D, bx, bz, &wx, &wz); lok_wsp(D, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f, &tx, &tz); W.px = W.ppx = wx; W.pz = W.ppz = wz; W.gy = lok_b(D)->y + F->P.y; W.yaw = atan2f(tx - wx, tz - wz); W.pitch = -0.12f; W.vx = W.vz = W.jumpY = 0; gdzie(); return; }
  if (!strcmp(a, "profil")) { /* wysokości mebla wzdłuż głębokości (x = 0): gdzie jest siedzisko i oparcie */
    int md = atoi(b); if (md < 0 || md >= MD_COUNT) return; const MB *m = &MODEL_MB[md]; const float *q = model_bb(md); for (int k = 0; k <= 16; k++) { float z = q[1] + (q[3] - q[1]) * k / 16, x = (q[0] + q[2]) * 0.5f + 0.012f; fprintf(stderr, "z %.3f:", z);
      for (int i = 0; i + 2 < m->n; i += 3) { const float *A = m->v[i].p, *B = m->v[i + 1].p, *C = m->v[i + 2].p; float d = (B[2] - C[2]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[2] - C[2]); if (fabsf(d) < 1e-9f) continue; float u = ((B[2] - C[2]) * (x - C[0]) + (C[0] - B[0]) * (z - C[2])) / d, v = ((C[2] - A[2]) * (x - C[0]) + (A[0] - C[0]) * (z - C[2])) / d; if (u >= 0 && v >= 0 && u + v <= 1) fprintf(stderr, " %.3f", u * A[1] + v * B[1] + (1 - u - v) * C[1]); } fprintf(stderr, "\n"); } return; }
  if (!strcmp(a, "sprzety")) { /* co stoi w pokoju, w którym jest gracz: model, położenie, wymiary; potem zajęte pola */
    if (Lk.in < 0) return; Dom *D = &Lk.dom[Lk.in]; for (int f = 0; f < D->nfl; f++) { Pietro *F = pie(D, f); if (!F || fabsf(lok_b(D)->y + F->P.y - W.gy) > 0.4f) continue; float lx, lz; lok_lok(D, W.px, W.pz, &lx, &lz);
      for (int r = 0; r < F->P.nr; r++) { float x0, z0, x1, z1; kxho_clear(&F->P, r, &x0, &z0, &x1, &z1); if (lx < x0 || lx > x1 || lz < z0 || lz > z1) continue; fprintf(stderr, "POKOJ %s %.2f x %.2f, oczy %.2f %.2f, klasa %d\n", PN[F->P.r[r].type], x1 - x0, z1 - z0, lx - x0, lz - z0, F->kl);
        for (int i = 0; i < F->nit; i++) if (F->it[i].room == r) { const LokIt *q = &F->it[i]; const float *m = q->md >= 0 ? model_bb(q->md) : NULL; fprintf(stderr, "  rzecz %d md %d  %.2f %.2f %.2f obrot %.2f skala %.2f  %.2f x %.2f\n", i, q->md, q->x - x0, q->y - F->P.y, q->z - z0, q->yaw, q->s, m ? m[2] - m[0] : 0, m ? m[3] - m[1] : 0); }
        for (int i = 0; i < F->P.nb; i++) if (F->P.b[i].room == r) { const KxhoBox *q = &F->P.b[i]; fprintf(stderr, "  pole %.2f..%.2f %.2f..%.2f h %.2f strefa %d\n", q->x0 - x0, q->x1 - x0, q->z0 - z0, q->z1 - z0, q->h, q->zone); } } } return; }
  if (!strcmp(a, "oko")) { /* gracz w punkcie planu najbliższego domu: piętro:x:z, obrót:pochylenie (układ planu, 0 = ku frontowi) */
    int f = 0, k = -1; float lx = 0, lz = 0, ya = 0, po = 0, bd = 1e9f; sscanf(b, "%d:%f:%f", &f, &lx, &lz); sscanf(c, "%f:%f", &ya, &po); for (int i = 0; i < NDOM; i++) if (Lk.dom[i].on) { float d = Lk.in == i ? -1 : dom_dist(lok_b(&Lk.dom[i]), W.px, W.pz); if (d < bd) { bd = d; k = i; } } if (k < 0) return; Dom *D = &Lk.dom[k]; if (f >= D->nfl) f = D->nfl - 1;
    for (int i = 0; i < 40; i++) { D->want |= 1u << f; praca(50); } float x, z; lok_wsp(D, lx, lz, &x, &z); W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = lok_b(D)->y + lok_fy(D, f); W.yaw = lok_b(D)->yaw + ya; W.pitch = po; W.vx = W.vz = W.jumpY = 0; gdzie(); return; }
  if (!strcmp(a, "patrz")) { W.yaw += (float)atof(b); W.pitch = (float)atof(c); return; }
  if (!strcmp(a, "style")) { for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D) for (int k = 0; k < Lk.pie[i]->nst; k++) { KxhoStyle *s = &Lk.pie[i]->st[k]; fprintf(stderr, "styl %d/%d: sciana %d %08x boazeria %d %08x podloga %d %08x uv %.2f\n", i, k, s->wall, s->wallC, s->wain, s->wainC, s->floor, s->floorC, s->fuv); } return; }
  if (!strcmp(a, "reset")) { lok_reset(); return; } if (!strcmp(a, "ludzie")) { lok_ludzie_debug(); return; }
  if (!strcmp(a, "kup")) { int k; Pietro *F = lok_drzwi_teraz(&k); if (F) { lok_dom_daj(F, k, atoi(b)); lok_zamki(F); } else fprintf(stderr, "BŁĄD: nie ma drzwi\n"); return; } if (!strcmp(a, "co")) { const char *p = lok_prompt(); fprintf(stderr, "podpowiedz: %s\n", p ? p : "-"); return; }
  if (!strcmp(a, "do")) { int lok_do(const char *, int, int); int t = -1, num = c && *c >= '0' && *c <= '9'; if (!num && c) for (int i = 0; i < (int)(sizeof PN / sizeof *PN); i++) if (PN[i] && !strcmp(PN[i], c)) t = i; lok_do(b, num ? atoi(c) : 0, t); return; }
  if (!strcmp(a, "sync")) { lok_sync(W.px, W.pz); return; }
  if (!strcmp(a, "koszt")) { long A = 0, Bb = 0, C = 0; for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; long f = 0, l = 0; int nv = 0; for (int r = 0; r < F->P.nr; r++) { if (!F->vis[r]) continue; nv++;  f += F->meb[r].full; l += F->meb[r].low; }
      { long m1 = 0, m2 = 0; for (int r = 0; r <= F->P.nr; r++) if (r == F->P.nr || F->vis[r]) { m1 += F->mk[r + 1] - F->mk[r]; m2 += F->mk2[r + 1] - F->mk2[r]; } fprintf(stderr, "  widoczne sciany: grube %ld, cienkie %ld trojkatow; wspolne %d; klosz %d drzwi/szyby %d\n", m1 / 3, m2 / 3, (F->mk[F->P.nr + 1] - F->mk[F->P.nr]) / 3, F->klosz.full / 3, F->szyb.n / 3); }
      fprintf(stderr, "koszt: slot %d dom %d prog %d pietro %d odl %.1f pokoi %d (widac %d) skorupa %d (%d, %d) szklo %d meble %ld / %ld\n", i, F->D->b, F->D->prog, F->f, F->D->dist, F->P.nr, nv, F->shell.n / 3, F->shell.nmid / 3, F->shell.nbig / 3, F->glass.n / 3, f / 3, l / 3); A += F->shell.n / 3; Bb += f / 3; C += l / 3; } fprintf(stderr, "koszt razem: skorupy %ld, meble %ld / %ld\n", A, Bb, C); return; }
  if (!strcmp(a, "warsztat")) { rk_stan(); return; }
  if (!strcmp(a, "stan")) { for (int k = 0; k < NDOM; k++) if (Lk.dom[k].on) { Dom *D = &Lk.dom[k]; fprintf(stderr, "dom %d: budynek %d styl %d (%.2f %.2f kat %.3f) prog %d pietra %d (%.1f x %.1f) want %x mask %x sent %x face %x, otwory %d, kl %d\n", k, D->b, lok_b(D)->style, lok_b(D)->cx, lok_b(D)->cz, lok_b(D)->yaw, D->prog, D->nfl, lok_b(D)->fw, lok_b(D)->fd, D->want, D->mask, D->sent, D->face, D->nop, lok_b(D)->kl); } { Pietro *F = NULL; int k = drzwi_blisko(&F); float g = -99; lok_ground(W.px, W.gy, W.pz, &g); float x = W.px, z = W.pz; int r = lok_resolve(&x, &z, W.gy, 0.19f); fprintf(stderr, "gracz %.2f %.3f %.2f: drzwi %d (stan %d), podloga %.3f, sciana %d (%.3f %.3f), bryla %d\n", W.px, W.gy, W.pz, k, lok_door(), g, r, x - W.px, z - W.pz, kxc_overlap(city_coll(), W.px, W.pz, 0.2f, KXC_SOLID | KXC_INSIDE)); if (k >= 0) { const KxhoHole *o = &F->P.o[k]; fprintf(stderr, "  otwor %d strona %d %.2f..%.2f p %.2f dep %.2f kat %.2f\n", k, o->side, o->a, o->b, o->p, o->dep, F->ang[k]); } }
    fprintf(stderr, "gracz: dom %d pietro %d, ksztalty %d\n", Lk.in, Lk.inf, Lk.lv ? kxlv_count(Lk.lv) : 0); return; }
  if (!strcmp(a, "plan") || !strcmp(a, "plany")) { plany(!strcmp(a, "plan") ? atoi(b) : -1, atoi(c)); return; }
  if (!strcmp(a, "teren")) {
    int h[16] = {0}; for (int i = 0; i < G->nb; i++) { const CBld *q = &G->b[i]; float s = sinf(q->yaw), c = cosf(q->yaw), w = -9; for (int u = -4; u <= 4; u++) for (int v = -4; v <= 4; v++) { float lx = u * q->fw * 0.12f, lz = v * q->fd * 0.12f, d = mi_terrain(q->cx + lx * c + lz * s, q->cz - lx * s + lz * c) - q->y; if (d > w) w = d; } int k = (int)floorf(w / 0.05f + 0.5f) + 5; h[k < 0 ? 0 : k > 15 ? 15 : k]++; }
    for (int k = 0; k < 16; k++) fprintf(stderr, "teren %.2f: %d\n", (k - 5) * 0.05f, h[k]);
  }
  if (!strcmp(a, "glebia")) {
    static BldOpen v[BLD_NOPEN]; static int H[64][5][10];
    for (int i = 0; i < G->nb; i++) { const CBld *q = &G->b[i]; int n = bld_open_scan(i, v, BLD_NOPEN); for (int k = 0; k < n; k++) { float o = v[k].side < 2 ? q->fd * 0.5f : q->fw * 0.5f, d = (v[k].side & 1 ? v[k].p : -v[k].p) - o; int g = (int)floorf(d / 0.1f + 0.5f) + 6; H[q->style][v[k].kind][g < 0 ? 0 : g > 9 ? 9 : g]++; } }
    for (int s = 0; s < 64; s++) for (int k = 0; k < 5; k++) { int t = 0; for (int g = 0; g < 10; g++) t += H[s][k][g]; if (!t) continue; fprintf(stderr, "styl %d rodzaj %d:", s, k); for (int g = 0; g < 10; g++) fprintf(stderr, " %d", H[s][k][g]); fprintf(stderr, "\n"); }
  }
  if (!strcmp(a, "styki")) { /* domy, które wchodzą jeden w drugi */
    int n = 0; for (int i = 0; i < G->nb; i++) for (int j = i + 1; j < G->nb; j++) { const CBld *p = &G->b[i], *q = &G->b[j]; float dx = q->cx - p->cx, dz = q->cz - p->cz, R = (hypotf(p->fw, p->fd) + hypotf(q->fw, q->fd)) * 0.5f; if (dx * dx + dz * dz > R * R) continue;
      float best = 1e9f; for (int e = 0; e < 4; e++) { const CBld *u = e < 2 ? p : q; float ya = u->yaw + (e & 1 ? PI_F * 0.5f : 0), ax = cosf(ya), az = -sinf(ya), d = fabsf(dx * ax + dz * az), r = 0; for (int w = 0; w < 2; w++) { const CBld *v = w ? q : p; r += fabsf(cosf(v->yaw) * ax - sinf(v->yaw) * az) * v->fw * 0.5f + fabsf(sinf(v->yaw) * ax + cosf(v->yaw) * az) * v->fd * 0.5f; } if (r - d < best) best = r - d; }
      if (best > 0.02f) { if (n++ < 40) fprintf(stderr, "styk %d(%d) i %d(%d) glebokosc %.2f przy %.0f %.0f\n", i, p->style, j, q->style, best, p->cx, p->cz); } }
    fprintf(stderr, "styki: %d\n", n); return; }
  if (!strcmp(a, "otwory")) {
    static BldOpen v[BLD_NOPEN]; double t0 = kx_time_now(), worst = 0; int mx = 0; static int cnt[64][5], nb[64];
    for (int i = 0; i < G->nb; i++) { double t = kx_time_now(); int n = bld_open_scan(i, v, BLD_NOPEN); t = kx_time_now() - t; if (t > worst) worst = t; if (n > mx) mx = n; nb[G->b[i].style]++; for (int k = 0; k < n; k++) cnt[G->b[i].style][v[k].kind]++; }
    fprintf(stderr, "otwory: %d domow w %.0f ms, najgorszy %.2f ms, najwiecej %d\n", G->nb, (kx_time_now() - t0) * 1000, worst * 1000, mx);
    for (int s = 0; s < 64; s++) if (nb[s]) fprintf(stderr, "styl %d: %d, okna %.1f witryny %.1f drzwi %.1f matowe %.1f bramy %.1f\n", s, nb[s], cnt[s][0] / (float)nb[s], cnt[s][1] / (float)nb[s], cnt[s][2] / (float)nb[s], cnt[s][3] / (float)nb[s], cnt[s][4] / (float)nb[s]);
  }
}
