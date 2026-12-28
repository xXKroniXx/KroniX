#include "kx_skel.h"
#include "kx_anim.h"
#include "kx_board.h"
#include <math.h>
#include <string.h>
#define D(x) ((x) * 0.01745329252f)
#define F4(a, b, c, d) D(a), D(b), D(c), D(d)
const float KXSK_LO[KXSK_ANG] = {D(-25), D(-35), D(-35), D(-8), D(-12), F4(-14, -22, 0, -6), F4(-14, -22, 0, -6), F4(-14, -22, 0, -6), F4(-14, -22, 0, -6)};
const float KXSK_HI[KXSK_ANG] = {D(45), D(40), D(40), D(55), D(78), F4(14, 90, 108, 78), F4(14, 90, 108, 78), F4(14, 90, 108, 78), F4(14, 90, 108, 78)};
const float KXSK_RELAX[KXSK_ANG] = {0, 0, 0, D(-4), D(14), F4(0, 20, 33, 20), F4(0, 28, 34, 22), F4(0, 33, 36, 25), F4(0, 34, 40, 21)};
const float KXSK_OPEN[KXSK_ANG] = {D(-6), D(-26), D(-10), D(4), D(8), F4(5, 4, 8, 5), F4(1, 6, 9, 5), F4(-2, 8, 11, 6), F4(-7, 9, 13, 6)};
const float KXSK_FLAT[KXSK_ANG] = {0, D(-10), 0, D(2), D(8), F4(2, 8, 13, 7), F4(0, 9, 14, 7), F4(-1, 11, 15, 8), F4(-3, 12, 17, 8)};
const float KXSK_FIST[KXSK_ANG] = {D(20), D(-35), D(-35), D(30), D(56), F4(0, 74, 100, 60), F4(0, 78, 102, 62), F4(0, 80, 102, 62), F4(0, 80, 98, 58)};
const float KXSK_PINCH[KXSK_ANG] = {D(20), D(-16), D(-30), D(14), D(22), F4(0, 46, 40, 20), F4(0, 50, 44, 22), F4(0, 54, 50, 26), F4(0, 56, 54, 28)};
const float KXSK_CRADLE[KXSK_ANG] = {D(-4), D(-12), D(-10), D(8), D(14), F4(3, 24, 34, 18), F4(0, 27, 36, 19), F4(-2, 29, 38, 20), F4(-4, 30, 40, 20)};
static const float THUMB_SHUT[5] = {D(28), D(-20), D(-35), D(48), D(62)};

static inline V3 V(const float *p) { return v3(p[0], p[1], p[2]); }
static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static void aq(V3 ax, float a, float *q) { float s = sinf(a * 0.5f); q[0] = ax.x * s; q[1] = ax.y * s; q[2] = ax.z * s; q[3] = cosf(a * 0.5f); }
static float soft(float x, float lim, float room) { /* do lim bez zmian, dalej coraz wolniej, najwyżej lim + room */
  float a = fabsf(x); return a <= lim ? x : copysignf(lim + room * tanhf((a - lim) / room), x);
}

void kxsk_rom(float *a) {
  for (int i = 0; i < KXSK_ANG; i++) a[i] = cl(a[i], KXSK_LO[i], KXSK_HI[i]);
  for (int f = 2; f <= 5; f++) { float *q = a + KXSK_FINGER(f), k = q[1] / KXSK_HI[KXSK_FINGER(f) + 1], m = KXSK_HI[KXSK_FINGER(f)] * (1 - 0.75f * cl(k, 0, 1)); q[0] = cl(q[0], -m, m); } /* więzadła boczne napinają się przy zgięciu */
}
void kxsk_mix(float *a, const float *to, float w) { for (int i = 0; i < KXSK_ANG; i++) a[i] += (to[i] - a[i]) * w; }
void kxsk_follow(float *cur, const float *to, float dt, float rate) { kxsk_mix(cur, to, dt > 0 ? 1 - expf(-dt * rate) : 0); }
void kxsk_pose(const KxHandRig *g, const float *ang, KxHandPose *h) {
  float a[KXSK_ANG], p[4], q[4], r[4]; memcpy(a, ang, sizeof a); kxsk_rom(a);
  for (int i = 0; i < KXSK_ANG; i++) a[i] -= g->rest[i];
  V3 d = v3norm(v3sub(V(g->tail[2]), V(g->piv[2]))), ab = v3add(v3mul(V(g->pad), a[1]), v3mul(d, a[2])); float l = v3len(ab); /* nasada kciuka: siodło */
  aq(l > 1e-6f ? v3mul(ab, 1 / l) : d, l, p); aq(V(g->flex[2]), a[0], q); kxq_mul(p, q, h->q[2]);
  aq(V(g->flex[3]), a[3], h->q[3]); aq(V(g->flex[4]), a[4], h->q[4]);
  for (int f = 2; f <= 5; f++) {
    const float *c = a + KXSK_FINGER(f); int b = 2 + (f - 1) * 3;
    aq(V(g->pn), c[0], p); aq(V(g->flex[b]), c[1], r); kxq_mul(p, r, h->q[b]); aq(V(g->flex[b + 1]), c[2], h->q[b + 1]); aq(V(g->flex[b + 2]), c[3], h->q[b + 2]);
  }
}
static float hinge(const float *q, V3 ax) { return 2 * atan2f(q[0] * ax.x + q[1] * ax.y + q[2] * ax.z, q[3]); }
static float wrap_(float a) { return a > 3.14159265f ? a - 6.2831853f : a < -3.14159265f ? a + 6.2831853f : a; }
void kxsk_angles(const KxHandRig *g, const KxHandPose *h, float *a) {
  V3 d = v3norm(v3sub(V(g->tail[2]), V(g->piv[2]))); a[0] = wrap_(hinge(h->q[2], V(g->flex[2]))); a[1] = wrap_(hinge(h->q[2], V(g->pad))); a[2] = wrap_(hinge(h->q[2], d));
  a[3] = wrap_(hinge(h->q[3], V(g->flex[3]))); a[4] = wrap_(hinge(h->q[4], V(g->flex[4])));
  for (int f = 2; f <= 5; f++) {
    float *c = a + KXSK_FINGER(f); int b = 2 + (f - 1) * 3; const float *q = h->q[b];
    /* q = odwiedzenie wokół pn, potem zgięcie wokół osi palca: osie są prawie prostopadłe */
    V3 pn = V(g->pn), fx = V(g->flex[b]); float k = v3dot(pn, fx), u = q[0] * pn.x + q[1] * pn.y + q[2] * pn.z, v = q[0] * fx.x + q[1] * fx.y + q[2] * fx.z, dt = 1 - k * k;
    c[0] = wrap_(2 * atan2f((u - k * v) / dt, q[3])); c[1] = wrap_(2 * atan2f((v - k * u) / dt, q[3])); c[2] = wrap_(hinge(h->q[b + 1], V(g->flex[b + 1]))); c[3] = wrap_(hinge(h->q[b + 2], V(g->flex[b + 2])));
  }
  for (int i = 0; i < KXSK_ANG; i++) a[i] += g->rest[i];
}

/* ---------------------------------------------------------------- nadgarstek */
void kxsk_wrist_get(const KxHandRig *g, V3 d, float *bend, float *dev) {
  float x = -v3dot(d, V(g->ax)), n = v3dot(d, V(g->pn)), c = v3dot(d, V(g->ac)); /* d ku łokciowi: dłoń zgięta ku wnętrzu ma łokieć po stronie wnętrza */
  *bend = atan2f(n, x); *dev = atan2f(c, sqrtf(x * x + n * n));
}
V3 kxsk_wrist_dir(const KxHandRig *g, float bend, float dev) {
  float c = cosf(dev); return v3add(v3add(v3mul(V(g->ax), -cosf(bend) * c), v3mul(V(g->pn), sinf(bend) * c)), v3mul(V(g->ac), sinf(dev)));
}
float kxsk_wrist_strain(float bend, float dev) { float x = bend / (bend > 0 ? D(72) : D(62)), y = dev / (dev > 0 ? D(20) : D(34)); return sqrtf(x * x + y * y); }
float kxsk_wrist_limit(const KxHandRig *g, V3 *d) {
  float b, v; kxsk_wrist_get(g, *d, &b, &v); float e = kxsk_wrist_strain(b, v); if (e <= 0.72f) return e;
  float k = (0.72f + 0.28f * tanhf((e - 0.72f) / 0.28f)) / e; *d = kxsk_wrist_dir(g, b * k, v * k); return e;
}

/* ---------------------------------------------------------------- bryły i chwyt */
float kxsk_dist(const KxShape *s, int n, V3 p) {
  float best = 1e9f;
  for (int i = 0; i < n; i++, s++) {
    V3 q = v3sub(p, s->a); float d;
    if (s->kind == KXSK_CAPSULE) { V3 u = v3sub(s->b, s->a); float l = v3dot(u, u), t = l > 0 ? cl(v3dot(q, u) / l, 0, 1) : 0; d = v3len(v3sub(q, v3mul(u, t))) - s->r; }
    else if (s->kind == KXSK_RING) { float h = v3dot(q, s->b), r = v3len(v3sub(q, v3mul(s->b, h))) - s->r; d = sqrtf(h * h + r * r) - s->r2; }
    else {
      float x = fabsf(v3dot(q, s->x)) - s->b.x + s->r, y = fabsf(v3dot(q, s->y)) - s->b.y + s->r, z = fabsf(v3dot(q, s->z)) - s->b.z + s->r, ox = fmaxf(x, 0), oy = fmaxf(y, 0), oz = fmaxf(z, 0);
      d = sqrtf(ox * ox + oy * oy + oz * oz) + fminf(fmaxf(x, fmaxf(y, z)), 0) - s->r;
    }
    if (d < best) best = d;
  }
  return best;
}
/* paliczki palca f jako odcinki; out[k] = najmniejszy odstęp skóry paliczka k od brył */
static void gaps(const KxHandRig *g, const KxHandPose *h, int f, const KxShape *s, int n, float *out) {
  float R[4] = {0, 0, 0, 1}; V3 at = V(g->piv[2 + (f - 1) * 3]);
  for (int k = 0; k < 3; k++) {
    int b = 2 + (f - 1) * 3 + k; float q[4]; kxq_mul(R, h->q[b], q); memcpy(R, q, sizeof q);
    V3 e = v3add(at, kxq_rot(R, v3sub(k < 2 ? V(g->piv[b + 1]) : V(g->tail[b]), V(g->piv[b])))); float m = 1e9f;
    static const float T[3][3] = {{0.45f, 0.72f, 1.0f}, {0.2f, 0.6f, 1.0f}, {0.2f, 0.55f, 0.88f}};
    for (int i = 0; i < 3; i++) m = fminf(m, kxsk_dist(s, n, v3add(v3mul(at, 1 - T[k][i]), v3mul(e, T[k][i]))));
    out[k] = m - g->rad[b]; at = e;
  }
}
int kxsk_grasp(const KxHandRig *g, const KxShape *s, int n, const float *open, const float *shut, int mask, float *a) {
  const float eps = g->rad[5] * 0.06f; int hit = 0; KxHandPose h; memset(&h, 0, sizeof h); float d[3]; if (!mask) mask = 62;
  float o[KXSK_ANG], c[KXSK_ANG]; memcpy(o, open, sizeof o); memcpy(c, shut, sizeof c); kxsk_rom(o); kxsk_rom(c); memcpy(a, o, sizeof o);
  for (int f = 2; f <= 5; f++) {
    int i = KXSK_FINGER(f); float *q = a + i; if (!(mask >> f & 1)) { memcpy(q, c + i, 16); continue; }
    q[0] = (o[i] + c[i]) * 0.5f;
    for (int k = 0; k < 14; k++) { kxsk_pose(g, a, &h); gaps(g, &h, f, s, n, d); if (fminf(d[0], fminf(d[1], d[2])) >= -eps) break; q[1] = fmaxf(q[1] - D(3), KXSK_LO[i + 1]); } /* za ciasno: palec najpierw się odgina */
    for (int pass = 0; pass < 2; pass++) for (int fr = 0, guard = 0; fr < 3 && guard < 80; guard++) {
      float st = pass ? D(0.8f) : D(4), keep[4]; memcpy(keep, q, sizeof keep);
      for (int k = fr; k < 3; k++) { float to = c[i + 1 + k], w = (k == 1 ? 1.15f : k == 2 ? 0.7f : 1) * st; q[1 + k] = q[1 + k] < to ? fminf(q[1 + k] + w, to) : fmaxf(q[1 + k] - w, to); }
      if (!memcmp(keep, q, sizeof keep)) break;
      kxsk_pose(g, a, &h); gaps(g, &h, f, s, n, d);
      int t = d[2] < -eps ? 3 : d[1] < -eps ? 2 : d[0] < -eps ? 1 : 0;
      if (t) { memcpy(q, keep, sizeof keep); fr = t > fr ? t : fr + 1; hit |= 1 << f; }
    }
  }
  if (mask & 2) { /* kciuk: nasada ustawia go naprzeciw palców, potem domykają się dwa ostatnie stawy */
    for (int pass = 0; pass < 2; pass++) for (int fr = 0, guard = 0; fr < 2 && guard < 80; guard++) {
      float st = pass ? 0.012f : 0.06f, keep[5]; memcpy(keep, a, sizeof keep);
      for (int k = fr ? 3 : 0; k < 5; k++) { float dl = (c[k] - o[k]) * st; a[k] = dl > 0 ? fminf(a[k] + dl, c[k]) : fmaxf(a[k] + dl, c[k]); }
      if (!memcmp(keep, a, sizeof keep)) break;
      kxsk_pose(g, a, &h); gaps(g, &h, 1, s, n, d);
      if (fminf(d[0], fminf(d[1], d[2])) < -eps) { memcpy(a, keep, sizeof keep); fr++; hit |= 2; }
    }
  } else memcpy(a, c, 20);
  kxsk_rom(a); return hit;
}
void kxsk_bar(const KxHandRig *g, float r, float fwd, float tilt, KxBarGrip *o) {
  V3 m = v3mul(v3add(V(g->piv[8]), V(g->piv[11])), 0.5f); o->c = v3add(m, v3add(v3mul(V(g->ax), -fwd), v3mul(V(g->pn), g->palm + r))); o->y = v3norm(v3add(v3mul(V(g->ac), cosf(tilt)), v3mul(V(g->ax), sinf(tilt))));
  KxShape s; memset(&s, 0, sizeof s); s.kind = KXSK_CAPSULE; s.a = v3sub(o->c, o->y); s.b = v3add(o->c, o->y); s.r = r;
  float shut[KXSK_ANG]; memcpy(shut, KXSK_FIST, sizeof shut); memcpy(shut, THUMB_SHUT, sizeof THUMB_SHUT); kxsk_grasp(g, &s, 1, KXSK_OPEN, shut, 0, o->a);
}

/* ---------------------------------------------------------------- kości całej postaci */
void kxsk_quat(const M4 *m, float *q) {
  float a = m->m[0], b = m->m[5], c = m->m[10], t = a + b + c;
  if (t > 0) { float s = sqrtf(t + 1) * 2; q[3] = 0.25f * s; q[0] = (m->m[6] - m->m[9]) / s; q[1] = (m->m[8] - m->m[2]) / s; q[2] = (m->m[1] - m->m[4]) / s; }
  else if (a > b && a > c) { float s = sqrtf(1 + a - b - c) * 2; q[3] = (m->m[6] - m->m[9]) / s; q[0] = 0.25f * s; q[1] = (m->m[1] + m->m[4]) / s; q[2] = (m->m[8] + m->m[2]) / s; }
  else if (b > c) { float s = sqrtf(1 + b - a - c) * 2; q[3] = (m->m[8] - m->m[2]) / s; q[0] = (m->m[1] + m->m[4]) / s; q[1] = 0.25f * s; q[2] = (m->m[6] + m->m[9]) / s; }
  else { float s = sqrtf(1 + c - a - b) * 2; q[3] = (m->m[1] - m->m[4]) / s; q[0] = (m->m[8] + m->m[2]) / s; q[1] = (m->m[6] + m->m[9]) / s; q[2] = 0.25f * s; }
}
static V3 dirT(const M4 *m, V3 d) { return v3(d.x * m->m[0] + d.y * m->m[1] + d.z * m->m[2], d.x * m->m[4] + d.y * m->m[5] + d.z * m->m[6], d.x * m->m[8] + d.y * m->m[9] + d.z * m->m[10]); }
static M4 about(V3 ax, float a, V3 p) { float q[4]; aq(ax, a, q); return kxq_mat(q, p); }
static M4 bring(const float *q, V3 from, V3 to) { M4 m = kxq_mat(q, v3(0, 0, 0)); V3 p = m4_dir(m, from); m.m[12] = to.x - p.x; m.m[13] = to.y - p.y; m.m[14] = to.z - p.z; return m; } /* obrót q, a punkt spoczynkowy from ląduje w to */
static float twist_of(const float *f, const float *h, V3 ax) { /* obrót h względem f wokół osi ax (w spoczynku) */
  float c[4] = {-f[0], -f[1], -f[2], f[3]}, r[4]; kxq_mul(c, h, r); return wrap_(2 * atan2f(r[0] * ax.x + r[1] * ax.y + r[2] * ax.z, r[3]));
}
M4 kxsk_half(const M4 *p, const M4 *c, V3 piv) {
  float a[4], b[4], q[4]; kxsk_quat(p, a); kxsk_quat(c, b); kxq_nlerp(a, b, 0.5f, q); return bring(q, piv, m4_point(*c, piv));
}
void kxsk_twist(const M4 *fore, const M4 *hand, V3 el, V3 wr, M4 *mid, M4 *end) {
  float f[4], h[4]; kxsk_quat(fore, f); kxsk_quat(hand, h); V3 ax = v3norm(v3sub(wr, el)); float t = twist_of(f, h, ax);
  *mid = m4_mul(*fore, about(ax, t * 0.5f, wr)); *end = m4_mul(*fore, about(ax, t, wr));
}
void kxsk_fingers(const KxHandRig *g, const KxHandPose *h, const M4 *hand, int left, M4 *o) {
  M4 L[KXH_MAXB]; float q[4];
  for (int b = 2; b < g->nb; b++) {
    V3 p = V(g->piv[b]); int root = (b - 2) % 3 == 0; float s = h->q[b][3] < 0 ? -1.0f : 1.0f, x = h->q[b][0] * s, y = h->q[b][1] * s, z = h->q[b][2] * s, w = h->q[b][3] * s + 1, n = 1 / sqrtf(x * x + y * y + z * z + w * w);
    q[0] = x * n; q[1] = y * n; q[2] = z * n; q[3] = w * n; M4 H = kxq_mat(q, p); L[b] = kxq_mat(h->q[b], p);
    if (!root) { H = m4_mul(L[b - 1], H); L[b] = m4_mul(L[b - 1], L[b]); }
    M4 F = L[b]; if (left) { M4 *e[2] = {&H, &F}; for (int i = 0; i < 2; i++) { float *m = e[i]->m; m[1] = -m[1]; m[2] = -m[2]; m[4] = -m[4]; m[8] = -m[8]; m[12] = -m[12]; } }
    o[b - 2] = m4_mul(*hand, F); o[b + 13] = m4_mul(*hand, H);
  }
}

static V3 mirror(V3 v, int left) { return left ? v3(-v.x, v.y, v.z) : v; }
static float strain_at(const KxHandRig *g, const M4 *hand, int left, V3 W, V3 E) { float b, d; kxsk_wrist_get(g, mirror(dirT(hand, v3norm(v3sub(E, W))), left), &b, &d); return kxsk_wrist_strain(b, d); }
/* łokieć na okręgu wokół osi bark-nadgarstek; ang = obrót względem strony, w którą wskazuje pole */
typedef struct { V3 O, c, n, m; float h; } Ring;
static Ring ring_of(const M4 *bones, const V3 *piv, KxArmBones b, V3 T, V3 pole) {
  Ring r; r.O = m4_point(bones[b.chest], piv[b.arm]); float a = v3len(v3sub(piv[b.fore], piv[b.arm])), f = v3len(v3sub(piv[b.hand], piv[b.fore])); V3 d = v3sub(T, r.O); float l = v3len(d);
  d = l > 1e-5f ? v3mul(d, 1 / l) : v3(0, -1, 0); l = cl(l, fabsf(a - f) * 1.02f + 1e-4f, (a + f) * 0.996f); float x = (a * a - f * f + l * l) / (2 * l), h = a * a - x * x;
  r.c = v3add(r.O, v3mul(d, x)); r.h = h > 0 ? sqrtf(h) : 0; r.n = v3norm(v3sub(pole, v3mul(d, v3dot(pole, d)))); r.m = v3cross(d, r.n); return r;
}
static V3 ring_at(const Ring *r, float a) { return v3add(r->c, v3mul(v3add(v3mul(r->n, cosf(a)), v3mul(r->m, sinf(a))), r->h)); }
static void place(M4 *bones, const V3 *piv, KxArmBones b, V3 E, V3 T, const M4 *hand) {
  V3 O = m4_point(bones[b.chest], piv[b.arm]), u0 = v3sub(piv[b.fore], piv[b.arm]), w0 = v3sub(piv[b.hand], piv[b.fore]), u = v3norm(v3sub(E, O)), w = v3norm(v3sub(T, E)); (void)O;
  bones[b.arm] = kxb_aim(u0, u, piv[b.arm], O); V3 z = v3(0, 0, 0); M4 f = kxb_aim(m4_dir(bones[b.arm], w0), w, z, z); M4 a0 = bones[b.arm]; a0.m[12] = a0.m[13] = a0.m[14] = 0; f = m4_mul(f, a0);
  float qf[4], qh[4], qa[4], t[4]; kxsk_quat(&f, qf); kxsk_quat(hand, qh); kxsk_quat(&bones[b.arm], qa); float tw = twist_of(qf, qh, v3norm(w0)), ex = tw - soft(tw, D(50), D(28)); /* więcej przedramię nie skręci: resztę bierze ramię */
  if (fabsf(ex) > 1e-4f) { aq(w, ex, t); kxq_mul(t, qf, qf); aq(u, ex, t); kxq_mul(t, qa, qa); bones[b.arm] = bring(qa, piv[b.arm], O); }
  bones[b.fore] = bring(qf, piv[b.fore], E); bones[b.hand] = *hand;
}
static float best_swivel(const Ring *r, const KxHandRig *g, const M4 *hand, int left, V3 T, float stiff) { /* najmniejszy wysiłek nadgarstka, ale łokieć niechętnie odchodzi ze swojej strony */
  float bc = 1e9f, ba = 0; const float st = 0.21f; float c[13];
  for (int i = 0; i < 13; i++) { float a = (i - 6) * st, e = strain_at(g, hand, left, T, ring_at(r, a)), x = fmaxf(0, e - 0.70f); c[i] = x * x * 6 + a * a * 0.45f * stiff; if (c[i] < bc) { bc = c[i]; ba = a; } }
  int i = (int)(ba / st + 6.5f); if (i > 0 && i < 12) { float d = c[i - 1] - 2 * c[i] + c[i + 1]; if (d > 1e-6f) ba += st * 0.5f * (c[i - 1] - c[i + 1]) / d; }
  return ba;
}
void kxsk_arm(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, const M4 *hand0, V3 P, V3 pole) {
  M4 H = *hand0; V3 T = m4_point(H, piv[b.hand]), E = T; const float stiff = fmaxf(1, v3len(pole) - 2); /* pole dłuższe niż 3: łokieć trzyma się swojej strony (ciasno, ściana obok) */
  for (int it = 0; it < 3; it++) {
    Ring r = ring_of(bones, piv, b, T, pole); E = ring_at(&r, best_swivel(&r, g, &H, left, T, stiff));
    V3 l = v3sub(T, r.O); float mx = (v3len(v3sub(piv[b.fore], piv[b.arm])) + v3len(v3sub(piv[b.hand], piv[b.fore]))) * 0.996f; if (v3len(l) > mx) { V3 T2 = v3add(r.O, v3mul(v3norm(l), mx)), d = v3sub(T2, T); T = T2; H.m[12] += d.x; H.m[13] += d.y; H.m[14] += d.z; P = v3add(P, d); } /* za daleko: ręka nie robi się dłuższa */
    V3 e = v3norm(v3sub(E, T)), d = mirror(dirT(&H, e), left); if (kxsk_wrist_limit(g, &d) <= 0.72f || it == 2) { if (it == 2) { /* reszta: dłoń w zakresie, nawet jeśli minimalnie zejdzie z przedmiotu */ M4 z = kxb_aim(m4_dir(H, mirror(d, left)), e, T, T); H = m4_mul(z, H); } break; }
    H = m4_mul(kxb_aim(m4_dir(H, mirror(d, left)), e, P, P), H); T = m4_point(H, piv[b.hand]);
  }
  place(bones, piv, b, E, T, &H);
}
static M4 frame_to(V3 a, V3 b, V3 c, V3 A, V3 B, V3 C) { /* obrót, który przenosi osie a, b, c na A, B, C */
  M4 m = m4_identity(); const float *p = &a.x, *q = &b.x, *r = &c.x;
  for (int i = 0; i < 3; i++) { m.m[i * 4] = A.x * p[i] + B.x * q[i] + C.x * r[i]; m.m[i * 4 + 1] = A.y * p[i] + B.y * q[i] + C.y * r[i]; m.m[i * 4 + 2] = A.z * p[i] + B.z * q[i] + C.z * r[i]; }
  return m;
}
static void toward(const M4 *from, M4 *H, V3 wr, float w) { /* dłoń w drodze: między bieżącą pozą a docelową */
  if (w >= 1) return;
  float a[4], b[4]; kxsk_quat(from, a); kxsk_quat(H, b); kxq_nlerp(a, b, w, b); *H = bring(b, wr, v3add(v3mul(m4_point(*from, wr), 1 - w), v3mul(m4_point(*H, wr), w)));
}
void kxsk_arm_bar(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, V3 P, V3 Y, const KxBarGrip *k, float roll, V3 pole, float w) {
  V3 O = m4_point(bones[b.chest], piv[b.arm]), S = v3add(O, v3mul(v3norm(pole), 0.12f)), wr = piv[b.hand]; Y = v3norm(Y); /* przedramię dochodzi mniej więcej od łokcia */
  V3 y = mirror(k->y, left), c = mirror(k->c, left), ax = mirror(V(g->ax), left), F = v3sub(P, S); ax = v3norm(v3sub(ax, v3mul(y, v3dot(ax, y)))); V3 pn = left ? v3cross(ax, y) : v3cross(y, ax);
  F = v3sub(F, v3mul(Y, v3dot(F, Y))); if (v3dot(F, F) < 1e-8f) F = v3cross(Y, v3(0, 1, 0)); F = v3norm(F); M4 H = m4_identity(); float a = 0;
  for (int it = 0; it < 3; it++) {
    V3 f = m4_dir(about(Y, a, v3(0, 0, 0)), F), n = left ? v3cross(f, Y) : v3cross(Y, f); H = frame_to(ax, y, pn, f, Y, n);
    V3 o = m4_dir(H, c); H.m[12] = P.x - o.x; H.m[13] = P.y - o.y; H.m[14] = P.z - o.z; if (it == 2) break;
    V3 T = m4_point(H, wr); Ring r = ring_of(bones, piv, b, T, pole); V3 e = mirror(dirT(&H, v3norm(v3sub(ring_at(&r, 0), T))), left); float bd, dv; kxsk_wrist_get(g, e, &bd, &dv);
    float want = soft(bd + D(12), D(12), D(18)) - D(12); /* dłoń zostaje w lekkim wyproście, resztę robi przetoczenie po pręcie */
    a = cl(a + (left ? 1 : -1) * (bd - want), -roll, roll);
  }
  toward(&bones[b.hand], &H, wr, w); kxsk_arm(bones, piv, b, g, left, &H, w < 1 ? m4_point(H, c) : P, pole);
}
void kxsk_arm_palm(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, V3 P, V3 N, V3 f, V3 pole, float w) {
  V3 ax = v3norm(V(g->ax)), c = v3add(v3add(v3mul(v3add(V(g->piv[8]), V(g->piv[11])), 0.5f), v3mul(ax, -g->palm)), v3mul(V(g->pn), g->palm)), pn = V(g->pn);
  pn = v3norm(v3sub(pn, v3mul(ax, v3dot(ax, pn)))); ax = mirror(ax, left); pn = mirror(pn, left); c = mirror(c, left); N = v3norm(N); f = v3norm(v3sub(f, v3mul(N, v3dot(f, N))));
  M4 H = frame_to(ax, pn, v3cross(ax, pn), f, N, v3cross(f, N)); V3 o = m4_dir(H, c); H.m[12] = P.x - o.x; H.m[13] = P.y - o.y; H.m[14] = P.z - o.z;
  toward(&bones[b.hand], &H, piv[b.hand], w); kxsk_arm(bones, piv, b, g, left, &H, w < 1 ? m4_point(H, c) : P, pole);
}
void kxsk_wrist_fix(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left) {
  V3 T = m4_point(bones[b.hand], piv[b.hand]), E = m4_point(bones[b.fore], piv[b.fore]), e = v3norm(v3sub(E, T)), d = mirror(dirT(&bones[b.hand], e), left);
  if (kxsk_wrist_limit(g, &d) > 0.72f) bones[b.hand] = m4_mul(kxb_aim(m4_dir(bones[b.hand], mirror(d, left)), e, T, T), bones[b.hand]);
}
