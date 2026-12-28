/* KroniX Engine — strumieniowanie dużych światów (patrz kx_stream.h). */
#include "kx_stream.h"
#include "../core/kx_prof.h"
#include <stdlib.h>
#include <string.h>

static void bounds_of(const MB *m, float *b0, float *b1) {
  for (int a = 0; a < 3; a++) { b0[a] = 1e9f; b1[a] = -1e9f; }
  for (int v = 0; v < m->n; v++)
    for (int a = 0; a < 3; a++) {
      float q = m->v[v].p[a];
      if (q < b0[a]) b0[a] = q;
      if (q > b1[a]) b1[a] = q;
    }
}
float kxs_dist(const KxStream *s, int cx, int cz, float x, float z) {
  float x0 = cx * s->size, z0 = cz * s->size, x1 = x0 + s->size, z1 = z0 + s->size;
  float dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0, dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0;
  return sqrtf(dx * dx + dz * dz);
}
void kxs_init(KxStream *s, int cols, int rows, float size, KxsBuild build, KxsEvent event, void *ctx, int gpu) {
  memset(s, 0, sizeof *s);
  s->cols = cols; s->rows = rows; s->size = size; s->gpu = gpu;
  s->pend = -1;
  s->build = build; s->event = event; s->ctx = ctx;
  s->ch = (KxsChunk *)calloc((size_t)(cols * rows), sizeof(KxsChunk));
  mb_init(&s->tmp);
  if (!gpu) return;
  for (int z = 0; z < rows; z++)
    for (int x = 0; x < cols; x++) {
      KxsChunk *c = &s->ch[z * cols + x];
      mb_reset(&s->tmp);
      build(ctx, x, z, 1, &s->tmp);
      if (!s->tmp.n) continue;
      bounds_of(&s->tmp, c->l0, c->l1);
      c->lo = gm_upload(&s->tmp);
      c->hasLo = 1;
    }
}
static void unload(KxStream *s, int cx, int cz) {
  KxsChunk *c = &s->ch[cz * s->cols + cx];
  if (!c->loaded) return;
  if (s->gpu && c->hi.vao) gm_free(&c->hi);
  kxtris_free(c->tri); c->tri = NULL;
  memset(&c->hi, 0, sizeof c->hi);
  c->loaded = 0;
  if (c->stale) { c->stale = 0; s->nstale--; }
  s->nloaded--;
  if (s->event) s->event(s->ctx, cx, cz, 0);
}
void kxs_free(KxStream *s) {
  if (!s->ch) return;
  for (int i = 0; i < s->cols * s->rows; i++) {
    unload(s, i % s->cols, i / s->cols);
    if (s->gpu && s->ch[i].hasLo) gm_free(&s->ch[i].lo);
  }
  free(s->ch); kxtris_free(s->triNew);
  mb_free(&s->tmp);
  memset(s, 0, sizeof *s);
}
int kxs_loaded(const KxStream *s, float x, float z) {
  int cx = (int)floorf(x / s->size), cz = (int)floorf(z / s->size);
  return cx >= 0 && cz >= 0 && cx < s->cols && cz < s->rows && s->ch[cz * s->cols + cx].loaded;
}
static KxsChunk *at(const KxStream *s, float x, float z) {
  int cx = (int)floorf(x / s->size), cz = (int)floorf(z / s->size);
  return s->ch && cx >= 0 && cz >= 0 && cx < s->cols && cz < s->rows ? &s->ch[cz * s->cols + cx] : NULL;
}
void kxs_invalidate(KxStream *s, float x, float z) {
  KxsChunk *c = at(s, x, z);
  if (!s->gpu || !c) return;
  if (s->pend == (int)(c - s->ch)) s->pend = -1; /* właśnie budowany: od nowa */
  if (c->loaded && !c->stale) { c->stale = 1; s->nstale++; }
}
int kxs_stale(const KxStream *s, float x, float z) { KxsChunk *c = at(s, x, z); return c && c->stale; }
int kxs_update(KxStream *s, float x, float z, float r, int maxNew) {
  int changes = 0;
  for (int cz = 0; cz < s->rows; cz++)
    for (int cx = 0; cx < s->cols; cx++)
      if (s->ch[cz * s->cols + cx].loaded && kxs_dist(s, cx, cz, x, z) > r + s->size * 0.75f) { unload(s, cx, cz); changes++; }
  int x0 = (int)floorf((x - r) / s->size), x1 = (int)floorf((x + r) / s->size);
  int z0 = (int)floorf((z - r) / s->size), z1 = (int)floorf((z + r) / s->size);
  for (int n = 0; n < maxNew; n++) {
    int bx = -1, bz = -1;
    float bd = r;
    for (int cz = z0 < 0 ? 0 : z0; cz <= z1 && cz < s->rows; cz++)
      for (int cx = x0 < 0 ? 0 : x0; cx <= x1 && cx < s->cols; cx++) {
        const KxsChunk *q = &s->ch[cz * s->cols + cx];
        if (q->loaded && !q->stale) continue;
        float d = q->stale ? kxs_dist(s, cx, cz, x, z) - r : kxs_dist(s, cx, cz, x, z); /* odświeżenie widać od razu: ma pierwszeństwo */
        if (d < bd) { bd = d; bx = cx; bz = cz; }
      }
    if (bx < 0) break;
    int id = bz * s->cols + bx;
    KxsChunk *c = &s->ch[id];
    if (s->pend != id) { /* gracz mógł zawrócić: buduj ten, który jest teraz najbliżej */
      double t0 = kx_time_now();
      mb_reset(&s->tmp);
      s->rebuild = c->stale;
      s->build(s->ctx, bx, bz, 0, &s->tmp);
      s->rebuild = 0;
      s->msBuild = fmaxf(s->msBuild, (float)((kx_time_now() - t0) * 1000));
      s->pend = id; s->ready = s->triReady = 0;
      if (maxNew < 8) return changes; /* tryb płynny: sklejanie i wysłanie do GPU w następnych klatkach */
    }
    if (s->gpu && s->tmp.n && s->ready <= s->tmp.n) {
      double t0 = kx_time_now();
      if (!s->ready) bounds_of(&s->tmp, c->b0, c->b1);
      s->ready = gm_stream_prepare(&s->tmp, s->ready, maxNew < 8 ? 30000 : 1 << 30);
      s->msBuild = fmaxf(s->msBuild, (float)((kx_time_now() - t0) * 1000));
      if (maxNew < 8) return changes;
    }
    if (s->gpu && s->rays && s->tmp.n && !s->triReady) { /* ten sam kwartał do trafiania promieniem */
      double t0 = kx_time_now(); kxtris_free(s->triNew); s->triNew = kxtris_build(&s->tmp, 1.0f, s->raySkip); s->triReady = 1;
      s->msBuild = fmaxf(s->msBuild, (float)((kx_time_now() - t0) * 1000));
      if (maxNew < 8) return changes;
    }
    if (s->triReady) { kxtris_free(c->tri); c->tri = s->triNew; s->triNew = NULL; s->triReady = 0; }
    double t0 = kx_time_now();
    if (c->stale && c->hi.vao) { gm_free(&c->hi); memset(&c->hi, 0, sizeof c->hi); }
    if (s->gpu && s->tmp.n) { c->hi = gm_stream_upload(); if (kxs_dist(s, bx, bz, x, z) < 44) r_shadow_dirty(0); }
    s->msUpload = fmaxf(s->msUpload, (float)((kx_time_now() - t0) * 1000));
    s->pend = -1;
    if (c->stale) { c->stale = 0; s->nstale--; changes++; continue; }
    c->loaded = 1;
    s->nloaded++;
    changes++;
    if (s->event) s->event(s->ctx, bx, bz, 1);
  }
  return changes;
}
int kxs_ray(const KxStream *s, V3 a, V3 b, KxRayHit *h) {
  int got = 0, x0 = (int)floorf((fminf(a.x, b.x) - 2) / s->size), x1 = (int)floorf((fmaxf(a.x, b.x) + 2) / s->size), z0 = (int)floorf((fminf(a.z, b.z) - 2) / s->size), z1 = (int)floorf((fmaxf(a.z, b.z) + 2) / s->size); /* gzymsy i korony wystają poza kwartał */
  if (s->ch) for (int z = z0 < 0 ? 0 : z0; z <= z1 && z < s->rows; z++) for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < s->cols; x++) got |= kxtris_ray(s->ch[z * s->cols + x].tri, a, b, h);
  return got;
}
void kxs_draw(KxStream *s, float maxDist) {
  if (!s->gpu) return;
  enum { MAXV = 1024 };
  static int vis[MAXV];
  static float vd[MAXV];
  int nv = 0, far = r_shadow_active() == 2; /* daleka kaskada cieni: wystarczą bryły uproszczone */
  V3 c = g_camPos;
  for (int i = 0; i < s->cols * s->rows && nv < MAXV; i++) {
    KxsChunk *k = &s->ch[i];
    int hi = k->loaded && k->hi.vao && !(far && k->hasLo);
    if (!hi && !k->hasLo) continue;
    float d = kxs_dist(s, i % s->cols, i / s->cols, c.x, c.z);
    if (d > maxDist) continue;
    const float *b0 = hi ? k->b0 : k->l0, *b1 = hi ? k->b1 : k->l1;
    if (!r_visible_box(b0[0], b0[1], b0[2], b1[0], b1[1], b1[2])) continue;
    int j = nv++;
    while (j > 0 && vd[j - 1] > d) { vis[j] = vis[j - 1]; vd[j] = vd[j - 1]; j--; }
    vis[j] = i; vd[j] = d;
  }
  for (int i = 0; i < nv; i++) {
    KxsChunk *k = &s->ch[vis[i]];
    if (k->loaded && k->hi.vao && !(far && k->hasLo)) { /* drobiazgi mniejsze niż parę pikseli: z daleka wcale, w cieniach prawie nigdy */
      float q = g_cfg.detail > 0 ? g_cfg.detail : 1;
      r_draw_cut(&k->hi, r_shadow_active() == 4 ? 1 : r_shadow_active() ? (vd[i] > 5 * q ? 2 : 1) : vd[i] > 30 * q ? 2 : vd[i] > 14 * q ? 1 : 0);
    } else r_draw(&k->lo, NULL, 0);
  }
}
