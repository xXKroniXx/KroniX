/* KroniX Engine — poziomy nad ziemią: patrz kx_level.h */
#include "kx_level.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float cx, cz, hx, hz, c, s, y0, y1; int tag, tnext, fnext; short frame; unsigned char wall, on; } Sh;
typedef struct { int sh, next; } Nd;
typedef struct { float x, y, z, yaw, c, s, sl; } Po;
typedef struct { Po p, q; float r; int first; } Fr;
struct KxLevel { float cell; int gw, gh, *head; Nd *nd; int nnd, cnd, fnd; Sh *sh; int nsh, csh, fsh, live; Fr *fr; int nfr; float fmin; };

KxLevel *kxlv_create(float w, float h, float cell) {
  KxLevel *L = (KxLevel *)calloc(1, sizeof *L); if (!L) return NULL;
  L->cell = cell; L->gw = (int)(w / cell) + 1; L->gh = (int)(h / cell) + 1; L->head = (int *)malloc(sizeof(int) * (size_t)(L->gw * L->gh));
  for (int i = 0; i < L->gw * L->gh; i++) L->head[i] = -1;
  L->fnd = L->fsh = -1; L->fmin = 1e9f; L->fr = (Fr *)calloc(1, sizeof(Fr)); L->nfr = 1; return L;
}
void kxlv_free(KxLevel *L) { if (!L) return; free(L->head); free(L->nd); free(L->sh); free(L->fr); free(L); }
static Po po(float x, float y, float z, float yaw, float sl) { Po p = {x, y, z, yaw, cosf(yaw), sinf(yaw), sl}; return p; }
int kxlv_frame(KxLevel *L, float r) {
  Fr *f = (Fr *)realloc(L->fr, sizeof(Fr) * (size_t)(L->nfr + 1)); if (!f) return 0;
  L->fr = f; f += L->nfr; f->p = f->q = po(0, -1000, 0, 0, 0); f->r = r; f->first = -1; return L->nfr++;
}
static void fmin_(KxLevel *L) { L->fmin = 1e9f; for (int i = 1; i < L->nfr; i++) if (L->fr[i].p.y > -900 && L->fr[i].p.y < L->fmin) L->fmin = L->fr[i].p.y; }
void kxlv_pose(KxLevel *L, int f, float x, float y, float z, float yaw, float sl) { Fr *F = &L->fr[f]; F->q = F->p; F->p = po(x, y, z, yaw, sl); if (F->q.y < -900) F->q = F->p; if (y < L->fmin) L->fmin = y; }
void kxlv_jump(KxLevel *L, int f, float x, float y, float z, float yaw, float sl) { L->fr[f].q = L->fr[f].p = po(x, y, z, yaw, sl); fmin_(L); }

static void range(const KxLevel *L, const Sh *q, int o[4]) {
  float ex = q->hx * fabsf(q->c) + q->hz * fabsf(q->s), ez = q->hx * fabsf(q->s) + q->hz * fabsf(q->c);
  o[0] = (int)floorf((q->cx - ex) / L->cell); o[1] = (int)floorf((q->cz - ez) / L->cell); o[2] = (int)floorf((q->cx + ex) / L->cell); o[3] = (int)floorf((q->cz + ez) / L->cell);
  for (int k = 0; k < 4; k++) { int m = (k & 1 ? L->gh : L->gw) - 1; if (o[k] < 0) o[k] = 0; if (o[k] > m) o[k] = m; }
}
static int add(KxLevel *L, int frame, int tag, float cx, float cz, float hx, float hz, float yaw, float y0, float y1, int wall) {
  int i = L->fsh; L->live++;
  if (i >= 0) L->fsh = L->sh[i].tnext;
  else {
    if (L->nsh == L->csh) { int c = L->csh ? L->csh * 2 : 256; Sh *n = (Sh *)realloc(L->sh, sizeof(Sh) * (size_t)c); if (!n) return -1; L->sh = n; L->csh = c; }
    i = L->nsh++;
  }
  Sh *q = &L->sh[i]; *q = (Sh){cx, cz, hx, hz, cosf(yaw), sinf(yaw), y0, y1, tag, -1, -1, (short)frame, (unsigned char)wall, 1};
  if (frame) { q->fnext = L->fr[frame].first; L->fr[frame].first = i; return i; }
  int r[4]; range(L, q, r);
  for (int b = r[1]; b <= r[3]; b++) for (int a = r[0]; a <= r[2]; a++) {
    int n = L->fnd;
    if (n >= 0) L->fnd = L->nd[n].next;
    else {
      if (L->nnd == L->cnd) { int c = L->cnd ? L->cnd * 2 : 512; Nd *m = (Nd *)realloc(L->nd, sizeof(Nd) * (size_t)c); if (!m) return i; L->nd = m; L->cnd = c; }
      n = L->nnd++;
    }
    int *h = &L->head[b * L->gw + a]; L->nd[n].sh = i; L->nd[n].next = *h; *h = n;
  }
  return i;
}
int kxlv_floor(KxLevel *L, int f, int tag, float cx, float cz, float hx, float hz, float yaw, float y0, float y1) { return add(L, f, tag, cx, cz, hx, hz, yaw, y0, y1, 0); }
int kxlv_wall(KxLevel *L, int f, int tag, float cx, float cz, float hx, float hz, float yaw, float y0, float y1) { return add(L, f, tag, cx, cz, hx, hz, yaw, y0, y1, 1); }
void kxlv_enable(KxLevel *L, int id, int on) { if (id >= 0 && id < L->nsh) L->sh[id].on = on != 0; }
void kxlv_drop(KxLevel *L, int tag) {
  if (!tag) return;
  for (int i = 0; i < L->nsh; i++) {
    Sh *q = &L->sh[i]; if (q->tag != tag || q->frame < 0) continue;
    if (q->frame) { int *p = &L->fr[q->frame].first; while (*p >= 0 && *p != i) p = &L->sh[*p].fnext; if (*p == i) *p = q->fnext; }
    else { int r[4]; range(L, q, r); for (int b = r[1]; b <= r[3]; b++) for (int a = r[0]; a <= r[2]; a++) { int *p = &L->head[b * L->gw + a]; while (*p >= 0) { int n = *p; if (L->nd[n].sh == i) { *p = L->nd[n].next; L->nd[n].next = L->fnd; L->fnd = n; } else p = &L->nd[n].next; } } }
    q->frame = -1; q->on = 0; q->tag = 0; q->tnext = L->fsh; L->fsh = i; L->live--;
  }
}
int kxlv_count(const KxLevel *L) { return L->live; } /* pytają o to koła aut i kule setki razy na klatkę, więc bez liczenia od nowa */

static void toloc(const Po *p, float x, float y, float z, float o[3]) { float dx = x - p->x, dz = z - p->z; o[0] = dx * p->c - dz * p->s; o[2] = dx * p->s + dz * p->c; o[1] = y - p->y - p->sl * o[0]; }
static void towld(const Po *p, float x, float y, float z, float o[3]) { o[0] = p->x + x * p->c + z * p->s; o[2] = p->z - x * p->s + z * p->c; o[1] = p->y + p->sl * x + y; }
void kxlv_local(const KxLevel *L, int f, float x, float y, float z, float o[3]) { toloc(&L->fr[f].p, x, y, z, o); }
void kxlv_world(const KxLevel *L, int f, float x, float y, float z, float o[3]) { towld(&L->fr[f].p, x, y, z, o); }
int kxlv_carry(const KxLevel *L, int f, float *x, float *y, float *z, float *yaw) {
  if (f < 1 || f >= L->nfr) return 0;
  if (!memcmp(&L->fr[f].p, &L->fr[f].q, sizeof L->fr[f].p)) return 1; /* stoi: bez przeliczania, które przez zaokrąglenia powoli przesuwałoby pasażera */
  const Fr *F = &L->fr[f]; float o[3], w[3]; toloc(&F->q, *x, *y, *z, o); towld(&F->p, o[0], o[1], o[2], w); *x = w[0]; *y = w[1]; *z = w[2];
  if (yaw) { float d = F->p.yaw - F->q.yaw; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; *yaw += d; }
  return 1;
}

static void flo(const Sh *q, int i, int f, float x, float y, float z, float up, float add_, KxlvHit *h) {
  if (q->wall || !q->on) return;
  float dx = x - q->cx, dz = z - q->cz, a = dx * q->c - dz * q->s; if (fabsf(a) > q->hx) return;
  if (fabsf(dx * q->s + dz * q->c) > q->hz) return;
  float g = q->y0 + (q->y1 - q->y0) * (a + q->hx) / (2 * q->hx); if (g > y + up || g + add_ <= h->y) return;
  h->y = g + add_; h->frame = f; h->id = i;
}
int kxlv_ground(const KxLevel *L, float x, float y, float z, float up, KxlvHit *h) {
  h->y = -1e9f; h->frame = 0; h->id = -1; if (!L) return 0;
  int a = (int)floorf(x / L->cell), b = (int)floorf(z / L->cell); if (a < 0 || b < 0 || a >= L->gw || b >= L->gh) return 0;
  for (int n = L->head[b * L->gw + a]; n >= 0; n = L->nd[n].next) flo(&L->sh[L->nd[n].sh], L->nd[n].sh, 0, x, y, z, up, 0, h);
  if (y + up + 1.5f > L->fmin) for (int f = 1; f < L->nfr; f++) {
    const Fr *F = &L->fr[f]; float dx = x - F->p.x, dz = z - F->p.z; if (dx * dx + dz * dz > F->r * F->r) continue;
    float o[3]; toloc(&F->p, x, y, z, o); for (int i = F->first; i >= 0; i = L->sh[i].fnext) flo(&L->sh[i], i, f, o[0], o[1], o[2], up, y - o[1], h);
  }
  return h->id >= 0;
}
static int wal(const Sh *q, float *x, float *z, float y0, float y1, float r) {
  if (!q->wall || !q->on || q->y0 >= y1 || q->y1 <= y0) return 0;
  float dx = *x - q->cx, dz = *z - q->cz, a = dx * q->c - dz * q->s, b = dx * q->s + dz * q->c; if (fabsf(a) > q->hx + r || fabsf(b) > q->hz + r) return 0;
  float na = a, nb = b;
  if (fabsf(a) < q->hx && fabsf(b) < q->hz) { if (q->hx - fabsf(a) < q->hz - fabsf(b)) na = a < 0 ? -q->hx - r : q->hx + r; else nb = b < 0 ? -q->hz - r : q->hz + r; }
  else {
    float ca = a < -q->hx ? -q->hx : a > q->hx ? q->hx : a, cb = b < -q->hz ? -q->hz : b > q->hz ? q->hz : b, ea = a - ca, eb = b - cb, d = sqrtf(ea * ea + eb * eb);
    if (d >= r || d < 1e-6f) return 0;
    na = ca + ea / d * r; nb = cb + eb / d * r;
  }
  *x = q->cx + na * q->c + nb * q->s; *z = q->cz - na * q->s + nb * q->c; return 1;
}
int kxlv_resolve(const KxLevel *L, float *x, float *z, float y0, float y1, float r) {
  if (!L) return 0;
  int any = 0;
  for (int it = 0; it < 3; it++) {
    int hit = 0, a0 = (int)floorf((*x - r) / L->cell), a1 = (int)floorf((*x + r) / L->cell), b0 = (int)floorf((*z - r) / L->cell), b1 = (int)floorf((*z + r) / L->cell);
    for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) { if (a < 0 || b < 0 || a >= L->gw || b >= L->gh) continue; for (int n = L->head[b * L->gw + a]; n >= 0; n = L->nd[n].next) hit |= wal(&L->sh[L->nd[n].sh], x, z, y0, y1, r); }
    if (y1 > L->fmin - 1) for (int f = 1; f < L->nfr; f++) {
      const Fr *F = &L->fr[f]; float dx = *x - F->p.x, dz = *z - F->p.z, R = F->r + r; if (dx * dx + dz * dz > R * R) continue;
      float o[3], w[3]; toloc(&F->p, *x, y0, *z, o); int h = 0; for (int i = F->first; i >= 0; i = L->sh[i].fnext) h |= wal(&L->sh[i], &o[0], &o[2], o[1], o[1] + y1 - y0, r);
      if (h) { towld(&F->p, o[0], 0, o[2], w); *x = w[0]; *z = w[2]; hit = 1; }
    }
    if (!hit) break;
    any = 1;
  }
  return any;
}
/* odcinek i prostopadłościan (podłoga: płyta o grubości 0,12 pod powierzchnią) */
static float cut(const Sh *q, const float a[3], const float b[3], float best) {
  if (!q->on) return best;
  float A[3] = {a[0] - q->cx, 0, a[2] - q->cz}, B[3] = {b[0] - q->cx, 0, b[2] - q->cz}, p[3] = {A[0] * q->c - A[2] * q->s, a[1], A[0] * q->s + A[2] * q->c}, e[3] = {B[0] * q->c - B[2] * q->s, b[1], B[0] * q->s + B[2] * q->c};
  float lo[3] = {-q->hx, q->y0, -q->hz}, hi[3] = {q->hx, q->y1, q->hz};
  if (!q->wall) { float k = (q->y1 - q->y0) / (2 * q->hx); p[1] -= q->y0 + k * (p[0] + q->hx); e[1] -= q->y0 + k * (e[0] + q->hx); lo[1] = -0.12f; hi[1] = 0; }
  float t0 = 0, t1 = best;
  for (int k = 0; k < 3; k++) { float d = e[k] - p[k]; if (fabsf(d) < 1e-7f) { if (p[k] < lo[k] || p[k] > hi[k]) return best; continue; } float u = (lo[k] - p[k]) / d, v = (hi[k] - p[k]) / d; if (u > v) { float m = u; u = v; v = m; } if (u > t0) t0 = u; if (v < t1) t1 = v; if (t0 > t1) return best; }
  return t0;
}
int kxlv_ray(const KxLevel *L, const float a[3], const float b[3], float *t) {
  float best = 1; if (!L) return 0;
  float x0 = fminf(a[0], b[0]), x1 = fmaxf(a[0], b[0]), z0 = fminf(a[2], b[2]), z1 = fmaxf(a[2], b[2]);
  for (int j = (int)floorf(z0 / L->cell); j <= (int)floorf(z1 / L->cell); j++) for (int i = (int)floorf(x0 / L->cell); i <= (int)floorf(x1 / L->cell); i++) {
    if (i < 0 || j < 0 || i >= L->gw || j >= L->gh) continue;
    for (int n = L->head[j * L->gw + i]; n >= 0; n = L->nd[n].next) best = cut(&L->sh[L->nd[n].sh], a, b, best);
  }
  for (int f = 1; f < L->nfr; f++) {
    const Fr *F = &L->fr[f]; if (F->p.x + F->r < x0 || F->p.x - F->r > x1 || F->p.z + F->r < z0 || F->p.z - F->r > z1) continue;
    float p[3], q[3]; toloc(&F->p, a[0], a[1], a[2], p); toloc(&F->p, b[0], b[1], b[2], q); for (int i = F->first; i >= 0; i = L->sh[i].fnext) best = cut(&L->sh[i], p, q, best);
  }
  if (t) *t = best;
  return best < 1;
}
