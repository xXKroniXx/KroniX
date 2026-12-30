/* Jesień w mieście: skąd lecą liście (drzewa przyuliczne i parkowe w pobliżu), gdzie mogą upaść i które auto je porywa. Ruch liczy silnik (kx_leaf). */
#include "miasto.h"
#include "auta_int.h"
#include "kx_leaf.h"
#include "kx_weather.h"
#include "kx_prof.h"
extern KxWeather g_wx;
static float ziemia(void *u, float x, float z) { (void)u;
  int i = CLAMP((int)(x / 16), 0, Mi->bcw - 1), j = CLAMP((int)(z / 16), 0, Mi->bcw - 1);
  for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0; b = Mi->bnext[b]) { const CBld *B = &G->b[b]; float dx = x - B->cx, dz = z - B->cz, s = sinf(B->yaw), c = cosf(B->yaw); if (fabsf(dx * c - dz * s) < B->fw * 0.5f && fabsf(dx * s + dz * c) < B->fd * 0.5f) return -1000; } /* w ścianie albo na dachu: poza widokiem */
  if (mi_sd(x, z) > -0.2f) return -1000; KxrHit q; return kxr_query(&Mi->road, x, z, &q) ? q.y : mi_terrain(x, z);
}
static void przyul(void *u, float x, float z, float yaw) { (void)u; (void)yaw; kxlf_tree(x, mi_terrain(x, z) + 2.35f, z, 0.95f); }
void liscie_update(float dt) {
  static float spis = 0; static int bylo; if (!Mi || S.maps[W.map].interior || !G) { if (bylo) kxlf_clear(); bylo = 0; return; }
  float tu, fa, li; kxw_leaves(game_doy(), &tu, &fa, &li); float rate = kxw_leaf_rate(game_doy()) * (1 - 0.6f * g_wx.now.rain) * (1 - g_wx.snow); if (rate < 0.001f && li < 0.2f) { if (bylo) kxlf_clear(); bylo = 0; return; }
  V3 e = v3(W.px, W.gy, W.pz); if (drive >= 0) e = v3(cars[drive].x, cars[drive].y, cars[drive].z); if (!bylo) spis = 0; bylo = 1;
  if ((spis -= dt) <= 0) { spis = 0.7f; kxlf_trees_clear(); if (rate > 0) { ul_near(U_TREE, e.x, e.z, 17, przyul, NULL); pk_trees(e.x, e.z, 17, kxlf_tree); } }
  float dry = (1 - 0.85f * g_wx.wet) * (1 - g_wx.snow); /* mokre liście kleją się do ziemi */
  KxlfScene s = {ziemia, NULL, L_LINEN, 0.066f}; kxlf_update(&s, dt, rate * 1.25f, g_wx.now.wind * (0.4f + 0.6f * dry), e);
  for (int i = 0; i < ncars; i++) { const Car *c = &cars[i]; if (!c->alive || fabsf(c->speed) < 1.2f || fabsf(c->x - e.x) > 26 || fabsf(c->z - e.z) > 26) continue; float fx = fwdx(c->ang), fz = fwdz(c->ang), b = c->speed > 0 ? -1.3f : 1.3f; kxlf_wake(v3(c->x + fx * b, c->y, c->z + fz * b), v3(fx * c->speed, 0, fz * c->speed), 1.0f, li * dry); }
}
void liscie_draw(void) {
  if (!Mi || S.maps[W.map].interior) return; kxlf_draw();
  if (KX_ENV("KX_STAT")) { static int n; if (++n % 200 == 1) { int a, k = kxlf_count(&a); fprintf(stderr, "liście: %d (w powietrzu %d)\n", k, a); } }
}
