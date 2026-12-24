/* KroniX Engine — fizyka brył sztywnych i pojazdów (patrz kx_phys.h). */
#include "kx_phys.h"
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
void kxp_clear_impacts(void) { for (int i = 0; i < KXP_MAXBODY; i++) { B[i].impact = 0; B[i].hitStatic = 0; } }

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
typedef struct { int a, b; V3 p, n; float depth; } Contact;
#define MAXC 4096
static Contact C[MAXC];
static int nc;
static void add_contact(int a, int b, V3 p, V3 n, float depth) {
  if (nc >= MAXC) return;
  C[nc].a = a; C[nc].b = b; C[nc].p = p; C[nc].n = n; C[nc].depth = depth;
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
  float ox, oz;
  if (wall_push(P.x, P.z, r, &ox, &oz)) {
    float d = sqrtf(ox * ox + oz * oz);
    if (d > 1e-5f) add_contact(id, -1, P, v3(ox / d, 0, oz / d), d);
  }
  if (PW.coll && P.y - r < g + PW.collH) {
    float px = P.x, pz = P.z;
    if (kxc_resolve(PW.coll, &px, &pz, r + 0.01f, PW.collMask)) {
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
static void body_body(int i, int j) {
  KxBody *a = &B[i], *b = &B[j];
  if (a->noCollide && a->noCollide == b->noCollide) return;
  float ra0 = v3len(a->he), rb0 = v3len(b->he);
  V3 d = v3sub(b->p, a->p);
  if (v3dot(d, d) > (ra0 + rb0) * (ra0 + rb0)) return;
  V3 ca[5], cb[5];
  float ra, rb;
  int na = body_spheres(a, ca, &ra), nb = body_spheres(b, cb, &rb);
  /* najgłębsza para kul daje jeden kontakt */
  float best = 0;
  V3 bn = v3(0, 1, 0), bp = a->p;
  for (int x = 0; x < na; x++)
    for (int y = 0; y < nb; y++) {
      V3 dd = v3sub(cb[y], ca[x]);
      float dl = v3len(dd), pen = ra + rb - dl;
      if (pen <= best) continue;
      best = pen;
      bn = dl > 1e-5f ? v3mul(dd, -1.0f / dl) : v3(0, 1, 0); /* normalna od b do a */
      bp = v3add(ca[x], v3mul(dd, ra / (ra + rb)));
    }
  if (best > 0) add_contact(i, j, bp, bn, best);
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
  if (first) {
    if (jn > a->impact) { a->impact = jn; a->impactP = k->p; a->impactN = k->n; }
    if (b && jn > b->impact) { b->impact = jn; b->impactP = k->p; b->impactN = v3mul(k->n, -1); }
    if (!b) a->hitStatic = 1;
  }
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
static void correct_positions(void) {
  for (int i = 0; i < nc; i++) {
    Contact *k = &C[i];
    KxBody *a = &B[k->a], *b = k->b >= 0 ? &B[k->b] : NULL;
    float corr = fmaxf(0, k->depth - 0.003f) * 0.8f;
    if (corr <= 0) continue;
    float ima = a->fixed ? 0 : a->im, imb = b && !b->fixed ? b->im : 0;
    float s = ima + imb;
    if (s <= 0) continue;
    a->p = v3add(a->p, v3mul(k->n, corr * ima / s));
    if (b) b->p = v3sub(b->p, v3mul(k->n, corr * imb / s));
  }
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
  return vi;
}
KxVehicle *kxv(int id) { return id >= 0 && id < KXP_MAXVEH && VH[id].used ? &VH[id] : NULL; }
void kxv_remove(int id) { KxVehicle *v = kxv(id); if (v) { kxp_remove(v->body); v->used = 0; } }

float kxv_steer_limit(const KxVehicle *v, float speed) { return v->maxSteer / (1.0f + fabsf(speed) * (v->steerFade > 0 ? v->steerFade : 0.09f)); }

/* siły zawieszenia i opon (wywoływane w każdym podkroku przed całkowaniem) */
static void vehicle_forces(KxVehicle *v, float dt) {
  KxBody *b = &B[v->body];
  V3 up = q_rot(b->q, v3(0, 1, 0)), fwd = q_rot(b->q, v3(1, 0, 0));
  float vlong = v3dot(b->v, fwd);
  v->speed = vlong;
  v->lateral = v3dot(b->v, q_rot(b->q, v3(0, 0, 1)));
  /* kierownica: mniejszy skręt przy prędkości, ograniczona szybkość obracania */
  float want = v->steerIn * kxv_steer_limit(v, vlong);
  float ds = want - v->steer, rate = 2.6f * dt;
  v->steer += ds > rate ? rate : ds < -rate ? -rate : ds;
  /* skrzynia automatyczna (bieg z prędkości) i obroty silnika */
  float sp = fabsf(vlong);
  int g = 0;
  while (g < v->ngears - 1 && sp > v->gearTop[g] * 0.92f) g++;
  v->gear = vlong < -0.3f && v->throttle < 0 ? -1 : g + 1;
  float lo = g > 0 ? v->gearTop[g - 1] * 0.7f : 0, hi = v->gearTop[g];
  v->rpm = fminf(1.0f, 0.18f + 0.82f * (sp - lo) / fmaxf(0.5f, hi - lo));
  /* siła napędu: niższy bieg = większa siła, odcięcie na końcu biegu */
  float gearMul = v->ngears > 0 ? (v->gearTop[v->ngears - 1] / fmaxf(1.0f, v->gearTop[g])) : 1;
  gearMul = 0.6f + 0.4f * gearMul;
  float topSpeed = v->ngears > 0 ? v->gearTop[v->ngears - 1] : 15;
  float drive = 0;
  if (v->throttle > 0 && vlong > -0.5f) drive = v->throttle * v->engine * gearMul * (sp < topSpeed ? 1 : 0);
  else if (v->throttle < 0 && vlong < 0.5f) drive = v->throttle * v->engine * 0.55f * (sp < topSpeed * 0.3f ? 1 : 0);
  float brakeF = v->brakeIn * v->brake;
  /* gaz w przeciwną stronę ruchu = hamowanie */
  if (v->throttle < 0 && vlong > 0.5f) brakeF = fmaxf(brakeF, -v->throttle * v->brake);
  if (v->throttle > 0 && vlong < -0.5f) brakeF = fmaxf(brakeF, v->throttle * v->brake);
  float wheelMass = b->mass * 0.25f;
  for (int i = 0; i < 4; i++) {
    V3 mp = v3add(b->p, q_rot(b->q, v->mount[i]));
    V3 down = v3mul(up, -1);
    v->ground[i] = 0;
    v->slip[i] = 0;
    if (down.y > -0.3f) { v->compress[i] = 0; continue; } /* auto na boku/dachu */
    /* podłoże pod kołem: koło jest okręgiem, więc stopień (krawężnik) „wtacza się” łagodnie —
     * próbki przed i za punktem styku obniżone o strzałkę łuku koła */
    float g0 = ground_at(mp.x, mp.y, mp.z);
    {
      V3 f0 = q_rot(b->q, v3(1, 0, 0));
      float R = v->wheelR;
      for (int k = -2; k <= 2; k++) {
        if (!k) continue;
        float d = R * 0.42f * k, sag = R - sqrtf(fmaxf(0, R * R - d * d));
        float gk = ground_at(mp.x + f0.x * d, mp.y, mp.z + f0.z * d) - sag;
        if (gk > g0) g0 = gk;
      }
    }
    float t = (mp.y - g0) / -down.y; /* odległość wzdłuż osi zawieszenia do podłoża */
    float len = t - v->wheelR;
    if (len > v->rest) { v->compress[i] = 0; v->prevComp[i] = 0; continue; }
    float x = v->rest - len;
    if (x > v->rest) x = v->rest;
    float xv = (x - v->prevComp[i]) / dt;
    if (xv > 2.5f) xv = 2.5f; /* zawór tłumika: twarde uderzenia nie wybijają auta w powietrze */
    if (xv < -2.5f) xv = -2.5f;
    v->prevComp[i] = x;
    v->compress[i] = x;
    v->ground[i] = 1;
    float Fs = v->k * x + v->c * xv;
    if (Fs < 0) Fs = 0;
    /* dobicie zawieszenia: twardy ogranicznik */
    if (x > v->rest * 0.92f) Fs += (x - v->rest * 0.92f) * v->k * 8;
    V3 cp = v3add(mp, v3mul(down, t)); /* punkt styku opony */
    kxp_force(v->body, mp, v3mul(up, Fs));
    /* opona: kierunki koła na płaszczyźnie drogi */
    float st = i < 2 ? v->steer : 0;
    V3 wf = q_rot(b->q, v3(cosf(st), 0, -sinf(st)));
    wf.y = 0; wf = v3norm(wf);
    V3 wr = v3(-wf.z, 0, wf.x); /* prawo */
    V3 vc = kxp_point_vel(v->body, cp);
    float vl = v3dot(vc, wf), vs = v3dot(vc, wr);
    float hb = v->handbrake > 0.5f, as = hb ? 0 : v->assist;
    float mu = v->mu * v->gripScale * (i >= 2 ? (hb ? 0.38f : 1.0f + 0.12f * as) : 1.0f);
    float Fz = Fs;
    /* poślizg boczny: krzywa nasycenia (Pacejka „lite”) */
    float alpha = atan2f(vs, fabsf(vl) + 0.5f);
    float Fy = -mu * Fz * sinf(1.4f * atanf(7.0f * alpha));
    float maxY = fabsf(vs) * wheelMass / dt; /* nie przestrzeliwać zera */
    if (fabsf(Fy) > maxY) Fy = Fy > 0 ? maxY : -maxY;
    /* wzdłużnie: napęd na tył, hamulce na wszystkie koła, opór toczenia */
    float Fx = (i >= 2 ? drive * 0.5f : 0) - vl * v->rollRes;
    float bf = brakeF * 0.25f + (i >= 2 && v->handbrake > 0.5f ? v->brake * 0.45f : 0);
    if (bf > 0) {
      float stop = fabsf(vl) * wheelMass / dt;
      Fx -= (vl > 0 ? 1 : -1) * fminf(bf, stop);
    }
    /* elipsa przyczepności */
    float tot = sqrtf(Fx * Fx + Fy * Fy), cap = mu * Fz * 1.05f;
    if (tot > cap && as > 0 && fabsf(Fx) > 1e-5f) { /* najpierw oddaj gaz i hamulec, dopiero potem boczne trzymanie */
      float room = sqrtf(fmaxf(0, cap * cap - Fy * Fy)), keep = fmaxf(room, fabsf(Fx) * (1 - as));
      if (fabsf(Fx) > keep) Fx = Fx > 0 ? keep : -keep;
      tot = sqrtf(Fx * Fx + Fy * Fy);
    }
    if (tot > cap && tot > 1e-5f) { float s = cap / tot; Fx *= s; Fy *= s; v->slip[i] = 1.0f - s; }
    if (fabsf(alpha) > 0.25f && sp > 2.5f) v->slip[i] = fmaxf(v->slip[i], fabsf(alpha) - 0.2f);
    /* siła na wysokości lekko nad stykiem: realny przechył bez „łatwego dachowania” */
    V3 ap = v3add(cp, v3mul(v3sub(b->p, cp), 0.35f));
    kxp_force(v->body, ap, v3add(v3mul(wf, Fx), v3mul(wr, Fy)));
    v->spin[i] += vl / v->wheelR * dt;
  }
  /* stabilizacja toru: moment przeciw obrotowi większemu, niż wynika ze skrętu kół i przyczepności */
  if (v->assist > 0 && v->handbrake < 0.5f && sp > 1.5f && (v->ground[2] || v->ground[3])) {
    float wb = fmaxf(0.3f, v->mount[0].x - v->mount[2].x), lim = v->mu * v->gripScale * fabsf(PW.gravity.y) / sp;
    float want = vlong * tanf(v->steer) / wb, w = b->w.y;
    want = want > lim ? lim : want < -lim ? -lim : want;
    if (fabsf(w) > fabsf(want) || w * want < 0) b->T.y -= (w - want) / fmaxf(1e-6f, b->iI.y) * 5.0f * v->assist;
  }
  /* opór powietrza */
  float vv = v3len(b->v);
  if (vv > 0.01f) b->F = v3sub(b->F, v3mul(b->v, v->drag * vv));
}

/* ---------------------------------------------------------------- krok symulacji */
void kxp_step(float dt) {
  int ns = PW.substeps > 0 ? PW.substeps : 4;
  float h = dt / ns;
  for (int s = 0; s < ns; s++) {
    for (int i = 0; i < KXP_MAXVEH; i++) {
      if (!VH[i].used || !B[VH[i].body].used) continue;
      KxVehicle *v = &VH[i];
      if (fabsf(v->throttle) > 0.01f || v->brakeIn > 0.01f || fabsf(v->steerIn) > 0.01f) kxp_wake(v->body);
      if (!B[v->body].sleeping) vehicle_forces(v, h);
    }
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
    if (!b->used) continue;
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
