/* Wnętrza domów — układ pokoi. Każdy dom dostaje program ze swojego rodzaju (kamienica z mieszkaniami, dom rodzinny, sklepy, biura, hala), a pokoje
 * dopasowują się do okien i drzwi, które ma już elewacja. Wszystko wynika z numeru domu, więc przy następnej wizycie jest tak samo. */
#include "lokale_int.h"

enum { SW = 58 }; /* schody: szerokość w setnych */
static float fmid(float a, float b) { return (a + b) * 0.5f; }
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- program */
static const u8 PROG[64] = {
  [BS_TENEMENT] = PR_KAMIENICA, [BS_TWOFLAT] = PR_KAMIENICA, [BS_COURT] = PR_KAMIENICA, [BS_BUNGALOW] = PR_PARTER, [BS_COTTAGE] = PR_PARTER, [BS_CABIN] = PR_PARTER, [BS_FARMHOUSE] = PR_PARTER,
  [BS_HOUSE] = PR_DOM, [BS_ROWHOUSE] = PR_DOM, [BS_MANSION] = PR_DOM, [BS_VILLA] = PR_DOM, [BS_COMMERCIAL] = PR_SKLEPY, [BS_DINER] = PR_SKLEPY, [BS_GAS] = PR_SKLEPY,
  [BS_OFFICE] = PR_BIURO, [BS_DECO] = PR_BIURO, [BS_SKY] = PR_BIURO, [BS_HOTEL] = PR_HOTEL, [BS_CIVIC] = PR_URZAD, [BS_POLICE] = PR_POLICJA, [BS_HOSPITAL] = PR_SZPITAL, [BS_SCHOOL] = PR_SZKOLA, [BS_BANK] = PR_BANK,
  [BS_WAREHOUSE] = PR_HALA, [BS_FACTORY] = PR_HALA, [BS_SHED] = PR_HALA, [BS_GARAGE] = PR_HALA, [BS_SHOWROOM] = PR_HALA, [BS_BARN] = PR_HALA, [BS_BOATHOUSE] = PR_HALA, [BS_CHURCH] = PR_HALA, [BS_CHAPEL] = PR_HALA,
  [BS_MARKET] = PR_HALA, [BS_THEATRE] = PR_HALA, [BS_GLASSHOUSE] = PR_HALA, [BS_DEPOT] = PR_HALA,
};
float lok_fy(const Dom *D, int f) {
  if (!f) { float y = D->dop >= 0 ? D->op[D->dop].y0 : 0.105f; return y < 0.02f ? 0.02f : y; }
  return (lok_b(D)->style == BS_DECO ? 0.75f : 0) + f * FLO + 0.02f;
}
/* płaszczyzna ściany na danym piętrze, liczona od środka na zewnątrz */
static float edge(const Dom *D, int sd, float ya, float yb) {
  const CBld *b = lok_b(D); float e = (sd < 2 ? b->fd : b->fw) * 0.5f, sg = sd & 1 ? 1.0f : -1.0f, q[64]; int n = 0;
  if (sd == KXHO_FRONT && D->dop >= 0 && (b->style == BS_COURT || b->style == BS_VILLA || b->style == BS_BUNGALOW)) { float p = D->op[D->dop].p + 0.12f; return p < e - 0.3f ? p : e; }
  if (b->style == BS_COURT) return e; /* okna na dziedziniec leżą w środku obrysu */
  if (b->style == BS_VILLA && sd >= 2) { ya = FLO; yb = 99; } /* parter zasłaniają skrzydła */
  for (int i = 0; i < D->nop && n < 64; i++) { const BldOpen *o = &D->op[i]; float m = (o->y0 + o->y1) * 0.5f; if (o->side != sd || m < ya || m > yb || o->kind == BO_FROST) continue; q[n++] = o->p * sg; }
  if (!n) return b->style == BS_VILLA && sd >= 2 ? b->fw * 0.36f : e;
  for (int i = 1; i < n; i++) { float v = q[i]; int j = i; for (; j > 0 && q[j - 1] > v; j--) q[j] = q[j - 1]; q[j] = v; }
  float m = q[n / 2]; return m < e - 0.45f ? m : e;
}
void lok_program(Dom *D) {
  const CBld *b = lok_b(D); D->h = lok_h(0x51u + (unsigned)D->b * 7919u, (unsigned)b->seed); D->nunit = D->nblok = 0; D->dop = -1; D->dx = 0; D->hh = bld_height(b); D->prog = PROG[b->style & 63]; D->nfl = 1; D->zamek = 0;
  float best = 1e9f; for (int i = 0; i < D->nop; i++) { const BldOpen *o = &D->op[i]; if (o->side != 1 || o->kind != BO_DOOR || o->y0 > 0.4f) continue; float m = fabsf((o->a + o->b) * 0.5f); if (m < best) { best = m; D->dop = i; D->dx = (o->a + o->b) * 0.5f; } }
  int gate = 0; for (int i = 0; i < D->nop; i++) gate |= D->op[i].kind == BO_GATE && D->op[i].side == 1;
  if (D->dop < 0 && !(gate && D->prog == PR_HALA)) { D->prog = PR_NIC; return; }
  if (D->prog == PR_SKLEPY || D->prog == PR_BIURO) { D->nunit = bld_units(D->b, D->unit); if (D->nunit && D->prog == PR_BIURO) D->prog = PR_SKLEPY; }
  if (D->prog == PR_SKLEPY && !D->nunit) { D->unit[0] = (BldUnit){-b->fw * 0.5f, b->fw * 0.5f, D->dx, b->style == BS_DINER ? 20 : b->style == BS_GAS ? 60 : 1}; D->nunit = 1; }
  int fl = b->floors < 1 ? 1 : b->floors;
  switch (D->prog) {
    case PR_PARTER: D->nfl = b->style != BS_BUNGALOW && D->hh > 2.2f ? 2 : 1; if (D->nfl > 1) D->prog = PR_DOM; break;
    case PR_DOM: case PR_KAMIENICA: D->nfl = fl; break;
    case PR_BIURO: D->nfl = b->style == BS_DECO ? (int)(fl * 0.5f) - 1 : b->style == BS_SKY ? (int)(fl * 0.62f) - 1 : fl; break;
    case PR_HOTEL: case PR_SZPITAL: case PR_SZKOLA: case PR_URZAD: case PR_POLICJA: D->nfl = fl; break;
    default: break;
  }
  if (D->nfl > LF) D->nfl = LF; if (D->nfl < 1) D->nfl = 1;
  if (b->style == BS_VILLA && D->nfl > 1) { int up = 0; for (int i = 0; i < D->nop; i++) up |= D->op[i].side == 1 && D->op[i].y0 > FLO; if (!up) D->nfl = 1; }
}

/* ---------------------------------------------------------------- pokoje */
static int pokoj(Pietro *F, float x0, float z0, float x1, float z1, int typ, int flat) { int r = kxho_room(&F->P, x0, z0, x1, z1, typ); if (r >= 0) { F->flat[r] = (u8)flat; F->towar[r] = 0; F->sign[r] = -1; } return r; }
static int drz(Pietro *F, int a, int b, float at, float w, int kind, float open) { /* open: jaka część takich drzwi stoi otworem */
  int k = kxho_door(&F->P, a, b, at, w, 1.08f, kind); if (k < 0) return k; unsigned h = lok_h(F->h, (unsigned)k * 31 + 5);
  F->opk[k] = -1; F->wej[k] = 0; F->tgt[k] = F->ang[k] = kind == KXHO_DOOR && (h & 1023) < open * 1023 ? 1.45f + (h >> 12 & 7) * 0.02f : 0; F->klucz[k] = 0; F->kier[k] = (h >> 16 & 1) ? 1 : -1; return k;
}
typedef struct { u8 t; float d; } Seg; /* pokój w szeregu: rodzaj i pożądana głębokość */
/* szereg pokoi wzdłuż korytarza, od frontu (zt) do tyłu (zb); zwraca ich liczbę */
static int szereg(Pietro *F, float xa, float xb, float zt, float zb, const Seg *s, int n, int flat, int *out) {
  float L = zt - zb, sum = 0; int k = 0; if (L < 0.5f || xb - xa < 0.9f) return 0;
  while (k < n && (k == 0 || sum + s[k].d * 0.62f <= L)) sum += s[k++].d;
  float z = zt, sc = L / sum; for (int i = 0; i < k; i++) { float e = i == k - 1 ? zb : kxho_cut(&F->P, 0, z - s[i].d * sc, fmaxf(zb + 0.8f, z - s[i].d * sc - 0.5f), fminf(z - 0.9f, z - s[i].d * sc + 0.5f)); out[i] = pokoj(F, xa, e, xb, z, s[i].t, flat); z = e; }
  return k;
}
static void okna(Dom *D, Pietro *F, int f, float top) { /* otwory elewacji tego piętra, które leżą na obrysie */
  KxhoPlan *P = &F->P; float ya = P->y - 0.1f, yb = P->y + top; const CBld *b = lok_b(D);
  for (int i = 0; i < D->nop; i++) {
    const BldOpen *o = &D->op[i]; float m = fmid(o->y0, o->y1); if (m < ya || m > yb) continue;
    float E = o->side == 0 ? P->z0 : o->side == 1 ? P->z1 : o->side == 2 ? P->x0 : P->x1, dep = (o->side & 1 ? o->p - E : E - o->p); if (dep < -0.40f || dep > (o->kind == BO_DOOR ? 0.95f : 0.62f)) continue;
    if (o->kind == BO_DOOR && f) continue;
    if (b->style == BS_VILLA && !f && o->side >= 2) { float z = fmid(o->a, o->b) / b->fd + 0.5f; if (z > 0.13f) continue; }
    static const u8 K[5] = {KXHO_WIN, KXHO_SHOP, KXHO_DOOR, KXHO_FROST, KXHO_GATE};
    if (o->kind != BO_DOOR) { int nad = 0; for (int q = 0; q < D->nop && !nad; q++) { const BldOpen *u = &D->op[q]; if (q == i || u->side != o->side || u->b <= o->a + 0.02f || u->a >= o->b - 0.02f || u->y1 <= o->y0 + 0.05f || u->y0 >= o->y1 - 0.05f || u->y0 < ya - 0.4f) continue; float du = o->side & 1 ? u->p - E : E - u->p; nad = u->kind != BO_FROST && fabsf(du) < fabsf(dep) - 0.05f && du > -0.4f; } if (nad) continue; } /* wykusz przed zwykłym oknem */
    int k = kxho_open(P, o->side, o->a, o->b, o->y0, o->y1, K[o->kind], dep); if (k < 0) continue;
    F->opk[k] = (short)i; F->ang[k] = F->tgt[k] = 0; F->wej[k] = 0; F->klucz[k] = (u8)(o->kind == BO_DOOR && D->zamek); F->kier[k] = 1;
  }
}
static void lampy(Pietro *F, int r) { /* lampy pod sufitem: im większy pokój, tym więcej */
  KxhoPlan *P = &F->P; const KxhoRoom *R = &P->r[r]; int t = R->type; if (t == PK_NIC) return; float w = R->x1 - R->x0, d = R->z1 - R->z0; int nx = (int)ceilf(w / 3.6f), nz = (int)ceilf(d / 3.6f); if (nx > 5) nx = 5; if (nz > 6) nz = 6;
  int zimne = t == PK_LAZIENKA || t == PK_WC || t == PK_CHORYCH || t == PK_ZABIEGOWY || t == PK_KLASA || t == PK_FRYZJER, bogato = F->kl >= 3;
  float k = t == PK_KORYTARZ || t == PK_KLATKA ? 0.50f : t == PK_SPIZARNIA || t == PK_ZAPLECZE ? 0.55f : t == PK_BAR || t == PK_BILARD ? 0.62f : t == PK_NAWA || t == PK_WIDOWNIA ? 0.60f : bogato ? 0.95f : 0.80f; if (R->h > 1.9f) k *= 1.0f + fminf(R->h - 1.9f, 2.4f) * 0.85f; /* z wysoka: mocniejsze oprawy */
  for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) kxho_lamp(P, r, R->x0 + w * (i + 0.5f) / nx, P->y + R->h - (R->h > 1.9f ? 0.7f : 0.34f), R->z0 + d * (j + 0.5f) / nz, k * 1.0f, k * (zimne ? 0.92f : 0.76f), k * (zimne ? 0.78f : 0.47f));
}

/* ---------------------------------------------------------------- domy i biura: trzon ze schodami, korytarz, pokoje po bokach */
static void rdzen(Dom *D, Pietro *F, int f) {
  KxhoPlan *P = &F->P; const float x0 = P->x0, x1 = P->x1, z0 = P->z0, z1 = P->z1, W = x1 - x0; unsigned h = D->h; int pr = D->prog, biuro = pr >= PR_BIURO, bogaty = F->kl >= 3;
  float pw = biuro ? 1.05f : 0.80f, sw = biuro ? 0.72f : SW * 0.01f, run = 2.40f, cw = biuro ? 1.0f : 0.74f;
  float band = biuro ? cl((z1 - z0) * 0.30f, 3.0f, 4.4f) : 0, zf = z1 - band, zs = zf - (biuro ? 0.80f : 0.62f), zl = zs - run, zc = zl - (biuro ? 0.80f : 0.60f);
  float dx = biuro ? cl(D->dx, x0 + 3.0f, x1 - 3.0f) : D->dx; int prawo = dx > 0.4f ? 0 : dx < -0.4f ? 1 : (int)(h >> 3 & 1); /* schody od strony środka domu */
  float hx0 = dx - pw * 0.5f, hx1 = dx + pw * 0.5f, sx0; if (prawo) hx1 += sw; else hx0 -= sw;
  if (hx0 - x0 < 1.5f) hx0 = x0; if (x1 - hx1 < 1.5f) hx1 = x1; sx0 = prawo ? hx1 - sw : hx0; int hasUp = f + 1 < D->nfl, hasDn = f > 0; if (D->nfl == 1) { if (prawo) hx1 = fmaxf(hx1 - sw, dx + pw * 0.5f); else hx0 = fminf(hx0 + sw, dx - pw * 0.5f); }
  if (zc < z0 + 1.6f) zc = z0 + 1.6f;
  int dwa = pr == PR_KAMIENICA && W >= 7.0f && fabsf(D->dx) < 0.6f;
  int fl = pr == PR_KAMIENICA ? f * (dwa ? 2 : 1) + 1 : 0;
  /* front: hol wejściowy biurowca, wyżej duży pokój od ulicy */
  int lob = -1; if (biuro) {
    static const u8 LT[] = {[PR_BIURO] = PK_LOBBY, [PR_HOTEL] = PK_RECEPCJA, [PR_URZAD] = PK_POCZEKALNIA, [PR_POLICJA] = PK_KOMISARIAT, [PR_SZPITAL] = PK_POCZEKALNIA, [PR_SZKOLA] = PK_LOBBY, [PR_BANK] = PK_BANK};
    static const u8 UT[] = {[PR_BIURO] = PK_BIURO, [PR_HOTEL] = PK_HOTELOWY, [PR_URZAD] = PK_BIURO, [PR_POLICJA] = PK_BIURO, [PR_SZPITAL] = PK_CHORYCH, [PR_SZKOLA] = PK_KLASA, [PR_BANK] = PK_BIURO};
    if (!f) { float a = x0, b = x1; if (W > 11) { a = kxho_cut(P, 1, dx - 4.2f, x0 + 2, dx - 2.6f); b = kxho_cut(P, 1, dx + 4.2f, dx + 2.6f, x1 - 2); } lob = pokoj(F, a, zf, b, z1, LT[pr], 0); if (a > x0 + 0.5f) { int q = pokoj(F, x0, zf, a, z1, UT[pr] == PK_HOTELOWY ? PK_GABINET : UT[pr], 0); drz(F, q, lob, 0.4f, 0.46f, KXHO_DOOR, 0.6f); } if (b < x1 - 0.5f) { int q = pokoj(F, b, zf, x1, z1, UT[pr] == PK_HOTELOWY ? PK_BAR : UT[pr], 0); drz(F, q, lob, 0.4f, 0.46f, KXHO_DOOR, 0.6f); } }
    else if (W > 7 && (pr == PR_HOTEL || pr == PR_SZPITAL || pr == PR_SZKOLA)) { /* korytarz wzdłuż i pokoje od ulicy */
      float q = pr == PR_HOTEL ? 3.0f : pr == PR_SZPITAL ? 4.6f : 5.2f, zz = zf + 1.0f, a = x0; int n = (int)(W / q + 0.5f); if (n < 2) n = 2; if (n > 9) n = 9; lob = pokoj(F, x0, zf, x1, zz, PK_KORYTARZ, 0);
      for (int i = 0; i < n; i++) { float e = x0 + W * (i + 1) / n; e = i == n - 1 ? x1 : kxho_cut(P, 1, e, fmaxf(a + 1.6f, e - 0.7f), fminf(x1 - 1.6f, e + 0.7f)); int k = pokoj(F, a, zz, e, z1, UT[pr], 0); drz(F, lob, k, i & 1 ? 0.2f : 0.8f, 0.46f, KXHO_DOOR, 0.5f); a = e; } }
    else { float c = kxho_cut(P, 1, dx, dx - 0.4f, dx + 0.4f); int a = -1, b = -1; if (W > 6) { a = pokoj(F, x0, zf, c, z1, UT[pr], 0); b = pokoj(F, c, zf, x1, z1, UT[pr], 0); } else a = pokoj(F, x0, zf, x1, z1, UT[pr], 0); lob = a; (void)b; }
  }
  int core = pokoj(F, hx0, zc, hx1, zf, biuro || pr == PR_KAMIENICA ? PK_KLATKA : PK_HOL, 0);
  if (biuro) { if (!f || P->r[lob].type == PK_KORYTARZ) drz(F, lob, core, 0.5f, pw * 0.9f, KXHO_ARCH, 1); else for (int r = 0; r < core; r++) drz(F, core, r, prawo ? 0.18f : 0.82f, 0.46f, KXHO_DOOR, 0.5f); }
  /* schody: biegi jeden nad drugim */
  float vz0 = zl, vz1 = zs - run * 0.26f;
  if (hasUp) { F->sch[F->nsch++] = (LokSch){sx0, zl, sx0 + sw, zs, lok_fy(D, f + 1) - P->y, 3, (prawo ? 1 : 2) | 4 | (f ? 0 : 8), f ? 1 : 2}; kxho_block(P, core, sx0, zl, sx0 + sw, zs, 1.4f, 0); kxho_block(P, core, sx0 - 0.02f, zs, sx0 + sw + 0.02f, zf, 9, 1); }
  if (hasDn) kxho_block(P, core, sx0, vz0, sx0 + sw, vz1, 1.4f, 1);
  if (D->nfl > 1) { kxho_block(P, core, hx0, zc, hx1, zl, 9, 1); float a = prawo ? hx0 : sx0 + sw, b = prawo ? sx0 : hx1; if (b - a < 1.3f) kxho_block(P, core, a, zc, b, zf, 9, 1); }
  if (hasUp) kxho_void(P, sx0, vz0, sx0 + sw, vz1, 0, 1); if (hasDn) kxho_void(P, sx0, vz0, sx0 + sw, vz1, 1, 0);
  if (hasDn && !hasUp) { float sx = prawo ? sx0 : sx0 + sw; F->por[F->npor].x0 = F->por[F->npor].x1 = sx; F->por[F->npor].z0 = vz0; F->por[F->npor++].z1 = vz1; F->por[F->npor].x0 = sx0; F->por[F->npor].x1 = sx0 + sw; F->por[F->npor].z0 = F->por[F->npor].z1 = vz1; F->npor++; }
  /* listy pokoi: L i P od frontu do tyłu */
  Seg A[8], B[8]; int na = 0, nb = 0, fl_ = PK_SALON, fr = PK_SYPIALNIA; float kuch = 2.3f;
#define AA(t, d) A[na++] = (Seg){t, d}
#define BB(t, d) B[nb++] = (Seg){t, d}
  switch (pr) {
    case PR_KAMIENICA: AA(PK_JADALNIA, 2.7f); AA(PK_SYPIALNIA, 2.7f); BB(PK_LAZIENKA, 1.35f); BB(PK_SYPIALNIA, 2.8f); BB(PK_DZIECI, 2.7f); BB(PK_SPIZARNIA, 1.5f); break;
    case PR_DOM: if (!f) { fr = bogaty ? PK_GABINET : PK_JADALNIA; AA(bogaty ? PK_JADALNIA : PK_SALON, 3.1f); BB(PK_LAZIENKA, 1.4f); BB(bogaty ? PK_GABINET : PK_SPIZARNIA, 2.2f); BB(PK_SYPIALNIA, 2.8f); kuch = 2.7f; } else { fl_ = PK_SYPIALNIA; fr = f > 1 ? PK_DZIECI : PK_SYPIALNIA; AA(PK_DZIECI, 2.8f); AA(PK_SYPIALNIA, 2.9f); AA(PK_GABINET, 2.6f); BB(PK_LAZIENKA, 1.6f); BB(PK_SYPIALNIA, 2.9f); BB(PK_GABINET, 2.6f); kuch = 0; } break;
    case PR_HOTEL: fl_ = fr = PK_HOTELOWY; for (int i = 0; i < 7; i++) { AA(PK_HOTELOWY, 2.6f); if (i == 1) BB(PK_WC, 1.5f); BB(PK_HOTELOWY, 2.6f); } kuch = 0; if (!f) { fl_ = PK_RESTAURACJA; fr = PK_BIURO; na = nb = 0; AA(PK_KUCHNIA, 3.0f); AA(PK_ZAPLECZE, 2.6f); BB(PK_WC, 1.6f); BB(PK_GABINET, 2.6f); BB(PK_ZAPLECZE, 3.0f); } break;
    case PR_SZPITAL: fl_ = PK_CHORYCH; fr = PK_ZABIEGOWY; for (int i = 0; i < 4; i++) { AA(PK_CHORYCH, 4.0f); BB(i ? PK_CHORYCH : PK_ZABIEGOWY, 3.6f); if (!i) BB(PK_WC, 1.6f); } kuch = 0; break;
    case PR_SZKOLA: fl_ = fr = PK_KLASA; for (int i = 0; i < 4; i++) { AA(PK_KLASA, 4.2f); if (!i) BB(PK_WC, 1.8f); BB(PK_KLASA, 4.2f); } kuch = 0; break;
    case PR_POLICJA: fl_ = f ? PK_BIURO : PK_CELA; fr = f ? PK_GABINET : PK_ARCHIWUM; AA(f ? PK_BIURO : PK_CELA, 2.8f); AA(PK_ARCHIWUM, 2.6f); BB(PK_WC, 1.5f); BB(PK_GABINET, 2.8f); BB(PK_BIURO, 3.0f); kuch = 0; break;
    case PR_BANK: fl_ = PK_GABINET; fr = PK_BIURO; AA(PK_SKARBIEC, 3.4f); AA(PK_ARCHIWUM, 3); BB(PK_WC, 1.5f); BB(PK_BIURO, 3.4f); kuch = 0; break;
    default: fl_ = fr = PK_BIURO; for (int i = 0; i < 6; i++) { AA(i == 2 ? PK_ARCHIWUM : i & 1 ? PK_GABINET : PK_BIURO, i & 1 ? 2.6f : 3.4f); if (!i) BB(PK_WC, 1.6f); BB(i & 1 ? PK_GABINET : PK_BIURO, i & 1 ? 2.6f : 3.4f); } kuch = 0; break;
  }
#undef AA
#undef BB
  int maFront = zf - zc > 1.2f;
  if (dwa) { /* dwa mieszkania na piętrze, lustrzane */
    float m = fmid(hx0, hx1), c0 = hx0, c1 = hx1, zt = zc - 0.72f; if (hx0 <= x0 + 0.1f || hx1 >= x1 - 0.1f) { m = fmid(x0, x1); c0 = m - 0.7f; c1 = m + 0.7f; }
    for (int s = 0; s < 2; s++) {
      float xa = s ? c1 : x0, xb = s ? x1 : c0, ka = s ? m : x0, kb = s ? x1 : m, zk = fminf(kxho_cut(P, 0, z0 + kuch, z0 + 1.9f, z0 + 3.0f), zt);
      int sal = pokoj(F, s ? hx1 : x0, zt, s ? x1 : hx0, zf, PK_SALON, fl + s), kor = pokoj(F, s ? m : c0, zk, s ? c1 : m, zc, PK_KORYTARZ, fl + s), kc = pokoj(F, ka, z0, kb, zk, PK_KUCHNIA, fl + s), r[8];
      Seg C[4] = {{PK_JADALNIA, 2.6f}, {PK_LAZIENKA, 1.35f}, {PK_SYPIALNIA, 2.7f}, {PK_DZIECI, 2.7f}}; if (lok_h(F->h, 40 + s) & 1) C[0].t = PK_SYPIALNIA; int n = szereg(F, xa, xb, zt, zk, C, 4, fl + s, r);
      int w = drz(F, core, kor, 0.5f, 0.46f, KXHO_DOOR, 0); if (w >= 0) F->wej[w] = (u8)(fl + s);
      drz(F, sal, kor, 0.2f, 0.46f, KXHO_DOOR, 0.7f); drz(F, kor, kc, 0.5f, 0.46f, KXHO_DOOR, 0.7f); if (n && C[0].t == PK_JADALNIA) drz(F, sal, r[0], 0.5f, 0.9f, KXHO_ARCH, 1);
      for (int i = 0; i < n; i++) if (drz(F, kor, r[i], 0.5f, 0.44f, KXHO_DOOR, P->r[r[i]].type == PK_LAZIENKA ? 0.25f : 0.55f) < 0 && i) drz(F, r[i - 1], r[i], 0.5f, 0.44f, KXHO_DOOR, 0.6f);
    }
    return;
  }
  /* jedno mieszkanie albo cały dom: korytarz za schodami */
  float mn = biuro ? 2.2f : 1.9f, cx0; int dwie = W >= cw + 2 * mn;
  if (dwie) { float a = hx0, b = hx1 - cw; if (prawo ? 0 : 1) { float t = a; a = b; b = t; } cx0 = a - x0 >= mn && x1 - a - cw >= mn ? a : b - x0 >= mn && x1 - b - cw >= mn ? b : cl(fmid(x0, x1) - cw * 0.5f, x0 + mn, x1 - mn - cw); } else cx0 = D->dx <= 0 ? x0 : x1 - cw;
  float cx1 = cx0 + cw, fx0 = fminf(hx0, cx0), fx1 = fmaxf(hx1, cx1), fd_ = biuro ? 1.0f : 0.80f, zfo = zc - fd_ - z0 < 1.2f ? z0 : zc - fd_, Lt = cx0 < hx0 - 0.01f ? zc : zfo, Rt = cx1 > hx1 + 0.01f ? zc : zfo, zk = kuch > 0 && zfo - z0 > kuch + 0.9f ? kxho_cut(P, 0, z0 + kuch, z0 + 1.9f, z0 + 3.2f) : z0;
  int foy = pokoj(F, fx0, zfo, fx1, zc, PK_KORYTARZ, fl), cor = zfo - zk > 0.5f ? pokoj(F, cx0, zk, cx1, zfo, PK_KORYTARZ, fl) : -1, kc = -1, ka[8], kb[8], n1 = 0, n2 = 0, L = -1, R = -1;
  if (kuch > 0 && zk > z0 + 0.5f) { /* kuchnia z tyłu zajmuje też koniec korytarza */ if (dwie) kc = pokoj(F, x0, z0, cx1, zk, PK_KUCHNIA, fl); else kc = pokoj(F, x0, z0, x1, zk, PK_KUCHNIA, fl); }
  if (maFront && hx0 - x0 > 1.2f) L = pokoj(F, x0, Lt, hx0, zf, fl_, fl); if (maFront && x1 - hx1 > 1.2f) R = pokoj(F, hx1, Rt, x1, zf, L < 0 && pr != PR_HOTEL ? fl_ : fr, fl);
  if (!dwie && !biuro) { /* jeden szereg: łazienka i sypialnie razem */ nb = 0; B[nb++] = pr == PR_DOM && !f ? (Seg){PK_JADALNIA, 2.7f} : (Seg){PK_SYPIALNIA, 2.7f}; B[nb++] = (Seg){PK_LAZIENKA, 1.35f}; B[nb++] = (Seg){pr == PR_DOM && !f ? PK_GABINET : PK_DZIECI, 2.7f}; B[nb++] = (Seg){PK_SYPIALNIA, 2.7f}; memcpy(A, B, sizeof A); na = nb; }
  if (cx0 - x0 > 0.9f) n1 = szereg(F, x0, cx0, Lt, kc >= 0 ? zk : z0, A, na, fl, ka); if (x1 - cx1 > 0.9f) n2 = szereg(F, cx1, x1, Rt, kc >= 0 && !dwie ? zk : z0, B, nb, fl, kb);
  int w = drz(F, core, foy, prawo ? 0.1f : 0.9f, pr == PR_KAMIENICA ? 0.46f : biuro ? 0.9f : 0.62f, pr == PR_KAMIENICA ? KXHO_DOOR : KXHO_ARCH, 0); if (w >= 0 && pr == PR_KAMIENICA) F->wej[w] = (u8)fl;
  if (cor >= 0) drz(F, foy, cor, 0.5f, 9, KXHO_ARCH, 1); int kr = cor >= 0 ? cor : foy;
  if (L >= 0) { if (pr == PR_DOM && !f && prawo) drz(F, core, L, 0.75f, 0.9f, KXHO_ARCH, 1); if (drz(F, foy, L, 0.5f, 0.46f, KXHO_DOOR, 0.6f) < 0) drz(F, core, L, 0.1f, 0.46f, KXHO_DOOR, 0.6f); }
  if (R >= 0) { if (pr == PR_DOM && !f && !prawo) drz(F, core, R, 0.75f, 0.9f, KXHO_ARCH, 1); if (drz(F, foy, R, 0.5f, 0.46f, KXHO_DOOR, 0.6f) < 0) drz(F, core, R, 0.1f, 0.46f, KXHO_DOOR, 0.6f); }
  if (kc >= 0) drz(F, kr, kc, 0.5f, 0.48f, KXHO_DOOR, 0.8f);
  if (kc >= 0 && n1 && P->r[ka[n1 - 1]].type == PK_JADALNIA) drz(F, ka[n1 - 1], kc, 0.5f, 0.46f, KXHO_DOOR, 0.9f);
  if (L >= 0 && n1 && !biuro && fl_ == PK_SALON && (P->r[ka[0]].type == PK_JADALNIA || P->r[ka[0]].type == PK_SALON)) drz(F, L, ka[0], 0.5f, 0.95f, KXHO_ARCH, 1);
  if (L < 0 && R >= 0 && n2 && !biuro && P->r[kb[0]].type == PK_JADALNIA) drz(F, R, kb[0], 0.5f, 0.95f, KXHO_ARCH, 1);
  for (int s = 0; s < 2; s++) { int *k = s ? kb : ka, n = s ? n2 : n1; for (int i = 0; i < n; i++) { float op = P->r[k[i]].type == PK_LAZIENKA || P->r[k[i]].type == PK_WC ? 0.25f : P->r[k[i]].type == PK_HOTELOWY ? 0.12f : 0.55f; if (drz(F, kr, k[i], 0.5f, 0.46f, KXHO_DOOR, op) >= 0 || drz(F, foy, k[i], 0.5f, 0.46f, KXHO_DOOR, op) >= 0) continue; if (i && drz(F, k[i - 1], k[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f) >= 0) continue; if (kc >= 0) drz(F, kc, k[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f); } }
}

/* ---------------------------------------------------------------- domek parterowy: od progu wchodzi się do salonu */
static void parter(Dom *D, Pietro *F) {
  KxhoPlan *P = &F->P; const float x0 = P->x0, x1 = P->x1, z0 = P->z0, z1 = P->z1, W = x1 - x0, Dp = z1 - z0; unsigned h = D->h; float dx = D->dx;
  float zf = kxho_cut(P, 0, z1 - cl(Dp * 0.36f, 2.4f, 3.7f), z1 - 4.0f, z1 - 2.2f), cw = 0.74f; int lewo = dx < -0.3f ? 1 : dx > 0.3f ? 0 : (int)(h >> 5 & 1); /* salon od lewej? */
  int sal, syp = -1; float cut = lewo ? x1 : x0;
  if (W >= 4.8f) { cut = lewo ? kxho_cut(P, 1, x0 + W * 0.58f, fmaxf(dx + 0.42f, x0 + 2.4f), x1 - 1.7f) : kxho_cut(P, 1, x1 - W * 0.58f, x0 + 1.7f, fminf(dx - 0.42f, x1 - 2.4f)); sal = lewo ? pokoj(F, x0, zf, cut, z1, PK_SALON, 1) : pokoj(F, cut, zf, x1, z1, PK_SALON, 1); syp = lewo ? pokoj(F, cut, zf, x1, z1, PK_SYPIALNIA, 1) : pokoj(F, x0, zf, cut, z1, PK_SYPIALNIA, 1); }
  else sal = pokoj(F, x0, zf, x1, z1, PK_SALON, 1);
  if (W < 4.1f || zf - z0 < 2.8f) { /* mały domek: pokoje jeden za drugim */ Seg S_[3] = {{PK_KUCHNIA, 2.6f}, {PK_SYPIALNIA, 2.6f}, {PK_LAZIENKA, 1.4f}}; int r[4]; float m = kxho_cut(P, 1, fmid(x0, x1), x0 + 1.4f, x1 - 1.4f); if (W >= 3.4f) { int k = pokoj(F, x0, z0, m, zf, PK_KUCHNIA, 1), s = pokoj(F, m, z0, x1, zf, PK_SYPIALNIA, 1); drz(F, sal, k, 0.5f, 0.6f, KXHO_ARCH, 1); if (drz(F, sal, s, 0.5f, 0.46f, KXHO_DOOR, 0.6f) < 0) drz(F, k, s, 0.5f, 0.46f, KXHO_DOOR, 0.6f); if (syp >= 0) drz(F, sal, syp, 0.4f, 0.46f, KXHO_DOOR, 0.6f); } else { int n = szereg(F, x0, x1, zf, z0, S_, 3, 1, r), p = sal; for (int i = 0; i < n; i++) { drz(F, p, r[i], 0.7f, 0.46f, KXHO_DOOR, 0.6f); p = r[i]; } } return; }
  float c0 = W >= 4.8f ? lewo ? cut - cw : cut : fmid(x0, x1) - cw * 0.5f, c1 = c0 + cw; c0 = cl(c0, x0 + 1.5f, x1 - 1.5f - cw); c1 = c0 + cw;
  float zk = kxho_cut(P, 0, z0 + 2.5f, z0 + 2.0f, z0 + 3.1f); int kor = zf - zk > 0.6f ? pokoj(F, c0, zk, c1, zf, PK_KORYTARZ, 1) : -1, ku; int a[4], b[4], na, nb;
  ku = pokoj(F, x0, z0, c1, zk, PK_KUCHNIA, 1); Seg A[2] = {{PK_JADALNIA, 2.7f}, {PK_DZIECI, 2.5f}}, B[4] = {{PK_LAZIENKA, 1.35f}, {PK_SYPIALNIA, 2.7f}, {PK_DZIECI, 2.6f}, {PK_SPIZARNIA, 1.5f}}; if (W < 4.8f) { Seg t = B[0]; B[0] = B[1]; B[1] = t; }
  na = szereg(F, x0, c0, zf, zk, A, 2, 1, a); nb = szereg(F, c1, x1, zf, z0, B, 4, 1, b); int kr = kor >= 0 ? kor : sal;
  if (kor >= 0) drz(F, sal, kor, 0.5f, 0.5f, KXHO_ARCH, 1); drz(F, kr, ku, 0.6f, 0.46f, KXHO_DOOR, 0.9f);
  if (syp >= 0 && drz(F, sal, syp, 0.35f, 0.46f, KXHO_DOOR, 0.6f) < 0) drz(F, kr, syp, 0.5f, 0.46f, KXHO_DOOR, 0.6f);
  for (int i = 0; i < na; i++) if (drz(F, kr, a[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f) < 0 && i) drz(F, a[i - 1], a[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f); if (na && P->r[a[0]].type == PK_JADALNIA) drz(F, sal, a[0], 0.4f, 0.8f, KXHO_ARCH, 1); if (na) drz(F, a[na - 1], ku, 0.4f, 0.46f, KXHO_DOOR, 0.8f);
  for (int i = 0; i < nb; i++) if (drz(F, kr, b[i], 0.5f, 0.46f, KXHO_DOOR, P->r[b[i]].type == PK_LAZIENKA ? 0.25f : 0.6f) < 0 && (!i || drz(F, b[i - 1], b[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f) < 0)) drz(F, ku, b[i], 0.5f, 0.46f, KXHO_DOOR, 0.6f);
}

/* ---------------------------------------------------------------- sklepy na parterze */
static const struct { signed char sign; u8 pk, th, gd; } SZ[] = { /* szyld -> sala, wystrój, towar */
  {0, PK_SKLEP, TH_BAKERY, GD_PIEKARNIA}, {1, PK_SKLEP, TH_SHOP, GD_SPOZYWCZE}, {2, PK_FRYZJER, TH_ATELIER, GD_KOSMETYKI}, {3, PK_SKLEP, TH_PAWN, GD_LOMBARD}, {4, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA}, {5, PK_PRALNIA, TH_SHOP, GD_TKANINY},
  {6, PK_SKLEP, TH_TOBACCO, GD_TYTON}, {7, PK_SKLEP, TH_PHARMACY, GD_APTEKA}, {11, PK_ODZIEZ, TH_ATELIER, GD_TKANINY}, {12, PK_SKLEP, TH_SHOP, GD_TKANINY}, {20, PK_BAR, TH_RESTAURANT, GD_BAR}, {21, PK_SKLEP, TH_SHOP, GD_KWIATY}, {22, PK_SKLEP, TH_ATELIER, GD_KSIAZKI},
  {23, PK_SKLEP, TH_PAWN, GD_BIZUTERIA}, {24, PK_SKLEP, TH_ATELIER, GD_BUTY}, {25, PK_SKLEP, TH_SHOP, GD_RADIA}, {31, PK_BILARD, TH_BAR, GD_ALKOHOL}, {38, PK_ODZIEZ, TH_SHOP, GD_KAPELUSZE}, {39, PK_SKLEP, TH_BAKERY, GD_MIESO}, {40, PK_SKLEP, TH_BAKERY, GD_MIESO},
  {41, PK_SKLEP, TH_SHOP, GD_RADIA}, {42, PK_SKLEP, TH_ATELIER, GD_AKTA}, {43, PK_RESTAURACJA, TH_TEA, GD_KOSMETYKI}, {44, PK_SKLEP, TH_SHOP, GD_ZABAWKI}, {45, PK_ODZIEZ, TH_RICH, GD_KAPELUSZE},
  {8, PK_RESTAURACJA, TH_RESTAURANT, GD_BAR}, {9, PK_BAR, TH_BAR, GD_BAR}, {13, PK_RESTAURACJA, TH_TEA, GD_HERBATA}, {14, PK_RESTAURACJA, TH_TEA, GD_HERBATA}, {15, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA}, {28, PK_ZABIEGOWY, TH_HOSPITAL, GD_APTEKA}, {30, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA},
  {SG_STEAK, PK_RESTAURACJA, TH_RICH, GD_BAR}, {SG_CAFE, PK_RESTAURACJA, TH_TEA, GD_HERBATA}, {SG_OYSTER, PK_RESTAURACJA, TH_RICH, GD_BAR}, {SG_CAFETERIA, PK_RESTAURACJA, TH_BAKERY, GD_BAR}, {SG_LUNCH, PK_BAR, TH_RESTAURANT, GD_BAR}, {SG_PIEROGI, PK_RESTAURACJA, TH_RESTAURANT, GD_BAR}, {SG_RISTORANTE, PK_RESTAURACJA, TH_RESTAURANT, GD_BAR},
  {SG_HATS, PK_ODZIEZ, TH_SHOP, GD_KAPELUSZE}, {SG_MENSWEAR, PK_ODZIEZ, TH_ATELIER, GD_TKANINY}, {SG_GOWNS, PK_ODZIEZ, TH_RICH, GD_TKANINY}, {SG_FURS, PK_ODZIEZ, TH_RICH, GD_KAPELUSZE}, {SG_DEPARTMENT, PK_ODZIEZ, TH_RICH, GD_TKANINY}, {SG_DIME, PK_SKLEP, TH_SHOP, GD_ZABAWKI}, {SG_DRUGS, PK_SKLEP, TH_PHARMACY, GD_APTEKA}, {SG_BUTCHER, PK_SKLEP, TH_BAKERY, GD_MIESO},
  {SG_FISH, PK_SKLEP, TH_BAKERY, GD_MIESO}, {SG_CANDY, PK_SKLEP, TH_BAKERY, GD_PIEKARNIA}, {SG_RADIO, PK_SKLEP, TH_SHOP, GD_RADIA}, {SG_FURNITURE, PK_SKLEP, TH_ATELIER, GD_ZEGARY}, {SG_PHOTO, PK_SKLEP, TH_ATELIER, GD_AKTA}, {SG_LOANS, PK_SKLEP, TH_PAWN, GD_LOMBARD}, {SG_DENTIST, PK_ZABIEGOWY, TH_HOSPITAL, GD_APTEKA}, {SG_FUNERAL, PK_SKLEP, TH_ATELIER, GD_KWIATY},
  {SG_DANCE, PK_BAR, TH_BAR, GD_BAR}, {SG_BOWLING, PK_BILARD, TH_BAR, GD_ALKOHOL}, {SG_CINEMA, PK_WIDOWNIA, TH_RICH, GD_BAR}, {SG_RIALTO, PK_WIDOWNIA, TH_RICH, GD_BAR}, {SG_ROOMS, PK_RECEPCJA, TH_HOTEL, GD_AKTA}, {SG_ICECREAM, PK_RESTAURACJA, TH_BAKERY, GD_PIEKARNIA}, {SG_BICYCLES, PK_SKLEP, TH_HARDWARE, GD_ZABAWKI}, {SG_LOCKSMITH, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA},
  {SG_GUNSMITH, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA}, {SG_CIGARS, PK_SKLEP, TH_TOBACCO, GD_TYTON}, {SG_NEWS, PK_SKLEP, TH_SHOP, GD_KSIAZKI}, {SG_PAINT, PK_SKLEP, TH_HARDWARE, GD_KOSMETYKI}, {SG_PLUMBER, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA}, {SG_SALOON, PK_BAR, TH_BAR, GD_BAR}, {SG_WINEBAR, PK_RESTAURACJA, TH_RICH, GD_ALKOHOL}, {SG_GYM, PK_BILARD, TH_BAR, GD_BAR},
  {SG_POST, PK_BANK, TH_ARCHIVE, GD_AKTA}, {SG_FEED, PK_SKLEP, TH_HARDWARE, GD_SPOZYWCZE}, {SG_GENERAL, PK_SKLEP, TH_SHOP, GD_SPOZYWCZE}, {SG_ROADHOUSE, PK_BAR, TH_BAR, GD_BAR}, {SG_AUTOPARTS, PK_SKLEP, TH_HARDWARE, GD_NARZEDZIA}, {SG_TOYS, PK_SKLEP, TH_SHOP, GD_ZABAWKI}, {SG_OPTICIAN, PK_SKLEP, TH_ATELIER, GD_ZEGARY},
};
static int szyld(int s) { for (unsigned i = 0; i < sizeof SZ / sizeof *SZ; i++) if (SZ[i].sign == s) return (int)i; return -1; }
int lok_sign_room(int s) { int i = szyld(s); return i < 0 ? PK_SKLEP : SZ[i].pk; }
static void sklepy(Dom *D, Pietro *F) {
  KxhoPlan *P = &F->P;
  for (int u = 0; u < D->nunit; u++) {
    BldUnit *U = &D->unit[u]; float a = u ? U->a : P->x0, b = u == D->nunit - 1 ? P->x1 : U->b; int i = szyld(U->sign), pk = i < 0 ? U->sign >= 0 && U->sign < 32 && (U->sign == 8 || U->sign == 9 || U->sign == 10) ? PK_RESTAURACJA : PK_SKLEP : SZ[i].pk, gastro = pk == PK_RESTAURACJA || pk == PK_BAR || pk == PK_BILARD;
    float D0 = P->z1 - P->z0, ds = D0 > 7.0f ? cl(D0 * (gastro ? 0.70f : 0.62f), 4.6f, gastro ? 7.2f : 6.2f) : D0 * 0.68f; if (D0 < 4.2f) ds = D0;
    int s = pokoj(F, a, P->z1 - ds, b, P->z1, pk, u + 1); if (s < 0) continue; F->towar[s] = (i < 0 ? GD_SPOZYWCZE : SZ[i].gd) + 1; F->sign[s] = U->sign;
    if (ds < D0 - 0.8f) { /* zaplecze: kuchnia restauracji albo skład, a obok ubikacja */
      float zb = P->z1 - ds, w = b - a; int k, wc = -1; if (w > 3.4f) { float c = b - 1.15f; k = pokoj(F, a, P->z0, c, zb, gastro && pk != PK_BILARD ? PK_KUCHNIA : PK_ZAPLECZE, u + 1); wc = pokoj(F, c, P->z0, b, zb, PK_WC, u + 1); } else k = pokoj(F, a, P->z0, b, zb, gastro && pk != PK_BILARD ? PK_KUCHNIA : PK_ZAPLECZE, u + 1);
      drz(F, s, k, U->door > fmid(a, b) ? 0.12f : 0.88f, 0.48f, KXHO_DOOR, 0.5f); if (wc >= 0 && drz(F, s, wc, 0.5f, 0.42f, KXHO_DOOR, 0.15f) < 0) drz(F, k, wc, 0.5f, 0.42f, KXHO_DOOR, 0.15f);
    }
  }
}

/* ---------------------------------------------------------------- hale: jedna wysoka sala i kilka małych pokoi z tyłu */
static void hala(Dom *D, Pietro *F) {
  KxhoPlan *P = &F->P; const CBld *b = lok_b(D); int st = b->style; float W = P->x1 - P->x0, Dp = P->z1 - P->z0;
  static const u8 T[64] = {[BS_WAREHOUSE] = PK_MAGAZYN, [BS_FACTORY] = PK_FABRYKA, [BS_SHED] = PK_MAGAZYN, [BS_GARAGE] = PK_WARSZTAT, [BS_SHOWROOM] = PK_AUTA, [BS_BARN] = PK_STODOLA, [BS_BOATHOUSE] = PK_STODOLA, [BS_CHURCH] = PK_NAWA, [BS_CHAPEL] = PK_NAWA, [BS_MARKET] = PK_TARG, [BS_THEATRE] = PK_WIDOWNIA, [BS_GLASSHOUSE] = PK_PALMY, [BS_DEPOT] = PK_POCZEKALNIA};
  int t = T[st & 63], tyl = (st == BS_WAREHOUSE || st == BS_FACTORY || st == BS_GARAGE || st == BS_SHOWROOM || st == BS_DEPOT) && Dp > 8 && W > 6; float zb = P->z0 + 2.6f;
  if (st == BS_THEATRE) { /* foyer i sala */ float zf = P->z1 - 3.4f; int fo = pokoj(F, P->x0, zf, P->x1, P->z1, PK_POCZEKALNIA, 0), sa = pokoj(F, P->x0, P->z0, P->x1, zf, PK_WIDOWNIA, 0); P->r[fo].h = 1.7f; drz(F, fo, sa, 0.2f, 0.9f, KXHO_DOOR, 1); drz(F, fo, sa, 0.8f, 0.9f, KXHO_DOOR, 1); return; }
  if (!tyl) { pokoj(F, P->x0, P->z0, P->x1, P->z1, t, 0); return; }
  int s = pokoj(F, P->x0, zb, P->x1, P->z1, t, 0), n = W > 11 ? 4 : 3; static const u8 K[4] = {PK_BIURO, PK_ZAPLECZE, PK_WC, PK_ARCHIWUM}; float x = P->x0;
  for (int i = 0; i < n; i++) { float w = i == 2 ? 1.5f : (W - 1.5f) / (n - 1), e = i == n - 1 ? P->x1 : x + w; int r = pokoj(F, x, P->z0, e, zb, K[i], 0); if (r >= 0) P->r[r].h = 1.36f; drz(F, s, r, 0.5f, 0.46f, KXHO_DOOR, i == 2 ? 0.2f : 0.6f); x = e; }
}

/* ---------------------------------------------------------------- styl pokoi */
int lok_theme(const Pietro *F, int r) {
  int t = F->P.r[r].type, i; switch (t) {
    case PK_KLATKA: return TH_STAIRS; case PK_SALON: case PK_JADALNIA: case PK_SYPIALNIA: case PK_DZIECI: case PK_GABINET: case PK_HOL: case PK_KORYTARZ: return F->kl >= 3 ? TH_RICH : TH_HOME; case PK_KUCHNIA: return TH_BAKERY;
    case PK_LAZIENKA: case PK_WC: case PK_CHORYCH: case PK_ZABIEGOWY: return TH_HOSPITAL; case PK_HOTELOWY: case PK_RECEPCJA: return TH_HOTEL; case PK_RESTAURACJA: case PK_BAR: case PK_SKLEP: case PK_ODZIEZ: case PK_FRYZJER: case PK_PRALNIA: case PK_BILARD: i = szyld(F->sign[r]); return i >= 0 ? SZ[i].th : t == PK_BAR ? TH_BAR : TH_RESTAURANT;
    case PK_LOBBY: return TH_LOBBY; case PK_BIURO: return TH_OFFICE; case PK_ARCHIWUM: case PK_SPIZARNIA: case PK_ZAPLECZE: return TH_ARCHIVE; case PK_KLASA: case PK_KOMISARIAT: return TH_POLICE; case PK_CELA: return TH_JAIL; case PK_BANK: case PK_SKARBIEC: return TH_BANK; case PK_POCZEKALNIA: return TH_STATION;
    case PK_MAGAZYN: case PK_STODOLA: return TH_WAREHOUSE; case PK_FABRYKA: return TH_FOUNDRY; case PK_WARSZTAT: return TH_GARAGE; case PK_AUTA: return TH_SALON; case PK_NAWA: return TH_CHURCH; case PK_WIDOWNIA: return TH_CINEMA; case PK_TARG: return TH_SHOP; default: return TH_HOME;
  }
}
static int styl(Pietro *F, int r) {
  const KxhoRoom *R = &F->P.r[r]; int t = R->type, th = lok_theme(F, r); unsigned seed = lok_h(F->D->h, (unsigned)(F->flat[r] * 17 + (t == PK_SALON || t == PK_JADALNIA || t == PK_HOL || t == PK_KORYTARZ ? 1 : t == PK_SYPIALNIA || t == PK_DZIECI || t == PK_GABINET ? 2 + (r & 1) : t)));
  int key = th * 64 + t; if (t == PK_JADALNIA || t == PK_HOL || (t == PK_KORYTARZ && F->D->prog < PR_SKLEPY)) key = th * 64 + PK_SALON; if (t == PK_DZIECI || t == PK_GABINET) key = th * 64 + PK_SYPIALNIA;
  for (int i = 0; i < F->nst; i++) if (F->sth[i] == key && F->sts[i] == seed) return i; if (F->nst >= NSTY) { for (int i = 0; i < F->nst; i++) if (F->sth[i] == key) return i; return 0; }
  RoomStyle q = room_style_of(th, seed); KxhoStyle *s = &F->st[F->nst]; F->sth[F->nst] = key; F->sts[F->nst] = seed;
  static const int WL[4] = {L_WOOD, L_TILE_WHITE, L_PLASTER, L_MARBLE}; static const uint32_t KC[6] = {0xFF7A3430, 0xFF4A5E4A, 0xFFB89A60, 0xFF56607A, 0xFF8A5A3E, 0xFFD8CDB4}, KZ[4] = {0xFFD8C08A, 0xFFB4C4B0, 0xFFC8D0D4, 0xFFE4C8A0};
  *s = (KxhoStyle){q.wall, WL[q.wain & 3], q.fl, L_PLASTER, q.wain ? L_PAINT : L_WOOD, q.wallC, q.wainC, q.railC, q.floorC, 0xFFE8E0D0, q.railC, 0.42f, 0.9f, q.wain == 1 ? 1.4f : 1.0f, 0.62f, 0.06f, L_CLOTH, KC[seed >> 9 & 3], 0};
  if (q.wain == 0) s->wainC = 0xFF7A5234;
  if (th == TH_HOME) { if (F->kl <= 1) { s->wall = seed & 64 ? L_PLASTER : s->wall; s->corn = 0; if (seed & 128) s->wain = -1; } s->trimC = seed >> 8 & 1 ? 0xFFE8E0CC : 0xFF5A3A24; s->trim = seed >> 8 & 1 ? L_PAINT : L_WOOD; s->blind = seed >> 10 & 1 ? 0.35f : 0; if (F->kl == 2) s->floor = seed & 256 ? L_PARQUET : s->floor; { static const uint32_t PC[4] = {0xFFFFF0DC, 0xFFFFE0BC, 0xFFE8CCA8, 0xFFFFF8E8}; s->floorC = PC[seed >> 13 & 3]; } }
  if (th == TH_RICH) { s->floorC = 0xFFFFF4E4; s->wainH = 0.46f; s->corn = 0.10f; s->ceilC = 0xFFF4EEE2; s->curt = L_VELVET; s->curtC = KC[seed >> 11 & 3]; }
  if (t == PK_KUCHNIA) { s->wall = L_PLASTER; s->wallC = KZ[seed & 3]; s->wain = seed & 4 ? L_TILE_WHITE : L_PAINT; s->wainC = seed & 4 ? 0xFFF4F4EE : KZ[(seed >> 3) + 1 & 3]; s->wauv = 1.6f; s->floor = L_CHECKER; s->floorC = seed & 8 ? 0xFFFFFFFF : 0xFFD8C8B0; s->fuv = 1.3f; s->trim = L_PAINT; s->trimC = 0xFFE8E4D8; s->railC = 0xFFD8D4C4; s->corn = 0; s->curtC = 0xFFE8DCC8; }
  if (th == TH_HOSPITAL) { s->floor = L_HEXTILE; s->floorC = 0xFFFFFFFF; s->fuv = 1.6f; s->wainH = 0.62f; s->wauv = 1.8f; s->trim = L_PAINT; s->trimC = 0xFFE8E8E0; s->railC = 0xFFC8D0CC; s->corn = 0; s->curt = -1; s->blind = 0.5f; if (t == PK_WC || t == PK_LAZIENKA) s->wallC = KZ[seed >> 4 & 3]; }
  if (t == PK_KLATKA) { s->curt = -1; s->corn = 0; if (F->D->prog >= PR_BIURO) { s->floor = L_MARBLE; s->floorC = 0xFFD8D0C0; } else { s->floor = L_HEXTILE; s->floorC = 0xFFE8E0D0; s->fuv = 1.4f; } }
  if (t == PK_LOBBY || t == PK_RECEPCJA || t == PK_BANK || t == PK_POCZEKALNIA) { s->floor = L_MARBLE; s->floorC = seed & 16 ? 0xFFE8E0D0 : 0xFFC8CCC4; s->fuv = 0.55f; s->wainH = 0.62f; s->corn = 0.14f; s->curt = -1; if (t == PK_POCZEKALNIA) { s->floor = L_CHECKER; s->fuv = 0.9f; } }
  if (t == PK_KORYTARZ && F->D->prog >= PR_BIURO) { s->wall = L_PLASTER; s->wallC = 0xFFE4DCC4; s->wain = L_WOOD; s->wainC = 0xFF7A5638; s->floor = L_HEXTILE; s->floorC = 0xFFE0DCD0; s->curt = -1; }
  if (t == PK_BIURO) { s->curt = -1; s->blind = 0.4f; }
  if (th == TH_ARCHIVE || t == PK_CELA || t == PK_KLASA) { s->curt = -1; s->corn = 0; if (t != PK_KLASA) { s->floor = L_CONCRETE; s->floorC = 0xFFD0CCC0; } }
  if (F->D->prog == PR_SKLEPY && t != PK_KUCHNIA) { s->curt = -1; if (th == TH_SHOP || th == TH_BAKERY || th == TH_PHARMACY || t == PK_FRYZJER || F->sign[r] == 20 || F->sign[r] == SG_LUNCH || F->sign[r] == SG_ICECREAM) { s->floor = L_CHECKER; s->floorC = 0xFFE8E4DC; s->fuv = 0.9f; } if (t == PK_SKLEP || t == PK_BAR || t == PK_RESTAURACJA) { s->ceil = L_TIN_CEILING; s->ceilC = 0xFFE8DEC8; } if (t == PK_ZAPLECZE) s->wall = L_BRICK, s->wallC = 0xFFD8CCC0, s->wain = -1, s->wuv = 0.8f; }
  if (F->D->prog == PR_HALA && R->h > 1.6f) {
    s->curt = -1; s->corn = 0; s->wain = -1; s->wuv = 0.7f; s->wall = t == PK_NAWA || t == PK_WIDOWNIA || t == PK_AUTA || t == PK_POCZEKALNIA ? L_PLASTER : t == PK_STODOLA ? L_PLANKS : L_BRICK; s->wallC = t == PK_NAWA ? 0xFFF0E8D8 : t == PK_WIDOWNIA ? 0xFFB06050 : t == PK_AUTA || t == PK_POCZEKALNIA ? 0xFFF0E6D0 : t == PK_STODOLA ? 0xFFC8B090 : 0xFFE0D4C8;
    s->floor = t == PK_NAWA || t == PK_AUTA || t == PK_PALMY || t == PK_POCZEKALNIA ? L_MARBLE : t == PK_WIDOWNIA ? L_CARPET : t == PK_STODOLA ? L_PLANKS : L_CONCRETE; s->floorC = t == PK_WIDOWNIA ? 0xFF8A3030 : 0xFFD8D4CC; s->fuv = 0.5f; s->ceil = t == PK_NAWA || t == PK_STODOLA ? L_WOOD : t == PK_AUTA || t == PK_WIDOWNIA || t == PK_POCZEKALNIA ? L_TIN_CEILING : L_CORRUGATED; s->ceilC = t == PK_NAWA ? 0xFF8A6444 : 0xFFD8D0C4;
    if (t == PK_AUTA || t == PK_POCZEKALNIA || t == PK_NAWA) { s->wain = t == PK_NAWA ? L_WOOD : L_MARBLE; s->wainC = t == PK_NAWA ? 0xFF7A5234 : 0xFFC8C4B8; s->wainH = 0.6f; }
  }
  return F->nst++;
}

static void dolacz(Pietro *F, int f) { /* pokój, do którego nie da się dojść, dostaje drzwi od sąsiada */
  KxhoPlan *P = &F->P; u8 s[KXHO_NROOM] = {0}; int zm = 1;
  if (f) { for (int r = 0; r < P->nr; r++) s[r] = P->r[r].type == PK_KLATKA || P->r[r].type == PK_HOL; } else for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (F->opk[k] < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_GATE)) continue; float m = fmid(o->a, o->b); for (int r = 0; r < P->nr; r++) { const KxhoRoom *R = &P->r[r]; if (o->side < 2 ? m > R->x0 && m < R->x1 && fabsf((o->side ? R->z1 : R->z0) - o->p) < 1 : m > R->z0 && m < R->z1 && fabsf((o->side == 3 ? R->x1 : R->x0) - o->p) < 1) s[r] = 1; } }
  while (zm) {
    zm = 0; for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (o->r1 < 0 || o->r0 < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH)) continue; if (s[o->r0] != s[o->r1]) { s[o->r0] = s[o->r1] = 1; zm = 1; } }
    if (zm) continue;
    for (int r = 0; r < P->nr && !zm; r++) if (!s[r]) for (int pas = 0; pas < 3 && !zm; pas++) for (int q = 0; q < P->nr && !zm; q++) { int t = P->r[q].type, kor = t == PK_KORYTARZ || t == PK_KLATKA || t == PK_HOL, zle = t == PK_LAZIENKA || t == PK_WC || t == PK_SKARBIEC; if (!s[q] || (pas == 0 && !kor) || (pas == 1 && zle) || (F->flat[r] && F->flat[q] != F->flat[r] && pas < 2)) continue; if (drz(F, q, r, 0.5f, 0.46f, KXHO_DOOR, 0.6f) >= 0) { s[r] = 1; zm = 1; } }
  }
}

int lok_plan(Dom *D, Pietro *F, int f) {
  const CBld *b = lok_b(D); float y = lok_fy(D, f), top = f + 1 < D->nfl ? lok_fy(D, f + 1) - 0.12f : fminf(lok_fy(D, f + 1) - 0.12f, D->hh - 0.05f); if (b->style == BS_DECO && !f) top = 2.25f - 0.12f;
  if (D->prog == PR_HALA) top = fminf(D->hh - 0.3f, b->style == BS_CHURCH || b->style == BS_THEATRE ? 5.0f : 3.8f); if (D->prog == PR_NIC || f >= D->nfl) return 0;
  float ya = y - 0.05f, yb = top, i = 0.16f, x0 = -edge(D, 2, ya, yb) + i, x1 = edge(D, 3, ya, yb) - i, z0 = -edge(D, 0, ya, yb) + i, z1 = edge(D, 1, ya, yb) - i;
  F->D = D; F->f = f; F->h = lok_h(D->h, (unsigned)f + 11); F->nst = F->nsch = F->nit = F->nsit = F->npor = F->nlampa = 0; F->kl = b->kl; memset(F->wej, 0, sizeof F->wej); memset(F->zapal, 0, sizeof F->zapal); for (int k = 0; k < KXHO_NHOLE; k++) { F->opk[k] = -1; F->did[k] = -1; }
  if (b->style == BS_MANSION || b->style == BS_VILLA) F->kl = 4; else if (b->style == BS_HOUSE && F->kl < 3) F->kl = 3; else if (b->style == BS_CABIN) F->kl = 0;
  lok_wystroj(D, f, &F->kl, &F->h); memset(F->samo, 0, sizeof F->samo);
  if (b->style == BS_COURT) z0 = -b->fd * 0.5f + i;
  if (D->prog >= PR_BIURO && D->prog <= PR_BANK) { /* bardzo duże gmachy: urządzona jest część środkowa */ float mw = 17, md = 16; if (x1 - x0 > mw) { float c = cl(D->dx, x0 + mw * 0.5f, x1 - mw * 0.5f); x0 = c - mw * 0.5f; x1 = c + mw * 0.5f; } if (z1 - z0 > md) z0 = z1 - md; }
  if (D->prog == PR_SKLEPY) { float md = 9.6f; if (z1 - z0 > md) z0 = z1 - md; }
  if (D->prog == PR_HALA && z1 - z0 > 26) z0 = z1 - 26; if (D->prog == PR_HALA && x1 - x0 > 26) { float c = cl(D->dx, x0 + 13, x1 - 13); x0 = c - 13; x1 = c + 13; }
  if (x1 - x0 < 2.2f || z1 - z0 < 2.4f) return 0;
  kxho_begin(&F->P, x0, z0, x1, z1, y, top - y); okna(D, F, f, top - y);
  if (!f) { /* reszta parteru jest pełna */
    float X = b->fw * 0.5f, Z = b->fd * 0.5f; int n = 0;
#define BL(a, c, d, e) do { if ((d) - (a) > 0.3f && (e) - (c) > 0.3f && n < 6) { D->blok[n].x0 = a; D->blok[n].z0 = c; D->blok[n].x1 = d; D->blok[n++].z1 = e; } } while (0)
    BL(-X, -Z, X, z0 - 0.1f); BL(-X, z0 - 0.1f, x0 - 0.1f, b->style == BS_COURT ? Z : z1); BL(x1 + 0.1f, z0 - 0.1f, X, b->style == BS_COURT ? Z : z1);
    if (b->style == BS_VILLA) { BL(-X, z1, x0 - 0.1f - b->fw * 0.13f, Z * 0.68f); BL(x1 + 0.1f + b->fw * 0.13f, z1, X, Z); }
    if (b->style == BS_COURT) { float gp = b->fw * 0.17f, zc = z1 + 0.16f; n = 0; BL(-X, -Z, X, z0 - 0.1f); BL(-X, zc, -gp - 0.05f, Z); BL(gp + 0.05f, zc, X, Z); }
#undef BL
    D->nblok = n;
  }
  if (D->prog == PR_SKLEPY) sklepy(D, F); else if (D->prog == PR_HALA) hala(D, F); else if (D->prog == PR_PARTER) parter(D, F); else rdzen(D, F, f);
  if (!F->P.nr) return 0;
  dolacz(F, f); kxho_assign(&F->P); for (int r = 0; r < F->P.nr; r++) { F->P.r[r].style = styl(F, r); lampy(F, r); }
  return 1;
}
