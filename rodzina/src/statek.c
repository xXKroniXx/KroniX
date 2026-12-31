/* Parowiec „Lake Empress” z Buffalo: kadłub, trzy pokłady, salon z jadalnią, sterówka, szalupy, kominy, maszty, trap i cumy.
 * Bryły i kolizje daje silnik (kx_ship), a statek jest jedną ramką kx_level: wszystko, co na nim stoi, jedzie razem z nim (prolog wpływa nim do portu).
 * Układ własny: +x dziób, +z prawa burta, y = 0 lustro wody. Przy molo stoi dziobem na zachód, lewą burtą (-z) do nabrzeża. */
#include "statek.h"
#include "kolej.h"
#include "engine.h"
#include "kx_ship.h"
#include "kx_weather.h"
#include "kx_prof.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern KxWeather g_wx;
#define DT (1 / 60.0f)
#define SLOT (R_NROOM - 2)      /* salon w tablicy świateł pomieszczeń */
#define D0 STK_D0
#define D1 STK_D1
#define D2 STK_D2
#define DACH 6.76f              /* dach sterówki */
#define TRAPX (-3.5f)           /* przerwa w nadburciu i drzwi salonu */
#define SA (-12.0f)             /* salon: od rufy do dziobu, pół szerokości */
#define SB 6.0f
#define H1 2.72f                /* pół szerokości domku na pokładzie głównym i spacerowym */
#define H2 2.55f
#define SUF (D1 - 0.08f)
#define TAG 771                 /* trap: kształty nieruchome, znikają, gdy statek odpływa */
static struct { int fr, on, cuma, tu, dach, siad, trap; float x, y, z, yaw, py, px, pz, pyaw, hum; } St;
static const float BX = 2297.5f, BZ = 1013.45f; /* miejsce przy molo; dziobem na zachód */
enum { G_KAD, G_DET, G_DAL, G_SRO, G_WNE, G_SZK, G_CUM, G_BAN, G_FUR, G_N };
static GMesh Gs[G_N];
static int gotowe, zKolizji, furtka;

/* ---------------------------------------------------------------- materiały */
#define BIEL 0xFFE4E0D4
#define DRE 0xFFB07A4C
static const KxshMat mBiel = {BIEL, L_PAINT, 0.8f}, mSufit = {0xFFD8D4C8, L_PAINT, 0.7f}, mDeski = {0xFFFFFFFF, L_POKLAD, 0.95f}, mDrewno = {DRE, L_WOOD, 1.4f}, mMos = {0xFFB08A44, L_BRASS, 1},
  mSzyba = {0xFF2A2B28, L_PAINT, 1}, mSwiatlo = {0xFFE0C890, L_PAINT, 1}, mRama = {0xFF8A5A36, L_WOOD, 1.5f};
static const KxshHull KAD = {.bow = 28.6f, .stern = -27.4f, .hw = 3.80f, .deck = D0, .draft = 1.3f, .rake = 0.70f, .counter = 3.2f, .entry = 14.5f, .run = -16.5f, .bulw = 0.55f, .shF = 1.05f, .shA = 0.32f, .paint = 0.22f,
  .bottom = {0xFF7E2E24, L_PAINT, 0.7f}, .side = {0xFF24262A, L_RIVET, 0.55f}, .band = {0xFFE2DED2, L_PAINT, 0.8f}, .in = {0xFFD8D4C8, L_PAINT, 0.8f}, .cap = {0xFF9A6238, L_WOOD, 1.2f}, .planks = {0xFFFFFFFF, L_POKLAD, 0.95f}};
static const KxshRail REL = {{BIEL, L_PAINT, 1}, {0xFF9A6238, L_WOOD, 1.2f}, {0xFFD0CEC4, L_PAINT, 1}, 0.52f, 1.22f, 3};
static const KxshGap TRAP[1] = {{TRAPX - 0.58f, TRAPX + 0.58f, -1}}; /* furtka w lewym nadburciu */
/* schodnie: po parze z tyłu i z przodu na każdy pokład */
#define SCHZ 1.15f
#define SCHW 0.36f
static const KxshGap G1[4] = {{-SCHZ - SCHW, -SCHZ + SCHW, 2}, {SCHZ - SCHW, SCHZ + SCHW, 2}, {-SCHZ - SCHW, -SCHZ + SCHW, 3}, {SCHZ - SCHW, SCHZ + SCHW, 3}};
static const KxshGap SALON[2] = {{SA, SB, 1}, {SA, SB, -1}};
static const float SCH[4][4] = {{-22.7f, D0, -20.7f, D1}, {20.5f, D0, 18.5f, D1}, {-18.6f, D1, -16.6f, D2}, {17.0f, D1, 15.0f, D2}};

/* wszystko, po czym się chodzi i na co się wpada: raz do siatki (o), raz do kolizji (lv) */
#define NOBR 20
static void bryly(MB *o, const KxshLv *lv) {
  float p[NOBR][2]; int n; const float (*q)[2] = (const float (*)[2])p;
  kxsh_hull(o, lv, &KAD, TRAP, 1);
  n = kxsh_outline(-19, 17, H1, 1.7f, 6, p); kxsh_walls(o, lv, q, n, D0, D1, &mBiel, SALON, 2);
  n = kxsh_outline(-20.7f, 18.5f, 3.68f, 2.0f, 6, p); kxsh_plate(o, lv, q, n, D1, 0.08f, &mDeski, &mSufit, &mBiel); kxsh_rail(o, lv, q, n, D1, &REL, G1, 4);
  n = kxsh_outline(-15, 13, H2, 1.7f, 6, p); kxsh_walls(o, lv, q, n, D1, D2, &mBiel, NULL, 0);
  n = kxsh_outline(-16.6f, 15, 3.45f, 1.9f, 6, p); kxsh_plate(o, lv, q, n, D2, 0.08f, &mDeski, &mSufit, &mBiel); kxsh_rail(o, lv, q, n, D2, &REL, G1, 4);
  for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2) kxsh_stair(o, lv, SCH[i][0], SCH[i][1], SCH[i][2], SCH[i][3], s * SCHZ, SCHW - 0.03f, &mDrewno, &REL);
}
static void sciana(const KxshLv *lv, float cx, float cz, float hx, float hz, float y0, float y1) { kxlv_wall(lv->L, lv->frame, 0, cx, cz, hx, hz, 0, y0, y1); }

/* ---------------------------------------------------------------- salon: gdzie okna, drzwi, stoły i siedzenia */
#define NOKN 7
static float okno_x(int i) { return i < 4 ? SA + 1.25f + i * 1.75f : TRAPX + 1.95f + (i - 4) * 2.35f + 0.35f; } /* środki okien po obu burtach */
#define OKW 1.10f
#define OK0 (D0 + 0.50f)
#define OK1 (D0 + 1.12f)
#define DRW 0.52f               /* pół otworu drzwi */
#define DRH 1.10f
typedef struct { float x, d, z, yaw, h; } Siedz; /* h: wysokość siedziska */
static Siedz sie[96]; static int nsie;
static float stolX(int i) { return -0.1f + i * 2.05f; }
static void siedzenie(float x, float d, float z, float yaw, float h) { if (nsie < 96) sie[nsie++] = (Siedz){x, d, z, yaw, h}; }
static void siedzenia(void) {
  if (nsie) return;
  for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) { float a = PI_F * 0.25f + k * PI_F / 2; siedzenie(stolX(i) + sinf(a) * 0.50f, D0, s * 1.55f + cosf(a) * 0.50f, a + PI_F, 0.265f); }
  for (int s = -1; s <= 1; s += 2) { for (int k = -1; k <= 1; k++) siedzenie(-9.0f + k * 0.38f, D0, s * 2.36f, s > 0 ? PI_F : 0, 0.25f); siedzenie(-10.05f, D0, s * 1.55f, PI_F / 2, 0.25f); siedzenie(-7.95f, D0, s * 1.55f, -PI_F / 2, 0.25f); }
  for (int s = -1; s <= 1; s += 2) { /* ławki na pokładach */
    for (int k = 0; k < 6; k++) { float x = -16.4f + k * 6.1f; if (fabsf(x - TRAPX) < 1.8f) x += 2.4f; if (x > SA - 1.5f && x < SB + 1.0f) continue; siedzenie(x - 0.3f, D0, s * (H1 + 0.22f), s > 0 ? 0 : PI_F, 0.25f); siedzenie(x + 0.3f, D0, s * (H1 + 0.22f), s > 0 ? 0 : PI_F, 0.25f); }
    for (int k = 0; k < 6; k++) { float x = -12.6f + k * 4.6f; siedzenie(x - 0.3f, D1, s * (H2 + 0.22f), s > 0 ? 0 : PI_F, 0.25f); siedzenie(x + 0.3f, D1, s * (H2 + 0.22f), s > 0 ? 0 : PI_F, 0.25f); }
    for (int k = -1; k <= 1; k += 2) siedzenie(-24.3f + k * 0.0f, D0, s * 0.95f + k * 0.3f, -PI_F / 2, 0.25f);
  }
}

/* ---------------------------------------------------------------- kolizje */
static void wnetrze_lv(const KxshLv *lv) {
  for (int s = -1; s <= 1; s += 2) { const float z = s * (H1 - 0.05f), a = TRAPX - DRW, b = TRAPX + DRW; sciana(lv, (SA + a) * 0.5f, z, (a - SA) * 0.5f, 0.05f, D0, D1); sciana(lv, (SB + b) * 0.5f, z, (SB - b) * 0.5f, 0.05f, D0, D1); }
  sciana(lv, SA - 0.04f, 0, 0.05f, H1, D0, D1); sciana(lv, SB + 0.04f, 0, 0.05f, H1, D0, D1);
  for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) { sciana(lv, stolX(i), s * 1.55f, 0.27f, 0.27f, D0, D0 + 0.45f); for (int k = 0; k < 4; k++) { float a = PI_F * 0.25f + k * PI_F / 2; sciana(lv, stolX(i) + sinf(a) * 0.52f, s * 1.55f + cosf(a) * 0.52f, 0.08f, 0.08f, D0, D0 + 0.5f); } }
  for (int s = -1; s <= 1; s += 2) { sciana(lv, -9.0f, s * 2.42f, 0.60f, 0.20f, D0, D0 + 0.45f); sciana(lv, -9.0f, s * 1.55f, 0.32f, 0.16f, D0, D0 + 0.4f); sciana(lv, -10.10f, s * 1.55f, 0.16f, 0.17f, D0, D0 + 0.5f); sciana(lv, -7.90f, s * 1.55f, 0.16f, 0.17f, D0, D0 + 0.5f); }
  sciana(lv, -11.05f, 0, 0.17f, 0.98f, D0, D0 + 0.62f); sciana(lv, -11.80f, 0, 0.16f, 0.95f, D0, D1); /* bar i regał */
  sciana(lv, -5.95f, 2.30f, 0.48f, 0.26f, D0, D0 + 0.8f); sciana(lv, -5.95f, -2.05f, 0.60f, 0.16f, D0, D0 + 0.6f); for (int s = -1; s <= 1; s += 2) sciana(lv, -1.72f, s * 2.34f, 0.15f, 0.15f, D0, D0 + 1); sciana(lv, SB - 0.20f, 0, 0.17f, 0.55f, D0, D0 + 1.1f); /* pianino, kredens */
  for (int k = 0; k < 4; k++) sciana(lv, k < 2 ? -6.9f : -0.95f, k & 1 ? 0.95f : -0.95f, 0.07f, 0.07f, D0, D1);
  /* pokład dziobowy: luk, winda kotwiczna, maszt */
  sciana(lv, 23.8f, 0, 0.95f, 0.95f, D0, D0 + 0.42f); sciana(lv, 26.2f, 0, 0.35f, 0.62f, D0, D0 + 0.6f); sciana(lv, 21.75f, 0, 0.17f, 0.17f, D0, D0 + 3); sciana(lv, -18.9f, 0, 0.13f, 0.13f, D1, D1 + 3); sciana(lv, -25.7f, 0, 0.22f, 0.22f, D0, D0 + 0.6f);
  for (int s = -1; s <= 1; s += 2) { sciana(lv, -24.42f, s * 0.95f, 0.16f, 0.62f, D0, D0 + 0.42f); for (int i = 0; i < 4; i++) sciana(lv, -11.9f + i * 4.6f, s * 2.92f, 1.55f, 0.40f, D2, D2 + 1.1f); }
  /* pokład łodziowy: kominy na szybie maszynowym, świetlik, sterówka z dwojgiem drzwi */
  sciana(lv, -0.4f, 0, 5.9f, 1.12f, D2, D2 + 1.4f); sciana(lv, -10.4f, 0, 1.6f, 0.75f, D2, D2 + 0.55f);
  const float a = 7.4f, b = 10.2f, c = 12.9f, w = 1.75f; for (int s = -1; s <= 1; s += 2) { sciana(lv, (a + b) * 0.5f, s * (w - 0.05f), (b - a) * 0.5f, 0.05f, D2, DACH); sciana(lv, (b + 1.02f + c) * 0.5f, s * (w - 0.05f), (c - b - 1.02f) * 0.5f, 0.05f, D2, DACH); sciana(lv, b + 0.06f, s * (w - 0.05f), 0.08f, 0.05f, D2, DACH); }
  sciana(lv, a, 0, 0.05f, w, D2, DACH); sciana(lv, b, 0, 0.05f, w, D2, DACH); sciana(lv, c, 0, 0.05f, w, D2, DACH); sciana(lv, 12.35f, 0, 0.16f, 0.30f, D2, D2 + 0.8f); sciana(lv, 12.55f, -0.95f, 0.12f, 0.12f, D2, D2 + 0.8f); sciana(lv, 10.45f, 0, 0.20f, 0.62f, D2, D2 + 0.6f);
  siedzenia(); for (int i = 0; i < nsie; i++) { const Siedz *q = &sie[i]; if (q->d > D1 + 0.1f || (q->x > SA && q->x < SB && fabsf(q->z) < H1) || q->x < -23) continue; if (i & 1) continue; }
  for (int i = 0; i + 1 < nsie; i++) { const Siedz *q = &sie[i]; const float w0 = q->d > D1 - 0.1f ? H2 : H1; if (fabsf(fabsf(q->z) - w0 - 0.22f) > 0.01f || fabsf(sie[i + 1].x - q->x - 0.6f) > 0.01f) continue; sciana(lv, q->x + 0.3f, q->z - (q->z > 0 ? 0.06f : -0.06f), 0.62f, 0.13f, q->d, q->d + 0.42f); }
}
static void trap_lv(int on) {
  if (St.trap == on || !Ko.lv) return; St.trap = on; if (!on) { kxlv_drop(Ko.lv, TAG); return; }
  const float x = BX - TRAPX, za = BZ + KAD.hw - 0.25f, zb = 1019.75f, m = (za + zb) * 0.5f, h = (zb - za) * 0.5f, ya = St.y + D0, yb = mi_ground(x, 60, zb); /* yaw -90: lokalne +x = +z świata */
  kxlv_floor(Ko.lv, 0, TAG, x, m, h, 0.46f, -PI_F / 2, ya, yb); for (int s = -1; s <= 1; s += 2) kxlv_wall(Ko.lv, 0, TAG, x + s * 0.50f, (za + 1018.45f) * 0.5f, 0.03f, (1018.45f - za) * 0.5f, 0, yb - 0.4f, ya + 1.2f);
}
void stk_levels(void) {
  if (!Ko.lv) return; if (!zKolizji) { St.fr = kxlv_frame(Ko.lv, 31); KxshLv lv = {Ko.lv, St.fr}; bryly(NULL, &lv); wnetrze_lv(&lv); furtka = kxlv_wall(Ko.lv, St.fr, 0, TRAPX, -3.76f, 0.60f, 0.05f, 0, D0, D0 + 0.6f); zKolizji = 1; }
  stk_place(BX, BZ, PI_F, 1);
}
int stk_frame(void) { return St.on ? St.fr : 0; }
int stk_aboard(void) { return St.tu ? St.dach ? 2 : 1 : 0; }
void stk_berth(float *x, float *z, float *yaw) { *x = BX; *z = BZ; *yaw = PI_F; }
void stk_world(float lx, float ly, float lz, float *x, float *y, float *z) { float o[3]; kxlv_world(Ko.lv, St.fr, lx, ly, lz, o); *x = o[0]; *y = o[1]; *z = o[2]; }
void stk_place(float x, float z, float yaw, int moored) { St.on = 1; St.x = St.px = x; St.z = St.pz = z; St.yaw = St.pyaw = yaw; St.y = St.py = mi_water(x, z); if (St.cuma != moored) city_lamps_dirty(); St.cuma = moored; kxlv_jump(Ko.lv, St.fr, x, St.y, z, yaw, 0); trap_lv(0); kxlv_enable(Ko.lv, furtka, !moored); } /* trap kładzie stk_update, gdy znane jest nabrzeże */
void stk_steer(float x, float z, float yaw) { if (St.cuma) { St.cuma = 0; trap_lv(0); kxlv_enable(Ko.lv, furtka, 1); city_lamps_dirty(); } St.x = x; St.z = z; St.yaw = yaw; }

/* ---------------------------------------------------------------- bryły: pomocnicze */
static void bx3(MB *o, float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(o, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void rzecz(MB *o, int md, float x, float y, float z, float yaw, float s, uint32_t a, uint32_t b) { int n0 = o->n; model_add(o, md, x, y, z, yaw, s, 0xFFFFFFFFu); if (a) vert_dye(o->v + n0, o->n - n0, a, b); }
static void lawka(MB *o, float x, float y, float z, float yaw, float hl) { /* biała ławka pokładowa z listew */
  static MB t; mb_reset(&t); mb_paint(0xFF2A2C2E, L_PAINT); for (int s = -1; s <= 1; s += 2) { const float e = s * (hl - 0.10f); mb_beam(&t, v3(e, 0, 0.10f), v3(e, 0.235f, 0.09f), 0.013f); mb_beam(&t, v3(e, 0, -0.13f), v3(e, 0.50f, -0.17f), 0.013f); mb_beam(&t, v3(e, 0.225f, -0.14f), v3(e, 0.225f, 0.12f), 0.012f); }
  mb_paint(0xFFC08A58, L_WOOD); P_.uvs = 1.3f; for (int i = 0; i < 5; i++) { float q = -0.11f + i * 0.052f; bx3(&t, -hl, 0.238f, q - 0.021f, hl, 0.254f, q + 0.021f); } for (int i = 0; i < 4; i++) { float yy = 0.30f + i * 0.055f, q = -0.142f - i * 0.0075f; bx3(&t, -hl, yy, q - 0.008f, hl, yy + 0.042f, q + 0.008f); }
  mb_append_tf(o, &t, m4_mul(m4_translate(x, y, z), m4_roty(yaw)));
}
static void leza(MB *o, float x, float y, float z, float yaw) { /* leżak z płótnem w pasy */
  static MB t; mb_reset(&t); mb_paint(0xFFB07A4C, L_WOOD); for (int s = -1; s <= 1; s += 2) { const float e = s * 0.15f; mb_beam(&t, v3(e, 0.02f, 0.34f), v3(e, 0.50f, -0.30f), 0.012f); mb_beam(&t, v3(e * 1.14f, 0.015f, -0.30f), v3(e * 1.14f, 0.24f, 0.24f), 0.012f); mb_beam(&t, v3(e * 1.14f, 0.0f, -0.32f), v3(e, 0.34f, -0.12f), 0.010f); } mb_beam(&t, v3(-0.17f, 0.50f, -0.30f), v3(0.17f, 0.50f, -0.30f), 0.013f); mb_beam(&t, v3(-0.18f, 0.24f, 0.24f), v3(0.18f, 0.24f, 0.24f), 0.013f);
  for (int k = 0; k < 6; k++) { mb_paint(k & 1 ? 0xFFE8E0CC : 0xFF2E4E72, L_CLOTH); V3 g[7 * 2]; for (int j = 0; j < 7; j++) { float u = j / 6.0f, yy = 0.50f + (0.24f - 0.50f) * u - 0.17f * 4 * u * (1 - u) * 0.75f, zz = -0.30f + 0.54f * u; for (int i = 0; i < 2; i++) g[j * 2 + i] = v3(-0.132f + (k + i) * 0.044f, yy, zz); } mb_sheet(&t, g, 2, 7, 0.1f, 1, 1); }
  mb_append_tf(o, &t, m4_mul(m4_translate(x, y, z), m4_roty(yaw)));
}
static void szalupa(MB *o, float x, float y, float z, int s) { /* łódź pod brezentem na kozłach i w żurawikach */
  static const KxshHull L = {.bow = 1.50f, .stern = -1.50f, .hw = 0.44f, .deck = 0.46f, .draft = 0.02f, .rake = 0.30f, .entry = 0.15f, .run = -0.15f, .bulw = 0, .shF = 0.10f, .shA = 0.10f, .sharp = 1, .paint = 0.06f, .bottom = {0xFFB8B4A8, L_PAINT, 1}, .side = {0xFFECE8DE, L_PAINT, 1}, .planks = {0, -1, 1}};
  MB t; mb_init(&t); kxsh_hull(&t, NULL, &L, NULL, 0); for (int i = 0; i < t.n; i++) { t.v[i].p[1] += 0.0f; float q = fabsf(t.v[i].p[0]) / 1.5f; if (t.v[i].p[1] < 0.10f) t.v[i].p[2] *= 0.75f + 0.1f * (1 - q); }
  enum { NU = 13, NV = 7 }; V3 g[NU * NV]; for (int j = 0; j < NV; j++) for (int i = 0; i < NU; i++) { float u = -1 + 2.0f * i / (NU - 1), v = -1 + 2.0f * j / (NV - 1), xx = u * 1.50f, hw = kxsh_half(&L, xx * 0.985f, 0.46f) + 0.012f, dip = 0.018f * sinf(i * PI_F / 1.5f); g[j * NU + i] = v3(xx, 0.46f + kxsh_sheer(&L, xx) * 0.85f + 0.16f * (1 - v * v) * (1 - 0.55f * u * u) + dip * (1 - v * v) - 0.02f * fabsf(v), v * hw); }
  mb_paint(0xFFA8A08C, L_CLOTH); P_.uvs = 1; mb_sheet(&t, g, NU, NV, 3, 1, 1); mb_paint(0xFF7A5434, L_WOOD); for (int e = -1; e <= 1; e += 2) { V3 pr = v3(0, 0, 0); for (int i = 0; i <= 12; i++) { float xx = -1.5f + 3.0f * i / 12; V3 q = v3(xx, 0.445f + kxsh_sheer(&L, xx) * 0.85f, e * (kxsh_half(&L, xx, 0.445f) + 0.008f)); if (i) mb_beam(&t, pr, q, 0.013f); pr = q; } }
  mb_append_tf(o, &t, m4_translate(x, y + 0.30f, z)); mb_free(&t);
  for (int e = -1; e <= 1; e += 2) { const float X = x + e * 0.85f, Z = z + s * 0.42f; mb_paint(0xFF6A4A30, L_WOOD); bx3(o, X - 0.05f, y, z - 0.30f, X + 0.05f, y + 0.24f, z + 0.30f); mb_paint(BIEL, L_PAINT); /* żurawik: słup i gięte ramię */ const float XX = x + e * 1.28f; mb_cyl(o, v3(XX, y, Z), 0.045f, 0.036f, 0.95f, 8, 0); V3 pr = v3(XX, y + 0.95f, Z); for (int i = 1; i <= 7; i++) { float a = i / 7.0f * 1.75f; V3 q = v3(XX - e * 0.02f * i, y + 0.95f + 0.42f * sinf(a), Z - s * 0.42f * (1 - cosf(a))); mb_beam(o, pr, q, 0.027f - 0.0015f * i); pr = q; }
    mb_paint(0xFF8A6A44, L_WOOD); mb_sphere(o, v3(pr.x, pr.y - 0.08f, pr.z), 0.045f, 0.06f, 0.03f, 8); mb_paint(0xFFC8B48C, L_CLOTH); mb_wire(o, pr, v3(x + e * 1.26f, y + 0.30f + 0.50f, z), 0.007f); mb_wire(o, v3(pr.x + 0.02f, pr.y - 0.1f, pr.z), v3(XX, y + 0.35f, Z), 0.005f); }
}
static void nawiewnik(MB *o, float x, float y, float z, float yaw, float s) { /* fajka wentylacyjna z czerwonym gardłem */
  MB t; mb_init(&t); mb_paint(0xFFE0DACA, L_PAINT); mb_cyl(&t, v3(0, 0, 0), 0.115f, 0.105f, 0.62f, 14, 0); mb_cyl(&t, v3(0, 0, 0), 0.15f, 0.12f, 0.05f, 14, 2); enum { K = 6, S = 14 }; V3 r[K + 1][S];
  for (int k = 0; k <= K; k++) { float a = 1.5707963f * k / K, R = 0.105f + 0.10f * powf((float)k / K, 1.6f); V3 c = v3(0, 0.62f + 0.17f * sinf(a), 0.17f * (1 - cosf(a))), u = v3(0, -sinf(a), cosf(a)); for (int i = 0; i < S; i++) { float q = 2 * PI_F * i / S; r[k][i] = v3(c.x + cosf(q) * R, c.y - u.y * 0 + sinf(q) * R * -u.y + 0, c.z + sinf(q) * R * u.z); if (k == 0) r[k][i] = v3(cosf(q) * R, 0.62f, sinf(q) * R); else { V3 f = v3(0, cosf(a), sinf(a)), g = v3(0, -f.z, f.y); r[k][i] = v3(cosf(q) * R, c.y + g.y * sinf(q) * R, c.z + g.z * sinf(q) * R); } } }
  for (int k = 0; k < K; k++) for (int i = 0; i < S; i++) { int j = (i + 1) % S; mb_paint(0xFFE0DACA, L_PAINT); mb_quad_world(&t, r[k][j], r[k][i], r[k + 1][i], r[k + 1][j]); mb_paint(0xFF9A2C22, L_PAINT); if (k >= K - 3) mb_quad_world(&t, r[k][i], r[k][j], r[k + 1][j], r[k + 1][i]); }
  mb_paint(0xFF4A1610, L_PAINT); { V3 c = v3(0, 0, 0); for (int i = 0; i < S; i++) c = v3add(c, v3mul(r[K - 3][i], 1.0f / S)); static const float U[2] = {0.5f, 0.5f}; for (int i = 0; i < S; i++) mb_tri(&t, c, r[K - 3][i], r[K - 3][(i + 1) % S], U, U, U), mb_tri(&t, c, r[K - 3][(i + 1) % S], r[K - 3][i], U, U, U); }
  mb_append_tf(o, &t, m4_mul(m4_translate(x, y, z), m4_mul(m4_roty(yaw), m4_scale(s, s, s)))); mb_free(&t);
}
static void komin(MB *o, float x, float y) { /* owalny, pochylony ku rufie: kremowy, z czerwoną opaską i czarnym wierzchem */
  static const float Y[7] = {0, 0.10f, 2.35f, 2.36f, 2.75f, 2.76f, 3.55f}; static const uint32_t C[3] = {0xFFD0A868, 0xFF9A2A20, 0xFF1C1B1C}; const float a = 0.92f, b = 0.70f, k = -0.11f;
  for (int q = 0; q < 3; q++) { mb_paint(C[q], L_PAINT); P_.uvs = 1; static const int I[3][2] = {{1, 2}, {3, 4}, {5, 6}}; MbRing r[2]; for (int e = 0; e < 2; e++) { float h = Y[I[q][e]]; r[e] = (MbRing){y + h, x + k * h, 0, a, b}; } mb_loft(o, r, 2, 28, 2, 0); }
  mb_paint(0xFF1C1B1C, L_PAINT); { MbRing r[3] = {{y + 3.55f, x + k * 3.55f, 0, a + 0.05f, b + 0.05f}, {y + 3.63f, x + k * 3.63f, 0, a + 0.05f, b + 0.05f}, {y + 3.66f, x + k * 3.66f, 0, a - 0.06f, b - 0.06f}}; mb_loft(o, r, 3, 28, 2, 1); MbRing w[2] = {{y + 3.66f, x + k * 3.66f, 0, a - 0.06f, b - 0.06f}, {y + 3.2f, x + k * 3.2f, 0, a - 0.10f, b - 0.10f}}; mb_paint(0xFF0A0A0A, L_PAINT); mb_loft(o, w, 2, 20, 2, 2); }
  mb_paint(0xFFD0A868, L_PAINT); { MbRing r[2] = {{y, x, 0, a + 0.16f, b + 0.16f}, {y + 0.12f, x, 0, a + 0.02f, b + 0.02f}}; mb_loft(o, r, 2, 28, 2, 0); }
  /* gwizdek parowy z rurą na przedniej ścianie, drabinka na tylnej, odciągi */
  mb_paint(0xFFB08A44, L_BRASS); mb_beam(o, v3(x + a + 0.05f, y + 0.1f, 0.12f), v3(x + a + 0.05f + k * 2.6f, y + 2.7f, 0.12f), 0.022f); mb_cyl(o, v3(x + a + 0.09f + k * 2.6f, y + 2.7f, 0.12f), 0.05f, 0.05f, 0.17f, 10, 3); mb_cyl(o, v3(x + a + 0.09f + k * 2.6f, y + 2.89f, 0.12f), 0.05f, 0.02f, 0.07f, 10, 3);
  mb_paint(0xFF6A5436, L_PAINT); for (int s = -1; s <= 1; s += 2) mb_beam(o, v3(x - a - 0.05f, y + 0.1f, s * 0.11f), v3(x - a - 0.05f + k * 3.4f, y + 3.5f, s * 0.11f), 0.010f); for (int i = 0; i < 22; i++) { float h = 0.2f + i * 0.15f; mb_wire(o, v3(x - a - 0.05f + k * h, y + h, -0.11f), v3(x - a - 0.05f + k * h, y + h, 0.11f), 0.008f); }
  mb_paint(0xFF50504C, L_PAINT); for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) mb_wire(o, v3(x + e * 0.55f + k * 2.9f, y + 2.9f, s * 0.55f), v3(x + e * 1.9f, y - (fabsf(x + e * 1.9f + 0.4f) < 5.8f ? -0.6f : 0), s * (fabsf(x + e * 1.9f + 0.4f) < 5.8f ? 1.05f : 1.9f)), 0.006f);
}
static void maszt(MB *o, float x, float y0, float y1, int przod) {
  const float k = -0.045f, h = y1 - y0; mb_paint(0xFFC89A58, L_WOOD); P_.uvs = 1.2f; { MbRing r[4] = {{y0, x, 0, 0.13f, 0.13f}, {y0 + h * 0.55f, x + k * h * 0.55f, 0, 0.105f, 0.105f}, {y0 + h * 0.56f, x + k * h * 0.56f, 0, 0.075f, 0.075f}, {y1, x + k * h, 0, 0.035f, 0.035f}}; mb_loft(o, r, 4, 12, 2, 2); }
  mb_paint(BIEL, L_PAINT); mb_cyl(o, v3(x, y0, 0), 0.20f, 0.17f, 0.12f, 14, 2); const float yr = y0 + h * 0.58f, xr = x + k * h * 0.58f; mb_paint(0xFFC89A58, L_WOOD); mb_beam(o, v3(xr, yr + 0.9f, -1.0f), v3(xr, yr + 0.9f, 1.0f), 0.028f);
  mb_paint(0xFF40403C, L_PAINT); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) mb_wire(o, v3(xr, yr, 0), v3(x - 0.9f + i * 0.75f, y0 + 0.02f, s * (przod ? 2.55f - i * 0.12f : 2.9f)), 0.008f); for (int s = -1; s <= 1; s += 2) for (int j = 1; j < 9; j++) { float t = j / 9.6f; V3 a = v3(x - 0.9f + (xr - x + 0.9f) * t, y0 + (yr - y0) * t, s * (przod ? 2.55f : 2.9f) * (1 - t)), b = v3(x + 0.6f + (xr - x - 0.6f) * t, a.y, s * (przod ? 2.31f : 2.9f) * (1 - t)); mb_wire(o, a, b, 0.005f); }
  if (przod) { /* bocianie gniazdo i bom ładunkowy */ mb_paint(BIEL, L_PAINT); mb_cyl(o, v3(xr, yr - 0.62f, 0), 0.24f, 0.29f, 0.42f, 16, 1); mb_paint(0xFF9A6238, L_WOOD); mb_cyl(o, v3(xr, yr - 0.20f, 0), 0.31f, 0.31f, 0.03f, 16, 3); mb_paint(0xFFC89A58, L_WOOD); mb_beam(o, v3(x + 0.15f, y0 + 0.9f, 0), v3(x + 3.6f, y0 + 3.3f, 0), 0.05f); mb_paint(0xFF40403C, L_PAINT); mb_wire(o, v3(x + 3.6f, y0 + 3.3f, 0), v3(xr, yr, 0), 0.007f); mb_wire(o, v3(x + 3.55f, y0 + 3.25f, 0), v3(x + 3.55f, y0 + 1.1f, 0), 0.007f); mb_paint(0xFF2A2A2A, L_PAINT); mb_sphere(o, v3(x + 3.55f, y0 + 1.05f, 0), 0.05f, 0.09f, 0.04f, 8); }
}
static void koluszko(MB *o, V3 p, V3 n) { /* koło ratunkowe */
  enum { K = 20, S = 8 }; const float R = 0.145f, r = 0.036f; V3 t = v3norm(v3(n.z, 0, -n.x)), u = v3(0, 1, 0); for (int i = 0; i < K; i++) for (int j = 0; j < S; j++) { V3 q[4]; static const int A[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}}; for (int e = 0; e < 4; e++) { float a = 2 * PI_F * (i + A[e][0]) / K, b = 2 * PI_F * (j + A[e][1]) / S, m = R + r * cosf(b); q[e] = v3add(p, v3add(v3add(v3mul(t, cosf(a) * m), v3mul(u, sinf(a) * m)), v3mul(n, r * sinf(b) + r))); } mb_paint(i % 5 == 0 ? 0xFFB03024 : 0xFFE8E4DA, L_PAINT); mb_quad_world(o, q[0], q[1], q[2], q[3]); }
}
static void pachol(MB *o, float x, float y, float z) { mb_paint(0xFF1E1F22, L_PAINT); bx3(o, x - 0.26f, y, z - 0.09f, x + 0.26f, y + 0.03f, z + 0.09f); for (int s = -1; s <= 1; s += 2) { mb_cyl(o, v3(x + s * 0.15f, y + 0.02f, z), 0.062f, 0.055f, 0.19f, 12, 0); mb_cyl(o, v3(x + s * 0.15f, y + 0.21f, z), 0.08f, 0.08f, 0.035f, 12, 3); } mb_paint(0xFFB8A278, L_CLOTH); P_.uvs = 5; for (int i = 0; i < 4; i++) mb_cyl(o, v3(x + (i & 1 ? 0.15f : -0.15f), y + 0.05f + i * 0.035f, z), 0.088f, 0.088f, 0.032f, 12, 3); }
static void drzwi_kab(MB *o, V3 p, V3 n) { kxsh_box(o, p, n, 0, 0, 0, 0, 0, 0, 0); mb_paint(0xFF8A5A36, L_WOOD); P_.uvs = 1.4f; kxsh_box(o, p, n, -0.27f, 0.27f, 0, 1.08f, 0, 0.018f, 7); mb_paint(0xFF9C6A42, L_WOOD); P_.uvs = 1.6f; kxsh_box(o, p, n, -0.225f, 0.225f, 0.03f, 1.045f, 0, 0.030f, 7); kxsh_porthole(o, v3add(p, v3add(v3mul(n, 0.030f), v3(0, 0.78f, 0))), n, 0.075f, &mMos, &mSwiatlo, 0.5f); mb_paint(0xFFB08A44, L_BRASS); kxsh_box(o, p, n, 0.16f, 0.20f, 0.47f, 0.56f, 0.03f, 0.038f, 7); V3 k = v3add(p, v3add(v3mul(n, 0.055f), v3(n.z * 0.18f, 0.52f, -n.x * 0.18f))); mb_sphere(o, k, 0.019f, 0.019f, 0.019f, 8); mb_paint(0xFF6A4A30, L_WOOD); kxsh_box(o, p, n, -0.25f, 0.25f, 0, 0.025f, 0, 0.10f, 7); }
static void zarowka(MB *o, float x, float y, float z) { mb_paint(0xFFB08A44, L_BRASS); mb_cyl(o, v3(x, y - 0.035f, z), 0.035f, 0.05f, 0.035f, 10, 1); mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 0.95f; P_.flags = VF_NIGHT; mb_sphere(o, v3(x, y - 0.065f, z), 0.034f, 0.038f, 0.034f, 10); }
static unsigned los(unsigned a) { a = (a ^ 61u) ^ (a >> 16); a *= 9u; a ^= a >> 4; a *= 0x27d4eb2du; return a ^ (a >> 15); }

/* ---------------------------------------------------------------- kadłub, domki, okna */
static void kadlub(MB *o) {
  bryly(o, NULL);
  /* bulaje w burtach: dwa rzędy, część świeci po zmroku */
  for (int s = -1; s <= 1; s += 2) for (int r = 0; r < 2; r++) for (int i = 0; i < 36; i++) {
    float x = -20.5f + i * 1.22f + r * 0.61f, y = r ? 0.88f : 1.74f; if (x > 22.5f - r * 2.5f || (r && x < -17.5f)) continue; if (!r && fabsf(x - TRAPX) < 0.2f) continue; unsigned h = los((unsigned)(i * 7 + r * 131 + (s > 0) * 977)); int lit = h % 5 < 2;
    V3 n = kxsh_normal(&KAD, x, y, s), p = v3(x, y, s * kxsh_half(&KAD, x, y)); kxsh_porthole(o, p, n, 0.115f, &mMos, lit ? &mSwiatlo : &mSzyba, lit ? 0.75f : 0);
  }
  { /* złota linia pod nadburciem i nazwa na dziobie oraz rufie */
    for (int s = -1; s <= 1; s += 2) {
      mb_paint(0xFFC09A4C, L_PAINT); V3 pa = v3(0, 0, 0), pb = pa; for (int i = 0; i <= 60; i++) { float x = -26.6f + i * (28.9f + 26.6f) / 60, y = D0 + kxsh_sheer(&KAD, x) * 0.85f - 0.10f, b = kxsh_half(&KAD, x, y) + 0.006f; V3 a = v3(x, y, s * b), c = v3(x, y + 0.035f, s * (kxsh_half(&KAD, x, y + 0.035f) + 0.006f)); if (i) { if (s > 0) mb_quad_world(o, pa, a, c, pb); else mb_quad_world(o, a, pa, pb, c); } pa = a; pb = c; }
      const float uv[4] = {FAB_UV(FAB_STATEK)}, u0 = uv[0] + 0.010f, u1 = uv[2] - 0.010f, v0 = uv[1] + 0.012f, v1 = uv[1] + (uv[3] - uv[1]) * 0.62f; enum { K = 10 }; const float xa = 18.6f, xb = 25.4f, ya = 1.86f, h = 0.62f; mb_paint(0xFFFFFFFF, L_FABULA); /* napis idzie po krzywiźnie burty */
      for (int i = 0; i < K; i++) { float t0 = (float)i / K, t1 = (float)(i + 1) / K, X0 = xa + (xb - xa) * t0, X1 = xa + (xb - xa) * t1, Y0 = ya + kxsh_sheer(&KAD, X0) * 0.8f, Y1 = ya + kxsh_sheer(&KAD, X1) * 0.8f; V3 q[4] = {v3(X0, Y0, 0), v3(X1, Y1, 0), v3(X1, Y1 + h, 0), v3(X0, Y0 + h, 0)}; for (int e = 0; e < 4; e++) q[e].z = s * (kxsh_half(&KAD, q[e].x, q[e].y) + 0.010f);
        if (s > 0) mb_quad(o, q[0], q[1], q[2], q[3], u0 + (u1 - u0) * t0, v0, u0 + (u1 - u0) * t1, v1); else mb_quad(o, q[1], q[0], q[3], q[2], u0 + (u1 - u0) * (1 - t1), v0, u0 + (u1 - u0) * (1 - t0), v1); }
    }
    { const float uv[4] = {FAB_UV(FAB_STATEK)}; enum { K = 12 }; const float y0 = 1.62f, h = 0.58f; mb_paint(0xFFFFFFFF, L_FABULA); for (int i = 0; i < K; i++) { float t0 = (float)i / K, t1 = (float)(i + 1) / K, z0 = -1.16f + 2.32f * t0, z1 = -1.16f + 2.32f * t1; V3 q[4] = {v3(0, y0, z0), v3(0, y0, z1), v3(0, y0 + h, z1), v3(0, y0 + h, z0)}; for (int e = 0; e < 4; e++) { float a = -28.5f, b = -20; for (int it = 0; it < 22; it++) { float m = (a + b) * 0.5f; if (kxsh_half(&KAD, m, q[e].y) < fmaxf(fabsf(q[e].z), 0.10f)) a = m; else b = m; } q[e].x = a - 0.012f; } mb_quad(o, q[0], q[1], q[2], q[3], uv[0] + (uv[2] - uv[0]) * t0, uv[1] + 0.004f, uv[0] + (uv[2] - uv[0]) * t1, uv[3] - 0.004f); } }
  }
  /* domek na pokładzie głównym: ściany salonu z prawdziwymi oknami, dalej kabiny */
  for (int s = -1; s <= 1; s += 2) {
    const V3 n = v3(0, 0, (float)s); const float zo = s * H1, zi = s * (H1 - 0.08f); float a = SA; const int nz = s > 0 ? 32 : 16;
#define MUR(X0, X1, Y0, Y1) do { mb_paint(BIEL, L_PAINT); P_.uvs = 0.8f; mb_box_faces(o, v3(X0, Y0, fminf(zo, zi)), v3(X1, Y1, fmaxf(zo, zi)), nz); } while (0)
    float g[NOKN + 1][3]; int ng = 0; for (int i = 0; i < NOKN; i++) { float x = okno_x(i); if (ng == 4) { g[ng][0] = TRAPX - DRW; g[ng][1] = TRAPX + DRW; g[ng++][2] = 1; } g[ng][0] = x - OKW * 0.5f; g[ng][1] = x + OKW * 0.5f; g[ng++][2] = 0; }
    for (int i = 0; i < ng; i++) { MUR(a, g[i][0], D0, D1); if (g[i][2] > 0) MUR(g[i][0], g[i][1], D0 + DRH, D1); else { MUR(g[i][0], g[i][1], D0, OK0); MUR(g[i][0], g[i][1], OK1, D1); } a = g[i][1]; } MUR(a, SB, D0, D1);
    for (int i = 0; i < ng; i++) { const float x0 = g[i][0], x1 = g[i][1], y0 = g[i][2] > 0 ? D0 : OK0, y1 = g[i][2] > 0 ? D0 + DRH : OK1; mb_paint(0xFF8A5A36, L_WOOD); P_.uvs = 1.4f; const float q0 = fminf(zo, zi) - 0.022f, q1 = fmaxf(zo, zi) + 0.022f; bx3(o, x0 - 0.045f, y0, q0, x0 + 0.012f, y1, q1); bx3(o, x1 - 0.012f, y0, q0, x1 + 0.045f, y1, q1); bx3(o, x0 - 0.045f, y1 - 0.012f, q0, x1 + 0.045f, y1 + 0.045f, q1); if (g[i][2] <= 0) { bx3(o, x0 - 0.06f, y0 - 0.035f, q0 - 0.02f, x1 + 0.06f, y0 + 0.008f, q1 + 0.02f); bx3(o, (x0 + x1) * 0.5f - 0.012f, y0, (zo + zi) * 0.5f - 0.014f, (x0 + x1) * 0.5f + 0.012f, y1, (zo + zi) * 0.5f + 0.014f); } else { mb_paint(0xFFB08A44, L_BRASS); bx3(o, x0, D0, q0, x1, D0 + 0.014f, q1);
        for (int e = -1; e <= 1; e += 2) { /* skrzydła odhaczone na zewnątrz */ V3 p = v3((e < 0 ? x0 : x1) + e * 0.30f, D0, zo + s * 0.028f); mb_paint(0xFF9C6A42, L_WOOD); P_.uvs = 1.5f; kxsh_box(o, p, n, -0.255f, 0.255f, 0.01f, 1.09f, 0, 0.034f, 7); mb_paint(0xFF26323A, L_PAINT); kxsh_box(o, p, n, -0.16f, 0.16f, 0.52f, 0.98f, 0.034f, 0.037f, 1); mb_paint(0xFF8A5A36, L_WOOD); kxsh_box(o, p, n, -0.16f, 0.16f, 0.10f, 0.42f, 0.034f, 0.044f, 7); } } }
    for (int b = 0; b < 2; b++) for (float x = b ? SB + 0.75f : -18.1f; x < (b ? 15.0f : SA - 0.5f); x += 1.28f) { int i = (int)((x + 40) / 1.28f); unsigned h = los((unsigned)(i * 13 + (s > 0) * 71 + 5)); V3 p = v3(x, D0, zo); if (i % 4 == 1) drzwi_kab(o, p, n); else { int lit = h % 3 == 0; kxsh_window(o, v3(x, D0 + 0.58f, zo), n, 0.40f, 0.48f, &mRama, lit ? &mSwiatlo : &mSzyba, lit ? 0.6f : 0); } }
    for (float x = -13.9f; x < 11.2f; x += 1.28f) { int i = (int)((x + 40) / 1.28f); unsigned h = los((unsigned)(i * 17 + (s > 0) * 171 + 9)); if (i % 4 == 2) drzwi_kab(o, v3(x, D1, s * H2), n); else { int lit = h % 3 == 0; kxsh_window(o, v3(x, D1 + 0.56f, s * H2), n, 0.44f, 0.50f, &mRama, lit ? &mSwiatlo : &mSzyba, lit ? 0.6f : 0); } }
  }
  /* zaokrąglone przody domków i ściany rufowe */
  for (int k = 0; k < 2; k++) { const float y = k ? D1 : D0, hw = k ? H2 : H1, x1 = k ? 13.0f : 17.0f, r = 1.7f, x0 = k ? -15.0f : -19.0f; for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) { float a = (i ? 1.05f : 0.42f); V3 n = v3(sinf(a), 0, s * cosf(a)); kxsh_window(o, v3(x1 - r + r * sinf(a) * 0.990f, y + 0.56f, s * (hw - r + r * cosf(a) * 0.990f)), n, 0.42f, 0.50f, &mRama, i ? &mSwiatlo : &mSzyba, i ? 0.6f : 0); }
    for (int i = -1; i <= 1; i++) if (i) kxsh_window(o, v3(x1, y + 0.56f, i * 0.56f), v3(1, 0, 0), 0.44f, 0.50f, &mRama, &mSwiatlo, 0.6f); drzwi_kab(o, v3(x1, y, 0), v3(1, 0, 0)); drzwi_kab(o, v3(x0, y, 0), v3(-1, 0, 0)); for (int s = -1; s <= 1; s += 2) kxsh_window(o, v3(x0, y + 0.56f, s * 1.75f), v3(-1, 0, 0), 0.44f, 0.50f, &mRama, &mSzyba, 0); }
  /* sterówka: ściana do pasa, szyby dookoła, dach z okapem; za nią kabina kapitana */
  { const float a = 7.4f, b = 10.2f, c = 12.9f, w = 1.75f, p0 = D2 + 0.55f, p1 = D2 + 1.12f; mb_paint(0xFF9A6A42, L_WOOD); P_.uvs = 1.1f; const uint32_t W = 0xFF9A6A42;
    for (int s = -1; s <= 1; s += 2) { const float z0 = s > 0 ? w - 0.07f : -w, z1 = s > 0 ? w : -w + 0.07f; mb_paint(W, L_WOOD); P_.uvs = 1.1f; bx3(o, a, D2, z0, b + 0.14f, DACH, z1); bx3(o, b + 1.02f, D2, z0, c, p0, z1); bx3(o, b + 1.02f, p1, z0, c, DACH, z1); bx3(o, b + 0.14f, D2 + 1.10f, z0, b + 1.02f, DACH, z1); for (float x = b + 1.02f; x < c + 0.01f; x += (c - b - 1.02f) / 2) bx3(o, x - 0.028f, p0, z0, x + 0.028f, p1, z1); kxsh_window(o, v3(a + 0.75f, D2 + 0.56f, s * w), v3(0, 0, (float)s), 0.44f, 0.48f, &mRama, &mSwiatlo, 0.6f); drzwi_kab(o, v3(a + 1.75f, D2, s * w), v3(0, 0, (float)s)); koluszko(o, v3(b - 0.35f, D2 + 0.62f, s * w), v3(0, 0, (float)s)); }
    mb_paint(W, L_WOOD); P_.uvs = 1.1f; bx3(o, a, D2, -w, a + 0.06f, DACH, w); bx3(o, b - 0.03f, D2, -w, b + 0.03f, DACH, w); bx3(o, c - 0.07f, D2, -w, c, p0, w); bx3(o, c - 0.07f, p1, -w, c, DACH, w); for (int i = 0; i <= 4; i++) { float z = -w + 0.035f + (2 * w - 0.07f) * i / 4; bx3(o, c - 0.07f, p0, z - 0.03f, c, p1, z + 0.03f); }
    float q[NOBR][2]; int n = kxsh_outline(a - 0.10f, c + 0.32f, w + 0.22f, 0.5f, 4, q); static const KxshMat DM = {0xFFB8B4A6, L_PAINT, 0.8f}; kxsh_plate(o, NULL, (const float (*)[2])q, n, DACH + 0.07f, 0.09f, &DM, &mSufit, &mBiel);
    mb_paint(BIEL, L_PAINT); mb_cyl(o, v3(11.9f, DACH + 0.07f, 0), 0.05f, 0.05f, 0.26f, 10, 0); mb_paint(0xFF3A3C40, L_PAINT); mb_cyl_x(o, v3(11.92f, DACH + 0.44f, 0), 0.155f, 0.24f, 16, 1); mb_paint(0xFFE8F0F0, L_CHROME); mb_cyl_x(o, v3(12.03f, DACH + 0.44f, 0), 0.14f, 0.03f, 16, 3); mb_paint(0xFFB08A44, L_BRASS); mb_cyl(o, v3(9.6f, DACH + 0.07f, 0), 0.09f, 0.07f, 0.42f, 12, 2); mb_sphere(o, v3(9.6f, DACH + 0.55f, 0), 0.09f, 0.08f, 0.09f, 12); }
}
/* ---------------------------------------------------------------- wyposażenie pokładów */
static void detale(MB *o) {
  for (int s = -1; s <= 1; s += 2) { /* słupki podpierające pokłady, lampy pod nimi, koła ratunkowe */
    for (float x = -20.4f; x < 16.8f; x += 2.44f) { mb_paint(BIEL, L_PAINT); if (s > 0 || fabsf(x - TRAPX) > 0.5f) mb_cyl(o, v3(x, D0 + 0.57f, s * 3.62f), 0.032f, 0.032f, D1 - D0 - 0.65f, 8, 0); if (x > -16.4f && x < 13.2f) mb_cyl(o, v3(x, D1 + 0.52f, s * 3.38f), 0.030f, 0.030f, D2 - D1 - 0.60f, 8, 0); }
    for (int i = 0; i < 9; i++) zarowka(o, -18.6f + i * 4.2f, D1 - 0.08f, s * 3.20f); for (int i = 0; i < 7; i++) zarowka(o, -13.8f + i * 4.2f, D2 - 0.08f, s * 3.02f); for (int i = 0; i < 4; i++) koluszko(o, v3(-15.35f + i * 8.96f, D1 + 0.66f, s * H2), v3(0, 0, (float)s));
    for (int i = 0; i < 4; i++) szalupa(o, -11.9f + i * 4.6f, D2, s * 2.92f, s); nawiewnik(o, 5.95f, D2, s * 1.55f, PI_F / 2, 1.1f); nawiewnik(o, -7.2f, D2, s * 1.30f, PI_F / 2, 1.0f); nawiewnik(o, 19.6f, D0, s * 0.0f + s * 2.45f, PI_F / 2, 0.95f); nawiewnik(o, -13.9f, D2, s * 1.4f, -PI_F / 2, 0.9f);
    pachol(o, 24.9f, D0, s * 1.62f); pachol(o, 20.9f, D0, s * 2.75f); pachol(o, -23.4f, D0, s * 2.75f);
    lawka(o, -24.3f, D0, s * 0.95f, -PI_F / 2, 0.62f); { V3 p = v3(27.2f, 2.45f, 0); p.z = s * (kxsh_half(&KAD, p.x, p.y) + 0.03f); mb_paint(0xFF1A1B1E, L_PAINT); /* kotwica w kluzie */ mb_sphere(o, p, 0.13f, 0.13f, 0.05f, 10); mb_beam(o, p, v3(p.x - 0.05f, p.y - 0.62f, s * (kxsh_half(&KAD, p.x - 0.05f, p.y - 0.62f) + 0.07f)), 0.035f); V3 b = v3(p.x - 0.05f, p.y - 0.60f, s * (kxsh_half(&KAD, p.x, p.y - 0.6f) + 0.08f)); for (int e = -1; e <= 1; e += 2) { V3 t = v3(b.x + e * 0.30f, b.y + 0.20f, s * (kxsh_half(&KAD, b.x + e * 0.30f, b.y + 0.20f) + 0.09f)); mb_beam(o, b, t, 0.032f); } }
    { /* lampa burtowa: czerwona z lewej, zielona z prawej */ mb_paint(s < 0 ? 0xFF7A1C16 : 0xFF1C5A34, L_PAINT); bx3(o, 11.4f, D2 + 0.62f, s > 0 ? 3.40f : -3.52f, 12.0f, D2 + 0.86f, s > 0 ? 3.52f : -3.40f); mb_paint(s < 0 ? 0xFFFF5040 : 0xFF50FF90, L_WHITE); P_.emis = 0.9f; P_.flags = VF_NIGHT; mb_cyl(o, v3(11.85f, D2 + 0.66f, s * 3.56f), 0.05f, 0.05f, 0.13f, 10, 3); }
  }
  siedzenia(); for (int i = 0; i + 1 < nsie; i++) { const Siedz *q = &sie[i]; const float w0 = q->d > D1 - 0.1f ? H2 : H1; if (fabsf(fabsf(q->z) - w0 - 0.22f) > 0.01f || fabsf(sie[i + 1].x - q->x - 0.6f) > 0.01f) continue; lawka(o, q->x + 0.3f, q->d, q->z, q->yaw, 0.62f); }
  for (int i = 0; i < 4; i++) leza(o, 14.2f + (i & 1) * 0.62f, D1, (i & 2 ? 1 : -1) * 3.0f, i & 2 ? 0.2f : PI_F - 0.2f);
  komin(o, 2.9f, D2 + 0.58f); komin(o, -3.9f, D2 + 0.58f); maszt(o, 21.75f, D0, 13.4f, 1); maszt(o, -18.9f, D1, 12.6f, 0);
  { /* szyb maszynowy z klapami, świetlik nad salonem */
    mb_paint(BIEL, L_PAINT); P_.uvs = 0.8f; bx3(o, -6.3f, D2, -1.12f, 5.5f, D2 + 0.58f, 1.12f); for (int i = 0; i < 5; i++) { float x = -1.55f + i * 0.72f; if (i == 4) break; mb_paint(0xFF26323A, L_PAINT); P_.emis = 0; for (int s = -1; s <= 1; s += 2) { V3 a = v3(x, D2 + 0.585f, s * 0.75f), b = v3(x + 0.56f, D2 + 0.585f, s * 0.75f), c = v3(x + 0.56f, D2 + 0.80f, s * 0.10f), d = v3(x, D2 + 0.80f, s * 0.10f); if (s > 0) mb_quad_world(o, a, b, c, d); else mb_quad_world(o, b, a, d, c); } }
    mb_paint(BIEL, L_PAINT); bx3(o, -1.75f, D2 + 0.58f, -0.10f, 1.45f, D2 + 0.82f, 0.10f); mb_paint(0xFF9A6A42, L_WOOD); bx3(o, -12.0f, D2, -0.75f, -8.8f, D2 + 0.26f, 0.75f); for (int s = -1; s <= 1; s += 2) { V3 a = v3(-12.0f, D2 + 0.26f, s * 0.75f), b = v3(-8.8f, D2 + 0.26f, s * 0.75f), c = v3(-8.8f, D2 + 0.55f, 0), d = v3(-12.0f, D2 + 0.55f, 0); mb_paint(0xFFE0C890, L_PAINT); P_.emis = 0.45f; P_.flags = VF_NIGHT; if (s > 0) mb_quad_world(o, a, b, c, d); else mb_quad_world(o, b, a, d, c); mb_paint(0xFF9A6A42, L_WOOD); for (int i = 0; i <= 6; i++) { float x = -12.0f + 3.2f * i / 6; mb_beam(o, v3(x, D2 + 0.265f, s * 0.75f), v3(x, D2 + 0.555f, 0), 0.016f); } } mb_beam(o, v3(-12.0f, D2 + 0.56f, 0), v3(-8.8f, D2 + 0.56f, 0), 0.022f); static const float U[2] = {0.5f, 0.5f}; mb_tri(o, v3(-12, D2 + 0.26f, -0.75f), v3(-12, D2 + 0.26f, 0.75f), v3(-12, D2 + 0.55f, 0), U, U, U); mb_tri(o, v3(-8.8f, D2 + 0.26f, 0.75f), v3(-8.8f, D2 + 0.26f, -0.75f), v3(-8.8f, D2 + 0.55f, 0), U, U, U); }
  /* dziób: luk pod brezentem, winda kotwiczna z łańcuchami, dzwon; rufa: kabestan i maszt bandery */
  mb_paint(0xFF6A5238, L_WOOD); bx3(o, 22.85f, D0, -0.95f, 24.75f, D0 + 0.24f, 0.95f); mb_paint(0xFF7E7A66, L_CLOTH); P_.uvs = 0.9f; mb_rbox(o, v3(22.80f, D0 + 0.20f, -1.0f), v3(24.80f, D0 + 0.32f, 1.0f), 0.05f); mb_paint(0xFF5A4630, L_WOOD); for (int i = 0; i < 3; i++) bx3(o, 23.1f + i * 0.65f, D0 + 0.318f, -1.0f, 23.2f + i * 0.65f, D0 + 0.345f, 1.0f);
  mb_paint(0xFF2A2C30, L_PAINT); bx3(o, 25.95f, D0, -0.40f, 26.45f, D0 + 0.10f, 0.40f); mb_cyl_z(o, v3(26.2f, D0 + 0.30f, 0), 0.14f, 0.70f, 16, 3); for (int s = -1; s <= 1; s += 2) { mb_cyl_z(o, v3(26.2f, D0 + 0.30f, s * 0.30f), 0.21f, 0.07f, 18, 3); mb_cyl_z(o, v3(26.2f, D0 + 0.30f, s * 0.52f), 0.12f, 0.20f, 14, 3); mb_beam(o, v3(26.0f, D0, s * 0.40f), v3(26.2f, D0 + 0.32f, s * 0.40f), 0.04f); mb_beam(o, v3(26.4f, D0, s * 0.40f), v3(26.2f, D0 + 0.32f, s * 0.40f), 0.04f); mb_paint(0xFF3A342E, L_PAINT); for (int i = 0; i < 9; i++) { float t = i / 8.0f; V3 a = v3(26.35f + t * 0.95f, D0 + 0.40f - t * 0.36f, s * (0.30f + t * 0.35f)); if (i & 1) mb_box(o, v3(a.x - 0.055f, a.y - 0.012f, a.z - 0.035f), v3(a.x + 0.055f, a.y + 0.012f, a.z + 0.035f)); else mb_box(o, v3(a.x - 0.055f, a.y - 0.035f, a.z - 0.012f), v3(a.x + 0.055f, a.y + 0.035f, a.z + 0.012f)); } mb_paint(0xFF2A2C30, L_PAINT); }
  mb_paint(0xFF9A6238, L_WOOD); for (int s = -1; s <= 1; s += 2) mb_beam(o, v3(25.3f, D0, s * 0.14f), v3(25.3f, D0 + 0.72f, s * 0.14f), 0.022f); mb_beam(o, v3(25.3f, D0 + 0.72f, -0.17f), v3(25.3f, D0 + 0.72f, 0.17f), 0.022f); mb_paint(0xFFC09A4C, L_BRASS); { MbRing r[5] = {{D0 + 0.48f, 25.3f, 0, 0.088f, 0.088f}, {D0 + 0.51f, 25.3f, 0, 0.072f, 0.072f}, {D0 + 0.60f, 25.3f, 0, 0.056f, 0.056f}, {D0 + 0.655f, 25.3f, 0, 0.042f, 0.042f}, {D0 + 0.68f, 25.3f, 0, 0.012f, 0.012f}}; mb_loft(o, r, 5, 16, 2, 3); }
  mb_paint(0xFF2A2C30, L_PAINT); { MbRing r[6] = {{D0, -25.7f, 0, 0.24f, 0.24f}, {D0 + 0.05f, -25.7f, 0, 0.22f, 0.22f}, {D0 + 0.12f, -25.7f, 0, 0.13f, 0.13f}, {D0 + 0.34f, -25.7f, 0, 0.11f, 0.11f}, {D0 + 0.44f, -25.7f, 0, 0.19f, 0.19f}, {D0 + 0.52f, -25.7f, 0, 0.18f, 0.18f}}; mb_loft(o, r, 6, 18, 2, 2); } mb_paint(0xFFC89A58, L_WOOD); mb_beam(o, v3(-26.95f, D0, 0), v3(-28.0f, D0 + 2.9f, 0), 0.030f); mb_beam(o, v3(28.7f, D0 + 1.2f, 0), v3(29.2f, D0 + 3.1f, 0), 0.026f); mb_paint(0xFFC09A4C, L_BRASS); mb_sphere(o, v3(-28.0f, D0 + 2.95f, 0), 0.05f, 0.05f, 0.05f, 8); mb_sphere(o, v3(29.2f, D0 + 3.15f, 0), 0.045f, 0.045f, 0.045f, 8);
  /* bagaże i skrzynie przy luku, zwoje lin */
  rzecz(o, MD_CRATE, 22.35f, D0, -1.6f, 0.1f, 1, 0, 0); rzecz(o, MD_CRATE, 22.95f, D0, -1.68f, -0.06f, 0.9f, 0, 0); rzecz(o, MD_KUFER, 22.4f, D0, 1.65f, 0.3f, 1, 0, 0); rzecz(o, MD_LUGGAGE, -5.6f, D0, -(H1 + 0.30f), 0.0f, 0.8f, 0, 0);
  mb_paint(0xFFB8A278, L_CLOTH); P_.uvs = 5; for (int k = 0; k < 3; k++) { const float X = k == 0 ? 25.4f : k == 1 ? -26.0f : -22.9f, Z = k == 0 ? -0.95f : k == 1 ? 1.10f : -1.95f; for (int i = 0; i < 5; i++) { float r = 0.20f - 0.012f * i; MbRing q[4] = {{D0 + i * 0.045f, X, Z, r, r}, {D0 + i * 0.045f + 0.02f, X, Z, r + 0.022f, r + 0.022f}, {D0 + i * 0.045f + 0.045f, X, Z, r, r}, {D0 + i * 0.045f + 0.045f, X, Z, r - 0.10f, r - 0.10f}}; mb_loft(o, q, 4, 18, 2, 0); } }
  { /* gala: chorągiewki od dziobu przez maszty do rufy */
    static const uint32_t K[6] = {0xFFB03024, 0xFFE8E0CC, 0xFF23406E, 0xFFD8A830, 0xFF2E6A46, 0xFFE8E0CC}; const V3 W[4] = {v3(29.2f, D0 + 3.0f, 0), v3(21.75f - 0.045f * 10.85f, 13.3f, 0), v3(-18.9f - 0.045f * 8.6f, 12.5f, 0), v3(-28.0f, D0 + 2.85f, 0)}; static const int N[3] = {13, 44, 13}; static const float Z_[3] = {0.35f, 0.9f, 0.35f}; int q = 0;
    for (int e = 0; e < 3; e++) { mb_paint(0xFF50504C, L_PAINT); V3 pr = W[e]; for (int i = 1; i <= N[e]; i++) { float t = (float)i / N[e]; V3 p = v3add(W[e], v3mul(v3sub(W[e + 1], W[e]), t)); p.y -= Z_[e] * 4 * t * (1 - t); mb_paint(0xFF50504C, L_PAINT); mb_wire(o, pr, p, 0.005f); if (i > 1 || e) { V3 m = v3mul(v3add(pr, p), 0.5f), d = v3mul(v3norm(v3sub(p, pr)), 0.17f), a = v3sub(m, d), b = v3add(m, d); float sw = 0.10f * sinf(q * 1.7f); V3 c = v3(b.x, b.y - 0.30f, b.z + sw), f = v3(a.x, a.y - 0.30f, a.z + sw * 0.7f); int tr = q % 3 == 1; mb_paint(K[q % 6], L_CLOTH); if (tr) { V3 g = v3mul(v3add(c, f), 0.5f); static const float U0[2] = {0, 0}, U1[2] = {0.3f, 0}, U2[2] = {0.15f, 0.3f}; mb_tri(o, a, b, g, U0, U1, U2); mb_tri(o, b, a, g, U1, U0, U2); } else { mb_quad_world(o, a, b, c, f); mb_quad_world(o, b, a, f, c); mb_paint(K[(q + 2) % 6], L_CLOTH); V3 a2 = v3add(a, v3mul(v3sub(b, a), 0.33f)), b2 = v3add(a, v3mul(v3sub(b, a), 0.67f)), c2 = v3add(f, v3mul(v3sub(c, f), 0.67f)), f2 = v3add(f, v3mul(v3sub(c, f), 0.33f)); const V3 Z1 = v3(0, 0, 0.004f); mb_quad_world(o, v3add(a2, Z1), v3add(b2, Z1), v3add(c2, Z1), v3add(f2, Z1)); mb_quad_world(o, v3sub(b2, Z1), v3sub(a2, Z1), v3sub(f2, Z1), v3sub(c2, Z1)); } q++; } pr = p; } }
  }
}
/* ---------------------------------------------------------------- salon i sterówka od środka */
static void wnetrze(MB *o) {
  const float zi = H1 - 0.08f, y0 = D0, sc = SUF; static const uint32_t MAH = 0xFFC08A62, KREM = 0xFFB0A488;
  mb_paint(0xFFB8A084, L_PARQUET); P_.uvs = 0.6f; mb_quad_world(o, v3(SA, y0 + 0.004f, zi), v3(SB, y0 + 0.004f, zi), v3(SB, y0 + 0.004f, -zi), v3(SA, y0 + 0.004f, -zi)); mb_paint(0xFFC4BCA8, L_PAINT); mb_quad_world(o, v3(SA, sc - 0.002f, -zi), v3(SB, sc - 0.002f, -zi), v3(SB, sc - 0.002f, zi), v3(SA, sc - 0.002f, zi));
  /* dywan przez środek i dwa pod kanapami */
  mb_paint(0xFF561C1C, L_CLOTH); P_.uvs = 2.2f; bx3(o, SA + 1.35f, y0 + 0.004f, -0.62f, SB - 0.55f, y0 + 0.012f, 0.62f); mb_paint(0xFF8A6A34, L_CLOTH); P_.uvs = 2.2f; for (int s = -1; s <= 1; s += 2) bx3(o, SA + 1.35f, y0 + 0.005f, s * 0.57f - 0.012f, SB - 0.55f, y0 + 0.0135f, s * 0.57f + 0.012f); for (int s = -1; s <= 1; s += 2) { static MB t; mb_reset(&t); room_rug2(&t, 1.05f, 0.62f, L_DYWAN0, 0xFF8A2E2A); mb_append_tf(o, &t, m4_translate(-9.0f, y0 + 0.006f, s * 1.62f)); }
  for (int s = -1; s <= 1; s += 2) { /* boazeria pod oknami, jasna ściana wyżej; pasy między otworami */
    float a = SA; float g[NOKN + 1][3]; int ng = 0; for (int i = 0; i < NOKN; i++) { float x = okno_x(i); if (ng == 4) { g[ng][0] = TRAPX - DRW; g[ng][1] = TRAPX + DRW; g[ng++][2] = 1; } g[ng][0] = x - OKW * 0.5f; g[ng][1] = x + OKW * 0.5f; g[ng++][2] = 0; }
#define WEW(X0, X1, Y0, Y1) do { if (s > 0) mb_quad_world(o, v3(X1, Y0, zi), v3(X0, Y0, zi), v3(X0, Y1, zi), v3(X1, Y1, zi)); else mb_quad_world(o, v3(X0, Y0, -zi), v3(X1, Y0, -zi), v3(X1, Y1, -zi), v3(X0, Y1, -zi)); } while (0)
    for (int i = 0; i <= ng; i++) { float b = i < ng ? g[i][0] : SB; mb_paint(MAH, L_WOOD_LIGHT); P_.uvs = 0.8f; WEW(a, b, y0, y0 + 0.48f); mb_paint(KREM, L_PAINT); WEW(a, b, y0 + 0.48f, sc); if (b - a > 0.12f) { const float m = (a + b) * 0.5f, h = fminf((b - a) * 0.5f - 0.05f, 0.30f); if (h > 0.03f) { mb_paint(0xFFA87450, L_WOOD_LIGHT); kxsh_box(o, v3(m, y0, s * zi), v3(0, 0, (float)-s), -h, h, 0.10f, 0.40f, 0, 0.012f, 7); } }
      if (i == ng) break; mb_paint(MAH, L_WOOD_LIGHT); P_.uvs = 0.8f; if (g[i][2] > 0) { mb_paint(KREM, L_PAINT); WEW(g[i][0], g[i][1], y0 + DRH, sc); } else { WEW(g[i][0], g[i][1], y0, OK0); mb_paint(0xFFA87450, L_WOOD_LIGHT); for (int e = 0; e < 2; e++) { float x = g[i][0] + OKW * (0.27f + 0.46f * e); kxsh_box(o, v3(x, y0, s * zi), v3(0, 0, (float)-s), -0.20f, 0.20f, 0.10f, 0.40f, 0, 0.012f, 7); } mb_paint(KREM, L_PAINT); WEW(g[i][0], g[i][1], OK1, sc); } a = g[i][1]; }
    mb_paint(0xFF9A6840, L_WOOD); P_.uvs = 1.2f; const float q0 = s > 0 ? zi - 0.022f : -zi, q1 = s > 0 ? zi : -zi + 0.022f; bx3(o, SA, y0 + 0.465f, q0, TRAPX - DRW - 0.045f, y0 + 0.495f, q1); bx3(o, TRAPX + DRW + 0.045f, y0 + 0.465f, q0, SB, y0 + 0.495f, q1); bx3(o, SA, y0, q0, TRAPX - DRW - 0.045f, y0 + 0.06f, q1); bx3(o, TRAPX + DRW + 0.045f, y0, q0, SB, y0 + 0.06f, q1); bx3(o, SA, sc - 0.07f, s > 0 ? zi - 0.05f : -zi, SB, sc, s > 0 ? zi : -zi + 0.05f);
    for (int i = 0; i < NOKN; i++) { const float x = okno_x(i); mb_paint(0xFFB08A44, L_BRASS); mb_cyl_x(o, v3(x, OK1 + 0.045f, s * (zi - 0.055f)), 0.010f, OKW + 0.22f, 8, 3); for (int e = -1; e <= 1; e += 2) { enum { NU = 7 }; V3 k[NU * 4]; for (int j = 0; j < 4; j++) for (int q = 0; q < NU; q++) { float v = j / 3.0f, u = (float)q / (NU - 1), sz = 0.21f - 0.07f * sinf(PI_F * fminf(v * 1.25f, 1)) , xx = x + e * (OKW * 0.5f + 0.09f - u * sz); k[j * NU + q] = v3(xx, OK1 + 0.04f - v * 0.68f, s * (zi - 0.052f + 0.020f * sinf(u * 18.0f))); } mb_paint(0xFF7A2E2C, L_CLOTH); mb_sheet(o, k, NU, 4, 0.4f, 0.9f, 1); } }
  }
  for (int e = 0; e < 2; e++) { /* ściany czołowe */
    const float x = e ? SB : SA; const V3 n = v3(e ? -1.0f : 1.0f, 0, 0); mb_paint(MAH, L_WOOD_LIGHT); P_.uvs = 0.8f; kxsh_box(o, v3(x, y0, 0), n, -zi, zi, 0, 0.48f, 0, 0.001f, 1); mb_paint(KREM, L_PAINT); kxsh_box(o, v3(x, y0, 0), n, -zi, zi, 0.48f, sc - y0, 0, 0.001f, 1); mb_paint(0xFFA87450, L_WOOD_LIGHT); for (int i = 0; i < 9; i++) kxsh_box(o, v3(x, y0, -zi + 0.30f + i * (2 * zi - 0.6f) / 8), n, -0.24f, 0.24f, 0.10f, 0.40f, 0, 0.012f, 7); mb_paint(0xFF9A6840, L_WOOD); P_.uvs = 1.2f; kxsh_box(o, v3(x, y0, 0), n, -zi, zi, 0.465f, 0.495f, 0, 0.022f, 5); kxsh_box(o, v3(x, y0, 0), n, -zi, zi, 0, 0.06f, 0, 0.022f, 5); kxsh_box(o, v3(x, y0, 0), n, -zi, zi, sc - y0 - 0.07f, sc - y0, 0, 0.05f, 5);
    for (int s = -1; s <= 1; s += 2) { V3 p = v3(x, y0, s * 1.95f); mb_paint(0xFF7E5034, L_WOOD); P_.uvs = 1.4f; kxsh_box(o, p, n, -0.31f, 0.31f, 0, 1.12f, 0.001f, 0.026f, 7); mb_paint(0xFF9A6840, L_WOOD); kxsh_box(o, p, n, -0.26f, 0.26f, 0.0f, 1.07f, 0.026f, 0.034f, 7); mb_paint(0xFF8A5A38, L_WOOD); for (int i = 0; i < 4; i++) kxsh_box(o, p, n, i & 1 ? 0.03f : -0.21f, i & 1 ? 0.21f : -0.03f, i & 2 ? 0.55f : 0.09f, i & 2 ? 0.98f : 0.44f, 0.034f, 0.042f, 7); mb_paint(0xFFB08A44, L_BRASS); V3 k = v3(p.x + n.x * 0.055f, y0 + 0.50f, p.z + 0.20f); mb_sphere(o, k, 0.019f, 0.019f, 0.019f, 8); }
  }
  for (int k = 0; k < 4; k++) { const float x = k < 2 ? -6.9f : -0.95f, z = k & 1 ? 0.95f : -0.95f; mb_paint(0xFFA87450, L_WOOD_LIGHT); { MbRing r[6] = {{y0, x, z, 0.085f, 0.085f}, {y0 + 0.10f, x, z, 0.080f, 0.080f}, {y0 + 0.13f, x, z, 0.058f, 0.058f}, {sc - 0.14f, x, z, 0.050f, 0.050f}, {sc - 0.08f, x, z, 0.072f, 0.072f}, {sc, x, z, 0.095f, 0.095f}}; mb_loft(o, r, 6, 16, 2, 0); } mb_paint(0xFFB08A44, L_BRASS); mb_cyl(o, v3(x, y0 + 0.125f, z), 0.066f, 0.060f, 0.02f, 16, 0); mb_cyl(o, v3(x, sc - 0.16f, z), 0.058f, 0.062f, 0.02f, 16, 0); }
  mb_paint(0xFF9A6840, L_WOOD); P_.uvs = 1.2f; for (int i = 0; i <= 8; i++) { float x = SA + (SB - SA) * i / 8; if (i && i < 8) bx3(o, x - 0.035f, sc - 0.05f, -zi, x + 0.035f, sc, zi); } for (int s = -1; s <= 1; s += 2) bx3(o, SA, sc - 0.05f, s * 0.95f - 0.035f, SB, sc, s * 0.95f + 0.035f);
  for (int i = 0; i < 4; i++) { const float x = SA + (SB - SA) * (2 * i + 1) / 8; mb_paint(0xFFB08A44, L_BRASS); mb_cyl(o, v3(x, sc - 0.03f, 0), 0.075f, 0.075f, 0.03f, 16, 1); mb_cyl(o, v3(x, sc - 0.12f, 0), 0.012f, 0.012f, 0.1f, 8, 0); mb_cyl(o, v3(x, sc - 0.135f, 0), 0.17f, 0.15f, 0.018f, 20, 3); mb_paint(0xFFFFE8BC, L_WHITE); P_.emis = 0.85f; { MbRing r[5] = {{sc - 0.235f, x, 0, 0.02f, 0.02f}, {sc - 0.228f, x, 0, 0.075f, 0.075f}, {sc - 0.205f, x, 0, 0.12f, 0.12f}, {sc - 0.165f, x, 0, 0.15f, 0.15f}, {sc - 0.135f, x, 0, 0.158f, 0.158f}}; mb_loft(o, r, 5, 20, 2, 1); } }
  /* jadalnia: sześć stołów pod obrusami, na każdym zastawa i kwiaty */
  siedzenia(); for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) { const float x = stolX(i), z = s * 1.55f; const float yt = y0 + 0.3935f; rzecz(o, MD_STOL_O, x, y0, z, 0, 0.93f, 0, 0); rzecz(o, MD_OBRUS_O, x, y0, z, 0.2f * i, 0.97f, 0xFFF0ECE2, 0xFFF0ECE2);
    for (int k = 0; k < 4; k++) { /* nakrycia: talerz, serwetka, sztućce, kieliszek */
      const float a = PI_F * 0.25f + k * PI_F / 2, c = cosf(a), q = sinf(a);
#define TU(R_, T_, Y_) v3(x + q * (R_) + c * (T_), Y_, z + c * (R_) - q * (T_))
      const float px = x + q * 0.235f, pz = z + c * 0.235f; mb_paint(0xFFE8E4DA, L_PAINT); { MbRing t[4] = {{yt, px, pz, 0.035f, 0.035f}, {yt + 0.004f, px, pz, 0.052f, 0.052f}, {yt + 0.010f, px, pz, 0.066f, 0.066f}, {yt + 0.0075f, px, pz, 0.046f, 0.046f}}; mb_loft(o, t, 4, 20, 2, 2); } mb_paint(0xFF2E4A72, L_PAINT); { MbRing t[2] = {{yt + 0.0098f, px, pz, 0.0672f, 0.0672f}, {yt + 0.0108f, px, pz, 0.0628f, 0.0628f}}; mb_loft(o, t, 2, 20, 2, 0); }
      mb_paint(0xFFD0D0CC, L_CHROME); for (int e = -1; e <= 1; e += 2) { V3 u = TU(0.285f, e * 0.082f, yt + 0.003f), w = TU(0.185f, e * 0.082f, yt + 0.003f); mb_beam(o, u, w, 0.0032f); if (e < 0) mb_box(o, v3(w.x - 0.007f, yt, w.z - 0.007f), v3(w.x + 0.007f, yt + 0.004f, w.z + 0.007f)); }
      mb_paint(0xFFDCE4E4, L_CHROME); { V3 u = TU(0.150f, 0.075f, yt); MbRing t[6] = {{yt, u.x, u.z, 0.017f, 0.017f}, {yt + 0.003f, u.x, u.z, 0.004f, 0.004f}, {yt + 0.030f, u.x, u.z, 0.003f, 0.003f}, {yt + 0.040f, u.x, u.z, 0.015f, 0.015f}, {yt + 0.055f, u.x, u.z, 0.020f, 0.020f}, {yt + 0.076f, u.x, u.z, 0.017f, 0.017f}}; mb_loft(o, t, 6, 10, 2, 1); }
    }
#undef TU
    mb_paint(0xFFD8D8D0, L_CHROME); mb_cyl(o, v3(x, yt, z), 0.018f, 0.028f, 0.09f, 10, 0); mb_paint(0xFF3E6A34, L_PAINT); for (int k = 0; k < 5; k++) { float a = k * 1.2566f; V3 b = v3(x, yt + 0.085f, z), t = v3(b.x + cosf(a) * 0.035f, b.y + 0.05f + 0.01f * (k & 1), b.z + sinf(a) * 0.035f); mb_paint(0xFF3E6A34, L_PAINT); mb_beam(o, b, t, 0.002f); mb_paint(k & 1 ? 0xFFB03038 : 0xFFE8DCC8, L_PAINT); mb_sphere(o, t, 0.017f, 0.014f, 0.017f, 6); } }
  for (int i = 0; i < 24 && i < nsie; i++) rzecz(o, MD_KRZESLO_T, sie[i].x, y0, sie[i].z, sie[i].yaw + PI_F, 1, 0xFF6A2A2A, 0xFF7A4A2C);
  rzecz(o, MD_KREDENS_D, SB - 0.19f, y0, 0, PI_F / 2, 1, 0, 0);
  /* salonik: kanapy pod oknami, fotele, stoliki, pianino, bar */
  for (int s = -1; s <= 1; s += 2) { rzecz(o, MD_SOFA3, -9.0f, y0, s * 2.42f, s > 0 ? 0 : PI_F, 1, 0xFF5A2A24, 0xFF6A3A30); rzecz(o, MD_STOL_C, -9.0f, y0, s * 1.55f, 0, 0.8f, 0, 0); rzecz(o, MD_FOTEL_L, -10.10f, y0, s * 1.55f, -PI_F / 2, 1, 0xFF3A4A42, 0xFF5A3A24); rzecz(o, MD_FOTEL_L, -7.90f, y0, s * 1.55f, PI_F / 2, 1, 0xFF3A4A42, 0xFF5A3A24); rzecz(o, MD_PAPROC, -11.6f, y0 + 0.30f, s * 2.32f, 0, 0.9f, 0, 0); mb_paint(0xFF7E5034, L_WOOD); mb_cyl(o, v3(-11.6f, y0, s * 2.32f), 0.13f, 0.16f, 0.32f, 14, 2); }
  { /* kontuar ochmistrza z kluczami do kabin, palmy w donicach */
    const float Z = -2.05f, X = -5.95f; mb_paint(0xFF9A6840, L_WOOD); P_.uvs = 1.1f; mb_rbox(o, v3(X - 0.55f, y0, Z - 0.12f), v3(X + 0.55f, y0 + 0.53f, Z + 0.12f), 0.015f); mb_paint(0xFF8A5A38, L_WOOD); for (int i = 0; i < 3; i++) bx3(o, X - 0.48f + i * 0.34f, y0 + 0.09f, Z + 0.115f, X - 0.20f + i * 0.34f, y0 + 0.46f, Z + 0.137f); mb_paint(0xFF6A4228, L_WOOD); bx3(o, X - 0.60f, y0 + 0.53f, Z - 0.16f, X + 0.60f, y0 + 0.56f, Z + 0.17f);
    mb_paint(0xFFB08A44, L_BRASS); { MbRing r[4] = {{y0 + 0.56f, X + 0.36f, Z + 0.05f, 0.036f, 0.036f}, {y0 + 0.575f, X + 0.36f, Z + 0.05f, 0.034f, 0.034f}, {y0 + 0.595f, X + 0.36f, Z + 0.05f, 0.018f, 0.018f}, {y0 + 0.602f, X + 0.36f, Z + 0.05f, 0.004f, 0.004f}}; mb_loft(o, r, 4, 14, 2, 2); } mb_paint(0xFF2A3A2E, L_PAINT); bx3(o, X - 0.20f, y0 + 0.56f, Z - 0.08f, X + 0.08f, y0 + 0.575f, Z + 0.10f); mb_paint(0xFFE4DCC4, L_PAINT); bx3(o, X - 0.19f, y0 + 0.575f, Z - 0.07f, X - 0.065f, y0 + 0.583f, Z + 0.09f); bx3(o, X - 0.055f, y0 + 0.575f, Z - 0.07f, X + 0.07f, y0 + 0.583f, Z + 0.09f);
    rzecz(o, MD_WALIZKA, X + 0.82f, y0, Z + 0.05f, 0.2f, 1, 0, 0); for (int s = -1; s <= 1; s += 2) { mb_paint(0xFF7E5034, L_WOOD); mb_cyl(o, v3(-1.72f, y0, s * 2.34f), 0.13f, 0.16f, 0.26f, 14, 2); rzecz(o, MD_PLANT, -1.72f, y0 + 0.24f, s * 2.34f, 0.7f * s, 1.05f, 0, 0); }
  }
  rzecz(o, MD_PIANO, -5.95f, y0, 2.36f, 0, 1, 0, 0); rzecz(o, MD_TABORET_R, -5.95f, y0, 1.90f, 0, 1, 0, 0); siedzenie(-5.95f, D0, 1.90f, 0, 0.26f);
  { const float X = -11.05f; mb_paint(0xFF9A6840, L_WOOD); P_.uvs = 1.1f; mb_rbox(o, v3(X - 0.15f, y0, -0.95f), v3(X + 0.15f, y0 + 0.55f, 0.95f), 0.02f); for (int i = 0; i < 5; i++) { float z = -0.76f + i * 0.38f; mb_paint(0xFF8A5A38, L_WOOD); bx3(o, X + 0.14f, y0 + 0.10f, z - 0.15f, X + 0.162f, y0 + 0.48f, z + 0.15f); } mb_paint(0xFF3A3432, L_MARBLE); bx3(o, X - 0.19f, y0 + 0.55f, -1.0f, X + 0.21f, y0 + 0.585f, 1.0f); mb_paint(0xFFB08A44, L_BRASS); mb_cyl_z(o, v3(X + 0.25f, y0 + 0.09f, 0), 0.012f, 1.9f, 8, 3);
    const float R = SA + 0.02f; mb_paint(0xFF9A6840, L_WOOD); bx3(o, R, y0, -0.95f, R + 0.24f, y0 + 0.46f, 0.95f); bx3(o, R, y0 + 0.46f, -0.95f, R + 0.16f, y0 + 1.22f, -0.91f); bx3(o, R, y0 + 0.46f, 0.91f, R + 0.16f, y0 + 1.22f, 0.95f); bx3(o, R, y0 + 1.20f, -0.98f, R + 0.18f, y0 + 1.26f, 0.98f); mb_paint(0xFF98A4A8, L_CHROME); mb_box_faces(o, v3(R, y0 + 0.46f, -0.91f), v3(R + 0.012f, y0 + 1.20f, 0.91f), 2);
    for (int p = 0; p < 3; p++) { float y = y0 + 0.47f + p * 0.25f; mb_paint(0xFF9A6840, L_WOOD); if (p) bx3(o, R, y - 0.014f, -0.91f, R + 0.13f, y, 0.91f); for (int i = 0; i < 17; i++) { unsigned h = los((unsigned)(i * 31 + p * 7 + 3)); if (h % 9 == 0) continue; static const uint32_t SZ[5] = {0xFF1E3A22, 0xFF6A3A14, 0xFFA8B4B0, 0xFF5A1A1A, 0xFF8A5A1C}; float z = -0.84f + i * 0.105f, H = 0.10f + (h >> 4 & 7) * 0.006f; mb_paint(SZ[(h >> 8) % 5], L_PAINT); mb_cyl(o, v3(R + 0.07f, y, z), 0.026f, 0.024f, H, 10, 2); mb_cyl(o, v3(R + 0.07f, y + H, z), 0.022f, 0.009f, 0.03f, 10, 0); mb_cyl(o, v3(R + 0.07f, y + H + 0.03f, z), 0.009f, 0.009f, 0.035f, 8, 2); mb_paint(0xFFD8CCA8, L_PAINT); mb_cyl(o, v3(R + 0.07f, y + H * 0.3f, z), 0.0268f, 0.0262f, H * 0.4f, 10, 0); } } for (int i = 0; i < 6; i++) { mb_paint(0xFFD0D8D8, L_CHROME); mb_cyl(o, v3(X - 0.05f + (i & 1) * 0.08f, y0 + 0.585f, 0.62f + (i >> 1) * 0.075f), 0.018f, 0.022f, 0.05f, 10, 0); } }
  /* obrazy na ścianach czołowych: zatoka nad kredensem, żaglówki po bokach baru */
  for (int k = 0; k < 3; k++) { const int c = k ? OBR_ZAGIEL : OBR_ZATOKA; const float w = k ? 0.18f : 0.40f, h = k ? 0.24f : 0.20f, z = k == 0 ? 0 : k == 1 ? -1.32f : 1.32f, y = y0 + (k ? 0.86f : 1.16f); if (k == 0) continue; const V3 p = v3(SA, y, z), n = v3(1, 0, 0); mb_paint(0xFFB08A44, L_WOOD); kxsh_box(o, p, n, -w - 0.03f, w + 0.03f, -h - 0.03f, h + 0.03f, 0, 0.02f, 7); mb_paint(0xFFFFFFFF, L_OBRAZY); mb_quad(o, v3(p.x + 0.022f, y - h, z + w), v3(p.x + 0.022f, y - h, z - w), v3(p.x + 0.022f, y + h, z - w), v3(p.x + 0.022f, y + h, z + w), OBR_UV(c)); }
  /* sterówka: koło, telegraf maszynowy, kompas, stół z mapą */
  { const float X = 12.35f, Y = D2 + 0.52f; mb_paint(0xFF8A5A38, L_WOOD); bx3(o, X + 0.03f, D2, -0.10f, X + 0.20f, D2 + 0.62f, 0.10f); enum { K = 24 }; for (int i = 0; i < K; i++) { float a = 2 * PI_F * i / K, b = 2 * PI_F * (i + 1) / K; mb_beam(o, v3(X, Y + sinf(a) * 0.25f, cosf(a) * 0.25f), v3(X, Y + sinf(b) * 0.25f, cosf(b) * 0.25f), 0.017f); } for (int i = 0; i < 8; i++) { float a = 2 * PI_F * i / 8 + 0.1f; mb_beam(o, v3(X, Y, 0), v3(X, Y + sinf(a) * 0.34f, cosf(a) * 0.34f), 0.010f); mb_sphere(o, v3(X, Y + sinf(a) * 0.345f, cosf(a) * 0.345f), 0.018f, 0.018f, 0.018f, 6); } mb_paint(0xFFB08A44, L_BRASS); mb_cyl_x(o, v3(X, Y, 0), 0.05f, 0.05f, 16, 3);
    mb_cyl(o, v3(12.55f, D2, -0.95f), 0.09f, 0.05f, 0.10f, 14, 0); mb_cyl(o, v3(12.55f, D2 + 0.10f, -0.95f), 0.04f, 0.04f, 0.42f, 12, 0); mb_cyl_x(o, v3(12.55f, D2 + 0.62f, -0.95f), 0.125f, 0.10f, 22, 3); mb_paint(0xFFE8E0CC, L_PAINT); mb_cyl_x(o, v3(12.495f, D2 + 0.62f, -0.95f), 0.105f, 0.012f, 22, 3); mb_paint(0xFF1E1C1A, L_PAINT); for (int i = 0; i < 7; i++) { float a = PI_F * (0.08f + 0.84f * i / 6); mb_beam(o, v3(12.487f, D2 + 0.62f, -0.95f), v3(12.487f, D2 + 0.62f + sinf(a) * 0.10f, -0.95f + cosf(a) * 0.10f), 0.002f); } mb_paint(0xFFB08A44, L_BRASS); mb_beam(o, v3(12.47f, D2 + 0.62f, -0.95f), v3(12.47f, D2 + 0.79f, -0.90f), 0.010f);
    mb_cyl(o, v3(12.55f, D2, 0.85f), 0.12f, 0.09f, 0.50f, 16, 2); mb_sphere(o, v3(12.55f, D2 + 0.50f, 0.85f), 0.10f, 0.08f, 0.10f, 14); mb_paint(0xFFA02820, L_PAINT); mb_sphere(o, v3(12.55f, D2 + 0.50f, 0.72f), 0.03f, 0.03f, 0.03f, 8); mb_paint(0xFF286038, L_PAINT); mb_sphere(o, v3(12.55f, D2 + 0.50f, 0.98f), 0.03f, 0.03f, 0.03f, 8); mb_paint(0xFF8A5A38, L_WOOD); bx3(o, 10.26f, D2, -0.60f, 10.62f, D2 + 0.46f, 0.60f); mb_paint(0xFFD8CCA8, L_PAINT); bx3(o, 10.30f, D2 + 0.46f, -0.45f, 10.58f, D2 + 0.465f, 0.40f); mb_paint(0xFF6A7A8A, L_PAINT); bx3(o, 10.34f, D2 + 0.465f, -0.35f, 10.50f, D2 + 0.4665f, 0.05f); }
}
static void szyby(MB *o) {
  mb_paint(0xFFE8F4F0, L_PAINT); for (int s = -1; s <= 1; s += 2) { const float z = s * (H1 - 0.04f); for (int i = 0; i < NOKN; i++) { float x = okno_x(i); mb_quad_world(o, v3(x - OKW * 0.5f, OK0, z), v3(x + OKW * 0.5f, OK0, z), v3(x + OKW * 0.5f, OK1, z), v3(x - OKW * 0.5f, OK1, z)); }
    const float w = s * 1.715f; mb_quad_world(o, v3(11.22f, D2 + 0.55f, w), v3(12.9f, D2 + 0.55f, w), v3(12.9f, D2 + 1.12f, w), v3(11.22f, D2 + 1.12f, w)); }
  mb_quad_world(o, v3(12.865f, D2 + 0.55f, 1.7f), v3(12.865f, D2 + 0.55f, -1.7f), v3(12.865f, D2 + 1.12f, -1.7f), v3(12.865f, D2 + 1.12f, 1.7f));
}
static void bandera(MB *o) { /* przy drzewcu w (0, 0): powiewa ku -x, fala w siatce, kołysanie w macierzy */
  enum { NU = 9 }; const float W = 1.35f, H = 0.78f; for (int k = 0; k < 13; k++) { V3 g[NU * 2]; for (int j = 0; j < 2; j++) for (int i = 0; i < NU; i++) { float u = (float)i / (NU - 1); g[j * NU + i] = v3(-u * W, -(k + j) * H / 13 - 0.10f * u * u, 0.075f * sinf(u * 7.5f) * u); } mb_paint(k & 1 ? 0xFFECE6DA : 0xFFA02A28, L_CLOTH); mb_sheet(o, g, NU, 2, 1, 0.1f, 1); }
  for (int s = -1; s <= 1; s += 2) { V3 g[4 * 2]; for (int j = 0; j < 2; j++) for (int i = 0; i < 4; i++) { float u = i / 3.0f * 0.42f; g[j * 4 + i] = v3(-u * W, -j * H * 7 / 13 - 0.10f * u * u, 0.075f * sinf(u * 7.5f) * u + s * 0.004f); } mb_paint(0xFF23345E, L_CLOTH); mb_sheet(o, g, 4, 2, 0.5f, 0.4f, 1); mb_paint(0xFFECE6DA, L_PAINT); for (int r = 0; r < 6; r++) for (int c = 0; c < 8; c++) { float u = (c + 0.5f) / 8 * 0.42f, y = -(r + 0.5f) / 6 * H * 7 / 13 - 0.10f * u * u, z = 0.075f * sinf(u * 7.5f) * u + s * 0.007f, q = 0.0105f; V3 a = v3(-u * W - q, y - q, z), b = v3(-u * W + q, y - q, z), d = v3(-u * W + q, y + q, z), e = v3(-u * W - q, y + q, z); if (s > 0) mb_quad_world(o, a, b, d, e); else mb_quad_world(o, b, a, e, d); } }
}
static void cumy(MB *o) { /* w układzie świata: trap, brama z tablicą, liny i odbijacze */
  const float x = BX - TRAPX, yw = mi_water(BX, BZ), za = BZ + KAD.hw - 0.30f, zb = 1019.75f, ya = yw + D0, yb = mi_ground(x, 60, zb), L = zb - za; mb_paint(0xFFB08A60, L_WOOD); P_.uvs = 1.2f; const int n = 22;
  for (int i = 0; i < n; i++) { float t = (i + 0.5f) / n, z = za + L * t, y = ya + (yb - ya) * t; bx3(o, x - 0.46f, y - 0.022f, z - 0.052f, x + 0.46f, y + 0.002f, z + 0.052f); if (i % 3 == 1) { mb_paint(0xFF8A6444, L_WOOD); bx3(o, x - 0.44f, y + 0.002f, z - 0.012f, x + 0.44f, y + 0.014f, z + 0.012f); mb_paint(0xFFB08A60, L_WOOD); P_.uvs = 1.2f; } }
  for (int s = -1; s <= 1; s += 2) { const float X = x + s * 0.48f; mb_paint(0xFF7A5638, L_WOOD); mb_beam(o, v3(X, ya - 0.06f, za), v3(X, yb - 0.02f, zb), 0.040f); for (int i = 0; i <= 4; i++) { float t = 0.04f + 0.86f * i / 4, z = za + L * t, y = ya + (yb - ya) * t; mb_paint(0xFFE4E0D4, L_PAINT); mb_cyl(o, v3(X, y, z), 0.018f, 0.015f, 0.50f, 6, 2); if (i < 4) { float t2 = 0.04f + 0.86f * (i + 1) / 4, z2 = za + L * t2, y2 = ya + (yb - ya) * t2; mb_paint(0xFFC8B48C, L_CLOTH); for (int k = 0; k < 2; k++) kxsh_rope(o, v3(X, y + 0.49f - k * 0.22f, z), v3(X, y2 + 0.49f - k * 0.22f, z2), 0.03f, 0.011f, 4); mb_paint(0xFF2A4A6E, L_CLOTH); mb_quad_world(o, v3(X, y + 0.06f, z), v3(X, y2 + 0.06f, z2), v3(X, y2 + 0.40f, z2), v3(X, y + 0.40f, z)); mb_quad_world(o, v3(X, y2 + 0.06f, z2), v3(X, y + 0.06f, z), v3(X, y + 0.40f, z), v3(X, y2 + 0.40f, z2)); } } }
  { const float zg = 1020.35f, y = mi_ground(x, 60, zg); for (int s = -1; s <= 1; s += 2) { const float X = x + s * 1.02f; mb_paint(0xFF23406E, L_PAINT); bx3(o, X - 0.055f, y, zg - 0.055f, X + 0.055f, y + 1.98f, zg + 0.055f); mb_paint(0xFFD8D2C2, L_PAINT); bx3(o, X - 0.075f, y, zg - 0.075f, X + 0.075f, y + 0.22f, zg + 0.075f); mb_paint(0xFFC09A4C, L_BRASS); mb_sphere(o, v3(X, y + 2.04f, zg), 0.065f, 0.065f, 0.065f, 10); } mb_paint(0xFF23406E, L_PAINT); bx3(o, x - 1.02f, y + 1.38f, zg - 0.035f, x + 1.02f, y + 1.92f, zg + 0.035f); mb_paint(0xFFFFFFFF, L_FABULA); const float w = 0.94f, h0 = y + 1.415f, h1 = y + 1.885f; mb_quad(o, v3(x - w, h0, zg + 0.037f), v3(x + w, h0, zg + 0.037f), v3(x + w, h1, zg + 0.037f), v3(x - w, h1, zg + 0.037f), FAB_UV(FAB_NABRZEZE)); mb_quad(o, v3(x + w, h0, zg - 0.037f), v3(x - w, h0, zg - 0.037f), v3(x - w, h1, zg - 0.037f), v3(x + w, h1, zg - 0.037f), FAB_UV(FAB_STATEK)); }
  static const float K[6][3] = {{27.0f, 2.75f, 2273.3f}, {24.9f, 2.95f, 2279.5f}, {20.9f, 2.95f, 2289.0f}, {-20.9f, 2.95f, 2307.6f}, {-23.4f, 2.95f, 2313.8f}, {-26.0f, 2.95f, 2320.0f}}; mb_paint(0xFFB09A70, L_CLOTH); P_.uvs = 5; for (int i = 0; i < 6; i++) { float lx = K[i][0]; V3 a = v3(BX - lx, yw + K[i][1] + kxsh_sheer(&KAD, lx) * 0.5f, BZ + kxsh_half(&KAD, lx, K[i][1]) + 0.05f), b = v3(K[i][2], 0, 1018.75f); b.y = mi_ground(b.x, 60, b.z) + 0.24f; kxsh_rope(o, a, b, 0.22f + 0.03f * fabsf(a.x - b.x), 0.026f, 9); for (int k = 0; k < 3; k++) mb_cyl(o, v3(b.x, b.y - 0.10f + k * 0.045f, b.z), 0.155f, 0.155f, 0.04f, 12, 3); }
  for (int i = 0; i < 6; i++) { float lx = -13.5f + i * 5.4f; if (fabsf(lx - TRAPX) < 1) lx += 1.6f; V3 p = v3(BX - lx, yw + 1.05f, BZ + KAD.hw + 0.17f); mb_paint(0xFF6A5A42, L_CLOTH); P_.uvs = 4; mb_cyl(o, p, 0.15f, 0.15f, 0.62f, 12, 3); mb_paint(0xFFB09A70, L_CLOTH); mb_wire(o, v3(p.x, p.y + 0.6f, p.z), v3(p.x, yw + D0 + 0.5f, BZ + KAD.hw - 0.02f), 0.012f); }
}
static void buduj(void) {
  if (gotowe) return; gotowe = 1; const float uv = mb_uvXZ; mb_uvXZ = 1; double t0 = kx_time_now(); MB m, d, f; mb_init(&m); mb_init(&d); mb_init(&f); siedzenia();
  kadlub(&m); detale(&d); Gs[G_KAD] = gm_upload(&m); Gs[G_DET] = gm_upload(&d); int nk = m.n / 3, nd = d.n / 3; mb_cluster(&d, 0.10f, &f); int ns = f.n / 3; Gs[G_SRO] = gm_upload(&f); mb_reset(&f); mb_cluster(&m, 0.34f, &f); mb_cluster(&d, 0.34f, &f); Gs[G_DAL] = gm_upload(&f); int nf = f.n / 3;
  mb_reset(&m); wnetrze(&m); int nw = m.n / 3; Gs[G_WNE] = gm_upload(&m); mb_reset(&m); szyby(&m); Gs[G_SZK] = gm_upload(&m); mb_reset(&m); bandera(&m); Gs[G_BAN] = gm_upload(&m); mb_reset(&m); mb_paint(BIEL, L_PAINT); bx3(&m, TRAPX - 0.58f, D0 + 0.03f, -3.80f, TRAPX + 0.58f, D0 + 0.53f, -3.75f); mb_paint(0xFF9A6238, L_WOOD); bx3(&m, TRAPX - 0.59f, D0 + 0.53f, -3.83f, TRAPX + 0.59f, D0 + 0.57f, -3.72f); mb_paint(0xFFB08A44, L_BRASS); bx3(&m, TRAPX + 0.42f, D0 + 0.34f, -3.745f, TRAPX + 0.52f, D0 + 0.37f, -3.73f); Gs[G_FUR] = gm_upload(&m); mb_reset(&m); cumy(&m); Gs[G_CUM] = gm_upload(&m);
  mb_free(&m); mb_free(&d); mb_free(&f); mb_uvXZ = uv; mb_paint(0xFFFFFFFF, L_WHITE); if (KX_ENV("KX_STAT")) fprintf(stderr, "statek: kadłub %d, wyposażenie %d (dalej %d), z daleka %d, salon %d trójkątów, %.0f ms\n", nk, nd, ns, nf, nw, (kx_time_now() - t0) * 1000);
}

/* ---------------------------------------------------------------- światło salonu */
static void swiatlo(int lampy) {
  static int byl = -1; if (byl == lampy) return; byl = lampy; static uint8_t g[R_ROOMN * R_ROOMN * 4]; const float hx = (SB - SA) * 0.5f + 0.02f, hz = H1 - 0.04f, k = lampy / 8.0f;
  for (int j = 0; j < R_ROOMN; j++) for (int i = 0; i < R_ROOMN; i++) {
    const float x = ((i + 0.5f) / R_ROOMN * 2 - 1) * hx + (SA + SB) * 0.5f, z = ((j + 0.5f) / R_ROOMN * 2 - 1) * hz; float day = 0.05f, L = 0.05f;
    for (int s = -1; s <= 1; s += 2) { const float d = hz - s * z; for (int q = 0; q <= NOKN; q++) { float w = q < NOKN ? OKW : 2 * DRW, xx = q < NOKN ? okno_x(q) : TRAPX, dx = x - xx, r2 = dx * dx + d * d + 0.12f; day += 0.42f * w * (d + 0.15f) / (r2 * sqrtf(r2)) * 0.40f; } }
    for (int q = 0; q < 4; q++) { float xx = SA + (SB - SA) * (2 * q + 1) / 8, dx = x - xx; L += 0.80f / (0.75f + dx * dx + z * z); }
    uint8_t *p = &g[(j * R_ROOMN + i) * 4]; day = fminf(day, 0.95f); L = fminf(L, 1.1f) * k; const float C[3] = {1.0f, 0.80f, 0.54f}; for (int c = 0; c < 3; c++) p[c] = (uint8_t)(255 * fminf(1, sqrtf(L * C[c]))); p[3] = (uint8_t)(255 * sqrtf(day));
  }
  r_room_light(SLOT, g);
}
int stk_lamps(RLamp *o, int max) { /* przy molo statek należy do stałych świateł miasta */
  if (!St.on || !St.cuma || !Ko.lv) return 0; int n = 0;
#define LAMPA(X, Y, Z, R, K) do { if (n < max) { float x_, y_, z_; stk_world(X, Y, Z, &x_, &y_, &z_); o[n++] = (RLamp){v3(x_, y_, z_), R, 1.0f * (K), 0.76f * (K), 0.44f * (K), v3(0, -1, 0), -1, 112.0f}; } } while (0)
  for (int s = -1; s <= 1; s += 2) { for (int i = 0; i < 9; i++) LAMPA(-18.6f + i * 4.2f, D1 - 0.20f, s * 3.20f, 5.5f, 0.62f); for (int i = 0; i < 7; i++) LAMPA(-13.8f + i * 4.2f, D2 - 0.20f, s * 3.02f, 5.0f, 0.55f); }
  LAMPA(24.0f, D0 + 3.0f, 0, 10, 2.2f); LAMPA(-23.0f, D0 + 2.6f, 0, 9, 1.9f); LAMPA(-14.0f, D2 + 1.6f, 0, 7, 1.0f); return n;
}

/* ---------------------------------------------------------------- ludzie na pokładzie */
typedef struct { float x, d, z, yaw; const char *klip, *typ, *rola; uint8_t kind, sex, how /* 0 stoi, 2 siedzi */, od, dog; } Mies;
#define NL 27
static const Mies LUD[NL] = {
  {TRAPX - 0.95f, D0, -3.10f, PI_F * 0.5f + 0.9f, "clipboard", "konduktor", "oficer pokładowy", VK_WORKER, 0, 0, 0, 24}, {TRAPX + 1.05f, D0, -3.15f, -PI_F * 0.5f - 0.6f, "hands_back", "marynarz", "marynarz", VK_WORKER, 0, 0, 6, 23},
  {12.05f, D2, 0, PI_F / 2, "idle_look", "bosman", "sternik", VK_WORKER, 0, 0, 0, 24}, {23.6f, D0, 1.75f, -PI_F / 2 - 0.3f, "smoke", "dokowiec", "marynarz", VK_WORKER, 0, 0, 6, 24}, {-23.1f, D0, 1.7f, 2.2f, "sweep", "marynarz", "marynarz", VK_WORKER, 0, 0, 6, 20}, {-11.42f, D0, 0.20f, PI_F / 2, "barkeep", "barman", "barman", VK_WORKER, 0, 0, 8, 24}, {-5.95f, D0, 1.90f, 0, "piano", "muzyk", "pianista", VK_GENT, 0, 2, 11, 24},
  {1.4f, D0, 0.1f, PI_F / 2, "tray", "kelner", "steward", VK_WORKER, 0, 0, 8, 22},
  {-9.8f, D1, -3.38f, PI_F, "lean_rail", NULL, NULL, VK_GENT, 0, 0, 7, 22}, {-9.2f, D1, -3.38f, PI_F, "idle_look", NULL, NULL, VK_LADY, 1, 0, 7, 22}, {4.4f, D1, -3.38f, PI_F, "lean_rail", NULL, NULL, VK_CLERK, 0, 0, 8, 21}, {9.3f, D1, 3.36f, 0, "lean_rail", NULL, NULL, VK_RICH, 0, 0, 8, 22}, {-3.2f, D1, 3.36f, 0, "smoke", NULL, NULL, VK_GENT, 0, 0, 8, 23}, {17.6f, D1, 0.1f, PI_F / 2, "photo", NULL, NULL, VK_GENT, 0, 0, 9, 18},
  {-25.9f, D0, -1.35f, -PI_F / 2, "lean_rail", NULL, NULL, VK_WORKER, 0, 0, 7, 21}, {21.4f, D0, -2.35f, PI_F * 0.75f, "point_there", NULL, NULL, VK_LADY, 1, 0, 9, 18}, {21.9f, D0, -2.05f, -PI_F * 0.6f, "talk_calm", NULL, NULL, VK_GENT, 0, 0, 9, 18},
  {0, 0, 0, 1, "sit_talk", NULL, NULL, VK_LADYRICH, 1, 2, 11, 22}, {0, 0, 0, 3, "sit_drink", NULL, NULL, VK_RICH, 0, 2, 11, 22}, {0, 0, 0, 12, "sit_look", NULL, NULL, VK_GENT, 0, 2, 11, 21}, {0, 0, 0, 17, "sit_drink", NULL, NULL, VK_LADY, 1, 2, 11, 21}, {0, 0, 0, 25, "sit_relax", NULL, NULL, VK_CLERK, 0, 2, 9, 23}, {0, 0, 0, 27, "sit_cross", NULL, NULL, VK_LADYRICH, 1, 2, 9, 23}, {0, 0, 0, 33, "sit_look", NULL, NULL, VK_MATRON, 1, 2, 9, 22}, {0, 0, 0, 48, "sit_look", NULL, NULL, VK_GENT, 0, 2, 9, 20}, {0, 0, 0, 49, "sit_talk", NULL, NULL, VK_LADY, 1, 2, 9, 20}, {-5.95f, D0, -2.36f, 0, "clipboard", "kelner", "ochmistrz", VK_WORKER, 0, 0, 7, 24}}; /* siedzący: yaw = numer miejsca */
static int lud[NL]; static uint8_t ludOk;
static int czas_ok(const Mies *m) { int h = (int)clock_hour(); return h >= m->od && h < m->dog; }
static int zajete(int s) { for (int i = 0; i < NL; i++) if (ludOk && lud[i] >= 0 && LUD[i].how == 2 && LUD[i].typ == NULL && (int)LUD[i].yaw == s) return 1; return s == nsie - 1 && ludOk && lud[6] >= 0; }
static void ludzie(void) {
  if (!ludOk) { ludOk = 1; for (int i = 0; i < NL; i++) lud[i] = -1; } float o[3]; kxlv_local(Ko.lv, St.fr, W.px, W.gy, W.pz, o); const float dx = fmaxf(0, fabsf(o[0]) - 28), d = hypotf(dx, fmaxf(0, fabsf(o[2]) - 4)); int nowy = 0; siedzenia();
  for (int i = 0; i < NL; i++) {
    const Mies *m = &LUD[i]; if (lud[i] >= 0 && !people_rail_ok(lud[i])) lud[i] = -1; if (d > 46 || g_mode != MODE_WORLD) { if (lud[i] >= 0 && d > 46) { people_rail_free(lud[i], 0); lud[i] = -1; } continue; }
    float x = m->x, y = m->d, z = m->z, yaw = m->yaw; if (m->how == 2 && !m->typ) { const Siedz *q = &sie[(int)m->yaw < nsie ? (int)m->yaw : 0]; x = q->x; y = q->d; z = q->z; yaw = q->yaw; }
    if (lud[i] < 0) { if (nowy || d > 38 || !czas_ok(m)) continue; if (!m->typ && (los((unsigned)(i * 7 + H.day * 131)) & 255) > people_crowd() * 230) continue; Osoba q; memset(&q, 0, sizeof q); q.seed = 91001u + (unsigned)i * 137u + (unsigned)H.day * 7919u * (m->typ == NULL); q.kind = m->kind; q.job = m->typ ? J_WORKER : m->kind == VK_RICH || m->kind == VK_LADYRICH ? J_BOSS : J_CLERK; q.sex = m->sex; q.res = -1; int id = people_in_new(&q, m->typ == NULL && !(x > SA && x < SB && fabsf(z) < H1 && y < D1 - 0.5f), m->typ); if (id < 0) { nowy = 1; continue; } lud[i] = id; nowy = d < 30 ? 0 : 1; if (m->rola) people_in_role(id, m->rola); people_in_act(id, human_clip(m->klip), !strcmp(m->klip, "sweep") ? PR_BROOM : !strcmp(m->klip, "smoke") ? PR_CIG : !strcmp(m->klip, "tray") ? PR_NONE : !strcmp(m->klip, "clipboard") ? PR_CLIPBOARD : PR_NONE, m->how); }
    float a[3], b[3]; kxlv_world(Ko.lv, St.fr, x, y + (m->how == 2 ? 0 : 0), z, a); kxlv_world(Ko.lv, St.fr, x + sinf(yaw), y, z + cosf(yaw), b); people_rail_set(lud[i], v3(a[0], a[1], a[2]), atan2f(b[0] - a[0], b[2] - a[2]), m->how, 0);
  }
}
void stk_reset(void) { ludOk = 0; St.tu = St.siad = St.dach = 0; if (g_render) r_room_off(SLOT); } /* people_map zabrał już wszystkich */

/* ---------------------------------------------------------------- co krok */
void stk_update(void) {
  if (!Ko.lv || !Mi || !St.on) return; const float d = hypotf(W.px - St.x, W.pz - St.z); St.px = St.x; St.py = St.y; St.pz = St.z; St.pyaw = St.yaw;
  int foot = car_player() < 0 && !W.ride; KxlvHit h; St.tu = 0; if (d < 60 && foot && kxlv_ground(Ko.lv, W.px, W.gy + 0.02f, W.pz, 0.1f, &h) && h.frame == St.fr && fabsf(h.y - W.gy) < 0.14f) St.tu = 1;
  St.y = mi_water(St.x, St.z) + 0.012f * sinf(g_time * 0.62f) + 0.006f * sinf(g_time * 1.13f + 1); kxlv_pose(Ko.lv, St.fr, St.x, St.y, St.z, St.yaw, 0);
  if (St.tu) { if (St.siad) { if (!W.seated) St.siad = 0; else { W.ppx = W.px; W.ppz = W.pz; float y = W.gy, x = W.standX, z = W.standZ; kxlv_carry(Ko.lv, St.fr, &x, &y, &z, NULL); W.standX = x; W.standZ = z; } } float y = W.gy; kxlv_carry(Ko.lv, St.fr, &W.px, &y, &W.pz, &W.yaw); W.gy = y; float o[3]; kxlv_local(Ko.lv, St.fr, W.px, W.gy, W.pz, o); St.dach = kxlv_ground(Ko.lv, W.px, W.gy + 3, W.pz, 0, &h) && h.frame == St.fr && h.y > W.gy + 0.9f; if (o[0] > 7.4f && o[0] < 12.9f && fabsf(o[2]) < 1.75f && o[1] > D2 - 0.3f) St.dach = 1; }
  else St.siad = St.dach = 0;
  if (St.cuma && !St.trap && d < 200) trap_lv(1);
  ludzie();
  { static int ost = -1; int g = (int)clock_hour(); if (ost >= 0 && g != ost && d < 260 && (g == 8 || g == 12 || g == 18)) sfx_play_pan(SFX_SYRENA, 0.9f / (1 + d * 0.012f), 0); ost = g; } /* syrena trzy razy na dobę */
}
/* ---------------------------------------------------------------- siadanie i napisy */
static int siedz_find(void) {
  if (!St.tu || W.seated) return -1; float o[3], q[3]; kxlv_local(Ko.lv, St.fr, W.px, W.gy, W.pz, o); kxlv_local(Ko.lv, St.fr, W.px + sinf(W.yaw), W.gy, W.pz + cosf(W.yaw), q); const float fx = q[0] - o[0], fz = q[2] - o[2]; int b = -1; float bd = 1.05f;
  for (int i = 0; i < nsie; i++) { if (fabsf(sie[i].d - o[1]) > 0.4f) continue; float dx = sie[i].x - o[0], dz = sie[i].z - o[2], d = hypotf(dx, dz); if (d > bd || (dx * fx + dz * fz) / (d + 1e-4f) < 0.5f || zajete(i)) continue; bd = d; b = i; } return b;
}
int stk_use(void) {
  int i = siedz_find(); if (i < 0) return 0; float a[3], b[3]; const Siedz *q = &sie[i]; kxlv_world(Ko.lv, St.fr, q->x, q->d, q->z, a); kxlv_world(Ko.lv, St.fr, q->x + sinf(q->yaw), q->d, q->z + cosf(q->yaw), b);
  W.standX = W.px; W.standZ = W.pz; W.px = W.ppx = a[0]; W.pz = W.ppz = a[2]; W.yaw = atan2f(b[0] - a[0], b[2] - a[2]); W.pitch = 0; W.seatEye = q->h + 0.34f; W.seated = 1; St.siad = 1; return 1;
}
const char *stk_prompt(void) { return siedz_find() >= 0 ? "Usiądź" : NULL; }
const char *stk_info(void) { static float t; static int byl; if (St.tu && !byl) t = g_time; byl = St.tu; return St.tu && g_time - t < 5 ? "Parowiec „Lake Empress”  •  Buffalo – Cleveland – Detroit – Chicago" : NULL; }

/* ---------------------------------------------------------------- rysowanie */
void stk_dry(void) { /* pokłady nad głową zatrzymują deszcz */
  if (!St.on || hypotf(W.px - St.x, W.pz - St.z) > 60) return; const float c = cosf(St.yaw), s = -sinf(St.yaw), y = St.y;
#define SUCHO(X0, X1, HZ, Y0, Y1) do { float m_ = ((X0) + (X1)) * 0.5f; r_dry_box(St.x + m_ * c, St.z + m_ * s, St.yaw, ((X1) - (X0)) * 0.5f, HZ, y + (Y0), y + (Y1)); } while (0)
  SUCHO(-20.7f, 18.4f, 3.66f, D0 - 0.05f, D1 - 0.06f); SUCHO(-16.6f, 14.9f, 3.43f, D1 - 0.02f, D2 - 0.06f); SUCHO(7.3f, 13.1f, 1.95f, D2 - 0.02f, DACH + 0.02f);
}
void stk_draw(void) {
  if (!Mi || !St.on || !g_render || !Ko.lv) return; const float a = CLAMP(g_alpha, 0, 1), x = St.px + (St.x - St.px) * a, y = St.py + (St.y - St.py) * a, z = St.pz + (St.z - St.pz) * a, yaw = St.pyaw + (St.yaw - St.pyaw) * a; const V3 e = g_camPos; const int sh = r_shadow_active();
  const M4 M = m4_mul(m4_mul(m4_translate(x, y, z), m4_roty(yaw)), m4_rotx(0.0028f * sinf(g_time * 0.55f))); const float c = cosf(yaw), s = sinf(yaw), dx = e.x - x, dz = e.z - z, lx = dx * c - dz * s, lz = dx * s + dz * c, d = hypotf(fmaxf(0, fabsf(lx) - 28), fmaxf(0, fabsf(lz) - 4));
  if (d > (sh ? 60 : g_viewFar + 10) || !r_visible_sphere(x, y + 5, z, 31)) { if (!sh && d > 60) r_room_off(SLOT); return; }
  buduj(); if (d > (sh ? 30 : 85)) { r_draw(&Gs[G_DAL], &M, 0); if (!sh && St.cuma && d < 160) { M4 I = m4_identity(); r_draw(&Gs[G_CUM], &I, 0); } }
  else {
    r_draw(&Gs[G_KAD], &M, 0); r_draw(&Gs[d < (sh ? 12 : 40) ? G_DET : G_SRO], &M, 0); if (St.cuma) { M4 I = m4_identity(); r_draw(&Gs[G_CUM], &I, 0); } else r_draw(&Gs[G_FUR], &M, 0);
    if (!sh) { const int h = clock_hour(), L = h >= 16 || h < 8 ? 8 : 2; swiatlo(L); const float m = (SA + SB) * 0.5f; r_room(SLOT, x + m * c, z - m * s, yaw, (SB - SA) * 0.5f + 0.02f, H1 - 0.04f, y + D0 - 0.03f, y + SUF); r_rooms_use(1); if (d < 34) r_draw(&Gs[G_WNE], &M, 0); r_rooms_use(0); if (d < 60) r_draw_glass(&Gs[G_SZK], &M, 0x1CFFFFFF); }
  }
  if (sh && d > 12) return; { const float w = fminf(1, 0.25f + g_wx.now.wind * 0.9f), k = 0.30f * sinf(g_time * 1.7f) * w + 0.12f * sinf(g_time * 4.1f) * w; const V3 P3[2] = {v3(-28.0f, D0 + 2.86f, 0), v3(-18.9f - 0.045f * 7.4f, 11.2f, 0)}; if (d < 120) for (int i = 0; i < 2; i++) { M4 B = m4_mul(M, m4_mul(m4_translate(P3[i].x, P3[i].y, P3[i].z), m4_mul(m4_roty(k + i * 0.3f), m4_rotz((1 - w) * 0.5f)))); r_draw(&Gs[G_BAN], &B, 0); } }
  if (sh) return; for (int q = 0; q < 2; q++) for (int k = 0; k < 7; k++) { /* dym z kominów: kocioł pod parą */ float ph = fmodf(g_time * 0.085f + k / 7.0f + q * 0.31f, 1), X = q ? -3.9f : 2.9f; X += -0.11f * 3.6f; V3 p = m4_point(M, v3(X, D2 + 0.58f + 3.75f, 0)); const float w = 0.5f + g_wx.now.wind * 3.0f; r_puff_seed(p.x + ph * w * 2.2f + 0.15f * sinf(ph * 9 + q), p.y + ph * 3.4f, p.z + 0.4f * ph * w, 0.75f + ph * 2.3f, 0.30f, 0.29f, 0.285f, 0.20f * (1 - ph) * fminf(1, ph * 7), k * 0.381966f + q * 0.17f); }
}

/* ---------------------------------------------------------------- testy */
int stk_debug(int n, char **t) { /* debug statek stan | x y z: gracz w układzie statku | plyn X Z YAW | cuma */
  if (n < 1 || !Ko.lv) return 0; if (!strcmp(t[0], "stan")) { float o[3]; kxlv_local(Ko.lv, St.fr, W.px, W.gy, W.pz, o); int q = 0; for (int i = 0; i < NL; i++) q += ludOk && lud[i] >= 0; fprintf(stderr, "statek: x %.2f z %.2f y %.2f kąt %.2f, przy molo %d; gracz %.2f %.2f %.2f, na pokładzie %d, dach %d, ludzi %d, miejsc %d\n", St.x, St.z, St.y, St.yaw, St.cuma, o[0], o[1], o[2], St.tu, St.dach, q, nsie); return 1; }
  if (!strcmp(t[0], "cuma")) { stk_place(BX, BZ, PI_F, 1); return 1; } if (!strcmp(t[0], "plyn") && n >= 4) { stk_steer((float)atof(t[1]), (float)atof(t[2]), (float)atof(t[3])); return 1; }
  if (n >= 3) { float x, y, z; stk_world((float)atof(t[0]), (float)atof(t[1]), (float)atof(t[2]), &x, &y, &z); W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = y; W.vx = W.vz = W.jumpY = 0; if (n >= 4) W.yaw = (float)atof(t[3]) + St.yaw; return 1; } return 0;
}
int stk_var(const char *n, int *v) {
  if (!strcmp(n, "statek")) { *v = stk_aboard(); return 1; } if (!strcmp(n, "statek_poklad")) { float o[3]; if (!Ko.lv || !St.fr) { *v = -1; return 1; } kxlv_local(Ko.lv, St.fr, W.px, W.gy, W.pz, o); *v = !St.tu ? -1 : o[1] < D0 + 0.7f ? 0 : o[1] < D1 + 0.7f ? 1 : 2; return 1; }
  if (!strcmp(n, "siedzi")) { *v = W.seated != 0; return 1; }
  if (!strcmp(n, "statek_ludzi")) { int q = 0; for (int i = 0; i < NL; i++) q += ludOk && lud[i] >= 0; *v = q < 12 ? q : 12; return 1; } /* 12 = pełno */ return 0;
}
