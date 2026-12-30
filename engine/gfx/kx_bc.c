/* KroniX Engine — kompresja BC3 / BC5. Blok 4x4: kolor jako dwa końce odcinka 5:6:5 i 16 dwubitowych indeksów, alfa i normalne jako dwa bajty i 16 trzybitowych indeksów. */
#include "kx_bc.h"
#include <string.h>
#include <math.h>

static uint8_t JED5[256][2], JED6[256][2]; /* jednolity blok: para końców, której punkt w 1/3 daje dokładnie tę wartość */
static int x5(int v) { return v << 3 | v >> 2; }
static int x6(int v) { return v << 2 | v >> 4; }
void kx_bc_init(void) {
  for (int v = 0; v < 256; v++) for (int six = 0; six < 2; six++) {
    int best = 1 << 20, n = six ? 64 : 32;
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) { int A = six ? x6(a) : x5(a), B = six ? x6(b) : x5(b), e = (2 * A + B) / 3 - v; e = (e < 0 ? -e : e) * 100 + (A > B ? A - B : B - A) * 3; if (e < best) { best = e; (six ? JED6 : JED5)[v][0] = (uint8_t)a; (six ? JED6 : JED5)[v][1] = (uint8_t)b; } }
  }
}
size_t kx_bc_size(int w, int h) { return (size_t)((w + 3) / 4) * ((h + 3) / 4) * 16; }

static void bc4(const uint8_t *v, int st, uint8_t *o) { /* 16 wartości co st bajtów */
  int lo = 255, hi = 0; for (int i = 0; i < 16; i++) { int a = v[i * st]; if (a < lo) lo = a; if (a > hi) hi = a; }
  o[0] = (uint8_t)hi; o[1] = (uint8_t)lo; memset(o + 2, 0, 6); int d = hi - lo; if (!d) return;
  uint64_t b = 0;
  for (int i = 0; i < 16; i++) { int t = ((v[i * st] - lo) * 14 + d) / (2 * d); b |= (uint64_t)(t == 7 ? 0 : t == 0 ? 1 : 8 - t) << (i * 3); }
  for (int i = 0; i < 6; i++) o[2 + i] = (uint8_t)(b >> (i * 8));
}
static int q5(float v) { int i = (int)(v * (31 / 255.0f) + 0.5f); return i < 0 ? 0 : i > 31 ? 31 : i; }
static int q6(float v) { int i = (int)(v * (63 / 255.0f) + 0.5f); return i < 0 ? 0 : i > 63 ? 63 : i; }
static unsigned pak(const float *c) { return (unsigned)(q5(c[0]) << 11 | q6(c[1]) << 5 | q5(c[2])); }
static void roz(unsigned c, int *o) { o[0] = x5(c >> 11 & 31); o[1] = x6(c >> 5 & 63); o[2] = x5(c & 31); }
static int dobierz(const uint8_t (*p)[4], unsigned c0, unsigned c1, uint32_t *idx) { /* najbliższa z czterech barw; zwraca sumę kwadratów błędu */
  int k[4][3]; roz(c0, k[0]); roz(c1, k[1]); for (int c = 0; c < 3; c++) { k[2][c] = (2 * k[0][c] + k[1][c]) / 3; k[3][c] = (k[0][c] + 2 * k[1][c]) / 3; }
  uint32_t m = 0; int sum = 0;
  for (int i = 0; i < 16; i++) { int be = 1 << 30, b = 0; for (int j = 0; j < 4; j++) { int r = p[i][0] - k[j][0], g = p[i][1] - k[j][1], q = p[i][2] - k[j][2], e = r * r + g * g + q * q; if (e < be) { be = e; b = j; } } m |= (uint32_t)b << (i * 2); sum += be; }
  *idx = m; return sum;
}
static void bc1(const uint8_t (*p)[4], uint8_t *o) {
  int s[3] = {0, 0, 0}, mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0}; for (int i = 0; i < 16; i++) for (int c = 0; c < 3; c++) { int v = p[i][c]; s[c] += v; if (v < mn[c]) mn[c] = v; if (v > mx[c]) mx[c] = v; }
  unsigned c0, c1; uint32_t idx;
  if (mx[0] - mn[0] + mx[1] - mn[1] + mx[2] - mn[2] == 0) { c0 = (unsigned)(JED5[mn[0]][0] << 11 | JED6[mn[1]][0] << 5 | JED5[mn[2]][0]); c1 = (unsigned)(JED5[mn[0]][1] << 11 | JED6[mn[1]][1] << 5 | JED5[mn[2]][1]); idx = 0xAAAAAAAAu; }
  else {
    float av[3] = {s[0] / 16.0f, s[1] / 16.0f, s[2] / 16.0f}, C[6] = {0}, ax[3] = {(float)(mx[0] - mn[0]) + 0.01f, (float)(mx[1] - mn[1]) + 0.02f, (float)(mx[2] - mn[2]) + 0.01f};
    for (int i = 0; i < 16; i++) { float r = p[i][0] - av[0], g = p[i][1] - av[1], b = p[i][2] - av[2]; C[0] += r * r; C[1] += r * g; C[2] += r * b; C[3] += g * g; C[4] += g * b; C[5] += b * b; }
    if (C[1] < 0 && C[3] >= C[0]) ax[0] = -ax[0]; if (C[4] < 0) ax[2] = -ax[2];
    for (int it = 0; it < 5; it++) { float x = ax[0] * C[0] + ax[1] * C[1] + ax[2] * C[2], y = ax[0] * C[1] + ax[1] * C[3] + ax[2] * C[4], z = ax[0] * C[2] + ax[1] * C[4] + ax[2] * C[5], l = fmaxf(fabsf(x), fmaxf(fabsf(y), fabsf(z))); if (l < 1e-6f) break; ax[0] = x / l; ax[1] = y / l; ax[2] = z / l; }
    float l = 1 / sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2] + 1e-12f), a = 1e9f, b = -1e9f; for (int c = 0; c < 3; c++) ax[c] *= l;
    for (int i = 0; i < 16; i++) { float t = (p[i][0] - av[0]) * ax[0] + (p[i][1] - av[1]) * ax[1] + (p[i][2] - av[2]) * ax[2]; if (t < a) a = t; if (t > b) b = t; }
    float in = (b - a) / 32, e0[3], e1[3]; for (int c = 0; c < 3; c++) { e0[c] = av[c] + ax[c] * (b - in); e1[c] = av[c] + ax[c] * (a + in); }
    c0 = pak(e0); c1 = pak(e1); int er = dobierz(p, c0, c1, &idx);
    for (int it = 0; it < 2 && er > 48; it++) { /* końce odcinka najlepsze dla wybranych indeksów */
      static const float W[4] = {1, 0, 2 / 3.0f, 1 / 3.0f}; float aa = 0, bb = 0, ab = 0, x[3] = {0}, y[3] = {0};
      for (int i = 0; i < 16; i++) { float w = W[idx >> (i * 2) & 3], u = 1 - w; aa += w * w; bb += u * u; ab += w * u; for (int c = 0; c < 3; c++) { x[c] += w * p[i][c]; y[c] += u * p[i][c]; } }
      float det = aa * bb - ab * ab; if (det < 1e-3f) break; det = 1 / det; for (int c = 0; c < 3; c++) { e0[c] = (x[c] * bb - y[c] * ab) * det; e1[c] = (y[c] * aa - x[c] * ab) * det; }
      unsigned n0 = pak(e0), n1 = pak(e1); uint32_t ni; int ne = dobierz(p, n0, n1, &ni); if (ne >= er) break; er = ne; c0 = n0; c1 = n1; idx = ni;
    }
  }
  if (c0 < c1) { unsigned t = c0; c0 = c1; c1 = t; idx ^= 0x55555555u; }
  o[0] = (uint8_t)c0; o[1] = (uint8_t)(c0 >> 8); o[2] = (uint8_t)c1; o[3] = (uint8_t)(c1 >> 8); for (int i = 0; i < 4; i++) o[4 + i] = (uint8_t)(idx >> (i * 8));
}
void kx_bc3(const uint8_t *px, int w, int h, uint8_t *o) {
  uint8_t b[16][4];
  for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, o += 16) {
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) memcpy(b[j * 4 + i], px + ((size_t)(y + j < h ? y + j : h - 1) * w + (x + i < w ? x + i : w - 1)) * 4, 4);
    bc4(&b[0][3], 4, o); bc1((const uint8_t (*)[4])b, o + 8);
  }
}
void kx_bc5(const uint8_t *px, int w, int h, uint8_t *o) {
  uint8_t b[16][2];
  for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, o += 16) {
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) memcpy(b[j * 4 + i], px + ((size_t)(y + j < h ? y + j : h - 1) * w + (x + i < w ? x + i : w - 1)) * 2, 2);
    bc4(&b[0][0], 2, o); bc4(&b[0][1], 2, o + 8);
  }
}
void kx_bc3_decode(const uint8_t *p, int w, int h, uint8_t *o) {
  for (int y = 0; y < h; y += 4) for (int x = 0; x < w; x += 4, p += 16) {
    int al[8] = {p[0], p[1]}, k[4][3]; for (int i = 1; i < 7; i++) al[i + 1] = p[0] > p[1] ? ((7 - i) * p[0] + i * p[1]) / 7 : p[0]; uint64_t b = 0; for (int i = 0; i < 6; i++) b |= (uint64_t)p[2 + i] << (i * 8);
    roz(p[8] | p[9] << 8, k[0]); roz(p[10] | p[11] << 8, k[1]); for (int c = 0; c < 3; c++) { k[2][c] = (2 * k[0][c] + k[1][c]) / 3; k[3][c] = (k[0][c] + 2 * k[1][c]) / 3; }
    for (int i = 0; i < 16; i++) { int X = x + (i & 3), Y = y + (i >> 2); if (X >= w || Y >= h) continue; uint8_t *q = o + ((size_t)Y * w + X) * 4; const int *c = k[p[12 + (i >> 2)] >> ((i & 3) * 2) & 3]; q[0] = (uint8_t)c[0]; q[1] = (uint8_t)c[1]; q[2] = (uint8_t)c[2]; q[3] = (uint8_t)al[b >> (i * 3) & 7]; }
  }
}
