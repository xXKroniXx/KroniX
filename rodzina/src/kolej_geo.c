/* Kolej nadziemna: bryły. Stalowa estakada na słupach przy krawężniku, podkłady i szyny, perony z daszkiem, ławkami i tablicami, schody na chodnik
 * oraz wagon: pudło z prawdziwymi oknami, rozsuwane drzwi i wnętrze z ławkami. */
#include "kolej.h"

GMesh ko_mesh[KM_N];
#define STAL 0xFF39423A   /* zielonkawa farba na stali */
#define STALC 0xFF2C322E
#define DESKA 0xFFB8B0A2
#define KREM 0xFFDCCDA6

static void P(int ax, float s, KxrlPt *q) { kxrl_at(&Ko.R.ax[ax], s, q); }
/* belka wzdłuż osi między s0 a s1 */
static void lon(const KxrlPt *a, const KxrlPt *b, float lat, float hw, float y0, float y1, int mask) {
  V3 A = ko_at(a, lat - hw, y0), B = ko_at(a, lat + hw, y0), C = ko_at(b, lat + hw, y0), D = ko_at(b, lat - hw, y0), A1 = A, B1 = B, C1 = C, D1 = D; A1.y += y1 - y0; B1.y += y1 - y0; C1.y += y1 - y0; D1.y += y1 - y0;
  if (mask & 1) mb_quad_world(O, A1, B1, C1, D1);
  if (mask & 2) mb_quad_world(O, B, A, D, C);
  if (mask & 4) { mb_quad_world(O, D, A, A1, D1); mb_quad_world(O, B, C, C1, B1); }
  if (mask & 8) { mb_quad_world(O, A, B, B1, A1); mb_quad_world(O, C, D, D1, C1); }
}
/* belka w poprzek w punkcie osi: od lat0 do lat1, pół grubości h wzdłuż osi */
static void crs(const KxrlPt *q, float l0, float l1, float h, float y0, float y1, int mask) {
  KxrlPt a = *q, b = *q; a.x -= q->dx * h; a.z -= q->dz * h; b.x += q->dx * h; b.z += q->dz * h; lon(&a, &b, (l0 + l1) * 0.5f, (l1 - l0) * 0.5f, y0, y1, mask);
}
static void beam(const KxrlPt *a, float la, float ya, const KxrlPt *b, float lb, float yb, float hw) { mb_beam(O, ko_at(a, la, ya), ko_at(b, lb, yb), hw); }
/* pionowa tafla wzdłuż osi, widoczna z obu stron */
static void sheet(const KxrlPt *a, const KxrlPt *b, float lat, float y0, float y1) {
  V3 A = ko_at(a, lat, y0), B = ko_at(b, lat, y0), C = ko_at(b, lat, y1), D = ko_at(a, lat, y1); mb_quad_world(O, A, B, C, D); mb_quad_world(O, B, A, D, C);
}
static KxrlPt step(const KxrlPt *q, float u) { KxrlPt p = *q; p.x += q->dx * u; p.z += q->dz * u; return p; }

/* ---------------------------------------------------------------- estakada */
static int deck_open(const KPc *c, int k) { return c->open >> k & 1; }
static void piece(const KPc *c, int lev) {
  KxrlPt a, b; P(c->axis, c->s0, &a); P(c->axis, c->s1, &b); float L = c->s1 - c->s0;
  if (lev == 2) { mb_paint(STALC, L_RIVET); lon(&a, &b, 0, 1.95f, -0.64f, -0.10f, 7); return; }
  if (lev == 1) {
    mb_paint(0xFF6E665A, L_PLANKS); lon(&a, &b, 0, 1.75f, -0.17f, -0.08f, 3); if (!c->over) for (int k = -1; k <= 1; k += 2) lon(&a, &b, k * 2.15f, 0.36f, -0.15f, -0.10f, 3);
    mb_paint(STAL, L_RIVET); for (int k = -1; k <= 1; k += 2) { lon(&a, &b, k * 1.70f, 0.06f, -0.66f, -0.17f, 6); lon(&a, &b, k * 0.40f, 0.06f, -0.66f, -0.17f, 6); }
    mb_paint(0xFF77706A, L_METAL); for (int k = 0; k < 4; k++) lon(&a, &b, (k & 1 ? 1 : -1) * KO_TR + (k & 2 ? 0.378f : -0.378f), 0.025f, -0.08f, 0, 5);
    mb_paint(STAL, L_METAL); for (int k = 0; k < 2; k++) if (!deck_open(c, k)) sheet(&a, &b, (k ? 1 : -1) * 2.50f, 0.34f, 0.38f);
    return;
  }
  /* podkłady: między nimi widać ulicę */
  mb_paint(0xFF5A4E42, L_PLANKS); int n = (int)(L / 0.31f + 0.5f); if (n < 1) n = 1;
  for (int i = 0; i < n; i++) {
    KxrlPt q; P(c->axis, c->s0 + (i + 0.5f) * L / n, &q); uint32_t h = H32(i, (int)(c->s0 * 4), c->axis);
    if (c->over & 1) { if (i & 1) continue; }
    P_.col = 0xFF000000u | ((0x72 + (h & 31)) << 16) | ((0x68 + (h & 31)) << 8) | (0x5C + (h & 31));
    for (int k = -1; k <= 1; k += 2) { float e = (h >> (6 + k) & 7) * 0.012f; crs(&q, k * KO_TR - 0.66f - e, k * KO_TR + 0.66f - (k > 0 ? 0 : 0.02f), 0.058f, -0.165f, -0.078f, 15); }
  }
  /* szyny, odbojnice i trzecia szyna w drewnianej osłonie */
  mb_paint(0xFF8C8782, L_METAL); for (int k = 0; k < 4; k++) lon(&a, &b, (k & 1 ? 1 : -1) * KO_TR + (k & 2 ? 0.378f : -0.378f), 0.019f, -0.078f, 0, 5);
  mb_paint(0xFF5C4A40, L_METAL); for (int k = 0; k < 4; k++) lon(&a, &b, (k & 1 ? 1 : -1) * KO_TR + (k & 2 ? 0.378f : -0.378f), 0.040f, -0.080f, -0.066f, 5);
  if (!(c->over & 1)) {
    mb_paint(0xFF7E7466, L_PLANKS); for (int k = -1; k <= 1; k += 2) lon(&a, &b, k * (KO_TR + 0.545f), 0.045f, -0.078f, -0.018f, 5);
    mb_paint(0xFF6E5A4E, L_METAL); for (int k = -1; k <= 1; k += 2) lon(&a, &b, k * 0.235f, 0.02f, -0.030f, 0.045f, 5);
    mb_paint(0xFF9A9284, L_PLANKS); for (int k = -1; k <= 1; k += 2) lon(&a, &b, k * 0.225f, 0.048f, 0.075f, 0.095f, 7);
  }
  /* blachownice: środnik i pasy */
  mb_paint(STAL, L_RIVET);
  for (int k = 0; k < 4; k++) { float l = (k & 1 ? 1 : -1) * (k & 2 ? 1.70f : 0.40f); lon(&a, &b, l, 0.014f, -0.64f, -0.18f, 4); lon(&a, &b, l, 0.085f, -0.67f, -0.64f, 7); lon(&a, &b, l, 0.085f, -0.195f, -0.165f, 7); }
  crs(&a, -1.69f, 1.69f, 0.018f, -0.60f, -0.24f, 6); { KxrlPt m; P(c->axis, (c->s0 + c->s1) * 0.5f, &m); if (L > 3) crs(&m, -1.69f, 1.69f, 0.018f, -0.60f, -0.24f, 6); }
  /* pomost dla torowców z poręczą */
  for (int k = 0; k < 2; k++) {
    float g = k ? 1.0f : -1.0f; if (deck_open(c, k)) continue;
    mb_paint(DESKA, L_PLANKS); lon(&a, &b, g * 2.14f, 0.37f, -0.150f, -0.105f, 7);
    mb_paint(STAL, L_METAL); int m = (int)(L / 1.9f + 0.5f); if (m < 1) m = 1;
    for (int i = 0; i < m; i++) { KxrlPt q; P(c->axis, c->s0 + (i + 0.5f) * L / m, &q); crs(&q, g > 0 ? 1.70f : -2.52f, g > 0 ? 2.52f : -1.70f, 0.03f, -0.23f, -0.15f, 14); crs(&q, g * 2.50f - 0.016f, g * 2.50f + 0.016f, 0.016f, -0.15f, 0.44f, 13); }
    lon(&a, &b, g * 2.50f, 0.016f, 0.42f, 0.452f, 7); lon(&a, &b, g * 2.50f, 0.011f, 0.145f, 0.167f, 7);
  }
}
static void bent(const KBent *b, int lev) { /* rama: dwa słupy i rygiel */
  KxrlPt q; P(b->axis, b->s, &q); float l0 = b->lat[0] ? b->lat[0] : -1.8f, l1 = b->lat[1] ? b->lat[1] : 1.8f, e0 = l0, e1 = l1; int st = b->sta >= 0; if (st) { const KSta *S = &Ko.sta[b->sta]; if (S->side & 1) e1 = fmaxf(e1, KO_P1); if (S->side & 2) e0 = fminf(e0, -KO_P1); }
  mb_paint(STAL, L_RIVET);
  if (lev) { crs(&q, e0 - 0.1f, e1 + 0.1f, 0.10f, -1.10f, -0.66f, lev == 1 ? 14 : 6); }
  else { crs(&q, e0 - 0.12f, e1 + 0.12f, 0.016f, -1.08f, -0.67f, 12); crs(&q, e0 - 0.14f, e1 + 0.14f, 0.12f, -1.12f, -1.08f, 15); crs(&q, e0 - 0.14f, e1 + 0.14f, 0.12f, -0.70f, -0.665f, 15); for (float l = e0 + 0.5f; l < e1; l += 0.9f) crs(&q, l - 0.012f, l + 0.012f, 0.11f, -1.08f, -0.70f, 4 | 8); }
  if (st) for (int k = 0; k < 2; k++) { float g = k ? 1.0f : -1.0f; if (!(Ko.sta[b->sta].side & (k ? 1 : 2))) continue; for (int i = 0; i < 2; i++) crs(&q, g * (i ? 4.2f : 2.25f) - 0.05f, g * (i ? 4.2f : 2.25f) + 0.05f, 0.05f, -0.67f, 0.30f, 12); }
  for (int k = 0; k < 2; k++) {
    if (!b->lat[k]) continue;
    mb_paint(STAL, L_RIVET);
    float l = b->lat[k], g = b->gy[k] - q.y, in = k ? -1.0f : 1.0f;
    if (lev) { crs(&q, l - 0.12f, l + 0.12f, 0.12f, g - 0.2f, -1.10f, 12); continue; }
    /* słup z dwóch ceowników: półki na zewnątrz, w środku krata */
    for (int i = -1; i <= 1; i += 2) { crs(&q, l + i * 0.105f - 0.018f, l + i * 0.105f + 0.018f, 0.135f, g, -1.12f, 12); }
    mb_paint(STALC, L_RIVET); crs(&q, l - 0.09f, l + 0.09f, 0.105f, g, -1.12f, 8); mb_paint(STAL, L_RIVET);
    for (float y = g + 0.32f; y < -1.45f; y += 0.36f) for (int f = -1; f <= 1; f += 2) { KxrlPt p = step(&q, f * 0.122f); beam(&p, l - 0.10f, y, &p, l + 0.10f, y + 0.18f, 0.012f); beam(&p, l + 0.10f, y + 0.18f, &p, l - 0.10f, y + 0.36f, 0.012f); }
    crs(&q, l - 0.19f, l + 0.19f, 0.19f, g - 0.05f, g + 0.025f, 13); mb_paint(0xFF8E8A80, L_CONCRETE); crs(&q, l - 0.24f, l + 0.24f, 0.24f, g - 0.4f, g + 0.012f, 13);
    mb_paint(STAL, L_RIVET); beam(&q, l, -1.85f, &q, l + in * 0.72f, -1.10f, 0.045f); if (st) beam(&q, l, -1.75f, &q, l - in * 0.6f, -1.10f, 0.04f);
    mb_paint(0xFFB8B4A8, L_METAL); crs(&q, l - 0.128f, l + 0.128f, 0.14f, g + 0.42f, g + 0.52f, 12); /* biały pas dla kierowców */
  }
}

/* ---------------------------------------------------------------- stacje */
static void plate(V3 c, V3 r, float hw, float y0, float y1, const char *name) { /* tabliczka z nazwą; r = w prawo dla czytającego */
  float uv[4]; int la; if (!street_sign_uv(name, &la, uv)) return;
  mb_paint(0xFFFFFFFF, la); mb_quad(O, v3(c.x - r.x * hw, y0, c.z - r.z * hw), v3(c.x + r.x * hw, y0, c.z + r.z * hw), v3(c.x + r.x * hw, y1, c.z + r.z * hw), v3(c.x - r.x * hw, y1, c.z - r.z * hw), uv[0], uv[1], uv[2], uv[3]);
}
static void lamp(V3 p, float rad) { /* biały klosz */
  mb_paint(0xFFFFF0D0, L_PLASTER); P_.emis = 0.9f; P_.flags = VF_NIGHT; mb_sphere(O, p, 0.075f, 0.075f, 0.075f, 8); P_.flags = 0; P_.emis = 0; mb_paint(STALC, L_METAL); mb_cyl(O, v3(p.x, p.y + 0.06f, p.z), 0.045f, 0.02f, 0.05f, 6, 2); addlight(p.x, p.y - 0.1f, p.z, 2.6f, 2.0f, 1.2f, rad, 0);
}
static void rail_run(const KxrlPt *a, const KxrlPt *b, float lat, float ya, float yb, int posts, float h) { /* poręcz po skosie */
  for (int i = 0; i <= posts; i++) { float t = (float)i / (posts ? posts : 1); KxrlPt q = *a; q.x += (b->x - a->x) * t; q.z += (b->z - a->z) * t; q.y = a->y + (b->y - a->y) * t; float y = ya + (yb - ya) * t; crs(&q, lat - 0.018f, lat + 0.018f, 0.018f, y - 0.05f, y + h, 13); }
  beam(a, lat, ya + h, b, lat, yb + h, 0.022f); beam(a, lat, ya + h * 0.55f, b, lat, yb + h * 0.55f, 0.012f); beam(a, lat, ya + h * 0.18f, b, lat, yb + h * 0.18f, 0.012f);
}
static void stairs(const KSta *S, int k, int e, int lev) {
  const KStair *t = &S->st[k][e]; float g = k ? 1.0f : -1.0f, d = e ? 1.0f : -1.0f, lo = KO_S0 * g, hi = KO_S1 * g; if (lo > hi) { float m = lo; lo = hi; hi = m; }
  KxrlPt a, b; ko_pt(S, d * KO_HP, 0, &a); a.y = 0; float r1 = (t->run - KO_LAND) * 0.5f, u[4] = {0, r1, r1 + KO_LAND, t->run};
  for (int i = 0; i < 3; i++) { /* policzki */
    b = step(&a, d * u[i + 1]); KxrlPt f = step(&a, d * u[i]); float y0 = ko_stair_y(t, u[i]), y1 = ko_stair_y(t, u[i + 1]);
    mb_paint(STAL, L_RIVET); for (int q = 0; q < 2; q++) { float l = q ? hi : lo; V3 A = ko_at(&f, l, y0 - 0.30f), B = ko_at(&b, l, y1 - 0.30f), C = ko_at(&b, l, y1 + 0.05f), D = ko_at(&f, l, y0 + 0.05f); if (i == 2) B.y = fmaxf(B.y, t->foot - 0.1f); mb_quad_world(O, A, B, C, D); mb_quad_world(O, B, A, D, C); }
    if (lev) { mb_paint(DESKA, L_PLANKS); V3 A = ko_at(&f, lo, y0), B = ko_at(&f, hi, y0), C = ko_at(&b, hi, y1), D = ko_at(&b, lo, y1); mb_quad_world(O, A, B, C, D); mb_quad_world(O, B, A, D, C); mb_quad_world(O, D, C, B, A); mb_paint(STAL, L_METAL); for (int q = 0; q < 2; q++) beam(&f, q ? hi : lo, y0 + 0.5f, &b, q ? hi : lo, y1 + 0.5f, 0.02f); continue; }
    mb_paint(STAL, L_METAL); for (int q = 0; q < 2; q++) rail_run(&f, &b, q ? hi : lo, y0, y1, i == 1 ? 1 : 3, 0.50f);
    if (i == 1) { mb_paint(DESKA, L_PLANKS); KxrlPt m = step(&a, d * (u[1] + u[2]) * 0.5f); crs(&m, lo, hi, KO_LAND * 0.5f, y0 - 0.05f, y0, 15); mb_paint(STAL, L_RIVET); for (int q = 0; q < 2; q++) { float l = q ? hi - 0.05f : lo + 0.05f; if (y0 - t->foot > 1) crs(&m, l - 0.045f, l + 0.045f, 0.045f, t->foot - 0.1f, y0 - 0.05f, 12); } }
    else {
      float H = y0 - y1; int n = (int)(H / 0.098f + 0.5f); float run = (u[i + 1] - u[i]) / n;
      for (int j = 0; j < n; j++) { KxrlPt m = step(&a, d * (u[i] + (j + 0.5f) * run)); float y = y0 - H * (j + 0.5f) / n; P_.col = DESKA; mb_paint(DESKA, L_PLANKS); crs(&m, lo + 0.01f, hi - 0.01f, run * 0.60f, y - 0.022f, y + 0.012f, 15); mb_paint(0xFF9A948A, L_METAL); KxrlPt w = step(&m, d * run * 0.56f); crs(&w, lo + 0.03f, hi - 0.03f, 0.012f, y + 0.012f, y + 0.016f, 1); }
    }
  }
  /* wejście z chodnika: dwa słupki, lampy i tablica z nazwą */
  KxrlPt f = step(&a, d * (t->run - 0.1f)); float y = t->foot; mb_paint(STAL, L_METAL); for (int q = 0; q < 2; q++) crs(&f, (q ? hi : lo) - 0.03f, (q ? hi : lo) + 0.03f, 0.03f, y - 0.1f, y + 1.62f, 13);
  mb_paint(STALC, L_PAINT); crs(&f, lo, hi, 0.025f, y + 1.32f, y + 1.56f, 15);
  if (!lev) {
    V3 c = ko_at(&f, (lo + hi) * 0.5f, 0), R = v3(-f.dz, 0, f.dx); for (int q = -1; q <= 1; q += 2) { V3 p = v3(c.x + f.dx * q * 0.028f, 0, c.z + f.dz * q * 0.028f), r = v3(-R.x * q, 0, -R.z * q); plate(p, r, 0.40f, y + 1.36f, y + 1.52f, S->name); }
    V3 l = ko_at(&f, k ? hi : lo, y + 1.70f); lamp(l, 5.5f);
  }
}
static void platform(const KSta *S, int k, int lev) {
  float g = k ? 1.0f : -1.0f, mid = g * (KO_P0 + KO_P1) * 0.5f, hw = (KO_P1 - KO_P0) * 0.5f; const int N = 6; int daszek = 7;
  for (int i = 0; i < N; i++) {
    float u0 = -KO_HP + 2 * KO_HP * i / N, u1 = u0 + 2 * KO_HP / N; KxrlPt a, b; ko_pt(S, u0, 0, &a); ko_pt(S, u1, 0, &b);
    mb_paint(DESKA, L_PLANKS); lon(&a, &b, mid, hw, KO_FLR - 0.07f, KO_FLR, lev == 2 ? 3 : 7);
    mb_paint(0xFF6E7A68, L_PLANKS); sheet(&a, &b, g * (KO_P1 - 0.03f), KO_FLR - 0.1f, KO_FLR + 0.92f);
    if (lev == 2) continue;
    mb_paint(STAL, L_RIVET); lon(&a, &b, g * (KO_P0 + 0.05f), 0.02f, KO_FLR - 0.32f, KO_FLR - 0.05f, 6); lon(&a, &b, g * (KO_P1 - 0.08f), 0.02f, KO_FLR - 0.32f, KO_FLR - 0.05f, 6);
    if (lev) continue;
    mb_paint(0xFFF0E8D0, L_PLANKS); lon(&a, &b, g * (KO_P0 + 0.10f), 0.045f, KO_FLR - 0.02f, KO_FLR + 0.004f, 5); /* jasna krawędź */
    mb_paint(0xFF5C5046, L_WOOD); lon(&a, &b, mid, 0.04f, KO_FLR - 0.22f, KO_FLR - 0.07f, 6);
    mb_paint(0xFF2A332C, L_PAINT); lon(&a, &b, g * (KO_P1 - 0.03f), 0.04f, KO_FLR + 0.92f, KO_FLR + 0.97f, 15);
    for (int j = 0; j < 2; j++) { KxrlPt q; ko_pt(S, u0 + (j + 0.5f) * (u1 - u0) * 0.5f, 0, &q); crs(&q, g * (KO_P1 - 0.06f) - 0.045f, g * (KO_P1 - 0.06f) + 0.045f, 0.045f, KO_FLR - 0.1f, KO_FLR + 0.93f, 12); }
    /* plakaty na parawanie */
    static const int PO[3] = {L_POSTER1, L_POSTER3, L_POSTER2}; KxrlPt m; ko_pt(S, (u0 + u1) * 0.5f, 0, &m); V3 c = ko_at(&m, g * (KO_P1 - 0.075f), 0); float yb = m.y + KO_FLR + 0.16f, px = 0.26f; V3 r = v3(-m.dx * g, 0, -m.dz * g);
    if (i != 1 && i != 4) { mb_paint(0xFFFFFFFF, PO[(i + k + (int)S->s) % 3]); mb_quad(O, v3(c.x - r.x * px, yb, c.z - r.z * px), v3(c.x + r.x * px, yb, c.z + r.z * px), v3(c.x + r.x * px, yb + 0.72f, c.z + r.z * px), v3(c.x - r.x * px, yb + 0.72f, c.z - r.z * px), 0, 0, 1, 1); }
    else { mb_paint(0xFF16261E, L_PAINT); V3 c2 = ko_at(&m, g * (KO_P1 - 0.085f), 0); (void)c2; plate(c, r, 0.95f, m.y + KO_FLR + 0.42f, m.y + KO_FLR + 0.80f, S->name); }
  }
  /* daszek na środkowej części: blacha na drewnianych krokwiach */
  KxrlPt a, b; ko_pt(S, -daszek, 0, &a); ko_pt(S, (float)daszek, 0, &b); float y0 = KO_FLR + 1.46f, y1 = KO_FLR + 1.30f; float lf = g * 1.98f, lb = g * (KO_P1 + 0.14f);
  V3 A = ko_at(&a, lf, y0), B = ko_at(&b, lf, y0), C = ko_at(&b, lb, y1), D = ko_at(&a, lb, y1); V3 up = v3(0, 0.05f, 0);
  mb_paint(0xFF6E6A62, L_CORRUGATED); if (k) mb_quad_world(O, v3add(B, up), v3add(A, up), v3add(D, up), v3add(C, up)); else mb_quad_world(O, v3add(A, up), v3add(B, up), v3add(C, up), v3add(D, up));
  mb_paint(0xFFC4BCA8, L_PLANKS); if (k) mb_quad_world(O, A, B, C, D); else mb_quad_world(O, B, A, D, C);
  mb_paint(0xFF2A332C, L_PAINT); lon(&a, &b, lf, 0.02f, y0 - 0.12f, y0 + 0.07f, 15); lon(&a, &b, lb, 0.02f, y1 - 0.06f, y1 + 0.07f, 15);
  if (lev == 2) return;
  for (int e = 0; e < 2; e++) { const KxrlPt *q = e ? &b : &a; for (int z = 0; z < 2; z++) { V3 p[4] = {ko_at(q, lf, y0 - 0.12f), ko_at(q, lb, y1 - 0.06f), ko_at(q, lb, y1 + 0.06f), ko_at(q, lf, y0 + 0.06f)}; if (z) mb_quad_world(O, p[0], p[1], p[2], p[3]); else mb_quad_world(O, p[1], p[0], p[3], p[2]); } }
  mb_paint(STAL, L_METAL);
  for (int i = 0; i < 5; i++) { KxrlPt q; ko_pt(S, -daszek + 0.6f + i * (daszek * 2 - 1.2f) / 4, 0, &q); float l = g * 4.12f; crs(&q, l - 0.04f, l + 0.04f, 0.04f, KO_FLR, KO_FLR + 1.36f, 12); if (!lev) { beam(&q, l, KO_FLR + 0.95f, &q, g * 3.1f, KO_FLR + 1.37f, 0.022f); crs(&q, fminf(lf, lb), fmaxf(lf, lb), 0.03f, KO_FLR + 1.30f, KO_FLR + 1.345f, 6); } }
  if (lev) return;
  for (int i = 0; i < 3; i++) { KxrlPt q; ko_pt(S, (i - 1) * 4.6f, 0, &q); lamp(ko_at(&q, g * 2.95f, KO_FLR + 1.24f), 6); }
  for (int i = 0; i < 2; i++) { KxrlPt q; ko_pt(S, (i ? 1 : -1) * 10.2f, 0, &q); mb_paint(STAL, L_METAL); crs(&q, g * 4.18f - 0.03f, g * 4.18f + 0.03f, 0.03f, KO_FLR, KO_FLR + 1.42f, 13); lamp(ko_at(&q, g * 4.18f, KO_FLR + 1.50f), 6); }
  /* tablice z nazwą pod daszkiem, w poprzek peronu: czytelne z okna i ze schodów */
  for (int i = -1; i <= 1; i += 2) { KxrlPt q; ko_pt(S, i * 5.4f, 0, &q); mb_paint(0xFF16261E, L_PAINT); crs(&q, fminf(g * 2.35f, g * 3.75f), fmaxf(g * 2.35f, g * 3.75f), 0.015f, KO_FLR + 1.04f, KO_FLR + 1.24f, 15);
    V3 c = ko_at(&q, g * 3.05f, 0), R = v3(-q.dz, 0, q.dx); for (int e = -1; e <= 1; e += 2) plate(v3(c.x + q.dx * e * 0.02f, 0, c.z + q.dz * e * 0.02f), v3(-R.x * e, 0, -R.z * e), 0.66f, q.y + KO_FLR + 1.05f, q.y + KO_FLR + 1.23f, S->name); }
  /* ławki plecami do parawanu */
  for (int i = -1; i <= 1; i += 2) { KxrlPt q; ko_pt(S, i * 3.1f, 0, &q); V3 p = ko_at(&q, g * 4.02f, KO_FLR); model_add(O, MD_BENCH, p.x, p.y, p.z, atan2f(-q.dz * g, q.dx * g), 1, 0); }
  { KxrlPt q; ko_pt(S, 0.9f, 0, &q); V3 p = ko_at(&q, g * 4.12f, KO_FLR); model_add(O, MD_TRASH, p.x, p.y, p.z, 0, 0.9f, 0); }
  /* czoła peronu: poręcz zostawia schody i wyjście na pomost */
  mb_paint(STAL, L_METAL);
  for (int e = 0; e < 2; e++) {
    KxrlPt q; ko_pt(S, (e ? 1 : -1) * (KO_HP - 0.03f), 0, &q); float f0 = 2.55f, f1 = S->st[k][e].ok ? KO_S0 : KO_P1; for (int j = 0; j < 3; j++) { float y = KO_FLR + 0.12f + j * 0.19f; crs(&q, fminf(g * f0, g * f1), fmaxf(g * f0, g * f1), 0.012f, y, y + 0.024f, 15); }
    for (int j = 0; j <= 2; j++) { float l = g * (f0 + (f1 - f0) * j / 2); crs(&q, l - 0.02f, l + 0.02f, 0.02f, KO_FLR - 0.05f, KO_FLR + 0.54f, 13); }
    for (int j = 0; j < 3; j++) { KxrlPt w = step(&q, (e ? 1 : -1) * (0.12f + j * 0.2f)); mb_paint(DESKA, L_PLANKS); crs(&w, fminf(g * 1.9f, g * 2.5f), fmaxf(g * 1.9f, g * 2.5f), 0.11f, -0.10f, KO_FLR - 0.13f * (j + 1), 13); mb_paint(STAL, L_METAL); }
  }
}
static void bumper(int ax, int end, int lev) { /* koniec toru */
  if (lev > 1) return;
  KxrlPt q; P(ax, end ? Ko.e1[ax] : Ko.e0[ax], &q); float d = end ? -1.0f : 1.0f;
  mb_paint(0xFF6A5442, L_WOOD); for (int k = -1; k <= 1; k += 2) { KxrlPt p = step(&q, d * 0.5f); crs(&p, k * KO_TR - 0.5f, k * KO_TR + 0.5f, 0.09f, 0.22f, 0.50f, 15); mb_paint(0xFFA03A28, L_PAINT); KxrlPt w = step(&p, d * 0.095f); crs(&w, k * KO_TR - 0.42f, k * KO_TR + 0.42f, 0.01f, 0.28f, 0.44f, 15); mb_paint(STAL, L_RIVET); for (int i = -1; i <= 1; i += 2) { KxrlPt z = step(&q, d * 0.05f); beam(&p, k * KO_TR + i * 0.378f, 0.40f, &z, k * KO_TR + i * 0.378f, -0.05f, 0.035f); crs(&p, k * KO_TR + i * 0.378f - 0.04f, k * KO_TR + i * 0.378f + 0.04f, 0.04f, -0.1f, 0.3f, 12); } mb_paint(0xFF6A5442, L_WOOD); }
  mb_paint(STAL, L_METAL); for (int j = 0; j < 3; j++) crs(&q, -2.5f, 2.5f, 0.014f, 0.05f + j * 0.19f, 0.08f + j * 0.19f, 15); for (int j = 0; j <= 4; j++) crs(&q, -2.5f + j * 1.25f - 0.02f, -2.5f + j * 1.25f + 0.02f, 0.02f, -0.6f, 0.46f, 13);
}
void kol_build(float x0, float z0, float x1, float z1, int lev) {
#define IN(X, Z) ((X) >= x0 && (X) < x1 && (Z) >= z0 && (Z) < z1)
  for (int i = 0; i < Ko.npc; i++) if (IN(Ko.pc[i].x, Ko.pc[i].z)) piece(&Ko.pc[i], lev);
  for (int i = 0; i < Ko.nbent; i++) if (IN(Ko.bent[i].x, Ko.bent[i].z)) bent(&Ko.bent[i], lev);
  for (int i = 0; i < Ko.nsta; i++) { const KSta *S = &Ko.sta[i]; if (IN(S->x, S->z)) for (int k = 0; k < 2; k++) if (S->side & (k ? 1 : 2)) { platform(S, k, lev); if (lev < 2) for (int e = 0; e < 2; e++) if (S->st[k][e].ok) stairs(S, k, e, lev); } }
  for (int a = 0; a < Ko.nax; a++) if (!Ko.R.ax[a].closed) for (int e = 0; e < 2; e++) { KxrlPt q; P(a, e ? Ko.e1[a] : Ko.e0[a], &q); if (IN(q.x, q.z)) bumper(a, e, lev); }
}

/* ---------------------------------------------------------------- wagon */
static MB *B;
static void bx(float x0, float y0, float z0, float x1, float y1, float z1, int f) { mb_box_faces(B, v3(fminf(x0, x1), y0, fminf(z0, z1)), v3(fmaxf(x0, x1), y1, fmaxf(z0, z1)), f); }
/* pion x0..x1 na boku s (±1) w odległości z; twarzą na zewnątrz albo do środka */
static void side(float x0, float x1, float y0, float y1, float z, int s, int in) {
  V3 a = v3(x0, y0, s * z), b = v3(x1, y0, s * z), c = v3(x1, y1, s * z), d = v3(x0, y1, s * z); if ((s > 0) != (in != 0)) mb_quad_world(B, a, b, c, d); else mb_quad_world(B, b, a, d, c);
}
static const float WI[6][2] = {{-3.14f, -2.54f}, {-1.60f, -0.86f}, {-0.76f, -0.05f}, {0.05f, 0.76f}, {0.86f, 1.60f}, {2.54f, 3.14f}};
#define WY0 1.02f
#define WY1 1.55f
#define DY1 1.64f
static void skin(float z, int in, uint32_t low, uint32_t band, int ll, int lb) { /* bok wagonu z otworami okien i drzwi */
  for (int s = -1; s <= 1; s += 2) {
    static const float SEG[3][2] = {{-KW_L, -KW_DX - KW_DW}, {-KW_DX + KW_DW, KW_DX - KW_DW}, {KW_DX + KW_DW, KW_L}};
    for (int k = 0; k < 3; k++) { mb_paint(low, ll); side(SEG[k][0], SEG[k][1], in ? KO_FLR : 0.40f, WY0 - 0.06f, z, s, in); mb_paint(band, lb); side(SEG[k][0], SEG[k][1], WY0 - 0.06f, WY0, z, s, in); side(SEG[k][0], SEG[k][1], WY1, DY1, z, s, in); }
    mb_paint(band, lb); float x = -KW_L; for (int i = 0; i < 6; i++) { /* słupki międzyokienne */
      if (i == 1 || i == 5) { side(x, i == 1 ? -KW_DX - KW_DW : KW_DX - KW_DW, WY0, WY1, z, s, in); x = i == 1 ? -KW_DX + KW_DW : KW_DX + KW_DW; }
      side(x, WI[i][0], WY0, WY1, z, s, in); x = WI[i][1]; }
    side(x, KW_L, WY0, WY1, z, s, in);
    mb_paint(low, ll); side(-KW_L, KW_L, DY1, KW_TOP, z, s, in); if (!in) for (int e = -1; e <= 1; e += 2) side(e * KW_DX - KW_DW, e * KW_DX + KW_DW, 0.40f, KO_FLR, z, s, in);
  }
}
static void frames(void) { /* ościeża: grubość ściany w oknach i drzwiach */
  for (int s = -1; s <= 1; s += 2) {
    float a = s * KW_IN, b = s * KW_W; mb_paint(0xFF6A4A30, L_WOOD);
    for (int i = 0; i < 6; i++) { float x0 = WI[i][0], x1 = WI[i][1]; bx(x0, WY0 - 0.022f, a - s * 0.015f, x1, WY0 + 0.002f, b + s * 0.014f, 63 & ~4); bx(x0, WY1, a, x1, WY1 + 0.01f, b, 4); bx(x0 - 0.01f, WY0, a, x0, WY1, b, 2); bx(x1, WY0, a, x1 + 0.01f, WY1, b, 1); }
    mb_paint(0xFF4E5A50, L_PAINT); for (int e = -1; e <= 1; e += 2) { float x0 = e * KW_DX - KW_DW, x1 = e * KW_DX + KW_DW; bx(x0 - 0.01f, KO_FLR, a, x0, DY1, b, 2); bx(x1, KO_FLR, a, x1 + 0.01f, DY1, b, 1); bx(x0, DY1, a, x1, DY1 + 0.01f, b, 4); mb_paint(0xFF9A948A, L_GRATE); mb_paint(0xFF8A857C, L_METAL); bx(x0, KO_FLR - 0.03f, s * 0.66f, x1, KO_FLR + 0.004f, s * (KW_W + 0.07f), 8 | (s > 0 ? 32 : 16) | 4); mb_paint(0xFF4E5A50, L_PAINT); }
  }
}
static void roof(int in) { /* dach łukowy z podniesionym środkiem i okienkami */
  float L = KW_L + (in ? 0 : 0.10f); static const float Z[4] = {0.80f, 0.62f, 0.40f, 0.36f}, Y[4] = {1.80f, 1.925f, 1.99f, 1.995f};
  if (in) { mb_paint(0xFFEDE3CC, L_PAINT); for (int s = -1; s <= 1; s += 2) { V3 a = v3(-L, KW_TOP, s * KW_IN), b = v3(L, KW_TOP, s * KW_IN), c = v3(L, 1.90f, s * 0.36f), d = v3(-L, 1.90f, s * 0.36f); if (s > 0) mb_quad_world(B, b, a, d, c); else mb_quad_world(B, a, b, c, d); bx(-L, 1.90f, s * 0.36f, L, 2.05f, s * 0.35f, s > 0 ? 16 : 32); } bx(-L, 2.05f, -0.36f, L, 2.06f, 0.36f, 4); return; }
  mb_paint(0xFF3C3A38, L_LINEN);
  for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) { V3 a = v3(-L, Y[i], s * Z[i]), b = v3(L, Y[i], s * Z[i]), c = v3(L, Y[i + 1], s * Z[i + 1]), d = v3(-L, Y[i + 1], s * Z[i + 1]); if (s > 0) mb_quad_world(B, a, b, c, d); else mb_quad_world(B, b, a, d, c); }
  mb_rbox(B, v3(-L + 0.25f, 1.98f, -0.36f), v3(L - 0.25f, 2.14f, 0.36f), 0.03f); mb_paint(0xFF6A6458, L_WINDOW); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 9; i++) { float x = -2.8f + i * 0.66f; bx(x, 2.02f, s * 0.362f, x + 0.44f, 2.10f, s * 0.366f, s > 0 ? 32 : 16); }
  mb_paint(0xFF2E2C2A, L_METAL); for (int i = 0; i < 4; i++) mb_cyl(B, v3(-2.4f + i * 1.6f, 2.14f, 0), 0.07f, 0.05f, 0.06f, 8, 2);
  mb_paint(0xFF3C3A38, L_PAINT); for (int e = -1; e <= 1; e += 2) { V3 p[8]; for (int i = 0; i < 4; i++) { p[i] = v3(e * L, Y[i], -Z[i]); p[7 - i] = v3(e * L, Y[i], Z[i]); } for (int i = 1; i < 7; i++) { float u[2] = {0, 0}; if (e > 0) mb_tri(B, p[0], p[i], p[i + 1], u, u, u); else mb_tri(B, p[0], p[i + 1], p[i], u, u, u); } }
}
static void ends(int in) { /* czoła z drzwiami przejściowymi i oknami */
  for (int e = -1; e <= 1; e += 2) {
    float x = e * (in ? KW_L - 0.05f : KW_L), z = in ? KW_IN : KW_W, y0 = in ? KO_FLR : 0.40f; int f = (e > 0) != (in != 0) ? 2 : 1; float t = f == 2 ? -0.01f : 0.01f;
#define EN(z0, z1, a, b) bx(x, a, z0, x + t, b, z1, f)
    mb_paint(in ? 0xFF7A5636 : 0xFF33443A, in ? L_WAINSCOT : L_PAINT); if (in) mb_paint(0xFF7A5636, L_WOOD); EN(-z, -0.24f, y0, WY0); EN(0.24f, z, y0, WY0); EN(-z, z, DY1, KW_TOP + (in ? 0.02f : 0));
    if (in) { mb_paint(0xFFEDE3CC, L_PAINT); EN(-0.62f, 0.62f, KW_TOP, 1.84f); EN(-0.36f, 0.36f, 1.84f, 2.05f); mb_paint(0xFF7A5636, L_WOOD); }
    for (int s = -1; s <= 1; s += 2) { EN(s * 0.24f, s * 0.32f, WY0, DY1); EN(s * 0.66f, s * z, WY0, DY1); EN(s * 0.32f, s * 0.66f, WY1, DY1); }
    mb_paint(in ? 0xFF6A4426 : 0xFF4A2A1E, in ? L_WOOD : L_PAINT); EN(-0.24f, 0.24f, y0, WY0 - 0.02f); EN(-0.24f, -0.17f, WY0 - 0.02f, DY1); EN(0.17f, 0.24f, WY0 - 0.02f, DY1); EN(-0.17f, 0.17f, WY1, DY1);
    mb_paint(0xFFC8A860, L_BRASS); bx(x, 0.98f, 0.12f, x + e * (in ? -0.03f : 0.03f), 1.0f, 0.20f, 63);
#undef EN
  }
}
static void under(void) { /* rama, wózki, koła, sprzęgi, schowki */
  mb_paint(0xFF1E1D1C, L_METAL); bx(-KW_L, 0.32f, -0.62f, KW_L, 0.42f, 0.62f, 63); mb_paint(0xFF262422, L_RIVET); bx(-0.9f, 0.16f, -0.60f, 0.5f, 0.34f, -0.30f, 63 & ~8); bx(-0.4f, 0.18f, 0.28f, 1.0f, 0.34f, 0.60f, 63 & ~8);
  for (int e = -1; e <= 1; e += 2) {
    float c = e * 2.2f; mb_paint(0xFF232120, L_RIVET); for (int s = -1; s <= 1; s += 2) { bx(c - 0.62f, 0.14f, s * 0.46f, c + 0.62f, 0.26f, s * 0.53f, 63); bx(c - 0.16f, 0.10f, s * 0.44f, c + 0.16f, 0.32f, s * 0.55f, 63); } bx(c - 0.10f, 0.14f, -0.46f, c + 0.10f, 0.32f, 0.46f, 63);
    for (int w = -1; w <= 1; w += 2) { float x = c + w * 0.44f; mb_paint(0xFF5A5652, L_METAL); for (int s = -1; s <= 1; s += 2) { mb_cyl_z(B, v3(x, 0.195f, s * 0.378f), 0.195f, 0.055f, 16, 3); mb_cyl_z(B, v3(x, 0.195f, s * 0.340f), 0.215f, 0.014f, 16, 3); } mb_paint(0xFF2A2826, L_METAL); mb_cyl_z(B, v3(x, 0.195f, 0), 0.035f, 1.02f, 8, 3); }
    mb_paint(0xFF2A2826, L_METAL); bx(e * KW_L, 0.26f, -0.06f, e * (KW_L + 0.16f), 0.38f, 0.06f, 63); mb_paint(0xFF6A3A22, L_WOOD); bx(e * KW_L, 0.36f, -0.70f, e * (KW_L + 0.09f), 0.46f, 0.70f, 63); /* belka czołowa */
    mb_paint(0xFF2A2826, L_METAL); for (int s = -1; s <= 1; s += 2) { bx(e * (KW_L + 0.06f), 0.46f, s * 0.29f, e * (KW_L + 0.09f), 0.96f, s * 0.31f, 63); }
  }
}
static void body_out(void) {
  skin(KW_W, 0, 0xFF33443A, KREM, L_PAINT, L_PAINT); frames(); ends(0); roof(0); under();
  mb_paint(0xFFC8A860, L_PAINT); for (int s = -1; s <= 1; s += 2) { static const float SEG[3][2] = {{-KW_L, -KW_DX - KW_DW}, {-KW_DX + KW_DW, KW_DX - KW_DW}, {KW_DX + KW_DW, KW_L}}; for (int k = 0; k < 3; k++) { side(SEG[k][0], SEG[k][1], 0.90f, 0.915f, KW_W + 0.002f, s, 0); side(SEG[k][0], SEG[k][1], 0.44f, 0.452f, KW_W + 0.002f, s, 0); } mb_paint(0xFF2A2826, L_METAL); bx(-KW_L, KW_TOP - 0.02f, s * KW_W, KW_L, KW_TOP + 0.012f, s * (KW_W + 0.03f), 63); mb_paint(0xFFC8A860, L_PAINT); } /* złota linia i rynna */
}
static void body_in(void) {
  mb_paint(0xFF6E543C, L_WOODFLOOR); bx(-KW_L + 0.05f, KO_FLR - 0.02f, -KW_IN, KW_L - 0.05f, KO_FLR, KW_IN, 8);
  skin(KW_IN, 1, 0xFF7A5636, 0xFF8A6440, L_WOOD, L_WOOD); ends(1); roof(1);
  mb_paint(0xFF8A6440, L_WOOD); for (int s = -1; s <= 1; s += 2) { bx(-KW_L + 0.05f, KO_FLR, s * KW_IN, KW_L - 0.05f, KO_FLR + 0.06f, s * (KW_IN - 0.015f), 63 & ~4); }
  static const float SE[3][2] = {{-3.18f, -2.46f}, {-1.66f, 1.66f}, {2.46f, 3.18f}}; /* ławki wzdłuż ścian: plecionka na sprężynach */
  for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) {
    float x0 = SE[k][0], x1 = SE[k][1]; mb_paint(0xFFB08A4E, L_LINEN); mb_rbox(B, v3(x0, 0.70f, s > 0 ? 0.47f : -KW_IN), v3(x1, 0.765f, s > 0 ? KW_IN : -0.47f), 0.022f); mb_rbox(B, v3(x0, 0.765f, s > 0 ? KW_IN - 0.055f : -KW_IN), v3(x1, 1.0f, s > 0 ? KW_IN : -KW_IN + 0.055f), 0.018f);
    mb_paint(0xFF5A3E28, L_WOOD); bx(x0, KO_FLR, s * 0.50f, x1, 0.70f, s * 0.52f, 63 & ~8 & ~4); for (int e = 0; e < 2; e++) { float x = e ? x1 : x0; if (fabsf(x) > 3.1f) continue; bx(x - 0.015f, KO_FLR, s * 0.46f, x + 0.015f, 0.98f, s * KW_IN, 63 & ~4); mb_paint(0xFFC8A860, L_BRASS); mb_cyl(B, v3(x, 0.98f, s * 0.47f), 0.013f, 0.013f, 0.86f, 6, 0); mb_paint(0xFF5A3E28, L_WOOD); }
    /* reklamy nad oknami */
    static const int PO[3] = {L_POSTER2, L_POSTER1, L_POSTER3}; if (k == 1) for (int i = 0; i < 4; i++) { float x = -1.35f + i * 0.78f, y = 1.655f, z = s * (KW_IN - 0.006f); mb_paint(0xFFE8E0D0, PO[(i + (s > 0)) % 3]); V3 a = v3(x, y, z), b = v3(x + 0.34f, y, z), c = v3(x + 0.34f, y + 0.13f, z), d = v3(x, y + 0.13f, z); if (s < 0) mb_quad(B, a, b, c, d, 0, 0.30f, 1, 0.72f); else mb_quad(B, b, a, d, c, 0, 0.30f, 1, 0.72f); }
  }
  mb_paint(0xFFC8A860, L_BRASS); for (int s = -1; s <= 1; s += 2) { mb_cyl_x(B, v3(0, 1.70f, s * 0.36f), 0.011f, 3.36f, 6, 0); for (int i = 0; i < 8; i++) { float x = -1.5f + i * 0.43f; mb_paint(0xFF3A2A1C, L_LEATHER); bx(x - 0.010f, 1.56f, s * 0.36f - 0.004f, x + 0.010f, 1.70f, s * 0.36f + 0.004f, 63); mb_paint(0xFFEFE6D0, L_PAINT); bx(x - 0.045f, 1.53f, s * 0.36f - 0.007f, x + 0.045f, 1.548f, s * 0.36f + 0.007f, 63); mb_paint(0xFFC8A860, L_BRASS); } }
  for (int i = 0; i < 5; i++) { float x = -2.6f + i * 1.3f; mb_paint(0xFFC8A860, L_BRASS); mb_cyl(B, v3(x, 2.02f, 0), 0.05f, 0.03f, 0.03f, 8, 1); mb_paint(0xFFFFEAC0, L_PLASTER); P_.emis = 1.5f; mb_sphere(B, v3(x, 1.985f, 0), 0.05f, 0.05f, 0.05f, 8); P_.emis = 0; }
}
static void glass(void) {
  mb_paint(0xFF10181A, L_WHITE); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 6; i++) { side(WI[i][0], WI[i][1], WY0, WY1, 0.772f, s, 0); side(WI[i][0], WI[i][1], WY0, WY1, 0.770f, s, 1); }
  for (int e = -1; e <= 1; e += 2) { float x = e * (KW_L - 0.02f); static const float Z[3][3] = {{-0.17f, 0.17f, 1.0f}, {0.32f, 0.66f, WY0}, {-0.66f, -0.32f, WY0}}; for (int k = 0; k < 3; k++) bx(x - 0.001f, Z[k][2], Z[k][0], x + 0.001f, WY1, Z[k][1], 3); }
}
static void door_leaf(int g) { /* skrzydło: środek w x = 0, zewnętrzna strona ku +z */
  float z = 0.755f, w = KW_DW + 0.02f, x0 = -0.21f, x1 = 0.21f; if (g) { mb_paint(0xFF10181A, L_WHITE); side(x0, x1, WY0 - 0.02f, WY1 - 0.02f, z + 0.002f, 1, 0); side(x0, x1, WY0 - 0.02f, WY1 - 0.02f, z - 0.002f, 1, 1); return; }
  mb_paint(0xFF4A2A1E, L_PAINT); bx(-w, KO_FLR + 0.006f, z - 0.011f, w, WY0 - 0.02f, z + 0.011f, 63); bx(-w, WY1 - 0.02f, z - 0.011f, w, DY1, z + 0.011f, 63); bx(-w, WY0 - 0.02f, z - 0.011f, x0, WY1 - 0.02f, z + 0.011f, 63); bx(x1, WY0 - 0.02f, z - 0.011f, w, WY1 - 0.02f, z + 0.011f, 63);
  mb_paint(0xFF8A857C, L_METAL); bx(-w + 0.05f, KO_FLR + 0.03f, z - 0.013f, w - 0.05f, KO_FLR + 0.14f, z + 0.013f, 48);
}
static void far_car(void) {
  mb_paint(0xFF33443A, L_PAINT); bx(-KW_L, 0.32f, -KW_W, KW_L, WY0, KW_W, 63); bx(-KW_L, WY1, -KW_W, KW_L, KW_TOP, KW_W, 63 & ~4);
  mb_paint(0xFF2C2A28, L_WINDOW); P_.emis = 0; for (int s = -1; s <= 1; s += 2) { mb_paint(0xFFE8C888, L_PLASTER); P_.emis = 0.55f; P_.flags = VF_NIGHT; side(-KW_L, KW_L, WY0, WY1, KW_W - 0.03f, s, 0); P_.emis = 0; P_.flags = 0; mb_paint(KREM, L_PAINT); float x = -KW_L; for (int i = 0; i < 6; i++) { side(x, WI[i][0], WY0, WY1, KW_W, s, 0); x = WI[i][1]; } side(x, KW_L, WY0, WY1, KW_W, s, 0); }
  mb_paint(0xFF33443A, L_PAINT); for (int e = -1; e <= 1; e += 2) bx(e * KW_L, WY0, -KW_W, e * (KW_L - 0.01f), WY1, KW_W, e > 0 ? 2 : 1); roof(0); mb_paint(0xFF1E1D1C, L_METAL); for (int e = -1; e <= 1; e += 2) bx(e * 2.2f - 0.65f, 0.0f, -0.5f, e * 2.2f + 0.65f, 0.34f, 0.5f, 63 & ~8);
}
void kol_models(void) {
  if (ko_mesh[0].vao) return;
  MB b; mb_init(&b); B = &b;
  for (int k = 0; k < KM_N; k++) { mb_reset(&b); if (k == KM_BODY) body_out(); else if (k == KM_IN) body_in(); else if (k == KM_GLASS) glass(); else if (k == KM_DOOR) door_leaf(0); else if (k == KM_DGLASS) door_leaf(1); else far_car(); ko_mesh[k] = gm_upload(&b); }
  mb_free(&b);
}
