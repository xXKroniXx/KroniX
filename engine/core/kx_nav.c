/* KroniX Engine — szukanie drogi (kx_nav.h) */
#include "kx_nav.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

int kxn_grid_step(int (*solid)(void *ctx, int x, int z), void *ctx, int sx, int sz, int gx, int gz, int *nx, int *nz) {
  enum { BW = KXN_R * 2 + 1 };
  static short prev[BW * BW], queue[BW * BW];
  static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  int ox = sx - KXN_R, oz = sz - KXN_R, lx = gx - ox, lz = gz - oz;
  if ((sx == gx && sz == gz) || lx < 0 || lz < 0 || lx >= BW || lz >= BW) return 0;
  memset(prev, 0xFF, sizeof prev);
  int head = 0, tail = 0, start = KXN_R * BW + KXN_R, goal = lz * BW + lx, found = 0;
  prev[start] = (short)start;
  queue[tail++] = (short)start;
  while (head < tail && !found) {
    int cur = queue[head++], cx = cur % BW, cz = cur / BW;
    for (int k = 0; k < 4; k++) {
      int x = cx + D[k][0], z = cz + D[k][1], id = z * BW + x;
      if (x < 0 || z < 0 || x >= BW || z >= BW || prev[id] >= 0) continue;
      if (id != goal && solid(ctx, x + ox, z + oz)) continue;
      prev[id] = (short)cur;
      if (id == goal) { found = 1; break; }
      queue[tail++] = (short)id;
    }
  }
  if (!found) return 0;
  int cur = goal;
  while (prev[cur] != start) cur = prev[cur];
  *nx = cur % BW + ox; *nz = cur / BW + oz;
  return 1;
}

void kxn_graph_dist(int nnode, int nedge, const short *a, const short *b, int stride, const float *len, int edge, float s, float *dist) {
  for (int n = 0; n < nnode; n++) dist[n] = 1e8f;
  if (edge < 0 || edge >= nedge) return;
  dist[a[edge * stride]] = s; dist[b[edge * stride]] = len[edge] - s;
  for (int it = 0, ch = 1; it < nnode && ch; it++) { /* relaksacja: graf ulic ma małą średnicę, kilka–kilkanaście przebiegów */
    ch = 0;
    for (int e = 0; e < nedge; e++) {
      int u = a[e * stride], v = b[e * stride];
      if (dist[u] + len[e] < dist[v] - 0.01f) { dist[v] = dist[u] + len[e]; ch = 1; }
      if (dist[v] + len[e] < dist[u] - 0.01f) { dist[u] = dist[v] + len[e]; ch = 1; }
    }
  }
}

int kxn_grid_path(int (*cost)(void *ctx, int x, int z), void *ctx, int sx, int sz, int gx, int gz, short *out, int max) {
  enum { N = KXN_P * 2 + 1, B = 16, CAP = N * N };
  static unsigned short dist[CAP];
  static unsigned char from[CAP], done[CAP];
  static short q[B][CAP / 2]; /* kubełki Diala: koszt kafla < 16, więc wystarczy 16 kolejek w kółko */
  int nq[B] = {0}, left = 1, cur = 0, best, bd;
  static const signed char DX[4] = {1, 0, -1, 0}, DZ[4] = {0, 1, 0, -1};
  if (max <= 0) return 0;
  for (int i = 0; i < CAP; i++) { dist[i] = 65535; done[i] = 0; }
  int s = KXN_P * N + KXN_P, g = -1, ox = sx - KXN_P, oz = sz - KXN_P;
  if (gx >= ox && gz >= oz && gx < ox + N && gz < oz + N) g = (gz - oz) * N + gx - ox;
  dist[s] = 0; from[s] = 4; q[0][nq[0]++] = (short)s;
  best = s; bd = abs(gx - sx) + abs(gz - sz);
  while (left > 0) {
    int b = cur % B;
    if (!nq[b]) { cur++; continue; }
    int k = q[b][--nq[b]]; left--;
    if (done[k] || dist[k] != cur) continue;
    done[k] = 1;
    int x = k % N + ox, z = k / N + oz, m = abs(gx - x) + abs(gz - z);
    if (m < bd) { bd = m; best = k; }
    if (k == g) break;
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], nz = z + DZ[d];
      if (nx < ox || nz < oz || nx >= ox + N || nz >= oz + N) continue;
      int n = (nz - oz) * N + nx - ox;
      if (done[n]) continue;
      int c = cost(ctx, nx, nz);
      if (c <= 0) continue;
      if (c > 15) c = 15;
      int nd = cur + c;
      if (nd >= dist[n]) continue;
      int nb = nd % B;
      if (nq[nb] >= CAP / 2) continue;
      dist[n] = (unsigned short)nd; from[n] = (unsigned char)d; q[nb][nq[nb]++] = (short)n; left++;
    }
  }
  int len = 0;
  for (int k = best; k != s && len < CAP; k -= DX[from[k]] + DZ[from[k]] * N) len++;
  int n = len < max ? len : max, i = len;
  for (int k = best; k != s; k -= DX[from[k]] + DZ[from[k]] * N) { i--; if (i < n) { out[i * 2] = (short)(k % N + ox); out[i * 2 + 1] = (short)(k / N + oz); } }
  return n;
}

/* ---------------------------------------------------------------- obchodzenie pudeł po narożnikach */
static void box_local(const KxnBox *b, float x, float z, float *u, float *v) { float dx = x - b->x, dz = z - b->z; *u = dx * b->fx + dz * b->fz; *v = -dx * b->fz + dz * b->fx; }
static void box_world(const KxnBox *b, float u, float v, float *x, float *z) { *x = b->x + b->fx * u - b->fz * v; *z = b->z + b->fz * u + b->fx * v; }
static int box_in(const KxnBox *b, float x, float z, float m) { float u, v; box_local(b, x, z, &u, &v); return fabsf(u) < b->hl - m && fabsf(v) < b->hw - m; }
static int box_cut(const KxnBox *b, float ax, float az, float bx, float bz) { /* odcinek wchodzi do środka pudła */
  float u0, v0, u1, v1, t0 = 0, t1 = 1, L = b->hl - 0.004f, W = b->hw - 0.004f; box_local(b, ax, az, &u0, &v0); box_local(b, bx, bz, &u1, &v1);
  for (int k = 0; k < 2; k++) {
    float p = k ? v0 : u0, d = (k ? v1 : u1) - p, h = k ? W : L;
    if (fabsf(d) < 1e-6f) { if (fabsf(p) >= h) return 0; continue; }
    float a = (-h - p) / d, c = (h - p) / d; if (a > c) { float q = a; a = c; c = q; }
    if (a > t0) t0 = a;
    if (c < t1) t1 = c;
    if (t0 >= t1) return 0;
  }
  return 1;
}
static int seg_clear(const KxnBox *b, int n, float ax, float az, float bx, float bz) { for (int i = 0; i < n; i++) if (box_cut(&b[i], ax, az, bx, bz)) return 0; return 1; }
static int way_free(int (*free_)(void *ctx, float x, float z), void *ctx, float ax, float az, float bx, float bz) { /* ściany po drodze między narożnikami */
  float dx = bx - ax, dz = bz - az, d = sqrtf(dx * dx + dz * dz); int m = (int)(d / 0.35f);
  for (int k = 1; k <= m; k++) if (!free_(ctx, ax + dx * k / (m + 1), az + dz * k / (m + 1))) return 0;
  return 1;
}
int kxn_box_step(const KxnBox *b, int n, float sx, float sz, float gx, float gz, int (*free_)(void *ctx, float x, float z), void *ctx, float *nx, float *nz) {
  if (n > KXN_BOXES) n = KXN_BOXES;
  *nx = gx; *nz = gz;
  for (int i = 0; i < n; i++) if (box_in(&b[i], sx, sz, 0.01f)) { /* stoi w obrysie: najpierw najbliższym bokiem na zewnątrz */
    float u, v, best = 1e9f, bu = 0, bv = 0; box_local(&b[i], sx, sz, &u, &v);
    for (int k = 0; k < 4; k++) {
      float pu = k == 0 ? b[i].hl : k == 1 ? -b[i].hl : u, pv = k == 2 ? b[i].hw : k == 3 ? -b[i].hw : v, x, z, d; box_world(&b[i], pu * 1.001f, pv * 1.001f, &x, &z);
      d = fabsf(pu - u) + fabsf(pv - v); for (int j = 0; j < n; j++) if (j != i && box_in(&b[j], x, z, 0.01f)) d += 4;
      if (free_ && !free_(ctx, x, z)) d += 4;
      if (d < best) { best = d; bu = pu * 1.02f; bv = pv * 1.02f; }
    }
    box_world(&b[i], bu, bv, nx, nz); return 1;
  }
  for (int i = 0; i < n; i++) if (box_in(&b[i], gx, gz, 0)) { /* cel w obrysie (drzwi auta): podejdź pod najbliższy bok */
    float u, v; box_local(&b[i], gx, gz, &u, &v); float du = b[i].hl - fabsf(u), dv = b[i].hw - fabsf(v);
    if (du < dv) u = u < 0 ? -b[i].hl : b[i].hl; else v = v < 0 ? -b[i].hw : b[i].hw;
    box_world(&b[i], u, v, &gx, &gz); *nx = gx; *nz = gz;
  }
  if (seg_clear(b, n, sx, sz, gx, gz)) return 1;
  float px[KXN_BOXES * 4 + 2], pz[KXN_BOXES * 4 + 2], dist[KXN_BOXES * 4 + 2]; signed char from[KXN_BOXES * 4 + 2], done[KXN_BOXES * 4 + 2]; int m = 2;
  px[0] = sx; pz[0] = sz; px[1] = gx; pz[1] = gz;
  for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) {
    float x, z; box_world(&b[i], (k & 1 ? 1 : -1) * (b[i].hl + 0.012f), (k & 2 ? 1 : -1) * (b[i].hw + 0.012f), &x, &z); int bad = 0;
    for (int j = 0; j < n && !bad; j++) if (j != i && box_in(&b[j], x, z, 0)) bad = 1;
    if (bad || (free_ && !free_(ctx, x, z))) continue;
    px[m] = x; pz[m++] = z;
  }
  for (int i = 0; i < m; i++) { dist[i] = 1e9f; done[i] = 0; from[i] = -1; }
  dist[0] = 0;
  for (;;) {
    int c = -1; for (int i = 0; i < m; i++) if (!done[i] && dist[i] < 1e8f && (c < 0 || dist[i] < dist[c])) c = i;
    if (c < 0) break;
    done[c] = 1; if (c == 1) break;
    for (int i = 1; i < m; i++) {
      if (done[i]) continue;
      float dx = px[i] - px[c], dz = pz[i] - pz[c], d = dist[c] + sqrtf(dx * dx + dz * dz);
      if (d < dist[i] && seg_clear(b, n, px[c], pz[c], px[i], pz[i]) && (!free_ || i == 1 || way_free(free_, ctx, px[c], pz[c], px[i], pz[i]))) { dist[i] = d; from[i] = (signed char)c; }
    }
  }
  int e = 1, ok = done[1]; /* zamknięty: narożnik osiągalny najbliżej celu */
  if (!ok) { float bd = 1e9f; for (int i = 0; i < m; i++) if (done[i]) { float dx = px[i] - gx, dz = pz[i] - gz, d = dx * dx + dz * dz; if (d < bd) { bd = d; e = i; } } }
  while (from[e] > 0) { /* pierwszy narożnik; gdy postać już przy nim stoi, od razu następny */
    int f = from[e]; float dx = px[f] - sx, dz = pz[f] - sz; if (from[f] == 0 && dx * dx + dz * dz < 0.10f * 0.10f) break;
    e = f;
  }
  if (e > 0) { *nx = px[e]; *nz = pz[e]; }
  return ok;
}
