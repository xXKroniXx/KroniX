/* KroniX Engine — wykrywacz przeskoków (patrz kx_pop.h). */
#include "kx_pop.h"
#include "render.h"
#include "kx.h"
#include "glapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void read_px(KxPop *p, uint8_t *o) { glBindFramebuffer(GL_FRAMEBUFFER, 0); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, p->w, p->h, GL_RGBA, GL_UNSIGNED_BYTE, o); }
void kxpop_begin(KxPop *p, const char *name) {
  memset(p, 0, sizeof *p); p->name = name; p->w = g_winW; p->h = g_winH; size_t n = (size_t)p->w * p->h * 4; p->a = (uint8_t *)malloc(n); p->b = (uint8_t *)malloc(n);
}
void kxpop_before(KxPop *p) { read_px(p, p->a); }
float kxpop_after(KxPop *p, const char *tag) {
  read_px(p, p->b); float s = 0, mx = 0; int mbx = 0, mby = 0, W = p->w / KXPOP_B, H = p->h / KXPOP_B;
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int d = 0; for (int j = 0; j < KXPOP_B; j++) for (int i = 0; i < KXPOP_B; i++) { size_t k = ((size_t)(y * KXPOP_B + j) * p->w + x * KXPOP_B + i) * 4; int q = 0; for (int c = 0; c < 3; c++) q += abs(p->a[k + c] - p->b[k + c]); d += q; }
    float v = d / (KXPOP_B * KXPOP_B * 3 * 255.0f); if (v < 0.02f) continue; /* mniej niż 2% średniej jasności kafla: tego się nie zobaczy */
    s += v; if (v > mx) { mx = v; mbx = x; mby = y; }
  }
  s *= 100.0f / (W * H); p->sum += s; if (s > 0.05f) p->bad++; if (s > p->worst) p->worst = s;
  int k = KXPOP_TOP - 1; if (s > p->top[k].v) {
    free(p->top[k].img); for (; k > 0 && p->top[k - 1].v < s; k--) p->top[k] = p->top[k - 1];
    KxPopHit *t = &p->top[k]; t->v = s; t->area = mx; t->step = p->n; t->bx = mbx * KXPOP_B; t->by = p->h - (mby + 1) * KXPOP_B; snprintf(t->tag, sizeof t->tag, "%s", tag ? tag : "");
    size_t n = (size_t)p->w * p->h * 4; t->img = (uint8_t *)malloc(n * 2); memcpy(t->img, p->a, n); memcpy(t->img + n, p->b, n);
  }
  p->n++; return s;
}
void kxpop_end(KxPop *p) {
  printf("[skoki] %s: %d kroków, suma %.2f, najgorszy %.2f, widocznych %d\n", p->name, p->n, p->sum, p->worst, p->bad);
  for (int k = 0; k < KXPOP_TOP; k++) { KxPopHit *t = &p->top[k]; if (!t->img) continue;
    printf("[skoki]   %d. krok %d: %.2f (kafel %.2f przy %d,%d) %s\n", k, t->step, t->v, t->area, t->bx, t->by, t->tag);
    int w = p->w * 2, h = p->h, row = (w * 3 + 3) & ~3, size = 54 + row * h; uint8_t hd[54] = {'B', 'M'}; char fn[96]; snprintf(fn, sizeof fn, "%s_%d.bmp", p->name, k); FILE *f = fopen(fn, "wb"); uint8_t *ln = (uint8_t *)calloc((size_t)row, 1);
    hd[2] = (uint8_t)size; hd[3] = (uint8_t)(size >> 8); hd[4] = (uint8_t)(size >> 16); hd[5] = (uint8_t)(size >> 24); hd[10] = 54; hd[14] = 40; hd[18] = (uint8_t)w; hd[19] = (uint8_t)(w >> 8); hd[22] = (uint8_t)h; hd[23] = (uint8_t)(h >> 8); hd[26] = 1; hd[28] = 24;
    if (f) { fwrite(hd, 1, 54, f); for (int y = 0; y < h; y++) { for (int x = 0; x < w; x++) { const uint8_t *q = t->img + (x < p->w ? 0 : (size_t)p->w * p->h * 4) + ((size_t)y * p->w + x % p->w) * 4; ln[x * 3] = q[2]; ln[x * 3 + 1] = q[1]; ln[x * 3 + 2] = q[0]; } fwrite(ln, 1, (size_t)row, f); } fclose(f); }
    free(ln); free(t->img); t->img = NULL; }
  free(p->a); free(p->b); p->a = p->b = NULL; fflush(stdout);
}
