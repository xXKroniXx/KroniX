/* KroniX Engine — promień po trójkątach (opis w kx_ray.h) */
#include "kx_ray.h"
#include <stdlib.h>
#include <string.h>

typedef struct { uint16_t p[9]; uint8_t layer, flags; } Tri;
struct KxTris { V3 o, s; float cell; int w, h, n, ni; Tri *t; int *start, *idx; };

static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
KxTris *kxtris_build(const MB *b, float cell, const unsigned char *skip) {
  int nt = b->n / 3, n = 0; if (nt <= 0) return NULL;
  V3 lo = v3(1e9f, 1e9f, 1e9f), hi = v3(-1e9f, -1e9f, -1e9f);
  for (int i = 0; i < b->n; i++) { const float *p = b->v[i].p; lo = v3(fminf(lo.x, p[0]), fminf(lo.y, p[1]), fminf(lo.z, p[2])); hi = v3(fmaxf(hi.x, p[0]), fmaxf(hi.y, p[1]), fmaxf(hi.z, p[2])); }
  KxTris *s = (KxTris *)calloc(1, sizeof *s); s->t = (Tri *)malloc(sizeof(Tri) * nt);
  s->o = lo; s->s = v3(fmaxf(hi.x - lo.x, 1e-3f) / 65535, fmaxf(hi.y - lo.y, 1e-3f) / 65535, fmaxf(hi.z - lo.z, 1e-3f) / 65535);
  s->cell = cell; s->w = clampi((int)((hi.x - lo.x) / cell) + 1, 1, 512); s->h = clampi((int)((hi.z - lo.z) / cell) + 1, 1, 512);
  for (int i = 0; i < nt; i++) {
    const Vert *v = &b->v[i * 3]; int l = (int)(v->uv[2] + 0.5f);
    if (v->flags & (VF_FOLIAGE | VF_WATER | VF_FIRE) || (skip && l >= 0 && l < 256 && skip[l])) continue;
    Tri *t = &s->t[n]; t->layer = (uint8_t)l; t->flags = v->flags;
    for (int k = 0; k < 3; k++) { t->p[k * 3] = (uint16_t)((v[k].p[0] - lo.x) / s->s.x + 0.5f); t->p[k * 3 + 1] = (uint16_t)((v[k].p[1] - lo.y) / s->s.y + 0.5f); t->p[k * 3 + 2] = (uint16_t)((v[k].p[2] - lo.z) / s->s.z + 0.5f); }
    if ((t->p[0] == t->p[3] && t->p[1] == t->p[4] && t->p[2] == t->p[5]) || (t->p[0] == t->p[6] && t->p[1] == t->p[7] && t->p[2] == t->p[8])) continue;
    n++;
  }
  s->n = n; if (!n) { kxtris_free(s); return NULL; }
  s->t = (Tri *)realloc(s->t, sizeof(Tri) * n); s->start = (int *)calloc((size_t)(s->w * s->h + 1), sizeof(int));
  float kx = s->s.x / cell, kz = s->s.z / cell; int tot = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < n; i++) {
      const uint16_t *p = s->t[i].p; int x0 = p[0], x1 = p[0], z0 = p[2], z1 = p[2];
      for (int k = 3; k < 9; k += 3) { if (p[k] < x0) x0 = p[k]; if (p[k] > x1) x1 = p[k]; if (p[k + 2] < z0) z0 = p[k + 2]; if (p[k + 2] > z1) z1 = p[k + 2]; }
      int a0 = clampi((int)(x0 * kx - 1e-3f), 0, s->w - 1), a1 = clampi((int)(x1 * kx + 1e-3f), 0, s->w - 1), c0 = clampi((int)(z0 * kz - 1e-3f), 0, s->h - 1), c1 = clampi((int)(z1 * kz + 1e-3f), 0, s->h - 1);
      for (int z = c0; z <= c1; z++) for (int x = a0; x <= a1; x++) { if (pass) s->idx[--s->start[z * s->w + x]] = i; else s->start[z * s->w + x]++; }
    }
    if (!pass) { for (int i = 0; i < s->w * s->h; i++) { tot += s->start[i]; s->start[i] = tot; } s->start[s->w * s->h] = tot; s->idx = (int *)malloc(sizeof(int) * (tot > 0 ? tot : 1)); s->ni = tot; }
  }
  return s;
}
void kxtris_free(KxTris *s) { if (!s) return; free(s->t); free(s->start); free(s->idx); free(s); }
int kxtris_count(const KxTris *s) { return s ? s->n : 0; }
int kxtris_bytes(const KxTris *s) { return s ? (int)(sizeof *s + s->n * sizeof(Tri) + s->ni * sizeof(int) + (s->w * s->h + 1) * sizeof(int)) : 0; }

int kxtris_ray(const KxTris *s, V3 a, V3 b, KxRayHit *h) {
  if (!s) return 0;
  V3 d = v3sub(b, a), e = v3(s->s.x * 65535, s->s.y * 65535, s->s.z * 65535), ro = v3sub(a, s->o); float t0 = 0, t1 = h->t; int got = 0;
  const float *O = &ro.x, *D = &d.x, *E = &e.x;
  for (int k = 0; k < 3; k++) { /* przycięcie do obrysu */
    if (fabsf(D[k]) < 1e-9f) { if (O[k] < -1e-3f || O[k] > E[k] + 1e-3f) return 0; continue; }
    float p = (-1e-3f - O[k]) / D[k], q = (E[k] + 1e-3f - O[k]) / D[k]; if (p > q) { float w = p; p = q; q = w; }
    if (p > t0) t0 = p; if (q < t1) t1 = q; if (t0 > t1) return 0;
  }
  float px = (ro.x + d.x * t0) / s->cell, pz = (ro.z + d.z * t0) / s->cell, dx = d.x / s->cell, dz = d.z / s->cell;
  int x = clampi((int)floorf(px), 0, s->w - 1), z = clampi((int)floorf(pz), 0, s->h - 1), sx = dx > 0 ? 1 : -1, sz = dz > 0 ? 1 : -1;
  float tx = fabsf(dx) > 1e-9f ? t0 + ((x + (dx > 0)) - px) / dx : 1e9f, tz = fabsf(dz) > 1e-9f ? t0 + ((z + (dz > 0)) - pz) / dz : 1e9f, ix = fabsf(dx) > 1e-9f ? fabsf(1 / dx) : 1e9f, iz = fabsf(dz) > 1e-9f ? fabsf(1 / dz) : 1e9f;
  for (;;) {
    int c = z * s->w + x; float out = tx < tz ? tx : tz;
    for (int i = s->start[c]; i < s->start[c + 1]; i++) {
      const Tri *q = &s->t[s->idx[i]]; if (h->skip && h->skip[q->layer]) continue;
      V3 A = v3(q->p[0] * s->s.x, q->p[1] * s->s.y, q->p[2] * s->s.z), e1 = v3((q->p[3] - q->p[0]) * s->s.x, (q->p[4] - q->p[1]) * s->s.y, (q->p[5] - q->p[2]) * s->s.z), e2 = v3((q->p[6] - q->p[0]) * s->s.x, (q->p[7] - q->p[1]) * s->s.y, (q->p[8] - q->p[2]) * s->s.z);
      V3 P = v3cross(d, e2); float det = v3dot(e1, P); if (fabsf(det) < 1e-12f) continue;
      float inv = 1 / det; V3 T = v3sub(ro, A); float u = v3dot(T, P) * inv; if (u < -1e-5f || u > 1.00001f) continue;
      V3 Q = v3cross(T, e1); float v = v3dot(d, Q) * inv; if (v < -1e-5f || u + v > 1.00001f) continue;
      float t = v3dot(e2, Q) * inv; if (t < 0 || t >= h->t) continue;
      h->t = t; h->n = v3norm(v3cross(e1, e2)); if (v3dot(h->n, d) > 0) h->n = v3mul(h->n, -1); h->layer = q->layer; h->flags = q->flags; got = 1;
    }
    if (out >= t1 || h->t <= out) return got;
    if (tx < tz) { x += sx; tx += ix; if (x < 0 || x >= s->w) return got; } else { z += sz; tz += iz; if (z < 0 || z >= s->h) return got; }
  }
}

int kxray_capsule(V3 a, V3 b, V3 p, V3 q, float r, float *t, V3 *n) {
  V3 d = v3sub(b, a), ax = v3sub(q, p), m = v3sub(a, p); float dd = v3dot(d, d), L2 = v3dot(ax, ax), best = *t; int got = 0;
  if (dd < 1e-12f) return 0;
  if (L2 > 1e-10f) { /* płaszcz walca */
    float ad = v3dot(ax, d), am = v3dot(ax, m), A = L2 * dd - ad * ad, B = L2 * v3dot(m, d) - ad * am, C = L2 * (v3dot(m, m) - r * r) - am * am, D = B * B - A * C;
    if (A > 1e-12f && D >= 0) { float s = (-B - sqrtf(D)) / A, y = am + s * ad; if (s >= 0 && s < best && y >= 0 && y <= L2) { best = s; got = 1; } }
  }
  for (int k = 0; k < 2; k++) { V3 c = v3sub(a, k ? q : p); float B = v3dot(c, d), C = v3dot(c, c) - r * r, D = B * B - dd * C; if (D < 0) continue; float s = (-B - sqrtf(D)) / dd; if (s >= 0 && s < best) { best = s; got = 1; } }
  if (!got) return 0;
  V3 h = v3add(a, v3mul(d, best)); float u = L2 > 1e-10f ? v3dot(v3sub(h, p), ax) / L2 : 0; u = u < 0 ? 0 : u > 1 ? 1 : u;
  *t = best; if (n) *n = v3norm(v3sub(h, v3add(p, v3mul(ax, u)))); return 1;
}
int kxray_box(V3 a, V3 b, V3 mn, V3 mx, float *t, V3 *n) {
  V3 d = v3sub(b, a); const float *O = &a.x, *D = &d.x, *L = &mn.x, *H = &mx.x; float t0 = -1e9f, t1 = *t; int ax = 0;
  for (int k = 0; k < 3; k++) {
    if (fabsf(D[k]) < 1e-9f) { if (O[k] < L[k] || O[k] > H[k]) return 0; continue; }
    float p = (L[k] - O[k]) / D[k], q = (H[k] - O[k]) / D[k]; if (p > q) { float w = p; p = q; q = w; }
    if (p > t0) { t0 = p; ax = k; } if (q < t1) t1 = q; if (t0 > t1) return 0;
  }
  if (t0 < 0) return 0;
  *t = t0; if (n) { float N[3] = {0, 0, 0}; N[ax] = D[ax] > 0 ? -1 : 1; *n = v3(N[0], N[1], N[2]); } return 1;
}
