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
/* gałki oczne: 4 kolory tęczówek obok siebie (kafelek 128x128 = szpara powiek 2.56:1) */
static void t_eyes(void) {
  static const uint32_t IR[4] = {0x5A3A22, 0x4A6A8A, 0x4E6A48, 0x2A1A12};
  fill(rgb(0xF4F0EA), 0.75f);
  for (int q = 0; q < 4; q++)
    for (int y = 0; y < 128; y++)
      for (int x = 0; x < 128; x++) {
        float dx = (x - 64) / 25.0f, dy = (y - 62) / 64.0f, d = sqrtf(dx * dx + dy * dy);
        C4 c = mixc(rgb(0xF4F0EA), rgb(0xD8A8A0), fminf(1, fabsf(x - 64) / 64.0f) * 0.4f);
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
      float st = fbm(u, v, 3, 3, 23);
      if (st > 0.6f) c = mulc(c, 1 - fminf(0.13f, (st - 0.6f) * 1.6f));
      float cr = worley(u, v, 3, 24, &f2, NULL);
      if (f2 - cr < 0.012f && rnd01(slab, 1, 25) > 0.55f) c = mulc(c, 0.78f);
      float h = 1;
      int e = ex < ey ? ex : ey, e2 = 127 - (ex > ey ? ex : ey);
      if (e2 < e) e = e2;
      if (e < 1) { c = mulc(c, 0.74f); h = 0.6f; }
      else if (e < 3) c = mulc(c, 0.93f);
      c.a = 0.2f + (st > 0.66f ? 0.45f : 0);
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
static void damask(C4 bg, C4 fg, int seed) {
  fill(bg, 0.12f);
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      /* motyw w komórce 128x170, symetria lustrzana */
      int cw = 128, ch = 128;
      int cx = x % cw, cy = y % ch;
      int sh = ((y / ch) & 1) ? cw / 2 : 0;
      cx = (x + sh) % cw;
      float px = fabsf(cx - cw / 2.0f) / (cw / 2.0f), py = (cy - ch / 2.0f) / (ch / 2.0f);
      float m = 0;
      float r1 = sqrtf(px * px * 2.2f + (py + 0.1f) * (py + 0.1f));
      if (r1 < 0.55f && r1 > 0.38f) m = 1;
      if (fabsf(py + 0.1f) < 0.08f && px < 0.75f) m = 1;
      float r2 = sqrtf((px - 0.35f) * (px - 0.35f) * 4 + (py - 0.55f) * (py - 0.55f) * 3);
      if (r2 < 0.35f) m = 1;
      float r3 = sqrtf(px * px * 6 + (py + 0.75f) * (py + 0.75f) * 6);
      if (r3 < 0.5f) m = 1;
      if (px < 0.06f && py > -0.5f && py < 0.9f) m = 1;
      float n = fbm((float)x / N, (float)y / N, 8, 3, seed);
      C4 c = m ? fg : bg;
      c = mulc(c, 0.9f + 0.2f * n);
      c.a = m ? 0.35f : 0.1f;
      PX(x, y) = c;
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
/* witryny: cztery warstwy po 2x2 (16 wystaw, patrz enum WIN_ w town_bld.c); pierwsza — [0,0] konfekcja, [1,0] spożywczy, [0,1] apteka i alkohole, [1,1] dom towarowy */
static int swx, swy;
static void sw_ell(float cx, float cy, float rx, float ry, uint32_t col) { /* bryłka z cieniowaniem */
  C4 c = rgb(col);
  for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++)
    for (int x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
      float dx = (x - cx) / rx, dy = (y - cy) / ry, d = dx * dx + dy * dy;
      if (d > 1 || x < 0 || y < 0 || x > 255 || y > 255) continue;
      C4 q = mulc(c, 0.55f + 0.6f * fmaxf(0, 1 - (dx + 0.35f) * (dx + 0.35f) - (dy + 0.4f) * (dy + 0.4f)));
      q.a = 0.85f; PX(swx + x, swy + y) = q;
    }
}
static void sw_box(int x0, int y0, int w, int h, uint32_t col, int round) { /* pudełko; round: cieniowane jak walec */
  C4 c = rgb(col);
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) {
      if (x < 0 || y < 0 || x > 255 || y > 255) continue;
      float u = (x - x0 + 0.5f) / w, k = round ? 0.45f + 0.75f * (1 - (u - 0.38f) * (u - 0.38f) * 3.4f) : (u > 0.86f ? 0.7f : 1) * (y == y0 ? 1.25f : 1);
      C4 q = mulc(c, fmaxf(0.3f, k)); q.a = 0.85f; PX(swx + x, swy + y) = q;
    }
}
static void sw_bottle(int x, int y, int w, int h, uint32_t col) {
  sw_box(x, y - h * 3 / 5, w, h * 3 / 5, col, 1);
  sw_ell(x + w * 0.5f, y - h * 0.6f, w * 0.5f, h * 0.1f, col);
  sw_box(x + w / 3, y - h, w - w / 3 * 2, h * 2 / 5, col, 1);
  sw_box(x + w / 3 - 1, y - h - 2, w - w / 3 * 2 + 2, 5, 0xB08A50, 1);
  sw_box(x + 1, y - h * 2 / 5, w - 2, h / 4, 0xE8DCC0, 1);
}
static void sw_shelf(int y) { sw_box(0, y, 256, 6, 0x5A3A22, 0); for (int x = 0; x < 256; x++) for (int e = 0; e < 7; e++) PX(swx + x, swy + y + 6 + e) = mulc(PX(swx + x, swy + y + 6 + e), 0.45f + e * 0.07f); }
static void sw_hat(float x, float y, uint32_t c) { sw_ell(x, y, 19, 5, c); sw_ell(x, y - 7, 12, 9, c); sw_box((int)x - 12, (int)y - 6, 24, 4, 0x1A1614, 1); }
static void sw_dummy(int x, uint32_t coat, uint32_t shirt, int dress) {
  sw_box(x - 2, 200, 4, 40, 0x3A2A1C, 1); sw_ell(x, 240, 15, 4, 0x3A2A1C);
  if (dress) { for (int y = 118; y < 214; y++) { int w = (int)(y < 140 ? 17 - (y - 118) * 0.22f : 12 + (y - 140) * 0.24f); sw_box(x - w, y, w * 2, 1, coat, 1); } sw_ell(x, 118, 17, 9, coat); sw_box(x - 12, 140, 24, 5, shirt, 1); }
  else {
    for (int y = 108; y < 200; y++) { int w = (int)(y < 122 ? 22 : 21 - (y < 150 ? (y - 122) * 0.18f : 5 - (y - 150) * 0.09f)); sw_box(x - w, y, w * 2, 1, coat, 1); }
    sw_ell(x, 108, 22, 9, coat);
    for (int y = 102; y < 142; y++) { int w = (142 - y) / 5; sw_box(x - w, y, w * 2, 1, shirt, 0); }
    sw_box(x - 2, 106, 5, 34, 0x8A2A24, 1);
    for (int k = 0; k < 3; k++) sw_ell(x + 1, 150 + k * 13, 2, 2, 0xD8C890);
  }
  sw_box(x - 5, 88, 10, 14, 0xD8B898, 1); sw_ell(x, 78, 11, 14, 0xE0C0A0);
}
static void sw_line(float x0, float y0, float x1, float y1, float w, uint32_t col) {
  int n = (int)(fmaxf(fabsf(x1 - x0), fabsf(y1 - y0)) / fmaxf(1, w * 0.5f)) + 1;
  for (int i = 0; i <= n; i++) sw_ell(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, w * 0.5f + 0.6f, w * 0.5f + 0.6f, col);
}
static void sw_ring(float cx, float cy, float rx, float ry, float w, uint32_t col) {
  for (int i = 0; i < 64; i++) sw_ell(cx + cosf(i * 0.0982f) * rx, cy + sinf(i * 0.0982f) * ry, w * 0.5f + 0.5f, w * 0.5f + 0.5f, col);
}
static void sw_bunch(float x, float y, float r, int seed, const uint32_t *C, int nc) { /* bukiet w wiadrze */
  sw_box((int)(x - r * 0.52f), (int)y, (int)(r * 1.04f), 30, 0x8A9494, 1); sw_box((int)(x - r * 0.6f), (int)y - 2, (int)(r * 1.2f), 4, 0xA8B2B2, 1);
  for (int k = 0; k < 26; k++) { float a = rnd01(k, seed, 301) * 6.28f, d = sqrtf(rnd01(k, seed, 302)) * r; sw_ell(x + cosf(a) * d, y - r * 0.8f + sinf(a) * d * 0.8f, 6, 3 + rnd01(k, seed, 304) * 5, k & 1 ? 0x2E5A2E : 0x44743A); }
  for (int k = 0; k < 20; k++) { float a = rnd01(k, seed, 311) * 6.28f, d = sqrtf(rnd01(k, seed, 312)) * r * 0.95f; float fx = x + cosf(a) * d, fy = y - r * 0.9f + sinf(a) * d * 0.8f; uint32_t c = C[(k + seed) % nc]; sw_ell(fx, fy, 6.5f, 6, c); sw_ell(fx, fy, 2.4f, 2.2f, 0xF0D060); }
}
static void sw_goods(int kind) { /* wystawy 4..15 */
  if (kind == 4) { /* kwiaciarnia */
    static const uint32_t R[3] = {0xC82838, 0xE04858, 0xA01828}, Y[3] = {0xF0C840, 0xF0A030, 0xF8E8B0}, P[3] = {0xE8A0C0, 0xF4E8EC, 0xC878A8}, V[3] = {0x7A58B8, 0xB098E0, 0xE8E0F4};
    sw_shelf(126); sw_bunch(40, 92, 30, 1, P, 3); sw_bunch(110, 92, 30, 2, Y, 3); sw_bunch(180, 92, 30, 3, V, 3); sw_bunch(232, 94, 22, 4, R, 3);
    sw_bunch(30, 206, 34, 5, R, 3); sw_bunch(98, 206, 36, 6, V, 3); sw_bunch(166, 206, 36, 7, P, 3); sw_bunch(228, 206, 32, 8, Y, 3);
  } else if (kind == 5) { /* księgarnia */
    static const uint32_t C[8] = {0x7A2A24, 0x2A4A3A, 0x3A3A6A, 0x8A6A2A, 0x5A2A4A, 0x3A5A6A, 0xB8A070, 0x22303A};
    for (int r = 0; r < 2; r++) { sw_shelf(74 + r * 66); for (int x = 6, k = 0; x < 246; k++) { int w = 8 + (int)(rnd01(k, r, 321) * 9), h = 36 + (int)(rnd01(k, r, 322) * 20); uint32_t c = C[(int)(rnd01(k, r, 323) * 7.99f)]; sw_box(x, 74 + r * 66 - h, w, h, c, 1); sw_box(x, 74 + r * 66 - h + 8, w, 2, 0xD8B860, 1); sw_box(x, 74 + r * 66 - 12, w, 2, 0xD8B860, 1); x += w + (k % 7 == 6 ? 14 : 1); } }
    sw_box(18, 190, 60, 44, 0xE8DCC0, 0); sw_box(47, 188, 3, 46, 0x8A7A60, 0); for (int k = 0; k < 7; k++) { sw_box(23, 197 + k * 5, 21, 1, 0x5A5048, 0); sw_box(53, 197 + k * 5, 21, 1, 0x5A5048, 0); } /* otwarta księga */
    sw_ell(128, 196, 27, 27, 0x3A6A8A); sw_ell(120, 190, 11, 9, 0x8A9A58); sw_ell(136, 204, 9, 11, 0xA8945A); sw_ring(128, 196, 30, 30, 3, 0xB89448); sw_box(124, 226, 8, 10, 0x6A4A2C, 1); /* globus */
    for (int k = 0; k < 5; k++) sw_box(176 + (k & 1) * 5, 222 - k * 13, 60 - k * 5, 12, C[(k * 3) % 8], 0);
  } else if (kind == 6) { /* jubiler i zegarmistrz */
    for (int y = 130; y < 236; y++) sw_box(0, y, 256, 1, y < 136 ? 0x8A3040 : 0x5A1824, 0);
    static const float K[4][3] = {{40, 62, 30}, {112, 52, 24}, {176, 66, 32}, {232, 54, 20}};
    for (int k = 0; k < 4; k++) { float x = K[k][0], y = K[k][1], r = K[k][2]; sw_ell(x, y, r, r, k & 1 ? 0xC8A040 : 0x5A3418); sw_ell(x, y, r * 0.82f, r * 0.82f, 0xF2EAD4); for (int h = 0; h < 12; h++) sw_ell(x + cosf(h * 0.5236f) * r * 0.66f, y + sinf(h * 0.5236f) * r * 0.66f, 1.6f, 1.6f, 0x201818); sw_line(x, y, x + r * 0.2f, y - r * 0.4f, 2.4f, 0x181414); sw_line(x, y, x + r * 0.5f, y + r * 0.22f, 1.6f, 0x181414); }
    for (int k = 0; k < 3; k++) { int x = 44 + k * 84; for (int y = 148; y < 200; y++) { int w = 9 + (int)((y - 148) * (y < 170 ? 0.35f : 0.05f)) + (y > 160 ? 6 : 0); sw_box(x - w, y, w * 2, 1, 0x2A2228, 1); } for (int q = -6; q <= 6; q++) sw_ell(x + q * 2.1f, 168 + sqrtf(fmaxf(0, 49 - q * q)) * 1.7f, 2.2f, 2.2f, k == 1 ? 0xF4F0E4 : 0xE8C050); sw_ell(x, 184, 3.5f, 4.5f, k ? 0x58B0E0 : 0xE04858); }
    for (int k = 0; k < 9; k++) { float x = 18 + k * 27; sw_ell(x, 224, 9, 5, 0xE8E0D0); sw_ring(x, 217, 5, 5, 2, 0xF0D068); sw_ell(x, 211, 2.6f, 2.6f, k % 3 == 0 ? 0xE04858 : k % 3 == 1 ? 0xE8F4FF : 0x48C088); }
  } else if (kind == 7) { /* narzędzia */
    for (int y = 10; y < 130; y += 12) for (int x = 10; x < 250; x += 12) sw_ell(x, y, 1.4f, 1.4f, 0x2A2018); /* tablica z otworami */
    for (int k = 0; k < 2; k++) { int y = 34 + k * 34; for (int x = 0; x < 78; x++) sw_box(28 + x, y - 9 + x / 9, 1, 20 - x / 7, 0xB8C0C4, 0); sw_ell(24, y, 11, 13, 0x7A4826); } /* piły */
    for (int k = 0; k < 3; k++) { int x = 128 + k * 24; sw_box(x - 2, 34, 5, 70, 0xA8784A, 1); sw_box(x - 10, 24, 21, 12, 0x6A7278, 1); } /* młotki */
    for (int k = 0; k < 4; k++) { int x = 200 + k * 13; sw_box(x - 2, 26, 4, 44 + k * 8, 0xA8B0B4, 1); sw_ring(x, 24, 4, 5, 2.5f, 0xA8B0B4); } /* klucze */
    sw_shelf(136);
    static const uint32_t C[5] = {0xB03428, 0x2A5A7A, 0xD8A030, 0x3A6A4A, 0xE8E0D0};
    for (int k = 0; k < 6; k++) { int x = 12 + k * 26; sw_box(x, 192, 22, 24, C[k % 5], 1); sw_box(x, 190, 22, 3, 0xC0C4C4, 1); if (k < 5) { sw_box(x + 13, 166, 22, 24, C[(k + 2) % 5], 1); sw_box(x + 13, 164, 22, 3, 0xC0C4C4, 1); } sw_box(x, 217, 22, 19, C[(k + 3) % 5], 1); }
    for (int k = 0; k < 4; k++) sw_ring(208, 204, 32 - k * 5, 28 - k * 4, 4, k & 1 ? 0xA08458 : 0xC0A070); /* zwój liny */
  } else if (kind == 8) { /* piekarnia */
    for (int r = 0; r < 2; r++) { sw_shelf(80 + r * 72); for (int k = 0; k < 6; k++) { float x = 24 + k * 42; sw_ell(x, 66 + r * 72, 20, 13, k & 1 ? 0xB87434 : 0xC88A48); for (int q = -1; q <= 1; q++) sw_line(x + q * 9 - 3, 58 + r * 72, x + q * 9 + 3, 66 + r * 72, 2.4f, 0xE8C48A); } }
    sw_box(8, 158, 40, 78, 0x8A6A3A, 0); for (int k = 0; k < 5; k++) sw_line(14 + k * 7, 232, 8 + k * 9, 124 + (k & 1) * 10, 8, k & 1 ? 0xC08040 : 0xD09850); /* bagietki w koszu */
    sw_box(80, 208, 66, 28, 0xF4E8E0, 1); sw_box(88, 184, 50, 24, 0xF8F0E8, 1); sw_box(97, 164, 32, 20, 0xF4E8E0, 1); for (int k = 0; k < 7; k++) sw_ell(84 + k * 10, 208, 4, 5, 0xE89AA8); for (int k = 0; k < 5; k++) sw_ell(92 + k * 10, 184, 4, 4, 0xE89AA8); sw_ell(113, 160, 6, 6, 0xC82838); /* tort */
    for (int k = 0; k < 8; k++) { float x = 170 + (k % 4) * 22, y = 224 - (k / 4) * 24; sw_ring(x, y, 8, 7, 5, 0xB06A2A); }
  } else if (kind == 9) { /* szewc */
    for (int r = 0; r < 3; r++) { int y = 84 + r * 76; sw_shelf(y); for (int k = 0; k < 4; k++) { int x = 14 + k * 62; uint32_t c = (uint32_t[]){0x5A2E1A, 0x1C1818, 0x8A5A30, 0x6A2420, 0xB8A890}[(k + r * 2) % 5]; int boot = (k + r) % 3 == 0; for (int p = 0; p < 2; p++) { int q = x + p * 9; sw_ell(q + 22, y - 7, 17, 7, c); sw_box(q + 2, y - (boot ? 44 : 20), 16, boot ? 42 : 18, c, 1); sw_box(q + 2, y - 3, 38, 3, 0x181210, 0); sw_box(q + 2, y - 6, 9, 6, 0x181210, 0); if (boot) for (int l = 0; l < 4; l++) sw_box(q + 13, y - 38 + l * 8, 6, 2, 0xD8C8A8, 0); } } }
  } else if (kind == 10) { /* muzyka */
    sw_shelf(116);
    for (int k = 0; k < 2; k++) { float x = 44 + k * 58; sw_ell(x, 82, 20, 22, k ? 0x8A3A1A : 0xA85A24); sw_ell(x, 52, 15, 17, k ? 0x8A3A1A : 0xA85A24); sw_box((int)x - 2, 8, 5, 74, 0x201410, 1); sw_ell(x, 6, 6, 5, 0x4A2210); sw_box((int)x - 7, 84, 14, 3, 0x201410, 0); } /* skrzypce */
    sw_ring(168, 66, 26, 16, 6, 0xE0B040); sw_line(142, 66, 204, 58, 6, 0xE0B040); for (int k = 0; k < 14; k++) sw_ell(204 + k * 2, 58, 2, 5 + k * 1.3f, 0xE8C050); for (int k = 0; k < 3; k++) sw_box(160 + k * 9, 38, 4, 20, 0xF0D078, 1); /* trąbka */
    for (int k = 0; k < 3; k++) { float x = 40 + k * 32; sw_ell(x, 198 + k * 4, 32, 32, 0x141216); sw_ring(x, 198 + k * 4, 22, 22, 1, 0x34303A); sw_ell(x, 198 + k * 4, 10, 10, k == 1 ? 0x2A5A7A : 0xB03428); sw_ell(x, 198 + k * 4, 2, 2, 0xE8E0D0); } /* płyty */
    for (int y = 150; y < 236; y++) { int w = 16 + (int)(fabsf(y - 172.0f) < 14 ? 4 : 0) + (y > 182 ? (int)(14 - fabsf(y - 212.0f) * 0.2f) : 0); sw_box(196 - w, y, w * 2, 1, 0xC07A38, 1); } sw_box(193, 124, 7, 90, 0x2A1810, 1); sw_ell(196, 200, 9, 9, 0x181010); /* gitara */
  } else if (kind == 11) { /* fryzjer */
    sw_box(100, 14, 116, 100, 0xC8A050, 0); sw_box(107, 21, 102, 86, 0xA8C0C8, 0); sw_line(120, 90, 180, 32, 5, 0xD8E8EC); sw_line(140, 98, 200, 42, 3, 0xD8E8EC); /* lustro */
    for (int y = 30; y < 200; y++) for (int x = 26; x < 58; x++) { int st = ((x - 26 + y) / 11) % 4; uint32_t c = st == 0 ? 0xC82838 : st == 2 ? 0x2A4A9A : 0xF4F0E8; sw_box(x, y, 1, 1, c, 0); PX(swx + x, swy + y) = mulc(rgb(c), 0.55f + 0.6f * (1 - fabsf((x - 38) / 16.0f))); PX(swx + x, swy + y).a = 0.85f; }
    sw_ell(42, 26, 19, 11, 0xE0C060); sw_ell(42, 204, 19, 9, 0xE0C060); /* słup */
    sw_shelf(136); for (int k = 0; k < 6; k++) sw_bottle(88 + k * 26, 135, 13, 30, (uint32_t[]){0x4A8A5A, 0xD8A030, 0x3A6A9A, 0xB04848}[k % 4]);
    sw_box(118, 190, 62, 16, 0x7A2028, 1); sw_box(168, 146, 16, 50, 0x7A2028, 1); sw_box(140, 206, 14, 22, 0xC0C8CC, 1); sw_ell(147, 232, 30, 6, 0xC0C8CC); sw_box(112, 178, 52, 5, 0xC0C8CC, 0); sw_ell(176, 142, 12, 8, 0x8A2830); /* fotel */
  } else if (kind == 12) { /* pralnia: koszule na wieszakach i paczki */
    sw_box(0, 22, 256, 4, 0x9A9A98, 1);
    static const uint32_t C[6] = {0xF4F0E8, 0xD8E4F0, 0xF0E4D0, 0xE8E8E8, 0xC8D8C8, 0xF4F0E8};
    for (int k = 0; k < 6; k++) { int x = 24 + k * 42; sw_ring(x, 26, 4, 5, 2, 0x8A8A88); for (int y = 34; y < 130; y++) { int w = y < 46 ? 6 + (y - 34) : 17; sw_box(x - w, y, w * 2, 1, C[k], 1); } sw_box(x - 1, 40, 2, 86, 0xB8B0A4, 0); for (int q = 0; q < 5; q++) sw_ell(x, 52 + q * 15, 1.7f, 1.7f, 0x6A6460); sw_line(x - 14, 48, x - 19, 104, 9, C[k]); sw_line(x + 14, 48, x + 19, 104, 9, C[k]); }
    sw_shelf(160); for (int k = 0; k < 4; k++) for (int r = 0; r < 3 - (k & 1); r++) { sw_box(10 + k * 46, 216 - r * 21, 42, 20, r & 1 ? 0xB89A68 : 0xC8AA78, 0); sw_box(30 + k * 46, 216 - r * 21, 2, 20, 0xF0E8D8, 0); }
    sw_ell(222, 226, 22, 9, 0x4A5056); sw_box(202, 214, 38, 12, 0x5A6268, 1); sw_ring(222, 206, 12, 9, 5, 0x2A1810); /* żelazko */
  } else if (kind == 13) { /* trafika */
    sw_shelf(92); for (int k = 0; k < 4; k++) { int x = 8 + k * 62; sw_box(x, 58, 54, 34, 0x9A6A34, 0); sw_box(x, 40, 54, 18, 0xC89A54, 0); sw_ell(x + 27, 49, 12, 7, 0xB03428); for (int q = 0; q < 6; q++) sw_box(x + 3 + q * 8, 62, 7, 12, 0x5A3218, 1); } /* pudła cygar */
    sw_shelf(162); for (int k = 0; k < 5; k++) { int x = 26 + k * 50; sw_ell(x - 8, 146, 10, 12, 0x5A2A14); sw_ell(x - 8, 138, 7, 3, 0x1A100C); sw_line(x, 152, x + 24, 140, 5, 0x3A1C10); } /* fajki */
    static const uint32_t C[4] = {0x3A5A3A, 0x7A2A24, 0x2A3A6A, 0xC8A040};
    for (int k = 0; k < 5; k++) { int x = 12 + k * 34; sw_box(x, 194, 28, 42, C[k % 4], 1); sw_box(x, 206, 28, 14, 0xE8DCC0, 1); sw_box(x - 1, 190, 30, 6, 0xC0A050, 1); }
    for (int r = 0; r < 4; r++) for (int k = 0; k < 4 - r; k++) sw_box(188 + k * 17 + r * 8, 218 - r * 19, 15, 18, (k + r) & 1 ? 0xF0E8D8 : 0xB83430, 0);
  } else if (kind == 14) { /* chińska herbaciarnia */
    for (int k = 0; k < 3; k++) { float x = 42 + k * 86; sw_box((int)x - 1, 0, 2, 22, 0xC8A040, 0); sw_ell(x, 48, 27, 25, 0xD03020); for (int q = -2; q <= 2; q++) sw_line(x + q * 9, 26 + abs(q) * 3, x + q * 9, 70 - abs(q) * 3, 1.4f, 0x8A1810); sw_box((int)x - 11, 22, 22, 5, 0xE0B848, 1); sw_box((int)x - 11, 70, 22, 5, 0xE0B848, 1); for (int q = -2; q <= 2; q++) sw_box((int)x + q * 4, 75, 2, 18, 0xE8C050, 0); }
    sw_shelf(154); static const uint32_t C[4] = {0x1E5A48, 0x8A2420, 0x24406A, 0xB88A30};
    for (int k = 0; k < 7; k++) { int x = 8 + k * 35; sw_box(x, 118, 29, 36, C[k % 4], 1); sw_ell(x + 14, 136, 9, 9, 0xF0DCA0); sw_box(x + 5, 112, 19, 7, C[k % 4], 1); } /* puszki herbaty */
    for (int k = 0; k < 2; k++) { float x = 42 + k * 170; sw_ell(x, 206, 24, 30, 0xF0F2F4); sw_box((int)x - 9, 168, 18, 14, 0xF0F2F4, 1); sw_ell(x, 168, 13, 4, 0x2A4A9A); for (int q = 0; q < 6; q++) sw_ell(x - 12 + (q % 3) * 12, 198 + (q / 3) * 15, 4.5f, 4, 0x3458A8); } /* wazy */
    sw_ell(127, 214, 25, 21, 0x4A6A4A); sw_ell(127, 192, 11, 4, 0x3A583A); sw_ell(127, 187, 4, 4, 0xC8A040); sw_line(150, 214, 170, 196, 7, 0x4A6A4A); sw_ring(100, 212, 12, 13, 5, 0x4A6A4A); /* imbryk */
  } else { /* 15: jadłodajnia i restauracja: zazdrostka, stolik w środku, ciasta */
    for (int y = 0; y < 112; y++) sw_box(0, y, 256, 1, 0x6A4A28 - (y / 14) * 0x010101, 0);
    for (int k = 0; k < 3; k++) { float x = 44 + k * 84; sw_box((int)x - 1, 0, 2, 26, 0x2A2018, 0); sw_ell(x, 36, 20, 12, 0xF8E0A0); sw_ell(x, 44, 11, 6, 0xFFF4D0); } /* lampy nad stolikami */
    for (int k = 0; k < 2; k++) { float x = 74 + k * 112; sw_ell(x - 22, 88, 8, 10, 0xD8B090); sw_box((int)x - 34, 97, 24, 20, k ? 0x3A4456 : 0x6A2A34, 1); sw_ell(x + 22, 88, 8, 10, 0xD8B090); sw_box((int)x + 10, 97, 24, 20, k ? 0x8A7A5A : 0x2A2A30, 1); sw_ell(x - 22, 80, 9, 5, 0x2A1810); sw_ell(x + 22, 80, 10, 5, 0x3A2A1A); } /* goście */
    sw_box(0, 110, 256, 5, 0xC8A040, 1);
    for (int y = 114; y < 190; y++) for (int x = 0; x < 256; x++) { int c = ((x / 12) + (y / 12)) & 1; C4 q = mulc(rgb(c ? 0xB83430 : 0xF4ECDC), 0.8f + 0.24f * sinf(x * 0.33f)); q.a = 0.85f; PX(swx + x, swy + y) = q; } /* zazdrostka w kratę */
    for (int k = 0; k < 3; k++) { float x = 46 + k * 82; sw_ell(x, 226, 30, 8, 0xE8E8E4); sw_ell(x, 216, 26, 11, k == 1 ? 0xE8D8B8 : 0xC8883C); sw_ell(x, 211, 20, 6, k == 0 ? 0x9A2430 : k == 1 ? 0xF8F0E0 : 0xE0A850); }
  }
}
static void t_shopwin(int base) {
  for (int q = 0; q < 4; q++) {
    swx = (q & 1) * 256; swy = (q >> 1) * 256;
    static const uint32_t B0[4] = {0x8A6A58, 0xA89468, 0x5A6A60, 0x7A6A7A}, B1[4] = {0x3A2420, 0x4A3A22, 0x20302C, 0x302834};
    for (int y = 0; y < 256; y++)
      for (int x = 0; x < 256; x++) { /* tło: zasłona w fałdach, u dołu blat */
        C4 c = mixc(rgb(B0[(q + base / 4) & 3]), rgb(B1[(q + base / 4) & 3]), y / 256.0f);
        c = mulc(c, 0.86f + 0.14f * sinf(x * 0.21f + sinf(y * 0.02f) * 0.7f));
        if (y > 236) c = mulc(rgb(0x6A4A2C), 1.1f - (y - 236) * 0.02f);
        c.a = 0.85f; PX(swx + x, swy + y) = c;
      }
    if (base) sw_goods(base + q);
    else if (q == 0) {
      sw_dummy(66, 0x3A4456, 0xE8E4DA, 0); sw_dummy(190, 0x9A3444, 0xE8D8A0, 1);
      sw_hat(66, 62, 0x3A3430); sw_ell(190, 64, 14, 11, 0x8A2C3A);
      sw_shelf(48); sw_hat(26, 46, 0x6A5A48); sw_hat(128, 46, 0x2A2A30); sw_hat(232, 46, 0x8A7A60);
      sw_box(108, 212, 40, 22, 0xC8B890, 0); sw_box(114, 196, 30, 16, 0x7A8A9A, 0); /* pudła na koszule */
      for (int k = 0; k < 2; k++) { sw_ell(24 + k * 14, 234, 12, 5, 0x5A2E1A); sw_ell(222 + k * 14, 234, 11, 5, 0x1C1818); }
    } else if (q == 1) {
      sw_box(0, 18, 256, 4, 0x9A9A98, 1);
      for (int k = 0; k < 9; k++) { int x = 16 + k * 28; if (k % 3 == 1) { sw_box(x - 1, 20, 2, 12, 0xC8B890, 0); sw_ell(x, 52, 13, 24, 0x9A4A34); sw_ell(x, 34, 6, 8, 0xE0C8A8); } else for (int e = 0; e < 4; e++) sw_ell(x + (e & 1 ? 2 : -2), 32 + e * 13, 5, 8, 0xA04030); }
      sw_shelf(146); sw_shelf(236);
      for (int k = 0; k < 6; k++) sw_ell(22 + k * 21, 138, 13, 9, k % 2 ? 0xB87838 : 0xC88A48);
      for (int r = 0; r < 4; r++) for (int k = 0; k < 4 - r; k++) sw_box(152 + k * 24 + r * 12, 126 - r * 20, 20, 19, (k + r) & 1 ? 0xB03428 : 0x3A6A4A, 1);
      for (int r = 0; r < 4; r++) for (int k = 0; k < 6 - r; k++) sw_ell(20 + k * 17 + r * 8, 226 - r * 14, 9, 9, r % 2 ? 0xC03A28 : 0xD8A030);
      sw_ell(170, 214, 32, 19, 0xE8C860); sw_box(170, 196, 30, 36, 0xF0DC90, 0); /* ser */
      for (int k = 0; k < 3; k++) sw_bottle(212 + k * 14, 235, 12, 56, 0xE8E8DC);
    } else if (q == 2) {
      for (int r = 0; r < 3; r++) {
        int y = 84 + r * 76;
        sw_shelf(y);
        for (int x = 8, k = 0; x < 240; k++) { int w = 13 + (int)(rnd01(k, r, 131) * 9), h = 34 + (int)(rnd01(k, r, 132) * 28); static const uint32_t C[7] = {0x3A6A3A, 0x7A4A1C, 0x2A4A7A, 0xA8B8A8, 0x8A2A24, 0xC8A040, 0x4A7A7A}; sw_bottle(x, y, w, h, C[hsh(k, r, 133) % 7]); x += w + 4; }
      }
    } else {
      sw_shelf(110); sw_shelf(236);
      sw_box(18, 52, 58, 58, 0x6A3C1E, 1); sw_ell(47, 52, 29, 26, 0x7A4826); sw_ell(47, 58, 18, 16, 0xC8A870); sw_box(30, 84, 34, 10, 0x2A1C10, 0); for (int k = 0; k < 3; k++) sw_ell(35 + k * 12, 101, 4, 4, 0xD8C090); /* radio */
      sw_ell(118, 74, 24, 24, 0x5A3A20); sw_ell(118, 74, 19, 19, 0xF0E8D4); sw_box(117, 58, 2, 17, 0x181818, 0); sw_box(118, 73, 13, 2, 0x181818, 0); /* zegar */
      sw_box(176, 72, 5, 38, 0xB89448, 1); sw_ell(178, 108, 17, 4, 0xB89448); for (int y = 40; y < 74; y++) { int w = 12 + (y - 40) / 2; sw_box(178 - w, y, w * 2, 1, 0xE8D090, 1); } /* lampa */
      for (int k = 0; k < 6; k++) sw_box(212 + k * 7, 78 - (k % 3) * 5, 6, 32 + (k % 3) * 5, (uint32_t[]){0x7A2A24, 0x2A4A3A, 0x3A3A6A, 0x8A6A2A, 0x5A2A4A, 0x3A5A6A}[k], 1);
      sw_box(14, 176, 74, 60, 0x7A5030, 0); sw_box(20, 182, 62, 6, 0x4A2C18, 0); sw_ell(51, 160, 30, 26, 0xC8A050); sw_ell(51, 160, 21, 18, 0x4A3A20); /* gramofon */
      sw_ell(130, 210, 24, 25, 0xD8D8D0); sw_ell(130, 184, 9, 6, 0x303030); sw_box(152, 198, 22, 5, 0xD8D8D0, 1); /* czajnik */
      for (int k = 0; k < 4; k++) sw_box(186 + (k % 2) * 6, 214 - k * 20, 54 - k * 8, 20, (uint32_t[]){0xB8A070, 0x8A3430, 0x4A6A7A, 0xC8B890}[k], 0);
    }
    /* odblask szyby i rama */
    for (int y = 0; y < 256; y++)
      for (int x = 0; x < 256; x++) {
        float r = fmaxf(0, sinf((x * 1.5f + y) / 256.0f * 4.6f + q));
        C4 *p = &PX(swx + x, swy + y);
        p->r += r * r * 0.07f; p->g += r * r * 0.08f; p->b += r * r * 0.09f;
        if (x < 4 || x > 251 || y < 4 || y > 251) *p = rgb(0x1C140E);
      }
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
      C4 c = mixc(rgb(0xD8C590), rgb(0x8A7A50), v);
      c = mulc(c, 0.85f + 0.2f * sinf((u - v) * 8));
      c.a = 0.9f;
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
      C4 c = mixc(rgb(0x8A6A2A), rgb(0xD8B460), fbm(u, v, 4, 4, 171));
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

/* twarze: 4x4 kafelki po 128 px; tło białe (kolor skóry z wierzchołków) */
/* Twarz 128x128: bryłę (nos, oczodoły, policzki) robi siatka w human.c, tu tylko kolor.
 * Piksel (px,py) = położenie na twarzy: x = (px-64)*0.00104, y od czubka czoła w dół. */
static void face_dot(int ox, int oy, float x, float y, float r, C4 c, float a) {
  for (int j = (int)floorf(y - r - 1); j <= (int)(y + r + 1); j++)
    for (int i = (int)floorf(x - r - 1); i <= (int)(x + r + 1); i++) {
      if (i < 2 || j < 2 || i > 125 || j > 125) continue;
      float d = sqrtf((i - x) * (i - x) + (j - y) * (j - y)), k = r + 0.5f - d;
      if (k <= 0) continue;
      if (k > 1) k = 1;
      C4 *p = &PX(ox + i, oy + j);
      float g = p->a;
      *p = mixc(*p, c, k * a); p->a = g;
    }
}
static void face_line(int ox, int oy, float x0, float y0, float x1, float y1, float bend, float w0, float w1, C4 c, float a) {
  for (int k = 0; k <= 40; k++) {
    float t = k / 40.0f;
    face_dot(ox, oy, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + bend * 4 * t * (1 - t), w0 + (w1 - w0) * t, c, a);
  }
}
static void face_soft(int ox, int oy, float cx, float cy, float sx, float sy, C4 c, float a) {
  for (int j = 2; j < 126; j++)
    for (int i = 2; i < 126; i++) {
      float k = a * expf(-((i - cx) * (i - cx) / (sx * sx) + (j - cy) * (j - cy) / (sy * sy)));
      if (k < 0.01f) continue;
      C4 *p = &PX(ox + i, oy + j);
      float g = p->a;
      *p = mixc(*p, c, k); p->a = g;
    }
}
static void face(int idx) {
  int ox = (idx % 4) * 128, oy = (idx / 4) * 128;
  int female = idx == 4 || idx == 5 || idx == 11, old = idx == 3 || idx == 5, asian = idx == 7, thug = idx == 9, kid = idx == 14;
  C4 skin = mulc(rgb(0xF4F0EC), 0.93f), brow = old ? rgb(0xA8A29C) : idx == 5 ? rgb(0x8A7050) : rgb(0x2C2018), dark = rgb(0x2A1A14);
  for (int y = 0; y < 128; y++)
    for (int x = 0; x < 128; x++) {
      float e = fminf(fminf(x, 127 - x), fminf(y, 127 - y)) / 14.0f;
      C4 c = mulc(skin, 1 + (rnd01(x, y, 280 + idx) - 0.5f) * 0.035f * (e < 1 ? e : 1));
      c.a = 0.3f;
      PX(ox + x, oy + y) = c;
    }
  /* rumieniec, cień oczodołów i pod żuchwą */
  for (int s = -1; s <= 1; s += 2) {
    face_soft(ox, oy, 64 + s * 27, 79, 13, 9, rgb(0xE89A86), female ? 0.30f : 0.10f);
    face_soft(ox, oy, 64 + s * 21, 57, 15, 9, female ? rgb(0x8A6A6A) : rgb(0xA08070), female ? 0.42f : 0.36f);
    face_soft(ox, oy, 64 + s * 20, 65, 9, 4, rgb(0x9A7468), old || thug ? 0.4f : 0.18f); /* worki pod oczami */
  }
  face_soft(ox, oy, 64, 88, 7, 4, rgb(0xA0705E), 0.34f);   /* cień pod nosem */
  face_soft(ox, oy, 64, 86, 12, 5, rgb(0xD08A78), 0.16f);
  face_soft(ox, oy, 64, 107, 12, 3.5f, rgb(0x9A6E5C), 0.3f); /* pod dolną wargą */
  if (!female && !kid) { /* świeżo ogolony zarost */
    float k = idx == 2 ? 0.62f : thug || idx == 10 ? 0.4f : idx == 6 || idx == 12 ? 0.16f : 0.26f;
    for (int y = 84; y < 126; y++)
      for (int x = 4; x < 124; x++) {
        float dx = (x - 64) / 58.0f, m = 1 - 0.75f * expf(-(dx * dx * 9 + (y - 99) * (y - 99) / 40.0f)); /* słabszy przy ustach */
        float e = fmaxf(0, fminf(1, fminf((y - 84 + 14 * (fabsf(dx) - 0.5f)) / 14.0f, fminf(fminf((x - 14) / 12.0f, (114 - x) / 12.0f), (125 - y) / 6.0f))));
        C4 *p = &PX(ox + x, oy + y); float g = p->a;
        *p = mixc(*p, old ? rgb(0xB0ACA8) : rgb(0x5C4C48), k * m * e * (0.55f + 0.45f * rnd01(x, y, 281))); p->a = g;
      }
  }
  for (int s = -1; s <= 1; s += 2) {
    float cx = 64 + s * 21.1f, cy = 55, w = 10.6f, hU = asian ? 3.4f : 4.6f, hL = asian ? 2.4f : 3.2f;
    for (int j = -7; j <= 6; j++)
      for (int i = -12; i <= 12; i++) { /* oko (widoczne z daleka; z bliska przykrywa je gałka z L_EYES) */
        float u = i / w, k = 1 - u * u;
        if (k <= 0 || j < -hU * k || j > hL * k) continue;
        float d = sqrtf((float)(i * i + j * j));
        C4 c = d < 1.9f ? rgb(0x0A0808) : d < 4.1f ? rgb(0x3A281C) : rgb(0xFFFFFF);
        PX(ox + (int)cx + i, oy + (int)cy + j) = c; PX(ox + (int)cx + i, oy + (int)cy + j).a = 0.6f;
      }
    for (int k = -11; k <= 11; k++) { /* powieki: ciemna linia rzęs, załamanie powieki */
      float u = k / 11.0f, q = 1 - u * u;
      face_dot(ox, oy, cx + k, cy - hU * q - 0.8f, female ? 1.6f : 1.1f, dark, 0.95f);
      face_dot(ox, oy, cx + k, cy + hL * q + 0.9f, 0.7f, rgb(0x7A5248), 0.55f);
      if (!asian) face_dot(ox, oy, cx + k, cy - hU * q - (female ? 5.0f : 4.2f), 0.8f, rgb(0x8A6456), 0.6f);
    }
    if (female) for (int k = 0; k < 4; k++) face_line(ox, oy, cx + s * (6 + k * 2), cy - 4 + k * 0.7f, cx + s * (9 + k * 2.4f), cy - 8 + k * 1.1f, 0, 0.8f, 0.4f, dark, 0.9f);
    /* brew: łuk zwężający się ku skroni */
    float by = cy - (female ? 13.5f : 11.5f), tilt = thug ? 5.0f : idx == 8 || idx == 10 ? 3.0f : idx == 15 ? -2.0f : idx == 12 ? -2.5f : 0.5f;
    face_line(ox, oy, 64 + s * 10.5f, by + 2 + tilt * 0.6f, 64 + s * 34.0f, by + 1 - tilt * 0.4f, female ? -4.5f : -3.0f, female ? 1.1f : old ? 2.5f : 2.2f, female ? 0.5f : 1.0f, brow, 0.95f);
    if (thug) face_line(ox, oy, 64 + s * 4, 38, 64 + s * 5.5f, 50, 0, 0.8f, 0.5f, rgb(0x8A5C4C), 0.7f); /* marsowa zmarszczka */
    if (old) { /* kurze łapki, bruzdy */
      for (int k = 0; k < 3; k++) face_line(ox, oy, cx + s * 13, cy - 1 + k * 3, cx + s * 21, cy - 5 + k * 6, 0, 0.8f, 0.4f, rgb(0xB89484), 0.5f);
      face_line(ox, oy, 64 + s * 12, 78, 64 + s * 20, 97, 1, 1.2f, 0.8f, rgb(0xA88474), 0.5f);
    } else if (!female && !kid) face_line(ox, oy, 64 + s * 11, 80, 64 + s * 18, 95, 1, 1.2f, 0.7f, rgb(0xC8A090), 0.3f);
    face_dot(ox, oy, 64 + s * 5.0f, 84.5f, 1.6f, rgb(0x6A4234), 0.65f); /* nozdrza */
  }
  if (old) for (int k = 0; k < 3; k++) face_line(ox, oy, 36, 14 + k * 8, 92, 14 + k * 8, -2, 0.9f, 0.9f, rgb(0xC0A090), 0.45f);
  /* usta: górna i dolna warga + linia */
  float my = 98, mw = female ? 13.0f : thug ? 15.0f : 14.0f, curve = thug ? 2.5f : idx == 15 || kid ? -2.5f : idx == 8 ? -1.0f : 0.3f;
  C4 lip = female ? (idx == 5 ? rgb(0xC0707A) : rgb(0xB81E34)) : rgb(0xC07C6C);
  for (int k = -15; k <= 15; k++) {
    float u = k / 15.0f, x = 64 + u * mw, q = 1 - u * u, yy = my + curve * u * u;
    float bow = female ? 2.6f * q * (1 - 0.35f * expf(-u * u * 40)) : 1.4f * q;
    face_dot(ox, oy, x, yy - bow * 0.55f, 0.7f + bow * 0.6f, lip, female ? 1 : 0.55f);
    face_dot(ox, oy, x, yy + (female ? 2.2f : 1.7f) * q, 0.7f + (female ? 2.2f : 1.6f) * q, female ? mulc(lip, 1.12f) : lip, female ? 1 : 0.5f);
  }
  face_line(ox, oy, 64 - mw - 0.5f, my + curve, 64 + mw + 0.5f, my + curve, -curve * 0.75f, 0.9f, 0.9f, female ? rgb(0x4A0E18) : rgb(0x6A3830), 0.9f);
  if (idx == 1 || idx == 3)
    for (int k = -18; k <= 18; k++) { float u = k / 18.0f; face_dot(ox, oy, 64 + k, 91.5f + u * u * 5, 3.6f * (1 - u * u * 0.75f), old ? rgb(0xBEB8B2) : rgb(0x2A1C12), 0.96f); }
  if (idx == 8) for (int k = -15; k <= 15; k++) if (abs(k) > 1) face_dot(ox, oy, 64 + k, 92 + k * k * 0.012f, 1.5f - abs(k) * 0.05f, rgb(0x1A1210), 0.96f); /* cienki wąsik */
  if (idx == 7) for (int k = -15; k <= 15; k++) if (abs(k) > 3) face_dot(ox, oy, 64 + k, 92 + k * k * 0.03f, 1.2f, rgb(0x1A1210), 0.9f);
  if (idx == 10) { face_line(ox, oy, 84, 40, 92, 82, 1, 1.4f, 0.9f, rgb(0xC87E78), 0.9f); face_line(ox, oy, 86, 40, 94, 82, 1, 0.6f, 0.4f, rgb(0x7A3A38), 0.7f); } /* blizna */
  if (idx == 11) face_dot(ox, oy, 82, 92, 1.6f, rgb(0x2A1A10), 1); /* pieprzyk */
  if (kid) for (int k = 0; k < 26; k++) face_dot(ox, oy, 34 + rnd01(k, 1, 282) * 60, 68 + rnd01(k, 2, 283) * 14, 1.0f, rgb(0xC08A60), 0.6f);
}
static void t_faces(void) {
  fill(rgb(0xF4F0EC), 0.3f);
  for (int i = 0; i < 16; i++) face(i);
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
  "SHOE REPAIR", "MUSIC STORE", "DAILY HERALD", "POLICE", "HOSPITAL", "MOTOR CARS", "GASOLINE", "BILLIARDS"};
static void t_signs(int base) {
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 2; c++) {
      int x0 = c * 256, y0 = r * 64;
      int idx = base + r * 2 + c;
      uint32_t bgs[4] = {0x1E2A22, 0x2A1A1E, 0x1A1E2A, 0x2A2418};
      for (int y = y0; y < y0 + 64; y++)
        for (int x = x0; x < x0 + 256; x++) {
          C4 cc = mulc(rgb(bgs[idx % 4]), 0.85f + 0.2f * fbm((float)x / N, (float)y / N, 16, 3, 371));
          if (y - y0 < 4 || y - y0 > 59 || x - x0 < 4 || x - x0 > 251) cc = rgb(0xB89A55);
          cc.a = 0.5f;
          PX(x, y) = cc;
        }
      const char *t = SIGN_TEXT[idx];
      float sz = 40;
      while (text_w(FONT_SERIF, sz, t, 2) > 236 && sz > 14) sz -= 1;
      text_center(FONT_SERIF, sz, x0 + 128, y0 + 32 + sz * 0.35f, t, rgb(0xE8C878), 2, 0.04f);
    }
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
      C4 c = r > 0.86f ? rgb(0x2A2E30) : r > 0.6f ? rgb(0xB8C0B8) : mixc(rgb(0x7A8E94), rgb(0xA8B8BC), rnd01(px, py, 592));
      c = mulc(c, 0.9f + 0.15f * fbm((float)x / N, (float)y / N, 8, 3, 593));
      c.a = 0.85f;
      if (ex < 5 || ey < 5) { c = rgb(0x24282A); c.a = 0.2f; }
      PX(x, y) = c;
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
static const char *STREETS[] = {"Grand Avenue", "Chicago Avenue", "Kinzie Street", "Fulton Street", "Wacker Drive", "Lake Street", "Taylor Street",
  "Jackson Boulevard", "Roosevelt Road", "Cermak Road", "35th Street", "Ashland Avenue", "Halsted Street", "Wells Street", "State Street", "Wabash Avenue",
  "Michigan Avenue", "Packers Avenue", "Western Avenue", "Paulina Street", "Racine Avenue",
  "Grand", "Quincy", "Chinatown", "Ashland", "Halsted", "State/Lake", "Roosevelt"}; /* stacje kolejki */
int street_sign_row(const char *name) {
  for (int i = 0; i < (int)(sizeof STREETS / sizeof STREETS[0]); i++) if (!strcmp(STREETS[i], name)) return i;
  return -1;
}
static void t_streets(void) { /* 32 wiersze po 16 px, tekst na połowie szerokości rozciągnięty w UV */
  C4 bg = rgb(0x16261E);
  bg.a = 0.5f;
  fill(bg, 0.5f);
  for (int i = 0; i < (int)(sizeof STREETS / sizeof STREETS[0]); i++) {
    char b[32];
    int n = 0;
    for (const char *p = STREETS[i]; *p && n < 31; p++) b[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
    b[n] = 0;
    float sz = 15;
    while (text_w(FONT_BOLD, sz, b, 1) > 248) sz -= 0.5f;
    text_center(FONT_BOLD, sz, 128, i * 16 + 13, b, rgb(0xF4F0E4), 1, 0.05f);
  }
}
/* elewacje z daleka (LOD): 1 kratka = 1 przęsło x 1 piętro; 8 x 8 przęseł w warstwie */
static void t_far(int kind) {
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      int bx = x / 64, by = y / 64, ex = x % 64, ey = y % 64;
      float n = fbm((float)x / N, (float)y / N, 12, 4, 621 + kind);
      C4 c = kind == 0 ? mixc(rgb(0x74402F), rgb(0x92563F), n) : kind == 1 ? mixc(rgb(0x96907F), rgb(0xB4AC98), n) : mixc(rgb(0xA8A08E), rgb(0xC6BEA8), n);
      if (kind == 0 && (y % 8) == 0) c = mulc(c, 0.86f);
      int win = kind == 0 ? (ex > 18 && ex < 46 && ey > 14 && ey < 49) : kind == 1 ? (ex > 8 && ex < 56 && ey > 12 && ey < 48) : (ex > 16 && ex < 48 && ey > 6 && ey < 46);
      c.a = 0.15f;
      if (kind == 2 && ex > 16 && ex < 48 && ey >= 46) c = mulc(c, 0.55f); /* ciemne pasy podokienne */
      if (win) {
        float r = rnd01(bx, by, 631 + kind);
        c = r > 0.64f ? mixc(rgb(0xE0A858), rgb(0xFFE0A0), rnd01(bx, by, 634)) : mixc(rgb(0x2A323A), rgb(0x46525E), rnd01(bx, by, 635));
        if (ey == 31 || ey == 30) c = mulc(c, 0.6f);
        c.a = 0.8f;
      } else if (kind == 0 && ex > 15 && ex < 49 && ey >= 49 && ey < 53) c = rgb(0xB4AA98);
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
  {L_ASPHALT, "asphalt_01", 0x4A4A4B, -1, 1, 1.2f, 2, 1, MK_PLAIN, 0.34f},
  {L_SIDEWALK, "concrete_floor_worn_001", 0, 0.45f, 2, 0.9f, 1, 1, MK_PLAIN, 0.26f},
  {L_COBBLE, "cobblestone_01", 0x5C5752, -1, 1, 1.2f, 1, 1, MK_PLAIN, 0.22f},
  {L_BRICK, "red_brick_03", 0x7E5244, -1, 1, 1.1f, 3, 1, MK_PLAIN, 0.30f},
  {L_BRICK_DARK, "brick_wall_001", 0x5C463C, -1, 1, 1.1f, 2, 1, MK_PLAIN, 0.30f},
  {L_STONE, "marble_01", 0xB4AA96, -1, 1, 1.1f, 2, 1, MK_PLAIN, 0.24f},
  {L_GRANITE, "concrete_floor_02", 0x98958F, -1, 1, 0.5f, 1, 1, MK_PLAIN, 0.14f},
  {L_PLASTER, "plastered_wall", 0xD2C8B4, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.14f},
  {L_TERRACOTTA, "plastered_wall", 0, 0.8f, 1, 0.8f, 1, 1, MK_PLAIN, 0.20f},
  {L_CONCRETE, "concrete_floor_worn_001", 0x7A7772, -1, 1, 0.9f, 2, 1, MK_PLAIN, 0.26f},
  {L_ROOF, "gravel_concrete_03", 0x343230, -1, 1, 1.0f, 2, 1, MK_PLAIN, 0.30f},
  {L_SHINGLE, "roof_slates_03", 0x56483E, -1, 1, 1.2f, 1, 1, MK_PLAIN, 0.20f},
  {L_CORRUGATED, "corrugated_iron_02", 0x656669, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.30f},
  {L_WOODFLOOR, "wood_floor", 0x7A5636, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0.14f},
  {L_PARQUET, "herringbone_parquet", 0x70492C, -1, 1, 1.0f, 0.5f, 1, MK_PLAIN, 0.12f},
  {L_WOOD, "oak_veneer_01", 0xAA7C54, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_WOOD_LIGHT, "oak_veneer_01", 0x8F6840, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_WAINSCOT, "wood_table_001", 0, 0.8f, 1, 0.7f, 1, 1, MK_PLAIN, 0},
  {L_DOOR, "wood_table_001", 0, 0.55f, 1, 0.4f, 1, 1, MK_PLAIN, 0},
  {L_CRATE, "wood_planks_grey", 0, 0.6f, 1, 0.5f, 1, 1, MK_PLAIN, 0},
  {L_BARREL, "wood_planks_grey", 0, 0.5f, 1, 0.4f, 1, 1, MK_PLAIN, 0},
  {L_SIDING, "wood_planks_grey", 0, 0.35f, 1, 0.3f, 1, 1, MK_PLAIN, 0.22f},
  {L_LEATHER, "brown_leather", 0x4A2A1A, -1, 1, 1.0f, 1, 1, MK_PLAIN, 0},
  {L_VELVET, "velour_velvet", 0, 0.7f, 1, 0.6f, 1, 1, MK_CLOTH, 0},
  {L_CARPET, "dirty_carpet", 0, 0.45f, 1, 0.7f, 1, 1, MK_CLOTH, 0.10f},
  {L_LINEN, NULL, 0, 0, 1, 0, 1, 1, MK_CLOTH, 0},
  {L_CLOTH, "caban", 0xC7C7C7, -1, 1, 0.9f, 2, 1, MK_CLOTH, 0},
  {L_TWEED, "poly_wool_herringbone", 0xAFAFAF, -1, 1, 1.0f, 2, 1, MK_CLOTH, 0},
  {L_HERRINGBONE, "poly_wool_herringbone", 0xAFAFAF, -1, 1, 1.0f, 2, 1, MK_CLOTH, 0},
  {L_PINSTRIPE, "caban", 0, 0.7f, 1, 0.7f, 1, 1, MK_CLOTH, 0},
  {L_TABLECLOTH, "rough_linen", 0, 0.8f, 1, 0.8f, 1, 1, MK_CLOTH, 0},
  {L_AWNING, "rough_linen", 0, 0.8f, 1, 0.8f, 1, 1, MK_CLOTH, 0.12f},
  {L_WALLPAPER_RED, "plastered_wall", 0, 0.5f, 1, 0.3f, 1, 1, MK_PLAIN, 0.12f},
  {L_WALLPAPER_GREEN, "plastered_wall", 0, 0.5f, 1, 0.3f, 1, 1, MK_PLAIN, 0.12f},
  {L_TILE_WHITE, "white_stucco", 0, 0.4f, 1, 0.15f, 1, 1, MK_PLAIN, 0.06f},
  {L_CHECKER, "concrete_floor_02", 0, 0.22f, 2, 0.08f, 1, 1, MK_PLAIN, 0.08f},
  {L_GRASS, "leafy_grass", 0x5A6638, -1, 1, 1.2f, 2, 1, MK_PLAIN, 0.36f},
  {L_WILDGRASS, "forrest_ground_01", 0x5E6A38, -1, 1, 1.2f, 2, 1, MK_PLAIN, 0.40f},
  {L_SAND, "sand_01", 0xB49E76, -1, 1, 1.0f, 4, 1, MK_PLAIN, 0.24f},
  {L_DIRT, "brown_mud_leaves_01", 0x5E4E3A, -1, 1, 1.2f, 3, 1, MK_PLAIN, 0.30f},
  {L_ROCK, "rock_face_03", 0x6B665A, -1, 1, 1.3f, 1, 1, MK_PLAIN, 0.30f},
  {L_GRAVEL, "rocky_trail", 0x5C544A, -1, 1, 1.3f, 1, 1, MK_PLAIN, 0.24f},
  {L_BARK, "bark_brown_02", 0x5C5044, -1, 1, 1.4f, 1, 1, MK_PLAIN, 0},
  {L_RIVET, "blue_metal_plate", 0, 0.5f, 1, 0.6f, 1, 1, MK_PLAIN, 0.22f},
  {L_METAL, "blue_metal_plate", 0, 0.6f, 1, 0.5f, 1, 1, MK_PLAIN, 0},
  {L_GHOST, "red_brick_03", 0, 0.5f, 1, 0.9f, 1, 1, MK_PLAIN, 0.2f},
  {L_BRASS, NULL, 0, 0, 1, 0, 1, 0, MK_METAL, 0},
  {L_CHROME, NULL, 0, 0, 1, 0, 1, 0, MK_METAL, 0},
  {L_HAIR, "wlosy", 0, -1, 1, 1.0f, 1, 1, MK_HAIR, 0},
  {L_SKIN, "skora", 0, -1, 1, 1.0f, 1, 1, MK_SKIN, 0},
  {L_EYES, "oczy", 0, -1, 1, 0, 1, 0, MK_PLAIN, 0},
  {L_FACE0, "twarz_m1", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 1, "twarz_m2", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 2, "twarz_m3", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0 + 3, "twarz_m4", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 4, "twarz_m5", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 5, "twarz_k1", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
  {L_FACE0 + 6, "twarz_k2", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 7, "twarz_k3", 0, -1, 1, 1, 1, 1, MK_SKIN, 0}, {L_FACE0 + 8, "twarz_d", 0, -1, 1, 1, 1, 1, MK_SKIN, 0},
};
static const Mat *mat_of(int L) { for (unsigned i = 0; i < sizeof MT / sizeof MT[0]; i++) if (MT[i].layer == L) return &MT[i]; return NULL; }
void tex_generate(void) {
  kxp_asset = kx_asset;
  kxp_begin();
  kxp_layers_begin(L_COUNT);
  for (int L = 0; L < L_COUNT; L++) {
    const Mat *mt = mat_of(L);
    r_set_material(L, mt ? mt->mul : 1, mt ? mt->nrm : 1, mt ? mt->kind : MK_PLAIN, mt ? mt->macro : 0);
    if (mt && mt->scan && mt->detail < 0 && kxp_scan(mt->scan, mt->mean, -1, mt->rep, mt->nscan)) { kxp_layer_store(L); continue; }
    switch (L) {
      case L_WHITE: t_white(); break;
      case L_CLOTH: case L_LINEN: t_cloth(); break;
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
      case L_WOODFLOOR: planks(0x745030, 0x9C6E44, 6, 0.5f, 431, 1); break;
      case L_PARQUET: t_parquet(); break;
      case L_CHECKER: t_checker(); break;
      case L_CARPET: t_carpet(); break;
      case L_CONCRETE: t_concrete(); break;
      case L_ROOF: t_roof(); break;
      case L_WINDOW: t_window(); break;
      case L_SHOPWIN: t_shopwin(0); break;
      case L_SHOPWIN2: t_shopwin(4); break;
      case L_SHOPWIN3: t_shopwin(8); break;
      case L_SHOPWIN4: t_shopwin(12); break;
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
      case L_POSTER1: poster("THE BLUE MOON", "JAZZ", "NIGHTLY \xe2\x80\xa2 DANCING", 0x1A2A4A, 0xE8DCC0, 0xE8B84A, 461); break;
      case L_POSTER2: poster("VOTE FOR", "KANE", "ALDERMAN \xe2\x80\xa2 1933", 0x5A1A1A, 0xF0E6D0, 0xF0E6D0, 471); break;
      case L_POSTER3: poster("A CENTURY OF", "1933", "PROGRESS \xe2\x80\xa2 CHICAGO", 0x1A3A3A, 0xF0E6D0, 0xF0B850, 481); break;
      case L_SIGNS: t_signs(0); break;
      case L_SIGNS2: t_signs(16); break;
      case L_NEON: t_neon(); break;
      case L_TABLECLOTH: t_tablecloth(); break;
      case L_LEATHER: t_leather(); break;
      case L_VELVET: t_velvet(); break;
      case L_BOOKS: t_books(); break;
      case L_STAINED: t_stained(); break;
      case L_GRASS: t_grass(); break;
      case L_TIN_CEILING: t_tin(); break;
      case L_WAINSCOT: t_wainscot(); break;
      case L_TILE_WHITE: t_tile_white(); break;
      case L_FOLIAGE: t_foliage(); break;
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
      case L_STREETS: t_streets(); break;
      case L_FAR_BRICK: t_far(0); break;
      case L_FAR_STONE: t_far(1); break;
      case L_FAR_DECO: t_far(2); break;
    }
    if (mt && mt->scan && mt->detail >= 0) kxp_scan(mt->scan, 0, mt->detail, mt->rep, mt->nscan);
    kxp_layer_store(L);
  }
  { unsigned arr = kxp_layers_finish(getenv("KRONIX_DUMP_TEX")); r_set_world_textures(arr, kxp_normals()); }
  kxp_end();
}
