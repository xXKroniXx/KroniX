/* Graty pod fasadami i śmieci na chodnikach: to, po czym widać, kto tu mieszka i czym handluje. Kubły z popiołem pod kamienicą, skrzynki
 * z owocami przed sklepem, opony pod warsztatem, beczki i worki przy magazynie. Wszystko wynika z domu i z tego, czy przed nim jest chodnik,
 * więc nic nie stoi w drzwiach, w witrynie ani na jezdni. Bryły do kolizji powstają z tego samego przebiegu, co siatka. */
#include "miasto.h"
#include "town_int.h"
#include "kx_prof.h"

enum { GR_ASH, GR_ASH3, GR_CRATES, GR_BARRELS, GR_SACKS, GR_FRUIT, GR_BOARD, GR_HATCH, GR_BIKE, GR_PRAM, GR_TIRES, GR_OIL, GR_NEWS, GR_BOXES, GR_BUCKETS, GR_RACK, GR_CHAIRS, GR_ICE, GR_MILKC, GR_LUMBER, GR_CHUTE, GR_STAIRS, GR_BILLS, GR_BILLS2, GR_BILLS3, GR_BILLS4, GR_N };
static const float DIM[GR_N][2] = {{0.17f, 0.16f}, {0.52f, 0.17f}, {0.36f, 0.2f}, {0.4f, 0.2f}, {0.36f, 0.22f}, {0.52f, 0.25f}, {0.18f, 0.16f}, {0.45f, 0.36f}, {0.46f, 0.11f}, {0.24f, 0.13f}, {0.24f, 0.22f}, {0.42f, 0.17f}, {0.28f, 0.12f}, {0.32f, 0.16f}, {0.42f, 0.16f}, {0.48f, 0.15f}, {0.45f, 0.2f}, {0.3f, 0.2f}, {0.34f, 0.15f}, {0.8f, 0.16f}, {0.3f, 0.1f}, {0.86f, 0.28f}, {0.74f, 0.02f}, {0.98f, 0.02f}, {0.52f, 0.02f}, {0.25f, 0.02f}}; /* połówki: wzdłuż ściany i w głąb */
static MB gm[GR_N]; static int gotowe;

static void popiol(float x, float z, float s, uint32_t c, int lid) { /* ocynkowany kubeł na popiół */
  mb_paint(c, L_METAL); mb_cyl(O, v3(x, 0.02f, z), 0.115f * s, 0.135f * s, 0.36f * s, 12, 0); for (int k = 0; k < 3; k++) mb_cyl(O, v3(x, (0.07f + k * 0.12f) * s, z), (0.128f + k * 0.006f) * s, (0.128f + k * 0.006f) * s, 0.014f, 12, 0);
  if (lid) { mb_cyl(O, v3(x + 0.008f, 0.375f * s, z), 0.145f * s, 0.03f, 0.05f * s, 12, 0); mb_box(O, v3(x - 0.03f, 0.42f * s, z - 0.008f), v3(x + 0.045f, 0.44f * s, z + 0.008f)); }
  else { mb_paint(0xFF5A5450, L_DIRT); mb_cyl(O, v3(x, 0.33f * s, z), 0.12f * s, 0.05f, 0.06f, 9, 0); mb_paint(0xFFD8D0BC, L_NEWSPAPER); mb_quad(O, v3(x - 0.09f, 0.37f * s, z), v3(x + 0.03f, 0.35f * s, z + 0.05f), v3(x + 0.05f, 0.46f * s, z - 0.02f), v3(x - 0.05f, 0.47f * s, z - 0.06f), 0, 0, 0.4f, 0.4f); }
}
static void skrzynka(float x, float y, float z, float hx, float h, float hz, int open) {
  mb_paint(0xFFD8C098, L_CRATE); mb_box_faces(O, v3(x - hx, y, z - hz), v3(x + hx, y + h, z + hz), open ? 63 & ~(4 | 8) : 63 & ~4);
  if (open) { mb_paint(0xFF765C43, L_PLANKS); mb_quad_world(O, v3(x - hx, y + h * 0.55f, z - hz), v3(x - hx, y + h * 0.55f, z + hz), v3(x + hx, y + h * 0.55f, z + hz), v3(x + hx, y + h * 0.55f, z - hz)); }
}
static void owoce(float x, float y, float z, float hx, float hz, float slope, uint32_t c, float r) { /* pochyła taca pełna owoców */
  int nx = (int)(hx / r), nz = (int)(hz / r); uint32_t h = c * 31u;
  for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) { h = h * 1664525u + 1013904223u; float px = x - hx + r + i * 2 * r + ((j & 1) - 0.5f) * r * 0.6f, pz = z - hz + r + j * 2 * r; if (px > x + hx - r * 0.5f) continue; uint32_t k = 200 + (h >> 24) % 56; mb_paint(0xFF000000u | ((c >> 16 & 255) * k / 255) << 16 | ((c >> 8 & 255) * k / 255) << 8 | ((c & 255) * k / 255), L_WHITE); mb_sphere(O, v3(px, y + (z + hz - pz) * slope + (h >> 16 & 7) * 0.0015f, pz), r, r * 0.92f, r, 5); }
}
static void model(int md, float x, float y, float z, float yaw, float s) { model_add(O, md, x, y, z, yaw, s, 0); }
static void build(int k) { /* ściana jest z tyłu (z = 0), ulica ku +z; środek w x = 0 */
  float D = DIM[k][1];
  switch (k) {
    case GR_ASH: popiol(0, D, 1, 0xFF8C9094, 1); break;
    case GR_ASH3: popiol(-0.34f, D, 1, 0xFF8C9094, 1); popiol(0.0f, D + 0.02f, 0.94f, 0xFF7A7E80, 0); popiol(0.33f, D - 0.01f, 1.03f, 0xFF94989A, 1); mb_paint(0xFFD8D0BC, L_NEWSPAPER); mb_quad_world(O, v3(0.10f, 0.008f, 0.34f), v3(0.14f, 0.008f, 0.50f), v3(0.31f, 0.008f, 0.45f), v3(0.27f, 0.008f, 0.30f)); break;
    case GR_CRATES: skrzynka(-0.16f, 0, D, 0.18f, 0.24f, 0.14f, 0); skrzynka(0.20f, 0, D - 0.01f, 0.15f, 0.22f, 0.14f, 1); skrzynka(-0.13f, 0.24f, D - 0.01f, 0.17f, 0.22f, 0.13f, 0); break;
    case GR_BARRELS: for (int q = 0; q < 2; q++) { float x = q ? 0.21f : -0.19f, h = 0.5f; mb_paint(q ? 0xFFC8B090 : 0xFFE0C8A8, L_BARREL); mb_cyl(O, v3(x, 0, D), 0.145f, 0.175f, h * 0.5f, 12, 0); mb_cyl(O, v3(x, h * 0.5f, D), 0.175f, 0.145f, h * 0.5f, 12, 1); mb_paint(0xFF4A4640, L_METAL); for (int r = 0; r < 4; r++) { float y = 0.05f + r * 0.13f, R = 0.147f + 0.03f * (1 - fabsf(y / h * 2 - 1)); mb_cyl(O, v3(x, y, D), R, R, 0.022f, 12, 0); } } break;
    case GR_SACKS: model(MD_SACKS, 0, 0, D, 0, 1); break;
    case GR_FRUIT: { /* stragan: dwa piętra pochyłych skrzynek i kosz pod spodem */
      static const uint32_t F[6] = {0xFFC03A22, 0xFFE08A20, 0xFF8AA03A, 0xFFE8C840, 0xFF7A2A3A, 0xFFB88A50}; mb_paint(0xFFA98359, L_PLANKS); for (int s = -1; s <= 1; s += 2) { mb_box(O, v3(s * 0.48f - 0.02f, 0, 0.03f), v3(s * 0.48f + 0.02f, 0.52f, 0.07f)); mb_box(O, v3(s * 0.48f - 0.02f, 0, 0.42f), v3(s * 0.48f + 0.02f, 0.26f, 0.46f)); mb_beam(O, v3(s * 0.48f, 0.50f, 0.05f), v3(s * 0.48f, 0.26f, 0.45f), 0.02f); }
      for (int q = 0; q < 6; q++) { float x = -0.32f + (q % 3) * 0.32f, z = q < 3 ? 0.345f : 0.145f, y = q < 3 ? 0.27f : 0.385f; mb_paint(0xFFD8C098, L_WOOD_LIGHT); for (int s = -1; s <= 1; s += 2) mb_beam(O, v3(x + s * 0.15f, y + 0.07f, z - 0.095f), v3(x + s * 0.15f, y - 0.035f, z + 0.095f), 0.014f); mb_box(O, v3(x - 0.155f, y - 0.05f, z + 0.088f), v3(x + 0.155f, y + 0.005f, z + 0.104f)); mb_paint(0xFF765C43, L_PLANKS); mb_quad_world(O, v3(x - 0.15f, y + 0.055f, z - 0.095f), v3(x - 0.15f, y - 0.045f, z + 0.095f), v3(x + 0.15f, y - 0.045f, z + 0.095f), v3(x + 0.15f, y + 0.055f, z - 0.095f)); owoce(x, y - 0.022f, z, 0.142f, 0.088f, 0.53f, F[q], q == 2 ? 0.034f : 0.028f); }
      skrzynka(-0.2f, 0, 0.27f, 0.17f, 0.17f, 0.11f, 0); mb_paint(0xFFB89468, L_BARREL); mb_cyl(O, v3(0.22f, 0, 0.28f), 0.11f, 0.14f, 0.17f, 10, 0); break; }
    case GR_BOARD: { static const uint32_t C = 0xFF3A2A1E; for (int s = -1; s <= 1; s += 2) { V3 a = v3(-0.15f, 0.0f, D + s * 0.12f), b = v3(0.15f, 0, D + s * 0.12f), u = v3(0.15f, 0.56f, D + s * 0.012f), v = v3(-0.15f, 0.56f, D + s * 0.012f); mb_paint(C, L_WOOD); if (s > 0) { mb_quad(O, a, b, u, v, 0, 0, 1, 2); mb_quad(O, b, a, v, u, 0, 0, 1, 2); } else { mb_quad(O, b, a, v, u, 0, 0, 1, 2); mb_quad(O, a, b, u, v, 0, 0, 1, 2); }
        float n = 0.004f * s; V3 p = v3(-0.125f, 0.09f, D + s * 0.103f + n), q = v3(0.125f, 0.09f, D + s * 0.103f + n), t = v3(0.125f, 0.52f, D + s * 0.020f + n), w = v3(-0.125f, 0.52f, D + s * 0.020f + n); mb_paint(0xFF1E2622, L_CLOTH); if (s > 0) mb_quad(O, p, q, t, w, 0, 0, 1, 1); else mb_quad(O, q, p, w, t, 0, 0, 1, 1);
        mb_paint(0xFFE8E4D8, L_WHITE); for (int l = 0; l < 6; l++) { float f0 = 0.88f - l * 0.13f, wd = l == 0 ? 0.09f : 0.06f + (l * 37 % 5) * 0.010f, th = l == 0 ? 0.016f : 0.008f; float y = 0.09f + 0.43f * f0, z = D + s * (0.103f - 0.083f * f0) + n * 2; if (s > 0) mb_quad(O, v3(-wd, y - th, z + 0.003f), v3(wd, y - th, z + 0.003f), v3(wd, y + th, z), v3(-wd, y + th, z), 0, 0, 1, 1); else mb_quad(O, v3(wd, y - th, z - 0.003f), v3(-wd, y - th, z - 0.003f), v3(-wd, y + th, z), v3(wd, y + th, z), 0, 0, 1, 1); } } break; }
    case GR_HATCH: { /* stalowa klapa do piwnicy w chodniku */
      mb_paint(0xFF6A6864, L_GRANITE); for (int s = -1; s <= 1; s += 2) { mb_box(O, v3(s > 0 ? 0.40f : -0.45f, 0, 0.0f), v3(s > 0 ? 0.45f : -0.40f, 0.016f, 0.72f)); } mb_box(O, v3(-0.40f, 0, 0.67f), v3(0.40f, 0.016f, 0.72f));
      for (int s = -1; s <= 1; s += 2) { mb_paint(0xFF5A5450, L_RIVET); P_.uvs = 1.6f; float a = s > 0 ? 0.005f : -0.40f, b = s > 0 ? 0.40f : -0.005f; mb_quad_world(O, v3(a, 0.02f, 0), v3(a, 0.02f, 0.67f), v3(b, 0.02f, 0.67f), v3(b, 0.02f, 0)); mb_paint(0xFF2A2826, L_METAL); mb_beam(O, v3(s * 0.06f, 0.028f, 0.28f), v3(s * 0.06f, 0.028f, 0.40f), 0.012f); mb_quad_world(O, v3(-0.005f, 0.021f, 0), v3(-0.005f, 0.021f, 0.67f), v3(0.005f, 0.021f, 0.67f), v3(0.005f, 0.021f, 0)); } break; }
    case GR_BIKE: model(MD_BICYCLE, 0, 0, D, 0, 1); break;
    case GR_PRAM: model(MD_PRAM, 0, 0, D + 0.02f, 0.06f, 1); break;
    case GR_TIRES: model(MD_TIRES, 0, 0, D, 0, 1); break;
    case GR_OIL: { static const uint32_t C[2] = {0xFF3A5A4A, 0xFF7A3024}; for (int q = 0; q < 2; q++) { float x = q ? 0.21f : -0.2f; mb_paint(C[q], L_PAINT); mb_cyl(O, v3(x, 0, D), 0.155f, 0.155f, 0.48f, 14, 1); for (int r = 0; r < 4; r++) mb_cyl(O, v3(x, r * 0.155f, D), 0.162f, 0.162f, 0.014f, 14, 0); mb_paint(0xFF1A1A1C, L_METAL); mb_cyl(O, v3(x + 0.07f, 0.48f, D + 0.04f), 0.02f, 0.02f, 0.012f, 7, 1); } break; }
    case GR_NEWS: model(MD_NEWSBUNDLE, -0.15f, 0, D, 0.1f, 1); model(MD_NEWSBUNDLE, 0.12f, 0, D, -0.15f, 1); model(MD_NEWSBUNDLE, 0.11f, 0.245f, D, 0.2f, 0.9f); break;
    case GR_BOXES: model(MD_BOXES, 0, 0, D, 0, 1.15f); break;
    case GR_BUCKETS: { /* wiadra z kwiatami */
      static const uint32_t K[4] = {0xFFC83A4A, 0xFFE8D070, 0xFFE8E4E8, 0xFFB85A9A}; for (int q = 0; q < 4; q++) { float x = -0.31f + q * 0.205f, z = D + (q & 1) * 0.04f; mb_paint(0xFF7E8488, L_METAL); mb_cyl(O, v3(x, 0, z), 0.065f, 0.085f, 0.17f, 10, 0); mb_paint(0xFF4A6A3A, L_FOLIAGE); P_.flags = VF_ALPHATEST; for (int c = 0; c < 2; c++) { float a = c * 1.57f + 0.4f, dx = cosf(a) * 0.11f, dz = sinf(a) * 0.11f; mb_quad(O, v3(x - dx, 0.13f, z - dz), v3(x + dx, 0.13f, z + dz), v3(x + dx * 1.2f, 0.36f, z + dz * 1.2f), v3(x - dx * 1.2f, 0.36f, z - dz * 1.2f), 0, 0, 1, 1); mb_quad(O, v3(x + dx, 0.13f, z + dz), v3(x - dx, 0.13f, z - dz), v3(x - dx * 1.2f, 0.36f, z - dz * 1.2f), v3(x + dx * 1.2f, 0.36f, z + dz * 1.2f), 0, 0, 1, 1); }
        mb_paint(K[q], L_CLOTH); for (int f = 0; f < 9; f++) { float a = f * 2.4f, r = 0.022f + 0.011f * f; mb_sphere(O, v3(x + cosf(a) * r, 0.36f - r * 0.35f, z + sinf(a) * r), 0.021f, 0.016f, 0.021f, 5); } } break; }
    case GR_RACK: { /* wieszak z ubraniami przed sklepem */
      static const uint32_t K[8] = {0xFF3A3E48, 0xFF6A5A48, 0xFF2A3A34, 0xFF7A6E60, 0xFF4A2A2A, 0xFF8A8478, 0xFF2E3444, 0xFF5E4A34}; mb_paint(0xFF765C43, L_PLANKS); for (int s = -1; s <= 1; s += 2) { mb_beam(O, v3(s * 0.45f, 0, D), v3(s * 0.45f, 0.80f, D), 0.03f); mb_beam(O, v3(s * 0.45f, 0.02f, D - 0.13f), v3(s * 0.45f, 0.02f, D + 0.13f), 0.03f); } mb_beam(O, v3(-0.47f, 0.80f, D), v3(0.47f, 0.80f, D), 0.026f);
      for (int q = 0; q < 8; q++) { float x = -0.38f + q * 0.108f, w = 0.115f + (q * 5 % 3) * 0.01f, y1 = 0.755f, y0 = 0.30f + (q * 7 % 4) * 0.03f; mb_paint(K[q], q & 1 ? L_TWEED : L_CLOTH); P_.uvs = 1.6f; mb_box_faces(O, v3(x - 0.026f, y0, D - w), v3(x + 0.026f, y1 - 0.05f, D + w), 63 & ~4); mb_box_faces(O, v3(x - 0.020f, y1 - 0.05f, D - w * 0.55f), v3(x + 0.020f, y1, D + w * 0.55f), 63 & ~4); } break; }
    case GR_CHAIRS: model(MD_CHAIR, -0.24f, 0, D + 0.02f, PI_F, 1); model(MD_CHAIR, 0.24f, 0, D + 0.02f, PI_F + 0.3f, 1); break;
    case GR_ICE: { mb_paint(0xFFA88A60, L_PLANKS); P_.uvs = 1.4f; mb_box_faces(O, v3(-0.27f, 0.06f, D - 0.16f), v3(0.27f, 0.42f, D + 0.16f), 63); mb_paint(0xFF6A6C6E, L_METAL); mb_box(O, v3(-0.29f, 0.42f, D - 0.18f), v3(0.29f, 0.45f, D + 0.18f)); for (int s = -1; s <= 1; s += 2) mb_box(O, v3(s * 0.22f - 0.02f, 0, D - 0.14f), v3(s * 0.22f + 0.02f, 0.06f, D + 0.14f)); mb_box(O, v3(-0.03f, 0.35f, D + 0.16f), v3(0.03f, 0.41f, D + 0.175f)); break; }
    case GR_MILKC: model(MD_BOTTLECRATE, -0.17f, 0, D, 0, 0.95f); model(MD_BOTTLECRATE, 0.17f, 0, D, 0, 0.95f); model(MD_BOTTLECRATE, -0.16f, 0.143f, D, 0.05f, 0.95f); break;
    case GR_LUMBER: for (int q = 0; q < 10; q++) { mb_paint(q % 3 ? 0xFFD8BC90 : 0xFFC8A878, L_WOOD_LIGHT); float y = 0.05f + (q / 3) * 0.055f, z = 0.06f + (q % 3) * 0.095f, l = 0.66f + (q * 7 % 5) * 0.03f; mb_box(O, v3(-l, y, z - 0.042f), v3(l, y + 0.048f, z + 0.042f)); } mb_paint(0xFFA98359, L_PLANKS); for (int s = -1; s <= 1; s += 2) mb_box(O, v3(s * 0.4f - 0.03f, 0, 0.01f), v3(s * 0.4f + 0.03f, 0.05f, 0.31f)); break;
    case GR_CHUTE: mb_paint(0xFF5A5450, L_GRANITE); mb_box(O, v3(-0.20f, 0, 0), v3(0.20f, 0.30f, 0.02f)); mb_paint(0xFF3A3632, L_RIVET); P_.uvs = 1.8f; mb_box(O, v3(-0.16f, 0.03f, 0.02f), v3(0.16f, 0.27f, 0.032f)); mb_paint(0xFF1A1816, L_DIRT); mb_quad_world(O, v3(-0.22f, 0.006f, 0.02f), v3(-0.28f, 0.006f, 0.26f), v3(0.24f, 0.006f, 0.30f), v3(0.22f, 0.006f, 0.02f)); break; /* zsyp na węgiel i rozsypany miał */
    case GR_STAIRS: { /* zejście do piwnicy: dół w chodniku (otwór wycina gr_dziury), stopnie wzdłuż muru, drzwi pod chodnikiem, żelazna balustrada i łańcuch */
      const float L = 0.78f, Z0 = 0.015f, Z1 = 0.50f, H = -0.98f, T = -0.24f, r = (L - T) / 7; mb_paint(0xFFB4A498, L_BRICK_DARK); P_.uvs = 0.9f;
      mb_quad_world(O, v3(-L, H, Z0), v3(L, H, Z0), v3(L, 0, Z0), v3(-L, 0, Z0)); mb_quad_world(O, v3(L, H, Z1), v3(-L, H, Z1), v3(-L, 0, Z1), v3(L, 0, Z1)); mb_quad_world(O, v3(-L, H, Z1), v3(-L, H, Z0), v3(-L, 0, Z0), v3(-L, 0, Z1)); mb_quad_world(O, v3(L, H, Z0), v3(L, H, Z1), v3(L, 0, Z1), v3(L, 0, Z0));
      mb_paint(0xFF9A948A, L_CONCRETE); mb_quad_world(O, v3(-L, H, Z0), v3(-L, H, Z1), v3(T, H, Z1), v3(T, H, Z0)); mb_paint(0xFFB0AAA0, L_GRANITE); for (int q = 0; q < 7; q++) mb_box_faces(O, v3(T + q * r, q ? H + q * 0.14f - 0.14f : H, Z0), v3(L, H + (q + 1) * 0.14f - 0.001f, Z1), 1 | 8);
      mb_paint(0xFF5E4A38, L_WOOD); mb_box_faces(O, v3(-0.74f, H, Z0), v3(-0.30f, H + 0.86f, Z0 + 0.03f), 63 & ~20); mb_paint(0xFF3E5A48, L_PAINT); mb_box_faces(O, v3(-0.71f, H, Z0 + 0.01f), v3(-0.33f, H + 0.82f, Z0 + 0.034f), 32); mb_paint(0xFF34493C, L_PAINT); for (int q = 0; q < 2; q++) mb_box(O, v3(-0.67f + q * 0.17f, H + 0.08f, Z0 + 0.032f), v3(-0.54f + q * 0.17f, H + 0.36f, Z0 + 0.040f));
      mb_paint(0xFFC8A868, L_WINDOW); P_.emis = 0.35f; P_.flags = VF_NIGHT; mb_quad(O, v3(-0.66f, H + 0.46f, Z0 + 0.036f), v3(-0.38f, H + 0.46f, Z0 + 0.036f), v3(-0.38f, H + 0.76f, Z0 + 0.036f), v3(-0.66f, H + 0.76f, Z0 + 0.036f), 0, 0, 1, 1); mb_paint(0xFFB08A40, L_BRASS); mb_sphere(O, v3(-0.36f, H + 0.42f, Z0 + 0.05f), 0.014f, 0.014f, 0.014f, 6);
      mb_paint(0xFFC0BAAE, L_GRANITE); P_.uvs = 0.8f; mb_box_faces(O, v3(-L - 0.07f, -0.06f, Z1), v3(L + 0.07f, 0.035f, Z1 + 0.06f), 63 & ~4); mb_box_faces(O, v3(-L - 0.07f, -0.06f, 0), v3(-L, 0.035f, Z1), 63 & ~4); mb_box_faces(O, v3(L, -0.06f, 0), v3(L + 0.07f, 0.012f, Z1), 63 & ~4);
      mb_paint(0xFF26282A, L_PAINT); float z = Z1 + 0.03f, x = -L - 0.035f; for (int q = 0; q < 4; q++) { float a = x + q * (L * 2 + 0.07f) / 3; mb_box_faces(O, v3(a - 0.014f, 0.03f, z - 0.014f), v3(a + 0.014f, 0.53f, z + 0.014f), 63 & ~4); mb_sphere(O, v3(a, 0.545f, z), 0.022f, 0.022f, 0.022f, 6); } mb_box_faces(O, v3(x - 0.014f, 0.03f, 0.006f), v3(x + 0.014f, 0.53f, 0.034f), 63 & ~4);
      for (int q = 0; q < 2; q++) { float y = q ? 0.49f : 0.10f; mb_box(O, v3(x, y - 0.010f, z - 0.010f), v3(L + 0.035f, y + 0.010f, z + 0.010f)); mb_box(O, v3(x - 0.010f, y - 0.010f, 0.02f), v3(x + 0.010f, y + 0.010f, z)); }
      for (int q = 1; q < 18; q++) if (q % 6) { float a = x + q * (L * 2 + 0.07f) / 18; mb_box_faces(O, v3(a - 0.005f, 0.10f, z - 0.005f), v3(a + 0.005f, 0.49f, z + 0.005f), 63 & ~12); } for (int q = 1; q < 5; q++) mb_box_faces(O, v3(x - 0.005f, 0.10f, q * 0.105f - 0.005f), v3(x + 0.005f, 0.49f, q * 0.105f + 0.005f), 63 & ~12);
      { V3 a = v3(L + 0.035f, 0.47f, z), p = a; for (int q = 1; q <= 6; q++) { float t = q / 6.0f; V3 c = v3(a.x, 0.47f - 0.10f * 4 * t * (1 - t), z + (0.01f - z) * t); mb_wire(O, p, c, 0.006f); p = c; } }
      mb_paint(0xFFD0C8B4, L_NEWSPAPER); mb_quad_world(O, v3(-0.62f, H + 0.006f, 0.22f), v3(-0.56f, H + 0.012f, 0.40f), v3(-0.40f, H + 0.006f, 0.36f), v3(-0.44f, H + 0.008f, 0.20f)); break; }
    case GR_BILLS: case GR_BILLS2: case GR_BILLS3: case GR_BILLS4: { /* afisze na murze: rząd, zlepek różnych, para */
      static const signed char U[4][8][4] = {{{0, -50, 78, 0}, {2, 0, 80, 1}, {0, 50, 77, -1}}, {{3, -74, 74, 2}, {1, -28, 82, -2}, {4, 18, 76, 1}, {3, 64, 80, -1}, {0, -46, 100, 3}, {2, 40, 98, -3}}, {{1, -24, 80, -1}, {4, 24, 79, 2}}, {{3, 1, 96, 2}, {0, -1, 72, -1}}}; static const int NU[4] = {3, 6, 2, 2}; int g = k - GR_BILLS;
      for (int q = 0; q < NU[g]; q++) { const signed char *u = U[g][q]; float w = 0.215f, h = 0.325f, a = u[3] * 0.012f, c = cosf(a), s = sinf(a), x = u[1] * 0.01f, y = u[2] * 0.01f, z = 0.008f + q * 0.0025f, u0 = u[0] % 3 * 170 / 512.0f, v0 = u[0] / 3 * 0.5f; uint32_t v = 215 + q * 23 % 40; mb_paint(0xFF000000u | v << 16 | v << 8 | (v - 8), L_AFISZE); P_.flags = VF_ALPHATEST;
        mb_quad(O, v3(x - w * c + h * s, y - h * c - w * s, z), v3(x + w * c + h * s, y - h * c + w * s, z), v3(x + w * c - h * s, y + h * c + w * s, z), v3(x - w * c - h * s, y + h * c - w * s, z), u0, v0, u0 + 170 / 512.0f, v0 + 0.5f); } break; }
    default: break;
  }
}
static void prep(void) { if (gotowe) return; gotowe = 1; MB *o = O; for (int k = 0; k < GR_N; k++) { mb_init(&gm[k]); O = &gm[k]; build(k); } O = o; }

/* co stoi przed lokalem o tym szyldzie; -1 = nic */
static int towar(int sg, uint32_t h) {
  switch (sg) {
    case 12: case 1: return h & 1 ? GR_FRUIT : h & 2 ? GR_CRATES : GR_BARRELS; /* spożywczy, delikatesy */
    case 0: return GR_SACKS; case 4: return h & 1 ? GR_BOXES : GR_LUMBER; case SG_PAINT: case SG_PLUMBER: return h & 1 ? GR_BOXES : GR_CRATES; case 3: case SG_LOANS: return h & 1 ? GR_CHAIRS : GR_BIKE; case 5: return GR_SACKS;
    case 21: return GR_BUCKETS; case 6: case SG_CIGARS: case SG_NEWS: case 22: case 26: return GR_NEWS; case 9: case SG_SALOON: case SG_WINEBAR: case SG_ROADHOUSE: return GR_BARRELS;
    case 8: case 13: case 14: case 20: case SG_CAFE: case SG_LUNCH: case SG_CAFETERIA: case SG_RISTORANTE: case SG_PIEROGI: case SG_STEAK: case SG_CANDY: case SG_ICECREAM: case 43: return GR_BOARD;
    case 39: case SG_BUTCHER: return h & 1 ? GR_BOARD : GR_ICE; case 40: case SG_FISH: case SG_OYSTER: return GR_ICE; case SG_MENSWEAR: case SG_GOWNS: case SG_DIME: return GR_RACK; case SG_FURNITURE: return GR_CHAIRS;
    case SG_BICYCLES: return GR_BIKE; case SG_AUTOPARTS: case 18: return h & 1 ? GR_TIRES : GR_OIL; case SG_FEED: case SG_GENERAL: return h & 1 ? GR_SACKS : GR_BARRELS; case SG_LUMBER: return GR_LUMBER; case 15: case 29: return h & 1 ? GR_TIRES : GR_BOXES;
    default: return -1;
  }
}
typedef struct { const CBld *b; int lev; KxColl *c; float zaj[3][24][2]; int nz[3]; } Fr;
static int wolne(Fr *f, int k, float x, float w) { for (int i = 0; i < f->nz[k]; i++) if (x + w > f->zaj[k][i][0] && x - w < f->zaj[k][i][1]) return 0; return 1; }
static void zajmij(Fr *f, int k, float x, float w) { if (f->nz[k] < 24) { f->zaj[k][f->nz[k]][0] = x - w; f->zaj[k][f->nz[k]++][1] = x + w; } }
static KxHole *dziura; /* spis otworów: zamiast rysować, oddaj położenie */
static int postaw(Fr *f, int k, float s, int side) { /* s: wzdłuż ściany; side 0 front, 1 prawa, 2 lewa */
  const CBld *b = f->b; float W = b->fw * 0.5f, D = b->fd * 0.5f, hw = DIM[k][0], len = side ? D : W; if (s - hw < -len + 0.1f || s + hw > len - 0.1f || !wolne(f, side, s, hw + 0.06f)) return 0;
  float yw = b->yaw + (side == 1 ? PI_F / 2 : side == 2 ? -PI_F / 2 : 0), si = sinf(b->yaw), co = cosf(b->yaw), off = 0.05f, lx = side == 0 ? s : side == 1 ? W + off : -W - off, lz = side == 0 ? D + off : s, dp = DIM[k][1] * 2;
  float x = b->cx + lx * co + lz * si, z = b->cz - lx * si + lz * co, nx = sinf(yw), nz = cosf(yw); KxrHit q;
  for (int e = -1; e <= 1; e++) { float ax = x + nx * (dp + 0.12f) + nz * hw * e, az = z + nz * (dp + 0.12f) - nx * hw * e; if (kxr_query(&Mi->road, ax, az, &q) ? q.kind != KXR_WALK || q.bridge : mi_sd(ax, az) > -1) return 0; } /* na chodniku albo na skrawku ziemi pod murem */
  if (k == GR_STAIRS) { static BldOpen op[BLD_NOPEN]; for (int e = -1; e <= 1; e++) { float ax = x + nx * 0.34f + nz * hw * e, az = z + nz * 0.34f - nx * hw * e; if (!kxr_query(&Mi->road, ax, az, &q) || q.kind != KXR_WALK || q.bridge) return 0; } /* dół jest w chodniku, nie w ogródku */
    for (int j = 0, n = bld_open_scan((int)(b - G->b), op, BLD_NOPEN); j < n; j++) if (op[j].side == (side == 0 ? 1 : side == 1 ? 3 : 2) && op[j].y0 < 1.5f && op[j].a < s + hw && op[j].b > s - hw && fabsf(op[j].p) > (side ? W : D) + 0.05f) return 0; } /* pod wykuszem nie ma na niego miejsca */
  if (k == GR_STAIRS) for (int e = -1; e <= 1; e++) { float ax = x + nx * (dp + 0.8f) + nz * hw * e, az = z + nz * (dp + 0.8f) - nx * hw * e; if (!kxr_query(&Mi->road, ax, az, &q) || q.kind != KXR_WALK || q.bridge || kxr_lawn(&Mi->road, ax, az, mi_road_style, NULL) > 0) return 0; } /* obok zostaje przejście */
  zajmij(f, side, s, hw + 0.1f);
  if (dziura) { *dziura = (KxHole){x + nx * 0.2575f, z + nz * 0.2575f, yw, 0.78f, 0.2425f, mi_terrain(x + nx * 0.2f, z + nz * 0.2f)}; return 1; }
  if (f->c) { if (k != GR_HATCH && k != GR_CHUTE && k < GR_BILLS) kxc_box(f->c, x + nx * DIM[k][1], z + nz * DIM[k][1], hw * 0.94f, DIM[k][1] * 0.94f, yw, KXC_SOLID | KXC_CAR | KXC_BULLET); return 1; }
  if (g_render) mb_append_tf(O, &gm[k], m4_mul(m4_translate(x, mi_terrain(x + nx * 0.2f, z + nz * 0.2f), z), m4_roty(yw)));
  return 1;
}
static float los(uint32_t *r, float a, float b) { *r = *r * 1664525u + 1013904223u; return a + (b - a) * (float)(*r >> 16 & 1023) / 1023.0f; }
#define LOS(a, b) los(&r, a, b)
#define UL_BOK(s) ((s) == 1 ? 8 : 2) /* bity ul: 1 front, 2 lewa ściana (-x), 4 tył, 8 prawa (+x) */
static int pusto_obok(const CBld *b, int s) { /* przy tej ścianie jest pusta parcela, więc widać ją z daleka */
  float yw = b->yaw + (s == 1 ? PI_F / 2 : -PI_F / 2), nx = sinf(yw), nz = cosf(yw); for (int e = -1; e <= 1; e++) for (int k = 0; k < 2; k++) { float d = b->fw * 0.5f + 1.2f + k * 2.6f, x = b->cx + nx * d + nz * e * b->fd * 0.4f, z = b->cz + nz * d - nx * e * b->fd * 0.4f; int cx = (int)(x / 16), cz = (int)(z / 16);
    for (int j = cz - 1; j <= cz + 1; j++) for (int i = cx - 1; i <= cx + 1; i++) { if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue; for (int q = Mi->bcell[j * Mi->bcw + i]; q >= 0; q = Mi->bnext[q]) { const CBld *o = &G->b[q]; float si = sinf(o->yaw), co = cosf(o->yaw), dx = x - o->cx, dz = z - o->cz; if (fabsf(dx * co - dz * si) < o->fw * 0.5f + 0.3f && fabsf(dx * si + dz * co) < o->fd * 0.5f + 0.3f) return 0; } } }
  return 1;
}
/* opaska: wąska szpara trawy między murem a chodnikiem w mieście jest wybrukowana aż do ściany */
static void opaska(const CBld *b) {
  float W = b->fw * 0.5f, D = b->fd * 0.5f, si = sinf(b->yaw), co = cosf(b->yaw); KxrHit q;
  for (int s = 0; s <= 2; s++) { if (s && !(b->ul & UL_BOK(s))) continue; float len = s ? D : W, yw = b->yaw + (s == 1 ? PI_F / 2 : s == 2 ? -PI_F / 2 : 0), nx = sinf(yw), nz = cosf(yw); int n = (int)(len * 2 / 1.1f) + 1; V3 pa = {0, 0, 0}, pb = pa; int po = 0, pe = -1;
    for (int i = 0; i <= n; i++) { float t = -len + len * 2 * i / n, lx = s == 0 ? t : s == 1 ? W : -W, lz = s == 0 ? D : t, x = b->cx + lx * co + lz * si, z = b->cz - lx * si + lz * co, d = 0; int ok = 0; for (d = 0.04f; d < 0.66f; d += 0.04f) if (kxr_query(&Mi->road, x + nx * d, z + nz * d, &q)) { ok = q.kind == KXR_WALK && !q.bridge; break; }
      V3 a = v3(x - nx * 0.02f, mi_terrain(x, z) + 0.010f, z - nz * 0.02f), c = v3(x + nx * (d + 0.03f), ok ? q.y + 0.004f : 0, z + nz * (d + 0.03f)); if (ok && a.y < c.y) a.y = c.y; if (d < 0.05f) ok = 0; /* mur stoi wprost na chodniku */
      if (ok && po) { KxrStyle st; memset(&st, 0, sizeof st); mi_road_style(NULL, &Mi->road, q.edge >= 0 ? q.edge : pe, &st); mb_paint(st.cwalk, st.walk); P_.uvs = st.uwalk; mb_quad_world(O, pa, pb, c, a); }
      pa = a; pb = c; po = ok; if (q.edge >= 0) pe = q.edge; } }
}
void gr_front(int i, int lev, KxColl *c) {
  const CBld *b = &G->b[i]; if (lev) return; prep();
  if (!c && g_render && !dziura) { if (b->kl <= 3 || b->style == BS_OFFICE || b->style == BS_DECO || b->style == BS_HOTEL) { int n0 = O->n; opaska(b); KxHole h[12]; float q = b->fw * 0.5f + b->fd * 0.5f + 3; if (O->n > n0) mb_punch(O, n0, h, gr_dziury(b->cx - q, b->cz - q, b->cx + q, b->cz + q, h, 12)); } }
  if (b->place >= 0) return;
  int st = b->style, dom = st == BS_TENEMENT || st == BS_ROWHOUSE || st == BS_TWOFLAT || st == BS_COURT, mag = st == BS_WAREHOUSE || st == BS_FACTORY || st == BS_MARKET, skl = st == BS_COMMERCIAL || st == BS_OFFICE; if (!dom && !mag && !skl && st != BS_GARAGE && st != BS_HOTEL) return;
  Fr f; memset(&f, 0, sizeof f); f.b = b; f.lev = lev; f.c = c; uint32_t r = H32(b->seed, i, 613); r |= 1; float W = b->fw * 0.5f, dx = 0; int bieda = b->kl <= 1; /* zamożna ulica jest zamieciona */
  BldUnit u[6]; int nu = skl ? bld_units(i, u) : 0;
  if (nu) { for (int k = 0; k < nu; k++) zajmij(&f, 0, u[k].door, 0.5f); }
  else if (bld_door_x(i, &dx)) zajmij(&f, 0, dx, 0.62f); else zajmij(&f, 0, 0, 0.7f);
  uint32_t hs = H32(b->seed, i, 881); /* zejście do piwnicy: przy kamienicy od frontu, przy sklepie od bocznej ulicy */
  if (b->kl <= 3 && b->floors >= 2 && (dom || skl || st == BS_HOTEL) && hs % 100 < (dom ? 34u : 40u)) { int s0 = dom ? 0 : hs & 256 ? 1 : 2; for (int k = 0; k < 2; k++) { int s = dom ? 0 : k ? 3 - s0 : s0; if (s && !(b->ul & UL_BOK(s))) continue; float len = s ? b->fd * 0.5f : W, q = len - 1.05f - (hs >> 10 & 7) * 0.12f; if ((hs >> 9 & 1) ^ k) q = -q; if (postaw(&f, GR_STAIRS, q, s)) break; } }
  if (dziura) return;
  for (int k = 0; k < nu; k++) { uint32_t h = H32(b->seed, k, 617); int t = towar(u[k].sign, h >> 4); if (t < 0 || (h & 7) > (bieda ? 6u : 4u)) continue; float hw = DIM[t][0], a = u[k].a + hw + 0.12f, e = u[k].b - hw - 0.12f; if (e < a) continue; float s = u[k].door > (a + e) * 0.5f ? a : e; if (!postaw(&f, t, s, 0)) postaw(&f, t, a + e - s, 0); }
  if (dom) {
    if (LOS(0, 1) < (bieda ? 0.75f : 0.35f)) postaw(&f, bieda && LOS(0, 1) < 0.6f ? GR_ASH3 : GR_ASH, LOS(0, 1) < 0.5f ? W - 0.75f : -W + 0.75f, 0);
    if (LOS(0, 1) < 0.35f) postaw(&f, GR_HATCH, LOS(-W + 0.7f, W - 0.7f), 0); if (LOS(0, 1) < 0.3f) postaw(&f, GR_CHUTE, LOS(-W + 0.6f, W - 0.6f), 0);
    if (LOS(0, 1) < 0.28f) postaw(&f, GR_BIKE, LOS(-W + 0.7f, W - 0.7f), 0); if (LOS(0, 1) < 0.22f) postaw(&f, GR_PRAM, dx + (LOS(0, 1) < 0.5f ? -0.95f : 0.95f), 0); if (bieda && LOS(0, 1) < 0.25f) postaw(&f, GR_CRATES, LOS(-W + 0.7f, W - 0.7f), 0);
  } else if (mag || st == BS_GARAGE || st == BS_WARSZTAT) {
    static const u8 M[8] = {GR_CRATES, GR_BARRELS, GR_SACKS, GR_CRATES, GR_OIL, GR_LUMBER, GR_BOXES, GR_ASH}, A[4] = {GR_TIRES, GR_OIL, GR_ASH, GR_CRATES}; int n = 1 + (int)(b->fw / 6); if (n > 6) n = 6;
    for (int k = 0; k < n; k++) { int t = mag ? M[(int)LOS(0, 7.99f)] : A[(int)LOS(0, 3.99f)]; postaw(&f, t, LOS(-W + 0.9f, W - 0.9f), 0); }
  } else if (LOS(0, 1) < 0.3f) postaw(&f, GR_HATCH, LOS(-W + 0.7f, W - 0.7f), 0);
  /* ściana od bocznej ulicy: kubły, skrzynie, klapa piwnicy */
  for (int s = 1; s <= 2; s++) if (b->ul & UL_BOK(s)) { float D = b->fd * 0.5f, p = 0; int n = 1 + (int)(b->fd / 7); if (n > 4) n = 4; for (int k = 0; k < n; k++) { static const u8 B1[8] = {GR_ASH3, GR_CRATES, GR_HATCH, GR_ASH3, GR_BARRELS, GR_BIKE, GR_BOXES, GR_CHUTE}; int t = B1[(int)LOS(0, 7.99f)]; float q = -D + 0.9f + (k + LOS(0.1f, 0.9f)) * (b->fd - 1.8f) / n; if (k && q - p < 1.3f) continue; if (LOS(0, 1) < (bieda ? 0.7f : 0.35f)) postaw(&f, t, q, s); p = q; } }
  if (b->kl <= 2 && (hs >> 13 & 3) && b->floors >= 2 && !c) { /* afisze na ślepych kawałkach muru między oknami i drzwiami: od ulicy i od pustej parceli */
    static BldOpen op[BLD_NOPEN]; int no = -1, ile = 0; for (int s = mag ? 0 : 1; s <= 2 && ile < 3; s++) { float len = s ? b->fd * 0.5f : W; if (len < 1.2f || LOS(0, 1) > (bieda ? 0.75f : 0.5f) || (s && !(b->ul & UL_BOK(s)) && !pusto_obok(b, s))) continue; if (no < 0) no = bld_open_scan(i, op, BLD_NOPEN);
      for (int k = 0; k < 7; k++) { float q = LOS(-len + 0.5f, len - 0.5f), lo = -len + 0.25f, hi = len - 0.25f; /* wolny kawałek muru wokół wylosowanego miejsca */
        for (int j = 0; j < no; j++) if (op[j].side == (s == 0 ? 1 : s == 1 ? 3 : 2) && op[j].y0 < 1.45f && op[j].y1 > 0.3f) { if (op[j].b < q) lo = fmaxf(lo, op[j].b + 0.16f); else if (op[j].a > q) hi = fminf(hi, op[j].a - 0.16f); else { lo = q; hi = q; } }
        float g = (hi - lo) * 0.5f, m = LOS(0, 1); int t = g > 0.99f && m < 0.4f ? GR_BILLS2 : g > 0.75f && m < 0.75f ? GR_BILLS : g > 0.53f ? GR_BILLS3 : g > 0.26f ? GR_BILLS4 : -1; if (t < 0) continue; q = fminf(fmaxf(q, lo + DIM[t][0]), hi - DIM[t][0]);
        if (postaw(&f, t, q, s)) { if (++ile >= 3 || LOS(0, 1) < 0.5f) break; } } } }
}
/* otwory w chodniku przy zejściach do piwnic; spis powstaje raz na miasto */
static KxHole *dz; static int ndz, cdz; static const void *dzG;
int gr_dziury(float x0, float z0, float x1, float z1, KxHole *o, int max) {
  if (dzG != (const void *)G->b) { dzG = G->b; ndz = 0; for (int i = 0; i < G->nb; i++) { KxHole h; h.hw = 0; dziura = &h; gr_front(i, 0, NULL); dziura = NULL; if (h.hw <= 0) continue; if (ndz == cdz) { cdz = cdz ? cdz * 2 : 512; dz = (KxHole *)realloc(dz, sizeof *dz * (size_t)cdz); } dz[ndz++] = h; }
    if (KX_ENV("KX_STAT")) { fprintf(stderr, "zejścia do piwnic: %d\n", ndz); for (int i = 0; i < ndz && i < 12; i++) fprintf(stderr, "  %.1f %.1f yaw %.2f\n", dz[i].x, dz[i].z, dz[i].yaw); } }
  int n = 0; for (int i = 0; i < ndz && n < max; i++) if (dz[i].x > x0 && dz[i].x < x1 && dz[i].z > z0 && dz[i].z < z1) o[n++] = dz[i]; return n;
}

/* ---------------------------------------------------------------- gazety, papiery i liście: tylko obraz, losowane z miejsca */
static void lisc_kepa(float px, float pz, float y, float r, uint32_t h) { /* garść liści na ziemi; ile ich widać, decyduje pora roku w silniku */
  float a = (h >> 18 & 63) * 0.098f, c = cosf(a) * r, s = sinf(a) * r, u0 = (h >> 21 & 1) * 0.5f, v0 = (h >> 22 & 1) * 0.5f; uint32_t v = 200 + (h >> 23 & 55); mb_paint(0xFF000000u | v << 16 | v << 8 | v, L_LEAF); P_.flags = VF_ALPHATEST;
  mb_quad(O, v3(px - c + s, y, pz + s + c), v3(px + c + s, y, pz - s + c), v3(px + c - s, y, pz - s - c), v3(px - c - s, y, pz + s - c), u0, v0, u0 + 0.5f, v0 + 0.5f);
}
static void lisc_jeden(float px, float pz, float y, uint32_t h) { /* pojedynczy liść: mały wycinek tej samej wycinanki, więc też czeka na jesień */
  float r = 0.026f + (h >> 27) * 0.0007f, a = (h & 63) * 0.098f, c = cosf(a) * r, s = sinf(a) * r, u0 = (h >> 6 & 15) * 0.0587f, v0 = (h >> 10 & 15) * 0.0587f; uint32_t v = 205 + (h >> 14 & 50); mb_paint(0xFF000000u | v << 16 | v << 8 | v, L_LEAF); P_.flags = VF_ALPHATEST;
  mb_quad(O, v3(px - c + s, y, pz + s + c), v3(px + c + s, y + 0.004f, pz - s + c), v3(px + c - s, y, pz - s - c), v3(px - c - s, y + 0.006f, pz + s - c), u0, v0, u0 + 0.12f, v0 + 0.12f);
}
void gr_leaves(float x, float z, float R, int n, uint32_t h) { /* pod drzewem: kępy, a między nimi i dalej pojedyncze liście */
  if (!g_render || mi_mid) return;
  for (int k = 0; k < n * 4; k++) { int je = k >= n; h = h * 1664525u + 1013904223u; float a = k * 2.4f + (h >> 28) * 0.1f, d = je ? R * 1.75f * sqrtf((k - n + (h >> 20 & 15) * 0.06f) / (n * 3)) : R * sqrtf((k + 0.6f) / n), px = x + cosf(a) * d, pz = z + sinf(a) * d; KxrHit q; int r = kxr_query(&Mi->road, px, pz, &q); if (r && q.bridge) continue; if (!r && mi_sd(px, pz) > -0.4f) continue; int tr = !r || kxr_lawn(&Mi->road, px, pz, mi_road_style, NULL) > 0; float yy = (r ? q.y : mi_terrain(px, pz)) + (tr ? 0.030f : 0.012f) + (k & 3) * 0.0012f; if (je) lisc_jeden(px, pz, yy, h * 2654435761u); else lisc_kepa(px, pz, yy, 0.15f + (h >> 24 & 15) * 0.010f, h); }
}
void gr_litter(float x0, float z0, float x1, float z1) {
  if (!g_render) return;
  const float K = 1.0f;
  for (float z = z0; z < z1; z += K) for (float x = x0; x < x1; x += K) {
    uint32_t h = H32((int)x, (int)z, 619); int m = h & 63; if (m > 25 && m < 59) continue; float px = x + (h >> 6 & 63) / 64.0f, pz = z + (h >> 12 & 63) / 64.0f; KxrHit q; if (!kxr_query(&Mi->road, px, pz, &q) || q.bridge) continue;
    int walk = q.kind == KXR_WALK, gut = (q.kind == KXR_ROAD || q.kind == KXR_PARK) && q.d > -0.55f; if (!walk && !gut) continue; if (gut && Mi->road.prof[Mi->road.edge[q.edge].prof].walk <= 0) continue;
    int d = mi_zone(px, pz), t = d < 0 ? DT_NIC : Mi->zone[d].typ, bogata = t == DT_GOLD || t == DT_WILLE || t == DT_KENWOOD || t == DT_BEVERLY, ziel = bogata || t == DT_OLDTOWN || t == DT_ZACHOD || t == DT_ZACHODB || t == DT_POLUDNIE || t == DT_OBRZEZE || t == DT_MIASTECZKO;
    int lisc = m < (ziel ? (gut ? 25 : 14) : gut ? 9 : 4), pap = !lisc && m > (bogata ? 62 : t == DT_LOOP ? 60 : 58); /* w rynsztoku liście zbierają się najgęściej */ if (!lisc && !pap) continue;
    float y = q.y + 0.007f + (h >> 28) * 0.0006f, a = (h >> 18 & 63) * 0.098f, c = cosf(a), s = sinf(a), w, l;
    if (lisc) { w = l = 0.17f + (h >> 24 & 15) * 0.016f; if (gut) { w *= 1.3f; l *= 1.3f; } uint32_t v = 200 + (h >> 20 & 55); mb_paint(0xFF000000u | v << 16 | v << 8 | v, L_LEAF); P_.flags = VF_ALPHATEST; }
    else { w = 0.10f; l = 0.14f; uint32_t v = 150 + (h >> 20 & 63); mb_paint(0xFF000000u | v << 16 | (v - 6) << 8 | (v - 22), L_NEWSPAPER); if (h >> 26 & 1) { w *= 0.5f; l *= 0.45f; } }
    V3 p[4] = {v3(px - c * w + s * l, y, pz + s * w + c * l), v3(px + c * w + s * l, y, pz - s * w + c * l), v3(px + c * w - s * l, y, pz - s * w - c * l), v3(px - c * w - s * l, y, pz + s * w - c * l)};
    if (pap && (h >> 27 & 1)) { p[1].y += 0.02f; p[2].y += 0.012f; } /* zagięty róg */
    float u0 = (h >> 21 & 1) * 0.5f, v0 = lisc ? (h >> 22 & 1) * 0.5f : 0; mb_quad(O, p[0], p[1], p[2], p[3], u0, v0, u0 + 0.5f, v0 + (lisc ? 0.5f : 0.6f));
  }
}
