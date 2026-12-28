#include "kx_plan.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int off(const KxPlan *v, float ax, float ay, float bx, float by, float w) {
  return (ax < bx ? bx : ax) < v->x0 - w || (ax < bx ? ax : bx) > v->x1 + w || (ay < by ? by : ay) < v->y0 - w || (ay < by ? ay : by) > v->y1 + w;
}
void kxpl_roads(const KxPlan *v, const KxRoads *r, uint32_t profs, float minpx, float rim, uint32_t rimcol, uint32_t col) {
  for (int pass = rim > 0 ? 0 : 1; pass < 2; pass++) for (int e = 0; e < r->nedge; e++) {
    const KxrEdge *E = &r->edge[e]; if (!(profs >> E->prof & 1)) continue;
    float w = kxr_half(&r->prof[E->prof]) * 2 * v->s; if (w < minpx) w = minpx;
    if (!pass) w += rim * 2;
    const KxrPt *p = &r->pt[E->p0]; float ax = v->vx + p->x * v->s, ay = v->vy + p->z * v->s; uint32_t c = pass ? col : rimcol; int cap = w > 2.6f;
    if (cap && !off(v, ax, ay, ax, ay, w)) d2_circle(ax, ay, w * 0.5f, c);
    for (int k = 1; k < E->n; k++) { /* w oddali co kilka punktów łamanej, ale nigdy odcinek krótszy niż parę pikseli */
      float bx = v->vx + p[k].x * v->s, by = v->vy + p[k].z * v->s; if (k < E->n - 1 && fabsf(bx - ax) + fabsf(by - ay) < 5) continue;
      if (!off(v, ax, ay, bx, by, w)) { d2_line(ax, ay, bx, by, w, c); if (cap) d2_circle(bx, by, w * 0.5f, c); }
      ax = bx; ay = by;
    }
  }
}
void kxpl_line(const KxPlan *v, const float *xz, int stride, int n, float px, float dash, uint32_t col) {
  float s = 0;
  for (int k = 0; k + 1 < n; k++) {
    const float *a = xz + k * stride, *b = a + stride; float ax = v->vx + a[0] * v->s, ay = v->vy + a[stride - 1] * v->s, bx = v->vx + b[0] * v->s, by = v->vy + b[stride - 1] * v->s, L = hypotf(bx - ax, by - ay);
    if (L < 1e-4f) continue;
    if (!off(v, ax, ay, bx, by, px)) {
      if (dash <= 0) d2_line(ax, ay, bx, by, px, col);
      else for (float t = -fmodf(s, dash * 2); t < L; t += dash * 2) { float t0 = t < 0 ? 0 : t, t1 = t + dash > L ? L : t + dash; if (t1 > t0) d2_line(ax + (bx - ax) * t0 / L, ay + (by - ay) * t0 / L, ax + (bx - ax) * t1 / L, ay + (by - ay) * t1 / L, px, col); }
    }
    s += L;
  }
}
void kxpl_box(const KxPlan *v, float x, float z, float yaw, float w, float d, uint32_t col) {
  float X = v->vx + x * v->s, Y = v->vy + z * v->s, r = (w + d) * v->s; if (off(v, X, Y, X, Y, r)) return;
  float c = cosf(yaw) * v->s * 0.5f, s = sinf(yaw) * v->s * 0.5f, q[8]; uint32_t k[4] = {col, col, col, col}; static const float C[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  for (int i = 0; i < 4; i++) { float lx = C[i][0] * w, lz = C[i][1] * d; q[i * 2] = X + lx * c + lz * s; q[i * 2 + 1] = Y - lx * s + lz * c; }
  d2_quad(q, k);
}
int kxpl_street(const KxRoads *r, int e, float every, float (*out)[2], int max) {
  float L = r->edge[e].len; int n = (int)(L / every); if (n < 1) n = 1;
  if (n > max) n = max;
  for (int i = 0; i < n; i++) { float dx, dz; kxr_pt(r, e, L * (i + 0.5f) / n, &out[i][0], &out[i][1], &dx, &dz); }
  return n;
}
void kxpl_mini(KxMinimap *m, const KxRoads *r, uint32_t profs, uint32_t walk, uint32_t road, uint32_t axis) {
  static unsigned char *hit; static int cap; static int list[512]; int n = 0; float N = (float)KXM_N / KXM_PX;
  if (cap < r->nedge) { free(hit); cap = r->nedge; hit = (unsigned char *)malloc((size_t)cap); if (!hit) { cap = 0; return; } }
  memset(hit, 0, (size_t)cap);
  for (int e = 0; e < r->nedge && n < 512; e++) { /* odcinki, które zahaczają o okno */
    const KxrEdge *E = &r->edge[e]; if (!(profs >> E->prof & 1)) continue;
    float w = kxr_full(&r->prof[E->prof]) + 1; const KxrPt *p = &r->pt[E->p0];
    for (int k = 0; k + 1 < E->n && !hit[e]; k++) if (fmaxf(p[k].x, p[k + 1].x) > m->nx - w && fminf(p[k].x, p[k + 1].x) < m->nx + N + w && fmaxf(p[k].z, p[k + 1].z) > m->nz - w && fminf(p[k].z, p[k + 1].z) < m->nz + N + w) { hit[e] = 1; list[n++] = e; }
  }
  for (int pass = 0; pass < 3; pass++) for (int i = 0; i < n; i++) {
    const KxrEdge *E = &r->edge[list[i]]; const KxrProf *P = &r->prof[E->prof]; const KxrPt *p = &r->pt[E->p0];
    if (pass == 2) { /* oś: jasne kreski na szerszych ulicach */
      if (!P->paint) continue;
      for (float s = E->ta + 1; s < E->tb - 1.3f; s += 3) { float x0, z0, x1, z1, dx, dz; kxr_pt(r, list[i], s, &x0, &z0, &dx, &dz); if (x0 < m->nx - 2 || z0 < m->nz - 2 || x0 > m->nx + N + 2 || z0 > m->nz + N + 2) continue; kxr_pt(r, list[i], s + 1.3f, &x1, &z1, &dx, &dz); kxm_stroke(m, x0, z0, x1, z1, 0.16f, axis); }
      continue;
    }
    float w = (pass ? kxr_half(P) : kxr_full(P)) * 2; if (!pass && !P->curb) continue;
    for (int k = 0; k + 1 < E->n; k++) if (fmaxf(p[k].x, p[k + 1].x) > m->nx - w && fminf(p[k].x, p[k + 1].x) < m->nx + N + w && fmaxf(p[k].z, p[k + 1].z) > m->nz - w && fminf(p[k].z, p[k + 1].z) < m->nz + N + w) kxm_stroke(m, p[k].x, p[k].z, p[k + 1].x, p[k + 1].z, w, pass ? road : walk);
  }
}
