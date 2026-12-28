/* KroniX Engine — piesi na sieci ulic: patrz kx_walk.h */
#include "kx_walk.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define EDGE(w, a) ((w)->r->arm[a].e)
#define END(w, a) ((w)->r->arm[a].end)
/* Narożnik k leży między ramieniem k (po jego prawej, patrząc od skrzyżowania) a następnym (po jego lewej). Prawa strona ramienia to
 * strona +1 odcinka przy jego początku i -1 przy końcu. */
enum { ALONG0, ALONG1, OVER0, OVER1, START };

void kxwk_init(KxWalk *w, const KxRoads *r, KxwkStrip strip, void *ctx) {
  memset(w, 0, sizeof *w); w->r = r;
  size_t ne = (size_t)r->nedge + 1, na = (size_t)r->narm + 1;
  w->ed = (KxwkEdge *)calloc(ne, sizeof *w->ed);
  for (int k = 0; k < 2; k++) w->arm[k] = (short *)calloc(ne, sizeof(short));
  w->nodeOf = (short *)calloc(na, sizeof(short)); w->prev = (short *)calloc(na, sizeof(short)); w->next = (short *)calloc(na, sizeof(short));
  w->g = (float *)calloc(na, sizeof(float)); w->from = (short *)calloc(na, sizeof(short)); w->how = (uint8_t *)calloc(na, 1); w->mark = (unsigned *)calloc(na, sizeof(unsigned));
  w->heap = (int *)calloc(na * 4, sizeof(int)); w->hf = (float *)calloc(na * 4, sizeof(float));
  for (int n = 0; n < r->nnode; n++) for (int i = 0, d = r->node[n].deg; i < d; i++) {
    int a = r->node[n].c0 + i; w->nodeOf[a] = (short)n; w->next[a] = (short)(r->node[n].c0 + (i + 1) % d); w->prev[a] = (short)(r->node[n].c0 + (i + d - 1) % d);
    w->arm[r->arm[a].end][r->arm[a].e] = (short)a;
  }
  for (int e = 0; e < r->nedge; e++) {
    KxwkEdge *E = &w->ed[e]; const KxrProf *p = &r->prof[r->edge[e].prof];
    if (strip) E->cost = strip(ctx, r, e, &E->l0, &E->l1, &E->cross);
    else { E->l0 = kxr_half(p); E->l1 = E->l0 + p->walk; E->cost = p->walk > 0; E->cross = p->walk > 0; }
    if (E->cost > 0) w->profs |= 1u << r->edge[e].prof;
  }
}
void kxwk_free(KxWalk *w) {
  free(w->ed); free(w->arm[0]); free(w->arm[1]); free(w->nodeOf); free(w->prev); free(w->next); free(w->g); free(w->from); free(w->how); free(w->mark); free(w->heap); free(w->hf);
  memset(w, 0, sizeof *w);
}
static float s0of(const KxRoads *r, int e) { const KxrEdge *E = &r->edge[e]; return fminf(E->ta + 0.15f, E->len * 0.5f); }
static float s1of(const KxRoads *r, int e) { const KxrEdge *E = &r->edge[e]; return fmaxf(E->len - E->tb - 0.15f, E->len * 0.5f); }
int kxwk_near(const KxWalk *w, float x, float z, float maxd, uint32_t profs, KxwkPos *p) {
  float s, l; int e = kxr_near_mask(w->r, x, z, maxd, profs ? profs & w->profs : w->profs, &s, &l);
  if (e < 0 || w->ed[e].cost <= 0) return 0;
  *p = (KxwkPos){(short)e, (signed char)(l < 0 ? -1 : 1), fmaxf(s0of(w->r, e), fminf(s1of(w->r, e), s))};
  return 1;
}
static void strip_pt(const KxWalk *w, int e, float s, float lat, float *x, float *z) { float dx, dz; kxr_pt(w->r, e, s, x, z, &dx, &dz); *x += -dz * lat; *z += dx * lat; }
void kxwk_pt(const KxWalk *w, const KxwkPos *p, float f, float *x, float *z) { const KxwkEdge *E = &w->ed[p->e]; strip_pt(w, p->e, p->s, p->side * (E->l0 + (E->l1 - E->l0) * f), x, z); }
float kxwk_len(const KxWalk *w, int a) { return 2 * kxr_half(&w->r->prof[w->r->edge[EDGE(w, a)].prof]); }
int kxwk_corner(const KxWalk *w, int node, int k, float f, float *x, float *z) {
  KxrPt q[24]; if (node < 0 || node >= w->r->nnode || k < 0 || k >= w->r->node[node].deg) return 0;
  int n = kxr_corner(w->r, w->r->node[node].c0 + k, f, q); if (n < 1) return 0;
  *x = q[n / 2].x; *z = q[n / 2].z; return 1;
}

void kxwk_round(const KxWalk *w, KxwkPos *p, int dir, float dist) {
  for (int k = 0; k < 32; k++) {
    float rem = dir > 0 ? s1of(w->r, p->e) - p->s : p->s - s0of(w->r, p->e);
    if (dist <= rem) { p->s += dir > 0 ? dist : -dist; return; }
    dist -= rem; p->s += dir > 0 ? rem : -rem;
    int a = w->arm[dir > 0][p->e], right = (dir > 0) == (p->side < 0), b = right ? w->next[a] : w->prev[a], e = EDGE(w, b), end = END(w, b); /* za rogiem: sąsiednie ramię z tej strony, po której się idzie */
    if (w->ed[e].cost <= 0) { dir = -dir; continue; } /* tam się nie chodzi: zawraca */
    p->e = (short)e; p->side = (signed char)((right ? -1 : 1) * (end ? -1 : 1)); p->s = end ? s1of(w->r, e) : s0of(w->r, e); dir = end ? -1 : 1; dist -= 2;
    if (dist <= 0) return;
  }
}

/* ---------------------------------------------------------------- A* */
static void push(KxWalk *w, int v, float f) {
  if (w->nheap >= w->r->narm * 4) return;
  int i = w->nheap++;
  while (i) { int p = (i - 1) / 2; if (w->hf[p] <= f) break; w->hf[i] = w->hf[p]; w->heap[i] = w->heap[p]; i = p; }
  w->hf[i] = f; w->heap[i] = v;
}
static int pop(KxWalk *w, float *f) {
  int v = w->heap[0]; *f = w->hf[0]; float lf = w->hf[--w->nheap]; int lv = w->heap[w->nheap], i = 0;
  for (;;) { int c = i * 2 + 1; if (c >= w->nheap) break; if (c + 1 < w->nheap && w->hf[c + 1] < w->hf[c]) c++; if (w->hf[c] >= lf) break; w->hf[i] = w->hf[c]; w->heap[i] = w->heap[c]; i = c; }
  w->hf[i] = lf; w->heap[i] = lv; return v;
}
static float hdist(const KxWalk *w, int v, float gx, float gz) { const KxrNode *n = &w->r->node[w->nodeOf[v]]; float d = hypotf(n->x - gx, n->z - gz) - 9; return d > 0 ? d : 0; }
static void relax(KxWalk *w, int v, float g, int from, int how, float gx, float gz) {
  if (w->mark[v] == w->gen && w->g[v] <= g) return;
  w->mark[v] = w->gen; w->g[v] = g; w->from[v] = (short)from; w->how[v] = (uint8_t)how; push(w, v, g + hdist(w, v, gx, gz));
}
/* koszt przejścia w poprzek ramienia: pasy są tam, gdzie spotykają się co najmniej trzy ulice */
static float over(const KxWalk *w, int a) {
  const KxwkEdge *E = &w->ed[EDGE(w, a)]; const KxrNode *n = &w->r->node[w->nodeOf[a]];
  if (E->cross <= 0 || (n->deg < 3 && w->r->prof[w->r->edge[EDGE(w, a)].prof].walk > 0) || n->deg < 2) return 0;
  return kxwk_len(w, a) * E->cross + (n->sig ? 6 : w->r->prof[w->r->edge[EDGE(w, a)].prof].walk > 0 ? 3 : 0.5f);
}
/* narożniki przy obu końcach chodnika po danej stronie: [0] przy początku odcinka, [1] przy końcu */
static void ends(const KxWalk *w, int e, int side, int c[2]) {
  int a = w->arm[0][e], b = w->arm[1][e];
  c[0] = side > 0 ? a : w->prev[a]; c[1] = side > 0 ? w->prev[b] : b;
}

typedef struct { const KxWalk *w; KxwkPt *o; int n, max; float keep; } Out;
static void put(Out *o, float x, float z, int kind, int arm) {
  if (o->n >= o->max) return;
  if (o->n && kind == KXWK_WALK && hypotf(o->o[o->n - 1].x - x, o->o[o->n - 1].z - z) < 0.25f) { if (o->o[o->n - 1].kind == KXWK_WALK) { o->o[o->n - 1].x = x; o->o[o->n - 1].z = z; } return; }
  o->o[o->n++] = (KxwkPt){x, z, (short)arm, (short)(arm >= 0 ? o->w->nodeOf[arm] : -1), (uint8_t)kind};
}
/* chodnikiem od s0 do s1: idzie się prawą połową, czyli od ulicy dalej, gdy ulica jest po lewej */
static float side_f(float keep, int dir, int side) { return dir * side > 0 ? 0.62f + 0.28f * keep : 0.42f - 0.16f * keep; }
static void strip_leg(Out *o, int e, int side, float s0, float s1) {
  const KxwkEdge *E = &o->w->ed[e]; int dir = s1 >= s0 ? 1 : -1; float L = fabsf(s1 - s0), lat = side * (E->l0 + (E->l1 - E->l0) * side_f(o->keep, dir, side));
  float x, z, lx, lz, dx, dz, q0 = 0, last = 0; kxr_pt(o->w->r, e, s0, &lx, &lz, &dx, &dz); q0 = atan2f(dz, dx);
  for (float t = 3; t < L - 1.5f; t += 3) { /* punkt tylko tam, gdzie ulica skręca, albo co 24 jednostki */
    kxr_pt(o->w->r, e, s0 + dir * t, &x, &z, &dx, &dz); float q = atan2f(dz, dx), d = q - q0; if (d > 3.1416f) d -= 6.2832f; if (d < -3.1416f) d += 6.2832f;
    if (fabsf(d) < 0.07f && t - last < 24) continue;
    put(o, x - dz * lat, z + dx * lat, KXWK_WALK, -1); q0 = q; last = t;
  }
  strip_pt(o->w, e, s1, lat, &x, &z); put(o, x, z, KXWK_WALK, -1);
}
static void corner_leg(Out *o, int c, int rev) { KxrPt q[24]; int n = kxr_corner(o->w->r, c, 0.55f + 0.2f * (rev ? 0 : 1) * o->keep, q); for (int i = 1; i + 1 < n; i++) { const KxrPt *p = &q[rev ? n - 1 - i : i]; put(o, p->x, p->z, KXWK_WALK, -1); } }
/* przejście przez ramię a: od jego prawej strony do lewej (rtl) albo odwrotnie */
static void cross_leg(Out *o, int a, int rtl) {
  const KxWalk *w = o->w; int e = EDGE(w, a), end = END(w, a); const KxwkEdge *E = &w->ed[e]; const KxrEdge *Q = &w->r->edge[e]; const KxrProf *p = &w->r->prof[Q->prof];
  float h = kxr_half(p) + (p->walk > 0 ? 0.42f : 0.25f), off = p->walk > 0 ? 0.55f + 0.6f * (rtl ? o->keep : 1 - o->keep) : 0.4f, s = end ? Q->len - Q->tb - off : Q->ta + off, x, z;
  int r = end ? -1 : 1; (void)E; /* strona odcinka, która jest prawą stroną ramienia */
  strip_pt(w, e, s, (rtl ? r : -r) * h, &x, &z); put(o, x, z, KXWK_WALK, -1);
  strip_pt(w, e, s, (rtl ? -r : r) * h, &x, &z); put(o, x, z, KXWK_CROSS, a);
}
int kxwk_route(KxWalk *w, const KxwkPos *a, const KxwkPos *b, float keep, KxwkPt *out, int max) {
  Out o = {w, out, 0, max, keep};
  if (a->e == b->e && a->side == b->side) { strip_leg(&o, a->e, a->side, a->s, b->s); return o.n; }
  float gx, gz; int c[2], cb[2]; kxwk_pt(w, b, 0.5f, &gx, &gz);
  const KxRoads *r = w->r; float la = r->edge[a->e].len, lb = r->edge[b->e].len, best = 1e9f; int hit = -1, he = 0, it = 0;
  if (!++w->gen) { memset(w->mark, 0, sizeof(unsigned) * (size_t)r->narm); w->gen = 1; }
  w->nheap = 0;
  ends(w, a->e, a->side, c); ends(w, b->e, b->side, cb);
  relax(w, c[0], a->s * w->ed[a->e].cost, -1, START, gx, gz); relax(w, c[1], (la - a->s) * w->ed[a->e].cost + 0.01f, -2, START, gx, gz);
  while (w->nheap && it++ < 1500) {
    float f; int v = pop(w, &f); if (f >= best) break;
    float g = w->g[v]; if (g + hdist(w, v, gx, gz) < f - 0.01f) continue;
    for (int k = 0; k < 2; k++) if (v == cb[k]) { float t = g + (k ? lb - b->s : b->s) * w->ed[b->e].cost; if (t < best) { best = t; hit = v; he = k; } }
    int a0 = v, a1 = w->next[v]; float q;
    int e0 = EDGE(w, a0), e1 = EDGE(w, a1);
    if (w->ed[e0].cost > 0) relax(w, w->prev[w->arm[!END(w, a0)][e0]], g + r->edge[e0].len * w->ed[e0].cost, v, ALONG0, gx, gz);
    if (w->ed[e1].cost > 0) relax(w, w->arm[!END(w, a1)][e1], g + r->edge[e1].len * w->ed[e1].cost, v, ALONG1, gx, gz);
    if (a0 != a1) {
      if ((q = over(w, a0)) > 0) relax(w, w->prev[a0], g + q, v, OVER0, gx, gz);
      if ((q = over(w, a1)) > 0) relax(w, a1, g + q, v, OVER1, gx, gz);
    }
  }
  if (hit < 0) return 0;
  /* odtworzenie drogi: narożniki od początku */
  short path[256]; int n = 0; for (int v = hit; v >= 0 && n < 256; v = w->from[v]) path[n++] = (short)v;
  int v = path[n - 1]; if (w->from[v] >= 0) return 0; /* dłuższa niż 256 skrzyżowań */
  int at = w->from[v] == -1 ? 0 : 1; /* który koniec odcinka startowego */
  float sc = at ? r->edge[a->e].len - r->edge[a->e].tb : r->edge[a->e].ta; int sd; /* po której stronie narożnika stoimy: 0 przy ramieniu v, 1 przy następnym */
  sd = at ? a->side < 0 ? 0 : 1 : a->side > 0 ? 0 : 1;
  for (int i = n - 1; i >= 0 && o.n < max; i--) {
    v = path[i]; int how = i ? w->how[path[i - 1]] : he ? 10 : 9, want;
    if (i) want = how == ALONG0 || how == OVER0 ? 0 : 1; else want = he ? b->side < 0 ? 0 : 1 : b->side > 0 ? 0 : 1;
    if (i == n - 1) { /* dojście do pierwszego narożnika; przy przejściu przez tę samą ulicę kończy się na pasach */
      float cut = want == sd && i && (how == OVER0 || how == OVER1) ? at ? -1.2f : 1.2f : 0, q = sc + cut;
      if (fabsf(a->s - q) > 0.5f) strip_leg(&o, a->e, a->side, a->s, q);
    }
    if (want != sd) corner_leg(&o, v, sd);
    if (!i) { strip_leg(&o, b->e, b->side, he ? r->edge[b->e].len - r->edge[b->e].tb : r->edge[b->e].ta, b->s); break; }
    int arm = want ? w->next[v] : v;
    if (how == OVER0 || how == OVER1) { cross_leg(&o, arm, !want); sd = !want; }
    else {
      int e = EDGE(w, arm), end = END(w, arm), side = (end ? -1 : 1) * (want ? -1 : 1); const KxrEdge *Q = &r->edge[e];
      sd = !want;
      int h2 = i > 1 ? w->how[path[i - 2]] : START; float cut = (h2 == OVER0 && sd == 0) || (h2 == OVER1 && sd == 1) ? 1.2f : 0; /* dalej przez tę samą ulicę: kończy od razu na pasach */
      strip_leg(&o, e, side, end ? Q->len - Q->tb : Q->ta, end ? Q->ta + cut : Q->len - Q->tb - cut);
    }
  }
  return o.n;
}
