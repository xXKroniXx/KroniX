/* KroniX Engine — szukanie drogi (kx_nav.h) */
#include "kx_nav.h"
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
