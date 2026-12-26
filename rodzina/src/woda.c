/* Woda w mieście: rzeka, jezioro i stawy w parkach. Kafle '~' oraz wszystko, co stoi nad wodą (mosty, mola), opisują akweny;
 * fale, nurt i dno liczy silnik (kx_water), a tu powstają mury nabrzeża, drabinki, spody mostów, piaszczyste dno i łodzie. */
#include "town_int.h"
#include "woda.h"
#include "kx_water.h"

#define WL (-0.80f)   /* rzeka i jezioro: ok. 1,5 m pod ulicą */
#define WLP (-0.34f)  /* stawy */
float *g_shore; int g_shoreW, g_shoreH;
static WaLadder lad[MAXLAD]; static int nlad;
static int Wd, Hd; static uint8_t *wid; /* rodzaj akwenu na kaflu: 1 staw, 2 rzeka, 3 jezioro */

static int natural_c(int f) { return f == '"' || f == ';' || f == 'v' || f == '/'; }
int woda_deck(int c) { return c == '+' || c == '*' || c == '='; } /* pokład nad wodą */
int woda_tile(int x, int z) { return TT(x, z) == '~'; }

void woda_build(const MapDef *m) {
  Wd = m->w; Hd = m->h; nlad = 0; free(wid); wid = NULL; free(g_shore); g_shore = NULL;
  int n = Wd * Hd, *st = (int *)malloc(sizeof(int) * n); uint8_t *id = (uint8_t *)calloc((size_t)n, 1); KxWaterTile *t = (KxWaterTile *)calloc((size_t)n, sizeof *t);
  float *sh = (float *)calloc((size_t)(Wd + 1) * (Hd + 1), sizeof(float));
  if (!st || !id || !t || !sh) { free(st); free(id); free(t); free(sh); return; }
#define WET(c) ((c) == '~' || woda_deck(c))
  for (int s = 0; s < n; s++) { /* osobne zbiorniki: mały i zamknięty to staw */
    if (id[s] || TT(s % Wd, s / Wd) != '~') continue;
    int k = 0, top = 0; st[top++] = s; id[s] = 255;
    while (k < top) { int i = st[k++], x = i % Wd, z = i / Wd; static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; for (int q = 0; q < 4; q++) { int a = x + D[q][0], b = z + D[q][1]; if (a < 0 || b < 0 || a >= Wd || b >= Hd || id[b * Wd + a] || !WET(TT(a, b))) continue; id[b * Wd + a] = 255; st[top++] = b * Wd + a; } }
    int pond = top < 900; for (int q = 0; q < top; q++) id[st[q]] = pond ? 1 : 2;
  }
#undef WET
  for (int z = 0; z < Hd; z++) for (int x = 0; x < Wd; x++) {
    int i = z * Wd + x, f = floor_char(x, z); KxWaterTile *q = &t[i];
    if (id[i]) {
      int river = id[i] == 2 && ((z > 64 && z < 82 && x < 322) || x < 200);
      q->kind = KXWA_WATER; q->level = id[i] == 1 ? WLP : WL; q->sea = id[i] == 2 && !river;
      if (q->sea) id[i] = 3;
      q->flow = id[i] == 1 ? KXWA_STILL : z == Hd - 1 && x < 200 ? KXWA_SINK : river ? (x >= 320 ? KXWA_SOURCE : KXWA_RIVER) : KXWA_STILL;
    } else if (natural_c(f)) { q->kind = KXWA_SOFT; q->slope = f == 'v' ? 5.0f : f == '/' ? 1.6f : 2.6f; }
  }
  kxwa_build(t, Wd, Hd, 0, 0);
  /* łagodny brzeg obniża teren; narożniki przy bruku, murach i budynkach zostają na poziomie ulicy */
  for (int z = 0; z <= Hd; z++) for (int x = 0; x <= Wd; x++) {
    int ok = 1; for (int k = 0; k < 4 && ok; k++) { int a = CLAMP(x - (k & 1), 0, Wd - 1), b = CLAMP(z - (k >> 1), 0, Hd - 1), c = TT(a, b); ok = c == '~' || (natural_c(floor_char(a, b)) && tile_kind(c) != K_BLOCK); }
    if (ok && kxwa_sd((float)x, (float)z) > -20) sh[z * (Wd + 1) + x] = fminf(0, kxwa_bed((float)x, (float)z));
  }
  g_shore = sh; g_shoreW = Wd + 1; g_shoreH = Hd + 1;
  wid = id; free(st); free(t);
}
const WaLadder *woda_ladders(int *n) { *n = nlad; return lad; }

/* ---------------------------------------------------------------- brzegi */
#define BASE (-3.3f)
static void wallq(int k, float X, float Z, float y0, float y1) {
  if (k == 0) mb_quad_world(O, v3(X + 1, y0, Z), v3(X + 1, y0, Z + 1), v3(X + 1, y1, Z + 1), v3(X + 1, y1, Z));
  if (k == 1) mb_quad_world(O, v3(X, y0, Z + 1), v3(X, y0, Z), v3(X, y1, Z), v3(X, y1, Z + 1));
  if (k == 2) mb_quad_world(O, v3(X + 1, y0, Z + 1), v3(X, y0, Z + 1), v3(X, y1, Z + 1), v3(X + 1, y1, Z + 1));
  if (k == 3) mb_quad_world(O, v3(X, y0, Z), v3(X + 1, y0, Z), v3(X + 1, y1, Z), v3(X, y1, Z));
}
static const int DX[4] = {1, -1, 0, 0}, DZ[4] = {0, 0, 1, -1};
static int ladder_here(int x, int z, int k) { return ((k < 2 ? z : x) % 13) == 6; }
static void rungs(const Face *f, float lv, float top) {
  mb_paint(0xFF4A3A30, L_METAL);
  for (int s = 0; s < 2; s++) { V3 a = fp(f, 0.38f + s * 0.24f, lv - 0.7f, 0.09f), b = fp(f, 0.38f + s * 0.24f, top + 0.02f, 0.09f), c = fp(f, 0.38f + s * 0.24f, top + 0.02f, -0.10f); mb_beam(O, a, b, 0.014f); mb_beam(O, b, c, 0.014f); }
  for (float y = lv - 0.6f; y < top; y += 0.16f) mb_beam(O, fp(f, 0.38f, y, 0.09f), fp(f, 0.62f, y, 0.09f), 0.010f);
}
static Face wface(int k, float X, float Z) { return k == 0 ? (Face){X + 1, Z, 0, 1, -1, 0} : k == 1 ? (Face){X, Z + 1, 0, -1, 1, 0} : k == 2 ? (Face){X + 1, Z + 1, -1, 0, 0, -1} : (Face){X, Z, 1, 0, 0, 1}; } /* ściana na krawędzi k kafla wody, przodem do wody */
/* mur nabrzeża od strony wody: kamień, na nim ciemny pas glonów, a u góry obmurowanie; co kawałek drabinka i odbojnica z bali */
static void quay(int x, int z, int k, float top, int lod) {
  float X = (float)x, Z = (float)z, lv = kxwa_level(X + 0.5f, Z + 0.5f); if (lv < -90) lv = WL;
  mb_paint(0xFF3E4438, L_STONE); P_.uvs = 0.6f; wallq(k, X, Z, BASE, lv + 0.10f);
  mb_paint(0xFF77786A, L_STONE); P_.uvs = 0.6f; wallq(k, X, Z, lv + 0.10f, lv + 0.24f);
  mb_paint(0xFFB4B0A6, L_STONE); P_.uvs = 0.6f; wallq(k, X, Z, lv + 0.24f, top - 0.13f);
  { Face f = wface(k, X, Z);
    mb_paint(0xFFC8C4BA, L_CONCRETE); P_.uvs = 0.8f; fb_(&f, 0, 1, top - 0.13f, top, 0, 0.05f, 4 | 8 | 16);
    if (lod) return;
    if (ladder_here(x, z, k)) rungs(&f, lv, top);
    else if (((k < 2 ? z : x) % 5) == 2) { V3 a = fp(&f, 0.5f, lv - 0.8f, 0.10f), b = fp(&f, 0.5f, top - 0.18f, 0.10f); mb_paint(0xFF4A3C2E, L_WOOD); mb_beam(O, a, b, 0.06f); }
    else if (((k < 2 ? z : x) % 5) == 4) { V3 a = fp(&f, 0.5f, top - 0.30f, 0.03f); mb_paint(0xFF3A3834, L_METAL); mb_sphere(O, a, 0.035f, 0.035f, 0.035f, 6); for (int q = 0; q < 8; q++) { float u = q * 0.785398f, w = u + 0.785398f; V3 c0 = fp(&f, 0.5f + cosf(u) * 0.07f, top - 0.38f + sinf(u) * 0.07f, 0.055f), c1 = fp(&f, 0.5f + cosf(w) * 0.07f, top - 0.38f + sinf(w) * 0.07f, 0.055f); mb_beam(O, c0, c1, 0.010f); } }
  }
}
void woda_wet(Vert *v, float lv) {
  float k = 1 - CLAMP((v->p[1] - lv - 0.03f) / 0.20f, 0, 1); if (k <= 0) return;
  float m = 1 - 0.46f * k; for (int c = 0; c < 3; c++) v->c[c] = (unsigned char)(v->c[c] * m);
}
/* jeden kafel wody albo pokładu nad wodą */
void woda_tile_geo(int x, int z, int lod) {
  int c = TT(x, z), deck = woda_deck(c); float X = (float)x, Z = (float)z;
  if (c != '~' && !deck) return;
  float sd = kxwa_sd(X + 0.5f, Z + 0.5f); if (sd < -90) return;
  /* dno widać tylko przy łagodnym brzegu: dalej woda jest za mętna */
  float b[4]; int soft = 0; for (int k = 0; k < 4; k++) { float px = X + (k == 1 || k == 2), pz = Z + (k >= 2); b[k] = kxwa_bed(px, pz); if (b[k] > (deck ? WL : kxwa_level(X + 0.5f, Z + 0.5f)) - 1.7f) soft = 1; }
  if (soft) {
    int sea = 0; for (int q = 1; q < 7 && !sea; q++) sea = TT(x - q, z) == 'v' || TT(x + q, z) == 'v' || TT(x, z - q) == 'v' || TT(x, z + q) == 'v';
    float us = sea ? 0.5f : 0.7f, lv = kxwa_level(X + 0.5f, Z + 0.5f); mb_paint(sea ? 0xFFFFFFFF : 0xFFB4AC92, sea ? L_SAND : L_GRAVEL); P_.uvs = us; int n0 = O->n;
    mb_quad_world(O, v3(X, b[0], Z), v3(X, b[3], Z + 1), v3(X + 1, b[2], Z + 1), v3(X + 1, b[1], Z));
    for (int q = n0; q < O->n; q++) { O->v[q].uv[0] = O->v[q].p[0] * us; O->v[q].uv[1] = O->v[q].p[2] * us; woda_wet(&O->v[q], lv); }
  }
  for (int k = 0; k < 4; k++) {
    int nx = x + DX[k], nz = z + DZ[k], q = TT(nx, nz); if (q == '~' || woda_deck(q) || nx < 0 || nz < 0 || nx >= Wd || nz >= Hd) continue;
    int f = floor_char(nx, nz);
    if (natural_c(f) && tile_kind(q) != K_BLOCK) { /* gdzie trawnik zostaje wysoko (narożnik przy bruku), brzeg podpierają kamienie */
      int ax = x + (k == 0 ? 1 : 0), az = z + (k == 2 ? 1 : 0), bx = ax + (k >= 2), bz = az + (k < 2); float h0 = g_shore ? g_shore[az * g_shoreW + ax] : 0, h1 = g_shore ? g_shore[bz * g_shoreW + bx] : 0, l0 = kxwa_bed((float)ax, (float)az), l1 = kxwa_bed((float)bx, (float)bz);
      if (h0 - l0 < 0.03f && h1 - l1 < 0.03f) continue;
      mb_paint(0xFF8A8678, L_ROCK); P_.uvs = 0.7f; V3 A = v3((float)ax, h0, (float)az), B = v3((float)bx, h1, (float)bz), C = v3((float)bx, fminf(l1, h1) - 0.4f, (float)bz), E = v3((float)ax, fminf(l0, h0) - 0.4f, (float)az);
      mb_quad_world(O, E, C, B, A); mb_quad_world(O, C, E, A, B); continue;
    }
    quay(x, z, k, deck ? -0.10f : is_walk(q) ? 0.06f : 0, lod);
  }
  if (!deck) return;
  if (c == '=') { /* molo: pokład na palach, pod spodem ciemna woda */
    mb_paint(0xFF5A544A, L_SIDING); P_.uvs = 0.7f; mb_quad_world(O, v3(X, -0.10f, Z), v3(X + 1, -0.10f, Z), v3(X + 1, -0.10f, Z + 1), v3(X, -0.10f, Z + 1));
    for (int k = 0; k < 4; k++) { if (TT(x + DX[k], z + DZ[k]) != '~') continue; mb_paint(0xFF9A9284, L_SIDING); P_.uvs = 0.9f;
      float px = X + 0.5f + DX[k] * 0.5f, pz = Z + 0.5f + DZ[k] * 0.5f; V3 lo = v3(px - (DX[k] ? 0.03f : 0.5f), -0.14f, pz - (DZ[k] ? 0.03f : 0.5f)), hi = v3(px + (DX[k] ? 0.03f : 0.5f), 0.02f, pz + (DZ[k] ? 0.03f : 0.5f)); mb_box(O, lo, hi);
      if (!lod && ladder_here(x + DX[k], z + DZ[k], k ^ 1)) { Face f = wface(k ^ 1, X + DX[k], Z + DZ[k]); rungs(&f, WL, 0.02f); }
      if ((x + z) % 2) continue;
      float qx = X + 0.5f + DX[k] * 0.44f, qz = Z + 0.5f + DZ[k] * 0.44f; mb_paint(0xFF4A463E, L_SIDING); mb_cyl(O, v3(qx, BASE, qz), 0.085f, 0.085f, 3.3f + WL + 0.12f, 7, 0); mb_paint(0xFF8A8276, L_SIDING); mb_cyl(O, v3(qx, WL + 0.12f, qz), 0.085f, 0.08f, -WL + 0.24f, 7, 2);
      if (!lod) { int hx = DZ[k] != 0, vx = hx, vz = !hx; if (TT(x + vx, z + vz) != '=' || TT(x + 2 * vx, z + 2 * vz) != '=' || TT(x + 2 * vx + DX[k], z + 2 * vz + DZ[k]) != '~' || TT(x + vx + DX[k], z + vz + DZ[k]) != '~') continue; /* zastrzał sięga następnego pala */ mb_paint(0xFF7A7266, L_SIDING); mb_beam(O, v3(qx, -0.12f, qz), v3(qx + (hx ? 1.95f : 0), WL + 0.16f, qz + (hx ? 0 : 1.95f)), 0.026f); }
    }
    return;
  }
  /* most od spodu: blacha, podłużnice i kamienny filar pośrodku nurtu */
  mb_paint(0xFF5A3A34, L_RIVET); P_.uvs = 0.6f; mb_quad_world(O, v3(X, -0.22f, Z), v3(X + 1, -0.22f, Z), v3(X + 1, -0.22f, Z + 1), v3(X, -0.22f, Z + 1));
  if (lod) return;
  int ns = 0; for (int q = 1; q < 14; q++) { if (woda_deck(TT(x + q, z)) || TT(x + q, z) == '~') ns++; else break; } for (int q = 1; q < 14; q++) { if (woda_deck(TT(x - q, z)) || TT(x - q, z) == '~') ns++; else break; }
  int ew = ns >= 8 && ns <= 12; /* rzeka biegnie z północy na południe, więc przęsło leży wzdłuż x */
  mb_paint(0xFF6A3A34, L_RIVET); if ((ew ? z : x) % 2 == 0) mb_box_faces(O, ew ? v3(X, -0.40f, Z + 0.42f) : v3(X + 0.42f, -0.40f, Z), ew ? v3(X + 1, -0.22f, Z + 0.58f) : v3(X + 0.58f, -0.22f, Z + 1), 63 & ~8);
  if (sd > 4.4f && sd < 5.4f) { mb_paint(0xFF6E6E60, L_STONE); P_.uvs = 0.6f; mb_box_faces(O, v3(X + (ew ? 0.15f : 0), BASE, Z + (ew ? 0 : 0.15f)), v3(X + (ew ? 0.85f : 1), WL + 0.2f, Z + (ew ? 1 : 0.85f)), 63 & ~12); mb_paint(0xFFA8A498, L_STONE); P_.uvs = 0.6f; mb_box(O, v3(X + (ew ? 0.15f : 0), WL + 0.2f, Z + (ew ? 0 : 0.15f)), v3(X + (ew ? 0.85f : 1), -0.38f, Z + (ew ? 1 : 0.85f))); }
}
void woda_scan(void) { /* drabinki: tędy pływak wychodzi na nabrzeże */
  nlad = 0;
  for (int z = 0; z < Hd; z++) for (int x = 0; x < Wd; x++) {
    if (TT(x, z) != '~') continue;
    for (int k = 0; k < 4; k++) { int q = TT(x + DX[k], z + DZ[k]); if (q == '~' || q == '+' || q == '*' || !ladder_here(x, z, k)) continue; int f = floor_char(x + DX[k], z + DZ[k]); if (natural_c(f) || tile_solid(q) || nlad >= MAXLAD) continue;
      lad[nlad++] = (WaLadder){x + 0.5f + DX[k] * 0.5f, z + 0.5f + DZ[k] * 0.5f, (float)DX[k], (float)DZ[k]}; }
  }
}

/* ---------------------------------------------------------------- pytania fizyki */
int woda_kind(int x, int z) { return wid && x >= 0 && z >= 0 && x < Wd && z < Hd ? wid[z * Wd + x] : 0; }
int woda_wall(float x, float z, float *nx, float *nz, float *depth) {
  int ix = (int)floorf(x), iz = (int)floorf(z); float best = 9, fx = x - ix, fz = z - iz; if (!wid || woda_kind(ix, iz)) return 0;
  const float d[4] = {1 - fx, fx, 1 - fz, fz}; for (int k = 0; k < 4; k++) if (woda_kind(ix + DX[k], iz + DZ[k]) && d[k] < best) { best = d[k]; *nx = (float)DX[k]; *nz = (float)DZ[k]; }
  *depth = best; return best < 2;
}
int woda_barrier(float x, float y, float z, float *nx, float *nz, float *depth) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  if (y < -0.30f && y > -4 && !woda_kind(ix, iz)) { float g = town_terrain(x, z); return y < g - 0.28f && woda_wall(x, z, nx, nz, depth); }
  if (y < -0.45f || y > 0.75f || TT(ix, iz) != '~') return 0;
  for (int k = 0; k < 4; k++) { int c = TT(ix + DX[k], iz + DZ[k]); if (c != '+' && c != '*') continue; /* balustrada mostu trzyma */
    float d = DX[k] > 0 ? ix + 1 - x : DX[k] < 0 ? x - ix : DZ[k] > 0 ? iz + 1 - z : z - iz; if (d > 0.45f) continue; *nx = (float)DX[k]; *nz = (float)DZ[k]; *depth = d; return 1; }
  return 0;
}
