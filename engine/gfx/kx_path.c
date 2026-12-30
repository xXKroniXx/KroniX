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
  const float *b = p->p[i + 1]; float dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz, t = l2 > 1e-9f ? ((x - a[0]) * dx + (z - a[1]) * dz) / l2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
  return hypotf(x - a[0] - dx * t, z - a[1] - dz * t) - p->hw;
}
float kxpa_dist(const KxPaths *w, float x, float z, float maxd, int *path) {
  float best = maxd; if (path) *path = -1; if (!w->head) return best;
  float fx = (x - w->x0), fz = (z - w->z0); if (fx < -maxd || fz < -maxd || fx > w->cw * w->cell + maxd || fz > w->ch * w->cell + maxd) return best;
  int i0 = ci((fx - maxd) / w->cell, w->cw), i1 = ci((fx + maxd) / w->cell, w->cw), j0 = ci((fz - maxd) / w->cell, w->ch), j1 = ci((fz + maxd) / w->cell, w->ch);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) for (int k = w->head[j * w->cw + i]; k >= 0; k = w->next[k]) { float d = segd(&w->path[w->seg[k].path], w->seg[k].i, x, z); if (d < best) { best = d; if (path) *path = w->seg[k].path; } }
  return best;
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
