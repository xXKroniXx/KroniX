/* KroniX Engine — fizyka brył sztywnych i pojazdów (patrz kx_phys.h). */
#include "kx_phys.h"
#include "../gfx/kx_ray.h"
#include "kx_coll.h"
#include <math.h>
#include <string.h>

static KxPhysWorld PW = {.gravity = {0, -9.81f, 0}, .collH = 0.6f, .collMask = 1, .substeps = 4, .iters = 6};
static KxBody B[KXP_MAXBODY];
static KxVehicle VH[KXP_MAXVEH];

KxPhysWorld *kxp_world(void) { return &PW; }

/* ---------------------------------------------------------------- kwaterniony */
static void q_from_yaw(float *q, float yaw) { q[0] = 0; q[1] = sinf(yaw * 0.5f); q[2] = 0; q[3] = cosf(yaw * 0.5f); }
static V3 q_rot(const float *q, V3 v) {
  /* v' = v + 2 w (u × v) + 2 u × (u × v) */
  V3 u = v3(q[0], q[1], q[2]);
  V3 t = v3mul(v3cross(u, v), 2.0f);
  return v3add(v3add(v, v3mul(t, q[3])), v3cross(u, t));
}
static V3 q_irot(const float *q, V3 v) { float c[4] = {-q[0], -q[1], -q[2], q[3]}; return q_rot(c, v); }
static void q_integrate(float *q, V3 w, float dt) {
  float hx = w.x * dt * 0.5f, hy = w.y * dt * 0.5f, hz = w.z * dt * 0.5f;
  float x = q[0], y = q[1], z = q[2], s = q[3];
  q[0] += hx * s + hy * z - hz * y;
  q[1] += hy * s + hz * x - hx * z;
  q[2] += hz * s + hx * y - hy * x;
  q[3] += -hx * x - hy * y - hz * z;
  float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (l > 1e-8f) for (int i = 0; i < 4; i++) q[i] /= l;
}
/* odwrotny tensor bezwładności w układzie świata razy wektor */
static V3 iinv_mul(const KxBody *b, V3 v) {
  if (b->im == 0) return v3(0, 0, 0);
  V3 l = q_irot(b->q, v);
  l = v3(l.x * b->iI.x, l.y * b->iI.y, l.z * b->iI.z);
  return q_rot(b->q, l);
}

/* ---------------------------------------------------------------- bryły */
static int alloc_body(void) {
  for (int i = 0; i < KXP_MAXBODY; i++) if (!B[i].used) { memset(&B[i], 0, sizeof B[i]); B[i].used = 1; return i; }
  return -1;
}
int kxp_box(V3 p, V3 he, float mass, float yaw) {
  int id = alloc_body();
  if (id < 0) return -1;
  KxBody *b = &B[id];
  b->shape = KXP_BOX; b->p = p; b->he = he;
  q_from_yaw(b->q, yaw);
  b->mass = mass; b->im = mass > 0 ? 1.0f / mass : 0; b->fixed = mass <= 0;
  float x = he.x * 2, y = he.y * 2, z = he.z * 2;
  if (mass > 0) b->iI = v3(12.0f / (mass * (y * y + z * z)), 12.0f / (mass * (x * x + z * z)), 12.0f / (mass * (x * x + y * y)));
  b->fric = 0.6f; b->rest = 0.15f; b->drag = 0.02f;
  return id;
}
int kxp_sphere(V3 p, float r, float mass) {
  int id = alloc_body();
  if (id < 0) return -1;
  KxBody *b = &B[id];
  b->shape = KXP_SPHERE; b->p = p; b->he = v3(r, r, r);
  q_from_yaw(b->q, 0);
  b->mass = mass; b->im = mass > 0 ? 1.0f / mass : 0; b->fixed = mass <= 0;
  if (mass > 0) { float i = 2.5f / (mass * r * r); b->iI = v3(i, i, i); }
  b->fric = 0.5f; b->rest = 0.3f; b->drag = 0.02f;
  return id;
}
void kxp_remove(int id) { if (id >= 0 && id < KXP_MAXBODY) B[id].used = 0; }
KxBody *kxp_body(int id) { return id >= 0 && id < KXP_MAXBODY && B[id].used ? &B[id] : NULL; }
void kxp_wake(int id) { KxBody *b = kxp_body(id); if (b) { b->sleeping = 0; b->sleepT = 0; } }
void kxp_reset(void) { memset(B, 0, sizeof B); memset(VH, 0, sizeof VH); }
void kxp_set_yaw(int id, float yaw) { KxBody *b = kxp_body(id); if (b) q_from_yaw(b->q, yaw); }
V3 kxp_to_world(int id, V3 lp) { KxBody *b = kxp_body(id); return b ? v3add(b->p, q_rot(b->q, lp)) : lp; }
V3 kxp_dir(int id, V3 ld) { KxBody *b = kxp_body(id); return b ? q_rot(b->q, ld) : ld; }
float kxp_yaw(int id) { V3 f = kxp_dir(id, v3(1, 0, 0)); return atan2f(-f.z, f.x); }
V3 kxp_point_vel(int id, V3 wp) { KxBody *b = kxp_body(id); return b ? v3add(b->v, v3cross(b->w, v3sub(wp, b->p))) : v3(0, 0, 0); }
M4 kxp_matrix(int id) {
  KxBody *b = kxp_body(id);
  M4 m;
  memset(&m, 0, sizeof m);
  if (!b) { m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1; return m; }
  V3 X = q_rot(b->q, v3(1, 0, 0)), Y = q_rot(b->q, v3(0, 1, 0)), Z = q_rot(b->q, v3(0, 0, 1));
  m.m[0] = X.x; m.m[1] = X.y; m.m[2] = X.z;
  m.m[4] = Y.x; m.m[5] = Y.y; m.m[6] = Y.z;
  m.m[8] = Z.x; m.m[9] = Z.y; m.m[10] = Z.z;
  m.m[12] = b->p.x; m.m[13] = b->p.y; m.m[14] = b->p.z; m.m[15] = 1;
  return m;
}
void kxp_impulse(int id, V3 point, V3 J) {
  KxBody *b = kxp_body(id);
  if (!b || b->fixed) return;
  float dv = v3len(J) * b->im;
  if (b->sleeping) { if (dv < 0.06f) return; b->sleeping = 0; b->sleepT = 0; } /* drobne impulsy nie budzą */
  else if (dv > 0.3f) b->sleepT = 0;
  b->v = v3add(b->v, v3mul(J, b->im));
  b->w = v3add(b->w, iinv_mul(b, v3cross(v3sub(point, b->p), J)));
}
void kxp_force(int id, V3 point, V3 F) {
  KxBody *b = kxp_body(id);
  if (!b || b->fixed) return;
  b->F = v3add(b->F, F);
  b->T = v3add(b->T, v3cross(v3sub(point, b->p), F));
}
void kxp_clear_impacts(void) { for (int i = 0; i < KXP_MAXBODY; i++) { B[i].impact = 0; B[i].hitStatic = 0; B[i].impactBy = -1; } }

/* ---------------------------------------------------------------- świat statyczny */
static float ground_at(float x, float y, float z) { return PW.ground ? PW.ground(PW.ctx, x, y, z) : 0.0f; }
/* normalna pochyłego terenu; uskoki (krawężniki) traktujemy jak płaskie */
static V3 ground_normal(float x, float y, float z, float g) {
  const float e = 0.25f;
  float gx = (ground_at(x + e, y, z) - ground_at(x - e, y, z)) / (2 * e), gz = (ground_at(x, y, z + e) - ground_at(x, y, z - e)) / (2 * e);
  float s2 = gx * gx + gz * gz;
  (void)g;
  if (s2 < 1e-6f || s2 > 0.8f) return v3(0, 1, 0);
  /* uskok: różnica tylko po jednej stronie */
  float mx = ground_at(x + e, y, z) + ground_at(x - e, y, z) - 2 * g, mz = ground_at(x, y, z + e) + ground_at(x, y, z - e) - 2 * g;
  if (fabsf(mx) > 0.05f || fabsf(mz) > 0.05f) return v3(0, 1, 0);
  return v3norm(v3(-gx, 1, -gz));
}
static int solid_at(int ix, int iz) { return PW.solid ? PW.solid(PW.ctx, ix, iz) : 0; }
/* wypchnięcie koła (x,z,r) z kafli-ścian: suma wektorów; 1 = kolizja */
static int wall_push(float x, float z, float r, float *ox, float *oz) {
  float px = 0, pz = 0;
  int hit = 0;
  int ix0 = (int)floorf(x - r), ix1 = (int)floorf(x + r), iz0 = (int)floorf(z - r), iz1 = (int)floorf(z + r);
  int cx = (int)floorf(x), cz = (int)floorf(z);
  if (solid_at(cx, cz)) {
    /* środek w ścianie: najkrótsza droga do wolnego sąsiada */
    float best = 1e9f, bx = 0, bz = 0;
    float dL = x - cx, dR = cx + 1 - x, dT = z - cz, dB = cz + 1 - z;
    if (!solid_at(cx - 1, cz) && dL < best) { best = dL; bx = -(dL + r); bz = 0; }
    if (!solid_at(cx + 1, cz) && dR < best) { best = dR; bx = dR + r; bz = 0; }
    if (!solid_at(cx, cz - 1) && dT < best) { best = dT; bx = 0; bz = -(dT + r); }
    if (!solid_at(cx, cz + 1) && dB < best) { best = dB; bx = 0; bz = dB + r; }
    if (best > 1e8f) return 0;
    *ox = bx; *oz = bz;
    return 1;
  }
  for (int iz = iz0; iz <= iz1; iz++)
    for (int ix = ix0; ix <= ix1; ix++) {
      if (!solid_at(ix, iz)) continue;
      float qx = x < ix ? ix : x > ix + 1 ? ix + 1 : x, qz = z < iz ? iz : z > iz + 1 ? iz + 1 : z;
      float dx = x - qx, dz = z - qz, d2 = dx * dx + dz * dz;
      if (d2 >= r * r || d2 < 1e-10f) continue;
      float d = sqrtf(d2);
      px += dx / d * (r - d); pz += dz / d * (r - d);
      hit = 1;
    }
  *ox = px; *oz = pz;
  return hit;
}

/* ---------------------------------------------------------------- kontakty */
typedef struct { int a, b; V3 p, n; float depth, j; } Contact;
#define MAXC 4096
static Contact C[MAXC];
static int nc;
static void add_contact(int a, int b, V3 p, V3 n, float depth) {
  if (nc >= MAXC) return;
  C[nc].a = a; C[nc].b = b; C[nc].p = p; C[nc].n = n; C[nc].depth = depth; C[nc].j = 0;
  nc++;
}
/* punkt bryły vs świat statyczny */
static void point_static(int id, V3 P, float r) {
  float g = ground_at(P.x, P.y, P.z);
  if (P.y - r < g) add_contact(id, -1, v3(P.x, P.y - r, P.z), ground_normal(P.x, P.y, P.z, g), g - (P.y - r));
  if (PW.barrier) {
    V3 bn;
    float bd;
    if (PW.barrier(PW.ctx, P, &bn, &bd)) add_contact(id, -1, P, bn, bd);
  }
  if (PW.level && PW.level(PW.ctx, P.x, P.y - r, P.z)) return;
  unsigned mask = PW.collMask;
  if (PW.inside) {
    V3 wn;
    float wd = 0;
    if (PW.inside(PW.ctx, id, P, &wn, &wd)) { mask |= KXC_INSIDE; if (wd > 0) add_contact(id, -1, P, wn, wd); }
  }
  float ox, oz;
  if (wall_push(P.x, P.z, r, &ox, &oz)) {
    float d = sqrtf(ox * ox + oz * oz);
    if (d > 1e-5f) add_contact(id, -1, P, v3(ox / d, 0, oz / d), d);
  }
  if (PW.coll && P.y - r < g + PW.collH) {
    float px = P.x, pz = P.z;
    if (kxc_resolve(PW.coll, &px, &pz, r + 0.01f, mask)) {
      float dx = px - P.x, dz = pz - P.z, d = sqrtf(dx * dx + dz * dz);
      if (d > 1e-5f) add_contact(id, -1, P, v3(dx / d, 0, dz / d), d);
    }
  }
}
static void body_static(int id) {
  KxBody *b = &B[id];
  if (b->shape == KXP_SPHERE) { point_static(id, b->p, b->he.x); return; }
  /* prostopadłościan: narożniki, środki dolnych krawędzi i boków (ściany łapią też „płasko”) */
  static const float S[][3] = {
    {-1, -1, -1}, {1, -1, -1}, {-1, -1, 1}, {1, -1, 1}, {-1, 1, -1}, {1, 1, -1}, {-1, 1, 1}, {1, 1, 1},
    {0, -1, -1}, {0, -1, 1}, {-1, -1, 0}, {1, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1},
    {0.5f, 0, 1}, {-0.5f, 0, 1}, {0.5f, 0, -1}, {-0.5f, 0, -1}};
  for (unsigned k = 0; k < sizeof S / sizeof S[0]; k++) {
    V3 lp = v3(S[k][0] * b->he.x, S[k][1] * b->he.y, S[k][2] * b->he.z);
    point_static(id, v3add(b->p, q_rot(b->q, lp)), 0.0f);
  }
  if (b->topHe.x > 0) for (int k = 0; k < 4; k++) /* dach: na nim leży przewrócone auto */
    point_static(id, v3add(b->p, q_rot(b->q, v3add(b->topC, v3(k & 1 ? b->topHe.x : -b->topHe.x, b->topHe.y, k & 2 ? b->topHe.z : -b->topHe.z)))), 0.0f);
}
/* bryła jako zestaw kul (do zderzeń bryła–bryła) */
static int body_spheres(const KxBody *b, V3 *c, float *r) {
  if (b->shape == KXP_SPHERE) { c[0] = b->p; *r = b->he.x; return 1; }
  float rad = fmaxf(b->he.y, b->he.z);
  if (rad > b->he.x) rad = b->he.x;
  int n = (int)ceilf((b->he.x - rad) / (rad * 0.9f)) * 2 + 1;
  if (n < 1) n = 1;
  if (n > 5) n = 5;
  for (int i = 0; i < n; i++) {
    float t = n == 1 ? 0 : -1 + 2.0f * i / (n - 1);
    c[i] = v3add(b->p, q_rot(b->q, v3(t * (b->he.x - rad), 0, 0)));
  }
  *r = rad;
  return n;
}
/* ---- prostopadłościan z prostopadłościanem: oś najmniejszego zagłębienia (SAT), potem przycięcie ściany do ściany.
 * Daje kilka punktów styku na prawdziwej powierzchni, więc zderzenie rogiem obraca, a dwa auta bok w bok nie wchodzą w siebie. */
typedef struct { V3 c, ax[3]; float h[3]; } Obb;
static Obb obb_of(const KxBody *b, int top) {
  Obb o; o.c = top ? v3add(b->p, q_rot(b->q, b->topC)) : b->p; V3 h = top ? b->topHe : b->he;
  o.ax[0] = q_rot(b->q, v3(1, 0, 0)); o.ax[1] = q_rot(b->q, v3(0, 1, 0)); o.ax[2] = q_rot(b->q, v3(0, 0, 1)); o.h[0] = h.x; o.h[1] = h.y; o.h[2] = h.z;
  return o;
}
static float obb_ext(const Obb *o, V3 l) { return o->h[0] * fabsf(v3dot(o->ax[0], l)) + o->h[1] * fabsf(v3dot(o->ax[1], l)) + o->h[2] * fabsf(v3dot(o->ax[2], l)); }
static int clip_half(V3 *p, int n, V3 l, float lim) { /* wielokąt po stronie dot(p, l) <= lim */
  V3 o[12]; int m = 0;
  for (int i = 0; i < n; i++) {
    V3 a = p[i], b = p[(i + 1) % n]; float da = v3dot(a, l) - lim, db = v3dot(b, l) - lim;
    if (da <= 0 && m < 12) o[m++] = a;
    if ((da < 0 && db > 0) || (da > 0 && db < 0)) { if (m < 12) o[m++] = v3add(a, v3mul(v3sub(b, a), da / (da - db))); }
  }
  memcpy(p, o, sizeof(V3) * m); return m;
}
static int box_box(int i, int j, const Obb *A, const Obb *B) {
  V3 d = v3sub(B->c, A->c), n = v3(0, 1, 0); float best = -1e9f; int type = -1;
  for (int k = 0; k < 6; k++) {
    V3 l = k < 3 ? A->ax[k] : B->ax[k - 3]; float t = v3dot(d, l), s = fabsf(t) - obb_ext(A, l) - obb_ext(B, l);
    if (s > 0) return 0;
    if (s > best) { best = s; n = t < 0 ? v3mul(l, -1) : l; type = k; }
  }
  for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) {
    V3 l = v3cross(A->ax[a], B->ax[b]); float q = v3len(l); if (q < 0.02f) continue;
    l = v3mul(l, 1 / q); float t = v3dot(d, l), s = fabsf(t) - obb_ext(A, l) - obb_ext(B, l);
    if (s > 0) return 0;
    if (s > best * 0.95f + 0.008f) { best = s; n = t < 0 ? v3mul(l, -1) : l; type = 6 + a * 3 + b; }
  }
  if (type >= 6) { /* krawędź o krawędź: najbliższe punkty */
    int a = (type - 6) / 3, b = (type - 6) % 3; V3 pa = A->c, pb = B->c, u = A->ax[a], w = B->ax[b];
    for (int k = 0; k < 3; k++) { if (k != a) pa = v3add(pa, v3mul(A->ax[k], v3dot(A->ax[k], n) > 0 ? A->h[k] : -A->h[k])); if (k != b) pb = v3add(pb, v3mul(B->ax[k], v3dot(B->ax[k], n) > 0 ? -B->h[k] : B->h[k])); }
    V3 r = v3sub(pa, pb); float uw = v3dot(u, w), den = 1 - uw * uw, ru = v3dot(r, u), rw = v3dot(r, w), s = den > 1e-6f ? (uw * rw - ru) / den : 0, t = den > 1e-6f ? (rw - uw * ru) / den : 0;
    add_contact(i, j, v3mul(v3add(v3add(pa, v3mul(u, s)), v3add(pb, v3mul(w, t))), 0.5f), v3mul(n, -1), -best);
    return 1;
  }
  const Obb *R = type < 3 ? A : B, *I = type < 3 ? B : A; V3 rn = type < 3 ? n : v3mul(n, -1); int ra = type % 3, ia = 0; float m = 0, sg = 1;
  for (int k = 0; k < 3; k++) { float t = v3dot(I->ax[k], rn); if (fabsf(t) > m) { m = fabsf(t); ia = k; sg = t > 0 ? -1 : 1; } } /* ściana drugiej bryły najbardziej zwrócona ku pierwszej */
  int i1 = (ia + 1) % 3, i2 = (ia + 2) % 3; V3 c = v3add(I->c, v3mul(I->ax[ia], sg * I->h[ia])), e1 = v3mul(I->ax[i1], I->h[i1]), e2 = v3mul(I->ax[i2], I->h[i2]);
  V3 P[12] = {v3add(v3add(c, e1), e2), v3add(v3sub(c, e1), e2), v3sub(v3sub(c, e1), e2), v3sub(v3add(c, e1), e2)}; int np = 4;
  for (int k = 1; k < 3 && np; k++) { V3 l = R->ax[(ra + k) % 3]; float h = R->h[(ra + k) % 3], o = v3dot(R->c, l); np = clip_half(P, np, l, o + h); if (np) np = clip_half(P, np, v3mul(l, -1), h - o); }
  float face = v3dot(R->c, rn) + R->h[ra]; int added = 0;
  for (int k = 0; k < np; k++) { float dep = face - v3dot(P[k], rn); if (dep < -0.004f) continue; if (dep < 0) dep = 0; add_contact(i, j, v3add(P[k], v3mul(rn, dep * 0.5f)), v3mul(n, -1), dep); added++; }
  if (!added) add_contact(i, j, v3mul(v3add(A->c, B->c), 0.5f), v3mul(n, -1), -best);
  return 1;
}
static void sphere_box(int i, int j, V3 c, float r, const Obb *o, int flip) { /* i = kula, j = pudło; flip: pudło jest pierwszą bryłą kontaktu */
  V3 d = v3sub(c, o->c), q = o->c; float in = 1e9f; V3 nn = v3(0, 1, 0); int out = 0;
  for (int k = 0; k < 3; k++) { float t = v3dot(d, o->ax[k]), h = o->h[k]; if (t > h) { t = h; out = 1; } else if (t < -h) { t = -h; out = 1; } else if (h - fabsf(t) < in) { in = h - fabsf(t); nn = t < 0 ? v3mul(o->ax[k], -1) : o->ax[k]; } q = v3add(q, v3mul(o->ax[k], t)); }
  float dep; if (out) { V3 e = v3sub(c, q); float l = v3len(e); if (l >= r) return; nn = l > 1e-5f ? v3mul(e, 1 / l) : nn; dep = r - l; } else dep = r + in;
  if (flip) add_contact(j, i, q, v3mul(nn, -1), dep); else add_contact(i, j, q, nn, dep);
}
static float body_reach(const KxBody *b) { if (b->shape == KXP_SPHERE) return b->he.x; float r = v3len(b->he), t; if (b->topHe.x > 0 && (t = v3len(b->topC) + v3len(b->topHe)) > r) r = t; return r; }
static void body_body(int i, int j) {
  KxBody *a = &B[i], *b = &B[j];
  if (a->noCollide && a->noCollide == b->noCollide) return;
  V3 d = v3sub(b->p, a->p); float rr = body_reach(a) + body_reach(b);
  if (v3dot(d, d) > rr * rr) return;
  if (a->shape == KXP_SPHERE && b->shape == KXP_SPHERE) { float l = v3len(d), pen = rr - l; V3 n = l > 1e-5f ? v3mul(d, -1 / l) : v3(0, 1, 0); if (pen > 0) add_contact(i, j, v3add(a->p, v3mul(n, -a->he.x)), n, pen); return; }
  for (int x = 0; x < (a->shape != KXP_SPHERE && a->topHe.x > 0 ? 2 : 1); x++)
    for (int y = 0; y < (b->shape != KXP_SPHERE && b->topHe.x > 0 ? 2 : 1); y++) {
      if (a->shape == KXP_SPHERE) { Obb o = obb_of(b, y); sphere_box(i, j, a->p, a->he.x, &o, 0); }
      else if (b->shape == KXP_SPHERE) { Obb o = obb_of(a, x); sphere_box(j, i, b->p, b->he.x, &o, 1); }
      else { Obb o = obb_of(a, x), q = obb_of(b, y); box_box(i, j, &o, &q); }
    }
}

/* rozwiązanie kontaktu: impuls w kierunku normalnej + tarcie Coulomba */
static void solve_contact(Contact *k, float dt, int first) {
  KxBody *a = &B[k->a], *b = k->b >= 0 ? &B[k->b] : NULL;
  V3 ra = v3sub(k->p, a->p), rb = b ? v3sub(k->p, b->p) : v3(0, 0, 0);
  V3 va = v3add(a->v, v3cross(a->w, ra));
  V3 vb = b ? v3add(b->v, v3cross(b->w, rb)) : v3(0, 0, 0);
  V3 rv = v3sub(va, vb);
  float vn = v3dot(rv, k->n);
  if (vn > 0) return;
  float ima = a->fixed ? 0 : a->im, imb = b && !b->fixed ? b->im : 0;
  V3 ta = v3cross(iinv_mul(a, v3cross(ra, k->n)), ra);
  V3 tb = b ? v3cross(iinv_mul(b, v3cross(rb, k->n)), rb) : v3(0, 0, 0);
  float den = ima + imb + v3dot(k->n, v3add(ta, tb));
  if (den < 1e-9f) return;
  float e = first && vn < -1.0f ? fmaxf(a->rest, b ? b->rest : 0.1f) : 0.0f;
  (void)dt; /* zagłębienie korygowane osobno (correct_positions) */
  float jn = -(1 + e) * vn / den;
  if (jn < 0) jn = 0;
  V3 J = v3mul(k->n, jn);
  kxp_impulse(k->a, k->p, J);
  if (b) kxp_impulse(k->b, k->p, v3mul(J, -1));
  a->touching = 1;
  if (b) b->touching = 1;
  k->j += jn;
  if (first && !b) a->hitStatic = 1;
  /* tarcie */
  V3 vt = v3sub(rv, v3mul(k->n, vn));
  float vtl = v3len(vt);
  if (vtl < 1e-5f) return;
  V3 t = v3mul(vt, 1.0f / vtl);
  V3 tta = v3cross(iinv_mul(a, v3cross(ra, t)), ra);
  V3 ttb = b ? v3cross(iinv_mul(b, v3cross(rb, t)), rb) : v3(0, 0, 0);
  float dent = ima + imb + v3dot(t, v3add(tta, ttb));
  if (dent < 1e-9f) return;
  float mu = b ? sqrtf(a->fric * b->fric) : a->fric;
  float jt = fminf(vtl / dent, mu * jn);
  kxp_impulse(k->a, k->p, v3mul(t, -jt));
  if (b) kxp_impulse(k->b, k->p, v3mul(t, jt));
}
/* zderzenie to suma impulsów wszystkich punktów styku tej samej pary: siła, środek i kierunek dla dźwięku i wgnieceń */
static void collect_impacts(void) {
  for (int i = 0; i < nc;) {
    int e = i; float sum = 0; V3 p = v3(0, 0, 0), n = v3(0, 0, 0); KxBody *a = &B[C[i].a];
    for (; e < nc && C[e].a == C[i].a && C[e].b == C[i].b; e++) { if (C[e].b < 0 && C[e].n.y > 0.7f && a->tag) continue; /* koła i podwozie na ziemi to nie zderzenie */ sum += C[e].j; p = v3add(p, v3mul(C[e].p, C[e].j)); n = v3add(n, v3mul(C[e].n, C[e].j)); }
    if (sum > 0) {
      p = v3mul(p, 1 / sum); n = v3norm(n); KxBody *b = C[i].b >= 0 ? &B[C[i].b] : NULL;
      if (sum > a->impact) { a->impact = sum; a->impactP = p; a->impactN = n; a->impactBy = C[i].b; }
      if (b && sum > b->impact) { b->impact = sum; b->impactP = p; b->impactN = v3mul(n, -1); b->impactBy = C[i].a; }
    }
    i = e;
  }
}
static V3 PD[KXP_MAXBODY]; /* przesunięcia z bieżącej korekcji: kolejny punkt styku tej samej pary poprawia tylko to, co zostało */
static void correct_positions(void) {
  for (int i = 0; i < nc; i++) { PD[C[i].a] = v3(0, 0, 0); if (C[i].b >= 0) PD[C[i].b] = v3(0, 0, 0); }
  for (int it = 0; it < 2; it++)
    for (int i = 0; i < nc; i++) {
      Contact *k = &C[i];
      KxBody *a = &B[k->a], *b = k->b >= 0 ? &B[k->b] : NULL;
      float dep = k->depth - v3dot(k->n, b ? v3sub(PD[k->a], PD[k->b]) : PD[k->a]), corr = fmaxf(0, dep - 0.003f) * 0.6f;
      if (corr <= 0) continue;
      float ima = a->fixed ? 0 : a->im, imb = b && !b->fixed ? b->im : 0;
      float s = ima + imb;
      if (s <= 0) continue;
      PD[k->a] = v3add(PD[k->a], v3mul(k->n, corr * ima / s));
      if (b) PD[k->b] = v3sub(PD[k->b], v3mul(k->n, corr * imb / s));
    }
  for (int i = 0; i < nc; i++) { KxBody *a = &B[C[i].a]; a->p = v3add(a->p, PD[C[i].a]); PD[C[i].a] = v3(0, 0, 0); if (C[i].b >= 0) { a = &B[C[i].b]; a->p = v3add(a->p, PD[C[i].b]); PD[C[i].b] = v3(0, 0, 0); } }
}

/* ---------------------------------------------------------------- pojazdy */
int kxv_create(V3 pos, float yaw, V3 he, float mass, const KxVehicle *t) {
  int vi = -1;
  for (int i = 0; i < KXP_MAXVEH; i++) if (!VH[i].used) { vi = i; break; }
  if (vi < 0) return -1;
  int body = kxp_box(pos, he, mass, yaw);
  if (body < 0) return -1;
  VH[vi] = *t;
  VH[vi].used = 1; VH[vi].body = body;
  KxBody *b = &B[body];
  b->fric = 0.35f; b->rest = 0.08f; b->drag = 0.0f;
  b->tag = 1; b->user = &VH[vi];
  if (VH[vi].gripScale <= 0) VH[vi].gripScale = 1;
  if (VH[vi].power <= 0) VH[vi].power = 1;
  kxv_settle(vi);
  return vi;
}
KxVehicle *kxv(int id) { return id >= 0 && id < KXP_MAXVEH && VH[id].used ? &VH[id] : NULL; }
void kxv_remove(int id) { KxVehicle *v = kxv(id); if (v) { kxp_remove(v->body); v->used = 0; } }

/* ---------------------------------------------------------------- woda: wyporność pięciu słupów bryły, opór i nurt */
static void body_float(KxBody *b) {
  static const float S[5][2] = {{0.8f, 0.8f}, {0.8f, -0.8f}, {-0.8f, 0.8f}, {-0.8f, -0.8f}, {0, 0}};
  float g = -PW.gravity.y, sum = 0, buoy = b->buoy > 0 ? b->buoy : 1.6f; int ball = b->shape == KXP_SPHERE;
  V3 he = ball ? v3(b->he.x, b->he.x, b->he.x) : b->he; float H = 2 * fmaxf(he.y, 0.03f);
  for (int k = 0; k < 5; k++) {
    V3 r = q_rot(b->q, v3(S[k][0] * he.x, 0, S[k][1] * he.z)), P = v3add(b->p, r); float vx = 0, vz = 0, lv = PW.water(PW.ctx, P.x, P.z, &vx, &vz);
    float d = (lv - (P.y - H * 0.5f)) / H; if (d <= 0) continue; if (d > 1) d = 1;
    sum += d; V3 v = v3add(b->v, v3cross(b->w, r)); v.x -= vx; v.z -= vz;
    float m = b->mass * 0.2f * d, sp = sqrtf(v3dot(v, v)), kh = 0.9f + 0.55f * sp, kv = 2.2f + 0.8f * sp; if (kh > 12) kh = 12; if (kv > 14) kv = 14;
    V3 F = v3(-v.x * m * kh, m * g * buoy * (1 - b->trim * S[k][0]) - v.y * m * kv, -v.z * m * kh);
    b->F = v3add(b->F, F); b->T = v3add(b->T, v3cross(r, F));
  }
  b->wet = sum * 0.2f; if (sum > 0) b->T = v3sub(b->T, v3mul(b->w, b->mass * 0.35f * b->wet * (he.x * he.x + he.z * he.z)));
}
/* ---------------------------------------------------------------- krok symulacji */
void kxp_step(float dt) {
  int ns = PW.substeps > 0 ? PW.substeps : 4;
  float h = dt / ns;
  for (int s = 0; s < ns; s++) {
    for (int i = 0; i < KXP_MAXVEH; i++) {
      if (!VH[i].used || !B[VH[i].body].used) continue;
      KxVehicle *v = &VH[i];
      if (fabsf(v->throttle) > 0.01f || (fabsf(v->steerIn) > 0.01f && v->on)) kxp_wake(v->body); /* stojące na hamulcu może spać */
      if (!B[v->body].sleeping) kxv_forces(v, h);
    }
    if (PW.water) for (int i = 0; i < KXP_MAXBODY; i++) if (B[i].used && !B[i].fixed && !B[i].sleeping) body_float(&B[i]);
    /* całkowanie prędkości */
    for (int i = 0; i < KXP_MAXBODY; i++) {
      KxBody *b = &B[i];
      if (!b->used || b->fixed || b->sleeping) { if (b->used) { b->F = b->T = v3(0, 0, 0); } continue; }
      b->v = v3add(b->v, v3mul(v3add(PW.gravity, v3mul(b->F, b->im)), h));
      b->w = v3add(b->w, iinv_mul(b, v3mul(b->T, h)));
      b->F = b->T = v3(0, 0, 0);
    }
    /* kontakty */
    nc = 0;
    for (int i = 0; i < KXP_MAXBODY; i++) {
      if (!B[i].used || B[i].fixed || B[i].sleeping) continue;
      body_static(i);
      for (int j = 0; j < KXP_MAXBODY; j++) {
        if (j == i || !B[j].used) continue;
        if (!B[j].sleeping && !B[j].fixed && j < i) continue; /* para aktywna–aktywna tylko raz */
        body_body(i, j);
      }
    }
    int it = PW.iters > 0 ? PW.iters : 6;
    for (int k = 0; k < it; k++)
      for (int i = 0; i < nc; i++) solve_contact(&C[i], h, k == 0);
    collect_impacts();
    correct_positions();
    /* całkowanie pozycji, tłumienie, usypianie */
    for (int i = 0; i < KXP_MAXBODY; i++) {
      KxBody *b = &B[i];
      if (!b->used || b->fixed || b->sleeping) continue;
      b->p = v3add(b->p, v3mul(b->v, h));
      q_integrate(b->q, b->w, h);
      float ld = 1.0f - b->drag * h, ad = 1.0f - (0.25f + b->drag) * h;
      b->v = v3mul(b->v, ld);
      b->w = v3mul(b->w, ad);
      /* bryła leżąca na czymś i prawie nieruchoma: tłumienie toczenia/drgań (tarcie spoczynkowe) */
      if (b->touching && b->tag == 0 && v3dot(b->v, b->v) < 0.09f && v3dot(b->w, b->w) < 0.4f) {
        b->w = v3mul(b->w, 0.9f);
        b->v = v3(b->v.x * 0.95f, b->v.y, b->v.z * 0.95f);
      }
      b->touching = 0;
      if (s == ns - 1) {
        float e = v3dot(b->v, b->v) + v3dot(b->w, b->w) * 0.3f;
        if (e < 0.01f) { b->sleepT += dt; if (b->sleepT > 0.6f) { b->sleeping = 1; b->v = b->w = v3(0, 0, 0); } }
        else b->sleepT = 0;
      }
      /* bezpiecznik: bryła pod ziemią (np. teleport) wraca na powierzchnię */
      float g = ground_at(b->p.x, b->p.y, b->p.z);
      if (b->p.y < g - 2.0f) { b->p.y = g + b->he.y + 0.05f; b->v = v3(0, 0, 0); }
    }
  }
}

/* ---------------------------------------------------------------- postacie (kinematyczne kule) */
V3 kxp_push_sphere(V3 c, float r, V3 vel, float mass) {
  V3 out = v3(0, 0, 0);
  for (int i = 0; i < KXP_MAXBODY; i++) {
    KxBody *b = &B[i];
    if (!b->used || b->walkIn) continue;
    V3 cs[5];
    float rs;
    int n = body_spheres(b, cs, &rs);
    for (int k = 0; k < n; k++) {
      V3 d = v3sub(c, cs[k]);
      d.y *= 0.6f; /* postać to raczej walec */
      float dl = v3len(d), pen = r + rs - dl;
      if (pen <= 0 || dl < 1e-5f) continue;
      V3 nrm = v3mul(d, 1.0f / dl);
      /* lekka bryła ustępuje postaci, ciężka (auto) zatrzymuje postać */
      float share = b->fixed ? 0 : mass / (mass + b->mass);
      if (!b->fixed) {
        V3 pv = kxp_point_vel(i, cs[k]);
        float rel = v3dot(v3sub(vel, pv), v3mul(nrm, -1));
        if (rel > 0) kxp_impulse(i, cs[k], v3mul(nrm, -rel * mass * 0.6f));
        b->p = v3sub(b->p, v3mul(nrm, pen * share));
      }
      out = v3add(out, v3mul(nrm, pen * (1 - share)));
    }
  }
  return out;
}
int kxp_ray(V3 a, V3 b, int (*want)(int id), float kx, float *t, V3 *n) {
  int best = -1; V3 d = v3sub(b, a); float len = v3len(d); if (len < 1e-6f) return -1;
  for (int i = 0; i < KXP_MAXBODY; i++) {
    const KxBody *q = &B[i]; if (!q->used) continue;
    float r = (q->shape == KXP_SPHERE ? q->he.x : v3len(q->he)) * fmaxf(kx, 1) + v3len(q->topC); V3 m = v3sub(q->p, a);
    float s = v3dot(m, d) / (len * len); s = s < 0 ? 0 : s > 1 ? 1 : s; V3 w = v3sub(m, v3mul(d, s)); if (v3dot(w, w) > r * r || (want && !want(i))) continue;
    V3 p = v3((a.x - q->p.x) / kx, a.y - q->p.y, (a.z - q->p.z) / kx), e = v3((b.x - q->p.x) / kx, b.y - q->p.y, (b.z - q->p.z) / kx), nn;
    if (q->shape == KXP_SPHERE) { if (kxray_capsule(p, e, v3(0, 0, 0), v3(0, 0, 0), q->he.x, t, &nn)) { best = i; if (n) *n = nn; } continue; }
    M4 R = kxp_matrix(i); V3 X = v3(R.m[0], R.m[1], R.m[2]), Y = v3(R.m[4], R.m[5], R.m[6]), Z = v3(R.m[8], R.m[9], R.m[10]);
    V3 la = v3(v3dot(p, X), v3dot(p, Y), v3dot(p, Z)), lb = v3(v3dot(e, X), v3dot(e, Y), v3dot(e, Z)); int hit = kxray_box(la, lb, v3mul(q->he, -1), q->he, t, &nn);
    if (q->topHe.x > 0) hit |= kxray_box(la, lb, v3sub(q->topC, q->topHe), v3add(q->topC, q->topHe), t, &nn);
    if (hit) { best = i; if (n) *n = v3add(v3mul(X, nn.x), v3add(v3mul(Y, nn.y), v3mul(Z, nn.z))); }
  }
  return best;
}
int kxp_query_sphere(V3 c, float r, int skip) {
  int best = -1;
  float bd = 1e9f;
  for (int i = 0; i < KXP_MAXBODY; i++) {
    if (!B[i].used || i == skip) continue;
    V3 cs[5];
    float rs;
    int n = body_spheres(&B[i], cs, &rs);
    for (int k = 0; k < n; k++) {
      float d = v3len(v3sub(c, cs[k])) - rs;
      if (d < r && d < bd) { bd = d; best = i; }
    }
  }
  return best;
}
