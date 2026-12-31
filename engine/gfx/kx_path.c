/* KroniX Engine — alejki: patrz kx_path.h */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "kx_path.h"

#define PI2 6.2831853f
static int ci(float v, int n) { int i = (int)v; return i < 0 ? 0 : i >= n ? n - 1 : i; }
float kxpa_len(const KxpaPath *p) { float L = 0; for (int i = 0; i + 1 < p->n; i++) L += hypotf(p->p[i + 1][0] - p->p[i][0], p->p[i + 1][1] - p->p[i][1]); return L; }

int kxpa_init(KxPaths *w, const KxpaPath *path, int npath, float cell) {
  memset(w, 0, sizeof *w); w->path = path; w->npath = npath; w->cell = cell; if (npath < 1) return 1;
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f; int ns = 0;
  for (int q = 0; q < npath; q++) { const KxpaPath *p = &path[q]; ns += p->n > 1 ? p->n - 1 : 1; for (int i = 0; i < p->n; i++) { float x = p->p[i][0], z = p->p[i][1], r = p->hw + 1; x0 = fminf(x0, x - r); z0 = fminf(z0, z - r); x1 = fmaxf(x1, x + r); z1 = fmaxf(z1, z + r); } }
  w->x0 = x0; w->z0 = z0; w->cw = (int)((x1 - x0) / cell) + 1; w->ch = (int)((z1 - z0) / cell) + 1;
  /* odcinek wpisuje się do każdej komórki, której dotyka jego prostokąt: rekordów jest kilka razy więcej niż odcinków */
  for (int pass = 0; pass < 2; pass++) {
    int n = 0;
    for (int q = 0; q < npath; q++) { const KxpaPath *p = &path[q]; for (int i = 0; i < (p->n > 1 ? p->n - 1 : 1); i++) {
      const float *a = p->p[i], *b = p->p[p->n > 1 ? i + 1 : i]; float r = p->hw;
      int i0 = ci((fminf(a[0], b[0]) - r - x0) / cell, w->cw), i1 = ci((fmaxf(a[0], b[0]) + r - x0) / cell, w->cw), j0 = ci((fminf(a[1], b[1]) - r - z0) / cell, w->ch), j1 = ci((fmaxf(a[1], b[1]) + r - z0) / cell, w->ch);
      for (int j = j0; j <= j1; j++) for (int k = i0; k <= i1; k++, n++) if (pass) { w->seg[n].path = (short)q; w->seg[n].i = (short)i; w->next[n] = w->head[j * w->cw + k]; w->head[j * w->cw + k] = n; }
    } }
    if (!pass) {
      w->nseg = n; w->head = (int *)malloc(sizeof(int) * (size_t)(w->cw * w->ch)); w->next = (int *)malloc(sizeof(int) * (size_t)(n + 1)); w->seg = malloc(sizeof *w->seg * (size_t)(n + 1));
      if (!w->head || !w->next || !w->seg) { kxpa_free(w); return 0; }
      for (int k = 0; k < w->cw * w->ch; k++) w->head[k] = -1;
    }
  }
  (void)ns; return 1;
}
void kxpa_free(KxPaths *w) { free(w->head); free(w->next); free(w->seg); memset(w, 0, sizeof *w); }

static float segd(const KxpaPath *p, int i, float x, float z) {
  const float *a = p->p[i]; if (p->n < 2) return hypotf(x - a[0], z - a[1]) - p->hw;
  const float *b = p->p[i + 1]; float dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz, t = l2 > 1e-9f ? ((x - a[0]) * dx + (z - a[1]) * dz) / l2 : 0;
  if (p->flat && l2 > 1e-9f && ((t < 0 && !i) || (t > 1 && i + 2 == p->n))) { /* prosto ucięty koniec: jak bok prostokąta */
    float L = sqrtf(l2), e = (t < 0 ? -t : t - 1) * L, q = fabsf((x - a[0]) * dz - (z - a[1]) * dx) / L - p->hw; return q > 0 ? hypotf(q, e) : e; }
  if (p->flat && l2 > 1e-9f) { float L = sqrtf(l2), q = fabsf((x - a[0]) * dz - (z - a[1]) * dx) / L - p->hw, e = -1e9f; if (!i) e = -t * L; if (i + 2 == p->n) e = fmaxf(e, (t - 1) * L); if (t >= 0 && t <= 1) return fmaxf(q, e); }
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return hypotf(x - a[0] - dx * t, z - a[1] - dz * t) - p->hw;
}
float kxpa_dist(const KxPaths *w, float x, float z, float maxd, int *path) {
  float best = maxd; if (path) *path = -1; if (!w->head) return best;
  float fx = (x - w->x0), fz = (z - w->z0); if (fx < -maxd || fz < -maxd || fx > w->cw * w->cell + maxd || fz > w->ch * w->cell + maxd) return best;
  int i0 = ci((fx - maxd) / w->cell, w->cw), i1 = ci((fx + maxd) / w->cell, w->cw), j0 = ci((fz - maxd) / w->cell, w->ch), j1 = ci((fz + maxd) / w->cell, w->ch);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) for (int k = w->head[j * w->cw + i]; k >= 0; k = w->next[k]) { float d = segd(&w->path[w->seg[k].path], w->seg[k].i, x, z); if (d < best) { best = d; if (path) *path = w->seg[k].path; } }
  return best;
}
float kxpa_dist_kind(const KxPaths *w, float x, float z, float maxd, int kind) {
  float best = maxd; if (!w->head) return best; float fx = (x - w->x0), fz = (z - w->z0); if (fx < -maxd || fz < -maxd || fx > w->cw * w->cell + maxd || fz > w->ch * w->cell + maxd) return best;
  int i0 = ci((fx - maxd) / w->cell, w->cw), i1 = ci((fx + maxd) / w->cell, w->cw), j0 = ci((fz - maxd) / w->cell, w->ch), j1 = ci((fz + maxd) / w->cell, w->ch);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) for (int k = w->head[j * w->cw + i]; k >= 0; k = w->next[k]) { const KxpaPath *p = &w->path[w->seg[k].path]; if (p->kind != kind) continue; float d = segd(p, w->seg[k].i, x, z); if (d < best) best = d; }
  return best;
}

/* ---------------------------------------------------------------- spacer po sieci */
static float osd(const KxpaPath *p, int i, float x, float z, float *t) { const float *a = p->p[i], *b = p->p[i + 1]; float dx = b[0] - a[0], dz = b[1] - a[1], L = hypotf(dx, dz), q = L > 1e-5f ? ((x - a[0]) * dx + (z - a[1]) * dz) / L : 0; q = q < 0 ? 0 : q > L ? L : q; *t = q; return L > 1e-5f ? hypotf(x - a[0] - dx * q / L, z - a[1] - dz * q / L) : hypotf(x - a[0], z - a[1]); }
int kxpa_go_at(const KxPaths *w, float x, float z, float maxd, KxpaGo *g) {
  float best = maxd; int ok = 0; if (!w->head) return 0; float fx = x - w->x0, fz = z - w->z0; if (fx < -maxd || fz < -maxd || fx > w->cw * w->cell + maxd || fz > w->ch * w->cell + maxd) return 0;
  int i0 = ci((fx - maxd) / w->cell, w->cw), i1 = ci((fx + maxd) / w->cell, w->cw), j0 = ci((fz - maxd) / w->cell, w->ch), j1 = ci((fz + maxd) / w->cell, w->ch);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) for (int k = w->head[j * w->cw + i]; k >= 0; k = w->next[k]) { const KxpaPath *p = &w->path[w->seg[k].path]; if (p->n < 2) continue; float t, d = osd(p, w->seg[k].i, x, z, &t); if (d < best) { best = d; *g = (KxpaGo){w->seg[k].path, w->seg[k].i, t, 0, 1}; ok = 1; } }
  return ok;
}
/* skrzyżowanie: inne alejki, których oś mija ten punkt; oba kierunki, byle nie w ścianę */
static int skret(const KxPaths *w, KxpaGo *g, float x, float z, int koniec, unsigned los) {
  KxpaGo o[12]; int n = 0; int c0 = ci((x - w->x0) / w->cell, w->cw), c1 = ci((z - w->z0) / w->cell, w->ch);
  for (int k = w->head[c1 * w->cw + c0]; k >= 0 && n < 12; k = w->next[k]) {
    int q = w->seg[k].path, i = w->seg[k].i; const KxpaPath *p = &w->path[q]; if (p->n < 2) continue; float t, d = osd(p, i, x, z, &t), L = hypotf(p->p[i + 1][0] - p->p[i][0], p->p[i + 1][1] - p->p[i][1]);
    if (q == g->path && (!koniec || abs(i - g->i) < 2)) continue; if (d > (koniec ? p->hw + w->path[g->path].hw + 0.3f : 0.55f)) continue;
    for (int e = -1; e <= 1; e += 2) { if ((e > 0 ? L - t : t) < 0.8f && (e > 0 ? i + 2 >= p->n : i == 0)) continue; if (n < 12) o[n++] = (KxpaGo){(short)q, (short)i, t, 0, (signed char)e}; }
  }
  if (!n) return 0; *g = o[los % (unsigned)n]; return 1;
}
int kxpa_go(const KxPaths *w, KxpaGo *g, float ds, unsigned los) {
  int z = 0; if (g->path < 0 || g->path >= w->npath) return 0;
  while (ds > 0) {
    float s = ds > 1 ? 1 : ds; ds -= s; const KxpaPath *p = &w->path[g->path]; const float *a = p->p[g->i], *b = p->p[g->i + 1]; float L = hypotf(b[0] - a[0], b[1] - a[1]), od0 = g->od; g->t += s * g->dir; g->od += s;
    if (g->t > L || g->t < 0) { int j = g->i + g->dir; float r = g->t > L ? g->t - L : -g->t;
      if (j < 0 || j > p->n - 2) { const float *e = g->dir > 0 ? b : a; if (!skret(w, g, e[0], e[1], 1, los)) { g->t = g->dir > 0 ? L : 0; g->dir = (signed char)-g->dir; g->od = 0; z = 1; } los = los * 1103515245u + 12345u; continue; }
      g->i = (short)j; const float *c = p->p[j], *d = p->p[j + 1]; float M = hypotf(d[0] - c[0], d[1] - c[1]); g->t = g->dir > 0 ? (r > M ? M : r) : (r > M ? 0 : M - r); continue; }
    if (g->od > 6 && (int)od0 != (int)g->od) { los = los * 1103515245u + 12345u; float k = L > 1e-5f ? g->t / L : 0; if ((los >> 16) % 100 < 40) skret(w, g, a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, 0, los >> 5); }
  }
  return z;
}
void kxpa_go_pos(const KxPaths *w, const KxpaGo *g, float lane, float *x, float *z) {
  const KxpaPath *p = &w->path[g->path]; const float *a = p->p[g->i], *b = p->p[g->i + 1]; float dx = b[0] - a[0], dz = b[1] - a[1], L = hypotf(dx, dz); if (L < 1e-5f) { *x = a[0]; *z = a[1]; return; } dx /= L; dz /= L;
  float o = lane * p->hw * g->dir, cx = a[0] + dx * g->t, cz = a[1] + dz * g->t, st = o < 0 || (o == 0 && g->dir < 0) ? -1.0f : 1.0f;
  for (int i = 0; i < w->nom; i++) { float ex = cx - w->om[i][0], ez = cz - w->om[i][1], R = w->om[i][2] + fabsf(o); if (ex * ex + ez * ez > R * R) continue; float s = ex * dx + ez * dz, n = -ex * dz + ez * dx, q = sqrtf(fmaxf(R * R - s * s, 0)) * st - n; if (q * st > o * st) o = q; } /* po łuku wokół przeszkody, każdy swoją stroną */
  *x = cx - dz * o; *z = cz + dx * o;
}

/* ---------------------------------------------------------------- podział na nawierzchnie z ostrym brzegiem */
typedef struct { float x, z, f[KXPA_NK + 1]; } AV; /* f[k]: odległość od nawierzchni k; ostatnie: granica (dodatnia = wolno) */
static AV alerp(const AV *a, const AV *b, float t) { AV r; r.x = a->x + (b->x - a->x) * t; r.z = a->z + (b->z - a->z) * t; for (int k = 0; k <= KXPA_NK; k++) r.f[k] = a->f[k] + (b->f[k] - a->f[k]) * t; return r; }
typedef struct { const KxPaths *w; KxpaFace face; KxpaEdge edge; void *ctx; int mask; KxpaCut cut; } Ar;
/* gdzie na odcinku a..b przebiega brzeg k: od przybliżenia liniowego do prawdziwej odległości, dzięki czemu łuki i styki ścieżek nie falują */
static AV brzeg(const Ar *r, const AV *a, const AV *b, int k) {
  int zam = a->x > b->x || (a->x == b->x && a->z > b->z); if (zam) { const AV *t = a; a = b; b = t; } float u0 = 0, u1 = 1, f0 = a->f[k], f1 = b->f[k], t = f0 / (f0 - f1);
  for (int q = 0; q < 3; q++) { float x = a->x + (b->x - a->x) * t, z = a->z + (b->z - a->z) * t, f = k == KXPA_NK ? r->cut ? r->cut(r->ctx, x, z) : 1 : kxpa_dist_kind(r->w, x, z, 2, k); if (fabsf(f) < 0.004f) break; if ((f > 0) == (f0 > 0)) { u0 = t; f0 = f; } else { u1 = t; f1 = f; } t = u0 + (u1 - u0) * f0 / (f0 - f1); }
  AV o = alerp(a, b, t); o.f[k] = 0; return o;
}
static int aclip(const Ar *r, const AV *a, int n, AV *o, int k, float sg) { /* zostaje część, w której sg * f[k] > 0 */
  int m = 0; for (int i = 0; i < n; i++) { const AV *p = &a[i], *q = &a[(i + 1) % n]; float u = p->f[k] * sg, v = q->f[k] * sg; if (u > 0) o[m++] = *p; if ((u > 0) != (v > 0)) o[m++] = u == 0 ? *p : v == 0 ? *q : brzeg(r, p, q, k); }
  return m;
}
static int sclip(const Ar *r, AV *a, AV *b, int k, float sg) { /* odcinek; 0 = nic nie zostało */
  float u = a->f[k] * sg, v = b->f[k] * sg; if (u <= 0 && v <= 0) return 0; if (u > 0 && v > 0) return 1; AV c = u == 0 ? *a : v == 0 ? *b : brzeg(r, a, b, k); if (u > 0) *b = c; else *a = c; return 1;
}
static void anorm(const Ar *r, int k, const AV *a, float dx, float dz, float n[2]) { /* zwrot na zewnątrz: z pola odległości, więc odcinki schodzą się bez szpar */
  const float e = 0.03f; float gx = kxpa_dist_kind(r->w, a->x + e, a->z, 2, k) - kxpa_dist_kind(r->w, a->x - e, a->z, 2, k), gz = kxpa_dist_kind(r->w, a->x, a->z + e, 2, k) - kxpa_dist_kind(r->w, a->x, a->z - e, 2, k), l = hypotf(gx, gz);
  if (l < e || (gx * -dz + gz * dx) < 0) { gx = -dz; gz = dx; l = hypotf(dx, dz); } n[0] = gx / l; n[1] = gz / l;
}
static void aedge(const Ar *r, int in, int out, const AV *a, const AV *b) {
  float dx = b->x - a->x, dz = b->z - a->z; if (dx * dx + dz * dz < 1e-7f) return; const float p[2][2] = {{a->x, a->z}, {b->x, b->z}}; float n[2][2]; anorm(r, in, a, dx, dz, n[0]); anorm(r, in, b, dx, dz, n[1]); r->edge(r->ctx, in, out, p, n);
}
static void atri(const Ar *r, const AV *a, const AV *b, const AV *c) {
  float ar = (b->x - a->x) * (c->z - a->z) - (b->z - a->z) * (c->x - a->x); if (ar > 0) { const AV *t = b; b = c; c = t; }
  for (int k = 0; k < KXPA_NK; k++) {
    if (!(r->mask >> k & 1) || (a->f[k] >= 0 && b->f[k] >= 0 && c->f[k] >= 0)) continue;
    AV A[12], B[12]; A[0] = *a; A[1] = *b; A[2] = *c; int n = aclip(r, A, 3, B, KXPA_NK, 1), sw = 1;
    for (int j = k + 1; j < KXPA_NK && n > 2; j++) if (r->mask >> j & 1) { n = sw ? aclip(r, B, n, A, j, 1) : aclip(r, A, n, B, j, 1); sw = !sw; }
    if (n > 2) { n = sw ? aclip(r, B, n, A, k, -1) : aclip(r, A, n, B, k, -1); sw = !sw; const AV *q = sw ? B : A; for (int i = 1; i + 1 < n; i++) { const float p[3][2] = {{q[0].x, q[0].z}, {q[i].x, q[i].z}, {q[i + 1].x, q[i + 1].z}}, d[3] = {q[0].f[k], q[i].f[k], q[i + 1].f[k]}; r->face(r->ctx, k, p, d); } }
    if (!r->edge) continue;
    const AV *v[3] = {a, b, c}; AV e[2]; int ne = 0; for (int i = 0; i < 3; i++) { const AV *p = v[i], *q = v[(i + 1) % 3]; if ((p->f[k] < 0) != (q->f[k] < 0) && ne < 2) e[ne++] = brzeg(r, p, q, k); }
    if (ne < 2) continue; int bad = 0; for (int i = 0; i < 2; i++) e[i].f[k] = 0;
    { float dx = e[1].x - e[0].x, dz = e[1].z - e[0].z; const AV *in = a->f[k] < 0 ? a : b->f[k] < 0 ? b : c; if ((in->x - e[0].x) * dz - (in->z - e[0].z) * dx < 0) { AV t = e[0]; e[0] = e[1]; e[1] = t; } } /* wnętrze po lewej */
    if (!sclip(r, &e[0], &e[1], KXPA_NK, 1)) continue; for (int j = k + 1; j < KXPA_NK && !bad; j++) if (r->mask >> j & 1 && !sclip(r, &e[0], &e[1], j, 1)) bad = 1;
    for (int m = k - 1; m >= 0 && !bad; m--) if (r->mask >> m & 1) { AV p = e[0], q = e[1]; if (sclip(r, &p, &q, m, -1)) aedge(r, k, m, &p, &q); if (!sclip(r, &e[0], &e[1], m, 1)) bad = 1; }
    if (!bad) aedge(r, k, -1, &e[0], &e[1]);
  }
}
void kxpa_area(const KxPaths *w, float x0, float z0, float x1, float z1, float step, KxpaCut cut, KxpaFace face, KxpaEdge edge, void *ctx) {
  if (!w->head || !face) return; enum { B = 8 }; Ar r = {w, face, edge, ctx, 0, cut}; for (int q = 0; q < w->npath; q++) { int k = w->path[q].kind; if (k >= 0 && k < KXPA_NK) r.mask |= 1 << k; }
  int nx = (int)((x1 - x0) / step + 0.5f), nz = (int)((z1 - z0) / step + 0.5f); if (nx < 1 || nz < 1) return; float sx = (x1 - x0) / nx, sz = (z1 - z0) / nz, md = 2.2f * step, br = 0.71f * B * step + step;
  for (int bj = 0; bj < nz; bj += B) for (int bi = 0; bi < nx; bi += B) { /* bloki bez alejki odpadają po jednym pytaniu */
    if (kxpa_dist(w, x0 + (bi + B * 0.5f) * sx, z0 + (bj + B * 0.5f) * sz, br, NULL) >= br) continue;
    AV g[B + 1][B + 1]; int mx = bi + B > nx ? nx - bi : B, mz = bj + B > nz ? nz - bj : B;
    for (int j = 0; j <= mz; j++) for (int i = 0; i <= mx; i++) { AV *v = &g[j][i]; v->x = x0 + (bi + i) * sx; v->z = z0 + (bj + j) * sz; for (int k = 0; k < KXPA_NK; k++) v->f[k] = r.mask >> k & 1 ? kxpa_dist_kind(w, v->x, v->z, md, k) : 1; v->f[KXPA_NK] = cut ? cut(ctx, v->x, v->z) : 1; }
    for (int j = 0; j < mz; j++) for (int i = 0; i < mx; i++) { atri(&r, &g[j][i], &g[j + 1][i], &g[j + 1][i + 1]); atri(&r, &g[j][i], &g[j + 1][i + 1], &g[j][i + 1]); }
  }
}

/* ---------------------------------------------------------------- siatka */
typedef struct { float x, z, w; } PV;
typedef struct { const KxPaths *w; float x0, z0, x1, z1, soft; KxpaTri cb; void *ctx; int path; } Em;
static PV pv(const Em *e, float x, float z) { float t = (kxpa_dist(e->w, x, z, e->soft * 2 + 0.1f, NULL) + e->soft) / (2 * e->soft); t = t < 0 ? 0 : t > 1 ? 1 : t; return (PV){x, z, t * t * (3 - 2 * t)}; }
static void tri(const Em *e, const PV *a, const PV *b, const PV *c) {
  float cx = (a->x + b->x + c->x) / 3, cz = (a->z + b->z + c->z) / 3; if (cx < e->x0 || cx >= e->x1 || cz < e->z0 || cz >= e->z1 || (a->w >= 1 && b->w >= 1 && c->w >= 1)) return;
  float ar = (b->x - a->x) * (c->z - a->z) - (b->z - a->z) * (c->x - a->x); if (fabsf(ar) < 1e-6f) return; if (ar > 0) { const PV *t = b; b = c; c = t; }
  const float p[3][2] = {{a->x, a->z}, {b->x, b->z}, {c->x, c->z}}, w[3] = {a->w, b->w, c->w}; e->cb(e->ctx, e->path, p, w);
}
void kxpa_emit(const KxPaths *w, float x0, float z0, float x1, float z1, float step, float soft, KxpaTri cb, void *ctx) {
  if (!w->head) return; if (soft < 0.02f) soft = 0.02f; Em e = {w, x0, z0, x1, z1, soft, cb, ctx, 0};
  for (int q = 0; q < w->npath; q++) {
    const KxpaPath *p = &w->path[q]; float hw = p->hw, R = hw + soft; e.path = q;
    if (p->n < 2) { /* placyk: pierścienie */
      float X = p->p[0][0], Z = p->p[0][1]; if (X + R < x0 || X - R >= x1 || Z + R < z0 || Z - R >= z1) continue;
      int n = (int)(PI2 * R / step) + 1; if (n < 10) n = 10; if (n > 64) n = 64; float r[8]; int nr = 0; int m = (int)((hw - soft) / (step * 1.6f)) + 1; if (m > 5) m = 5; for (int k = 1; k <= m; k++) r[nr++] = (hw - soft) * k / m; r[nr++] = hw; r[nr++] = R;
      PV c = pv(&e, X, Z), a[65], b[65];
      for (int k = 0; k < nr; k++) { for (int i = 0; i <= n; i++) { float t = PI2 * (i % n) / n; b[i] = pv(&e, X + cosf(t) * r[k], Z + sinf(t) * r[k]); } for (int i = 0; i < n; i++) if (!k) tri(&e, &c, &b[i], &b[i + 1]); else { tri(&e, &a[i], &b[i], &b[i + 1]); tri(&e, &a[i], &b[i + 1], &a[i + 1]); } memcpy(a, b, sizeof a); }
      continue;
    }
    float off[7] = {-R, -hw, -hw + soft, 0, hw - soft, hw, R}; PV a[7], b[7]; int have = 0;
    for (int i = 0; i + 1 < p->n; i++) {
      const float *A = p->p[i], *B = p->p[i + 1]; float dx = B[0] - A[0], dz = B[1] - A[1], L = hypotf(dx, dz); if (L < 1e-4f) continue; dx /= L; dz /= L;
      if (fminf(A[0], B[0]) - R >= x1 || fmaxf(A[0], B[0]) + R < x0 || fminf(A[1], B[1]) - R >= z1 || fmaxf(A[1], B[1]) + R < z0) { have = 0; continue; }
      int m = (int)(L / step + 0.99f); if (m < 1) m = 1;
      for (int k = have ? 1 : 0; k <= m; k++) {
        /* w węźle łamanej przekrój idzie po dwusiecznej, żeby wstęga nie miała szczelin ani zakładek */
        float tx = dx, tz = dz; const float *C = k == 0 && i > 0 ? p->p[i - 1] : k == m && i + 2 < p->n ? p->p[i + 2] : NULL; float px = A[0] + dx * L * k / m, pz = A[1] + dz * L * k / m, sc = 1;
        if (C) { float ex = k ? C[0] - px : px - C[0], ez = k ? C[1] - pz : pz - C[1], l = hypotf(ex, ez); if (l > 1e-4f) { tx += ex / l; tz += ez / l; l = hypotf(tx, tz); if (l > 0.2f) { tx /= l; tz /= l; sc = 1 / fmaxf(0.5f, tx * dx + tz * dz); } else { tx = dx; tz = dz; } } }
        memcpy(a, b, sizeof a); for (int j = 0; j < 7; j++) b[j] = pv(&e, px + tz * off[j] * sc, pz - tx * off[j] * sc);
        if (have || k) for (int j = 0; j < 6; j++) { tri(&e, &a[j], &b[j], &b[j + 1]); tri(&e, &a[j], &b[j + 1], &a[j + 1]); }
      }
      have = 1;
    }
  }
}

/* ---------------------------------------------------------------- rzeczy wzdłuż alejki */
void kxpa_walk(const KxPaths *w, int path, float every, float off, float phase, KxpaAt cb, void *ctx) {
  const KxpaPath *p = &w->path[path]; if (p->n < 2 || every < 0.1f) return; float L = kxpa_len(p), S = 0; int k = 0, i = 0;
  float a = (p->p[0][0] - p->p[p->n - 1][0]), b = (p->p[0][1] - p->p[p->n - 1][1]); int petla = a * a + b * b < 0.01f, n = (int)((petla ? L : L - every * 0.5f) / every + 0.5f); if (n < 1) return; float d = petla ? L / n : every;
  for (int q = 0; q < n; q++) {
    float s = (q + phase) * d; if (s > L) break;
    for (;;) { float l = hypotf(p->p[i + 1][0] - p->p[i][0], p->p[i + 1][1] - p->p[i][1]); if (S + l >= s || i + 2 >= p->n) { float t = l > 1e-6f ? (s - S) / l : 0, dx = l > 1e-6f ? (p->p[i + 1][0] - p->p[i][0]) / l : 1, dz = l > 1e-6f ? (p->p[i + 1][1] - p->p[i][1]) / l : 0, x = p->p[i][0] + dx * l * t, z = p->p[i][1] + dz * l * t;
        int sd = k & 1 ? 1 : -1; for (int pr = 0; pr < 2; pr++, sd = -sd) { float nx = -dz * sd, nz = dx * sd, X = x + nx * (p->hw + off), Z = z + nz * (p->hw + off); if (kxpa_dist(w, X, Z, off, NULL) < off * 0.75f) continue; if (cb(ctx, path, k, X, Z, atan2f(-nx, -nz), sd)) break; } k++; break; } S += l; i++; }
  }
}
