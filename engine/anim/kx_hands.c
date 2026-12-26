#include "kx_hands.h"
#include "kx_anim.h"
#include "kx_skel.h"
#include <math.h>
#include <string.h>

static void mirror_x(M4 *m) { m->m[1] = -m->m[1]; m->m[2] = -m->m[2]; m->m[4] = -m->m[4]; m->m[8] = -m->m[8]; m->m[12] = -m->m[12]; }
static M4 rigid(const float *q, const float *p) { M4 m = kxq_mat(q, v3(0, 0, 0)); m.m[12] = p[0]; m.m[13] = p[1]; m.m[14] = p[2]; return m; }
static void half(const float *q, float *o) { /* obrót o połowę kąta */
  float s = q[3] < 0 ? -1.0f : 1.0f, x = q[0] * s, y = q[1] * s, z = q[2] * s, w = q[3] * s + 1, n = 1 / sqrtf(x * x + y * y + z * z + w * w);
  o[0] = x * n; o[1] = y * n; o[2] = z * n; o[3] = w * n;
}
/* postęp odcinka: przy kluczach „stop” prędkość spada do zera, przez pozostałe ruch płynie */
static float pace(float u, int stop0, int stop1) {
  float u2 = u * u, u3 = u2 * u;
  return (stop0 ? 0 : u3 - 2 * u2 + u) + 3 * u2 - 2 * u3 + (stop1 ? 0 : u3 - u2);
}
/* krzywa przez p1..p2 ze styczną z sąsiadów (nierówne odstępy czasu) */
static float herm(float p0, float p1, float p2, float p3, float t0, float t1, float t2, float t3, float u, int s1, int s2) {
  float d = t2 - t1, m1 = s1 ? 0 : (p2 - p0) / fmaxf(t2 - t0, 1e-4f) * d, m2 = s2 ? 0 : (p3 - p1) / fmaxf(t3 - t1, 1e-4f) * d, u2 = u * u, u3 = u2 * u;
  return (2 * u3 - 3 * u2 + 1) * p1 + (u3 - 2 * u2 + u) * m1 + (3 * u2 - 2 * u3) * p2 + (u3 - u2) * m2;
}
/* suma zgięć palców: czy dłoń się zaciska, czy otwiera */
static float curl(const KxHandPose *h) { float s = 0; for (int b = 2; b < KXH_MAXB; b++) s += 1 - fabsf(h->q[b][3]); return s; }

void kxh_shift(KxHandPose *h, V3 off, V3 rot) {
  float q[4]; kxq_euler(rot.x, rot.y, rot.z, q); kxq_mul(q, h->r, h->r);
  h->p[0] += off.x; h->p[1] += off.y; h->p[2] += off.z;
}
void kxh_fingers(KxHandPose *h, const KxHandPose *from, float w) { for (int b = 2; b < KXH_MAXB; b++) kxq_nlerp(h->q[b], from->q[b], w, h->q[b]); }
void kxh_blend(const KxHandPose *a, const KxHandPose *b, float w, float f, KxHandPose *o) {
  for (int k = 0; k < 3; k++) o->p[k] = a->p[k] + (b->p[k] - a->p[k]) * w;
  kxq_nlerp(a->r, b->r, w, o->r); kxq_nlerp(a->q[0], b->q[0], w, o->q[0]); kxq_nlerp(a->q[1], b->q[1], w, o->q[1]);
  for (int i = 2; i < KXH_MAXB; i++) { /* palce nie ruszają równo: wskazujący pierwszy, mały ostatni */
    int fg = (i - 2) / 3; float u = f + (fg ? 0.05f * (2.5f - fg) : 0) * 4 * f * (1 - f);
    kxq_nlerp(a->q[i], b->q[i], u < 0 ? 0 : u > 1 ? 1 : u, o->q[i]);
  }
}
float kxh_track(const KxHandKey *k, int n, float t, KxHandPose *o) {
  if (n <= 0) return 0;
  if (t <= k[0].t) { *o = k[0].h; return k[0].free; }
  if (t >= k[n - 1].t) { *o = k[n - 1].h; return k[n - 1].free; }
  int i = 0; while (i + 2 < n && t >= k[i + 1].t) i++;
  const KxHandKey *a = &k[i], *b = &k[i + 1], *z = i ? a - 1 : a, *y = i + 2 < n ? b + 1 : b;
  float u = (t - a->t) / fmaxf(b->t - a->t, 1e-4f), s = pace(u, a->stop || !i, b->stop || i + 2 >= n), ca = curl(&a->h), cb = curl(&b->h);
  float f = cb > ca + 0.04f ? u * u * (3 - 2 * u) * (0.35f + 0.65f * u) : pace(fminf(1, u * 1.35f), 1, 1); /* zaciska się dopiero przy celu, puszcza od razu */
  kxh_blend(&a->h, &b->h, s < 0 ? 0 : s > 1 ? 1 : s, f, o);
  for (int c = 0; c < 3; c++) o->p[c] = herm(z->h.p[c], a->h.p[c], b->h.p[c], y->h.p[c], z->t, a->t, b->t, y->t, u, a->stop || !i, b->stop || i + 2 >= n);
  u = u < 0 ? 0 : u > 1 ? 1 : u; return a->free + (b->free - a->free) * u * u * (3 - 2 * u);
}
void kxh_move(const KxMoveKey *k, int n, float t, float *p, float *r) {
  int i = 0; while (i + 2 < n && t >= k[i + 1].t) i++;
  const KxMoveKey *a = &k[i], *b = n > 1 ? &k[i + 1] : a, *z = i ? a - 1 : a, *y = i + 2 < n ? b + 1 : b;
  float u = b->t > a->t ? (t - a->t) / (b->t - a->t) : 0; u = u < 0 ? 0 : u > 1 ? 1 : u;
  for (int c = 0; c < 3; c++) {
    p[c] = herm(z->p[c], a->p[c], b->p[c], y->p[c], z->t, a->t, b->t, y->t, u, a->stop || !i, b->stop || i + 2 >= n);
    r[c] = herm(z->r[c], a->r[c], b->r[c], y->r[c], z->t, a->t, b->t, y->t, u, a->stop || !i, b->stop || i + 2 >= n);
  }
}
V3 kxh_elbow(V3 sh, V3 wr, float l1, float l2, V3 pole) {
  V3 d = v3sub(wr, sh); float len = v3len(d), l = fminf(fmaxf(len, fabsf(l1 - l2) + 1e-3f), l1 + l2 - 1e-3f);
  d = len > 1e-5f ? v3mul(d, 1 / len) : v3(0, 0, -1);
  float x = (l * l + l1 * l1 - l2 * l2) / (2 * l), h = sqrtf(fmaxf(0, l1 * l1 - x * x));
  V3 n = v3sub(pole, v3mul(d, v3dot(pole, d))); float nl = v3len(n);
  return v3add(v3add(sh, v3mul(d, x)), nl > 1e-5f ? v3mul(n, h / nl) : v3(0, 0, 0));
}
V3 kxh_rim(const KxHandRig *g, const KxHandPose *grip, float lo, float hi, const KxRimArm *r, KxHandPose *o) {
  V3 w = v3(g->piv[1][0], g->piv[1][1], g->piv[1][2]), e = r->shoulder; float roll = 0; const float REST = -0.21f; *o = *grip; /* REST: dłoń trzymająca coś jest w lekkim wyproście */
  for (int it = 0; it < 4; it++) { /* nadgarstek zależy od przetoczenia, a ono od łokcia: cztery przybliżenia wystarczą */
    V3 p = v3add(kxq_rot(o->r, w), v3(o->p[0], o->p[1], o->p[2])); e = kxh_elbow(r->shoulder, p, r->upper, r->fore, r->pole);
    if (r->sideMax > 0) { float s = v3dot(v3sub(e, r->shoulder), r->side) - r->sideMax; e = v3sub(e, v3mul(r->side, 0.5f * (s + sqrtf(s * s + 0.0004f)))); }
    float dz = e.z - r->clear; e.z = r->clear + 0.5f * (dz + sqrtf(dz * dz + 0.0004f));
    if (it == 3) break;
    float ir[4] = {-o->r[0], -o->r[1], -o->r[2], o->r[3]}, bend, dev, k; kxsk_wrist_get(g, kxq_rot(ir, v3norm(v3sub(e, p))), &bend, &dev);
    k = bend - REST + roll; /* tyle trzeba by przetoczyć dłoń, żeby była całkiem wygodna; małe odchyłki bierze nadgarstek */
    roll = k - 0.42f * tanhf(k / 0.62f); roll = roll < lo ? lo : roll > hi ? hi : roll;
    float q[4] = {0, -sinf(roll * 0.5f), 0, cosf(roll * 0.5f)}; V3 t = kxq_rot(q, v3(grip->p[0], grip->p[1], grip->p[2])); kxq_mul(q, grip->r, o->r); o->p[0] = t.x; o->p[1] = t.y; o->p[2] = t.z;
  }
  return e;
}
M4 kxh_upper(V3 el, V3 sh, float len) {
  V3 d = v3sub(sh, el); float l = v3len(d); d = l > 1e-5f ? v3mul(d, 1 / l) : v3(0, 0, 1); float k = l / len; k = k < 0.55f ? 0.55f : k > 1.5f ? 1.5f : k;
  float q[4] = {-d.y, d.x, 0, 1 + d.z}, n = sqrtf(d.x * d.x + d.y * d.y + q[3] * q[3]); if (n < 1e-4f) { q[0] = 1; n = 1; } for (int i = 0; i < 4; i++) q[i] /= n; /* najkrótszy obrót z +z na d */
  M4 s = m4_identity(); s.m[10] = k; s.m[14] = el.z * (1 - k); return m4_mul(kxq_mat(q, el), s);
}
V3 kxh_point(const KxHandRig *g, const KxHandPose *h, int bone, V3 p) {
  if (bone == 1) p = m4_point(kxq_mat(h->q[1], v3(g->piv[1][0], g->piv[1][1], g->piv[1][2])), p);
  return v3add(kxq_rot(h->r, p), v3(h->p[0], h->p[1], h->p[2]));
}
float kxh_forearm(const KxHandRig *g, KxHandPose *h, V3 axis, V3 elbow) {
  float ir[4] = {-h->r[0], -h->r[1], -h->r[2], h->r[3]};
  V3 w = v3(g->piv[1][0], g->piv[1][1], g->piv[1][2]), d = v3norm(v3sub(kxq_rot(ir, v3sub(elbow, v3(h->p[0], h->p[1], h->p[2]))), w)), a = v3norm(axis);
  float e = kxsk_wrist_limit(g, &d); V3 c = v3cross(a, d); float s = v3len(c), ang = atan2f(s, v3dot(a, d));
  if (s < 1e-5f) { h->q[1][0] = h->q[1][1] = h->q[1][2] = 0; h->q[1][3] = 1; return e; }
  s = sinf(ang / 2) / s; h->q[1][0] = c.x * s; h->q[1][1] = c.y * s; h->q[1][2] = c.z * s; h->q[1][3] = cosf(ang / 2); return e;
}
void kxh_ease(const KxHandRig *g, KxHandPose *h, V3 elbow, float strain, float w) {
  if (w <= 0) return;
  float ir[4] = {-h->r[0], -h->r[1], -h->r[2], h->r[3]}, b, v, q[4]; V3 c = v3(g->piv[1][0], g->piv[1][1], g->piv[1][2]), W = v3add(kxq_rot(h->r, c), v3(h->p[0], h->p[1], h->p[2])), D = v3norm(v3sub(elbow, W)), d = kxq_rot(ir, D);
  kxsk_wrist_get(g, d, &b, &v); float e = kxsk_wrist_strain(b, v); if (e <= strain) return;
  float k = 1 + (strain / e - 1) * (w > 1 ? 1 : w); V3 t = kxq_rot(h->r, kxsk_wrist_dir(g, b * k, v * k)), x = v3cross(t, D); float s = v3len(x), a = atan2f(s, v3dot(t, D)); if (s < 1e-6f) return;
  s = sinf(a / 2) / s; q[0] = x.x * s; q[1] = x.y * s; q[2] = x.z * s; q[3] = cosf(a / 2); kxq_mul(q, h->r, h->r); c = kxq_rot(h->r, c); h->p[0] = W.x - c.x; h->p[1] = W.y - c.y; h->p[2] = W.z - c.z;
}
int kxh_bones(const KxHandRig *g, const KxHandPose *h, int mirror, M4 *out) {
  int nb = g->nb; float q[4];
  out[0] = rigid(h->r, h->p);
  for (int b = 1; b < nb; b++) {
    V3 p = v3(g->piv[b][0], g->piv[b][1], g->piv[b][2]); const M4 *m = &out[g->par[b]];
    half(h->q[b], q); out[nb + b - 1] = m4_mul(*m, kxq_mat(q, p)); out[b] = m4_mul(*m, kxq_mat(h->q[b], p));
  }
  if (mirror) for (int i = 0; i < 2 * nb - 1; i++) mirror_x(&out[i]);
  return 2 * nb - 1;
}
M4 kxh_carry(const KxHandPose *h, const KxHandPose *ref, int mirror) {
  float c[4] = {-ref->r[0], -ref->r[1], -ref->r[2], ref->r[3]}, q[4]; kxq_mul(h->r, c, q);
  V3 p = kxq_rot(q, v3(ref->p[0], ref->p[1], ref->p[2])); float t[3] = {h->p[0] - p.x, h->p[1] - p.y, h->p[2] - p.z};
  M4 m = rigid(q, t); if (mirror) mirror_x(&m); return m;
}
