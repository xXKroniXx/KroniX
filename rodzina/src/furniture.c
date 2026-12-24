/* Meble mieszkań z lat 30.: kuchnia węglowo-gazowa, kredens ze zlewem, szafa, sofa, fotel, komoda z lustrem, lampa, wieszak.
 * Konwencja jak w models.c: front modelu w stronę -z, podstawa na y = 0. */
#include "assets.h"

static MB *F_;
static void pt(uint32_t c, int l) { mb_paint(c, l); }
static void bx(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(F_, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void rb(float x0, float y0, float z0, float x1, float y1, float z1, float e) { mb_rbox(F_, v3(x0, y0, z0), v3(x1, y1, z1), e); }
static void cy(float x, float y, float z, float r0, float r1, float h, int seg, int caps) { mb_cyl(F_, v3(x, y, z), r0, r1, h, seg, caps); }
static void ball(float x, float y, float z, float rx, float ry, float rz, int seg) { mb_sphere(F_, v3(x, y, z), rx, ry, rz, seg); }

static void stove(void) {
  pt(0xFF1E1C1C, L_METAL); for (int k = 0; k < 4; k++) { float x = k & 1 ? 0.25f : -0.25f, z = k & 2 ? 0.12f : -0.15f; cy(x, 0, z, 0.022f, 0.014f, 0.11f, 8, 1); }
  pt(0xFFEFE8D6, L_CHROME); rb(-0.30f, 0.10f, -0.19f, 0.30f, 0.455f, 0.17f, 0.018f);
  pt(0xFFDDE6D2, L_CHROME); rb(-0.27f, 0.14f, -0.205f, 0.03f, 0.375f, -0.185f, 0.012f); rb(0.06f, 0.14f, -0.205f, 0.27f, 0.245f, -0.185f, 0.010f); rb(0.06f, 0.265f, -0.205f, 0.27f, 0.375f, -0.185f, 0.010f);
  pt(0xFFB8BCC2, L_CHROME); mb_cyl_x(F_, v3(-0.12f, 0.345f, -0.225f), 0.007f, 0.22f, 8, 3); mb_cyl_x(F_, v3(0.165f, 0.222f, -0.222f), 0.006f, 0.10f, 8, 3); mb_cyl_x(F_, v3(0.165f, 0.352f, -0.222f), 0.006f, 0.10f, 8, 3);
  pt(0xFF1A1818, L_METAL); for (int k = 0; k < 5; k++) mb_cyl_z(F_, v3(-0.22f + k * 0.11f, 0.418f, -0.200f), 0.014f, 0.022f, 10, 3); /* kurki */
  pt(0xFF201E1E, L_METAL); rb(-0.315f, 0.455f, -0.205f, 0.315f, 0.474f, 0.18f, 0.006f);
  for (int k = 0; k < 4; k++) { float x = k & 1 ? 0.15f : -0.15f, z = k & 2 ? 0.085f : -0.095f; pt(0xFF38342F, L_METAL); cy(x, 0.474f, z, 0.075f, 0.072f, 0.008f, 16, 2); pt(0xFF141212, L_METAL); for (int q = 0; q < 2; q++) bx(x - (q ? 0.07f : 0.006f), 0.480f, z - (q ? 0.006f : 0.07f), x + (q ? 0.07f : 0.006f), 0.488f, z + (q ? 0.006f : 0.07f)); }
  pt(0xFFEFE8D6, L_CHROME); rb(-0.30f, 0.474f, 0.135f, 0.30f, 0.78f, 0.17f, 0.012f); rb(-0.31f, 0.76f, 0.01f, 0.31f, 0.785f, 0.17f, 0.008f);
  /* rura do komina */
  pt(0xFF2A2828, L_METAL); cy(0.20f, 0.785f, 0.10f, 0.045f, 0.045f, 0.42f, 12, 0); ball(0.20f, 1.205f, 0.10f, 0.05f, 0.05f, 0.05f, 12); mb_cyl_z(F_, v3(0.20f, 1.205f, 0.16f), 0.045f, 0.14f, 12, 0);
  /* garnek z pokrywką, czajnik, puszki na półce */
  pt(0xFF2F5C86, L_CHROME); cy(-0.15f, 0.488f, 0.085f, 0.075f, 0.078f, 0.10f, 18, 0); pt(0xFFE8E4DA, L_CHROME); cy(-0.15f, 0.588f, 0.085f, 0.082f, 0.05f, 0.016f, 18, 2); ball(-0.15f, 0.612f, 0.085f, 0.013f, 0.010f, 0.013f, 8);
  pt(0xFFC24A34, L_CHROME); ball(0.15f, 0.542f, -0.095f, 0.072f, 0.058f, 0.072f, 16); cy(0.15f, 0.592f, -0.095f, 0.030f, 0.022f, 0.014f, 12, 2); mb_beam(F_, v3(0.10f, 0.545f, -0.12f), v3(0.050f, 0.600f, -0.145f), 0.010f);
  pt(0xFF1A1818, L_METAL); mb_beam(F_, v3(0.10f, 0.585f, -0.095f), v3(0.12f, 0.645f, -0.095f), 0.006f); mb_beam(F_, v3(0.12f, 0.645f, -0.095f), v3(0.18f, 0.645f, -0.095f), 0.007f); mb_beam(F_, v3(0.18f, 0.645f, -0.095f), v3(0.20f, 0.585f, -0.095f), 0.006f);
  static const uint32_t T[3] = {0xFFB8382C, 0xFFE8D8A8, 0xFF3A6A4A};
  for (int k = 0; k < 3; k++) { pt(T[k], L_PAINT); cy(-0.23f + k * 0.10f, 0.785f, 0.09f, 0.036f - k * 0.004f, 0.036f - k * 0.004f, 0.10f - k * 0.014f, 14, 2); }
}
static void sink(void) {
  pt(0xFFD8E0CC, L_PAINT); rb(-0.5f, 0.05f, -0.17f, 0.5f, 0.42f, 0.17f, 0.006f);
  pt(0xFF3A3430, L_WOOD); bx(-0.48f, 0, -0.13f, 0.48f, 0.05f, 0.17f);
  for (int k = 0; k < 4; k++) { float x = -0.485f + k * 0.245f; pt(0xFFE6ECDC, L_PAINT); rb(x, 0.075f, -0.182f, x + 0.235f, 0.395f, -0.166f, 0.008f); pt(0xFFB8BCC2, L_CHROME); ball(x + (k & 1 ? 0.03f : 0.205f), 0.30f, -0.19f, 0.011f, 0.011f, 0.011f, 8); }
  pt(0xFFC8BCA8, L_MARBLE); rb(-0.505f, 0.42f, -0.195f, 0.505f, 0.448f, 0.17f, 0.008f);
  pt(0xFFF6F4EE, L_CHROME); rb(-0.02f, 0.445f, -0.165f, 0.40f, 0.470f, 0.10f, 0.010f); pt(0xFFB4B8BA, L_CHROME); bx(0.01f, 0.4705f, -0.140f, 0.37f, 0.4715f, 0.075f); pt(0xFF1A1818, L_METAL); cy(0.19f, 0.4715f, -0.03f, 0.014f, 0.014f, 0.001f, 10, 2);
  pt(0xFFD8B050, L_BRASS); cy(0.19f, 0.448f, 0.13f, 0.014f, 0.011f, 0.15f, 10, 0); mb_beam(F_, v3(0.19f, 0.598f, 0.13f), v3(0.19f, 0.575f, 0.02f), 0.009f); for (int s = -1; s <= 1; s += 2) { cy(0.19f + s * 0.07f, 0.448f, 0.13f, 0.010f, 0.010f, 0.05f, 8, 0); mb_cyl_x(F_, v3(0.19f + s * 0.07f, 0.502f, 0.13f), 0.006f, 0.05f, 6, 3); }
  /* suszarka z talerzami i deska z chlebem */
  for (int k = 0; k < 5; k++) { pt(k & 1 ? 0xFFF2EEE4 : 0xFFDCE4EA, L_CHROME); mb_cyl_z(F_, v3(-0.13f, 0.515f, -0.09f + k * 0.034f), 0.062f, 0.007f, 16, 3); }
  pt(0xFFA87848, L_WOOD_LIGHT); rb(-0.46f, 0.448f, -0.14f, -0.22f, 0.462f, 0.02f, 0.005f); pt(0xFFB8783A, L_PLASTER); ball(-0.34f, 0.494f, -0.06f, 0.085f, 0.044f, 0.050f, 14);
  /* wiszące szafki z przeszkleniem */
  pt(0xFFD8E0CC, L_PAINT); rb(-0.5f, 0.82f, -0.02f, 0.5f, 1.24f, 0.17f, 0.006f); pt(0xFFE6ECDC, L_PAINT); rb(-0.52f, 1.235f, -0.045f, 0.52f, 1.262f, 0.17f, 0.006f);
  for (int k = 0; k < 4; k++) {
    float x = -0.485f + k * 0.245f;
    pt(0xFF26302E, L_CHROME); bx(x + 0.03f, 0.865f, -0.0235f, x + 0.205f, 1.195f, -0.021f);
    static const uint32_t C[4] = {0xFFE8E4DA, 0xFF9AB4C8, 0xFFD8A890, 0xFFE8D8A8};
    for (int r = 0; r < 2; r++) for (int q = 0; q < 3; q++) { pt(C[(k + r + q) & 3], L_PAINT); bx(x + 0.045f + q * 0.052f, 0.885f + r * 0.165f, -0.0262f, x + 0.085f + q * 0.052f, 0.945f + r * 0.165f + (q & 1) * 0.02f, -0.0242f); }
    pt(0xFFE6ECDC, L_PAINT); bx(x + 0.03f, 1.022f, -0.030f, x + 0.205f, 1.036f, -0.022f); bx(x, 0.84f, -0.034f, x + 0.03f, 1.22f, -0.020f); bx(x + 0.205f, 0.84f, -0.034f, x + 0.235f, 1.22f, -0.020f); bx(x, 0.84f, -0.034f, x + 0.235f, 0.868f, -0.020f); bx(x, 1.192f, -0.034f, x + 0.235f, 1.22f, -0.020f);
    pt(0xFFB8BCC2, L_CHROME); ball(x + (k & 1 ? 0.016f : 0.219f), 0.93f, -0.040f, 0.009f, 0.009f, 0.009f, 8);
  }
}
static void wardrobe(void) {
  uint32_t w = 0xFF96603A, d = 0xFFAE7446;
  pt(w, L_WOOD); for (int s = -1; s <= 1; s += 2) for (int q = 0; q < 2; q++) ball(s * 0.33f, 0.028f, q ? 0.10f : -0.12f, 0.030f, 0.030f, 0.030f, 8);
  rb(-0.38f, 0.05f, -0.17f, 0.38f, 1.08f, 0.16f, 0.010f); rb(-0.40f, 0.05f, -0.185f, 0.40f, 0.12f, 0.16f, 0.010f); rb(-0.415f, 1.07f, -0.205f, 0.415f, 1.12f, 0.16f, 0.016f); rb(-0.26f, 1.115f, -0.19f, 0.26f, 1.165f, -0.15f, 0.018f);
  pt(d, L_WOOD); rb(-0.365f, 0.14f, -0.185f, -0.005f, 1.05f, -0.165f, 0.008f); rb(0.005f, 0.14f, -0.185f, 0.365f, 1.05f, -0.165f, 0.008f);
  pt(0xFFC4D0D6, L_CHROME); rb(0.055f, 0.24f, -0.191f, 0.315f, 0.99f, -0.180f, 0.004f); /* lustro w drzwiach */
  pt(w, L_WOOD); rb(-0.315f, 0.24f, -0.193f, -0.055f, 0.56f, -0.180f, 0.010f); rb(-0.315f, 0.62f, -0.193f, -0.055f, 0.99f, -0.180f, 0.010f);
  pt(0xFFD8B050, L_BRASS); for (int s = -1; s <= 1; s += 2) { ball(s * 0.030f, 0.60f, -0.200f, 0.012f, 0.012f, 0.012f, 8); bx(s * 0.030f - 0.007f, 0.545f, -0.189f, s * 0.030f + 0.007f, 0.585f, -0.185f); }
  /* walizka i pudło na kapelusz na wierzchu */
  pt(0xFF8A5A34, L_LEATHER); rb(-0.32f, 1.12f, -0.11f, 0.02f, 1.22f, 0.12f, 0.012f); pt(0xFFD8B050, L_BRASS); bx(-0.25f, 1.165f, -0.113f, -0.225f, 1.19f, -0.109f); bx(-0.075f, 1.165f, -0.113f, -0.05f, 1.19f, -0.109f);
  pt(0xFFC8A8A0, L_PAINT); cy(0.20f, 1.12f, 0.01f, 0.11f, 0.11f, 0.09f, 20, 0); pt(0xFFB08C86, L_PAINT); cy(0.20f, 1.21f, 0.01f, 0.115f, 0.115f, 0.025f, 20, 3);
}
/* sofa (w = 0,46) i fotel (w = 0,24) w tym samym stylu: zawijane boki, poduchy, drewniane nóżki */
static void seat(float w, uint32_t c, int cushions) {
  pt(0xFF6A4226, L_WOOD); for (int k = 0; k < 4; k++) cy(k & 1 ? w - 0.05f : -w + 0.05f, 0, k & 2 ? 0.14f : -0.18f, 0.014f, 0.022f, 0.055f, 8, 1);
  pt(c, L_CLOTH); rb(-w, 0.05f, -0.20f, w, 0.155f, 0.18f, 0.020f);
  rb(-w + 0.02f, 0.10f, 0.075f, w - 0.02f, 0.455f, 0.19f, 0.045f); mb_cyl_x(F_, v3(0, 0.445f, 0.145f), 0.045f, 2 * w - 0.04f, 14, 3);
  for (int s = -1; s <= 1; s += 2) { rb(s * w - 0.055f, 0.08f, -0.205f, s * w + 0.055f, 0.315f, 0.18f, 0.030f); mb_cyl_z(F_, v3(s * w, 0.315f, -0.01f), 0.062f, 0.39f, 16, 3); pt(0xFFD8B050, L_BRASS); mb_cyl_z(F_, v3(s * w, 0.315f, -0.207f), 0.012f, 0.006f, 10, 3); pt(c, L_CLOTH); }
  float a = -w + 0.06f, cw = (2 * w - 0.12f) / cushions;
  for (int k = 0; k < cushions; k++) { rb(a + k * cw + 0.004f, 0.15f, -0.195f, a + (k + 1) * cw - 0.004f, 0.225f, 0.09f, 0.030f); rb(a + k * cw + 0.006f, 0.215f, 0.035f, a + (k + 1) * cw - 0.006f, 0.43f, 0.10f, 0.030f); }
}
static void sofa(void) {
  seat(0.44f, 0xFF5E7A5C, 2);
  pt(0xFFC8A048, L_CLOTH); rb(-0.36f, 0.225f, -0.06f, -0.20f, 0.375f, 0.02f, 0.035f); pt(0xFFA84438, L_CLOTH); rb(0.21f, 0.225f, -0.05f, 0.36f, 0.365f, 0.03f, 0.035f);
}
static void armchair(void) {
  seat(0.22f, 0xFF9A4A3A, 1);
  pt(0xFFF0E8D4, L_CLOTH); rb(-0.10f, 0.33f, 0.022f, 0.10f, 0.495f, 0.034f, 0.004f); rb(-0.10f, 0.485f, 0.03f, 0.10f, 0.497f, 0.19f, 0.004f); /* serwetka na oparciu */
}
static void dresser(void) {
  uint32_t w = 0xFF96603A;
  pt(w, L_WOOD); for (int k = 0; k < 4; k++) cy(k & 1 ? 0.30f : -0.30f, 0, k & 2 ? 0.10f : -0.13f, 0.014f, 0.024f, 0.08f, 8, 1);
  rb(-0.35f, 0.075f, -0.165f, 0.35f, 0.415f, 0.15f, 0.010f); rb(-0.37f, 0.41f, -0.185f, 0.37f, 0.44f, 0.16f, 0.008f);
  for (int r = 0; r < 3; r++) for (int s = 0; s < (r == 2 ? 2 : 1); s++) {
    float x0 = r == 2 ? (s ? 0.01f : -0.33f) : -0.33f, x1 = r == 2 ? (s ? 0.33f : -0.01f) : 0.33f, y = 0.095f + r * 0.105f;
    pt(0xFFAE7446, L_WOOD); rb(x0, y, -0.177f, x1, y + 0.095f, -0.160f, 0.007f);
    pt(0xFFD8B050, L_BRASS); for (int q = -1; q <= 1; q += 2) { float hx = r == 2 ? (x0 + x1) * 0.5f : q * 0.20f; mb_cyl_x(F_, v3(hx, y + 0.047f, -0.186f), 0.006f, 0.06f, 8, 3); if (r == 2) break; }
  }
  /* owalne lustro */
  pt(w, L_WOOD); for (int s = -1; s <= 1; s += 2) mb_beam(F_, v3(s * 0.235f, 0.44f, 0.12f), v3(s * 0.215f, 0.74f, 0.12f), 0.014f);
  { MB t; mb_init(&t); MB *keep = F_; F_ = &t; pt(w, L_WOOD); mb_cyl_z(F_, v3(0, 0, 0), 0.20f, 0.028f, 28, 3); pt(0xFFC4D0D6, L_CHROME); mb_cyl_z(F_, v3(0, 0, -0.012f), 0.178f, 0.012f, 28, 3); F_ = keep; mb_append_tf(F_, &t, m4_mul(m4_translate(0, 0.74f, 0.12f), m4_scale(1.0f, 1.25f, 1.0f))); mb_free(&t); }
  /* serwetka, flakony, ramka ze zdjęciem, szczotka */
  pt(0xFFF4EEE0, L_CLOTH); rb(-0.24f, 0.44f, -0.15f, 0.24f, 0.443f, 0.08f, 0.001f);
  pt(0xFFC88AA0, L_CHROME); cy(-0.17f, 0.443f, -0.04f, 0.024f, 0.020f, 0.05f, 12, 2); pt(0xFFD8B050, L_BRASS); ball(-0.17f, 0.505f, -0.04f, 0.012f, 0.014f, 0.012f, 8);
  pt(0xFF7AA0B8, L_CHROME); cy(-0.115f, 0.443f, -0.01f, 0.016f, 0.012f, 0.065f, 10, 2); pt(0xFFE8E4DA, L_CHROME); ball(-0.115f, 0.518f, -0.01f, 0.010f, 0.010f, 0.010f, 8);
  pt(0xFFD8B050, L_BRASS); rb(0.12f, 0.443f, -0.03f, 0.23f, 0.575f, -0.018f, 0.004f); pt(0xFFB8A488, L_NEWSPAPER); P_.uvs = 0.5f; bx(0.133f, 0.457f, -0.032f, 0.217f, 0.562f, -0.030f);
  pt(0xFF6A4226, L_WOOD); rb(0.0f, 0.443f, -0.12f, 0.10f, 0.455f, -0.095f, 0.004f);
}
static void floorlamp(void) {
  pt(0xFFB08A3A, L_BRASS); cy(0, 0, 0, 0.105f, 0.085f, 0.022f, 20, 3); cy(0, 0.022f, 0, 0.022f, 0.011f, 0.05f, 12, 0); cy(0, 0.07f, 0, 0.010f, 0.010f, 0.72f, 10, 0); ball(0, 0.40f, 0, 0.018f, 0.022f, 0.018f, 10); ball(0, 0.985f, 0, 0.012f, 0.016f, 0.012f, 8);
  pt(0xFFFFD890, L_CLOTH); P_.emis = 0.55f; cy(0, 0.76f, 0, 0.165f, 0.085f, 0.20f, 24, 0);
  pt(0xFFFFE8B8, L_WHITE); P_.emis = 0.95f; ball(0, 0.82f, 0, 0.032f, 0.040f, 0.032f, 10);
  pt(0xFFB8863A, L_CLOTH); P_.emis = 0.15f; cy(0, 0.735f, 0, 0.167f, 0.167f, 0.026f, 24, 0); /* frędzle */
}
static void coatrack(void) {
  pt(0xFF7A4A2A, L_WOOD); cy(0, 0, 0, 0.15f, 0.12f, 0.03f, 20, 3); cy(0, 0.03f, 0, 0.022f, 0.016f, 0.94f, 12, 2); ball(0, 0.985f, 0, 0.026f, 0.026f, 0.026f, 10);
  for (int k = 0; k < 4; k++) { float a = k * 1.5708f + 0.4f, x = cosf(a), z = sinf(a); pt(0xFFB08A3A, L_BRASS); mb_beam(F_, v3(0, 0.88f, 0), v3(x * 0.10f, 0.915f, z * 0.10f), 0.007f); ball(x * 0.10f, 0.922f, z * 0.10f, 0.011f, 0.011f, 0.011f, 8); }
  /* prochowiec i kapelusz */
  { float a = 0.4f, x = cosf(a) * 0.095f, z = sinf(a) * 0.095f; MbRing r[5] = {{0.27f, x, z, 0.105f, 0.080f}, {0.45f, x, z, 0.095f, 0.070f}, {0.68f, x, z, 0.085f, 0.060f}, {0.84f, x, z, 0.075f, 0.050f}, {0.90f, x, z, 0.028f, 0.024f}}; pt(0xFF9A8258, L_CLOTH); mb_loft(F_, r, 5, 18, 2, 2); }
  { float a = 0.4f + 3.1416f, x = cosf(a) * 0.105f, z = sinf(a) * 0.105f; pt(0xFF4A4440, L_CLOTH); cy(x, 0.928f, z, 0.092f, 0.092f, 0.008f, 22, 3); cy(x, 0.936f, z, 0.056f, 0.046f, 0.062f, 18, 2); pt(0xFF1E1A18, L_CLOTH); cy(x, 0.937f, z, 0.0575f, 0.0565f, 0.016f, 18, 0); }
}
static void cabinet(void) { /* dwie blaszane szafy na akta, po cztery szuflady */
  for (int k = 0; k < 2; k++) {
    float x = k ? 0.235f : -0.235f, w = 0.225f; uint32_t c = k ? 0xFF6E7A64 : 0xFF7A7F6A;
    pt(0xFF22241E, L_METAL); bx(x - w + 0.02f, 0, -0.17f, x + w - 0.02f, 0.03f, 0.18f);
    pt(c, L_PAINT); rb(x - w, 0.03f, -0.20f, x + w, 0.74f, 0.20f, 0.006f);
    for (int r = 0; r < 4; r++) {
      float y = 0.045f + r * 0.172f, pull = k == 0 && r == 2 ? 0.075f : 0; /* jedna szuflada niedosunięta */
      if (pull > 0) { pt(0xFFE4D8B8, L_NEWSPAPER); bx(x - w + 0.03f, y + 0.03f, -0.20f - pull, x + w - 0.03f, y + 0.135f, -0.20f); }
      pt(c, L_PAINT); rb(x - w + 0.012f, y, -0.216f - pull, x + w - 0.012f, y + 0.162f, -0.200f - pull, 0.005f);
      pt(0xFFB8BCC2, L_CHROME); mb_cyl_x(F_, v3(x, y + 0.062f, -0.232f - pull), 0.007f, 0.09f, 8, 3); bx(x - 0.042f, y + 0.055f, -0.232f - pull, x - 0.036f, y + 0.069f, -0.214f - pull); bx(x + 0.036f, y + 0.055f, -0.232f - pull, x + 0.042f, y + 0.069f, -0.214f - pull);
      pt(0xFFB08A3A, L_BRASS); bx(x - 0.05f, y + 0.100f, -0.2185f - pull, x + 0.05f, y + 0.138f, -0.2150f - pull); pt(0xFFF2EAD4, L_NEWSPAPER); P_.uvs = 0.8f; bx(x - 0.043f, y + 0.105f, -0.2200f - pull, x + 0.043f, y + 0.133f, -0.2180f - pull);
    }
  }
  pt(0xFFB89A6A, L_CLOTH); rb(-0.40f, 0.74f, -0.12f, -0.16f, 0.90f, 0.10f, 0.004f); pt(0xFFF2EAD6, L_NEWSPAPER); bx(-0.33f, 0.785f, -0.1215f, -0.23f, 0.845f, -0.119f);
  static const uint32_t T[4] = {0xFFC8A870, 0xFFE0D6BC, 0xFFB88A5A, 0xFFE8E0CC};
  for (int k = 0; k < 6; k++) { pt(T[k & 3], L_CLOTH); bx(0.10f + (k & 1) * 0.010f, 0.74f + k * 0.011f, -0.13f + (k % 3) * 0.008f, 0.33f + (k & 1) * 0.010f, 0.75f + k * 0.011f, 0.09f + (k % 3) * 0.008f); }
}
void furniture_build(int md, MB *out) {
  F_ = out;
  switch (md) {
    case MD_STOVE: stove(); break; case MD_SINK: sink(); break; case MD_WARDROBE: wardrobe(); break; case MD_COUCH: sofa(); break;
    case MD_ARMCHAIR: armchair(); break; case MD_DRESSER: dresser(); break; case MD_FLOORLAMP: floorlamp(); break; case MD_COATRACK: coatrack(); break;
    case MD_CABINET: cabinet(); break;
  }
}
