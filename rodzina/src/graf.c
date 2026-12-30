/* Sieć ulic dla aut — opis w graf.h. */
#include "town_int.h"
#include "graf.h"
#include "kx_nav.h"

int grN, grE; float edgeL[GR_E]; short nodeE[GR_N][6]; u8 nodeN[GR_N];
static const CityDef *Gr; static const KxRoads *Rd;

int gr_a(int e) { return Rd ? Rd->edge[e].a : Gr->edge[e].a; }
int gr_b(int e) { return Rd ? Rd->edge[e].b : Gr->edge[e].b; }
void gr_node(int n, float *x, float *z) { if (Rd) { *x = Rd->node[n].x; *z = Rd->node[n].z; } else { *x = Gr->node[n].x; *z = Gr->node[n].z; } }
char gr_typ(int e) { return Rd ? "NSMBBHRGS"[Rd->edge[e].prof] : Gr->edge[e].typ; }
int lanes_of(int e) { if (Rd) return kxr_lanes(Rd, e); char t = Gr->edge[e].typ; return t == 'B' || t == 'H' ? 2 : 1; }
float lane_off(int e, int l) {
  if (Rd) return kxr_lane_off(Rd, e, l);
  switch (Gr->edge[e].typ) { case 'B': return l ? 2.5f : 0.9f; case 'H': return l ? 2.6f : 0.95f; case 'M': return 0.8f; case 'R': return 0.8f; default: return 0.75f; }
}
int gr_limit(int e) { if (Rd) return mi_limit(e); switch (Gr->edge[e].typ) { case 'H': return 50; case 'B': return 35; case 'M': case 'R': return 30; default: return 25; } }
float lane_speed(int e, int l) {
  if (Rd) return gr_limit(e) / 4.25f * (l ? 0.86f : 0.95f);
  switch (Gr->edge[e].typ) { case 'H': return l ? 9.0f : 11.0f; case 'B': return 7.2f; case 'M': return 6.2f; case 'R': return 6.0f; default: return 4.8f; }
}
int gr_curvy(int e) { return Rd ? Rd->edge[e].n > 2 : Gr->edge[e].path >= 0; }
float gr_half(int e) { if (Rd) return kxr_half(&Rd->prof[Rd->edge[e].prof]); switch (Gr->edge[e].typ) { case 'B': case 'H': return 3.6f; default: return 1.8f; } }
void edge_pt(int e, int dir, float s, float *x, float *y, float *z, float *dx, float *dz) {
  float L = edgeL[e];
  if (Rd) {
    float q = dir ? L - s : s, o = s < 0 ? s : s > L ? s - L : 0; kxr_pt(Rd, e, CLAMP(q, 0, L), x, z, dx, dz); if (dir) { *dx = -*dx; *dz = -*dz; }
    *y = kxr_y(Rd, e, CLAMP(q, 0, L), 0) - (Rd->prof[Rd->edge[e].prof].curb ? KXR_CURB : 0); *x += *dx * o; *z += *dz * o; return;
  }
  const CEdge *E = &Gr->edge[e];
  if (E->path >= 0) {
    town_path_pt(E->path, dir ? L - s : s, x, y, z, dx, dz);
    if (dir) { *dx = -*dx; *dz = -*dz; }
    if (s < 0 || s > L) { float o = s < 0 ? s : s - L; *x += *dx * o; *z += *dz * o; }
    return;
  }
  const CNode *A = &Gr->node[dir ? E->b : E->a], *B = &Gr->node[dir ? E->a : E->b];
  *dx = (B->x - A->x) / L; *dz = (B->z - A->z) / L;
  *x = A->x + *dx * s; *z = A->z + *dz * s; *y = 0;
}
void lane_pt(int e, int dir, int lane, float s, float *x, float *y, float *z) {
  float dx, dz, o = lane_off(e, lane); edge_pt(e, dir, s, x, y, z, &dx, &dz); *x += -dz * o; *z += dx * o;
}
void gr_turn(Turn *T, int e, int dir, int lane, int ne, int nd, int nlane) {
  float x, y, z, ux, uz, vx, vz, L = edgeL[e];
  if (Rd) {
    const KxrEdge *E = &Rd->edge[e], *F = &Rd->edge[ne]; kxr_turn(Rd, &T->k, e, dir, lane, ne, nd, nlane); T->len = fmaxf(T->k.len, 0.05f);
    T->sT = L - (dir ? E->ta : E->tb); T->s0 = nd ? F->tb : F->ta; const KxrTurn *k = &T->k;
    ux = k->p[1][0] - k->p[0][0]; uz = k->p[1][1] - k->p[0][1]; vx = k->p[3][0] - k->p[2][0]; vz = k->p[3][1] - k->p[2][1];
    float n = sqrtf((ux * ux + uz * uz) * (vx * vx + vz * vz)) + 1e-9f, cr = (ux * vz - uz * vx) / n, dt = (ux * vx + uz * vz) / n;
    T->straight = dt > 0.86f; T->right = !T->straight && cr > 0; T->left = !T->straight && cr <= 0; return;
  }
  edge_pt(e, dir, L, &x, &y, &z, &ux, &uz);
  float X = x, Z = z;
  edge_pt(ne, nd, 0, &x, &y, &z, &vx, &vz);
  float o1 = lane_off(e, lane), o2 = lane_off(ne, nlane);
  float cr = ux * vz - uz * vx, dt = ux * vx + uz * vz;
  T->straight = dt > 0 && fabsf(cr) < 0.35f;
  T->right = !T->straight && cr > 0.2f; T->left = !T->straight && !T->right;
  if (T->straight || fabsf(cr) < 0.2f) {
    float R = dt > 0 ? 3.0f : 2.5f;
    T->p0[0] = X - ux * R - uz * o1; T->p0[1] = Z - uz * R + ux * o1;
    T->p2[0] = X + vx * R - vz * o2; T->p2[1] = Z + vz * R + vx * o2;
    T->p1[0] = dt > 0 ? (T->p0[0] + T->p2[0]) * 0.5f : X + ux * 2.5f; T->p1[1] = dt > 0 ? (T->p0[1] + T->p2[1]) * 0.5f : Z + uz * 2.5f;
    T->sT = L - R; T->s0 = R;
  } else { /* przecięcie osi pasów: A + u*t1 = B + v*t2 */
    float ax = X - uz * o1, az = Z + ux * o1, bx = X - vz * o2, bz = Z + vx * o2, wx = bx - ax, wz = bz - az;
    float t1 = (wx * vz - wz * vx) / cr, t2 = (wx * uz - wz * ux) / cr, R = cr > 0 ? 2.35f : 3.0f; /* w prawo ciaśniej, żeby nie ścinać rogu chodnika */
    T->p1[0] = ax + ux * t1; T->p1[1] = az + uz * t1;
    T->p0[0] = T->p1[0] - ux * R; T->p0[1] = T->p1[1] - uz * R;
    T->p2[0] = T->p1[0] + vx * R; T->p2[1] = T->p1[1] + vz * R;
    T->sT = L + t1 - R; T->s0 = t2 + R;
  }
  float px = T->p0[0], pz = T->p0[1]; T->len = 0;
  for (int k = 1; k <= 8; k++) { float t = k / 8.0f, u = 1 - t, qx = u * u * T->p0[0] + 2 * u * t * T->p1[0] + t * t * T->p2[0], qz = u * u * T->p0[1] + 2 * u * t * T->p1[1] + t * t * T->p2[1]; T->len += sqrtf((qx - px) * (qx - px) + (qz - pz) * (qz - pz)); px = qx; pz = qz; }
}
void gr_turn_at(const Turn *T, float s, float *x, float *z) {
  if (Rd) { float a, b; kxr_turn_pt(Rd, &T->k, s, x, NULL, z, &a, &b); return; }
  float t = CLAMP(s / T->len, 0, 1), u = 1 - t; *x = u * u * T->p0[0] + 2 * u * t * T->p1[0] + t * t * T->p2[0]; *z = u * u * T->p0[1] + 2 * u * t * T->p1[1] + t * t * T->p2[1];
}
int graph_nearest(float x, float y, float z, int *E, float *S) {
  float best = 1e9f; *E = -1;
  if (Rd) { /* zaułek tylko wtedy, gdy ulica jest wyraźnie dalej */
    static const float D[4] = {14, 40, 150, 700}; for (int k = 0; k < 4 && *E < 0; k++) *E = kxr_near(Rd, x, z, D[k], S, NULL);
    if (*E >= 0 && Rd->edge[*E].prof == 0) { float s, l, l0; int e0 = kxr_near(Rd, x, z, 700, &s, &l0), e = kxr_near_mask(Rd, x, z, fabsf(l0) + 5, 0xFFFFFFFEu, &s, &l); (void)e0; if (e >= 0 && fabsf(l0) > 1.4f) { *E = e; *S = s; } }
    return *E >= 0;
  }
  if (!Gr) return 0;
  for (int e = 0; e < grE; e++) {
    float L = edgeL[e], step = Gr->edge[e].path >= 0 ? 2.0f : fmaxf(L, 0.1f), qx, qy, qz, dx, dz;
    for (float s0 = 0; s0 < L; s0 += step) {
      edge_pt(e, 0, s0, &qx, &qy, &qz, &dx, &dz);
      float t = CLAMP((x - qx) * dx + (z - qz) * dz, 0, fminf(step, L - s0)), ex = qx + dx * t - x, ez = qz + dz * t - z;
      float d = ex * ex + ez * ez + (fabsf(qy - y) > 1.5f ? 900 : 0); /* droga na innym poziomie (estakada) tylko w ostateczności */
      if (d < best) { best = d; *E = e; *S = s0 + t; }
    }
  }
  return *E >= 0;
}
void gr_dist(int e, float s, float *dist) {
  if (Rd) kxn_graph_dist(grN, grE, &Rd->edge[0].a, &Rd->edge[0].b, (int)(sizeof(KxrEdge) / sizeof(short)), edgeL, e, s, dist);
  else kxn_graph_dist(grN, grE, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, e, s, dist);
}
float gr_via(int e, int d, float s, int ge, float gs, const float *dist) {
  if (e == ge && (d ? gs <= s : gs >= s)) return fabsf(gs - s);
  return (d ? s : edgeL[e] - s) + dist[edge_end(e, d)];
}
int gr_next(int n, int ge, float gs, const float *dist, int from, float back) {
  float bw = 1e9f; int best = -1;
  for (int k = 0; k < nodeN[n]; k++) { int e = nodeE[n][k], d = gr_out(e, n); float w = gr_via(e, d, d ? edgeL[e] : 0, ge, gs, dist) + (e == from ? back : 0); if (w < bw) { bw = w; best = e; } }
  return best;
}
int gr_node_at(float x, float z) {
  if (Rd) { KxrHit q; return kxr_query(Rd, x, z, &q) && q.kind == KXR_JUNCTION ? q.node : -1; }
  for (int k = 0; k < grN; k++) if (fabsf(x - Gr->node[k].x) < Gr->node[k].hx + 0.2f && fabsf(z - Gr->node[k].z) < Gr->node[k].hz + 0.2f) return k;
  return -1;
}
static int along_z(int e, int dir) { float x, y, z, dx, dz; edge_pt(e, dir, edgeL[e], &x, &y, &z, &dx, &dz); return fabsf(dz) > fabsf(dx); }
float gr_stop(int e, int dir) { if (Rd) return kxr_stop(Rd, e, dir); const CNode *n = &Gr->node[edge_end(e, dir)]; return edgeL[e] - (along_z(e, dir) ? n->hz : n->hx) - 1.35f; }
int gr_rule(int e, int dir) { return Rd ? mi_rule(e, !dir) : Gr->node[edge_end(e, dir)].light ? 2 : 3; }
float gr_green(int e, int dir) { return Rd ? mi_green_arm(mi_arm(e, !dir), edge_end(e, dir)) : town_light_state(edge_end(e, dir), along_z(e, dir)) ? 99 : 0; }
int gr_light(int e, int dir) { return Rd ? mi_light_arm(mi_arm(e, !dir), edge_end(e, dir)) : town_light_state(edge_end(e, dir), along_z(e, dir)); }

void gr_init(const CityDef *c) {
  Gr = c; Rd = Mi && c ? &Mi->road : NULL; grN = Rd ? Rd->nnode : c ? c->nnode : 0; grE = Rd ? Rd->nedge : c ? c->nedge : 0;
  if (grN > GR_N) grN = GR_N;
  if (grE > GR_E) grE = GR_E;
  memset(nodeN, 0, sizeof nodeN);
  for (int e = 0; e < grE; e++) {
    int a = gr_a(e), b = gr_b(e);
    if (Rd) edgeL[e] = Rd->edge[e].len;
    else { const CEdge *E = &Gr->edge[e]; const CNode *A = &Gr->node[a], *B = &Gr->node[b]; edgeL[e] = E->path >= 0 ? town_path_len(E->path) : sqrtf((A->x - B->x) * (A->x - B->x) + (A->z - B->z) * (A->z - B->z)); }
    if (nodeN[a] < 6) nodeE[a][nodeN[a]++] = (short)e;
    if (nodeN[b] < 6) nodeE[b][nodeN[b]++] = (short)e;
  }
}
