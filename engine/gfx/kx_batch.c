/* KroniX Engine — zestawy modeli w jednej siatce (opis w kx_batch.h). */
#include "kx_batch.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { const MB *src; Vert *v; uint32_t *ix; int nv, ni, n0, dye; /* pierwsze n0 indeksów: dokładny model, reszta: uproszczony; dye: siatka VB_DYE */ } Mdl;
static struct { Mdl *m; int n, cap; } B_;

static int weld(const MB *in, Vert *out, uint32_t *ix, int nv0) { /* dopisuje nowe wierzchołki od nv0; zwraca, ile ich jest razem */
  uint32_t cap = 64; while (cap < (uint32_t)in->n * 2) cap *= 2;
  uint32_t *slot = (uint32_t *)calloc(cap, 4); int nu = nv0; if (!slot) return nv0;
  for (int i = 0; i < in->n; i++) {
    uint32_t w[sizeof(Vert) / 4], h = 2166136261u; memcpy(w, &in->v[i], sizeof w); for (unsigned k = 0; k < sizeof w / 4; k++) { h = (h ^ w[k]) * 16777619u; h ^= h >> 15; }
    uint32_t s = h & (cap - 1); while (slot[s] && memcmp(&out[slot[s] - 1], &in->v[i], sizeof(Vert))) s = (s + 1) & (cap - 1);
    if (!slot[s]) { out[nu] = in->v[i]; slot[s] = (uint32_t)++nu; }
    ix[i] = slot[s] - 1;
  }
  free(slot); return nu;
}
int kxbt_model(const MB *src, float cell) {
  for (int i = 0; i < B_.n; i++) if (B_.m[i].src == src) return i;
  if (B_.n == B_.cap) { int c = B_.cap ? B_.cap * 2 : 64; Mdl *q = (Mdl *)realloc(B_.m, sizeof(Mdl) * (size_t)c); if (!q) return -1; B_.m = q; B_.cap = c; }
  MB lo; mb_init(&lo); if (src->n > 240 && cell > 0) mb_cluster(src, cell, &lo);
  const MB *L = lo.n && lo.n < src->n * 0.8f ? &lo : src; int tot = src->n + L->n + 1;
  Mdl m = {src, (Vert *)malloc(sizeof(Vert) * (size_t)tot), (uint32_t *)malloc(4 * (size_t)tot), 0, src->n + L->n, src->n, src->n && src->v[0].bone == VB_DYE}; if (!m.v || !m.ix) { free(m.v); free(m.ix); mb_free(&lo); return -1; }
  m.nv = weld(src, m.v, m.ix, 0); if (L == src) memcpy(m.ix + src->n, m.ix, 4 * (size_t)src->n); else m.nv = weld(L, m.v, m.ix + src->n, m.nv);
  mb_free(&lo); Vert *t = (Vert *)realloc(m.v, sizeof(Vert) * (size_t)(m.nv + 1)); if (t) m.v = t;
  B_.m[B_.n] = m; return B_.n++;
}
void kxbt_begin(KxbtBuild *b) { b->nv = b->ni = b->nl = 0; }
static int room(void **p, int *cap, int need, size_t sz) { if (need <= *cap) return 1; int c = *cap ? *cap : 4096; while (c < need) c += c / 2; void *q = realloc(*p, sz * (size_t)c); if (!q) return 0; *p = q; *cap = c; return 1; }
static int grow(KxbtBuild *b, int nv, int ni, int nl) { return room((void **)&b->v, &b->cv, b->nv + nv, sizeof(Vert)) && room((void **)&b->ix, &b->ci, b->ni + ni, 4) && room((void **)&b->lo, &b->cl, b->nl + nl, 4); }
static void xform(Vert *v, int n, const M4 *tf) {
  const float *m = tf->m; for (int i = 0; i < n; i++) {
    float x = v[i].p[0], y = v[i].p[1], z = v[i].p[2], a = v[i].n[0], b = v[i].n[1], c = v[i].n[2];
    for (int k = 0; k < 3; k++) { v[i].p[k] = m[k] * x + m[k + 4] * y + m[k + 8] * z + m[k + 12]; }
    float q[3]; for (int k = 0; k < 3; k++) q[k] = m[k] * a + m[k + 4] * b + m[k + 8] * c; float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]); if (l < 1e-6f) l = 1; for (int k = 0; k < 3; k++) v[i].n[k] = q[k] / l;
  }
}
void kxbt_add(KxbtBuild *b, int id, const M4 *tf, uint32_t tint) { kxbt_add2(b, id, tf, tint, 0); }
void kxbt_add2(KxbtBuild *b, int id, const M4 *tf, uint32_t tint, uint32_t tint2) {
  if (id < 0 || id >= B_.n) return;
  const Mdl *m = &B_.m[id]; int nl = m->ni - m->n0; if (!grow(b, m->nv, m->n0, nl)) return;
  Vert *v = b->v + b->nv; memcpy(v, m->v, sizeof(Vert) * (size_t)m->nv); if (tf) xform(v, m->nv, tf);
  if (m->dye) vert_dye(v, m->nv, tint, tint2);
  else if (tint && (tint & 0xFFFFFF) != 0xFFFFFF) { int r = tint >> 16 & 255, g = tint >> 8 & 255, l = tint & 255; for (int i = 0; i < m->nv; i++) { v[i].c[0] = (uint8_t)(v[i].c[0] * r / 255); v[i].c[1] = (uint8_t)(v[i].c[1] * g / 255); v[i].c[2] = (uint8_t)(v[i].c[2] * l / 255); } }
  uint32_t o = (uint32_t)b->nv; for (int i = 0; i < m->n0; i++) b->ix[b->ni + i] = m->ix[i] + o; for (int i = 0; i < nl; i++) b->lo[b->nl + i] = m->ix[m->n0 + i] + o;
  b->nv += m->nv; b->ni += m->n0; b->nl += nl;
}
void kxbt_mb(KxbtBuild *b, const MB *s, const M4 *tf, int low) {
  if (!s->n || !grow(b, s->n, s->n, s->n)) return;
  /* siatki z prymitywów to czwórki: 6 wierzchołków, z których 2 się powtarzają */
  uint32_t o = (uint32_t)b->nv; int nv = 0; Vert *v = b->v + b->nv;
  for (int i = 0; i < s->n; i++) { int j = -1; for (int k = nv - 1; k >= 0 && k >= nv - 6; k--) if (!memcmp(&v[k], &s->v[i], sizeof(Vert))) { j = k; break; } if (j < 0) { j = nv; v[nv++] = s->v[i]; } b->ix[b->ni++] = o + (uint32_t)j; if (low) b->lo[b->nl++] = o + (uint32_t)j; }
  if (tf) xform(v, nv, tf); b->nv += nv;
}
KxbtMesh kxbt_upload(KxbtBuild *b) {
  KxbtMesh r; memset(&r, 0, sizeof r); if (!b->nv || !grow(b, 0, b->nl, 0)) return r;
  memcpy(b->ix + b->ni, b->lo, 4 * (size_t)b->nl); r.full = b->ni; r.low = b->nl; r.m = gm_upload_indexed(b->v, b->nv, b->ix, b->ni + b->nl); return r;
}
void kxbt_draw(const KxbtMesh *m, int low) { if (!m->full) return; if (low || r_shadow_active()) r_draw_range(&m->m, m->full, m->low); else r_draw_range(&m->m, 0, m->full); }
void kxbt_free(KxbtMesh *m) { if (m->full) gm_free(&m->m); memset(m, 0, sizeof *m); }
void kxbt_release(KxbtBuild *b) { free(b->v); free(b->ix); free(b->lo); memset(b, 0, sizeof *b); }
