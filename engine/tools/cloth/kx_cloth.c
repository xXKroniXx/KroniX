/* Układanie ubrań przed wydaniem gry (narzędzie, nie trafia do gry): tkanina opada na ciało opisane polem odległości.
 * XPBD z małymi krokami: rozciąganie, zginanie, tarcie, kotwice (podkład krawiecki) i przypięte szwy.
 * Budowa: gcc -O3 -march=native -ffast-math -shared -fPIC kx_cloth.c -o kx_cloth.so -lm; użycie przez kx_cloth.py. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct { const float *d; int nx, ny, nz; float ox, oy, oz, h; } Sdf;
static float sdf_at(const Sdf *s, const float *p, float *g) {
  float x = (p[0] - s->ox) / s->h, y = (p[1] - s->oy) / s->h, z = (p[2] - s->oz) / s->h;
  if (x < 0 || y < 0 || z < 0 || x >= (float)(s->nx - 1) || y >= (float)(s->ny - 1) || z >= (float)(s->nz - 1)) return 1;
  int i = (int)x, j = (int)y, k = (int)z; float a = x - (float)i, b = y - (float)j, c = z - (float)k;
  const float *q = s->d + ((size_t)i * (size_t)s->ny + (size_t)j) * (size_t)s->nz + k; size_t X = (size_t)s->ny * (size_t)s->nz, Y = (size_t)s->nz;
  float v000 = q[0], v001 = q[1], v010 = q[Y], v011 = q[Y + 1], v100 = q[X], v101 = q[X + 1], v110 = q[X + Y], v111 = q[X + Y + 1];
  float x00 = v000 + (v100 - v000) * a, x01 = v001 + (v101 - v001) * a, x10 = v010 + (v110 - v010) * a, x11 = v011 + (v111 - v011) * a;
  float y0 = x00 + (x10 - x00) * b, y1 = x01 + (x11 - x01) * b;
  g[0] = ((v100 - v000) * (1 - b) + (v110 - v010) * b) * (1 - c) + ((v101 - v001) * (1 - b) + (v111 - v011) * b) * c;
  g[1] = (x10 - x00) * (1 - c) + (x11 - x01) * c; g[2] = y1 - y0;
  float l = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]) + 1e-9f; g[0] /= l; g[1] /= l; g[2] /= l;
  return y0 + (y1 - y0) * c;
}
static inline void dist(float *P, const float *w, int a, int b, float L, float alpha, int mode) { /* mode 1: tylko przeciw ściskaniu (zginanie) */
  float *p = P + a * 3, *q = P + b * 3, wa = w[a], wb = w[b], ws = wa + wb; if (ws <= 0) return;
  float dx = q[0] - p[0], dy = q[1] - p[1], dz = q[2] - p[2], l = sqrtf(dx * dx + dy * dy + dz * dz); if (l < 1e-9f || (mode && l >= L)) return;
  float k = (l - L) / (l * (ws + alpha)); dx *= k; dy *= k; dz *= k;
  p[0] += dx * wa; p[1] += dy * wa; p[2] += dz * wa; q[0] -= dx * wb; q[1] -= dy * wb; q[2] -= dz * wb;
}
/* Dowolna siatka trójkątów. e/L: krawędzie i ich długości spoczynkowe, b/B: pary punktów przez krawędź (zginanie: opór tylko przy składaniu);
 * w: odwrotność masy (0 = przypięte); anc: siła kotwicy do położenia początkowego 0..1 na krok; th: odstęp od ciała;
 * sel: 1 = punkt zderza się z drugim polem (np. poły płaszcza nie widzą rąk); prm: 0 ciążenie, 1 podatność krawędzi, 2 podatność zginania, 3 tarcie 0..1, 4 tłumienie na krok, 5 krok czasu, 6 liczba kroków, 7 podłoga */
void kx_cloth(int n, float *P, int ne, const int *e, const float *L, int nb, const int *b, const float *B, const float *w, const float *anc, const float *th, const float *sd, const int *sn, const float *so, const float *sd2, const int *sn2, const float *so2, const unsigned char *sel, const float *prm) {
  int steps = (int)prm[6]; Sdf S[2] = {{sd, sn[0], sn[1], sn[2], so[0], so[1], so[2], so[3]}, {sd2, sn2[0], sn2[1], sn2[2], so2[0], so2[1], so2[2], so2[3]}}; float dt = prm[5], i2 = 1 / (dt * dt), as = prm[1] * i2, ab = prm[2] * i2, mu = prm[3], damp = 1 - prm[4];
  float *Q = malloc((size_t)n * 12), *V = calloc((size_t)n, 12), *A = malloc((size_t)n * 12); memcpy(A, P, (size_t)n * 12);
  for (int s = 0; s < steps; s++) {
    memcpy(Q, P, (size_t)n * 12);
    for (int i = 0; i < n; i++) if (w[i] > 0) { V[i * 3 + 1] -= prm[0] * dt; for (int k = 0; k < 3; k++) { V[i * 3 + k] *= damp; P[i * 3 + k] += V[i * 3 + k] * dt; } }
    if (s & 1) { for (int i = ne - 1; i >= 0; i--) dist(P, w, e[i * 2], e[i * 2 + 1], L[i], as, 0); for (int i = nb - 1; i >= 0; i--) dist(P, w, b[i * 2], b[i * 2 + 1], B[i], ab, 1); }
    else { for (int i = 0; i < ne; i++) dist(P, w, e[i * 2], e[i * 2 + 1], L[i], as, 0); for (int i = 0; i < nb; i++) dist(P, w, b[i * 2], b[i * 2 + 1], B[i], ab, 1); }
    for (int i = 0; i < n; i++) { if (w[i] <= 0) continue; float *p = P + i * 3, g[3];
      if (anc[i] > 0) for (int k = 0; k < 3; k++) p[k] += (A[i * 3 + k] - p[k]) * anc[i];
      float d = sdf_at(&S[sel[i] != 0], p, g); if (d < th[i]) { float q = th[i] - d; for (int k = 0; k < 3; k++) p[k] += g[k] * q;
        float t[3], dn = 0; for (int k = 0; k < 3; k++) { t[k] = p[k] - Q[i * 3 + k]; dn += t[k] * g[k]; } for (int k = 0; k < 3; k++) p[k] -= (t[k] - dn * g[k]) * mu; }
      if (p[1] < prm[7]) p[1] = prm[7];
      for (int k = 0; k < 3; k++) { float v = (p[k] - Q[i * 3 + k]) / dt; V[i * 3 + k] = v > 2.5f ? 2.5f : v < -2.5f ? -2.5f : v; } }
  }
  free(Q); free(V); free(A);
}
