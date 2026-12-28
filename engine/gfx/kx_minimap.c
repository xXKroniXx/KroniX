#include "kx_minimap.h"
#include "glapi.h"
#include "render.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NT (KXM_N / KXM_PX)
#define TW (NT + 2)

static void put(uint8_t *q, uint32_t c, float a) {
  q[0] = (uint8_t)(q[0] + ((float)((c >> 16) & 255) - q[0]) * a); q[1] = (uint8_t)(q[1] + ((float)((c >> 8) & 255) - q[1]) * a); q[2] = (uint8_t)(q[2] + ((float)(c & 255) - q[2]) * a);
}
void kxm_disc(KxMinimap *m, float x, float z, float r, uint32_t col) { kxm_stroke(m, x, z, x, z, r * 2, col); }
void kxm_stroke(KxMinimap *m, float x0, float z0, float x1, float z1, float width, uint32_t col) {
  float ax = (x0 - m->nx) * KXM_PX, ay = (z0 - m->nz) * KXM_PX, bx = (x1 - m->nx) * KXM_PX, by = (z1 - m->nz) * KXM_PX, r = width * 0.5f * KXM_PX, dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, al = (float)(col >> 24) / 255.0f;
  int i0 = (int)floorf(fminf(ax, bx) - r - 1), i1 = (int)ceilf(fmaxf(ax, bx) + r + 1), j0 = (int)floorf(fminf(ay, by) - r - 1), j1 = (int)ceilf(fmaxf(ay, by) + r + 1);
  if (i0 < 0) i0 = 0;
  if (j0 < m->c0) j0 = m->c0;
  if (i1 > KXM_N) i1 = KXM_N;
  if (j1 > m->c1) j1 = m->c1;
  int solid = al >= 1; uint8_t C[4] = {(uint8_t)(col >> 16), (uint8_t)(col >> 8), (uint8_t)col, 255}; float in2 = r - 0.5f; in2 = in2 > 0 ? in2 * in2 : -1;
  for (int j = j0; j < j1; j++) for (int i = i0; i < i1; i++) {
    float px = i + 0.5f - ax, py = j + 0.5f - ay, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
    float ex = px - dx * t, ey = py - dy * t, e2 = ex * ex + ey * ey; if (e2 >= (r + 0.5f) * (r + 0.5f)) continue;
    if (solid && e2 <= in2) { memcpy(m->buf + (j * KXM_N + i) * 4, C, 4); continue; }
    float d = r + 0.5f - sqrtf(e2);
    if (d > 0) put(m->buf + (j * KXM_N + i) * 4, col, (d > 1 ? 1 : d) * al);
  }
}
static void rows(KxMinimap *m, int a, int b) {
  for (int y = a; y < b; y++) {
    int tz = y / KXM_PX, fy = y % KXM_PX, sy = fy < KXM_PX / 2 ? -1 : 1; float ey = sy < 0 ? fy + 0.5f : KXM_PX - fy - 0.5f; /* odległość od bliższej krawędzi kafla */
    uint8_t *q = m->buf + y * KXM_N * 4;
    for (int x = 0; x < KXM_N; x++, q += 4) {
      if (x % KXM_PX == 0) { /* kafel z takimi samymi sąsiadami to jednolity kwadrat */
        const KxmTile *t = &m->tl[(tz + 1) * TW + x / KXM_PX + 1]; int same = t[-1].kind == t->kind && t[1].kind == t->kind && t[-TW].kind == t->kind && t[TW].kind == t->kind;
        if (same) { uint8_t C[4] = {(uint8_t)(t->col >> 16), (uint8_t)(t->col >> 8), (uint8_t)t->col, 255}; for (int k = 0; k < KXM_PX; k++) memcpy(q + k * 4, C, 4); x += KXM_PX - 1; q += (KXM_PX - 1) * 4; continue; }
      }
      int tx = x / KXM_PX, fx = x % KXM_PX, sx = fx < KXM_PX / 2 ? -1 : 1; float ex = sx < 0 ? fx + 0.5f : KXM_PX - fx - 0.5f;
      const KxmTile *t = &m->tl[(tz + 1) * TW + tx + 1], *h = t + sx, *v = t + sy * TW; float k = 1, mixv = 0;
      if (t->round && h->kind != t->kind && v->kind != t->kind) { /* zewnętrzny narożnik: poza łukiem jest już sąsiad */
        float R = t->round, cx = R - ex, cy = R - ey;
        if (cx > 0 && cy > 0) { float d = sqrtf(cx * cx + cy * cy) - R + 0.5f; mixv = d < 0 ? 0 : d > 1 ? 1 : d; }
      }
      if (t->edge && mixv < 0.5f) { float d = 9; if (h->kind != t->kind) d = ex; if (v->kind != t->kind && ey < d) d = ey; if (d < 1.5f) k = 1 - (1.5f - d) / 1.5f * (float)t->edge / 255.0f; }
      for (int c = 0; c < 3; c++) { int s = 16 - c * 8; float o = (float)((t->col >> s) & 255) * k, n = (float)((h->col >> s) & 255); q[c] = (uint8_t)(o + (n - o) * mixv); }
      q[3] = 255;
    }
  }
}
static void begin(KxMinimap *m, int cx, int cz, KxmTileFn fn, void *ctx) {
  m->nx = cx - NT / 2; m->nz = cz - NT / 2; m->row = 0;
  for (int z = 0; z < TW; z++) for (int x = 0; x < TW; x++) { KxmTile *t = &m->tl[z * TW + x]; memset(t, 0, sizeof *t); t->col = 0xFF000000; fn(ctx, m->nx + x - 1, m->nz + z - 1, t); }
}
void kxm_update(KxMinimap *m, const void *map, float x, float z, KxmTileFn fn, KxmDecoFn deco, void *ctx) {
  if (!m->tex) {
    d2_flush();
    m->buf = (uint8_t *)calloc(KXM_N * KXM_N, 4); m->tl = (KxmTile *)calloc(TW * TW, sizeof *m->tl);
    glGenTextures(1, &m->tex); glBindTexture(GL_TEXTURE_2D, m->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, KXM_N, KXM_N, 0, GL_RGBA, GL_UNSIGNED_BYTE, m->buf);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    m->row = -1; m->map = NULL; m->ready = 0;
  }
  int cx = (int)floorf(x + 0.5f), cz = (int)floorf(z + 0.5f), now = m->map != map || !m->ready || abs(cx - m->ox - NT / 2) > NT / 3 || abs(cz - m->oz - NT / 2) > NT / 3;
  if (now) { m->map = map; begin(m, cx, cz, fn, ctx); }
  else if (m->row < 0 && (abs(cx - m->ox - NT / 2) > NT / 10 || abs(cz - m->oz - NT / 2) > NT / 10)) begin(m, cx, cz, fn, ctx);
  if (m->row < 0) return;
  int to = now ? KXM_N : m->row + KXM_ROWS; if (to > KXM_N) to = KXM_N;
  rows(m, m->row, to); m->c0 = m->row; m->c1 = to; m->row = to;
  if (deco) deco(ctx, m);
  if (to < KXM_N) return;
  d2_flush(); glBindTexture(GL_TEXTURE_2D, m->tex); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, KXM_N, KXM_N, GL_RGBA, GL_UNSIGNED_BYTE, m->buf); glGenerateMipmap(GL_TEXTURE_2D);
  m->ox = m->nx; m->oz = m->nz; m->row = -1; m->ready = 1;
}
int kxm_point(float x, float z, float yaw, float scale, float wx, float wz, float lim, float *sx, float *sy) {
  float c = cosf(yaw), s = sinf(yaw), dx = wx - x, dz = wz - z; *sx = -(dx * c - dz * s) * scale; *sy = -(dx * s + dz * c) * scale;
  if (lim > 0) { float l = sqrtf(*sx * *sx + *sy * *sy); if (l > lim) { *sx *= lim / l; *sy *= lim / l; return 1; } }
  return 0;
}
void kxm_draw(const KxMinimap *m, float cx, float cy, float r, float x, float z, float yaw, float scale, uint32_t tint) {
  if (!m->ready) return;
  static const float C[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}; float xy[8], uv[8], c = cosf(yaw), s = sinf(yaw);
  for (int i = 0; i < 4; i++) {
    float sx = C[i][0] * r, sy = C[i][1] * r, wx = x - (sx * c + sy * s) / scale, wz = z + (sx * s - sy * c) / scale;
    xy[i * 2] = cx + sx; xy[i * 2 + 1] = cy + sy; uv[i * 2] = (wx - m->ox) / NT; uv[i * 2 + 1] = (wz - m->oz) / NT;
  }
  d2_clip_circle(cx, cy, r); d2_image_quad(m->tex, xy, uv, tint); d2_noclip();
}
