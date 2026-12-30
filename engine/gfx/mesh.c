/* KroniX Engine — Matematyka 3D i budowanie siatek (prymitywy low-poly w stylu indie). */
#include "render.h"
#include "glapi.h"
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- macierze */
M4 m4_identity(void) {
  M4 r;
  memset(&r, 0, sizeof r);
  r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1;
  return r;
}
M4 m4_mul(M4 a, M4 b) {
  M4 r;
  for (int c = 0; c < 4; c++)
    for (int rr = 0; rr < 4; rr++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
      r.m[c * 4 + rr] = s;
    }
  return r;
}
M4 m4_translate(float x, float y, float z) { M4 r = m4_identity(); r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
M4 m4_scale(float x, float y, float z) { M4 r = m4_identity(); r.m[0] = x; r.m[5] = y; r.m[10] = z; return r; }
M4 m4_rotx(float a) { M4 r = m4_identity(); float c = cosf(a), s = sinf(a); r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c; return r; }
M4 m4_roty(float a) { M4 r = m4_identity(); float c = cosf(a), s = sinf(a); r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r; }
M4 m4_rotz(float a) { M4 r = m4_identity(); float c = cosf(a), s = sinf(a); r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c; return r; }
M4 m4_perspective(float fovy, float aspect, float zn, float zf) {
  M4 r;
  memset(&r, 0, sizeof r);
  float f = 1.0f / tanf(fovy * 0.5f);
  r.m[0] = f / aspect;
  r.m[5] = f;
  r.m[10] = (zf + zn) / (zn - zf);
  r.m[11] = -1;
  r.m[14] = 2 * zf * zn / (zn - zf);
  return r;
}
M4 m4_ortho(float l, float rgt, float b, float t, float n, float f) {
  M4 r = m4_identity();
  r.m[0] = 2 / (rgt - l); r.m[5] = 2 / (t - b); r.m[10] = -2 / (f - n);
  r.m[12] = -(rgt + l) / (rgt - l); r.m[13] = -(t + b) / (t - b); r.m[14] = -(f + n) / (f - n);
  return r;
}
V3 m4_point(M4 m, V3 p) {
  return v3(m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12],
            m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13],
            m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]);
}
V3 m4_dir(M4 m, V3 d) {
  return v3(m.m[0] * d.x + m.m[4] * d.y + m.m[8] * d.z,
            m.m[1] * d.x + m.m[5] * d.y + m.m[9] * d.z,
            m.m[2] * d.x + m.m[6] * d.y + m.m[10] * d.z);
}

/* ---------------------------------------------------------------- budowniczy */
Paint P_ = {0xFFFFFFFFu, 0, 0, 0, 0, 1.0f, 0};

void mb_init(MB *b) { b->v = NULL; b->n = b->cap = 0; P_.bone = 0; P_.flags = 0; }
void mb_reset(MB *b) { b->n = 0; P_.bone = 0; P_.flags = 0; } /* nowa siatka: kość 0 (statyczna) */
void mb_free(MB *b) { free(b->v); b->v = NULL; b->n = b->cap = 0; }
Vert *mb_push(MB *b, int n) {
  if (b->n + n > b->cap) {
    int nc = b->cap ? b->cap * 2 : 1024;
    while (nc < b->n + n) nc *= 2;
    b->v = (Vert *)realloc(b->v, sizeof(Vert) * nc);
    b->cap = nc;
  }
  Vert *v = b->v + b->n;
  b->n += n;
  return v;
}
/* ---- upraszczanie przez kratkowanie (kluczem jest kratka; uv, warstwa i normalna zostają z własnego wierzchołka) */
typedef struct { int k[3]; float s[3]; int n; } ClCell;
void mb_cluster(const MB *in, float cell, MB *out) {
  int nt = in->n / 3, cap = 1024, nc = 0, ncap = 1024;
  while (cap < in->n) cap *= 2; /* kratek nie więcej niż wierzchołków; pierwsza tablica: kratki, druga: trójkąty już dodane */
  int *hash = (int *)calloc((size_t)cap * 2, sizeof(int)), *id = (int *)malloc(sizeof(int) * (size_t)(in->n + 1));
  ClCell *c = (ClCell *)malloc(sizeof(ClCell) * (size_t)ncap);
  int (*done)[3] = (int (*)[3])malloc(sizeof(int[3]) * (size_t)(nt + 1)), nd = 0;
  if (hash && id && c && done)
    for (int i = 0; i < nt * 3; i++) {
      const float *p = in->v[i].p;
      int k[3] = {(int)floorf(p[0] / cell + 0.5f), (int)floorf(p[1] / cell + 0.5f), (int)floorf(p[2] / cell + 0.5f)};
      unsigned h = ((unsigned)k[0] * 73856093u ^ (unsigned)k[1] * 19349663u ^ (unsigned)k[2] * 83492791u) & (unsigned)(cap - 1);
      while (hash[h] && memcmp(c[hash[h] - 1].k, k, sizeof k)) h = (h + 1) & (unsigned)(cap - 1);
      if (!hash[h]) {
        if (nc == ncap) { ncap *= 2; ClCell *q = (ClCell *)realloc(c, sizeof(ClCell) * (size_t)ncap); if (!q) { nt = i / 3; break; } c = q; }
        memcpy(c[nc].k, k, sizeof k); c[nc].s[0] = c[nc].s[1] = c[nc].s[2] = 0; c[nc].n = 0; hash[h] = ++nc;
      }
      ClCell *q = &c[hash[h] - 1];
      for (int a = 0; a < 3; a++) q->s[a] += p[a];
      q->n++; id[i] = hash[h] - 1;
    }
  else nt = 0;
  for (int t = 0; t < nt; t++) {
    const int *a = &id[t * 3];
    if (a[0] == a[1] || a[1] == a[2] || a[0] == a[2]) continue;
    int m = a[0] < a[1] ? (a[0] < a[2] ? 0 : 2) : (a[1] < a[2] ? 1 : 2), key[3] = {a[m], a[(m + 1) % 3], a[(m + 2) % 3]}; /* obrót bez zmiany kierunku */
    unsigned h = ((unsigned)key[0] * 73856093u ^ (unsigned)key[1] * 19349663u ^ (unsigned)key[2] * 83492791u) & (unsigned)(cap - 1);
    int *H2 = hash + cap;
    while (H2[h] && memcmp(done[H2[h] - 1], key, sizeof key)) h = (h + 1) & (unsigned)(cap - 1);
    if (H2[h]) continue;
    memcpy(done[nd], key, sizeof key); H2[h] = ++nd;
    Vert *v = mb_push(out, 3);
    if (!v) break;
    for (int k = 0; k < 3; k++) {
      v[k] = in->v[t * 3 + k];
      for (int x = 0; x < 3; x++) v[k].p[x] = c[a[k]].s[x] / c[a[k]].n;
    }
  }
  free(hash); free(id); free(c); free(done);
}
void mb_paint(uint32_t col, int layer) {
  P_.col = col; P_.layer = layer; P_.emis = 0; P_.flags = 0; P_.uvs = 1.0f; P_.dye = 0;
}

static void setv(Vert *v, V3 p, V3 n, float u, float vv) {
  v->p[0] = p.x; v->p[1] = p.y; v->p[2] = p.z;
  v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z;
  v->uv[0] = u; v->uv[1] = vv; v->uv[2] = (float)P_.layer;
  v->c[0] = (P_.col >> 16) & 255; v->c[1] = (P_.col >> 8) & 255; v->c[2] = P_.col & 255;
  float e = P_.emis < 0 ? 0 : P_.emis > 1 ? 1 : P_.emis;
  v->c[3] = (uint8_t)(e * 255);
  v->bone = (uint8_t)P_.bone; v->flags = (uint8_t)P_.flags; v->bone2 = v->w2 = 0;
  if (P_.dye) { v->bone = VB_DYE; vert_dye(v, 1, 0, P_.dye); }
}

void mb_tri(MB *b, V3 a, V3 c, V3 d, const float *uva, const float *uvc, const float *uvd) {
  V3 n = v3norm(v3cross(v3sub(c, a), v3sub(d, a)));
  Vert *v = mb_push(b, 3);
  setv(v, a, n, uva[0], uva[1]);
  setv(v + 1, c, n, uvc[0], uvc[1]);
  setv(v + 2, d, n, uvd[0], uvd[1]);
}

void mb_quad(MB *b, V3 a, V3 c, V3 d, V3 e, float u0, float v0, float u1, float v1) {
  V3 n = v3norm(v3cross(v3sub(c, a), v3sub(e, a)));
  Vert *v = mb_push(b, 6);
  setv(v, a, n, u0, v1); setv(v + 1, c, n, u1, v1); setv(v + 2, d, n, u1, v0);
  setv(v + 3, a, n, u0, v1); setv(v + 4, d, n, u1, v0); setv(v + 5, e, n, u0, v0);
}

void mb_sheet(MB *b, const V3 *p, int nu, int nv, float u1, float v1, int two) {
#define SP(i, j) p[(j) * nu + (i)]
  for (int side = 0; side < (two ? 2 : 1); side++)
    for (int j = 0; j + 1 < nv; j++)
      for (int i = 0; i + 1 < nu; i++) {
        static const int C[2][6][2] = {{{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}}, {{0, 0}, {1, 1}, {0, 1}, {0, 0}, {1, 0}, {1, 1}}};
        Vert *v = mb_push(b, 6);
        for (int k = 0; k < 6; k++) {
          int x = i + C[side][k][0], y = j + C[side][k][1];
          V3 du = v3sub(SP(x + 1 < nu ? x + 1 : x, y), SP(x > 0 ? x - 1 : x, y)), dv = v3sub(SP(x, y + 1 < nv ? y + 1 : y), SP(x, y > 0 ? y - 1 : y));
          V3 n = v3norm(v3cross(dv, du));
          setv(v + k, SP(x, y), side ? v3mul(n, -1) : n, u1 * x / (nu - 1), v1 * y / (nv - 1));
        }
      }
#undef SP
}
/* uv z rzutu na płaszczyznę prostopadłą do dominującej osi normalnej */
float mb_uvXZ = 1; /* skala pozioma tekstur kładzionych według świata (pomieszczenia ze skalą g_spaceK: 1/k) */
static void world_uv(V3 p, V3 n, float *u, float *v) {
  p.x *= mb_uvXZ; p.z *= mb_uvXZ;
  float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z);
  if (ay >= ax && ay >= az) { *u = p.x; *v = p.z; }
  else if (ax >= az) { *u = n.x > 0 ? -p.z : p.z; *v = -p.y; }
  else { *u = n.z > 0 ? p.x : -p.x; *v = -p.y; }
  *u *= P_.uvs; *v *= P_.uvs;
}

static unsigned char sloje[256]; /* warstwy ze słojami wzdłuż u */
void mb_layer_grain(int layer) { if (layer >= 0 && layer < 256) sloje[layer] = 1; }
void mb_quad_world(MB *b, V3 a, V3 c, V3 d, V3 e) {
  V3 n = v3norm(v3cross(v3sub(c, a), v3sub(e, a)));
  Vert *v = mb_push(b, 6);
  V3 ps[6] = {a, c, d, a, d, e};
  float q[6][2]; for (int i = 0; i < 6; i++) world_uv(ps[i], n, &q[i][0], &q[i][1]);
  if (P_.layer >= 0 && P_.layer < 256 && sloje[P_.layer]) { /* słoje biegną wzdłuż dłuższego boku deski */
    float lo[2] = {q[0][0], q[0][1]}, hi[2] = {q[0][0], q[0][1]}; for (int i = 1; i < 6; i++) for (int k = 0; k < 2; k++) { if (q[i][k] < lo[k]) lo[k] = q[i][k]; if (q[i][k] > hi[k]) hi[k] = q[i][k]; }
    if (hi[1] - lo[1] > (hi[0] - lo[0]) * 1.05f) for (int i = 0; i < 6; i++) { float t = q[i][0]; q[i][0] = q[i][1]; q[i][1] = t; } }
  for (int i = 0; i < 6; i++) setv(v + i, ps[i], n, q[i][0], q[i][1]);
}

void mb_box_faces(MB *b, V3 mn, V3 mx, int m) {
  V3 p000 = v3(mn.x, mn.y, mn.z), p100 = v3(mx.x, mn.y, mn.z), p010 = v3(mn.x, mx.y, mn.z), p110 = v3(mx.x, mx.y, mn.z);
  V3 p001 = v3(mn.x, mn.y, mx.z), p101 = v3(mx.x, mn.y, mx.z), p011 = v3(mn.x, mx.y, mx.z), p111 = v3(mx.x, mx.y, mx.z);
  if (m & 1) mb_quad_world(b, p000, p001, p011, p010);  /* -x */
  if (m & 2) mb_quad_world(b, p101, p100, p110, p111);  /* +x */
  if (m & 4) mb_quad_world(b, p000, p100, p101, p001);  /* -y */
  if (m & 8) mb_quad_world(b, p010, p011, p111, p110);  /* +y */
  if (m & 16) mb_quad_world(b, p100, p000, p010, p110); /* -z */
  if (m & 32) mb_quad_world(b, p001, p101, p111, p011); /* +z */
}
void mb_box(MB *b, V3 mn, V3 mx) { mb_box_faces(b, mn, mx, 63); }

void mb_cyl(MB *b, V3 base, float r0, float r1, float h, int seg, int caps) {
  for (int i = 0; i < seg; i++) {
    float a0 = 2 * 3.14159265f * i / seg, a1 = 2 * 3.14159265f * (i + 1) / seg;
    float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
    V3 b0 = v3(base.x + c0 * r0, base.y, base.z + s0 * r0), b1 = v3(base.x + c1 * r0, base.y, base.z + s1 * r0);
    V3 t0 = v3(base.x + c0 * r1, base.y + h, base.z + s0 * r1), t1 = v3(base.x + c1 * r1, base.y + h, base.z + s1 * r1);
    float slope = (r0 - r1) / (h != 0 ? h : 1);
    V3 n0 = v3norm(v3(c0, slope, s0)), n1 = v3norm(v3(c1, slope, s1));
    Vert *v = mb_push(b, 6);
    float u0 = (float)i / seg * 2 * 3.14159265f * (r0 > r1 ? r0 : r1) * P_.uvs, u1 = (float)(i + 1) / seg * 2 * 3.14159265f * (r0 > r1 ? r0 : r1) * P_.uvs;
    float vv = h * P_.uvs;
    setv(v, b0, n0, u0, vv); setv(v + 1, t1, n1, u1, 0); setv(v + 2, b1, n1, u1, vv);
    setv(v + 3, b0, n0, u0, vv); setv(v + 4, t0, n0, u0, 0); setv(v + 5, t1, n1, u1, 0);
    if (caps & 1 && r0 > 0) {
      Vert *c = mb_push(b, 3);
      V3 dn = v3(0, -1, 0);
      setv(c, base, dn, 0.5f, 0.5f); setv(c + 1, b0, dn, 0.5f + c0 * 0.5f, 0.5f + s0 * 0.5f); setv(c + 2, b1, dn, 0.5f + c1 * 0.5f, 0.5f + s1 * 0.5f);
    }
    if (caps & 2 && r1 > 0) {
      Vert *c = mb_push(b, 3);
      V3 up = v3(0, 1, 0), top = v3(base.x, base.y + h, base.z);
      setv(c, top, up, 0.5f, 0.5f); setv(c + 1, t1, up, 0.5f + c1 * 0.5f, 0.5f + s1 * 0.5f); setv(c + 2, t0, up, 0.5f + c0 * 0.5f, 0.5f + s0 * 0.5f);
    }
  }
}

static void mb_cyl_axis(MB *b, V3 c, float r, float len, int seg, int caps, int axis) {
  MB t;
  mb_init(&t);
  mb_cyl(&t, v3(0, -len * 0.5f, 0), r, r, len, seg, caps);
  M4 tf = axis == 0 ? m4_mul(m4_translate(c.x, c.y, c.z), m4_rotz(-1.5707963f)) : m4_mul(m4_translate(c.x, c.y, c.z), m4_rotx(1.5707963f));
  mb_append_tf(b, &t, tf);
  mb_free(&t);
}
void mb_cyl_x(MB *b, V3 c, float r, float len, int seg, int caps) { mb_cyl_axis(b, c, r, len, seg, caps, 0); }
void mb_cyl_z(MB *b, V3 c, float r, float len, int seg, int caps) { mb_cyl_axis(b, c, r, len, seg, caps, 2); }

void mb_sphere(MB *b, V3 c, float rx, float ry, float rz, int seg) {
  int rings = seg / 2 < 3 ? 3 : seg / 2;
  for (int j = 0; j < rings; j++) {
    float t0 = 3.14159265f * j / rings, t1 = 3.14159265f * (j + 1) / rings;
    for (int i = 0; i < seg; i++) {
      float p0 = 2 * 3.14159265f * i / seg, p1 = 2 * 3.14159265f * (i + 1) / seg;
      V3 d[4] = {
        v3(sinf(t0) * cosf(p0), cosf(t0), sinf(t0) * sinf(p0)), v3(sinf(t0) * cosf(p1), cosf(t0), sinf(t0) * sinf(p1)),
        v3(sinf(t1) * cosf(p1), cosf(t1), sinf(t1) * sinf(p1)), v3(sinf(t1) * cosf(p0), cosf(t1), sinf(t1) * sinf(p0))};
      V3 p[4];
      for (int k = 0; k < 4; k++) p[k] = v3(c.x + d[k].x * rx, c.y + d[k].y * ry, c.z + d[k].z * rz);
      float uv[4][2] = {{(float)i / seg, (float)j / rings}, {(float)(i + 1) / seg, (float)j / rings},
                        {(float)(i + 1) / seg, (float)(j + 1) / rings}, {(float)i / seg, (float)(j + 1) / rings}};
      int idx[6] = {0, 1, 2, 0, 2, 3};
      Vert *v = mb_push(b, 6);
      for (int k = 0; k < 6; k++) {
        V3 n = v3norm(v3(d[idx[k]].x / rx, d[idx[k]].y / ry, d[idx[k]].z / rz));
        setv(v + k, p[idx[k]], n, uv[idx[k]][0], uv[idx[k]][1]);
      }
      /* kolejność (0,1,2),(0,2,3) jest już CCW patrząc z zewnątrz (normalna na zewnątrz) */
    }
  }
}

/* czworokąt skierowany „na zewnątrz” względem punktu ctr */
static void quad_out(MB *b, V3 a, V3 c, V3 d, V3 f, V3 ctr) {
  V3 n = v3cross(v3sub(c, a), v3sub(f, a));
  V3 mid = v3mul(v3add(v3add(a, c), v3add(d, f)), 0.25f);
  if (v3dot(n, v3sub(mid, ctr)) >= 0) mb_quad_world(b, a, c, d, f);
  else mb_quad_world(b, a, f, d, c);
}

/* fazowany prostopadłościan (miękkie krawędzie, wygląd „indie low-poly”) */
void mb_arch_z(MB *b, V3 c, float r, float thick, float hw, float a0, float a1, int seg) {
  float ri = r - thick;
  for (int i = 0; i < seg; i++) {
    float t0 = a0 + (a1 - a0) * i / seg, t1 = a0 + (a1 - a0) * (i + 1) / seg;
    float c0 = cosf(t0), s0 = sinf(t0), c1 = cosf(t1), s1 = sinf(t1);
#define AP(cs, sn, rr, zz) v3(c.x + (cs) * (rr), c.y + (sn) * (rr), c.z + (zz))
    float u0 = (float)i / seg, u1 = (float)(i + 1) / seg;
    mb_quad(b, AP(c0, s0, r, -hw), AP(c1, s1, r, -hw), AP(c1, s1, r, hw), AP(c0, s0, r, hw), u0, 0, u1, 1);
    mb_quad(b, AP(c0, s0, ri, hw), AP(c1, s1, ri, hw), AP(c1, s1, ri, -hw), AP(c0, s0, ri, -hw), u0, 0, u1, 1);
    mb_quad(b, AP(c0, s0, ri, hw), AP(c0, s0, r, hw), AP(c1, s1, r, hw), AP(c1, s1, ri, hw), u0, 0, u1, 0.1f);
    mb_quad(b, AP(c0, s0, ri, -hw), AP(c1, s1, ri, -hw), AP(c1, s1, r, -hw), AP(c0, s0, r, -hw), u0, 0, u1, 0.1f);
#undef AP
  }
}

void mb_beam(MB *b, V3 a, V3 c, float hw) {
  V3 d = v3sub(c, a);
  float len = sqrtf(v3dot(d, d));
  if (len < 1e-5f) return;
  V3 f = v3mul(d, 1.0f / len);
  V3 up = fabsf(f.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0);
  V3 s = v3norm(v3cross(up, f)), u = v3cross(f, s);
  V3 P[8];
  for (int i = 0; i < 8; i++) {
    float sx = (i & 1) ? hw : -hw, sy = (i & 2) ? hw : -hw;
    V3 base = (i & 4) ? c : a;
    P[i] = v3add(base, v3add(v3mul(s, sx), v3mul(u, sy)));
  }
  /* cztery ściany boczne + dwa denka; kolejność wierzchołków daje normalne na zewnątrz */
  mb_quad(b, P[0], P[1], P[5], P[4], 0, 0, hw * 2, len);
  mb_quad(b, P[1], P[3], P[7], P[5], 0, 0, hw * 2, len);
  mb_quad(b, P[2], P[6], P[7], P[3], 0, 0, len, hw * 2);
  mb_quad(b, P[0], P[4], P[6], P[2], 0, 0, len, hw * 2);
  mb_quad(b, P[0], P[2], P[3], P[1], 0, 0, hw * 2, hw * 2);
  mb_quad(b, P[4], P[5], P[7], P[6], 0, 0, hw * 2, hw * 2);
}

void mb_rbox(MB *b, V3 mn, V3 mx, float e) {
  float sx = mx.x - mn.x, sy = mx.y - mn.y, sz = mx.z - mn.z;
  float lim = (sx < sy ? (sx < sz ? sx : sz) : (sy < sz ? sy : sz)) * 0.45f;
  if (e > lim) e = lim;
  if (e <= 0.0005f) { mb_box(b, mn, mx); return; }
  V3 C = v3((mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f, (mn.z + mx.z) * 0.5f);
  float X[2] = {mn.x, mx.x}, Y[2] = {mn.y, mx.y}, Z[2] = {mn.z, mx.z};
  float sg[2] = {1, -1}; /* kierunek do środka */
  /* ściany */
  for (int i = 0; i < 2; i++) {
    quad_out(b, v3(X[i], mn.y + e, mn.z + e), v3(X[i], mn.y + e, mx.z - e), v3(X[i], mx.y - e, mx.z - e), v3(X[i], mx.y - e, mn.z + e), C);
    quad_out(b, v3(mn.x + e, Y[i], mn.z + e), v3(mx.x - e, Y[i], mn.z + e), v3(mx.x - e, Y[i], mx.z - e), v3(mn.x + e, Y[i], mx.z - e), C);
    quad_out(b, v3(mn.x + e, mn.y + e, Z[i]), v3(mx.x - e, mn.y + e, Z[i]), v3(mx.x - e, mx.y - e, Z[i]), v3(mn.x + e, mx.y - e, Z[i]), C);
  }
  /* krawędzie */
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      float xi = X[i] + sg[i] * e, yj = Y[j] + sg[j] * e, zj = Z[j] + sg[j] * e, yi = Y[i] + sg[i] * e;
      quad_out(b, v3(X[i], yj, mn.z + e), v3(X[i], yj, mx.z - e), v3(xi, Y[j], mx.z - e), v3(xi, Y[j], mn.z + e), C);
      quad_out(b, v3(X[i], mn.y + e, zj), v3(X[i], mx.y - e, zj), v3(xi, mx.y - e, Z[j]), v3(xi, mn.y + e, Z[j]), C);
      quad_out(b, v3(mn.x + e, Y[i], zj), v3(mx.x - e, Y[i], zj), v3(mx.x - e, yi, Z[j]), v3(mn.x + e, yi, Z[j]), C);
    }
  /* narożniki */
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++)
      for (int k = 0; k < 2; k++) {
        V3 a = v3(X[i], Y[j] + sg[j] * e, Z[k] + sg[k] * e);
        V3 c = v3(X[i] + sg[i] * e, Y[j], Z[k] + sg[k] * e);
        V3 d = v3(X[i] + sg[i] * e, Y[j] + sg[j] * e, Z[k]);
        float uv0[2] = {0, 0}, uv1[2] = {0.1f, 0}, uv2[2] = {0, 0.1f};
        V3 n = v3cross(v3sub(c, a), v3sub(d, a));
        if (v3dot(n, v3sub(a, C)) > 0) mb_tri(b, a, c, d, uv0, uv1, uv2); else mb_tri(b, a, d, c, uv0, uv2, uv1);
      }
}

/* ---------------------------------------------------------------- gładkie powierzchnie */
void mb_surf(MB *b, int nu, int nv, SurfFn f, const void *ctx, float u0, float v0, float u1, float v1, int mode) {
  int W = nu + 1, H = nv + 1;
  if (nu < 1 || nv < 1) return;
  V3 *p = (V3 *)malloc(sizeof(V3) * W * H * 2), *n = p + W * H;
  float *uv = (float *)malloc(sizeof(float) * 2 * W * H);
  for (int j = 0; j < H; j++)
    for (int i = 0; i < W; i++) {
      float u = (float)i / nu, v = (float)j / nv, *t = uv + 2 * (j * W + i);
      t[0] = u0 + (u1 - u0) * u; t[1] = v0 + (v1 - v0) * v;
      p[j * W + i] = f(u, v, ctx, t);
    }
  for (int j = 0; j < H; j++)
    for (int i = 0; i < W; i++) {
      int a = i - 1, c = i + 1, d = j > 0 ? j - 1 : 0, e = j < nv ? j + 1 : nv;
      if (mode & SURF_CLOSED) { if (a < 0) a = nu - 1; if (c > nu) c = 1; }
      else { if (a < 0) a = 0; if (c > nu) c = nu; }
      V3 du = v3sub(p[j * W + c], p[j * W + a]);
      if (v3dot(du, du) < 1e-12f) { int k = j == 0 ? 1 : j - 1; du = v3sub(p[k * W + c], p[k * W + a]); } /* biegun */
      V3 dv = v3sub(p[e * W + i], p[d * W + i]), nn = v3norm(v3cross(du, dv));
      n[j * W + i] = mode & SURF_FLIP ? v3mul(nn, -1) : nn;
    }
  int flip = (mode & SURF_FLIP) != 0;
  for (int side = 0; side < (mode & SURF_TWOSIDED ? 2 : 1); side++, flip = !flip)
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        int q[4] = {j * W + i, j * W + i + 1, (j + 1) * W + i + 1, (j + 1) * W + i};
        static const int A[6] = {0, 1, 2, 0, 2, 3}, B[6] = {0, 2, 1, 0, 3, 2};
        const int *T = flip ? B : A;
        for (int t = 0; t < 2; t++) {
          int k0 = q[T[t * 3]], k1 = q[T[t * 3 + 1]], k2 = q[T[t * 3 + 2]];
          V3 cr = v3cross(v3sub(p[k1], p[k0]), v3sub(p[k2], p[k0]));
          if (v3dot(cr, cr) < 1e-16f) continue; /* trójkąt zwinięty w biegunie */
          Vert *v = mb_push(b, 3);
          int kk[3] = {k0, k1, k2};
          for (int m = 0; m < 3; m++) setv(v + m, p[kk[m]], side ? v3mul(n[kk[m]], -1) : n[kk[m]], uv[2 * kk[m]], uv[2 * kk[m] + 1]);
        }
      }
  free(p);
  free(uv);
}

V3 mb_ring_pt(MbRing r, float sq, float ang) {
  float s = sinf(ang), c = cosf(ang), e = 2.0f / sq;
  float x = powf(fabsf(s), e), z = powf(fabsf(c), e);
  return v3(r.cx + (s < 0 ? -x : x) * r.rx, r.y, r.cz + (c < 0 ? -z : z) * r.rz);
}
MbRing mb_ring_at(const MbRing *r, int n, float y) {
  if (y <= r[0].y) return r[0];
  for (int i = 0; i + 1 < n; i++)
    if (y <= r[i + 1].y) {
      float h = r[i + 1].y - r[i].y, t = h > 1e-7f ? (y - r[i].y) / h : 1;
      MbRing o = {y, r[i].cx + (r[i + 1].cx - r[i].cx) * t, r[i].cz + (r[i + 1].cz - r[i].cz) * t,
                  r[i].rx + (r[i + 1].rx - r[i].rx) * t, r[i].rz + (r[i + 1].rz - r[i].rz) * t};
      return o;
    }
  return r[n - 1];
}
float mb_loft_z(const MbRing *r, int n, float sq, float x, float y, int back) {
  MbRing g = mb_ring_at(r, n, y);
  float k = g.rx > 1e-6f ? fabsf(x - g.cx) / g.rx : 1;
  if (k > 0.985f) k = 0.985f;
  float z = g.rz * powf(1 - powf(k, sq), 1.0f / sq);
  return g.cz + (back ? -z : z);
}
typedef struct { const MbRing *r; int n; float sq, uk; } LoftCtx;
static V3 loft_f(float u, float v, const void *c, float *uv) {
  const LoftCtx *L = (const LoftCtx *)c;
  int j = (int)(v * (L->n - 1) + 0.5f);
  uv[0] = u * L->uk; uv[1] = -L->r[j].y * P_.uvs;
  return mb_ring_pt(L->r[j], L->sq, u * 2 * 3.14159265f);
}
void mb_loft(MB *b, const MbRing *r, int n, int seg, float sq, int caps) {
  float m = 0;
  for (int i = 0; i < n; i++) { float k = r[i].rx + r[i].rz; if (k > m) m = k; }
  LoftCtx L = {r, n, sq, m * 3.14159265f * P_.uvs};
  mb_surf(b, seg, n - 1, loft_f, &L, 0, 0, 1, 1, SURF_CLOSED);
  for (int k = 0; k < 2; k++) {
    if (!(caps & (1 << k))) continue;
    MbRing g = r[k ? n - 1 : 0];
    V3 c = v3(g.cx, g.y, g.cz), nn = v3(0, k ? 1.0f : -1.0f, 0);
    for (int i = 0; i < seg; i++) {
      V3 a = mb_ring_pt(g, sq, 2 * 3.14159265f * i / seg), d = mb_ring_pt(g, sq, 2 * 3.14159265f * (i + 1) / seg);
      if (!k) { V3 t = a; a = d; d = t; }
      Vert *v = mb_push(b, 3);
      setv(v, c, nn, c.x * P_.uvs, c.z * P_.uvs); setv(v + 1, a, nn, a.x * P_.uvs, a.z * P_.uvs); setv(v + 2, d, nn, d.x * P_.uvs, d.z * P_.uvs);
    }
  }
}

/* wycinanie otworów: trójkąt minus prostokąt = to, co zostaje na zewnątrz kolejnych boków */
static Vert vert_mix(const Vert *a, const Vert *b, float t) {
  Vert r = *a; for (int i = 0; i < 3; i++) { r.p[i] += (b->p[i] - a->p[i]) * t; r.n[i] += (b->n[i] - a->n[i]) * t; } for (int i = 0; i < 2; i++) r.uv[i] += (b->uv[i] - a->uv[i]) * t;
  for (int i = 0; i < 4; i++) r.c[i] = (uint8_t)(a->c[i] + (b->c[i] - a->c[i]) * t + 0.5f); r.w2 = (uint8_t)(a->w2 + (b->w2 - a->w2) * t + 0.5f); return r;
}
static int poly_half(const Vert *p, int n, float nx, float nz, float d, int out, Vert *q) { /* część po jednej stronie prostej nx*x + nz*z = d */
  int m = 0; for (int i = 0; i < n; i++) { const Vert *a = p + i, *b = p + (i + 1) % n; float u = a->p[0] * nx + a->p[2] * nz - d, v = b->p[0] * nx + b->p[2] * nz - d; if (!out) { u = -u; v = -v; }
    if (u >= 0 && m < 12) q[m++] = *a; if ((u > 0 && v < 0) || (u < 0 && v > 0)) { if (m < 12) q[m++] = vert_mix(a, b, u / (u - v)); } }
  return m;
}
static float poly_area(const Vert *p, int n) { float s = 0; for (int i = 1; i + 1 < n; i++) s += (p[i].p[0] - p[0].p[0]) * (p[i + 1].p[2] - p[0].p[2]) - (p[i].p[2] - p[0].p[2]) * (p[i + 1].p[0] - p[0].p[0]); return fabsf(s) * 0.5f; }
void mb_punch(MB *o, int from, const KxHole *h, int n) {
  if (n <= 0) return;
  for (int t = from; t + 2 < o->n; t += 3) { /* doklejone kawałki też tędy przechodzą, więc trójkąt może mieć kilka otworów */
    const Vert *v = o->v + t; if (v->bone == VB_WIRE || v->bone == VB_LINE || fabsf(v->n[1]) < 0.6f) continue; float x0 = fminf(v[0].p[0], fminf(v[1].p[0], v[2].p[0])), x1 = fmaxf(v[0].p[0], fmaxf(v[1].p[0], v[2].p[0])), z0 = fminf(v[0].p[2], fminf(v[1].p[2], v[2].p[2])), z1 = fmaxf(v[0].p[2], fmaxf(v[1].p[2], v[2].p[2])), y = (v[0].p[1] + v[1].p[1] + v[2].p[1]) / 3;
    for (int k = 0; k < n; k++) {
      float r = h[k].hw + h[k].hd; if (x0 > h[k].x + r || x1 < h[k].x - r || z0 > h[k].z + r || z1 < h[k].z - r || fabsf(y - h[k].y) > 0.6f) continue;
      float s = sinf(h[k].yaw), c = cosf(h[k].yaw), E[4][3] = {{c, -s, h[k].hw}, {-c, s, h[k].hw}, {s, c, h[k].hd}, {-s, -c, h[k].hd}}; Vert P[12], Q[12], W[4][12]; int np = 3, nw[4]; memcpy(P, o->v + t, 3 * sizeof *P);
      for (int e = 0; e < 4 && np >= 3; e++) { float d = E[e][2] + h[k].x * E[e][0] + h[k].z * E[e][1]; nw[e] = poly_half(P, np, E[e][0], E[e][1], d, 1, W[e]); np = poly_half(P, np, E[e][0], E[e][1], d, 0, Q); memcpy(P, Q, sizeof *P * (size_t)np); for (int j = e + 1; j < 4; j++) nw[j] = 0; }
      if (np < 3 || poly_area(P, np) < 1e-5f) continue;
      int first = 1; for (int e = 0; e < 4; e++) for (int j = 1; nw[e] >= 3 && j + 1 < nw[e]; j++) { Vert T[3] = {W[e][0], W[e][j], W[e][j + 1]}; if (poly_area(T, 3) < 1e-6f) continue; Vert *d = first ? o->v + t : mb_push(o, 3); if (!d) return; memcpy(d, T, sizeof T); first = 0; }
      if (first) { o->v[t + 1] = o->v[t]; o->v[t + 2] = o->v[t]; } /* cały trójkąt wpadł w otwór */
      t -= 3; break; /* ten sam trójkąt jeszcze raz: może zahacza o następny otwór */
    }
  }
}
void mb_append_tf(MB *dst, const MB *src, M4 tf) {
  Vert *v = mb_push(dst, src->n);
  /* skala osobna dla osi: normalne przez odwrotność skali (kolumny macierzy podzielone przez kwadrat długości) */
  M4 nt = tf; float l2[3];
  for (int c = 0; c < 3; c++) l2[c] = tf.m[c * 4] * tf.m[c * 4] + tf.m[c * 4 + 1] * tf.m[c * 4 + 1] + tf.m[c * 4 + 2] * tf.m[c * 4 + 2];
  if (fabsf(l2[0] - l2[1]) + fabsf(l2[1] - l2[2]) > 1e-4f * l2[1] && l2[0] * l2[1] * l2[2] > 1e-12f) for (int c = 0; c < 3; c++) for (int r = 0; r < 3; r++) nt.m[c * 4 + r] /= l2[c];
  for (int i = 0; i < src->n; i++) {
    v[i] = src->v[i];
    V3 p = m4_point(tf, v3(src->v[i].p[0], src->v[i].p[1], src->v[i].p[2]));
    V3 n = v3norm(m4_dir(nt, v3(src->v[i].n[0], src->v[i].n[1], src->v[i].n[2])));
    v[i].p[0] = p.x; v[i].p[1] = p.y; v[i].p[2] = p.z;
    v[i].n[0] = n.x; v[i].n[1] = n.y; v[i].n[2] = n.z;
  }
}

void mb_colorize_ao(MB *b, float (*ao)(float x, float y, float z)) {
  for (int i = 0; i < b->n; i++) {
    float a = ao(b->v[i].p[0], b->v[i].p[1], b->v[i].p[2]);
    for (int k = 0; k < 3; k++) b->v[i].c[k] = (uint8_t)(b->v[i].c[k] * a);
  }
}

/* ---------------------------------------------------------------- GPU */
static void setup_attribs(void) {
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)offsetof(Vert, p));
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)offsetof(Vert, n));
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void *)offsetof(Vert, uv));
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), (void *)offsetof(Vert, c));
  glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(Vert), (void *)offsetof(Vert, bone));
}

static void bounds(GMesh *g, const MB *b) {
  g->bmin[0] = g->bmin[1] = g->bmin[2] = 1e9f;
  g->bmax[0] = g->bmax[1] = g->bmax[2] = -1e9f;
  for (int i = 0; i < b->n; i++)
    for (int k = 0; k < 3; k++) {
      if (b->v[i].p[k] < g->bmin[k]) g->bmin[k] = b->v[i].p[k];
      if (b->v[i].p[k] > g->bmax[k]) g->bmax[k] = b->v[i].p[k];
    }
}

/* trzecia i czwarta kość leżą w osobnym buforze: zwykłe siatki nic za nie nie płacą */
static void skin_attrib(unsigned sbo) { glBindBuffer(GL_ARRAY_BUFFER, sbo); glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_FALSE, 4, (void *)0); }
static unsigned skin_buffer(const uint8_t *s4, int nv) { unsigned b; glGenBuffers(1, &b); glBindBuffer(GL_ARRAY_BUFFER, b); glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)nv * 4, s4, GL_STATIC_DRAW); return b; }

static GMesh upload(const MB *b, int weld, const uint8_t *s4) {
  GMesh g;
  memset(&g, 0, sizeof g);
  glGenVertexArrays(1, &g.vao);
  glGenBuffers(1, &g.vbo);
  glBindVertexArray(g.vao);
  glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
  /* identyczne wierzchołki sklejone tablicą mieszającą */
  uint32_t cap = 64, nu = 0;
  while (weld && cap < (uint32_t)b->n * 2) cap *= 2;
  uint32_t *slot = (uint32_t *)calloc(cap, 4), *ix = (uint32_t *)malloc(4 * (size_t)(weld ? b->n + 1 : 1));
  Vert *uq = (Vert *)malloc(sizeof(Vert) * (size_t)(weld ? b->n + 1 : 1)); uint8_t *us = s4 && weld ? (uint8_t *)malloc(4 * (size_t)(b->n + 1)) : NULL;
  if (slot && ix && uq && b->n && weld) {
    for (int i = 0; i < b->n; i++) {
      uint32_t w[sizeof(Vert) / 4], h = 2166136261u;
      memcpy(w, &b->v[i], sizeof w);
      for (unsigned k = 0; k < sizeof w / 4; k++) { h = (h ^ w[k]) * 16777619u; h ^= h >> 15; }
      uint32_t s = h & (cap - 1);
      while (slot[s] && memcmp(&uq[slot[s] - 1], &b->v[i], sizeof(Vert))) s = (s + 1) & (cap - 1);
      if (!slot[s]) { uq[nu] = b->v[i]; if (us) memcpy(us + nu * 4, s4 + i * 4, 4); slot[s] = ++nu; }
      ix[i] = slot[s] - 1;
    }
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * nu, uq, GL_STATIC_DRAW);
    setup_attribs(); if (us) { g.sbo = skin_buffer(us, (int)nu); skin_attrib(g.sbo); }
    glGenBuffers(1, &g.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo); /* wiązanie zapamiętuje VAO */
    g.wide = nu > 65535;
    uint16_t *s16 = g.wide ? NULL : (uint16_t *)malloc(2 * (size_t)b->n);
    if (s16) for (int i = 0; i < b->n; i++) s16[i] = (uint16_t)ix[i]; else g.wide = 1;
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)b->n * (s16 ? 2 : 4), s16 ? (void *)s16 : (void *)ix, GL_STATIC_DRAW);
    free(s16);
    g.ni = b->n;
  } else {
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * (b->n ? b->n : 1), b->n ? b->v : NULL, GL_STATIC_DRAW);
    setup_attribs();
  }
  free(slot); free(ix); free(uq); free(us);
  glBindVertexArray(0);
  g.n = b->n; g.cap = g.ni ? 0 : b->n;
  bounds(&g, b);
  return g;
}
void gm_upload_lods(GMesh *out, int nlod, const Vert *v, int nv, const uint16_t *const *idx, const int *ni, const uint8_t *skin4) {
  unsigned vbo, sbo = skin4 ? skin_buffer(skin4, nv) : 0;
  glGenBuffers(1, &vbo);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * nv, v, GL_STATIC_DRAW);
  MB m = {(Vert *)v, nv, nv};
  for (int k = 0; k < nlod; k++) {
    GMesh *g = &out[k];
    memset(g, 0, sizeof *g);
    glGenVertexArrays(1, &g->vao);
    glBindVertexArray(g->vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    setup_attribs(); if (sbo) skin_attrib(sbo);
    glGenBuffers(1, &g->ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)ni[k] * 2, idx[k], GL_STATIC_DRAW);
    g->vbo = k ? 0 : vbo; g->sbo = k ? 0 : sbo; /* bufor wierzchołków należy do poziomu 0 */
    g->n = g->ni = ni[k];
    if (k) { memcpy(g->bmin, out[0].bmin, sizeof g->bmin); memcpy(g->bmax, out[0].bmax, sizeof g->bmax); } else bounds(g, &m);
  }
  glBindVertexArray(0);
}
GMesh gm_upload(const MB *b) { return upload(b, 1, NULL); }
GMesh gm_upload_skin(const MB *b, const uint8_t *skin4) { return upload(b, 1, skin4); }
GMesh gm_upload_raw(const MB *b) { return upload(b, 0, NULL); }
GMesh gm_upload_indexed(const Vert *v, int nv, const uint32_t *ix, int ni) {
  GMesh g; memset(&g, 0, sizeof g); MB m = {(Vert *)v, nv, nv};
  glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo); glBindVertexArray(g.vao); glBindBuffer(GL_ARRAY_BUFFER, g.vbo); glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * nv, v, GL_STATIC_DRAW); setup_attribs();
  glGenBuffers(1, &g.ebo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo); g.wide = nv > 65535;
  uint16_t *s16 = g.wide ? NULL : (uint16_t *)malloc(2 * (size_t)(ni + 1)); if (s16) for (int i = 0; i < ni; i++) s16[i] = (uint16_t)ix[i]; else g.wide = 1;
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)ni * (s16 ? 2 : 4), s16 ? (const void *)s16 : (const void *)ix, GL_STATIC_DRAW); free(s16); glBindVertexArray(0);
  g.n = g.ni = ni; bounds(&g, &m); return g;
}
/* Siatka strumieniowana: sklejanie przez małą pamięć podręczną i trójkąty ułożone od największych, więc z daleka albo do mapy cieni
 * rysuje się tylko początek bufora (nmid, nbig). Przygotowanie idzie porcjami, a wysłanie osobno, więc gra rozkłada je na kolejne klatki. */
int gm_prep(GmPrep *P, const MB *b, int from, int budget) {
  enum { SLOTS = 1 << 14 };
  if (!P->slot && !(P->slot = (uint32_t *)malloc(4 * SLOTS))) return b->n + 1;
  uint32_t *slot = P->slot; int nt = b->n / 3;
  if (!from) { P->nt = 0; P->nu = 0; memset(slot, 0, 4 * SLOTS); }
  if (!nt) return b->n + 1;
  if (b->n > P->cap) { /* tylko na początku siatki: potem jej rozmiar się nie zmienia */
    int c = b->n + b->n / 2;
    free(P->v); free(P->ix); free(P->ox); free(P->cl);
    P->v = (Vert *)malloc(sizeof(Vert) * (size_t)c); P->ix = (uint32_t *)malloc(4 * (size_t)c); P->ox = (uint32_t *)malloc(4 * (size_t)c); P->cl = (uint8_t *)malloc((size_t)c / 3 + 1);
    P->cap = P->v && P->ix && P->ox && P->cl ? c : 0;
    if (!P->cap) return b->n + 1;
  }
  uint32_t nu = P->nu, *ix = P->ix, *ox = P->ox; Vert *uq = P->v; uint8_t *cl = P->cl;
  int to = from + budget < nt * 3 ? from + budget : nt * 3;
  for (int i = from; i < to; i++) {
    const Vert *v = &b->v[i];
    uint32_t w[6], h = 2166136261u;
    memcpy(w, v->p, 12); memcpy(w + 3, v->uv, 8); memcpy(w + 5, &v->n[1], 4);
    for (int k = 0; k < 6; k++) { h = (h ^ w[k]) * 16777619u; h ^= h >> 15; }
    uint32_t *s = &slot[h & (SLOTS - 1)];
    if (*s && !memcmp(&uq[*s - 1], v, sizeof(Vert))) { ix[i] = *s - 1; continue; }
    uq[nu] = *v; ix[i] = nu++; *s = nu;
  }
  P->nu = nu;
  if (to < nt * 3 || (budget < nt * 3 && from < nt * 3)) return to;
  P->cnt[0] = P->cnt[1] = P->cnt[2] = 0;
  for (int t = 0; t < nt; t++) { /* najdłuższa krawędź: < 5 cm znika już w średniej odległości, < 12 cm w dużej (jednostki świata) */
    float m = P->keep ? 1 : 0;
    for (int k = 0; k < 3 && !P->keep; k++) {
      const float *p = b->v[t * 3 + k].p, *q = b->v[t * 3 + (k + 1) % 3].p;
      float x = p[0] - q[0], y = p[1] - q[1], z = p[2] - q[2], d = x * x + y * y + z * z;
      if (d > m) m = d;
    }
    cl[t] = m >= 0.12f * 0.12f ? 0 : m >= 0.05f * 0.05f ? 1 : 2; P->cnt[cl[t]]++;
  }
  int at[3] = {0, P->cnt[0], P->cnt[0] + P->cnt[1]}; /* podział stabilny: naklejki zostają po swoim podłożu */
  for (int t = 0; t < nt; t++) memcpy(&ox[(size_t)at[cl[t]]++ * 3], &ix[t * 3], 12);
  if (nu <= 65535) { uint16_t *s16 = (uint16_t *)ix; for (int i = 0; i < nt * 3; i++) s16[i] = (uint16_t)ox[i]; } /* ix nie jest już potrzebny */
  GMesh g; bounds(&g, b); memcpy(P->b0, g.bmin, 12); memcpy(P->b1, g.bmax, 12);
  P->nt = nt;
  return b->n + 1;
}
GMesh gm_prep_upload(GmPrep *P) {
  GMesh g; memset(&g, 0, sizeof g);
  if (!P->nt) return g;
  glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo); glGenBuffers(1, &g.ebo);
  glBindVertexArray(g.vao);
  glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * P->nu, P->v, GL_STATIC_DRAW);
  setup_attribs();
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo);
  g.wide = P->nu > 65535;
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)P->nt * 3 * (g.wide ? 4 : 2), g.wide ? P->ox : P->ix, GL_STATIC_DRAW);
  glBindVertexArray(0);
  g.n = g.ni = P->nt * 3; g.nbig = P->cnt[0] * 3; g.nmid = (P->cnt[0] + P->cnt[1]) * 3; g.cap = (int)P->nu;
  memcpy(g.bmin, P->b0, 12); memcpy(g.bmax, P->b1, 12);
  P->nt = 0;
  return g;
}
void gm_prep_free(GmPrep *P) { free(P->v); free(P->ix); free(P->ox); free(P->cl); free(P->slot); memset(P, 0, sizeof *P); }
static GmPrep SP; /* jedna wspólna, dla gier, które strumieniują w jednym wątku */
void gm_stream_keep(int on) { SP.keep = on; }
int gm_stream_prepare(const MB *b, int from, int budget) { return gm_prep(&SP, b, from, budget); }
GMesh gm_stream_upload(void) { return gm_prep_upload(&SP); }
/* pole i najmniejsza wysokość trójkąta (kwadraty): czy z daleka jeszcze coś z niego widać; wycinanych (liście, siatki) i wody nie oceniamy */
static int tri_big(const Vert *v, float area, float thin) {
  float e[3], f[3], g[3], s = 0, m;
  if (v->flags & (VF_ALPHATEST | VF_WATER) || (v->flags & (VF_NIGHT | VF_FIRE)) == (VF_NIGHT | VF_FIRE)) return 1; /* neony: z daleka widać je lepiej niż ścianę */
  for (int k = 0; k < 3; k++) { e[k] = v[1].p[k] - v[0].p[k]; f[k] = v[2].p[k] - v[0].p[k]; g[k] = v[2].p[k] - v[1].p[k]; }
  for (int k = 0; k < 3; k++) { float c = e[(k + 1) % 3] * f[(k + 2) % 3] - e[(k + 2) % 3] * f[(k + 1) % 3]; s += c * c; }
  m = fmaxf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2], fmaxf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2], g[0] * g[0] + g[1] * g[1] + g[2] * g[2]));
  return s >= 4 * area * area && s >= thin * thin * m; /* |e x f| = 2 pola = podstawa * wysokość */
}
void mb_drop_small(MB *b, float area, float thin, int *mark, int nmark) {
  int o = 0, m = 0;
  for (int i = 0; i + 2 < b->n; i += 3) {
    while (m < nmark && mark[m] <= i) mark[m++] = o;
    if (!tri_big(&b->v[i], area, thin)) continue;
    if (o != i) memcpy(&b->v[o], &b->v[i], sizeof(Vert) * 3);
    o += 3;
  }
  while (m < nmark) mark[m++] = o;
  b->n = o;
}
void mb_split_small(MB *b, float area, float thin, int *mark, int *mark2, int nmark) {
  int ns = 0, o = 0, m = 0; Vert *t = b->n ? (Vert *)malloc(sizeof(Vert) * (size_t)b->n) : NULL;
  if (!t) { for (int i = 0; i < nmark; i++) mark2[i] = b->n; return; }
  for (int i = 0; i + 2 < b->n; i += 3) {
    while (m < nmark && mark[m] <= i) { mark[m] = o; mark2[m++] = ns; }
    if (tri_big(&b->v[i], area, thin)) { if (o != i) memcpy(&b->v[o], &b->v[i], sizeof(Vert) * 3); o += 3; } else { memcpy(&t[ns], &b->v[i], sizeof(Vert) * 3); ns += 3; }
  }
  while (m < nmark) { mark[m] = o; mark2[m++] = ns; }
  memcpy(&b->v[o], t, sizeof(Vert) * (size_t)ns); free(t);
  for (int i = 0; i < nmark; i++) mark2[i] += o;
}
void gm_update(GMesh *g, const MB *b) {
  if (!g->vao) {
    glGenVertexArrays(1, &g->vao);
    glGenBuffers(1, &g->vbo);
    glBindVertexArray(g->vao);
    glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
    setup_attribs();
    glBindVertexArray(0);
  }
  glBindBuffer(GL_ARRAY_BUFFER, g->vbo);
  if (b->n > g->cap) {
    g->cap = b->n + b->n / 2 + 64;
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(Vert) * g->cap, NULL, GL_DYNAMIC_DRAW);
  }
  if (b->n) glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)sizeof(Vert) * b->n, b->v);
  g->n = b->n;
  g->ni = 0;
}

void gm_free(GMesh *g) {
  if (g->vbo) glDeleteBuffers(1, &g->vbo);
  if (g->ebo) glDeleteBuffers(1, &g->ebo);
  if (g->sbo) glDeleteBuffers(1, &g->sbo);
  if (g->vao) glDeleteVertexArrays(1, &g->vao);
  memset(g, 0, sizeof *g);
}

void vert_dim(Vert *v, float k) {
  for (int c = 0; c < 3; c++) v->c[c] = (uint8_t)(v->c[c] * k); if (v->bone != VB_DYE) return;
  unsigned q = v->bone2 | (unsigned)v->w2 << 8, r = (unsigned)((q >> 11) * k + 0.5f), g = (unsigned)((q >> 5 & 63) * k + 0.5f), b = (unsigned)((q & 31) * k + 0.5f); q = r << 11 | g << 5 | b; v->bone2 = (uint8_t)q; v->w2 = (uint8_t)(q >> 8);
}
void vert_dye(Vert *v, int n, uint32_t a, uint32_t b) {
  unsigned q = (b >> 19 & 31) << 11 | (b >> 10 & 63) << 5 | (b >> 3 & 31);
  for (int i = 0; i < n; i++) if (v[i].bone == VB_DYE) {
    if (a) { v[i].c[0] = (uint8_t)(a >> 16); v[i].c[1] = (uint8_t)(a >> 8); v[i].c[2] = (uint8_t)a; }
    if (b) { v[i].bone2 = (uint8_t)q; v[i].w2 = (uint8_t)(q >> 8); }
  }
}
void mb_line(MB *o, V3 a, V3 b, V3 side, float hw, const float uva[2], const float uvb[2], float us, int layer, uint32_t c0, uint32_t c1, int across, float P, float duty, float phase, int kind) {
  Vert *v = mb_push(o, 6); if (!v) return;
  float d = (b.x - a.x) * side.z - (b.z - a.z) * side.x, q = floorf(hw * 1000 + 0.5f), f = fminf(P > 0 ? P / 16 : 0.5f, 0.996f);
  static const uint8_t E[2][6] = {{0, 1, 3, 0, 3, 2}, {0, 3, 1, 0, 2, 3}}; /* bit 0: koniec b, bit 1: druga strona */
  for (int k = 0; k < 6; k++) {
    int i = E[d < 0][k], e = i & 1, neg = i >> 1; const V3 *p = e ? &b : &a; const float *t = e ? uvb : uva; uint32_t c = e ? c1 : c0;
    memset(v + k, 0, sizeof *v); v[k].p[0] = p->x; v[k].p[1] = p->y; v[k].p[2] = p->z;
    v[k].n[0] = side.x; v[k].n[1] = (q + (neg ? 4096 : 0) + f) * (across ? -1 : 1); v[k].n[2] = side.z;
    v[k].uv[0] = t[0]; v[k].uv[1] = t[1]; v[k].uv[2] = (float)layer;
    v[k].c[0] = (uint8_t)(c >> 16); v[k].c[1] = (uint8_t)(c >> 8); v[k].c[2] = (uint8_t)c; v[k].c[3] = (uint8_t)(duty >= 1 ? 255 : fminf(duty * 255, 253));
    v[k].bone = VB_LINE; v[k].bone2 = duty >= 1 ? (uint8_t)(kind == KXL_RAIL ? 255 : kind == KXL_GROOVE ? 254 : 0) : (uint8_t)((phase - floorf(phase)) * 255 + 0.5f); v[k].w2 = (uint8_t)((int)(fminf(us, 1.26f) * 100 + 0.5f) | (kind == KXL_YELLOW ? 128 : 0));
  }
}
void mb_wire(MB *o, V3 a, V3 b, float hw) { /* drut: wstążka zawsze zwrócona do oka; shader pilnuje, żeby miała co najmniej piksel, i rozjaśnia ją, gdy naprawdę jest cieńsza */
  Vert *v = mb_push(o, 6); if (!v) return; V3 d = v3norm(v3sub(b, a)); static const signed char E[6][2] = {{0, -1}, {1, -1}, {1, 1}, {0, -1}, {1, 1}, {0, 1}};
  for (int k = 0; k < 6; k++) {
    const V3 *p = E[k][0] ? &b : &a; memset(v + k, 0, sizeof *v); v[k].p[0] = p->x; v[k].p[1] = p->y; v[k].p[2] = p->z; v[k].n[0] = d.x; v[k].n[1] = d.y; v[k].n[2] = d.z;
    v[k].uv[0] = hw * E[k][1]; v[k].uv[2] = (float)P_.layer; uint32_t c = P_.col; v[k].c[0] = (uint8_t)(c >> 16); v[k].c[1] = (uint8_t)(c >> 8); v[k].c[2] = (uint8_t)c; v[k].bone = VB_WIRE;
  }
}
