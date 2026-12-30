/* KroniX Engine — kolizje statyczne (patrz kx_coll.h). */
#include "kx_coll.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, z, hx, hz, c, s, r; unsigned mask; int box; unsigned saved; /* maska wyłączonego kształtu */ } Shape;
typedef struct { int shape, next; } Link;
struct KxColl {
  int w, h; float k; /* kratek na jednostkę: 1, a na mapach kilkukilometrowych 0,5 */
  int *head;          /* pierwszy link w kubełku */
  Shape *sh; int nsh, csh;
  Link *ln; int nln, cln;
};

KxColl *kxc_create(int w, int h) {
  KxColl *c = calloc(1, sizeof *c);
  if (!c) return NULL;
  c->k = (double)w * h > 1.5e6 ? 0.5f : 1;
  w = (int)ceilf(w * c->k); h = (int)ceilf(h * c->k);
  c->w = w > 1 ? w : 1; c->h = h > 1 ? h : 1;
  c->head = malloc(sizeof(int) * c->w * c->h);
  kxc_clear(c);
  return c;
}
void kxc_free(KxColl *c) {
  if (!c) return;
  free(c->head); free(c->sh); free(c->ln); free(c);
}
void kxc_clear(KxColl *c) {
  if (!c) return;
  for (int i = 0; i < c->w * c->h; i++) c->head[i] = -1;
  c->nsh = c->nln = 0;
}
int kxc_count(const KxColl *c) { return c ? c->nsh : 0; }

static void insert(KxColl *c, int id, float x0, float z0, float x1, float z1) {
  int ix0 = (int)floorf((x0) * c->k), iz0 = (int)floorf((z0) * c->k), ix1 = (int)floorf((x1) * c->k), iz1 = (int)floorf((z1) * c->k);
  if (ix0 < 0) ix0 = 0;
  if (iz0 < 0) iz0 = 0;
  if (ix1 >= c->w) ix1 = c->w - 1;
  if (iz1 >= c->h) iz1 = c->h - 1;
  for (int z = iz0; z <= iz1; z++)
    for (int x = ix0; x <= ix1; x++) {
      if (c->nln == c->cln) { c->cln = c->cln ? c->cln * 2 : 256; c->ln = realloc(c->ln, sizeof(Link) * c->cln); }
      Link *l = &c->ln[c->nln];
      l->shape = id; l->next = c->head[z * c->w + x];
      c->head[z * c->w + x] = c->nln++;
    }
}
static int add(KxColl *c, Shape s) {
  if (c->nsh == c->csh) { c->csh = c->csh ? c->csh * 2 : 128; c->sh = realloc(c->sh, sizeof(Shape) * c->csh); }
  c->sh[c->nsh] = s;
  return c->nsh++;
}
void kxc_circle(KxColl *c, float x, float z, float r, unsigned mask) {
  if (!c) return;
  Shape s = {x, z, r, r, 1, 0, r, mask, 0, 0};
  int id = add(c, s);
  insert(c, id, x - r, z - r, x + r, z + r);
}
void kxc_box(KxColl *c, float cx, float cz, float hx, float hz, float yaw, unsigned mask) {
  if (!c) return;
  Shape s = {cx, cz, hx, hz, cosf(yaw), sinf(yaw), sqrtf(hx * hx + hz * hz), mask, 1, 0};
  int id = add(c, s);
  insert(c, id, cx - s.r, cz - s.r, cx + s.r, cz + s.r);
}

int kxc_enable(KxColl *c, float x, float z, int on) {
  int ix = (int)floorf((x) * c->k), iz = (int)floorf((z) * c->k), n = 0;
  if (!c || ix < 0 || iz < 0 || ix >= c->w || iz >= c->h) return 0;
  for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) {
    Shape *s = &c->sh[c->ln[l].shape];
    if (fabsf(s->x - x) + fabsf(s->z - z) > 0.01f) continue;
    if (!on && s->mask) { s->saved = s->mask; s->mask = 0; n++; }
    else if (on && s->saved) { s->mask = s->saved; s->saved = 0; n++; }
  }
  return n;
}

int kxc_hollow(KxColl *c, float x, float z, int on) {
  int n = 0; if (!c) return 0; int ix = (int)floorf(x * c->k), iz = (int)floorf(z * c->k); if (ix < 0 || iz < 0 || ix >= c->w || iz >= c->h) return 0;
  for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) { Shape *s = &c->sh[c->ln[l].shape]; if (!s->box || fabsf(s->x - x) + fabsf(s->z - z) > 0.01f) continue; if (on) s->mask |= KXC_HOLLOW; else s->mask &= ~(unsigned)KXC_HOLLOW; n++; }
  return n;
}

/* wektor wypchnięcia koła (x,z,r) z kształtu; 0 = brak kolizji */
static int push(const Shape *s, float x, float z, float r, float *ox, float *oz) {
  float dx = x - s->x, dz = z - s->z;
  if (!s->box) {
    float d2 = dx * dx + dz * dz, rr = r + s->r;
    if (d2 >= rr * rr) return 0;
    float d = sqrtf(d2);
    if (d < 1e-5f) { *ox = rr; *oz = 0; return 1; }
    *ox = dx / d * (rr - d); *oz = dz / d * (rr - d);
    return 1;
  }
  /* do układu prostokąta (odwrotność obrotu m4_roty) */
  float lx = dx * s->c - dz * s->s, lz = dx * s->s + dz * s->c;
  float qx = lx < -s->hx ? -s->hx : lx > s->hx ? s->hx : lx;
  float qz = lz < -s->hz ? -s->hz : lz > s->hz ? s->hz : lz;
  float ex = lx - qx, ez = lz - qz, e2 = ex * ex + ez * ez;
  float px, pz;
  if (e2 > 1e-10f) {
    if (e2 >= r * r) return 0;
    float e = sqrtf(e2);
    px = ex / e * (r - e); pz = ez / e * (r - e);
  } else {
    /* środek koła w prostokącie: wypchnij najkrótszą drogą */
    float mx = s->hx - fabsf(lx), mz = s->hz - fabsf(lz);
    if (mx < mz) { px = (lx < 0 ? -1 : 1) * (mx + r); pz = 0; }
    else { px = 0; pz = (lz < 0 ? -1 : 1) * (mz + r); }
  }
  /* z powrotem do świata */
  *ox = px * s->c + pz * s->s; *oz = -px * s->s + pz * s->c;
  return 1;
}

static int hit(unsigned m, unsigned q) { return (m & q & (KXC_HOLLOW - 1)) && !((q & KXC_INSIDE) && (m & KXC_HOLLOW)); }
int kxc_near(const KxColl *c, float x, float z, float r, unsigned mask, KxcNear *o, int max) {
  int n = 0, ix0 = (int)floorf((x - r) * c->k), iz0 = (int)floorf((z - r) * c->k), ix1 = (int)floorf((x + r) * c->k), iz1 = (int)floorf((z + r) * c->k);
  if (!c) return 0;
  for (int iz = iz0 < 0 ? 0 : iz0; iz <= iz1 && iz < c->h; iz++)
    for (int ix = ix0 < 0 ? 0 : ix0; ix <= ix1 && ix < c->w; ix++)
      for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) {
        const Shape *s = &c->sh[c->ln[l].shape]; float dx = s->x - x, dz = s->z - z; int dup = 0;
        if (!hit(s->mask, mask) || dx * dx + dz * dz > (r + s->r) * (r + s->r)) continue;
        for (int k = 0; k < n && !dup; k++) dup = o[k].x == s->x && o[k].z == s->z;
        if (dup) continue;
        KxcNear q = {s->x, s->z, s->c, -s->s, s->hx, s->hz};
        if (n < max) o[n++] = q; else { /* pełno: zostają najbliższe */
          int w = 0; float wd = 0; for (int k = 0; k < n; k++) { float a = o[k].x - x, b = o[k].z - z; if (a * a + b * b > wd) { wd = a * a + b * b; w = k; } }
          if (dx * dx + dz * dz < wd) o[w] = q;
        }
      }
  return n;
}

int kxc_overlap(const KxColl *c, float x, float z, float r, unsigned mask) {
  if (!c) return 0;
  int ix0 = (int)floorf((x - r) * c->k), iz0 = (int)floorf((z - r) * c->k), ix1 = (int)floorf((x + r) * c->k), iz1 = (int)floorf((z + r) * c->k);
  for (int iz = iz0; iz <= iz1; iz++)
    for (int ix = ix0; ix <= ix1; ix++) {
      if (ix < 0 || iz < 0 || ix >= c->w || iz >= c->h) continue;
      for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) {
        const Shape *s = &c->sh[c->ln[l].shape];
        float ox, oz;
        if (hit(s->mask, mask) && push(s, x, z, r, &ox, &oz)) return 1;
      }
    }
  return 0;
}

int kxc_resolve(const KxColl *c, float *x, float *z, float r, unsigned mask) {
  if (!c) return 0;
  int moved = 0;
  for (int it = 0; it < 3; it++) {
    int any = 0;
    int ix0 = (int)floorf((*x - r) * c->k), iz0 = (int)floorf((*z - r) * c->k), ix1 = (int)floorf((*x + r) * c->k), iz1 = (int)floorf((*z + r) * c->k);
    for (int iz = iz0; iz <= iz1; iz++)
      for (int ix = ix0; ix <= ix1; ix++) {
        if (ix < 0 || iz < 0 || ix >= c->w || iz >= c->h) continue;
        for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) {
          const Shape *s = &c->sh[c->ln[l].shape];
          float ox, oz;
          if (!hit(s->mask, mask) || !push(s, *x, *z, r, &ox, &oz)) continue;
          *x += ox * 1.001f; *z += oz * 1.001f;
          any = moved = 1;
        }
      }
    if (!any) break;
  }
  return moved;
}

static int seg_box(const Shape *s, float x0, float z0, float x1, float z1, float cut) { /* 1 = odcinek przechodzi przez prostokąt, a żaden jego koniec w nim nie leży */
  float hx = s->hx - cut, hz = s->hz - cut; if (hx <= 0 || hz <= 0) return 0;
  float ax = x0 - s->x, az = z0 - s->z, bx = x1 - s->x, bz = z1 - s->z, px = ax * s->c - az * s->s, pz = ax * s->s + az * s->c, qx = bx * s->c - bz * s->s, qz = bx * s->s + bz * s->c;
  if ((fabsf(px) < s->hx && fabsf(pz) < s->hz) || (fabsf(qx) < s->hx && fabsf(qz) < s->hz)) return 0;
  float t0 = 0, t1 = 1, d[2] = {qx - px, qz - pz}, o[2] = {px, pz}, h[2] = {hx, hz};
  for (int k = 0; k < 2; k++) {
    if (fabsf(d[k]) < 1e-6f) { if (fabsf(o[k]) > h[k]) return 0; continue; }
    float a = (-h[k] - o[k]) / d[k], b = (h[k] - o[k]) / d[k]; if (a > b) { float t = a; a = b; b = t; }
    if (a > t0) t0 = a; if (b < t1) t1 = b; if (t0 > t1) return 0;
  }
  return 1;
}
int kxc_los(const KxColl *c, float x0, float z0, float x1, float z1, float cut) {
  if (!c) return 1;
  float ax = x0 * c->k, az = z0 * c->k, dx = x1 * c->k - ax, dz = z1 * c->k - az; int ix = (int)floorf(ax), iz = (int)floorf(az), ex = (int)floorf(ax + dx), ez = (int)floorf(az + dz), sx = dx > 0 ? 1 : -1, sz = dz > 0 ? 1 : -1;
  float ux = fabsf(dx) > 1e-6f ? 1 / fabsf(dx) : 1e9f, uz = fabsf(dz) > 1e-6f ? 1 / fabsf(dz) : 1e9f, tx = (dx > 0 ? ix + 1 - ax : ax - ix) * ux, tz = (dz > 0 ? iz + 1 - az : az - iz) * uz; int last[4] = {-1, -1, -1, -1}, nl = 0;
  for (int n = abs(ex - ix) + abs(ez - iz) + 1; n > 0; n--) {
    if (ix >= 0 && iz >= 0 && ix < c->w && iz < c->h) for (int l = c->head[iz * c->w + ix]; l >= 0; l = c->ln[l].next) {
      int id = c->ln[l].shape; const Shape *s = &c->sh[id]; if (!(s->mask & KXC_SIGHT) || !s->box || id == last[0] || id == last[1] || id == last[2] || id == last[3]) continue;
      if (seg_box(s, x0, z0, x1, z1, cut)) return 0; last[nl++ & 3] = id;
    }
    if (tx < tz) { tx += ux; ix += sx; } else { tz += uz; iz += sz; }
  }
  return 1;
}
int kxc_los_wide(const KxColl *c, float x0, float z0, float x1, float z1, float cut, float w) {
  if (kxc_los(c, x0, z0, x1, z1, cut)) return 1; float dx = x1 - x0, dz = z1 - z0, d = sqrtf(dx * dx + dz * dz); if (d < 1e-3f) return 1; dx *= w / d; dz *= w / d;
  return kxc_los(c, x0, z0, x1 - dz, z1 + dx, cut) || kxc_los(c, x0, z0, x1 + dz, z1 - dx, cut);
}

static int ray_free(const KxColl *c, float x, float z, float vx, float vz, float r, float look, unsigned mask) {
  return !kxc_overlap(c, x + vx * look, z + vz * look, r, mask) && !kxc_overlap(c, x + vx * look * 0.5f, z + vz * look * 0.5f, r, mask);
}
int kxc_steer(const KxColl *c, float x, float z, float *vx, float *vz, float r, float look, int *side, unsigned mask) {
  static const float A[6][2] = {{0.921f, 0.389f}, {0.717f, 0.717f}, {0.454f, 0.891f}, {0.17f, 0.985f}, {-0.29f, 0.957f}, {-0.70f, 0.71f}}; /* cos, sin */
  if (ray_free(c, x, z, *vx, *vz, r, look, mask)) { *side = 0; return 1; }
  int first = *side ? *side : 1;
  for (int i = 0; i < 6; i++)
    for (int k = 0; k < 2; k++) {
      int s = k ? -first : first;
      if (k && *side && i < 4) continue; /* zaczęte omijanie kończy tą samą stroną */
      float nx = *vx * A[i][0] + *vz * A[i][1] * s, nz = *vz * A[i][0] - *vx * A[i][1] * s;
      if (!ray_free(c, x, z, nx, nz, r, look, mask)) continue;
      *vx = nx; *vz = nz; *side = s;
      return 1;
    }
  *side = -first;
  return 0;
}
