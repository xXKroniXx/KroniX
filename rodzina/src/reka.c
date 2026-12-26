/* Rzeczy w dłoniach postaci: gazeta, papieros, parasol, teczka, miotła, skrzypce... Układ wynika z położenia dłoni
 * w bieżącej klatce animacji, więc ten sam rekwizyt pasuje do każdego klipu i każdej budowy ciała. */
#include "engine.h"
#include "assets.h"

static GMesh PM[PR_COUNT], bow;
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
/* dłonie (środek chwytu), kierunki przedramion, szyja, głowa: w świecie; s = wzrost postaci */
void hand_prop_draw(int prop, V3 hl, V3 hr, V3 dl, V3 dr, V3 neck, V3 head, float yaw, float gy, float s, uint32_t tint) {
  if (prop <= 0 || prop >= PR_COUNT || !PM[prop].vao) return;
  V3 up = v3(0, 1, 0), fw = v3(sinf(yaw), 0, cosf(yaw)), rt = v3(-cosf(yaw), 0, sinf(yaw));
  M4 m;
  switch (prop) {
    case PR_PAPER: { /* między dłońmi, druk ku oczom */
      V3 c = v3mul(v3add(hl, hr), 0.5f), e = v3(head.x, head.y + 0.07f * s, head.z), d = v3sub(c, e);
      V3 f = v3norm(v3(d.x, d.y * 0.55f, d.z)), y = v3norm(v3sub(up, v3mul(f, f.y)));
      m = basis(v3add(c, v3mul(y, -0.085f)), f, up);
      break;
    }
    case PR_CIG: m = basis(v3add(hr, v3(rt.x * -0.006f + fw.x * 0.01f, 0.018f, rt.z * -0.006f + fw.z * 0.01f)), v3add(fw, v3(rt.x * 0.4f, 0.25f, rt.z * 0.4f)), up); break;
    case PR_UMBRELLA: m = basis(hr, v3add(fw, v3(0, -0.10f, 0)), v3add(up, v3mul(rt, -0.12f))); break;
    case PR_BROOM: { /* trzonek przez obie dłonie do ziemi */
      V3 a = hl.y > hr.y ? hl : hr, b = hl.y > hr.y ? hr : hl, d = v3sub(b, a);
      if (d.y > -0.04f) d.y = -0.04f;
      d = v3norm(d); if (d.y > -0.55f) { d.y = -0.55f; d = v3norm(d); }
      float t = (gy + 0.015f - b.y) / d.y; V3 g = v3add(b, v3mul(d, t));
      V3 u = v3mul(d, -1); m = basis(g, v3cross(rt, u), u);
      break;
    }
    case PR_VIOLIN: { /* podbródek → lewa dłoń, smyczek z prawej dłoni ku strunom */
      V3 a = v3add(neck, v3(fw.x * 0.055f - rt.x * 0.045f, 0.030f * s, fw.z * 0.055f - rt.z * 0.045f)), d = v3sub(hl, a);
      m = basis(a, d, up);
      V3 st = v3add(a, v3mul(v3norm(d), 0.10f)); st.y += 0.022f;
      M4 w = basis(hr, v3sub(st, hr), up);
      r_draw(&bow, &w, tint);
      break;
    }
    case PR_BAG: m = basis(v3add(v3mul(v3add(hl, v3mul(dl, -0.05f)), 1), v3(fw.x * 0.02f, 0.03f, fw.z * 0.02f)), fw, up); break;
    case PR_PAPERS: m = basis(v3add(hl, v3add(v3mul(dl, -0.05f), v3(0, 0.022f, 0))), fw, up); break;
    case PR_SPONGE: m = basis(v3add(hr, v3mul(dr, 0.02f)), fw, up); break;
    case PR_CANE: { if (hr.y - gy > 0.60f) return; /* dłoń przy twarzy: laska odstawiona */
      V3 u = v3norm(v3sub(hr, v3(hr.x + fw.x * 0.05f, gy, hr.z + fw.z * 0.05f))); float k = (hr.y - gy) / 0.40f; m = m4_mul(basis(hr, v3cross(rt, u), u), m4_scale(1, k > 0.3f ? k : 0.3f, 1)); break; }
    case PR_CLIPBOARD: m = basis(v3add(hl, v3add(v3mul(dl, 0.03f), v3add(v3mul(fw, 0.045f), v3(rt.x * 0.015f, 0.022f, rt.z * 0.015f)))), v3add(fw, v3(rt.x * 0.25f, 0.42f, rt.z * 0.25f)), up); break;
    case PR_LETTER: m = basis(v3add(hl, v3add(v3mul(dl, 0.03f), v3add(v3mul(fw, 0.030f), v3(rt.x * 0.010f, 0.016f, rt.z * 0.010f)))), v3add(fw, v3(rt.x * 0.15f, 0.62f, rt.z * 0.15f)), up); break;
    case PR_BATON: { V3 d = v3norm(v3add(v3add(v3mul(dr, 0.55f), v3mul(fw, 0.75f)), v3(0, 0.25f, 0))); m = basis(hr, d, up); break; } /* przedłuża przedramię, lekko uniesiona */
    case PR_TORCH: m = basis(v3add(hr, v3mul(fw, 0.01f)), v3add(fw, v3add(v3mul(dr, 0.45f), v3(0, -0.10f, 0))), up); break;
    case PR_WHISTLE: m = basis(v3add(hr, v3add(v3mul(dr, 0.02f), v3mul(fw, -0.012f))), fw, up); break;
    case PR_HANDBAG: m = basis(v3add(hl, v3mul(dl, -0.06f)), fw, up); break;
    default: m = basis(hr, fw, up); break; /* teczka, butelka, kubek: pionowo z prawej dłoni */
  }
  r_draw(&PM[prop], &m, tint);
}
