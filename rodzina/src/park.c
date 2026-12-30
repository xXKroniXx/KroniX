/* Parki: alejki (silnik: kx_path) i drzewa posadzone według projektu z tools/mapa/parki.py. Ławki, latarnie i kosze przy alejkach stawia ulica.c,
 * a fontanny, muszle, pergole i klomby są działkami z place.c. */
#include "miasto.h"
#include "kx_prof.h"

static KxPaths Al; static KxpaPath *Pt; static const Miasto *dla; static int *gl, *nast, dw; static float (*Dp)[2]; static int nPt, nDp, cPt, cDp;
#define DK 24
static void dodaj(void *ctx, const float (*p)[2], int n, float hw) { /* ścieżka z działki (place.c): punkty kopiuje, bo wołający ma je na stosie */
  (void)ctx; if (nPt == cPt) { cPt = cPt * 2 + 64; Pt = (KxpaPath *)realloc(Pt, sizeof *Pt * (size_t)cPt); } if (nDp + n > cDp) { cDp = cDp * 2 + 256 + n; Dp = (float (*)[2])realloc(Dp, sizeof *Dp * (size_t)cDp); } if (!Pt || !Dp) return;
  memcpy(Dp + nDp, p, sizeof *Dp * (size_t)n); Pt[nPt++] = (KxpaPath){NULL, n, 0, hw, n > 1}; nDp += n;
}
const KxPaths *pk_paths(void) {
  if (dla == Mi || !Mi) return Mi ? &Al : NULL;
  kxpa_free(&Al); free(Pt); free(gl); free(nast); dla = Mi; nDp = 0; cPt = Mi->nal + 512; Pt = (KxpaPath *)calloc((size_t)cPt, sizeof *Pt); dw = Mi->w / DK + 1; gl = (int *)malloc(sizeof(int) * (size_t)(dw * dw)); nast = (int *)malloc(sizeof(int) * (size_t)(Mi->ndrz + 1)); if (!Pt || !gl || !nast) { Mi->nal = Mi->ndrz = 0; return &Al; }
  int p0 = 0; for (int i = 0; i < Mi->nal; i++) { Pt[i].p = (const float (*)[2])(Mi->alp + p0); Pt[i].n = Mi->al[i].n; Pt[i].kind = Mi->al[i].naw; Pt[i].hw = Mi->al[i].hw; p0 += Mi->al[i].n; }
  /* żwir na działkach parkowych należy do tej samej sieci: wspólny obrys, krawężnik i pierwszeństwo płyt */
  nPt = Mi->nal; pl_alejki(dodaj, NULL); if (!Pt) return &Al; { int q = 0; for (int i = Mi->nal; i < nPt; i++) { Pt[i].p = (const float (*)[2])(Dp + q); q += Pt[i].n; } }
  kxpa_init(&Al, Pt, nPt, 16);
  for (int i = 0; i < dw * dw; i++) gl[i] = -1; for (int i = 0; i < Mi->ndrz; i++) { int c = Mi->drz[i].z / 16 / DK * dw + Mi->drz[i].x / 16 / DK; nast[i] = gl[c]; gl[c] = i; }
  return &Al;
}
float pk_path(float x, float z) { const KxPaths *a = pk_paths(); return a && a->head ? kxpa_dist(a, x, z, 3, NULL) : 3; }

static const struct { int la; uint32_t col; } NAW[2] = {{L_SAND, 0xFFCFD4E2}, {L_SIDEWALK, 0xFFE6DECE}};
typedef struct { float up; int lev; } Kr;
static uint32_t ciemniej(uint32_t c, float k) { return 0xFF000000u | (uint32_t)((c >> 16 & 255) * k) << 16 | (uint32_t)((c >> 8 & 255) * k) << 8 | (uint32_t)((c & 255) * k); }
static float granica(void *ctx, float x, float z) { (void)ctx; return kxr_out(&Mi->road, x, z) + 0.015f; } /* alejka kończy się na chodniku ulicy */
static void punkt(Vert *o, float x, float y, float z, int la, uint32_t c) {
  V3 nn = v3norm(v3(mi_terrain(x - 0.5f, z) - mi_terrain(x + 0.5f, z), 1, mi_terrain(x, z - 0.5f) - mi_terrain(x, z + 0.5f)));
  o->p[0] = x; o->p[1] = y; o->p[2] = z; o->n[0] = nn.x; o->n[1] = nn.y; o->n[2] = nn.z; o->uv[0] = x * 0.5f; o->uv[1] = z * 0.5f; o->uv[2] = (float)la; o->c[0] = (u8)(c >> 16); o->c[1] = (u8)(c >> 8); o->c[2] = (u8)c;
}
static void lico(void *ctx, int kind, const float p[3][2], const float d[3]) { /* przy krawężniku zbiera się ziemia i liście: brzeg jest ciemniejszy */
  const Kr *k = (const Kr *)ctx; Vert *o = mb_push(O, 3); memset(o, 0, sizeof *o * 3); int q = kind ? 1 : 0;
  for (int e = 0; e < 3; e++) punkt(&o[e], p[e][0], mi_terrain(p[e][0], p[e][1]) + k->up, p[e][1], NAW[q].la, ciemniej(NAW[q].col, d[e] > -0.02f ? 0.62f : d[e] > -0.30f ? 0.62f + 0.38f * -d[e] / 0.30f : 1));
}
static void brzeg(void *ctx, int in, int out, const float p[2][2], const float n[2][2]) { /* kamienny krawężnik na brzegu trawy; między żwirem a płytami równa z ziemią listwa */
  const Kr *k = (const Kr *)ctx; (void)in; float W = PK_KRAW, a = -0.012f, h = out < 0 ? 0.030f : 0.004f; if (k->lev) { h = 0.004f; W = 0.11f; } if (out >= 0) { a = -0.02f; W = 0.07f; if (k->lev) return; }
  V3 q[2][2]; for (int e = 0; e < 2; e++) for (int s = 0; s < 2; s++) { float o = s ? W : a, x = p[e][0] + n[e][0] * o, z = p[e][1] + n[e][1] * o; q[e][s] = v3(x, mi_terrain(x, z) + k->up + h, z); }
  uint32_t r = (uint32_t)(int)floorf((p[0][0] + p[1][0]) * 0.9f) * 73856093u ^ (uint32_t)(int)floorf((p[0][1] + p[1][1]) * 0.9f) * 19349663u; r ^= r >> 13; mb_paint(ciemniej(out < 0 ? 0xFFD8D2C6 : 0xFFC6C0B4, 0.90f + 0.10f * (float)(r >> 5 & 15) / 15), L_GRANITE); P_.uvs = 0.9f;
  mb_quad_world(O, q[0][0], q[0][1], q[1][1], q[1][0]); if (k->lev || out >= 0) return;
  V3 d0 = q[0][0], d1 = q[1][0], g0 = q[0][1], g1 = q[1][1]; d0.y -= h + 0.02f; d1.y -= h + 0.02f; g0.y -= h + 0.06f; g1.y -= h + 0.06f; P_.col = ciemniej(P_.col, 0.82f);
  mb_quad_world(O, d0, q[0][0], q[1][0], d1); mb_quad_world(O, q[0][1], g0, g1, q[1][1]);
}
void pk_build(float x0, float z0, float x1, float z1, int lev) {
  const KxPaths *a = pk_paths(); if (!g_render || !a) return; Kr k = {lev ? 0.055f : 0.012f, lev}; if (lev < 2) kxpa_area(a, x0, z0, x1, z1, lev ? 1.2f : 0.5f, granica, lico, brzeg, &k);
  for (int j = (int)(z0 / DK); j <= (int)(z1 / DK); j++) for (int i = (int)(x0 / DK); i <= (int)(x1 / DK); i++) { if (i < 0 || j < 0 || i >= dw || j >= dw) continue;
    for (int t = gl[j * dw + i]; t >= 0; t = nast[t]) { float x = Mi->drz[t].x / 16.0f, z = Mi->drz[t].z / 16.0f, s = Mi->drz[t].s / 100.0f; if (x < x0 || x >= x1 || z < z0 || z >= z1) continue; int r = Mi->drz[t].r; uint32_t h = (uint32_t)t * 2654435761u; h ^= h >> 13;
      if (lev > 1) mi_clump(x, z, r == 1, s * (r == 1 ? 0.30f : 0.42f), h); else { tree_add_s(x, mi_terrain(x, z) - 0.03f, z, r, lev ? 1 : (h >> 25 & 1) ? 3 : 0, h, s); if (!lev && r != 1) gr_leaves(x, z, 2.4f * s, 28, h); } } }
}
void pk_scan(KxColl *c) { if (!pk_paths()) return; for (int t = 0; t < Mi->ndrz; t++) kxc_circle(c, Mi->drz[t].x / 16.0f, Mi->drz[t].z / 16.0f, (Mi->drz[t].r == 1 ? 0.10f : 0.15f) * Mi->drz[t].s / 100.0f, KXC_SOLID | KXC_CAR | KXC_BULLET); }
void pk_trees(float X, float Z, float rad, void (*cb)(float, float, float, float)) { /* korony drzew zrzucających liście w okolicy: środek i promień */
  if (!pk_paths() || !gl) return;
  for (int j = (int)((Z - rad) / DK); j <= (int)((Z + rad) / DK); j++) for (int i = (int)((X - rad) / DK); i <= (int)((X + rad) / DK); i++) { if (i < 0 || j < 0 || i >= dw || j >= dw) continue;
    for (int t = gl[j * dw + i]; t >= 0; t = nast[t]) { float x = Mi->drz[t].x / 16.0f, z = Mi->drz[t].z / 16.0f, s = Mi->drz[t].s / 100.0f; if (Mi->drz[t].r == 1 || fabsf(x - X) > rad || fabsf(z - Z) > rad) continue; cb(x, mi_terrain(x, z) + 2.75f * s, z, 1.45f * s); } }
}
