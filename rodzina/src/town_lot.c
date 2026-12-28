/* Place i atrakcje miasta: stacje benzynowe, parkingi, lotnisko z samolotami, tor wyścigów z końmi, wesołe miasteczko.
 * Obiekty stoją w opisie mapy jako „deco” (tools/miasto.py). Lokalnie: front ku +z, x w prawo; wysokości w kaflach (1 = ok. 1,9 m). */
#include "town_int.h"
#include "miasto.h"

static void box(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box_faces(O, v3(x0, y0, z0), v3(x1, y1, z1), 63 & ~4); }
static void boxa(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(O, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void two(V3 a, V3 b, V3 c, V3 d) { mb_quad_world(O, a, b, c, d); mb_quad_world(O, b, a, d, c); }
static void sign(float x, float y0, float y1, float z, float w, int back, int sg) {
  const float fr = w < 0.5f ? 0.008f : 0.03f; /* szyld frontem do +z (back: do -z) */
  Face f = back ? (Face){x + w / 2, z, -1, 0, 0, -1} : (Face){x - w / 2, z, 1, 0, 0, 1};
  mb_paint(0xFF2A2C30, L_METAL); boxa(x - w / 2 - fr, y0 - fr, z - (back ? 0 : 0.04f), x + w / 2 + fr, y1 + fr, z + (back ? 0.04f : 0));
  sign_quad(&f, w / 2, w, y0, y1, 0.01f, sg);
}
static void glasswall(float x0, float y0, float x1, float y1, float z, int back) { /* okno w lokalnej ścianie */
  mb_paint(0xFFFFFFFF, L_WINDOW); P_.emis = 0.35f; P_.flags = VF_WINDOWS | VF_NIGHT;
  if (back) mb_quad(O, v3(x1, y0, z), v3(x0, y0, z), v3(x0, y1, z), v3(x1, y1, z), 0, 0, 1, 1); else mb_quad(O, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), 0, 0, 1, 1);
}
static void doorway(float x, float w, float h, float z, int back) {
  door_paint(0xFFFFFFFF);
  if (back) mb_quad(O, v3(x + w / 2, 0, z), v3(x - w / 2, 0, z), v3(x - w / 2, h, z), v3(x + w / 2, h, z), 0, 0, 1, 1); else mb_quad(O, v3(x - w / 2, 0, z), v3(x + w / 2, 0, z), v3(x + w / 2, h, z), v3(x - w / 2, h, z), 0, 0, 1, 1);
}

/* ---------------------------------------------------------------- stacja benzynowa: 12 x 7 */
static const float PUMP[2][2] = {{-2.1f, 1.0f}, {-0.3f, 1.0f}};
static void ring(float x, float z, float r, float y0, float y1, float bev, int sg) { /* opaska z fazą */
  mb_cyl(O, v3(x, y0, z), r - bev, r, bev, sg, 2); mb_cyl(O, v3(x, y0 + bev, z), r, r, y1 - y0 - 2 * bev, sg, 0); mb_cyl(O, v3(x, y1 - bev, z), r, r - bev, bev, sg, 1);
}
static void curved(float x, float z, float r, float a0, float a1, float y0, float y1, float th) { /* wygięta blacha na walcu */
  int n = 10; for (int k = 0; k < n; k++) {
    float a = a0 + (a1 - a0) * k / n, b = a0 + (a1 - a0) * (k + 1) / n; V3 p = v3(x + sinf(a) * (r + th), y0, z + cosf(a) * (r + th)), q = v3(x + sinf(b) * (r + th), y0, z + cosf(b) * (r + th)), P = p, Q = q; P.y = Q.y = y1;
    mb_quad(O, p, q, Q, P, 0, 0, 0.2f, 0.4f); V3 pi = v3(x + sinf(a) * r, y1, z + cosf(a) * r), qi = v3(x + sinf(b) * r, y1, z + cosf(b) * r); mb_quad(O, P, Q, qi, pi, 0, 0, 0.1f, 0.02f);
  }
  for (int e = 0; e < 2; e++) { float a = e ? a1 : a0; V3 o = v3(x + sinf(a) * (r + th), 0, z + cosf(a) * (r + th)), i_ = v3(x + sinf(a) * (r - 0.002f), 0, z + cosf(a) * (r - 0.002f)), A = e ? o : i_, B = e ? i_ : o; mb_quad(O, v3(A.x, y0, A.z), v3(B.x, y0, B.z), v3(B.x, y1, B.z), v3(A.x, y1, A.z), 0, 0, 0.02f, 0.4f); }
}
static void pump(float x, float z, int lod) { /* dystrybutor ze szklanym cylindrem na górze */
  int sg = lod ? 8 : 32;
  if (lod) {
    mb_paint(0xFFB02A20, L_CARPAINT); mb_cyl(O, v3(x, 0.08f, z), 0.155f, 0.140f, 0.10f, sg, 0); mb_cyl(O, v3(x, 0.18f, z), 0.120f, 0.120f, 0.62f, sg, 0); mb_cyl(O, v3(x, 1.225f, z), 0.135f, 0.120f, 0.045f, sg, 3);
    mb_paint(0xFFE8E2D4, L_CARPAINT); mb_cyl(O, v3(x, 0.80f, z), 0.145f, 0.145f, 0.035f, sg, 3);
    mb_paint(0xFFE8A030, L_CHROME); P_.emis = 0.10f; mb_cyl(O, v3(x, 0.835f, z), 0.095f, 0.095f, 0.39f, sg, 0); /* z bliska: benzyna, szkło, wąż i pistolet z stacja.c */
    mb_paint(0xFFFFF4DC, L_WHITE); P_.emis = 0.55f; P_.flags = VF_NIGHT; mb_sphere(O, v3(x, 1.385f, z), 0.125f, 0.125f, 0.075f, sg);
    mb_paint(0xFFB02A20, L_PAINT); mb_cyl_z(O, v3(x, 1.385f, z), 0.060f, 0.156f, 12, 3);
    return;
  }
  const uint32_t RED = 0xFF9E231B, IVORY = 0xFFE6DFCE;
  mb_paint(0xFF2C2C2E, L_METAL); mb_cyl(O, v3(x, 0.078f, z), 0.168f, 0.168f, 0.012f, sg, 2); for (int k = 0; k < 6; k++) { float a = k * 1.0472f + 0.3f; mb_cyl(O, v3(x + sinf(a) * 0.158f, 0.090f, z + cosf(a) * 0.158f), 0.0065f, 0.0060f, 0.007f, 6, 2); } /* kołnierz na śrubach */
  mb_paint(RED, L_CARPAINT); ring(x, z, 0.150f, 0.090f, 0.150f, 0.010f, sg); mb_cyl(O, v3(x, 0.150f, z), 0.139f, 0.120f, 0.030f, sg, 0); mb_cyl(O, v3(x, 0.180f, z), 0.120f, 0.120f, 0.610f, sg, 0);
  for (int k = 0; k < 26; k++) { float a = 0.62f + k * (2 * PI_F - 1.24f) / 25; mb_beam(O, v3(x + sinf(a) * 0.1205f, 0.200f, z + cosf(a) * 0.1205f), v3(x + sinf(a) * 0.1205f, 0.440f, z + cosf(a) * 0.1205f), 0.0042f); } /* żłobkowany cokół */
  curved(x, z, 0.1200f, -0.56f, 0.56f, 0.200f, 0.440f, 0.004f); /* klapa serwisowa */
  mb_paint(0xFFB8BCC0, L_CHROME); ring(x, z, 0.1235f, 0.176f, 0.190f, 0.003f, sg); ring(x, z, 0.1245f, 0.450f, 0.464f, 0.003f, sg); ring(x, z, 0.1245f, 0.634f, 0.648f, 0.003f, sg);
  mb_cyl_z(O, v3(x + 0.045f, 0.330f, z + 0.121f), 0.009f, 0.012f, 12, 1); for (int k = 0; k < 2; k++) mb_cyl(O, v3(x - 0.064f, 0.235f + k * 0.140f, z + 0.107f), 0.0045f, 0.0045f, 0.030f, 8, 3); /* zamek i zawiasy */
  mb_paint(IVORY, L_CARPAINT); mb_cyl(O, v3(x, 0.464f, z), 0.1215f, 0.1215f, 0.170f, sg, 0); ring(x, z, 0.146f, 0.786f, 0.836f, 0.008f, sg); mb_cyl(O, v3(x, 0.770f, z), 0.121f, 0.138f, 0.017f, sg, 0);
  for (int b = 0; b < 2; b++) sign(x, 0.694f, 0.738f, z + (b ? -0.124f : 0.124f), 0.104f, b, 37); /* cena */
  mb_paint(0xFFF4F0E6, L_PAINT); for (int k = 1; k < 10; k++) mb_cyl(O, v3(x, 0.837f + k * 0.0372f, z), 0.0868f, 0.0868f, k == 5 ? 0.004f : 0.002f, 18, 0); /* podziałka: galony */
  for (int k = 0; k < 4; k++) { float a = k * PI_F / 2 + PI_F / 4, X = x + sinf(a) * 0.114f, Z = z + cosf(a) * 0.114f; mb_paint(0xFFB8BCC0, L_CHROME); mb_cyl(O, v3(X, 0.834f, Z), 0.0065f, 0.0065f, 0.392f, 8, 0); mb_cyl(O, v3(X, 0.836f, Z), 0.0105f, 0.0105f, 0.008f, 6, 2); mb_cyl(O, v3(X, 1.214f, Z), 0.0105f, 0.0105f, 0.010f, 6, 3); }
  mb_paint(RED, L_CARPAINT); ring(x, z, 0.132f, 1.224f, 1.256f, 0.007f, sg); mb_cyl(O, v3(x, 1.256f, z), 0.122f, 0.040f, 0.026f, sg, 0); mb_paint(0xFFB8BCC0, L_CHROME); mb_cyl(O, v3(x, 1.278f, z), 0.040f, 0.036f, 0.016f, 18, 2);
  /* ręczna pompa z boku: przegub, dźwignia, gałka */
  mb_paint(0xFF3A3C40, L_METAL); mb_cyl_x(O, v3(x - 0.130f, 0.300f, z), 0.022f, 0.030f, 14, 3); mb_beam(O, v3(x - 0.143f, 0.300f, z), v3(x - 0.176f, 0.640f, z - 0.030f), 0.0065f); mb_paint(0xFF1A1210, L_WOOD); mb_cyl(O, v3(x - 0.176f, 0.625f, z - 0.030f), 0.012f, 0.014f, 0.085f, 10, 3);
  mb_paint(0xFFC9A050, L_BRASS); mb_cyl_x(O, v3(x + 0.165f, 0.808f, z), 0.0125f, 0.060f, 14, 3); mb_cyl_x(O, v3(x + 0.150f, 0.808f, z), 0.019f, 0.010f, 6, 3); mb_cyl(O, v3(x + 0.196f, 0.784f, z), 0.0125f, 0.0125f, 0.036f, 14, 3); /* króciec węża */
  mb_paint(0xFFB8BCC0, L_CHROME); mb_rbox(O, v3(x - 0.026f, 0.474f, z + 0.110f), v3(x + 0.026f, 0.594f, z + 0.127f), 0.004f); /* hak pistoletu */
  for (int s = -1; s <= 1; s += 2) { V3 q = v3(x + s * 0.0165f, 0.545f, z + 0.122f); static const float HK[5][2] = {{0.531f, 0.150f}, {0.523f, 0.176f}, {0.523f, 0.196f}, {0.533f, 0.209f}, {0.549f, 0.212f}}; for (int k = 0; k < 5; k++) { V3 p = v3(q.x, HK[k][0], z + HK[k][1]); mb_beam(O, q, p, 0.0036f); q = p; } }
  mb_paint(0xFFFFF4DC, L_WHITE); P_.emis = 0.55f; P_.flags = VF_NIGHT; mb_sphere(O, v3(x, 1.395f, z), 0.115f, 0.115f, 0.070f, 24);
  mb_paint(RED, L_PAINT); P_.emis = 0.15f; mb_cyl_z(O, v3(x, 1.395f, z), 0.066f, 0.146f, 28, 3); mb_paint(IVORY, L_PAINT); P_.emis = 0.4f; P_.flags = VF_NIGHT; mb_cyl_z(O, v3(x, 1.395f, z), 0.050f, 0.149f, 24, 3);
  for (int b = 0; b < 2; b++) { Face f = b ? (Face){x + 0.05f, z - 0.0750f, -1, 0, 0, -1} : (Face){x - 0.05f, z + 0.0750f, 1, 0, 0, 1}; sign_quad(&f, 0.05f, 0.112f, 1.380f, 1.410f, 0.002f, 30); }
}
static void gas_build(int lod) {
  mb_paint(0xFF9A9892, L_CONCRETE); P_.uvs = 0.35f; mb_quad_world(O, v3(-5.9f, 0.008f, 3.5f), v3(5.9f, 0.008f, 3.5f), v3(5.9f, 0.008f, -1.2f), v3(-5.9f, 0.008f, -1.2f));
  mb_paint(0xFFF8F4EC, L_TERRACOTTA); P_.uvs = 0.6f; box(-3.4f, 0, -3.4f, 1.0f, 1.55f, -1.3f); box(1.0f, 0, -3.4f, 4.5f, 1.68f, -1.15f); /* biuro i stanowisko warsztatowe */
  mb_paint(0xFFB02A20, L_CARPAINT); box(-3.44f, 1.02f, -3.44f, 1.0f, 1.12f, -1.27f); boxa(-3.46f, 1.55f, -3.46f, 1.02f, 1.66f, -1.24f); boxa(0.98f, 1.68f, -3.46f, 4.56f, 1.80f, -1.09f); box(1.0f, 1.40f, -3.42f, 4.53f, 1.48f, -1.12f);
  mb_paint(0xFF5A5450, L_ROOF); boxa(-3.3f, 1.60f, -3.3f, 0.95f, 1.62f, -1.4f);
  glasswall(-3.2f, 0.36f, -1.75f, 0.98f, -1.285f, 0); glasswall(-0.55f, 0.36f, 0.85f, 0.98f, -1.285f, 0); doorway(-1.15f, 0.52f, 1.0f, -1.283f, 0);
  mb_paint(0xFF6A7A70, L_GARAGE); mb_quad(O, v3(1.45f, 0, -1.135f), v3(4.05f, 0, -1.135f), v3(4.05f, 1.32f, -1.135f), v3(1.45f, 1.32f, -1.135f), 0, 0, 2, 1);
  /* wiata na dwóch słupach */
  mb_paint(0xFFF0ECE4, L_PAINT); boxa(-3.8f, 1.70f, -1.3f, 1.4f, 1.86f, 1.45f); mb_paint(0xFFB02A20, L_CARPAINT); boxa(-3.83f, 1.74f, -1.27f, 1.43f, 1.82f, 1.48f);
  mb_paint(0xFFF0ECE4, L_PAINT); mb_cyl(O, v3(-3.0f, 0.08f, 1.0f), 0.075f, 0.065f, 1.62f, 10, 0); mb_cyl(O, v3(0.6f, 0.08f, 1.0f), 0.075f, 0.065f, 1.62f, 10, 0);
  mb_paint(0xFFC8C4BC, L_CONCRETE); mb_rbox(O, v3(-3.35f, 0, 0.72f), v3(0.95f, 0.08f, 1.28f), 0.02f);
  sign(-1.2f, 1.90f, 2.32f, 1.45f, 2.9f, 0, 30);
  for (int k = 0; k < 2; k++) pump(PUMP[k][0], PUMP[k][1], lod);
  /* wysoki szyld na słupie */
  mb_paint(0xFFE8E2D4, L_PAINT); mb_cyl(O, v3(-5.3f, 0, 2.9f), 0.075f, 0.055f, 3.0f, 10, 0); mb_paint(0xFFB02A20, L_CARPAINT); mb_cyl_z(O, v3(-5.3f, 3.45f, 2.9f), 0.66f, 0.12f, lod ? 12 : 28, 3); mb_paint(0xFFF4F0E6, L_PAINT); mb_cyl_z(O, v3(-5.3f, 3.45f, 2.9f), 0.57f, 0.14f, lod ? 12 : 28, 3);
  sign(-5.3f, 3.32f, 3.58f, 2.975f, 1.02f, 0, 37); sign(-5.3f, 3.32f, 3.58f, 2.825f, 1.02f, 1, 37);
  if (lod) return;
  /* sprzęty: opony, beczki z olejem, stojak z butelkami, kompresor, skrzynia z lodem i colą */
  for (int k = 0; k < 4; k++) { mb_paint(0xFF1E1E20, L_TIRE); mb_cyl(O, v3(4.95f, k * 0.10f, -2.2f), 0.21f, 0.21f, 0.095f, 16, 3); } mb_paint(0xFF1E1E20, L_TIRE); mb_cyl(O, v3(5.35f, 0, -1.75f), 0.21f, 0.21f, 0.10f, 16, 3); mb_cyl(O, v3(5.35f, 0.10f, -1.75f), 0.21f, 0.21f, 0.10f, 16, 3);
  mb_paint(0xFF3A5A7A, L_CARPAINT); mb_cyl(O, v3(-4.0f, 0, -2.9f), 0.17f, 0.17f, 0.52f, 14, 2); mb_paint(0xFF8A3A28, L_CARPAINT); mb_cyl(O, v3(-4.4f, 0, -2.6f), 0.17f, 0.17f, 0.52f, 14, 2);
  mb_paint(0xFF6A5A48, L_WOOD); box(-3.75f, 0, -1.75f, -3.5f, 0.42f, -1.3f); for (int k = 0; k < 8; k++) { mb_paint(0xFFD89A30, L_CHROME); mb_cyl(O, v3(-3.68f + (k & 1) * 0.12f, 0.42f, -1.70f + (k / 2) * 0.115f), 0.030f, 0.012f, 0.17f, 7, 2); }
  mb_paint(0xFFB02A20, L_CARPAINT); mb_rbox(O, v3(-2.9f, 0.05f, -1.27f), v3(-2.25f, 0.36f, -1.0f), 0.02f); mb_paint(0xFFE8E4DC, L_CHROME); boxa(-2.92f, 0.36f, -1.28f, -2.23f, 0.385f, -0.98f);
  mb_paint(0xFFC8A038, L_CARPAINT); mb_cyl(O, v3(5.2f, 0.05f, 1.8f), 0.09f, 0.09f, 0.70f, 12, 3); mb_paint(0xFFE8E2D4, L_CHROME); mb_cyl_z(O, v3(5.2f, 0.62f, 1.89f), 0.06f, 0.03f, 12, 3); mb_paint(0xFF18181A, L_TIRE); mb_arch_z(O, v3(5.2f, 0.36f, 1.90f), 0.12f, 0.02f, 0.015f, 0, 2 * PI_F, 14);
  mb_paint(0xFF8A8478, L_CARPAINT); mb_cyl(O, v3(0.25f, 0, -1.12f), 0.05f, 0.06f, 0.16f, 10, 0); /* polewaczka */
  /* plamy oleju */
  for (int k = 0; k < 5; k++) { float x = -3.2f + k * 1.7f, z = 1.9f + 0.35f * sinf(k * 2.1f), r = 0.18f + 0.06f * (k % 3); mb_paint(0xFF1C1C1E, L_ASPHALT); mb_cyl(O, v3(x, 0.002f, z), r, r * 0.8f, 0.009f, 10, 2); }
}

/* ---------------------------------------------------------------- parkingi */
static void parkrow_build(int n, int lod) {
  float hw = n * 0.75f;
  mb_paint(0xFF8E8C88, L_CONCRETE); P_.uvs = 0.35f; mb_quad_world(O, v3(-hw - 0.1f, 0.008f, 1.6f), v3(hw + 0.1f, 0.008f, 1.6f), v3(hw + 0.1f, 0.008f, -1.45f), v3(-hw - 0.1f, 0.008f, -1.45f));
  if (lod) return;
  for (int k = 0; k <= n; k++) { float x = -hw + k * 1.5f; mb_paint(0xFFF4F0E6, L_PAINT); mb_quad_world(O, v3(x - 0.035f, 0.014f, 1.45f), v3(x + 0.035f, 0.014f, 1.45f), v3(x + 0.035f, 0.014f, -1.35f), v3(x - 0.035f, 0.014f, -1.35f)); }
  for (int k = 0; k < n; k++) { float x = -hw + k * 1.5f + 0.75f; mb_paint(0xFFC8C4BC, L_CONCRETE); mb_rbox(O, v3(x - 0.48f, 0, -1.38f), v3(x + 0.48f, 0.075f, -1.27f), 0.02f); }
}
static void parkbooth_build(int lod) {
  mb_paint(0xFF5A7A68, L_SIDING); P_.uvs = 1.4f; box(-0.42f, 0, -0.95f, 0.42f, 1.25f, -0.15f); mb_paint(0xFF6A5A48, L_SHINGLE); mb_cyl(O, v3(0, 1.25f, -0.55f), 0.78f, 0.05f, 0.42f, 4, 0);
  glasswall(-0.30f, 0.55f, 0.30f, 1.02f, -0.142f, 0);
  mb_paint(0xFFD8C8A8, L_WOOD_LIGHT); boxa(-0.36f, 0.50f, -0.15f, 0.36f, 0.53f, 0.02f);
  mb_paint(0xFF3A3C40, L_METAL); mb_cyl(O, v3(0, 0, 0.95f), 0.05f, 0.04f, 2.35f, 8, 0); sign(0, 1.95f, 2.27f, 1.0f, 1.25f, 0, 35); if (!lod) sign(0, 1.95f, 2.27f, 0.90f, 1.25f, 1, 35);
}
/* stanowiska dla vehicle.c: k-te miejsce parkingu */
int town_park_spot(int k, float *x, float *z, float *ang) {
  if (!G) return 0;
  for (int i = 0; i < G->ndeco; i++) {
    const CDeco *d = &G->deco[i];
    if (d->kind != DK_PARKROW) continue;
    int n = (int)(d->s + 0.5f);
    if (k >= n) { k -= n; continue; }
    float lx = -n * 0.75f + k * 1.5f + 0.75f, lz = 0.02f, c = cosf(d->yaw), s = sinf(d->yaw);
    *x = d->x + lx * c + lz * s; *z = d->z - lx * s + lz * c; *ang = d->yaw + PI_F / 2 + ((k * 7 + i * 3) % 5 == 0 ? PI_F : 0); /* co piąty stoi tyłem */
    return 1;
  }
  return 0;
}
int town_pump_near(float x, float z, float r, float *px, float *pz) { /* najbliższy dystrybutor */
  float bd = r * r; int f = 0;
  if (!G) return 0;
  for (int i = 0; i < G->ndeco; i++) {
    const CDeco *d = &G->deco[i];
    if (d->kind != DK_GASSTATION || fabsf(d->x - x) > r + 12 || fabsf(d->z - z) > r + 12) continue;
    float c = cosf(d->yaw), s = sinf(d->yaw);
    for (int k = 0; k < 2; k++) { float wx = d->x + PUMP[k][0] * c + PUMP[k][1] * s, wz = d->z - PUMP[k][0] * s + PUMP[k][1] * c, q = (wx - x) * (wx - x) + (wz - z) * (wz - z); if (q < bd) { bd = q; *px = wx; *pz = wz; f = 1; } }
  }
  return f;
}
int town_pumps(float x, float z, float r, TownPump out[2]) {
  float bd = r * r; int n = 0;
  if (!G) return 0;
  for (int i = 0; i < G->ndeco; i++) {
    const CDeco *d = &G->deco[i]; float q = (d->x - x) * (d->x - x) + (d->z - z) * (d->z - z);
    if (d->kind != DK_GASSTATION || q > bd) continue;
    float c = cosf(d->yaw), s = sinf(d->yaw), y = town_terrain(d->x, d->z); bd = q; n = 2;
    for (int k = 0; k < 2; k++) out[k] = (TownPump){i * 2 + k, d->x + PUMP[k][0] * c + PUMP[k][1] * s, y, d->z - PUMP[k][0] * s + PUMP[k][1] * c, d->yaw};
  }
  return n;
}
int town_place(int i, int kind, float *x, float *z) { /* i-ty obiekt danego rodzaju (plan miasta, minimapa) */
  if (!G) return 0;
  for (int k = 0; k < G->ndeco; k++) if (G->deco[k].kind == kind && i-- == 0) { *x = G->deco[k].x; *z = G->deco[k].z; return 1; }
  if (Mi && kind == DK_PARKROW && i < Mi->npark) { *x = Mi->park[i].x; *z = Mi->park[i].z; return 1; }
  return 0;
}

/* ---------------------------------------------------------------- lotnisko */
static void terminal_build(int lod) {
  mb_paint(0xFFF0E8D8, L_STONE); P_.uvs = 0.6f; box(-7, 0, -2.6f, 7, 2.3f, 2.4f); box(-1.9f, 2.3f, -1.9f, 1.9f, 4.6f, 1.7f);
  mb_paint(0xFFD8C8A8, L_STONE); boxa(-7.12f, 2.3f, -2.72f, 7.12f, 2.48f, 2.52f); boxa(-2.0f, 4.6f, -2.0f, 2.0f, 4.75f, 1.8f); for (int s = -1; s <= 1; s += 2) box(s * 2.25f - 0.25f, 0, -2.85f, s * 2.25f + 0.25f, 3.0f, -2.6f);
  mb_paint(0xFF5A5450, L_ROOF); boxa(-6.9f, 2.44f, -2.5f, 6.9f, 2.49f, 2.3f);
  for (int k = 0; k < 6; k++) { float x = (k < 3 ? -6.3f : 2.6f) + (k % 3) * 1.45f; for (int b = 0; b < 2; b++) glasswall(x, 0.55f, x + 1.0f, 1.75f, b ? -2.612f : 2.412f, b); }
  for (int b = 0; b < 2; b++) { doorway(-0.55f, 0.9f, 1.35f, b ? -2.615f : 2.415f, b); doorway(0.55f, 0.9f, 1.35f, b ? -2.615f : 2.415f, b); glasswall(-1.4f, 2.7f, 1.4f, 4.2f, b ? -1.912f : 1.712f, b); }
  sign(0, 1.62f, 2.12f, 2.45f, 3.7f, 0, 32); sign(0, 1.62f, 2.12f, -2.65f, 3.7f, 1, 32);
  /* przeszklona kabina kontrolera */
  mb_paint(0xFFFFFFFF, L_WINDOW); P_.emis = 0.45f; P_.flags = VF_WINDOWS | VF_NIGHT; mb_cyl(O, v3(0, 4.75f, -0.1f), 1.25f, 1.45f, 1.0f, 8, 0);
  mb_paint(0xFF2A4A3A, L_PAINT); mb_cyl(O, v3(0, 5.75f, -0.1f), 1.65f, 1.55f, 0.16f, 8, 3); mb_cyl(O, v3(0, 5.90f, -0.1f), 1.55f, 0.35f, 0.35f, 8, 0); mb_paint(0xFF2A2C30, L_METAL); mb_cyl(O, v3(0, 6.2f, -0.1f), 0.12f, 0.12f, 0.35f, 10, 3);
  if (!lod) { for (int k = 0; k < 8; k++) { float a = k * 0.7854f + 0.39f; mb_paint(0xFFE8E2D4, L_PAINT); mb_beam(O, v3(cosf(a) * 1.18f, 4.75f, -0.1f + sinf(a) * 1.18f), v3(cosf(a) * 1.38f, 5.76f, -0.1f + sinf(a) * 1.38f), 0.03f); } mb_paint(0xFF3A3C40, L_METAL); for (int k = 0; k < 2; k++) mb_cyl(O, v3(-6 + k * 12.0f, 2.4f, 0), 0.03f, 0.02f, 2.2f, 6, 0); mb_paint(0xFFB02A20, L_CLOTH); two(v3(6.02f, 4.0f, 0), v3(7.1f, 3.95f, 0.1f), v3(7.1f, 4.5f, 0.1f), v3(6.02f, 4.55f, 0)); }
}
static void hangar_build(int lod) { /* beczkowy dach, otwarta brama ku płycie */
  int n = lod ? 8 : 16; const float W2 = 7.6f, D = 3.9f, h0 = 1.5f, rise = 2.4f;
  for (int k = 0; k < n; k++) {
    float a = PI_F * k / n, b = PI_F * (k + 1) / n; V3 p = v3(-cosf(a) * W2, h0 + sinf(a) * rise, 0), q = v3(-cosf(b) * W2, h0 + sinf(b) * rise, 0);
    mb_paint(0xFFD8DCD8, L_SIDING); P_.uvs = 0.7f; mb_quad_world(O, v3(p.x, p.y, D), v3(q.x, q.y, D), v3(q.x, q.y, -D), v3(p.x, p.y, -D)); mb_paint(0xFF7A7872, L_CORRUGATED); P_.uvs = 0.7f; mb_quad_world(O, v3(q.x, q.y, D), v3(p.x, p.y, D), v3(p.x, p.y, -D), v3(q.x, q.y, -D));
    mb_paint(0xFFE8E4D8, L_SIDING); P_.uvs = 0.7f; mb_quad_world(O, v3(q.x, 0, -D), v3(p.x, 0, -D), p.x < q.x ? v3(p.x, p.y, -D) : v3(p.x, p.y, -D), v3(q.x, q.y, -D)); /* tylna ściana */
    if (p.y > 2.5f || q.y > 2.5f) { float y0 = 2.5f; mb_paint(0xFFE8E4D8, L_SIDING); P_.uvs = 0.7f; two(v3(p.x, fminf(y0, p.y), D), v3(q.x, fminf(y0, q.y), D), v3(q.x, q.y, D), v3(p.x, p.y, D)); }
    if (!lod && k) { mb_paint(0xFF5A5A58, L_METAL); mb_beam(O, v3(p.x, p.y - 0.08f, D - 0.1f), v3(p.x, p.y - 0.08f, -D + 0.1f), 0.03f); }
  }
  for (int s = -1; s <= 1; s += 2) { mb_paint(0xFFD8DCD8, L_SIDING); P_.uvs = 0.7f; box(s * W2 - 0.06f, 0, -D, s * W2 + 0.06f, h0, D); mb_paint(0xFF6A9A80, L_SIDING); P_.uvs = 0.7f; box(s * 6.0f - 1.5f, 0, D - 0.05f, s * 6.0f + 1.5f, 2.5f, D + 0.05f); }
  sign(0, 2.75f, 3.35f, D + 0.06f, 3.8f, 0, 33);
  if (!lod) { mb_paint(0xFF6A5A48, L_CRATE); box(-6.6f, 0, -3.4f, -5.7f, 0.6f, -2.6f); box(-5.5f, 0, -3.4f, -4.9f, 0.45f, -2.8f); mb_paint(0xFFB02A20, L_CARPAINT); mb_cyl(O, v3(6.4f, 0, -3.2f), 0.2f, 0.2f, 0.6f, 12, 2); mb_cyl(O, v3(5.9f, 0, -3.3f), 0.2f, 0.2f, 0.6f, 12, 2); }
}
static void tube(const MbRing *r, int n, int seg, float sq) { /* kadłub wzdłuż +x: MbRing.y = x, cx = wysokość, rx = pół wysokości, rz = pół szerokości */
  static MB t; if (!t.v) mb_init(&t); mb_reset(&t);
  Paint p = P_; P_ = p; mb_loft(&t, r, n, seg, sq, 3);
  M4 m = m4_identity(); m.m[0] = 0; m.m[1] = 1; m.m[4] = 1; m.m[5] = 0; m.m[10] = 1; /* (x,y,z) -> (y,x,z): odbicie, więc odwróć trójkąty */
  for (int i = 0; i + 2 < t.n; i += 3) { Vert v = t.v[i + 1]; t.v[i + 1] = t.v[i + 2]; t.v[i + 2] = v; }
  mb_append_tf(O, &t, m);
}
static void wheel(float x, float y, float z, float r, float w, int sg) { mb_paint(0xFF1A1A1C, L_TIRE); mb_cyl_z(O, v3(x, y, z), r, w, sg, 3); mb_paint(0xFFB8BCC0, L_CHROME); mb_cyl_z(O, v3(x, y, z), r * 0.55f, w + 0.015f, sg, 3); }
static void prop(float x, float y, float z, float r, float a) { mb_paint(0xFF6A4A2A, L_WOOD); mb_beam(O, v3(x, y - cosf(a) * r, z - sinf(a) * r), v3(x, y + cosf(a) * r, z + sinf(a) * r), 0.032f); mb_paint(0xFFB8BCC0, L_CHROME); mb_cyl_x(O, v3(x, y, z), 0.05f, 0.10f, 10, 3); }
static void radial(float x, float y, float z, float r, int lod) { mb_paint(0xFF3A3C40, L_METAL); mb_cyl_x(O, v3(x, y, z), r * 0.55f, 0.24f, 12, 3); if (!lod) for (int k = 0; k < 9; k++) { float a = k * 0.6981f; mb_paint(0xFF6A6C70, L_METAL); mb_beam(O, v3(x, y + cosf(a) * r * 0.4f, z + sinf(a) * r * 0.4f), v3(x, y + cosf(a) * r, z + sinf(a) * r), 0.032f); } }
static void biplane_build(int seed, int lod) {
  static const uint32_t C[4][2] = {{0xFFB02A20, 0xFFF0E8D8}, {0xFF2A4A7A, 0xFFE8B838}, {0xFFE8A828, 0xFF2A3A2A}, {0xFF3A6A4A, 0xFFF0E8D8}};
  uint32_t a = C[seed & 3][0], b = C[seed & 3][1];
  MB *k = O; static MB m; if (!m.v) mb_init(&m); mb_reset(&m); O = &m;
  static const MbRing F[] = {{-2.35f, 0.92f, 0, 0.04f, 0.03f}, {-1.6f, 0.86f, 0, 0.13f, 0.10f}, {-0.5f, 0.82f, 0, 0.24f, 0.21f}, {0.5f, 0.80f, 0, 0.27f, 0.24f}, {1.3f, 0.80f, 0, 0.24f, 0.23f}, {1.55f, 0.80f, 0, 0.17f, 0.17f}};
  mb_paint(a, L_CARPAINT); tube(F, 6, lod ? 8 : 14, 2.6f);
  mb_paint(b, L_LINEN); mb_rbox(O, v3(0.25f, 1.42f, -2.65f), v3(1.05f, 1.47f, 2.65f), 0.02f); mb_rbox(O, v3(0.0f, 0.56f, -2.45f), v3(0.78f, 0.61f, 2.45f), 0.02f);
  mb_rbox(O, v3(-2.3f, 0.93f, -0.85f), v3(-1.8f, 0.96f, 0.85f), 0.012f); mb_paint(a, L_CARPAINT); { V3 p = v3(-2.4f, 0.95f, 0), q = v3(-1.8f, 0.98f, 0), r = v3(-2.05f, 1.48f, 0), s = v3(-2.42f, 1.42f, 0); two(p, q, r, s); }
  mb_paint(0xFF6A5A48, L_WOOD); for (int s = -1; s <= 1; s += 2) { mb_beam(O, v3(0.15f, 0.6f, s * 1.7f), v3(0.42f, 1.43f, s * 1.8f), 0.022f); mb_beam(O, v3(0.65f, 0.6f, s * 1.7f), v3(0.92f, 1.43f, s * 1.8f), 0.022f); mb_beam(O, v3(0.35f, 1.02f, s * 0.2f), v3(0.42f, 1.43f, s * 0.35f), 0.018f); mb_beam(O, v3(0.85f, 1.02f, s * 0.2f), v3(0.90f, 1.43f, s * 0.35f), 0.018f);
    mb_beam(O, v3(0.95f, 0.62f, s * 0.12f), v3(0.95f, 0.17f, s * 0.42f), 0.022f); wheel(0.95f, 0.17f, s * 0.46f, 0.17f, 0.07f, lod ? 8 : 16); if (!lod) { mb_paint(0xFF8A8C90, L_CHROME); mb_beam(O, v3(0.15f, 0.6f, s * 1.7f), v3(0.42f, 1.43f, s * 0.36f), 0.005f); mb_beam(O, v3(0.65f, 0.6f, s * 0.3f), v3(0.92f, 1.43f, s * 1.8f), 0.005f); } mb_paint(0xFF6A5A48, L_WOOD); }
  mb_paint(0xFF3A2A20, L_LEATHER); mb_cyl(O, v3(-0.15f, 0.98f, 0), 0.17f, 0.17f, 0.08f, 12, 2); mb_cyl(O, v3(0.42f, 0.98f, 0), 0.17f, 0.17f, 0.08f, 12, 2);
  mb_paint(0xFFB8C4C8, L_CHROME); two(v3(0.12f, 1.05f, -0.13f), v3(0.12f, 1.05f, 0.13f), v3(0.05f, 1.22f, 0.10f), v3(0.05f, 1.22f, -0.10f));
  radial(1.62f, 0.80f, 0, 0.28f, lod); prop(1.80f, 0.80f, 0, 0.72f, 0.5f + seed);
  O = k; mb_append_tf(O, &m, m4_mul(m4_translate(0.95f, 0.17f, 0), m4_mul(m4_rotz(0.13f), m4_translate(-0.95f, -0.17f, 0)))); /* siedzi na płozie ogonowej */
}
static void trimotor_build(int lod) {
  MB *k = O; static MB m; if (!m.v) mb_init(&m); mb_reset(&m); O = &m; int sg = lod ? 8 : 16;
  static const MbRing F[] = {{-4.2f, 1.62f, 0, 0.10f, 0.05f}, {-3.0f, 1.50f, 0, 0.36f, 0.26f}, {-1.4f, 1.42f, 0, 0.58f, 0.46f}, {1.6f, 1.40f, 0, 0.62f, 0.50f}, {2.6f, 1.32f, 0, 0.50f, 0.42f}, {3.1f, 1.25f, 0, 0.30f, 0.30f}};
  mb_paint(0xFFC4CAD0, L_CARPAINT); P_.uvs = 1.6f; tube(F, 6, sg, 4.5f);
  mb_paint(0xFFCCD2D8, L_CARPAINT); P_.uvs = 1.6f; mb_rbox(O, v3(-0.5f, 1.98f, -6.1f), v3(1.5f, 2.16f, 6.1f), 0.07f); mb_rbox(O, v3(-4.1f, 1.66f, -1.8f), v3(-3.2f, 1.72f, 1.8f), 0.02f);
  two(v3(-4.3f, 1.66f, 0), v3(-3.1f, 1.80f, 0), v3(-3.6f, 2.75f, 0), v3(-4.25f, 2.65f, 0));
  for (int s = -1; s <= 1; s += 2) {
    for (int w = 0; w < 5; w++) { mb_paint(0xFF2A3036, L_CHROME); boxa(-1.35f + w * 0.52f, 1.52f, s * 0.49f - 0.02f, -1.05f + w * 0.52f, 1.78f, s * 0.49f + 0.02f); }
    mb_paint(0xFFB02A20, L_PAINT); boxa(-1.9f, 1.26f, s * 0.49f - 0.012f, 2.0f, 1.33f, s * 0.49f + 0.012f);
    static const MbRing N[] = {{0.7f, 1.35f, 0, 0.05f, 0.05f}, {1.1f, 1.35f, 0, 0.20f, 0.20f}, {1.6f, 1.35f, 0, 0.22f, 0.22f}}; MbRing q[3]; memcpy(q, N, sizeof q); for (int i = 0; i < 3; i++) q[i].cz = s * 1.75f;
    mb_paint(0xFFC4CAD0, L_CARPAINT); tube(q, 3, sg, 2); radial(1.70f, 1.35f, s * 1.75f, 0.30f, lod); prop(1.92f, 1.35f, s * 1.75f, 0.80f, s * 0.6f + 1);
    mb_paint(0xFF8A9098, L_METAL); mb_beam(O, v3(1.1f, 1.5f, s * 1.75f), v3(0.8f, 2.0f, s * 1.9f), 0.03f); mb_beam(O, v3(1.0f, 1.2f, s * 1.75f), v3(0.9f, 0.32f, s * 1.75f), 0.045f); mb_beam(O, v3(0.9f, 0.32f, s * 1.75f), v3(0.9f, 1.0f, s * 0.42f), 0.03f); wheel(0.9f, 0.30f, s * 1.83f, 0.30f, 0.16f, sg);
  }
  mb_paint(0xFF2A3036, L_CHROME); boxa(2.05f, 1.62f, -0.40f, 2.35f, 1.90f, 0.40f); radial(3.2f, 1.25f, 0, 0.32f, lod); prop(3.42f, 1.25f, 0, 0.85f, 0.35f);
  O = k; mb_append_tf(O, &m, m4_mul(m4_translate(0.9f, 0.30f, 0), m4_mul(m4_rotz(0.10f), m4_translate(-0.9f, -0.30f, 0))));
}

/* ---------------------------------------------------------------- tor wyścigów */
#define TLX 15.0f
#define TRI 6.1f
#define TRO 11.0f
static V3 oval(float s, float r, float *yaw) { /* punkt na owalu: s = długość od środka prostej południowej, w prawo (+x) */
  float P = 4 * TLX + 2 * PI_F * r; s = fmodf(s, P); if (s < 0) s += P;
  float a;
  if (s < TLX) { if (yaw) *yaw = 0; return v3(s, 0, r); }
  s -= TLX;
  if (s < PI_F * r) { a = s / r; if (yaw) *yaw = a; return v3(TLX + sinf(a) * r, 0, cosf(a) * r); }
  s -= PI_F * r;
  if (s < 2 * TLX) { if (yaw) *yaw = PI_F; return v3(TLX - s, 0, -r); }
  s -= 2 * TLX;
  if (s < PI_F * r) { a = s / r; if (yaw) *yaw = PI_F + a; return v3(-TLX - sinf(a) * r, 0, -cosf(a) * r); }
  s -= PI_F * r;
  if (yaw) *yaw = 0;
  return v3(-TLX + s, 0, r);
}
static int rail_gap(V3 p) { return p.z > 0 ? fabsf(p.x + TLX - 2) < 1.6f : fabsf(p.x - TLX + 2) < 1.6f; } /* przejścia przez barierkę */
static void racetrack_build(int lod) {
  for (int q = 0; q < 2; q++) {
    float r = q ? TRO : TRI, P = 4 * TLX + 2 * PI_F * r; int n = (int)(P / (lod ? 3.0f : 1.5f));
    for (int k = 0; k < n; k++) {
      V3 a = oval(k * P / n, r, NULL), b = oval((k + 1) * P / n, r, NULL);
      if (rail_gap(a) || rail_gap(b)) continue;
      mb_paint(0xFFF4F0E8, L_PAINT); mb_beam(O, v3(a.x, 0.52f, a.z), v3(b.x, 0.52f, b.z), 0.028f); if (!lod) { mb_beam(O, v3(a.x, 0.28f, a.z), v3(b.x, 0.28f, b.z), 0.018f); box(a.x - 0.03f, 0, a.z - 0.03f, a.x + 0.03f, 0.55f, a.z + 0.03f); }
    }
  }
  /* meta i tablica wyników w środku toru */
  mb_paint(0xFFF4F0E8, L_PAINT); for (int s = 0; s < 2; s++) mb_cyl(O, v3(-4, 0, s ? -TRI + 0.25f : -TRO - 0.25f), 0.06f, 0.06f, 1.9f, 10, 0); mb_paint(0xFFB02A20, L_CARPAINT); for (int s = 0; s < 2; s++) mb_sphere(O, v3(-4, 1.95f, s ? -TRI + 0.25f : -TRO - 0.25f), 0.13f, 0.13f, 0.13f, 10);
  mb_paint(0xFF24382C, L_WOOD); boxa(-3.4f, 0.9f, -3.2f, 3.4f, 2.5f, -3.0f); mb_paint(0xFF6A5A48, L_WOOD); for (int k = 0; k < 4; k++) box(-3.0f + k * 2.0f - 0.07f, 0, -3.05f, -3.0f + k * 2.0f + 0.07f, 1.0f, -2.9f);
  sign(0, 2.05f, 2.42f, -3.21f, 2.4f, 1, 34);
  if (!lod) for (int r = 0; r < 4; r++) for (int c = 0; c < 9; c++) { mb_paint((r * 7 + c * 5) % 4 ? 0xFFE8E2D0 : 0xFF3A4A40, L_PAINT); boxa(-3.1f + c * 0.7f, 1.0f + r * 0.25f, -3.215f, -2.7f + c * 0.7f, 1.17f + r * 0.25f, -3.20f); }
}
static void grandstand_build(int lod) { /* siedem rzędów, dach na słupach, plecami do Garfield Boulevard */
  const float X = 12.5f;
  for (int k = 0; k < 7; k++) { float z1 = 2.6f - k * 0.7f, y = 0.35f + k * 0.34f; mb_paint(0xFFC8B490, L_WOODFLOOR); P_.uvs = 0.9f; box(-X, 0, z1 - 0.7f, X, y, z1); if (!lod) { mb_paint(0xFF4A6A58, L_WOOD); boxa(-X + 0.3f, y + 0.16f, z1 - 0.55f, X - 0.3f, y + 0.20f, z1 - 0.28f); for (int q = 0; q < 14; q++) box(-X + 0.6f + q * 1.8f, y, z1 - 0.48f, -X + 0.68f + q * 1.8f, y + 0.16f, z1 - 0.34f); } }
  mb_paint(0xFFFFF6E4, L_PLASTER); P_.uvs = 0.6f; box(-X, 0, -2.45f, X, 3.0f, -2.3f); box(-X, 0, -2.3f, -X + 0.12f, 2.9f, 0.4f); box(X - 0.12f, 0, -2.3f, X, 2.9f, 0.4f);
  mb_paint(0xFF3F8468, L_SHINGLE); P_.uvs = 0.8f; two(v3(-X - 0.4f, 4.35f, 2.9f), v3(X + 0.4f, 4.35f, 2.9f), v3(X + 0.4f, 4.75f, -2.9f), v3(-X - 0.4f, 4.75f, -2.9f)); mb_paint(0xFFF0E8D8, L_PAINT); boxa(-X - 0.42f, 4.2f, 2.86f, X + 0.42f, 4.42f, 2.94f);
  mb_paint(0xFFF0E8D8, L_PAINT); for (int k = 0; k < 7; k++) { float x = -X + 0.2f + k * (2 * X - 0.4f) / 6; mb_cyl(O, v3(x, 0.35f, 2.35f), 0.07f, 0.07f, 4.0f, 8, 0); mb_cyl(O, v3(x, 2.4f, -2.2f), 0.07f, 0.07f, 2.3f, 8, 0); if (!lod) mb_beam(O, v3(x, 3.4f, 2.35f), v3(x, 4.4f, 1.4f), 0.04f); }
  for (int k = 0; k < 5; k++) { float x = -10 + k * 5.0f; mb_paint(0xFF3A3C40, L_METAL); mb_cyl(O, v3(x, 4.5f, 0), 0.03f, 0.02f, 1.6f, 6, 0); mb_paint(k & 1 ? 0xFFE8B838 : 0xFFB02A20, L_CLOTH); two(v3(x, 5.6f, 0), v3(x + 0.8f, 5.72f, 0.08f), v3(x + 0.8f, 5.92f, 0.08f), v3(x, 6.05f, 0)); }
  sign(0, 3.05f, 3.85f, -2.5f, 5.4f, 1, 34); for (int k = 0; k < 4; k++) doorway(-9 + k * 6.0f, 1.0f, 1.5f, -2.462f, 1);
}
/* koń: brąz, gniady, siwy...; legs = 0 bez nóg (te rusza się osobno) */
static void horse_body(uint32_t coat, uint32_t mane, uint32_t silk, int jockey) {
  static const MbRing B[] = {{-0.46f, 0.66f, 0, 0.10f, 0.08f}, {-0.36f, 0.68f, 0, 0.165f, 0.135f}, {-0.1f, 0.665f, 0, 0.155f, 0.135f}, {0.18f, 0.68f, 0, 0.17f, 0.13f}, {0.34f, 0.72f, 0, 0.13f, 0.10f}, {0.42f, 0.75f, 0, 0.06f, 0.05f}};
  mb_paint(coat, L_CLOTH); tube(B, 6, 12, 2);
  mb_beam(O, v3(0.30f, 0.76f, 0), v3(0.56f, 1.04f, 0), 0.070f); mb_beam(O, v3(0.52f, 1.03f, 0), v3(0.80f, 0.93f, 0), 0.050f); mb_sphere(O, v3(0.55f, 1.03f, 0), 0.09f, 0.085f, 0.065f, 8);
  for (int s = -1; s <= 1; s += 2) mb_beam(O, v3(0.52f, 1.09f, s * 0.03f), v3(0.51f, 1.17f, s * 0.035f), 0.014f);
  mb_paint(mane, L_CLOTH); mb_beam(O, v3(0.24f, 0.84f, 0), v3(0.49f, 1.12f, 0), 0.030f); mb_beam(O, v3(-0.45f, 0.74f, 0), v3(-0.72f, 0.60f, 0), 0.035f); mb_beam(O, v3(-0.72f, 0.60f, 0), v3(-0.82f, 0.42f, 0), 0.025f);
  if (!jockey) { mb_paint(silk, L_LEATHER); mb_rbox(O, v3(-0.12f, 0.80f, -0.10f), v3(0.14f, 0.86f, 0.10f), 0.02f); return; }
  mb_paint(silk, L_CLOTH); mb_beam(O, v3(-0.08f, 1.02f, 0), v3(0.22f, 1.20f, 0), 0.085f); for (int s = -1; s <= 1; s += 2) mb_beam(O, v3(0.18f, 1.17f, s * 0.09f), v3(0.40f, 0.98f, s * 0.06f), 0.028f);
  mb_paint(0xFFF0ECE0, L_CLOTH); for (int s = -1; s <= 1; s += 2) { mb_beam(O, v3(-0.06f, 1.0f, s * 0.08f), v3(0.14f, 0.86f, s * 0.16f), 0.040f); mb_paint(0xFF2A1C14, L_LEATHER); mb_beam(O, v3(0.14f, 0.86f, s * 0.16f), v3(-0.02f, 0.68f, s * 0.16f), 0.030f); mb_paint(0xFFF0ECE0, L_CLOTH); }
  mb_paint(0xFFE0B090, L_SKIN); mb_sphere(O, v3(0.32f, 1.28f, 0), 0.062f, 0.07f, 0.058f, 9); mb_paint(silk, L_CLOTH); mb_sphere(O, v3(0.31f, 1.31f, 0), 0.072f, 0.055f, 0.066f, 9);
}
static void horse_leg(uint32_t coat) { mb_paint(coat, L_CLOTH); mb_beam(O, v3(0, 0, 0), v3(0.02f, -0.32f, 0), 0.038f); mb_beam(O, v3(0.02f, -0.32f, 0), v3(-0.01f, -0.58f, 0), 0.022f); mb_paint(0xFF1C1614, L_LEATHER); mb_beam(O, v3(-0.01f, -0.58f, 0), v3(0.0f, -0.66f, 0), 0.030f); }

/* ---------------------------------------------------------------- wesołe miasteczko */
static void bulbs(V3 a, V3 b, int n, uint32_t c) { for (int k = 0; k <= n; k++) { float t = (float)k / n; mb_paint(c, L_WHITE); P_.emis = 0.9f; P_.flags = VF_NIGHT; mb_sphere(O, v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t), 0.045f, 0.045f, 0.045f, 5); } }
static void whitecity_build(int lod) { /* brama z dwiema wieżyczkami */
  for (int s = -1; s <= 1; s += 2) {
    mb_paint(0xFFF4F0E8, L_PLASTER); P_.uvs = 0.6f; box(s * 3.4f - 0.8f, 0, -0.7f, s * 3.4f + 0.8f, 3.6f, 0.7f); mb_paint(0xFFE0D8C8, L_STONE); boxa(s * 3.4f - 0.92f, 3.6f, -0.82f, s * 3.4f + 0.92f, 3.78f, 0.82f);
    mb_paint(0xFF3A8A8A, L_CARPAINT); mb_sphere(O, v3(s * 3.4f, 3.78f, 0), 0.72f, 0.95f, 0.62f, lod ? 8 : 16); mb_paint(0xFFC9A050, L_BRASS); mb_cyl(O, v3(s * 3.4f, 4.65f, 0), 0.04f, 0.01f, 0.7f, 8, 0);
    glasswall(s * 3.4f - 0.4f, 0.45f, s * 3.4f + 0.4f, 1.15f, 0.712f, 0); if (!lod) { bulbs(v3(s * 3.4f - 0.85f, 3.70f, 0.84f), v3(s * 3.4f + 0.85f, 3.70f, 0.84f), 7, 0xFFFFE0A0); bulbs(v3(s * 2.55f, 0.6f, 0.74f), v3(s * 2.55f, 3.4f, 0.74f), 10, 0xFFFFE0A0); bulbs(v3(s * 4.22f, 0.6f, 0.74f), v3(s * 4.22f, 3.4f, 0.74f), 10, 0xFFFFE0A0); }
  }
  mb_paint(0xFFF4F0E8, L_PLASTER); P_.uvs = 0.6f; boxa(-2.6f, 2.6f, -0.3f, 2.6f, 3.6f, 0.3f); sign(0, 2.72f, 3.48f, 0.31f, 4.3f, 0, 36); sign(0, 2.72f, 3.48f, -0.31f, 4.3f, 1, 36);
  if (!lod) { bulbs(v3(-2.5f, 3.66f, 0.3f), v3(2.5f, 3.66f, 0.3f), 20, 0xFFFFE0A0); bulbs(v3(-2.5f, 2.56f, 0.3f), v3(2.5f, 2.56f, 0.3f), 20, 0xFFFF9080); }
}
#define FR 5.0f
#define FY 5.9f
static void ferris_base(void) {
  mb_paint(0xFFC8C0B0, L_WOODFLOOR); box(-2.6f, 0, -1.7f, 2.6f, 0.28f, 1.7f);
  for (int s = -1; s <= 1; s += 2) for (int k = -1; k <= 1; k += 2) { mb_paint(0xFFF0ECE4, L_METAL); mb_beam(O, v3(k * 2.3f, 0.2f, s * 1.25f), v3(0, FY, s * 0.72f), 0.09f); mb_beam(O, v3(k * 1.15f, 3.05f, s * 0.98f), v3(0, 0.3f, s * 1.25f), 0.04f); }
  mb_paint(0xFFB02A20, L_CARPAINT); mb_cyl_z(O, v3(0, FY, 0), 0.22f, 1.75f, 14, 3); box(2.7f, 0, 0.6f, 3.4f, 1.35f, 1.3f); mb_paint(0xFF2A4A3A, L_SHINGLE); mb_cyl(O, v3(3.05f, 1.35f, 0.95f), 0.65f, 0.05f, 0.4f, 4, 0);
}
static void carousel_base(void) { mb_paint(0xFFB8A078, L_WOODFLOOR); mb_cyl(O, v3(0, 0, 0), 3.35f, 3.35f, 0.12f, 28, 2); }
static void carousel_spin(void) {
  mb_paint(0xFFC8B490, L_WOODFLOOR); mb_cyl(O, v3(0, 0.12f, 0), 3.0f, 3.0f, 0.12f, 28, 2); mb_paint(0xFFE8B838, L_CARPAINT); mb_cyl(O, v3(0, 0.24f, 0), 0.62f, 0.62f, 2.2f, 12, 0); for (int k = 0; k < 12; k++) { mb_paint(0xFFB8C8D0, L_CHROME); float a = k * PI_F / 6 + 0.26f; boxa(cosf(a) * 0.60f - 0.10f, 0.6f, sinf(a) * 0.60f - 0.10f, cosf(a) * 0.60f + 0.10f, 2.0f, sinf(a) * 0.60f + 0.10f); }
  static const uint32_t H[6] = {0xFFF4F0E8, 0xFF6A3A22, 0xFFD8C8B0, 0xFF2A2422, 0xFFC87A3A, 0xFFE8E0D8}, S_[4] = {0xFFB02A20, 0xFF2A5A8A, 0xFFE8B838, 0xFF3A7A4A};
  for (int k = 0; k < 12; k++) { /* dach z klinów */
    float a = k * PI_F / 6, b = a + PI_F / 6; uint32_t c = k & 1 ? 0xFFB02A20 : 0xFFF4F0E8;
    mb_paint(c, L_LINEN); V3 p = v3(cosf(a) * 3.3f, 2.40f, sinf(a) * 3.3f), q = v3(cosf(b) * 3.3f, 2.40f, sinf(b) * 3.3f), t = v3(0, 3.75f, 0); two(q, p, t, t); two(v3(q.x, 2.12f, q.z), v3(p.x, 2.12f, p.z), p, q); bulbs(v3(p.x, 2.10f, p.z), v3(q.x, 2.10f, q.z), 3, 0xFFFFE0A0);
  }
  mb_paint(0xFFC9A050, L_BRASS); mb_sphere(O, v3(0, 3.85f, 0), 0.16f, 0.2f, 0.16f, 10);
  for (int k = 0; k < 10; k++) for (int r = 0; r < 2; r++) {
    float a = (k + r * 0.5f) * PI_F / 5, R = r ? 1.55f : 2.45f, y = 0.10f + 0.16f * ((k * 3 + r) % 3); if (r && k & 1) continue;
    MB *o = O; static MB m; if (!m.v) mb_init(&m); mb_reset(&m); O = &m; horse_body(H[(k + r * 2) % 6], 0xFFE8D8A8, S_[(k + r) % 4], 0);
    for (int l = 0; l < 4; l++) { MB *o2 = O; static MB lg; if (!lg.v) mb_init(&lg); mb_reset(&lg); O = &lg; horse_leg(H[(k + r * 2) % 6]); O = o2; mb_append_tf(O, &lg, m4_mul(m4_translate(l & 1 ? 0.28f : -0.30f, 0.66f, l & 2 ? 0.07f : -0.07f), m4_rotz(l & 1 ? 0.8f : -0.7f))); }
    mb_paint(0xFFD8B050, L_BRASS); mb_cyl(O, v3(0, 0.3f, 0), 0.025f, 0.025f, 2.1f, 8, 0);
    O = o; mb_append_tf(O, &m, m4_mul(m4_translate(cosf(a) * R, 0.10f + y, sinf(a) * R), m4_mul(m4_roty(-a - PI_F / 2), m4_scale(0.8f, 0.8f, 0.8f))));
  }
}
static void tent_build(int seed, int lod) {
  int n = lod ? 8 : 16; uint32_t c = seed & 1 ? 0xFF2A5A8A : 0xFFB02A20;
  for (int k = 0; k < n; k++) {
    float a = k * 2 * PI_F / n, b = (k + 1) * 2 * PI_F / n; V3 p = v3(cosf(a) * 2.5f, 1.25f, sinf(a) * 2.5f), q = v3(cosf(b) * 2.5f, 1.25f, sinf(b) * 2.5f), t = v3(0, 3.5f, 0); int gap = k == (seed & 1 ? n / 4 : n / 4 - 1);
    mb_paint(k & 1 ? c : 0xFFF0E8D8, L_LINEN); P_.uvs = 0.8f; two(q, p, t, t); if (!gap) two(v3(q.x * 0.94f, 0, q.z * 0.94f), v3(p.x * 0.94f, 0, p.z * 0.94f), p, q);
    if (!lod) { mb_paint(0xFF6A5A48, L_WOOD); mb_beam(O, p, v3(p.x * 1.35f, 0, p.z * 1.35f), 0.008f); }
  }
  mb_paint(0xFF6A5A48, L_WOOD); mb_cyl(O, v3(0, 0, 0), 0.05f, 0.04f, 4.1f, 8, 0); mb_paint(0xFFE8B838, L_CLOTH); two(v3(0, 3.8f, 0), v3(0.7f, 3.85f, 0.05f), v3(0.7f, 4.0f, 0.05f), v3(0, 4.1f, 0));
}

static void loadbay_build(int lod, int soil) { /* praca.c: palety pod stosem, beczki, worki, wózek; ubita ziemia pod kołami */
  if (soil) { /* wyjeżdżona ziemia: ciemna w środku, na brzegu przechodzi w kolor placu */
    float c0 = 0.52f; int nx = lod ? 4 : 10, nz = lod ? 3 : 8;
    mb_paint(0xFFFFFFFF, L_DIRT); P_.uvs = 0.35f;
    for (int i = 0; i < nx; i++) for (int k = 0; k < nz; k++) {
      float x0 = -2.5f + 5.0f * i / nx, x1 = -2.5f + 5.0f * (i + 1) / nx, z0 = -1.3f + 4.4f * k / nz, z1 = -1.3f + 4.4f * (k + 1) / nz; int o = O->n;
      mb_quad_world(O, v3(x0, 0.006f, z1), v3(x1, 0.006f, z1), v3(x1, 0.006f, z0), v3(x0, 0.006f, z0));
      for (int j = o; j < O->n; j++) { Vert *v = &O->v[j]; float ex = fabsf(v->p[0]) / 2.5f, ez = fabsf(v->p[2] - 0.9f) / 2.2f, e = 1 - fminf(1, sqrtf(ex * ex + ez * ez) + 0.10f * sinf(v->p[0] * 3.1f) * cosf(v->p[2] * 2.7f)); e = CLAMP(e * 1.8f, 0, 1); for (int q = 0; q < 3; q++) v->c[q] = (uint8_t)(255 * (1 - (1 - c0 * (1 - q * 0.03f)) * e)); }
    }
  }
  for (int s = 0; s < (lod ? 1 : 3); s++) { float x0 = -0.52f + s * 0.352f, x1 = lod ? 0.52f : x0 + 0.335f; /* trzy palety */
    mb_paint(0xFFB49468, L_WOOD_LIGHT); P_.uvs = 1.4f;
    if (lod) { mb_box(O, v3(x0, 0, -0.245f), v3(x1, 0.045f, 0.255f)); continue; }
    for (int k = 0; k < 5; k++) { float z = -0.245f + k * 0.106f; mb_box(O, v3(x0, 0.034f, z), v3(x1, 0.045f, z + 0.076f)); }
    for (int k = 0; k < 3; k++) { float x = x0 + k * (x1 - x0 - 0.03f) / 2; mb_box(O, v3(x, 0, -0.245f), v3(x + 0.03f, 0.034f, 0.255f)); }
  }
  if (lod) return;
  model_add(O, MD_BARREL, -1.55f, 0, 0.35f, 0.4f, 1, 0); model_add(O, MD_SACKS, -1.45f, 0, -0.25f, 0.3f, 1, 0); model_add(O, MD_HANDTRUCK, 1.32f, 0, 0.10f, -0.7f, 1, 0);
}

/* ---------------------------------------------------------------- kolizje i budowa (wołane z town_deco.c) */
void lot_scan(const CDeco *d, void (*cb)(float, float, float, float, unsigned), void (*cc)(float, float, float, unsigned)) {
  const unsigned A = KXC_SOLID | KXC_CAR | KXC_BULLET, B = KXC_SOLID | KXC_CAR;
  switch (d->kind) {
    case DK_GASSTATION: cb(-1.2f, -2.35f, 2.2f, 1.05f, A); cb(2.75f, -2.27f, 1.75f, 1.13f, A); cc(PUMP[0][0], PUMP[0][1], 0.16f, A); cc(PUMP[1][0], PUMP[1][1], 0.16f, A); cc(-3.0f, 1.0f, 0.08f, A); cc(0.6f, 1.0f, 0.08f, A); cc(-5.3f, 2.9f, 0.09f, A); cc(5.2f, 1.8f, 0.10f, B); cc(4.95f, -2.2f, 0.22f, B); cc(5.35f, -1.75f, 0.22f, B); cb(-4.2f, -2.75f, 0.4f, 0.3f, B); break;
    case DK_PARKBOOTH: cb(0, -0.55f, 0.42f, 0.40f, A); cc(0, 0.95f, 0.06f, B); break;
    case DK_TERMINAL: cb(0, -0.1f, 7.0f, 2.5f, A); break;
    case DK_HANGAR: cb(-7.6f, 0, 0.08f, 3.9f, A); cb(7.6f, 0, 0.08f, 3.9f, A); cb(0, -3.9f, 7.6f, 0.08f, A); cb(-6.0f, 3.9f, 1.5f, 0.07f, A); cb(6.0f, 3.9f, 1.5f, 0.07f, A); break;
    case DK_TRIMOTOR: cb(-0.6f, 0, 3.6f, 0.5f, A); cc(0.9f, 1.8f, 0.3f, B); cc(0.9f, -1.8f, 0.3f, B); break;
    case DK_BIPLANE: cb(-0.3f, 0, 1.9f, 0.25f, A); cb(0.4f, 0, 0.45f, 2.4f, B); break;
    case DK_WINDSOCK: cc(0, 0, 0.08f, B); break;
    case DK_RACETRACK:
      for (int q = 0; q < 2; q++) { float r = q ? TRO : TRI, P = 4 * TLX + 2 * PI_F * r; int n = (int)(P / 1.5f); for (int k = 0; k < n; k++) { V3 a = oval(k * P / n, r, NULL), b = oval((k + 1) * P / n, r, NULL); if (!rail_gap(a) && !rail_gap(b)) for (int j = 0; j < 3; j++) cc(a.x + (b.x - a.x) * j / 3, a.z + (b.z - a.z) * j / 3, 0.26f, B); } }
      cb(0, -3.0f, 3.4f, 0.15f, A); cc(-4, -TRI + 0.25f, 0.08f, B); cc(-4, -TRO - 0.25f, 0.08f, B); break;
    case DK_GRANDSTAND: cb(0, 0.05f, 12.5f, 2.5f, A); break;
    case DK_WHITECITY: cb(-3.4f, 0, 0.8f, 0.7f, A); cb(3.4f, 0, 0.8f, 0.7f, A); break;
    case DK_FERRIS: cb(0, 0, 2.6f, 1.7f, B); cb(3.05f, 0.95f, 0.35f, 0.35f, A); break;
    case DK_CAROUSEL: cc(0, 0, 3.1f, B); break;
    case DK_LOADBAY: { CDeco u = *d; (void)u; cb(0, 0.005f, 0.52f, 0.25f, B); cb(-1.55f, 0.35f, 0.24f, 0.24f, A); cb(-1.45f, -0.25f, 0.30f, 0.22f, A); cb(1.32f, 0.10f, 0.22f, 0.16f, B); break; }
    case DK_TENT: for (int k = 0; k < 16; k++) { float a = (k + 0.5f) * PI_F / 8; if (k == 3 || k == 4) continue; cc(cosf(a) * 2.4f, sinf(a) * 2.4f, 0.42f, B); } break;
    default: break;
  }
}
void lot_build(int i, int lod) { /* geometria w układzie obiektu (O ustawione przez town_deco.c) */
  const CDeco *d = &G->deco[i];
  switch (d->kind) {
    case DK_GASSTATION: gas_build(lod); break;
    case DK_PARKROW: parkrow_build((int)(d->s + 0.5f), lod); break;
    case DK_PARKBOOTH: parkbooth_build(lod); break;
    case DK_TERMINAL: terminal_build(lod); break;
    case DK_HANGAR: hangar_build(lod); break;
    case DK_TRIMOTOR: trimotor_build(lod); break;
    case DK_BIPLANE: biplane_build(i, lod); break;
    case DK_WINDSOCK: mb_paint(0xFFF0ECE4, L_METAL); mb_cyl(O, v3(0, 0, 0), 0.06f, 0.04f, 3.2f, 8, 0); if (lod) break; for (int k = 0; k < 4; k++) { mb_paint(k & 1 ? 0xFFF4F0E8 : 0xFFE87A28, L_CLOTH); mb_cyl_x(O, v3(0.25f + k * 0.36f, 3.1f - k * k * 0.03f, 0), 0.20f - k * 0.03f, 0.36f, 12, 0); } break;
    case DK_RACETRACK: racetrack_build(lod); break;
    case DK_GRANDSTAND: grandstand_build(lod); break;
    case DK_WHITECITY: whitecity_build(lod); break;
    case DK_FERRIS: ferris_base(); break;
    case DK_CAROUSEL: carousel_base(); break;
    case DK_LOADBAY: loadbay_build(lod, tile_at((int)floorf(d->x), (int)floorf(d->z)) == 'l'); break;
    case DK_TENT: tent_build(i, lod); break;
    default: break;
  }
}
void lot_lights(const CDeco *d, float gy) {
  float c = cosf(d->yaw), s = sinf(d->yaw);
#define AT(lx, lz) d->x + (lx) * c + (lz) * s, 0, d->z - (lx) * s + (lz) * c
  #define L_(lx, y, lz, r, g, b, rad, kind) { V3 p = v3(AT(lx, lz)); addlight(p.x, gy + (y), p.z, r, g, b, rad, kind); }
  switch (d->kind) {
    case DK_GASSTATION: L_(-2.1f, 1.62f, 0.9f, 2.6f, 2.2f, 1.6f, 5.5f, 0) L_(-0.3f, 1.62f, 0.9f, 2.6f, 2.2f, 1.6f, 5.5f, 0) L_(-5.3f, 3.45f, 3.2f, 2.2f, 0.9f, 0.6f, 5, 1) L_(2.75f, 1.5f, -0.6f, 1.8f, 1.5f, 1.0f, 4, 5)
      { V3 p = v3(AT(-1.15f, -0.85f)); add_shop(p.x, p.z, s, c, 30); }
      break;
    case DK_PARKBOOTH: L_(0, 1.9f, 1.3f, 2.2f, 1.8f, 1.2f, 5, 5) break;
    case DK_TERMINAL: L_(0, 1.6f, 3.0f, 2.4f, 1.9f, 1.2f, 6, 5) L_(0, 1.6f, -3.1f, 2.4f, 1.9f, 1.2f, 6, 5) L_(0, 6.75f, 0, 3, 0.15f, 0.08f, 1, 4) break;
    case DK_HANGAR: L_(0, 2.2f, 1.0f, 2.2f, 1.9f, 1.4f, 7, 5) L_(0, 3.7f, 4.4f, 1.8f, 1.5f, 1.0f, 5, 5) break;
    case DK_GRANDSTAND: L_(-7, 3.9f, 1.2f, 2.2f, 1.9f, 1.4f, 7, 5) L_(7, 3.9f, 1.2f, 2.2f, 1.9f, 1.4f, 7, 5) L_(0, 3.0f, -3.2f, 2.2f, 1.8f, 1.2f, 6, 5) break;
    case DK_WHITECITY: L_(-3.4f, 2.6f, 1.4f, 2.8f, 2.0f, 1.1f, 6, 1) L_(3.4f, 2.6f, 1.4f, 2.8f, 2.0f, 1.1f, 6, 1) L_(0, 2.4f, -1.2f, 2.4f, 1.6f, 1.0f, 5, 1) break;
    case DK_FERRIS: L_(0, 3.4f, 1.6f, 2.8f, 1.5f, 0.9f, 8, 1) L_(0, 6.5f, -1.4f, 1.8f, 1.6f, 2.2f, 8, 1) break;
    case DK_CAROUSEL: L_(0, 2.0f, 2.2f, 2.8f, 2.0f, 1.0f, 6, 1) L_(0, 2.0f, -2.2f, 2.8f, 2.0f, 1.0f, 6, 1) break;
    case DK_TENT: L_(0, 1.6f, 0, 2.2f, 1.6f, 0.9f, 4.5f, 5) break;
    default: break;
  }
}

/* ---------------------------------------------------------------- ruchome: diabelski młyn, karuzela, wyścig koni */
void lots_draw(void) {
  static GMesh wheelG, gond, spin, body[6], leg[6]; static int built;
  if (!G) return;
  V3 c = g_camPos;
  if (!built) {
    built = 1;
    static const uint32_t CO[6] = {0xFF5A3420, 0xFF2A201C, 0xFF8A5A34, 0xFFC8C0B8, 0xFF6A2E1A, 0xFF463028}, SI[6] = {0xFFB02A20, 0xFFE8B838, 0xFF2A5A9A, 0xFFF0ECE4, 0xFF3A7A4A, 0xFF8A3A8A};
    MB b, *o = O; mb_init(&b); O = &b;
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 12; k++) {
      float a = k * PI_F / 6, e = a + PI_F / 6; V3 p = v3(cosf(a) * FR, sinf(a) * FR, s * 0.62f), q = v3(cosf(e) * FR, sinf(e) * FR, s * 0.62f);
      mb_paint(0xFFF0ECE4, L_METAL); mb_beam(O, p, q, 0.055f); mb_beam(O, v3(0, 0, s * 0.66f), p, 0.035f); mb_beam(O, v3(p.x * 0.6f, p.y * 0.6f, p.z), v3(q.x * 0.6f, q.y * 0.6f, q.z), 0.025f); if (s > 0) { mb_paint(0xFFB02A20, L_CARPAINT); mb_beam(O, p, v3(p.x, p.y, -0.62f), 0.03f); }
      bulbs(v3(p.x, p.y, s * 0.70f), v3(q.x, q.y, s * 0.70f), 4, k & 1 ? 0xFFFFE0A0 : 0xFFFF8060); bulbs(v3(p.x * 0.2f, p.y * 0.2f, s * 0.72f), v3(p.x * 0.9f, p.y * 0.9f, s * 0.70f), 5, 0xFFA0D0FF);
    }
    wheelG = gm_upload(&b); mb_reset(&b);
    mb_paint(0xFFE8E2D4, L_METAL); for (int s = -1; s <= 1; s += 2) mb_beam(O, v3(0, 0, s * 0.42f), v3(0, -0.75f, s * 0.42f), 0.022f);
    mb_paint(0xFFFFFFFF, L_CARPAINT); mb_rbox(O, v3(-0.38f, -1.02f, -0.45f), v3(0.38f, -0.72f, 0.45f), 0.05f); mb_paint(0xFF5A3A24, L_LEATHER); boxa(-0.30f, -0.73f, -0.40f, 0.30f, -0.70f, 0.40f); mb_paint(0xFFFFFFFF, L_LINEN); mb_cyl(O, v3(0, -0.14f, 0), 0.55f, 0.06f, 0.18f, 8, 1);
    gond = gm_upload(&b); mb_reset(&b);
    carousel_spin(); spin = gm_upload(&b);
    for (int k = 0; k < 6; k++) { mb_reset(&b); horse_body(CO[k], k == 3 ? 0xFFE8E4DC : 0xFF1A1412, SI[k], 1); body[k] = gm_upload(&b); mb_reset(&b); horse_leg(CO[k]); leg[k] = gm_upload(&b); }
    mb_free(&b); O = o;
  }
  float t = g_time;
  for (int i = 0; i < G->ndeco; i++) {
    const CDeco *d = &G->deco[i];
    if (d->kind != DK_FERRIS && d->kind != DK_CAROUSEL && d->kind != DK_RACETRACK) continue;
    float dx = d->x - c.x, dz = d->z - c.z, d2 = dx * dx + dz * dz;
    if (d2 > (r_shadow_active() ? 45 * 45 : 125 * 125)) continue;
    M4 m = m4_mul(m4_translate(d->x, town_terrain(d->x, d->z), d->z), m4_roty(d->yaw)); float h = clock_hour(); int open = h >= 12 && h < 23.5f;
    if (d->kind == DK_FERRIS) {
      if (!r_visible_sphere(d->x, FY, d->z, 6.5f)) continue;
      float a = open ? t * 0.16f : 0.4f; M4 hub = m4_mul(m, m4_translate(0, FY, 0)), w = m4_mul(hub, m4_rotz(a)); static const uint32_t C[4] = {0xFFB02A20, 0xFF2A5A8A, 0xFFE8B838, 0xFF3A7A4A};
      r_draw(&wheelG, &w, 0);
      for (int k = 0; k < 12; k++) { float b = a + k * PI_F / 6; M4 g = m4_mul(hub, m4_mul(m4_translate(cosf(b) * FR, sinf(b) * FR, 0), m4_rotz(open ? 0.07f * sinf(t * 1.3f + k * 1.9f) : 0))); r_draw(&gond, &g, C[k & 3]); }
    } else if (d->kind == DK_CAROUSEL) {
      if (!r_visible_sphere(d->x, 1.8f, d->z, 4.0f)) continue;
      M4 w = m4_mul(m, m4_roty(open ? t * 0.55f : 0.3f)); r_draw(&spin, &w, 0);
    } else { /* gonitwa co kilka minut w dzień: sześć koni, każdy z własnym tempem */
      if (h < 11 || h > 19 || d2 > 90 * 90) continue;
      for (int k = 0; k < 6; k++) {
        float tt = fmodf(t, 48.0f), sp = 7.2f + 0.35f * sinf(k * 2.3f), s = tt < 36 ? tt * sp + 1.1f * sinf(tt * 0.35f + k * 1.7f) * fminf(1, tt * 0.3f) : 36 * sp + 1.1f * sinf(36 * 0.35f + k * 1.7f) + (tt - 36) * 1.6f, r = 7.2f + (k % 6) * 0.52f; int gal = tt < 36;
        float yaw; V3 p = oval(s + TLX * 3 + PI_F * r - k * 0.2f, r, &yaw); M4 q = m4_mul(m, m4_mul(m4_translate(p.x, 0, p.z), m4_roty(yaw))); V3 wp = v3(q.m[12], q.m[13], q.m[14]);
        if (!r_visible_sphere(wp.x, wp.y + 0.7f, wp.z, 1.3f)) continue;
        float ph = s * (gal ? 1.05f : 2.2f) + k, bob = gal ? 0.07f * sinf(ph * 2) : 0.015f * sinf(ph * 2); M4 B = m4_mul(q, m4_mul(m4_translate(0, 0.02f + bob, 0), m4_rotz(gal ? 0.07f * cosf(ph * 2) : 0)));
        r_draw(&body[k], &B, 0);
        for (int l = 0; l < 4; l++) { float lp = ph * 2 + (l & 1 ? 0 : 2.4f) + (l & 2 ? 0.5f : 0), a = (gal ? 0.75f : 0.35f) * sinf(lp); M4 g = m4_mul(B, m4_mul(m4_translate(l & 1 ? 0.28f : -0.30f, 0.64f, l & 2 ? 0.07f : -0.07f), m4_rotz(a))); r_draw(&leg[k], &g, 0); }
        if (gal && !r_shadow_active() && d2 < 45 * 45) for (int u = 0; u < 3; u++) { float f = fmodf(t * 1.7f + u * 0.33f + k * 0.17f, 1.0f); V3 b = m4_point(q, v3(-0.5f - f * 1.1f, 0.06f + f * 0.25f, 0.1f * (u - 1))); r_puff(b.x, b.y, b.z, 0.12f + f * 0.3f, 0.55f, 0.47f, 0.36f, 0.22f * (1 - f)); }
      }
    }
  }
}
