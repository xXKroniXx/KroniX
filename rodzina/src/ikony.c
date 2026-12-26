/* Modele 3D przedmiotów z ekwipunku i ich ikony. Model: środek podstawy w (0,0,0), rozmiar ok. 1 (skala dowolna),
 * przód ku +z. Ikona powstaje przy pierwszym użyciu w małym studiu (r_portrait_*), potem to zwykła tekstura. */
#include "engine.h"
#include "assets.h"
#include "kx_ui.h"

static MB *B;
static void pt(uint32_t c, int layer) { mb_paint(c, layer); }
static void rev(const float (*p)[2], int n, float x, float y, float z, int seg, int caps) { /* bryła obrotowa: (wysokość, promień) */
  MbRing r[16];
  for (int i = 0; i < n && i < 16; i++) { r[i].y = y + p[i][0]; r[i].cx = x; r[i].cz = z; r[i].rx = r[i].rz = p[i][1]; }
  mb_loft(B, r, n, seg, 2, caps);
}
static void cy(float x, float y, float z, float r0, float r1, float h, int caps) { mb_cyl(B, v3(x, y, z), r0, r1, h, 28, caps); }
static void bx(float x0, float y0, float z0, float x1, float y1, float z1, float r) { mb_rbox(B, v3(x0, y0, z0), v3(x1, y1, z1), r); }
static void cross(float x, float y, float z, float s, int top) { /* czerwony krzyż na wieku albo na froncie */
  pt(0xFFB81C1C, L_PLASTER);
  float t = s * 0.32f, e = 0.004f;
  if (top) { mb_box(B, v3(x - s, y, z - t), v3(x + s, y + e, z + t)); mb_box(B, v3(x - t, y, z - s), v3(x + t, y + e, z + s)); }
  else { mb_box(B, v3(x - s, y - t, z), v3(x + s, y + t, z + e)); mb_box(B, v3(x - t, y - s, z), v3(x + t, y + s, z + e)); }
}
static void bottle(float x, float z, float k, uint32_t glass, uint32_t label, uint32_t cap) {
  static const float P[][2] = {{0, 0.150f}, {0.02f, 0.165f}, {0.02f, 0.165f}, {0.52f, 0.165f}, {0.60f, 0.150f}, {0.68f, 0.085f}, {0.74f, 0.058f}, {0.90f, 0.052f}};
  float q[8][2];
  for (int i = 0; i < 8; i++) { q[i][0] = P[i][0] * k; q[i][1] = P[i][1] * k; }
  pt(glass, L_CARPAINT); rev(q, 8, x, 0, z, 28, 3);
  pt(cap, L_BRASS); cy(x, 0.88f * k, z, 0.060f * k, 0.060f * k, 0.09f * k, 3);
  pt(label, L_LINEN); cy(x, 0.12f * k, z, 0.169f * k, 0.169f * k, 0.30f * k, 0);
  pt(0xFF3A2418, L_PLASTER); cy(x, 0.36f * k, z, 0.1705f * k, 0.1705f * k, 0.018f * k, 0); cy(x, 0.16f * k, z, 0.1705f * k, 0.1705f * k, 0.018f * k, 0);
  pt(0xFF7A1C1C, L_PLASTER); cy(x, 0.22f * k, z, 0.1705f * k, 0.1705f * k, 0.09f * k, 0);
}
static void plate(float r) {
  float p[6][2] = {{0, r * 0.55f}, {0.012f, r * 0.6f}, {0.05f, r}, {0.062f, r}, {0.030f, r * 0.66f}, {0.026f, 0.01f}};
  pt(0xFFF2ECE0, L_CARPAINT); rev((const float (*)[2])p, 6, 0, 0, 0, 40, 1);
  float q[2][2] = {{0.0535f, r * 0.90f}, {0.0590f, r * 0.94f}};
  pt(0xFF2E4A78, L_CARPAINT); rev((const float (*)[2])q, 2, 0, 0.004f, 0, 40, 0);
}
static void bowl(uint32_t c, float r, float h) {
  float p[8][2] = {{0, r * 0.45f}, {0.03f, r * 0.45f}, {0.05f, r * 0.55f}, {h * 0.6f, r * 0.88f}, {h, r}, {h, r * 0.95f}, {h * 0.55f, r * 0.80f}, {h * 0.4f, r * 0.60f}};
  pt(c, L_CARPAINT); rev((const float (*)[2])p, 8, 0, 0, 0, 36, 1);
}
static void cup(float x, float z, uint32_t c, uint32_t in_, int handle) {
  static const float P[][2] = {{0, 0.10f}, {0.02f, 0.11f}, {0.12f, 0.16f}, {0.27f, 0.185f}, {0.27f, 0.172f}, {0.20f, 0.165f}};
  pt(c, L_CARPAINT); rev(P, 6, x, 0.03f, z, 28, 1);
  pt(in_, L_CARPAINT); cy(x, 0.24f, z, 0.170f, 0.170f, 0.004f, 2);
  if (handle) { pt(c, L_CARPAINT); mb_arch_z(B, v3(x + 0.19f, 0.17f, z), 0.075f, 0.026f, 0.016f, -1.7f, 1.7f, 14); }
}
static V3 kiss(float u, float v, const void *ctx, float *uv) { /* klucha: pofałdowany pieróg */
  const float *c = (const float *)ctx;
  float a = u * 2 * PI_F, r = sinf(v * PI_F) * (1 + c[5] * sinf(a * 7) * v);
  (void)uv;
  return v3(c[0] + cosf(a) * r * c[3], c[1] + (1 - cosf(v * PI_F)) * 0.5f * c[4] * (1 + c[5] * 2.5f * powf(v, 6)), c[2] + sinf(a) * r * c[3]);
}
static float fold; /* pofałdowanie następnych grudek */
static void lump(float x, float y, float z, float r, float h, uint32_t c, int layer) { float k[6] = {x, y, z, r, h, fold}; pt(c, layer); mb_surf(B, 32, 16, kiss, k, 0, 0, 1, 1, SURF_CLOSED | SURF_FLIP); }
static void cartridge(float x, float z, float r, float h, uint32_t tip) {
  float p[3][2] = {{h * 0.68f, r * 0.92f}, {h * 0.86f, r * 0.80f}, {h, r * 0.25f}};
  pt(0xFFCFA24A, L_BRASS); mb_cyl(B, v3(x, 0, z), r, r, h * 0.68f, 14, 3);
  pt(tip, L_METAL); { MbRing q[3]; for (int i = 0; i < 3; i++) { q[i].y = p[i][0]; q[i].cx = x; q[i].cz = z; q[i].rx = q[i].rz = p[i][1]; } mb_loft(B, q, 3, 14, 2, 2); }
}
static void key(float s, uint32_t c, int old) {
  pt(c, L_BRASS);
  mb_arch_z(B, v3(-0.30f * s, 0, 0), 0.12f * s, 0.045f * s, 0.022f * s, 0, 2 * PI_F, 24);
  mb_cyl_x(B, v3(0.10f * s, 0, 0), 0.026f * s, 0.56f * s, 12, 3);
  if (old) mb_cyl_x(B, v3(-0.13f * s, 0, 0), 0.042f * s, 0.04f * s, 12, 3);
  mb_box(B, v3(0.22f * s, -0.17f * s, -0.018f * s), v3(0.27f * s, 0, 0.018f * s)); mb_box(B, v3(0.31f * s, -0.14f * s, -0.018f * s), v3(0.37f * s, 0, 0.018f * s));
}

void item_mesh(const char *id, MB *out) {
  B = out;
#define IS(s) !strcmp(id, s)
  if (IS("apteczka")) {
    pt(0xFFECE6DA, L_CARPAINT); bx(-0.42f, 0, -0.27f, 0.42f, 0.30f, 0.27f, 0.03f); bx(-0.43f, 0.29f, -0.28f, 0.43f, 0.40f, 0.28f, 0.03f);
    cross(0, 0.40f, 0, 0.15f, 1); cross(0, 0.155f, 0.271f, 0.095f, 0);
    pt(0xFFB8BCC0, L_CHROME); bx(-0.27f, 0.23f, 0.27f, -0.20f, 0.34f, 0.295f, 0.006f); bx(0.20f, 0.23f, 0.27f, 0.27f, 0.34f, 0.295f, 0.006f);
  } else if (IS("narzedzia")) {
    pt(0xFFA83A28, L_CARPAINT); bx(-0.44f, 0, -0.17f, 0.44f, 0.24f, 0.17f, 0.015f); bx(-0.45f, 0.24f, -0.18f, 0.45f, 0.31f, 0.18f, 0.02f);
    pt(0xFF3A3E42, L_CHROME); mb_cyl_x(B, v3(0, 0.40f, 0), 0.022f, 0.36f, 14, 3); bx(-0.19f, 0.30f, -0.015f, -0.165f, 0.41f, 0.015f, 0.004f); bx(0.165f, 0.30f, -0.015f, 0.19f, 0.41f, 0.015f, 0.004f);
    pt(0xFFC8CCD0, L_CHROME); for (int s = -1; s <= 1; s += 2) bx(s * 0.28f - 0.035f, 0.17f, 0.168f, s * 0.28f + 0.035f, 0.29f, 0.19f, 0.006f);
    pt(0xFFB9C2C8, L_CHROME); mb_cyl_x(B, v3(0.02f, 0.325f, 0.10f), 0.020f, 0.55f, 12, 3); mb_arch_z(B, v3(0.34f, 0.325f, 0.10f), 0.045f, 0.022f, 0.02f, 0.9f, 2 * PI_F - 0.9f + 0.9f, 18);
  } else if (IS("kanister")) {
    pt(0xFF9A2A20, L_CARPAINT); bx(-0.27f, 0, -0.12f, 0.27f, 0.62f, 0.12f, 0.035f);
    pt(0xFF84221A, L_CARPAINT); bx(-0.20f, 0.10f, 0.10f, 0.20f, 0.50f, 0.135f, 0.015f); bx(-0.20f, 0.10f, -0.135f, 0.20f, 0.50f, -0.10f, 0.015f);
    pt(0xFFF0E4C8, L_LINEN); bx(-0.13f, 0.24f, 0.12f, 0.13f, 0.36f, 0.140f, 0.004f);
    pt(0xFF84221A, L_CARPAINT); mb_cyl_x(B, v3(-0.03f, 0.72f, 0), 0.026f, 0.30f, 12, 3); bx(-0.19f, 0.61f, -0.022f, -0.145f, 0.735f, 0.022f, 0.006f); bx(0.085f, 0.61f, -0.022f, 0.13f, 0.735f, 0.022f, 0.006f);
    pt(0xFFC9A050, L_BRASS); cy(0.20f, 0.60f, 0, 0.055f, 0.055f, 0.09f, 3);
  } else if (IS("lom")) {
    pt(0xFF7A3026, L_METAL); mb_cyl_x(B, v3(0.0f, 0.045f, 0), 0.034f, 0.86f, 6, 3); pt(0xFF9AA0A4, L_METAL); bx(-0.60f, 0.030f, -0.050f, -0.42f, 0.060f, 0.050f, 0.004f);
    mb_arch_z(B, v3(0.42f, 0.145f, 0), 0.10f, 0.034f, 0.034f, -PI_F / 2, PI_F * 0.42f, 14);
  } else if (IS("wytrychy")) {
    pt(0xFF5A3A22, L_LEATHER); bx(-0.42f, 0, -0.24f, 0.42f, 0.035f, 0.24f, 0.012f); pt(0xFF7A5232, L_LEATHER); bx(-0.42f, 0.03f, -0.02f, 0.42f, 0.055f, 0.10f, 0.010f);
    for (int k = 0; k < 6; k++) { float x = -0.33f + k * 0.13f; pt(0xFFC4CACE, L_CHROME); mb_cyl_z(B, v3(x, 0.060f, 0.0f), 0.013f, 0.40f, 10, 3); bx(x - 0.02f, 0.05f, -0.215f + 0.01f * (k % 3), x + 0.013f, 0.072f, -0.190f + 0.01f * (k % 3), 0.003f); pt(0xFF2A2420, L_LEATHER); bx(x - 0.022f, 0.045f, 0.10f, x + 0.022f, 0.078f, 0.215f, 0.008f); }
  } else if (IS("bandaz")) {
    pt(0xFFF1EBDD, L_LINEN); mb_cyl_z(B, v3(-0.17f, 0.17f, 0), 0.17f, 0.34f, 32, 3); mb_box(B, v3(-0.17f, 0, -0.17f), v3(0.14f, 0.012f, 0.17f));
    pt(0xFFD8CDB8, L_LINEN); mb_cyl_z(B, v3(-0.17f, 0.17f, 0.005f), 0.05f, 0.345f, 16, 3);
    for (int k = 0; k < 3; k++) { pt(k & 1 ? 0xFFE4DAC6 : 0xFFD2C6AE, L_LINEN); mb_cyl_z(B, v3(-0.17f, 0.17f, 0.002f - k * 0.0004f), 0.09f + k * 0.03f, 0.3415f - k * 0.0003f, 28, 3); }
    static const float J[][2] = {{0, 0.10f}, {0.01f, 0.11f}, {0.30f, 0.11f}, {0.36f, 0.05f}, {0.42f, 0.05f}};
    pt(0xFF4A220E, L_CARPAINT); rev(J, 5, 0.29f, 0, 0.02f, 24, 3); pt(0xFFE9DFC6, L_LINEN); cy(0.29f, 0.08f, 0.02f, 0.113f, 0.113f, 0.15f, 0); pt(0xFF16110E, L_PLASTER); cy(0.29f, 0.41f, 0.02f, 0.055f, 0.05f, 0.07f, 3);
  } else if (IS("usl_lekarz")) {
    MbRing r[4] = {{0, 0, 0, 0.46f, 0.21f}, {0.08f, 0, 0, 0.47f, 0.22f}, {0.32f, 0, 0, 0.43f, 0.16f}, {0.46f, 0, 0, 0.36f, 0.035f}};
    pt(0xFF8A6A58, L_LEATHER); mb_loft(B, r, 4, 28, 3.4f, 3);
    pt(0xFFC9A050, L_BRASS); bx(-0.37f, 0.445f, -0.042f, 0.37f, 0.475f, 0.042f, 0.008f); bx(-0.05f, 0.40f, 0.03f, 0.05f, 0.47f, 0.075f, 0.008f);
    pt(0xFF8A6A58, L_LEATHER); mb_arch_z(B, v3(0, 0.47f, 0), 0.17f, 0.035f, 0.025f, 0, PI_F, 18); cross(0, 0.20f, 0.200f, 0.075f, 0);
  } else if (IS("whisky")) bottle(0, 0, 1, 0xFF8A4310, 0xFFE9DDBE, 0xFF2A1A12);
  else if (IS("gin")) bottle(0, 0, 1, 0xFFA8BEB4, 0xFFF0EADA, 0xFF9A2A20);
  else if (IS("piwo")) {
    pt(0xFFC07A1C, L_CARPAINT); cy(0, 0.03f, 0, 0.24f, 0.26f, 0.50f, 0); pt(0xFFB4C2C6, L_CHROME); cy(0, 0, 0, 0.26f, 0.25f, 0.035f, 3);
    pt(0xFFFAF3E4, L_PLASTER); cy(0, 0.53f, 0, 0.262f, 0.255f, 0.05f, 2); for (int k = 0; k < 7; k++) mb_sphere(B, v3(cosf(k * 0.9f) * 0.15f, 0.575f, sinf(k * 0.9f) * 0.15f), 0.09f, 0.045f, 0.09f, 12);
    pt(0xFFD0C6B0, L_CARPAINT); mb_arch_z(B, v3(0.27f, 0.29f, 0), 0.15f, 0.05f, 0.03f, -1.45f, 1.45f, 16);
  } else if (IS("chleb")) {
    MbRing r[7]; static const float X[7] = {-0.47f, -0.44f, -0.30f, 0, 0.30f, 0.44f, 0.47f}, K[7] = {0.25f, 0.62f, 0.95f, 1, 0.95f, 0.62f, 0.25f};
    for (int i = 0; i < 7; i++) { r[i].y = X[i]; r[i].cx = 0; r[i].cz = 0; r[i].rx = 0.17f * K[i]; r[i].rz = 0.21f * K[i]; }
    MB t; mb_init(&t); pt(0xFFB06A2C, L_PLASTER); mb_loft(&t, r, 7, 24, 2.3f, 3); mb_append_tf(B, &t, m4_mul(m4_translate(0, 0.165f, 0), m4_rotz(-PI_F / 2))); mb_free(&t);
    pt(0xFFEBCB95, L_PLASTER); for (int k = -2; k <= 2; k++) mb_beam(B, v3(k * 0.155f - 0.05f, 0.322f - 0.012f * abs(k), -0.085f), v3(k * 0.155f + 0.05f, 0.322f - 0.012f * abs(k), 0.085f), 0.014f);
  } else if (IS("kanapka")) {
    plate(0.46f);
    for (int s = 0; s < 2; s++) {
      float y = 0.05f, dx = s ? 0.155f : -0.155f;
      static const uint32_t C[] = {0xFFC99A5C, 0xFF9A3A34, 0xFFB04A40, 0xFF7E9A3C, 0xFFE8C04A, 0xFFC99A5C}; static const float Hh[] = {0.06f, 0.05f, 0.05f, 0.02f, 0.022f, 0.06f};
      for (int k = 0; k < 6; k++) { float g = k == 0 || k == 5 ? 0 : 0.012f * (k & 1 ? 1 : 1.6f); pt(C[k], k == 0 || k == 5 ? L_CLOTH : L_PLASTER); bx(dx - 0.14f - g, y, -0.21f - g, dx + 0.14f + g, y + Hh[k], 0.21f + g, 0.012f); y += Hh[k] - 0.004f; }
      pt(0xFFD9B878, L_WOOD); cy(dx, y - 0.02f, 0, 0.006f, 0.006f, 0.13f, 3); pt(0xFF6E8A34, L_CARPAINT); mb_sphere(B, v3(dx, y + 0.09f, 0), 0.034f, 0.028f, 0.028f, 12);
    }
  } else if (IS("stek")) {
    plate(0.48f); lump(-0.06f, 0.035f, 0.02f, 0.25f, 0.10f, 0xFF5A2A18, L_PLASTER); pt(0xFF30140C, L_PLASTER); for (int k = -2; k <= 2; k++) mb_beam(B, v3(-0.06f + k * 0.075f - 0.07f, 0.137f - 0.006f * k * k, -0.12f), v3(-0.06f + k * 0.075f + 0.05f, 0.137f - 0.006f * k * k, 0.14f), 0.008f);
    for (int k = 0; k < 6; k++) { pt(0xFFE0B45C, L_PLASTER); float a = 0.4f + k * 0.21f; mb_beam(B, v3(cosf(a) * 0.24f, 0.06f + (k & 1) * 0.03f, -sinf(a) * 0.24f), v3(cosf(a) * 0.38f, 0.075f, -sinf(a) * 0.34f), 0.018f); }
    pt(0xFF5E8A38, L_FOLIAGE); mb_sphere(B, v3(0.22f, 0.07f, 0.17f), 0.07f, 0.035f, 0.06f, 10);
  } else if (IS("spaghetti")) {
    plate(0.48f); lump(0, 0.03f, 0, 0.30f, 0.13f, 0xFFE0B65E, L_PLASTER); pt(0xFFEBC776, L_PLASTER);
    for (int k = 0; k < 16; k++) { float a = k * 0.83f, r = 0.10f + (k % 5) * 0.040f; for (int q = 0; q < 6; q++) { float a0 = a + q * 0.26f, a1 = a0 + 0.27f, y = 0.165f - r * r * 1.3f; mb_beam(B, v3(cosf(a0) * r, y, sinf(a0) * r), v3(cosf(a1) * r, y, sinf(a1) * r), 0.010f); } }
    lump(0, 0.13f, 0, 0.14f, 0.07f, 0xFFA82A1A, L_CARPAINT); pt(0xFF6A3018, L_PLASTER); mb_sphere(B, v3(0.05f, 0.21f, 0.03f), 0.05f, 0.045f, 0.05f, 12); mb_sphere(B, v3(-0.06f, 0.20f, -0.02f), 0.045f, 0.04f, 0.045f, 12); pt(0xFF4E8030, L_FOLIAGE); mb_sphere(B, v3(0, 0.235f, -0.01f), 0.035f, 0.012f, 0.02f, 8);
  } else if (IS("zupa")) {
    bowl(0xFFEFE8DA, 0.42f, 0.26f); pt(0xFFC4702A, L_CARPAINT); cy(0, 0.20f, 0, 0.375f, 0.375f, 0.004f, 2);
    pt(0xFFE8A04A, L_PLASTER); for (int k = 0; k < 7; k++) mb_sphere(B, v3(cosf(k * 2.3f) * (0.08f + 0.03f * k), 0.206f, sinf(k * 2.3f) * (0.08f + 0.03f * k)), 0.035f, 0.016f, 0.035f, 10);
    pt(0xFF5A8A34, L_FOLIAGE); for (int k = 0; k < 6; k++) mb_sphere(B, v3(cosf(k * 1.7f + 1) * 0.2f, 0.207f, sinf(k * 1.7f + 1) * 0.2f), 0.022f, 0.006f, 0.014f, 8);
    pt(0xFFC8CCD0, L_CHROME); mb_beam(B, v3(0.18f, 0.22f, 0.05f), v3(0.50f, 0.36f, -0.10f), 0.013f);
  } else if (IS("ryz")) {
    bowl(0xFF9A2A22, 0.40f, 0.28f); lump(0, 0.12f, 0, 0.36f, 0.25f, 0xFFF4EFE2, L_PLASTER);
    static const uint32_t C[] = {0xFFB05A34, 0xFF5E8A34, 0xFFD88430, 0xFF8A3A24}; for (int k = 0; k < 12; k++) { pt(C[k & 3], L_PLASTER); float a = k * 2.4f, r = 0.06f + 0.016f * k; mb_sphere(B, v3(cosf(a) * r, 0.375f - r * r * 0.9f, sinf(a) * r), 0.045f, 0.022f, 0.030f, 10); }
    pt(0xFF3A1A12, L_WOOD); mb_beam(B, v3(-0.05f, 0.36f, 0.12f), v3(0.50f, 0.46f, -0.16f), 0.011f); mb_beam(B, v3(-0.03f, 0.36f, 0.17f), v3(0.52f, 0.46f, -0.08f), 0.011f);
  } else if (IS("pierozki")) {
    pt(0xFFC09A5C, L_WOOD_LIGHT); cy(0, 0, 0, 0.46f, 0.46f, 0.18f, 0); cy(0, 0.0f, 0, 0.44f, 0.44f, 0.13f, 2); pt(0xFF8E6C3A, L_WOOD); cy(0, 0.13f, 0, 0.467f, 0.467f, 0.03f, 0); cy(0, 0.02f, 0, 0.467f, 0.467f, 0.03f, 0);
    fold = 0.10f; for (int k = 0; k < 7; k++) { float a = k * PI_F / 3, r = k == 6 ? 0 : 0.28f; lump(cosf(a) * r, 0.13f, sinf(a) * r, 0.13f, 0.14f, 0xFFEFE2C6, L_PLASTER); } fold = 0;
  } else if (IS("ciastka")) {
    plate(0.44f); for (int k = 0; k < 7; k++) { float a = k * PI_F / 3, r = k == 6 ? 0 : 0.22f, y = k == 6 ? 0.10f : 0.045f; lump(cosf(a) * r, y, sinf(a) * r, 0.12f, 0.05f, 0xFFD8A05A, L_PLASTER); pt(0xFFF0DCB4, L_PLASTER); mb_sphere(B, v3(cosf(a) * r, y + 0.05f, sinf(a) * r), 0.040f, 0.012f, 0.022f, 10); }
  } else if (IS("paczek")) {
    pt(0xFFF3ECDC, L_LINEN); cy(0, 0, 0, 0.40f, 0.42f, 0.012f, 3); lump(0, 0.01f, 0, 0.33f, 0.33f, 0xFFA8602A, L_PLASTER); pt(0xFFE2B878, L_PLASTER); cy(0, 0.150f, 0, 0.336f, 0.338f, 0.045f, 0);
    pt(0xFFF6EEDC, L_CARPAINT); mb_sphere(B, v3(0, 0.255f, 0), 0.245f, 0.105f, 0.245f, 24); pt(0xFFD8822A, L_PLASTER); for (int k = 0; k < 9; k++) mb_sphere(B, v3(cosf(k * 2.1f) * 0.02f * k, 0.352f - 0.0016f * k * k, sinf(k * 2.1f) * 0.02f * k), 0.022f, 0.008f, 0.012f, 8);
  } else if (IS("cygaro")) {
    pt(0xFF6A3A1C, L_WOOD); bx(-0.44f, 0, -0.26f, 0.44f, 0.14f, 0.26f, 0.012f); pt(0xFF8A5228, L_WOOD); bx(-0.41f, 0.13f, -0.23f, 0.41f, 0.145f, 0.23f, 0.004f);
    for (int k = 0; k < 5; k++) { float z = -0.17f + k * 0.085f; pt(0xFFE0A070, L_LEATHER); mb_cyl_x(B, v3(0, 0.175f, z), 0.038f, 0.70f, 14, 3); mb_sphere(B, v3(-0.35f, 0.175f, z), 0.03f, 0.038f, 0.038f, 12); pt(0xFFA82A1C, L_PLASTER); mb_cyl_x(B, v3(-0.18f, 0.175f, z), 0.0395f, 0.09f, 14, 0); pt(0xFFD8B050, L_BRASS); mb_cyl_x(B, v3(-0.18f, 0.175f, z), 0.0402f, 0.025f, 14, 0); }
  } else if (IS("kawa")) {
    static const float P[][2] = {{0, 0.18f}, {0.012f, 0.20f}, {0.045f, 0.36f}, {0.053f, 0.36f}, {0.028f, 0.20f}, {0.024f, 0.01f}}; pt(0xFFF0E9DB, L_CARPAINT); rev(P, 6, 0, 0, 0, 36, 1);
    cup(0, 0, 0xFFF0E9DB, 0xFF8A5A34, 1); pt(0xFFC8CCD0, L_CHROME); mb_beam(B, v3(-0.05f, 0.052f, 0.27f), v3(0.24f, 0.056f, 0.20f), 0.010f); mb_sphere(B, v3(-0.08f, 0.055f, 0.275f), 0.045f, 0.010f, 0.026f, 10);
  } else if (IS("herbata")) {
    lump(-0.13f, 0, -0.02f, 0.25f, 0.36f, 0xFF2E5A52, L_CARPAINT); pt(0xFF2E5A52, L_CARPAINT); mb_beam(B, v3(-0.33f, 0.16f, -0.02f), v3(-0.47f, 0.30f, -0.02f), 0.026f); mb_arch_z(B, v3(0.12f, 0.20f, -0.02f), 0.10f, 0.03f, 0.018f, -1.5f, 1.5f, 14); pt(0xFFC9A050, L_BRASS); mb_sphere(B, v3(-0.13f, 0.41f, -0.02f), 0.035f, 0.035f, 0.035f, 12);
    cup(0.30f, 0.20f, 0xFFE8E4D6, 0xFFB08A3A, 0);
  } else if (IS("naboje_p")) {
    pt(0xFF9A2E22, L_LINEN); bx(-0.36f, 0, -0.24f, 0.36f, 0.20f, 0.16f, 0.006f); pt(0xFFE8D8B0, L_LINEN); mb_box(B, v3(-0.28f, 0.05f, 0.1605f), v3(0.28f, 0.16f, 0.163f)); pt(0xFF1E1612, L_PLASTER); mb_box(B, v3(-0.20f, 0.085f, 0.163f), v3(0.20f, 0.125f, 0.165f));
    { MB t; mb_init(&t); MB *o = B; B = &t; for (int k = 0; k < 18; k++) cartridge(-0.28f + (k % 6) * 0.112f, -0.15f + (k / 6) * 0.115f, 0.045f, 0.24f, 0xFFB4703A); B = o; mb_append_tf(B, &t, m4_translate(0, 0.10f, 0)); mb_free(&t); }
    { MB t; mb_init(&t); MB *o = B; B = &t; cartridge(0, 0, 0.045f, 0.24f, 0xFFB4703A); B = o; mb_append_tf(B, &t, m4_mul(m4_translate(-0.10f, 0.045f, 0.30f), m4_mul(m4_roty(0.5f), m4_rotz(-PI_F / 2)))); mb_append_tf(B, &t, m4_mul(m4_translate(0.22f, 0.045f, 0.27f), m4_mul(m4_roty(-0.4f), m4_rotz(-PI_F / 2)))); mb_free(&t); }
  } else if (IS("naboje_s")) {
    for (int k = 0; k < 8; k++) { float x = -0.30f + (k % 4) * 0.20f, z = -0.11f + (k / 4) * 0.21f; pt(0xFFCFA24A, L_BRASS); mb_cyl(B, v3(x, 0, z), 0.088f, 0.086f, 0.11f, 20, 3); pt(0xFFA8241C, L_PLASTER); mb_cyl(B, v3(x, 0.11f, z), 0.082f, 0.082f, 0.34f, 20, 3); pt(0xFF7A1812, L_PLASTER); mb_cyl(B, v3(x, 0.445f, z), 0.066f, 0.05f, 0.012f, 20, 3); }
  } else if (IS("naboje_t")) {
    MB t; mb_init(&t); MB *o = B; B = &t;
    pt(0xFF26282C, L_METAL); mb_cyl_z(B, v3(0, 0, 0), 0.42f, 0.20f, 40, 3); pt(0xFF34373C, L_METAL); mb_cyl_z(B, v3(0, 0, 0.004f), 0.34f, 0.21f, 40, 3); mb_cyl_z(B, v3(0, 0, 0.01f), 0.10f, 0.23f, 24, 3); pt(0xFFB0B4B8, L_CHROME); mb_cyl_z(B, v3(0, 0, 0.012f), 0.035f, 0.25f, 16, 3);
    pt(0xFF26282C, L_METAL); mb_box(B, v3(-0.13f, 0.38f, -0.07f), v3(0.13f, 0.50f, 0.07f)); pt(0xFFCFA24A, L_BRASS); mb_cyl_x(B, v3(0.02f, 0.50f, 0), 0.03f, 0.18f, 14, 3);
    B = o; mb_append_tf(B, &t, m4_mul(m4_translate(0, 0.40f, 0), m4_rotx(-0.25f))); mb_free(&t);
  } else if (IS("kamizelka")) {
    MbRing r[7] = {{0, 0, 0, 0.36f, 0.13f}, {0.15f, 0, 0, 0.36f, 0.14f}, {0.38f, 0, 0.01f, 0.38f, 0.16f}, {0.52f, 0, 0, 0.34f, 0.13f}, {0.64f, 0, 0, 0.25f, 0.10f}, {0.72f, 0, -0.01f, 0.23f, 0.08f}, {0.74f, 0, -0.01f, 0.21f, 0.06f}};
    pt(0xFF2E3034, L_CLOTH); mb_loft(B, r, 7, 36, 2.8f, 1); pt(0xFF101012, L_CLOTH); mb_sphere(B, v3(0, 0.74f, 0.0f), 0.135f, 0.10f, 0.10f, 18);
    pt(0xFF45484E, L_TWEED); for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) { float z = mb_loft_z(r, 7, 2.8f, s * 0.14f, 0.12f + k * 0.17f, 0); bx(s * 0.145f - 0.12f, 0.05f + k * 0.17f, z - 0.02f, s * 0.145f + 0.12f, 0.20f + k * 0.17f, z + 0.018f, 0.012f); }
    pt(0xFFB09080, L_LEATHER); mb_cyl(B, v3(0, 0.02f, 0), 0.001f, 0.001f, 0.001f, 3, 0); for (int s = -1; s <= 1; s += 2) bx(s * 0.34f - 0.05f, 0.12f, -0.02f, s * 0.34f + 0.05f, 0.17f, 0.10f, 0.006f);
  } else if (IS("koperta")) {
    MB t; mb_init(&t); MB *o = B; B = &t;
    pt(0xFFD8C08E, L_LINEN); mb_box(B, v3(-0.44f, -0.28f, 0), v3(0.44f, 0.28f, 0.03f)); pt(0xFFB89E6A, L_LINEN); mb_beam(B, v3(-0.44f, 0.28f, 0.03f), v3(0, -0.02f, 0.036f), 0.005f); mb_beam(B, v3(0.44f, 0.28f, 0.03f), v3(0, -0.02f, 0.036f), 0.005f);
    pt(0xFF8A1A18, L_CARPAINT); mb_cyl_z(B, v3(0, -0.02f, 0.042f), 0.075f, 0.02f, 20, 3); mb_cyl_z(B, v3(0, -0.02f, 0.05f), 0.05f, 0.014f, 20, 3);
    for (int k = 0; k < 4; k++) { pt(k & 1 ? 0xFF6E8A5C : 0xFF7E9A6A, L_LINEN); mb_box(B, v3(-0.34f + k * 0.03f, 0.20f + k * 0.012f, 0.004f + k * 0.005f), v3(0.26f + k * 0.03f, 0.37f + k * 0.014f, 0.008f + k * 0.005f)); }
    B = o; mb_append_tf(B, &t, m4_mul(m4_translate(0, 0.02f, 0), m4_rotx(-PI_F / 2))); mb_free(&t);
  } else if (IS("zegarek")) {
    MB t; mb_init(&t); MB *o = B; B = &t;
    pt(0xFFD8AE50, L_BRASS); mb_cyl_z(B, v3(0, 0, 0), 0.31f, 0.08f, 40, 3); mb_arch_z(B, v3(0, 0, 0.045f), 0.29f, 0.04f, 0.02f, 0, 2 * PI_F, 40); pt(0xFFF4EEDD, L_CARPAINT); mb_cyl_z(B, v3(0, 0, 0.045f), 0.275f, 0.006f, 40, 3);
    pt(0xFF1A1410, L_PLASTER); for (int k = 0; k < 12; k++) { float a = k * PI_F / 6, l = k % 3 ? 0.022f : 0.040f; mb_beam(B, v3(sinf(a) * (0.25f - l), cosf(a) * (0.25f - l), 0.050f), v3(sinf(a) * 0.25f, cosf(a) * 0.25f, 0.050f), 0.006f); }
    mb_beam(B, v3(0, 0, 0.053f), v3(-0.10f, 0.09f, 0.053f), 0.009f); mb_beam(B, v3(0, 0, 0.056f), v3(0.05f, 0.20f, 0.056f), 0.006f); pt(0xFFD8AE50, L_BRASS); mb_cyl_z(B, v3(0, 0, 0.055f), 0.016f, 0.012f, 12, 3); mb_box(B, v3(-0.03f, 0.30f, -0.025f), v3(0.03f, 0.37f, 0.025f)); mb_arch_z(B, v3(0, 0.41f, 0), 0.055f, 0.016f, 0.01f, 0, 2 * PI_F, 20);
    for (int k = 0; k < 9; k++) mb_arch_z(B, v3(0.08f + k * 0.045f, 0.43f - 0.0075f * k * k, 0), 0.026f, 0.010f, 0.007f, 0, 2 * PI_F, 10);
    B = o; mb_append_tf(B, &t, m4_mul(m4_translate(0, 0.04f, 0.05f), m4_rotx(-PI_F / 2))); mb_free(&t);
  } else if (IS("klucz_p") || IS("klucz114")) {
    MB t; mb_init(&t); MB *o = B; B = &t; int n = IS("klucz114"); key(n ? 0.85f : 1.15f, n ? 0xFFB8BCC2 : 0xFFA8813A, !n);
    if (n) { pt(0xFFCFA24A, L_BRASS); mb_cyl_z(B, v3(-0.40f, -0.24f, 0), 0.14f, 0.02f, 28, 3); pt(0xFF2A1C10, L_PLASTER); for (int k = 0; k < 2; k++) mb_box(B, v3(-0.455f + k * 0.045f, -0.29f, 0.010f), v3(-0.443f + k * 0.045f, -0.19f, 0.014f)); mb_beam(B, v3(-0.36f, -0.19f, 0.012f), v3(-0.37f, -0.25f, 0.012f), 0.005f); mb_beam(B, v3(-0.37f, -0.25f, 0.012f), v3(-0.32f, -0.25f, 0.012f), 0.005f); mb_beam(B, v3(-0.33f, -0.21f, 0.012f), v3(-0.33f, -0.29f, 0.012f), 0.005f); }
    B = o; mb_append_tf(B, &t, m4_mul(m4_translate(0, 0.03f, 0), m4_rotx(-PI_F / 2))); mb_free(&t);
  } else if (IS("kartka")) {
    for (int i = 0; i < 2; i++) { MB t; mb_init(&t); MB *o = B; B = &t; pt(i ? 0xFFEDE3CB : 0xFFDCCDAA, L_LINEN); mb_box(B, v3(-0.32f, 0, -0.42f), v3(0.32f, 0.006f, 0.42f)); if (i) { pt(0xFF33435E, L_PLASTER); for (int k = 0; k < 11; k++) { float w = 0.18f + 0.09f * ((k * 7) % 4) / 3.0f; mb_box(B, v3(-0.27f, 0.006f, -0.34f + k * 0.065f), v3(-0.27f + w * 2, 0.008f, -0.325f + k * 0.065f)); } pt(0xFFA02020, L_PLASTER); mb_box(B, v3(0.10f, 0.006f, 0.33f), v3(0.27f, 0.008f, 0.35f)); }
      B = o; mb_append_tf(B, &t, m4_mul(m4_translate(0, i * 0.012f, 0), m4_roty(i ? 0.08f : -0.12f))); mb_free(&t); }
  } else if (IS("ksiega2")) {
    pt(0xFF58C090, L_LEATHER); bx(-0.33f, 0, -0.42f, 0.33f, 0.03f, 0.42f, 0.008f); pt(0xFFEDE2C8, L_LINEN); mb_box(B, v3(-0.31f, 0.03f, -0.40f), v3(0.315f, 0.13f, 0.40f)); pt(0xFF58C090, L_LEATHER); bx(-0.33f, 0.13f, -0.42f, 0.33f, 0.16f, 0.42f, 0.008f); bx(-0.345f, 0, -0.42f, -0.31f, 0.16f, 0.42f, 0.010f);
    pt(0xFFC9A050, L_BRASS); for (int s = 0; s < 2; s++) { float z = s ? 0.33f : -0.42f; bx(0.24f, 0.128f, z, 0.335f, 0.166f, z + 0.09f, 0.004f); } mb_box(B, v3(-0.16f, 0.16f, -0.20f), v3(0.18f, 0.163f, -0.185f)); mb_box(B, v3(-0.16f, 0.16f, -0.06f), v3(0.18f, 0.163f, -0.045f)); mb_box(B, v3(-0.09f, 0.16f, -0.15f), v3(0.11f, 0.163f, -0.095f));
  } else if (IS("pierscien")) {
    pt(0xFFE0B550, L_BRASS); mb_arch_z(B, v3(0, 0.30f, 0), 0.25f, 0.06f, 0.055f, 0, 2 * PI_F, 48); bx(-0.13f, 0.53f, -0.10f, 0.13f, 0.61f, 0.10f, 0.02f);
    MbRing r[4] = {{0.60f, 0, 0, 0.10f, 0.08f}, {0.65f, 0, 0, 0.12f, 0.095f}, {0.69f, 0, 0, 0.085f, 0.065f}, {0.695f, 0, 0, 0.08f, 0.06f}}; pt(0xFF9A0E1E, L_CARPAINT); mb_loft(B, r, 4, 8, 2.0f, 3); pt(0xFFE0B550, L_BRASS); for (int k = 0; k < 4; k++) mb_sphere(B, v3(k & 1 ? 0.11f : -0.11f, 0.63f, k & 2 ? 0.08f : -0.08f), 0.02f, 0.035f, 0.02f, 10);
  } else { pt(0xFF8A6A42, L_LINEN); bx(-0.35f, 0, -0.25f, 0.35f, 0.40f, 0.25f, 0.01f); pt(0xFFE8B888, L_LEATHER); mb_box(B, v3(-0.355f, 0.17f, -0.255f), v3(0.355f, 0.21f, 0.255f)); mb_box(B, v3(-0.03f, 0, -0.256f), v3(0.03f, 0.405f, 0.256f)); }
#undef IS
}

/* ---------------------------------------------------------------- ikony */
static unsigned itTex[MAX_ITEMS], wpTex[WPN_COUNT];
static uint8_t itWant[MAX_ITEMS], wpWant[WPN_COUNT];
static int want;

static unsigned shoot(const GMesh *g, const M4 *m, int w, int h, V3 eye, V3 at, float fov) {
  RTarget rt = rt_create(w, h);
  r_portrait_begin(&rt, eye, at, fov);
  r_portrait_light(v3(-0.55f, 0.9f, 0.65f), v3(1.5f, 1.35f, 1.12f), v3(0.42f, 0.40f, 0.40f), v3(0.20f, 0.15f, 0.12f));
  r_draw(g, m, 0);
  r_portrait_end();
  rt_mipmaps(&rt);
  return rt.tex;
}
void icons_flush(void) {
  if (!want || !g_render) return;
  want = 0;
  MB b;
  mb_init(&b);
  for (int i = 0; i < S.nitems; i++) {
    if (!itWant[i] || itTex[i]) continue;
    mb_reset(&b);
    ItemDef *d = &S.items[i];
    int wpn = d->type == IT_WEAPON ? d->power : 0;
    if (wpn) weapon_model(wpn, &b); else item_mesh(d->id, &b);
    GMesh g = gm_upload(&b);
    /* kadr z rozmiaru modelu: środek i promień jego pudełka */
    V3 c = v3((g.bmin[0] + g.bmax[0]) / 2, (g.bmin[1] + g.bmax[1]) / 2, (g.bmin[2] + g.bmax[2]) / 2), e = v3(g.bmax[0] - c.x, g.bmax[1] - c.y, g.bmax[2] - c.z);
    float r = v3len(e), dist = r / sinf(14 * PI_F / 180) * (wpn ? 0.90f : 0.93f);
    M4 m = wpn ? m4_mul(m4_translate(c.x, c.y, c.z), m4_mul(m4_rotz(0.42f), m4_mul(m4_roty(PI_F / 2), m4_translate(-c.x, -c.y, -c.z)))) : m4_identity();
    V3 dir = wpn ? v3(0.05f, 0.20f, 1) : v3(0.42f, 0.62f, 1);
    itTex[i] = shoot(&g, &m, 256, 256, v3add(c, v3mul(v3norm(dir), dist)), c, 28);
    gm_free(&g);
  }
  for (int w = 0; w < WPN_COUNT; w++) {
    if (!wpWant[w] || wpTex[w]) continue;
    mb_reset(&b);
    if (w) weapon_model(w, &b); else human_sleeve_mesh(human_find("vincenzo"), 0, 1, 1, &b);
    GMesh g = gm_upload(&b);
    V3 c = v3((g.bmin[0] + g.bmax[0]) / 2, (g.bmin[1] + g.bmax[1]) / 2, (g.bmin[2] + g.bmax[2]) / 2);
    float hw = (w ? g.bmax[2] - g.bmin[2] : 0.30f) / 2, dist = hw * 1.06f / tanf(12 * PI_F / 180) / 2.0f;
    M4 m = m4_mul(m4_translate(c.x, c.y, c.z), m4_mul(m4_roty(PI_F / 2), m4_translate(-c.x, -c.y, -c.z)));
    wpTex[w] = shoot(&g, &m, 512, 256, v3(c.x, c.y + dist * 0.10f, c.z + dist), c, 24);
    gm_free(&g);
  }
  mb_free(&b);
}
void icon_draw_item(int it, float cx, float cy_, float s, float a) {
  if (it < 0 || it >= S.nitems) return;
  if (!itTex[it]) { itWant[it] = 1; want = 1; return; }
  d2_image(itTex[it], cx - s / 2, cy_ - s / 2, s, s, 0, 1, 1, 0, kxu_a(0xFFFFFFFF, a));
}
void icon_draw_weapon(int w, float cx, float cy_, float wd, float a, uint32_t tint) {
  if (w < 0 || w >= WPN_COUNT) return;
  if (!wpTex[w]) { wpWant[w] = 1; want = 1; return; }
  d2_mask(wpTex[w], cx - wd / 2, cy_ - wd / 4, wd, wd / 2, 0, 1, 1, 0, kxu_a(tint, a)); /* w HUD: jasna sylwetka */
}
