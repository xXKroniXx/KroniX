/* KroniX Engine — narzędzia proceduralnych tekstur: płótno 512x512 RGBA+wysokość, szum zawijany
 * (value noise, fBm, Worley), prostokąty, koła, relief z mapy wysokości, ziarno, napisy z atlasu SDF,
 * składanie warstw w tablicę tekstur GPU. Gra rysuje warstwy, silnik robi resztę. */
#include "kx.h"
#include "kx_proc.h"
#include "font_data.h"
#include "kx_img.h"
#include "kx_bc.h"
#include "kx_jobs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define N KXP_N
#define HX(x, y) kxp_hgt[(((y) & (N - 1)) * N) + ((x) & (N - 1))]
#define PX(x, y) kxp_img[(((y) & (N - 1)) * N) + ((x) & (N - 1))]
KX_TLS KxC4 *kxp_img; /* każdy wątek rysuje na własnym płótnie */
KX_TLS float *kxp_hgt;
const unsigned char *(*kxp_asset)(const char *name, int *len);
static uint8_t *atlasA;
static uint8_t *layers;
static int nlayers;
enum { NLEV = 10 };                          /* 512, 256 .. 1 */
static uint8_t *bcC[NLEV], *bcN[NLEV];       /* warstwy skompresowane, poziom po poziomie: gotowe do wysłania jednym poleceniem */
static int bcOn;
static size_t bcs(int l) { return kx_bc_size(N >> l, N >> l); }

void kxp_begin(void) {
  kxp_img = (KxC4 *)malloc(sizeof(KxC4) * N * N);
  kxp_hgt = (float *)malloc(sizeof(float) * N * N);
  int na = FONT_ATLAS_W * FONT_ATLAS_H;
  atlasA = (uint8_t *)malloc(na);
  int o = 0;
  for (int i = 0; i + 1 < FONT_RLE_LEN && o < na; i += 2)
    for (int k = 0; k < FONT_RLE[i + 1] && o < na; k++) atlasA[o++] = FONT_RLE[i];
}
void kxp_end(void) {
  free(kxp_img); free(kxp_hgt); free(atlasA); free(layers);
  kxp_img = NULL; kxp_hgt = NULL; atlasA = NULL; layers = NULL;
}
static uint8_t *nrms;     /* RG na warstwę */
static KX_TLS float *scanN; /* normalne skanu dla bieżącej warstwy */
static KX_TLS int scanOn;
static KX_TLS float nrmK;
static unsigned nrmTex;
void kxp_normal(float strength) { nrmK = strength; }
unsigned kxp_normals(void) { return nrmTex; }
void kxp_layers_begin(int n) {
  nlayers = n; bcOn = g_render && !getenv("KX_DUMP_LAYER") && !getenv("KRONIX_DUMP_TEX") && r_texbc_ok();
  if (bcOn) { kx_bc_init(); for (int l = 0; l < NLEV; l++) { bcC[l] = (uint8_t *)malloc(bcs(l) * n); bcN[l] = (uint8_t *)malloc(bcs(l) * n); } }
  else { layers = (uint8_t *)malloc((size_t)N * N * 4 * n); nrms = (uint8_t *)malloc((size_t)N * N * 2 * n); }
  scanN = (float *)malloc(sizeof(float) * 2 * N * N);
  scanOn = 0; nrmK = 0;
  for (int i = 0; i < N * N; i++) kxp_hgt[i] = 1;
}
static KX_TLS float scanSat = 1;
void kxp_scan_saturation(float k) { scanSat = k; } /* na następny skan: 1 = kolory zdjęcia, 0 = sam odcień docelowy */
static KX_TLS float scanEven;
void kxp_scan_even(float k) { scanEven = k; } /* na następny skan: 1 = bez plam większych niż splot */
/* odejmuje od obrazu jego rozmytą wersję (zawijaną na brzegach): zostaje sam splot, znikają zagniecenia i cienie ze zdjęcia */
static void even(uint8_t *px, int ch, float k) {
  const int R = N / 26; float *a = (float *)malloc(sizeof(float) * N * N), *b = (float *)malloc(sizeof(float) * N * N);
  for (int q = 0; q < ch; q++) {
    double av = 0; for (int i = 0; i < N * N; i++) { a[i] = px[i * 3 + q]; av += a[i]; } av /= N * N;
    for (int pass = 0; pass < 4; pass++) { /* dwa razy w poziomie i w pionie */
      for (int l = 0; l < N; l++) { double s = 0; for (int t = -R; t <= R; t++) s += pass & 1 ? a[(t & (N - 1)) * N + l] : a[l * N + (t & (N - 1))];
        for (int t = 0; t < N; t++) { int o = pass & 1 ? t * N + l : l * N + t, in = (t + R + 1) & (N - 1), ou = (t - R) & (N - 1); b[o] = (float)(s / (2 * R + 1)); s += pass & 1 ? a[in * N + l] - a[ou * N + l] : a[l * N + in] - a[l * N + ou]; } }
      float *z = a; a = b; b = z;
    }
    for (int i = 0; i < N * N; i++) { float v = px[i * 3 + q] - k * (a[i] - (float)av); px[i * 3 + q] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f); }
  }
  free(a); free(b);
}
int kxp_scan(const char *name, uint32_t mean, float detail, int rep, float nstr) {
  float sat = scanSat, ev = scanEven; scanSat = 1; scanEven = 0;
  char fn[64];
  int len = 0, w = 0, h = 0, w2 = 0, h2 = 0;
  snprintf(fn, sizeof fn, "%s_c.jpg", name);
  const unsigned char *d = kxp_asset ? kxp_asset(fn, &len) : NULL;
  uint8_t *c = kx_jpg(d, len, &w, &h, 3);
  snprintf(fn, sizeof fn, "%s_n.jpg", name);
  d = kxp_asset ? kxp_asset(fn, &len) : NULL;
  uint8_t *n = kx_jpg(d, len, &w2, &h2, 3);
  if (!c || !n || w != N || h != N || w2 != N || h2 != N) { kx_jpg_free(c); kx_jpg_free(n); return 0; }
  if (ev > 0) { even(c, 3, ev); even(n, 2, ev); }
  double m[3] = {0, 0, 0};
  for (int i = 0; i < N * N; i++) for (int k = 0; k < 3; k++) m[k] += c[i * 3 + k];
  float av[3], k3[3], lum;
  for (int k = 0; k < 3; k++) av[k] = (float)(m[k] / (N * N) / 255) + 1e-4f;
  lum = av[0] * 0.3f + av[1] * 0.59f + av[2] * 0.11f;
  KxC4 tgt = kxp_rgb(mean);
  float t3[3] = {tgt.r, tgt.g, tgt.b};
  for (int k = 0; k < 3; k++) k3[k] = mean ? t3[k] / av[k] : 1;
  /* mocno barwny skan (np. pomarańczowe sukno) na szary cel: bierzemy samą jasność, inaczej rośnie szum JPG */
  float kmx = fmaxf(k3[0], fmaxf(k3[1], k3[2])), kmn = fminf(k3[0], fminf(k3[1], k3[2]));
  int mono = mean && kmx > kmn * 2.2f;
  if (rep < 1) rep = 1;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float s[6] = {0, 0, 0, 0, 0, 0};
      for (int j = 0; j < rep; j++) /* uśrednienie bloku rep x rep zamiast gubienia pikseli */
        for (int i = 0; i < rep; i++) {
          int o = ((((y * rep + j) & (N - 1)) * N) + ((x * rep + i) & (N - 1))) * 3;
          for (int k = 0; k < 3; k++) { s[k] += c[o + k]; s[3 + k] += n[o + k]; }
        }
      float q = 1.0f / (rep * rep * 255.0f);
      for (int k = 0; k < 6; k++) s[k] *= q;
      KxC4 *p = &PX(x, y);
      if (detail < 0 && mono) { float l = (s[0] * 0.3f + s[1] * 0.59f + s[2] * 0.11f) / lum; p->r = l * t3[0]; p->g = l * t3[1]; p->b = l * t3[2]; p->a = 1 - s[5]; }
      else if (detail < 0) { float l = (s[0] * 0.3f + s[1] * 0.59f + s[2] * 0.11f) / lum * (1 - sat); if (!mean) l = 0; p->r = s[0] * k3[0] * (mean ? sat : 1) + l * t3[0]; p->g = s[1] * k3[1] * (mean ? sat : 1) + l * t3[1]; p->b = s[2] * k3[2] * (mean ? sat : 1) + l * t3[2]; p->a = 1 - s[5]; }
      else {
        if (p->a > 0.93f) { scanN[(y * N + x) * 2] = scanN[(y * N + x) * 2 + 1] = 0; continue; } /* szyby i lustra bez faktury skanu */
        float l = (s[0] * 0.3f + s[1] * 0.59f + s[2] * 0.11f) / lum, f = 1 + (l - 1) * detail;
        p->r *= f; p->g *= f; p->b *= f;
      }
      scanN[(y * N + x) * 2] = (s[3] * 2 - 1) * nstr; scanN[(y * N + x) * 2 + 1] = (s[4] * 2 - 1) * nstr;
    }
  scanOn = 1;
  kx_jpg_free(c); kx_jpg_free(n);
  return 1;
}
static uint8_t cutout[256];
void kxp_layer_cutout(int L) { if (L >= 0 && L < 256) cutout[L] = 1; }
/* cała warstwa z pomniejszeniami od razu skompresowana. Pomniejszenia liczone w świetle, a nie w kodzie sRGB; warstwa z testem alfa zachowuje na każdym
 * poziomie to samo krycie (liście i kraty nie znikają z daleka) */
static void bc_store(int L, uint8_t *c, uint8_t *g) {
  kx_bc3(c, N, N, bcC[0] + bcs(0) * L); kx_bc5(g, N, N, bcN[0] + bcs(0) * L);
  float *a = (float *)malloc(sizeof(float) * 4 * N * N); double cov = 0; int n = N;
  for (int i = 0; i < N * N; i++) { for (int k = 0; k < 3; k++) { float v = c[i * 4 + k] / 255.0f; a[i * 4 + k] = v * v; } a[i * 4 + 3] = c[i * 4 + 3] / 255.0f; cov += c[i * 4 + 3] >= 128; }
  cov /= N * N;
  for (int l = 1; l < NLEV; l++) {
    n /= 2; float hi = 1;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { /* w miejscu: zapis nigdy nie wyprzedza odczytu */
      const float *q = a + ((size_t)y * 2 * n * 2 + x * 2) * 4; float *o = a + ((size_t)y * n + x) * 4; for (int k = 0; k < 4; k++) { float v = (q[k] + q[4 + k] + q[n * 8 + k] + q[n * 8 + 4 + k]) * 0.25f; o[k] = v; }
      const uint8_t *r = g + ((size_t)y * 2 * n * 2 + x * 2) * 2; for (int k = 0; k < 2; k++) { int v = (r[k] + r[2 + k] + r[n * 4 + k] + r[n * 4 + 2 + k] + 2) >> 2; g[((size_t)y * n + x) * 2 + k] = (uint8_t)v; }
    }
    if (L < 256 && cutout[L]) { float lo = 0.5f; hi = 8; for (int it = 0; it < 12; it++) { float m = (lo + hi) * 0.5f; int t = 0; for (int i = 0; i < n * n; i++) t += a[i * 4 + 3] * m >= 0.5f; if (t < cov * n * n) lo = m; else hi = m; } }
    for (int i = 0; i < n * n; i++) { for (int k = 0; k < 3; k++) c[i * 4 + k] = (uint8_t)(sqrtf(a[i * 4 + k]) * 255 + 0.5f); c[i * 4 + 3] = (uint8_t)(fminf(a[i * 4 + 3] * hi, 1) * 255 + 0.5f); }
    kx_bc3(c, n, n, bcC[l] + bcs(l) * L); kx_bc5(g, n, n, bcN[l] + bcs(l) * L);
  }
  free(a);
}
void kxp_layer_store(int L) {
  uint8_t *tmp = bcOn ? (uint8_t *)malloc((size_t)N * N * 6) : NULL, *dst = bcOn ? tmp : layers + (size_t)L * N * N * 4;
  for (int i = 0; i < N * N; i++) {
    float c[4] = {kxp_img[i].r, kxp_img[i].g, kxp_img[i].b, kxp_img[i].a};
    for (int k = 0; k < 4; k++) dst[i * 4 + k] = (uint8_t)(c[k] < 0 ? 0 : c[k] > 1 ? 255 : c[k] * 255 + 0.5f);
  }
  /* normalna = wysokość narysowana proceduralnie + skan (Y w górę obrazu) */
  uint8_t *q = bcOn ? tmp + N * N * 4 : nrms + (size_t)L * N * N * 2;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int i = y * N + x;
      float nx = 0, ny = 0;
      if (nrmK > 0) { nx = (HX(x - 1, y) - HX(x + 1, y)) * nrmK; ny = (HX(x, y + 1) - HX(x, y - 1)) * nrmK; }
      if (scanOn) { nx += scanN[i * 2]; ny += scanN[i * 2 + 1]; }
      float l = sqrtf(nx * nx + ny * ny);
      if (l > 0.95f) { nx *= 0.95f / l; ny *= 0.95f / l; }
      q[i * 2] = (uint8_t)(nx * 127 + 128); q[i * 2 + 1] = (uint8_t)(ny * 127 + 128);
    }
  scanOn = 0; nrmK = 0;
  for (int i = 0; i < N * N; i++) kxp_hgt[i] = 1;
  if (bcOn) { bc_store(L, dst, q); free(tmp); }
}
/* wszystkie warstwy na wszystkich rdzeniach: draw(L) rysuje na swoim płótnie i woła kxp_layer_store(L) */
typedef struct { KxC4 *img; float *hgt, *scan; } Plotno;
typedef struct { void (*draw)(int); Plotno p[8]; } Budowa;
static void warstwa(int L, int w, void *ctx) {
  Budowa *b = (Budowa *)ctx; Plotno *p = &b->p[w]; if (!p->img) { p->img = (KxC4 *)malloc(sizeof(KxC4) * N * N); p->hgt = (float *)malloc(sizeof(float) * N * N); p->scan = (float *)malloc(sizeof(float) * 2 * N * N); for (int i = 0; i < N * N; i++) p->hgt[i] = 1; }
  kxp_img = p->img; kxp_hgt = p->hgt; scanN = p->scan; scanOn = 0; nrmK = 0; scanSat = 1; scanEven = 0; b->draw(L);
}
void kxp_layers_build(void (*draw)(int layer)) {
  Budowa b; memset(&b, 0, sizeof b); b.draw = draw; KxC4 *i0 = kxp_img; float *h0 = kxp_hgt, *s0 = scanN;
  kx_parallel(nlayers, warstwa, &b);
  kxp_img = i0; kxp_hgt = h0; scanN = s0; for (int i = 0; i < 8; i++) { free(b.p[i].img); free(b.p[i].hgt); free(b.p[i].scan); }
}
unsigned kxp_layers_finish(const char *dumpPpm) {
  { const char *one = getenv("KX_DUMP_LAYER"); /* KX_DUMP_LAYER=numer: cała warstwa 1:1 do pliku podanego w dumpPpm */
    if (dumpPpm && one && atoi(one) < nlayers) { FILE *f = fopen(dumpPpm, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", N, N); const uint8_t *q = layers + (size_t)atoi(one) * N * N * 4; for (int i = 0; i < N * N; i++) fwrite(q + i * 4, 1, 3, f); fclose(f); } dumpPpm = NULL; } }
  if (dumpPpm) { /* podgląd: wszystkie warstwy w siatce 8 kolumn, pomniejszone 4x */
    int cols = 8, rows = (nlayers + 7) / 8, s = N / 4;
    FILE *f = fopen(dumpPpm, "wb");
    if (f) {
      fprintf(f, "P6 %d %d 255\n", cols * s, rows * s);
      for (int y = 0; y < rows * s; y++)
        for (int x = 0; x < cols * s; x++) {
          int L = (y / s) * cols + x / s;
          uint8_t px[3] = {40, 40, 40};
          if (L < nlayers) { uint8_t *q = layers + ((size_t)L * N * N + (size_t)((y % s) * 4) * N + (x % s) * 4) * 4; px[0] = q[0]; px[1] = q[1]; px[2] = q[2]; }
          fwrite(px, 1, 3, f);
        }
      fclose(f);
    }
  }
  if (bcOn) {
    unsigned t = r_texarray_bc(nlayers, NLEV, (const uint8_t *const *)bcC, 0); nrmTex = r_texarray_bc(nlayers, NLEV, (const uint8_t *const *)bcN, 1);
    for (int l = 0; l < NLEV; l++) { free(bcC[l]); free(bcN[l]); bcC[l] = bcN[l] = NULL; } free(scanN); scanN = NULL; return t;
  }
  unsigned t = g_render ? r_texarray(nlayers, layers) : 0;
  if (t) for (int L = 0; L < nlayers && L < 256; L++) if (cutout[L]) r_tex_cutout(t, L, layers + (size_t)L * N * N * 4);
  nrmTex = g_render ? r_texarray_rg(nlayers, nrms) : 0;
  free(nrms); free(scanN); nrms = NULL; scanN = NULL;
  return t;
}

/* ---------------------------------------------------------------- szum (zawijany) */
uint32_t kxp_hash(int x, int y, int s) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
float kxp_rnd01(int x, int y, int s) { return (kxp_hash(x, y, s) & 0xFFFFFF) / 16777216.0f; }
static float smooth(float t) { return t * t * (3 - 2 * t); }
float kxp_vnoise(float x, float y, int per, int seed) {
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = smooth(x - xi), fy = smooth(y - yi);
  int x0 = ((xi % per) + per) % per, y0 = ((yi % per) + per) % per, x1 = (x0 + 1) % per, y1 = (y0 + 1) % per;
  float a = kxp_rnd01(x0, y0, seed), b = kxp_rnd01(x1, y0, seed), c = kxp_rnd01(x0, y1, seed), d = kxp_rnd01(x1, y1, seed);
  return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
/* u,v w [0,1), per = liczba komórek bazowej oktawy */
float kxp_fbm(float u, float v, int per, int oct, int seed) {
  float s = 0, amp = 0.5f, tot = 0;
  for (int o = 0; o < oct; o++) {
    s += kxp_vnoise(u * per, v * per, per, seed + o * 31) * amp;
    tot += amp;
    amp *= 0.5f;
    per *= 2;
  }
  return s / tot;
}
/* Worley: odległość do najbliższego punktu i id komórki */
float kxp_worley(float u, float v, int per, int seed, float *f2, int *cid) {
  float x = u * per, y = v * per;
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float d1 = 9, d2 = 9;
  int id = 0;
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
      int cx = xi + i, cy = yi + j;
      int wx = ((cx % per) + per) % per, wy = ((cy % per) + per) % per;
      float px = cx + kxp_rnd01(wx, wy, seed) * 0.8f + 0.1f, py = cy + kxp_rnd01(wx, wy, seed + 7) * 0.8f + 0.1f;
      float dx = px - x, dy = py - y, d = sqrtf(dx * dx + dy * dy);
      if (d < d1) { d2 = d1; d1 = d; id = wx * 977 + wy; }
      else if (d < d2) d2 = d;
    }
  if (f2) *f2 = d2;
  if (cid) *cid = id;
  return d1;
}

/* ---------------------------------------------------------------- operacje na obrazie */
KxC4 kxp_rgb(uint32_t c) { KxC4 r = {((c >> 16) & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, (c & 255) / 255.0f, 1}; return r; }
KxC4 kxp_mix(KxC4 a, KxC4 b, float t) { KxC4 r = {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; return r; }
KxC4 kxp_mul(KxC4 a, float s) { KxC4 r = {a.r * s, a.g * s, a.b * s, a.a}; return r; }

void kxp_fill(KxC4 c, float gloss) {
  for (int i = 0; i < N * N; i++) { kxp_img[i] = c; kxp_img[i].a = gloss; kxp_hgt[i] = 0; }
}
void kxp_rect(int x0, int y0, int w, int h, KxC4 c, float hgt, int setH) {
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) {
      float a = PX(x, y).a;
      PX(x, y) = c;
      PX(x, y).a = c.a >= 0 ? c.a : a;
      if (setH) HX(x, y) = hgt;
    }
}
void kxp_blendrect(int x0, int y0, int w, int h, KxC4 c, float t) {
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) { float a = PX(x, y).a; PX(x, y) = kxp_mix(PX(x, y), c, t); PX(x, y).a = a; }
}
void kxp_disc(float cx, float cy, float r, KxC4 c, float t) {
  for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
    for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
      float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
      float k = r + 0.5f - d;
      if (k <= 0) continue;
      if (k > 1) k = 1;
      float a = PX(x, y).a;
      PX(x, y) = kxp_mix(PX(x, y), c, k * t);
      PX(x, y).a = a;
    }
}
/* relief: oświetlenie z mapy wysokości (światło z lewej-góry) */
void kxp_relief(float strength, float ao) {
  nrmK = strength * 0.42f; /* prawdziwe światło z normalnych; do koloru trafia tylko ślad */
  strength *= 0.22f;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float dx = HX(x + 1, y) - HX(x - 1, y), dy = HX(x, y + 1) - HX(x, y - 1);
      float l = 1.0f + (-dx * 0.6f - dy * 0.8f) * strength;
      float occ = 1.0f - ao * (1.0f - HX(x, y));
      if (l < 0.3f) l = 0.3f;
      if (l > 1.6f) l = 1.6f;
      KxC4 *p = &PX(x, y);
      p->r *= l * occ; p->g *= l * occ; p->b *= l * occ;
    }
}
void kxp_grain(float amt, int per, int seed) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float n = kxp_fbm((float)x / N, (float)y / N, per, 4, seed) - 0.5f;
      KxC4 *p = &PX(x, y);
      float s = 1 + n * amt;
      p->r *= s; p->g *= s; p->b *= s;
    }
}
void kxp_speckle(float amt, int seed) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float n = kxp_rnd01(x, y, seed) - 0.5f;
      KxC4 *p = &PX(x, y);
      p->r += n * amt; p->g += n * amt; p->b += n * amt;
    }
}

/* ---------------------------------------------------------------- tekst w teksturze */
static const FontGlyph *fglyph(int font, int cp) {
  for (int i = 0; i < FONT_NGLYPHS; i++) if (FONT_GLYPHS[i].font == font && FONT_GLYPHS[i].cp == cp) return &FONT_GLYPHS[i];
  return NULL;
}
static int utf8n(const char **p) {
  const unsigned char *s = (const unsigned char *)*p;
  int c = *s;
  if (c < 0x80) { *p += 1; return c; }
  if ((c & 0xE0) == 0xC0) { *p += 2; return ((c & 0x1F) << 6) | (s[1] & 0x3F); }
  if ((c & 0xF0) == 0xE0) { *p += 3; return ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); }
  *p += 1;
  return '?';
}
float kxp_text_w(int font, float size, const char *s, float track) {
  float w = 0, sc = size / FONT_BASE;
  while (*s) { const FontGlyph *g = fglyph(font, utf8n(&s)); if (g) w += g->adv * sc + track; }
  return w;
}
/* rysuje tekst (y = linia bazowa); glow > 0 = poświata neonu */
void kxp_text(int font, float size, float x, float yb, const char *s, KxC4 col, float track, float bold) {
  float sc = size / FONT_BASE;
  while (*s) {
    const FontGlyph *g = fglyph(font, utf8n(&s));
    if (!g) continue;
    if (g->w > 0) {
      float gx = x + g->xoff * sc, gy = yb + (g->yoff + FONT_METRICS[font][0]) * sc - FONT_METRICS[font][0] * sc;
      int x0 = (int)floorf(gx), y0 = (int)floorf(gy), x1 = (int)ceilf(gx + g->w * sc), y1 = (int)ceilf(gy + g->h * sc);
      for (int py = y0; py < y1; py++)
        for (int px = x0; px < x1; px++) {
          if (px < 0 || py < 0 || px >= N || py >= N) continue;
          float u = (px + 0.5f - gx) / sc, v = (py + 0.5f - gy) / sc;
          int ax = g->x + (int)u, ay = g->y + (int)v;
          if (u < 0 || v < 0 || u >= g->w || v >= g->h) continue;
          float d = atlasA[ay * FONT_ATLAS_W + ax] / 255.0f;
          float edge = 0.5f - bold;
          float a = (d - edge) * (FONT_SPREAD * sc * 2.0f) + 0.5f;
          if (a <= 0) continue;
          if (a > 1) a = 1;
          float keep = PX(px, py).a;
          PX(px, py) = kxp_mix(PX(px, py), col, a);
          PX(px, py).a = keep;
        }
    }
    x += g->adv * sc + track;
  }
}
void kxp_text_center(int font, float size, float cx, float yb, const char *s, KxC4 col, float track, float bold) {
  kxp_text(font, size, cx - kxp_text_w(font, size, s, track) * 0.5f, yb, s, col, track, bold);
}

