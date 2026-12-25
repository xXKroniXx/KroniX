/* Towar na regałach i ladach wnętrz: każda branża ma swój asortyment 3D (akta w archiwum, lekarstwa w aptece,
 * chleb w piekarni...). Rzeczy są wtapiane w statyczną siatkę mapy, więc nie kosztują dodatkowych wywołań rysowania. */
#include "assets.h"
#include <string.h>

static MB *G_;
static uint32_t gs; /* deterministyczne losowanie: ten sam regał zawsze wygląda tak samo */
static float gr(void) { gs = gs * 1664525u + 1013904223u; return (float)((gs >> 8) & 0xFFFF) / 65536.0f; }
static int gi(int n) { return (int)(gr() * n); }
static void pt(uint32_t c, int layer) { mb_paint(c, layer); }
static void bx(float x, float y, float z, float w, float h, float d) { mb_box(G_, v3(x - w * 0.5f, y, z - d * 0.5f), v3(x + w * 0.5f, y + h, z + d * 0.5f)); }
static void cy(float x, float y, float z, float r0, float r1, float h, int caps) { mb_cyl(G_, v3(x, y, z), r0, r1, h, 10, caps); }

typedef struct { const char *map; int kind; } KindMap;
static const KindMap KM[] = {
  {"archiwum", GD_AKTA}, {"gabinet", GD_AKTA}, {"komenda", GD_AKTA}, {"bukmacher", GD_AKTA}, {"dworzec", GD_AKTA}, {"op_bank", GD_AKTA},
  {"s_apteka", GD_APTEKA}, {"szpital", GD_APTEKA}, {"piekarnia", GD_PIEKARNIA}, {"s_piekarnia", GD_PIEKARNIA},
  {"s_delikatesy", GD_SPOZYWCZE}, {"sklep", GD_NARZEDZIA}, {"warsztat", GD_NARZEDZIA}, {"pracownia", GD_ZEGARY},
  {"s_chopsuey", GD_HERBATA}, {"s_herbaciarnia", GD_HERBATA}, {"herbaciarnia", GD_HERBATA}, {"s_lombard", GD_LOMBARD}, {"s_trafika", GD_TYTON},
  {"trattoria", GD_ALKOHOL}, {"s_restauracja", GD_ALKOHOL}, {"op_hq", GD_ALKOHOL}, {"klub", GD_ALKOHOL}, {"melina", GD_ALKOHOL}, {"kasyno", GD_ALKOHOL}, {"s_pub", GD_ALKOHOL}};
int goods_kind(const char *map) {
  for (unsigned i = 0; i < sizeof KM / sizeof KM[0]; i++) if (!strcmp(KM[i].map, map)) return KM[i].kind;
  return GD_SPOZYWCZE;
}

/* --- pojedyncze rzeczy: podstawa na wysokości y, front w stronę -z; zwracają szerokość */
static float bottle(float x, float y, float z, float k) {
  static const uint32_t C[] = {0xFF23402A, 0xFF4A2A14, 0xFF7A4416, 0xFF1C2A22, 0xFF8A9A92, 0xFF5A1A1E};
  static const uint32_t L[] = {0xFFE8DCC0, 0xFFD8C080, 0xFFB03028, 0xFFF0ECE0, 0xFF2A3A5A};
  float r = 0.026f * k, h = (0.13f + gr() * 0.05f) * k;
  uint32_t c = C[gi(6)];
  pt(c, L_CHROME); cy(x, y, z, r, r, h, 0); cy(x, y + h, z, r, r * 0.36f, 0.035f * k, 0); cy(x, y + h + 0.035f * k, z, r * 0.36f, r * 0.36f, 0.05f * k, 0);
  pt(gi(2) ? 0xFFC8A860 : 0xFF6A4A2A, L_WOOD); cy(x, y + h + 0.08f * k, z, r * 0.42f, r * 0.42f, 0.012f * k, 2);
  pt(L[gi(5)], L_NEWSPAPER); P_.uvs = 0.6f; cy(x, y + h * 0.25f, z, r * 1.03f, r * 1.03f, h * 0.45f, 0);
  return r * 2.25f;
}
static float can(float x, float y, float z, float k) {
  static const uint32_t C[] = {0xFFB02A22, 0xFF2A5A8A, 0xFFD8A838, 0xFF3A7A48, 0xFFE8E0D0, 0xFF8A3A6A, 0xFFC86A28};
  float r = 0.034f * k, h = (0.075f + gi(3) * 0.018f) * k;
  int st = gi(3) ? 2 : 1;
  for (int i = 0; i < st; i++) {
    float yy = y + i * (h + 0.002f);
    uint32_t c = C[gi(7)];
    pt(0xFFB8BCC2, L_METAL); cy(x, yy, z, r, r, h, 2);
    pt(c, L_PAINT); cy(x, yy + h * 0.08f, z, r * 1.02f, r * 1.02f, h * 0.84f, 0);
    pt(0xFFF0E8D4, L_NEWSPAPER); P_.uvs = 0.5f; cy(x, yy + h * 0.38f, z, r * 1.04f, r * 1.04f, h * 0.26f, 0);
  }
  return r * 2.15f;
}
static float carton(float x, float y, float z, float hmax) {
  static const uint32_t C[] = {0xFFC84A30, 0xFFE8D8A8, 0xFF3A6A9A, 0xFFD8B048, 0xFF5A8A4A, 0xFFE0D8CC, 0xFF7A4A2A};
  float w = 0.05f + gr() * 0.07f, h = 0.08f + gr() * (hmax - 0.08f), d = 0.09f + gr() * 0.05f;
  uint32_t c = C[gi(7)], c2 = C[gi(7)];
  pt(c, L_PAINT); bx(x, y, z, w, h, d);
  pt(c2, L_PAINT); bx(x, y + h * 0.55f, z, w + 0.002f, h * 0.2f, d + 0.002f);
  pt(0xFFF4EEDC, L_NEWSPAPER); P_.uvs = 1.5f; bx(x, y + h * 0.15f, z - 0.001f, w * 0.7f, h * 0.3f, d + 0.002f);
  return w + 0.006f;
}
static float jar(float x, float y, float z, float k, int pharm) {
  static const uint32_t A[] = {0xFF6A3A14, 0xFFECE8DE, 0xFF24482E, 0xFF23365A, 0xFFECE8DE};
  static const uint32_t B[] = {0xFFB84A3A, 0xFFD8A040, 0xFF8AA04A, 0xFF7A2A3A, 0xFFE0C890, 0xFF9A6A3A};
  float r = (0.022f + gr() * 0.014f) * k, h = (0.07f + gr() * 0.05f) * k;
  pt(pharm ? A[gi(5)] : B[gi(6)], L_CHROME); cy(x, y, z, r, r, h, 0); cy(x, y + h, z, r, r * 0.75f, 0.01f, 0);
  pt(pharm ? 0xFF1E1A18 : 0xFFC8A860, pharm ? L_LEATHER : L_BRASS); cy(x, y + h + 0.01f, z, r * 0.8f, r * 0.8f, 0.018f, 2);
  pt(0xFFF6F0E0, L_NEWSPAPER); P_.uvs = 0.4f; cy(x, y + h * 0.2f, z, r * 1.03f, r * 1.03f, h * 0.5f, 0);
  return r * 2.3f;
}
static float binder(float x, float y, float z) {
  static const uint32_t C[] = {0xFF2A2420, 0xFF5A1E1E, 0xFF22382A, 0xFF1E2A44, 0xFF6A5030, 0xFF3A3430};
  float w = 0.026f + gr() * 0.020f, h = 0.22f + gr() * 0.05f;
  pt(C[gi(6)], L_LEATHER); bx(x, y, z, w, h, 0.17f);
  pt(0xFFEDE4CC, L_CLOTH); bx(x, y + h * 0.55f, z - 0.0855f, w * 0.72f, h * 0.24f, 0.002f);
  pt(0xFFB8A060, L_BRASS); bx(x, y + h * 0.18f, z - 0.0855f, w * 0.34f, 0.010f, 0.003f);
  return w + 0.002f;
}
static float book(float x, float y, float z, float hmax) {
  static const uint32_t C[] = {0xFF7A2420, 0xFF2A4A34, 0xFF26365E, 0xFF8A6430, 0xFF4A2A1C, 0xFF5E5A54, 0xFFA88A54, 0xFF3A2A4A};
  float w = 0.014f + gr() * 0.024f, h = hmax * (0.68f + gr() * 0.3f), d = 0.11f + gr() * 0.05f;
  uint32_t c = C[gi(8)];
  pt(c, L_LEATHER); bx(x, y, z, w, h, d);
  pt(gi(3) ? 0xFFD8B050 : 0xFFE8DCC0, L_BRASS);
  bx(x, y + h * 0.16f, z - d * 0.5f, w * 0.96f, 0.005f, 0.003f); bx(x, y + h * 0.86f, z - d * 0.5f, w * 0.96f, 0.005f, 0.003f);
  if (w > 0.022f) bx(x, y + h * 0.56f, z - d * 0.5f, w * 0.62f, h * 0.14f, 0.003f);
  return w + 0.0015f;
}
static float glassware(float x, float y, float z) { /* to, co stoi na barze */
  switch (gi(6)) {
    case 0: /* kolumna z kranem do piwa */
      pt(0xFFD8B050, L_BRASS); cy(x, y, z, 0.040f, 0.034f, 0.014f, 3); cy(x, y + 0.014f, z, 0.018f, 0.018f, 0.17f, 0); mb_sphere(G_, v3(x, y + 0.19f, z), 0.024f, 0.018f, 0.024f, 10);
      mb_cyl_z(G_, v3(x, y + 0.15f, z + 0.045f), 0.009f, 0.07f, 8, 3); cy(x, y + 0.115f, z + 0.078f, 0.006f, 0.008f, 0.035f, 1);
      pt(0xFF1E1410, L_WOOD); cy(x, y + 0.155f, z + 0.062f, 0.007f, 0.011f, 0.07f, 3); return 0.10f;
    case 1: /* odwrócone szklanki na serwecie */
      pt(0xFFF0EAE0, L_CLOTH); bx(x, y, z, 0.20f, 0.004f, 0.10f); pt(0xFFC8D4DA, L_CHROME);
      for (int k = 0; k < 6; k++) cy(x - 0.066f + (k % 3) * 0.066f, y + 0.004f, z - 0.024f + (k / 3) * 0.05f, 0.024f, 0.019f, 0.075f, 2);
      return 0.22f;
    case 2: /* kufel z pianą */
      pt(0xFFD89A30, L_CHROME); cy(x, y, z, 0.030f, 0.032f, 0.085f, 0); pt(0xFFFAF4E8, L_PLASTER); cy(x, y + 0.085f, z, 0.032f, 0.026f, 0.016f, 2);
      pt(0xFFC8D4DA, L_CHROME); mb_beam(G_, v3(x + 0.032f, y + 0.066f, z), v3(x + 0.054f, y + 0.056f, z), 0.005f); mb_beam(G_, v3(x + 0.054f, y + 0.056f, z), v3(x + 0.054f, y + 0.026f, z), 0.005f); mb_beam(G_, v3(x + 0.054f, y + 0.026f, z), v3(x + 0.031f, y + 0.018f, z), 0.005f);
      return 0.12f;
    case 3: /* popielniczka z cygarem */
      pt(0xFF5A6A62, L_CHROME); cy(x, y, z, 0.036f, 0.046f, 0.020f, 1); pt(0xFF3A3634, L_PLASTER); cy(x, y + 0.012f, z, 0.040f, 0.040f, 0.001f, 2);
      pt(0xFF5A3418, L_WOOD); mb_beam(G_, v3(x - 0.01f, y + 0.018f, z), v3(x + 0.062f, y + 0.026f, z + 0.012f), 0.006f); return 0.12f;
    case 4: return bottle(x, y, z, 1.1f);
    default: /* kieliszek koktajlowy */
      pt(0xFFD0DCE2, L_CHROME); cy(x, y, z, 0.024f, 0.020f, 0.004f, 3); cy(x, y + 0.004f, z, 0.004f, 0.004f, 0.055f, 0); cy(x, y + 0.058f, z, 0.004f, 0.036f, 0.038f, 0);
      pt(0xFFB8402A, L_CHROME); cy(x, y + 0.090f, z, 0.030f, 0.030f, 0.001f, 2); return 0.09f;
  }
}
static float filebox(float x, float y, float z) {
  float w = 0.17f, h = 0.15f + gi(2) * 0.05f;
  pt(gi(3) ? 0xFFB89A6A : 0xFF8A7A5E, L_CLOTH); bx(x, y, z, w, h, 0.20f);
  pt(0xFF9A7E50, L_CLOTH); bx(x, y + h - 0.035f, z, w + 0.008f, 0.037f, 0.207f);
  pt(0xFFF2EAD6, L_NEWSPAPER); P_.uvs = 1.2f; bx(x, y + h * 0.28f, z - 0.1005f, w * 0.52f, h * 0.34f, 0.002f);
  pt(0xFF2A2018, L_LEATHER); mb_cyl_z(G_, v3(x, y + h * 0.18f, z - 0.101f), 0.009f, 0.003f, 8, 3);
  return w + 0.012f;
}
static float loaf(float x, float y, float z) {
  static const uint32_t C[] = {0xFFC88A48, 0xFFB0743A, 0xFF9A602E, 0xFFD8A060};
  float r = 0.052f + gr() * 0.016f, h = 0.032f + gr() * 0.012f;
  pt(C[gi(4)], L_PLASTER); mb_sphere(G_, v3(x, y + h * 0.72f, z), r, h, 0.075f, 12);
  pt(0xFFECD0A0, L_PLASTER); for (int k = -1; k <= 1; k++) bx(x, y + h * 1.62f, z + k * 0.026f, r * 0.9f, 0.006f, 0.006f); /* nacięcia */
  return r * 2.05f;
}
static float basket(float x, float y, float z) { /* kosz bagietek */
  pt(0xFF8A6236, L_CLOTH); cy(x, y, z, 0.062f, 0.075f, 0.11f, 1); cy(x, y + 0.10f, z, 0.079f, 0.079f, 0.014f, 3);
  for (int k = 0; k < 6; k++) {
    float a = k * 1.047f, dx = sinf(a) * 0.036f, dz = cosf(a) * 0.036f;
    pt(k & 1 ? 0xFFC8904E : 0xFFB87C3E, L_PLASTER); cy(x + dx, y + 0.03f, z + dz, 0.016f, 0.014f, 0.24f + gr() * 0.04f, 2);
  }
  return 0.17f;
}
static void dial(float x, float y, float z, float r) { /* cyferblat frontem do -z, każdy z inną godziną */
  pt(0xFFD0A848, L_BRASS); mb_cyl_z(G_, v3(x, y, z), r * 1.14f, 0.012f, 18, 3);
  pt(0xFFF4ECD8, L_WHITE); mb_cyl_z(G_, v3(x, y, z - 0.004f), r, 0.010f, 18, 3);
  pt(0xFF181210, L_METAL);
  for (int k = 0; k < 12; k++) { float a = k * 0.5236f; bx(x + sinf(a) * r * 0.84f, y + cosf(a) * r * 0.84f - 0.0015f, z - 0.0095f, 0.004f, 0.004f, 0.002f); }
  float h1 = gr() * 6.283f, h2 = gr() * 6.283f;
  mb_beam(G_, v3(x, y, z - 0.0105f), v3(x + sinf(h1) * r * 0.5f, y + cosf(h1) * r * 0.5f, z - 0.0105f), 0.0016f);
  mb_beam(G_, v3(x, y, z - 0.0115f), v3(x + sinf(h2) * r * 0.76f, y + cosf(h2) * r * 0.76f, z - 0.0115f), 0.0011f);
}
static float clockItem(float x, float y, float z) {
  int t = gi(4);
  uint32_t w = gi(2) ? 0xFF5A3418 : 0xFF3A2214;
  if (t == 0) { /* kominkowy */
    pt(w, L_WOOD); mb_rbox(G_, v3(x - 0.10f, y, z - 0.04f), v3(x + 0.10f, y + 0.03f, z + 0.04f), 0.006f);
    mb_sphere(G_, v3(x, y + 0.075f, z), 0.075f, 0.075f, 0.034f, 14); dial(x, y + 0.078f, z - 0.036f, 0.045f); return 0.21f;
  }
  if (t == 1) { /* budzik z dzwonkami */
    pt(0xFFB8BCC2, L_CHROME); mb_cyl_z(G_, v3(x, y + 0.055f, z), 0.045f, 0.045f, 16, 3); dial(x, y + 0.055f, z - 0.024f, 0.036f);
    pt(0xFFD0A848, L_BRASS); for (int s = -1; s <= 1; s += 2) { mb_sphere(G_, v3(x + s * 0.026f, y + 0.106f, z), 0.017f, 0.013f, 0.017f, 8); cy(x + s * 0.028f, y, z, 0.005f, 0.005f, 0.018f, 3); }
    return 0.105f;
  }
  if (t == 2) { /* skrzynkowy */
    pt(w, L_WOOD); mb_rbox(G_, v3(x - 0.06f, y, z - 0.045f), v3(x + 0.06f, y + 0.23f, z + 0.045f), 0.008f); mb_rbox(G_, v3(x - 0.07f, y + 0.225f, z - 0.052f), v3(x + 0.07f, y + 0.245f, z + 0.052f), 0.006f);
    dial(x, y + 0.155f, z - 0.047f, 0.042f); pt(0xFFD0A848, L_BRASS); mb_cyl_z(G_, v3(x, y + 0.055f, z - 0.047f), 0.016f, 0.006f, 12, 3); bx(x, y + 0.055f, z - 0.047f, 0.003f, 0.05f, 0.004f);
    return 0.15f;
  }
  /* kieszonkowy na podstawce */
  pt(w, L_WOOD); bx(x, y, z, 0.07f, 0.012f, 0.05f); pt(0xFFD0A848, L_BRASS); mb_beam(G_, v3(x, y + 0.012f, z + 0.01f), v3(x, y + 0.085f, z + 0.01f), 0.002f);
  dial(x, y + 0.058f, z - 0.002f, 0.026f); return 0.085f;
}
static float tool(float x, float y, float z) {
  switch (gi(5)) {
    case 0: { /* puszka farby z uchem */
      static const uint32_t C[] = {0xFFB02A22, 0xFFE8E0D0, 0xFF2A5A48, 0xFFD8A838};
      uint32_t c = C[gi(4)];
      pt(0xFFA8ACB2, L_METAL); cy(x, y, z, 0.05f, 0.05f, 0.11f, 3); pt(c, L_PAINT); cy(x, y + 0.02f, z, 0.0512f, 0.0512f, 0.06f, 0);
      pt(0xFF8A8E94, L_METAL); mb_beam(G_, v3(x - 0.05f, y + 0.10f, z), v3(x, y + 0.155f, z), 0.002f); mb_beam(G_, v3(x, y + 0.155f, z), v3(x + 0.05f, y + 0.10f, z), 0.002f);
      return 0.112f;
    }
    case 1: /* skrzynka narzędziowa */
      pt(gi(2) ? 0xFF8A2A1E : 0xFF2A4A3A, L_PAINT); mb_rbox(G_, v3(x - 0.10f, y, z - 0.05f), v3(x + 0.10f, y + 0.09f, z + 0.05f), 0.006f);
      pt(0xFFC8CCD2, L_CHROME); bx(x, y + 0.05f, z - 0.051f, 0.02f, 0.024f, 0.004f); pt(0xFF1A1816, L_METAL); mb_cyl_x(G_, v3(x, y + 0.115f, z), 0.007f, 0.10f, 8, 3);
      bx(x - 0.05f, y + 0.088f, z, 0.008f, 0.03f, 0.012f); bx(x + 0.05f, y + 0.088f, z, 0.008f, 0.03f, 0.012f); return 0.21f;
    case 2: { /* kubek z pędzlami i śrubokrętami */
      pt(0xFF5A5E64, L_METAL); cy(x, y, z, 0.034f, 0.038f, 0.09f, 1);
      static const uint32_t H[] = {0xFFB8862A, 0xFFA82A22, 0xFF2A4A7A, 0xFF6A4424};
      for (int k = 0; k < 5; k++) { float a = k * 1.256f, dx = sinf(a) * 0.018f, dz = cosf(a) * 0.018f; pt(H[gi(4)], L_WOOD); mb_beam(G_, v3(x + dx, y + 0.02f, z + dz), v3(x + dx * 2.4f, y + 0.15f + gr() * 0.04f, z + dz * 2.4f), 0.006f); }
      return 0.09f;
    }
    case 3: /* pudełka gwoździ */
      for (int k = 0; k < 3; k++) { pt(k & 1 ? 0xFFB89A62 : 0xFFA88850, L_CLOTH); bx(x + (gr() - 0.5f) * 0.01f, y + k * 0.045f, z, 0.11f, 0.043f, 0.09f); pt(0xFFF0E8D4, L_NEWSPAPER); bx(x, y + k * 0.045f + 0.01f, z - 0.0455f, 0.06f, 0.024f, 0.002f); }
      return 0.125f;
    default: /* bańka oleju */
      pt(gi(2) ? 0xFF2A5A3A : 0xFFC8A030, L_PAINT); mb_rbox(G_, v3(x - 0.045f, y, z - 0.03f), v3(x + 0.045f, y + 0.15f, z + 0.03f), 0.006f); cy(x + 0.02f, y + 0.15f, z, 0.012f, 0.010f, 0.03f, 2);
      pt(0xFFF0E4C8, L_PAINT); mb_cyl_z(G_, v3(x, y + 0.08f, z - 0.030f), 0.028f, 0.003f, 12, 3); return 0.10f;
  }
}
static float tea(float x, float y, float z) {
  static const uint32_t C[] = {0xFF8A1E1E, 0xFF1E4A3A, 0xFF1E2A4A, 0xFFB08A30, 0xFF2A1A16};
  switch (gi(3)) {
    case 0: { float r = 0.034f + gr() * 0.010f, h = 0.11f + gr() * 0.05f; uint32_t c = C[gi(5)]; pt(c, L_PAINT); cy(x, y, z, r, r, h, 0); cy(x, y + h, z, r, r * 0.55f, 0.014f, 2);
      pt(0xFFD8B050, L_BRASS); cy(x, y + h * 0.1f, z, r * 1.02f, r * 1.02f, 0.008f, 0); cy(x, y + h * 0.88f, z, r * 1.02f, r * 1.02f, 0.008f, 0); mb_sphere(G_, v3(x, y + h + 0.018f, z), 0.008f, 0.007f, 0.008f, 6);
      pt(0xFFF0E0B0, L_NEWSPAPER); bx(x, y + h * 0.3f, z - r * 0.98f, r * 0.9f, h * 0.42f, 0.006f); return r * 2.2f; }
    case 1: { /* czajniczek */ uint32_t c = gi(2) ? 0xFFE8E4DA : 0xFF7A3A22; pt(c, L_CHROME); mb_sphere(G_, v3(x, y + 0.042f, z), 0.050f, 0.040f, 0.046f, 14); cy(x, y + 0.078f, z, 0.022f, 0.016f, 0.010f, 2); mb_sphere(G_, v3(x, y + 0.094f, z), 0.007f, 0.007f, 0.007f, 6);
      mb_beam(G_, v3(x + 0.040f, y + 0.040f, z), v3(x + 0.076f, y + 0.074f, z), 0.007f); mb_beam(G_, v3(x - 0.044f, y + 0.060f, z), v3(x - 0.070f, y + 0.050f, z), 0.004f); mb_beam(G_, v3(x - 0.070f, y + 0.050f, z), v3(x - 0.046f, y + 0.022f, z), 0.004f); return 0.155f; }
    default: { /* stos miseczek */ for (int k = 0; k < 4; k++) { MbRing r[3] = {{y + k * 0.018f, x, z, 0.018f, 0.018f}, {y + 0.014f + k * 0.018f, x, z, 0.034f, 0.034f}, {y + 0.034f + k * 0.018f, x, z, 0.044f, 0.044f}}; pt(k & 1 ? 0xFFE8E8EC : 0xFF3A5A9A, L_CHROME); mb_loft(G_, r, 3, 12, 2, 2); } return 0.095f; }
  }
}
static float pawn(float x, float y, float z) {
  switch (gi(6)) {
    case 0: return clockItem(x, y, z);
    case 1: model_add(G_, MD_RADIO, x, y, z, 0, 0.85f, 0); return 0.23f;
    case 2: { /* wazon */ MbRing r[5] = {{y, x, z, 0.022f, 0.022f}, {y + 0.05f, x, z, 0.044f, 0.044f}, {y + 0.11f, x, z, 0.036f, 0.036f}, {y + 0.15f, x, z, 0.016f, 0.016f}, {y + 0.18f, x, z, 0.026f, 0.026f}}; pt(gi(2) ? 0xFF2A5A8A : 0xFFB8443A, L_CHROME); mb_loft(G_, r, 5, 14, 2, 2); return 0.10f; }
    case 3: /* aparat mieszkowy */ pt(0xFF1A1614, L_LEATHER); mb_rbox(G_, v3(x - 0.055f, y, z - 0.02f), v3(x + 0.055f, y + 0.08f, z + 0.035f), 0.005f); bx(x, y + 0.012f, z - 0.045f, 0.06f, 0.056f, 0.05f); pt(0xFFD0D4DA, L_CHROME); mb_cyl_z(G_, v3(x, y + 0.04f, z - 0.075f), 0.018f, 0.014f, 12, 3); return 0.13f;
    case 4: /* szkatułka z biżuterią */ pt(0xFF5A1A22, L_VELVET); mb_rbox(G_, v3(x - 0.06f, y, z - 0.04f), v3(x + 0.06f, y + 0.045f, z + 0.04f), 0.005f); pt(0xFFE0BC60, L_BRASS); for (int k = 0; k < 6; k++) mb_sphere(G_, v3(x - 0.04f + k * 0.016f, y + 0.048f, z - 0.01f + (k & 1) * 0.018f), 0.007f, 0.007f, 0.007f, 6); return 0.135f;
    default: /* świecznik */ pt(0xFFD8DCE2, L_CHROME); cy(x, y, z, 0.034f, 0.026f, 0.012f, 3); cy(x, y + 0.012f, z, 0.007f, 0.007f, 0.12f, 0); cy(x, y + 0.13f, z, 0.014f, 0.018f, 0.014f, 3); pt(0xFFF4EEDC, L_PLASTER); cy(x, y + 0.144f, z, 0.009f, 0.009f, 0.07f, 2); return 0.08f;
  }
}
static float tobacco(float x, float y, float z) {
  if (gi(3) == 0) return jar(x, y, z, 1.35f, 0);
  static const uint32_t B[] = {0xFF7A2A1E, 0xFF2A4A32, 0xFFB08A3A, 0xFF1E2A44};
  if (gi(2)) { /* pudełka cygar, jedno otwarte */
    int n = 2 + gi(3);
    for (int k = 0; k < n; k++) { pt(0xFF9A6A3A, L_WOOD_LIGHT); bx(x, y + k * 0.036f, z, 0.15f, 0.034f, 0.11f); pt(B[gi(4)], L_PAINT); bx(x, y + k * 0.036f + 0.006f, z - 0.0555f, 0.09f, 0.022f, 0.002f); }
    pt(0xFF5A3418, L_WOOD); for (int k = 0; k < 6; k++) mb_cyl_z(G_, v3(x - 0.055f + k * 0.022f, y + n * 0.036f + 0.007f, z), 0.0085f, 0.095f, 7, 3);
    return 0.165f;
  }
  for (int k = 0; k < 4; k++) for (int j = 0; j < 2; j++) { pt(B[gi(4)], L_PAINT); bx(x - 0.03f + j * 0.06f, y + k * 0.03f, z, 0.056f, 0.028f, 0.08f); pt(0xFFF4ECD8, L_PAINT); bx(x - 0.03f + j * 0.06f, y + k * 0.03f + 0.008f, z - 0.0405f, 0.03f, 0.012f, 0.002f); } /* paczki papierosów */
  return 0.13f;
}

static float hat(float x, float y, float z) {
  static const uint32_t C[] = {0xFF3A3632, 0xFF6A5240, 0xFF24242A, 0xFF7A7468, 0xFF3C4650, 0xFF8A6A48, 0xFF5A2A30};
  uint32_t c = C[gi(7)]; int bowler = gi(4) == 0, lady = gi(4) == 0;
  pt(0xFF5A3A22, L_WOOD); cy(x, y, z, 0.030f, 0.026f, 0.008f, 2); cy(x, y, z, 0.007f, 0.007f, 0.06f, 0); y += 0.055f;
  pt(lady ? 0xFF8A3A5A : c, L_CLOTH); cy(x, y, z, 0.092f, 0.088f, 0.007f, 3);
  if (bowler || lady) mb_sphere(G_, v3(x, y + 0.012f, z), 0.056f, 0.056f, 0.062f, 12); else { cy(x, y + 0.006f, z, 0.058f, 0.050f, 0.060f, 2); pt(0xFF1A1614, L_CLOTH); bx(x, y + 0.060f, z, 0.018f, 0.008f, 0.080f); }
  pt(lady ? 0xFFE8D8C0 : 0xFF161214, L_CLOTH); cy(x, y + 0.008f, z, 0.0595f, 0.0585f, 0.018f, 0);
  return 0.195f;
}
static float shoes(float x, float y, float z) {
  static const uint32_t C[] = {0xFF1C1A20, 0xFF4A2A1A, 0xFF6A3A20, 0xFF2A1A16, 0xFF7A5A3A, 0xFF5A1E22};
  if (gi(5) == 0) { int n = 2 + gi(3); for (int k = 0; k < n; k++) { pt(gi(2) ? 0xFFD8CCB0 : 0xFFB89A6A, L_CLOTH); bx(x, y + k * 0.062f, z, 0.17f, 0.060f, 0.12f); pt(0xFF7A2A22, L_PAINT); bx(x, y + k * 0.062f + 0.018f, z - 0.0605f, 0.07f, 0.024f, 0.002f); } return 0.18f; }
  uint32_t c = C[gi(6)]; int hi = gi(3) == 0;
  for (int k = -1; k <= 1; k += 2) { float q = x + k * 0.032f; pt(0xFF1A120C, L_LEATHER); mb_rbox(G_, v3(q - 0.024f, y, z - 0.085f), v3(q + 0.024f, y + 0.010f, z + 0.065f), 0.004f); if (hi) bx(q, y - 0.0f, z + 0.045f, 0.03f, 0.02f, 0.03f);
    pt(c, L_LEATHER); mb_sphere(G_, v3(q, y + 0.022f, z - 0.045f), 0.024f, 0.020f, 0.042f, 9); mb_rbox(G_, v3(q - 0.021f, y + 0.008f, z - 0.03f), v3(q + 0.021f, y + (gi(2) ? 0.075f : 0.052f), z + 0.06f), 0.010f); }
  return 0.135f;
}
static float toy(float x, float y, float z) {
  static const uint32_t C[] = {0xFFC83A2A, 0xFF2A5A9A, 0xFFE0B038, 0xFF3A8A4A, 0xFFE8E0D0, 0xFF7A3A8A};
  switch (gi(6)) {
    case 0: { float r = 0.035f + gr() * 0.025f; pt(C[gi(6)], L_PAINT); mb_sphere(G_, v3(x, y + r, z), r, r, r, 12); pt(0xFFF0E8D8, L_PAINT); cy(x, y + r - 0.004f, z, r * 1.005f, r * 1.005f, 0.008f, 0); return r * 2.1f; }
    case 1: for (int k = 0; k < 6; k++) { int r = k < 3 ? 0 : k < 5 ? 1 : 2; pt(C[gi(6)], L_PAINT); bx(x + (k < 3 ? (k - 1) * 0.046f : k < 5 ? (k - 3.5f) * 0.046f : 0), y + r * 0.044f, z + (gr() - 0.5f) * 0.008f, 0.042f, 0.042f, 0.042f); } return 0.15f;
    case 2: /* miś */ pt(0xFFA8743E, L_CLOTH); mb_sphere(G_, v3(x, y + 0.045f, z), 0.040f, 0.045f, 0.036f, 10); mb_sphere(G_, v3(x, y + 0.108f, z), 0.030f, 0.028f, 0.028f, 10); for (int k = -1; k <= 1; k += 2) { mb_sphere(G_, v3(x + k * 0.022f, y + 0.132f, z), 0.011f, 0.011f, 0.007f, 7); mb_sphere(G_, v3(x + k * 0.030f, y + 0.014f, z - 0.034f), 0.015f, 0.014f, 0.026f, 8); mb_sphere(G_, v3(x + k * 0.043f, y + 0.060f, z - 0.012f), 0.012f, 0.012f, 0.026f, 8); }
      pt(0xFF1A1210, L_CHROME); for (int k = -1; k <= 1; k += 2) mb_sphere(G_, v3(x + k * 0.011f, y + 0.113f, z - 0.026f), 0.004f, 0.004f, 0.003f, 6); return 0.115f;
    case 3: /* autko */ pt(C[gi(3)], L_CARPAINT); mb_rbox(G_, v3(x - 0.065f, y + 0.014f, z - 0.026f), v3(x + 0.065f, y + 0.040f, z + 0.026f), 0.007f); mb_rbox(G_, v3(x - 0.045f, y + 0.038f, z - 0.022f), v3(x + 0.012f, y + 0.068f, z + 0.022f), 0.007f); pt(0xFF141214, L_PAINT); for (int k = 0; k < 4; k++) mb_cyl_z(G_, v3(x + (k & 1 ? 0.040f : -0.040f), y + 0.015f, z + (k & 2 ? 0.026f : -0.030f)), 0.015f, 0.006f, 10, 3); return 0.14f;
    case 4: /* bębenek */ pt(C[gi(3)], L_PAINT); cy(x, y, z, 0.044f, 0.044f, 0.062f, 0); pt(0xFFF0E8D8, L_PAINT); cy(x, y + 0.062f, z, 0.045f, 0.045f, 0.005f, 3); pt(0xFFD8B050, L_BRASS); cy(x, y, z, 0.046f, 0.046f, 0.008f, 0); return 0.10f;
    default: return carton(x, y, z, 0.16f);
  }
}
static float fabric(float x, float y, float z) {
  static const uint32_t C[] = {0xFF34363C, 0xFF2A3246, 0xFF4E4136, 0xFF7A2A30, 0xFF33463C, 0xFFB8A488, 0xFF8A8A92, 0xFFE8E0D0, 0xFF48566A};
  if (gi(3)) { /* bele w stosie, czołem do klienta */
    float r = 0.030f; for (int k = 0; k < 5; k++) { uint32_t c = C[gi(9)]; float q = x + (k < 3 ? (k - 1) * 2.05f * r : (k - 3.5f) * 2.05f * r), yy = y + (k < 3 ? r : r * 2.75f); pt(c, L_TWEED); mb_cyl_z(G_, v3(q, yy, z - 0.08f), r, 0.16f, 12, 3); pt(0xFFB89A6A, L_CLOTH); mb_cyl_z(G_, v3(q, yy, z - 0.083f), r * 0.32f, 0.004f, 8, 3); }
    return r * 6.3f;
  }
  int n = 3 + gi(4); for (int k = 0; k < n; k++) { pt(C[gi(9)], gi(2) ? L_LINEN : L_TWEED); mb_rbox(G_, v3(x - 0.075f, y + k * 0.024f, z - 0.065f), v3(x + 0.075f, y + k * 0.024f + 0.022f, z + 0.065f), 0.008f); }
  return 0.16f;
}
static float flower(float x, float y, float z) {
  static const uint32_t C[] = {0xFFC83A3A, 0xFFE8B8C8, 0xFFF0E8D8, 0xFFE8B83A, 0xFF8A5AB0, 0xFFE07A3A};
  uint32_t c = C[gi(6)]; int pot = gi(2); float r = 0.036f + gr() * 0.012f;
  pt(pot ? 0xFFA85A38 : 0xFF8A9298, pot ? L_PLASTER : L_METAL); cy(x, y, z, r * 0.72f, r, 0.075f, 1); cy(x, y + 0.070f, z, r * 1.08f, r * 1.08f, 0.010f, 0);
  int n = 7 + gi(4); for (int k = 0; k < n; k++) { float a = k * 2.4f, q = 0.010f + r * 1.1f * sqrtf((float)k / n), h = 0.13f + gr() * 0.045f; V3 t = v3(x + cosf(a) * q, y + h, z + sinf(a) * q); pt(0xFF3E6A34, L_LEATHER); mb_beam(G_, v3(x + cosf(a) * q * 0.4f, y + 0.07f, z + sinf(a) * q * 0.4f), t, 0.0024f); if (k & 1) mb_sphere(G_, v3((x + t.x) / 2, y + 0.105f, (z + t.z) / 2), 0.016f, 0.005f, 0.010f, 6); pt(c, L_CLOTH); mb_sphere(G_, t, 0.015f, 0.012f, 0.015f, 7); pt(0xFFE8C850, L_CLOTH); mb_sphere(G_, v3(t.x, t.y + 0.009f, t.z), 0.005f, 0.005f, 0.005f, 5); }
  return r * 2.9f;
}
static float radioset(float x, float y, float z) {
  if (gi(3)) { model_add(G_, MD_RADIO, x, y, z, 0, 0.80f + gr() * 0.12f, 0); return 0.24f; }
  int n = 6 + gi(6); for (int k = 0; k < n; k++) { static const uint32_t C[] = {0xFFB89A6A, 0xFF8A3A2A, 0xFF2A4A6A, 0xFFE0D8C0}; pt(C[gi(4)], L_NEWSPAPER); bx(x - 0.045f + k * 0.0085f, y, z, 0.007f, 0.150f, 0.150f); } /* płyty w kopertach */
  return 0.115f;
}
static float jewel(float x, float y, float z) {
  int t = gi(4);
  if (t == 0) { pt(0xFFD0A848, L_BRASS); MbRing r[3] = {{y, x, z, 0.030f, 0.030f}, {y + 0.012f, x, z, 0.014f, 0.014f}, {y + 0.07f, x, z, 0.010f, 0.010f}}; for (int k = 0; k < 2; k++) mb_cyl(G_, v3(x, r[k].y, z), r[k].rx, r[k + 1].rx, r[k + 1].y - r[k].y, 12, 1); mb_cyl_z(G_, v3(x, y + 0.09f, z - 0.006f), 0.030f, 0.012f, 16, 3); pt(0xFFF4ECD8, L_WHITE); mb_cyl_z(G_, v3(x, y + 0.09f, z - 0.008f), 0.025f, 0.004f, 16, 3); return 0.075f; }
  uint32_t v = gi(2) ? 0xFF3A1A2A : 0xFF1A2A3A; pt(v, L_VELVET);
  if (t < 3) { mb_rbox(G_, v3(x - 0.055f, y, z - 0.045f), v3(x + 0.055f, y + 0.022f, z + 0.045f), 0.005f); for (int k = 0; k < 8; k++) { float a = k * 0.7854f; pt(gi(3) ? 0xFFE6C468 : 0xFFE8ECF2, gi(2) ? L_BRASS : L_CHROME); mb_sphere(G_, v3(x + cosf(a) * 0.034f, y + 0.026f, z + sinf(a) * 0.026f), 0.007f, 0.007f, 0.007f, 7); } pt(gi(2) ? 0xFFB01E2A : 0xFF1E5AA0, L_CHROME); mb_sphere(G_, v3(x, y + 0.028f, z - 0.028f), 0.009f, 0.009f, 0.009f, 7); return 0.125f; }
  mb_sphere(G_, v3(x, y + 0.055f, z), 0.034f, 0.055f, 0.026f, 12); cy(x, y + 0.095f, z, 0.017f, 0.014f, 0.045f, 2); pt(0xFFF2EEE6, L_CHROME); for (int k = 0; k < 15; k++) { float a = 3.14159f * (0.08f + 0.84f * k / 14); mb_sphere(G_, v3(x + cosf(a) * 0.031f, y + 0.092f - sinf(a) * 0.036f, z - 0.018f - sinf(a) * 0.010f), 0.0052f, 0.0052f, 0.0052f, 6); } return 0.085f; /* popiersie z perłami */
}
static float meat(float x, float y, float z) {
  pt(0xFFE8E4DC, L_CHROME); mb_rbox(G_, v3(x - 0.075f, y, z - 0.055f), v3(x + 0.075f, y + 0.010f, z + 0.055f), 0.004f);
  switch (gi(3)) {
    case 0: for (int k = 0; k < 4; k++) { pt(k & 1 ? 0xFF8A3A2A : 0xFFA04A34, L_CARPAINT); mb_sphere(G_, v3(x, y + 0.022f + (k / 2) * 0.020f, z - 0.028f + (k & 1) * 0.036f), 0.066f, 0.013f, 0.014f, 9); } break;
    case 1: pt(0xFFB04A44, L_CARPAINT); mb_sphere(G_, v3(x - 0.01f, y + 0.040f, z), 0.056f, 0.034f, 0.042f, 12); pt(0xFFF0DCCC, L_PLASTER); mb_sphere(G_, v3(x - 0.01f, y + 0.050f, z), 0.050f, 0.030f, 0.037f, 12); pt(0xFFF2EBDD, L_PLASTER); mb_beam(G_, v3(x + 0.03f, y + 0.040f, z), v3(x + 0.078f, y + 0.044f, z), 0.008f); break;
    default: for (int k = 0; k < 3; k++) { pt(0xFF8AA0AC, L_CHROME); mb_sphere(G_, v3(x - 0.008f, y + 0.020f, z - 0.034f + k * 0.034f), 0.056f, 0.012f, 0.015f, 10); pt(0xFF6A808C, L_CHROME); mb_beam(G_, v3(x + 0.042f, y + 0.020f, z - 0.034f + k * 0.034f), v3(x + 0.066f, y + 0.020f, z - 0.042f + k * 0.034f), 0.006f); }
  }
  return 0.16f;
}
static float tonic(float x, float y, float z) { return gi(4) ? bottle(x, y, z, 0.72f + gr() * 0.25f) : gi(2) ? jar(x, y, z, 1.1f, 1) : carton(x, y, z, 0.11f); }

static float place(int kind, float x, float y, float z, float hmax) { /* x = lewy brzeg wolnego miejsca; rzecz staje na środku swojej szerokości */
  /* szerokość znamy dopiero po narysowaniu, więc rysujemy w zerze i przesuwamy */
  int i0 = G_->n;
  float w;
  switch (kind) {
    case GD_AKTA: w = binder(0, y, z); break;
    case GD_KSIAZKI: w = book(0, y, z, hmax); break;
    case GD_BAR: w = glassware(0, y, z); break;
    case GD_APTEKA: w = gi(4) ? jar(0, y, z, 1.15f, 1) : carton(0, y, z, 0.12f); break;
    case GD_PIEKARNIA: w = gi(5) ? loaf(0, y, z) : basket(0, y, z); break;
    case GD_NARZEDZIA: w = tool(0, y, z); break;
    case GD_ZEGARY: w = clockItem(0, y, z); break;
    case GD_HERBATA: w = tea(0, y, z); break;
    case GD_LOMBARD: w = pawn(0, y, z); break;
    case GD_TYTON: w = tobacco(0, y, z); break;
    case GD_ALKOHOL: w = bottle(0, y, z, 1.15f); break;
    case GD_KAPELUSZE: w = hat(0, y, z); break;
    case GD_BUTY: w = shoes(0, y, z); break;
    case GD_ZABAWKI: w = toy(0, y, z); break;
    case GD_TKANINY: w = fabric(0, y, z); break;
    case GD_KWIATY: w = flower(0, y, z); break;
    case GD_RADIA: w = radioset(0, y, z); break;
    case GD_BIZUTERIA: w = jewel(0, y, z); break;
    case GD_MIESO: w = meat(0, y, z); break;
    case GD_KOSMETYKI: w = tonic(0, y, z); break;
    default: { int t = gi(5); w = t < 2 ? can(0, y, z, 1.05f) : t < 4 ? carton(0, y, z, hmax) : jar(0, y, z, 1.4f, 0); }
  }
  for (int i = i0; i < G_->n; i++) G_->v[i].p[0] += x + w * 0.5f;
  return w;
}

/* rząd rzeczy od x0 do x1 na półce y; czasem przerwa — sklep, w którym ktoś kupuje */
static void row(int kind, float x0, float x1, float y, float z, float hmax) {
  float x = x0 + gr() * 0.02f;
  int guard = 0;
  while (guard++ < 40) {
    if (kind == GD_AKTA && gi(9) == 0) { if (x + 0.182f > x1) break; int i0 = G_->n; float w = filebox(0, y, z); for (int i = i0; i < G_->n; i++) G_->v[i].p[0] += x + w * 0.5f; x += w; continue; }
    if (gi(kind == GD_AKTA ? 14 : kind == GD_KSIAZKI ? 26 : 11) == 0) { x += 0.03f + gr() * 0.05f; continue; }
    if (kind == GD_BAR && gi(2)) { x += 0.08f + gr() * 0.12f; continue; }
    int i0 = G_->n;
    float w = place(kind, x, y, z + (gr() - 0.5f) * 0.012f, hmax);
    if (x + w > x1) { G_->n = i0; break; } /* nie mieści się: cofnij */
    x += w + (kind == GD_AKTA || kind == GD_KSIAZKI ? 0 : 0.004f + gr() * 0.008f);
  }
}

void goods_shelf(MB *dst, int kind, uint32_t seed, M4 tf) {
  MB m;
  mb_init(&m);
  G_ = &m;
  gs = seed * 2654435761u + 77;
  static const float Y[4] = {0.09f, 0.42f, 0.74f, 1.04f};
  if (kind == GD_AKTA) { for (int k = 0; k < 4; k++) row(kind, -0.45f, 0.45f, Y[k], -0.015f, 0.26f); }
  else for (int k = 0; k < 4; k++) {
    if (kind == GD_ALKOHOL) row(kind, -0.45f, 0.45f, Y[k], 0.035f, 0.24f); /* drugi rząd butelek w głębi */
    row(kind, -0.45f, 0.45f, Y[k], -0.045f, 0.24f);
  }
  mb_append_tf(dst, &m, tf);
  mb_free(&m);
}
void goods_bar(MB *dst, int kind, uint32_t seed, M4 tf) {
  MB m;
  mb_init(&m);
  G_ = &m;
  gs = seed * 3266489917u + 11;
  row(kind == GD_ALKOHOL ? GD_BAR : kind, -0.46f, 0.46f, 0, 0, 0.16f);
  mb_append_tf(dst, &m, tf);
  mb_free(&m);
}
int goods_bookcase(const char *map, int kind) { /* sklep trzyma w szafie towar, dom i biuro — książki */
  return kind >= GD_KAPELUSZE || !strncmp(map, "s_", 2) || !strcmp(map, "sklep") || !strcmp(map, "warsztat") ? kind : GD_KSIAZKI;
}
void goods_counter(MB *dst, int kind, uint32_t seed, M4 tf) {
  MB m;
  mb_init(&m);
  G_ = &m;
  gs = seed * 2246822519u + 5;
  if (kind == GD_AKTA) { /* biuro: stosy teczek i pieczątki */
    for (int k = 0; k < 3; k++) {
      float x = -0.30f + k * 0.28f;
      if (gi(3) == 0) { pt(0xFF3A2414, L_WOOD); cy(x, 0, 0, 0.016f, 0.012f, 0.02f, 3); cy(x, 0.02f, 0, 0.006f, 0.010f, 0.04f, 2); continue; }
      int n = 2 + gi(5);
      for (int j = 0; j < n; j++) { pt(gi(3) ? 0xFFC8A870 : 0xFFE8E0CC, L_CLOTH); bx(x + (gr() - 0.5f) * 0.012f, j * 0.009f, (gr() - 0.5f) * 0.012f, 0.13f, 0.0085f, 0.18f); }
    }
  } else row(kind == GD_ALKOHOL ? GD_ALKOHOL : kind, -0.44f, 0.44f, 0, 0, 0.13f);
  /* gablota ma 15 cm wysokości: wyższe rzeczy przycinamy skalą */
  float top = 0;
  for (int i = 0; i < m.n; i++) if (m.v[i].p[1] > top) top = m.v[i].p[1];
  if (top > 0.135f) { float k = 0.135f / top; for (int i = 0; i < m.n; i++) m.v[i].p[1] *= k; }
  mb_append_tf(dst, &m, tf);
  mb_free(&m);
}
