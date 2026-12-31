/* Modele rekwizytów (low-poly, fazowane krawędzie). Jednostka = 1 kafel ≈ 1,9 m; człowiek ≈ 0,93. */
#include "assets.h"
#include "auta_dane.h"
#include "kx_prof.h"
#include "kx_pak.h"
#include "kx_img.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

GMesh MODELS[MD_COUNT];
MB MODEL_MB[MD_COUNT];

#define PNT(c, l) mb_paint((c), (l))
static MB *M_;
static void box(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(M_, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void rbx(float x0, float y0, float z0, float x1, float y1, float z1, float e) { mb_rbox(M_, v3(x0, y0, z0), v3(x1, y1, z1), e); }
static void cyl(float x, float y, float z, float r0, float r1, float h, int seg, int caps) { mb_cyl(M_, v3(x, y, z), r0, r1, h, seg, caps); }
static void sph(float x, float y, float z, float rx, float ry, float rz, int seg) { mb_sphere(M_, v3(x, y, z), rx, ry, rz, seg); }
/* czworokąt dwustronny (kraty, liście) */
static void quad2(V3 a, V3 b, V3 c, V3 d, float u1, float v1) {
  mb_quad(M_, a, b, c, d, 0, 0, u1, v1);
  mb_quad(M_, b, a, d, c, 0, 0, u1, v1);
}

static void m_lamp(void) {
  PNT(0xFF2A2C30, L_METAL);
  cyl(0, 0, 0, 0.09f, 0.07f, 0.12f, 10, 3);
  cyl(0, 0.12f, 0, 0.04f, 0.03f, 1.8f, 8, 0);
  cyl(0, 1.92f, 0, 0.05f, 0.05f, 0.04f, 8, 3);
  /* latarnia */
  box(-0.08f, 1.96f, -0.08f, 0.08f, 1.98f, 0.08f);
  PNT(0xFFFFE2A8, L_WHITE); P_.emis = 1.0f; P_.flags = VF_NIGHT;
  cyl(0, 1.98f, 0, 0.06f, 0.08f, 0.2f, 6, 0);
  PNT(0xFF2A2C30, L_METAL);
  cyl(0, 2.18f, 0, 0.1f, 0.0f, 0.1f, 6, 1);
  sph(0, 2.29f, 0, 0.02f, 0.02f, 0.02f, 6);
}
static void m_hydrant(void) {
  PNT(0xFFA8281E, L_METAL);
  cyl(0, 0, 0, 0.08f, 0.08f, 0.03f, 10, 3);
  cyl(0, 0.03f, 0, 0.055f, 0.05f, 0.24f, 10, 0);
  sph(0, 0.27f, 0, 0.055f, 0.045f, 0.055f, 10);
  mb_cyl_x(M_, v3(0, 0.18f, 0), 0.025f, 0.16f, 8, 3);
  mb_cyl_z(M_, v3(0, 0.18f, 0), 0.03f, 0.13f, 8, 3);
  PNT(0xFFC8A040, L_BRASS);
  cyl(0, 0.31f, 0, 0.012f, 0.012f, 0.03f, 6, 3);
}
static void m_trash(void) {
  PNT(0xFF6A6E74, L_CORRUGATED); P_.uvs = 0.6f;
  cyl(0, 0, 0, 0.12f, 0.13f, 0.32f, 12, 1);
  PNT(0xFF55595E, L_METAL);
  cyl(0, 0.32f, 0, 0.14f, 0.13f, 0.03f, 12, 3);
  sph(0, 0.36f, 0, 0.025f, 0.015f, 0.025f, 6);
}
static void m_bench(void) {
  PNT(0xFF8A5A30, L_WOOD_LIGHT);
  for (int i = 0; i < 3; i++) rbx(-0.5f, 0.22f, -0.12f + i * 0.08f, 0.5f, 0.245f, -0.06f + i * 0.08f, 0.008f);
  for (int i = 0; i < 2; i++) rbx(-0.5f, 0.3f + i * 0.09f, 0.11f, 0.5f, 0.36f + i * 0.09f, 0.13f, 0.008f);
  PNT(0xFF22252A, L_METAL);
  for (int s = -1; s <= 1; s += 2) {
    box(s * 0.42f - 0.02f, 0, -0.12f, s * 0.42f + 0.02f, 0.22f, -0.1f);
    box(s * 0.42f - 0.02f, 0, 0.1f, s * 0.42f + 0.02f, 0.5f, 0.12f);
  }
}
static void m_newsstand(void) { /* kiosk z gazetami: lada, pochyły stojak z tytułami, daszek w pasy, czasopisma na sznurku */
  PNT(0xFF35604A, L_CARPAINT); rbx(-0.34f, 0, -0.14f, 0.34f, 0.40f, 0.22f, 0.012f); PNT(0xFF27463A, L_CARPAINT); for (int k = 0; k < 4; k++) box(-0.31f + k * 0.16f, 0.05f, -0.146f, -0.18f + k * 0.16f, 0.35f, -0.138f);
  PNT(0xFFC09A68, L_WOOD_LIGHT); rbx(-0.37f, 0.40f, -0.20f, 0.37f, 0.425f, 0.24f, 0.006f);
  for (int k = 0; k < 4; k++) { PNT(0xFFF4EEDC, L_NEWSPAPER); float x = -0.27f + k * 0.18f, h = 0.03f + 0.012f * ((k * 5) % 3); mb_box(M_, v3(x - 0.075f, 0.425f, -0.17f), v3(x + 0.075f, 0.425f + h, 0.02f)); }
  PNT(0xFF35604A, L_CARPAINT); for (int s = -1; s <= 1; s += 2) { box(s * 0.35f - 0.014f, 0.42f, 0.18f, s * 0.35f + 0.014f, 1.24f, 0.21f); mb_beam(M_, v3(s * 0.35f, 0.42f, -0.17f), v3(s * 0.35f, 1.10f, -0.20f), 0.020f); }
  box(-0.35f, 0.42f, 0.20f, 0.35f, 1.20f, 0.22f);
  PNT(0xFF27463A, L_CARPAINT); for (int k = 0; k < 4; k++) box(-0.31f + k * 0.16f, 0.05f, 0.218f, -0.18f + k * 0.16f, 0.35f, 0.226f); /* tył: płyciny, plakaty i listwa */
  PNT(0xFFC09A68, L_WOOD_LIGHT); box(-0.35f, 1.13f, 0.22f, 0.35f, 1.16f, 0.232f); box(-0.35f, 0.425f, 0.22f, 0.35f, 0.455f, 0.232f); for (int s = -1; s <= 1; s++) box(s * 0.335f - 0.012f, 0.455f, 0.22f, s * 0.335f + 0.012f, 1.13f, 0.232f);
  for (int s = 0; s < 2; s++) { PNT(0xFFFFFFFF, s ? L_POSTER2 : L_POSTER1); float a = s ? 0.030f : -0.300f, b = a + 0.27f; mb_quad(M_, v3(a, 0.50f, 0.2235f), v3(b, 0.50f, 0.2235f), v3(b, 1.09f, 0.2235f), v3(a, 1.09f, 0.2235f), 0, 0, 1, 1); }
  static const uint32_t C[8] = {0xFFB83A2E, 0xFF2E5A8A, 0xFFD8A838, 0xFF3A7A4E, 0xFF8A3A6A, 0xFFE8E0CC, 0xFF4A6A9A, 0xFFC86A3A};
  for (int r = 0; r < 3; r++) for (int k = 0; k < 6; k++) { float x = -0.285f + k * 0.114f, y = 0.55f + r * 0.20f, z = 0.09f + r * 0.035f; /* okładki na trzech półkach */
    PNT(C[(r * 5 + k * 3) & 7], L_PAINT); mb_box(M_, v3(x - 0.048f, y, z), v3(x + 0.048f, y + 0.145f, z + 0.006f)); PNT(0xFFF8F2E4, L_PAINT); mb_box(M_, v3(x - 0.040f, y + 0.112f, z - 0.002f), v3(x + 0.040f, y + 0.135f, z)); PNT(C[(r + k * 5 + 3) & 7], L_PAINT); sph(x, y + 0.060f, z, 0.026f, 0.032f, 0.004f, 10); }
  PNT(0xFFC09A68, L_WOOD_LIGHT); for (int r = 0; r < 3; r++) box(-0.34f, 0.535f + r * 0.20f, 0.06f + r * 0.035f, 0.34f, 0.548f + r * 0.20f, 0.20f);
  for (int k = 0; k < 8; k++) { PNT(k & 1 ? 0xFFF0E6CE : 0xFFB03A2C, L_CLOTH); float a = -0.40f + k * 0.10f, b = a + 0.10f; mb_quad_world(M_, v3(a, 1.12f, -0.36f), v3(a, 1.27f, 0.23f), v3(b, 1.27f, 0.23f), v3(b, 1.12f, -0.36f)); mb_quad_world(M_, v3(a, 1.265f, 0.23f), v3(a, 1.115f, -0.36f), v3(b, 1.115f, -0.36f), v3(b, 1.265f, 0.23f)); mb_box(M_, v3(a, 1.055f, -0.366f), v3(b, 1.12f, -0.360f)); }
}
static void m_table(void) {
  PNT(0xFF85542F, L_WOOD);
  for (int i = 0; i < 4; i++) {
    float x = (i & 1) ? 0.2f : -0.2f, z = (i & 2) ? 0.2f : -0.2f;
    box(x - 0.02f, 0, z - 0.02f, x + 0.02f, 0.4f, z + 0.02f);
  }
  PNT(0xFFFFFFFF, L_TABLECLOTH); P_.uvs = 1.2f;
  rbx(-0.3f, 0.4f, -0.3f, 0.3f, 0.43f, 0.3f, 0.01f);
  box(-0.31f, 0.3f, -0.31f, 0.31f, 0.4f, 0.31f);
  /* butelka wina i kieliszki */
  PNT(0xFF1E3A1E, L_WHITE);
  cyl(0.08f, 0.43f, 0.02f, 0.03f, 0.03f, 0.12f, 8, 1);
  cyl(0.08f, 0.55f, 0.02f, 0.03f, 0.01f, 0.03f, 8, 0);
  cyl(0.08f, 0.58f, 0.02f, 0.01f, 0.01f, 0.04f, 6, 2);
  PNT(0xFFF0E8D8, L_WHITE); P_.emis = 0.6f;
  cyl(-0.1f, 0.43f, -0.06f, 0.012f, 0.012f, 0.07f, 6, 2);
  PNT(0xFFB8C8D0, L_WHITE);
  cyl(-0.12f, 0.43f, 0.1f, 0.025f, 0.035f, 0.07f, 8, 1);
}
static void m_chair(void) {
  PNT(0xFF5A3820, L_WOOD);
  for (int i = 0; i < 4; i++) {
    float x = (i & 1) ? 0.11f : -0.11f, z = (i & 2) ? 0.11f : -0.11f;
    box(x - 0.015f, 0, z - 0.015f, x + 0.015f, 0.23f, z + 0.015f);
  }
  rbx(-0.13f, 0.23f, -0.13f, 0.13f, 0.26f, 0.13f, 0.01f);
  box(-0.12f, 0.26f, 0.105f, -0.09f, 0.52f, 0.13f);
  box(0.09f, 0.26f, 0.105f, 0.12f, 0.52f, 0.13f);
  rbx(-0.12f, 0.42f, 0.1f, 0.12f, 0.5f, 0.13f, 0.01f);
}
static void m_bar(void) {
  PNT(0xFFB07E54, L_WAINSCOT); P_.uvs = 1.5f;
  box(-0.5f, 0, -0.25f, 0.5f, 0.56f, 0.2f);
  PNT(0xFF7A4A2A, L_WOOD);
  rbx(-0.5f, 0.56f, -0.3f, 0.5f, 0.6f, 0.25f, 0.012f);
  PNT(0xFFD8B460, L_BRASS);
  mb_cyl_x(M_, v3(0, 0.08f, -0.33f), 0.015f, 1.0f, 8, 0);
}
static void m_stool(void) {
  PNT(0xFFB8BCC2, L_METAL);
  cyl(0, 0, 0, 0.1f, 0.08f, 0.02f, 10, 3);
  cyl(0, 0.02f, 0, 0.02f, 0.02f, 0.3f, 8, 0);
  mb_cyl(M_, v3(0, 0.12f, 0), 0.08f, 0.08f, 0.012f, 12, 3);
  PNT(0xFF7A1A1A, L_LEATHER);
  cyl(0, 0.32f, 0, 0.11f, 0.1f, 0.05f, 12, 3);
}
static void m_shelf(void) { /* sam mebel: plecy, boki, cztery półki, gzyms; towar dokłada goods.c */
  PNT(0xFF8A5832, L_WOOD);
  box(-0.5f, 0, -0.15f, 0.5f, 0.09f, 0.15f);
  rbx(-0.53f, 1.36f, -0.18f, 0.53f, 1.42f, 0.16f, 0.012f);
  box(-0.5f, 0, -0.15f, -0.46f, 1.36f, 0.15f);
  box(0.46f, 0, -0.15f, 0.5f, 1.36f, 0.15f);
  PNT(0xFF6E4628, L_WOOD);
  box(-0.46f, 0.09f, 0.12f, 0.46f, 1.36f, 0.15f);
  PNT(0xFF9A663C, L_WOOD);
  for (int k = 0; k < 3; k++) { static const float Y[3] = {0.40f, 0.72f, 1.02f}; box(-0.46f, Y[k], -0.135f, 0.46f, Y[k] + 0.02f, 0.12f); }
}
static void m_piano(void) {
  PNT(0xFF181418, L_WOOD);
  rbx(-0.42f, 0, -0.14f, 0.42f, 0.62f, 0.14f, 0.015f);
  rbx(-0.44f, 0.62f, -0.16f, 0.44f, 0.66f, 0.16f, 0.01f);
  box(-0.42f, 0.3f, -0.26f, 0.42f, 0.34f, -0.14f);
  PNT(0xFFF0EAD8, L_WHITE);
  box(-0.4f, 0.34f, -0.25f, 0.4f, 0.355f, -0.16f);
  PNT(0xFF101010, L_WHITE);
  for (int k = 0; k < 24; k++) if (k % 7 != 2 && k % 7 != 6) box(-0.39f + k * 0.033f, 0.355f, -0.21f, -0.375f + k * 0.033f, 0.37f, -0.16f);
  PNT(0xFFC8A040, L_BRASS); P_.emis = 0.5f;
  cyl(-0.3f, 0.66f, 0, 0.03f, 0.04f, 0.02f, 8, 3);
  cyl(-0.3f, 0.68f, 0, 0.006f, 0.006f, 0.08f, 6, 0);
}
static void m_desk(void) {
  PNT(0xFF7C4B2A, L_WOOD);
  rbx(-0.55f, 0.4f, -0.3f, 0.55f, 0.45f, 0.3f, 0.015f);
  rbx(-0.53f, 0, -0.28f, -0.25f, 0.4f, 0.28f, 0.01f);
  rbx(0.25f, 0, -0.28f, 0.53f, 0.4f, 0.28f, 0.01f);
  PNT(0xFF2A4A2E, L_LEATHER);
  box(-0.3f, 0.45f, -0.18f, 0.3f, 0.452f, 0.12f);
  /* lampa bankierska */
  PNT(0xFFC8A040, L_BRASS);
  cyl(0.38f, 0.45f, 0.08f, 0.05f, 0.04f, 0.02f, 10, 3);
  cyl(0.38f, 0.47f, 0.08f, 0.008f, 0.008f, 0.12f, 6, 0);
  PNT(0xFF16452A, L_WHITE); P_.emis = 0.10f;
  mb_cyl_x(M_, v3(0.38f, 0.6f, 0.06f), 0.04f, 0.18f, 12, 3);
  PNT(0xFFFFE2A8, L_WHITE); P_.emis = 1.0f;
  box(0.30f, 0.556f, 0.045f, 0.46f, 0.560f, 0.075f); P_.emis = 0;
  /* papiery i telefon */
  PNT(0xFFFFFFFF, L_NEWSPAPER);
  box(-0.2f, 0.452f, -0.1f, 0.0f, 0.456f, 0.05f);
  PNT(0xFF141414, L_METAL);
  cyl(-0.38f, 0.45f, 0.05f, 0.05f, 0.04f, 0.04f, 10, 3);
  cyl(-0.38f, 0.49f, 0.05f, 0.012f, 0.012f, 0.1f, 6, 0);
  mb_cyl_x(M_, v3(-0.38f, 0.6f, 0.05f), 0.015f, 0.14f, 6, 3);
}
static void m_bookcase(void) { /* szafa na książki: jak regał, ale z cokołem i gzymsem */
  PNT(0xFF9A6238, L_WOOD);
  box(-0.5f, 0, -0.15f, 0.5f, 0.09f, 0.15f);
  rbx(-0.52f, 0, -0.17f, 0.52f, 0.06f, 0.15f, 0.008f);
  rbx(-0.54f, 1.36f, -0.19f, 0.54f, 1.44f, 0.16f, 0.018f);
  box(-0.5f, 0, -0.15f, -0.455f, 1.36f, 0.15f);
  box(0.455f, 0, -0.15f, 0.5f, 1.36f, 0.15f);
  PNT(0xFF7A4C2A, L_WOOD); box(-0.46f, 0.09f, 0.12f, 0.46f, 1.36f, 0.15f);
  PNT(0xFFA46A3E, L_WOOD);
  for (int k = 0; k < 3; k++) { static const float Y[3] = {0.40f, 0.72f, 1.02f}; box(-0.46f, Y[k], -0.135f, 0.46f, Y[k] + 0.02f, 0.12f); }
}
static void m_fireplace(void) {
  PNT(0xFFFFFFFF, L_STONE); P_.uvs = 1.5f;
  box(-0.5f, 0, -0.1f, -0.3f, 0.75f, 0.2f);
  box(0.3f, 0, -0.1f, 0.5f, 0.75f, 0.2f);
  box(-0.5f, 0.55f, -0.1f, 0.5f, 0.75f, 0.2f);
  PNT(0xFF3A2414, L_WOOD);
  rbx(-0.58f, 0.75f, -0.16f, 0.58f, 0.8f, 0.22f, 0.01f);
  PNT(0xFF0E0C0C, L_WHITE);
  box(-0.3f, 0, 0.12f, 0.3f, 0.55f, 0.2f);
  box(-0.3f, 0, -0.1f, 0.3f, 0.02f, 0.2f);
  PNT(0xFFFFFFFF, L_FIRE); P_.flags = VF_FIRE;
  quad2(v3(-0.22f, 0.02f, 0.05f), v3(0.22f, 0.02f, 0.05f), v3(0.22f, 0.36f, 0.05f), v3(-0.22f, 0.36f, 0.05f), 1, 1);
  PNT(0xFF2A1A10, L_WOOD);
  mb_cyl_x(M_, v3(0, 0.05f, 0.06f), 0.04f, 0.4f, 6, 3);
  /* obraz nad kominkiem */
  PNT(0xFF3A2818, L_WOOD); box(-0.29f, 0.915f, 0.176f, 0.29f, 1.355f, 0.198f);
  PNT(0xFFFFFFFF, L_PAINTING);
  mb_quad(M_, v3(0.30f, 0.905f, 0.174f), v3(-0.30f, 0.905f, 0.174f), v3(-0.30f, 1.365f, 0.174f), v3(0.30f, 1.365f, 0.174f), 0.003f, 0.003f, 0.497f, 0.497f);
}
static void m_crate(void) { /* skrzynia z desek: rama, szpary i zastrzały na dwóch bokach */
  const float s = 0.27f, t = 0.016f; static const uint32_t C[4] = {0xFFC8AE86, 0xFFB49A72, 0xFFD2BA94, 0xFFA68C66};
  PNT(0xFF2A1C10, L_SIDING); box(-s + t, 0.01f, -s + t, s - t, 2 * s - 0.01f, s - t); /* ciemne wnętrze w szparach */
  for (int k = 0; k < 4; k++) {
    float y0 = 0.012f + k * 0.131f, y1 = y0 + 0.123f;
    PNT(C[k], L_SIDING); box(-s + 0.008f, y0, -s + 0.006f, s - 0.008f, y1, -s + t + 0.004f); PNT(C[(k + 1) & 3], L_SIDING); box(-s + 0.008f, y0, s - t - 0.004f, s - 0.008f, y1, s - 0.006f);
    PNT(C[(k + 2) & 3], L_SIDING); box(-s + 0.006f, y0, -s + 0.008f, -s + t + 0.004f, y1, s - 0.008f); PNT(C[(k + 3) & 3], L_SIDING); box(s - t - 0.004f, y0, -s + 0.008f, s - 0.006f, y1, s - 0.008f);
    float x0 = -s + 0.008f + k * 0.1325f; PNT(C[k], L_SIDING); box(x0, 2 * s - 0.014f, -s + 0.006f, x0 + 0.126f, 2 * s - 0.003f, s - 0.006f);
  }
  PNT(0xFFA08860, L_SIDING);
  for (int q = 0; q < 2; q++) { float z0 = q ? s - 0.007f : -s - 0.007f, z1 = z0 + 0.014f;
    for (int e = 0; e < 2; e++) { float x = e ? s - 0.065f : -s - 0.004f; box(x, 0, z0, x + 0.069f, 2 * s, z1); }
    box(-s + 0.065f, 0, z0, s - 0.065f, 0.055f, z1); box(-s + 0.065f, 2 * s - 0.055f, z0, s - 0.065f, 2 * s, z1);
    mb_beam(M_, v3(-s + 0.08f, 0.07f, (z0 + z1) * 0.5f), v3(s - 0.08f, 2 * s - 0.07f, (z0 + z1) * 0.5f), 0.022f);
  }
  PNT(0xFF3A3632, L_METAL); for (int i = 0; i < 16; i++) { float x = i & 1 ? s - 0.03f : -s + 0.03f, y = (i >> 1 & 3) * 0.131f + 0.07f, z = i & 8 ? s + 0.008f : -s - 0.008f; box(x - 0.006f, y - 0.006f, z - 0.002f, x + 0.006f, y + 0.006f, z + 0.002f); }
}
static int scan_model(const char *name, MB *out);
static void m_crates(void) {
  MB *save = M_;
  MB t; mb_init(&t);
  M_ = &t; m_crate(); M_ = save;
  mb_append_tf(M_, &t, m4_translate(-0.14f, 0, 0.02f));
  mb_append_tf(M_, &t, m4_mul(m4_translate(0.2f, 0, -0.05f), m4_roty(0.3f)));
  mb_append_tf(M_, &t, m4_mul(m4_translate(0.0f, 0.54f, 0.0f), m4_mul(m4_roty(-0.2f), m4_scale(0.85f, 0.85f, 0.85f))));
  mb_free(&t);
}
static void m_barrel(void) {
  PNT(0xFFFFFFFF, L_BARREL); P_.uvs = 2.0f;
  cyl(0, 0, 0, 0.17f, 0.2f, 0.27f, 16, 1);
  cyl(0, 0.27f, 0, 0.2f, 0.17f, 0.27f, 16, 2);
}
static void m_vat(void) {
  PNT(0xFFB06A3A, L_BRASS);
  cyl(0, 0, 0, 0.46f, 0.46f, 1.15f, 20, 0);
  cyl(0, 1.15f, 0, 0.46f, 0.12f, 0.2f, 20, 0);
  cyl(0, 1.35f, 0, 0.1f, 0.1f, 0.12f, 10, 2);
  PNT(0xFF3A3C40, L_METAL);
  for (int k = 0; k < 3; k++) cyl(0, 0.15f + k * 0.42f, 0, 0.475f, 0.475f, 0.04f, 20, 0);
  mb_cyl_x(M_, v3(0.6f, 0.3f, 0), 0.05f, 0.4f, 8, 3);
  for (int i = 0; i < 4; i++) {
    float a = i * 1.5708f + 0.78f;
    box(cosf(a) * 0.42f - 0.03f, -0.0f, sinf(a) * 0.42f - 0.03f, cosf(a) * 0.42f + 0.03f, 0.08f, sinf(a) * 0.42f + 0.03f);
  }
}
static void m_pew(void) {
  PNT(0xFF85542F, L_WOOD);
  rbx(-0.5f, 0.2f, -0.14f, 0.5f, 0.24f, 0.12f, 0.01f);
  rbx(-0.5f, 0.24f, 0.1f, 0.5f, 0.52f, 0.14f, 0.01f);
  rbx(-0.52f, 0, -0.15f, -0.46f, 0.55f, 0.15f, 0.01f);
  rbx(0.46f, 0, -0.15f, 0.52f, 0.55f, 0.15f, 0.01f);
}
static void m_altar(void) {
  PNT(0xFFFFFFFF, L_MARBLE);
  box(-0.5f, 0, -0.25f, 0.5f, 0.5f, 0.25f);
  PNT(0xFFF2EEE6, L_CLOTH);
  box(-0.52f, 0.5f, -0.27f, 0.52f, 0.52f, 0.27f);
  box(-0.52f, 0.3f, -0.272f, 0.52f, 0.5f, -0.27f);
  PNT(0xFFC8A040, L_BRASS);
  box(-0.015f, 0.52f, 0, 0.015f, 0.85f, 0.03f);
  box(-0.08f, 0.74f, 0, 0.08f, 0.77f, 0.03f);
  for (int s = -1; s <= 1; s += 2) {
    cyl(s * 0.32f, 0.52f, 0.05f, 0.03f, 0.02f, 0.12f, 8, 3);
    PNT(0xFFF0E8D8, L_WHITE); P_.emis = 0.4f;
    cyl(s * 0.32f, 0.64f, 0.05f, 0.012f, 0.012f, 0.09f, 6, 2);
    PNT(0xFFC8A040, L_BRASS);
  }
}
static void m_bed(void) {
  PNT(0xFF7C4B2A, L_WOOD);
  box(-0.32f, 0, -0.55f, 0.32f, 0.18f, 0.55f);
  box(-0.34f, 0, -0.58f, 0.34f, 0.45f, -0.53f);
  PNT(0xFFE8E2D4, L_CLOTH);
  rbx(-0.3f, 0.18f, -0.52f, 0.3f, 0.26f, 0.52f, 0.03f);
  rbx(-0.22f, 0.26f, -0.5f, 0.22f, 0.31f, -0.32f, 0.03f);
  PNT(0xFF6A2A2A, L_CLOTH);
  rbx(-0.32f, 0.2f, -0.2f, 0.32f, 0.28f, 0.54f, 0.02f);
}
static void m_fence(void) {
  PNT(0xFFFFFFFF, L_FENCE); P_.flags = VF_ALPHATEST;
  quad2(v3(-0.5f, 0, 0), v3(0.5f, 0, 0), v3(0.5f, 0.6f, 0), v3(-0.5f, 0.6f, 0), 1, 1);
}
static void m_bars(void) {
  PNT(0xFF3A3C42, L_METAL);
  for (int k = 0; k < 8; k++) cyl(-0.44f + k * 0.125f, 0, 0, 0.018f, 0.018f, 1.6f, 6, 0);
  box(-0.5f, 0.05f, -0.02f, 0.5f, 0.1f, 0.02f);
  box(-0.5f, 1.45f, -0.02f, 0.5f, 1.5f, 0.02f);
}
static void m_machine(void) { /* tokarka: żeliwne nogi, łoże, wrzeciennik z kołem pasowym, uchwyt, suport, konik */
  const uint32_t G = 0xFF5E7466, D = 0xFF3A4A40, S = 0xFFC4CCD2;
  PNT(D, L_CARPAINT); for (int k = 0; k < 2; k++) { float x = k ? 0.30f : -0.30f; rbx(x - 0.085f, 0, -0.20f, x + 0.085f, 0.05f, 0.20f, 0.010f); rbx(x - 0.060f, 0.05f, -0.15f, x + 0.060f, 0.40f, 0.15f, 0.020f); }
  PNT(0xFF6A5A48, L_METAL); rbx(-0.40f, 0.36f, -0.21f, 0.42f, 0.395f, 0.19f, 0.008f); /* taca na wióry */
  PNT(G, L_CARPAINT); rbx(-0.41f, 0.41f, -0.10f, 0.42f, 0.49f, 0.10f, 0.012f); PNT(S, L_CHROME); for (int k = -1; k <= 1; k += 2) box(-0.12f, 0.49f, k * 0.070f - 0.014f, 0.41f, 0.505f, k * 0.070f + 0.014f);
  PNT(G, L_CARPAINT); rbx(-0.41f, 0.48f, -0.13f, -0.15f, 0.74f, 0.12f, 0.030f); PNT(D, L_CARPAINT); mb_cyl_x(M_, v3(-0.44f, 0.63f, 0), 0.11f, 0.045f, 24, 3); mb_cyl_x(M_, v3(-0.475f, 0.63f, 0), 0.075f, 0.035f, 20, 3);
  PNT(S, L_CHROME); mb_cyl_x(M_, v3(-0.125f, 0.63f, 0), 0.085f, 0.05f, 24, 3); mb_cyl_x(M_, v3(-0.09f, 0.63f, 0), 0.050f, 0.03f, 16, 3); mb_cyl_x(M_, v3(0.09f, 0.63f, 0), 0.022f, 0.34f, 14, 3); /* uchwyt i wałek */
  PNT(G, L_CARPAINT); rbx(0.26f, 0.50f, -0.075f, 0.39f, 0.69f, 0.075f, 0.022f); PNT(S, L_CHROME); mb_cyl_x(M_, v3(0.245f, 0.63f, 0), 0.020f, 0.06f, 12, 3); mb_cyl_x(M_, v3(0.425f, 0.63f, 0), 0.050f, 0.014f, 18, 3); /* konik */
  PNT(D, L_CARPAINT); rbx(0.02f, 0.50f, -0.16f, 0.16f, 0.545f, 0.10f, 0.010f); rbx(0.03f, 0.40f, -0.185f, 0.15f, 0.50f, -0.10f, 0.010f); PNT(G, L_CARPAINT); rbx(0.05f, 0.545f, -0.10f, 0.13f, 0.60f, -0.03f, 0.008f);
  PNT(S, L_CHROME); mb_cyl_z(M_, v3(0.09f, 0.45f, -0.20f), 0.042f, 0.014f, 18, 3); mb_beam(M_, v3(0.09f, 0.45f, -0.215f), v3(0.125f, 0.475f, -0.215f), 0.008f); mb_beam(M_, v3(0.09f, 0.60f, -0.06f), v3(0.14f, 0.65f, -0.09f), 0.007f); box(0.07f, 0.60f, -0.075f, 0.11f, 0.615f, 0.02f);
  PNT(0xFF8A2A1E, L_CARPAINT); sph(0.142f, 0.655f, -0.092f, 0.012f, 0.012f, 0.012f, 8); sph(-0.20f, 0.60f, -0.135f, 0.014f, 0.014f, 0.014f, 8); PNT(0xFFD8B050, L_BRASS); box(-0.33f, 0.62f, -0.134f, -0.25f, 0.67f, -0.130f);
  PNT(0xFF2A2420, L_LEATHER); box(-0.482f, 0.63f, -0.072f, -0.462f, 1.05f, -0.062f); box(-0.482f, 0.63f, 0.062f, -0.462f, 1.05f, 0.072f); /* pas napędowy ku wałowi pod sufitem */
}
static void m_tree(void) {
  PNT(0xFF4A3424, L_WOOD); P_.uvs = 3;
  cyl(0, 0, 0, 0.09f, 0.06f, 1.2f, 8, 0);
  cyl(0, 0.9f, 0, 0.04f, 0.02f, 0.5f, 6, 0);
  PNT(0xFF4E7A34, L_GRASS); P_.flags = VF_FOLIAGE; P_.uvs = 2;
  sph(0, 1.55f, 0, 0.6f, 0.45f, 0.6f, 9);
  sph(0.3f, 1.35f, 0.2f, 0.4f, 0.32f, 0.4f, 8);
  sph(-0.28f, 1.4f, -0.15f, 0.42f, 0.32f, 0.42f, 8);
  sph(0.05f, 1.9f, 0.1f, 0.38f, 0.3f, 0.38f, 8);
  PNT(0xFF3A3632, L_STONE);
  box(-0.3f, 0, -0.3f, 0.3f, 0.04f, 0.3f);
}
static void m_plant(void) {
  PNT(0xFF8A4A2A, L_WHITE);
  cyl(0, 0, 0, 0.1f, 0.13f, 0.2f, 10, 1);
  PNT(0xFF3E6A2A, L_GRASS); P_.flags = VF_FOLIAGE;
  for (int k = 0; k < 7; k++) {
    float a = k * 0.9f;
    sph(cosf(a) * 0.08f, 0.32f + (k % 3) * 0.06f, sinf(a) * 0.08f, 0.1f, 0.14f, 0.1f, 6);
  }
}
/* auto z lat 30. — elementy w kolorze 0xFFFFFF są przemalowywane (tint) */
static int car_static(const char *name, const char *wheel, float W, float wr, float xf, float xr);
static void m_car(void) { car_static("SEDAN_L", "KOLO_L", 0.42f, 0.17f, 0.62f, -0.62f); }
static void m_truck(void) { car_static("PICKUP_L", "KOLO2_L", 0.44f, 0.18f, 0.70f, -0.66f); }
static void m_chandelier(void) {
  PNT(0xFFC8A040, L_BRASS);
  cyl(0, -0.25f, 0, 0.008f, 0.008f, 0.25f, 6, 0);
  sph(0, -0.3f, 0, 0.06f, 0.05f, 0.06f, 8);
  for (int k = 0; k < 6; k++) {
    float a = k * 1.0472f;
    float x = cosf(a) * 0.2f, z = sinf(a) * 0.2f;
    PNT(0xFFC8A040, L_BRASS);
    mb_cyl_x(M_, v3(x * 0.5f, -0.32f, z * 0.5f), 0.01f, 0.01f, 4, 0);
    box(x * 0.2f - 0.005f, -0.33f, z * 0.2f - 0.005f, x + 0.005f, -0.32f, z + 0.005f);
    PNT(0xFFFFE8B0, L_WHITE); P_.emis = 1.0f;
    sph(x, -0.28f, z, 0.03f, 0.045f, 0.03f, 6);
  }
}
static void m_candle(void) {
  PNT(0xFFF0E8D8, L_WHITE);
  cyl(0, 0, 0, 0.02f, 0.02f, 0.12f, 8, 2);
  PNT(0xFFFFC870, L_WHITE); P_.emis = 1;
  sph(0, 0.14f, 0, 0.01f, 0.022f, 0.01f, 6);
}
static void m_mailbox(void) {
  PNT(0xFF1E3A6A, L_METAL);
  for (int s = -1; s <= 1; s += 2) box(s * 0.1f - 0.015f, 0, -0.1f, s * 0.1f + 0.015f, 0.18f, 0.1f);
  rbx(-0.14f, 0.18f, -0.13f, 0.14f, 0.48f, 0.13f, 0.02f);
  mb_cyl_x(M_, v3(0, 0.48f, 0), 0.13f, 0.28f, 12, 3);
  PNT(0xFFE8E2D4, L_WHITE);
  box(-0.08f, 0.32f, -0.135f, 0.08f, 0.36f, -0.13f);
}
static void m_phone(void) { meble_build(MD_PHONEBOOTH, M_); }
static void m_radio(void) { /* radio „katedralne”: łuk, tkanina głośnika z listwami, skala i gałki */
  PNT(0xFF9A5E30, L_WOOD); rbx(-0.12f, 0, -0.07f, 0.12f, 0.17f, 0.07f, 0.008f); mb_cyl_z(M_, v3(0, 0.17f, 0), 0.12f, 0.14f, 32, 3);
  PNT(0xFF6A3A1C, L_WOOD); rbx(-0.13f, 0, -0.08f, 0.13f, 0.018f, 0.08f, 0.005f);
  PNT(0xFFD8B070, L_CLOTH); P_.uvs = 6; mb_cyl_z(M_, v3(0, 0.18f, -0.071f), 0.090f, 0.004f, 28, 3); PNT(0xFF7A4420, L_WOOD); for (int k = -2; k <= 2; k++) { float x = k * 0.032f, h = sqrtf(0.0081f - x * x); box(x - 0.005f, 0.18f - h, -0.080f, x + 0.005f, 0.18f + h, -0.070f); }
  PNT(0xFFFFD890, L_WHITE); P_.emis = 0.55f; mb_cyl_z(M_, v3(0, 0.060f, -0.072f), 0.022f, 0.006f, 18, 3); PNT(0xFF22160E, L_CARPAINT); for (int k = -1; k <= 1; k += 2) mb_cyl_z(M_, v3(k * 0.06f, 0.055f, -0.077f), 0.011f, 0.014f, 14, 3);
}
static void m_gramophone(void) {
  PNT(0xFF7C4B2A, L_WOOD);
  rbx(-0.14f, 0, -0.14f, 0.14f, 0.1f, 0.14f, 0.01f);
  PNT(0xFF141414, L_WHITE);
  cyl(0, 0.1f, 0, 0.11f, 0.11f, 0.01f, 16, 3);
  PNT(0xFFC8A040, L_BRASS);
  cyl(0.08f, 0.1f, 0.08f, 0.012f, 0.012f, 0.15f, 6, 0);
  cyl(0.08f, 0.25f, 0.08f, 0.02f, 0.16f, 0.18f, 12, 0);
}
static void m_counter(void) {
  /* front z trzema płycinami (-z), cokół, gzyms i gruby blat; od strony sprzedawcy półka */
  PNT(0xFF6E4A30, L_WOOD); box(-0.5f, 0.05f, -0.17f, 0.5f, 0.50f, -0.145f); box(-0.5f, 0, -0.15f, -0.475f, 0.50f, 0.17f); box(0.475f, 0, -0.15f, 0.5f, 0.50f, 0.17f); box(-0.475f, 0.02f, -0.145f, 0.475f, 0.045f, 0.16f); box(-0.475f, 0.26f, -0.145f, 0.475f, 0.28f, 0.14f);
  PNT(0xFF3A2618, L_WOOD); box(-0.5f, 0, -0.155f, 0.5f, 0.05f, -0.13f);
  for (int k = 0; k < 3; k++) { float a = -0.485f + k * 0.3235f, b = a + 0.3235f; PNT(0xFF7E5638, L_WOOD); box(a, 0.05f, -0.185f, a + 0.035f, 0.50f, -0.17f); box(b - 0.035f, 0.05f, -0.185f, b, 0.50f, -0.17f); box(a + 0.035f, 0.05f, -0.185f, b - 0.035f, 0.10f, -0.17f); box(a + 0.035f, 0.44f, -0.185f, b - 0.035f, 0.50f, -0.17f); PNT(0xFF5E3E28, L_WOOD); rbx(a + 0.062f, 0.127f, -0.180f, b - 0.062f, 0.413f, -0.169f, 0.006f); }
  PNT(0xFF3E2A1C, L_WOOD); box(-0.5f, 0.50f, -0.195f, 0.5f, 0.52f, 0.18f); PNT(0xFF4A3222, L_WOOD); rbx(-0.505f, 0.52f, -0.215f, 0.505f, 0.56f, 0.205f, 0.008f);
}
static void m_safe(void) {
  PNT(0xFF2A2E34, L_METAL);
  rbx(-0.25f, 0, -0.22f, 0.25f, 0.6f, 0.22f, 0.03f);
  PNT(0xFFC8A040, L_BRASS);
  mb_cyl_z(M_, v3(0, 0.35f, -0.23f), 0.06f, 0.02f, 14, 3);
  box(0.12f, 0.25f, -0.235f, 0.16f, 0.4f, -0.22f);
}
static void m_ring(void) {
  PNT(0xFF8A1A1A, L_METAL);
  cyl(0, 0, 0, 0.04f, 0.04f, 0.8f, 8, 2);
  PNT(0xFFE8E2D4, L_CLOTH);
  for (int k = 0; k < 3; k++) {
    float y = 0.35f + k * 0.17f;
    box(0, y, -0.015f, 1.0f, y + 0.03f, 0.015f);
    box(-0.015f, y, 0, 0.015f, y + 0.03f, 1.0f);
  }
}
static void m_tank(void) { /* zbiornik na wodę: klepki ściągnięte obręczami, daszek z gontu, stalowe nogi z zastrzałami i drabinka */
  for (int k = 0; k < 18; k++) { /* klepki: każda w innym odcieniu, więc walec nie wygląda jak rura */
    static const uint32_t C[5] = {0xFFA48A6C, 0xFF94785C, 0xFFB09878, 0xFF8A7054, 0xFF9C8468}; float a = k * 0.34906585f, b = a + 0.34906585f; V3 p = v3(cosf(a) * 0.6f, 0.6f, sinf(a) * 0.6f), q = v3(cosf(b) * 0.6f, 0.6f, sinf(b) * 0.6f), P = v3(p.x * 0.965f, 1.5f, p.z * 0.965f), Q = v3(q.x * 0.965f, 1.5f, q.z * 0.965f);
    PNT(C[k * 7 % 5], L_PLANKS); mb_quad(M_, q, p, P, Q, 0, 0.05f + k % 6 * 0.15f, 0.9f, 0.17f + k % 6 * 0.15f); Vert *v = M_->v + M_->n - 6; for (int i = 0; i < 6; i++) { float t = v[i].uv[0]; v[i].uv[0] = (v[i].p[1] - 0.6f) * 0.9f; v[i].uv[1] = k % 6 * 0.15f + (t > 0.45f ? 0.12f : 0.0f); }
  }
  PNT(0xFF3A3836, L_PAINT); for (int i = 0; i < 5; i++) { float t = 0.05f + i * 0.2f, r = 0.603f - 0.021f * t; cyl(0, 0.6f + t * 0.88f, 0, r, r, 0.022f, 18, 0); }
  PNT(0xFFA89884, L_SHINGLE); P_.uvs = 1.2f; cyl(0, 1.49f, 0, 0.66f, 0.0f, 0.40f, 18, 1);
  PNT(0xFF6E5A46, L_PLANKS); box(-0.62f, 0.54f, -0.62f, 0.62f, 0.60f, 0.62f);
  PNT(0xFF3C3E40, L_PAINT);
  for (int i = 0; i < 4; i++) {
    float a = i * 1.5708f + 0.7854f, x = cosf(a) * 0.62f, z = sinf(a) * 0.62f, b = a + 1.5708f, u = cosf(b) * 0.62f, w = sinf(b) * 0.62f; box(x - 0.03f, 0, z - 0.03f, x + 0.03f, 0.55f, z + 0.03f);
    mb_beam(M_, v3(x, 0.04f, z), v3(u, 0.52f, w), 0.012f); mb_beam(M_, v3(u, 0.04f, w), v3(x, 0.52f, z), 0.012f);
  }
  for (int s = -1; s <= 1; s += 2) mb_beam(M_, v3(s * 0.09f, 0, 0.72f), v3(s * 0.09f, 1.54f, 0.64f), 0.010f);
  for (int i = 1; i < 11; i++) { float y = i * 0.14f; mb_beam(M_, v3(-0.09f, y, 0.72f - y * 0.052f), v3(0.09f, y, 0.72f - y * 0.052f), 0.008f); }
  mb_cyl(M_, v3(0, 0, 0), 0.045f, 0.045f, 0.56f, 7, 0);
}
static void m_ceillamp(void) {
  PNT(0xFF22252A, L_METAL);
  cyl(0, -0.3f, 0, 0.006f, 0.006f, 0.3f, 4, 0);
  PNT(0xFF2A6A4A, L_METAL);
  cyl(0, -0.38f, 0, 0.16f, 0.03f, 0.08f, 12, 2);
  PNT(0xFFFFE8B0, L_WHITE); P_.emis = 1.0f;
  sph(0, -0.39f, 0, 0.05f, 0.03f, 0.05f, 8);
}
static void m_sofa(void) {
  PNT(0xFF4A2418, L_LEATHER);
  rbx(-0.55f, 0.08f, -0.25f, 0.55f, 0.26f, 0.22f, 0.05f);
  rbx(-0.55f, 0.08f, 0.12f, 0.55f, 0.5f, 0.26f, 0.05f);
  rbx(-0.62f, 0.08f, -0.25f, -0.48f, 0.4f, 0.26f, 0.05f);
  rbx(0.48f, 0.08f, -0.25f, 0.62f, 0.4f, 0.26f, 0.05f);
  PNT(0xFF2A1A10, L_WOOD);
  for (int i = 0; i < 4; i++) box((i & 1) ? 0.5f : -0.56f, 0, (i & 2) ? 0.18f : -0.22f, (i & 1) ? 0.56f : -0.5f, 0.08f, (i & 2) ? 0.24f : -0.16f);
}
static void m_boat(void) {
  PNT(0xFF5A3A22, L_WOOD_LIGHT);
  rbx(-0.9f, -0.1f, -0.3f, 0.9f, 0.18f, 0.3f, 0.12f);
  PNT(0xFF2A1A10, L_WOOD);
  box(-0.3f, 0.12f, -0.28f, -0.2f, 0.2f, 0.28f);
  box(0.3f, 0.12f, -0.28f, 0.4f, 0.2f, 0.28f);
}

static void m_ledger(void) {
  PNT(0xFF4A1E14, L_LEATHER);
  rbx(-0.09f, 0, -0.065f, 0.09f, 0.03f, 0.065f, 0.006f);
  PNT(0xFFE8DCC0, L_WHITE);
  box(-0.085f, 0.004f, -0.06f, 0.088f, 0.026f, 0.06f);
  PNT(0xFFD8B460, L_BRASS);
  box(-0.02f, 0.03f, -0.04f, 0.02f, 0.032f, 0.04f);
}
static void m_photo(void) {
  PNT(0xFFC8A040, L_BRASS);
  rbx(-0.06f, 0, -0.012f, 0.06f, 0.14f, 0.012f, 0.004f);
  PNT(0xFFB0A898, L_NEWSPAPER);
  mb_quad(M_, v3(-0.05f, 0.012f, 0.013f), v3(0.05f, 0.012f, 0.013f), v3(0.05f, 0.128f, 0.013f), v3(-0.05f, 0.128f, 0.013f), 0.3f, 0.3f, 0.5f, 0.6f);
  PNT(0xFF3A2414, L_WOOD);
  box(-0.01f, 0, -0.06f, 0.01f, 0.08f, -0.012f);
}
static void m_money(void) {
  PNT(0xFF6A8A5A, L_NEWSPAPER);
  for (int k = 0; k < 3; k++) rbx(-0.06f + k * 0.03f, k * 0.022f, -0.03f, 0.06f + k * 0.03f, 0.02f + k * 0.022f, 0.03f, 0.003f);
  PNT(0xFFE8DCC0, L_WHITE);
  for (int k = 0; k < 3; k++) box(-0.012f + k * 0.03f, k * 0.022f, -0.031f, 0.012f + k * 0.03f, 0.021f + k * 0.022f, 0.031f);
}
static void m_bottle(void) {
  PNT(0xFF3A5A2A, L_WHITE);
  cyl(0, 0, 0, 0.035f, 0.035f, 0.12f, 10, 1);
  cyl(0, 0.12f, 0, 0.035f, 0.012f, 0.04f, 10, 0);
  cyl(0, 0.16f, 0, 0.012f, 0.012f, 0.05f, 6, 2);
  PNT(0xFFE8DCC0, L_NEWSPAPER);
  cyl(0, 0.03f, 0, 0.036f, 0.036f, 0.05f, 10, 0);
}
static void m_briefcase(void) {
  PNT(0xFF3A1E12, L_LEATHER);
  rbx(-0.13f, 0, -0.04f, 0.13f, 0.18f, 0.04f, 0.015f);
  PNT(0xFFD8B460, L_BRASS);
  box(-0.04f, 0.18f, -0.008f, 0.04f, 0.2f, 0.008f);
}
static void m_sconce(void) {
  PNT(0xFFC8A040, L_BRASS);
  rbx(-0.03f, -0.06f, 0, 0.03f, 0.06f, 0.02f, 0.006f);
  box(-0.006f, -0.01f, 0.0f, 0.006f, 0.01f, 0.08f);
  PNT(0xFFFFE0A0, L_WHITE); P_.emis = 1.0f;
  cyl(0, 0.0f, 0.08f, 0.035f, 0.05f, 0.08f, 8, 3);
}


/* ---- v2: lokale (jazz, kasyno, hala, bukmacher) */
static void m_upbass(void) {
  /* kontrabas (≈1,8 m) */
  PNT(0xFF6A3418, L_WOOD); P_.uvs = 0.5f;
  sph(0, 0.22f, 0, 0.14f, 0.16f, 0.07f, 12);
  sph(0, 0.42f, 0, 0.11f, 0.12f, 0.065f, 12);
  box(-0.09f, 0.3f, -0.06f, 0.09f, 0.34f, 0.06f);
  PNT(0xFF14100C, L_WOOD);
  box(-0.018f, 0.45f, 0.055f, 0.018f, 0.92f, 0.075f);
  sph(0, 0.94f, 0.06f, 0.025f, 0.035f, 0.025f, 8);
  box(-0.03f, 0.24f, 0.06f, 0.03f, 0.26f, 0.08f);
  PNT(0xFFD8D0C0, L_METAL);
  for (int i = -1; i <= 1; i += 2) box(i * 0.006f - 0.002f, 0.25f, 0.075f, i * 0.006f + 0.002f, 0.9f, 0.079f);
  PNT(0xFF22252A, L_METAL);
  cyl(0, 0.0f, 0, 0.008f, 0.008f, 0.08f, 6, 0);
}
static void m_drumkit(void) {
  PNT(0xFFE8E0D0, L_CLOTH);
  mb_cyl_z(M_, v3(0, 0.13f, 0), 0.13f, 0.12f, 16, 3);   /* bęben basowy */
  PNT(0xFF8A1A1E, L_METAL);
  mb_cyl_z(M_, v3(0, 0.13f, -0.065f), 0.135f, 0.01f, 16, 0);
  mb_cyl_z(M_, v3(0, 0.13f, 0.055f), 0.135f, 0.01f, 16, 0);
  PNT(0xFFE8E0D0, L_CLOTH);
  cyl(-0.18f, 0.28f, 0.1f, 0.07f, 0.07f, 0.05f, 12, 3);  /* werbel */
  cyl(0.12f, 0.3f, 0.05f, 0.06f, 0.06f, 0.06f, 12, 3);   /* tom */
  PNT(0xFF22252A, L_METAL);
  cyl(-0.18f, 0, 0.1f, 0.006f, 0.006f, 0.28f, 6, 0);
  cyl(-0.3f, 0, 0.0f, 0.006f, 0.006f, 0.44f, 6, 0);
  cyl(0.28f, 0, -0.05f, 0.006f, 0.006f, 0.55f, 6, 0);
  PNT(0xFFD8A840, L_BRASS);
  cyl(-0.3f, 0.44f, 0.0f, 0.09f, 0.09f, 0.008f, 14, 3);  /* hi-hat */
  cyl(-0.3f, 0.455f, 0.0f, 0.09f, 0.09f, 0.008f, 14, 3);
  cyl(0.28f, 0.55f, -0.05f, 0.13f, 0.02f, 0.02f, 16, 1);  /* ride */
  PNT(0xFF3A2A1E, L_LEATHER);
  cyl(0, 0, 0.32f, 0.07f, 0.07f, 0.22f, 10, 3);          /* stołek */
}
static void m_mic(void) {
  PNT(0xFF22252A, L_METAL);
  cyl(0, 0, 0, 0.08f, 0.08f, 0.012f, 12, 3);
  cyl(0, 0.012f, 0, 0.007f, 0.007f, 0.72f, 6, 0);
  PNT(0xFFE0E0E8, L_METAL);
  sph(0, 0.76f, 0, 0.03f, 0.045f, 0.022f, 10);
  PNT(0xFF22252A, L_METAL);
  box(-0.035f, 0.73f, -0.004f, 0.035f, 0.745f, 0.004f);
}
static void m_boxring(void) {
  /* ring 3x3 kafle, środek w (0,0) */
  float R = 1.42f;
  PNT(0xFFDCD4C2, L_CLOTH); P_.uvs = 2.0f;
  box(-R, 0, -R, R, 0.03f, R);
  PNT(0xFF2A3A6A, L_CLOTH);
  box(-R - 0.05f, 0, -R - 0.05f, R + 0.05f, 0.025f, -R);
  box(-R - 0.05f, 0, R, R + 0.05f, 0.025f, R + 0.05f);
  box(-R - 0.05f, 0, -R, -R, 0.025f, R);
  box(R, 0, -R, R + 0.05f, 0.025f, R);
  for (int i = 0; i < 4; i++) {
    float x = (i & 1) ? R : -R, z = (i & 2) ? R : -R;
    PNT(i == 0 ? 0xFFA81E1E : i == 3 ? 0xFF1E3AA8 : 0xFFE8E8E8, L_METAL);
    cyl(x, 0, z, 0.035f, 0.035f, 0.72f, 8, 2);
  }
  PNT(0xFFE8E2D4, L_CLOTH);
  for (int k = 0; k < 3; k++) {
    float y = 0.3f + k * 0.17f, t = 0.013f;
    box(-R, y, -R - t, R, y + 0.025f, -R + t);
    box(-R, y, R - t, R, y + 0.025f, R + t);
    box(-R - t, y, -R, -R + t, y + 0.025f, R);
    box(R - t, y, -R, R + t, y + 0.025f, R);
  }
}
static void m_roulette(void) {
  PNT(0xFF3A2414, L_WOOD);
  rbx(-0.55f, 0, -0.32f, 0.55f, 0.36f, 0.32f, 0.03f);
  PNT(0xFF1E5A2E, L_CLOTH); P_.uvs = 1.0f;
  box(-0.52f, 0.36f, -0.29f, 0.52f, 0.375f, 0.29f);
  PNT(0xFFE8E0C8, L_WHITE);
  for (int i = 0; i < 6; i++) box(-0.1f + i * 0.1f, 0.375f, -0.2f, -0.095f + i * 0.1f, 0.378f, 0.2f);
  PNT(0xFF4A2A14, L_WOOD);
  cyl(-0.36f, 0.375f, 0, 0.17f, 0.15f, 0.05f, 20, 3);
  PNT(0xFF8A1A1A, L_CLOTH);
  cyl(-0.36f, 0.42f, 0, 0.12f, 0.12f, 0.005f, 18, 3);
  PNT(0xFFD8A840, L_BRASS);
  cyl(-0.36f, 0.425f, 0, 0.012f, 0.008f, 0.06f, 8, 1);
  /* żetony */
  for (int i = 0; i < 5; i++) {
    PNT(i & 1 ? 0xFFE8E8E8 : 0xFFB82020, L_WHITE);
    cyl(0.1f + i * 0.07f, 0.378f, 0.1f - (i % 2) * 0.15f, 0.018f, 0.018f, 0.01f + (i % 3) * 0.012f, 10, 1);
  }
}
static void m_chalkboard(void) {
  PNT(0xFF3A2414, L_WOOD);
  box(-0.6f, 0.3f, -0.03f, 0.6f, 1.15f, 0.03f);
  PNT(0xFF1C2620, L_CONCRETE); P_.uvs = 0.5f;
  box(-0.56f, 0.34f, 0.03f, 0.56f, 1.11f, 0.035f);
  PNT(0xFFE8E8E0, L_WHITE); P_.emis = 0.15f;
  for (int r = 0; r < 7; r++) {
    float y = 1.02f - r * 0.1f;
    box(-0.5f, y, 0.036f, -0.5f + 0.2f + (r * 37 % 5) * 0.04f, y + 0.015f, 0.04f);
    box(-0.12f, y, 0.036f, -0.02f + (r * 13 % 3) * 0.03f, y + 0.015f, 0.04f);
    box(0.2f, y, 0.036f, 0.3f + (r * 7 % 4) * 0.04f, y + 0.015f, 0.04f);
  }
  box(-0.56f, 0.55f, 0.036f, 0.56f, 0.56f, 0.04f);
}
#ifndef PI_F
#define PI_F 3.14159265f
#endif
static void m_clock(void) { /* stojący zegar z pracowni Vitale: wskazówki na 3:33 */
  PNT(0xFF7C4B2A, L_WOOD);
  rbx(-0.2f, 0, -0.12f, 0.2f, 0.16f, 0.12f, 0.02f); rbx(-0.15f, 0.16f, -0.09f, 0.15f, 0.86f, 0.09f, 0.015f); rbx(-0.2f, 0.86f, -0.12f, 0.2f, 1.24f, 0.12f, 0.02f);
  rbx(-0.23f, 1.24f, -0.14f, 0.23f, 1.28f, 0.14f, 0.01f); rbx(-0.1f, 1.28f, -0.1f, 0.1f, 1.36f, 0.1f, 0.03f);
  PNT(0xFF161014, L_WOOD); box(-0.1f, 0.24f, 0.09f, 0.1f, 0.8f, 0.094f);
  PNT(0xFFC8A040, L_BRASS);
  box(-0.005f, 0.36f, 0.095f, 0.005f, 0.78f, 0.098f); mb_cyl_z(M_, v3(0, 0.36f, 0.095f), 0.05f, 0.012f, 16, 3);
  mb_cyl_z(M_, v3(0, 1.05f, 0.12f), 0.155f, 0.014f, 24, 3);
  PNT(0xFFF2E8D0, L_WHITE); P_.emis = 0.12f; mb_cyl_z(M_, v3(0, 1.05f, 0.13f), 0.135f, 0.01f, 24, 3);
  PNT(0xFF1A1412, L_METAL);
  for (int k = 0; k < 12; k++) { float a = k * PI_F / 6, x = sinf(a) * 0.115f, y = 1.05f + cosf(a) * 0.115f; box(x - 0.006f, y - 0.006f, 0.14f, x + 0.006f, y + 0.006f, 0.143f); }
  for (int h = 0; h < 2; h++) { /* 3:33 */
    float a = h ? 33 / 60.0f * 2 * PI_F : (3 + 33 / 60.0f) / 12 * 2 * PI_F, l = h ? 0.105f : 0.07f;
    for (int k = 0; k < 8; k++) { float t = l * k / 7, x = sinf(a) * t, y = 1.05f + cosf(a) * t; box(x - 0.006f, y - 0.006f, 0.143f, x + 0.006f, y + 0.006f, 0.146f); }
  }
}
static void m_lockers(void) { /* skrytki dworcowe z numerami */
  PNT(0xFF3E4A44, L_PAINT); rbx(-0.5f, 0, -0.2f, 0.5f, 1.15f, 0.2f, 0.01f);
  for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) {
    float x = -0.48f + c * 0.242f, y = 0.06f + r * 0.36f;
    PNT((r * 4 + c) % 5 == 2 ? 0xFF5A6A60 : 0xFF50605A, L_PAINT); box(x, y, -0.212f, x + 0.23f, y + 0.34f, -0.2f);
    PNT(0xFFC8A040, L_BRASS); box(x + 0.09f, y + 0.25f, -0.216f, x + 0.15f, y + 0.29f, -0.212f); mb_cyl_z(M_, v3(x + 0.19f, y + 0.15f, -0.214f), 0.014f, 0.012f, 8, 3);
  }
}
static void m_sax(void) {
  /* saksofon na stojaku */
  PNT(0xFF22252A, L_METAL);
  cyl(0, 0, 0, 0.06f, 0.06f, 0.01f, 8, 3);
  cyl(0, 0, 0, 0.006f, 0.006f, 0.2f, 6, 0);
  PNT(0xFFD8A840, L_BRASS);
  cyl(0, 0.12f, 0, 0.035f, 0.05f, 0.08f, 10, 1);
  cyl(0, 0.2f, 0.0f, 0.02f, 0.03f, 0.28f, 8, 0);
  mb_cyl_z(M_, v3(0, 0.12f, 0.04f), 0.03f, 0.08f, 8, 0);
  cyl(0, 0.48f, 0.0f, 0.012f, 0.02f, 0.06f, 8, 0);
}

int objmodel_find(const char *n) {
  static const struct { const char *name; int md; } T[] = {
    {"ledger", MD_LEDGER}, {"papers", MD_PHOTO}, {"photo", MD_PHOTO}, {"money", MD_MONEY}, {"bottle", MD_BOTTLE},
    {"briefcase", MD_BRIEFCASE}, {"safe", MD_SAFE}, {"radio", MD_RADIO}, {"phone", MD_PHONE}, {"crate", MD_CRATE},
    {"gramophone", MD_GRAMOPHONE}, {"note", MD_LEDGER}, {"upbass", MD_UPBASS}, {"drums", MD_DRUMKIT}, {"mic", MD_MIC},
    {"boxring", MD_BOXRING}, {"roulette", MD_ROULETTE}, {"chalkboard", MD_CHALKBOARD}, {"sax", MD_SAX}, {"chair", MD_CHAIR}, {"table", MD_TABLE}, {"clock", MD_CLOCK}, {"lockers", MD_LOCKERS}};
  for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(T[i].name, n)) return T[i].md;
  return -1;
}

/* ---------------------------------------------------------------- modele ze skanów: assets/props/modele.bin (tools/props/bake.py)
 * Układ: 'MOD1', trójkąty; na model: nazwa[16], warstwa, flagi (1 = liście z alfą), nv, ni, pozycje i16/8192, normalne i8, uv u16, świecenie u8, indeksy u16. */
typedef struct { const char *file; int base; unsigned char *d; int n, open; } Baked;
static Baked BK[3] = {{"modele.bin", L_PROP0, 0, 0, 0}, {"bron.bin", L_GUN0, 0, 0, 0}, {"dlonie.bin", L_HAND, 0, 0, 0}};
static uint32_t le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void baked_open(Baked *k) {
  int len = 0; const unsigned char *d = kx_asset(k->file, &len);
  k->open = 1;
  k->d = d && len > 4 ? kx_inflate(d + 4, len - 4, (int)le32(d) + 64, &k->n) : NULL;
  if (k->d && (k->n != (int)le32(d) || memcmp(k->d, "MOD1", 4))) { kx_jpg_free(k->d); k->d = NULL; }
}
int prop_layer(int li) { const int n = L_PROP_LAST - L_PROP0 + 1; return li < n ? L_PROP0 + li : L_MEB0 + li - n; }
int prop_layer_flags(int L) {
  const int n = L_PROP_LAST - L_PROP0 + 1; static int fl[(L_PROP_LAST - L_PROP0 + 1) + (L_MEB_LAST - L_MEB0 + 1)], got; int k = L >= L_PROP0 && L <= L_PROP_LAST ? L - L_PROP0 : L >= L_MEB0 && L <= L_MEB_LAST ? L - L_MEB0 + n : -1; if (k < 0) return -1;
  if (!got) { got = 1; Baked *b = &BK[0]; if (!b->open) baked_open(b);
    if (b->d) for (const unsigned char *p = b->d + 8, *end = b->d + b->n; p + 32 <= end;) { int li = (int)le32(p + 16), f = (int)le32(p + 20), nv = (int)le32(p + 24), ni = (int)le32(p + 28); if (nv < 0 || ni < 0) break; if (li >= 0 && li < (int)(sizeof fl / sizeof fl[0])) fl[li] |= f; p += 32 + (f & 16 ? 8 : 0) + (size_t)nv * 14 + (f & 8 ? (size_t)nv * 7 : 0) + (size_t)ni * 2; } }
  return fl[k];
}
/* flagi modelu: 1 = liście z alfą (widać z obu stron), 4 = zapisana połowa, druga to odbicie w osi x, 32 = to samo w osi z, 16 = siatka barwiona (VB_DYE, za nagłówkiem domyślne barwy części A i B), 2 = ósmy kanał to cień własny, nie świecenie, 8 = cztery kości na wierzchołek i wagi trzech ostatnich (trzecia i czwarta trafiają do *s4, do zwolnienia) */
static int baked_model(Baked *k, const char *name, MB *out, uint8_t **s4) {
  int found = 0;
  if (!k->open) baked_open(k);
  if (!k->d) return 0;
  for (const unsigned char *p = k->d + 8, *end = k->d + k->n; p + 32 <= end;) {
    int layer = (int)le32(p + 16), fl = (int)le32(p + 20), nv = (int)le32(p + 24), ni = (int)le32(p + 28);
    const unsigned char *D = p + 32, *P = D + (fl & 16 ? 8 : 0), *N = P + nv * 6, *T = N + nv * 3, *E = T + nv * 4, *B = E + nv, *I = B + (fl & 8 ? nv * 7 : 0), *nx = I + ni * 2;
    if (nv < 0 || ni < 0 || nx > end) return found;
    if (strncmp((const char *)p, name, 16)) { p = nx; continue; }
    int flat = layer >= 254; uint32_t fc = layer == 254 ? 0xFF2C2E33 : 0xFF5E3820; /* uproszczona broń: jednolity metal albo drewno */
    int n0 = out->n;
    for (int side = 0; side < (fl & 1 ? 2 : 1); side++) {
      uint8_t *s = NULL; if (s4 && fl & 8) s = *s4 = (uint8_t *)realloc(*s4, (size_t)(out->n + ni) * 4), s += out->n * 4;
      Vert *v = mb_push(out, ni);
      for (int m = 0; m < ni; m++) {
        int o = side ? m - m % 3 + 2 - m % 3 : m, i = I[o * 2] | I[o * 2 + 1] << 8; Vert *q = &v[m];
        memset(q, 0, sizeof *q);
        for (int c = 0; c < 3; c++) { q->p[c] = (int16_t)(P[i * 6 + c * 2] | P[i * 6 + c * 2 + 1] << 8) / 8192.0f; q->n[c] = (int8_t)N[i * 3 + c] / 127.0f * (side ? -1 : 1); }
        for (int c = 0; c < 2; c++) q->uv[c] = (T[i * 4 + c * 2] | T[i * 4 + c * 2 + 1] << 8) / 65535.0f;
        q->uv[2] = (float)(flat ? (layer == 254 ? L_METAL : L_WOOD) : k->base == L_PROP0 ? prop_layer(layer) : k->base + layer);
        for (int c = 0; c < 3; c++) q->c[c] = flat ? (uint8_t)(fc >> (16 - 8 * c)) : fl & 2 ? E[i] : 255;
        q->c[3] = fl & 2 ? 0 : E[i]; q->flags = fl & 1 ? VF_ALPHATEST : 0;
        if (fl & 16) q->bone = VB_DYE;
        if (fl & 8) { q->bone = B[i]; q->bone2 = B[nv + i]; q->w2 = B[nv * 4 + i]; if (s) { s[m * 4] = B[nv * 2 + i]; s[m * 4 + 1] = B[nv * 3 + i]; s[m * 4 + 2] = B[nv * 5 + i]; s[m * 4 + 3] = B[nv * 6 + i]; } }
      }
    }
    if (fl & 16) vert_dye(out->v + n0, out->n - n0, (uint32_t)D[0] << 16 | D[1] << 8 | D[2], (uint32_t)D[4] << 16 | D[5] << 8 | D[6]);
    for (int ax = 0; ax < 3; ax += 2) if (fl & (ax ? 32 : 4)) { /* druga połowa: odbicie, trójkąty nawinięte odwrotnie */
      int n = out->n - n0; Vert *v = mb_push(out, n), *s = out->v + n0; for (int m = 0; m < n; m++) { v[m] = s[m - m % 3 + 2 - m % 3]; v[m].p[ax] = -v[m].p[ax]; v[m].n[ax] = -v[m].n[ax]; }
    }
    found = 1; p = nx; /* część może mieć kilka materiałów pod tą samą nazwą */
  }
  return found;
}
static int scan_model(const char *name, MB *out) { return baked_model(&BK[0], name, out, NULL); }
int weapon_part(const char *name, MB *out) { return baked_model(&BK[1], name, out, NULL); }
int hand_part(MB *out, uint8_t **skin4) { return baked_model(&BK[2], "DLON", out, skin4); } /* dłoń z widoku oczu: 33 kości, cztery na wierzchołek */
/* Karoserie (tools/props/auta.py): jedna siatka na model, barwę i materiał części nadaje tabela.
 * part: 1 = sam lakier (biały, barwa z r_draw), 2 = reszta bez szyb, 4 = szyby (r_draw_glass); 3 = lakier w kolorze paint i reszta. */
static unsigned char *carB; static int carBn;
int car_part(const char *name, int part, uint32_t paint, unsigned mask, MB *out) {
  typedef struct { uint32_t col; int layer; float emis; } Mt;
  static const Mt SD[16] = { /* kokpity D_*: kolejność jak na początku tools/props/kokpit.py */
    {0xFFFFFFFF, L_CARPAINT, 0}, {0xFF131315, L_CARPAINT, 0}, {0xFFE8ECF2, L_CHROME, 0}, {0xFF141A20, L_CARPAINT, 0}, {0xFF232221, L_WHITE, 0}, {0xFF0C0C0C, L_WHITE, 0}, {0xFFFFFFFF, L_LEATHER, 0}, {0xFFE6D9B8, L_CARPAINT, 0},
    {0xFF43200F, L_CARPAINT, 0}, {0xFFD8B8A0, L_WOOD, 0}, {0xFFFFFFFF, L_ENGTURN, 0}, {0xFFC8A050, L_BRASS, 0}, {0xFFFFF2DC, L_WHITE, 0.04f}, {0xFF9A1410, L_CARPAINT, 0}, {0xFFA89878, L_CLOTH, 0}, {0xFFE8DCB8, L_WHITE, 0}};
  static const Mt SC[32] = {
    {0xFFFFFFFF, L_CARPAINT, 0}, {0xFF121214, L_CARPAINT, 0}, {0xFFE8ECF2, L_CHROME, 0}, {0xFF141A20, L_CARPAINT, 0}, {0xFF262523, L_WHITE, 0}, {0xFF121212, L_WHITE, 0}, {0xFFFFFFFF, L_LEATHER, 0},
    {0xFFFFF6DC, L_CARPAINT, 0.03f}, {0xFF9A1210, L_CARPAINT, 0.03f}, {0xFFFFFFFF, L_WOOD_LIGHT, 0}, {0xFFE6E0D0, L_CARPAINT, 0}, {0xFF26262A, L_CLOTH, 0}, {0xFFF0C468, L_CARPAINT, 0.10f}, {0xFFB01410, L_CARPAINT, 0.05f}, {0xFFA89878, L_CLOTH, 0}, {0xFFE8DCB8, L_WHITE, 0.03f},
    [16 + 1] = {0xFF1E1D1C, L_METAL, 0}, {0xFFE8ECF2, L_CHROME, 0}, {0xFF242424, L_METAL, 0}, {0xFF1C1B1A, L_WHITE, 0}, {0xFFC09A4C, L_BRASS, 0}, {0xFFB8BABC, L_METAL, 0}, {0xFF8E2418, L_CLOTH, 0},
    {0xFF7A5038, L_METAL, 0}, {0xFF2A2521, L_WHITE, 0}, {0xFF565A5C, L_METAL, 0}, {0xFF3E5348, L_CARPAINT, 0}};
  int dash = name[0] == 'D' && name[1] == '_'; Mt SL[32]; memcpy(SL, dash ? SD : SC, dash ? sizeof SD : sizeof SC);
  static const struct { const char *n; Mt skin, lining, wood; int allWood; } OB[] = OBICIA_DATA; /* obicia, podsufitka i drewno tego modelu (tools/props/wnetrza.py) */
  { const char *q = dash ? name + 2 : name; int ln = (int)strlen(q); if (ln > 2 && !strcmp(q + ln - 2, "_L")) ln -= 2; for (unsigned i = 0; i < sizeof OB / sizeof OB[0]; i++) if ((int)strlen(OB[i].n) == ln && !memcmp(OB[i].n, q, ln)) { SL[6] = OB[i].skin; SL[14] = OB[i].lining; if (dash || OB[i].allWood) SL[9] = OB[i].wood; } }
  if (!carB) {
    int len = 0; const unsigned char *d = kx_asset("auta.bin", &len);
    carB = d && len > 4 ? kx_inflate(d + 4, len - 4, (int)le32(d) + 64, &carBn) : NULL;
    if (!carB || carBn != (int)le32(d) || memcmp(carB, "AUT1", 4)) return 0;
  }
  for (const unsigned char *p = carB + 8, *end = carB + carBn; p + 32 <= end;) {
    int nv = (int)le32(p + 24), ni = (int)le32(p + 28);
    const unsigned char *P = p + 32, *N = P + nv * 6, *A = N + nv * 3, *M = A + nv, *I = M + nv, *nx = I + ni * 2;
    if (nv < 0 || ni < 0 || nx > end) return 0;
    if (strncmp((const char *)p, name, 16)) { p = nx; continue; }
    for (int k = 0; k < ni; k += 3) {
      int s = M[I[k * 2] | I[k * 2 + 1] << 8], pn = s >> 4; s &= 15; if (!(mask >> pn & 1) || !(part & (pn == CP_ENGINE ? 2 : s == 0 ? 1 : s == 3 ? 4 : 2))) continue;
      if (pn == CP_ENGINE && !dash) s += 16;
      Vert *v = mb_push(out, 3); uint32_t c = s == 0 ? paint : SL[s].col;
      int ax = 0; { float n[3] = {0}; for (int j = 0; j < 3; j++) { int i = I[(k + j) * 2] | I[(k + j) * 2 + 1] << 8; for (int e = 0; e < 3; e++) n[e] += (int8_t)N[i * 3 + e]; } for (int e = 1; e < 3; e++) if (fabsf(n[e]) > fabsf(n[ax])) ax = e; }
      for (int j = 0; j < 3; j++) {
        int i = I[(k + j) * 2] | I[(k + j) * 2 + 1] << 8; Vert *q = &v[j]; memset(q, 0, sizeof *q);
        for (int e = 0; e < 3; e++) { q->p[e] = (int16_t)(P[i * 6 + e * 2] | P[i * 6 + e * 2 + 1] << 8) / 8192.0f; q->n[e] = (int8_t)N[i * 3 + e] / 127.0f; }
        float ao = sqrtf(A[i] / 255.0f); ao = 0.12f + 0.88f * ao;
        if (SL[s].layer == L_CHROME) { q->uv[0] = 0.1f; q->uv[1] = 0.02f; } else { float us = s == 14 ? 15.0f : SL[s].layer == L_ENGTURN ? 9.0f : dash && SL[s].layer == L_WOOD ? 4.0f : SL[s].layer == L_CLOTH ? 6.0f : SL[s].layer == L_LEATHER || SL[s].layer == L_LEATHER_PALE ? 3.6f : SL[s].layer == L_TWEED || SL[s].layer == L_HERRINGBONE ? 5.0f : SL[s].layer == L_LINEN ? 9.0f : 3.0f; q->uv[0] = q->p[ax == 0 ? 2 : 0] * us; q->uv[1] = q->p[ax == 1 ? 2 : 1] * us; }
        q->uv[2] = (float)SL[s].layer; for (int e = 0; e < 3; e++) q->c[e] = (uint8_t)(((c >> (16 - 8 * e)) & 255) * ao); q->c[3] = (uint8_t)(SL[s].emis * 255);
      }
    }
    return 1;
  }
  return 0;
}
/* Pola materiału 10 (jasne płytki) to tablice rejestracyjne z przodu i z tyłu oraz szyldy na burtach: dostają wycinek warstwy L_LIVERY. */
void car_signs(const char *name, int kind, int variant, MB *out) {
  int van = kind == 1, box = kind == 2, tank = kind == 3;
  if (!carB) { MB t; mb_init(&t); car_part(name, 2, 0, CP_CLOSED, &t); mb_free(&t); }
  if (!carB) return;
  for (const unsigned char *p = carB + 8, *end = carB + carBn; p + 32 <= end;) {
    int nv = (int)le32(p + 24), ni = (int)le32(p + 28);
    const unsigned char *P = p + 32, *N = P + nv * 6, *A = N + nv * 3, *M = A + nv, *I = M + nv, *nx = I + ni * 2;
    if (nx > end) return;
    if (strncmp((const char *)p, name, 16)) { p = nx; continue; }
    float bb[4][4]; for (int g = 0; g < 4; g++) { bb[g][0] = bb[g][1] = 1e9f; bb[g][2] = bb[g][3] = -1e9f; }
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < ni; k += 3) {
      int id[3]; float n[3] = {0}, q[3][3];
      for (int j = 0; j < 3; j++) { id[j] = I[(k + j) * 2] | I[(k + j) * 2 + 1] << 8; for (int e = 0; e < 3; e++) { n[e] += (int8_t)N[id[j] * 3 + e]; q[j][e] = (int16_t)(P[id[j] * 6 + e * 2] | P[id[j] * 6 + e * 2 + 1] << 8) / 8192.0f; } }
      if ((M[id[0]] & 15) != 10) continue;
      int ex = fabsf(n[0]) > fabsf(n[2]) && fabsf(n[0]) > fabsf(n[1]), g = ex ? (n[0] < 0) : 2 + (n[2] < 0);
      if (!ex && (!(van || box || tank) || fabsf(n[2]) < fabsf(n[1]) || fabsf(q[0][2]) < 0.2f)) continue;
      if (ex && (n[0] * q[0][0] < 0 || fabsf(q[0][2]) > 0.2f)) continue; /* tylko wierzch tablicy, bez jej grzbietu */
      if (!pass) { for (int j = 0; j < 3; j++) { float u = q[j][ex ? 2 : 0], v = q[j][1]; bb[g][0] = fminf(bb[g][0], u); bb[g][1] = fminf(bb[g][1], v); bb[g][2] = fmaxf(bb[g][2], u); bb[g][3] = fmaxf(bb[g][3], v); } continue; }
      float r[4]; /* wycinek: u0 v0 u1 v1 */
      if (ex) { r[0] = (variant & 1) * 0.25f; r[1] = (424 + (variant >> 1) * 44) / 512.0f; r[2] = r[0] + 0.25f; r[3] = r[1] + 44 / 512.0f; }
      else if (tank) { r[0] = 0; r[1] = (336 + (variant & 1) * 44) / 512.0f; r[2] = 1; r[3] = r[1] + 44 / 512.0f; }
      else { int c = variant + (box ? 4 : 0); r[0] = (c & 1) * 0.5f; r[1] = (c >> 1) * 84 / 512.0f; r[2] = r[0] + 0.5f; r[3] = r[1] + 84 / 512.0f; }
      Vert *o = mb_push(out, 3);
      for (int j = 0; j < 3; j++) {
        Vert *w = &o[j]; memset(w, 0, sizeof *w); float ao = 0.12f + 0.88f * sqrtf(A[id[j]] / 255.0f);
        for (int e = 0; e < 3; e++) { w->p[e] = q[j][e]; w->n[e] = (int8_t)N[id[j] * 3 + e] / 127.0f; w->c[e] = (uint8_t)(fminf(1, ao) * 235); }
        w->p[ex ? 0 : 2] += (n[ex ? 0 : 2] > 0 ? 1 : -1) * 0.0012f;
        float u = (q[j][ex ? 2 : 0] - bb[g][0]) / fmaxf(bb[g][2] - bb[g][0], 1e-4f), v = (q[j][1] - bb[g][1]) / fmaxf(bb[g][3] - bb[g][1], 1e-4f);
        if (g == 0 || g == 3) u = 1 - u; /* czytane od lewej z każdej strony */
        w->uv[0] = r[0] + (r[2] - r[0]) * fminf(fmaxf(u, 0.004f), 0.996f); w->uv[1] = r[1] + (r[3] - r[1]) * fminf(fmaxf(1 - v, 0.01f), 0.99f); w->uv[2] = L_LIVERY;
      }
    }
    return;
  }
}
/* całe auto stojące (wystawy, place budowy): karoseria i cztery koła */
static int car_static(const char *name, const char *wheel, float W, float wr, float xf, float xr) {
  if (!car_part(name, 3, 0xFFFFFFFF, CP_CLOSED, M_)) return 0;
  MB w; mb_init(&w); car_part(wheel, 3, 0, CP_ALL, &w);
  for (int i = 0; i < 4; i++) mb_append_tf(M_, &w, m4_mul(m4_translate(i & 1 ? xf : xr, wr, i & 2 ? W - 0.04f : 0.04f - W), m4_mul(m4_rotz(i * 0.7f), m4_scale(wr / 0.17f, wr / 0.17f, 1))));
  mb_free(&w); return 1;
}
static const char *const SCAN_OF[MD_COUNT] = {
  [MD_CHAIR] = "CHAIR", [MD_STOOL] = "STOOL", [MD_TABLE] = "TABLE", [MD_ARMCHAIR] = "ARMCHAIR", [MD_COUCH] = "COUCH", [MD_SOFA] = "SOFA", [MD_BED] = "BED",
  [MD_DRESSER] = "DRESSER", [MD_WARDROBE] = "WARDROBE", [MD_BARREL] = "BARREL", [MD_CHANDELIER] = "CHANDELIER", [MD_CEILLAMP] = "CEILLAMP",
  [MD_PLANT] = "PLANT", [MD_HYDRANT] = "HYDRANT", [MD_TRASH] = "TRASH",
#define X(n) [MD_##n] = #n,
  MEBLE_SKANY(X)
#undef X
};
int model_debug_find(const char *n) { for (int i = 0; i < MD_COUNT; i++) if (SCAN_OF[i] && !strcmp(SCAN_OF[i], n)) return i; return -1; }
/* barwy wyjściowe mebli barwionych (część A i B): mieszkania dobierają własne, a te widać tam, gdzie nikt nie wybiera */
static const struct { short md; uint32_t a, b; } DYE0[] = {{MD_CHAIR, 0xFF7E5234, 0}, {MD_STOOL, 0xFF6E2A22, 0xFFA8856A}, {MD_ARMCHAIR, 0xFF7A3630, 0xFF5E3E28}, {MD_COUCH, 0xFF5E7058, 0xFF5E3E28}, {MD_SOFA, 0xFF6E3C26, 0xFF4A3020}, {MD_BED, 0xFF6A452C, 0}, {MD_DRESSER, 0xFF75492D, 0}, {MD_WARDROBE, 0xFF75492D, 0}, {MD_FRYZJER, 0xFF3A2A26, 0xFFE2DCCE}};
void models_build(void) {
  void (*fn[MD_COUNT])(void) = {
    m_lamp, m_hydrant, m_trash, m_bench, m_newsstand, m_table, m_chair, m_bar, m_stool, m_shelf,
    m_piano, m_desk, m_bookcase, m_fireplace, m_crate, m_crates, m_barrel, m_vat, m_pew, m_altar,
    m_bed, m_fence, m_bars, m_machine, m_tree, m_plant, m_car, m_truck, m_chandelier, m_candle,
    m_mailbox, m_phone, m_radio, m_gramophone, m_counter, m_safe, m_ring, m_tank, m_ceillamp,
    m_sofa, m_boat, m_ledger, m_photo, m_money, m_bottle, m_briefcase, m_sconce,
    m_upbass, m_drumkit, m_mic, m_boxring, m_roulette, m_chalkboard, m_sax, m_clock, m_lockers};
  mb_layer_grain(L_WOOD); mb_layer_grain(L_WOOD_LIGHT);
  for (int i = 0; i < MD_COUNT; i++) {
    mb_init(&MODEL_MB[i]);
    M_ = &MODEL_MB[i];
    mb_paint(0xFFFFFFFF, L_WHITE);
    if (SCAN_OF[i] && scan_model(SCAN_OF[i], M_)) { for (unsigned k = 0; k < sizeof DYE0 / sizeof DYE0[0]; k++) if (DYE0[k].md == i) vert_dye(M_->v, M_->n, DYE0[k].a, DYE0[k].b); } else if (fn[i]) fn[i](); else if (i >= MD_COFFEETABLE) meble_build(i, M_); else furniture_build(i, M_);
    if (i == MD_ZEGAR_ST) meble_tarcza(M_, 0.885f, -0.062f, 0.084f); /* skan nie ma tarczy */
    if (i >= MD_POSC_S && i <= MD_POSC_P) for (int k = 0; k < M_->n; k++) { float *p = M_->v[k].p; if (p[1] < 0.36f) p[2] = p[2] > 0.525f ? 0.525f : p[2] < -0.53f ? -0.53f : p[2]; } /* zwis pościeli chowa się za szczytami łóżka */
    if (i == MD_WARDROBE || i == MD_DRESSER) { /* ciemne wnętrze: przez szpary skanu nie widać ściany */
      float a[3] = {9, 9, 9}, b[3] = {-9, -9, -9}; for (int k = 0; k < M_->n; k++) for (int c = 0; c < 3; c++) { a[c] = fminf(a[c], M_->v[k].p[c]); b[c] = fmaxf(b[c], M_->v[k].p[c]); }
      float w = (b[0] - a[0]) * 0.055f, d = (b[2] - a[2]) * 0.14f, h = b[1] - a[1]; mb_paint(0xFF17100C, L_PLASTER); mb_box(M_, v3(a[0] + w, a[1] + h * 0.10f, a[2] + d), v3(b[0] - w, b[1] - h * 0.12f, b[2] - d));
    }
    MODELS[i] = gm_upload(&MODEL_MB[i]);
    if (KX_ENV("KX_MESHSTAT")) printf("[model] %d tr %d  x %.2f..%.2f  y %.2f..%.2f  z %.2f..%.2f\n", i, MODEL_MB[i].n / 3, MODELS[i].bmin[0], MODELS[i].bmax[0], MODELS[i].bmin[1], MODELS[i].bmax[1], MODELS[i].bmin[2], MODELS[i].bmax[2]);
  }
  mb_paint(0xFFFFFFFF, L_WHITE);
  kx_jpg_free(BK[0].d); BK[0].d = NULL; BK[0].open = 0;
}

/* wtapia model w siatkę mapy: obrót wokół Y, skala, przemalowanie białych elementów */
void model_add(MB *dst, int model, float x, float y, float z, float yaw, float scale, uint32_t tint) {
  if (model < 0 || model >= MD_COUNT) return;
  M4 tf = m4_mul(m4_translate(x, y, z), m4_mul(m4_roty(yaw), m4_scale(scale, scale, scale)));
  int start = dst->n;
  mb_append_tf(dst, &MODEL_MB[model], tf);
  if (tint && tint != 0xFFFFFFFFu) {
    uint8_t tr = (tint >> 16) & 255, tg = (tint >> 8) & 255, tb = tint & 255;
    for (int i = start; i < dst->n; i++) {
      Vert *v = &dst->v[i];
      if (v->c[0] == 255 && v->c[1] == 255 && v->c[2] == 255 && v->uv[2] == (float)L_METAL) { v->c[0] = tr; v->c[1] = tg; v->c[2] = tb; }
      else if (model == MD_CAR && v->uv[2] == (float)L_CARPAINT && v->c[0] == v->c[1] && v->c[1] == v->c[2] && v->c[0] > 28) { v->c[0] = v->c[0] * tr / 255; v->c[1] = v->c[1] * tg / 255; v->c[2] = v->c[2] * tb / 255; }
    }
  }
}
