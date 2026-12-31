/* KroniX Engine — statki: kadłub z wręgów, pokłady, relingi, schodnie i ich kolizje (opis w kx_ship.h) */
#include "../kx.h"
#include "kx_ship.h"
#include <string.h>

static float sat(float a) { return a < 0 ? 0 : a > 1 ? 1 : a; }
static void pedzel(const KxshMat *m) { mb_paint(m->col, m->layer); P_.uvs = m->uvs > 0 ? m->uvs : 1; }

/* ---------------------------------------------------------------- kadłub */
static float dziob(const KxshHull *H, float y) { return H->bow + H->rake * (y - H->deck); }
static float rufa(const KxshHull *H, float y) { float t = sat(y / H->deck); return H->sharp > 0.5f ? H->stern - H->rake * (y - H->deck) : H->stern + H->counter * (1 - powf(t, 0.65f)); }
static float prof_f(const KxshHull *H, float k, float y) { float t = sat((y / H->deck + 0.2f) / 1.4f); return 1 - powf(sat(k), 1.65f + 1.05f * t); }
static float prof_a(const KxshHull *H, float k, float y) { k = sat(k); if (H->sharp > 0.5f) return prof_f(H, k, y); float t = sat(y / H->deck), a = 1 - powf(k, 1.7f), b = sqrtf(fmaxf(0, 1 - powf(k, 2.3f))); return a + (b - a) * t; }
static float brzuch(const KxshHull *H, float y) { float q = y < 0 && H->draft > 0 ? sat(-y / H->draft) : 0; return H->hw * (1 - 0.10f * q * q); }
float kxsh_half(const KxshHull *H, float x, float y) {
  if (x > H->entry) { float s = dziob(H, y); return x >= s ? 0 : brzuch(H, y) * prof_f(H, (x - H->entry) / (s - H->entry), y); }
  if (x < H->run) { float s = rufa(H, y); return x <= s ? 0 : brzuch(H, y) * prof_a(H, (H->run - x) / (H->run - s), y); }
  return brzuch(H, y);
}
float kxsh_sheer(const KxshHull *H, float x) { float f = (H->bow + H->run) * 0.40f, a = H->run; if (x > f) { float k = (x - f) / (H->bow - f); return H->shF * k * k; } if (x < a) { float k = (a - x) / (a - H->stern); return H->shA * k * k; } return 0; }
V3 kxsh_normal(const KxshHull *H, float x, float y, int side) {
  const float e = 0.05f; float bx = (kxsh_half(H, x + e, y) - kxsh_half(H, x - e, y)) / (2 * e), by = (kxsh_half(H, x, y + e) - kxsh_half(H, x, y - e)) / (2 * e);
  return v3norm(v3(-bx, -by, (float)(side < 0 ? -1 : 1)));
}
/* wręg: w rufie i dziobie ułamek drogi do końca kadłuba (na każdej wysokości innego), w środku zwykłe x */
typedef struct { int strefa; float k; } Wreg;
static V3 punkt(const KxshHull *H, const Wreg *w, float y, float cof) {
  float x, b; if (w->strefa < 0) { x = H->run + (rufa(H, y) - H->run) * w->k; b = brzuch(H, y) * prof_a(H, w->k, y); }
  else if (w->strefa > 0) { x = H->entry + (dziob(H, y) - H->entry) * w->k; b = brzuch(H, y) * prof_f(H, w->k, y); } else { x = w->k; b = brzuch(H, y); }
  if (cof > 0) { b = b > cof ? b - cof : 0; if (b <= 0) x += w->strefa < 0 ? cof : -cof; } return v3(x, y, b);
}
#define MAXW 96
static int wregi(const KxshHull *H, const KxshGap *g, int ng, Wreg *w) {
  int n = 0; const int na = H->sharp > 0.5f ? 9 : 13, nf = H->bow - H->entry > 5 ? 17 : 9; const float L = H->entry - H->run; int nm = (int)(L / 5) + 1; if (nm > 10) nm = 10;
  for (int i = 0; i < na; i++) w[n++] = (Wreg){-1, H->sharp > 0.5f ? 1 - (float)i / na : cosf(1.5707963f * i / na)};
  for (int i = 0; i <= nm; i++) w[n++] = (Wreg){0, H->run + L * i / nm};
  for (int q = 0; q < ng; q++) for (int e = 0; e < 2; e++) { float x = e ? g[q].x1 : g[q].x0; if (x <= H->run || x >= H->entry) continue; int i = 0; while (i < n && !(w[i].strefa == 0 && w[i].k >= x)) i++; if (i < n && w[i].k - x < 1e-3f) continue; memmove(w + i + 1, w + i, sizeof(Wreg) * (size_t)(n - i)); w[i] = (Wreg){0, x}; n++; }
  for (int i = 1; i <= nf; i++) w[n++] = (Wreg){1, (float)i / nf};
  return n;
}
static int w_przerwie(const KxshGap *g, int ng, int side, float a, float b) { float m = (a + b) * 0.5f; for (int i = 0; i < ng; i++) if ((g[i].side == side || (g[i].side == 0 && (side == 1 || side == -1))) && m > g[i].x0 && m < g[i].x1) return 1; return 0; }
static void wierz(Vert *v, V3 p, V3 n, float u, float t) { v->p[0] = p.x; v->p[1] = p.y; v->p[2] = p.z; v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z; v->uv[0] = u; v->uv[1] = t; v->uv[2] = (float)P_.layer; v->c[0] = (uint8_t)(P_.col >> 16); v->c[1] = (uint8_t)(P_.col >> 8); v->c[2] = (uint8_t)P_.col; v->c[3] = (uint8_t)(sat(P_.emis) * 255); v->bone = (uint8_t)P_.bone; v->flags = (uint8_t)P_.flags; v->bone2 = v->w2 = 0; }
static void pas(MB *o, const V3 *p, const V3 *n, int nw, int rows, int side, int odwr, const unsigned char *bez) { /* siatka nw x rows punktów z wygładzonymi normalnymi */
  float u[MAXW]; u[0] = 0; for (int i = 1; i < nw; i++) { V3 d = v3sub(p[i], p[i - 1]); u[i] = u[i - 1] + v3len(d) * P_.uvs; }
  for (int j = 0; j + 1 < rows; j++) for (int i = 0; i + 1 < nw; i++) {
    if (bez && bez[i]) continue; const int q[4] = {j * nw + i, j * nw + i + 1, (j + 1) * nw + i + 1, (j + 1) * nw + i}; static const int A[6] = {0, 1, 2, 0, 2, 3}, B[6] = {0, 2, 1, 0, 3, 2}; const int *T = (side > 0) != odwr ? A : B; Vert *v = mb_push(o, 6);
    for (int t = 0; t < 6; t++) { int k = q[T[t]]; V3 a = p[k], b = n[k]; if (odwr) b = v3mul(b, -1); if (side < 0) { a.z = -a.z; b.z = -b.z; } wierz(v + t, a, b, u[k % nw], -a.y * P_.uvs); }
  }
}
static void normalne(const V3 *p, V3 *n, int nw, int rows) {
  for (int j = 0; j < rows; j++) for (int i = 0; i < nw; i++) { int a = i ? i - 1 : 0, c = i + 1 < nw ? i + 1 : i, d = j ? j - 1 : 0, e = j + 1 < rows ? j + 1 : j; V3 du = v3sub(p[j * nw + c], p[j * nw + a]), dv = v3sub(p[e * nw + i], p[d * nw + i]); n[j * nw + i] = v3norm(v3cross(du, dv)); }
}
void kxsh_hull(MB *o, const KxshLv *lv, const KxshHull *H, const KxshGap *g, int ng) {
  Wreg w[MAXW]; const int nw = wregi(H, g, ng, w); V3 p[MAXW * 8], n[MAXW * 8]; enum { RB = 4, RS = 7 };
  float top[MAXW], yk[MAXW]; for (int i = 0; i < nw; i++) { V3 q = punkt(H, &w[i], H->deck, 0); float s = kxsh_sheer(H, q.x); yk[i] = H->deck + s * 0.85f; top[i] = H->deck + H->bulw + s; }
  unsigned char gp[2][MAXW]; for (int s = 0; s < 2; s++) for (int i = 0; i + 1 < nw; i++) gp[s][i] = w[i].strefa == 0 && w[i + 1].strefa == 0 && w_przerwie(g, ng, s ? 1 : -1, w[i].k, w[i + 1].k);
  if (o) {
    for (int j = 0; j < RB; j++) for (int i = 0; i < nw; i++) p[j * nw + i] = punkt(H, &w[i], -H->draft + (H->paint + H->draft) * j / (RB - 1), 0);
    normalne(p, n, nw, RB); pedzel(&H->bottom); for (int s = -1; s <= 1; s += 2) pas(o, p, n, nw, RB, s, 0, NULL);
    for (int j = 0; j < RS; j++) for (int i = 0; i < nw; i++) p[j * nw + i] = punkt(H, &w[i], H->paint + (yk[i] - H->paint) * j / (RS - 1), 0);
    normalne(p, n, nw, RS); pedzel(&H->side); for (int s = -1; s <= 1; s += 2) pas(o, p, n, nw, RS, s, 0, NULL);
    if (H->bulw > 0) {
      for (int j = 0; j < 3; j++) for (int i = 0; i < nw; i++) p[j * nw + i] = punkt(H, &w[i], yk[i] + (top[i] - yk[i]) * j / 2, 0);
      normalne(p, n, nw, 3); pedzel(&H->band); for (int s = 0; s < 2; s++) pas(o, p, n, nw, 3, s ? 1 : -1, 0, gp[s]);
      for (int j = 0; j < 2; j++) for (int i = 0; i < nw; i++) p[j * nw + i] = punkt(H, &w[i], j ? top[i] : H->deck - 0.01f, 0.06f);
      normalne(p, n, nw, 2); pedzel(&H->in); for (int s = 0; s < 2; s++) pas(o, p, n, nw, 2, s ? 1 : -1, 1, gp[s]);
      pedzel(&H->cap); for (int s = 0; s < 2; s++) for (int i = 0; i + 1 < nw; i++) { /* listwa: płaski wierzch, grubość z obu stron */
        if (gp[s][i]) continue; V3 a = punkt(H, &w[i], top[i], 0), b = punkt(H, &w[i + 1], top[i + 1], 0), c = punkt(H, &w[i + 1], top[i + 1], 0.09f), d = punkt(H, &w[i], top[i], 0.09f); V3 na = n[i], nb = n[i + 1]; na.y = nb.y = 0; a = v3add(a, v3mul(na, 0.03f)); b = v3add(b, v3mul(nb, 0.03f));
        if (!s) { a.z = -a.z; b.z = -b.z; c.z = -c.z; d.z = -d.z; } const V3 G = v3(0, 0.035f, 0); V3 a1 = v3add(a, G), b1 = v3add(b, G), c1 = v3add(c, G), d1 = v3add(d, G);
        if (s) { mb_quad_world(o, a1, b1, c1, d1); mb_quad_world(o, a, b, b1, a1); mb_quad_world(o, c, d, d1, c1); } else { mb_quad_world(o, b1, a1, d1, c1); mb_quad_world(o, b, a, a1, b1); mb_quad_world(o, d, c, c1, d1); }
      }
      for (int s = 0; s < 2; s++) for (int i = 1; i + 1 < nw; i++) if (gp[s][i] != gp[s][i - 1]) { /* czoło nadburcia przy przerwie */
        V3 a = punkt(H, &w[i], H->deck - 0.02f, 0), b = punkt(H, &w[i], H->deck - 0.02f, 0.06f); float t = top[i]; if (!s) { a.z = -a.z; b.z = -b.z; } V3 a1 = v3(a.x, t, a.z), b1 = v3(b.x, t, b.z); pedzel(&H->band); mb_quad_world(o, a, b, b1, a1); mb_quad_world(o, b, a, a1, b1); }
    }
    if (H->planks.layer >= 0) { pedzel(&H->planks); const float k = P_.uvs; const V3 up = v3(0, 1, 0); for (int i = 0; i + 1 < nw; i++) { V3 a = punkt(H, &w[i], H->deck, 0), b = punkt(H, &w[i + 1], H->deck, 0); float za = a.z, zb = b.z; Vert *v = mb_push(o, 6); const V3 q[4] = {v3(a.x, a.y, za), v3(b.x, b.y, zb), v3(b.x, b.y, -zb), v3(a.x, a.y, -za)}; static const int T[6] = {0, 1, 2, 0, 2, 3}; for (int t = 0; t < 6; t++) wierz(v + t, q[T[t]], up, q[T[t]].x * k, q[T[t]].z * k); } }
  }
  if (lv && lv->L) {
    for (int i = 0; i + 1 < nw; i++) { V3 a = punkt(H, &w[i], H->deck, 0), b = punkt(H, &w[i + 1], H->deck, 0); if (b.x - a.x < 0.02f) continue; int e = i; if (w[i].strefa == 0) while (e + 2 < nw && w[e + 1].strefa == 0 && w[e + 2].strefa == 0) e++; if (e > i) b = punkt(H, &w[e + 1], H->deck, 0); float hz = (a.z + b.z) * 0.5f; if (hz > 0.05f) kxlv_floor(lv->L, lv->frame, 0, (a.x + b.x) * 0.5f, 0, (b.x - a.x) * 0.5f + 0.01f, hz, 0, H->deck, H->deck); i = e; }
    if (H->bulw > 0) for (int s = 0; s < 2; s++) for (int i = 0; i + 1 < nw; i++) { int e = i; if (gp[s][i]) continue; if (w[i].strefa == 0) while (e + 2 < nw && w[e + 1].strefa == 0 && w[e + 2].strefa == 0 && !gp[s][e + 1]) e++;
      V3 a = punkt(H, &w[i], H->deck, 0.07f), b = punkt(H, &w[e + 1], H->deck, 0.07f); if (!s) { a.z = -a.z; b.z = -b.z; } float dx = b.x - a.x, dz = b.z - a.z, d = hypotf(dx, dz); i = e; if (d < 0.02f) continue; kxlv_wall(lv->L, lv->frame, 0, (a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f, d * 0.5f + 0.03f, 0.06f, atan2f(-dz, dx), H->deck - 0.1f, H->deck + 1.3f); }
  }
}

/* ---------------------------------------------------------------- pokłady i domki */
int kxsh_outline(float x0, float x1, float hw, float r, int seg, float (*o)[2]) {
  int n = 0; if (r <= 0) seg = 0; o[n][0] = x0; o[n++][1] = -hw; for (int s = 0; s < 2; s++) for (int i = 0; i <= seg; i++) { float a = seg ? 1.5707963f * i / seg : 0; if (s) a = 1.5707963f - a; float cx = x1 - r + r * sinf(a), cz = hw - r + r * cosf(a); o[n][0] = seg ? cx : x1; o[n++][1] = s ? cz : -cz; }
  if (!seg) { o[1][0] = x1; o[1][1] = -hw; o[2][0] = x1; o[2][1] = hw; n = 3; } o[n][0] = x0; o[n++][1] = hw; return n;
}
static float szer(const float (*p)[2], int n, float x) { /* pół szerokości obrysu (jest symetryczny) */
  for (int i = 0; i + 1 < n / 2; i++) if (x >= p[i][0] && x <= p[i + 1][0]) { float d = p[i + 1][0] - p[i][0]; return -(d < 1e-5f ? p[i][1] : p[i][1] + (p[i + 1][1] - p[i][1]) * (x - p[i][0]) / d); } return x < p[0][0] ? 0 : -p[n / 2 - 1][1];
}
void kxsh_plate(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y, float th, const KxshMat *top, const KxshMat *under, const KxshMat *edge) {
  if (o) for (int t = 0; t < 2; t++) { const KxshMat *m = t ? under : top; if (!m) continue; pedzel(m); const float yy = t ? y - th : y, k = P_.uvs; const V3 nn = v3(0, t ? -1 : 1, 0);
      for (int i = 0; i + 1 < n / 2; i++) { const float *a = p[i], *b = p[i + 1], *c = p[n - 2 - i], *d = p[n - 1 - i]; const V3 q[4] = {v3(a[0], yy, a[1]), v3(b[0], yy, b[1]), v3(c[0], yy, c[1]), v3(d[0], yy, d[1])}; static const int A[6] = {0, 2, 1, 0, 3, 2}, B[6] = {0, 1, 2, 0, 2, 3}; Vert *v = mb_push(o, 6); for (int e = 0; e < 6; e++) { V3 w = q[(t ? B : A)[e]]; wierz(v + e, w, nn, w.x * k, w.z * k); } } }
  if (o && edge) { pedzel(edge); for (int i = 0; i < n; i++) { const float *a = p[i], *b = p[(i + 1) % n]; mb_quad_world(o, v3(b[0], y - th, b[1]), v3(a[0], y - th, a[1]), v3(a[0], y, a[1]), v3(b[0], y, b[1])); } }
  if (lv && lv->L) for (int i = 0; i + 1 < n / 2; i++) { float a = p[i][0], b = p[i + 1][0]; if (b - a < 0.01f) continue; kxlv_floor(lv->L, lv->frame, 0, (a + b) * 0.5f, 0, (b - a) * 0.5f, szer(p, n, (a + b) * 0.5f), 0, y, y); }
}
static int bok(const float (*p)[2], int n, int i) { /* która to ściana obrysu: -1, 1 burty, 2 przód, 3 tył */
  int j = (i + 1) % n; if (i == n - 1) return 3; if (fabsf(p[i][1] - p[j][1]) < 1e-4f) return p[i][1] < 0 ? -1 : 1; return fabsf(p[i][0] - p[j][0]) < 1e-4f ? 2 : 0;
}
static int kawalki(const float (*p)[2], int n, int i, const KxshGap *g, int ng, float (*o)[4]) { /* odcinek obrysu bez przerw */
  int j = (i + 1) % n, b = bok(p, n, i), ax = b == 2 || b == 3, k = 0; float a0 = p[i][ax], a1 = p[j][ax], s = a1 > a0 ? 1.0f : -1.0f, t = a0; const float kx = p[i][!ax];
  if (!b || !ng) { o[0][0] = p[i][0]; o[0][1] = p[i][1]; o[0][2] = p[j][0]; o[0][3] = p[j][1]; return 1; }
  for (;;) { int q = -1; float bd = 1e9f; for (int e = 0; e < ng; e++) { if (g[e].side != b && !(g[e].side == 0 && (b == 1 || b == -1))) continue; float lo = s > 0 ? g[e].x0 : g[e].x1, d = (lo - t) * s; if (d > -1e-4f && (lo - a1) * s < 0 && d < bd) { bd = d; q = e; } }
    float end = q < 0 ? a1 : s > 0 ? g[q].x0 : g[q].x1; if ((end - t) * s > 0.02f && k < 8) { o[k][ax] = t; o[k][!ax] = kx; o[k][2 + ax] = end; o[k++][2 + !ax] = kx; } if (q < 0) break; t = s > 0 ? g[q].x1 : g[q].x0; if ((a1 - t) * s <= 0) break; }
  return k;
}
void kxsh_walls(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y0, float y1, const KxshMat *m, const KxshGap *g, int ng) {
  if (o) pedzel(m);
  for (int i = 0; i < n; i++) { float k[8][4]; int nk = kawalki(p, n, i, g, ng, k); for (int e = 0; e < nk; e++) { const float *q = k[e]; float dx = q[2] - q[0], dz = q[3] - q[1], d = hypotf(dx, dz); if (d < 1e-3f) continue;
      if (o) mb_quad_world(o, v3(q[2], y0, q[3]), v3(q[0], y0, q[1]), v3(q[0], y1, q[1]), v3(q[2], y1, q[3]));
      if (lv && lv->L) kxlv_wall(lv->L, lv->frame, 0, (q[0] + q[2]) * 0.5f - dz / d * 0.05f, (q[1] + q[3]) * 0.5f + dx / d * 0.05f, d * 0.5f, 0.05f, atan2f(-dz, dx), y0, y1); } }
}
void kxsh_rail_run(MB *o, const KxshLv *lv, float x0, float z0, float x1, float z1, float y, const KxshRail *R) {
  float dx = x1 - x0, dz = z1 - z0, d = hypotf(dx, dz); if (d < 0.02f) return;
  if (o) { const int n = d < R->step * 0.6f ? 1 : (int)(d / R->step + 0.5f) < 1 ? 1 : (int)(d / R->step + 0.5f); pedzel(&R->post); for (int i = 0; i <= n; i++) { float t = (float)i / n; mb_cyl(o, v3(x0 + dx * t, y, z0 + dz * t), 0.016f, 0.013f, R->h, 5, 0); }
    pedzel(&R->wire); for (int i = 1; i <= R->lines; i++) { float yy = y + R->h * i / (R->lines + 1); mb_wire(o, v3(x0, yy, z0), v3(x1, yy, z1), 0.0065f); }
    pedzel(&R->top); mb_beam(o, v3(x0, y + R->h, z0), v3(x1, y + R->h, z1), 0.022f); }
  if (lv && lv->L) kxlv_wall(lv->L, lv->frame, 0, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f, d * 0.5f, 0.03f, atan2f(-dz, dx), y - 0.05f, y + 1.3f);
}
void kxsh_rail(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y, const KxshRail *R, const KxshGap *g, int ng) {
  for (int i = 0; i < n; i++) { float k[8][4]; int nk = kawalki(p, n, i, g, ng, k); for (int e = 0; e < nk; e++) kxsh_rail_run(o, lv, k[e][0], k[e][1], k[e][2], k[e][3], y, R); }
}
void kxsh_stair(MB *o, const KxshLv *lv, float x0, float y0, float x1, float y1, float z, float hw, const KxshMat *tread, const KxshRail *R) {
  const float dx = x1 - x0, dy = y1 - y0, e = dx > 0 ? 1.0f : -1.0f; int n = (int)(dy / 0.115f + 0.5f); if (n < 2) n = 2;
  if (o) { const float st = fabsf(dx) / n; pedzel(tread); for (int i = 0; i < n; i++) { float x = x0 + dx * (i + 0.5f) / n, yy = y0 + dy * (i + 0.5f) / n; mb_box(o, v3(x - st * 0.62f, yy - 0.022f, z - hw), v3(x + st * 0.62f, yy + 0.004f, z + hw)); }
    for (int s = -1; s <= 1; s += 2) { const float q = z + s * (hw + 0.02f); pedzel(&R->post); { V3 a = v3(x0, y0, q - 0.014f), b = v3(x1, y1, q - 0.014f), w = v3(0, 0, 0.028f), d0 = v3(0, -0.14f, 0), d1 = v3(0, 0.05f, 0); V3 k[8] = {v3add(a, d0), v3add(b, d0), v3add(b, d1), v3add(a, d1)}; for (int i = 0; i < 4; i++) k[4 + i] = v3add(k[i], w); if (e > 0) { mb_quad_world(o, k[1], k[0], k[3], k[2]); mb_quad_world(o, k[4], k[5], k[6], k[7]); mb_quad_world(o, k[7], k[6], k[2], k[3]); mb_quad_world(o, k[0], k[1], k[5], k[4]); } else { mb_quad_world(o, k[0], k[1], k[2], k[3]); mb_quad_world(o, k[5], k[4], k[7], k[6]); mb_quad_world(o, k[6], k[7], k[3], k[2]); mb_quad_world(o, k[1], k[0], k[4], k[5]); } }
      for (int i = 0; i <= 2; i++) { float t = 0.03f + 0.94f * i / 2; mb_cyl(o, v3(x0 + dx * t, y0 + dy * t, q), 0.014f, 0.012f, R->h, 5, 0); } pedzel(&R->wire); mb_wire(o, v3(x0 + dx * 0.03f, y0 + dy * 0.03f + R->h * 0.5f, q), v3(x0 + dx * 0.97f, y0 + dy * 0.97f + R->h * 0.5f, q), 0.0065f); pedzel(&R->top); mb_beam(o, v3(x0 + dx * 0.02f, y0 + dy * 0.02f + R->h, q), v3(x0 + dx * 0.98f, y0 + dy * 0.98f + R->h, q), 0.018f); } }
  if (lv && lv->L) { const float m = (x0 + x1) * 0.5f, h = fabsf(dx) * 0.5f; kxlv_floor(lv->L, lv->frame, 0, m, z, h + 0.02f, hw + 0.02f, 0, e > 0 ? y0 : y1, e > 0 ? y1 : y0); for (int s = -1; s <= 1; s += 2) kxlv_wall(lv->L, lv->frame, 0, m, z + s * (hw + 0.05f), h, 0.03f, 0, y0 - 0.05f, y1 + 1.0f); }
}

/* ---------------------------------------------------------------- drobne części */
void kxsh_box(MB *o, V3 p, V3 n, float s0, float s1, float y0, float y1, float d0, float d1, int faces) {
  V3 t = v3norm(v3(n.z, 0, -n.x)), N = v3norm(v3(n.x, 0, n.z)); V3 k[8]; for (int i = 0; i < 8; i++) { float s = (i & 1) ? s1 : s0, y = (i & 2) ? y1 : y0, d = (i & 4) ? d1 : d0; k[i] = v3(p.x + t.x * s + N.x * d, p.y + y, p.z + t.z * s + N.z * d); }
  if (faces & 1) mb_quad_world(o, k[4], k[5], k[7], k[6]); if (faces & 2) { mb_quad_world(o, k[0], k[4], k[6], k[2]); mb_quad_world(o, k[5], k[1], k[3], k[7]); } if (faces & 4) { mb_quad_world(o, k[6], k[7], k[3], k[2]); mb_quad_world(o, k[0], k[1], k[5], k[4]); }
}
void kxsh_window(MB *o, V3 p, V3 n, float w, float h, const KxshMat *frame, const KxshMat *pane, float lit) {
  const float a = w * 0.5f, f = 0.035f; pedzel(frame); kxsh_box(o, p, n, -a - f, a + f, -f - 0.012f, 0, 0, 0.034f, 7); kxsh_box(o, p, n, -a - f, a + f, h, h + f, 0, 0.026f, 7); kxsh_box(o, p, n, -a - f, -a, 0, h, 0, 0.022f, 3); kxsh_box(o, p, n, a, a + f, 0, h, 0, 0.022f, 3); kxsh_box(o, p, n, -a, a, h * 0.52f, h * 0.52f + 0.018f, 0, 0.012f, 5);
  pedzel(pane); if (lit > 0) { P_.emis = lit; P_.flags = VF_NIGHT; } kxsh_box(o, p, n, -a, a, 0, h, 0, 0.005f, 1);
}
void kxsh_porthole(MB *o, V3 p, V3 n, float r, const KxshMat *ring, const KxshMat *pane, float lit) {
  n = v3norm(n); V3 t = v3norm(v3(n.z, 0, -n.x)), u = v3cross(n, t); enum { S = 12 }; const float z0 = 0.003f, z1 = 0.022f; V3 a[S], b[S], c[S]; for (int i = 0; i < S; i++) { float q = 6.2831853f * i / S; V3 d = v3add(v3mul(t, cosf(q)), v3mul(u, sinf(q))); a[i] = v3add(p, v3add(v3mul(d, r * 1.24f), v3mul(n, z0))); b[i] = v3add(p, v3add(v3mul(d, r * 1.12f), v3mul(n, z1))); c[i] = v3add(p, v3add(v3mul(d, r), v3mul(n, z0 + 0.004f))); }
  pedzel(ring); for (int i = 0; i < S; i++) { int j = (i + 1) % S; mb_quad_world(o, a[i], a[j], b[j], b[i]); mb_quad_world(o, b[i], b[j], c[j], c[i]); }
  pedzel(pane); if (lit > 0) { P_.emis = lit; P_.flags = VF_NIGHT; } static const float C_[2] = {0.5f, 0.5f}; const V3 m = v3add(p, v3mul(n, z0 + 0.004f)); for (int i = 0; i < S; i++) { int j = (i + 1) % S; float q = 6.2831853f * i / S, w = 6.2831853f * j / S; const float A[2] = {0.5f + 0.4f * cosf(q), 0.5f - 0.4f * sinf(q)}, B[2] = {0.5f + 0.4f * cosf(w), 0.5f - 0.4f * sinf(w)}; mb_tri(o, m, c[i], c[j], C_, A, B); }
}
void kxsh_rope(MB *o, V3 a, V3 b, float sag, float r, int seg) {
  V3 pr = a; for (int i = 1; i <= seg; i++) { float t = (float)i / seg; V3 q = v3add(a, v3mul(v3sub(b, a), t)); q.y -= sag * 4 * t * (1 - t); if (r > 0.012f) mb_beam(o, pr, q, r); else mb_wire(o, pr, q, r); pr = q; }
}
