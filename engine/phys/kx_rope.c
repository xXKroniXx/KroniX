/* KroniX Engine — miękki wąż, lina, kabel. Opis w kx_rope.h. */
#include <string.h>
#include "kx_rope.h"

void kxrope_init(KxRope *r, int n, V3 a, V3 b, float len, float radius) {
  memset(r, 0, sizeof *r);
  r->n = n < 4 ? 4 : n > KXR_MAXN ? KXR_MAXN : n; r->len = len; r->r = radius; r->damp = 0.05f; r->bend = 0.35f; r->g = 5.2f;
  float d = v3len(v3sub(b, a)), sag = len > d ? sqrtf((len * len - d * d) * 0.25f) * 0.8f : 0;
  for (int i = 0; i < r->n; i++) {
    float t = i / (float)(r->n - 1); V3 p = v3add(a, v3mul(v3sub(b, a), t)); p.y -= sag * 4 * t * (1 - t);
    r->p[i] = r->o[i] = r->s[i] = p;
  }
}
KxrSolid kxrope_box(const M4 *m, V3 mn, V3 mx) {
  KxrSolid k; memset(&k, 0, sizeof k); V3 c = v3mul(v3add(mn, mx), 0.5f); const float *f = m->m;
  k.c = v3(f[0] * c.x + f[4] * c.y + f[8] * c.z + f[12], f[1] * c.x + f[5] * c.y + f[9] * c.z + f[13], f[2] * c.x + f[6] * c.y + f[10] * c.z + f[14]);
  for (int i = 0; i < 3; i++) k.ax[i] = v3norm(v3(f[i * 4], f[i * 4 + 1], f[i * 4 + 2]));
  k.h = v3mul(v3sub(mx, mn), 0.5f);
  return k;
}
KxrSolid kxrope_cyl(V3 base, float radius, float h) {
  KxrSolid k; memset(&k, 0, sizeof k); k.cyl = 1; k.c = v3(base.x, base.y + h / 2, base.z); k.h = v3(radius, h / 2, radius);
  return k;
}
/* wypchnięcie punktu z bryły najkrótszą drogą; z góry pudła chętniej do góry, żeby wąż kładł się na dachu, a nie przeskakiwał przez auto */
static int push(const KxrSolid *k, float r, V3 *p) {
  V3 d = v3sub(*p, k->c);
  if (k->cyl) {
    float q = d.x * d.x + d.z * d.z, R = k->h.x + r;
    if (fabsf(d.y) > k->h.y + r || q >= R * R) return 0;
    float l = sqrtf(q), up = k->h.y + r - d.y;
    if (up < R - l) { p->y += up; return 1; }
    if (l < 1e-5f) { d.x = 1; l = 1; }
    p->x = k->c.x + d.x / l * R; p->z = k->c.z + d.z / l * R;
    return 1;
  }
  float u[3], best = 1e9f, H[3] = {k->h.x + r, k->h.y + r, k->h.z + r}; int bi = 0, bs = 1;
  for (int i = 0; i < 3; i++) {
    u[i] = v3dot(d, k->ax[i]); if (fabsf(u[i]) >= H[i]) return 0;
    for (int s = -1; s <= 1; s += 2) { float e = H[i] - u[i] * s; if (i == 1) e *= s > 0 ? 0.6f : 6.0f; if (e < best) { best = e; bi = i; bs = s; } }
  }
  *p = v3add(*p, v3mul(k->ax[bi], bs * (H[bi] - u[bi] * bs)));
  return 1;
}
void kxrope_step(KxRope *r, V3 a, V3 b, float dt, const KxrSolid *sol, int nsol, KxrGround ground, void *ctx) {
  int n = r->n; float seg = r->len / (n - 1), mv = 0, keep = 1 - r->damp; V3 a1 = v3add(a, v3mul(r->ta, seg)), b1 = v3add(b, v3mul(r->tb, seg));
  int fa = v3len(r->ta) > 0.1f, fb = v3len(r->tb) > 0.1f;
  memcpy(r->s, r->p, sizeof(V3) * (size_t)n);
  for (int i = 0; i < n; i++) {
    V3 v = v3mul(v3sub(r->p[i], r->o[i]), keep); float l = v3len(v), cap = 0.12f; if (l > cap) v = v3mul(v, cap / l);
    r->o[i] = r->p[i]; r->p[i] = v3add(r->p[i], v); r->p[i].y -= r->g * dt * dt;
  }
  float gy[KXR_MAXN]; for (int i = 0; i < n; i++) gy[i] = ground ? ground(ctx, r->p[i].x, r->p[i].y, r->p[i].z) + r->r : -1e9f;
  for (int it = 0; it < 14; it++) {
    r->p[0] = a; r->p[n - 1] = b; if (fa) r->p[1] = a1; if (fb) r->p[n - 2] = b1;
    for (int q = 0; q < n - 1; q++) { /* na przemian od obu końców: naciąg rozchodzi się równo */
      int i = it & 1 ? n - 2 - q : q; V3 d = v3sub(r->p[i + 1], r->p[i]); float l = v3len(d) + 1e-6f, e = (l - seg) / l;
      float wa = i <= (fa ? 1 : 0) ? 0 : 1, wb = i + 1 >= n - (fb ? 2 : 1) ? 0 : 1; if (wa + wb == 0) continue;
      e /= wa + wb; r->p[i] = v3add(r->p[i], v3mul(d, e * wa)); r->p[i + 1] = v3sub(r->p[i + 1], v3mul(d, e * wb));
    }
    if (r->bend > 0) for (int i = 1; i < n - 1; i++) { /* guma prostuje się na zgięciach */
      V3 m = v3sub(v3mul(v3add(r->p[i - 1], r->p[i + 1]), 0.5f), r->p[i]); float l = v3len(m), lim = seg * 0.22f; if (l <= lim) continue;
      m = v3mul(m, r->bend * 0.5f * (l - lim) / l); r->p[i] = v3add(r->p[i], m); if (i > 1) r->p[i - 1] = v3sub(r->p[i - 1], v3mul(m, 0.5f)); if (i < n - 2) r->p[i + 1] = v3sub(r->p[i + 1], v3mul(m, 0.5f));
    }
    if (it % 3 == 2) for (int i = 1; i < n - 1; i++) {
      for (int k = 0; k < nsol; k++) if (push(&sol[k], r->r, &r->p[i])) r->o[i] = v3add(r->o[i], v3mul(v3sub(r->p[i], r->o[i]), 0.25f)); /* tarcie */
      if (r->p[i].y < gy[i]) { r->p[i].y = gy[i]; r->o[i].x += (r->p[i].x - r->o[i].x) * 0.30f; r->o[i].z += (r->p[i].z - r->o[i].z) * 0.30f; }
    }
  }
  r->p[0] = a; r->p[n - 1] = b;
  for (int i = 0; i < n; i++) mv = fmaxf(mv, v3len(v3sub(r->p[i], r->s[i])));
  r->still = mv < 0.0006f ? r->still + 1 : 0;
}
void kxrope_settle(KxRope *r, V3 a, V3 b, int steps, const KxrSolid *sol, int nsol, KxrGround ground, void *ctx) {
  float d = r->damp; r->damp = 0.12f;
  for (int i = 0; i < steps; i++) kxrope_step(r, a, b, 1 / 60.0f, sol, nsol, ground, ctx);
  r->damp = d; memcpy(r->o, r->p, sizeof r->o); memcpy(r->s, r->p, sizeof r->s);
}
float kxrope_tension(const KxRope *r) {
  float l = 0; for (int i = 1; i < r->n; i++) l += v3len(v3sub(r->p[i], r->p[i - 1]));
  return l / (r->len + 1e-6f);
}

/* ---------------------------------------------------------------- rysowanie: węzeł = kość, między węzłami skóra miesza dwie kości */
#define RINGS 4
GMesh kxrope_mesh(int n, int sides, uint32_t col, int layer) {
  MB b; mb_init(&b);
  int rows = (n - 1) * RINGS + 1; if (sides > 24) sides = 24;
  for (int k = 0; k < rows - 1; k++) for (int s = 0; s < sides; s++) {
    static const uint8_t Q[6][2] = {{0, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {1, 1}};
    Vert *v = mb_push(&b, 6);
    for (int c = 0; c < 6; c++, v++) {
      int row = k + Q[c][0], sd = s + Q[c][1], i = row / RINGS; float t = (row % RINGS) / (float)RINGS, a = sd * 6.2831853f / sides;
      if (i >= n - 1) { i = n - 2; t = 1; }
      memset(v, 0, sizeof *v); v->p[0] = v->n[0] = cosf(a); v->p[1] = v->n[1] = sinf(a); v->p[2] = i + t;
      v->uv[0] = sd / (float)sides; v->uv[1] = row * 0.35f; v->uv[2] = (float)layer;
      v->c[0] = (uint8_t)(col >> 16); v->c[1] = (uint8_t)(col >> 8); v->c[2] = (uint8_t)col;
      v->bone = (uint8_t)i; v->bone2 = (uint8_t)(i + 1); v->w2 = (uint8_t)(255 * t * t * (3 - 2 * t) + 0.5f);
    }
  }
  GMesh g = gm_upload(&b); mb_free(&b);
  return g;
}
void kxrope_draw(const KxRope *r, const GMesh *tube, float alpha, V3 a, V3 b, uint32_t tint) {
  M4 bn[KXR_MAXN], id = m4_identity(); V3 p[KXR_MAXN], u = v3(0, 0, 0); int n = r->n, m = n / 3;
  for (int i = 0; i < n; i++) p[i] = v3add(r->s[i], v3mul(v3sub(r->p[i], r->s[i]), alpha));
  V3 ea = v3sub(a, p[0]), eb = v3sub(b, p[n - 1]); /* końce trzymają się dłoni i mocowania dokładnie w tej klatce */
  for (int i = 0; i < m; i++) { float w = 1 - i / (float)m; w = w * w * (3 - 2 * w); p[i] = v3add(p[i], v3mul(ea, w)); p[n - 1 - i] = v3add(p[n - 1 - i], v3mul(eb, w)); }
  for (int i = 0; i < n; i++) {
    V3 d = v3sub(p[i < n - 1 ? i + 1 : i], p[i ? i - 1 : 0]); float len = v3len(d) / (i && i < n - 1 ? 2 : 1); V3 t = v3norm(d);
    if (!i && v3len(r->ta) > 0.1f) t = r->ta; if (i == n - 1 && v3len(r->tb) > 0.1f) t = v3mul(r->tb, -1);
    if (!i) u = fabsf(t.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
    u = v3norm(v3sub(u, v3mul(t, v3dot(u, t)))); V3 v = v3cross(t, u); /* rama przenoszona równolegle: bez skręcania */
    float *f = bn[i].m, z = (float)i;
    f[0] = u.x * r->r; f[1] = u.y * r->r; f[2] = u.z * r->r; f[3] = 0; f[4] = v.x * r->r; f[5] = v.y * r->r; f[6] = v.z * r->r; f[7] = 0;
    f[8] = t.x * len; f[9] = t.y * len; f[10] = t.z * len; f[11] = 0; f[12] = p[i].x - f[8] * z; f[13] = p[i].y - f[9] * z; f[14] = p[i].z - f[10] * z; f[15] = 1;
  }
  r_draw_bones(tube, &id, bn, n, tint);
}
