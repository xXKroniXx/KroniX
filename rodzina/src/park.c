/* Parki: alejki (silnik: kx_path) i drzewa posadzone według projektu z tools/mapa/parki.py. Ławki, latarnie i kosze przy alejkach stawia ulica.c,
 * a fontanny, muszle, pergole i klomby są działkami z place.c. */
#include "miasto.h"
#include "kx_prof.h"

static KxPaths Al; static KxpaPath *Pt; static const Miasto *dla; static int *gl, *nast, dw;
#define DK 24
const KxPaths *pk_paths(void) {
  if (dla == Mi || !Mi) return Mi ? &Al : NULL;
  kxpa_free(&Al); free(Pt); free(gl); free(nast); dla = Mi; Pt = (KxpaPath *)calloc((size_t)Mi->nal + 1, sizeof *Pt); dw = Mi->w / DK + 1; gl = (int *)malloc(sizeof(int) * (size_t)(dw * dw)); nast = (int *)malloc(sizeof(int) * (size_t)(Mi->ndrz + 1)); if (!Pt || !gl || !nast) { Mi->nal = Mi->ndrz = 0; return &Al; }
  int p0 = 0; for (int i = 0; i < Mi->nal; i++) { Pt[i].p = (const float (*)[2])(Mi->alp + p0); Pt[i].n = Mi->al[i].n; Pt[i].kind = Mi->al[i].naw; Pt[i].hw = Mi->al[i].hw; p0 += Mi->al[i].n; }
  kxpa_init(&Al, Pt, Mi->nal, 16);
  for (int i = 0; i < dw * dw; i++) gl[i] = -1; for (int i = 0; i < Mi->ndrz; i++) { int c = Mi->drz[i].z / 16 / DK * dw + Mi->drz[i].x / 16 / DK; nast[i] = gl[c]; gl[c] = i; }
  return &Al;
}
float pk_path(float x, float z) { const KxPaths *a = pk_paths(); return a && a->head ? kxpa_dist(a, x, z, 3, NULL) : 3; }

static const struct { int la; uint32_t col; } NAW[2] = {{L_SAND, 0xFFD2DAEE}, {L_SIDEWALK, 0xFFE6DECE}};
typedef struct { float up; } Kr;
static void trojkat(void *ctx, int path, const float p[3][2], const float w[3]) { /* wysokości z terenu; każda alejka odrobinę wyżej od poprzedniej, więc na skrzyżowaniach nic nie migocze */
  int lb; uint32_t cb; const Kr *k = (const Kr *)ctx; int naw = Al.path[path].kind; mi_surf(p[0][0], p[0][1], &lb, &cb); float up = k->up + (path % 9) * 0.0016f; pl_ground(p, w, up, NAW[naw].la, NAW[naw].col, lb, cb);
}
void pk_build(float x0, float z0, float x1, float z1, int lev) {
  const KxPaths *a = pk_paths(); if (!g_render || !a) return; Kr k = {lev ? 0.06f : 0.014f}; if (lev < 2) kxpa_emit(a, x0, z0, x1, z1, lev ? 4.0f : 1.3f, lev ? 0.4f : 0.26f, trojkat, &k);
  for (int j = (int)(z0 / DK); j <= (int)(z1 / DK); j++) for (int i = (int)(x0 / DK); i <= (int)(x1 / DK); i++) { if (i < 0 || j < 0 || i >= dw || j >= dw) continue;
    for (int t = gl[j * dw + i]; t >= 0; t = nast[t]) { float x = Mi->drz[t].x / 16.0f, z = Mi->drz[t].z / 16.0f, s = Mi->drz[t].s / 100.0f; if (x < x0 || x >= x1 || z < z0 || z >= z1) continue; int r = Mi->drz[t].r; uint32_t h = (uint32_t)t * 2654435761u; h ^= h >> 13;
      if (lev > 1) mi_clump(x, z, r == 1, s * (r == 1 ? 0.30f : 0.42f), h); else { tree_add_s(x, mi_terrain(x, z) - 0.03f, z, r, lev ? 1 : (h >> 25 & 1) ? 3 : 0, h, s); if (!lev && r != 1) gr_leaves(x, z, 1.9f * s, 8, h); } } }
}
void pk_scan(KxColl *c) { if (!pk_paths()) return; for (int t = 0; t < Mi->ndrz; t++) kxc_circle(c, Mi->drz[t].x / 16.0f, Mi->drz[t].z / 16.0f, (Mi->drz[t].r == 1 ? 0.10f : 0.15f) * Mi->drz[t].s / 100.0f, KXC_SOLID | KXC_CAR | KXC_BULLET); }
