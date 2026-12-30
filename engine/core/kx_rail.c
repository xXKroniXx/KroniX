/* KroniX Engine — kolej: patrz kx_rail.h */
#include "kx_rail.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define ST KXRL_STEP
#define BLOK 16.0f
#define ZMIANA 15.0f /* długość zmiany toru */
static float mini(float a, float b) { return a < b ? a : b; }
static float smo(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * t * (t * (t * 6 - 15) + 10); }

void kxrl_init(KxRail *R, const KxrlPar *p) { memset(R, 0, sizeof *R); R->par = *p; }
void kxrl_free(KxRail *R) {
  for (int i = 0; i < R->nax; i++) free(R->ax[i].p);
  for (int i = 0; i < R->nleg; i++) { free(R->leg[i].p); free(R->leg[i].v); free(R->leg[i].tt); free(R->leg[i].run); }
  free(R->ax); free(R->leg); free(R->t); free(R->own); free(R->conf); free(R->nconf); memset(R, 0, sizeof *R);
}
/* łamana -> punkty co ST z kierunkami; zwraca długość */
static KxrlPt *resample(const float (*q)[2], int m, int closed, int *n, float *len) {
  float *S = (float *)malloc(sizeof(float) * (size_t)(m + 1)); int e = closed ? m : m - 1; S[0] = 0;
  for (int i = 0; i < e; i++) S[i + 1] = S[i] + hypotf(q[(i + 1) % m][0] - q[i][0], q[(i + 1) % m][1] - q[i][1]);
  float L = S[e]; int c = (int)(L / ST + 0.5f); if (c < 2) c = 2; float d = L / c; int k = closed ? c : c + 1;
  KxrlPt *p = (KxrlPt *)calloc((size_t)k, sizeof *p);
  for (int i = 0, j = 0; i < k; i++) { float s = i * d; while (j < e - 1 && S[j + 1] < s) j++; float w = S[j + 1] - S[j], t = w > 1e-6f ? (s - S[j]) / w : 0; if (t > 1) t = 1; const float *a = q[j], *b = q[(j + 1) % m]; p[i].x = a[0] + (b[0] - a[0]) * t; p[i].z = a[1] + (b[1] - a[1]) * t; }
  for (int i = 0; i < k; i++) { int a = closed ? (i + k - 1) % k : i ? i - 1 : 0, b = closed ? (i + 1) % k : i < k - 1 ? i + 1 : i; float x = p[b].x - p[a].x, z = p[b].z - p[a].z, l = hypotf(x, z) + 1e-9f; p[i].dx = x / l; p[i].dz = z / l; }
  free(S); *n = k; *len = L; return p;
}
static void at(const KxrlPt *p, int n, int closed, float len, float s, KxrlPt *o) {
  float d = closed ? len / n : len / (n - 1);
  if (closed) { s = fmodf(s, len); if (s < 0) s += len; }
  float u = s / d; int i = (int)floorf(u);
  if (!closed) { if (i < 0) i = 0; if (i > n - 2) i = n - 2; }
  float t = u - i; int j = i + 1; if (closed) { i %= n; j %= n; }
  const KxrlPt *a = &p[i], *b = &p[j]; /* poza końcem toru biegnie dalej prosto */
  o->x = a->x + (b->x - a->x) * t; o->z = a->z + (b->z - a->z) * t; o->y = a->y + (b->y - a->y) * t;
  float w = t < 0 ? 0 : t > 1 ? 1 : t, x = a->dx + (b->dx - a->dx) * w, z = a->dz + (b->dz - a->dz) * w, l = hypotf(x, z) + 1e-9f; o->dx = x / l; o->dz = z / l;
}
void kxrl_at(const KxrlAxis *a, float s, KxrlPt *o) { at(a->p, a->n, a->closed, a->len, s, o); }
void kxrl_leg_at(const KxrlLeg *l, float s, KxrlPt *o) { at(l->p, l->n, l->closed, l->len, s, o); }
float kxrl_near(const KxrlAxis *a, float x, float z, float *lat) {
  int b = 0; float bd = 1e18f; for (int i = 0; i < a->n; i++) { float dx = x - a->p[i].x, dz = z - a->p[i].z, d = dx * dx + dz * dz; if (d < bd) { bd = d; b = i; } }
  const KxrlPt *p = &a->p[b]; float d = a->closed ? a->len / a->n : a->len / (a->n - 1); if (lat) *lat = -(x - p->x) * p->dz + (z - p->z) * p->dx;
  return b * d + (x - p->x) * p->dx + (z - p->z) * p->dz;
}
int kxrl_axis(KxRail *R, const float (*v)[2], int n, int closed, float rad, KxrlH h, void *ctx, float smooth) {
  float *r = (float *)malloc(sizeof(float) * (size_t)(n + 1)); if (!r) return -1;
  for (int i = 0; i < n; i++) r[i] = rad;
  int a = kxrl_axis_r(R, v, r, n, closed, h, ctx, smooth); free(r); return a;
}
int kxrl_axis_r(KxRail *R, const float (*v)[2], const float *rads, int n, int closed, KxrlH h, void *ctx, float smooth) {
  KxrlAxis *A = (KxrlAxis *)realloc(R->ax, sizeof *A * (size_t)(R->nax + 1)); if (!A) return -1;
  R->ax = A; A += R->nax; memset(A, 0, sizeof *A); A->closed = closed;
  float (*q)[2] = (float (*)[2])malloc(sizeof(float[2]) * (size_t)(n * 90 + 2)); int m = 0;
  for (int i = 0; i < n; i++) {
    if (!closed && (i == 0 || i == n - 1)) { q[m][0] = v[i][0]; q[m++][1] = v[i][1]; continue; }
    const float *a = v[(i + n - 1) % n], *b = v[i], *c = v[(i + 1) % n]; float ax = b[0] - a[0], az = b[1] - a[1], bx = c[0] - b[0], bz = c[1] - b[1], la = hypotf(ax, az), lb = hypotf(bx, bz);
    ax /= la; az /= la; bx /= lb; bz /= lb; float dot = ax * bx + az * bz, cr = ax * bz - az * bx, th = atan2f(cr, dot), T, rad = rads[i];
    float r = fabsf(th) < 0.12f ? rad * 6 : rad; T = r * tanf(fabsf(th) * 0.5f); T = mini(T, 0.48f * mini(la, lb)); if (T < 0.05f) { q[m][0] = b[0]; q[m++][1] = b[1]; continue; }
    r = T / tanf(fabsf(th) * 0.5f); float sg = th > 0 ? 1.0f : -1.0f, ox = b[0] - ax * T - az * r * sg, oz = b[1] - az * T + ax * r * sg, a0 = atan2f(b[1] - az * T - oz, b[0] - ax * T - ox); int k = (int)(fabsf(th) * r / 0.4f) + 2; if (k > 80) k = 80;
    for (int j = 0; j <= k; j++) { float g = a0 + th * j / k; q[m][0] = ox + cosf(g) * r; q[m++][1] = oz + sinf(g) * r; }
  }
  A->p = resample((const float (*)[2])q, m, closed, &A->n, &A->len); free(q);
  if (h) { /* tor nad najwyższym gruntem w pobliżu, bez uskoków */
    int N = A->n, w = (int)(smooth / ST); float *t = (float *)malloc(sizeof(float) * (size_t)N * 2), *g = t + N;
#define IX(k) (closed ? ((k) % N + N) % N : (k) < 0 ? 0 : (k) >= N ? N - 1 : (k))
    for (int i = 0; i < N; i++) t[i] = h(ctx, A->p[i].x, A->p[i].z);
    for (int i = 0; i < N; i++) { float b = -1e9f; for (int k = -w; k <= w; k++) { float y = t[IX(i + k)]; if (y > b) b = y; } g[i] = b; }
    for (int it = 0; it < 3; it++) { double s = 0; for (int k = -w; k <= w; k++) s += g[IX(k)]; for (int i = 0; i < N; i++) { t[i] = (float)(s / (2 * w + 1)); s += g[IX(i + w + 1)] - g[IX(i - w)]; } memcpy(g, t, sizeof(float) * (size_t)N); }
    for (int i = 0; i < N; i++) A->p[i].y = g[i];
#undef IX
    free(t);
  }
  return R->nax++;
}
int kxrl_leg(KxRail *R, int ax, float s0, float s1, float side, float cross) {
  KxrlLeg *l = (KxrlLeg *)realloc(R->leg, sizeof *l * (size_t)(R->nleg + 1)); if (!l) return -1;
  R->leg = l; l += R->nleg; memset(l, 0, sizeof *l); const KxrlAxis *A = &R->ax[ax]; l->axis = ax; l->a0 = s0; l->a1 = s1; l->next = -1; l->closed = A->closed && fabsf(fabsf(s1 - s0) - A->len) < 1;
  float D = fabsf(s1 - s0), dir = s1 > s0 ? 1.0f : -1.0f; int m = (int)(D / ST + 0.5f); float (*q)[2] = (float (*)[2])malloc(sizeof(float[2]) * (size_t)(m + 1));
  for (int i = 0; i <= m; i++) { float u = D * i / m, o = side; if (cross > 0) o = side * (2 * smo((u - cross) / ZMIANA) - 1); KxrlPt p; kxrl_at(A, s0 + dir * u, &p); q[i][0] = p.x - p.dz * dir * o; q[i][1] = p.z + p.dx * dir * o; }
  l->p = resample((const float (*)[2])q, l->closed ? m : m + 1, l->closed, &l->n, &l->len); free(q);
  float d = l->closed ? l->len / l->n : l->len / (l->n - 1), last = s0; /* wysokość z osi: idzie po niej razem z odcinkiem */
  for (int i = 0; i < l->n; i++) { KxrlPt p; float s = last; for (int k = 0; k < 6; k++) { kxrl_at(A, s, &p); s += ((l->p[i].x - p.x) * p.dx + (l->p[i].z - p.z) * p.dz); } kxrl_at(A, s, &p); l->p[i].y = p.y; last = s + dir * d; }
  /* dozwolona prędkość na łukach */
  l->v = (float *)malloc(sizeof(float) * (size_t)l->n); l->tt = (float *)calloc((size_t)l->n, sizeof(float));
  for (int i = 0; i < l->n; i++) { KxrlPt a, b; at(l->p, l->n, l->closed, l->len, i * d - 1.5f, &a); at(l->p, l->n, l->closed, l->len, i * d + 1.5f, &b); float g = fabsf(atan2f(a.dx * b.dz - a.dz * b.dx, a.dx * b.dx + a.dz * b.dz)); l->v[i] = g > 0.004f ? mini(R->par.vmax, sqrtf(R->par.alat * 3 / g)) : R->par.vmax; }
  return R->nleg++;
}
int kxrl_stop(KxRail *R, int leg, float s, int id, float dwell, int ncar) {
  KxrlLeg *l = &R->leg[leg]; if (l->nstop >= KXRL_STOPS) return -1;
  KxrlPt p; kxrl_at(&R->ax[l->axis], s, &p); KxrlAxis t = {l->p, l->n, l->closed, l->len}; float TL = ncar * R->par.car + (ncar - 1) * R->par.gap, f = kxrl_near(&t, p.x, p.z, NULL) + TL * 0.5f;
  if (l->closed) f = fmodf(f, l->len); else if (f > l->len) f = l->len;
  int k = l->nstop++; while (k > 0 && l->stop[k - 1].s > f) { l->stop[k] = l->stop[k - 1]; k--; }
  l->stop[k] = (KxrlStop){f, dwell, id}; return k;
}

/* ---------------------------------------------------------------- wspólne tory i przecięcia */
typedef struct { float x, z, dx, dz; int blk, next; } Pr;
static unsigned hk(int x, int z) { return ((unsigned)x * 73856093u ^ (unsigned)z * 19349663u) & 0xFFFF; }
static void conflict(KxRail *R, int a, int b) { for (int k = 0; k < R->nconf[a]; k++) if (R->conf[a][k] == b) return; if (R->nconf[a] < 8) R->conf[a][R->nconf[a]++] = b; }
void kxrl_finish(KxRail *R) {
  int tot = 0; for (int i = 0; i < R->nleg; i++) tot += R->leg[i].n;
  Pr *pr = (Pr *)malloc(sizeof(Pr) * (size_t)(tot + 1)); int *hd = (int *)malloc(sizeof(int) * 65536), n = 0; for (int i = 0; i < 65536; i++) hd[i] = -1;
  R->nblk = 0;
  for (int q = 0; q < R->nleg; q++) {
    KxrlLeg *l = &R->leg[q]; int cur = -1, cn = 0, *b = (int *)malloc(sizeof(int) * (size_t)l->n); float d = l->closed ? l->len / l->n : l->len / (l->n - 1); int n0 = n;
    for (int i = 0; i < l->n; i++) {
      const KxrlPt *p = &l->p[i]; int cx = (int)floorf(p->x), cz = (int)floorf(p->z), hit = -1; float bd = 0.36f;
      for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) for (int e = hd[hk(cx + k, cz + j)]; e >= 0; e = pr[e].next) {
        if (e >= n0) continue; /* w obrębie tej samej trasy tor się nie powtarza */
        float x = pr[e].x - p->x, z = pr[e].z - p->z, g = sqrtf(x * x + z * z); if (g < bd && fabsf(p->dx * pr[e].dx + p->dz * pr[e].dz) > 0.985f && fabsf(-x * p->dz + z * p->dx) < 0.16f) { bd = g; hit = pr[e].blk; }
      }
      if (hit >= 0) { b[i] = hit; cur = -1; }
      else { if (cur < 0 || cn * d > BLOK) { cur = R->nblk++; cn = 0; } cn++; b[i] = cur; }
      pr[n] = (Pr){p->x, p->z, p->dx, p->dz, b[i], -1}; n++;
    }
    for (int i = n0; i < n; i++) { unsigned h = hk((int)floorf(pr[i].x), (int)floorf(pr[i].z)); pr[i].next = hd[h]; hd[h] = i; }
    for (int i = 0; i < l->n; i++) if (!i || b[i] != b[i - 1]) l->nrun++;
    l->run = (KxrlRun *)malloc(sizeof(KxrlRun) * (size_t)l->nrun); int r = -1;
    for (int i = 0; i < l->n; i++) { if (!i || b[i] != b[i - 1]) { if (r >= 0) l->run[r].s1 = i * d; l->run[++r] = (KxrlRun){b[i], i * d, l->len}; } }
    free(b);
  }
  R->own = (int *)malloc(sizeof(int) * (size_t)(R->nblk + 1)); R->conf = malloc(sizeof *R->conf * (size_t)(R->nblk + 1)); R->nconf = (unsigned char *)calloc((size_t)R->nblk + 1, 1); for (int i = 0; i < R->nblk; i++) R->own[i] = -1;
  int w = (int)ceilf(R->par.clear);
  for (int i = 0; i < n; i++) { int cx = (int)floorf(pr[i].x), cz = (int)floorf(pr[i].z); for (int j = -w; j <= w; j++) for (int k = -w; k <= w; k++) for (int e = hd[hk(cx + k, cz + j)]; e >= 0; e = pr[e].next) {
    if (pr[e].blk == pr[i].blk) continue;
    float x = pr[e].x - pr[i].x, z = pr[e].z - pr[i].z; if (x * x + z * z > R->par.clear * R->par.clear) continue;
    float g = pr[i].dx * pr[e].dx + pr[i].dz * pr[e].dz, o = -x * pr[i].dz + z * pr[i].dx; if (fabsf(g) > 0.97f && fabsf(o) < 0.2f) continue; /* ten sam tor, następny odcinek */
    conflict(R, pr[i].blk, pr[e].blk);
  } }
  free(pr); free(hd);
  for (int q = 0; q < R->nleg; q++) { /* hamowanie przed łukami i czas przejazdu */
    KxrlLeg *l = &R->leg[q]; float d = l->closed ? l->len / l->n : l->len / (l->n - 1), *v = (float *)malloc(sizeof(float) * (size_t)l->n); int nc = R->par.ncar > 0 ? R->par.ncar : 3, T = (int)((nc * R->par.car + (nc - 1) * R->par.gap) / d);
    for (int i = 0; i < l->n; i++) { float m = l->v[i]; for (int k = 1; k <= T; k++) { int j = i - k; if (j < 0) { if (!l->closed) break; j += l->n; } if (l->v[j] < m) m = l->v[j]; } v[i] = m; } /* ogon składu też musi zjechać z łuku */
    for (int k = l->n * (l->closed ? 2 : 1) - 1; k >= 0; k--) { int i = k % l->n, j = i + 1; if (j == l->n) { if (!l->closed) continue; j = 0; } float m = sqrtf(v[j] * v[j] + 2 * R->par.brk * 0.8f * d); if (m < v[i]) v[i] = m; }
    float t = 0; int s = 0; for (int i = 0; i < l->n; i++) { t += d / (v[i] * 0.88f); while (s < l->nstop && l->stop[s].s <= i * d) { t += l->stop[s].dwell + 2.8f + 0.5f * v[i] * (1 / R->par.acc + 1 / R->par.brk); s++; } l->tt[i] = t; }
    free(l->v); l->v = v;
  }
}

/* ---------------------------------------------------------------- jazda */
static int busy(const KxRail *R, int b, int t) { if (R->own[b] >= 0 && R->own[b] != t) return 1; for (int k = 0; k < R->nconf[b]; k++) { int o = R->own[R->conf[b][k]]; if (o >= 0 && o != t) return 1; } return 0; }
static int run_at(const KxrlLeg *l, float s) { if (l->closed) { s = fmodf(s, l->len); if (s < 0) s += l->len; } int a = 0, b = l->nrun - 1; while (a < b) { int m = (a + b + 1) / 2; if (l->run[m].s0 <= s) a = m; else b = m - 1; } return a; }
/* rezerwuje tor przed składem; zwraca, ile wolno ujechać */
static float signal_(KxRail *R, int ti, int commit) {
  KxrlTrain *t = &R->t[ti]; const KxrlLeg *l = &R->leg[t->leg]; float look = t->v * t->v / (2 * R->par.brk) + t->v * 0.2f + 5, free_ = 1e9f, tail = t->s - t->len - 0.8f; int nh = 0, h[48];
  if (!l->closed && tail < 0) tail = 0;
  int a = run_at(l, tail), b = run_at(l, t->s), k = a;
#define HOLD(r) do { if (nh < 48) h[nh++] = l->run[r].blk; } while (0)
  for (;; k = (k + 1) % l->nrun) { if (busy(R, l->run[k].blk, ti) && !commit) return -1; HOLD(k); if (k == b) break; }
  float base = l->run[b].s1 - t->s; if (l->closed && base < 0) base += l->len;
  for (int g = b + 1, cnt = 0; cnt < l->nrun; ) {
    if (g >= l->nrun) { if (!l->closed) break; g = 0; }
    if (base > look) break;
    int e = g, n = 1, ok = 1; float D = base;
    if (R->nconf[l->run[g].blk] && R->own[l->run[g].blk] != ti) { /* rozjazd: razem z całym miejscem, na które skład z niego zjedzie */
      float past = 0; n = 0;
      for (;;) { const KxrlRun *r = &l->run[e]; if (busy(R, r->blk, ti)) { ok = 0; break; } n++; if (R->nconf[r->blk]) past = 0; else past += r->s1 - r->s0; if (past > t->len + 1.5f || n > 30) break; if (++e >= l->nrun) { if (!l->closed) break; e = 0; } }
    } else ok = !busy(R, l->run[g].blk, ti);
    if (!ok) { free_ = D - 1.0f; break; }
    for (int q = 0; q < n; q++, cnt++) { HOLD(g); R->own[l->run[g].blk] = ti; base += l->run[g].s1 - l->run[g].s0; if (++g >= l->nrun) { if (!l->closed) break; g = 0; } }
  }
#undef HOLD
  for (int i = 0; i < t->nheld; i++) { int in = 0; for (int j = 0; j < nh && !in; j++) in = h[j] == t->held[i]; if (!in && R->own[t->held[i]] == ti) R->own[t->held[i]] = -1; }
  for (int j = 0; j < nh; j++) R->own[h[j]] = ti;
  memcpy(t->held, h, sizeof(int) * (size_t)nh); t->nheld = nh; return free_ < 0 ? 0 : free_;
}
int kxrl_train(KxRail *R, int leg, float s, int ncar) {
  KxrlTrain *t = (KxrlTrain *)realloc(R->t, sizeof *t * (size_t)(R->nt + 1)); if (!t) return -1;
  R->t = t; t += R->nt; memset(t, 0, sizeof *t); t->leg = leg; t->ncar = ncar; t->at = -1; t->ahead = 1e9f; t->len = ncar * R->par.car + (ncar - 1) * R->par.gap; if (!R->leg[leg].closed && s < t->len) s = t->len; t->s = t->ps = s;
  R->nt++; if (signal_(R, R->nt - 1, 0) < 0) { R->nt--; return -1; }
  return R->nt - 1;
}
int kxrl_next(const KxRail *R, int ti) {
  const KxrlTrain *t = &R->t[ti]; const KxrlLeg *l = &R->leg[t->leg]; if (!l->nstop) return -1;
  for (int k = 0; k < l->nstop; k++) if (k != t->at && l->stop[k].s > t->s - 0.02f) return k;
  return l->closed ? (t->at == 0 && l->nstop > 1 ? 1 : 0) : -1;
}
static void step(KxRail *R, int ti, float dt) {
  KxrlTrain *t = &R->t[ti]; const KxrlLeg *l = &R->leg[t->leg]; t->ps = t->s;
  if (t->state != KXRL_RUN) {
    t->tm += dt; t->v = 0;
    switch (t->state) {
      case KXRL_OPENING: t->door = mini(1, t->door + dt / 1.1f); if (t->door >= 1) { t->state = KXRL_OPEN; t->tm = 0; } return;
      case KXRL_OPEN: if (t->tm > l->stop[t->at].dwell && !t->hold) { t->state = KXRL_CLOSING; t->tm = 0; } return;
      case KXRL_CLOSING: if (t->hold) { t->state = KXRL_OPENING; return; } t->door -= dt / 1.4f; if (t->door <= 0) { t->door = 0; t->state = KXRL_READY; t->tm = 0; } return;
      default:
        if (t->tm < 0.9f) return;
        if (!l->closed && t->at == l->nstop - 1 && l->next >= 0) { t->leg = l->next; t->rev = !t->rev; t->s = t->ps = t->len; t->at = -1; l = &R->leg[t->leg]; }
        t->state = KXRL_RUN; t->idle = 0; break;
    }
  }
  float wolne = signal_(R, ti, 1), d = l->closed ? l->len / l->n : l->len / (l->n - 1); int k = kxrl_next(R, ti), stop = -1;
  float D = wolne; if (k >= 0) { float e = l->stop[k].s - t->s; if (l->closed && e < -0.02f) e += l->len; if (e <= D) { D = e; stop = k; } } else if (!l->closed) D = mini(D, l->len - t->s);
  int gra = t->ahead < D; if (gra) { D = t->ahead > 0 ? t->ahead : 0; stop = -1; }
  if (D <= 0.025f && t->v < 0.6f) {
    t->v = 0; if (stop >= 0) { t->s = l->stop[stop].s; t->at = stop; t->state = KXRL_OPENING; t->tm = 0; t->idle = 0; } else t->idle += dt;
    return;
  }
  int i = (int)(t->s / d); if (i < 0) i = 0; if (i >= l->n) i = l->n - 1;
  float lim = mini(l->v[i], sqrtf(2 * R->par.brk * (D > 0 ? D : 0)) + 0.03f), up = t->v + R->par.acc * dt * (t->v < 1 ? 0.4f + 0.6f * t->v : 1);
  if (gra && lim < t->v - R->par.brk * 3 * dt) lim = t->v - R->par.brk * 3 * dt; /* ktoś wszedł przed wóz: hamuje nagle, ale nie staje w miejscu */
  t->v = up < lim ? up : lim; float m = t->v * dt; if (m > D && !gra) m = D > 0 ? D : 0;
  t->s += m; if (t->at >= 0 && (t->s > l->stop[t->at].s + 3 || t->s < l->stop[t->at].s)) t->at = -1;
  if (t->v < 0.05f) t->idle += dt; else t->idle = 0;
  if (l->closed && t->s >= l->len) { t->s -= l->len; t->ps -= l->len; }
}
void kxrl_step(KxRail *R, float dt) { for (int i = 0; i < R->nt; i++) step(R, i, dt); }
void kxrl_car(const KxRail *R, int ti, int c, float al, KxrlPose *o) {
  const KxrlTrain *t = &R->t[ti]; const KxrlLeg *l = &R->leg[t->leg]; int i = t->rev ? t->ncar - 1 - c : c;
  float s = t->ps + (t->s - t->ps) * al - i * (R->par.car + R->par.gap) - R->par.car * 0.5f; KxrlPt a, b; kxrl_leg_at(l, s + R->par.bogie * 0.5f, &a); kxrl_leg_at(l, s - R->par.bogie * 0.5f, &b);
  float dx = a.x - b.x, dz = a.z - b.z, L = hypotf(dx, dz) + 1e-6f, g = t->rev ? -1.0f : 1.0f;
  *o = (KxrlPose){(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f, atan2f(-dz * g, dx * g), (a.y - b.y) / L * g};
}
static float when(const KxrlLeg *l, float s) { int i = (int)(s / l->len * l->n); return l->tt[i < 0 ? 0 : i >= l->n ? l->n - 1 : i]; }
float kxrl_eta(const KxRail *R, int leg, int stop, int *train) {
  const KxrlLeg *l = &R->leg[leg]; float best = -1, S = l->stop[stop].s, T = l->tt[l->n - 1]; if (train) *train = -1;
  for (int i = 0; i < R->nt; i++) {
    const KxrlTrain *t = &R->t[i]; float e;
    if (t->leg == leg && t->at == stop && (t->state == KXRL_OPENING || t->state == KXRL_OPEN)) e = 0;
    else if (t->leg == leg) { e = when(l, S - 0.6f) - when(l, t->s); if (t->s > S - 0.1f) { if (!l->closed) continue; e += T; } }
    else if (R->leg[t->leg].next == leg) { const KxrlLeg *p = &R->leg[t->leg]; e = p->tt[p->n - 1] - when(p, t->s) + when(l, S - 0.6f) - when(l, t->len); }
    else continue;
    if (e < 1 && !(t->at == stop && t->leg == leg)) e = 1; /* jedzie, ale już hamuje */
    if (best < 0 || e < best) { best = e; if (train) *train = i; }
  }
  return best;
}
