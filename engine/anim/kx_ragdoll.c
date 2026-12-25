#include "kx_ragdoll.h"
#include "kx_anim.h"
#include <math.h>
#include <string.h>

static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static void qrotv(const float *q, V3 v, V3 *o) {
  V3 u = v3(q[0], q[1], q[2]), t = v3mul(v3cross(u, v), 2);
  *o = v3add(v3add(v, v3mul(t, q[3])), v3cross(u, t));
}
static void qbetween(V3 a, V3 b, float *q) { /* wektory jednostkowe */
  float c = dot(a, b);
  if (c < -0.9995f) { V3 x = fabsf(a.x) < 0.8f ? v3(1, 0, 0) : v3(0, 1, 0), n = v3norm(v3cross(a, x)); q[0] = n.x; q[1] = n.y; q[2] = n.z; q[3] = 0; return; }
  V3 n = v3cross(a, b); float s = sqrtf((1 + c) * 2);
  q[0] = n.x / s; q[1] = n.y / s; q[2] = n.z / s; q[3] = s * 0.5f;
}
static void m2q(const M4 *m, float *q) {
  float a = m->m[0], e = m->m[5], i = m->m[10], t = a + e + i;
  if (t > 0) { float s = sqrtf(t + 1) * 2; q[3] = s / 4; q[0] = (m->m[6] - m->m[9]) / s; q[1] = (m->m[8] - m->m[2]) / s; q[2] = (m->m[1] - m->m[4]) / s; }
  else if (a > e && a > i) { float s = sqrtf(1 + a - e - i) * 2; q[3] = (m->m[6] - m->m[9]) / s; q[0] = s / 4; q[1] = (m->m[4] + m->m[1]) / s; q[2] = (m->m[8] + m->m[2]) / s; }
  else if (e > i) { float s = sqrtf(1 + e - a - i) * 2; q[3] = (m->m[8] - m->m[2]) / s; q[0] = (m->m[4] + m->m[1]) / s; q[1] = s / 4; q[2] = (m->m[9] + m->m[6]) / s; }
  else { float s = sqrtf(1 + i - a - e) * 2; q[3] = (m->m[1] - m->m[4]) / s; q[0] = (m->m[8] + m->m[2]) / s; q[1] = (m->m[9] + m->m[6]) / s; q[2] = s / 4; }
  float n = 1.0f / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  for (int k = 0; k < 4; k++) q[k] *= n;
}

static void axes(const KxRagdoll *r, const KxrBone *b, V3 *d, V3 *n) {
  *d = v3norm(v3sub(r->p[b->b], r->p[b->a]));
  *n = b->c >= 0 ? v3norm(v3cross(*d, v3sub(r->p[b->c], r->p[b->a]))) : v3(0, 0, 0);
}

void kxr_start(KxRagdoll *r, const KxRagDef *d, const V3 *piv, const M4 *bones, const M4 *root, float s, V3 vel) {
  memset(r, 0, sizeof *r);
  r->on = 1; r->s = s;
  for (int i = 0; i < d->np; i++) {
    V3 x = m4_point(bones[d->p[i].bone], v3add(piv[d->p[i].bone], d->p[i].off));
    r->p[i] = m4_point(*root, v3mul(x, s));
    r->o[i] = v3sub(r->p[i], v3mul(vel, 1.0f / 60));
  }
  r->base = 1e9f; r->high = -1e9f;
  for (int i = 0; i < d->np; i++) { if (r->p[i].y < r->base) r->base = r->p[i].y; if (r->p[i].y > r->high) r->high = r->p[i].y; }
  for (int i = 0; i < d->nl; i++) {
    const KxrLink *l = &d->l[i];
    V3 a = v3add(piv[d->p[l->a].bone], d->p[l->a].off), b = v3add(piv[d->p[l->b].bone], d->p[l->b].off);
    r->len[i] = v3len(v3sub(a, b)) * s;
    r->hold[i] = v3len(v3sub(r->p[l->a], r->p[l->b]));
  }
  for (int i = 0; i < d->nb; i++) {
    M4 m = m4_mul(*root, bones[d->b[i].bone]);
    m2q(&m, r->q[i]);
    if (d->b[i].a != d->b[i].b) axes(r, &d->b[i], &r->d[i], &r->n[i]);
  }
}
void kxr_push(KxRagdoll *r, const KxRagDef *d, V3 at, V3 v, float R) {
  for (int i = 0; i < d->np; i++) {
    float l = v3len(v3sub(r->p[i], at)) / R, k = l < 1 ? 1 - l * l : 0;
    r->o[i] = v3sub(r->o[i], v3mul(v, k / 60));
  }
  r->asleep = 0; r->still = 0;
}

void kxr_step(KxRagdoll *r, const KxRagDef *d, const KxrWorld *w, float dt) {
  if (!r->on || r->asleep) return;
  if (dt > 1.0f / 30) dt = 1.0f / 30;
  r->t += dt;
  float mv = 0, fk = r->t < 0.75f ? 1 - r->t / 0.75f : 0, fh = r->high - r->base > 0.1f ? 1 / (r->high - r->base) : 0;
  for (int i = 0; i < d->np; i++) {
    V3 v = v3mul(v3sub(r->p[i], r->o[i]), 0.992f);
    float l = v3len(v);
    if (l > 0.25f) v = v3mul(v, 0.25f / l); /* nic nie wystrzeli w powietrze */
    r->o[i] = r->p[i];
    r->p[i] = v3add(r->p[i], v3(v.x, v.y - w->g * dt * dt, v.z));
    if (fk > 0) { float h = (r->o[i].y - r->base) * fh; h = (h < 0 ? 0 : h > 1 ? 1 : h) * fk * dt * dt; r->p[i].x += r->fall.x * h; r->p[i].z += r->fall.z * h; }
  }
  for (int it = 0; it < 9; it++) {
    for (int i = 0; i < d->nl; i++) {
      const KxrLink *l = &d->l[i];
      V3 e = v3sub(r->p[l->b], r->p[l->a]);
      float len = v3len(e), lo = r->len[i] * l->lo, hi = r->len[i] * l->hi, tgt = len < lo ? lo : len > hi ? hi : len, k = l->k;
      if (l->tone > 0 && r->t < l->tone) { /* mięśnie jeszcze trzymają */
        float h = 1 - r->t / l->tone;
        if (tgt == len) { tgt = r->hold[i]; k = 0.30f * h * h; }
      }
      if (tgt == len || len < 1e-5f) continue;
      float ia = d->p[l->a].im, ib = d->p[l->b].im, c = (len - tgt) / len * k / (ia + ib);
      r->p[l->a] = v3add(r->p[l->a], v3mul(e, c * ia));
      r->p[l->b] = v3sub(r->p[l->b], v3mul(e, c * ib));
    }
    for (int i = 0; i < d->nh; i++) { /* kolana nie zginają się do tyłu */
      const KxrHinge *h = &d->h[i];
      V3 f; qrotv(r->q[h->ref], v3(0, 0, h->sign), &f);
      V3 ac = v3sub(r->p[h->c], r->p[h->a]), ab = v3sub(r->p[h->b], r->p[h->a]);
      float L = dot(ac, ac); if (L < 1e-6f) continue;
      V3 off = v3sub(ab, v3mul(ac, dot(ab, ac) / L));
      float s = dot(off, f);
      if (s >= 0) continue;
      V3 c = v3mul(f, -s * 0.35f);
      r->p[h->b] = v3add(r->p[h->b], c); r->p[h->a] = v3sub(r->p[h->a], v3mul(c, 0.3f)); r->p[h->c] = v3sub(r->p[h->c], v3mul(c, 0.3f));
    }
    if (it % 3 == 2) for (int i = 0; i < d->np; i++) {
      float R = d->p[i].r * r->s;
      if (w->wall && it == 8) {
        float x = r->p[i].x, z = r->p[i].z;
        if (w->wall(w->ctx, &x, r->p[i].y, &z, R)) { r->p[i].x = x; r->p[i].z = z; r->o[i].x += (x - r->o[i].x) * 0.6f; r->o[i].z += (z - r->o[i].z) * 0.6f; }
      }
      float g = w->ground ? w->ground(w->ctx, r->p[i].x, r->p[i].y, r->p[i].z) : 0;
      if (r->p[i].y < g + R) {
        float dep = g + R - r->p[i].y, vy = r->p[i].y - r->o[i].y, fr = 0.42f + dep * 20; if (fr > 0.85f) fr = 0.85f;
        r->p[i].y = g + R;
        r->o[i].x += (r->p[i].x - r->o[i].x) * fr; r->o[i].z += (r->p[i].z - r->o[i].z) * fr;
        if (vy < 0) r->o[i].y = r->p[i].y + vy * 0.12f; /* prawie bez odbicia */
      }
    }
  }
  for (int i = 0; i < d->np; i++) { float l = v3len(v3sub(r->p[i], r->o[i])); if (l > mv) mv = l; }
  /* obroty kości: najpierw obrót rodzica z tego kroku, potem najkrótszy obrót na nową oś */
  float dq[KXR_MAXB][4];
  for (int i = 0; i < d->nb; i++) {
    const KxrBone *b = &d->b[i];
    float q0[4]; memcpy(q0, r->q[i], 16);
    float par[4] = {0, 0, 0, 1};
    if (b->parent >= 0) memcpy(par, dq[b->parent], 16);
    if (b->a == b->b) { kxq_mul(par, q0, r->q[i]); memcpy(dq[i], par, 16); continue; }
    V3 nd, nn, od, on;
    axes(r, b, &nd, &nn);
    qrotv(par, r->d[i], &od);
    float c1[4], t[4];
    qbetween(od, nd, c1);
    kxq_mul(c1, par, t);
    if (b->c >= 0) {
      qrotv(t, r->n[i], &on);
      on = v3norm(v3sub(on, v3mul(nd, dot(on, nd))));
      float c2[4], u[4]; qbetween(on, nn, c2); kxq_mul(c2, t, u); memcpy(t, u, 16);
    }
    kxq_mul(t, q0, r->q[i]);
    float n = 1.0f / sqrtf(r->q[i][0] * r->q[i][0] + r->q[i][1] * r->q[i][1] + r->q[i][2] * r->q[i][2] + r->q[i][3] * r->q[i][3]);
    for (int k = 0; k < 4; k++) r->q[i][k] *= n;
    memcpy(dq[i], t, 16);
    r->d[i] = nd; r->n[i] = nn;
  }
  if (mv < 0.0011f) r->still += dt; else r->still = 0;
  if (r->still > 0.45f || r->t > 12) r->asleep = 1;
}

void kxr_bones(const KxRagdoll *r, const KxRagDef *d, const V3 *piv, V3 org, M4 *out) {
  float is = 1.0f / r->s;
  for (int i = 0; i < d->nb; i++) {
    const KxrBone *b = &d->b[i];
    M4 m = kxq_mat(r->q[i], v3(0, 0, 0));
    V3 q = piv[b->bone], at;
    if (b->a == b->b && b->parent >= 0) at = m4_point(out[d->b[b->parent].bone], q); /* sztywno na końcu rodzica */
    else { V3 x; qrotv(r->q[i], d->p[b->a].off, &x); at = v3sub(v3mul(v3sub(r->p[b->a], org), is), x); if (d->p[b->a].bone != b->bone) { V3 e; qrotv(r->q[i], v3sub(q, piv[d->p[b->a].bone]), &e); at = v3add(at, e); } }
    m.m[12] = at.x - (m.m[0] * q.x + m.m[4] * q.y + m.m[8] * q.z);
    m.m[13] = at.y - (m.m[1] * q.x + m.m[5] * q.y + m.m[9] * q.z);
    m.m[14] = at.z - (m.m[2] * q.x + m.m[6] * q.y + m.m[10] * q.z);
    out[b->bone] = m;
  }
}
