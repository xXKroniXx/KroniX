/* kx_wear: składanie ubrań z części i szukanie przebić (opis w kx_wear.h) */
#include "kx_wear.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int kxwe_find(const KxWardrobe *w, const char *name) { for (int i = 0; i < w->nparts; i++) if (!strcmp(w->part[i].name, name)) return i; return -1; }

static int add_list(const KxWardrobe *w, const char *s, uint8_t *sel, int n) {
  while (s && *s) {
    char b[16]; int k = 0; while (*s && *s != '+' && k < 15) b[k++] = *s++; b[k] = 0; if (*s == '+') s++;
    int p = kxwe_find(w, b); if (p < 0 || n >= KXWE_MAX) return -1;
    int i = 0; while (i < n && sel[i] != p) i++; if (i < n) continue;
    for (i = n++; i > 0 && w->part[sel[i - 1]].order > w->part[p].order; i--) sel[i] = sel[i - 1];
    sel[i] = (uint8_t)p;
  }
  return n;
}
int kxwe_parse(const KxWardrobe *w, const char *base, const char *list, uint8_t *sel) { int n = add_list(w, base, sel, 0); return n < 0 ? n : add_list(w, list, sel, n); }

int kxwe_state(const KxWardrobe *w, int part, const uint8_t *sel, int n) {
  const KxWearPart *p = &w->part[part]; int u = 0;
  for (int i = 0; i < n; i++) { const KxWearPart *o = &w->part[sel[i]]; if (o->order > p->order && o->press > u) u = o->press; }
  if (p->states == 2) return u == 2; /* tylko luźno i pod okryciem */
  return u < p->states ? u : p->states - 1;
}

static int compose(const KxWardrobe *w, const uint8_t *sel, int n, KxWorn *out, int all) {
  memset(out, 0, sizeof *out); int nv = 0, ni[3] = {0};
  for (int i = 0; i < n; i++) { const KxWearPart *p = &w->part[sel[i]]; nv += p->nv; for (int k = 0; k < 3; k++) ni[k] += p->ni[k]; }
  if (!nv || nv > 65535) return 0;
  uint16_t *map = (uint16_t *)malloc(2 * (size_t)nv); uint8_t *hide = (uint8_t *)malloc((size_t)(ni[0] / 24 + 8)), *use = (uint8_t *)malloc((size_t)nv);
  out->part = (uint8_t *)malloc((size_t)nv); out->state = (uint8_t *)malloc((size_t)nv); out->shade = (uint8_t *)malloc((size_t)nv); out->src = (uint16_t *)malloc(2 * (size_t)nv);
  for (int k = 0; k < 3; k++) out->ix[k] = (uint16_t *)malloc(2 * (size_t)(ni[k] + 1));
  for (int i = 0; i < n; i++) {
    const KxWearPart *p = &w->part[sel[i]]; const KxWearPair *q[KXWE_MAX]; int nq = 0, st = kxwe_state(w, sel[i], sel, n);
    for (int j = 0; j < w->npairs && nq < KXWE_MAX; j++) if (w->pair[j].in == sel[i]) for (int m = i + 1; m < n; m++) if (sel[m] == w->pair[j].out) { q[nq++] = &w->pair[j]; break; }
    memset(use, 0, (size_t)p->nv);
    int b0[3];
    for (int k = 0; k < 3; k++) { /* najpierw trójkąty z numeracją części, potem przenumerowanie na to, co zostało */
      int nt = p->ni[k] / 3, nb = (nt + 7) / 8; memset(hide, 0, (size_t)nb); for (int j = 0; j < nq && !all; j++) for (int a = 0; a < nb; a++) hide[a] |= q[j]->hide[k][a];
      b0[k] = out->ni[k];
      for (int t = 0; t < nt; t++) if (!(hide[t >> 3] >> (t & 7) & 1)) for (int a = 0; a < 3; a++) { uint16_t v = p->ix[k][t * 3 + a]; use[v] = 1; out->ix[k][out->ni[k]++] = v; }
    }
    for (int v = 0; v < p->nv; v++) if (use[v]) {
      int s = p->shade[v]; for (int j = 0; j < nq; j++) s = s * q[j]->shade[v] / 255;
      int o = out->nv++; map[v] = (uint16_t)o; out->part[o] = sel[i]; out->state[o] = (uint8_t)st; out->src[o] = (uint16_t)v; out->shade[o] = (uint8_t)s;
    }
    for (int k = 0; k < 3; k++) for (int t = b0[k]; t < out->ni[k]; t++) out->ix[k][t] = map[out->ix[k][t]];
  }
  free(map); free(hide); free(use); return 1;
}
int kxwe_compose(const KxWardrobe *w, const uint8_t *sel, int n, KxWorn *out) { return compose(w, sel, n, out, 0); }
int kxwe_compose_all(const KxWardrobe *w, const uint8_t *sel, int n, KxWorn *out) { return compose(w, sel, n, out, 1); }
void kxwe_free(KxWorn *o) { free(o->part); free(o->state); free(o->shade); free(o->src); for (int k = 0; k < 3; k++) free(o->ix[k]); memset(o, 0, sizeof *o); }

/* ---------------------------------------------------------------- przebicia */
void kxwe_poke(const KxPokeIn *in, const float dir[3], float px, KxPoke *sum) {
  float D[3] = {dir[0], dir[1], dir[2]}, l = sqrtf(D[0] * D[0] + D[1] * D[1] + D[2] * D[2]); for (int k = 0; k < 3; k++) D[k] /= l;
  float U[3] = {0, 1, 0}; if (fabsf(D[1]) > 0.9f) { U[1] = 0; U[2] = 1; }
  float X[3] = {U[1] * D[2] - U[2] * D[1], U[2] * D[0] - U[0] * D[2], U[0] * D[1] - U[1] * D[0]}; l = sqrtf(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]); for (int k = 0; k < 3; k++) X[k] /= l;
  float Y[3] = {D[1] * X[2] - D[2] * X[1], D[2] * X[0] - D[0] * X[2], D[0] * X[1] - D[1] * X[0]};
  float *q = (float *)malloc(sizeof(float) * 3 * (size_t)in->nv), lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
  for (int i = 0; i < in->nv; i++) {
    const float *p = in->pos + i * 3; float *o = q + i * 3; o[0] = p[0] * X[0] + p[1] * X[1] + p[2] * X[2]; o[1] = p[0] * Y[0] + p[1] * Y[1] + p[2] * Y[2]; o[2] = -(p[0] * D[0] + p[1] * D[1] + p[2] * D[2]);
    for (int k = 0; k < 2; k++) { lo[k] = fminf(lo[k], o[k]); hi[k] = fmaxf(hi[k], o[k]); }
  }
  int W = (int)((hi[0] - lo[0]) / px) + 2, H = (int)((hi[1] - lo[1]) / px) + 2; if (W < 2 || H < 2 || W > 4096 || H > 4096) { free(q); return; }
  size_t A = (size_t)W * (size_t)H; float *zv = (float *)malloc(sizeof(float) * A), *zt = (float *)malloc(sizeof(float) * A); int16_t *who = (int16_t *)malloc(2 * A); uint8_t *hit = (uint8_t *)calloc(A, 1), *lim = (uint8_t *)calloc(A, 1);
  for (size_t i = 0; i < A; i++) { zv[i] = 1e9f; who[i] = -1; }
  uint8_t ord[256]; memset(ord, 0, sizeof ord); for (int i = 0; i < in->nv; i++) ord[in->part[i]] = in->order[i];
  for (int pass = 0; pass < 2; pass++) for (int t = 0; t + 2 < in->ni; t += 3) { /* 0: co widać, 1: czy tuż pod widocznym leży przód części, która powinna je przykrywać */
    int v[3] = {in->ix[t], in->ix[t + 1], in->ix[t + 2]}; const float *a = q + v[0] * 3, *b = q + v[1] * 3, *c = q + v[2] * 3; float ar = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]); if (fabsf(ar) < 1e-12f) continue;
    int front = ar > 0, s = in->part[v[0]], loose = in->loose && (in->loose[v[0]] || in->loose[v[1]] || in->loose[v[2]]); if (pass && !front) continue; float lay = (in->layer[v[0]] + in->layer[v[1]] + in->layer[v[2]]) / 3.0f, bias = (front ? 12 - lay : 26 + lay) * in->step;
    int x0 = (int)ceilf((fminf(a[0], fminf(b[0], c[0])) - lo[0]) / px - 0.5f), x1 = (int)floorf((fmaxf(a[0], fmaxf(b[0], c[0])) - lo[0]) / px - 0.5f), y0 = (int)ceilf((fminf(a[1], fminf(b[1], c[1])) - lo[1]) / px - 0.5f), y1 = (int)floorf((fmaxf(a[1], fmaxf(b[1], c[1])) - lo[1]) / px - 0.5f);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= W) x1 = W - 1; if (y1 >= H) y1 = H - 1;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
      float gx = lo[0] + (x + 0.5f) * px, gy = lo[1] + (y + 0.5f) * px, wa = ((b[0] - gx) * (c[1] - gy) - (b[1] - gy) * (c[0] - gx)) / ar, wb = ((c[0] - gx) * (a[1] - gy) - (c[1] - gy) * (a[0] - gx)) / ar, wc = 1 - wa - wb;
      if (wa < 0 || wb < 0 || wc < 0) continue;
      float z = wa * a[2] + wb * b[2] + wc * c[2]; size_t i = (size_t)y * (size_t)W + (size_t)x;
      if (!pass) { if (z + bias < zv[i]) { zv[i] = z + bias; zt[i] = z; who[i] = (int16_t)(loose || !front ? 256 : s); if (in->limb) lim[i] = in->limb[v[0]]; } continue; }
      if (hit[i] || who[i] < 0 || who[i] > 255 || ord[s] <= ord[who[i]] || (in->limb && in->limb[v[0]] != lim[i])) continue;
      float d = z - zt[i]; if (d > in->deep || d < -0.05f) continue;
      hit[i] = 1; sum->poke++; if (d > sum->over || sum->in < 0) { sum->over = d; sum->in = who[i]; sum->out = s; for (int k = 0; k < 3; k++) sum->at[k] = gx * X[k] + gy * Y[k] - zt[i] * D[k]; }
    }
  }
  for (size_t i = 0; i < A; i++) sum->seen += who[i] >= 0;
  free(q); free(zv); free(zt); free(who); free(hit); free(lim);
}

void kxwe_drape(const KxDrape *d, const float dir[3], float weight, float q[3]) {
  float l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]), t = 0, k = weight * 255 / 90; if (weight <= 0 || l < 1e-6f) return; if (k > 1) k = 1;
  float n[3] = {dir[0] / l, dir[1] / l, dir[2] / l};
  for (int i = 0; i < d->n; i++) {
    float e[3], v[3], ee = 0, ve = 0, h = 0, vv = 0; for (int j = 0; j < 3; j++) { e[j] = d->b[i][j] - d->a[i][j]; v[j] = q[j] - d->a[i][j]; ee += e[j] * e[j]; ve += v[j] * e[j]; }
    float s = ve / ee, R; s = s < 0 ? 0 : s > 1 ? 1 : s; R = d->a[i][3] + (d->b[i][3] - d->a[i][3]) * s; for (int j = 0; j < 3; j++) { v[j] -= e[j] * s; h += v[j] * n[j]; vv += v[j] * v[j]; }
    float c = (vv - h * h) / (R * R); if (c >= 2) continue; float f = c < 1 ? 0 : c - 1, u = (R * sqrtf(c < 1 ? 1 - c : 0) - h) * (1 - f * f * (3 - 2 * f)); if (u > t) t = u;
  }
  if (t > 0.07f) t = 0.07f; for (int j = 0; j < 3; j++) q[j] += n[j] * t * k;
}

/* ---------------------------------------------------------------- dziury */
static void axes(const float dir[3], float X[3], float Y[3], float D[3]) {
  float l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]); for (int k = 0; k < 3; k++) D[k] = dir[k] / l;
  float U[3] = {0, 1, 0}; if (fabsf(D[1]) > 0.9f) { U[1] = 0; U[2] = 1; }
  X[0] = U[1] * D[2] - U[2] * D[1]; X[1] = U[2] * D[0] - U[0] * D[2]; X[2] = U[0] * D[1] - U[1] * D[0]; l = sqrtf(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]); for (int k = 0; k < 3; k++) X[k] /= l;
  Y[0] = D[1] * X[2] - D[2] * X[1]; Y[1] = D[2] * X[0] - D[0] * X[2]; Y[2] = D[0] * X[1] - D[1] * X[0];
}
static void raster(const KxPokeIn *in, const float *q, const float lo[2], float px, int W, int H, float *zv, float *zt, int16_t *who) { /* who: część widoczna przodem, -1 tło, -2 lewa strona */
  for (int i = 0; i < W * H; i++) { zv[i] = 1e9f; who[i] = -1; }
  for (int t = 0; t + 2 < in->ni; t += 3) {
    const int v[3] = {in->ix[t], in->ix[t + 1], in->ix[t + 2]}; const float *a = q + v[0] * 3, *b = q + v[1] * 3, *c = q + v[2] * 3, ar = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]); if (fabsf(ar) < 1e-12f) continue;
    float lay = (in->layer[v[0]] + in->layer[v[1]] + in->layer[v[2]]) / 3.0f, bias = (ar > 0 ? 12 - lay : 26 + lay) * in->step;
    int x0 = (int)ceilf((fminf(a[0], fminf(b[0], c[0])) - lo[0]) / px - 0.5f), x1 = (int)floorf((fmaxf(a[0], fmaxf(b[0], c[0])) - lo[0]) / px - 0.5f), y0 = (int)ceilf((fminf(a[1], fminf(b[1], c[1])) - lo[1]) / px - 0.5f), y1 = (int)floorf((fmaxf(a[1], fmaxf(b[1], c[1])) - lo[1]) / px - 0.5f);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 >= W) x1 = W - 1; if (y1 >= H) y1 = H - 1;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
      float gx = lo[0] + (x + 0.5f) * px, gy = lo[1] + (y + 0.5f) * px, wa = ((b[0] - gx) * (c[1] - gy) - (b[1] - gy) * (c[0] - gx)) / ar, wb = ((c[0] - gx) * (a[1] - gy) - (c[1] - gy) * (a[0] - gx)) / ar, wc = 1 - wa - wb; if (wa < 0 || wb < 0 || wc < 0) continue;
      float z = wa * a[2] + wb * b[2] + wc * c[2]; int i = y * W + x; if (z + bias < zv[i]) { zv[i] = z + bias; zt[i] = z; who[i] = (int16_t)(ar > 0 ? in->part[v[0]] : -2); }
    }
  }
}
void kxwe_gap(const KxPokeIn *all, const KxPokeIn *cut, const float dir[3], float px, KxPoke *sum) {
  float X[3], Y[3], D[3], lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f}, *q[2]; axes(dir, X, Y, D); const KxPokeIn *in[2] = {all, cut};
  for (int s = 0; s < 2; s++) { q[s] = (float *)malloc(sizeof(float) * 3 * (size_t)(in[s]->nv + 1)); for (int i = 0; i < in[s]->nv; i++) {
    const float *p = in[s]->pos + i * 3; float *o = q[s] + i * 3; o[0] = p[0] * X[0] + p[1] * X[1] + p[2] * X[2]; o[1] = p[0] * Y[0] + p[1] * Y[1] + p[2] * Y[2]; o[2] = -(p[0] * D[0] + p[1] * D[1] + p[2] * D[2]);
    for (int k = 0; k < 2 && !s; k++) { lo[k] = fminf(lo[k], o[k]); hi[k] = fmaxf(hi[k], o[k]); } } }
  int W = (int)((hi[0] - lo[0]) / px) + 2, H = (int)((hi[1] - lo[1]) / px) + 2;
  if (W > 1 && H > 1 && W < 4096 && H < 4096) {
    size_t A = (size_t)W * (size_t)H; float *zv = (float *)malloc(4 * A), *za = (float *)malloc(4 * A), *zc = (float *)malloc(4 * A); int16_t *wa = (int16_t *)malloc(2 * A), *wc = (int16_t *)malloc(2 * A);
    raster(all, q[0], lo, px, W, H, zv, za, wa); raster(cut, q[1], lo, px, W, H, zv, zc, wc);
    uint8_t *m = (uint8_t *)calloc(A, 1);
    for (size_t i = 0; i < A; i++) if (wa[i] >= 0) { sum->seen++; float d = wc[i] == -1 ? 1 : zc[i] - za[i]; m[i] = d >= 0.0005f && (wc[i] < 0 || d >= in[0]->deep); }
    for (int y = 1; y < H - 1; y++) for (int x = 1; x < W - 1; x++) { /* węższe niż trzy punkty to brzeg sylwetki, nie dziura */
      size_t i = (size_t)y * (size_t)W + (size_t)x, w = (size_t)W; if (!(m[i] && m[i - 1] && m[i + 1] && m[i - w] && m[i + w] && m[i - w - 1] && m[i - w + 1] && m[i + w - 1] && m[i + w + 1])) continue;
      float d = wc[i] == -1 ? 1 : zc[i] - za[i]; sum->poke++; if (d > sum->over || sum->in < 0) { sum->over = d; sum->in = wa[i]; sum->out = wc[i]; float gx = lo[0] + (x + 0.5f) * px, gy = lo[1] + (y + 0.5f) * px; for (int k = 0; k < 3; k++) sum->at[k] = gx * X[k] + gy * Y[k] - za[i] * D[k]; }
    }
    free(m);
    free(zv); free(za); free(zc); free(wa); free(wc);
  }
  free(q[0]); free(q[1]);
}
