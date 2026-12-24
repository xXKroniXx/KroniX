/* KroniX Engine — szukanie drogi (kx_nav.h) */
#include "kx_nav.h"
#include <string.h>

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
