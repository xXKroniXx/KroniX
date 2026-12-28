/* KroniX Engine — świat na kilku poziomach szczegółowości (patrz kx_world.h). */
#include "kx_world.h"
#include "../core/kx_prof.h"
#include <stdlib.h>
#include <string.h>

void kxwd_init(KxWorld *w, int nlev, const float *size, float width, float height, KxwdBuild build, KxwdEvent event, void *ctx, int gpu) {
  memset(w, 0, sizeof *w);
  w->nlev = nlev > KXWD_LEV ? KXWD_LEV : nlev; w->gpu = gpu; w->w = width; w->h = height; w->build = build; w->event = event; w->ctx = ctx; w->pCell = -1;
  for (int i = 0; i < w->nlev; i++) {
    KxwdLevel *L = &w->L[i];
    L->size = size[i]; L->cols = (int)ceilf(width / size[i] - 1e-4f); L->rows = (int)ceilf(height / size[i] - 1e-4f);
    L->k = i ? (int)(size[i] / size[i - 1] + 0.5f) : 1;
    L->c = (KxwdCell *)calloc((size_t)L->cols * L->rows, sizeof(KxwdCell));
  }
  mb_init(&w->tmp);
}
static float rdist(float x0, float z0, float s, float x, float z) {
  float x1 = x0 + s, z1 = z0 + s, dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0, dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0;
  return sqrtf(dx * dx + dz * dz);
}
static void drop_mesh(KxWorld *w, KxwdCell *c) {
  if (!c->m) return;
  if (w->gpu && c->m->m.vao) gm_free(&c->m->m);
  kxtris_free(c->m->tri); free(c->m); c->m = NULL;
}
static void unload(KxWorld *w, int l, int at) {
  KxwdLevel *L = &w->L[l]; int id = L->act[at]; KxwdCell *c = &L->c[id];
  drop_mesh(w, c); if (c->stale) w->nstale--;
  c->on = c->stale = 0; L->act[at] = L->act[--L->nact];
  if (!l && w->event) w->event(w->ctx, id, 0);
}
void kxwd_free(KxWorld *w) {
  for (int l = 0; l < w->nlev; l++) { while (w->L[l].nact) unload(w, l, 0); free(w->L[l].c); free(w->L[l].act); }
  kxtris_free(w->ptri); if (w->nlev) mb_free(&w->tmp);
  memset(w, 0, sizeof *w);
}
int kxwd_cell(const KxWorld *w, float x, float z) {
  const KxwdLevel *L = &w->L[0]; if (!w->nlev) return -1;
  int cx = (int)floorf(x / L->size), cz = (int)floorf(z / L->size);
  return cx >= 0 && cz >= 0 && cx < L->cols && cz < L->rows ? cz * L->cols + cx : -1;
}
int kxwd_loaded(const KxWorld *w, float x, float z) { int c = kxwd_cell(w, x, z); return c >= 0 && w->L[0].c[c].on; }
int kxwd_stale(const KxWorld *w, float x, float z) { int c = kxwd_cell(w, x, z); return c >= 0 && w->L[0].c[c].stale; }
void kxwd_invalidate(KxWorld *w, float x, float z) {
  int c = kxwd_cell(w, x, z); if (c < 0 || !w->gpu) return;
  if (w->pCell == c && w->pLev == 0) w->pCell = -1;
  KxwdCell *q = &w->L[0].c[c]; if (q->on && !q->stale) { q->stale = 1; w->nstale++; }
}

/* najbliższa brakująca (albo nieświeża) komórka poziomu */
static int missing(const KxWorld *w, int l, float x, float z, float r, float *bd) {
  const KxwdLevel *L = &w->L[l]; int best = -1;
  int x0 = (int)floorf((x - r) / L->size), x1 = (int)floorf((x + r) / L->size), z0 = (int)floorf((z - r) / L->size), z1 = (int)floorf((z + r) / L->size);
  if (x0 < 0) x0 = 0;
  if (z0 < 0) z0 = 0;
  if (x1 >= L->cols) x1 = L->cols - 1;
  if (z1 >= L->rows) z1 = L->rows - 1;
  for (int cz = z0; cz <= z1; cz++) for (int cx = x0; cx <= x1; cx++) {
    const KxwdCell *c = &L->c[cz * L->cols + cx]; if (c->on && !c->stale) continue;
    float d = rdist(cx * L->size, cz * L->size, L->size, x, z) - (c->stale ? r : 0);
    if (d < *bd) { *bd = d; best = cz * L->cols + cx; }
  }
  return best;
}
static void build(KxWorld *w, int l, int id) {
  KxwdLevel *L = &w->L[l]; int cx = id % L->cols, cz = id / L->cols, k = L->k; float s = L->size / k;
  mb_reset(&w->tmp); w->rebuild = L->c[id].stale; w->psub[0] = 0;
  for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) {
    float x0 = cx * L->size + i * s, z0 = cz * L->size + j * s, x1 = fminf(x0 + s, w->w), z1 = fminf(z0 + s, w->h);
    if (x0 < w->w && z0 < w->h) w->build(w->ctx, l, x0, z0, x1, z1, &w->tmp);
    w->psub[j * k + i + 1] = w->tmp.n;
  }
  w->rebuild = 0;
}
static float ms(double t0) { return (float)((kx_time_now() - t0) * 1000); }
/* jeden krok wczytywania; 1 = komórka gotowa */
static int step(KxWorld *w, float px, float pz, int whole) {
  int l = w->pLev, id = w->pCell; KxwdLevel *L = &w->L[l]; KxwdCell *c = &L->c[id]; double t0 = kx_time_now();
  switch (w->pStep) {
    case 0: build(w, l, id); w->msBuild = fmaxf(w->msBuild, ms(t0)); w->pStep = 1; w->ready = 0; if (!whole) return 0; /* fallthrough */
    case 1:
      if (w->gpu && w->tmp.n) {
        while (w->ready <= w->tmp.n) { gm_stream_keep(l > 0); w->ready = gm_stream_prepare(&w->tmp, w->ready, whole ? 1 << 30 : 30000); w->msBuild = fmaxf(w->msBuild, ms(t0)); if (!whole) return 0; }
      }
      w->pStep = 2; t0 = kx_time_now(); /* fallthrough */
    case 2:
      w->pStep = 3;
      if (w->gpu && w->rays && !l && w->tmp.n) { kxtris_free(w->ptri); w->ptri = kxtris_build(&w->tmp, 1.0f, w->raySkip); w->msBuild = fmaxf(w->msBuild, ms(t0)); if (!whole) return 0; } /* fallthrough */
    default: break;
  }
  t0 = kx_time_now();
  drop_mesh(w, c);
  if (w->gpu && w->tmp.n) {
    KxwdMesh *m = c->m = (KxwdMesh *)calloc(1, sizeof *m);
    m->m = gm_stream_upload(); m->cx = id % L->cols; m->cz = id / L->cols;
    memcpy(m->b0, m->m.bmin, 12); memcpy(m->b1, m->m.bmax, 12); memcpy(m->sub, w->psub, sizeof(int) * (size_t)(L->k * L->k + 1));
    m->tri = w->ptri; w->ptri = NULL;
    if (rdist(m->cx * L->size, m->cz * L->size, L->size, px, pz) < 44) r_shadow_dirty(0);
  }
  w->msUpload = fmaxf(w->msUpload, ms(t0));
  w->pCell = -1;
  if (c->stale) { c->stale = 0; w->nstale--; return 1; }
  c->on = 1;
  if (L->nact == L->cact) { L->cact = L->cact ? L->cact * 2 : 64; L->act = (int *)realloc(L->act, sizeof(int) * (size_t)L->cact); }
  L->act[L->nact++] = id;
  if (!l && w->event) w->event(w->ctx, id, 1);
  return 1;
}
int kxwd_update(KxWorld *w, float x, float z, const float *r, int sync) {
  int n = 0;
  for (int l = 0; l < w->nlev; l++) {
    KxwdLevel *L = &w->L[l]; L->r = r[l];
    if (l && !w->gpu) continue;
    for (int i = L->nact - 1; i >= 0; i--) { int id = L->act[i]; if (rdist(id % L->cols * L->size, id / L->cols * L->size, L->size, x, z) > r[l] + L->size * 0.75f) { unload(w, l, i); n++; } }
  }
  for (;;) {
    int l, id = -1;
    if (w->pCell >= 0 && w->pStep) { /* zaczętą komórkę kończymy, chyba że daleka blokuje szczegół tuż przy graczu */
      float bd = 14; if (!w->pLev || sync || missing(w, 0, x, z, 14, &bd) < 0) id = w->pCell;
    }
    for (l = 0; l < w->nlev && id < 0; l++) {
      if (l && !w->gpu) break;
      float bd = r[l]; id = missing(w, l, x, z, r[l], &bd);
      if (id >= 0) { if (w->pCell != id || w->pLev != l) { w->pCell = id; w->pLev = l; w->pStep = 0; } break; }
    }
    if (id < 0) break;
    n += step(w, x, z, sync);
    if (!sync) break;
  }
  return n;
}
int kxwd_ray(const KxWorld *w, V3 a, V3 b, KxRayHit *h) {
  const KxwdLevel *L = &w->L[0]; int got = 0; if (!w->nlev) return 0;
  int x0 = (int)floorf((fminf(a.x, b.x) - 2) / L->size), x1 = (int)floorf((fmaxf(a.x, b.x) + 2) / L->size), z0 = (int)floorf((fminf(a.z, b.z) - 2) / L->size), z1 = (int)floorf((fmaxf(a.z, b.z) + 2) / L->size);
  for (int z = z0 < 0 ? 0 : z0; z <= z1 && z < L->rows; z++) for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < L->cols; x++) { const KxwdMesh *m = L->c[z * L->cols + x].m; if (m) got |= kxtris_ray(m->tri, a, b, h); }
  return got;
}

/* ---- rysowanie: lista kawałków od najbliższych */
typedef struct { const KxwdMesh *m; int i0, n, lev; float d; } Item;
static Item *it; static int nit, cit;
static void push(const KxwdMesh *m, int i0, int n, int lev, float d) {
  if (n <= 0) return;
  if (nit == cit) { cit = cit ? cit * 2 : 512; it = (Item *)realloc(it, sizeof(Item) * (size_t)cit); }
  it[nit++] = (Item){m, i0, n, lev, d};
}
static int vis(const KxwdMesh *m) { return r_visible_box(m->b0[0], m->b0[1], m->b0[2], m->b1[0], m->b1[1], m->b1[2]); }
static void walk(KxWorld *w, int l, int cx, int cz, float maxd, int minl) {
  KxwdLevel *L = &w->L[l]; if (cx >= L->cols || cz >= L->rows) return;
  KxwdCell *c = &L->c[cz * L->cols + cx]; float d = rdist(cx * L->size, cz * L->size, L->size, g_camPos.x, g_camPos.z);
  if (d > maxd) return;
  if (!l) { if (c->m && vis(c->m)) push(c->m, 0, c->m->m.n, 0, d); return; }
  /* czy jest pod spodem coś dokładniejszego? */
  int k = L->k; const KxwdLevel *D = &w->L[l - 1]; int any = 0;
  if (l > minl && d < D->r + D->size) for (int j = 0; j < k && !any; j++) for (int i = 0; i < k && !any; i++) { int a = cx * k + i, b = cz * k + j; any = a < D->cols && b < D->rows && D->c[b * D->cols + a].on; }
  int mine = c->m && vis(c->m);
  if (!any) { if (mine) push(c->m, 0, c->m->m.n, l, d); return; }
  int run = -1;
  for (int q = 0; q <= k * k; q++) {
    int a = cx * k + q % k, b = cz * k + q / k, on = q < k * k && a < D->cols && b < D->rows && D->c[b * D->cols + a].on;
    if (q < k * k && !on) { if (run < 0) run = q; continue; }
    if (run >= 0 && mine) push(c->m, c->m->sub[run], c->m->sub[q] - c->m->sub[run], l, d);
    run = -1;
    if (on) walk(w, l - 1, a, b, maxd, minl);
  }
}
static int cmp(const void *a, const void *b) { float d = ((const Item *)a)->d - ((const Item *)b)->d; return d < 0 ? -1 : d > 0; }
void kxwd_draw(KxWorld *w, float maxDist) {
  if (!w->gpu || !w->nlev) return;
  int sh = r_shadow_active(), top = w->nlev - 1; KxwdLevel *T = &w->L[top]; nit = 0;
  int minl = sh == 2 && w->nlev > 1 ? 1 : 0; /* daleka kaskada cieni: wystarczą bryły uproszczone */
  int x0 = (int)floorf((g_camPos.x - maxDist) / T->size), x1 = (int)floorf((g_camPos.x + maxDist) / T->size), z0 = (int)floorf((g_camPos.z - maxDist) / T->size), z1 = (int)floorf((g_camPos.z + maxDist) / T->size);
  for (int cz = z0 < 0 ? 0 : z0; cz <= z1 && cz < T->rows; cz++) for (int cx = x0 < 0 ? 0 : x0; cx <= x1 && cx < T->cols; cx++) walk(w, top, cx, cz, maxDist, minl);
  if (nit > 1) qsort(it, (size_t)nit, sizeof *it, cmp);
  if (!sh) memset(w->drawn, 0, sizeof w->drawn);
  float q = g_cfg.detail > 0 ? g_cfg.detail : 1;
  for (int i = 0; i < nit; i++) {
    const Item *k = &it[i]; if (!sh) w->drawn[k->lev] += k->n / 3;
    if (!k->lev) r_draw_cut(&k->m->m, sh == 4 ? 1 : sh ? (k->d > 5 * q ? 2 : 1) : k->d > 30 * q ? 2 : k->d > 14 * q ? 1 : 0); /* drobiazgi mniejsze niż parę pikseli: z daleka wcale, w cieniach prawie nigdy */
    else r_draw_range(&k->m->m, k->i0, k->n);
  }
}
