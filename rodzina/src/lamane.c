/* Rzeczy uliczne, które się łamią: latarnie, sygnalizatory, słupy, hydranty, skrzynki, ławki i kioski.
 * Dopóki stoją, są zwykłą geometrią kwartału i przeszkodą (nic nie kosztują). Rozpędzone auto zrywa je z podstawy: znika kolizja i światło,
 * kwartał odbudowuje się bez nich, a w ich miejscu leci prawdziwa bryła. Ekipa miejska naprawia szkody następnego dnia, gdy nikt nie patrzy. */
#include "auta_int.h"
#include "town_int.h"

typedef struct { V3 he; float mass, vmin, r, hx, hz, y; int md; } BrkSpec; /* połówki bryły, masa [kg], prędkość zerwania dla auta 1400 kg [jedn./s], obrys: koło r albo pudło */
static const BrkSpec BS[BRK_N] = {
  [BRK_LAMP] = {{0.07f, 1.08f, 0.07f}, 160, 3.0f, 0.10f, 0, 0, 0.06f, MD_LAMP},
  [BRK_SIGNAL] = {{0.07f, 0.92f, 0.07f}, 120, 2.6f, 0.07f, 0, 0, 0.06f, -1},
  [BRK_POLE] = {{0.08f, 2.20f, 0.08f}, 320, 5.5f, 0.07f, 0, 0, 0.06f, -1},
  [BRK_HYDRANT] = {{0.09f, 0.19f, 0.09f}, 90, 3.4f, 0.10f, 0, 0, 0.06f, MD_HYDRANT},
  [BRK_MAILBOX] = {{0.14f, 0.30f, 0.13f}, 70, 2.0f, 0, 0.15f, 0.14f, 0.06f, MD_MAILBOX},
  [BRK_BENCH] = {{0.48f, 0.20f, 0.13f}, 45, 1.6f, 0, 0.50f, 0.14f, 0, MD_BENCH},
  [BRK_SIGN] = {{0.05f, 0.72f, 0.05f}, 35, 1.4f, 0.05f, 0, 0, 0.06f, -1},
  [BRK_KIOSK] = {{0.32f, 0.45f, 0.22f}, 90, 2.2f, 0, 0.33f, 0.24f, 0.06f, MD_NEWSSTAND},
};
typedef struct { float x, z, y, yaw, drawYaw; short kind, day; int next; } Brk;
static Brk *bk; static int nbk, cbk, ngone, head[64 * 64];
static KxColl *bcol;
typedef struct { int body, id; float t; GMesh m; V3 he; } Piece;
#define MAXPC 20
static Piece pc[MAXPC]; static int npc;
static struct { float x, y, z, t; } jet[4];

static int cell(float x, float z) { return (((int)floorf(z) >> 4) & 63) * 64 + (((int)floorf(x) >> 4) & 63); }
static void piece_drop(int i) { if (kxp_body(pc[i].body)) kxp_remove(pc[i].body); if (pc[i].m.vao) gm_free(&pc[i].m); pc[i] = pc[--npc]; }
void brk_clear(KxColl *c) { nbk = ngone = 0; bcol = c; for (int i = 0; i < 64 * 64; i++) head[i] = -1; while (npc) piece_drop(0); memset(jet, 0, sizeof jet); }
void brk_phys_lost(void) { for (int i = 0; i < npc; i++) pc[i].body = -1; while (npc) piece_drop(0); memset(jet, 0, sizeof jet); } /* nowy świat fizyki (zmiana mapy) */
void brk_add(int kind, float x, float y, float z, float yaw, float drawYaw) {
  const BrkSpec *b = &BS[kind]; const unsigned SC = KXC_SOLID | KXC_CAR;
  if (b->r > 0) kxc_circle(bcol, x, z, b->r, SC); else kxc_box(bcol, x, z, b->hx, b->hz, yaw, SC);
  if (nbk == cbk) { cbk = cbk ? cbk * 2 : 512; bk = (Brk *)realloc(bk, sizeof *bk * cbk); }
  int c = cell(x, z); bk[nbk] = (Brk){x, z, y, yaw, drawYaw, (short)kind, -1, head[c]}; head[c] = nbk++;
}
static int find(float x, float z) { for (int i = head[cell(x, z)]; i >= 0; i = bk[i].next) if (fabsf(bk[i].x - x) + fabsf(bk[i].z - z) < 0.02f) return i; return -1; }
int brk_gone(float x, float z) { int i = ngone ? find(x, z) : -1; return i >= 0 && bk[i].day >= 0; }
float brk_draw_yaw(float x, float z) { int i = find(x, z); return i >= 0 ? bk[i].drawYaw : 0; }
/* przed budową kwartału: co złamało się wczoraj albo dawniej, dziś znów stoi */
void brk_repair(float x0, float z0, float x1, float z1) {
  if (ngone) for (int i = 0; i < nbk; i++) if (bk[i].day >= 0 && bk[i].day != (short)H.day && bk[i].x >= x0 && bk[i].z >= z0 && bk[i].x < x1 && bk[i].z < z1) { bk[i].day = -1; ngone--; kxc_enable(bcol, bk[i].x, bk[i].z, 1); }
}
static void snap(int i, int car, V3 dir, float sp) {
  Brk *b = &bk[i]; const BrkSpec *s = &BS[b->kind]; Car *c = &cars[car];
  float d = sqrtf((b->x - W.px) * (b->x - W.px) + (b->z - W.pz) * (b->z - W.pz));
  b->day = (short)H.day; ngone++; kxc_enable(bcol, b->x, b->z, 0); town_rebuild(b->x, b->z);
  city_lamps_dirty(); int lit = b->kind == BRK_LAMP && g_nightK > 0.05f; if (b->kind == BRK_LAMP) city_light_off(b->x, b->z);
  if (b->kind <= BRK_POLE) combat_burst(v3(b->x, b->y + (b->kind == BRK_POLE ? 0.5f : 0.4f), b->z), dir, 8, 0);
  if (lit) combat_burst(v3(b->x, b->y + 2.0f, b->z), dir, 14, 0);
  if (b->kind <= BRK_SIGNAL) combat_burst(v3(b->x, b->y + (lit || b->kind == BRK_LAMP ? 2.0f : 1.6f), b->z), dir, 10, 1);
  if (npc == MAXPC) piece_drop(0);
  Piece *p = &pc[npc]; memset(p, 0, sizeof *p);
  p->body = kxp_box(v3(b->x, b->y + s->he.y + 0.02f, b->z), s->he, s->mass, b->yaw); p->id = i; p->he = s->he;
  KxBody *q = kxp_body(p->body);
  if (q) {
    q->fric = 0.55f; q->rest = 0.18f; npc++;
    if (g_render) { MB m; mb_init(&m); if (s->md >= 0) model_add(&m, s->md, 0, 0, 0, b->drawYaw - b->yaw, 1, 0); else town_post_mesh(b->kind, b->x, b->z, &m); for (int v = 0; v < m.n; v++) { m.v[v].c[3] = 0; m.v[v].flags &= (uint8_t)~VF_NIGHT; } /* bez prądu */ p->m = gm_upload(&m); mb_free(&m); }
    q->v = v3(dir.x * sp * 0.35f, 0.3f, dir.z * sp * 0.35f); /* podstawa ucieka spod słupa, więc góra leci do tyłu, na auto */
    q->w = v3(dir.z * sp * 0.25f, 0, -dir.x * sp * 0.25f); q->w = v3mul(q->w, s->he.y > 0.5f ? -1 : 1);
  }
  KxVehicle *v = kxv(c->veh); KxBody *cb = v ? kxp_body(v->body) : NULL;
  if (cb) { V3 at = v3(b->x, cb->p.y - 0.05f, b->z); kxp_impulse(v->body, at, v3mul(dir, -(s->mass * sp * 0.45f + s->vmin * 160))); }
  auto_hit(car, v3(b->x, c->y + 0.45f, b->z), 1.4f + sp * (s->mass > 100 ? 0.30f : 0.16f));
  c->crashT = 0.25f;
  sfx_play_at(s->mass > 80 ? SFX_CRIT : SFX_HIT, d); if (b->kind == BRK_LAMP || b->kind == BRK_SIGNAL) sfx_play_at(SFX_GLASS, d + 1);
  if (car == drive) { gfx_shake((int)CLAMP(sp * 0.8f, 2, 9)); law_crime(CR_BUMP, b->x, b->z); }
  if (b->kind == BRK_HYDRANT) for (int k = 0; k < 4; k++) if (jet[k].t <= 0) { jet[k].x = b->x; jet[k].y = b->y; jet[k].z = b->z; jet[k].t = 75; break; }
}
void brk_update(void) {
  if (!nbk || !town_active()) return;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; if (!c->alive || fabsf(c->speed) < 1.4f) continue;
    KxVehicle *v = kxv(c->veh); KxBody *b = v ? kxp_body(v->body) : NULL; if (!b || c->y > 1.2f) continue;
    float m = sqrtf(1400 / b->mass), sp = sqrtf(b->v.x * b->v.x + b->v.z * b->v.z); V3 f = kxp_dir(v->body, v3(1, 0, 0)), dir = v3(b->v.x / fmaxf(sp, 0.1f), 0, b->v.z / fmaxf(sp, 0.1f)); if (sp < 1.4f) continue;
    float ahead = sp / 60 * 1.6f;
    for (int gz = -1; gz <= 1; gz++) for (int gx = -1; gx <= 1; gx++) for (int k = head[cell(b->p.x + gx * 16, b->p.z + gz * 16)]; k >= 0; k = bk[k].next) {
      Brk *q = &bk[k]; float dx = q->x - b->p.x, dz = q->z - b->p.z; if (q->day >= 0 || dx * dx + dz * dz > 6.3f || dx * dir.x + dz * dir.z < 0) continue;
      const BrkSpec *s = &BS[q->kind]; float r = s->r > 0 ? s->r : fminf(s->hx, s->hz) + 0.05f, nx = dx - dir.x * ahead, nz = dz - dir.z * ahead, lx = nx * f.x + nz * f.z, lz = -nx * f.z + nz * f.x;
      if (fabsf(lx) > b->he.x + r || fabsf(lz) > b->he.z + r) continue;
      if (sp >= s->vmin * m) snap(k, i, dir, sp);
    }
  }
  for (int i = 0; i < npc; i++) {
    KxBody *q = kxp_body(pc[i].body); pc[i].t += 1 / 60.0f; if (!q) { piece_drop(i--); continue; }
    if (q->impact > q->mass * 1.4f && pc[i].t > 0.1f) { float d = sqrtf((q->p.x - W.px) * (q->p.x - W.px) + (q->p.z - W.pz) * (q->p.z - W.pz)); sfx_play_at(SFX_HIT, d + 1); }
    float dx = q->p.x - W.px, dz = q->p.z - W.pz; if (pc[i].t > 45 && dx * dx + dz * dz > 40 * 40) piece_drop(i--);
  }
  for (int k = 0; k < 4; k++) if (jet[k].t > 0) jet[k].t -= 1 / 60.0f;
}
void brk_draw(void) {
  for (int i = 0; i < npc; i++) {
    KxBody *q = kxp_body(pc[i].body); if (!q || town_stale(bk[pc[i].id].x, bk[pc[i].id].z) || !r_visible_sphere(q->p.x, q->p.y, q->p.z, pc[i].he.y + 0.5f)) continue;
    M4 m = m4_mul(kxp_matrix(pc[i].body), m4_translate(0, -pc[i].he.y, 0)); r_draw(&pc[i].m, &m, 0);
  }
  if (r_shadow_active()) return;
  for (int k = 0; k < 4; k++) if (jet[k].t > 0 && r_visible_sphere(jet[k].x, jet[k].y + 1, jet[k].z, 2)) { /* zerwany hydrant: słup wody rozsypuje się u góry i spada */
    float p = CLAMP(jet[k].t / 12, 0.15f, 1), H_ = 2.3f * p, dl = 0.85f - 0.55f * g_nightK;
    for (int n = 0; n < 22; n++) { float t = fmodf(g_time * 2.6f + n / 22.0f, 1); r_puff_seed(jet[k].x + 0.012f * sinf(n * 5.1f), jet[k].y + 0.06f + H_ * 0.82f * t, jet[k].z + 0.012f * cosf(n * 3.7f), 0.045f + 0.045f * t, dl, dl * 1.03f, dl * 1.07f, 0.75f - 0.35f * t, n * 0.37f); } /* zwarty słup */
    for (int n = 0; n < 34; n++) { float a = n * 2.399f, t = fmodf(g_time * 0.95f + n * 0.618f, 1), r = (0.05f + 0.62f * t) * p, y = H_ * (0.78f + 0.55f * t - 1.33f * t * t); r_puff_seed(jet[k].x + cosf(a) * r, jet[k].y + 0.04f + fmaxf(y, 0), jet[k].z + sinf(a) * r, 0.05f + 0.05f * t, dl, dl * 1.03f, dl * 1.08f, 0.5f * (1 - 0.6f * t), n * 0.71f); } /* rozbryzg opada po łuku */
  }
}
int brk_count(void) { return npc; }
/* debug brk RODZAJ PRĘDKOŚĆ [TYP]: auto gracza rozpędzone prosto na najbliższą taką rzecz */
void brk_debug(int kind, float sp, int type) {
  int b = -1; float bd = 1e9f;
  for (int i = 0; i < nbk; i++) if (bk[i].kind == kind && bk[i].day < 0) { float d = fabsf(bk[i].x - W.px) + fabsf(bk[i].z - W.pz); if (d < bd) { bd = d; b = i; } }
  if (b < 0) return;
  for (int k = 0; k < 16; k++) {
    float a = k * PI_F / 8 + 0.05f; int ok = 1; for (float t = 0.9f; t < 5.5f && ok; t += 0.4f) { float x = bk[b].x - fwdx(a) * t, z = bk[b].z - fwdz(a) * t; ok = !kxc_overlap(bcol, x, z, 0.5f, KXC_CAR) && tile_kind(TT((int)floorf(x), (int)floorf(z))) != K_BLOCK; }
    if (!ok) continue;
    int i = cars_place(type, 0, bk[b].x - fwdx(a) * 4.2f, bk[b].z - fwdz(a) * 4.2f, a, 1); if (i < 0) return;
    cars[i].own = 1; cars[i].fuel = 80; cars_take(i); KxVehicle *v = kxv(cars[i].veh); KxBody *q = kxp_body(v->body); q->v = v3(fwdx(a) * sp, 0, fwdz(a) * sp); q->sleeping = 0; for (int w = 0; w < 4; w++) v->omega[w] = sp / v->wheelR;
    printf("[lamane] rodzaj %d w %.1f,%.1f kąt %.2f\n", kind, bk[b].x, bk[b].z, a); return;
  }
  printf("[lamane] brak miejsca na rozpęd\n");
}
