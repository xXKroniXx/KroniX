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
    float dw = fmaxf(fabsf(hi - hj), fabsf(fi - fj)), bend = fabsf(th - PIF); int two = n == 2 && dw > 0.05f && bend < 0.9f;
    if (bend < 0.10f || two) { /* na wprost; inna szerokość po drugiej stronie: łagodne zwężenie, także na lekkim zakręcie */
      float t = 0.6f + (two ? 1.7f : 1.1f) * dw * a->rk + (two ? tanf(bend * 0.5f) * fmaxf(fi, fj) * 1.3f : 0);
      a->kind = 0; *ti = fmaxf(*ti, t); *tj = fmaxf(*tj, t); continue;
    }
    float sn = sinf(th), cs = cosf(th), ka = (hj + hi * cs) / sn, qa = (fj + fi * cs) / sn, qb = (fi + fj * cs) / sn, kb = (hi + hj * cs) / sn;
    float rx = -a->uz, rz = a->ux; /* prawa strona ramienia i, patrząc od skrzyżowania */
    a->x = N->x + rx * hi + a->ux * ka; a->z = N->z + rz * hi + a->uz * ka;
    a->qx = N->x + rx * fi + a->ux * qa; a->qz = N->z + rz * fi + a->uz * qa;
    if (th < PIF) {
      float big = fmaxf(hi, hj), R = big > 4.5f ? 3.0f : big > 3 ? 2.5f : 2.0f, tg = tanf(th * 0.5f), d;
      R = fminf(R, 5.0f * tg) * a->rk; d = R / tg;
      a->kind = 1; a->r = R;
      a->tx = a->x + a->ux * d; a->tz = a->z + a->uz * d; a->t2x = a->x + b->ux * d; a->t2z = a->z + b->uz * d;
      a->ox = a->tx + rx * R; a->oz = a->tz + rz * R;
      *ti = fmaxf(*ti, fmaxf(ka + d, qa) + 0.05f); *tj = fmaxf(*tj, fmaxf(kb + d, qb) + 0.05f);
    } else { a->kind = 2; float m = fminf(fmaxf(hi, hj), 5); *ti = fmaxf(*ti, m); *tj = fmaxf(*tj, m); }
  }
}
static void rings(KxRoads *r); static float seg_lat(const KxRoads *r, int i, float x, float z, float *s);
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
  for (int n = 0; n < r->nnode; n++) qsort(&r->arm[r->node[n].c0], r->node[n].deg, sizeof(KxrArm), arm_cmp);
  for (int i = 0; i < r->narm; i++) r->arm[i].rk = 1;
  for (int it = 0; ; it++) { /* na krótkim odcinku mieszczą się oba skrzyżowania: narożniki przy nim dostają mniejszy promień */
    for (int e = 0; e < r->nedge; e++) r->edge[e].ta = r->edge[e].tb = 0;
    for (int n = 0; n < r->nnode; n++) corners(r, &r->node[n]);
    r->ntight = 0; for (int e = 0; e < r->nedge; e++) if (r->edge[e].ta + r->edge[e].tb > r->edge[e].len - 1.5f) r->ntight++;
    if (!r->ntight || it == 9) break;
    for (int n = 0; n < r->nnode; n++) { KxrNode *N = &r->node[n]; for (int i = 0; i < N->deg; i++) { KxrArm *a = &r->arm[N->c0 + i], *o = &r->arm[N->c0 + (i + N->deg - 1) % N->deg]; const KxrEdge *E = &r->edge[a->e]; if (E->ta + E->tb > E->len - 1.5f) { a->rk = fminf(a->rk, powf(0.72f, it + 1)); o->rk = fminf(o->rk, powf(0.72f, it + 1)); } } }
  }
  for (int e = 0; e < r->nedge; e++) { KxrEdge *E = &r->edge[e]; float m = E->len - 1.5f; if (E->ta + E->tb > m) { float k = m / (E->ta + E->tb); E->ta *= k; E->tb *= k; } }
  for (int n = 0; n < r->nnode; n++) { /* pod ostrym kątem albo na łuku chodniki rozchodzą się dopiero dalej: skrzyżowanie sięga aż tam */
    const KxrNode *N = &r->node[n]; for (int i = 0; i < N->deg && N->deg > 1; i++) for (int q = 0; q < 2; q++) {
      const KxrArm *a = &r->arm[N->c0 + (i + q) % N->deg], *b = &r->arm[N->c0 + (i + 1 - q) % N->deg]; if (r->arm[N->c0 + i].kind != 1 || a->e == b->e) continue; KxrEdge *E = &r->edge[a->e]; float *t = a->end ? &E->tb : &E->ta, top = fminf(E->len - 1.5f - (a->end ? E->ta : E->tb), *t + 26), f = (kxr_full(PR(r, a->e)) - 0.05f) * (q ? -1 : 1) * (a->end ? -1 : 1), fb = kxr_full(PR(r, b->e)), last = *t;
      for (float u = *t; u < top && u < last + 4; u += 0.5f) { float x, z, dx, dz, s, d = 1e9f; kxr_pt(r, a->e, a->end ? E->len - u : u, &x, &z, &dx, &dz); x -= dz * f; z += dx * f; const KxrEdge *F = &r->edge[b->e]; for (int k = F->p0; k < F->p0 + F->n - 1; k++) d = fminf(d, fabsf(seg_lat(r, k, x, z, &s))); if (d < fb - 0.02f) last = u + 0.5f; }
      if (last > *t) *t = fminf(last, top); } }
  rings(r);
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
      float R = fmaxf(4, r->jrad[n] + 1);
      for (int z = (int)floorf((r->node[n].z - R) / r->cs); z <= (int)floorf((r->node[n].z + R) / r->cs); z++) for (int x = (int)floorf((r->node[n].x - R) / r->cs); x <= (int)floorf((r->node[n].x + R) / r->cs); x++) put(r, cnt, pass, x, z, -1 - n, 0);
    }
    if (!pass) { int s = 0; for (int i = 0; i < nc; i++) { r->cell[i] = s; s += cnt[i]; } r->cell[nc] = s; r->list = (int *)malloc(sizeof(int) * 2 * (size_t)(s + 1)); }
  }
  free(cnt);
}
struct KxrRail { int key, n, next; float (*p)[2]; }; /* key: odcinek, p = (droga, w poprzek) rosnąco; albo -1 - skrzyżowanie, p = (x, z) */
void kxr_free(KxRoads *r) { free(r->np); free(r->np0); r->np = NULL; r->np0 = NULL; free(r->jin); free(r->jou); free(r->jrad); r->jin = r->jou = NULL; r->jrad = NULL; for (int i = 0; i < r->nrail; i++) free(r->rail[i].p); free(r->rail); free(r->rail0); free(r->isle); free(r->isle0); r->isle = NULL; r->isle0 = NULL; r->nisle = 0; r->rail = NULL; r->rail0 = NULL; r->nrail = 0; free(r->S); free(r->T); free(r->arm); free(r->br0); free(r->cell); free(r->list); r->S = NULL; r->T = NULL; r->arm = NULL; r->br0 = NULL; r->cell = r->list = NULL; }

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
static float seg_d2(const KxrPt *a, const KxrPt *b, float x, float z) { float ax = b->x - a->x, az = b->z - a->z, l2 = ax * ax + az * az, t = l2 > 1e-9f ? cl(((x - a->x) * ax + (z - a->z) * az) / l2, 0, 1) : 0, ex = x - a->x - ax * t, ez = z - a->z - az * t; return ex * ex + ez * ez; }
static int cross(const KxrPt *a, const KxrPt *b, float x, float z) { return (a->z > z) != (b->z > z) && x < (b->x - a->x) * (z - a->z) / (b->z - a->z) + a->x; }
/* punkt względem obrysu skrzyżowania: 0 poza, 1 chodnik lub pobocze, 2 jezdnia; odległości od krawężnika i od brzegu; walk: czy przy najbliższym krawężniku jest chodnik */
static int node_at(const KxRoads *r, int n, float x, float z, float *di, float *dq, int *walk) {
  const KxrNode *N = &r->node[n]; float dx = x - N->x, dz = z - N->z, R = r->jrad[n] + 1, bi = 1e9f, bo = 1e9f; *di = *dq = 99; if (!N->deg || dx * dx + dz * dz > R * R) return 0;
  const KxrArm *z_ = &r->arm[N->c0 + N->deg - 1]; int ci = 0, co = 0, pi = z_->p0 + z_->pn - 1, wa = 0, wj = 0;
  for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i];
    for (int j = 0; j < a->pn; j++) { int k = a->p0 + j; ci ^= cross(&r->jin[pi], &r->jin[k], x, z); co ^= cross(&r->jou[pi], &r->jou[k], x, z);
      if (j) { float d = seg_d2(&r->jin[pi], &r->jin[k], x, z), g = seg_d2(&r->jou[pi], &r->jou[k], x, z); if (d < bi) { bi = d; wa = i; wj = j; } if (g < bo) bo = g; }
      pi = k; } }
  *di = sqrtf(bi); *dq = sqrtf(bo);
  if (walk) { const KxrArm *a = &r->arm[N->c0 + wa]; int p = PR(r, a->e)->walk > 0, q = PR(r, r->arm[N->c0 + (wa + 1) % N->deg].e)->walk > 0; *walk = p == q ? p : wj * 2 <= a->pn - 1 ? p : q; }
  return ci ? 2 : co;
}
/* o ile jezdnia skrzyżowania leży pod krawężnikiem: różne ramiona mogą mieć krawężnik albo go nie mieć */
static float node_cu(const KxRoads *r, const KxrNode *N, float x, float z) {
  float s = 0, w = 0; int k = 0; for (int i = 0; i < N->deg; i++) k += PR(r, r->arm[N->c0 + i].e)->curb != 0;
  if (!k || k == N->deg) return k ? KXR_CURB : 0;
  for (int i = 0; i < N->deg; i++) if (r->arm[N->c0 + i].kind == 0) for (int q = 0; q < 2; q++) { s += PR(r, r->arm[N->c0 + (i + q) % N->deg].e)->curb ? KXR_CURB : 0; w++; }
  float base = w > 0 ? s / w : KXR_CURB * k / N->deg, u = base;
  for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; float h = 0, T = a->end ? r->edge[a->e].tb : r->edge[a->e].ta, c = PR(r, a->e)->curb ? KXR_CURB : 0; if (N->deg > 2) for (int j = 0; j < N->deg; j++) if (j != i) h = fmaxf(h, kxr_half(PR(r, r->arm[N->c0 + j].e))); h = fminf(h, T * 0.7f);
    u += (c - base) * cl(((x - N->x) * a->ux + (z - N->z) * a->uz - h) / (T - h), 0, 1); }
  return cl(u, 0, KXR_CURB);
}
static const KxrIsle *isle_at(const KxRoads *r, int n, float x, float z) {
  if (r->isle0) for (int i = r->isle0[n]; i < r->isle0[n + 1]; i++) { const KxrIsle *I = &r->isle[i]; float dx = x - I->x, dz = z - I->z, d = hypotf(dx, dz); if (d > I->mean * 3) continue; float a = atan2f(dz, dx) / (2 * PIF) * KXR_ISR; if (a < 0) a += KXR_ISR; int k = (int)a % KXR_ISR; float t = a - floorf(a); if (d < I->r[k] * (1 - t) + I->r[(k + 1) % KXR_ISR] * t) return I; }
  return NULL;
}
int kxr_query(const KxRoads *r, float x, float z, KxrHit *q) {
  memset(q, 0, sizeof *q); q->edge = q->node = -1; q->d = q->out = 99;
  int c = cell_of(r, x, z); if (c < 0) return 0;
  float bs = 0, bl = 0; int be = -1, nd = -1, wk = 0;
  for (int k = r->cell[c]; k < r->cell[c + 1]; k++) { /* między skrzyżowaniami: przekrój odcinka; dalej: dokładny obrys skrzyżowania */
    int e = r->list[k * 2];
    if (e >= 0) {
      const KxrEdge *E = &r->edge[e]; const KxrProf *p = &r->prof[E->prof]; float s, l = seg_lat(r, r->list[k * 2 + 1], x, z, &s), al = fabsf(l), d = al - kxr_half(p), o = al - kxr_full(p);
      if (o > 0.02f || s < E->ta - 0.01f || s > E->len - E->tb + 0.01f) continue;
      if (o < q->out) q->out = o;
      if (d < q->d) { q->d = d; be = e; bs = s; bl = l; nd = -1; }
    } else {
      float di, dq; int w = 0, t = node_at(r, -1 - e, x, z, &di, &dq, &w); if (!t) continue;
      if (-dq < q->out) q->out = -dq;
      if (t == 2) di = -di;
      if (di < q->d) { q->d = di; nd = -1 - e; wk = w; }
    }
  }
  if (nd >= 0) { /* odcinek najbliższy w skrzyżowaniu */
    float b = 1e9f; const KxrNode *N = &r->node[nd];
    for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; const KxrEdge *E = &r->edge[a->e]; float u = (x - N->x) * a->ux + (z - N->z) * a->uz, l = (z - N->z) * a->ux - (x - N->x) * a->uz, d = hypotf(l, fminf(u, 0)) - kxr_half(PR(r, a->e)); if (d >= b) continue; b = d; be = a->e; u = cl(u, 0, E->len); bs = a->end ? E->len - u : u; bl = a->end ? -l : l; }
  }
  if (be < 0) return 0;
  const KxrProf *p = PR(r, be); const KxrEdge *E = &r->edge[be];
  float px, pz;
  q->edge = (short)be; q->s = bs; q->lat = bl; kxr_pt(r, be, bs, &px, &pz, &q->dx, &q->dz);
  const KxrBridge *b = nd < 0 ? kxr_bridge(r, be, bs) : NULL; q->bridge = b != NULL;
  q->y = b ? kxr_y(r, be, bs, bl) : r->h(r->ctx, x, z);
  float al = fabsf(bl);
  if (q->d < 0) {
    q->node = (short)nd;
    if (nd >= 0) {
      q->kind = r->node[nd].deg > 1 ? KXR_JUNCTION : KXR_ROAD;
      if (r->isle0 && isle_at(r, nd, x, z)) { q->kind = KXR_MEDIAN; return 1; }
      q->y -= node_cu(r, &r->node[nd], x, z); return 1;
    }
    if (al < p->med * 0.5f && bs > E->ta + 1.6f + CROSSW && bs < E->len - E->tb - 1.6f - CROSSW) { q->kind = KXR_MEDIAN; return 1; } /* pas zieleni kończy się przed pasami, tak jak w siatce */
    if (p->walk > 0 && ((bs < E->ta + CROSSW && r->node[E->a].deg > 2) || (bs > E->len - E->tb - CROSSW && r->node[E->b].deg > 2))) q->kind = KXR_CROSS;
    else q->kind = p->park > 0 && al > kxr_half(p) - p->park ? KXR_PARK : KXR_ROAD;
    if (p->curb) q->y -= KXR_CURB;
  } else q->kind = (nd >= 0 ? wk : p->walk > 0) ? KXR_WALK : KXR_SHOULDER;
  return 1;
}

float kxr_out(const KxRoads *r, float x, float z) { /* odcinki są wpisane do kratek z zapasem 1, więc wystarcza jedna */
  int c = cell_of(r, x, z); float b = 1; if (c < 0) return b;
  for (int k = r->cell[c]; k < r->cell[c + 1]; k++) { int e = r->list[k * 2]; float d, i;
    if (e < 0) { if (!node_at(r, -1 - e, x, z, &i, &d, NULL)) { if (d < b) b = d; } else if (-d < b) b = -d; continue; }
    const KxrEdge *E = &r->edge[e]; float s; d = fabsf(seg_lat(r, r->list[k * 2 + 1], x, z, &s)) - kxr_full(PR(r, e)); if (d < b && s >= E->ta - 0.01f && s <= E->len - E->tb + 0.01f) b = d; }
  return b;
}
static int covers(const KxRoads *r, float x, float z, int e, int n, float m) { /* inna droga niż e albo n (i nic przy nich) w tym punkcie: 1 + odcinek albo -1 - skrzyżowanie */
  int c = cell_of(r, x, z); if (c < 0) return 0;
  for (int k = r->cell[c]; k < r->cell[c + 1]; k++) { int q = r->list[k * 2];
    if (q < 0) { int o = -1 - q; float i, d; if (o == n || (e >= 0 && (r->edge[e].a == o || r->edge[e].b == o))) continue; if (node_at(r, o, x, z, &i, &d, NULL) && d > m) return -1 - o; continue; }
    const KxrEdge *E = &r->edge[q]; float s, d; if (q == e || (n >= 0 && (E->a == n || E->b == n))) continue; d = fabsf(seg_lat(r, r->list[k * 2 + 1], x, z, &s)) - kxr_full(PR(r, q)); if (d < -m && s > E->ta && s < E->len - E->tb && !kxr_bridge(r, q, s)) return 1 + q; }
  return 0;
}
int kxr_conflicts(const KxRoads *r, float m, float (*at)[2], int (*who)[2], int max) {
  int n = 0, last = 0;
  for (int e = 0; e < r->nedge; e++) { const KxrEdge *E = &r->edge[e]; float f = kxr_full(PR(r, e)) - 0.02f; for (int sd = -1; sd <= 1; sd += 2) { last = 0; for (float s = E->ta; s < E->len - E->tb; s += 1) { if (kxr_bridge(r, e, s)) continue; float x, z, dx, dz; kxr_pt(r, e, s, &x, &z, &dx, &dz); x -= dz * f * sd; z += dx * f * sd; int c = covers(r, x, z, e, -1, m); if (c && c != last) { if (n < max) { at[n][0] = x; at[n][1] = z; who[n][0] = 1 + e; who[n][1] = c; } n++; } last = c; } } }
  for (int q = 0; q < r->nnode; q++) { const KxrNode *N = &r->node[q]; last = 0; for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; for (int j = 0; j < a->pn; j++) { const KxrPt *p = &r->jou[a->p0 + j]; int c = covers(r, p->x, p->z, -1, q, m); if (c && c != last) { if (n < max) { at[n][0] = p->x; at[n][1] = p->z; who[n][0] = -1 - q; who[n][1] = c; } n++; } last = c; } } }
  return n;
}
float kxr_lawn(const KxRoads *r, float x, float z, KxrStyleFn style, void *ctx) {
  KxrHit q; if (!kxr_query(r, x, z, &q) || q.bridge) return -1;
  const KxrEdge *E = &r->edge[q.edge]; const KxrProf *p = PR(r, q.edge); KxrStyle st; memset(&st, 0, sizeof st); style(ctx, r, q.edge, &st);
  float al = fabsf(q.lat), in = kxr_half(p) + (p->curb ? 0.12f : 0), e = fminf(q.s - E->ta, E->len - E->tb - q.s), a = st.lawnw > 0 && p->walk > 0 ? fminf(al - in, in + st.lawnw - al) : -1, b = p->med > 0.4f ? fminf(p->med * 0.5f - 0.1f - al, e - 1.6f - CROSSW) : -1;
  return fminf(e, fmaxf(a, b));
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
/* Podział odcinka wspólny dla wszystkich szczegółowości: n najdrobniejszych kawałków, rysowanych po `krok` naraz. O tym, do której kratki należą,
 * decydują zawsze te same czwórki, więc na styku kratek o różnej dokładności nie ma ani dziury, ani zakładki. */
static int cuts(float len) { int n = (int)ceilf(len / 2.0f); return n < 1 ? 1 : n; }
static int owned(const Em *m, float t0, float t1, int n, int i) {
  int g = i / 4 * 4, h = g + 4 < n ? g + 4 : n; Fr a = frame(m, t0 + (t1 - t0) * g / n), b = frame(m, t0 + (t1 - t0) * h / n); return inside(m, (a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f);
}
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
  float y = over_y(m), P = off > 0 ? on + off : 2, len = s1 - s0; if (len < 0.1f) return;
  if (off > 0) { int n = (int)((len + off) / P + 0.5f); if (n < 1) n = 1; P = (len + off) / n; if (P > 15) P = 15; } /* pełna liczba kresek: pierwsza i ostatnia całe */
  int k = cuts(len), st = m->lod ? 2 : 1, own = 0; uint32_t sh = shade(m, lat);
  for (int i = 0; i < k; i += st) {
    if (i % 4 == 0) own = owned(m, s0, s1, k, i);
    if (!own) continue;
    float a = len * i / k, b = len * (i + st < k ? i + st : k) / k; Fr f = frame(m, s0 + a), g = frame(m, s0 + b);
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
void kxr_nopark(KxRoads *r, const KxrNoPark *p, int n) {
  free(r->np); free(r->np0); KxrNoPark *o = (KxrNoPark *)malloc(sizeof *o * (size_t)(n + 1)); int *c = (int *)calloc((size_t)r->nedge + 2, sizeof(int));
  for (int i = 0; i < n; i++) c[p[i].e + 1]++;
  for (int e = 0; e < r->nedge; e++) c[e + 1] += c[e];
  for (int i = n - 1; i >= 0; i--) o[--c[p[i].e + 1]] = p[i]; /* po zliczeniu: c[e + 1] = początek odcinka e */
  for (int e = 0; e < r->nedge; e++) c[e] = c[e + 1];
  c[r->nedge] = n; r->np = o; r->np0 = c;
}
static const KxrNoPark *nopark(const KxRoads *r, int e, int side, float s0, float s1) { const KxrNoPark *p = (const KxrNoPark *)r->np; if (p) for (int i = r->np0[e]; i < r->np0[e + 1]; i++) if (p[i].side == side && p[i].s0 < s1 && p[i].s1 > s0) return &p[i]; return NULL; }
static void edge_emit(Em *m) {
  const KxRoads *r = m->r; const KxrEdge *E = &r->edge[m->e]; const KxrProf *p = &r->prof[E->prof]; const KxrStyle *st = m->st;
  float t0 = E->ta, t1 = E->len - E->tb, h = kxr_half(p), f = kxr_full(p), cu = p->curb ? KXR_CURB : 0;
  if (t1 <= t0) return;
  int n = cuts(t1 - t0), step = m->lod == 0 ? 1 : m->lod == 1 ? 2 : 4, own = 0;
  float us = st->uroad;
  for (int i = 0; i < n; i += step) {
    if (i % 4 == 0) own = owned(m, t0, t1, n, i);
    if (!own) continue;
    float s0 = t0 + (t1 - t0) * i / n, s1 = t0 + (t1 - t0) * (i + step < n ? i + step : n) / n;
    Fr a = frame(m, s0), b = frame(m, s1);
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
        if (p->curb) { /* ścianka krawężnika także z daleka: bez niej między jezdnią a chodnikiem prześwituje niebo */
          const KxrNoPark *zk = m->lod ? NULL : nopark(r, m->e, sd, (s0 + s1) * 0.5f - 0.01f, (s0 + s1) * 0.5f + 0.01f); uint32_t ck = zk && zk->yellow ? 0xFFE0B23C : st->ccurb;
          if (!m->lod) BAND(h, in, 0, 0, 0.8f, st->curb, ck);
          V3 l0 = at(m, &a, sd * h, -cu), l1 = at(m, &b, sd * h, -cu), u0 = at(m, &a, sd * h, 0), u1 = at(m, &b, sd * h, 0);
          mb_paint(mulc(ck, 0.86f), st->curb);
          if (sd < 0) mb_quad(m->o, l0, l1, u1, u0, s0 * 0.8f, 0, s1 * 0.8f, 0.1f); else mb_quad(m->o, l1, l0, u0, u1, s1 * 0.8f, 0, s0 * 0.8f, 0.1f);
          if (!m->lod) BAND(h - 0.2f, h, -cu + 0.004f, -cu + 0.004f, 0.8f, st->curb, mulc(st->ccurb, 0.72f)); /* ściek */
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
  if (p->park > 0 && !m->lod) for (int sd = -1; sd <= 1; sd += 2) for (float s = a0 + 4.5f; s < a1 - 4.4f; s += 3.6f) if (!nopark(r, m->e, sd, s - 0.1f, s + 0.1f)) across(m, s, 0.028f, sd * h, sd * (h - p->park * 0.9f), st->cline, 0);
  if (p->sh > 0 && p->lanes) for (int sd = -1; sd <= 1; sd += 2) line(m, sd * (h - 0.09f), 0.03f, a0, a1, a1 - a0, 0, st->cline);
  for (int k = 0; k < 2; k++) if (k ? cb : ca) {
    float s = k ? t1 : t0, d = k ? -1 : 1;
    float l0 = k ? p->med * 0.5f + 0.1f : -h + 0.1f, l1 = k ? h - 0.1f : -p->med * 0.5f - 0.1f;
    across(m, s + d * (CROSSW + 0.28f), 0.07f, l0, l1, st->cline, 0);
    if (st->zebra == 2) { int nz = (int)(2 * h / 0.62f); across(m, s + d * CROSSW * 0.5f, CROSSW * 0.5f - 0.15f, -h, h, st->cline, 2 * h / nz); }
    else if (st->zebra) { across(m, s + d * 0.12f, 0.045f, -h + 0.05f, h - 0.05f, st->cline, 0); across(m, s + d * (CROSSW - 0.12f), 0.045f, -h + 0.05f, h - 0.05f, st->cline, 0); }
  }
}
static struct { V3 v[1600][3]; int n; } NM; /* trójkąty jezdni rysowanego właśnie skrzyżowania: ślady leżą dokładnie na nich */
static float node_y(const KxRoads *r, float x, float z, float cu) {
  for (int i = 0; i < NM.n; i++) {
    const V3 *a = &NM.v[i][0], *b = a + 1, *c = a + 2; float d = (b->z - c->z) * (a->x - c->x) + (c->x - b->x) * (a->z - c->z); if (fabsf(d) < 1e-7f) continue;
    float u = ((b->z - c->z) * (x - c->x) + (c->x - b->x) * (z - c->z)) / d, v = ((c->z - a->z) * (x - c->x) + (a->x - c->x) * (z - c->z)) / d; if (u < -0.002f || v < -0.002f || u + v > 1.002f) continue;
    return a->y * u + b->y * v + c->y * (1 - u - v);
  }
  return r->h(r->ctx, x, z) - cu;
}
/* tory tramwajowe: pas bruku, stalowe główki szyn i rowek przy każdej. P, Q: oś toru na obu końcach kawałka, w: kierunek w poprzek */
static void track(MB *o, const KxrStyle *st, V3 P, V3 Q, V3 wa, V3 wb, float s0, float s1, int lod, float up, const KxRoads *nr, float cu) {
#define AT_(p, w, l, y) v3((p).x + (w).x * (l), (nr ? node_y(nr, (p).x + (w).x * (l), (p).z + (w).z * (l), cu) : (p).y) + (y), (p).z + (w).z * (l))
#define STRIP(l0, l1, y, us) mb_quad(o, AT_(P, wa, l0, y), AT_(P, wa, l1, y), AT_(Q, wb, l1, y), AT_(Q, wb, l0, y), (l0) * (us), -s1 * (us), (l1) * (us), -s0 * (us))
  float hw = st->setts ? 0.52f : 0.42f, y = up + (lod ? 0.02f : 0.003f);
  if (st->setts) { mb_paint(st->csetts, st->setts); STRIP(-hw, hw, y, 0.8f); }
  for (int k = -1; k <= 1; k += 2) {
    float c = k * 0.375f, g = c - k * 0.034f; V3 A = AT_(P, wa, c, y + 0.005f), B = AT_(Q, wb, c, y + 0.005f), G = AT_(P, wa, g, y + 0.004f), H = AT_(Q, wb, g, y + 0.004f); float ua[2] = {c, s0}, ub[2] = {c, s1}, ga[2] = {g, s0}, gb[2] = {g, s1};
    int la = st->setts ? st->setts : st->road; uint32_t cl = st->setts ? st->csetts : 0xFF9A968E; float us = st->setts ? 0.8f : st->uroad; V3 d = v3norm(v3sub(B, A)), sd = v3(-d.z, 0, d.x);
    if (!lod) mb_line(o, G, H, sd, 0.016f, ga, gb, us, la, cl, cl, 0, 2, 1, 0, KXL_GROOVE);
    mb_line(o, A, B, sd, 0.018f, ua, ub, us, la, cl, cl, 0, 2, 1, 0, KXL_RAIL); /* linia, nie bryła: z daleka cieniutka, ale ciągła */
  }
#undef STRIP
#undef AT_
}
float kxr_tram_off(const KxRoads *r, int e) { const KxrProf *p = PR(r, e); return p->med * 0.5f + p->lane * 0.55f; }
static int rail_key(const KxRoads *r, int key) { return key >= 0 ? key : r->nedge - 1 - key; }
int kxr_has_rail(const KxRoads *r, int e) { return r->rail0 && r->rail0[e] >= 0; }
static void rail_put(KxRoads *r, int key, const float (*q)[2], int n) {
  if (n < 2) return;
  if (r->nrail % 64 == 0) r->rail = (struct KxrRail *)realloc(r->rail, sizeof *r->rail * (size_t)(r->nrail + 64));
  struct KxrRail *R = &r->rail[r->nrail]; int k = rail_key(r, key); R->key = key; R->n = n; R->p = (float (*)[2])malloc(sizeof(float[2]) * (size_t)n); memcpy(R->p, q, sizeof(float[2]) * (size_t)n);
  if (key >= 0 && q[0][0] > q[n - 1][0]) for (int i = 0; i < n; i++) { R->p[i][0] = q[n - 1 - i][0]; R->p[i][1] = q[n - 1 - i][1]; }
  R->next = r->rail0[k]; r->rail0[k] = r->nrail++;
}
int kxr_rail(KxRoads *r, const float *pt, int stride, int n, int closed) {
  if (n < 3) return n;
  if (!r->rail0) { int m = r->nedge + r->nnode; r->rail0 = (int *)malloc(sizeof(int) * (size_t)(m + 1)); for (int i = 0; i < m; i++) r->rail0[i] = -1; }
  int *key = (int *)malloc(sizeof(int) * (size_t)n), out = 0, st = 0; float (*sl)[2] = (float (*)[2])malloc(sizeof(float[2]) * (size_t)n), (*q)[2] = (float (*)[2])malloc(sizeof(float[2]) * (size_t)(n + 4));
  for (int i = 0; i < n; i++) { KxrHit h; float x = pt[i * stride], z = pt[i * stride + 1]; int ok = kxr_query(r, x, z, &h) && h.d < 0; out += !ok; key[i] = !ok ? (i ? key[i - 1] : 0) : h.kind == KXR_JUNCTION ? -1 - h.node : h.edge; sl[i][0] = h.s; sl[i][1] = h.lat; if (!ok && i && key[i] >= 0) { sl[i][0] = sl[i - 1][0]; sl[i][1] = sl[i - 1][1]; } }
  if (closed) while (st < n && key[st] == key[(st + n - 1) % n]) st++; /* zaczyna na granicy, żeby nie ciąć kawałka w środku */
  if (st == n) st = 0;
  int m = 0, cnt = closed ? n : n; float carry[2] = {0, 0}; int has = 0;
  for (int k = 0; k < cnt; k++) {
    int i = (st + k) % n, j = (i + 1) % n, last = k == cnt - 1, cut = last || key[j] != key[i];
    if (!m && has && key[i] < 0) { q[m][0] = carry[0]; q[m++][1] = carry[1]; }
    if (!m && key[i] >= 0) { /* od samego początku odcinka */
      const KxrEdge *E = &r->edge[key[i]]; if (key[j] == key[i] && fabsf(sl[j][0] - sl[i][0]) > 0.01f && (closed || k)) { float up = sl[j][0] > sl[i][0] ? 1.0f : -1.0f, s = up > 0 ? E->ta : E->len - E->tb, g = (sl[j][1] - sl[i][1]) / (sl[j][0] - sl[i][0]); if ((sl[i][0] - s) * up > 0.004f && (sl[i][0] - s) * up < 1.5f) { q[m][0] = s; q[m++][1] = sl[i][1] + (s - sl[i][0]) * g; } }
    }
    if (key[i] >= 0) { q[m][0] = sl[i][0]; q[m++][1] = sl[i][1]; } else { q[m][0] = pt[i * stride]; q[m++][1] = pt[i * stride + 1]; }
    if (!cut) continue;
    has = 0;
    if (key[i] >= 0 && m > 1) { /* do samego końca; skrzyżowanie zaczyna się w tym samym punkcie */
      const KxrEdge *E = &r->edge[key[i]]; float g0 = q[m - 1][0] - q[m - 2][0], up = g0 > 0 ? 1.0f : -1.0f, s = up > 0 ? E->len - E->tb : E->ta; if (fabsf(g0) > 0.01f && (s - q[m - 1][0]) * up > 0.004f && (s - q[m - 1][0]) * up < 1.5f && (closed || !last)) { q[m][0] = s; q[m][1] = q[m - 1][1] + (s - q[m - 1][0]) * (q[m - 1][1] - q[m - 2][1]) / g0; m++; }
      float x, z, dx, dz; kxr_pt(r, key[i], q[m - 1][0], &x, &z, &dx, &dz); carry[0] = x - dz * q[m - 1][1]; carry[1] = z + dx * q[m - 1][1]; has = 1;
    } else if (key[i] < 0 && !last && key[j] >= 0) { /* skrzyżowanie kończy się tam, gdzie zaczyna odcinek */
      int e = key[j], jj = (j + 1) % n; const KxrEdge *E = &r->edge[e]; if (key[jj] == e && fabsf(sl[jj][0] - sl[j][0]) > 0.01f) { float up = sl[jj][0] > sl[j][0] ? 1.0f : -1.0f, s = up > 0 ? E->ta : E->len - E->tb, l = sl[j][1] + (s - sl[j][0]) * (sl[jj][1] - sl[j][1]) / (sl[jj][0] - sl[j][0]), x, z, dx, dz; if (fabsf(s - sl[j][0]) < 1.5f) { kxr_pt(r, e, s, &x, &z, &dx, &dz); q[m][0] = x - dz * l; q[m++][1] = z + dx * l; } }
    }
    rail_put(r, key[i], (const float (*)[2])q, m); m = 0;
  }
  if (closed && r->nrail && key[(st + n - 1) % n] < 0) { /* ostatnie skrzyżowanie styka się z pierwszym odcinkiem */
    int e = key[st], jj = (st + 1) % n; struct KxrRail *R = &r->rail[r->nrail - 1]; if (e >= 0 && key[jj] == e && fabsf(sl[jj][0] - sl[st][0]) > 0.01f) { const KxrEdge *E = &r->edge[e]; float up = sl[jj][0] > sl[st][0] ? 1.0f : -1.0f, s = up > 0 ? E->ta : E->len - E->tb, l = sl[st][1], x, z, dx, dz; if (fabsf(s - sl[st][0]) < 1.5f) { kxr_pt(r, e, s, &x, &z, &dx, &dz); R->p = (float (*)[2])realloc(R->p, sizeof(float[2]) * (size_t)(R->n + 1)); R->p[R->n][0] = x - dz * l; R->p[R->n++][1] = z + dx * l; } }
  }
  free(key); free(sl); free(q); return out;
}
static float rail_lat(const struct KxrRail *R, float s, int *i, float *g) { while (*i < R->n - 2 && R->p[*i + 1][0] < s) (*i)++; const float *a = R->p[*i], *b = R->p[*i + 1]; float d = b[0] - a[0]; *g = d > 1e-5f ? (b[1] - a[1]) / d : 0; float t = d > 1e-5f ? (s - a[0]) / d : 0; t = t < 0 ? 0 : t > 1 ? 1 : t; return a[1] + (b[1] - a[1]) * t; }
static V3 rail_w(const Fr *f, float g) { V3 d = v3norm(v3(f->dx - f->dz * g, 0, f->dz + f->dx * g)); return v3(-d.z, 0, d.x); }
static void rail_edge(Em *m) { /* cięcia tam, gdzie siatka jezdni, a na łuku gęściej, z wysokością po cięciwie */
  const KxrEdge *E = &m->r->edge[m->e]; const KxrProf *p = PR(m->r, m->e); float cu = p->curb ? KXR_CURB : 0, t0 = E->ta, t1 = E->len - E->tb; int n = cuts(t1 - t0), step = m->lod ? 2 : 1, own = 0;
  for (int k = m->r->rail0[m->e]; k >= 0; k = m->r->rail[k].next) {
    const struct KxrRail *R = &m->r->rail[k]; int ia = 0, ib = 0; float up = 0.0008f * (k & 3);
    for (int i = 0; i < n; i += step) {
      if (i % 4 == 0) own = owned(m, t0, t1, n, i);
      if (!own) continue;
      float s0 = t0 + (t1 - t0) * i / n, s1 = t0 + (t1 - t0) * (i + step < n ? i + step : n) / n, a = fmaxf(s0, R->p[0][0]), b = fminf(s1, R->p[R->n - 1][0]); if (b - a < 0.01f) continue;
      float g0, g1, l0 = rail_lat(R, a, &ia, &g0); ib = ia; float l1 = rail_lat(R, b, &ib, &g1), kr = fabsf(g1 - g0); int c = kr < 0.02f ? 1 : kr < 0.3f ? 2 : 4; if (m->lod && c > 2) c = 2; int q0 = ia; V3 P = {0, 0, 0}, W = {0, 0, 0};
      for (int j = 0; j <= c; j++) {
        float s = a + (b - a) * j / c, g, l = rail_lat(R, s, &q0, &g), t = (s - s0) / (s1 - s0); Fr f = frame(m, s); V3 q = v3(f.x - f.dz * l, 0, f.z + f.dx * l), w = rail_w(&f, g);
        q.y = (kxr_y(m->r, m->e, s0, l) * (1 - t) + kxr_y(m->r, m->e, s1, l) * t) - cu; if (j) track(m->o, m->st, P, q, W, w, a + (b - a) * (j - 1) / c, s, m->lod, up, NULL, 0); P = q; W = w;
      }
      (void)l0; (void)l1;
    }
  }
}
static void rail_node(const KxRoads *r, MB *o, int node, const KxrStyle *st, int lod, float cu) {
  if (!r->rail0) return;
  for (int k = r->rail0[r->nedge + node]; k >= 0; k = r->rail[k].next) {
    const struct KxrRail *R = &r->rail[k]; int i = 0; float up = (lod ? 0.010f : 0.004f) + 0.0008f * (k & 3), s = 0; V3 P = v3(R->p[0][0], 0, R->p[0][1]), W = {0, 0, 0};
    for (int j = 0; j < R->n; j++) { int a = j ? j - 1 : 0, b = j + 1 < R->n ? j + 1 : j; V3 d = v3norm(v3(R->p[b][0] - R->p[a][0], 0, R->p[b][1] - R->p[a][1])), w = v3(-d.z, 0, d.x), q = v3(R->p[j][0], 0, R->p[j][1]); if (!j) { P.y = node_y(r, P.x, P.z, cu); W = w; continue; }
      float L = hypotf(q.x - P.x, q.z - P.z); if (j + 1 < R->n && L < (lod ? 1.9f : 0.95f)) continue; /* rzadziej niż punkty osi */
      if (L < 0.004f) continue;
      q.y = node_y(r, q.x, q.z, cu); track(o, st, P, q, W, w, s, s + L, lod, up, r, cu); s += L; P = q; W = w; i++; }
    (void)i;
  }
}

static void tri(MB *o, V3 a, V3 b, V3 c, float us);
/* ---------------------------------------------------------------- zużycie: łaty, pęknięcia, studzienki, kratki, olej, ślady hamowania */
static uint32_t rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static float rf(uint32_t *s, float a, float b) { return a + (b - a) * (float)(rnd(s) & 0xFFFF) / 65535.0f; }
typedef struct { const Em *m; const KxRoads *r; MB *o; const KxrStyle *st; float nx, nz, cu; uint32_t c; } Wr; /* m == NULL: skrzyżowanie, współrzędne od jego środka */
static V3 wp(const Wr *w, float a, float b, float up) { /* a: w poprzek, b: wzdłuż */
  if (w->m) { Fr f = frame(w->m, b); return at(w->m, &f, a, up - w->cu); }
  return v3(w->nx + a, node_y(w->r, w->nx + a, w->nz + b, w->cu) + up + 0.003f, w->nz + b);
}
static uint32_t wc(const Wr *w, float a) { return w->m ? shade(w->m, a) : w->c; }
static void wquad(const Wr *w, float a0, float a1, float b0, float b1, float up, float k, float off, int layer, uint32_t flat) { /* prostokąt w nawierzchni, krojony co 2 jednostki, żeby leżał na nierównościach */
  int n = (int)ceilf((b1 - b0) / (w->m ? 2.0f : 1.0f)); if (n < 1) n = 1; float us = w->st->uroad;
  for (int i = 0; i < n; i++) {
    float s0 = b0 + (b1 - b0) * i / n, s1 = b0 + (b1 - b0) * (i + 1) / n;
    mb_paint(flat ? flat : mulc(wc(w, (a0 + a1) * 0.5f), k), layer);
    V3 p = wp(w, a0, s0, up), q = wp(w, a1, s0, up), t = wp(w, a1, s1, up), u = wp(w, a0, s1, up);
    if (w->m) mb_quad(w->o, p, q, t, u, (a0 + off) * us, -(s1 + off) * us, (a1 + off) * us, -(s0 + off) * us);
    else mb_quad(w->o, u, t, q, p, (a0 + off) * us, (s0 + off) * us, (a1 + off) * us, (s1 + off) * us);
  }
}
static void wstroke(const Wr *w, float a0, float b0, float a1, float b1, float hw, float up, uint32_t c) { /* cienka kreska: pęknięcie albo spoina ze smoły */
  float da = a1 - a0, db = b1 - b0, l = hypotf(da, db) + 1e-6f, na = -db / l * hw, nb = da / l * hw;
  mb_paint(c, w->st->road); P_.uvs = w->st->uroad; mb_quad_world(w->o, wp(w, a0 + na, b0 + nb, up), wp(w, a0 - na, b0 - nb, up), wp(w, a1 - na, b1 - nb, up), wp(w, a1 + na, b1 + nb, up));
}
static void wpatch(const Wr *w, uint32_t *s, float a, float b, float ra, float rb) {
  float k = rf(s, 0.60f, 0.86f); uint32_t tar = 0xFF3A3836;
  wquad(w, a - ra, a + ra, b - rb, b + rb, 0.004f, k, rf(s, 3, 17), w->st->road, 0);
  if (w->m && w->m->lod) return;
  float t = 0.014f; wstroke(w, a - ra, b - rb, a + ra, b - rb, t, 0.0052f, tar); wstroke(w, a + ra, b + rb, a - ra, b + rb, t, 0.0052f, tar);
  for (float q = b - rb; q < b + rb - 0.01f; q += 2) { float e = fminf(q + 2, b + rb); wstroke(w, a - ra, e, a - ra, q, t, 0.0052f, tar); wstroke(w, a + ra, q, a + ra, e, t, 0.0052f, tar); }
}
static void wcrack(const Wr *w, uint32_t *s, float a, float b, float ang, float len) {
  int tar = rnd(s) % 3 == 0, n = (int)(len / 0.28f) + 1; float hw = tar ? 0.02f : 0.008f;
  for (int i = 0; i < n; i++) { float g = ang + rf(s, -0.75f, 0.75f), l = rf(s, 0.18f, 0.36f), a1 = a + cosf(g) * l, b1 = b + sinf(g) * l; wstroke(w, a, b, a1, b1, hw * (1 - 0.5f * i / n), 0.0046f, tar ? 0xFF343230 : 0xFF504C48); a = a1; b = b1; }
}
static void wblob(const Wr *w, uint32_t *s, float a, float b, float ra, float rb, float k) { /* plama oleju: środek ciemny, brzeg gaśnie w barwę jezdni */
  float us = w->st->uroad, r0 = rf(s, 0, 6), pr[10]; for (int i = 0; i < 10; i++) pr[i] = rf(s, 0.7f, 1.1f);
  for (int i = 0; i < 10; i++) {
    float g0 = 2 * PIF * i / 10 + r0, g1 = 2 * PIF * (i + 1) / 10 + r0, x0 = a + cosf(g0) * ra * pr[i], y0 = b + sinf(g0) * rb * pr[i], x1 = a + cosf(g1) * ra * pr[(i + 1) % 10], y1 = b + sinf(g1) * rb * pr[(i + 1) % 10];
    V3 c = wp(w, a, b, 0.006f), p = wp(w, x0, y0, 0.006f), q = wp(w, x1, y1, 0.006f); float sg = w->m ? -1 : 1, uc[2] = {a * us, sg * b * us}, up[2] = {x0 * us, sg * y0 * us}, uq[2] = {x1 * us, sg * y1 * us};
    if (!w->m) { uc[0] = c.x * us; uc[1] = c.z * us; up[0] = p.x * us; up[1] = p.z * us; uq[0] = q.x * us; uq[1] = q.z * us; }
    V3 nn = v3cross(v3sub(p, c), v3sub(q, c)); int fl = nn.y < 0, n = w->o->n;
    mb_paint(mulc(wc(w, a), k), w->st->road); if (fl) mb_tri(w->o, c, q, p, uc, uq, up); else mb_tri(w->o, c, p, q, uc, up, uq);
    if (w->o->n >= n + 3) { col(w->o->v + n + 1, wc(w, fl ? x1 : x0)); col(w->o->v + n + 2, wc(w, fl ? x0 : x1)); }
  }
}
static void wmanhole(const Wr *w, float a, float b, float rad) {
  for (int ring = 0; ring < 2; ring++) { float R = ring ? rad : rad * 1.22f, up = 0.0066f + ring * 0.0012f; mb_paint(ring ? 0xFFA08C78 : 0xFF4A4642, w->st->road);
    V3 c = wp(w, a, b, up); for (int i = 0; i < 12; i++) { float g0 = 2 * PIF * i / 12, g1 = 2 * PIF * (i + 1) / 12; tri(w->o, c, wp(w, a + cosf(g0) * R, b + sinf(g0) * R, up), wp(w, a + cosf(g1) * R, b + sinf(g1) * R, up), 2); } }
  for (int i = -2; i <= 2; i++) { float d = i * rad * 0.34f, h = sqrtf(fmaxf(0, rad * rad * 0.74f - d * d)); wstroke(w, a + d, b - h, a + d, b + h, 0.008f, 0.0088f, 0xFF4A443E); if (i) wstroke(w, a - h, b + d, a + h, b + d, 0.008f, 0.0088f, 0xFF4A443E); }
}
static void wdrain(const Wr *w, float a, float b) { /* kratka ściekowa przy krawężniku */
  wquad(w, a - 0.10f, a + 0.10f, b - 0.19f, b + 0.19f, 0.0066f, 1, 0, w->st->road, 0xFF1C1A18);
  for (int i = 0; i <= 6; i++) wstroke(w, a - 0.10f, b - 0.18f + i * 0.06f, a + 0.10f, b - 0.18f + i * 0.06f, 0.011f, 0.0082f, 0xFFA89888);
}
static void wear_edge(const Em *m) {
  const KxRoads *r = m->r; const KxrEdge *E = &r->edge[m->e]; const KxrProf *p = PR(r, m->e); const KxrStyle *st = m->st;
  float t0 = E->ta + 0.4f, t1 = E->len - E->tb - 0.4f, h = kxr_half(p) - 0.24f; if (t1 - t0 < 4 || !st->detail || !p->lanes) return;
  Wr w = {m, r, m->o, st, 0, 0, p->curb ? KXR_CURB : 0, st->croad}; float cell = 7; int n = (int)((t1 - t0) / cell); if (n < 1) n = 1; cell = (t1 - t0) / n; float D = st->detail / 255.0f, tr = st->tram ? kxr_tram_off(r, m->e) + 0.55f : 0;
  for (int i = 0; i < n; i++) {
    uint32_t s = (uint32_t)(m->e * 7919 + i * 104729 + 12345) | 1; for (int k = 0; k < 4; k++) rnd(&s);
    float b0 = t0 + cell * i, bm = b0 + cell * 0.5f; Fr f = frame(m, bm); if (!inside(m, f.x, f.z)) continue;
    int mk = st->setts != st->road; /* w bruku nie ma łat ze smoły, tylko olej i studzienki */
    for (int q = 0; q < 2; q++) if (mk && rf(&s, 0, 1) < 0.42f * D) {
      float ra = rf(&s, 0.25f, 0.95f), rb = rf(&s, 0.35f, rnd(&s) % 4 ? 1.2f : 3.0f), a = rf(&s, tr + ra, h - ra) * (rnd(&s) & 1 ? 1 : -1), b = rf(&s, b0 + rb, b0 + cell - rb); if (tr + ra * 2 > h) continue; if (!st->tram && p->med <= 0 && fabsf(a) < ra + 0.12f) a += a < 0 ? -ra : ra;
      if (fabsf(a) + ra > h) continue; wpatch(&w, &s, a, b, ra, rb);
    }
    if (m->lod) continue;
    if (mk) for (int q = 0; q < 2; q++) if (rf(&s, 0, 1) < 0.5f * D) { int dl = rnd(&s) & 1; float a = rf(&s, tr + 0.3f, h - 0.9f) * (rnd(&s) & 1 ? 1 : -1); if (h - 0.9f < tr + 0.3f) break; wcrack(&w, &s, a, rf(&s, b0 + 1, b0 + cell - 2.2f), dl ? PIF * 0.5f : (a > 0 ? 0.2f : PIF - 0.2f), dl ? rf(&s, 1.0f, 2.2f) : rf(&s, 0.5f, 0.8f)); }
    if (rnd(&s) % 4 == 0) { float a = (tr > 0 ? (tr + h) * 0.5f : p->med * 0.5f + p->lane * 0.5f) * (rnd(&s) & 1 ? 1 : -1); wmanhole(&w, a, bm + rf(&s, -2, 2), 0.17f); }
    if (p->curb && i % 4 == 2) for (int sd = -1; sd <= 1; sd += 2) wdrain(&w, sd * (h + 0.10f), bm);
    for (int q = 0; q < 2; q++) if (rf(&s, 0, 1) < 0.5f * D) { int pk = p->park > 0 && rnd(&s) % 3; float c = pk ? h - p->park * 0.45f : p->med * 0.5f + p->lane * (0.5f + (p->lanes > 1 ? rnd(&s) % p->lanes : 0)), a = c * (rnd(&s) & 1 ? 1 : -1), rb = rf(&s, 0.18f, 0.6f); if (fabsf(a) < tr) continue; wblob(&w, &s, a, rf(&s, b0 + 0.7f, b0 + cell - 0.7f), rf(&s, 0.14f, 0.34f), rb, rf(&s, 0.42f, 0.66f)); }
  }
  if (m->lod) return;
  for (int k = 0; k < 2; k++) if (p->walk > 0 && r->node[k ? E->b : E->a].deg > 2) { /* przed linią zatrzymania: krople oleju pod stojącymi autami i ślady opon */
    float s0 = k ? t1 - CROSSW - 0.8f : t0 + CROSSW + 0.8f, d = k ? -1 : 1; if (t1 - t0 < CROSSW * 2 + 8) continue; Fr f = frame(m, s0 + d * 2); if (!inside(m, f.x, f.z)) continue;
    uint32_t s = (uint32_t)(m->e * 31337 + k * 77 + 5) | 1; for (int q = 0; q < 4; q++) rnd(&s);
    for (int q = 0; q < p->lanes; q++) { float a = (k ? 1 : -1) * (p->med * 0.5f + p->lane * (q + 0.5f)); if (fabsf(a) < tr) continue; wblob(&w, &s, a, s0 + d * rf(&s, 1.0f, 1.5f), 0.24f, rf(&s, 0.8f, 1.3f), 0.55f);
      if (rnd(&s) % 3 == 0) for (int o = -1; o <= 1; o += 2) { float x = a + o * 0.36f, l = rf(&s, 2.0f, 3.6f); wquad(&w, x - 0.055f, x + 0.055f, d > 0 ? s0 : s0 - l, d > 0 ? s0 + l : s0, 0.0058f, 0.72f, 0, st->road, 0); } }
  }
}
static void wear_node(const KxRoads *r, MB *o, const KxrNode *N, const KxrStyle *st, const KxrStyle *arm, int lod, float limit) { /* limit: jak daleko od środka sięga nawierzchnia głównej ulicy */
  float R = 1e9f; for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; R = fminf(R, a->end ? r->edge[a->e].tb : r->edge[a->e].ta); } R = fminf(R, fminf(12, limit));
  int nt = 0; for (int i = 0; i < N->deg; i++) nt += arm[i].tram;
  if (!st->detail || N->deg < 3 || R < 2.2f) return;
  float cu = 0; for (int i = 0; i < N->deg; i++) cu += PR(r, r->arm[N->c0 + i].e)->curb ? KXR_CURB : 0; cu /= N->deg;
  Wr w = {NULL, r, o, st, N->x, N->z, cu, mulc(st->croad, 1 - st->wear / 255.0f * 0.07f)}; uint32_t s = (uint32_t)((int)(N->x * 16) * 73856093 ^ (int)(N->z * 16) * 19349663) | 1; for (int k = 0; k < 5; k++) rnd(&s);
  float D = st->detail / 255.0f, q = R * 0.62f; int mk = st->setts != st->road;
  if (mk) for (int k = 0; k < (R > 6 ? 4 : 2); k++) if (rf(&s, 0, 1) < 0.75f * D) { float ra = rf(&s, 0.4f, 1.3f), rb = rf(&s, 0.4f, 1.6f), a = rf(&s, -q, q), b = rf(&s, -q, q); if (nt) { if (fabsf(a) < 2.6f) a += a < 0 ? -2.6f : 2.6f; if (fabsf(b) < 2.8f) b += b < 0 ? -2.8f : 2.8f; if (fabsf(a) > R * 0.72f || fabsf(b) > R * 0.72f) continue; } if (hypotf(fabsf(a) + ra, fabsf(b) + rb) > limit) continue; wpatch(&w, &s, a, b, ra, rb); }
  if (lod) return;
  if (mk) for (int k = 0; k < (nt ? 0 : R > 6 ? 5 : 2); k++) wcrack(&w, &s, rf(&s, -q, q), rf(&s, -q, q), rf(&s, 0, 6.28f), rf(&s, 0.8f, 2.4f));
  if (!nt) wblob(&w, &s, rf(&s, -0.6f, 0.6f), rf(&s, -0.6f, 0.6f), R * 0.36f, R * 0.36f, 0.86f); /* środek wytarty i zaoliwiony przez skręcające auta */
  for (int k = 0; k < (nt ? 0 : R > 6 ? 5 : 2); k++) wblob(&w, &s, rf(&s, -q, q), rf(&s, -q, q), rf(&s, 0.15f, 0.4f), rf(&s, 0.15f, 0.5f), rf(&s, 0.5f, 0.7f));
  float ma = R * 0.38f * (rnd(&s) & 1 ? 1 : -1), mb = R * 0.42f * (rnd(&s) & 1 ? 1 : -1); wmanhole(&w, ma, mb, 0.19f); if (R > 6) wmanhole(&w, -ma * 1.2f, mb * 0.5f, 0.15f);
}
/* narożnik: punkty krawężnika (in) i zewnętrznej krawędzi chodnika (ou), od ramienia i do następnego; cu = obniżenie jezdni */
typedef struct { float x, z, y, cu; int fix; } JP;
static JP jp(const KxRoads *r, float x, float z, float cu) { return (JP){x, z, r->h(r->ctx, x, z), cu, 0}; }
static JP jc(const KxRoads *r, const KxrNode *N, float x, float z) { return jp(r, x, z, node_cu(r, N, x, z)); }
static JP arm_pt(const KxRoads *r, const KxrArm *a, float side, int outer) { /* side: +1 = prawa strona patrząc od skrzyżowania */
  const KxrEdge *E = &r->edge[a->e]; const KxrProf *p = &r->prof[E->prof];
  float s = a->end ? E->len - E->tb : E->ta, x, z, dx, dz, l = (outer ? kxr_full(p) : kxr_half(p)) * side * (a->end ? -1 : 1);
  kxr_pt(r, a->e, s, &x, &z, &dx, &dz);
  return (JP){x - dz * l, z + dx * l, kxr_y(r, a->e, s, l), p->curb ? KXR_CURB : 0, 1};
}
static int corner_pts(const KxRoads *r, const KxrNode *N, int i, int seg, JP *in, JP *ou) {
  const KxrArm *a = &r->arm[N->c0 + i], *b = &r->arm[N->c0 + (i + 1) % N->deg];
  JP p0 = arm_pt(r, a, 1, 0), p1 = arm_pt(r, b, -1, 0), q0 = arm_pt(r, a, 1, 1), q1 = arm_pt(r, b, -1, 1);
  int n = 0;
  in[n] = p0; ou[n++] = q0;
  if (a->kind == 1) {
    float a0 = atan2f(a->tz - a->oz, a->tx - a->ox), a1 = atan2f(a->t2z - a->oz, a->t2x - a->ox), d = a1 - a0;
    while (d > PIF) d -= 2 * PIF;
    while (d < -PIF) d += 2 * PIF;
    for (int k = 0; k <= seg; k++) { float t = (float)k / seg, g = a0 + d * t; in[n] = jc(r, N, a->ox + cosf(g) * a->r, a->oz + sinf(g) * a->r); ou[n] = jp(r, a->qx, a->qz, 0); n++; }
  } else if (a->kind == 2) {
    for (int k = 1; k < seg; k++) { float t = (float)k / seg, u = 1 - t, A = u * u, B = 2 * u * t, C = t * t;
      in[n] = jc(r, N, p0.x * A + a->x * B + p1.x * C, p0.z * A + a->z * B + p1.z * C); ou[n] = jp(r, q0.x * A + a->qx * B + q1.x * C, q0.z * A + a->qz * B + q1.z * C, 0); n++; }
  } else if (a->kind == 3) {
    float rx = -a->uz, rz = a->ux, hi = kxr_half(PR(r, a->e)), fi = kxr_full(PR(r, a->e));
    for (int k = 1; k < seg * 2; k++) { float g = PIF * k / (seg * 2), c = cosf(g), s = sinf(g);
      in[n] = jc(r, N, N->x + (rx * c - a->ux * s) * hi, N->z + (rz * c - a->uz * s) * hi); ou[n] = jp(r, N->x + (rx * c - a->ux * s) * fi, N->z + (rz * c - a->uz * s) * fi, 0); n++; }
  } else { /* na wprost: brzegi schodzą się krzywą, styczną do obu ramion */
    float wide = fmaxf(fabsf(kxr_half(PR(r, a->e)) - kxr_half(PR(r, b->e))), fabsf(kxr_full(PR(r, a->e)) - kxr_full(PR(r, b->e)))); int m = wide > 0.05f ? seg * 2 : 3;
    const JP *f[2] = {&p0, &q0}, *g[2] = {&p1, &q1};
    for (int k = 1; k < m; k++) { float t = (float)k / m, u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t;
      for (int q = 0; q < 2; q++) { float w = hypotf(g[q]->x - f[q]->x, g[q]->z - f[q]->z) * 0.4f, x = f[q]->x * (A + B) - a->ux * w * B + g[q]->x * (C + D) - b->ux * w * C, z = f[q]->z * (A + B) - a->uz * w * B + g[q]->z * (C + D) - b->uz * w * C; if (q) ou[n] = jp(r, x, z, 0); else in[n] = jc(r, N, x, z); }
      n++; }
  }
  in[n] = p1; ou[n++] = q1;
  return n;
}
static void rings(KxRoads *r) { /* obrys skrzyżowań z tych samych punktów, z których powstaje ich siatka */
  JP in[40], ou[40]; int cap = r->narm * 9 + 64, n = 0; free(r->jin); free(r->jou); free(r->jrad);
  r->jin = (KxrPt *)malloc(sizeof(KxrPt) * (size_t)cap); r->jou = (KxrPt *)malloc(sizeof(KxrPt) * (size_t)cap); r->jrad = (float *)calloc((size_t)r->nnode + 1, sizeof(float));
  for (int q = 0; q < r->nnode; q++) { const KxrNode *N = &r->node[q]; for (int i = 0; i < N->deg; i++) {
    int k = corner_pts(r, N, i, 6, in, ou); KxrArm *a = &r->arm[N->c0 + i]; a->p0 = n; a->pn = k;
    if (n + k > cap) { cap = (n + k) * 2; r->jin = (KxrPt *)realloc(r->jin, sizeof(KxrPt) * (size_t)cap); r->jou = (KxrPt *)realloc(r->jou, sizeof(KxrPt) * (size_t)cap); }
    for (int j = 0; j < k; j++) { r->jin[n] = (KxrPt){in[j].x, in[j].z}; r->jou[n++] = (KxrPt){ou[j].x, ou[j].z}; r->jrad[q] = fmaxf(r->jrad[q], fmaxf(hypotf(in[j].x - N->x, in[j].z - N->z), hypotf(ou[j].x - N->x, ou[j].z - N->z))); } } }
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
/* wlot bocznej ulicy z innej nawierzchni: jej bruk dochodzi do krawędzi głównej jezdni i dopiero tam się kończy */
typedef struct { V3 o; float ux, uz, s0, us, sg; } MU; /* układ ramienia: ta sama faktura i kierunek, co na odcinku */
static void mu_uv(const MU *m, V3 p, float *uv) { float w = (p.x - m->o.x) * m->ux + (p.z - m->o.z) * m->uz, l = (p.z - m->o.z) * m->ux - (p.x - m->o.x) * m->uz; uv[0] = l * m->sg * m->us; uv[1] = -(m->s0 + w * m->sg) * m->us; }
static void nm_add(V3 a, V3 b, V3 c) { if (NM.n < 1600) { NM.v[NM.n][0] = a; NM.v[NM.n][1] = b; NM.v[NM.n++][2] = c; } }
static void mu_tri(MB *o, const MU *m, V3 a, V3 b, V3 c) {
  V3 n = v3cross(v3sub(b, a), v3sub(c, a)); if (n.y < 0) { V3 t = b; b = c; c = t; } if (fabsf(n.y) < 1e-6f) return;
  float ua[2], ub[2], uc[2]; mu_uv(m, a, ua); mu_uv(m, b, ub); mu_uv(m, c, uc); mb_tri(o, a, b, c, ua, ub, uc); nm_add(a, b, c);
}
static float hd2(V3 a, V3 b) { return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z); }
static void zip(MB *o, const MU *m, const V3 *L, int nl, const V3 *Q, int nq) { /* trójkąty między dwiema łamanymi o dowolnej liczbie punktów */
  for (int i = 0, j = 0; i < nl - 1 || j < nq - 1; )
    if (j == nq - 1 || (i < nl - 1 && hd2(L[i + 1], Q[j]) <= hd2(L[i], Q[j + 1]))) { mu_tri(o, m, L[i], L[i + 1], Q[j]); i++; } else { mu_tri(o, m, L[i], Q[j + 1], Q[j]); j++; }
}
static V3 jv(const JP *p) { return v3(p->x, p->y - p->cu, p->z); }
static V3 walk_in(const V3 *L, int n, V3 o, float nx, float nz, float w) { /* pierwszy punkt łamanej w głębi w od prostej przez o */
  for (int i = 1; i < n; i++) { float a = (L[i - 1].x - o.x) * nx + (L[i - 1].z - o.z) * nz, b = (L[i].x - o.x) * nx + (L[i].z - o.z) * nz; if (b >= w) { float t = b - a > 1e-6f ? cl((w - a) / (b - a), 0, 1) : 1; return v3add(L[i - 1], v3mul(v3sub(L[i], L[i - 1]), t)); } }
  return L[n - 1];
}
/* styk dwóch nawierzchni: C od strony skrzyżowania, D w głębi ramienia; twarde dzieli próg z kamienia, sypka wchodzi na twardą miękko */
static void seam(const KxRoads *r, const KxrNode *N, MB *o, const V3 *C, const V3 *D, int n, const KxrStyle *st, const KxrStyle *sa, int lod, int flat) {
  int soft = st->loose || sa->loose; float up = lod ? 0.02f : 0.005f, us = soft ? sa->uroad : 0.8f; V3 c[8], d[8]; (void)flat;
  for (int k = 0; k < n; k++) { c[k] = C[k]; d[k] = D[k]; if (!flat) { c[k].y = node_y(r, c[k].x, c[k].z, node_cu(r, N, c[k].x, c[k].z)); d[k].y = node_y(r, d[k].x, d[k].z, node_cu(r, N, d[k].x, d[k].z)); } c[k].y += up; d[k].y += up; }
  for (int k = 0; k + 1 < n; k++) {
    mb_paint(soft ? sa->croad : st->ccurb, soft ? sa->road : st->curb); int v0 = o->n; tri(o, c[k], c[k + 1], d[k + 1], us); tri(o, c[k], d[k + 1], d[k], us);
    if (soft) for (int i = v0; i < o->n; i++) { Vert *v = &o->v[i]; float a = 1e9f, b = 1e9f; for (int q = k; q < k + 2; q++) { a = fminf(a, hypotf(v->p[0] - c[q].x, v->p[2] - c[q].z)); b = fminf(b, hypotf(v->p[0] - d[q].x, v->p[2] - d[q].z)); } v->bone = VB_BLEND; v->bone2 = (uint8_t)st->road; v->w2 = a < b ? 255 : 0; if (a < b) col(v, st->croad); }
  }
}
static void node_line(const KxRoads *r, const KxrNode *N, MB *o, const KxrStyle *st, const V3 *p, int n, float hw, uint32_t c, float on, float off, int lod) { /* farba przez skrzyżowanie dwóch ramion */
  float L = 0; for (int i = 1; i < n; i++) L += sqrtf(hd2(p[i], p[i - 1])); if (L < 0.3f) return; float P = 2, s = 0; if (off > 0) { int k = (int)(L / (on + off) + 0.5f); P = L / (k < 1 ? 1 : k); }
  for (int i = 1; i < n; i++) { V3 a = p[i - 1], b = p[i], d = v3sub(b, a); d.y = 0; float l = sqrtf(hd2(a, b)), y = lod ? 0.03f : 0.008f, ua[2] = {0, s}, ub[2] = {0, s + l}; if (l < 1e-4f) continue; d = v3mul(d, 1 / l); a.y = node_y(r, a.x, a.z, node_cu(r, N, a.x, a.z)) + y; b.y = node_y(r, b.x, b.z, node_cu(r, N, b.x, b.z)) + y;
    mb_line(o, a, b, v3(-d.z, 0, d.x), hw, ua, ub, st->uroad, st->road, st->croad, st->croad, 0, P, off > 0 ? on / (on + off) : 1, off > 0 ? off * 0.5f / (on + off) : 0, zolta(c)); s += l; }
}
static void node_emit(const KxRoads *r, MB *o, int n, int lod, KxrStyleFn style, void *ctx) {
  const KxrNode *N = &r->node[n]; int deg = N->deg;
  if (!deg || deg > 16) return;
  int best = 0; float bw = -1; KxrStyle sa[16];
  for (int i = 0; i < deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; const KxrProf *p = PR(r, a->e); float w = kxr_full(p) + (p->walk > 0) * 2; memset(&sa[i], 0, sizeof sa[i]); style(ctx, r, a->e, &sa[i]); sa[i].tram = (uint8_t)kxr_has_rail(r, a->e); if (w > bw) { bw = w; best = i; } }
  KxrStyle st = sa[best]; int seg = lod == 0 ? 6 : lod == 1 ? 3 : 2;
  static JP in[16][40], ou[16][40]; JP ring[640]; int nr = 0, cnt[16], ia[16], ib[16], other[16], mouth[16]; /* ia, ib: skąd na narożniku przed ramieniem i za nim zaczyna się jego wlot */
  for (int i = 0; i < deg; i++) { cnt[i] = corner_pts(r, N, i, seg, in[i], ou[i]); other[i] = lod < 2 && (sa[i].road != st.road || sa[i].croad != st.croad); }
  for (int i = 0; i < deg; i++) { int h = (i + deg - 1) % deg, j = (i + 1) % deg; const KxrArm *a = &r->arm[N->c0 + i];
    mouth[i] = other[i] && deg > 2 && a->kind == 1 && r->arm[N->c0 + h].kind == 1; if (!mouth[i]) continue;
    float bl = 1e9f; ia[i] = 1; ib[i] = 1; /* najbliżej środka wzdłuż ramienia: tam kończy się krawędź głównej */
    for (int k = 1; k <= seg; k++) { float d = (in[h][k].x - N->x) * a->ux + (in[h][k].z - N->z) * a->uz; if (d < bl - 0.01f) { bl = d; ia[i] = k; } }
    bl = 1e9f; for (int k = seg + 1; k >= 2; k--) { float d = (in[i][k].x - N->x) * a->ux + (in[i][k].z - N->z) * a->uz; if (d < bl - 0.01f) { bl = d; ib[i] = k; } }
    if (other[h]) { int m = 1 + seg / 2; if (ia[i] < m) ia[i] = m; }
    if (other[j]) { int m = 1 + seg / 2; if (ib[i] > m) ib[i] = m; } }
  float cu = 0, dych = 1e9f; for (int i = 0; i < deg; i++) cu += PR(r, r->arm[N->c0 + i].e)->curb ? KXR_CURB : 0; cu /= deg;
  NM.n = 0;
  for (int i = 0; i < deg; i++) { /* chodniki i krawężniki narożników */
    int k = cnt[i], j1 = (i + 1) % deg; const KxrProf *p = PR(r, r->arm[N->c0 + i].e), *q = PR(r, r->arm[N->c0 + j1].e); int wp_ = p->walk > 0, wq = q->walk > 0; float dy = lod == 2 ? 0.05f : 0;
    for (int j = 0; j + 1 < k; j++) {
      int walk = wp_ == wq ? wp_ : j * 2 < k - 1 ? wp_ : wq; const KxrStyle *sw = wp_ == wq ? (wp_ == (PR(r, r->arm[N->c0 + best].e)->walk > 0) ? &st : &sa[i]) : j * 2 < k - 1 ? &sa[i] : &sa[j1];
      const JP *A = &in[i][j], *B = A + 1, *C = &ou[i][j], *D = C + 1;
      V3 i0 = v3(A->x, A->y + dy, A->z), i1 = v3(B->x, B->y + dy, B->z), o0 = v3(C->x, C->y + dy, C->z), o1 = v3(D->x, D->y + dy, D->z);
      if (lod < 2) { /* krawężnik */
        float c0 = A->cu, c1 = B->cu, L = hypotf(i1.x - i0.x, i1.z - i0.z);
        if (L > 0.01f && (c0 > 0 || c1 > 0)) {
          V3 l0 = i0, l1 = i1; l0.y -= c0; l1.y -= c1;
          mb_paint(mulc(st.ccurb, 0.86f), st.curb); mb_quad(o, l0, l1, i1, i0, 0, 0, L * 0.8f, 0.1f);
          if (!lod && walk) {
          V3 d0 = v3(o0.x - i0.x, 0, o0.z - i0.z), d1 = v3(o1.x - i1.x, 0, o1.z - i1.z);
          float m0 = hypotf(d0.x, d0.z) + 1e-6f, m1 = hypotf(d1.x, d1.z) + 1e-6f, cw0 = fminf(0.12f, m0 * 0.5f), cw1 = fminf(0.12f, m1 * 0.5f);
          V3 k0 = v3(i0.x + d0.x / m0 * cw0, i0.y, i0.z + d0.z / m0 * cw0), k1 = v3(i1.x + d1.x / m1 * cw1, i1.y, i1.z + d1.z / m1 * cw1);
          mb_paint(st.ccurb, st.curb); tri(o, i0, i1, k1, 0.8f); tri(o, i0, k1, k0, 0.8f);
          i0 = k0; i1 = k1; }
        }
      }
      if (lod < 2 || walk) { mb_paint(sw->cwalk, sw->walk); tri(o, i0, i1, o1, sw->uwalk); tri(o, i0, o1, o0, sw->uwalk); }
      if (hypotf(o1.x - o0.x, o1.z - o0.z) > 0.02f && lod < 2) { /* brzeg pod grunt */
        V3 l0 = o0, l1 = o1; l0.y -= 0.5f; l1.y -= 0.5f; mb_paint(mulc(sw->cwalk, 0.8f), sw->walk); mb_quad(o, l0, l1, o1, o0, 0, 0, 1, 0.3f);
      }
    }
  }
  for (int i = 0; i < deg; i++) { /* obrys jezdni w barwie głównej ulicy, a wloty osobno; na końcu ramienia te same punkty w poprzek co na odcinku, inaczej na styku prześwituje tło */
    int j1 = (i + 1) % deg, k0 = mouth[i] ? ib[i] : 0, k1 = mouth[j1] ? ia[j1] : cnt[i] - 1; for (int j = k0; j <= k1 && nr < 600; j++) ring[nr++] = in[i][j];
    if (lod == 2) continue;
    const KxrArm *g = &r->arm[N->c0 + j1]; const KxrEdge *E = &r->edge[g->e]; Em m = {r, o, g->e, lod, 0, 0, 0, 0, &sa[j1]}; float L[24], c2 = PR(r, g->e)->curb ? KXR_CURB : 0; uint32_t C[24]; int kk = shades(&m, L, C), ne = 0; float se = g->end ? E->len - E->tb : E->ta; Fr f = frame(&m, se); V3 en[26];
    en[ne++] = jv(&in[i][cnt[i] - 1]); for (int j = 1; j + 1 < kk; j++) en[ne++] = at(&m, &f, L[g->end ? kk - 1 - j : j], -c2); en[ne++] = jv(&in[j1][0]);
    if (!mouth[j1]) { for (int j = 1; j + 1 < ne && nr < 600; j++) ring[nr++] = (JP){en[j].x, en[j].z, en[j].y + c2, c2, 1};
      if (other[j1]) { Fr h = frame(&m, se + (g->end ? -1 : 1) * (st.loose || sa[j1].loose ? 1.2f : 0.26f)); V3 c[8], d[8]; float hw = kxr_half(PR(r, g->e)); for (int j = 0; j < 7; j++) { float l = hw * (j / 3.0f - 1); c[j] = at(&m, &f, l, -c2); d[j] = at(&m, &h, l, -c2); } seam(r, N, o, c, d, 7, &st, &sa[j1], lod, 1); }
      continue; }
    V3 Lp[40], Rp[40], ch[5], nx[2]; int nl = 0, nq = 0, kr = cnt[j1]; (void)kr;
    for (int j = ia[j1]; j < cnt[i]; j++) Lp[nl++] = jv(&in[i][j]);
    for (int j = ib[j1]; j >= 0; j--) Rp[nq++] = jv(&in[j1][j]);
    ch[0] = Lp[0]; ch[4] = Rp[0]; for (int j = 1; j < 4; j++) { float t = j / 4.0f, x = ch[0].x + (ch[4].x - ch[0].x) * t, z = ch[0].z + (ch[4].z - ch[0].z) * t; JP q = jc(r, N, x, z); ch[j] = jv(&q); if (nr < 600) ring[nr++] = q; }
    MU mu = {v3(N->x, 0, N->z), g->ux, g->uz, g->end ? E->len : 0, sa[j1].uroad, g->end ? -1.0f : 1.0f}; mb_paint(sa[j1].croad, sa[j1].road);
    nx[0] = Lp[1]; nx[1] = Rp[1];
    if (nl > 2 && nq > 2) { zip(o, &mu, ch, 5, nx, 2); zip(o, &mu, Lp + 1, nl - 2, Rp + 1, nq - 2); nx[0] = Lp[nl - 2]; nx[1] = Rp[nq - 2]; zip(o, &mu, nx, 2, en, ne); } else zip(o, &mu, ch, 5, en, ne);
    { float ax = ch[4].x - ch[0].x, az = ch[4].z - ch[0].z; dych = fminf(dych, fabsf((N->x - ch[0].x) * az - (N->z - ch[0].z) * ax) / (hypotf(ax, az) + 1e-6f)); }
  }
  /* jezdnia: dwa pierścienie od środka, żeby siatka szła za terenem */
  float cc = lod == 2 ? -0.05f : node_cu(r, N, N->x, N->z); V3 c = v3(N->x, r->h(r->ctx, N->x, N->z) - cc, N->z);
  uint32_t dk = mulc(st.croad, 1 - st.wear / 255.0f * 0.12f); mb_paint(st.croad, st.road);
  for (int i = 0; i < nr; i++) {
    JP *p = &ring[i], *q = &ring[(i + 1) % nr];
    if (hypotf(p->x - q->x, p->z - q->z) < 0.004f) continue;
    float k0 = lod == 2 ? -0.05f : p->cu, k1 = lod == 2 ? -0.05f : q->cu;
    V3 a = v3(p->x, p->y - k0, p->z), b = v3(q->x, q->y - k1, q->z);
    if (lod == 2) { tri(o, c, a, b, st.uroad); continue; }
    V3 am = v3((a.x + c.x) * 0.5f, 0, (a.z + c.z) * 0.5f), bm = v3((b.x + c.x) * 0.5f, 0, (b.z + c.z) * 0.5f);
    am.y = r->h(r->ctx, am.x, am.z) - node_cu(r, N, am.x, am.z); bm.y = r->h(r->ctx, bm.x, bm.z) - node_cu(r, N, bm.x, bm.z);
    P_.col = dk; tri(o, c, am, bm, st.uroad); P_.col = st.croad; tri(o, am, a, b, st.uroad); tri(o, am, b, bm, st.uroad);
    nm_add(c, am, bm); nm_add(am, a, b); nm_add(am, b, bm);
  }
  if (lod == 2) return;
  for (int j1 = 0; j1 < deg; j1++) if (mouth[j1]) { /* próg na krawędzi głównej */
    int i = (j1 + deg - 1) % deg; const KxrArm *g = &r->arm[N->c0 + j1]; V3 Lp[40], Rp[40], ch[7], d[7]; int nl = 0, nq = 0; for (int j = ia[j1]; j < cnt[i]; j++) Lp[nl++] = jv(&in[i][j]); for (int j = ib[j1]; j >= 0; j--) Rp[nq++] = jv(&in[j1][j]);
    float dx = Rp[0].x - Lp[0].x, dz = Rp[0].z - Lp[0].z, l = hypotf(dx, dz) + 1e-9f, nx = -dz / l, nz = dx / l; if (nx * g->ux + nz * g->uz < 0) { nx = -nx; nz = -nz; }
    float w = st.loose || sa[j1].loose ? 1.2f : 0.26f; V3 a = walk_in(Lp, nl, Lp[0], nx, nz, w), b = walk_in(Rp, nq, Rp[0], nx, nz, w);
    for (int k = 0; k < 7; k++) { float t = k / 6.0f; ch[k] = v3(Lp[0].x + dx * t, 0, Lp[0].z + dz * t); d[k] = v3(a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t); }
    seam(r, N, o, ch, d, 7, &st, &sa[j1], lod, 0);
  }
  for (int i = 0; i < deg; i++) { /* linia brzegowa szosy biegnie dalej po stronie bez wylotu */
    const KxrArm *a = &r->arm[N->c0 + i]; const KxrProf *p = PR(r, a->e), *q = PR(r, r->arm[N->c0 + (i + 1) % deg].e); if ((a->kind != 0 && deg > 2) || p->sh <= 0 || q->sh <= 0 || !p->lanes || !q->lanes || deg < 2) continue;
    V3 e[40]; int k = cnt[i]; for (int j = 0; j < k; j++) { const JP *u = &in[i][j > 0 ? j - 1 : 0], *v = &in[i][j + 1 < k ? j + 1 : k - 1]; float dx = v->x - u->x, dz = v->z - u->z, l = hypotf(dx, dz) + 1e-9f; e[j] = v3(in[i][j].x - dz / l * -0.09f, 0, in[i][j].z + dx / l * -0.09f); if ((e[j].x - N->x) * (e[j].x - N->x) + (e[j].z - N->z) * (e[j].z - N->z) > (in[i][j].x - N->x) * (in[i][j].x - N->x) + (in[i][j].z - N->z) * (in[i][j].z - N->z)) e[j] = v3(in[i][j].x + dz / l * -0.09f, 0, in[i][j].z - dx / l * -0.09f); }
    node_line(r, N, o, &st, e, k, 0.03f, st.cline, 0, 0, lod);
  }
  if (deg == 2) { /* oś przez zakręt albo zmianę szerokości */
    const KxrArm *a = &r->arm[N->c0], *b = a + 1; const KxrProf *p = PR(r, a->e), *q = PR(r, b->e);
    if (p->paint && q->paint && p->med <= 0 && q->med <= 0) { float ta = a->end ? r->edge[a->e].tb : r->edge[a->e].ta, tb = b->end ? r->edge[b->e].tb : r->edge[b->e].ta; V3 e[13]; int two = p->paint == 2 && q->paint == 2; JP A0 = arm_pt(r, a, 1, 0), A1 = arm_pt(r, a, -1, 0), B0 = arm_pt(r, b, 1, 0), B1 = arm_pt(r, b, -1, 0); float x0 = (A0.x + A1.x) / 2, z0 = (A0.z + A1.z) / 2, x1 = (B0.x + B1.x) / 2, z1 = (B0.z + B1.z) / 2, k = 0.36f * (ta + tb);
      for (int w = two ? -1 : 0; w <= 1; w += 2) { for (int j = 0; j < 13; j++) { float t = j / 12.0f, u = 1 - t, c0 = u * u * u, c1 = 3 * u * u * t, c2 = 3 * u * t * t, c3 = t * t * t; e[j] = v3(x0 * c0 + (x0 - a->ux * k) * c1 + (x1 - b->ux * k) * c2 + x1 * c3, 0, z0 * c0 + (z0 - a->uz * k) * c1 + (z1 - b->uz * k) * c2 + z1 * c3); }
        if (two) for (int j = 0; j < 13; j++) { V3 d = v3sub(e[j < 12 ? j + 1 : 12], e[j < 12 ? j : 11]); float l = hypotf(d.x, d.z) + 1e-9f; e[j].x += -d.z / l * 0.075f * w; e[j].z += d.x / l * 0.075f * w; }
        node_line(r, N, o, &st, e, 13, 0.032f, st.caxis, two ? 0 : 1.6f, two ? 0 : 2.2f, lod); if (!two) break; } }
  }
  const KxrStyle *sr = NULL; for (int i = 0; i < deg; i++) if (sa[i].tram) sr = &sa[i];
  if (sr) rail_node(r, o, n, sr, lod, cu);
  wear_node(r, o, N, &st, sa, lod, dych);
}
/* ---------------------------------------------------------------- wysepki */
enum { ISG = 104 };
static void is_dot(float *F, float ox, float oz, float x, float z, float m) { /* przeszkoda w punkcie: ile miejsca zostaje poza jej marginesem */
  int cx = (int)((x - ox) * 2), cz = (int)((z - oz) * 2), R = (int)((m + 2.6f) * 2) + 1;
  for (int j = cz - R; j <= cz + R; j++) for (int i = cx - R; i <= cx + R; i++) { if (i < 0 || j < 0 || i >= ISG || j >= ISG) continue; float d = hypotf(ox + (i + 0.5f) * 0.5f - x, oz + (j + 0.5f) * 0.5f - z) - m; if (d < F[j * ISG + i]) F[j * ISG + i] = d; }
}
static float is_f(const float *F, float ox, float oz, float x, float z) {
  float u = (x - ox) * 2 - 0.5f, v = (z - oz) * 2 - 0.5f; int i = (int)u, j = (int)v; if (u < 0 || v < 0 || i >= ISG - 1 || j >= ISG - 1) return -1; u -= i; v -= j; const float *p = F + j * ISG + i; return (p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[ISG] * (1 - u) + p[ISG + 1] * u) * v;
}
int kxr_isles(KxRoads *r, float body, float big) {
  float *F = (float *)malloc(sizeof(float) * ISG * ISG); int cap = 0; r->isle0 = (short *)calloc((size_t)r->nnode + 1, sizeof(short));
  for (int n = 0; n < r->nnode; n++) {
    r->isle0[n] = (short)r->nisle; const KxrNode *N = &r->node[n]; if (N->deg < 3) continue;
    float av = 0; for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; av += (a->end ? r->edge[a->e].tb : r->edge[a->e].ta) / N->deg; } if (av < big) continue;
    float ox = N->x - ISG * 0.25f, oz = N->z - ISG * 0.25f; for (int i = 0; i < ISG * ISG; i++) F[i] = 9; JP in[40], ou[40]; float (*ring)[2] = (float (*)[2])malloc(sizeof(float[2]) * 320); int nr = 0;
    for (int i = 0; i < N->deg; i++) { int k = corner_pts(r, N, i, 6, in, ou); for (int j = 0; j < k && nr < 320; j++) { ring[nr][0] = in[j].x; ring[nr++][1] = in[j].z; if (j) { float L = hypotf(in[j].x - in[j - 1].x, in[j].z - in[j - 1].z); for (float s = 0; s < L; s += 0.5f) is_dot(F, ox, oz, in[j - 1].x + (in[j].x - in[j - 1].x) * s / L, in[j - 1].z + (in[j].z - in[j - 1].z) * s / L, 2.1f); } } }
    for (int i = 0; i < N->deg; i++) { const KxrArm *a = &r->arm[N->c0 + i]; JP p = arm_pt(r, a, 1, 0), q = arm_pt(r, a, -1, 0); float L = hypotf(p.x - q.x, p.z - q.z); for (float s = 0; s < L; s += 0.5f) is_dot(F, ox, oz, p.x + (q.x - p.x) * s / L, p.z + (q.z - p.z) * s / L, 1.5f);
      for (int j = 0; j < N->deg; j++) if (j != i) { const KxrArm *b = &r->arm[N->c0 + j]; int A = kxr_lanes(r, a->e), B = kxr_lanes(r, b->e); float cr = a->uz * b->ux - a->ux * b->uz, st = -(a->ux * b->ux + a->uz * b->uz); /* w prawo z pasa przy krawężniku, w lewo z pasa przy osi, prosto na ten sam; bez zawracania ostrzej niż 135 stopni */
        for (int u = 0; u < A; u++) for (int v = 0; v < B; v++) { if (st < -0.7f || (st < 0.86f ? v != (cr > 0 ? B - 1 : 0) || u != (cr > 0 ? A - 1 : 0) : A > 1 && v != (u < B ? u : B - 1))) continue;
        KxrTurn t; kxr_turn(r, &t, a->e, !a->end, u, b->e, b->end, v); for (float s = 0; s < t.len; s += 0.6f) { float x, y, z, dx, dz; kxr_turn_pt(r, &t, s, &x, &y, &z, &dx, &dz); is_dot(F, ox, oz, x, z, body); } } } }
    if (r->rail0) for (int k = r->rail0[r->nedge + n]; k >= 0; k = r->rail[k].next) { const struct KxrRail *q = &r->rail[k]; for (int i = 0; i < q->n; i++) is_dot(F, ox, oz, q->p[i][0], q->p[i][1], 1.25f); }
    for (int j = 0; j < ISG; j++) for (int i = 0; i < ISG; i++) if (F[j * ISG + i] > 0) { float x = ox + (i + 0.5f) * 0.5f, z = oz + (j + 0.5f) * 0.5f; int c = 0; for (int k = 0, q = nr - 1; k < nr; q = k++) if ((ring[k][1] > z) != (ring[q][1] > z) && x < (ring[q][0] - ring[k][0]) * (z - ring[k][1]) / (ring[q][1] - ring[k][1]) + ring[k][0]) c = !c; if (!c) F[j * ISG + i] = -1; }
    free(ring);
    for (int it = 0; it < 3; it++) {
      int m = 0; for (int i = 1; i < ISG * ISG; i++) if (F[i] > F[m]) m = i; if (F[m] < 0.5f) break;
      KxrIsle I; memset(&I, 0, sizeof I); I.node = (short)n; I.x = ox + (m % ISG + 0.5f) * 0.5f; I.z = oz + (m / ISG + 0.5f) * 0.5f; float R[KXR_ISR];
      for (int k = 0; k < KXR_ISR; k++) { float a = 2 * PIF * k / KXR_ISR, c = cosf(a), s = sinf(a), d = 0.2f; while (d < 5.0f && is_f(F, ox, oz, I.x + c * (d + 0.1f), I.z + s * (d + 0.1f)) > 0.02f) d += 0.1f; R[k] = d; }
      for (int q = 0; q < 2; q++) { for (int k = 0; k < KXR_ISR; k++) I.r[k] = fminf(R[k], R[(k + KXR_ISR - 1) % KXR_ISR] * 0.25f + R[k] * 0.5f + R[(k + 1) % KXR_ISR] * 0.25f); memcpy(R, I.r, sizeof R); } /* zaokrąglone rogi */
      float lo = 9; for (int k = 0; k < KXR_ISR; k++) { I.mean += I.r[k] / KXR_ISR; lo = fminf(lo, I.r[k]); }
      if (lo < 0.36f) { F[m] = -1; continue; }
      if (r->nisle == cap) { cap = cap ? cap * 2 : 32; r->isle = (KxrIsle *)realloc(r->isle, sizeof(KxrIsle) * (size_t)cap); } r->isle[r->nisle++] = I;
      for (int k = 0; k < KXR_ISR; k++) for (float q = 0; q <= 1.01f; q += 0.25f) { float a = 2 * PIF * k / KXR_ISR; is_dot(F, ox, oz, I.x + cosf(a) * I.r[k] * q, I.z + sinf(a) * I.r[k] * q, 2.4f); }
    }
  }
  r->isle0[r->nnode] = (short)r->nisle; free(F); return r->nisle;
}
static void isle_emit(const KxRoads *r, MB *o, const KxrIsle *I, const KxrStyle *st, int lod) {
  V3 e[KXR_ISR], i[KXR_ISR]; float lift = lod == 2 ? 0.08f : 0; int st_ = lod ? 2 : 1;
  for (int k = 0; k < KXR_ISR; k++) { float a = 2 * PIF * k / KXR_ISR, c = cosf(a), s = sinf(a), q = I->r[k], w = fminf(0.14f, q * 0.3f); e[k] = v3(I->x + c * q, 0, I->z + s * q); e[k].y = r->h(r->ctx, e[k].x, e[k].z) + lift; i[k] = v3(I->x + c * (q - w), 0, I->z + s * (q - w)); i[k].y = r->h(r->ctx, i[k].x, i[k].z) + lift; }
  V3 m = v3(I->x, r->h(r->ctx, I->x, I->z) + lift, I->z); int lawn = I->mean > 1.7f; float u = 0;
  for (int k = 0; k < KXR_ISR; k += st_) { int q = (k + st_) % KXR_ISR; float L = hypotf(e[q].x - e[k].x, e[q].z - e[k].z); V3 a = e[k], b = e[q]; a.y -= KXR_CURB + 0.03f; b.y -= KXR_CURB + 0.03f;
    if (lod < 2) { mb_paint(mulc(st->ccurb, 0.86f), st->curb); mb_quad(o, b, a, e[k], e[q], u * 0.8f, 0, (u + L) * 0.8f, 0.1f); }
    mb_paint(st->ccurb, st->curb); tri(o, e[k], e[q], i[q], 0.8f); tri(o, e[k], i[q], i[k], 0.8f); mb_paint(lawn ? st->clawn : st->cwalk, lawn ? st->lawn : st->walk); tri(o, m, i[k], i[q], lawn ? 0.5f : st->uwalk); u += L; }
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
        if ((int)floorf(N->x / r->cs) == cx && (int)floorf(N->z / r->cs) == cz && N->x >= x0 && N->x < x1 && N->z >= z0 && N->z < z1) {
          node_emit(r, o, -1 - e, lod, style, ctx);
          if (r->isle0) { int b = 0; float bw = -1; for (int i = 0; i < N->deg; i++) { const KxrProf *p = PR(r, r->arm[N->c0 + i].e); float w = kxr_full(p) + (p->walk > 0) * 20; if (w > bw) { bw = w; b = i; } } KxrStyle st; memset(&st, 0, sizeof st); style(ctx, r, r->arm[N->c0 + b].e, &st); for (int i = r->isle0[-1 - e]; i < r->isle0[-e]; i++) isle_emit(r, o, &r->isle[i], &st, lod); }
        }
        continue;
      }
      if (mark[e] || nu >= 512) continue;
      mark[e] = 1; used[nu++] = e;
      KxrStyle st; memset(&st, 0, sizeof st); style(ctx, r, e, &st); st.tram = (uint8_t)kxr_has_rail(r, e);
      Em m = {r, o, e, lod, x0, z0, x1, z1, &st};
      edge_emit(&m);
      if (st.tram && lod < 2) rail_edge(&m);
      if (st.detail && lod < 2) wear_edge(&m);
    }
  }
  for (int i = 0; i < nu; i++) mark[used[i]] = 0;
}
