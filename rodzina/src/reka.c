/* Rzeczy w dłoniach postaci: gazeta, papieros, parasol, teczka, miotła, skrzypce... Położenie wynika z dłoni w bieżącej klatce animacji,
 * więc ten sam rekwizyt pasuje do każdego klipu i każdej budowy ciała, a dłoń dostaje z powrotem opis chwytu i naprawdę go trzyma. */
#include "engine.h"
#include "assets.h"

static GMesh PM[PR_COUNT], bow;
uint32_t g_hatTint = 0xFF4A4238;
static void cylv(MB *b, V3 a, float r0, float r1, float h, int seg) { mb_cyl(b, a, r0, r1, h, seg, 3); }

void hand_props_build(void) {
  MB b;
  for (int k = 1; k <= PR_COUNT; k++) {
    mb_init(&b);
    switch (k) {
      case PR_PAPER: { /* rozłożona gazeta: dwie szpalty zgięte w grzbiecie; początek w środku dolnej krawędzi, przód ku -z (czytelnik) */
        for (int s = -1; s <= 1; s += 2) for (int f = 0; f < 2; f++) {
          float x0 = 0, x1 = s * 0.150f, z1 = -0.030f, e = f ? 0.0012f : 0;
          mb_paint(f ? 0xFFD8D0BC : 0xFFE6DFCC, L_NEWSPAPER);
          V3 a = v3(x0, 0, e), c = v3(x1, 0, z1 + e), d = v3(x1, 0.235f, z1 + e), g = v3(x0, 0.235f, e);
          if ((s > 0) == !f) mb_quad(&b, c, a, g, d, 0, 0, 1, 1); else mb_quad(&b, a, c, d, g, 0, 0, 1, 1);
        }
        break;
      }
      case PR_CIG:
        mb_paint(0xFFF2EEE4, L_PLASTER); mb_cyl_z(&b, v3(0, 0, 0.012f), 0.0021f, 0.030f, 6, 3);
        mb_paint(0xFFFF7A30, L_PLASTER); P_.emis = 1.4f; mb_cyl_z(&b, v3(0, 0, 0.0285f), 0.0022f, 0.004f, 6, 3); P_.emis = 0;
        break;
      case PR_UMBRELLA: { /* czasza z ośmiu klinów, zakrzywiona rączka */
        mb_paint(0xFF3A2A1C, L_WOOD); cylv(&b, v3(0, -0.05f, 0), 0.0045f, 0.0040f, 0.50f, 6);
        mb_paint(0xFF1A1A20, L_CLOTH); P_.uvs = 6;
        for (int f = 0; f < 2; f++) for (int i = 0; i < 16; i++) for (int j = 0; j < 4; j++) {
          V3 q[4];
          for (int n = 0; n < 4; n++) {
            int ii = i + (n == 1 || n == 2), jj = j + (n > 1);
            float a = ii / 16.0f * 6.2831853f, t = jj / 4.0f, r = 0.285f * sinf(t * 1.45f) / sinf(1.45f) * (ii & 1 ? 0.965f : 1), y = 0.455f - 0.125f * t * t - (ii & 1 ? 0 : 0.006f * t);
            q[n] = v3(sinf(a) * r, y - f * 0.002f, cosf(a) * r);
          }
          if (f) mb_quad(&b, q[0], q[1], q[2], q[3], 0, 0, 1, 1); else mb_quad(&b, q[3], q[2], q[1], q[0], 0, 0, 1, 1);
        }
        mb_paint(0xFF9A9AA0, L_METAL); cylv(&b, v3(0, 0.45f, 0), 0.003f, 0.0015f, 0.03f, 6);
        break;
      }
      case PR_CASE:
        mb_paint(0xFF5A3420, L_LEATHER); mb_rbox(&b, v3(-0.028f, -0.180f, -0.115f), v3(0.028f, -0.022f, 0.115f), 0.008f);
        mb_paint(0xFF3E2214, L_LEATHER); mb_box(&b, v3(-0.0295f, -0.105f, -0.116f), v3(0.0295f, -0.098f, 0.116f));
        mb_box(&b, v3(-0.006f, -0.006f, -0.032f), v3(0.006f, 0.002f, 0.032f)); for (int s = -1; s <= 1; s += 2) mb_box(&b, v3(-0.005f, -0.024f, s * 0.030f - 0.004f), v3(0.005f, -0.002f, s * 0.030f + 0.004f));
        mb_paint(0xFFC8A860, L_BRASS); for (int s = -1; s <= 1; s += 2) mb_box(&b, v3(-0.031f, -0.112f, s * 0.062f - 0.006f), v3(0.031f, -0.092f, s * 0.062f + 0.006f));
        break;
      case PR_BROOM: /* trzonek wzdłuż y, szczotka u dołu (początek przy ziemi) */
        mb_paint(0xFFB08850, L_WOOD); cylv(&b, v3(0, 0.10f, 0), 0.0065f, 0.0060f, 0.72f, 8);
        mb_paint(0xFFC8A050, L_WOOD); P_.uvs = 5; cylv(&b, v3(0, 0.0f, 0), 0.062f, 0.018f, 0.115f, 10);
        mb_paint(0xFF8A2A20, L_CLOTH); cylv(&b, v3(0, 0.082f, 0), 0.0330f, 0.0300f, 0.008f, 10);
        break;
      case PR_BAG: /* papierowa torba z zakupami na przedramieniu */
        mb_paint(0xFFB8925E, L_WHITE); mb_box_faces(&b, v3(-0.060f, -0.060f, -0.040f), v3(0.060f, 0.110f, 0.040f), 55);
        mb_paint(0xFFD8A860, L_WHITE); mb_sphere(&b, v3(-0.028f, 0.125f, 0), 0.016f, 0.052f, 0.018f, 8); mb_sphere(&b, v3(0.002f, 0.118f, 0.006f), 0.016f, 0.050f, 0.018f, 8);
        mb_paint(0xFF4E7A34, L_WHITE); mb_sphere(&b, v3(0.034f, 0.112f, -0.004f), 0.024f, 0.026f, 0.024f, 8);
        break;
      case PR_VIOLIN: /* wzdłuż +z od podbródka do lewej dłoni, góra +y */
        mb_paint(0xFF8A3C18, L_WOOD); mb_sphere(&b, v3(0, 0, 0.050f), 0.042f, 0.013f, 0.046f, 12); mb_sphere(&b, v3(0, 0, 0.122f), 0.034f, 0.012f, 0.040f, 12); mb_box(&b, v3(-0.022f, -0.011f, 0.05f), v3(0.022f, 0.011f, 0.13f));
        mb_paint(0xFF1C1412, L_WOOD); mb_box(&b, v3(-0.007f, 0.008f, 0.085f), v3(0.007f, 0.018f, 0.262f)); mb_box(&b, v3(-0.010f, 0.010f, -0.002f), v3(0.010f, 0.017f, 0.032f));
        mb_paint(0xFF6A2C12, L_WOOD); mb_sphere(&b, v3(0, 0.008f, 0.272f), 0.010f, 0.012f, 0.014f, 8);
        break;
      case PR_PAPERS: /* plik gazet na przedramieniu */
        for (int i = 0; i < 5; i++) { mb_paint(i & 1 ? 0xFFD8D0BC : 0xFFE4DDCA, L_NEWSPAPER); mb_box(&b, v3(-0.075f + i * 0.001f, i * 0.0065f, -0.055f), v3(0.075f + i * 0.001f, i * 0.0065f + 0.006f, 0.055f - (i % 3) * 0.002f)); }
        break;
      case PR_LETTER: { /* list złożony wcześniej na trzy: lekko pofalowana kartka z rzędami pisma; pion wzdłuż +z od dłoni, przód ku górze */
        static const float Y[4] = {0, 0.006f, 0.001f, 0.007f};
        for (int i = 0; i < 3; i++) {
          float z0 = -0.030f + i * 0.050f, z1 = z0 + 0.050f;
          mb_paint(0xFFF0E7D0, L_PLASTER);
          mb_quad(&b, v3(-0.054f, Y[i], z0), v3(0.054f, Y[i], z0), v3(0.054f, Y[i + 1], z1), v3(-0.054f, Y[i + 1], z1), 0, 0, 1, 1);
          mb_paint(0xFFDCD2B8, L_PLASTER);
          mb_quad(&b, v3(-0.054f, Y[i + 1] - 0.0008f, z1), v3(0.054f, Y[i + 1] - 0.0008f, z1), v3(0.054f, Y[i] - 0.0008f, z0), v3(-0.054f, Y[i] - 0.0008f, z0), 0, 0, 1, 1);
          mb_paint(0xFF3A3A50, L_PLASTER);
          for (int k = 0; k < 4; k++) { float t = (k + 0.6f) / 4.4f, y = Y[i] + (Y[i + 1] - Y[i]) * t + 0.0007f, z = z0 + 0.050f * t, w = (i * 4 + k) % 5 == 4 ? 0.012f : 0.040f - ((i * 7 + k * 3) % 4) * 0.004f; mb_quad(&b, v3(-0.042f, y, z), v3(w, y, z), v3(w, y, z + 0.0022f), v3(-0.042f, y, z + 0.0022f), 0, 0, 1, 1); }
        }
        break;
      }
      case PR_BOTTLE:
        mb_paint(0xFF2A4A2C, L_WHITE); cylv(&b, v3(0, -0.05f, 0), 0.0150f, 0.0150f, 0.080f, 10); cylv(&b, v3(0, 0.030f, 0), 0.0150f, 0.0060f, 0.020f, 10); cylv(&b, v3(0, 0.050f, 0), 0.0060f, 0.0060f, 0.030f, 8);
        break;
      case PR_SPONGE:
        mb_paint(0xFFD8C080, L_CLOTH); mb_rbox(&b, v3(-0.026f, -0.018f, -0.012f), v3(0.026f, 0.018f, 0.012f), 0.004f);
        break;
      case PR_CUP:
        mb_paint(0xFFF0EAE0, L_PLASTER); cylv(&b, v3(0, -0.020f, 0), 0.0130f, 0.0170f, 0.036f, 12);
        mb_paint(0xFF3A2010, L_PLASTER); cylv(&b, v3(0, 0.0125f, 0), 0.0155f, 0.0155f, 0.001f, 12);
        break;
      case PR_CANE:
        mb_paint(0xFF3E2416, L_WOOD); cylv(&b, v3(0, -0.40f, 0), 0.0050f, 0.0062f, 0.40f, 8); mb_paint(0xFFB89048, L_BRASS); mb_sphere(&b, v3(0, 0.004f, 0), 0.0105f, 0.0095f, 0.0105f, 8);
        break;
      case PR_HANDBAG:
        mb_paint(0xFF3A1E1A, L_LEATHER); mb_rbox(&b, v3(-0.015f, -0.155f, -0.046f), v3(0.015f, -0.080f, 0.046f), 0.006f); mb_paint(0xFFC8A860, L_BRASS); mb_box(&b, v3(-0.016f, -0.082f, -0.036f), v3(0.016f, -0.078f, 0.036f));
        mb_paint(0xFF3A1E1A, L_LEATHER); for (int s = -1; s <= 1; s += 2) mb_box(&b, v3(-0.002f, -0.080f, s * 0.030f - 0.002f), v3(0.002f, 0.0f, s * 0.030f + 0.002f)); mb_box(&b, v3(-0.002f, -0.003f, -0.032f), v3(0.002f, 0.001f, 0.032f));
        break;
      case PR_CLIPBOARD: /* deseczka z listem przewozowym (leży na lewym przedramieniu) i ołówek: osobno niżej */
        mb_paint(0xFF7A5230, L_WOOD); mb_box(&b, v3(-0.048f, -0.003f, -0.062f), v3(0.048f, 0.001f, 0.066f)); mb_paint(0xFFF0EADA, L_PLASTER); mb_box(&b, v3(-0.043f, 0.001f, -0.058f), v3(0.043f, 0.0022f, 0.054f));
        mb_paint(0xFF6A6458, L_PLASTER); for (int i = 0; i < 9; i++) mb_box_faces(&b, v3(-0.036f, 0.0022f, 0.040f - i * 0.0105f), v3(0.036f - (i * 7 % 5) * 0.007f, 0.0026f, 0.0425f - i * 0.0105f), 8);
        mb_paint(0xFFB8BCC4, L_CHROME); mb_box(&b, v3(-0.016f, 0.001f, 0.052f), v3(0.016f, 0.007f, 0.066f));
        break;
      case PR_BATON: /* drewniana pałka, dłoń trzyma koniec z rzemieniem; dłuższa część ku +z */
        mb_paint(0xFF2E1A10, L_WOOD); mb_cyl_z(&b, v3(0, 0, 0.115f), 0.0098f, 0.270f, 9, 3); mb_sphere(&b, v3(0, 0, 0.250f), 0.0098f, 0.0098f, 0.0098f, 8); mb_paint(0xFF1A1210, L_LEATHER); mb_cyl_z(&b, v3(0, 0, 0.0f), 0.0112f, 0.062f, 9, 3); mb_sphere(&b, v3(0, 0, -0.034f), 0.0120f, 0.0120f, 0.0070f, 8);
        break;
      case PR_TORCH: /* latarka: niklowana tuleja, szersza głowica ze świecącym szkłem */
        mb_paint(0xFFB4B6BC, L_CHROME); mb_cyl_z(&b, v3(0, 0, 0.010f), 0.0115f, 0.115f, 10, 3); mb_cyl_z(&b, v3(0, 0, 0.082f), 0.0190f, 0.034f, 12, 3); mb_paint(0xFFFFF2C8, L_WHITE); P_.emis = 2.6f; mb_cyl_z(&b, v3(0, 0, 0.1000f), 0.0165f, 0.003f, 12, 3); P_.emis = 0;
        break;
      case PR_WHISTLE: mb_paint(0xFFC8CAD0, L_CHROME); mb_cyl_z(&b, v3(0, 0.004f, -0.008f), 0.0042f, 0.026f, 7, 3); break;
      case PR_HAT: { /* kapelusz: początek na środku ronda, główka w górę, z wgnieceniem i wstążką */
        static const float R[7] = {0.0f, 0.052f, 0.094f, 0.098f, 0.096f, 0.054f, 0.0f}, Y[7] = {0.0035f, 0.004f, 0.012f, 0.0145f, 0.0165f, 0.009f, 0.009f};
        mb_paint(0xFFFFFFFF, L_CLOTH); P_.uvs = 5;
        for (int j = 0; j < 6; j++) for (int i = 0; i < 24; i++) { V3 q[4]; for (int n = 0; n < 4; n++) { float a = (i + (n == 1 || n == 2)) / 24.0f * 6.2831853f; int jj = j + (n > 1); float c = cosf(a), s = sinf(a); q[n] = v3(s * R[jj] * 0.90f, Y[jj] - (R[jj] > 0.08f ? 0.010f * c * c * (c > 0 ? 1.0f : -0.4f) : 0), c * R[jj] * 1.10f); } if (j < 3) mb_quad(&b, q[3], q[2], q[1], q[0], 0, 0, 1, 1); else mb_quad(&b, q[3], q[2], q[1], q[0], 0, 0, 1, 1); }
        static const float CR[5] = {0.054f, 0.053f, 0.049f, 0.036f, 0.0f}, CY[5] = {0.008f, 0.040f, 0.066f, 0.070f, 0.058f};
        for (int j = 0; j < 4; j++) for (int i = 0; i < 20; i++) { V3 q[4]; for (int n = 0; n < 4; n++) { float a = (i + (n == 1 || n == 2)) / 20.0f * 6.2831853f; int jj = j + (n > 1); q[n] = v3(sinf(a) * CR[jj] * (0.92f - 0.10f * (jj > 1 && cosf(a) > 0.5f)), CY[jj], cosf(a) * CR[jj] * 1.12f); } mb_quad(&b, q[0], q[1], q[2], q[3], 0, 0, 1, 1); }
        mb_paint(0xFF505050, L_CLOTH); for (int i = 0; i < 20; i++) { V3 q[4]; for (int n = 0; n < 4; n++) { float a = (i + (n == 1 || n == 2)) / 20.0f * 6.2831853f; q[n] = v3(sinf(a) * 0.0505f, n > 1 ? 0.022f : 0.009f, cosf(a) * 0.0612f); } mb_quad(&b, q[0], q[1], q[2], q[3], 0, 0, 1, 1); }
        break;
      }
      case PR_FLOWERS: { /* bukiet w papierze */
        mb_paint(0xFFE8E0CC, L_WHITE); cylv(&b, v3(0, -0.060f, 0), 0.010f, 0.040f, 0.120f, 12); mb_paint(0xFF8A2030, L_CLOTH); cylv(&b, v3(0, -0.012f, 0), 0.0235f, 0.0245f, 0.008f, 12);
        static const uint32_t KW[4] = {0xFFC83040, 0xFFF0E8E0, 0xFFE8B040, 0xFFD87090};
        for (int i = 0; i < 11; i++) { float a = i * 2.399f, r = 0.011f * sqrtf((float)i); mb_paint(0xFF3E6A30, L_WHITE); mb_sphere(&b, v3(sinf(a) * r * 1.1f, 0.066f, cosf(a) * r * 1.1f), 0.010f, 0.008f, 0.010f, 6); mb_paint(KW[i % 4], L_WHITE); mb_sphere(&b, v3(sinf(a) * r, 0.080f + 0.006f * (i % 3), cosf(a) * r), 0.0105f, 0.0090f, 0.0105f, 8); }
        break;
      }
      case PR_WEDKA: { /* wędka wzdłuż +z od dłoni, kołowrotek, żyłka od szczytówki do wody (dłoń trzyma ją zawsze pod tym samym kątem) */
        mb_paint(0xFFC89A60, L_WOOD); V3 a = v3(0, 0, -0.16f), q = v3(0, 0, 0.10f); mb_beam(&b, a, q, 0.011f); mb_paint(0xFF7A4A28, L_WOOD); V3 v = q; for (int k = 1; k <= 8; k++) { float t = k / 8.0f; V3 w = v3(0, -0.10f * t * t, 0.10f + 1.35f * t); mb_beam(&b, v, w, 0.0062f - 0.0045f * t); v = w; }
        mb_paint(0xFF9AA0A6, L_METAL); mb_cyl_x(&b, v3(0, -0.028f, 0.13f), 0.020f, 0.028f, 10, 3); mb_paint(0xFFE8E4DC, L_CLOTH); mb_wire(&b, v, v3(0, -1.55f, 0.55f), 0.0016f); break; }
      case PR_PALKA: /* kij baseballowy wzdłuż +z, początek między dłońmi */
        mb_paint(0xFFC89A5E, L_WOOD_LIGHT); mb_cyl_z(&b, v3(0, 0, -0.062f), 0.0125f, 0.010f, 10, 3); for (int k = 0; k < 7; k++) { static const float RR[8] = {0.0070f, 0.0072f, 0.0085f, 0.0110f, 0.0145f, 0.0172f, 0.0180f, 0.0165f}; float z0 = -0.058f + k * 0.072f, z1 = z0 + 0.072f; for (int i = 0; i < 10; i++) { float a = i * 0.6283f, c = a + 0.6283f; mb_quad_world(&b, v3(sinf(a) * RR[k], cosf(a) * RR[k], z0), v3(sinf(c) * RR[k], cosf(c) * RR[k], z0), v3(sinf(c) * RR[k + 1], cosf(c) * RR[k + 1], z1), v3(sinf(a) * RR[k + 1], cosf(a) * RR[k + 1], z1)); } } mb_sphere(&b, v3(0, 0, 0.446f), 0.0165f, 0.0165f, 0.010f, 10); break;
      case PR_KIJ: /* kij golfowy wzdłuż +z: skórzany uchwyt, stalowy trzonek, główka */
        mb_paint(0xFF3A2A22, L_LEATHER); mb_cyl_z(&b, v3(0, 0, 0), 0.0068f, 0.14f, 8, 3); mb_paint(0xFFB8B4AC, L_CHROME); mb_cyl_z(&b, v3(0, 0, 0.26f), 0.0036f, 0.40f, 7, 0); mb_paint(0xFF7A4A2A, L_CARPAINT); mb_sphere(&b, v3(0.018f, 0, 0.462f), 0.030f, 0.017f, 0.015f, 10); break;
      case PR_APPLE: mb_paint(0xFFB02A22, L_WHITE); mb_sphere(&b, v3(0, 0, 0), 0.019f, 0.017f, 0.019f, 12); mb_paint(0xFF4A3018, L_WOOD); cylv(&b, v3(0, 0.014f, 0), 0.0012f, 0.0010f, 0.011f, 5); break;
      case PR_COUNT: mb_paint(0xFF5A3420, L_WOOD); mb_cyl_z(&b, v3(0, 0, 0.15f), 0.0028f, 0.40f, 6, 3); mb_paint(0xFFE8E0D0, L_CLOTH); mb_box(&b, v3(-0.002f, -0.010f, -0.04f), v3(0.002f, -0.008f, 0.34f)); break;
    }
    if (b.n) { if (k == PR_COUNT) bow = gm_upload(&b); else PM[k] = gm_upload(&b); }
    mb_free(&b);
  }
}
/* oś +z ku f, +y możliwie ku u */
static M4 basis(V3 p, V3 f, V3 u) {
  f = v3norm(f);
  V3 x = v3norm(v3cross(u, f)), y = v3cross(f, x);
  M4 m = m4_identity();
  m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z; m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z; m.m[8] = f.x; m.m[9] = f.y; m.m[10] = f.z; m.m[12] = p.x; m.m[13] = p.y; m.m[14] = p.z;
  return m;
}
V3 g_cane_tip;
/* gdzie leży rzecz i jak trzymają ją dłonie: wszystko w układzie modelu postaci (przód +z, lewa strona +x, ziemia y = 0) */
void hand_prop_place(int prop, const PropAt *a, PropHold *h, M4 *m) {
  V3 hr = a->palm[1]; const V3 up = v3(0, 1, 0), fw = v3(0, 0, 1), rt = v3(-1, 0, 0), hl = a->palm[0], dl = a->dir[0], dr = a->dir[1]; m[0] = m[1] = m4_identity();
#define BAR(k, P, Y, R, OWN) (h[k] = (PropHold){PH_BAR, P, v3norm(Y), R, OWN})
  switch (prop) {
    case PR_PAPER: { /* między dłońmi, druk ku oczom */
      V3 c = v3mul(v3add(a->pinch[0], a->pinch[1]), 0.5f), e = v3(a->head.x, a->head.y + 0.07f, a->head.z), d = v3sub(c, e);
      V3 f = v3norm(v3(d.x, d.y * 0.55f, d.z)), y = v3norm(v3sub(up, v3mul(f, f.y)));
      m[0] = basis(v3add(c, v3mul(y, -0.085f)), f, up);
      for (int k = 0; k < 2; k++) h[k] = (PropHold){PH_TAKE, m4_point(m[0], v3(k ? -0.140f : 0.140f, 0.072f, -0.026f)), y, 0, 0}; /* za boczne brzegi */
      break;
    }
    case PR_CIG: { /* między palcami; przy ustach filtr trafia do ust, a żar jest po drugiej stronie */
      V3 mo = v3(a->head.x, a->head.y + 0.028f, a->head.z + 0.070f), d = v3sub(a->cig, mo); float l = v3len(d), w = (0.16f - l) / 0.08f; w = w < 0 ? 0 : w > 1 ? 1 : w;
      m[0] = basis(a->cig, v3add(v3mul(a->cigD, 1 - w), v3mul(d, w / fmaxf(l, 1e-3f))), up); h[1].pose = PH_CIG; break;
    }
    case PR_UMBRELLA: { V3 y = v3norm(v3(0.10f, 1, -0.06f)), p = v3add(a->neck, v3(-0.085f, -0.165f, 0.150f)); m[0] = basis(p, v3cross(v3cross(y, fw), y), y); BAR(1, p, y, 0.0045f, 0); break; } /* przed ramieniem, czasza nad głową */
    case PR_BROOM: { /* trzonek przez obie dłonie do ziemi */
      int t0 = hl.y > hr.y ? 0 : 1; V3 p = a->palm[t0], q = a->palm[!t0], d = v3sub(q, p);
      if (d.y > -0.04f) d.y = -0.04f;
      d = v3norm(d); float lo = fminf(0.96f, fmaxf(0.55f, (p.y - 0.015f) / 0.75f)); /* koniec trzonka sięga górnej dłoni */
      if (d.y > -lo) { float h = sqrtf(d.x * d.x + d.z * d.z), k = sqrtf(1 - lo * lo) / fmaxf(h, 1e-3f); d = v3(d.x * k, -lo, d.z * k); }
      float t = (0.015f - q.y) / d.y; V3 g = v3add(q, v3mul(d, t)), u = v3mul(d, -1); m[0] = basis(g, v3cross(rt, u), u);
      for (int k = 0; k < 2; k++) BAR(k, v3add(g, v3mul(u, v3dot(v3sub(a->palm[k], g), u))), u, 0.0063f, 0);
      break;
    }
    case PR_VIOLIN: { /* podbródek → lewa dłoń, smyczek z prawej dłoni ku strunom */
      V3 p = v3add(a->neck, v3(0.040f, 0.004f, 0.046f)), d = v3sub(hl, p), u = v3norm(v3(d.x * 0.85f, d.y * 0.35f, d.z + 0.30f * v3len(d))); m[0] = basis(p, u, up);
      V3 st = v3add(p, v3mul(u, 0.10f)); st.y += 0.022f; V3 c = v3sub(st, a->pinch[1]), b = v3add(v3cross(up, u), v3(0, 0.16f, 0)); c = v3sub(c, v3mul(u, v3dot(c, u))); /* smyczek w poprzek strun, ręka jeździ z nim tak daleko, jak w klipie */
      float l = v3len(c); b = v3norm(v3add(b, v3mul(c, 0.30f / fmaxf(l, 0.05f)))); l = l < 0.06f ? 0.06f : l > 0.30f ? 0.30f : l; V3 g = v3sub(st, v3mul(b, l)); m[1] = basis(g, b, up);
      V3 n = v3add(p, v3mul(u, 0.232f)); n.y += 0.010f; BAR(0, n, u, 0.0095f, 0); h[1] = (PropHold){PH_TAKE, g, b, 0, 0};
      break;
    }
    case PR_BAG: m[0] = basis(v3add(v3add(hl, v3mul(dl, -0.05f)), v3(0, 0.03f, 0.02f)), fw, up); h[0].pose = PH_CRADLE; break;
    case PR_PAPERS: m[0] = basis(v3add(hl, v3add(v3mul(dl, -0.05f), v3(0, 0.022f, 0))), fw, up); h[0].pose = PH_CRADLE; break;
    case PR_SPONGE: m[0] = basis(v3add(hr, v3mul(dr, 0.02f)), fw, up); h[1].pose = PH_CRADLE; break;
    case PR_CANE: { /* dłoń leży na gałce, palce schodzą z przodu; laska stoi czubkiem na ziemi */
      V3 q = v3sub(hr, a->tip), u = v3norm(q); float k = v3len(q) / 0.40f; m[0] = m4_mul(basis(hr, v3cross(rt, u), u), m4_scale(1, k > 0.3f ? k : 0.3f, 1)); BAR(1, hr, v3(1, 0, 0), 0.0100f, 0); break;
    }
    case PR_CLIPBOARD: m[0] = basis(v3add(hl, v3add(v3mul(dl, 0.03f), v3(-0.015f, 0.022f, 0.045f))), v3(-0.25f, 0.42f, 1), up); h[0].pose = PH_CRADLE; h[1].pose = PH_PINCH; break;
    case PR_LETTER: { V3 f = v3norm(v3(-0.15f, 0.62f, 1)); m[0] = basis(v3add(a->pinch[0], v3mul(f, 0.018f)), f, up); h[0].pose = PH_PINCH; break; }
    case PR_BATON: { V3 d = v3norm(v3add(v3add(v3mul(dr, 0.55f), v3mul(fw, 0.75f)), v3(0, 0.25f, 0))); m[0] = basis(hr, d, up); BAR(1, hr, d, 0.0112f, 0.8f); h[1].pose = PH_DIAG; break; } /* przedłuża przedramię, lekko uniesiona */
    case PR_TORCH: { hr.y = fminf(hr.y, a->neck.y - 0.30f); hr.z *= 0.85f; /* przy biodrze, przedramię lekko w dół */ V3 d = v3norm(v3add(fw, v3add(v3mul(dr, 0.45f), v3(0, -0.10f, 0)))); m[0] = basis(hr, d, up); BAR(1, hr, d, 0.0115f, 1); h[1].pose = PH_DIAG; break; }
    case PR_PALKA: case PR_KIJ: { /* obie dłonie jedna za drugą, prawa bliżej końca */
      V3 d = v3sub(a->palm[1], a->palm[0]), c = v3mul(v3add(a->palm[0], a->palm[1]), 0.5f); if (v3len(d) < 0.02f) d = v3add(up, fw); d = v3norm(v3add(v3norm(d), v3mul(v3cross(rt, dr), 0.25f))); m[0] = basis(c, d, fabsf(d.y) > 0.9f ? fw : up);
      for (int k = 0; k < 2; k++) BAR(k, v3add(c, v3mul(d, k ? 0.024f : -0.024f)), d, prop == PR_KIJ ? 0.0068f : 0.0074f, 0); break; }
    case PR_WEDKA: { hr.y = fminf(hr.y, a->neck.y - 0.26f); V3 d = v3norm(v3add(fw, v3(0, 0.42f, 0))); m[0] = basis(hr, d, up); BAR(1, hr, d, 0.0112f, 1); break; }
    case PR_WHISTLE: m[0] = basis(a->pinch[1], fw, up); h[1].pose = PH_PINCH; break;
    case PR_HAT: m[0] = basis(v3add(a->pinch[1], v3mul(rt, 0.088f)), fw, up); h[1].pose = PH_PINCH; break; /* za rondo */
    case PR_APPLE: m[0] = basis(v3add(hr, v3mul(dr, 0.02f)), fw, up); h[1].pose = PH_CRADLE; break;
    case PR_HANDBAG: m[0] = basis(v3add(hl, v3mul(dl, -0.06f)), fw, up); h[0].pose = PH_CRADLE; break;
    case PR_CASE: m[0] = basis(v3add(hr, v3(0, 0.002f, 0)), fw, up); BAR(1, hr, fw, 0.0050f, 0); break; /* teczka wisi na zgiętych palcach */
    default: m[0] = basis(hr, fw, up); BAR(1, hr, up, prop == PR_CUP ? 0.0160f : prop == PR_FLOWERS ? 0.0140f : 0.0150f, 0.5f); break; /* butelka, kubek: pionowo z prawej dłoni */
  }
#undef BAR
}
void hand_prop_draw(int prop, const M4 *model, const M4 *m, uint32_t tint) {
  if (prop <= 0 || prop >= PR_COUNT || !PM[prop].vao) return;
  if (prop == PR_HAT) tint = g_hatTint;
  M4 w = m4_mul(*model, m[0]); r_draw(&PM[prop], &w, tint);
  if (prop == PR_VIOLIN) { w = m4_mul(*model, m[1]); r_draw(&bow, &w, tint); }
}
