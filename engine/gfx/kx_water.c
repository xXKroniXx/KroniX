/* KroniX Engine — woda: pola odległości, głębokość, nurt i fale (opis w kx_water.h) */
#include "kx_water.h"
#include "kx.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { Q = 2 };                         /* próbek na kafel */
#define SDMIN (-2.0f)
#define SDMAX 8.0f
#define LVMIN (-4.0f)                   /* zakres poziomów w teksturze */
#define LVMAX 4.0f
#define DEPMAX 4.0f
#define FLMAX 2.0f
static KxWater W;
static float *fSd, *fLv, *fOp, *fBed, *fSoft; /* te same pola w pełnej dokładności dla fizyki */
static float *fFx, *fFz;
static uint8_t *fSea;
static int ringN;
/* pole wczytane (kxwa_field): dla oszczędności fizyka czyta te same bajty co karta graficzna */
static int8_t *sd8, *fl8; static int flw, flh; static float (*bedFn)(void *, float, float); static void *bedCtx;

KxWater *kxwa(void) { return &W; }

/* odległość euklidesowa do najbliższej komórki z maską (Felzenszwalb), w próbkach */
static void edt1(const float *f, float *d, int n, int *v, float *z) {
  int k = 0; v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.0f * q - 2.0f * v[k]);
    while (s <= z[k]) { k--; s = ((f[q] + (float)q * q) - (f[v[k]] + (float)v[k] * v[k])) / (2.0f * q - 2.0f * v[k]); }
    k++; v[k] = q; z[k] = s; z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) { while (z[k + 1] < q) k++; d[q] = (float)(q - v[k]) * (q - v[k]) + f[v[k]]; }
}
static float *edt(const uint8_t *mask, int val, int w, int h) {
  int m = w > h ? w : h; float *o = (float *)malloc(sizeof(float) * w * h), *f = (float *)calloc((size_t)m, sizeof(float)), *d = (float *)malloc(sizeof(float) * m), *z = (float *)malloc(sizeof(float) * (m + 1)); int *v = (int *)malloc(sizeof(int) * m);
  if (!o || !f || !d || !z || !v) { free(o); free(f); free(d); free(z); free(v); return NULL; }
  for (int i = 0; i < w * h; i++) o[i] = (mask[i] & val) ? 0 : 1e8f;
  for (int x = 0; x < w; x++) { for (int y = 0; y < h; y++) f[y] = o[y * w + x]; edt1(f, d, h, v, z); for (int y = 0; y < h; y++) o[y * w + x] = d[y]; }
  for (int y = 0; y < h; y++) { edt1(o + y * w, d, w, v, z); for (int x = 0; x < w; x++) o[y * w + x] = sqrtf(d[x]); }
  free(f); free(d); free(z); free(v); return o;
}
static void blur(float *a, float *tmp, int w, int h, int r) { /* rozmycie pudełkowe w obu osiach */
  float k = 1.0f / (2 * r + 1);
  for (int p = 0; p < 2; p++) {
    int n = p ? h : w, m = p ? w : h, sn = p ? w : 1, sm = p ? 1 : w;
    for (int j = 0; j < m; j++) {
      float *s = a + j * sm, sum = 0;
      for (int i = -r; i <= r; i++) sum += s[CLAMP(i, 0, n - 1) * sn];
      for (int i = 0; i < n; i++) { tmp[i] = sum * k; sum += s[CLAMP(i + r + 1, 0, n - 1) * sn] - s[CLAMP(i - r, 0, n - 1) * sn]; }
      for (int i = 0; i < n; i++) s[i * sn] = tmp[i];
    }
  }
}
void kxwa_clear(void) {
  free(W.tex); free(W.blk); free(fSd); free(fLv); free(fOp); free(fBed); free(fSoft); free(fFx); free(fFz); free(fSea);
  free(W.bly); free(W.lv16); free(sd8); free(fl8); W.bly = NULL; W.lv16 = NULL; sd8 = NULL; fl8 = NULL; bedFn = NULL;
  W.tex = W.blk = fSea = NULL; fSd = fLv = fOp = fBed = fSoft = fFx = fFz = NULL; W.w = W.h = 0; W.gen++; W.nboat = 0;
}
static uint8_t b8(float v, float a, float b) { v = (v - a) / (b - a); return (uint8_t)(CLAMP(v, 0, 1) * 255 + 0.5f); }

/* nurt: przepływ potencjalny od źródła do ujścia; ściany go nie przepuszczają, więc sam skręca z korytem */
static void flow_solve(const KxWaterTile *t, int w, int h, float *vx, float *vz) {
  int n = w * h; float *p = (float *)calloc((size_t)n, sizeof(float)); int *ci = (int *)malloc(sizeof(int) * n), nc = 0;
  if (!p || !ci) { free(p); free(ci); return; }
  for (int i = 0; i < n; i++) if (t[i].kind == KXWA_WATER) { if (t[i].flow == KXWA_SOURCE) p[i] = 1; else if (t[i].flow == KXWA_RIVER) { ci[nc++] = i; p[i] = 0.5f; } }
#define OPEN(j) (t[j].kind == KXWA_WATER && t[j].flow)
  for (int it = 0; it < 900 && nc; it++)
    for (int e = 0; e < nc; e++) {
      int i = ci[(it & 1) ? nc - 1 - e : e], x = i % w, z = i / w; float s = 0; int k = 0;
      if (x > 0 && OPEN(i - 1)) { s += p[i - 1]; k++; } if (x < w - 1 && OPEN(i + 1)) { s += p[i + 1]; k++; }
      if (z > 0 && OPEN(i - w)) { s += p[i - w]; k++; } if (z < h - 1 && OPEN(i + w)) { s += p[i + w]; k++; }
      if (k) p[i] += (s / k - p[i]) * 1.86f;
    }
  float mx = 1e-6f;
  for (int e = 0; e < nc; e++) {
    int i = ci[e], x = i % w, z = i / w; float gx = 0, gz = 0; int kx = 0, kz = 0;
    if (x > 0 && OPEN(i - 1)) { gx += p[i - 1] - p[i]; kx++; } if (x < w - 1 && OPEN(i + 1)) { gx += p[i] - p[i + 1]; kx++; }
    if (z > 0 && OPEN(i - w)) { gz += p[i - w] - p[i]; kz++; } if (z < h - 1 && OPEN(i + w)) { gz += p[i] - p[i + w]; kz++; }
    vx[i] = kx ? gx / 2 : 0; vz[i] = kz ? gz / 2 : 0;
  }
#undef OPEN
  /* prędkość typowa (mediana z grubsza): średnia po rzece = 1 */
  float av = 0; for (int e = 0; e < nc; e++) av += hypotf(vx[ci[e]], vz[ci[e]]);
  if (nc) mx = av / nc + 1e-9f;
  for (int e = 0; e < nc; e++) { vx[ci[e]] = CLAMP(vx[ci[e]] / mx, -2, 2); vz[ci[e]] = CLAMP(vz[ci[e]] / mx, -2, 2); }
  free(p); free(ci);
}

void kxwa_build(const KxWaterTile *t, int tw, int th, float x0, float z0) {
  kxwa_clear();
  int any = 0; for (int i = 0; i < tw * th && !any; i++) any = t[i].kind == KXWA_WATER;
  if (!any) return;
  int w = tw * Q, h = th * Q; size_t n = (size_t)w * h;
  uint8_t *m = (uint8_t *)calloc(n, 1);
  fSd = (float *)malloc(n * 4); fLv = (float *)malloc(n * 4); fOp = (float *)malloc(n * 4); fBed = (float *)malloc(n * 4); fSoft = (float *)malloc(n * 4);
  fFx = (float *)calloc((size_t)tw * th, 4); fFz = (float *)calloc((size_t)tw * th, 4); fSea = (uint8_t *)calloc(n, 1); W.tex = (uint8_t *)malloc(n * 8);
  float *slope = (float *)malloc(n * 4), *tmp = (float *)malloc(sizeof(float) * (w + h)), *fr = (float *)malloc(n * 4);
  if (!m || !fSd || !fLv || !fOp || !fBed || !fSoft || !fFx || !fFz || !fSea || !W.tex || !slope || !tmp || !fr) { free(m); free(slope); free(tmp); free(fr); kxwa_clear(); return; }
  for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) { const KxWaterTile *c = &t[z / Q * tw + x / Q]; int i = z * w + x; m[i] = c->kind == KXWA_WATER ? 1 : c->kind == KXWA_SOFT ? 2 : 4; slope[i] = c->kind == KXWA_SOFT ? c->slope : 0; fLv[i] = c->kind == KXWA_WATER ? c->level : 1e9f; fSea[i] = c->kind == KXWA_WATER ? c->sea : 0; }
  /* poziom i rodzaj akwenu rozchodzą się z wody na brzegi */
  for (int pass = 0; pass < 12 * Q; pass++) {
    int ch = 0;
    for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) {
      int i = z * w + x; if (fLv[i] < 1e8f) continue;
      static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (int k = 0; k < 4; k++) { int a = x + D[k][0], b = z + D[k][1]; if (a < 0 || b < 0 || a >= w || b >= h) continue; float v = fLv[b * w + a]; if (v < 1e8f) { fr[i] = v; m[i] |= 16; if (fSea[b * w + a]) m[i] |= 32; break; } }
    }
    for (size_t i = 0; i < n; i++) if (m[i] & 16) { fLv[i] = fr[i]; if (m[i] & 32) fSea[i] = 1; m[i] &= 15; ch = 1; }
    if (!ch) break;
  }
  float *dw = edt(m, 1, w, h), *dl = edt(m, 6, w, h), *ds = edt(m, 2, w, h), *dh = edt(m, 4, w, h);
  if (!dw || !dl || !ds || !dh) { free(dw); free(dl); free(ds); free(dh); free(m); free(slope); free(tmp); free(fr); kxwa_clear(); return; }
  float iq = 1.0f / Q;
  for (size_t i = 0; i < n; i++) fSd[i] = (m[i] & 1 ? dl[i] - 0.5f : 0.5f - dw[i]) * iq;
  /* linia łagodnego brzegu bez schodków z kafli; przy murach zostaje dokładna */
  memcpy(fr, fSd, n * 4); for (int p = 0; p < 3; p++) blur(fr, tmp, w, h, 2);
  for (size_t i = 0; i < n; i++) { float s = m[i] & 1 ? ds[i] : dw[i], k = CLAMP((dh[i] * iq - 1.0f) / 2.0f, 0, 1) * CLAMP((9 - s * iq) / 3, 0, 1); fSd[i] += (fr[i] - fSd[i]) * k; }
  for (int p = 0; p < 2; p++) blur(slope, tmp, w, h, 4);
  W.w = w; W.h = h; W.x0 = x0; W.z0 = z0; W.q = Q; W.bs = 16;
  for (size_t i = 0; i < n; i++) {
    float lv = fLv[i], sd = fSd[i], hd = dh[i] * iq, sf;
    if (lv > 1e8f) { fLv[i] = -99; fSd[i] = -99; fOp[i] = 0; fBed[i] = 0; fSoft[i] = 12; continue; }
    int flow = t[(int)(i / w) / Q * tw + (int)(i % w) / Q].flow;
    if (m[i] & 1) { sf = ds[i] * iq; if (sf < hd) sf = fmaxf(sd, 0); } else sf = m[i] & 2 ? fminf(sd, 0) : 12; /* odległość od łagodnego brzegu */
    fSoft[i] = fminf(sf, 12);
    fOp[i] = fSea[i] ? 0.10f + 0.90f * powf(CLAMP((sd - 1) / 26, 0, 1), 0.8f) : fminf(0.10f, 0.03f + 0.02f * fmaxf(sd, 0));
    /* dno: od łagodnego brzegu schodzi stopniowo, przy murze jest od razu głęboko; ląd przy łagodnym brzegu ma przedłużenie tego samego stoku */
    if (sd <= 0) { float p = CLAMP(-sd / fmaxf(slope[i], 1.2f), 0, 1); fBed[i] = lv * powf(1 - p, 1.4f); }
    else { float dep = fSea[i] ? 3.4f : flow || hd < 6 ? 2.3f : 1.1f, a = 0.24f * fmaxf(sf, 0); fBed[i] = lv - fminf(dep, a * (1 + 0.22f * a)); }
  }
  flow_solve(t, tw, th, fFx, fFz);
  for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) {
    size_t i = (size_t)z * w + x; int j = z / Q * tw + x / Q; uint8_t *a = &W.tex[i * 4], *b = &W.tex[(n + i) * 4];
    a[0] = b8(fSd[i], SDMIN, SDMAX); a[1] = b8(fLv[i], LVMIN, LVMAX); a[2] = b8(fOp[i], 0, 1); a[3] = b8(fLv[i] - fBed[i], 0, DEPMAX);
    b[0] = b8(fFx[j], -FLMAX, FLMAX); b[1] = b8(fFz[j], -FLMAX, FLMAX); b[2] = b8(fSoft[i], SDMIN, SDMAX); b[3] = fSea[i] ? 255 : 0;
  }
  W.bw = (tw + 15) / 16; W.bh = (th + 15) / 16; W.blk = (uint8_t *)calloc((size_t)W.bw * W.bh, 1);
  for (int z = 0; z < th; z++) for (int x = 0; x < tw; x++) if (t[z * tw + x].kind == KXWA_WATER && W.blk) W.blk[z / 16 * W.bw + x / 16] |= 1 | (x == 0 || z == 0 || x == tw - 1 || z == th - 1 ? 2 : 0); /* 2: ciągnie się poza mapę */
  free(dw); free(dl); free(ds); free(dh); free(m); free(slope); free(tmp); free(fr); W.gen++;
  if (W.river[3] <= 0) { static const float r[4] = {0.019f, 0.029f, 0.017f, 2.3f}, s[4] = {0.010f, 0.036f, 0.043f, 1.15f}; kxwa_color(r, s); }
}
void kxwa_color(const float *r, const float *s) { memcpy(W.river, r, sizeof W.river); memcpy(W.sea, s, sizeof W.sea); }

void kxwa_update(float dt, float wind, float dx, float dz) {
  static const float LEN[KXWA_NW] = {11.5f, 7.9f, 5.3f, 3.7f, 2.45f, 1.7f}, AMP[KXWA_NW] = {0.30f, 0.26f, 0.17f, 0.12f, 0.085f, 0.065f}, TURN[KXWA_NW] = {0.0f, 0.42f, -0.58f, 0.85f, -1.05f, 0.25f};
  static float ph[KXWA_NW], ps;
  W.t += dt; W.wind += (wind - W.wind) * fminf(1, dt * 0.25f); /* fala rozkołysuje się i cichnie powoli */
  float l = sqrtf(dx * dx + dz * dz), a0 = l > 1e-4f ? atan2f(dz, dx) : 3.14159f, wk = CLAMP(W.wind, 0, 1.2f);
  for (int i = 0; i < KXWA_NW; i++) {
    float k = 6.2831853f / LEN[i], a = a0 + TURN[i]; ph[i] += sqrtf(5.16f * k) * dt; if (ph[i] > 6.2831853f) ph[i] -= 6.2831853f;
    W.wave[i][0] = cosf(a) * k; W.wave[i][1] = sinf(a) * k; W.wave[i][2] = -ph[i]; W.wave[i][3] = AMP[i] * (i < 2 ? 0.10f + 0.90f * wk * wk : 0.20f + 0.80f * wk);
  }
  ps += dt * (1.15f + 0.35f * wk); if (ps > 62.831853f) ps -= 62.831853f;
  W.surf[0] = 1.75f; W.surf[1] = ps; W.surf[2] = 0.045f + 0.085f * wk; W.surf[3] = wk;
  for (int i = 0; i < KXWA_NRING; i++) if (W.ring[i][3] > 0) { W.ring[i][2] += dt; if (W.ring[i][2] > 4.5f) W.ring[i][3] = 0; }
  W.nboat = 0;
}
void kxwa_ring(float x, float z, float k) { float *r = W.ring[ringN++ % KXWA_NRING]; r[0] = x; r[1] = z; r[2] = 0; r[3] = k; }
void kxwa_boat(float x, float z, float dx, float dz, float v, float len, float wid) {
  if (W.nboat >= KXWA_NBOAT || !W.w) return;
  float *b = W.boat[W.nboat++]; b[0] = x; b[1] = z; b[2] = dx; b[3] = dz; b[4] = v; b[5] = len; b[6] = wid; b[7] = kxwa_level(x, z);
}

void kxwa_field(const KxWaterField *f) {
  kxwa_clear();
  int w = f->w, h = f->h; size_t n = (size_t)w * h;
  W.tex = (uint8_t *)malloc(n * 8); W.lv16 = (uint16_t *)malloc(n * 2); sd8 = (int8_t *)malloc(n);
  W.bs = 32; W.bw = (int)ceilf(w / f->q / W.bs); W.bh = (int)ceilf(h / f->q / W.bs); W.blk = (uint8_t *)calloc((size_t)W.bw * W.bh, 1); W.bly = (int8_t *)calloc((size_t)W.bw * W.bh, 1);
  if (!W.tex || !W.lv16 || !sd8 || !W.blk || !W.bly) { kxwa_clear(); return; }
  W.lv0 = 1e9f; W.lv1 = -1e9f; for (size_t i = 0; i < n; i++) if (f->sd[i] > -8) { W.lv0 = fminf(W.lv0, f->lv[i]); W.lv1 = fmaxf(W.lv1, f->lv[i]); }
  if (W.lv1 < W.lv0) { kxwa_clear(); return; }
  W.lv1 += 0.01f;
  if (f->flow) { flw = f->fw; flh = f->fh; fl8 = (int8_t *)malloc((size_t)flw * flh * 2); if (fl8) memcpy(fl8, f->flow, (size_t)flw * flh * 2); }
  W.w = w; W.h = h; W.x0 = f->x0; W.z0 = f->z0; W.q = f->q; bedFn = f->bed; bedCtx = f->ctx;
  for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) {
    size_t i = (size_t)z * w + x; float sd = f->sd[i], lv = f->lv[i]; int sea = f->kind[i] & 1, wall = f->kind[i] & 2; uint8_t *a = &W.tex[i * 4], *b = &W.tex[(n + i) * 4];
    sd8[i] = (int8_t)CLAMP(sd * 8, -127, 127); W.lv16[i] = (uint16_t)(CLAMP((lv - W.lv0) / (W.lv1 - W.lv0), 0, 1) * 65535);
    float X = W.x0 + (x + 0.5f) / W.q, Z = W.z0 + (z + 0.5f) / W.q;
    a[0] = b8(sd, SDMIN, SDMAX); a[1] = b8(lv, LVMIN, LVMAX);
    a[2] = b8(sea ? 0.10f + 0.90f * powf(CLAMP((sd - 1) / 14.5f, 0, 1), 0.8f) : fminf(0.10f, 0.03f + 0.02f * fmaxf(sd, 0)), 0, 1);
    a[3] = sd > -3 ? b8(lv - (wall && sd > 0 ? lv - (sea ? 3.4f : 2.3f) : f->bed(f->ctx, X, Z)), 0, DEPMAX) : 0;
    b[0] = b[1] = b8(0, -FLMAX, FLMAX); if (fl8) { const int8_t *q = &fl8[((size_t)(z * (long)flh / h) * flw + (size_t)(x * (long)flw / w)) * 2]; b[0] = b8(q[0] / 60.0f, -FLMAX, FLMAX); b[1] = b8(q[1] / 60.0f, -FLMAX, FLMAX); }
    b[2] = b8(wall ? 12 : sd, SDMIN, SDMAX); b[3] = sea ? 255 : 0;
    if (sd > -0.5f) { int bi = (int)((x + 0.5f) / W.q / W.bs), bj = (int)((z + 0.5f) / W.q / W.bs), k = bj * W.bw + bi; W.blk[k] |= 1 | (x == 0 || z == 0 || x == w - 1 || z == h - 1 ? 2 : 0); W.bly[k] = (int8_t)CLAMP(lv * 2, -127, 127); }
  }
  W.gen++;
  if (W.river[3] <= 0) { static const float r[4] = {0.019f, 0.029f, 0.017f, 2.3f}, s[4] = {0.010f, 0.036f, 0.043f, 1.15f}; kxwa_color(r, s); }
}

/* ---- odczyt pól: próbka leży w środku komórki, tak samo jak texel */
typedef struct { int i, w; float a, b; } Tap;
static Tap tap(float x, float z) {
  float u = (x - W.x0) * W.q - 0.5f, v = (z - W.z0) * W.q - 0.5f; u = CLAMP(u, 0, W.w - 1.001f); v = CLAMP(v, 0, W.h - 1.001f);
  Tap t = {(int)v * W.w + (int)u, W.w, u - (int)u, v - (int)v}; return t;
}
#define TAP(p, st) ((p[0] * (1 - t.a) + p[st] * t.a) * (1 - t.b) + (p[t.w * (st)] * (1 - t.a) + p[(t.w + 1) * (st)] * t.a) * t.b)
static float tb(int layer, int c, float x, float z, float lo, float hi) { Tap t = tap(x, z); const uint8_t *p = &W.tex[((size_t)W.w * W.h * (size_t)layer + (size_t)t.i) * 4 + (size_t)c]; return lo + (hi - lo) * TAP(p, 4) / 255; }
static float smp(const float *f, float x, float z) {
  float u = (x - W.x0) * Q - 0.5f, v = (z - W.z0) * Q - 0.5f; u = CLAMP(u, 0, W.w - 1.001f); v = CLAMP(v, 0, W.h - 1.001f);
  int i = (int)u, j = (int)v; float a = u - i, b = v - j; const float *p = f + j * W.w + i;
  return (p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[W.w] * (1 - a) + p[W.w + 1] * a) * b;
}
static int dry(float x, float z) { if (!W.w) return 1; if (W.lv16) return kxwa_sd(x, z) < -8; int i = (int)CLAMP((x - W.x0) * Q, 0, W.w - 1), j = (int)CLAMP((z - W.z0) * Q, 0, W.h - 1); return fLv[j * W.w + i] < -90; }
float kxwa_sd(float x, float z) { if (W.lv16) { Tap t = tap(x, z); const int8_t *p = &sd8[t.i]; return TAP(p, 1) / 8; } return dry(x, z) ? -99 : smp(fSd, x, z); }
float kxwa_level(float x, float z) { if (dry(x, z)) return -99; if (W.lv16) { Tap t = tap(x, z); const uint16_t *p = &W.lv16[t.i]; return W.lv0 + (W.lv1 - W.lv0) * TAP(p, 1) / 65535; } int i = (int)CLAMP((x - W.x0) * Q, 0, W.w - 1), j = (int)CLAMP((z - W.z0) * Q, 0, W.h - 1); return fLv[j * W.w + i]; }
int kxwa_big(float x, float z) { if (!W.w) return 0; if (W.lv16) return tb(1, 3, x, z, 0, 1) > 0.5f; int i = (int)CLAMP((x - W.x0) * Q, 0, W.w - 1), j = (int)CLAMP((z - W.z0) * Q, 0, W.h - 1); return fSea[j * W.w + i]; }
float kxwa_bed(float x, float z) { if (W.lv16) { float lv = kxwa_level(x, z), g = bedFn(bedCtx, x, z), sd = kxwa_sd(x, z); return sd > 0 ? fminf(g, lv - tb(0, 3, x, z, 0, DEPMAX)) : g; } return dry(x, z) ? 0 : smp(fBed, x, z); }
/* musi liczyć to samo co wave_h w render_woda.h */
static float surf_h(float x, float z, float sf, float sea) {
  float e = sf > 7.5f ? 0 : 1 - fmaxf(0, sf - 1.5f) / 6.0f; if (e <= 0 || sf > 90) return 0;
  float ph = W.surf[0] * sf + W.surf[1] + 1.25f * sinf(x * 0.23f + z * 0.31f) + 0.8f * sinf(z * 0.71f - x * 0.13f), c = 0.5f + 0.5f * cosf(ph);
  return W.surf[2] * (sea > 0.5f ? 1 : 0.10f) * e * (c * c * 1.7f - 0.55f);
}
static float raw_h(float x, float z) {
  float op = W.lv16 ? tb(0, 2, x, z, 0, 1) : smp(fOp, x, z), s = 0;
  for (int i = 0; i < KXWA_NW; i++) { const float *w = W.wave[i]; float c = cosf(w[0] * x + w[1] * z + w[2]); s += w[3] * (c + 0.18f * (2 * c * c - 1)); }
  if (W.lv16) return s * op + surf_h(x, z, tb(1, 2, x, z, SDMIN, SDMAX), tb(1, 3, x, z, 0, 1) > 0.5f ? 1.0f : 0.0f);
  int i = (int)CLAMP((x - W.x0) * Q, 0, W.w - 1), j = (int)CLAMP((z - W.z0) * Q, 0, W.h - 1);
  return s * op + surf_h(x, z, smp(fSoft, x, z), fSea[j * W.w + i] ? 1.0f : 0.0f);
}
float kxwa_h(float x, float z) { if (dry(x, z)) return -99; return kxwa_level(x, z) + raw_h(x, z); }
V3 kxwa_n(float x, float z) {
  if (dry(x, z)) return v3(0, 1, 0);
  float e = 0.25f; return v3norm(v3(raw_h(x - e, z) - raw_h(x + e, z), 2 * e, raw_h(x, z - e) - raw_h(x, z + e)));
}
void kxwa_flow(float x, float z, float *vx, float *vz) {
  *vx = *vz = 0; if (W.lv16) { if (fl8 && kxwa_sd(x, z) > 0) { *vx = tb(1, 0, x, z, -FLMAX, FLMAX); *vz = tb(1, 1, x, z, -FLMAX, FLMAX); } return; }
  if (dry(x, z) || !fFx) return;
  int tw = W.w / Q, i = (int)CLAMP(x - W.x0, 0, tw - 1), j = (int)CLAMP(z - W.z0, 0, W.h / Q - 1); *vx = fFx[j * tw + i]; *vz = fFz[j * tw + i];
}
