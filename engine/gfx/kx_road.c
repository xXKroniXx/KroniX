/* KroniX Engine — drogi (patrz kx_road.h). */
#include "kx_road.h"
#include <stdlib.h>
#include <string.h>

#define CROSSW 1.7f   /* szerokość przejścia dla pieszych */
#define PIF 3.14159265f
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

float kxr_half(const KxrProf *p) { return p->med * 0.5f + (p->lanes ? p->lanes * p->lane : p->lane * 0.5f) + p->park; }
float kxr_full(const KxrProf *p) { return kxr_half(p) + p->walk + p->sh; }
#define PR(r, e) (&(r)->prof[(r)->edge[e].prof])

/* ---------------------------------------------------------------- oś */
static int seg_at(const KxRoads *r, const KxrEdge *E, float s) {
  int a = E->p0, b = E->p0 + E->n - 2;
  while (a < b) { int m = (a + b + 1) / 2; if (r->S[m] <= s) a = m; else b = m - 1; }
  return a;
}
void kxr_pt(const KxRoads *r, int e, float s, float *x, float *z, float *dx, float *dz) {
  const KxrEdge *E = &r->edge[e];
  s = cl(s, 0, E->len);
  int i = seg_at(r, E, s);
  float L = r->S[i + 1] - r->S[i], t = L > 1e-6f ? (s - r->S[i]) / L : 0;
  *x = r->pt[i].x + (r->pt[i + 1].x - r->pt[i].x) * t; *z = r->pt[i].z + (r->pt[i + 1].z - r->pt[i].z) * t;
  float ux = r->T[i].x + (r->T[i + 1].x - r->T[i].x) * t, uz = r->T[i].z + (r->T[i + 1].z - r->T[i].z) * t, l = sqrtf(ux * ux + uz * uz) + 1e-9f;
  *dx = ux / l; *dz = uz / l;
}
const KxrBridge *kxr_bridge(const KxRoads *r, int e, float s) {
  for (int i = r->br0[e]; i >= 0 && i < r->nbr && r->br[i].e == e; i++) if (s > r->br[i].s0 && s < r->br[i].s1) return &r->br[i];
  return NULL;
}
static float deck(const KxrBridge *b, float s) { float t = (s - b->s0) / (b->s1 - b->s0), k = sinf(PIF * t); return b->y0 + (b->y1 - b->y0) * t + b->hump * k * k; }
float kxr_y(const KxRoads *r, int e, float s, float lat) {
  const KxrBridge *b = kxr_bridge(r, e, s);
  float x, z, dx, dz; kxr_pt(r, e, s, &x, &z, &dx, &dz);
  float t = b ? 0 : r->h(r->ctx, x - dz * lat, z + dx * lat);
  if (!b) return t;
  float y = deck(b, s), k = fminf(s - b->s0, b->s1 - s) / 2.5f; /* przyczółek: łagodnie z terenu na płaski pomost */
  if (k < 1) { t = r->h(r->ctx, x - dz * lat, z + dx * lat); k = k * k * (3 - 2 * k); y = t + (y - t) * k; }
  return y;
}

/* ---------------------------------------------------------------- przygotowanie */
static int arm_cmp(const void *a, const void *b) { float d = ((const KxrArm *)a)->ang - ((const KxrArm *)b)->ang; return d < 0 ? -1 : d > 0; }
static void corners(KxRoads *r, KxrNode *N) {
  int n = N->deg;
  KxrArm *A = &r->arm[N->c0];
  for (int i = 0; i < n; i++) {
    KxrArm *a = &A[i], *b = &A[(i + 1) % n];
    const KxrProf *p = PR(r, a->e), *q = PR(r, b->e);
    float hi = kxr_half(p), hj = kxr_half(q), fi = kxr_full(p), fj = kxr_full(q);
    float th = b->ang - a->ang; if (i == n - 1) th += 2 * PIF;
    float *ti = a->end ? &r->edge[a->e].tb : &r->edge[a->e].ta, *tj = b->end ? &r->edge[b->e].tb : &r->edge[b->e].ta;
    if (n == 1) { a->kind = 3; a->r = hi; *ti = 0.05f; continue; }
    if (fabsf(th - PIF) < 0.10f) { a->kind = 0; *ti = fmaxf(*ti, 0.6f); *tj = fmaxf(*tj, 0.6f); continue; }
    float sn = sinf(th), cs = cosf(th), ka = (hj + hi * cs) / sn, qa = (fj + fi * cs) / sn, qb = (fi + fj * cs) / sn, kb = (hi + hj * cs) / sn;
    float rx = -a->uz, rz = a->ux; /* prawa strona ramienia i, patrząc od skrzyżowania */
    a->x = N->x + rx * hi + a->ux * ka; a->z = N->z + rz * hi + a->uz * ka;
    a->qx = N->x + rx * fi + a->ux * qa; a->qz = N->z + rz * fi + a->uz * qa;
    if (th < PIF) {
      float big = fmaxf(hi, hj), R = big > 4.5f ? 3.0f : big > 3 ? 2.5f : 2.0f, tg = tanf(th * 0.5f), d;
      R = fminf(R, 5.0f * tg); d = R / tg;
      a->kind = 1; a->r = R;
      a->tx = a->x + a->ux * d; a->tz = a->z + a->uz * d; a->t2x = a->x + b->ux * d; a->t2z = a->z + b->uz * d;
      a->ox = a->tx + rx * R; a->oz = a->tz + rz * R;
      *ti = fmaxf(*ti, fmaxf(ka + d, qa) + 0.05f); *tj = fmaxf(*tj, fmaxf(kb + d, qb) + 0.05f);
    } else { a->kind = 2; float m = fminf(fmaxf(hi, hj), 5); *ti = fmaxf(*ti, m); *tj = fmaxf(*tj, m); }
  }
}
static void put(KxRoads *r, int *cnt, int pass, int cx, int cz, int v0, int v1) {
  if (cx < 0 || cz < 0 || cx >= r->cw || cz >= r->ch) return;
  int c = cz * r->cw + cx;
  if (!pass) { cnt[c]++; return; }
  int k = r->cell[c] + --cnt[c];
  r->list[k * 2] = v0; r->list[k * 2 + 1] = v1;
}
void kxr_init(KxRoads *r) {
  r->S = (float *)calloc((size_t)r->npt + 1, sizeof(float));
  r->T = (KxrPt *)calloc((size_t)r->npt + 1, sizeof(KxrPt));
  r->arm = (KxrArm *)calloc((size_t)r->nedge * 2 + 1, sizeof(KxrArm)); r->narm = r->nedge * 2;
  r->br0 = (short *)malloc(sizeof(short) * (size_t)(r->nedge + 1));
  for (int e = 0; e < r->nedge; e++) r->br0[e] = -1;
  for (int i = r->nbr - 1; i >= 0; i--) r->br0[r->br[i].e] = (short)i;
  for (int e = 0; e < r->nedge; e++) {
    KxrEdge *E = &r->edge[e];
    float s = 0;
    for (int i = 0; i < E->n; i++) {
      const KxrPt *p = &r->pt[E->p0 + i];
      if (i) s += hypotf(p->x - p[-1].x, p->z - p[-1].z);
      r->S[E->p0 + i] = s;
      float ux = 0, uz = 0;
      if (i) { float l = hypotf(p->x - p[-1].x, p->z - p[-1].z) + 1e-9f; ux += (p->x - p[-1].x) / l; uz += (p->z - p[-1].z) / l; }
      if (i + 1 < E->n) { float l = hypotf(p[1].x - p->x, p[1].z - p->z) + 1e-9f; ux += (p[1].x - p->x) / l; uz += (p[1].z - p->z) / l; }
      float l = hypotf(ux, uz) + 1e-9f; r->T[E->p0 + i] = (KxrPt){ux / l, uz / l};
    }
    E->len = s; E->ta = E->tb = 0;
  }
  for (int n = 0; n < r->nnode; n++) r->node[n].deg = 0;
  for (int e = 0; e < r->nedge; e++) { r->node[r->edge[e].a].deg++; r->node[r->edge[e].b].deg++; }
  int c = 0;
  for (int n = 0; n < r->nnode; n++) { r->node[n].c0 = c; c += r->node[n].deg; r->node[n].deg = 0; }
  for (int e = 0; e < r->nedge; e++) for (int k = 0; k < 2; k++) {
    KxrNode *N = &r->node[k ? r->edge[e].b : r->edge[e].a];
    KxrArm *a = &r->arm[N->c0 + N->deg++];
    float L = r->edge[e].len, d = fminf(7, L * 0.45f), x, z, dx, dz;
    kxr_pt(r, e, k ? L - d : d, &x, &z, &dx, &dz);
    float ux = x - N->x, uz = z - N->z, l = hypotf(ux, uz) + 1e-9f;
    a->e = (short)e; a->end = (uint8_t)k; a->ux = ux / l; a->uz = uz / l; a->ang = atan2f(a->uz, a->ux);
  }
  for (int n = 0; n < r->nnode; n++) { qsort(&r->arm[r->node[n].c0], r->node[n].deg, sizeof(KxrArm), arm_cmp); corners(r, &r->node[n]); }
  for (int e = 0; e < r->nedge; e++) { KxrEdge *E = &r->edge[e]; float m = E->len - 1.5f; if (E->ta + E->tb > m) { float k = m / (E->ta + E->tb); E->ta *= k; E->tb *= k; } }
  /* siatka */
  float mx = 0, mz = 0; for (int i = 0; i < r->npt; i++) { mx = fmaxf(mx, r->pt[i].x); mz = fmaxf(mz, r->pt[i].z); }
  r->cs = 8; r->cw = (int)(mx / r->cs) + 3; r->ch = (int)(mz / r->cs) + 3;
  int nc = r->cw * r->ch, *cnt = (int *)calloc((size_t)nc + 1, sizeof(int));
  r->cell = (int *)calloc((size_t)nc + 1, sizeof(int));
  for (int pass = 0; pass < 2; pass++) {
    for (int e = 0; e < r->nedge; e++) {
      float f = kxr_full(PR(r, e)) + 1.0f;
      for (int i = r->edge[e].p0; i < r->edge[e].p0 + r->edge[e].n - 1; i++) {
        const KxrPt *p = &r->pt[i], *q = p + 1;
        int x0 = (int)floorf((fminf(p->x, q->x) - f) / r->cs), x1 = (int)floorf((fmaxf(p->x, q->x) + f) / r->cs), z0 = (int)floorf((fminf(p->z, q->z) - f) / r->cs), z1 = (int)floorf((fmaxf(p->z, q->z) + f) / r->cs);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) { /* długi skośny odcinek: tylko kratki, które naprawdę dotyka */
          float cx = (x + 0.5f) * r->cs, cz = (z + 0.5f) * r->cs, ax = q->x - p->x, az = q->z - p->z, l2 = ax * ax + az * az + 1e-9f, t = cl(((cx - p->x) * ax + (cz - p->z) * az) / l2, 0, 1);
          if (hypotf(cx - p->x - ax * t, cz - p->z - az * t) < f + r->cs * 0.7072f) put(r, cnt, pass, x, z, e, i);
        }
      }
    }
    for (int n = 0; n < r->nnode; n++) {
      float R = 4; for (int k = 0; k < r->node[n].deg; k++) { const KxrArm *a = &r->arm[r->node[n].c0 + k]; R = fmaxf(R, (a->end ? r->edge[a->e].tb : r->edge[a->e].ta) + 1); }
      for (int z = (int)floorf((r->node[n].z - R) / r->cs); z <= (int)floorf((r->node[n].z + R) / r->cs); z++) for (int x = (int)floorf((r->node[n].x - R) / r->cs); x <= (int)floorf((r->node[n].x + R) / r->cs); x++) put(r, cnt, pass, x, z, -1 - n, 0);
    }
    if (!pass) { int s = 0; for (int i = 0; i < nc; i++) { r->cell[i] = s; s += cnt[i]; } r->cell[nc] = s; r->list = (int *)malloc(sizeof(int) * 2 * (size_t)(s + 1)); }
  }
  free(cnt);
}
void kxr_free(KxRoads *r) { free(r->S); free(r->T); free(r->arm); free(r->br0); free(r->cell); free(r->list); r->S = NULL; r->T = NULL; r->arm = NULL; r->br0 = NULL; r->cell = r->list = NULL; }

/* ---------------------------------------------------------------- co jest w tym punkcie */
static int cell_of(const KxRoads *r, float x, float z) { int cx = (int)floorf(x / r->cs), cz = (int)floorf(z / r->cs); return !r->cell || cx < 0 || cz < 0 || cx >= r->cw || cz >= r->ch ? -1 : cz * r->cw + cx; }
static float seg_lat(const KxRoads *r, int i, float x, float z, float *s) {
  const KxrPt *p = &r->pt[i], *q = p + 1;
  float ax = q->x - p->x, az = q->z - p->z, l2 = ax * ax + az * az + 1e-9f, t = cl(((x - p->x) * ax + (z - p->z) * az) / l2, 0, 1), ex = x - p->x - ax * t, ez = z - p->z - az * t;
  *s = r->S[i] + (r->S[i + 1] - r->S[i]) * t;
  float d = hypotf(ex, ez);
  return -az * ex + ax * ez < 0 ? -d : d;
}
int kxr_near(const KxRoads *r, float x, float z, float maxd, float *s, float *lat) { return kxr_near_mask(r, x, z, maxd, 0xFFFFFFFFu, s, lat); }
int kxr_near_mask(const KxRoads *r, float x, float z, float maxd, uint32_t profs, float *s, float *lat) {
  int best = -1; float bd = maxd;
  int R = (int)(maxd / r->cs) + 1, cx = (int)floorf(x / r->cs), cz = (int)floorf(z / r->cs);
  for (int k = 0; k <= R; k++) { /* pierścienie kratek od środka: blisko drogi wystarcza jeden */
    if (best >= 0 && (k - 1) * r->cs > bd) break;
    for (int j = cz - k; j <= cz + k; j++) for (int i = cx - k; i <= cx + k; i++) {
      if (abs(i - cx) != k && abs(j - cz) != k) continue;
      if (i < 0 || j < 0 || i >= r->cw || j >= r->ch) continue;
      int c = j * r->cw + i;
      for (int q = r->cell[c]; q < r->cell[c + 1]; q++) {
        if (r->list[q * 2] < 0 || !(profs >> r->edge[r->list[q * 2]].prof & 1)) continue;
        float ss, l = seg_lat(r, r->list[q * 2 + 1], x, z, &ss);
        if (fabsf(l) < bd) { bd = fabsf(l); best = r->list[q * 2]; if (s) *s = ss; if (lat) *lat = l; }
      }
    }
  }
  return best;
}
static int fillet(const KxrArm *a, float x, float z) { /* w wyłukowaniu narożnika: jeszcze jezdnia */
  if (a->kind != 1) return 0;
  float x1 = a->tx - a->x, z1 = a->tz - a->z, x2 = a->t2x - a->x, z2 = a->t2z - a->z, px = x - a->x, pz = z - a->z, D = x1 * z2 - x2 * z1;
  if (fabsf(D) < 1e-6f) return 0;
  float u = (px * z2 - x2 * pz) / D, v = (x1 * pz - px * z1) / D;
  return u >= -0.01f && v >= -0.01f && u + v <= 1.02f && hypotf(x - a->ox, z - a->oz) > a->r;
}
int kxr_query(const KxRoads *r, float x, float z, KxrHit *q) {
  memset(q, 0, sizeof *q); q->edge = q->node = -1; q->d = 99;
  int c = cell_of(r, x, z); if (c < 0) return 0;
  float bs = 0, bl = 0; int be = -1;
  for (int k = r->cell[c]; k < r->cell[c + 1]; k++) {
    int e = r->list[k * 2];
    if (e < 0) continue;
    float s, l = seg_lat(r, r->list[k * 2 + 1], x, z, &s), d = fabsf(l) - kxr_half(PR(r, e));
    if (d < q->d && fabsf(l) <= kxr_full(PR(r, e)) + 0.02f) { q->d = d; be = e; bs = s; bl = l; }
  }
  if (be < 0) return 0;
  const KxrProf *p = PR(r, be); const KxrEdge *E = &r->edge[be];
  if (q->d >= 0) for (int k = r->cell[c]; k < r->cell[c + 1]; k++) if (r->list[k * 2] < 0) {
    int n = -1 - r->list[k * 2];
    for (int i = 0; i < r->node[n].deg; i++) if (fillet(&r->arm[r->node[n].c0 + i], x, z)) { q->d = -0.01f; q->node = (short)n; }
  }
  float px, pz;
  q->edge = (short)be; q->s = bs; q->lat = bl; kxr_pt(r, be, bs, &px, &pz, &q->dx, &q->dz);
  const KxrBridge *b = kxr_bridge(r, be, bs); q->bridge = b != NULL;
  q->y = b ? kxr_y(r, be, bs, bl) : r->h(r->ctx, x, z);
  float al = fabsf(bl);
  if (q->d < 0) {
    if (q->node < 0) q->node = bs < E->ta ? E->a : bs > E->len - E->tb ? E->b : -1;
    if (q->node >= 0 && r->node[q->node].deg > 1) q->kind = KXR_JUNCTION;
    else if (al < p->med * 0.5f) { q->kind = KXR_MEDIAN; return 1; }
    else if (p->walk > 0 && ((bs < E->ta + CROSSW && r->node[E->a].deg > 2) || (bs > E->len - E->tb - CROSSW && r->node[E->b].deg > 2))) q->kind = KXR_CROSS;
    else q->kind = p->park > 0 && al > kxr_half(p) - p->park ? KXR_PARK : KXR_ROAD;
    if (p->curb) q->y -= KXR_CURB;
  } else q->kind = p->walk > 0 ? KXR_WALK : KXR_SHOULDER;
  return 1;
}

/* ---------------------------------------------------------------- ruch */
int kxr_lanes(const KxRoads *r, int e) { int n = PR(r, e)->lanes; return n ? n : 1; }
float kxr_lane_off(const KxRoads *r, int e, int lane) { const KxrProf *p = PR(r, e); return p->lanes ? p->med * 0.5f + p->lane * (lane + 0.5f) : p->lane * 0.24f; }
void kxr_lane(const KxRoads *r, int e, int dir, int lane, float s, float *x, float *y, float *z, float *dx, float *dz) {
  float L = r->edge[e].len, q = dir ? L - s : s, o = kxr_lane_off(r, e, lane), lat = dir ? -o : o;
  kxr_pt(r, e, q, x, z, dx, dz);
  *x += -*dz * lat; *z += *dx * lat;
  if (y) *y = kxr_y(r, e, q, lat) - (PR(r, e)->curb ? KXR_CURB : 0);
  if (dir) { *dx = -*dx; *dz = -*dz; }
}
float kxr_stop(const KxRoads *r, int e, int dir) {
  const KxrEdge *E = &r->edge[e];
  float t = dir ? E->ta : E->tb; int n = dir ? E->a : E->b;
  return E->len - t - (PR(r, e)->walk > 0 && r->node[n].deg > 2 ? CROSSW + 0.45f : 0.5f);
}
static void bez(const KxrTurn *t, float u, float *x, float *z, float *dx, float *dz) {
  float v = 1 - u, a = v * v * v, b = 3 * v * v * u, c = 3 * v * u * u, d = u * u * u;
  *x = a * t->p[0][0] + b * t->p[1][0] + c * t->p[2][0] + d * t->p[3][0]; *z = a * t->p[0][1] + b * t->p[1][1] + c * t->p[2][1] + d * t->p[3][1];
  a = 3 * v * v; b = 6 * v * u; c = 3 * u * u;
  *dx = a * (t->p[1][0] - t->p[0][0]) + b * (t->p[2][0] - t->p[1][0]) + c * (t->p[3][0] - t->p[2][0]);
  *dz = a * (t->p[1][1] - t->p[0][1]) + b * (t->p[2][1] - t->p[1][1]) + c * (t->p[3][1] - t->p[2][1]);
  float l = hypotf(*dx, *dz) + 1e-9f; *dx /= l; *dz /= l;
}
void kxr_turn(const KxRoads *r, KxrTurn *t, int e, int dir, int lane, int ne, int nd, int nlane) {
  float x0, y0, z0, dx0, dz0, x1, y1, z1, dx1, dz1;
  const KxrEdge *E = &r->edge[e], *F = &r->edge[ne];
  kxr_lane(r, e, dir, lane, E->len - (dir ? E->ta : E->tb), &x0, &y0, &z0, &dx0, &dz0);
  kxr_lane(r, ne, nd, nlane, nd ? F->tb : F->ta, &x1, &y1, &z1, &dx1, &dz1);
  float d = hypotf(x1 - x0, z1 - z0), c = dx0 * dx1 + dz0 * dz1, k = d * (c > 0.95f ? 0.33f : c < -0.7f ? 0.95f : 0.39f);
  t->p[0][0] = x0; t->p[0][1] = z0; t->p[3][0] = x1; t->p[3][1] = z1;
  t->p[1][0] = x0 + dx0 * k; t->p[1][1] = z0 + dz0 * k; t->p[2][0] = x1 - dx1 * k; t->p[2][1] = z1 - dz1 * k;
  t->e = (short)e; t->ne = (short)ne; t->dir = (uint8_t)dir; t->nd = (uint8_t)nd; t->s[0] = 0;
  t->y0 = y0 - r->h(r->ctx, x0, z0); t->y1 = y1 - r->h(r->ctx, x1, z1);
  float px = x0, pz = z0;
  for (int i = 1; i <= 16; i++) { float x, z, a, b; bez(t, i / 16.0f, &x, &z, &a, &b); t->s[i] = t->s[i - 1] + hypotf(x - px, z - pz); px = x; pz = z; }
  t->len = t->s[16];
}
void kxr_turn_pt(const KxRoads *r, const KxrTurn *t, float s, float *x, float *y, float *z, float *dx, float *dz) {
  s = cl(s, 0, t->len);
  int i = 0; while (i < 15 && t->s[i + 1] < s) i++;
  float d = t->s[i + 1] - t->s[i], u = (i + (d > 1e-6f ? (s - t->s[i]) / d : 0)) / 16;
  bez(t, u, x, z, dx, dz);
  if (y) *y = r->h(r->ctx, *x, *z) + t->y0 + (t->y1 - t->y0) * u;
}

/* ---------------------------------------------------------------- geometria */
typedef struct { float x, z, dx, dz, s; } Fr;
typedef struct { const KxRoads *r; MB *o; int e, lod; float x0, z0, x1, z1; const KxrStyle *st; } Em;
static Fr frame(const Em *m, float s) { Fr f; f.s = s; kxr_pt(m->r, m->e, s, &f.x, &f.z, &f.dx, &f.dz); return f; }
static V3 at(const Em *m, const Fr *f, float lat, float dy) { return v3(f->x - f->dz * lat, kxr_y(m->r, m->e, f->s, lat) + dy, f->z + f->dx * lat); }
static int inside(const Em *m, float x, float z) { return x >= m->x0 && x < m->x1 && z >= m->z0 && z < m->z1; }
static uint32_t mulc(uint32_t c, float k) { uint32_t r = c & 0xFF000000u; for (int i = 0; i < 3; i++) { int v = (int)(((c >> (i * 8)) & 255) * k); r |= (uint32_t)(v > 255 ? 255 : v < 0 ? 0 : v) << (i * 8); } return r; }
static void col(Vert *v, uint32_t c) { v->c[0] = (uint8_t)(c >> 16); v->c[1] = (uint8_t)(c >> 8); v->c[2] = (uint8_t)c; }
/* pas między liniami bocznymi l0 < l1; barwy lewej i prawej krawędzi */
static void band(const Em *m, const V3 *a, const V3 *b, float l0, float l1, float s0, float s1, float us, int layer, uint32_t c0, uint32_t c1) {
  mb_paint(c0, layer);
  int n = m->o->n;
  mb_quad(m->o, a[0], a[1], b[1], b[0], l0 * us, -s1 * us, l1 * us, -s0 * us);
  if (c0 != c1) { Vert *v = m->o->v + n; col(v + 1, c1); col(v + 2, c1); col(v + 4, c1); }
}
/* barwa jezdni w poprzek: starta w koleinach, jaśniejsza między pasami; te same punkty biorą jezdnia i farba na niej */
static int shades(const Em *m, float *L, uint32_t *C) {
  const KxrProf *p = PR(m->r, m->e); const KxrStyle *st = m->st; float h = kxr_half(p), w = st->wear / 255.0f * 0.22f; int k = 0;
#define COL(l, c) do { L[k] = (l); C[k++] = (c); } while (0)
  if (m->lod || !p->lanes) { COL(-h, st->croad); COL(0, st->croad); COL(h, st->croad); return k; }
  uint32_t dk = mulc(st->croad, 1 - w), lt = mulc(st->croad, 1 + w * 0.35f);
  if (p->park > 0) COL(-h, mulc(st->croad, 1 - w * 0.5f));
  for (int q = p->lanes - 1; q >= 0; q--) { float o = p->med * 0.5f + p->lane * q; COL(-o - p->lane, lt); COL(-o - p->lane * 0.5f, dk); }
  if (p->med > 0) COL(-p->med * 0.5f, lt);
  COL(p->med * 0.5f, lt);
  for (int q = 0; q < p->lanes; q++) { float o = p->med * 0.5f + p->lane * q; COL(o + p->lane * 0.5f, dk); COL(o + p->lane, lt); }
  if (p->park > 0) COL(h, mulc(st->croad, 1 - w * 0.5f));
#undef COL
  return k;
}
static uint32_t shade(const Em *m, float lat) {
  float L[24]; uint32_t C[24]; int k = shades(m, L, C), q = 0; while (q < k - 2 && lat > L[q + 1]) q++;
  float t = cl((lat - L[q]) / (L[q + 1] - L[q] + 1e-6f), 0, 1); uint32_t r = 0;
  for (int i = 0; i < 24; i += 8) r |= (uint32_t)((C[q] >> i & 255) * (1 - t) + (C[q + 1] >> i & 255) * t + 0.5f) << i;
  return r | 0xFF000000u;
}
static int zolta(uint32_t c) { return (c & 255) < 0x90; }
static float over_y(const Em *m) { return (m->lod ? 0.03f : 0.008f) - (PR(m->r, m->e)->curb ? KXR_CURB : 0); }
static void line(const Em *m, float lat, float w, float s0, float s1, float on, float off, uint32_t c) { /* wzdłuż jezdni, przerywana gdy off > 0 */
  float y = over_y(m), P = off > 0 ? on + off : 2, len = s1 - s0, ds = m->lod ? 4.0f : 2.0f; if (len < 0.1f) return;
  if (off > 0) { int n = (int)((len + off) / P + 0.5f); if (n < 1) n = 1; P = (len + off) / n; if (P > 15) P = 15; } /* pełna liczba kresek: pierwsza i ostatnia całe */
  int k = (int)ceilf(len / ds); uint32_t sh = shade(m, lat);
  for (int i = 0; i < k; i++) {
    float a = len * i / k, b = len * (i + 1) / k; Fr f = frame(m, s0 + a), g = frame(m, s0 + b);
    if (!inside(m, (f.x + g.x) * 0.5f, (f.z + g.z) * 0.5f)) continue;
    float ua[2] = {lat, s0 + a}, ub[2] = {lat, s0 + b}, mx = (f.dx + g.dx) * 0.5f, mz = (f.dz + g.dz) * 0.5f, q = hypotf(mx, mz) + 1e-6f;
    mb_line(m->o, at(m, &f, lat, y), at(m, &g, lat, y), v3(-mz / q, 0, mx / q), w, ua, ub, m->st->uroad, m->st->road, sh, sh, 0, P, off > 0 ? on / (on + off) : 1, s0 / P, zolta(c));
  }
}
/* w poprzek jezdni między l0 a l1; g > 0: pasy zebry co g jednostek */
static void across(const Em *m, float s, float w, float l0, float l1, uint32_t c, float g) {
  Fr f = frame(m, s); if (!inside(m, f.x, f.z)) return;
  float y = over_y(m); int n = (int)(fabsf(l1 - l0) / 1.5f) + 1;
  for (int i = 0; i < n; i++) {
    float a = l0 + (l1 - l0) * i / n, b = l0 + (l1 - l0) * (i + 1) / n, ua[2] = {a, s}, ub[2] = {b, s};
    mb_line(m->o, at(m, &f, a, y), at(m, &f, b, y), v3(f.dx, 0, f.dz), w, ua, ub, m->st->uroad, m->st->road, shade(m, a), shade(m, b), 1, g > 0 ? g : 2, g > 0 ? 0.5f : 1, g > 0 ? fminf(l0, l1) / g + 0.25f : 0, zolta(c));
  }
}
static void railing(const Em *m, const Fr *f, const Fr *g, float lat, int kind) {
  V3 a = at(m, f, lat, 0), b = at(m, g, lat, 0);
  uint32_t c = kind == 0 ? 0xFF7A6048 : kind == 1 ? 0xFFC8C2B4 : 0xFF6E2E26;
  if (kind == 1) { /* betonowa balustrada */
    V3 d = v3norm(v3(b.x - a.x, 0, b.z - a.z)), n = v3(-d.z * 0.09f, 0, d.x * 0.09f);
    mb_paint(c, m->st->curb); P_.uvs = 0.6f;
    V3 h = v3(0, 0.5f, 0);
    mb_quad_world(m->o, v3add(a, n), v3add(b, n), v3add(v3add(b, n), h), v3add(v3add(a, n), h));
    mb_quad_world(m->o, v3sub(b, n), v3sub(a, n), v3add(v3sub(a, n), h), v3add(v3sub(b, n), h));
    mb_quad_world(m->o, v3add(v3add(a, n), h), v3add(v3add(b, n), h), v3add(v3sub(b, n), h), v3add(v3sub(a, n), h));
    return;
  }
  mb_paint(c, m->st->paint); P_.uvs = 1;
  float w = kind == 0 ? 0.05f : 0.035f;
  V3 u = v3(0, 0.52f, 0), mid = v3(0, 0.3f, 0), lo = v3(0, 0.1f, 0);
  mb_beam(m->o, v3add(a, u), v3add(b, u), w);
  if (!m->lod) { mb_beam(m->o, v3add(a, mid), v3add(b, mid), w * 0.6f); mb_beam(m->o, a, v3add(a, u), w); if (kind == 2) { mb_beam(m->o, v3add(a, lo), v3add(b, u), w * 0.5f); mb_beam(m->o, v3add(a, u), v3add(b, lo), w * 0.5f); } }
}
static void edge_emit(Em *m) {
  const KxRoads *r = m->r; const KxrEdge *E = &r->edge[m->e]; const KxrProf *p = &r->prof[E->prof]; const KxrStyle *st = m->st;
  float t0 = E->ta, t1 = E->len - E->tb, h = kxr_half(p), f = kxr_full(p), cu = p->curb ? KXR_CURB : 0;
  if (t1 <= t0) return;
  float ds = m->lod == 0 ? 2.0f : m->lod == 1 ? 4.0f : 8.0f;
  int n = (int)ceilf((t1 - t0) / ds); if (n < 1) n = 1;
  float us = st->uroad;
  for (int i = 0; i < n; i++) {
    float s0 = t0 + (t1 - t0) * i / n, s1 = t0 + (t1 - t0) * (i + 1) / n;
    Fr a = frame(m, s0), b = frame(m, s1);
    float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
    if (!inside(m, mx, mz)) continue;
    if (m->lod == 2) {
      float g = p->walk > 0 ? h + p->walk * 0.5f : f;
      V3 q0[2] = {at(m, &a, -g, 0.05f), at(m, &a, g, 0.05f)}, q1[2] = {at(m, &b, -g, 0.05f), at(m, &b, g, 0.05f)};
      band(m, q0, q1, -g, g, s0, s1, us, st->road, st->croad, st->croad);
      continue;
    }
    float L[24]; uint32_t C[24]; int k = shades(m, L, C);
    V3 A[24], B[24];
    for (int q = 0; q < k; q++) { A[q] = at(m, &a, L[q], -cu); B[q] = at(m, &b, L[q], -cu); }
    int med = p->med > 0 && s0 > t0 + 1.6f + CROSSW && s1 < t1 - 1.6f - CROSSW;
    for (int q = 0; q + 1 < k; q++) {
      if (med && L[q] >= -p->med * 0.5f - 0.01f && L[q + 1] <= p->med * 0.5f + 0.01f) continue;
      band(m, A + q, B + q, L[q], L[q + 1], s0, s1, us, st->road, C[q], C[q + 1]);
    }
    if (med) { /* pas zieleni w krawężniku */
      float g = p->med * 0.5f;
      V3 q0[2] = {at(m, &a, -g + 0.1f, 0.01f), at(m, &a, g - 0.1f, 0.01f)}, q1[2] = {at(m, &b, -g + 0.1f, 0.01f), at(m, &b, g - 0.1f, 0.01f)};
      band(m, q0, q1, -g, g, s0, s1, 0.5f, st->med, st->clawn, st->clawn);
      for (int sd = -1; sd <= 1; sd += 2) {
        V3 c0[2] = {at(m, &a, sd < 0 ? -g : g - 0.1f, 0.01f), at(m, &a, sd < 0 ? -g + 0.1f : g, 0.01f)}, c1[2] = {at(m, &b, sd < 0 ? -g : g - 0.1f, 0.01f), at(m, &b, sd < 0 ? -g + 0.1f : g, 0.01f)};
        band(m, c0, c1, 0, 0.1f, s0, s1, 0.8f, st->curb, st->ccurb, st->ccurb);
        V3 l0 = at(m, &a, sd * g, -cu), l1 = at(m, &b, sd * g, -cu), u0 = at(m, &a, sd * g, 0.01f), u1 = at(m, &b, sd * g, 0.01f);
        mb_paint(mulc(st->ccurb, 0.9f), st->curb);
        if (sd < 0) mb_quad(m->o, l1, l0, u0, u1, s1 * 0.8f, 0, s0 * 0.8f, 0.1f); else mb_quad(m->o, l0, l1, u1, u0, s0 * 0.8f, 0, s1 * 0.8f, 0.1f);
      }
    }
    for (int sd = -1; sd <= 1; sd += 2) {
#define BAND(la, lb, ya, yb, us_, lay, c) do { float lo_ = sd > 0 ? (la) : -(lb), hi_ = sd > 0 ? (lb) : -(la), y0_ = sd > 0 ? (ya) : (yb), y1_ = sd > 0 ? (yb) : (ya); \
    V3 q0_[2] = {at(m, &a, lo_, y0_), at(m, &a, hi_, y1_)}, q1_[2] = {at(m, &b, lo_, y0_), at(m, &b, hi_, y1_)}; band(m, q0_, q1_, lo_, hi_, s0, s1, us_, lay, c, c); } while (0)
      if (p->walk > 0) {
        float in = h + (p->curb ? 0.12f : 0), lw = st->lawnw;
        if (p->curb && !m->lod) {
          BAND(h, in, 0, 0, 0.8f, st->curb, st->ccurb);
          V3 l0 = at(m, &a, sd * h, -cu), l1 = at(m, &b, sd * h, -cu), u0 = at(m, &a, sd * h, 0), u1 = at(m, &b, sd * h, 0);
          mb_paint(mulc(st->ccurb, 0.86f), st->curb);
          if (sd < 0) mb_quad(m->o, l0, l1, u1, u0, s0 * 0.8f, 0, s1 * 0.8f, 0.1f); else mb_quad(m->o, l1, l0, u0, u1, s1 * 0.8f, 0, s0 * 0.8f, 0.1f);
          BAND(h - 0.2f, h, -cu + 0.004f, -cu + 0.004f, 0.8f, st->curb, mulc(st->ccurb, 0.72f)); /* ściek */
        }
        if (m->lod) in = h;
        if (lw > 0) { BAND(in, in + lw, 0, -0.004f, 0.5f, st->lawn, st->clawn); BAND(in + lw, f, 0, 0, st->uwalk, st->walk, st->cwalk); }
        else if (!m->lod && f - in > 1.6f) { float md = (in + f) * 0.5f; BAND(in, md, 0, 0, st->uwalk, st->walk, st->cwalk); BAND(md, f, 0, 0, st->uwalk, st->walk, st->cwalk); }
        else BAND(in, f, 0, 0, st->uwalk, st->walk, st->cwalk);
      } else if (p->sh > 0) BAND(h, f, 0, -0.03f, 0.5f, st->walk, st->cwalk);
      /* brzeg schodzi pod grunt: żadnych szczelin na nierównościach */
      { V3 u0 = at(m, &a, sd * f, 0), u1 = at(m, &b, sd * f, 0), l0 = u0, l1 = u1; float dp = m->lod ? 0.9f : 0.5f;
        l0.x -= a.dz * sd * 0.1f; l0.z += a.dx * sd * 0.1f; l1.x -= b.dz * sd * 0.1f; l1.z += b.dx * sd * 0.1f; l0.y -= dp; l1.y -= dp;
        mb_paint(mulc(st->cwalk, 0.8f), st->walk);
        if (sd < 0) mb_quad(m->o, l1, l0, u0, u1, s1 * 0.5f, 0, s0 * 0.5f, 0.3f); else mb_quad(m->o, l0, l1, u1, u0, s0 * 0.5f, 0, s1 * 0.5f, 0.3f); }
    }
    const KxrBridge *br = kxr_bridge(r, m->e, (s0 + s1) * 0.5f);
    if (br) {
      float g = f + 0.12f, th = br->kind == 0 ? 0.25f : 0.5f;
      mb_paint(br->kind == 0 ? 0xFF6E5844 : br->kind == 1 ? 0xFFB8B2A4 : 0xFF5A2A24, br->kind == 1 ? st->curb : st->paint); P_.uvs = 0.5f;
      for (int sd = -1; sd <= 1; sd += 2) {
        V3 u0 = at(m, &a, sd * g, 0.02f), u1 = at(m, &b, sd * g, 0.02f), l0 = u0, l1 = u1; l0.y -= th; l1.y -= th;
        if (sd < 0) mb_quad(m->o, l1, l0, u0, u1, s1 * 0.5f, 0, s0 * 0.5f, 0.3f); else mb_quad(m->o, l0, l1, u1, u0, s0 * 0.5f, 0, s1 * 0.5f, 0.3f);
        V3 c0[2] = {at(m, &a, sd > 0 ? f : -g, 0.02f), at(m, &a, sd > 0 ? g : -f, 0.02f)}, c1[2] = {at(m, &b, sd > 0 ? f : -g, 0.02f), at(m, &b, sd > 0 ? g : -f, 0.02f)};
        mb_quad(m->o, c0[0], c0[1], c1[1], c1[0], 0, 0, 0.1f, 1);
      }
      V3 a0 = at(m, &a, -g, -th), a1 = at(m, &a, g, -th), b0 = at(m, &b, -g, -th), b1 = at(m, &b, g, -th);
      mb_quad(m->o, a1, a0, b0, b1, 0, 0, 2, 1);
      for (int sd = -1; sd <= 1; sd += 2) railing(m, &a, &b, sd * (f - 0.05f), br->kind);
      mb_paint(0xFFFFFFFF, 0);
    }
  }
  if (m->lod == 2 || !p->paint) return;
  /* linie: urywają się przed przejściem, przed linią zatrzymania są ciągłe */
  int ca = p->walk > 0 && r->node[E->a].deg > 2, cb = p->walk > 0 && r->node[E->b].deg > 2;
  float a0 = t0 + (ca ? CROSSW + 0.35f : 0), a1 = t1 - (cb ? CROSSW + 0.35f : 0);
  if (a1 - a0 < 3) a0 = a1 = (a0 + a1) * 0.5f;
  if (p->med <= 0) {
    if (p->paint == 2) { line(m, -0.075f, 0.032f, a0, a1, a1 - a0, 0, st->caxis); line(m, 0.075f, 0.032f, a0, a1, a1 - a0, 0, st->caxis); }
    else line(m, 0, 0.032f, a0 + 0.8f, a1 - 0.8f, 1.6f, 2.2f, st->caxis);
  }
  for (int q = 1; q < p->lanes; q++) for (int sd = -1; sd <= 1; sd += 2) {
    float o = sd * (p->med * 0.5f + p->lane * q), c = fminf(9, (a1 - a0) * 0.3f); /* przy skrzyżowaniu nie zmienia się pasa */
    float i0 = sd < 0 && ca ? a0 + c : a0, i1 = sd > 0 && cb ? a1 - c : a1;
    line(m, o, 0.03f, i0, i1, 1.4f, 2.4f, st->cline);
    if (i0 > a0) line(m, o, 0.03f, a0, i0, i0 - a0, 0, st->cline);
    if (i1 < a1) line(m, o, 0.03f, i1, a1, a1 - i1, 0, st->cline);
  }
  if (p->park > 0 && !m->lod) for (int sd = -1; sd <= 1; sd += 2) for (float s = a0 + 4.5f; s < a1 - 4.4f; s += 3.6f) across(m, s, 0.028f, sd * h, sd * (h - p->park * 0.9f), st->cline, 0);
  if (p->sh > 0 && p->lanes) for (int sd = -1; sd <= 1; sd += 2) line(m, sd * (h - 0.09f), 0.03f, a0, a1, a1 - a0, 0, st->cline);
  for (int k = 0; k < 2; k++) if (k ? cb : ca) {
    float s = k ? t1 : t0, d = k ? -1 : 1;
    float l0 = k ? p->med * 0.5f + 0.1f : -h + 0.1f, l1 = k ? h - 0.1f : -p->med * 0.5f - 0.1f;
    across(m, s + d * (CROSSW + 0.28f), 0.07f, l0, l1, st->cline, 0);
    if (st->zebra == 2) { int nz = (int)(2 * h / 0.62f); across(m, s + d * CROSSW * 0.5f, CROSSW * 0.5f - 0.15f, -h, h, st->cline, 2 * h / nz); }
    else if (st->zebra) { across(m, s + d * 0.12f, 0.045f, -h + 0.05f, h - 0.05f, st->cline, 0); across(m, s + d * (CROSSW - 0.12f), 0.045f, -h + 0.05f, h - 0.05f, st->cline, 0); }
  }
}
/* tory tramwajowe: bruk między szynami, stalowe główki */
static void tram_emit(Em *m) {
  const KxrEdge *E = &m->r->edge[m->e]; const KxrProf *p = &m->r->prof[E->prof];
  float cu = p->curb ? KXR_CURB : 0, t0 = E->ta, t1 = E->len - E->tb;
  int n = (int)ceilf((t1 - t0) / 2.0f);
  for (int i = 0; i < n; i++) {
    float s0 = t0 + (t1 - t0) * i / n, s1 = t0 + (t1 - t0) * (i + 1) / n;
    Fr a = frame(m, s0), b = frame(m, s1);
    if (!inside(m, (a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f)) continue;
    for (int sd = -1; sd <= 1; sd += 2) for (int k = -1; k <= 1; k += 2) {
      float c = sd * (p->med * 0.5f + p->lane * 0.55f) + k * 0.375f;
      V3 q0[2] = {at(m, &a, c - 0.03f, 0.010f - cu), at(m, &a, c + 0.03f, 0.010f - cu)}, q1[2] = {at(m, &b, c - 0.03f, 0.010f - cu), at(m, &b, c + 0.03f, 0.010f - cu)};
      band(m, q0, q1, 0, 0.06f, s0, s1, 1, m->st->paint, 0xFF8C8A88, 0xFF8C8A88);
    }
  }
}
/* narożnik: punkty krawężnika (in) i zewnętrznej krawędzi chodnika (ou), od ramienia i do następnego; cu = obniżenie jezdni */
typedef struct { float x, z, y, cu; int fix; } JP;
static JP jp(const KxRoads *r, float x, float z, float cu) { return (JP){x, z, r->h(r->ctx, x, z), cu, 0}; }
static JP arm_pt(const KxRoads *r, const KxrArm *a, float side, int outer) { /* side: +1 = prawa strona patrząc od skrzyżowania */
  const KxrEdge *E = &r->edge[a->e]; const KxrProf *p = &r->prof[E->prof];
  float s = a->end ? E->len - E->tb : E->ta, x, z, dx, dz, l = (outer ? kxr_full(p) : kxr_half(p)) * side * (a->end ? -1 : 1);
  kxr_pt(r, a->e, s, &x, &z, &dx, &dz);
  return (JP){x - dz * l, z + dx * l, kxr_y(r, a->e, s, l), p->curb ? KXR_CURB : 0, 1};
}
static int corner_pts(const KxRoads *r, const KxrNode *N, int i, int seg, JP *in, JP *ou) {
  const KxrArm *a = &r->arm[N->c0 + i], *b = &r->arm[N->c0 + (i + 1) % N->deg];
  JP p0 = arm_pt(r, a, 1, 0), p1 = arm_pt(r, b, -1, 0), q0 = arm_pt(r, a, 1, 1), q1 = arm_pt(r, b, -1, 1);
  int n = 0; float c0 = p0.cu, c1 = p1.cu;
  in[n] = p0; ou[n++] = q0;
  if (a->kind == 1) {
    float a0 = atan2f(a->tz - a->oz, a->tx - a->ox), a1 = atan2f(a->t2z - a->oz, a->t2x - a->ox), d = a1 - a0;
    while (d > PIF) d -= 2 * PIF;
    while (d < -PIF) d += 2 * PIF;
    for (int k = 0; k <= seg; k++) { float t = (float)k / seg, g = a0 + d * t; in[n] = jp(r, a->ox + cosf(g) * a->r, a->oz + sinf(g) * a->r, c0 + (c1 - c0) * t); ou[n] = jp(r, a->qx, a->qz, 0); n++; }
  } else if (a->kind == 2) {
    for (int k = 1; k < seg; k++) { float t = (float)k / seg, u = 1 - t, A = u * u, B = 2 * u * t, C = t * t;
      in[n] = jp(r, p0.x * A + a->x * B + p1.x * C, p0.z * A + a->z * B + p1.z * C, c0 + (c1 - c0) * t); ou[n] = jp(r, q0.x * A + a->qx * B + q1.x * C, q0.z * A + a->qz * B + q1.z * C, 0); n++; }
  } else if (a->kind == 3) {
    float rx = -a->uz, rz = a->ux, hi = kxr_half(PR(r, a->e)), fi = kxr_full(PR(r, a->e));
    for (int k = 1; k < seg * 2; k++) { float g = PIF * k / (seg * 2), c = cosf(g), s = sinf(g);
      in[n] = jp(r, N->x + (rx * c - a->ux * s) * hi, N->z + (rz * c - a->uz * s) * hi, c0); ou[n] = jp(r, N->x + (rx * c - a->ux * s) * fi, N->z + (rz * c - a->uz * s) * fi, 0); n++; }
  } else for (int k = 1; k < 3; k++) { float t = k / 3.0f; in[n] = jp(r, p0.x + (p1.x - p0.x) * t, p0.z + (p1.z - p0.z) * t, c0 + (c1 - c0) * t); ou[n] = jp(r, q0.x + (q1.x - q0.x) * t, q0.z + (q1.z - q0.z) * t, 0); n++; }
  in[n] = p1; ou[n++] = q1;
  return n;
}
int kxr_corner(const KxRoads *r, int arm, float f, KxrPt *out) {
  JP in[24], ou[24]; int nd = r->arm[arm].end ? r->edge[r->arm[arm].e].b : r->edge[r->arm[arm].e].a, n = corner_pts(r, &r->node[nd], arm - r->node[nd].c0, 2, in, ou);
  for (int i = 0; i < n; i++) out[i] = (KxrPt){in[i].x + (ou[i].x - in[i].x) * f, in[i].z + (ou[i].z - in[i].z) * f};
  return n;
}
static void tri(MB *o, V3 a, V3 b, V3 c, float us) { /* zawsze przodem do góry */
  V3 n = v3cross(v3sub(b, a), v3sub(c, a));
  if (n.y < 0) { V3 t = b; b = c; c = t; }
  if (fabsf(n.y) < 1e-7f) return;
  float ua[2] = {a.x * us, a.z * us}, ub[2] = {b.x * us, b.z * us}, uc[2] = {c.x * us, c.z * us};
  mb_tri(o, a, b, c, ua, ub, uc);
}
static void node_emit(const KxRoads *r, MB *o, int n, int lod, KxrStyleFn style, void *ctx) {
  const KxrNode *N = &r->node[n];
  if (!N->deg) return;
  int best = -1; float bw = -1;
  for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; float w = kxr_full(PR(r, a->e)) + (PR(r, a->e)->walk > 0) * 2; if (w > bw) { bw = w; best = a->e; } }
  KxrStyle st; memset(&st, 0, sizeof st); style(ctx, r, best, &st);
  JP in[40], ou[40], ring[260]; int nr = 0, seg = lod == 0 ? 6 : lod == 1 ? 3 : 2;
  float cu = 0;
  for (int i = 0; i < N->deg; i++) {
    int k = corner_pts(r, N, i, seg, in, ou);
    const KxrArm *a = &r->arm[N->c0 + i]; const KxrProf *p = PR(r, a->e), *q = PR(r, r->arm[N->c0 + (i + 1) % N->deg].e);
    cu += p->curb ? KXR_CURB : 0;
    int walk = p->walk > 0 || q->walk > 0; float dy = lod == 2 ? 0.05f : 0;
    KxrStyle sw = st; if ((p->walk > 0) != (PR(r, best)->walk > 0)) style(ctx, r, a->e, &sw);
    for (int j = 0; j + 1 < k; j++) {
      V3 i0 = v3(in[j].x, in[j].y + dy, in[j].z), i1 = v3(in[j + 1].x, in[j + 1].y + dy, in[j + 1].z), o0 = v3(ou[j].x, ou[j].y + dy, ou[j].z), o1 = v3(ou[j + 1].x, ou[j + 1].y + dy, ou[j + 1].z);
      if (walk && lod == 0) { /* krawężnik */
        float c0 = in[j].cu, c1 = in[j + 1].cu, L = hypotf(i1.x - i0.x, i1.z - i0.z);
        if (L > 0.01f && (c0 > 0 || c1 > 0)) {
          V3 l0 = i0, l1 = i1; l0.y -= c0; l1.y -= c1;
          mb_paint(mulc(st.ccurb, 0.86f), st.curb); mb_quad(o, l0, l1, i1, i0, 0, 0, L * 0.8f, 0.1f);
          V3 d0 = v3(o0.x - i0.x, 0, o0.z - i0.z), d1 = v3(o1.x - i1.x, 0, o1.z - i1.z);
          float m0 = hypotf(d0.x, d0.z) + 1e-6f, m1 = hypotf(d1.x, d1.z) + 1e-6f, cw0 = fminf(0.12f, m0 * 0.5f), cw1 = fminf(0.12f, m1 * 0.5f);
          V3 k0 = v3(i0.x + d0.x / m0 * cw0, i0.y, i0.z + d0.z / m0 * cw0), k1 = v3(i1.x + d1.x / m1 * cw1, i1.y, i1.z + d1.z / m1 * cw1);
          mb_paint(st.ccurb, st.curb); tri(o, i0, i1, k1, 0.8f); tri(o, i0, k1, k0, 0.8f);
          i0 = k0; i1 = k1;
        }
      }
      if (lod < 2 || walk) { mb_paint(sw.cwalk, sw.walk); tri(o, i0, i1, o1, sw.uwalk); tri(o, i0, o1, o0, sw.uwalk); }
      if (hypotf(o1.x - o0.x, o1.z - o0.z) > 0.02f && lod < 2) { /* brzeg pod grunt */
        V3 l0 = o0, l1 = o1; l0.y -= 0.5f; l1.y -= 0.5f; mb_paint(mulc(sw.cwalk, 0.8f), sw.walk); mb_quad(o, l0, l1, o1, o0, 0, 0, 1, 0.3f);
      }
    }
    if (nr + k < 250) for (int j = 0; j < k; j++) ring[nr++] = in[j];
  }
  cu /= N->deg;
  /* jezdnia: dwa pierścienie od środka, żeby siatka szła za terenem */
  V3 c = v3(N->x, r->h(r->ctx, N->x, N->z) - cu + (lod == 2 ? 0.05f + cu : 0), N->z);
  mb_paint(st.croad, st.road);
  uint32_t dk = mulc(st.croad, 1 - st.wear / 255.0f * 0.12f);
  for (int i = 0; i < nr; i++) {
    JP *p = &ring[i], *q = &ring[(i + 1) % nr];
    if (hypotf(p->x - q->x, p->z - q->z) < 0.004f) continue;
    float k0 = lod == 2 ? -0.05f : p->cu, k1 = lod == 2 ? -0.05f : q->cu;
    V3 a = v3(p->x, p->y - k0, p->z), b = v3(q->x, q->y - k1, q->z);
    if (lod == 2) { tri(o, c, a, b, st.uroad); continue; }
    V3 am = v3((a.x + c.x) * 0.5f, 0, (a.z + c.z) * 0.5f), bm = v3((b.x + c.x) * 0.5f, 0, (b.z + c.z) * 0.5f);
    am.y = r->h(r->ctx, am.x, am.z) - (k0 + cu) * 0.5f; bm.y = r->h(r->ctx, bm.x, bm.z) - (k1 + cu) * 0.5f;
    P_.col = dk; tri(o, c, am, bm, st.uroad); P_.col = st.croad; tri(o, am, a, b, st.uroad); tri(o, am, b, bm, st.uroad);
  }
}
void kxr_emit(const KxRoads *r, MB *o, float x0, float z0, float x1, float z1, int lod, KxrStyleFn style, void *ctx) {
  if (!r->cell) return;
  static unsigned char *mark; static int nmark; /* odcinki już wzięte w tym wywołaniu */
  if (nmark < r->nedge) { free(mark); mark = (unsigned char *)calloc((size_t)r->nedge, 1); nmark = r->nedge; }
  int used[512], nu = 0;
  for (int cz = (int)floorf(z0 / r->cs); cz <= (int)floorf((z1 - 0.01f) / r->cs); cz++) for (int cx = (int)floorf(x0 / r->cs); cx <= (int)floorf((x1 - 0.01f) / r->cs); cx++) {
    if (cx < 0 || cz < 0 || cx >= r->cw || cz >= r->ch) continue;
    int c = cz * r->cw + cx;
    for (int k = r->cell[c]; k < r->cell[c + 1]; k++) {
      int e = r->list[k * 2];
      if (e < 0) { /* skrzyżowanie: rysuje je kratka, w której leży środek */
        const KxrNode *N = &r->node[-1 - e];
        if ((int)floorf(N->x / r->cs) == cx && (int)floorf(N->z / r->cs) == cz && N->x >= x0 && N->x < x1 && N->z >= z0 && N->z < z1) node_emit(r, o, -1 - e, lod, style, ctx);
        continue;
      }
      if (mark[e] || nu >= 512) continue;
      mark[e] = 1; used[nu++] = e;
      KxrStyle st; memset(&st, 0, sizeof st); style(ctx, r, e, &st);
      Em m = {r, o, e, lod, x0, z0, x1, z1, &st};
      edge_emit(&m);
      if (st.tram && lod == 0) tram_emit(&m);
    }
  }
  for (int i = 0; i < nu; i++) mark[used[i]] = 0;
}
