/* Modele rekwizytów (low-poly, fazowane krawędzie). Jednostka = 1 kafel ≈ 1,9 m; człowiek ≈ 0,93. */
#include "assets.h"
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
static void m_newsstand(void) {
  PNT(0xFF2E4A36, L_WHITE);
  rbx(-0.3f, 0, -0.2f, 0.3f, 0.5f, 0.2f, 0.02f);
  rbx(-0.33f, 0.5f, -0.24f, 0.33f, 0.54f, 0.24f, 0.01f);
  PNT(0xFFFFFFFF, L_NEWSPAPER);
  mb_quad(M_, v3(-0.26f, 0.32f, -0.21f), v3(0.26f, 0.32f, -0.21f), v3(0.26f, 0.48f, -0.17f), v3(-0.26f, 0.48f, -0.17f), 0, 0, 1, 1);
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
  PNT(0xFF2A8A4A, L_WHITE); P_.emis = 0.6f;
  mb_cyl_x(M_, v3(0.38f, 0.6f, 0.06f), 0.04f, 0.18f, 10, 3);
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
  PNT(0xFF3A2818, L_WOOD); box(-0.31f, 0.995f, -0.100f, 0.31f, 1.465f, -0.078f);
  PNT(0xFFFFFFFF, L_PAINTING);
  mb_quad(M_, v3(0.32f, 0.985f, -0.102f), v3(-0.32f, 0.985f, -0.102f), v3(-0.32f, 1.475f, -0.102f), v3(0.32f, 1.475f, -0.102f), 0.003f, 0.003f, 0.497f, 0.497f);
}
static void m_crate(void) {
  PNT(0xFFFFFFFF, L_CRATE); P_.uvs = 1.0f;
  float s = 0.27f;
  /* każda ściana z całą teksturą */
  V3 c[8] = {v3(-s, 0, -s), v3(s, 0, -s), v3(s, 2 * s, -s), v3(-s, 2 * s, -s), v3(-s, 0, s), v3(s, 0, s), v3(s, 2 * s, s), v3(-s, 2 * s, s)};
  mb_quad(M_, c[1], c[0], c[3], c[2], 0, 0, 1, 1);
  mb_quad(M_, c[4], c[5], c[6], c[7], 0, 0, 1, 1);
  mb_quad(M_, c[0], c[4], c[7], c[3], 0, 0, 1, 1);
  mb_quad(M_, c[5], c[1], c[2], c[6], 0, 0, 1, 1);
  mb_quad(M_, c[3], c[7], c[6], c[2], 0, 0, 1, 1);
}
static int scan_model(const char *name, MB *out);
static void m_crates(void) {
  MB *save = M_;
  MB t; mb_init(&t);
  M_ = &t; if (!scan_model("CRATE", &t)) m_crate(); M_ = save;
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
static void m_machine(void) {
  PNT(0xFF3A4A3E, L_METAL);
  rbx(-0.4f, 0, -0.3f, 0.4f, 0.7f, 0.3f, 0.03f);
  PNT(0xFF55595E, L_METAL);
  mb_cyl_x(M_, v3(0, 0.8f, 0), 0.12f, 0.7f, 12, 3);
  cyl(0.3f, 0.7f, 0.15f, 0.04f, 0.04f, 0.5f, 8, 2);
  PNT(0xFFE8E2D4, L_WHITE);
  mb_cyl_z(M_, v3(-0.2f, 0.5f, -0.31f), 0.06f, 0.02f, 12, 3);
  PNT(0xFFA02A1E, L_WHITE); P_.emis = 0.8f;
  sph(0.2f, 0.55f, -0.31f, 0.025f, 0.025f, 0.025f, 6);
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
static void m_phone(void) {
  PNT(0xFF3A2414, L_WOOD);
  rbx(-0.25f, 0, -0.25f, 0.25f, 1.2f, 0.25f, 0.03f);
  PNT(0xFF2A3040, L_WINDOW);
  mb_quad(M_, v3(-0.2f, 0.4f, -0.255f), v3(0.2f, 0.4f, -0.255f), v3(0.2f, 1.05f, -0.255f), v3(-0.2f, 1.05f, -0.255f), 0, 0, 1, 1);
  PNT(0xFFE8E2D4, L_WHITE); P_.emis = 0.8f;
  box(-0.2f, 1.08f, -0.26f, 0.2f, 1.16f, -0.25f);
}
static void m_radio(void) {
  PNT(0xFF5A3A1E, L_WOOD_LIGHT);
  rbx(-0.12f, 0, -0.07f, 0.12f, 0.22f, 0.07f, 0.02f);
  sph(0, 0.22f, 0, 0.12f, 0.08f, 0.07f, 10);
  PNT(0xFFD8B460, L_CLOTH); P_.emis = 0.2f;
  mb_quad(M_, v3(0.08f, 0.06f, -0.075f), v3(-0.08f, 0.06f, -0.075f), v3(-0.08f, 0.22f, -0.075f), v3(0.08f, 0.22f, -0.075f), 0, 0, 1, 1);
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
  PNT(0xFF5A3A22, L_WOOD_LIGHT);
  box(-0.5f, 0, -0.2f, 0.5f, 0.52f, 0.2f);
  PNT(0xFF2A1A10, L_WOOD);
  rbx(-0.52f, 0.52f, -0.22f, 0.52f, 0.56f, 0.22f, 0.01f);
  PNT(0xFFC8A040, L_BRASS);
  rbx(0.1f, 0.56f, -0.1f, 0.38f, 0.74f, 0.12f, 0.02f);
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
static void m_tank(void) {
  PNT(0xFF4A3A2A, L_BARREL); P_.uvs = 1.0f;
  cyl(0, 0.6f, 0, 0.6f, 0.6f, 0.9f, 16, 0);
  PNT(0xFF2A2420, L_ROOF);
  cyl(0, 1.5f, 0, 0.65f, 0.0f, 0.4f, 16, 1);
  PNT(0xFF22252A, L_METAL);
  for (int i = 0; i < 4; i++) {
    float a = i * 1.5708f + 0.78f;
    box(cosf(a) * 0.45f - 0.03f, 0, sinf(a) * 0.45f - 0.03f, cosf(a) * 0.45f + 0.03f, 0.62f, sinf(a) * 0.45f + 0.03f);
  }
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
  PNT(0xFF3E4A44, L_METAL); rbx(-0.5f, 0, -0.2f, 0.5f, 1.15f, 0.2f, 0.01f);
  for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) {
    float x = -0.48f + c * 0.242f, y = 0.06f + r * 0.36f;
    PNT((r * 4 + c) % 5 == 2 ? 0xFF5A6A60 : 0xFF50605A, L_METAL); box(x, y, 0.2f, x + 0.23f, y + 0.34f, 0.212f);
    PNT(0xFFC8A040, L_BRASS); box(x + 0.09f, y + 0.25f, 0.212f, x + 0.15f, y + 0.29f, 0.216f); mb_cyl_z(M_, v3(x + 0.19f, y + 0.15f, 0.214f), 0.014f, 0.012f, 8, 3);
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
static unsigned char *scanB; static int scanN_;
static uint32_t le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void scans_open(void) {
  int len = 0; const unsigned char *d = kx_asset("modele.bin", &len);
  scanB = d && len > 4 ? kx_inflate(d + 4, len - 4, (int)le32(d) + 64, &scanN_) : NULL;
  if (scanB && (scanN_ != (int)le32(d) || memcmp(scanB, "MOD1", 4))) { kx_jpg_free(scanB); scanB = NULL; }
}
static int scan_model(const char *name, MB *out) {
  if (!scanB) return 0;
  for (const unsigned char *p = scanB + 8, *end = scanB + scanN_; p + 32 <= end;) {
    int layer = (int)le32(p + 16), fl = (int)le32(p + 20), nv = (int)le32(p + 24), ni = (int)le32(p + 28);
    const unsigned char *P = p + 32, *N = P + nv * 6, *T = N + nv * 3, *E = T + nv * 4, *I = E + nv, *nx = I + ni * 2;
    if (nv < 0 || ni < 0 || nx > end) return 0;
    if (strncmp((const char *)p, name, 16)) { p = nx; continue; }
    for (int side = 0; side < (fl & 1 ? 2 : 1); side++) { /* liście widać z obu stron */
      Vert *v = mb_push(out, ni);
      for (int k = 0; k < ni; k++) {
        int o = side ? k - k % 3 + 2 - k % 3 : k, i = I[o * 2] | I[o * 2 + 1] << 8; Vert *q = &v[k];
        memset(q, 0, sizeof *q);
        for (int c = 0; c < 3; c++) { q->p[c] = (int16_t)(P[i * 6 + c * 2] | P[i * 6 + c * 2 + 1] << 8) / 8192.0f; q->n[c] = (int8_t)N[i * 3 + c] / 127.0f * (side ? -1 : 1); }
        for (int c = 0; c < 2; c++) q->uv[c] = (T[i * 4 + c * 2] | T[i * 4 + c * 2 + 1] << 8) / 65535.0f;
        q->uv[2] = (float)(L_PROP0 + layer); q->c[0] = q->c[1] = q->c[2] = 255; q->c[3] = E[i]; q->flags = fl & 1 ? VF_ALPHATEST : 0;
      }
    }
    return 1;
  }
  return 0;
}
/* Karoserie (tools/props/auta.py): jedna siatka na model, barwę i materiał części nadaje tabela.
 * part: 1 = sam lakier (biały, barwa z r_draw), 2 = reszta bez szyb, 4 = szyby (r_draw_glass); 3 = lakier w kolorze paint i reszta. */
static unsigned char *carB; static int carBn;
int car_part(const char *name, int part, uint32_t paint, unsigned mask, MB *out) {
  static const struct { uint32_t col; int layer; float emis; } SL[32] = {
    {0xFFFFFFFF, L_CARPAINT, 0}, {0xFF121214, L_CARPAINT, 0}, {0xFFE8ECF2, L_CHROME, 0}, {0xFF141A20, L_CARPAINT, 0}, {0xFF262523, L_WHITE, 0}, {0xFF121212, L_WHITE, 0}, {0xFFFFFFFF, L_LEATHER, 0},
    {0xFFFFF6DC, L_CARPAINT, 0.03f}, {0xFF9A1210, L_CARPAINT, 0.03f}, {0xFFFFFFFF, L_WOOD_LIGHT, 0}, {0xFFE6E0D0, L_CARPAINT, 0}, {0xFF26262A, L_CLOTH, 0}, {0xFFF0C468, L_CARPAINT, 0.10f}, {0xFFB01410, L_CARPAINT, 0.05f}, {0xFFA89878, L_CLOTH, 0}, {0xFFE8DCB8, L_WHITE, 0.03f},
    [16 + 1] = {0xFF1E1D1C, L_METAL, 0}, {0xFFE8ECF2, L_CHROME, 0}, {0xFF242424, L_METAL, 0}, {0xFF1C1B1A, L_WHITE, 0}, {0xFFC09A4C, L_BRASS, 0}, {0xFFB8BABC, L_METAL, 0}, {0xFF8E2418, L_CLOTH, 0},
    {0xFF7A5038, L_METAL, 0}, {0xFF2A2521, L_WHITE, 0}, {0xFF565A5C, L_METAL, 0}, {0xFF3E5348, L_CARPAINT, 0}};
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
      if (pn == CP_ENGINE) s += 16;
      Vert *v = mb_push(out, 3); uint32_t c = s == 0 ? paint : SL[s].col;
      int ax = 0; { float n[3] = {0}; for (int j = 0; j < 3; j++) { int i = I[(k + j) * 2] | I[(k + j) * 2 + 1] << 8; for (int e = 0; e < 3; e++) n[e] += (int8_t)N[i * 3 + e]; } for (int e = 1; e < 3; e++) if (fabsf(n[e]) > fabsf(n[ax])) ax = e; }
      for (int j = 0; j < 3; j++) {
        int i = I[(k + j) * 2] | I[(k + j) * 2 + 1] << 8; Vert *q = &v[j]; memset(q, 0, sizeof *q);
        for (int e = 0; e < 3; e++) { q->p[e] = (int16_t)(P[i * 6 + e * 2] | P[i * 6 + e * 2 + 1] << 8) / 8192.0f; q->n[e] = (int8_t)N[i * 3 + e] / 127.0f; }
        float ao = sqrtf(A[i] / 255.0f); ao = 0.12f + 0.88f * ao;
        if (SL[s].layer == L_CHROME) { q->uv[0] = 0.1f; q->uv[1] = 0.02f; } else { float us = SL[s].layer == L_CLOTH ? 6.0f : SL[s].layer == L_LEATHER ? 1.6f : 3.0f; q->uv[0] = q->p[ax == 0 ? 2 : 0] * us; q->uv[1] = q->p[ax == 1 ? 2 : 1] * us; }
        q->uv[2] = (float)SL[s].layer; for (int e = 0; e < 3; e++) q->c[e] = (uint8_t)(((c >> (16 - 8 * e)) & 255) * ao); q->c[3] = (uint8_t)(SL[s].emis * 255);
      }
    }
    return 1;
  }
  return 0;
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
  [MD_DRESSER] = "DRESSER", [MD_WARDROBE] = "WARDROBE", [MD_CRATE] = "CRATE", [MD_BARREL] = "BARREL", [MD_CHANDELIER] = "CHANDELIER", [MD_CEILLAMP] = "CEILLAMP",
  [MD_PLANT] = "PLANT", [MD_HYDRANT] = "HYDRANT", [MD_TRASH] = "TRASH"};
void models_build(void) {
  scans_open();
  void (*fn[MD_COUNT])(void) = {
    m_lamp, m_hydrant, m_trash, m_bench, m_newsstand, m_table, m_chair, m_bar, m_stool, m_shelf,
    m_piano, m_desk, m_bookcase, m_fireplace, m_crate, m_crates, m_barrel, m_vat, m_pew, m_altar,
    m_bed, m_fence, m_bars, m_machine, m_tree, m_plant, m_car, m_truck, m_chandelier, m_candle,
    m_mailbox, m_phone, m_radio, m_gramophone, m_counter, m_safe, m_ring, m_tank, m_ceillamp,
    m_sofa, m_boat, m_ledger, m_photo, m_money, m_bottle, m_briefcase, m_sconce,
    m_upbass, m_drumkit, m_mic, m_boxring, m_roulette, m_chalkboard, m_sax, m_clock, m_lockers};
  for (int i = 0; i < MD_COUNT; i++) {
    mb_init(&MODEL_MB[i]);
    M_ = &MODEL_MB[i];
    mb_paint(0xFFFFFFFF, L_WHITE);
    if (SCAN_OF[i] && scan_model(SCAN_OF[i], M_)) { /* gotowe */ } else if (fn[i]) fn[i](); else furniture_build(i, M_);
    MODELS[i] = gm_upload(&MODEL_MB[i]);
    if (KX_ENV("KX_MESHSTAT")) printf("[model] %d tr %d  x %.2f..%.2f  y %.2f..%.2f  z %.2f..%.2f\n", i, MODEL_MB[i].n / 3, MODELS[i].bmin[0], MODELS[i].bmax[0], MODELS[i].bmin[1], MODELS[i].bmax[1], MODELS[i].bmin[2], MODELS[i].bmax[2]);
  }
  mb_paint(0xFFFFFFFF, L_WHITE);
  kx_jpg_free(scanB); scanB = NULL;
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
