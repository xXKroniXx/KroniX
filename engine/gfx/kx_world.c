/* KroniX Engine — świat na kilku poziomach szczegółowości (patrz kx_world.h). */
#include "kx_world.h"
#include "../core/kx_prof.h"
#include <stdlib.h>
#include <string.h>

void kxwd_init(KxWorld *w, int nlev, const float *size, float width, float height, KxwdBuild build, KxwdEvent event, void *ctx, int gpu) {
  memset(w, 0, sizeof *w);
  w->nlev = nlev > KXWD_LEV ? KXWD_LEV : nlev; w->gpu = gpu; w->w = width; w->h = height; w->build = build; w->event = event; w->events = 1; w->ctx = ctx; w->fade = 0.45f; w->shFar = w->nlev > 1 ? 1 : 0;
  for (int i = 0; i < w->nlev; i++) {
    KxwdLevel *L = &w->L[i];
    L->size = size[i]; L->cols = (int)ceilf(width / size[i] - 1e-4f); L->rows = (int)ceilf(height / size[i] - 1e-4f);
    L->k = i ? (int)(size[i] / size[i - 1] + 0.5f) : 1;
    L->c = (KxwdCell *)calloc((size_t)L->cols * L->rows, sizeof(KxwdCell));
  }
  for (int i = 0; i < KXWD_JOBS; i++) { mb_init(&w->job[i].mb); w->job[i].w = w; }
}
static float rdist(float x0, float z0, float s, float x, float z) {
  float x1 = x0 + s, z1 = z0 + s, dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0, dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0;
  return sqrtf(dx * dx + dz * dz);
}
static float cdist(const KxwdLevel *L, int id, float x, float z) { return rdist(id % L->cols * L->size, id / L->cols * L->size, L->size, x, z); }
static void drop_mesh(KxWorld *w, KxwdMesh **m) {
  if (!*m) return;
  if (w->gpu && (*m)->m.vao) gm_free(&(*m)->m);
  kxtris_free((*m)->tri); free(*m); *m = NULL;
}
static void unload(KxWorld *w, int l, int at) {
  KxwdLevel *L = &w->L[l]; int id = L->act[at]; KxwdCell *c = &L->c[id];
  drop_mesh(w, &c->m); drop_mesh(w, &c->old); if (c->stale) w->nstale--;
  c->on = c->stale = 0; c->dir = 0; c->f = 0; L->act[at] = L->act[--L->nact];
  if (l < w->events && w->event) w->event(w->ctx, id | l << 24, 0);
}
static void job_drop(KxWorld *w, KxwdJob *j) {
  if (!j->st) return;
  if (j->st > 1) kx_task_wait(&j->task);
  kxtris_free(j->tri); j->tri = NULL; w->L[j->lev].c[j->id].busy = 0;
  if (j->lev < w->events && j->part && !j->stale && w->event) w->event(w->ctx, j->id | j->lev << 24, 0); /* build mógł już postawić światła i bryły */
  j->st = 0;
}
void kxwd_free(KxWorld *w) {
  for (int i = 0; i < KXWD_JOBS && w->nlev; i++) { job_drop(w, &w->job[i]); mb_free(&w->job[i].mb); gm_prep_free(&w->job[i].prep); }
  for (int l = 0; l < w->nlev; l++) { while (w->L[l].nact) unload(w, l, 0); free(w->L[l].c); free(w->L[l].act); }
  memset(w, 0, sizeof *w);
}
int kxwd_cell(const KxWorld *w, float x, float z) {
  const KxwdLevel *L = &w->L[0]; if (!w->nlev) return -1;
  int cx = (int)floorf(x / L->size), cz = (int)floorf(z / L->size);
  return cx >= 0 && cz >= 0 && cx < L->cols && cz < L->rows ? cz * L->cols + cx : -1;
}
int kxwd_cell_at(const KxWorld *w, int l, float x, float z) { const KxwdLevel *L = &w->L[l]; int cx = (int)floorf(x / L->size), cz = (int)floorf(z / L->size); return cx >= 0 && cz >= 0 && cx < L->cols && cz < L->rows ? cz * L->cols + cx : -1; }
int kxwd_loaded(const KxWorld *w, float x, float z) { int c = kxwd_cell(w, x, z); return c >= 0 && w->L[0].c[c].on; }
int kxwd_stale(const KxWorld *w, float x, float z) { int c = kxwd_cell(w, x, z); return c < 0 ? 0 : w->L[0].c[c].stale ? 1 : w->L[0].c[c].old ? 2 : 0; }
void kxwd_invalidate(KxWorld *w, float x, float z, int levels) {
  if (!w->gpu) return;
  for (int l = 0; l < levels && l < w->nlev; l++) {
    KxwdLevel *L = &w->L[l]; int cx = (int)floorf(x / L->size), cz = (int)floorf(z / L->size); if (cx < 0 || cz < 0 || cx >= L->cols || cz >= L->rows) return;
    int id = cz * L->cols + cx; KxwdCell *q = &L->c[id];
    if (q->busy) for (int i = 0; i < KXWD_JOBS; i++) if (w->job[i].st && w->job[i].lev == l && w->job[i].id == id) { if (w->job[i].st == 1) w->job[i].part = 0; else w->job[i].again = 1; }
    if (q->on && !q->stale) { q->stale = 1; w->nstale++; }
  }
}
void kxwd_mem(const KxWorld *w, int l, long *tris, long *bytes) {
  *tris = *bytes = 0; const KxwdLevel *L = &w->L[l];
  for (int i = 0; i < L->nact; i++) { const KxwdMesh *m = L->c[L->act[i]].m; if (m) { *tris += m->m.n / 3; *bytes += (long)m->m.cap * (long)sizeof(Vert) + (long)m->m.n * (m->m.wide ? 4 : 2); } }
}

/* najbliższa brakująca (albo nieświeża) komórka poziomu, której nikt jeszcze nie buduje */
static int missing(const KxWorld *w, int l, float x, float z, float r, float *bd) {
  const KxwdLevel *L = &w->L[l]; int best = -1;
  int x0 = (int)floorf((x - r) / L->size), x1 = (int)floorf((x + r) / L->size), z0 = (int)floorf((z - r) / L->size), z1 = (int)floorf((z + r) / L->size);
  if (x0 < 0) x0 = 0;
  if (z0 < 0) z0 = 0;
  if (x1 >= L->cols) x1 = L->cols - 1;
  if (z1 >= L->rows) z1 = L->rows - 1;
  for (int cz = z0; cz <= z1; cz++) for (int cx = x0; cx <= x1; cx++) {
    const KxwdCell *c = &L->c[cz * L->cols + cx]; if (c->busy || (c->on && !c->stale)) continue;
    float d = rdist(cx * L->size, cz * L->size, L->size, x, z) - (c->stale ? r : 0);
    if (d < *bd) { *bd = d; best = cz * L->cols + cx; }
  }
  return best;
}
static float ms(double t0) { return (float)((kx_time_now() - t0) * 1000); }
/* ---- zadanie: budowa po podkomórce w wątku gry, reszta liczenia w tle, wysłanie znowu w wątku gry */
static void background(void *p) {
  KxwdJob *j = (KxwdJob *)p; const KxWorld *w = j->w; int l = j->lev, k = w->L[l].k, ns = k * k + 1;
  if (l && (w->drop[l] > 0 || w->thin[l] > 0)) mb_drop_small(&j->mb, w->drop[l], w->thin[l], j->sub, ns);
  if (l && w->thin2[l] > 0) mb_split_small(&j->mb, 0, w->thin2[l], j->sub, j->sub2, ns); else for (int i = 0; i < ns; i++) j->sub2[i] = j->mb.n;
  j->prep.keep = j->lev > 0; gm_prep(&j->prep, &j->mb, 0, 1 << 30);
  if (w->rays && !j->lev && j->mb.n) j->tri = kxtris_build(&j->mb, 1.0f, w->raySkip);
}
static void job_start(KxWorld *w, KxwdJob *j, int l, int id) { KxwdCell *c = &w->L[l].c[id]; j->st = 1; j->lev = l; j->id = id; j->part = 0; j->again = 0; j->stale = c->stale; j->nr = ++w->nr; c->busy = 1; }
static int job_part(KxWorld *w, KxwdJob *j) { /* 1 = cała geometria komórki już jest */
  KxwdLevel *L = &w->L[j->lev]; int cx = j->id % L->cols, cz = j->id / L->cols, k = L->k, q = j->part; float s = L->size / k; double t0 = kx_time_now();
  if (!q) { mb_reset(&j->mb); j->sub[0] = 0; }
  float x0 = cx * L->size + q % k * s, z0 = cz * L->size + q / k * s, x1 = fminf(x0 + s, w->w), z1 = fminf(z0 + s, w->h);
  w->rebuild = j->stale; if (x0 < w->w && z0 < w->h) w->build(w->ctx, j->lev, x0, z0, x1, z1, &j->mb); w->rebuild = 0;
  j->sub[q + 1] = j->mb.n; j->part++; w->msBuild = fmaxf(w->msBuild, ms(t0));
  return j->part >= k * k;
}
static void job_finish(KxWorld *w, KxwdJob *j, float px, float pz, int smooth) {
  KxwdLevel *L = &w->L[j->lev]; KxwdCell *c = &L->c[j->id]; int l = j->lev; double t0 = kx_time_now();
  j->st = 0; c->busy = 0;
  if (j->stale && (!c->on || j->again)) { kxtris_free(j->tri); j->tri = NULL; return; } /* w międzyczasie zwolniona albo znowu się zmieniła */
  KxwdMesh *m = NULL;
  if (w->gpu && j->mb.n) {
    m = (KxwdMesh *)calloc(1, sizeof *m);
    m->m = gm_prep_upload(&j->prep); m->cx = j->id % L->cols; m->cz = j->id / L->cols;
    memcpy(m->b0, m->m.bmin, 12); memcpy(m->b1, m->m.bmax, 12); size_t ns = sizeof(int) * (size_t)(L->k * L->k + 1); memcpy(m->sub, j->sub, ns); memcpy(m->sub2, j->sub2, ns);
    m->tri = j->tri; j->tri = NULL;
    if (cdist(L, j->id, px, pz) < 44) r_shadow_dirty(0);
  }
  w->msUpload = fmaxf(w->msUpload, ms(t0));
  if (c->on) { /* odświeżenie */
    drop_mesh(w, &c->old); if (smooth && c->m) { c->old = c->m; c->fo = 0; c->m = NULL; } else drop_mesh(w, &c->m);
    c->m = m; if (c->stale) { c->stale = 0; w->nstale--; } return;
  }
  c->m = m; c->on = 1; c->dir = smooth && w->gpu ? 1 : 0; c->f = c->dir ? 0 : 1; if (j->again) { c->stale = 1; w->nstale++; }
  if (L->nact == L->cact) { L->cact = L->cact ? L->cact * 2 : 64; L->act = (int *)realloc(L->act, sizeof(int) * (size_t)L->cact); }
  L->act[L->nact++] = j->id;
  if (l < w->events && w->event) w->event(w->ctx, j->id | l << 24, 1);
}
static KxwdJob *oldest(KxWorld *w, int st) { KxwdJob *b = NULL; for (int i = 0; i < KXWD_JOBS; i++) if (w->job[i].st == st && (!b || w->job[i].nr < b->nr)) b = &w->job[i]; return b; }
static KxwdJob *vacant(KxWorld *w) { for (int i = 0; i < KXWD_JOBS; i++) if (!w->job[i].st) return &w->job[i]; return NULL; }

static int cell_under(const KxWorld *w, int l, int id) { /* czy poziom wyżej ma co pokazać w miejscu tej komórki */
  if (l + 1 >= w->nlev) return 0;
  const KxwdLevel *L = &w->L[l], *U = &w->L[l + 1]; int cx = id % L->cols / U->k, cz = id / L->cols / U->k; return cx < U->cols && cz < U->rows && U->c[cz * U->cols + cx].on;
}
void kxwd_tick(KxWorld *w, float dt) {
  float s = w->fade > 0 ? dt / w->fade : 1; if (!w->gpu) return;
  for (int l = 0; l < w->nlev; l++) { KxwdLevel *L = &w->L[l];
    for (int i = L->nact - 1; i >= 0; i--) { KxwdCell *c = &L->c[L->act[i]];
      if (c->old) { c->fo += s; if (c->fo >= 1) { drop_mesh(w, &c->old); c->fo = 1; } }
      if (!c->dir) continue;
      c->f += c->dir * s; if (c->f >= 1) { c->f = 1; c->dir = 0; } else if (c->f <= 0) unload(w, l, i); } }
}
int kxwd_update(KxWorld *w, float x, float z, const float *r, int sync) {
  int n = 0, nl = w->gpu ? w->nlev : 1;
  for (int l = 0; l < nl; l++) {
    KxwdLevel *L = &w->L[l]; L->r = r[l];
    for (int i = L->nact - 1; i >= 0; i--) {
      int id = L->act[i]; KxwdCell *c = &L->c[id]; float d = cdist(L, id, x, z);
      if (d > r[l] + L->size * 0.75f) { if (sync || !w->gpu || d > r[l] + L->size * 2 + 16 || !cell_under(w, l, id)) { unload(w, l, i); n++; } else if (c->dir >= 0) c->dir = -1; }
      else if (c->dir < 0) c->dir = 1;
      else if (sync && c->dir) { c->dir = 0; c->f = 1; }
      if (sync && c->old) drop_mesh(w, &c->old);
    }
  }
  if (sync || !w->gpu) { /* wszystko od razu: wątek w tle liczy poprzednie komórki, gdy powstają następne; bez karty graficznej po jednej komórce na krok */
    for (int i = 0; i < KXWD_JOBS; i++) job_drop(w, &w->job[i]);
    for (;;) {
      int l, id = -1; for (l = 0; l < nl && id < 0; l++) { float bd = r[l]; id = missing(w, l, x, z, r[l], &bd); if (id >= 0) break; }
      KxwdJob *j = id >= 0 ? vacant(w) : NULL;
      if (j) { job_start(w, j, l, id); while (!job_part(w, j)) {} j->st = 2; if (w->gpu) { kx_task_start(&j->task, background, j); continue; } job_finish(w, j, x, z, 0); n++; if (!sync) break; continue; }
      if (!(j = oldest(w, 2))) break;
      kx_task_wait(&j->task); job_finish(w, j, x, z, 0); n++;
    }
    return n;
  }
  for (int i = 0; i < KXWD_JOBS; i++) if (w->job[i].st == 2 && kx_task_done(&w->job[i].task)) w->job[i].st = 3;
  KxwdJob *j = oldest(w, 3); if (j) { job_finish(w, j, x, z, 1); return n + 1; }
  /* najpierw to, co najbliżej: szczegół przy graczu wyprzedza zaczętą daleką komórkę */
  KxwdJob *b = NULL; for (int i = 0; i < KXWD_JOBS; i++) if (w->job[i].st == 1 && (!b || w->job[i].lev < b->lev || (w->job[i].lev == b->lev && w->job[i].nr < b->nr))) b = &w->job[i];
  if (vacant(w)) for (int l = 0; l < nl && (!b || l < b->lev); l++) { float bd = r[l]; int id = missing(w, l, x, z, r[l], &bd); if (id >= 0) { b = vacant(w); job_start(w, b, l, id); break; } }
  if (b && job_part(w, b)) { b->st = 2; kx_task_start(&b->task, background, b); }
  return n;
}
int kxwd_ray(const KxWorld *w, V3 a, V3 b, KxRayHit *h) {
  const KxwdLevel *L = &w->L[0]; int got = 0; if (!w->nlev) return 0;
  int x0 = (int)floorf((fminf(a.x, b.x) - 2) / L->size), x1 = (int)floorf((fmaxf(a.x, b.x) + 2) / L->size), z0 = (int)floorf((fminf(a.z, b.z) - 2) / L->size), z1 = (int)floorf((fmaxf(a.z, b.z) + 2) / L->size);
  for (int z = z0 < 0 ? 0 : z0; z <= z1 && z < L->rows; z++) for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < L->cols; x++) { const KxwdMesh *m = L->c[z * L->cols + x].m; if (m) got |= kxtris_ray(m->tri, a, b, h); }
  return got;
}

/* ---- rysowanie: lista kawałków od najbliższych */
typedef struct { const KxwdMesh *m; int i0, n, lev; float d, f; } Item;
static Item *it; static int nit, cit;
static void push(const KxwdMesh *m, int i0, int n, int lev, float d, float f) {
  if (n <= 0) return;
  if (nit == cit) { cit = cit ? cit * 2 : 512; it = (Item *)realloc(it, sizeof(Item) * (size_t)cit); }
  it[nit++] = (Item){m, i0, n, lev, d, f};
}
static int vis(const KxwdMesh *m) { return r_visible_box(m->b0[0], m->b0[1], m->b0[2], m->b1[0], m->b1[1], m->b1[2]); }
static float cutd[KXWD_LEV]; static int nsub[KXWD_LEV];
static void part(const KxwdMesh *m, int l, int a, int b, float d, float f) { /* podkomórki a .. b-1 */
  int all = !a && b == nsub[l], fine = d <= cutd[l]; if (all && fine) { push(m, 0, m->m.n, l, d, f); return; }
  push(m, m->sub[a], m->sub[b] - m->sub[a], l, d, f); if (fine) push(m, m->sub2[a], m->sub2[b] - m->sub2[a], l, d, f);
}
static void whole(const KxwdCell *c, int l, float d, float f) { /* cała komórka: sama, w trakcie pojawiania się (f) albo odświeżania */
  if (c->old && !f) { float k = c->fo < 0.004f ? 0.004f : c->fo; if (vis(c->old)) part(c->old, l, 0, nsub[l], d, -k); if (c->m && vis(c->m)) part(c->m, l, 0, nsub[l], d, k); return; }
  if (c->m && vis(c->m)) part(c->m, l, 0, nsub[l], d, f);
}
static void walk(KxWorld *w, int l, int cx, int cz, float maxd, int minl, float f, int smooth) {
  KxwdLevel *L = &w->L[l]; if (cx >= L->cols || cz >= L->rows) return;
  KxwdCell *c = &L->c[cz * L->cols + cx]; float d = rdist(cx * L->size, cz * L->size, L->size, g_camPos.x, g_camPos.z);
  if (d > maxd) return;
  if (!l || f != 0) { whole(c, l, d, f); return; } /* komórka w trakcie zamiany pokazuje samą siebie; dokładniejsze czekają, aż się ustali */
  /* czy jest pod spodem coś dokładniejszego? */
  int k = L->k; const KxwdLevel *D = &w->L[l - 1]; int any = 0;
  if (l > minl && d < D->r + D->size * 3 + 16) for (int j = 0; j < k && !any; j++) for (int i = 0; i < k && !any; i++) { int a = cx * k + i, b = cz * k + j; any = a < D->cols && b < D->rows && D->c[b * D->cols + a].on; }
  if (!any) { whole(c, l, d, 0); return; }
  int mine = c->m && vis(c->m), run = -1;
  for (int q = 0; q <= k * k; q++) {
    int a = cx * k + q % k, b = cz * k + q / k, on = q < k * k && a < D->cols && b < D->rows && D->c[b * D->cols + a].on; float g = 0;
    if (on && smooth) { const KxwdCell *e = &D->c[b * D->cols + a]; if (e->dir) g = e->f < 0.004f ? 0.004f : e->f > 0.996f ? 0.996f : e->f; }
    if (q < k * k && !on) { if (run < 0) run = q; continue; }
    if (run >= 0 && mine) part(c->m, l, run, q, d, 0);
    run = -1;
    if (g > 0 && mine) part(c->m, l, q, q + 1, d, -g);
    if (on) walk(w, l - 1, a, b, maxd, minl, g, smooth);
  }
}
static int cmp(const void *a, const void *b) { float d = ((const Item *)a)->d - ((const Item *)b)->d; return d < 0 ? -1 : d > 0; }
void kxwd_draw(KxWorld *w, float maxDist) {
  if (!w->gpu || !w->nlev) return;
  int sh = r_shadow_active(), top = w->nlev - 1; KxwdLevel *T = &w->L[top]; nit = 0;
  for (int l = 0; l < w->nlev; l++) { nsub[l] = w->L[l].k * w->L[l].k; cutd[l] = !w->cut[l] ? 1e9f : sh && sh != 3 ? -1 : w->cut[l]; }
  int minl = sh == 2 ? w->shFar : 0; /* daleka kaskada cieni: wystarczą bryły uproszczone */
  int x0 = (int)floorf((g_camPos.x - maxDist) / T->size), x1 = (int)floorf((g_camPos.x + maxDist) / T->size), z0 = (int)floorf((g_camPos.z - maxDist) / T->size), z1 = (int)floorf((g_camPos.z + maxDist) / T->size);
  for (int cz = z0 < 0 ? 0 : z0; cz <= z1 && cz < T->rows; cz++) for (int cx = x0 < 0 ? 0 : x0; cx <= x1 && cx < T->cols; cx++) walk(w, top, cx, cz, maxDist, minl, 0, !sh || sh == 3);
  if (nit > 1) qsort(it, (size_t)nit, sizeof *it, cmp);
  if (!sh) memset(w->drawn, 0, sizeof w->drawn);
  float q = g_cfg.detail > 0 ? g_cfg.detail : 1;
  for (int i = 0; i < nit; i++) {
    const Item *k = &it[i]; if (!sh) w->drawn[k->lev] += k->n / 3;
    if (sh && sh != 3) { if (k->f < 0) continue; } else r_fade(k->f);
    if (!k->lev) r_draw_cut(&k->m->m, sh == 4 ? 1 : sh ? (k->d > 5 * q ? 2 : 1) : k->d > 30 * q ? 2 : k->d > 14 * q ? 1 : 0); /* drobiazgi mniejsze niż parę pikseli: z daleka wcale, w cieniach prawie nigdy */
    else r_draw_range(&k->m->m, k->i0, k->n);
  }
  r_fade(0);
}
