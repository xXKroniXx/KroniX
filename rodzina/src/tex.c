/* KroniX: Rodzina — warstwy tekstur gry (cegła, asfalt, szyldy, plakaty...). Narzędzia
 * proceduralne (szum, relief, napisy) są w silniku: engine/gfx/kx_proc.h. */
#define KXP_SHORT_NAMES
#include "kx_proc.h"
#include "kx_pak.h"
#include "assets.h"
#include "font_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>


/* ---------------------------------------------------------------- warstwy */
static void t_white(void) { fill(rgb(0xE8E8E8), 0.25f); grain(0.06f, 8, 1); }
static void t_cloth(void) {
  fill(rgb(0xD8D8D8), 0.05f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float w = 0.92f + 0.08f * sinf(x * 1.6f) * sinf(y * 1.6f) + (rnd01(x, y, 3) - 0.5f) * 0.05f;
      PX(x, y).r *= w; PX(x, y).g *= w; PX(x, y).b *= w;
    }
  grain(0.1f, 6, 4);
}
/* włosy: pasma wzdłuż v */
static void t_hair(void) {
  fill(rgb(0xD8D4D0), 0.3f);
  for (int x = 0; x < N; x++) {
    float c = 0.86f + 0.09f * rnd01(x / 5, 1, 61) + 0.09f * rnd01(x / 2, 2, 62);
    for (int y = 0; y < N; y++) {
      float w = c * (0.97f + 0.05f * sinf((y + rnd01(x / 5, 3, 63) * N) * 6.2832f / N * 2));
      PX(x, y).r *= w; PX(x, y).g *= w; PX(x, y).b *= w;
    }
  }
}
/* prążki (32 na powtórzenie), jodełka */
static void t_pinstripe(void) {
  t_cloth();
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) { float k = x % 16 == 8 ? 1.12f : x % 16 == 7 || x % 16 == 9 ? 0.72f : 0.6f; float g = PX(x, y).a; PX(x, y) = mulc(PX(x, y), k); PX(x, y).a = g; }
}
static void t_herringbone(void) {
  t_cloth();
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int col = x / 16, d = (col & 1) ? (x + y) % 8 : (y - x + N) % 8;
      float k = d < 4 ? 1.06f : 0.72f, g = PX(x, y).a;
      PX(x, y) = mulc(PX(x, y), k * (0.94f + 0.1f * rnd01(x / 2, y / 2, 64))); PX(x, y).a = g;
    }
}
/* tweed: gruby splot z kolorowymi supełkami przędzy */
static void t_tweed(void) {
  static const uint32_t F[5] = {0xF2EADC, 0x8A6A4A, 0x5E6A72, 0xB48A5C, 0x4A4640};
  t_cloth();
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int a = x / 2, b = y / 2; float g = PX(x, y).a, k = ((a + b) & 2 ? 1.06f : 0.92f) * (0.84f + 0.30f * rnd01(a, b, 71)) * (0.92f + 0.16f * fbm((float)x / N, (float)y / N, 12, 3, 72));
      C4 c = mulc(PX(x, y), k); float s = rnd01(x / 3, y / 2, 73); if (s > 0.955f) c = mixc(c, rgb(F[(int)(rnd01(x / 3, y / 2, 74) * 4.99f)]), 0.55f);
      PX(x, y) = c; PX(x, y).a = g;
    }
}
/* jedwab na krawaty: skośny splot i drobne romby w mijankę */
static void t_tie(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int r = y / 16, q = (x + (r & 1) * 16) % 32; float d = fabsf(q - 15.5f) / 5.5f + fabsf(y % 16 - 7.5f) / 5.5f, w = 0.95f + 0.05f * (((x + y) % 4) < 2);
      C4 c = mulc(rgb(0xB8B4B0), w); if (d < 1) c = d < 0.45f ? mulc(rgb(0x8E7A5C), w) : mulc(rgb(0xF4E8D0), w); c.a = 0.34f; PX(x, y) = c;
    }
}
/* gałki oczne: 4 kolory tęczówek obok siebie (kafelek 128x128 = szpara powiek 2.56:1) */
static void t_eyes(void) {
  static const uint32_t IR[4] = {0x5A3A22, 0x4A6A8A, 0x4E6A48, 0x2A1A12};
  fill(rgb(0xF4F0EA), 0.75f);
  for (int q = 0; q < 4; q++)
    for (int y = 0; y < 128; y++)
      for (int x = 0; x < 128; x++) {
        float dx = (x - 64) / 25.0f, dy = (y - 62) / 64.0f, d = sqrtf(dx * dx + dy * dy);
        C4 c = mixc(rgb(0xF4F0EA), rgb(0xD8A8A0), fminf(1, fabsf(x - 64.0f) / 64.0f) * 0.4f);
        if (d < 1) {
          c = mulc(rgb(IR[q]), 0.75f + 0.75f * d + 0.25f * (rnd01((int)(atan2f(dy, dx) * 14 + 50), q, 65) - 0.5f));
          if (d > 0.86f) c = mulc(c, 0.5f);
          if (d < 0.42f) c = rgb(0x070606);
        }
        float hx = (x - 55) / 7.0f, hy = (y - 40) / 13.0f;
        if (hx * hx + hy * hy < 1) c = rgb(0xFFFFFF);
        c = mulc(c, y < 34 ? 0.6f + 0.4f * y / 34.0f : 1); /* cień górnej powieki */
        c.a = 0.55f;
        PX(q * 128 + x, y) = c;
      }
}
static void t_skin(void) { fill(rgb(0xF2F0EE), 0.3f); grain(0.05f, 12, 5); }

static void t_asphalt(void) {
  fill(rgb(0x3C3C3E), 0.2f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float n = fbm(u, v, 6, 5, 11);
      C4 c = mixc(rgb(0x47474A), rgb(0x636160), n);
      float sp = rnd01(x, y, 12);
      if (sp > 0.93f) c = mulc(c, 1.25f);
      if (sp < 0.05f) c = mulc(c, 0.75f);
      float f2;
      float w = worley(u, v, 5, 13, &f2, NULL);
      float crack = f2 - w;
      if (crack < 0.035f && fbm(u, v, 9, 3, 14) > 0.55f) c = mulc(c, 0.55f);
      float pud = fbm(u + 0.3f, v, 3, 4, 15);
      float gloss = 0.2f + n * 0.1f;
      if (pud > 0.6f) { float k = (pud - 0.6f) / 0.06f; if (k > 1) k = 1; c = mixc(c, mulc(c, 0.8f), k); gloss += 0.12f * k; } /* łaty i plamy oleju */
      c.a = gloss;
      PX(x, y) = c;
    }
}
/* płyty chodnikowe ok. 1,2 m: delikatne fugi, przebarwienia, drobne pęknięcia */
static void t_sidewalk(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      int sx = x / 128, sy = y / 128, ex = x % 128, ey = y % 128;
      int slab = sx + sy * 4;
      C4 c = mixc(rgb(0x85817A), rgb(0x9C978E), fbm(u, v, 10, 4, 21));
      c = mulc(c, 0.95f + 0.1f * rnd01(slab, 0, 22));
      float cr = worley(u, v, 3, 24, &f2, NULL); /* bez dużych plam: na długiej ulicy widać, że się powtarzają */
      if (f2 - cr < 0.012f && rnd01(slab, 1, 25) > 0.55f) c = mulc(c, 0.78f);
      float h = 1;
      int e = ex < ey ? ex : ey, e2 = 127 - (ex > ey ? ex : ey);
      if (e2 < e) e = e2;
      if (e < 1) { c = mulc(c, 0.74f); h = 0.6f; }
      else if (e < 3) c = mulc(c, 0.93f);
      c.a = 0.2f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  speckle(0.04f, 26);
  relief(0.5f, 0.0f);
}
static void t_cobble(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      int id;
      float d1 = worley(u, v, 10, 31, &f2, &id);
      float edge = f2 - d1;
      float h = edge > 0.12f ? 1 : edge / 0.12f;
      h = sqrtf(h);
      C4 c = mixc(rgb(0x4E4A46), rgb(0x77706A), (hsh(id, 0, 32) & 255) / 255.0f);
      c = mulc(c, 0.85f + 0.3f * fbm(u, v, 16, 3, 33));
      if (edge < 0.05f) c = mixc(rgb(0x221F1C), c, edge / 0.05f);
      c.a = edge < 0.05f ? 0.75f : 0.35f + 0.25f * (1 - d1);
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(2.5f, 0.35f);
}
static void bricks(uint32_t c0, uint32_t c1, uint32_t mortar, int rows, int cols, int seed) {
  int bh = N / rows, bw = N / cols;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int row = y / bh;
      int off = (row & 1) ? bw / 2 : 0;
      int col = ((x + off) / bw) % cols;
      int lx = (x + off) % bw, ly = y % bh;
      float u = (float)x / N, v = (float)y / N;
      int mort = lx < 4 || ly < 4;
      C4 c;
      float h;
      if (mort) {
        c = mulc(rgb(mortar), 0.85f + 0.3f * fbm(u, v, 32, 2, seed + 1));
        h = 0.2f;
      } else {
        float t = rnd01(col, row, seed);
        c = mixc(rgb(c0), rgb(c1), t);
        c = mulc(c, 0.82f + 0.3f * fbm(u, v, 24, 4, seed + 2));
        if (rnd01(col, row, seed + 3) > 0.9f) c = mulc(c, 0.75f);
        float e = lx < 7 || ly < 7 || lx > bw - 3 || ly > bh - 3 ? 0.85f : 1.0f;
        h = e - 0.1f * fbm(u, v, 40, 2, seed + 4);
      }
      c.a = 0.12f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(2.2f, 0.25f);
  /* zacieki od deszczu */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float s = fbm((float)x / N, (float)y / N * 0.15f, 12, 3, seed + 9);
      if (s > 0.62f) { C4 *p = &PX(x, y); float k = (s - 0.62f) * 2.0f; p->r *= 1 - k; p->g *= 1 - k; p->b *= 1 - k; }
    }
}
static void t_stone(void) {
  int rows = 4, cols = 2;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int bh = N / rows, bw = N / cols;
      int row = y / bh, off = (row & 1) ? bw / 2 : 0;
      int lx = (x + off) % bw, ly = y % bh, col = ((x + off) / bw) % cols;
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0xB8AC92), rgb(0xD2C7AE), rnd01(col, row, 41));
      c = mulc(c, 0.86f + 0.22f * fbm(u, v, 16, 5, 42));
      float h = 1;
      if (lx < 3 || ly < 3) { c = mulc(c, 0.6f); h = 0.2f; }
      else if (lx < 8 || ly < 8) h = 0.8f;
      c.a = 0.15f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(1.8f, 0.2f);
}
static void t_plaster(void) {
  fill(rgb(0xD9CFBB), 0.1f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float n = fbm(u, v, 4, 5, 51);
      PX(x, y) = mixc(rgb(0xC9BEA6), rgb(0xE6DDCA), n);
      PX(x, y).a = 0.1f;
      HX(x, y) = fbm(u, v, 32, 3, 52);
    }
  relief(0.8f, 0);
}
/* adamaszek: palmeta z liśćmi w siatce ostrołuków, co drugi rząd przesunięty o pół motywu */
static float dleaf(float x, float y, float cx, float cy, float a, float la, float lb) { /* liść: elipsa zwężona ku końcowi; >0 w środku */
  float dx = x - cx, dy = y - cy, u = (dx * sinf(a) - dy * cosf(a)) / la, v = (dx * cosf(a) + dy * sinf(a)) / (lb * (1.05f - 0.55f * u));
  return u > 1 || u < -1 ? -1 : 1 - (u * u + v * v);
}
static void damask(C4 bg, C4 fg, int seed) {
  enum { CW = 256, CH = 256 };
  static float M[CH][CW / 2 + 1];
  for (int y = 0; y < CH; y++) for (int x = 0; x <= CW / 2; x++) {
    float px = x / (CW / 2.0f), py = (y + 0.5f - CH / 2.0f) / (CH / 2.0f), m = -1;
    for (int k = 0; k < 5; k++) { float a = k * 0.42f, r = 0.36f - 0.022f * k; m = fmaxf(m, dleaf(px, py, sinf(a) * r, 0.06f - cosf(a) * r, a, 0.25f - 0.022f * k, 0.070f - 0.004f * k)); } /* wachlarz */
    m = fmaxf(m, dleaf(px, py, 0, -0.01f, 0, 0.17f, 0.085f) * 1.0f);
    for (int k = 0; k < 3; k++) { float a = 2.55f - k * 0.55f, r = 0.30f; m = fmaxf(m, dleaf(px, py, sinf(a) * r * 1.15f, 0.20f - cosf(a) * r, a, 0.20f - 0.02f * k, 0.055f)); } /* liście pod palmetą */
    m = fmaxf(m, dleaf(px, py, 0, 0.62f, 3.1416f, 0.15f, 0.045f)); m = fmaxf(m, dleaf(px, py, 0.10f, 0.74f, 2.2f, 0.10f, 0.035f)); m = fmaxf(m, dleaf(px, py, 0, -0.80f, 0, 0.10f, 0.045f));
    float bx = 0.71f + 0.21f * cosf(py * 3.14159f), d = fabsf(px - bx); /* ostrołuk z listkami */
    m = fmaxf(m, 1 - d * d / (0.016f * 0.016f));
    for (int k = -4; k <= 4; k++) { float q = k * 0.21f + 0.1f, lx = 0.71f + 0.21f * cosf(q * 3.14159f), sg = k & 1 ? 1.0f : -1.0f; m = fmaxf(m, dleaf(px, py, lx + sg * 0.075f, q, sg * 0.75f, 0.095f, 0.038f)); }
    M[y][x] = m;
  }
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    int cy = y % CH, cx = (x + ((y / CH) & 1 ? CW / 2 : 0)) % CW, mx = cx < CW / 2 ? CW / 2 - cx : cx - CW / 2; float v = M[cy][mx], m = v > 0 ? fminf(1, v * 7) : 0;
    C4 c = mulc(mixc(bg, fg, m * (0.80f + 0.20f * fminf(1, v))), 0.92f + 0.16f * fbm((float)x / N, (float)y / N, 8, 3, seed)); c.a = 0.10f + 0.16f * m;
    PX(x, y) = c; HX(x, y) = m;
  }
}
static void t_wall_green(void) {
  fill(rgb(0x2F4A3A), 0.1f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int sx = x % 64;
      C4 c = sx < 32 ? rgb(0x2E4838) : rgb(0x36533F);
      if (sx == 0 || sx == 1) c = rgb(0xA88B46);
      if (sx >= 46 && sx < 50 && (y % 32) < 4) c = rgb(0xB89A55);
      c = mulc(c, 0.9f + 0.2f * fbm((float)x / N, (float)y / N, 8, 3, 61));
      c.a = 0.12f;
      PX(x, y) = c;
    }
}
/* jasne tapety do barwienia: łąka z różami, adamaszek, prążki z girlandą; oraz sześciokątna mozaika podłogowa */
static void t_wp_floral(void) {
  fill(rgb(0xEFE8D8), 0.1f);
  for (int k = 0; k < 40; k++) {
    float cx = rnd01(k, 1, 733) * N, cy = rnd01(k, 2, 733) * N, s = 20 + 16 * rnd01(k, 3, 733); int st = k % 3;
    for (int l = 0; l < 7; l++) { /* liście i płatki jako elipsy, z zawijaniem na brzegach */
      float a = l * 0.8976f + k, r = l < 3 ? s * 1.15f : 0, ex = cx + cosf(a) * r, ey = cy + sinf(a) * r, ra = l < 3 ? s * 0.62f : s * (1.0f - (l - 3) * 0.22f), rb = l < 3 ? s * 0.24f : ra * 0.9f;
      C4 c = l < 3 ? rgb(0xB8BE9A) : mixc(rgb(st == 0 ? 0xE0B4A8 : st == 1 ? 0xD8C49A : 0xC8B8C4), rgb(0xC08878), (l - 3) * 0.22f);
      for (int y = (int)(ey - ra - 2); y <= ey + ra + 2; y++) for (int x = (int)(ex - ra - 2); x <= ex + ra + 2; x++) {
        float dx = x - ex, dy = y - ey, u = (dx * cosf(a) + dy * sinf(a)) / ra, v = (-dx * sinf(a) + dy * cosf(a)) / rb, d = u * u + v * v;
        if (d < 1) { c.a = 0.1f; PX((x % N + N) % N, (y % N + N) % N) = mulc(c, 0.92f + 0.10f * (1 - d)); }
      }
    }
  }
}
static void t_wp_stripe(void) {
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    int sx = x % 128; float w = 6 * sinf(y * 6.2832f / 128);
    C4 c = sx < 64 ? rgb(0xEDE6D6) : rgb(0xDDD3BE);
    if (sx == 0 || sx == 1 || sx == 63 || sx == 64) c = rgb(0xB09A6A);
    if (sx > 64) { float d = fabsf(sx - 96 - w); if (d < 1.6f) c = rgb(0xA8AE8A); float yy = fmodf((float)y, 64) - 32, r = sqrtf((sx - 96 + w * 0.4f) * (sx - 96 + w * 0.4f) + yy * yy); if (r < 9) c = r < 4 ? rgb(0xC09070) : rgb(0xD8B49A); }
    c = mulc(c, 0.95f + 0.09f * fbm((float)x / N, (float)y / N, 8, 3, 65)); c.a = 0.12f; PX(x, y) = c;
  }
}
static void t_hextile(void) { /* mozaika z sześciokątów: biała z ciemnymi kwiatkami */
  float R = N / 24.0f, hx = R, hy = N / 28.0f;
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float best = 1e9f, sec = 1e9f; int bi = 0, bj = 0; int j0 = (int)(y / hy);
    for (int j = j0 - 1; j <= j0 + 2; j++) for (int i = (int)(x / hx) - 1; i <= (int)(x / hx) + 2; i++) { float cx = (i + ((j & 1) ? 0.5f : 0)) * hx, cy = j * hy, d = (x - cx) * (x - cx) + (y - cy) * (y - cy) * 1.0f; if (d < best) { sec = best; best = d; bi = i; bj = j; } else if (d < sec) sec = d; }
    int ii = ((bi % 24) + 24) % 24, jj = ((bj % 28) + 28) % 28, dk = 0; /* kwiatek: środek i sześć sąsiadów co 8 x 14 */
    { int gx = (ii + 4) % 8 - 4 + (jj >= 14 ? 0 : 0), gy = jj % 14 - 7; int ox = (jj / 14) & 1 ? 4 : 0; gx = ((ii + ox) % 8) - 4; if (gy == 0) dk = gx >= -1 && gx <= 1 ? (gx ? 1 : 2) : 0; if (gy == 1 || gy == -1) dk = gx == 0 || gx == -1; }
    C4 c = dk == 1 ? rgb(0x4A5A62) : dk == 2 ? rgb(0xB89A5A) : mulc(rgb(0xE6E2D8), 0.94f + 0.08f * rnd01(ii, jj, 271));
    float e = sqrtf(sec) - sqrtf(best), h = 1; if (e < 2.2f) { c = rgb(0x8E897E); h = 0.35f; }
    c.a = 0.75f; PX(x, y) = c; HX(x, y) = h;
  }
  relief(1.0f, 0);
}
static void planks(uint32_t a, uint32_t b, int count, float gloss, int seed, int stagger) {
  int pw = N / count;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int p = y / pw;
      int joint = stagger ? (int)(rnd01(p, 0, seed) * N) : 0;
      int seg = ((x + joint) % N) / (N / 2);
      float u = (float)x / N, v = (float)y / N;
      float t = rnd01(p, seg, seed + 1);
      C4 c = mixc(rgb(a), rgb(b), t);
      float g = fbm(u * 0.25f + t, v * 4.0f, 8, 4, seed + 2);
      float rings = 0.5f + 0.5f * sinf((v * count * 3.0f + g * 6.0f) * 3.14159f * 2);
      c = mulc(c, 0.8f + 0.25f * g + 0.08f * rings);
      int ly = y % pw, lx = (x + joint) % (N / 2);
      float h = 1;
      if (ly < 2 || (stagger && lx < 2)) { c = mulc(c, 0.45f); h = 0.3f; }
      c.a = gloss;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(1.2f, 0.1f);
}
static void t_parquet(void) {
  int cell = 64;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int cx = x / cell, cy = y / cell;
      int dir = (cx + cy) & 1;
      float lx = (float)(x % cell) / cell, ly = (float)(y % cell) / cell;
      float a = dir ? lx : ly, along = dir ? ly : lx;
      int strip = (int)(a * 4);
      float g = fbm(along * 0.5f + strip * 0.3f + cx * 0.17f, a * 2 + cy * 0.21f, 8, 4, 71);
      C4 c = mixc(rgb(0x6B4426), rgb(0x9A6A3E), rnd01(cx * 4 + strip, cy, 72));
      c = mulc(c, 0.8f + 0.3f * g);
      float h = 1;
      if (fmodf(a * 4, 1.0f) < 0.05f || x % cell < 1 || y % cell < 1) { c = mulc(c, 0.55f); h = 0.4f; }
      c.a = 0.55f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(1.0f, 0.1f);
}
static void marble(C4 base, C4 vein, float u, float v, int seed, C4 *out) {
  float n = fbm(u, v, 4, 5, seed);
  float vv = fabsf(sinf((u + v * 0.6f + n * 1.8f) * 9.0f));
  float vk = powf(1 - vv, 8);
  *out = mixc(base, vein, vk * 0.8f);
  *out = mulc(*out, 0.93f + 0.1f * fbm(u, v, 16, 3, seed + 5));
}
static void t_checker(void) {
  int cell = N / 4;
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int w = ((x / cell) + (y / cell)) & 1;
      C4 c;
      marble(w ? rgb(0xE8E2D6) : rgb(0x1E1E22), w ? rgb(0x9A958C) : rgb(0x55555E), (float)x / N, (float)y / N, w ? 81 : 82, &c);
      float h = 1;
      if (x % cell < 2 || y % cell < 2) { c = rgb(0x6A665E); h = 0.4f; }
      c.a = 0.85f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(0.8f, 0);
}
static void t_marble(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      C4 c;
      marble(rgb(0xE9E4DA), rgb(0xA49E92), (float)x / N, (float)y / N, 85, &c);
      c.a = 0.85f;
      PX(x, y) = c;
    }
}
static void t_carpet(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)(x % 128) / 128 - 0.5f, v = (float)(y % 128) / 128 - 0.5f;
      float d = fabsf(u) + fabsf(v);
      C4 c = rgb(0x6E1620);
      if (d > 0.42f && d < 0.47f) c = rgb(0xB88A3A);
      if (d < 0.14f) c = rgb(0x2A3A5A);
      if (d > 0.2f && d < 0.24f) c = rgb(0x8E2A2E);
      if (fabsf(u) < 0.02f || fabsf(v) < 0.02f) c = mixc(c, rgb(0x4A0E14), 0.5f);
      c = mulc(c, 0.85f + 0.25f * rnd01(x, y, 91) * 0.5f + 0.15f * fbm((float)x / N, (float)y / N, 16, 3, 92));
      c.a = 0.02f;
      PX(x, y) = c;
    }
}
static void t_concrete(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0x6C6A66), rgb(0x8C8983), fbm(u, v, 6, 5, 101));
      if (fbm(u, v, 3, 3, 102) > 0.63f) c = mulc(c, 0.8f);
      c.a = 0.2f;
      PX(x, y) = c;
    }
  speckle(0.05f, 103);
}
static void t_roof(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0x1E1E20), rgb(0x34322F), fbm(u, v, 16, 4, 111));
      c.a = 0.2f;
      PX(x, y) = c;
    }
  speckle(0.08f, 112);
}
static void t_gravel(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      int id;
      float d = worley(u, v, 48, 121, &f2, &id);
      C4 c = mixc(rgb(0x4A443C), rgb(0x7A7266), (hsh(id, 1, 122) & 255) / 255.0f);
      c = mulc(c, 0.7f + 0.5f * (1 - d));
      c = mixc(c, rgb(0x3A332A), fbm(u, v, 4, 4, 123) * 0.5f);
      c.a = 0.15f + (fbm(u, v, 3, 3, 124) > 0.62f ? 0.6f : 0);
      PX(x, y) = c;
      HX(x, y) = 1 - d;
    }
  relief(1.2f, 0.2f);
}

/* okno: szprosy, firanki po bokach, odbicie */
static void t_window(void) {
  fill(rgb(0xBFC8D0), 0.95f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0xC9D2DA), rgb(0x8E98A4), v);
      float refl = 0.5f + 0.5f * sinf((u * 1.3f - v) * 6.0f);
      c = mulc(c, 0.85f + 0.2f * refl);
      /* firanki */
      float cur = 0;
      if (u < 0.22f) cur = 1 - u / 0.22f;
      if (u > 0.78f) cur = (u - 0.78f) / 0.22f;
      if (cur > 0) {
        float fold = 0.75f + 0.25f * sinf(u * 90.0f);
        c = mixc(c, mulc(rgb(0xF2E2C2), fold), 0.85f * (cur > 0.3f ? 1 : cur / 0.3f));
      }
      c.a = 0.95f;
      PX(x, y) = c;
    }
  /* szprosy (ciemne) */
  C4 m = rgb(0x1A1714);
  m.a = 0.3f;
  rectc(0, 0, N, 14, m, 0, 0);
  rectc(0, N - 14, N, 14, m, 0, 0);
  rectc(0, 0, 14, N, m, 0, 0);
  rectc(N - 14, 0, 14, N, m, 0, 0);
  rectc(0, N / 2 - 10, N, 20, m, 0, 0);
  rectc(N / 2 - 6, 0, 12, N, m, 0, 0);
  rectc(0, N / 4 - 4, N, 8, m, 0, 0);
  rectc(0, 3 * N / 4 - 4, N, 8, m, 0, 0);
}
/* luksfery: kwadratowe szybki pryzmatyczne w ołowiu (pas światła nad witryną) */
static void t_prism(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int cx = x / 64, cy = y / 64, lx = x & 63, ly = y & 63;
      float e = fminf(fminf(lx, 63 - lx), fminf(ly, 63 - ly)), rib = (ly % 8) / 8.0f, k = rnd01(cx, cy, 733);
      C4 c = mulc(rgb(k > 0.86f ? 0xC8D8C0 : k < 0.14f ? 0xE0D4B8 : 0xD8DED2), 0.66f + 0.22f * rib + 0.16f * k);
      c.a = 0.95f; HX(x, y) = 0.5f + 0.5f * rib;
      if (e < 2.5f) { c = rgb(0x3A3834); c.a = 0.35f; HX(x, y) = 0.9f; }
      PX(x, y) = c;
    }
}
static void t_door(void) {
  planks(0x4A2E1A, 0x5A3A22, 1, 0.4f, 141, 0);
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) HX(x, y) = 0.6f;
  /* płyciny */
  for (int k = 0; k < 2; k++) {
    int px = 60 + k * 210, py = 280;
    for (int y = py; y < py + 190; y++)
      for (int x = px; x < px + 180; x++) {
        int e = (x - px < 12 || y - py < 12 || px + 180 - x < 12 || py + 190 - y < 12);
        HX(x, y) = e ? 0.85f : 0.5f;
      }
  }
  /* szyba w górnej części */
  for (int y = 50; y < 230; y++)
    for (int x = 60; x < 450; x++) {
      float u = (float)(x - 60) / 390, v = (float)(y - 50) / 180;
      float fold = 0.5f + 0.5f * sinf(u * 88 + sinf(v * 5) * 0.8f), hem = v > 0.86f ? 0.8f : 1; /* firanka za szybą */
      C4 c = mulc(rgb(0xE6D6B4), (0.42f + 0.34f * fold) * hem * (0.75f + 0.25f * (1 - v)));
      c.a = 0.97f;
      PX(x, y) = c;
      HX(x, y) = 0.4f;
    }
  rectc(250, 50, 10, 180, rgb(0x2A1A10), 0.7f, 1);
  relief(2.0f, 0.2f);
  disc(430, 300, 13, rgb(0xC9A040), 1);
  disc(427, 297, 5, rgb(0xF2DA8A), 1);
}
static void t_awning(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int stripe = (x / 64) & 1;
      C4 c = stripe ? rgb(0xE6DCC8) : rgb(0x8E2228);
      float v = (float)y / N;
      c = mulc(c, 0.75f + 0.3f * (1 - v));
      c = mulc(c, 0.92f + 0.12f * fbm((float)x / N, v, 16, 3, 151));
      /* falbana: wycięcie */
      float sc = 0.86f + 0.08f * fabsf(sinf((x % 64) / 64.0f * 3.14159f));
      c.a = v > sc ? 0 : 1;
      PX(x, y) = c;
    }
}
static void t_wood(uint32_t a, uint32_t b, float gloss, int seed) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float g = fbm(u * 0.3f, v * 3.0f, 8, 5, seed);
      float r = 0.5f + 0.5f * sinf((v * 14.0f + g * 9.0f) * 3.14159f);
      C4 c = mixc(rgb(a), rgb(b), r * 0.6f + g * 0.4f);
      c.a = gloss;
      PX(x, y) = c;
    }
}
static void t_metal(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0x2A2C30), rgb(0x44474D), fbm(u, v, 6, 4, 161));
      float scr = fbm(u * 8, v * 0.3f, 16, 2, 162);
      if (scr > 0.7f) c = mulc(c, 1.3f);
      c.a = 0.55f;
      PX(x, y) = c;
    }
}
/* lakier samochodowy: jasna baza (kolor z wierzchołka), lekka skórka pomarańczy */
static void t_paint(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float n = fbm(u, v, 12, 3, 171);
      C4 c = mixc(rgb(0xE4E4E4), rgb(0xF4F4F4), n);
      c.a = 0.82f + 0.08f * n;
      PX(x, y) = c;
    }
}
/* chrom: jasny, z pionowym gradientem odbicia nieba */
static void t_chrome(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float v = (float)y / N;
      float b = 0.55f + 0.4f * (v < 0.5f ? 1 - v * 1.4f : (v - 0.5f) * 1.2f);
      C4 c = mixc(rgb(0x6A7078), rgb(0xF4F6F8), b);
      c.a = 0.95f;
      PX(x, y) = c;
    }
}
/* opona: guma z bieżnikiem */
static void t_tire(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      int tread = ((int)(u * 32) + (int)(v * 4)) & 1;
      C4 c = mixc(rgb(0x2A2A2A), rgb(0x3A3A3A), fbm(u, v, 8, 3, 181));
      if (tread) c = mulc(c, 0.75f);
      c.a = 0.2f;
      PX(x, y) = c;
    }
}
static void t_brass(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0xB0A878), rgb(0xECE6B8), fbm(u, v, 4, 4, 171));
      c.a = 0.85f;
      PX(x, y) = c;
    }
}
static void t_crate(void) {
  planks(0x9A7A4E, 0xB89462, 5, 0.12f, 181, 0);
  C4 f = rgb(0x6E5232);
  rectc(0, 0, N, 30, f, 1, 1);
  rectc(0, N - 30, N, 30, f, 1, 1);
  rectc(0, 0, 30, N, f, 1, 1);
  rectc(N - 30, 0, 30, N, f, 1, 1);
  for (int k = -14; k <= 14; k++)
    for (int t = 30; t < N - 30; t++) { PX(t + k, t) = mulc(f, 1.05f); HX(t + k, t) = 1; }
  relief(1.5f, 0.1f);
  text_center(FONT_BOLD, 50, N / 2, 300, "MAPLE SYRUP", rgb(0x2A1A0E), 2, 0.05f);
  text_center(FONT_BOLD, 34, N / 2, 350, "ONTARIO \xe2\x80\xa2 CANADA", rgb(0x3A2410), 1, 0.05f);
}
static void t_barrel(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int st = x / 42;
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0x5E3A1E), rgb(0x7E5230), rnd01(st, 0, 191));
      c = mulc(c, 0.8f + 0.3f * fbm(u * 0.4f, v * 3, 8, 4, 192));
      float h = x % 42 < 2 ? 0.3f : 1;
      if (x % 42 < 2) c = mulc(c, 0.5f);
      if ((y > 70 && y < 100) || (y > 412 && y < 442)) { c = mixc(rgb(0x3A3A3E), rgb(0x55555C), fbm(u, v, 16, 2, 193)); h = 1.2f; }
      c.a = 0.3f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(1.5f, 0.1f);
}
static void t_corrugated(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float w = sinf(x / 512.0f * 3.14159f * 2 * 16);
      C4 c = mixc(rgb(0x5A6068), rgb(0x7A8088), fbm(u, v, 4, 4, 201));
      float rust = fbm(u, v * 0.3f, 8, 4, 202);
      if (rust > 0.55f) c = mixc(c, rgb(0x7A4A2A), (rust - 0.55f) * 3);
      c.a = 0.4f;
      PX(x, y) = c;
      HX(x, y) = 0.5f + 0.5f * w;
    }
  relief(1.5f, 0.1f);
}
static void t_water(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float n = fbm(u, v, 8, 5, 211);
      C4 c = mixc(rgb(0x0E1A22), rgb(0x24404E), n);
      c.a = 1;
      PX(x, y) = c;
      HX(x, y) = n;
    }
  relief(3.0f, 0);
}
static void t_grass(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(0x48562F), rgb(0x7A8652), fbm(u, v, 12, 5, 221));
      c = mulc(c, 0.85f + 0.3f * rnd01(x, y, 222));
      c.a = 0.2f;
      PX(x, y) = c;
    }
}
static void t_tin(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)(x % 128) / 128 - 0.5f, v = (float)(y % 128) / 128 - 0.5f;
      float d = fmaxf(fabsf(u), fabsf(v));
      float r = sqrtf(u * u + v * v);
      float h = 0.5f;
      if (d > 0.44f) h = 0.9f;
      else if (d > 0.38f) h = 0.3f;
      if (r < 0.22f) h = 0.8f - r;
      if (fabsf(fabsf(u) - fabsf(v)) < 0.03f && d < 0.38f) h = 0.7f;
      C4 c = rgb(0xD9CDB0);
      c.a = 0.5f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(2.5f, 0.15f);
}
static void t_wainscot(void) {
  t_wood(0x5E3C22, 0x84593A, 0.5f, 231);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int lx = x % 256;
      float h = 0.8f;
      if (lx > 30 && lx < 226 && y > 60 && y < 452) h = (lx < 44 || lx > 212 || y < 74 || y > 438) ? 0.6f : 0.5f;
      HX(x, y) = h;
    }
  rectc(0, 0, N, 26, rgb(0x4A2E1A), 1, 1);
  relief(2.0f, 0.2f);
}
static void t_tile_white(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int bw = 128, bh = 64;
      int row = y / bh, off = (row & 1) ? bw / 2 : 0;
      int lx = (x + off) % bw, ly = y % bh;
      C4 c = mulc(rgb(0xE8E6DE), 0.95f + 0.08f * rnd01((x + off) / bw, row, 241));
      float h = 1;
      if (lx < 3 || ly < 3) { c = rgb(0x9A968C); h = 0.3f; }
      c.a = 0.8f;
      PX(x, y) = c;
      HX(x, y) = h;
    }
  relief(1.5f, 0);
}
static void t_tablecloth(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int a = (x / 64) & 1, b = (y / 64) & 1;
      C4 c = (a && b) ? rgb(0xB0232C) : (a || b) ? rgb(0xD88A8C) : rgb(0xF2EEE6);
      c = mulc(c, 0.92f + 0.08f * sinf(x * 1.3f) * sinf(y * 1.3f));
      c.a = 0.1f;
      PX(x, y) = c;
    }
}
static void t_leather(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      float d = worley(u, v, 40, 251, &f2, NULL);
      C4 c = mixc(rgb(0x3A1E12), rgb(0x5E3420), fbm(u, v, 6, 4, 252));
      c = mulc(c, 0.85f + 0.2f * (f2 - d));
      c.a = 0.6f;
      PX(x, y) = c;
    }
}
static void t_velvet(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N;
      float fold = 0.55f + 0.45f * sinf(u * 3.14159f * 2 * 6 + sinf(u * 20) * 0.4f);
      C4 c = mulc(rgb(0x7A1018), 0.5f + 0.7f * fold);
      c.a = 0.25f;
      PX(x, y) = c;
    }
}
static void t_books(void) {
  fill(rgb(0x2A1A10), 0.3f);
  for (int s = 0; s < 4; s++) {
    int y0 = s * 128;
    rectc(0, y0 + 116, N, 12, rgb(0x3E2614), 0, 0);
    int x = 0;
    while (x < N) {
      int w = 14 + (int)(rnd01(x, s, 261) * 22);
      int h = 70 + (int)(rnd01(x, s, 262) * 40);
      uint32_t cols[7] = {0x6A1A1A, 0x1A3A5A, 0x2A4A2A, 0x5A4A2A, 0x3A2A4A, 0x7A5A2A, 0x1E1E22};
      C4 c = rgb(cols[hsh(x, s, 263) % 7]);
      c = mulc(c, 0.8f + 0.3f * rnd01(x, s, 264));
      c.a = 0.35f;
      if (x + w > N) w = N - x;
      rectc(x, y0 + 116 - h, w - 1, h, c, 0, 0);
      rectc(x + 2, y0 + 116 - h + 12, w - 5, 4, rgb(0xC8A050), 0, 0);
      rectc(x + 2, y0 + 116 - 20, w - 5, 3, rgb(0xC8A050), 0, 0);
      x += w;
    }
  }
}
static void t_stained(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      int id;
      float d = worley(u, v, 6, 271, &f2, &id);
      uint32_t cols[6] = {0x8A1A2A, 0x1A3A8A, 0xC89A2A, 0x2A7A3A, 0x6A2A8A, 0x2A8A8A};
      C4 c = rgb(cols[hsh(id, 2, 272) % 6]);
      c = mulc(c, 0.75f + 0.4f * (1 - d));
      if (f2 - d < 0.06f) c = rgb(0x141414);
      float ax = fabsf(u - 0.5f), ay = v;
      if (ax > 0.42f || (ay < 0.25f && sqrtf((u - 0.5f) * (u - 0.5f) + (ay - 0.3f) * (ay - 0.3f) * 1.3f) > 0.42f)) c = rgb(0x221E1A);
      c.a = 0.8f;
      PX(x, y) = c;
    }
}

/* cztery ćwiartki: [0,0] kępa liści, [1,0] kępa trawy, [0,1] gałąź świerku, [1,1] krzew */
static void leaf(float cx, float cy, float r, float sq, C4 c, int x0, int y0, int x1, int y1) {
  for (int y = (int)(cy - r); y <= (int)(cy + r); y++)
    for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
      if (x < x0 || y < y0 || x >= x1 || y >= y1) continue;
      float dx = (x - cx) / r, dy = (y - cy) / (r * sq);
      if (dx * dx + dy * dy > 1) continue;
      C4 cc = mulc(c, 0.86f + 0.22f * (1 - dy));
      cc.a = 1;
      PX(x, y) = cc;
    }
}
static void t_foliage(void) {
  const int H = N / 2;
  for (int i = 0; i < N * N; i++) { I[i].r = 0.2f; I[i].g = 0.28f; I[i].b = 0.14f; I[i].a = 0; }
  for (int q = 0; q < 2; q++) { /* liście: od ciemnych w głębi do jasnych z wierzchu */
    int ox = q ? H : 0, oy = q ? H : 0;
    for (int k = 0; k < 760; k++) {
      float t = k / 760.0f, a = rnd01(k, q, 291) * 6.2832f, rr = sqrtf(rnd01(k, q + 2, 292)) * (1 - 0.12f * t);
      float lump = 0.82f + 0.18f * sinf(a * 5 + q * 2);
      float cx = ox + H * 0.5f + cosf(a) * rr * H * 0.44f * lump, cy = oy + H * (q ? 0.62f : 0.5f) + sinf(a) * rr * H * (q ? 0.34f : 0.44f) * lump;
      C4 c = mixc(rgb(0x2A3E1C), rgb(0x86A048), t * 0.75f + 0.25f * rnd01(k, q + 4, 293));
      leaf(cx, cy, 5 + rnd01(k, q + 6, 294) * 6, 0.62f, c, ox, oy, ox + H, oy + H);
    }
  }
  for (int k = 0; k < 90; k++) { /* źdźbła trawy */
    float b = H + H * 0.5f + (rnd01(k, 0, 295) - 0.5f) * H * 0.5f, lean = (rnd01(k, 1, 295) - 0.5f) * H * 0.62f, h = H * (0.45f + 0.5f * rnd01(k, 2, 295));
    C4 c0 = mixc(rgb(0x3A4A20), rgb(0x9AA858), rnd01(k, 3, 295));
    for (int s = 0; s < (int)h; s++) {
      float t = s / h, x = b + lean * t * t, w = 3.4f * (1 - t) + 0.7f;
      for (int e = (int)(x - w); e <= (int)(x + w); e++) if (e >= H && e < N && H - 1 - s >= 0) { C4 c = mulc(c0, 0.6f + 0.55f * t); c.a = 1; PX(e, H - 1 - s) = c; }
    }
  }
  for (int r = 0; r < 26; r++) { /* gałąź świerku: igły opadające od środka */
    float y = H + 6 + r * (H - 12) / 26.0f, w = H * 0.5f * (0.25f + 0.72f * r / 26.0f);
    for (int k = 0; k < 90; k++) {
      float u = rnd01(k, r, 296) * 2 - 1, x0 = H * 0.5f + u * w, y0 = y + fabsf(u) * 9 + rnd01(k, r, 297) * 8;
      C4 c = mixc(rgb(0x1E3420), rgb(0x5A7C48), rnd01(k, r, 298) * (0.5f + 0.5f * r / 26.0f));
      int L = 9 + (int)(rnd01(k, r, 299) * 10);
      for (int s = 0; s < L; s++) for (int e = 0; e < 3; e++) { int px = (int)(x0 + u * s * 0.55f) + e, py = (int)(y0 + s); if (px >= 0 && px < H && py >= H && py < N) { c.a = 1; PX(px, py) = c; } }
    }
  }
}
/* ligustr: ściana drobnych liści powtarzalna w poziomie, a nad nią pasek gałązek na przezroczystym tle */
static void lisc_l(float cx, float cy, float L, float a, C4 c, int y1) { /* jeden listek: ostry, z jaśniejszym nerwem, zawija się w poziomie */
  float ca = cosf(a), sa = sinf(a); int r = (int)L + 1;
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) { float u = (x * ca + y * sa) / L, v = (-x * sa + y * ca) / L, w = 0.40f * (1 - u * u); if (fabsf(u) >= 1 || fabsf(v) > w) continue; int px = ((int)cx + x + N * 2) % N, py = (int)cy + y; if (py < 0 || py >= y1) continue; C4 q = mulc(c, (fabsf(v) < 0.07f ? 1.22f : v < 0 ? 1.05f : 0.86f) * (0.92f + 0.14f * u)); q.a = 1; PX(px, py) = q; }
}
static void t_ligustr(void) {
  int H = (int)(N * 0.70f); for (int i = 0; i < N * N; i++) { int y = i / N; I[i] = y < H ? rgb(0x0E140A) : rgb(0x2E3A1E); I[i].a = 0; }
  for (int k = 0; k < 15000; k++) { float t = k / 15000.0f, x = rnd01(k, 1, 611) * N, y = rnd01(k, 2, 611) * (H + 8) - 4; C4 c = mixc(rgb(0x1A2412), rgb(0x66783E), 0.06f + 0.58f * t * t + 0.36f * rnd01(k, 3, 611)); if (rnd01(k, 4, 611) > 0.965f) c = mixc(c, rgb(0xA89A48), 0.6f); lisc_l(x, y, 5.0f + rnd01(k, 5, 611) * 3.2f, rnd01(k, 6, 611) * 6.2832f, c, H); }
  for (int i = 0; i < H * N; i++) I[i].a = 0.03f; /* ściana jest pełna: alfa oznacza tu połysk */
  for (int k = 0; k < 54; k++) { float x = (k + rnd01(k, 1, 612)) * N / 54.0f, y = N * 0.735f - 2, h = N * (0.06f + 0.17f * rnd01(k, 2, 612) * rnd01(k, 3, 612) + 0.03f), l = (rnd01(k, 4, 612) - 0.5f) * 40; /* v rośnie w górę arkusza: podstawa gałązek przy 0.735 */
    for (int s = 0; s < 40; s++) { float t = s / 39.0f; int px = ((int)(x + l * t * t) + N) % N, py = (int)(y + h * t); for (int e = 0; e < 3; e++) if (py < N) { C4 c = rgb(0x4A3A24); c.a = 1; PX((px + e) % N, py) = c; } }
    int m = 8 + (int)(h / 5); for (int s = 0; s < m; s++) { float t = (s + 0.5f) / m, a = 1.57f + ((s & 1) ? 0.85f : -0.85f) + (rnd01(k, s, 613) - 0.5f) * 0.7f; C4 c = mixc(rgb(0x33421E), rgb(0x74864A), 0.25f + 0.75f * t * rnd01(k, s, 614)); lisc_l(x + l * t * t + cosf(a) * 6, y + h * t + sinf(a) * 5, 6.2f + 2.2f * rnd01(k, s, 615), a, c, N); } }
}
static void glowka(float cx, float cy, float r, C4 c, C4 srod, int s, const int b[4]) { /* chryzantema: trzy wieńce płatków, coraz ciemniejsze ku środkowi */
  for (int y = (int)(cy - r); y <= (int)(cy + r) + 1; y++) for (int x = (int)(cx - r); x <= (int)(cx + r) + 1; x++) {
    if (x < b[0] || y < b[1] || x >= b[2] || y >= b[3]) continue; float dx = (x - cx) / r, dy = (y - cy) / (r * 0.86f), d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx); int w = d > 0.66f ? 0 : d > 0.36f ? 1 : 2; float n = w == 0 ? 17 : w == 1 ? 13 : 8, f = 0.5f + 0.5f * cosf(a * n + s * 1.7f + w); if (d > 0.84f + 0.16f * f) continue;
    C4 q = mulc(w == 2 && d < 0.17f ? srod : c, (0.70f + 0.34f * f) * (w == 0 ? 1.0f : w == 1 ? 0.92f : 0.80f) * (1.06f - 0.16f * dy)); q.a = 1; PX(x, y) = q; }
}
static void t_kwiaty(void) {
  static const uint32_t C[4] = {0xCFC8B6, 0xC2A052, 0x9C6242, 0x7C4656}, D[4] = {0xB4A066, 0x8E6C30, 0x6A3E2A, 0x523040}; const int H = N / 2; for (int i = 0; i < N * N; i++) { I[i] = rgb(0x3A4A26); I[i].a = 0; }
  for (int q = 0; q < 4; q++) { int ox = (q & 1) * H, oy = (q >> 1) * H, b[4] = {ox + 1, oy + 1, ox + H - 1, oy + H - 1}; float mx = ox + H * 0.5f, my = oy + H * 0.99f; /* v rośnie w dół arkusza: dół kępy przy końcu ćwiartki */
    for (int k = 0; k < 620; k++) { float t = k / 620.0f, a = rnd01(k, q, 621) * 3.1416f, r = sqrtf(rnd01(k, q, 622)) * H; float x = mx + cosf(a) * r * 0.46f, y = my - sinf(a) * r * 0.80f; leaf(x, y, 5 + 5 * rnd01(k, q, 623), 0.6f, mixc(rgb(0x1E2C14), rgb(0x5E7A3A), t * 0.7f + 0.3f * rnd01(k, q, 624)), b[0], b[1], b[2], b[3]); }
    for (int k = 0; k < 46; k++) { float a = rnd01(k, q, 625) * 3.1416f, r = (0.42f + 0.58f * sqrtf(rnd01(k, q, 626))) * H; float x = mx + cosf(a) * r * 0.42f, y = my - sinf(a) * r * 0.84f + 6; if (y > oy + H * 0.80f) continue; glowka(x, y, 14 + 7 * rnd01(k, q, 627), mulc(rgb(C[q]), 0.82f + 0.26f * rnd01(k, q, 628)), rgb(D[q]), k, b); } }
}
static void t_fence(void) {
  for (int i = 0; i < N * N; i++) { I[i] = rgb(0x1A1A1E); I[i].a = 0; }
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int lx = x % 64;
      int bar = lx >= 28 && lx < 36 && y > 40;
      int tip = y <= 40 && y > 4 && abs(lx - 32) < (y - 4) / 4;
      int rail = (y > 80 && y < 96) || (y > 440 && y < 456);
      if (bar || tip || rail) { PX(x, y) = mulc(rgb(0x2A2A30), 0.8f + 0.4f * (lx % 8) / 8.0f); PX(x, y).a = 1; }
    }
}
static void t_grate(void) {
  for (int i = 0; i < N * N; i++) { I[i] = rgb(0x22252A); I[i].a = 0; }
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++)
      if (x % 32 < 6 || y % 32 < 6) { PX(x, y) = mulc(rgb(0x30343A), 0.9f + 0.2f * rnd01(x, y, 301)); PX(x, y).a = 1; }
}
static void t_skyline(void) {
  fill(rgb(0x14161C), 0.1f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int wx = x / 16, wy = y / 24;
      int lx = x % 16, ly = y % 24;
      C4 c = mulc(rgb(0x1A1C24), 0.9f + 0.2f * fbm((float)x / N, (float)y / N, 8, 3, 311));
      if (lx > 4 && lx < 12 && ly > 6 && ly < 18) {
        float r = rnd01(wx, wy, 312);
        if (r > 0.62f) c = mixc(rgb(0xF0B860), rgb(0xFFE0A0), rnd01(wx, wy, 313));
        else c = rgb(0x22252E);
      }
      c.a = 0.1f;
      PX(x, y) = c;
    }
}
static void t_newspaper(void) {
  fill(rgb(0xE6DFCC), 0.05f);
  grain(0.08f, 8, 321);
  text_center(FONT_SERIF, 40, N / 2, 64, "CHICAGO DAILY HERALD", rgb(0x141210), 0, 0.03f);
  rectc(20, 84, N - 40, 3, rgb(0x141210), 0, 0);
  text_center(FONT_SERIF, 30, N / 2, 130, "GANG WAR ON THE SOUTH SIDE", rgb(0x141210), 0, 0.04f);
  for (int col = 0; col < 3; col++)
    for (int l = 0; l < 24; l++) {
      int w = 140 - (int)(rnd01(col, l, 322) * 30);
      rectc(24 + col * 160, 170 + l * 13, w, 5, rgb(0x5A5650), 0, 0);
    }
}
static void t_mapwall(void) {
  fill(rgb(0xD8CCAA), 0.1f);
  grain(0.1f, 6, 331);
  for (int y = 0; y < N; y++) for (int x = 380; x < N; x++) PX(x, y) = mixc(rgb(0x7A9AB0), rgb(0x5A7A94), (float)(x - 380) / 132);
  for (int k = 0; k < N; k += 32) { rectc(k, 0, 2, N, rgb(0x9A8A6A), 0, 0); rectc(0, k, 380, 2, rgb(0x9A8A6A), 0, 0); }
  for (int y = 0; y < N; y++) { int x = 120 + (int)(30 * sinf(y * 0.012f)); rectc(x, y, 8, 1, rgb(0x6A8AA0), 0, 0); }
  disc(200, 220, 14, rgb(0xB02A2A), 1);
  disc(300, 140, 10, rgb(0x2A6A2A), 1);
  disc(250, 380, 10, rgb(0x2A2A8A), 1);
  text_draw(FONT_SERIF, 30, 20, 40, "CHICAGO", rgb(0x3A2A1A), 2, 0.03f);
}
static void t_bottles(void) {
  fill(rgb(0x2A1C12), 0.4f);
  for (int s = 0; s < 4; s++) {
    int base = s * 128 + 120;
    rectc(0, base, N, 8, rgb(0x4A2E1A), 0, 0);
    for (int k = 0; k < 16; k++) {
      float cx = 16 + k * 32 + rnd01(k, s, 341) * 6;
      uint32_t cols[5] = {0x2A5A2A, 0x6A3A12, 0x8A7A5A, 0x3A2A1A, 0xA0A8A0};
      C4 c = rgb(cols[hsh(k, s, 342) % 5]);
      int h = 70 + (int)(rnd01(k, s, 343) * 25);
      for (int y = base - h; y < base; y++)
        for (int x = (int)cx - 11; x <= (int)cx + 11; x++) {
          float t = (float)(y - (base - h)) / h;
          float w = t < 0.35f ? 4 : t < 0.45f ? 4 + (t - 0.35f) * 70 : 11;
          if (fabsf(x - cx) > w) continue;
          float sh = 0.7f + 0.5f * (1 - fabsf(x - cx) / w);
          C4 cc = mulc(c, sh);
          if (fabsf(x - cx + w * 0.4f) < 1.5f) cc = mulc(cc, 1.6f);
          if (t > 0.55f && t < 0.8f) cc = mixc(cc, rgb(0xE8DCC0), 0.85f);
          cc.a = 0.8f;
          PX(x, y) = cc;
        }
    }
  }
}
/* cztery obrazy (2×2): jezioro o zachodzie, wzgórza, martwa natura, portret */
static void t_painting(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int q = (x >= N / 2) + 2 * (y >= N / 2);
      float u = (float)(x % (N / 2)) / (N / 2), v = (float)(y % (N / 2)) / (N / 2), n = fbm(u, v, 9, 4, 351 + q);
      C4 c;
      if (q == 0) {
        float hz = 0.55f;
        if (v < hz) { c = mixc(rgb(0x4A6A98), rgb(0xF0B070), v / hz); float dx = u - 0.66f, dy = v - 0.44f; if (dx * dx + dy * dy < 0.004f) c = rgb(0xFFE8B0); if (n > 0.58f) c = mixc(c, rgb(0xE88A60), 0.5f); }
        else { c = mixc(rgb(0x3A6A8A), rgb(0x16324A), (v - hz) * 2.2f); if (fabsf(u - 0.66f) < 0.05f + (v - hz) * 0.2f && n > 0.46f) c = mixc(c, rgb(0xFFC880), 0.7f); }
        if (v > 0.40f && v < 0.60f && fabsf(u - 0.28f) < (v - 0.40f) * 0.55f && v < 0.57f) c = rgb(0xF0E8D8); /* żagiel */
        if (v > 0.57f && v < 0.61f && fabsf(u - 0.28f) < 0.12f) c = rgb(0x3A2418);
      } else if (q == 1) {
        float h1 = 0.42f + 0.09f * sinf(u * 5.0f + 0.6f), h2 = 0.58f + 0.07f * sinf(u * 7.0f + 2.2f), h3 = 0.76f + 0.05f * sinf(u * 4.0f + 4.0f);
        c = v < h1 ? mixc(rgb(0x7AA4C8), rgb(0xE8E0C8), v / h1) : v < h2 ? mixc(rgb(0x6A8A9A), rgb(0x7A9A7A), n) : v < h3 ? mixc(rgb(0x5A7A3A), rgb(0x8AA04A), n) : mixc(rgb(0xB89A3A), rgb(0x7A7A2A), n);
        if (u > 0.60f && u < 0.76f && v > h2 - 0.08f && v < h2 + 0.02f) c = v < h2 - 0.03f ? rgb(0xA8442E) : rgb(0xEAE0CC); /* farma */
      } else if (q == 2) {
        c = v < 0.66f ? mixc(rgb(0x2A1E18), rgb(0x4A3426), n) : mixc(rgb(0x7A4A28), rgb(0x9A6A3A), n);
        static const float F[5][4] = {{0.30f, 0.62f, 0.095f, 0}, {0.46f, 0.66f, 0.090f, 1}, {0.60f, 0.62f, 0.085f, 2}, {0.38f, 0.52f, 0.080f, 1}, {0.72f, 0.68f, 0.060f, 3}};
        static const uint32_t K[4] = {0xC83A2A, 0xE8A030, 0x7A9A3A, 0x5A2A5A};
        if (u > 0.74f && u < 0.86f && v > 0.24f && v < 0.68f && (v > 0.38f || fabsf(u - 0.80f) < 0.022f)) c = mixc(rgb(0x1E3A28), rgb(0x3A6A4A), fabsf(u - 0.775f) < 0.012f ? 1 : 0.1f); /* butelka */
        for (int k = 0; k < 5; k++) { float dx = u - F[k][0], dy = v - F[k][1], d2 = (dx * dx + dy * dy) / (F[k][2] * F[k][2]); if (d2 < 1) { float l = 1.0f - 0.55f * d2 - 1.8f * (dx + dy); c = mulc(rgb(K[(int)F[k][3]]), l < 0.35f ? 0.35f : l > 1.3f ? 1.3f : l); } }
      } else {
        c = mixc(rgb(0x3A2A20), rgb(0x5A4430), n * (1.1f - v * 0.4f));
        float dx = (u - 0.5f) / 0.40f, dy = (v - 1.04f) / 0.42f; if (dx * dx + dy * dy < 1) c = mixc(rgb(0x1E1C24), rgb(0x34323C), n);
        if (v > 0.63f && v < 0.90f && fabsf(u - 0.5f) < (0.90f - v) * 0.36f) c = rgb(0xEAE2D0);
        if (v > 0.68f && fabsf(u - 0.5f) < 0.018f + (v - 0.68f) * 0.05f && v < 0.92f) c = rgb(0x7A1E22);
        dx = (u - 0.5f) / 0.145f; dy = (v - 0.42f) / 0.205f; float d2 = dx * dx + dy * dy;
        if (d2 < 1) c = mulc(rgb(0xD8A67E), 1.08f - 0.30f * d2 - 0.28f * dx);
        if (d2 < 1.16f && dy < -0.52f + 0.25f * dx * dx) c = rgb(0x2E221C);
        if (fabsf(fabsf(dx) - 0.40f) < 0.13f && fabsf(dy + 0.06f) < 0.05f) c = rgb(0x2A1C16);
        if (fabsf(dx) < 0.42f && fabsf(dy - 0.40f) < 0.07f) c = rgb(0x3A2A20); /* wąsy */
        if (fabsf(dx) < 0.07f && dy > -0.02f && dy < 0.26f) c = mulc(c, 0.86f);
      }
      c = mulc(c, 0.86f + 0.24f * fbm(u, v, 40, 3, 353));
      c.a = 0.25f;
      PX(x, y) = c;
    }
}
static void t_fire(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float n = fbm(u, v * 0.7f, 6, 5, 361);
      float t = (1 - v) * 1.3f - n * 0.9f;
      C4 c = t > 0.5f ? mixc(rgb(0xFF9A30), rgb(0xFFE8A0), (t - 0.5f) * 2) : mixc(rgb(0x200400), rgb(0xFF6010), t * 2);
      c.a = 1;
      PX(x, y) = c;
    }
}
static void poster(const char *top, const char *mid, const char *bot, uint32_t bg, uint32_t fg, uint32_t acc, int seed) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      C4 c = mixc(rgb(bg), mulc(rgb(bg), 0.6f), v);
      float ray = fabsf(atan2f(u - 0.5f, v - 0.85f));
      if (fmodf(ray * 8, 1.0f) < 0.5f && v < 0.8f) c = mulc(c, 1.12f);
      c = mulc(c, 0.9f + 0.15f * fbm(u, v, 8, 3, seed));
      if (fbm(u, v, 4, 4, seed + 1) > 0.7f) c = mixc(c, rgb(0xD8CCB0), 0.12f);
      c.a = 0.15f;
      PX(x, y) = c;
    }
  C4 F = rgb(fg), A = rgb(acc);
  rectc(18, 18, N - 36, 6, A, 0, 0);
  rectc(18, N - 24, N - 36, 6, A, 0, 0);
  text_center(FONT_SERIF, 46, N / 2, 110, top, F, 3, 0.04f);
  text_center(FONT_SERIF, 110, N / 2, 300, mid, A, 4, 0.06f);
  text_center(FONT_BOLD, 40, N / 2, 420, bot, F, 3, 0.03f);
}

const char *SIGN_TEXT[NSIGNS] = {
  "BAKERY", "DELICATESSEN", "BARBER SHOP", "PAWN SHOP", "HARDWARE", "LAUNDRY", "TOBACCO", "PHARMACY",
  "TRATTORIA BELLA NAPOLI", "O'HARA'S PUB", "HOTEL LEXINGTON", "TAILOR", "GROCERY", "CHOP SUEY", "TEA HOUSE", "GINO'S TOOLS",
  "LAKE STATE BANK", "MAJESTIC THEATRE", "CITY GARAGE", "GRAND HOTEL", "DINER", "FLOWERS", "BOOKS", "JEWELER",
  "SHOE REPAIR", "MUSIC STORE", "DAILY HERALD", "POLICE", "HOSPITAL", "MOTOR CARS", "GASOLINE", "BILLIARDS",
  "MUNICIPAL AIRPORT", "U.S. AIR MAIL", "HAWTHORNE PARK", "PARKING 25\xc2\xa2", "WHITE CITY", "GAS 18\xc2\xa2", "HATS", "BUTCHER",
  "FISH MARKET", "RADIO", "PHOTO STUDIO", "ICE CREAM", "TOYS", "FURS", "APARTMENTS", "FURNISHED ROOMS",
  "STEAK HOUSE", "CAF\xc3\x89", "OYSTER BAR", "CAFETERIA", "LUNCH ROOM", "POLISH KITCHEN", "RISTORANTE", "HATS", "MEN'S WEAR", "GOWNS", "FURS", "5 & 10 CENTS", "DRUGS", "MEATS", "FISH MARKET", "CANDIES",
  "RADIO", "FURNITURE", "PHOTO STUDIO", "LOANS", "DENTIST", "FUNERAL HOME", "DANCE HALL", "BOWLING", "CINEMA", "THE RIALTO", "GRAND PALACE", "LAKESIDE HOTEL", "FURNISHED ROOMS", "ICE CREAM", "BICYCLES", "LOCKSMITH",
  "GUNSMITH", "CIGARS", "NEWS & MAGAZINES", "PAINTS", "PLUMBING", "SOFT DRINKS", "SUPPER CLUB", "GYMNASIUM", "POST OFFICE", "FIRE DEPT.", "PUBLIC SCHOOL", "UNION STATION", "DEPOT", "FEED & SEED", "GENERAL STORE", "ROADHOUSE",
  "AUTO PARTS", "AUTO SALON", "USED CARS", "DEPARTMENT STORE", "OPERA HOUSE", "MUSEUM", "PUBLIC LIBRARY", "CITY HALL", "COURT HOUSE", "STOCK EXCHANGE", "BREWING CO.", "LUMBER", "NAVY PIER", "CASKET CO.", "TOYS", "OPTICIAN"};
static void t_signs(int base) {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 2; c++) {
      int x0 = c * 256, y0 = r * 64;
      int idx = base + r * 2 + c;
      static const uint32_t bgs[4] = {0x1E2A22, 0x2A1A1E, 0x1A1E2A, 0x2A2418};
      static const struct { uint32_t bg, fg, rim; int font; } SCH[8] = {{0x5A1A16, 0xF4E4B8, 0xD8A850, FONT_SERIF}, {0x16301F, 0xF0D080, 0xB89A55, FONT_SERIF}, {0xE8DCC0, 0x6A1A14, 0x8A6A3A, FONT_BOLD}, {0x14243E, 0xF4ECD8, 0xC8A860, FONT_SERIF},
        {0x18140F, 0xF0C050, 0xF0C050, FONT_BOLD}, {0xF0E8D4, 0x16304A, 0x16304A, FONT_SERIF}, {0x3A2414, 0xF0D8A0, 0xC89A50, FONT_SERIF}, {0xB8862A, 0x24140C, 0x3A2414, FONT_BOLD}}; /* malowane deski, szkło ze złotem, emalia */
      const int nowe = idx >= 48, sc = (idx * 5 + idx / 7) & 7, fo = nowe ? SCH[sc].font : FONT_SERIF; const C4 rama = rgb(nowe ? SCH[sc].rim : 0xB89A55), lit = rgb(nowe ? SCH[sc].fg : 0xE8C878);
      for (int y = y0; y < y0 + 64; y++)
        for (int x = x0; x < x0 + 256; x++) {
          C4 cc = mulc(rgb(nowe ? SCH[sc].bg : bgs[idx % 4]), 0.85f + 0.2f * fbm((float)x / N, (float)y / N, 16, 3, 371));
          { int e = y - y0 < 63 - (y - y0) ? y - y0 : 63 - (y - y0), g = x - x0 < 255 - (x - x0) ? x - x0 : 255 - (x - x0); e = e < g ? e : g; if (e < 4 || (nowe && e == 7)) cc = rama; }
          cc.a = 0.5f;
          PX(x, y) = cc;
        }
      const char *t = SIGN_TEXT[idx];
      float sz = 40;
      while (text_w(fo, sz, t, 2) > (nowe ? 226 : 236) && sz > 14) sz -= 1;
      text_center(fo, sz, x0 + 128, y0 + 32 + sz * 0.35f, t, lit, 2, 0.04f);
    }
}
/* burty furgonów i ciężarówek, cysterny, tablice rejestracyjne i boki skrzyń; układ zna car_signs (models.c) i praca.c */
static void livery_cell(int x0, int y0, int w, int h, uint32_t bg, uint32_t fg, uint32_t rim, const char *a, const char *b, int seed) {
  for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) {
    C4 c = mulc(rgb(bg), 0.90f + 0.16f * fbm((float)x / N, (float)y / N, 14, 4, seed)); int e = x - x0 < y - y0 ? x - x0 : y - y0, f = x0 + w - 1 - x < y0 + h - 1 - y ? x0 + w - 1 - x : y0 + h - 1 - y; e = e < f ? e : f;
    if (e >= 4 && e < 6) c = rgb(rim);
    c.a = 0.45f; PX(x, y) = c;
  }
  float sz = h * (b ? 0.46f : 0.66f); while (text_w(FONT_SERIF, sz, a, 1) > w - 26 && sz > 9) sz -= 0.5f;
  text_center(FONT_SERIF, sz, x0 + w / 2, y0 + (b ? h * 0.36f : h * 0.5f) + sz * 0.35f, a, rgb(fg), 1, 0.05f);
  if (b) { float s2 = h * 0.23f; while (text_w(FONT_BOLD, s2, b, 1) > w - 26 && s2 > 5.5f) s2 -= 0.25f; text_center(FONT_BOLD, s2, x0 + w / 2, y0 + h * 0.76f + s2 * 0.35f, b, rgb(rim), 1, 0.03f); }
  for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) { float d = fbm((float)x / N, (float)y / N, 7, 5, seed + 1); if (d > 0.60f) PX(x, y) = mixc(PX(x, y), rgb(0x5A4E40), (d - 0.60f) * 1.6f); } /* kurz i zacieki */
}
static void t_livery(void) {
  static const struct { const char *a, *b; uint32_t bg, fg, rim; } S_[10] = {
    {"Lake Shore Dairy", "MILK \xe2\x80\xa2 CREAM \xe2\x80\xa2 BUTTER", 0xE8E2D0, 0x1E3A5A, 0x8A2A22}, {"PARCEL DELIVERY", "ANYWHERE IN THE CITY", 0x2A2018, 0xE0B860, 0xD8C8A0},
    {"Golden Crust Bread", "FRESH EVERY MORNING", 0xD8A840, 0x5A1E14, 0xF4EAD0}, {"Snow White Laundry", "WET WASH \xe2\x80\xa2 6 CENTS A POUND", 0x2E5A56, 0xF0EADA, 0xE8C878},
    {"KEYSTONE", "MOVING \xe2\x80\xa2 STORAGE \xe2\x80\xa2 PACKING", 0x5A1C18, 0xF0D898, 0xE8DCC0}, {"MIDWEST FURNITURE CO.", "EASY TERMS \xe2\x80\xa2 HALSTED ST.", 0x1E2E4A, 0xE8DCC0, 0xD8A850},
    {"LAKESIDE EXPRESS", "CHICAGO \xe2\x80\xa2 DETROIT \xe2\x80\xa2 MILWAUKEE", 0x24402E, 0xF0E4C4, 0xE0B860}, {"UNION COLD STORAGE", "MEAT \xe2\x80\xa2 FISH \xe2\x80\xa2 POULTRY", 0xDCD6C6, 0x7A1E1A, 0x2A3A4A},
    {"PRAIRIE STATE OIL CO.", NULL, 0xD8D0BC, 0x8A1E18, 0x8A1E18}, {"FLAMMABLE \xe2\x80\xa2 KEEP FIRE AWAY", NULL, 0x8A1E18, 0xF0E4C8, 0xF0E4C8}};
  static const char *PL_[4] = {"482\xc2\xb7" "917", "1\xc2\xb7" "036\xc2\xb7" "254", "715\xc2\xb7" "380", "290\xc2\xb7" "641"};
  fill(rgb(0x8A7A60), 0.3f);
  for (int i = 0; i < 8; i++) livery_cell((i & 1) * 256, (i >> 1) * 84, 256, 84, S_[i].bg, S_[i].fg, S_[i].rim, S_[i].a, S_[i].b, 700 + i * 3);
  for (int i = 0; i < 2; i++) livery_cell(0, 336 + i * 44, 512, 44, S_[8 + i].bg, S_[8 + i].fg, S_[8 + i].rim, S_[8 + i].a, NULL, 730 + i * 3);
  for (int i = 0; i < 4; i++) { /* tablice: cyfry i pasek stanu */
    int x0 = (i & 1) * 128, y0 = 424 + (i >> 1) * 44; livery_cell(x0, y0, 128, 44, 0x20342A, 0xE6DEC4, 0x20342A, "", NULL, 740 + i);
    for (int y = y0; y < y0 + 44; y++) for (int x = x0; x < x0 + 128; x++) { int e = x - x0 < 2 || y - y0 < 2 || x > x0 + 125 || y > y0 + 41; if (e) PX(x, y) = rgb(0xD8D0B8); }
    float sz = 30; while (text_w(FONT_BOLD, sz, PL_[i], 1) > 112) sz -= 0.5f;
    text_center(FONT_BOLD, sz, x0 + 64, y0 + 17 + sz * 0.35f, PL_[i], rgb(0xE6DEC4), 1, 0.05f); text_center(FONT_BOLD, 9.5f, x0 + 64, y0 + 39, "ILLINOIS 1933", rgb(0xE6DEC4), 2, 0.03f);
  }
  for (int i = 0; i < 2; i++) { /* boki skrzyń: trzy klepki i farba przez szablon */
    int x0 = 256 + i * 128, y0 = 424;
    for (int y = y0; y < 512; y++) for (int x = x0; x < x0 + 128; x++) {
      int p = (y - y0) / 30; float g = fbm((float)x / N * 0.35f, (float)y / N, 46, 4, 760 + p + i * 5); C4 c = mixc(rgb(0x9A8460), rgb(0xCDB68C), 0.25f + 0.75f * g); c = mulc(c, 0.90f + 0.07f * ((p * 7 + i * 3) % 3));
      if ((y - y0) % 30 < 2 && y > y0 + 4) c = mulc(c, 0.30f);
      c.a = 0.15f; PX(x, y) = c;
    }
    const char *A[2] = {"UNION PACKING", "FRAGILE"}, *B_[2] = {"CHICAGO, ILL.", "THIS SIDE UP"}, *D[2] = {"48 CANS", "GLASS"}; uint32_t ink = i ? 0x6A1A14 : 0x241A12;
    float sz = 24; while (text_w(FONT_BOLD, sz, A[i], 1) > 96) sz -= 0.5f;
    text_center(FONT_BOLD, sz, x0 + 64, y0 + 24 + sz * 0.2f, A[i], rgb(ink), 1, 0.05f); sz = 15; while (text_w(FONT_BOLD, sz, B_[i], 1) > 90) sz -= 0.5f; text_center(FONT_BOLD, sz, x0 + 64, y0 + 50, B_[i], rgb(ink), 1, 0.03f);
    text_center(FONT_BOLD, 13, x0 + 64, y0 + 76, D[i], rgb(ink), 2, 0.03f);
    for (int y = y0; y < 512; y++) for (int x = x0; x < x0 + 128; x++) if (fbm((float)x / N, (float)y / N, 60, 3, 790) > 0.60f) PX(x, y) = mixc(PX(x, y), rgb(0xB49C74), 0.55f);
  }
}
/* miejsca z fabuły: szyld warsztatu, cennik, tablica zleceń, karty zegarowe, tabliczki, burta statku */
const short FAB_RC[FAB_N][4] = {{0, 0, 512, 128}, {0, 128, 160, 192}, {160, 128, 256, 192}, {416, 128, 96, 192}, {0, 320, 128, 64}, {128, 320, 160, 64}, {288, 320, 128, 64}, {416, 320, 96, 96}, {0, 384, 128, 64}, {128, 384, 160, 32}, {0, 448, 256, 64}, {256, 448, 256, 64}, {288, 384, 128, 64}};
static void t_fabula(void) {
  fill(rgb(0x6A6258), 0.4f);
  { /* szyld: malowane deski, ciemna zieleń, kremowe litery z cieniem, czerwona obwódka */
    for (int y = 0; y < 128; y++) for (int x = 0; x < 512; x++) {
      int p = y / 32; float g = fbm((float)x / N * 0.25f, (float)y / N, 40, 4, 901 + p); C4 c = mulc(rgb(0x1C3A2E), 0.80f + 0.36f * g); if (y % 32 < 1) c = mulc(c, 0.55f);
      int e = x < 511 - x ? x : 511 - x, f = y < 127 - y ? y : 127 - y; e = e < f ? e : f; if (e < 4) c = mulc(rgb(0x4A1512), 0.9f + 0.2f * g); else if (e >= 8 && e < 11) c = mulc(rgb(0xD8B868), 0.85f + 0.2f * g); c.a = 0.4f; PX(x, y) = c;
    }
    const char *A = "BALDINI\xe2\x80\x99S GARAGE"; float sz = 74; while (text_w(FONT_SERIF, sz, A, 2) > 452) sz -= 0.5f; float yb = 46 + sz * 0.35f;
    text_center(FONT_SERIF, sz, 259, yb + 3, A, rgb(0x3A0E0A), 2, 0.06f); text_center(FONT_SERIF, sz, 256, yb, A, rgb(0xF2E6C6), 2, 0.05f);
    { const char *B = "REPAIRS \xe2\x80\xa2 TIRES \xe2\x80\xa2 OIL \xe2\x80\xa2 BRAKES RELINED"; sz = 21; while (text_w(FONT_BOLD, sz, B, 1.2f) > 444) sz -= 0.5f; text_center(FONT_BOLD, sz, 256, 107, B, rgb(0xE0B860), 1.2f, 0.02f); }
    for (int k = 0; k < 2; k++) for (int x = 24; x < 488; x++) for (int y = 0; y < 2; y++) if (abs(x - 256) > 20) PX(x, 82 + y) = rgb(0xC09A50);
    for (int y = 0; y < 128; y++) for (int x = 0; x < 512; x++) { float d = fbm((float)x / N, (float)y / N, 9, 5, 915), z = fbm((float)x / N * 6, (float)y / N * 0.6f, 9, 4, 917); if (d > 0.62f) PX(x, y) = mixc(PX(x, y), rgb(0x7A7060), (d - 0.62f) * 2.2f); if (z > 0.66f) PX(x, y) = mulc(PX(x, y), 1 - (z - 0.66f) * 1.4f); }
  }
  { /* cennik na kartonie */
    int X = 0, Y = 128; for (int y = 0; y < 192; y++) for (int x = 0; x < 160; x++) { C4 c = mulc(rgb(0xE6DAB8), 0.88f + 0.18f * fbm((float)x / N, (float)y / N, 12, 4, 921)); int e = x < 159 - x ? x : 159 - x, f = y < 191 - y ? y : 191 - y; e = e < f ? e : f; if (e < 3) c = rgb(0x4A3422); else if (e >= 6 && e < 8) c = rgb(0x7A1E18); c.a = 0.2f; PX(X + x, Y + y) = c; }
    text_center(FONT_SERIF, 24, X + 80, Y + 32, "Shop Rates", rgb(0x7A1E18), 1, 0.05f);
    static const char *const R_[8][2] = {{"Labor, per hour", ".90"}, {"Oil & grease", "1.25"}, {"Flat repaired", ".50"}, {"Brakes relined", "4.75"}, {"Valves ground", "6.50"}, {"Tune-up", "2.00"}, {"Battery charged", ".35"}, {"Wash & polish", "1.50"}};
    for (int i = 0; i < 8; i++) { float yb = (float)(Y + 54 + i * 15); kxp_text(FONT_TYPE, 11.5f, X + 13, yb, R_[i][0], rgb(0x2A221A), 0, 0.04f); kxp_text(FONT_TYPE, 11.5f, X + 147 - text_w(FONT_TYPE, 11.5f, R_[i][1], 0), yb, R_[i][1], rgb(0x2A221A), 0, 0.05f); }
    text_center(FONT_BOLD, 9, X + 80, Y + 177, "CASH ONLY", rgb(0x7A1E18), 1, 0.02f);
  }
  { /* tablica zleceń: kreda na łupku, starte smugi, jedno zlecenie skreślone */
    int X = 160, Y = 128; for (int y = 0; y < 192; y++) for (int x = 0; x < 256; x++) { float g = fbm((float)x / N * 0.8f, (float)y / N * 2.4f, 10, 5, 931); C4 c = mixc(rgb(0x1E2A26), rgb(0x586660), fmaxf(0, fminf((g - 0.42f) * 1.3f, 0.42f))); int e = x < 255 - x ? x : 255 - x, f = y < 191 - y ? y : 191 - y; e = e < f ? e : f; if (e < 7) c = mulc(rgb(0x8A5E38), 0.75f + 0.4f * fbm((float)(x + y) / N, (float)(e < f ? y : x) / N, 30, 3, 932)); c.a = 0.1f; PX(X + x, Y + y) = c; }
    static const char *const Z[7] = {"Sedan, Mr. Kowalski: brakes", "Milk truck no. 4: clutch", "Doctor\xe2\x80\x99s coupe: valves", "Bakery van: 2 tires", "Police sedan: radiator", "Phaeton: paint, left door", "Call about the pistons!"};
    text_center(FONT_HAND, 26, X + 128, Y + 32, "This week", rgb(0xF0EEE2), 1, 0.06f); for (int x = 74; x < 184; x++) PX(X + x, Y + 38 + (x % 23 == 0)) = rgb(0xD8D8CC);
    for (int i = 0; i < 7; i++) { C4 k = rgb(i == 6 ? 0xF0D878 : 0xE2E4DA); float sz = 17; while (text_w(FONT_HAND, sz, Z[i], 0.4f) > 224) sz -= 0.5f; kxp_text(FONT_HAND, sz, X + 16, Y + 60 + i * 20, Z[i], k, 0.4f, 0.03f); if (i == 1 || i == 3) for (int x = 14; x < 20 + (int)text_w(FONT_HAND, sz, Z[i], 0.4f); x++) PX(X + x, Y + 55 + i * 20 + (x / 40 & 1)) = rgb(0xD8DAD0); }
  }
  { /* karty zegarowe w przegródkach: trzy nazwiska, reszta pusta */
    int X = 416, Y = 128; for (int y = 0; y < 192; y++) for (int x = 0; x < 96; x++) { C4 c = mulc(rgb(0x2E3830), 0.85f + 0.3f * fbm((float)x / N, (float)y / N, 20, 3, 941)); c.a = 0.4f; PX(X + x, Y + y) = c; }
    text_center(FONT_BOLD, 10, X + 48, Y + 14, "TIME CARDS", rgb(0xD8C890), 0.5f, 0); static const char *const N_[3] = {"B. Nowak", "E. Ricci", "S. O\xe2\x80\x99" "Dea"};
    for (int i = 0; i < 8; i++) for (int k = 0; k < 2; k++) { int x0 = X + 6 + k * 44, y0 = Y + 22 + i * 21, n = i * 2 + k, jest = n < 3 || n == 5 || n == 8; for (int y = 0; y < 17; y++) for (int x = 0; x < 40; x++) PX(x0 + x, y0 + y) = jest && y < 13 ? mulc(rgb(0xE8DEC0), 0.9f + 0.1f * ((x * 7 + y) & 1)) : mulc(rgb(0x18201A), y == 16 ? 2.2f : 1); if (n < 3) kxp_text(FONT_HAND, 11, x0 + 2, y0 + 11, N_[n], rgb(0x26305A), 0, 0.05f); }
  }
  livery_cell(0, 320, 128, 64, 0xE8DCC0, 0x8A1E18, 0x8A1E18, "NO SMOKING", "GASOLINE", 951); livery_cell(128, 320, 160, 64, 0xE8DCC0, 0x24201C, 0x24201C, "Not Responsible", "FOR ARTICLES LEFT IN CARS", 953);
  livery_cell(288, 320, 128, 64, 0x20140E, 0xE0B860, 0xC09A50, "OFFICE", "G. BALDINI, PROP.", 955);
  for (int y = 0; y < 96; y++) for (int x = 0; x < 96; x++) { float r = hypotf(x - 47.5f, y - 47.5f); C4 c = r < 26 ? rgb(0xE8E0CC) : r < 44 ? rgb(0x9A2018) : r < 46.5f ? rgb(0xE8E0CC) : rgb(0x5A1410); c = mulc(c, 0.88f + 0.2f * fbm((float)x / N, (float)y / N, 18, 4, 957)); c.a = 0.7f; PX(416 + x, 320 + y) = c; }
  text_center(FONT_BOLD, 30, 464, 379, "OIL", rgb(0x1E2A4A), 1, 0.06f);
  livery_cell(0, 384, 128, 64, 0x1E2A4A, 0xF0E4C4, 0xE0B860, "TIRES", "NEW & USED", 959);
  for (int y = 0; y < 32; y++) for (int x = 0; x < 160; x++) { int k = ((x + y) / 14) & 1; C4 c = mulc(rgb(k ? 0xD8A830 : 0x1C1A18), 0.72f + 0.45f * fbm((float)x / N, (float)y / N, 22, 4, 961)); c.a = 0.2f; PX(128 + x, 384 + y) = c; } /* ostrzegawcze pasy */
  for (int y = 416; y < 448; y++) for (int x = 128; x < 288; x++) PX(x, y) = PX(x, y - 32);
  livery_cell(0, 448, 256, 64, 0x14181E, 0xF0EADA, 0x14181E, "LAKE EMPRESS", "BUFFALO", 963); livery_cell(256, 448, 256, 64, 0xE8E0CC, 0x1E3A5A, 0x1E3A5A, "PASSENGERS", "CUSTOMS \xe2\x80\xa2 BAGGAGE \xe2\x80\xa2 STREETCARS", 965);
  livery_cell(288, 384, 128, 64, 0x9A7434, 0x2A1C0E, 0x5A3E1A, "1300 Astor", "RESIDENTS & GUESTS", 967);
}
/* windy: emaliowane cyfry, para brązowych skrzydeł z promieniami, intarsja z forniru, tabliczka wytwórni, płytka z guzikami, świadectwo przeglądu */
const short WND_RC[WND_N][4] = {{0, 0, 506, 64}, {0, 64, 256, 448}, {256, 64, 256, 224}, {256, 288, 256, 56}, {256, 352, 64, 112}, {328, 352, 88, 116}, {420, 352, 88, 56}};
static float wnd_relief(float x, float y) { /* wypukłość skrzydeł: x 0..256, y 0..448 od góry; środek pary w x = 128 */
  float ax = fabsf(x - 128), h = 0; const float dx = ax, dy = 452 - y; /* promienie wychodzą ze środka progu */
  if (ax < 1.5f) return -0.9f; /* szczelina między skrzydłami */
  float e = fminf(fminf(ax - 2, 126 - ax), fminf(y - 2, 446 - y)); if (e < 9) return e < 2 ? -0.5f : 0.75f; if (e < 13) return -0.35f; /* rama */
  if (y < 96) { float k = fmodf(y + ax * 0.55f, 22); return k < 11 ? 0.55f - k * 0.03f : 0.05f; } /* jodełka u góry */
  if (y < 104) return 0.8f; if (y > 372) { float k = fmodf(ax, 16); return (y - 372) < 7 ? 0.8f : k < 8 ? 0.45f : 0.05f; } /* cokół w prążki */
  { float r = sqrtf(dx * dx + (372 - y) * (372 - y)), a = atan2f(372 - y, dx) / 1.5707963f; (void)dy; if (r < 34) return 0.9f - r * 0.004f; if (r < 40) return -0.2f; float seg = a * 7, f = seg - floorf(seg); h = f < 0.5f ? 0.55f - fabsf(f - 0.25f) * 1.2f : 0.02f; float lim = 250 + 18 * cosf(seg * 6.2831853f); if (r > lim) h = -0.05f; }
  return h;
}
static void t_winda(void) {
  fill(rgb(0x8A7048), 0.35f);
  for (int k = 0; k < 11; k++) { /* emaliowane tabliczki */
    for (int y = 0; y < 64; y++) for (int x = 0; x < 46; x++) { int e = x < 45 - x ? x : 45 - x, f = y < 63 - y ? y : 63 - y; e = e < f ? e : f; C4 c = mulc(rgb(e < 2 ? 0x2A2420 : 0xEDE6D2), 0.93f + 0.1f * fbm((float)(k * 46 + x) / N, (float)y / N, 14, 3, 1101)); c.a = 0.75f; PX(k * 46 + x, y) = c; }
    char s[2] = {(char)(k < 10 ? '0' + k : 'P'), 0}; text_center(FONT_BOLD, 50, k * 46 + 23, 50, s, rgb(0x1E1A18), 1, 0.03f);
  }
  for (int y = 0; y < 448; y++) for (int x = 0; x < 256; x++) { /* skrzydła: światło pada z góry i z lewej, w zagłębieniach siedzi ciemna patyna */
    float h = wnd_relief((float)x, (float)y), gx = wnd_relief(x + 1.0f, (float)y) - wnd_relief(x - 1.0f, (float)y), gy = wnd_relief((float)x, y + 1.0f) - wnd_relief((float)x, y - 1.0f), n = fbm((float)x / N, (float)y / N, 18, 4, 1103); float k = 0.80f + 0.26f * h - 0.22f * gx - 0.30f * gy * -1.0f + 0.14f * (n - 0.5f); k = fmaxf(0.22f, fminf(k, 1.45f));
    C4 c = mulc(mixc(rgb(0x5E4A2A), rgb(0xB48A4A), fmaxf(0, fminf(0.45f + h * 0.55f, 1))), k); if (n > 0.62f && h < 0.2f) c = mixc(c, rgb(0x4E6A58), (n - 0.62f) * 1.4f); c.a = 0.7f; PX(x, 64 + y) = c;
  }
  for (int y = 0; y < 224; y++) for (int x = 0; x < 256; x++) { /* fornir składany na cztery z rombem i wachlarzem pośrodku */
    float ax = fabsf(x - 127.5f), ay = fabsf(y - 111.5f), g = fbm(ax / N * 1.2f + ay / N * 0.8f, (ay - ax * 0.4f) / N * 0.18f + 0.3f, 60, 4, 1107), d = ax / 100 + ay / 88; C4 c = mulc(rgb(0xC89A68), 0.72f + 0.55f * g);
    if (d < 1) { float a = atan2f(ay, ax) / 1.5707963f * 6; int s = (int)a & 1; c = mulc(rgb(s ? 0xE2BE88 : 0x9A6438), 0.78f + 0.42f * fbm(ax / N, ay / N, 40, 4, 1109)); } if (fabsf(d - 1) < 0.022f || fabsf(d - 0.30f) < 0.03f) c = rgb(0x2E1C10); if (d < 0.27f) c = mulc(rgb(0xE8D8B0), 0.9f + 0.2f * g);
    int e = x < 255 - x ? x : 255 - x, f = y < 223 - y ? y : 223 - y; e = e < f ? e : f; if (e < 5) c = mulc(rgb(0x3A2414), 0.8f + 0.4f * g); else if (e >= 11 && e < 14) c = rgb(0xE0C48C); c.a = 0.55f; PX(256 + x, 64 + y) = c;
  }
  livery_cell(256, 288, 256, 56, 0xA88448, 0x2A1C0E, 0x4A3418, "Lakeside Elevator Works", "CHICAGO \xe2\x80\xa2 CAPACITY 8 PERSONS \xe2\x80\xa2 1200 LBS", 1111);
  for (int y = 0; y < 112; y++) for (int x = 0; x < 64; x++) { /* płytka: dwa gniazda na guziki, strzałki wygrawerowane */
    int e = x < 63 - x ? x : 63 - x, f = y < 111 - y ? y : 111 - y; e = e < f ? e : f; C4 c = mulc(rgb(0xC09A52), (e < 3 ? 1.2f : e < 5 ? 0.6f : 0.95f) * (0.9f + 0.2f * fbm((float)x / N * 0.3f, (float)y / N * 3, 40, 3, 1113))); for (int s = 0; s < 2; s++) { float r = hypotf(x - 31.5f, y - (s ? 76.0f : 36.0f)); if (r < 13 && r > 10.5f) c = rgb(0x4A3818); } int ty = y - 9, by = 103 - y; if ((ty >= 0 && ty < 9 && abs(x - 32) <= ty) || (by >= 0 && by < 9 && abs(x - 32) <= by)) c = rgb(0x2A1E10); c.a = 0.8f; PX(256 + x, 352 + y) = c; }
  for (int y = 0; y < 116; y++) for (int x = 0; x < 88; x++) { C4 c = mulc(rgb(0xE8DEC2), 0.9f + 0.14f * fbm((float)x / N, (float)y / N, 12, 4, 1117)); int e = x < 87 - x ? x : 87 - x, f = y < 115 - y ? y : 115 - y; e = e < f ? e : f; if (e < 4) c = rgb(0x3A2818); else if (e == 7) c = rgb(0x5A6A54); c.a = 0.4f; PX(328 + x, 352 + y) = c; }
  text_center(FONT_BOLD, 9, 372, 372, "CITY OF CHICAGO", rgb(0x2A2620), 0.3f, 0.02f); text_center(FONT_SERIF, 12, 372, 386, "Certificate", rgb(0x7A1E18), 0.3f, 0.03f); text_center(FONT_TYPE, 8.5f, 372, 398, "of inspection", rgb(0x2A2620), 0, 0.03f); for (int i = 0; i < 4; i++) for (int x = 340; x < 404 - (i == 3) * 20; x++) PX(x, 408 + i * 8) = rgb(0x8A8068); kxp_text(FONT_HAND, 13, 352, 450, "J. Murphy", rgb(0x26305A), 0, 0.05f); text_center(FONT_BOLD, 9, 372, 462, "1932", rgb(0x7A1E18), 0.6f, 0.02f);
  livery_cell(420, 352, 88, 56, 0x20140E, 0xE0B860, 0xC09A50, "Face front", "WATCH YOUR STEP", 1119);
}
static void t_neon(void) {
  fill(rgb(0x0A0A0C), 0.3f);
  const char *w[8] = {"JAZZ", "BAR", "HOTEL", "CAFE", "DANCING", "OPEN", "BILLIARDS", "CASINO"};
  uint32_t cols[8] = {0x40D0FF, 0xFF4060, 0xFFC040, 0x60FF90, 0xFF60D0, 0xFF5030, 0x60A0FF, 0xFFD060};
  for (int i = 0; i < 8; i++) {
    int y0 = i * 64;
    float sz = 50;
    while (text_w(FONT_BOLD, sz, w[i], 4) > 480) sz -= 2;
    /* poświata */
    for (int g = 3; g >= 1; g--) text_center(FONT_BOLD, sz, N / 2, y0 + 50, w[i], mulc(rgb(cols[i]), 0.25f), 4, 0.06f * g);
    text_center(FONT_BOLD, sz, N / 2, y0 + 50, w[i], mixc(rgb(cols[i]), rgb(0xFFFFFF), 0.45f), 4, 0.0f);
  }
}

/* ---------------------------------------------------------------- duże miasto */
static void two_tone(uint32_t a, uint32_t b, int per, int oct, float gloss, int seed) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      C4 c = mixc(rgb(a), rgb(b), fbm((float)x / N, (float)y / N, per, oct, seed));
      c.a = gloss;
      PX(x, y) = c;
    }
}
static void t_granite(void) { two_tone(0x8E8C88, 0xB4B1AA, 24, 4, 0.3f, 501); speckle(0.16f, 502); for (int y = 0; y < N; y++) for (int x = 0; x < 3; x++) PX(x, y) = mulc(PX(x, y), 0.6f); }
static void t_sand(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N;
      float w = 0.5f + 0.5f * sinf((v * 14 + fbm(u, v, 4, 3, 511) * 2.4f) * 6.2831853f);
      C4 c = mixc(rgb(0xB39A6E), rgb(0xD6C094), fbm(u, v, 6, 4, 512) * 0.7f + w * 0.3f);
      c.a = 0.08f;
      PX(x, y) = c;
    }
  speckle(0.07f, 513);
}
static void t_dirt(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      C4 c = mixc(rgb(0x4E4030), rgb(0x7C6A50), fbm(u, v, 5, 5, 521));
      if (worley(u, v, 26, 522, &f2, NULL) < 0.2f) c = mulc(c, 1.2f);
      float mud = fbm(u, v, 3, 3, 523);
      c.a = 0.08f;
      if (mud > 0.63f) { c = mulc(c, 0.72f); c.a = 0.5f; }
      PX(x, y) = c;
    }
  speckle(0.08f, 524);
}
static void t_rock(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = (float)x / N, v = (float)y / N, f2;
      float n = fbm(u, v, 5, 6, 531), d = worley(u, v, 7, 532, &f2, NULL), e = f2 - d;
      C4 c = mixc(rgb(0x55524C), rgb(0x8C877C), n);
      if (e < 0.06f) c = mulc(c, 0.55f + e * 7);
      if (fbm(u, v, 4, 4, 533) > 0.6f) c = mixc(c, rgb(0x5A6A3A), 0.45f);
      c.a = 0.12f;
      PX(x, y) = c;
      HX(x, y) = n + fminf(e * 2, 0.5f);
    }
  relief(2.2f, 0.2f);
}
static void t_wildgrass(void) {
  two_tone(0x4A5C2A, 0x7E8C46, 7, 5, 0.05f, 541);
  for (int k = 0; k < 9000; k++) {
    int x = (int)(rnd01(k, 0, 542) * N), y = (int)(rnd01(k, 1, 542) * N), l = 5 + (int)(rnd01(k, 2, 542) * 10);
    C4 c = mixc(rgb(0x4A5A28), rgb(0x9A9450), rnd01(k, 3, 542));
    int sl = (int)(rnd01(k, 4, 542) * 5) - 2;
    for (int q = 0; q < l; q++) { C4 *p = &PX(x + q * sl / 6, y - q); C4 m = mixc(*p, c, 0.65f); m.a = 0.05f; *p = m; }
  }
}
static void t_siding(void) { /* szalówka: poziome deski z cieniem pod zakładem */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int row = y / 32, e = y % 32;
      C4 c = mulc(rgb(0xD8D4CA), 0.92f + 0.1f * fbm((float)x / N, (float)y / N, 10, 4, 551) + 0.04f * rnd01(row, 0, 552));
      if (e > 28) c = mulc(c, 0.55f);
      else c = mulc(c, 1.0f - (28 - e) * 0.004f);
      c.a = 0.2f;
      PX(x, y) = c;
    }
}
static void t_poklad(void) { /* klepki tekowe 1/16 kafla, wyszorowane do jasnego, między nimi szew ze smoły; styki co pół kafla na przemian */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int row = y >> 5, e = y & 31, off = (int)(rnd01(row, 3, 611) * N), q = (x + off) & (N - 1), pl = q >> 8, d = q & 255;
      float u = (float)x / N, v = (float)y / N, sl = fbm(u, v * 14, 5, 4, 613), g = vnoise(u * 1.0f, v, 64, 615);
      C4 c = mixc(rgb(0xB79C74), rgb(0xD2BC98), rnd01(row * 2 + pl, 1, 612)); c = mulc(c, 0.86f + 0.22f * sl + 0.05f * g);
      float h = 0.62f; int s = e < 31 - e ? e : 31 - e; if (d < 255 - d ? d < 2 : 255 - d < 2) s = 0; if (s < 2) { c = rgb(0x2C2722); h = 0.40f; } else if (s == 2) { c = mulc(c, 0.80f); h = 0.56f; }
      if (s >= 2 && (d == 9 || d == 10 || d == 246 || d == 245) && e > 13 && e < 18) c = mulc(c, 0.62f); /* kołki w końcach klepek */
      c.a = 0.16f; PX(x, y) = c; HX(x, y) = h + 0.05f * sl;
    }
}
static void t_shingle(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int row = y / 32, off = (row & 1) * 24, col = ((x + off) & (N - 1)) / 48;
      C4 c = mixc(rgb(0x4A3C34), rgb(0x7A5E4C), rnd01(col, row, 561));
      c = mulc(c, 0.85f + 0.25f * fbm((float)x / N, (float)y / N, 20, 3, 562));
      if (y % 32 > 27) c = mulc(c, 0.5f);
      if (((x + off) & (N - 1)) % 48 < 2) c = mulc(c, 0.6f);
      c.a = 0.1f;
      PX(x, y) = c;
    }
}
static void t_terracotta(void) { /* glazurowane płyty elewacyjne */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int row = y / 64, off = (row & 1) * 64, ex = (x + off) % 128, ey = y % 64;
      C4 c = mulc(rgb(0xDCD4C0), 0.93f + 0.08f * rnd01((x + off) / 128, row, 571));
      c = mulc(c, 0.94f + 0.1f * fbm((float)x / N, (float)y / N, 8, 4, 572));
      if (ex < 2 || ey < 2) c = mulc(c, 0.72f);
      c.a = 0.45f;
      PX(x, y) = c;
    }
}
static void t_rivet(void) {
  two_tone(0xB8BCB8, 0xD0D2CC, 8, 4, 0.35f, 581);
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (fbm((float)x / N, (float)y / N, 5, 4, 582) > 0.62f) PX(x, y) = mixc(PX(x, y), rgb(0x8A5A3A), 0.4f);
  for (int k = 0; k < 16; k++)
    for (int l = 0; l < 4; l++) {
      float cx = k * 32 + 16, cy = l * 128 + (l & 1 ? 110 : 18);
      disc(cx + 1.5f, cy + 1.5f, 5, rgb(0x6A6C6A), 0.7f);
      disc(cx, cy, 4, rgb(0xD8DAD6), 0.9f);
    }
}
static void t_mullion(void) { /* stalowe okno fabryczne: małe szybki, część zabielona i wybita */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int px = x / 64, py = y / 64, ex = x % 64, ey = y % 64;
      float r = rnd01(px, py, 591);
      C4 c = r > 0.95f ? rgb(0x15181A) : r > 0.88f ? rgb(0x9AA09A) : mixc(rgb(0x4C595E), rgb(0x66757A), rnd01(px, py, 592)); /* wybite, zabielone, zakurzone */
      c = mulc(c, 0.9f + 0.15f * fbm((float)x / N, (float)y / N, 8, 3, 593));
      c.a = 0.85f;
      if (ex < 4 || ey < 4 || (px % 4 == 0 && ex < 9) || (py % 4 == 0 && ey < 9)) { c = rgb(0x2C3230); c.a = 0.2f; }
      PX(x, y) = c;
    }
}
static void t_mleczne(void) { /* szkło żłobkowane, od środka matowane: widać za nim tylko sylwetki */
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float f = sinf(x * (6.2831853f * 24 / N)), k = 0.95f + 0.05f * f, p = fbm((float)x / N, (float)y / N, 6, 4, 611); C4 c = mulc(mixc(rgb(0xE2E8DE), rgb(0xCFD8CE), p), k); /* żłobki pionowe i osad w rogach */
    c.a = fminf(0.98f, 0.86f + 0.06f * f + 0.10f * p); PX(x, y) = c;
  }
}
static void t_garage(void) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int ex = x % 128, ey = y % 128;
      C4 c = mulc(rgb(0xC8C0B0), 0.9f + 0.12f * fbm((float)x / N, (float)y / N, 10, 4, 601));
      if (ex < 6 || ey < 6) c = mulc(c, 0.5f);
      else if (ex < 14 || ey < 14 || ex > 120 || ey > 120) c = mulc(c, 0.82f);
      if (y < 128 && ex > 16 && ex < 118 && ey > 16 && ey < 118) { c = rgb(0x5A6A74); c.a = 0.9f; } else c.a = 0.2f;
      PX(x, y) = c;
    }
}
/* stare reklamy malowane na ścianach: 2 kolumny x 4 rzędy (256x128); a = krycie farby */
static void t_ghost(void) {
  static const char *A[8] = {"KRAKUS FLOUR", "SMOKE TIP TOP", "DR. HALE'S TONIC", "LAKESIDE LARD", "WAREHOUSE", "ROYAL CROWN SOAP", "COAL & ICE", "FURNITURE"};
  static const char *Bt[8] = {"BEST FOR BREAD", "5 CENTS", "GOOD FOR NERVES", "PURE & WHITE", "SPACE FOR RENT", "WASHES CLEAN", "DELIVERED DAILY", "EASY CREDIT"};
  static const uint32_t bg[8] = {0x2E4A5E, 0x6A2A22, 0x3A4A32, 0x8A7A4A, 0x3A3632, 0x7A5A2A, 0x2A2E3A, 0x5A3A4A};
  for (int k = 0; k < 8; k++) {
    int x0 = (k & 1) * 256, y0 = (k >> 1) * 128;
    for (int y = y0; y < y0 + 128; y++) for (int x = x0; x < x0 + 256; x++) PX(x, y) = rgb(bg[k]);
    for (int e = 0; e < 3; e++) { rectc(x0 + 6, y0 + 6 + e, 244, 1, rgb(0xD8CCAA), 0, 0); rectc(x0 + 6, y0 + 119 + e, 244, 1, rgb(0xD8CCAA), 0, 0); }
    float sz = 46;
    while (text_w(FONT_SERIF, sz, A[k], 1) > 232) sz -= 1;
    text_center(FONT_SERIF, sz, x0 + 128, y0 + 66, A[k], rgb(0xE8DCBC), 1, 0.05f);
    sz = 26;
    while (text_w(FONT_BOLD, sz, Bt[k], 1) > 220) sz -= 1;
    text_center(FONT_BOLD, sz, x0 + 128, y0 + 102, Bt[k], rgb(0xE8C878), 1, 0.02f);
  }
  for (int y = 0; y < N; y++) /* spłowiałe i odpadające */
    for (int x = 0; x < N; x++) {
      float w = fbm((float)x / N, (float)y / N, 9, 5, 611);
      C4 *p = &PX(x, y);
      *p = mixc(*p, rgb(0x7A5648), 0.25f + 0.35f * w);
      p->a = w > 0.62f || (y % 32 < 2 && w > 0.4f) ? 0.0f : 0.9f;
    }
}
/* afisze naklejane na murach: tani druk w dwóch kolorach, pożółkły, z oberwanymi rogami */
typedef struct { const char *t; int font; float y, sz; uint32_t c; } AfW;
static void afisz(int k, uint32_t bg, uint32_t frame, const AfW *w, int n) {
  int x0 = k % 3 * 170, y0 = k / 3 * 256; for (int y = y0; y < y0 + 256; y++) for (int x = x0; x < x0 + 170; x++) PX(x, y) = rgb(bg);
  if (frame) { rectc(x0 + 8, y0 + 8, 154, 3, rgb(frame), 0, 0); rectc(x0 + 8, y0 + 245, 154, 3, rgb(frame), 0, 0); rectc(x0 + 8, y0 + 8, 3, 240, rgb(frame), 0, 0); rectc(x0 + 159, y0 + 8, 3, 240, rgb(frame), 0, 0); }
  for (int i = 0; i < n; i++) { float sz = w[i].sz; while (text_w(w[i].font, sz, w[i].t, 1) > 142) sz -= 0.5f; text_center(w[i].font, sz, x0 + 85, y0 + w[i].y, w[i].t, rgb(w[i].c), 1, 0.03f); }
}
static void t_afisze(void) {
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { PX(x, y) = rgb(0xCFC4A8); PX(x, y).a = 0; }
  static const AfW A[] = {{"BOXING", FONT_SERIF, 48, 46, 0x8A1C16}, {"SATURDAY 8 P.M.", FONT_BOLD, 74, 18, 0x1C1A18}, {"KID MORELLO", FONT_BOLD, 116, 30, 0x1C1A18}, {"vs.", FONT_SERIF, 142, 24, 0x8A1C16}, {"JOE LASKA", FONT_BOLD, 172, 30, 0x1C1A18}, {"CICERO ARENA", FONT_SERIF, 208, 22, 0x1C1A18}, {"RINGSIDE 50\xc2\xa2", FONT_BOLD, 236, 19, 0x8A1C16}};
  static const AfW B[] = {{"ROOMS", FONT_SERIF, 66, 46, 0x1C2A40}, {"TO LET", FONT_SERIF, 108, 40, 0x1C2A40}, {"$2 A WEEK", FONT_BOLD, 152, 30, 0x1C1A18}, {"STEAM HEAT", FONT_BOLD, 184, 20, 0x1C1A18}, {"INQUIRE WITHIN", FONT_BOLD, 226, 18, 0x1C1A18}};
  static const AfW C[] = {{"BARONI BROS.", FONT_BOLD, 40, 22, 0xE8C860}, {"CIRCUS", FONT_SERIF, 92, 48, 0xF0E2C0}, {"3 RINGS", FONT_BOLD, 128, 30, 0xE8C860}, {"40 HORSES", FONT_BOLD, 160, 24, 0xF0E2C0}, {"LAKE FRONT", FONT_BOLD, 200, 24, 0xF0E2C0}, {"ONE WEEK ONLY", FONT_BOLD, 232, 18, 0xE8C860}};
  static const AfW D[] = {{"MASS", FONT_SERIF, 54, 48, 0x1C1A18}, {"MEETING", FONT_SERIF, 96, 40, 0x1C1A18}, {"JOBS NOT CHARITY", FONT_BOLD, 134, 20, 0x8A1C16}, {"UNION HALL", FONT_BOLD, 172, 26, 0x1C1A18}, {"SUNDAY 2 P.M.", FONT_BOLD, 204, 22, 0x1C1A18}, {"ALL WORKERS", FONT_BOLD, 236, 19, 0x8A1C16}};
  static const AfW E[] = {{"DANCE", FONT_SERIF, 60, 50, 0xF0E4C8}, {"EVERY NIGHT", FONT_BOLD, 92, 22, 0xD8A850}, {"10 PIECE BAND", FONT_BOLD, 136, 22, 0xF0E4C8}, {"LADIES FREE", FONT_BOLD, 170, 24, 0xD8A850}, {"PARADISE", FONT_SERIF, 210, 30, 0xF0E4C8}, {"BALLROOM", FONT_BOLD, 236, 20, 0xF0E4C8}};
  afisz(0, 0xD8C89A, 0x8A1C16, A, 7); afisz(1, 0xDCD2B8, 0, B, 5); afisz(2, 0x7A221C, 0xE8C860, C, 6); afisz(3, 0xD6C6A4, 0x1C1A18, D, 6); afisz(4, 0x22344A, 0xD8A850, E, 6);
  for (int k = 0; k < 5; k++) { int x0 = k % 3 * 170, y0 = k / 3 * 256; for (int y = 0; y < 256; y++) for (int x = 0; x < 170; x++) { /* druk blaknie, papier się marszczy, rogi odłażą */
      float u = x / 170.0f, v = y / 256.0f, w = fbm(u + k * 0.37f, v, 6, 5, 701 + k), e = fminf(fminf(x, 169 - x) / 14.0f, fminf(y, 255 - y) / 14.0f), rog = fminf(hypotf(x - (k & 1 ? 170 : 0), y - (k & 2 ? 256 : 0)) / 46.0f, 1); C4 *p = &PX(x0 + x, y0 + y);
      *p = mulc(mixc(*p, rgb(0xB8A888), 0.10f + 0.22f * w), 0.86f + 0.24f * w); if (fbm(u, v + k, 26, 3, 731 + k) > 0.68f) *p = mixc(*p, rgb(0xD8CCAE), 0.45f); p->a = e * 0.55f + w * 0.75f < 0.42f || rog + (w - 0.5f) * 0.9f < 0.42f ? 0.0f : 0.85f; } }
  /* tarcza zegara ulicznego i tabliczki skrzynek alarmowych */
  for (int y = 0; y < 170; y++) for (int x = 0; x < 170; x++) { float dx = x - 84.5f, dy = y - 84.5f, r = hypotf(dx, dy), a = atan2f(dx, -dy); C4 c = r < 82 ? mulc(rgb(0xF0E8D2), 1.02f - r * 0.0016f) : rgb(0x2A2A28); float m = fabsf(remainderf(a, 6.2831853f / 60)) * r, g = fabsf(remainderf(a, 6.2831853f / 12)) * r; if (r < 80 && r > 74 && m < 1.0f) c = rgb(0x24221E); if (r < 80 && r > 66 && g < 2.0f) c = rgb(0x1A1816); c.a = 0.9f; PX(340 + x, 256 + y) = c; }
  for (int q = 1; q <= 12; q++) { char b[4]; snprintf(b, sizeof b, "%d", q); float a = q * 6.2831853f / 12; text_center(FONT_BOLD, 21, 340 + 84.5f + sinf(a) * 54, 256 + 84.5f - cosf(a) * 54 + 7, b, rgb(0x1A1816), 0, 0.02f); }
  for (int k = 0; k < 2; k++) { for (int y = 0; y < 43; y++) for (int x = 0; x < 170; x++) { C4 c = rgb(k ? 0x20344E : 0x8E1E18); c.a = 0.9f; PX(340 + x, 426 + k * 43 + y) = c; } text_center(FONT_BOLD, k ? 30 : 23, 425, 426 + k * 43 + (k ? 31 : 29), k ? "POLICE" : "FIRE ALARM", rgb(0xF0E8D8), 2, 0.03f); }
}
const char *miasto_street(int i); /* miasto.c */
static const char *STREETS[] = {"Grand Avenue", "Chicago Avenue", "Kinzie Street", "Fulton Street", "Wacker Drive", "Lake Street", "Taylor Street",
  "Jackson Boulevard", "Roosevelt Road", "Cermak Road", "35th Street", "Ashland Avenue", "Halsted Street", "Wells Street", "State Street", "Wabash Avenue",
  "Michigan Avenue", "Packers Avenue", "Western Avenue", "Paulina Street", "Racine Avenue",
  "Grand", "Quincy", "Chinatown", "Ashland", "Halsted", "State/Lake", "Roosevelt", /* stacje kolejki */
  "FOR SALE", "FOR RENT", /* tablice przed domami */ "CAR STOP"}; /* słupek przystanku tramwaju */
#define NSTR ((int)(sizeof STREETS / sizeof STREETS[0]))
/* k-ta nazwa: najpierw stara lista (wiersz = numer), potem ulice nowego miasta; 64 na warstwę, w trzeciej 48 */
static const char *street_name(int k) { return k < NSTR ? STREETS[k] : k < 32 ? NULL : miasto_street(k - 32); }
int street_sign_uv(const char *name, int *layer, float uv[4]) {
  for (int k = 28; k < 176; k++) { const char *s = street_name(k); if (!s) { if (k < 32) continue; break; } if (strcmp(s, name)) continue;
    int l = k / 64, q = k % 64; *layer = l == 0 ? L_STREETS : l == 1 ? L_STREETS2 : L_STREETS3; uv[0] = (q >> 5) * 0.5f; uv[2] = uv[0] + 0.5f; uv[1] = (q & 31) / 32.0f; uv[3] = uv[1] + 1 / 32.0f;
    if (l == 2) { uv[0] = q / 24 * 0.5f; uv[2] = uv[0] + 0.5f; uv[1] = (q % 24) / 32.0f; uv[3] = uv[1] + 1 / 32.0f; } return 1; }
  return 0;
}
int street_sign_row(const char *name) {
  for (int i = 0; i < (int)(sizeof STREETS / sizeof STREETS[0]); i++) if (!strcmp(STREETS[i], name)) return i;
  return -1;
}
static void znaki(void) { /* STOP, ograniczenia prędkości, parking, blacha od tyłu */
  for (int y = 384; y < 512; y++) for (int x = 0; x < 512; x++) {
    int k = x / 128; float u = (x % 128 + 0.5f) / 64 - 1, v = (y - 384 + 0.5f) / 64 - 1, a = fmaxf(fmaxf(fabsf(u), fabsf(v)), (fabsf(u) + fabsf(v)) * 0.7071f), n = fbm(x / 512.0f, y / 512.0f, 20, 3, 77); C4 c = rgb(0xF0ECDE);
    if (k == 0 || k == 3) { c = k ? rgb(0x8A8C8E) : a > 0.90f || a < 0.84f ? rgb(0xE8B428) : rgb(0x1A1814); c = mulc(c, 0.9f + 0.15f * n); c.a = a < 0.97f ? 0.9f : 0; }
    else if (k == 2) { float e = fmaxf(fabsf(u), fabsf(v)); c = e > 0.93f || e < 0.86f ? rgb(0x1E4A8A) : rgb(0xF0ECDE); c.a = 0.6f; }
    else { float fx = fmodf(x - 128, 128 / 3.0f) / (128 / 3.0f), fy = fmodf((float)(y - 384), 64) / 64; float e = fminf(fminf(fx, 1 - fx) * 42.7f, fminf(fy, 1 - fy) * 64); c = e < 1.5f || e > 3.0f ? rgb(0xF0ECDE) : rgb(0x1A1814); c = mulc(c, 0.92f + 0.12f * n); c.a = 0.6f; }
    PX(x, y) = c;
  }
  text_center(FONT_BOLD, 44, 64, 384 + 80, "STOP", rgb(0x1A1814), 1, 0.05f); text_center(FONT_SERIF, 118, 320, 384 + 104, "P", rgb(0xF4F0E4), 0, 0.05f);
  static const char *V[6] = {"15", "20", "30", "35", "40", "50"};
  for (int k = 0; k < 6; k++) { float cx = 128 + (k % 3 + 0.5f) * 128 / 3.0f; int y0 = 384 + k / 3 * 64; text_center(FONT_BOLD, 11, cx, y0 + 16, "SPEED", rgb(0x1A1814), 0, 0.02f); text_center(FONT_BOLD, 11, cx, y0 + 27, "LIMIT", rgb(0x1A1814), 0, 0.02f); text_center(FONT_BOLD, 34, cx, y0 + 55, V[k], rgb(0x1A1814), 0, 0.03f); }
}
static void t_streets(int lay) { /* 32 wiersze po 16 px w dwóch kolumnach, tekst na połowie szerokości rozciągnięty w UV */
  C4 bg = rgb(0x16261E);
  bg.a = 0.5f;
  fill(bg, 0.5f);
  if (lay == 2) znaki();
  for (int q = 0; q < (lay == 2 ? 48 : 64); q++) {
    const char *STR = street_name(lay * 64 + q); int i = lay == 2 ? q % 24 : q & 31, kol = lay == 2 ? q / 24 : q >> 5; if (!STR) continue;
    char b[32];
    int n = 0;
    for (const char *p = STR; *p && n < 31; p++) b[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
    b[n] = 0;
    float sz = 15;
    while (text_w(FONT_BOLD, sz, b, 1) > 248) sz -= 0.5f;
    text_center(FONT_BOLD, sz, 128 + kol * 256, i * 16 + 13, b, rgb(0xF4F0E4), 1, 0.05f);
  }
}
/* elewacje z daleka (LOD): 1 kratka = 1 przęsło x 1 piętro; 8 x 8 przęseł w warstwie */
/* elewacja z daleka: 4 x 4 osie okienne na kafel (uv powtórzone 2 razy), alfa = szyba. Dół kafla to dół piętra. */
static void t_far(int kind) {
  const float S = N / 4.0f;
  static const float WX[3] = {0.23f, 0.37f, 0.25f}, WY0[3] = {0.25f, 0.21f, 0.19f}, WY1[3] = {0.82f, 0.80f, 0.83f}; /* połowa szerokości okna, parapet, nadproże (ułamki osi) */
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      float u = x / S - floorf(x / S), v = 1 - (y / S - floorf(y / S)), d = fabsf(u - 0.5f), hw = WX[kind], y0 = WY0[kind], y1 = WY1[kind], n = fbm((float)x / N, (float)y / N, 14, 4, 621 + kind);
      C4 c = kind == 0 ? mixc(rgb(0x70493C), rgb(0x8A5C4C), n) : kind == 1 ? mixc(rgb(0xA89E8A), rgb(0xC0B6A2), n) : mixc(rgb(0xAAA28E), rgb(0xC4BCA6), n);
      if (kind == 0) { int row = y / 5, bk = (x + (row & 1) * 7) / 14; c = mulc(c, (y % 5 == 0 ? 0.86f : 0.94f + 0.12f * rnd01(bk, row, 641))); }
      else if (y % (int)(S / 5) == 0 || (x + ((y / (int)(S / 5)) & 1) * 26) % 52 == 0) c = mulc(c, 0.88f);
      float grime = fminf(fmaxf((y0 - v) / y0, 0), 1) * (d < hw ? 1 : 0); c = mulc(c, 1 - 0.13f * grime * (0.5f + n)); /* zacieki pod parapetem */
      c.a = 0;
      if (kind == 2 && d < hw && (v < y0 || v > y1)) c = mulc(c, 0.60f); /* ciemne pasy podokienne */
      if (d < hw + 0.025f && v > y0 - 0.055f && v < y0) c = mulc(rgb(0xC4BAA6), v < y0 - 0.04f ? 0.62f : 1);             /* parapet z cieniem */
      if (kind != 2 && d < hw + 0.03f && v > y1 && v < y1 + (kind ? 0.05f : 0.075f)) c = mulc(kind ? rgb(0xCCC2AE) : rgb(0x9A6A58), v > y1 + 0.055f ? 0.8f : 1); /* nadproże */
      if (kind == 1 && v > 0.965f) c = mulc(c, 0.7f);
      if (d < hw && v > y0 && v < y1) { /* okno: węgarek w cieniu, rama, dwa skrzydła przesuwne */
        float e = fminf(hw - d, fminf(v - y0, y1 - v)), pan = kind == 1 ? fminf(fabsf(d - hw * 0.52f), 9) : 9, mid = fabsf(v - (y0 + y1) * 0.5f);
        if (e < 0.014f || (y1 - v) < 0.030f) c = mulc(c, 0.34f);
        else if (e < 0.040f || pan < 0.013f || mid < 0.012f) c = kind == 0 ? rgb(0xB8B0A0) : rgb(0x5A5248);
        else { c = rgb(0x30383E); c.a = 1; }
      }
      PX(x, y) = c;
    }
}

/* ---------------------------------------------------------------- generacja */
/* ---------------------------------------------------------------- materiały
 * Skany z assets/scans (Poly Haven, CC0). detail < 0: skan zastępuje wzór i dostaje średnią barwę `mean`
 * (dzięki temu odcienie nadawane w modelach dalej pasują); detail 0..1: wzór zostaje (płyty chodnika,
 * stolarka, tapeta), a skan dokłada mu fakturę. mul: ile razy zagęścić uv, żeby 1 m był metrem. */
typedef struct { int layer; const char *scan; uint32_t mean; float detail; int rep; float nscan, mul, nrm; int kind; float macro; } Mat;
static const Mat MT[] = {
  {L_ASPHALT, "asphalt_01", 0x6B6862, -1, 1, 1.2f, 2, 1, MK_ROAD, 1.34f},
  {L_SIDEWALK, "concrete_floor_worn_001", 0, 0.45f, 2, 0.9f, 1, 1, MK_GROUND, 0.26f},
  {L_COBBLE, "cobblestone_01", 0x5C5752, -1, 1, 1.2f, 1, 1, MK_ROAD, 0.22f},
  {L_BRICK, "red_brick_03", 0x7C5848, -1, 1, 1.1f, 3, 1, MK_PLAIN, 0.30f},
  {L_BIELONA, "red_brick_03", 0xD6D0C2, -1, 1, 1.0f, 4, 1, MK_PLAIN, 0.12f},
  {L_BRICK_DARK, "brick_wall_001", 0x5E4C40, -1, 1, 1.1f, 2, 1, MK_PLAIN, 0.30f},
  {L_STONE, "marble_01", 0xB4AA96, -1, 1, 1.1f, 2, 1, MK_PLAIN, 0.24f},
  {L_GRANITE, "concrete_floor_02", 0x98958F, -1, 1, 0.5f, 1, 1, MK_PLAIN, 0.14f},
  {L_PLASTER, "plastered_wall", 0xD2C8B4, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.14f},
  {L_TERRACOTTA, "plastered_wall", 0, 0.8f, 1, 0.8f, 1, 1, MK_PLAIN, 0.20f},
  {L_CONCRETE, "concrete_floor_worn_001", 0x7A7772, -1, 1, 0.9f, 2, 1, MK_GROUND, 1.26f},
  {L_ROOF, "gravel_concrete_03", 0x7C776E, -1, 1, 1.0f, 2, 1, MK_PLAIN, 1.30f},
  {L_SHINGLE, "roof_slates_03", 0x56483E, -1, 1, 1.2f, 1, 1, MK_PLAIN, 0.20f},
  {L_CORRUGATED, "corrugated_iron_02", 0x656669, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.30f},
  {L_WOODFLOOR, "wood_floor", 0x7E6650, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.14f},
  {L_PARQUET, "herringbone_parquet", 0x78593F, -1, 1, 1.0f, 0.5f, 1, MK_PLAIN, 0.12f},
  {L_WOOD, "walnut_veneer", 0xB4A48C, -1, 1, 1.4f, 1.2f, 1, MK_PLAIN, 0.05f},
  {L_WOOD_LIGHT, "white_oak_veneer", 0xA48C6A, -1, 1, 1.2f, 1.2f, 1, MK_PLAIN, 0.05f},
  {L_DESKI, "old_wooden_floor_01", 0x82664A, -1, 1, 1.0f, 0.95f, 1, MK_PLAIN, 0.12f}, {L_DESKI_C, "old_wooden_floor_02", 0x735C48, -1, 1, 1.0f, 0.95f, 1, MK_PLAIN, 0.12f}, {L_DESKI_S, "old_wood_floor", 0x5C4C3E, -1, 1, 1.0f, 0.95f, 1, MK_PLAIN, 0.14f}, {L_KLEPKA, "rectangular_parquet", 0x7A5A38, -1, 1, 1.0f, 0.85f, 1, MK_PLAIN, 0.12f},
  {L_LINO, "lino_0", 0, -1, 1, 1, 1.0f, 1, MK_DYE, 0.08f}, {L_LINO2, "lino_1", 0, -1, 1, 1, 1.6f, 1, MK_DYE, 0.08f}, {L_LASTRYKO, "terrazzo_tiles", 0, -1, 1, 1, 1.0f, 1, MK_PLAIN, 0.08f}, {L_POSADZKA, "floor_tiles_06", 0, -1, 1, 1, 0.9f, 1, MK_PLAIN, 0.08f},
  {L_TYNK, "painted_plaster_wall", 0xE0DCD4, -1, 1, 0.7f, 1.0f, 1, MK_PLAIN, 0.06f}, {L_TYNK_ZLY, "tynk_zly", 0, -1, 1, 1.0f, 0.8f, 1, MK_DYE, 0.10f},
  {L_TAP0 + TAP_ROZE, "tap_roze", 0, -1, 1, 1, 3.6f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_GAZKI, "tap_gazki", 0, -1, 1, 1, 3.9f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_ADAM, "tap_adam", 0, -1, 1, 1, 3.2f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_WACHL, "tap_wachl", 0, -1, 1, 1, 3.4f, 1, MK_DYE, 0.05f},
  {L_TAP0 + TAP_PASY, "tap_pasy", 0, -1, 1, 1, 3.6f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_WIERZ, "tap_wierz", 0, -1, 1, 1, 3.4f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_DECO, "tap_deco", 0, -1, 1, 1, 3.0f, 1, MK_DYE, 0.05f}, {L_TAP0 + TAP_MEDAL, "tap_medal", 0, -1, 1, 1, 3.6f, 1, MK_DYE, 0.05f},
  {L_DYWAN0 + 0, "dywan_0", 0, -1, 1, 1, 1, 1, MK_DYE, 0}, {L_DYWAN0 + 1, "dywan_1", 0, -1, 1, 1, 1, 1, MK_DYE, 0}, {L_DYWAN0 + 2, "dywan_2", 0, -1, 1, 1, 1, 1, MK_DYE, 0}, {L_DYWAN0 + 3, "dywan_3", 0, -1, 1, 1, 1, 1, MK_DYE, 0}, {L_DYWAN0 + 4, "dywan_4", 0, -1, 1, 1, 1, 1, MK_DYE, 0}, {L_DYWAN0 + 5, "dywan_5", 0, -1, 1, 1, 1, 1, MK_DYE, 0},
  {L_FIRANKA, "firanka", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0},
  {L_WAINSCOT, "boazeria", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0.16f},
  {L_DOOR, "wood_table_001", 0, 0.55f, 1, 0.4f, 1, 1, MK_PLAIN, 0},
  {L_CRATE, "wood_planks_grey", 0, 0.6f, 1, 0.5f, 1, 1, MK_PLAIN, 0},
  {L_BARREL, "wood_planks_grey", 0, 0.5f, 1, 0.4f, 1, 1, MK_PLAIN, 0},
  {L_PLANKS, "wood_planks_grey", 0x8C8276, -1, 1, 1.1f, 1, 1, MK_GROUND, 0.22f},
  {L_SIDING, "wood_planks_grey", 0, 0.35f, 1, 0.3f, 1, 1, MK_PLAIN, 0.22f},
  {L_LEATHER, "brown_leather", 0x623822, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_LEATHER_PALE, "brown_leather", 0xC2BCB2, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_VELVET, "velour_velvet", 0, 0.7f, 1, 0.6f, 1, 1, MK_CLOTH, 0},
  {L_CARPET, "dywan", 0, -1, 1, 1, 1, 1, MK_CLOTH, 0.12f},
  {L_LINEN, NULL, 0, 0, 1, 0, 1, 1, MK_CLOTH, 0},
  {L_CLOTH, "caban", 0xC7C7C7, -1, 1, 0.55f, 2, 1, MK_CLOTH, 0},
  {L_TWEED, "poly_wool_herringbone", 0, 0.35f, 1, 0.5f, 2, 1, MK_CLOTH, 0},
  {L_DENIM, "denim_fabric_04", 0xA8A8A8, -1, 1, 1.0f, 1, 1, MK_CLOTH, 0},
  {L_TIE, NULL, 0, 0, 1, 0, 1, 1, MK_CLOTH, 0},
  {L_HERRINGBONE, "poly_wool_herringbone", 0xBCBCBC, -1, 1, 0.6f, 2, 1, MK_CLOTH, 0},
  {L_PINSTRIPE, "caban", 0, 0.7f, 1, 0.7f, 1, 1, MK_CLOTH, 0},
  {L_TABLECLOTH, "rough_linen", 0, 0.8f, 1, 0.8f, 1, 1, MK_CLOTH, 0},
  {L_AWNING, "rough_linen", 0, 0.8f, 1, 0.8f, 1, 1, MK_CLOTH, 0.12f},
  {L_WALLPAPER_RED, "tapeta_cz", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0.14f},
  {L_WP_FLORAL, NULL, 0, 0, 1, 0, 1, 1, MK_PLAIN, 0.10f}, {L_WP_DAMASK, NULL, 0, 0, 1, 0, 1, 1, MK_PLAIN, 0.10f}, {L_WP_STRIPE, NULL, 0, 0, 1, 0, 1, 1, MK_PLAIN, 0.10f}, {L_HEXTILE, NULL, 0, 0, 1, 0, 1, 1, MK_PLAIN, 0.06f},
  {L_WALLPAPER_GREEN, "tapeta_zi", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0.14f},
  {L_TILE_WHITE, "white_stucco", 0, 0.4f, 1, 0.15f, 1, 1, MK_PLAIN, 0.06f},
  {L_CHECKER, "concrete_floor_02", 0, 0.22f, 2, 0.08f, 1, 1, MK_PLAIN, 0.08f},
  {L_GRASS, "leafy_grass", 0x60663E, -1, 1, 1.2f, 1.5f, 1, MK_PLAIN, 1.36f},
  {L_WILDGRASS, "forrest_ground_01", 0x5E6A38, -1, 1, 1.2f, 1.4f, 1, MK_PLAIN, 1.40f},
  {L_SAND, "dense_sand", 0xB5A689, -1, 1, 1.0f, 2, 1, MK_GROUND, 1.24f},
  {L_DIRT, "brown_mud_leaves_01", 0x5A5042, -1, 1, 1.2f, 1.5f, 1, MK_GROUND, 1.30f},
  {L_ROCK, "rock_face_03", 0x6B665A, -1, 1, 1.3f, 1, 1, MK_PLAIN, 0.30f},
  {L_GRAVEL, "rocky_trail", 0x7A7062, -1, 1, 1.0f, 2, 1, MK_GROUND, 1.24f},
  {L_FAR_BRICK, NULL, 0, 0, 1, 0, 2, 0.6f, MK_FACADE, 0.22f}, {L_FAR_STONE, NULL, 0, 0, 1, 0, 2, 0.6f, MK_FACADE, 0.18f}, {L_FAR_DECO, NULL, 0, 0, 1, 0, 2, 0.6f, MK_FACADE, 0.16f},
  {L_BARK, "bark_brown_02", 0x5C5044, -1, 1, 1.4f, 1, 1, MK_PLAIN, 0},
  {L_RIVET, "blue_metal_plate", 0, 0.5f, 1, 0.6f, 1, 1, MK_PLAIN, 0.22f},
  {L_METAL, "blue_metal_plate", 0, 0.6f, 1, 0.5f, 1, 1, MK_PLAIN, 0},
  {L_GHOST, "red_brick_03", 0, 0.5f, 1, 0.9f, 1, 1, MK_PLAIN, 0.2f},
  {L_LEAF, "lisc", 0, -1, 1, 1.0f, 1, 1, MK_LEAF, 0}, {L_FIR, "jodla", 0, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0}, {L_FOLIAGE, "zielen", 0, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0}, {L_LIGUSTR, "ligustr", 0, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0}, {L_KWIATY, "kwiaty", 0, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_BRASS, NULL, 0, 0, 1, 0, 1, 0, MK_METAL, 0},
  {L_CARPAINT, NULL, 0, 0, 1, 0, 1, 0, MK_COAT, 0},
  {L_CHROME, NULL, 0, 0, 1, 0, 1, 0, MK_METAL, 0},
  {L_ENGTURN, NULL, 0, 0, 1, 0, 1, 0, MK_METAL, 0},
  {L_SHOPWIN + 0, "wit_00", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 1, "wit_01", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 2, "wit_02", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 3, "wit_03", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f},
  {L_SHOPWIN + 4, "wit_04", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 5, "wit_05", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 6, "wit_06", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 7, "wit_07", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f},
  {L_SHOPWIN + 8, "wit_08", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 9, "wit_09", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 10, "wit_10", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 11, "wit_11", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f},
  {L_SHOPWIN + 12, "wit_12", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 13, "wit_13", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 14, "wit_14", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f}, {L_SHOPWIN + 15, "wit_15", 0, -1, 1, 0, 1, 0.43f, MK_DISPLAY, 1.632f},
  {L_OKNO + 0, "okno_00", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 1, "okno_01", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 2, "okno_02", 0, -1, 1, 0, L_RAMA + 2, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 3, "okno_03", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f},
  {L_OKNO + 4, "okno_04", 0, -1, 1, 0, L_RAMA + 1, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 5, "okno_05", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 6, "okno_06", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 7, "okno_07", 0, -1, 1, 0, L_RAMA + 2, 0.747f, MK_DISPLAY, 2.0f},
  {L_OKNO + 8, "okno_08", 0, -1, 1, 0, L_RAMA + 0, 0.747f, MK_DISPLAY, 2.0f}, {L_OKNO + 9, "okno_09", 0, -1, 1, 0, L_RAMA + 1, 0.747f, MK_DISPLAY, 2.0f},
  {L_PAINTING, "obrazy", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0},
  {L_RAMA + 0, "rama_0", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0}, {L_RAMA + 1, "rama_1", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0}, {L_RAMA + 2, "rama_2", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0},
  {L_VIEW_DAY, "widok_d", 0, -1, 1, 0, 1, 1.3f, MK_DISPLAY, 1.2f}, {L_VIEW_NIGHT, "widok_n", 0, -1, 1, 0, 1, 1.3f, MK_DISPLAY, 1.2f}, /* ulica za oknem wnętrza */
  {L_HAIR, "wlosy", 0, -1, 1, 1.0f, 1, 1, MK_HAIR, 0},
  {L_SKIN, "skora", 0, -1, 1, 1.0f, 1.8f, 0.55f, MK_SKIN, 0},
  {L_EYES, "oczy", 0, -1, 1, 0, 1, 0, MK_EYE, 0},
  {L_GUN0 + 0, "bron_0", 0, -1, 1, 1, 1, 1, MK_METAL, 0}, {L_GUN0 + 1, "bron_1", 0, -1, 1, 1, 1, 1, MK_METAL, 0}, {L_GUN0 + 2, "bron_2", 0, -1, 1, 1, 1, 1, MK_METAL, 0}, {L_GUN0 + 3, "bron_3", 0, -1, 1, 1, 1, 1, MK_METAL, 0},
  {L_GUN0 + 4, "bron_4", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0}, {L_GUN0 + 5, "bron_5", 0, -1, 1, 1, 1, 1, MK_METAL, 0}, {L_HAND, "dlon", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0, "twarz_m1", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 1, "twarz_m2", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 2, "twarz_m3", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0 + 3, "twarz_m4", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 4, "twarz_m5", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 5, "twarz_k1", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0 + 6, "twarz_k2", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 7, "twarz_k3", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 8, "twarz_d", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0 + 9, "twarz_m6", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 10, "twarz_m7", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 11, "twarz_m8", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 12, "twarz_k4", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 13, "twarz_k5", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 14, "twarz_k6", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FWR, "zmarszczki", 0, -1, 1, 1, 1, 1, MK_PLAIN, 0},
};
/* średnia barwa warstwy (do przejść gruntu: żeby środek przejścia nie był jaśniejszy od obu stron) */
uint32_t tex_mean(int layer) { for (unsigned i = 0; i < sizeof MT / sizeof MT[0]; i++) if (MT[i].layer == layer && MT[i].mean) return MT[i].mean; return 0x808080; }
static const Mat *mat_of(int L) {
  int f = prop_layer_flags(L); static KX_TLS char nm[16]; static KX_TLS Mat q; /* meble: kolejne pliki mebel_NN, rodzaj z pliku modeli */
  if (f >= 0) { snprintf(nm, sizeof nm, "mebel_%02d", L >= L_MEB0 ? L - L_MEB0 + L_PROP_LAST - L_PROP0 + 1 : L - L_PROP0); q = (Mat){L, nm, 0, -1, 1, 1, 1, 1, f & 16 ? MK_DYE : MK_PLAIN, 0}; return &q; }
  for (unsigned i = 0; i < sizeof MT / sizeof MT[0]; i++) if (MT[i].layer == L) return &MT[i]; return NULL; }
/* jedna warstwa (woła wiele wątków naraz) */
static void warstwa(int L) {
  const Mat *mt = mat_of(L);
  if (L == L_DIRT) kxp_scan_saturation(0.30f); else if (L == L_GRASS) kxp_scan_saturation(0.40f); else if (L == L_BIELONA) kxp_scan_saturation(0.12f); else kxp_scan_saturation(1); /* ruda ziemia i jesienne liście z oryginałów dawały czerwone plamy */
  if (L == L_BIELONA) kxp_scan_even(0.7f); else if (L == L_CLOTH || L == L_TWEED || L == L_HERRINGBONE || L == L_PINSTRIPE) kxp_scan_even(0.9f); else kxp_scan_even(0); /* wełna ma być równa: plamy ze zdjęcia robiły z garnituru zamsz */
  if (mt && mt->scan && mt->detail < 0 && kxp_scan(mt->scan, mt->mean, -1, mt->rep, mt->nscan)) { kxp_layer_store(L); return; }
  switch (L) {
    case L_WHITE: t_white(); break;
    case L_CLOTH: case L_LINEN: case L_DENIM: t_cloth(); break;
    case L_TWEED: t_tweed(); break;
    case L_TIE: t_tie(); break;
    case L_SKIN: t_skin(); break;
    case L_HAIR: t_hair(); break;
    case L_PINSTRIPE: t_pinstripe(); break;
    case L_HERRINGBONE: t_herringbone(); break;
    case L_EYES: t_eyes(); break;
    case L_ASPHALT: t_asphalt(); break;
    case L_SIDEWALK: t_sidewalk(); break;
    case L_COBBLE: t_cobble(); break;
    case L_BRICK: bricks(0x84493A, 0xA2654F, 0xAAA294, 16, 6, 401); break;
    case L_BRICK_DARK: bricks(0x54392E, 0x74503F, 0x8A8478, 16, 6, 411); break;
    case L_STONE: t_stone(); break;
    case L_PLASTER: t_plaster(); break;
    case L_WALLPAPER_RED: damask(rgb(0x5A1218), rgb(0x7A2A26), 421); break;
    case L_WALLPAPER_GREEN: t_wall_green(); break;
    case L_WP_FLORAL: t_wp_floral(); break;
    case L_WP_DAMASK: damask(rgb(0xDCD2BE), rgb(0xF0E9DA), 423); break;
    case L_WP_STRIPE: t_wp_stripe(); break;
    case L_HEXTILE: t_hextile(); break;
    case L_WOODFLOOR: planks(0x745030, 0x9C6E44, 6, 0.5f, 431, 1); break;
    case L_PARQUET: t_parquet(); break;
    case L_CHECKER: t_checker(); break;
    case L_CARPET: t_carpet(); break;
    case L_CONCRETE: t_concrete(); break;
    case L_ROOF: t_roof(); break;
    case L_WINDOW: t_window(); break;
    case L_DOOR: t_door(); break;
    case L_AWNING: t_awning(); break;
    case L_WOOD: t_wood(0x9A6A44, 0xCC9A6C, 0.45f, 441); break;
    case L_WOOD_LIGHT: t_wood(0x7A5634, 0xA47A4C, 0.4f, 451); break;
    case L_METAL: t_metal(); break;
    case L_BRASS: t_brass(); break;
    case L_CRATE: t_crate(); break;
    case L_BARREL: t_barrel(); break;
    case L_CORRUGATED: t_corrugated(); break;
    case L_WATER: t_water(); break;
    case L_POSTER1: poster("THE BLUE MOON", "JAZZ", "NIGHTLY \xe2\x80\xa2 DANCING", 0x1A2A4A, 0xD0C4A8, 0xC49A42, 461); break;
    case L_POSTER2: poster("VOTE FOR", "KANE", "ALDERMAN \xe2\x80\xa2 1933", 0x5A1A1A, 0xD6CAB2, 0xD6CAB2, 471); break;
    case L_POSTER3: poster("A CENTURY OF", "1933", "PROGRESS \xe2\x80\xa2 CHICAGO", 0x1A3A3A, 0xD6CAB2, 0xBE9040, 481); break;
    case L_SIGNS: t_signs(0); break;
    case L_SIGNS2: t_signs(16); break;
    case L_SIGNS3: t_signs(32); break;
    case L_SIGNS4: case L_SIGNS4 + 1: case L_SIGNS4 + 2: case L_SIGNS_LAST: t_signs(48 + (L - L_SIGNS4) * 16); break;
    case L_LIVERY: t_livery(); break;
    case L_DIAL: case L_DIAL + 1: case L_DIAL + 2: case L_DIAL + 3: case L_DIAL + 4: case L_ENGTURN: kokpit_tex(L - L_DIAL); break;
    case L_NEON: t_neon(); break;
    case L_TABLECLOTH: t_tablecloth(); break;
    case L_LEATHER: case L_LEATHER_PALE: t_leather(); break;
    case L_VELVET: t_velvet(); break;
    case L_BOOKS: t_books(); break;
    case L_STAINED: t_stained(); break;
    case L_PRISM: t_prism(); kxp_normal(2.5f); break;
    case L_GRASS: t_grass(); break;
    case L_TIN_CEILING: t_tin(); break;
    case L_WAINSCOT: t_wainscot(); break;
    case L_TILE_WHITE: t_tile_white(); break;
    case L_FOLIAGE: t_foliage(); break;
    case L_LIGUSTR: t_ligustr(); break;
    case L_KWIATY: t_kwiaty(); break;
    case L_FENCE: t_fence(); break;
    case L_GRATE: t_grate(); break;
    case L_SKYLINE: t_skyline(); break;
    case L_NEWSPAPER: t_newspaper(); break;
    case L_MAPWALL: t_mapwall(); break;
    case L_MARBLE: t_marble(); break;
    case L_BOTTLES: t_bottles(); break;
    case L_PAINTING: t_painting(); break;
    case L_FIRE: t_fire(); break;
    case L_GRAVEL: t_gravel(); break;
    case L_PAINT: t_paint(); break;
    case L_CARPAINT: fill(rgb(0xF6F6F6), 0.91f); break;
    case L_CHROME: t_chrome(); break;
    case L_TIRE: t_tire(); break;
    case L_GRANITE: t_granite(); break;
    case L_SAND: t_sand(); break;
    case L_DIRT: t_dirt(); break;
    case L_ROCK: t_rock(); break;
    case L_WILDGRASS: t_wildgrass(); break;
    case L_SIDING: t_siding(); break;
    case L_SHINGLE: t_shingle(); break;
    case L_TERRACOTTA: t_terracotta(); break;
    case L_RIVET: t_rivet(); break;
    case L_MULLION: t_mullion(); break;
    case L_GARAGE: t_garage(); break;
    case L_GHOST: t_ghost(); break;
    case L_FABULA: t_fabula(); break; case L_WINDA: t_winda(); break; case L_OBRAZY: t_obrazy(); break; case L_POKLAD: t_poklad(); break;
    case L_MLECZNE: t_mleczne(); break;
    case L_AFISZE: t_afisze(); break;
    case L_STREETS: t_streets(0); break;
    case L_STREETS2: t_streets(1); break;
    case L_STREETS3: t_streets(2); break;
    case L_FAR_BRICK: t_far(0); break;
    case L_FAR_STONE: t_far(1); break;
    case L_FAR_DECO: t_far(2); break;
  }
  if (mt && mt->scan && mt->detail >= 0) kxp_scan(mt->scan, 0, mt->detail, mt->rep, mt->nscan);
  kxp_layer_store(L);
  }
void tex_generate(void) {
  kxp_asset = kx_asset;
  kxp_begin();
  kxp_layers_begin(L_COUNT);
  kxp_layer_cutout(L_LEAF); kxp_layer_cutout(L_FIR); kxp_layer_cutout(L_FOLIAGE); kxp_layer_cutout(L_LIGUSTR); kxp_layer_cutout(L_KWIATY); kxp_layer_cutout(L_FENCE); kxp_layer_cutout(L_AFISZE); kxp_layer_cutout(L_GRATE); for (int k = 0; k < 3; k++) kxp_layer_cutout(L_RAMA + k);
  for (int L = 0; L < L_COUNT; L++) {
    const Mat *mt = mat_of(L); if (prop_layer_flags(L) > 0 && prop_layer_flags(L) & 1) kxp_layer_cutout(L);
    r_set_material(L, mt ? mt->mul : 1, mt ? mt->nrm : 1, mt ? mt->kind : MK_PLAIN, mt ? mt->macro : 0);
  }
  kxp_layers_build(warstwa);
  { unsigned arr = kxp_layers_finish(getenv("KRONIX_DUMP_TEX")); r_set_world_textures(arr, kxp_normals()); }
  kxp_end();
}
