/* Broń w widoku pierwszej osoby: dłonie w rękawach marynarki + Colt, Winchester, Thompson. */
#include "engine.h"

static GMesh WM[4], WMA[4]; /* broń + prawa dłoń z rękawem; WMA: do celowania przez przyrządy */
static GMesh HANDL, FIST[2]; /* lewa dłoń (podtrzymująca broń), pięści: prawa, lewa */
static GMesh FLASH;

static void steel(uint32_t c) { mb_paint(c, L_METAL); }
static void wood(uint32_t c) { mb_paint(c, L_WOOD); P_.uvs = 6; }
/* broń w układzie chwytu: pięść w (0,0,0), lufa ku -z, góra +y; wymiary 1,75x większe niż w świecie (z oczu wygląda naturalnie) */
void weapon_model(int w, MB *b) {
  int aimed = w & 8, n0 = b->n; /* 8: wersja do celowania, bez kolby (oko jest tuż nad nią, zasłoniłaby pół ekranu) */
  w &= 7;
  if (w == WPN_PISTOL) { /* Colt 1911 */
    float y = 0.052f;
    steel(0xFF2A2C31);
    mb_rbox(b, v3(-0.0150f, y, -0.172f), v3(0.0150f, y + 0.036f, 0.040f), 0.0050f); /* zamek */
    for (int k = 0; k < 7; k++) mb_box(b, v3(-0.0156f, y + 0.004f, 0.008f + k * 0.0040f), v3(0.0156f, y + 0.032f, 0.0100f + k * 0.0040f)); /* nacięcia */
    steel(0xFF1F2125);
    mb_rbox(b, v3(-0.0135f, y - 0.016f, -0.150f), v3(0.0135f, y + 0.002f, 0.034f), 0.0040f); /* szkielet */
    mb_cyl_z(b, v3(0, y + 0.020f, -0.174f), 0.0075f, 0.008f, 14, 3);
    mb_paint(0xFF050506, L_WHITE); mb_cyl_z(b, v3(0, y + 0.020f, -0.1786f), 0.0052f, 0.0006f, 12, 3); /* wylot lufy */
    steel(0xFF16171A);
    mb_box(b, v3(-0.0018f, y + 0.036f, -0.160f), v3(0.0018f, y + 0.0425f, -0.150f)); /* muszka */
    mb_box(b, v3(-0.0085f, y + 0.036f, 0.024f), v3(-0.0025f, y + 0.0425f, 0.032f)); mb_box(b, v3(0.0025f, y + 0.036f, 0.024f), v3(0.0085f, y + 0.0425f, 0.032f)); /* szczerbinka */
    mb_rbox(b, v3(-0.0045f, y + 0.014f, 0.038f), v3(0.0045f, y + 0.040f, 0.052f), 0.003f); /* kurek */
    mb_arch_z(b, v3(0, 0, 0), 0.001f, 0.001f, 0.001f, 0, 1, 3);
    for (int k = 0; k < 8; k++) { /* kabłąk spustu */
      float a0 = 3.1416f + k * 0.3927f, a1 = a0 + 0.3927f;
      mb_beam(b, v3(0, y - 0.014f + sinf(a0) * 0.026f, -0.052f + cosf(a0) * 0.024f), v3(0, y - 0.014f + sinf(a1) * 0.026f, -0.052f + cosf(a1) * 0.024f), 0.0026f);
    }
    mb_beam(b, v3(0, y - 0.012f, -0.046f), v3(0, y - 0.032f, -0.052f), 0.0030f); /* spust */
    M4 g = m4_mul(m4_translate(0, 0, 0.004f), m4_rotx(0.30f)); /* pochylony chwyt */
    MB h; mb_init(&h);
    steel(0xFF1F2125); mb_rbox(&h, v3(-0.0125f, -0.078f, -0.020f), v3(0.0125f, y - 0.004f, 0.024f), 0.0040f);
    wood(0xFF6A4226); mb_rbox(&h, v3(-0.0165f, -0.070f, -0.016f), v3(0.0165f, 0.030f, 0.020f), 0.0060f);
    mb_append_tf(b, &h, g); mb_free(&h);
  } else if (w == WPN_SHOTGUN) { /* Winchester 1897 */
    float y = 0.050f;
    steel(0xFF26282D);
    mb_cyl_z(b, v3(0, y + 0.024f, -0.420f), 0.0125f, 0.640f, 18, 3);
    mb_cyl_z(b, v3(0, y - 0.002f, -0.370f), 0.0115f, 0.520f, 16, 3); /* magazynek rurowy */
    mb_cyl_z(b, v3(0, y + 0.024f, -0.738f), 0.0140f, 0.012f, 18, 3);
    mb_paint(0xFF050506, L_WHITE); mb_cyl_z(b, v3(0, y + 0.024f, -0.7446f), 0.0098f, 0.0008f, 14, 3);
    mb_paint(0xFFC8A050, L_BRASS); mb_sphere(b, v3(0, y + 0.039f, -0.735f), 0.003f, 0.003f, 0.003f, 8);
    steel(0xFF3A3C42); mb_rbox(b, v3(-0.0190f, y - 0.022f, -0.110f), v3(0.0190f, y + 0.040f, 0.070f), 0.0070f); /* komora */
    steel(0xFF17181B); mb_rbox(b, v3(0.0180f, y + 0.008f, -0.070f), v3(0.0200f, y + 0.026f, 0.010f), 0.0008f); mb_rbox(b, v3(-0.0040f, y + 0.030f, 0.060f), v3(0.0040f, y + 0.052f, 0.076f), 0.003f);
    wood(0xFF7A4A28);
    MbRing fr[] = {{0, 0, 0, 0.0185f, 0.0165f}, {0.010f, 0, 0, 0.0225f, 0.0200f}, {0.130f, 0, 0, 0.0225f, 0.0200f}, {0.140f, 0, 0, 0.0185f, 0.0165f}};
    MB h; mb_init(&h);
    mb_loft(&h, fr, 4, 18, 2.3f, 3);
    mb_append_tf(b, &h, m4_mul(m4_translate(0, y - 0.004f, -0.265f), m4_rotx(-1.5707963f))); mb_reset(&h); /* czółenko */
    steel(0xFF1A1B1E); for (int k = 0; k < 9; k++) mb_cyl_z(b, v3(0, y - 0.004f, -0.285f - k * 0.0120f), 0.0229f, 0.0018f, 18, 3);
    wood(0xFF7A4A28); /* kolba: szyjka w dłoni, potem coraz wyższa */
    MbRing st[] = {{0, 0, 0.034f, 0.0175f, 0.0260f}, {0.060f, 0, 0.006f, 0.0165f, 0.0210f}, {0.120f, 0, -0.012f, 0.0175f, 0.0260f}, {0.250f, 0, -0.026f, 0.0205f, 0.0440f}, {0.330f, 0, -0.034f, 0.0215f, 0.0560f}};
    mb_loft(&h, st, 5, 18, 2.4f, 3);
    mb_append_tf(b, &h, m4_mul(m4_translate(0, 0, -0.050f + 0.100f), m4_rotx(1.5707963f))); mb_reset(&h);
    mb_free(&h);
    steel(0xFF1C1D20);
    for (int k = 0; k < 8; k++) { float a0 = 3.1416f + k * 0.3927f, a1 = a0 + 0.3927f; mb_beam(b, v3(0, y - 0.020f + sinf(a0) * 0.024f, -0.060f + cosf(a0) * 0.026f), v3(0, y - 0.020f + sinf(a1) * 0.024f, -0.060f + cosf(a1) * 0.026f), 0.0026f); }
    mb_beam(b, v3(0, y - 0.018f, -0.054f), v3(0, y - 0.036f, -0.060f), 0.0030f);
  } else { /* Thompson M1928 z bębnem */
    float y = 0.048f;
    steel(0xFF2C2E33);
    mb_rbox(b, v3(-0.0200f, y, -0.200f), v3(0.0200f, y + 0.046f, 0.100f), 0.0070f);
    steel(0xFF1D1F23); mb_rbox(b, v3(-0.0170f, y - 0.022f, -0.070f), v3(0.0170f, y + 0.004f, 0.095f), 0.0050f);
    mb_cyl_z(b, v3(0, y + 0.024f, -0.330f), 0.0115f, 0.270f, 16, 3);
    for (int k = 0; k < 17; k++) mb_cyl_z(b, v3(0, y + 0.024f, -0.212f - k * 0.0078f), 0.0195f - k * 0.00025f, 0.0032f, 18, 3); /* żebra lufy */
    mb_cyl_z(b, v3(0, y + 0.024f, -0.470f), 0.0185f, 0.040f, 18, 3); /* kompensator */
    mb_paint(0xFF050506, L_WHITE); mb_cyl_z(b, v3(0, y + 0.024f, -0.4905f), 0.0110f, 0.0008f, 14, 3);
    steel(0xFF1A1B1E); mb_box(b, v3(-0.0016f, y + 0.042f, -0.482f), v3(0.0016f, y + 0.056f, -0.470f)); mb_box(b, v3(-0.0070f, y + 0.044f, 0.060f), v3(-0.0030f, y + 0.056f, 0.064f)); mb_box(b, v3(0.0030f, y + 0.044f, 0.060f), v3(0.0070f, y + 0.056f, 0.064f)); mb_rbox(b, v3(-0.0060f, y + 0.046f, -0.100f), v3(0.0060f, y + 0.060f, -0.086f), 0.003f);
    steel(0xFF33363C); mb_cyl_x(b, v3(0, y - 0.062f, -0.130f), 0.0740f, 0.050f, 36, 3); /* bęben */
    steel(0xFF1E2024); mb_cyl_x(b, v3(0, y - 0.062f, -0.130f), 0.0560f, 0.0530f, 30, 3); steel(0xFF44474E); mb_cyl_x(b, v3(0, y - 0.062f, -0.130f), 0.0150f, 0.0600f, 18, 3);
    wood(0xFF7E4C2A);
    MB h; mb_init(&h);
    MbRing fg[] = {{0, 0, 0, 0.0160f, 0.0190f}, {0.018f, 0, 0.001f, 0.0180f, 0.0215f}, {0.040f, 0, -0.001f, 0.0165f, 0.0190f}, {0.062f, 0, 0.001f, 0.0180f, 0.0210f}, {0.092f, 0, 0, 0.0170f, 0.0240f}};
    mb_loft(&h, fg, 5, 18, 2.3f, 3); mb_append_tf(b, &h, m4_mul(m4_translate(0, y - 0.092f, -0.262f), m4_rotx(-0.10f))); mb_reset(&h); /* przedni chwyt */
    MbRing rg[] = {{0, 0, 0, 0.0155f, 0.0200f}, {0.030f, 0, 0, 0.0165f, 0.0205f}, {0.070f, 0, 0, 0.0155f, 0.0190f}, {0.115f, 0, 0, 0.0165f, 0.0230f}};
    mb_loft(&h, rg, 4, 18, 2.4f, 3); mb_append_tf(b, &h, m4_mul(m4_translate(0, -0.068f, 0.018f), m4_rotx(-0.22f))); mb_reset(&h); /* chwyt */
    MbRing st[] = {{0, 0, -0.004f, 0.0165f, 0.0200f}, {0.090f, 0, 0.002f, 0.0170f, 0.0230f}, {0.200f, 0, 0.020f, 0.0195f, 0.0420f}, {0.260f, 0, 0.026f, 0.0205f, 0.0500f}};
    mb_loft(&h, st, 4, 18, 2.4f, 3); mb_append_tf(b, &h, m4_mul(m4_translate(0, y + 0.014f, 0.090f), m4_rotx(1.5707963f))); mb_free(&h); /* kolba */
    steel(0xFF1C1D20);
    for (int k = 0; k < 8; k++) { float a0 = 3.1416f + k * 0.3927f, a1 = a0 + 0.3927f; mb_beam(b, v3(0, y - 0.020f + sinf(a0) * 0.022f, -0.040f + cosf(a0) * 0.024f), v3(0, y - 0.020f + sinf(a1) * 0.022f, -0.040f + cosf(a1) * 0.024f), 0.0024f); }
    mb_beam(b, v3(0, y - 0.018f, -0.036f), v3(0, y - 0.034f, -0.042f), 0.0028f);
  }
  if (aimed) { /* zostają trójkąty przed szczerbinką i chwytem */
    int k = n0;
    for (int i = n0; i + 2 < b->n; i += 3) {
      if (b->v[i].p[2] > 0.082f || b->v[i + 1].p[2] > 0.082f || b->v[i + 2].p[2] > 0.082f) continue;
      if (k != i) memcpy(&b->v[k], &b->v[i], sizeof(Vert) * 3);
      k += 3;
    }
    b->n = k;
  }
  mb_paint(0xFFFFFFFF, L_WHITE);
}

void weapons_build(void) {
  MB b;
  int hero = human_find("vincenzo");
  /* kamera: +x prawo, +y góra, -z przód; w (0,0,0) środek pięści; dłonie i rękaw to prawdziwa siatka bohatera */
  for (int left = 0; left < 2; left++) {
    mb_init(&b);
    human_hand_mesh(hero, left, 1.75f, &b);
    if (left) HANDL = gm_upload(&b);
    mb_reset(&b);
    human_hand_mesh(hero, left | 2, 1.75f, &b);
    FIST[left] = gm_upload(&b);
    mb_free(&b);
  }
  for (int w = 1; w < 4; w++) {
    mb_init(&b);
    weapon_model(w, &b);
    human_hand_mesh(hero, 0, 1.75f, &b);
    WM[w] = gm_upload(&b);
    mb_reset(&b);
    weapon_model(w | 8, &b);
    human_hand_mesh(hero, 0, 1.75f, &b);
    WMA[w] = gm_upload(&b);
    mb_free(&b);
  }
  /* błysk */
  mb_init(&b);
  mb_paint(0xFFFFD890, L_WHITE); P_.flags = VF_UNLIT; P_.emis = 1;
  for (int k = 0; k < 3; k++) {
    float a = k * 1.047f;
    V3 u = v3(cosf(a) * 0.06f, sinf(a) * 0.06f, 0), z1 = v3(0, 0, -0.12f);
    mb_quad(&b, v3(-u.x, -u.y, 0), v3(u.x, u.y, 0), v3(u.x * 0.3f, u.y * 0.3f, z1.z), v3(-u.x * 0.3f, -u.y * 0.3f, z1.z), 0, 0, 1, 1);
    mb_quad(&b, v3(u.x, u.y, 0), v3(-u.x, -u.y, 0), v3(-u.x * 0.3f, -u.y * 0.3f, z1.z), v3(u.x * 0.3f, u.y * 0.3f, z1.z), 0, 0, 1, 1);
  }
  FLASH = gm_upload(&b);
  mb_free(&b);
  mb_paint(0xFFFFFFFF, L_WHITE);
}

/* przyrządy celownicze: wysokość szczerbinki nad chwytem i odległość broni od oka */
static const float SIGHT_Y[4] = {0, 0.0930f, 0.0890f, 0.1020f}, SIGHT_Z[4] = {0, -0.46f, -0.40f, -0.40f};

static void draw_fists(const WeaponView *v, const M4 *cw) {
  if (v->raise < 0.02f) return;
  float bx = sinf(v->bob) * 0.012f, by = -fabsf(cosf(v->bob)) * 0.010f, sway = sinf(g_time * 1.3f) * 0.003f;
  float g = v->guard, up = v->raise * v->raise * (3 - 2 * v->raise), low = 1 - up;
  for (int k = 0; k < 2; k++) { /* 0 prawa, 1 lewa */
    float s = k ? -1.0f : 1.0f, p = v->hand == k ? v->punch : 0, ext = p > 0 ? p : 0, wind = p < 0 ? -p : 0, off = v->hand != k && v->punch > 0 ? v->punch : 0;
    /* garda niska: pięści przed piersią; garda wysoka: przedramiona pionowo przed twarzą */
    V3 t = v3(s * (0.138f - 0.044f * g), -0.122f + 0.058f * g, -0.35f + 0.055f * g);
    float ry = s * (0.30f + 0.10f * g), rx = 0.55f + 0.34f * g, rz = s * (0.45f + 0.10f * g);
    t.x += bx + s * 0.03f * low; t.y += by + s * sway - 0.30f * low; rx -= 0.5f * low;
    t.z += v->block * 0.06f; t.y -= v->block * 0.018f; rx += v->block * 0.10f;
    if (v->hook) { /* sierpowy: szeroki łuk z boku */
      t.x += s * (0.10f * sinf(ext * 3.1416f) - 0.20f * ext) + s * 0.05f * wind; t.y += 0.085f * ext; t.z -= 0.15f * ext - 0.07f * wind;
      ry += s * (0.95f * ext); rx -= 0.42f * ext; rz += s * 1.10f * ext;
    } else { /* prosty: ręka wystrzela do przodu, pięść obraca się grzbietem do góry */
      t.x -= s * 0.108f * ext; t.y += 0.078f * ext; t.z -= 0.26f * ext - 0.06f * wind;
      ry -= s * 0.18f * ext; rx -= 0.46f * ext; rz += s * 0.95f * ext;
    }
    t.x += s * 0.012f * off; t.z += 0.045f * off; t.y += 0.018f * off; /* druga ręka cofa się do brody */
    M4 m = m4_mul(*cw, m4_mul(m4_translate(t.x, t.y, t.z), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_rotz(rz)))));
    r_draw(&FIST[k], &m, 0);
  }
}

void weapon_draw_fpp(const WeaponView *v) {
  M4 cw = r_cam_to_world();
  int w = v->weapon;
  if (w == WPN_FISTS) { draw_fists(v, &cw); return; }
  float a = v->aim * v->aim * (3 - 2 * v->aim), hip = 1 - a, reload = v->reload, kick = v->kick;
  float bx = sinf(v->bob) * 0.012f * (1 - 0.85f * a), by = -fabsf(cosf(v->bob)) * 0.01f * (1 - 0.85f * a);
  float drop = reload * 0.18f + v->swap * 0.25f, sway = sinf(g_time * 1.3f) * 0.003f * (1 - 0.6f * a);
  float kz = kick * (w == WPN_SHOTGUN ? 0.09f : 0.04f), kr = kick * (w == WPN_SHOTGUN ? 0.25f : 0.12f) * (1 - 0.55f * a);
  V3 t = v3(0.15f * hip + bx, (-0.17f) * hip - SIGHT_Y[w] * a + by - drop + sway, -0.33f * hip + SIGHT_Z[w] * a + kz);
  M4 local = m4_mul(m4_translate(t.x, t.y, t.z), m4_mul(m4_rotx(kr - reload * 0.5f), m4_mul(m4_roty(0.04f * hip), m4_rotz(reload * 0.4f))));
  M4 m = m4_mul(cw, local);
  r_draw(a > 0.3f ? &WMA[w] : &WM[w], &m, 0);
  if (w != WPN_PISTOL) {
    /* lewa dłoń na łożu: czółenko strzelby od spodu, przedni chwyt pistoletu maszynowego z boku */
    M4 lh = w == WPN_TOMMY ? m4_mul(local, m4_mul(m4_translate(-0.004f, -0.012f, -0.262f), m4_mul(m4_roty(-0.55f), m4_rotx(0.35f))))
                           : m4_mul(local, m4_mul(m4_translate(-0.006f, 0.030f, -0.330f), m4_mul(m4_roty(-0.60f), m4_mul(m4_rotx(0.30f), m4_rotz(-1.25f)))));
    M4 ml = m4_mul(cw, lh);
    r_draw(&HANDL, &ml, 0);
  }
  if (v->flash) {
    float z = w == WPN_PISTOL ? -0.19f : w == WPN_SHOTGUN ? -0.76f : -0.50f;
    M4 f = m4_mul(local, m4_mul(m4_translate(0, 0.072f, z), m4_rotz(g_time * 40)));
    M4 mf = m4_mul(cw, f);
    r_draw(&FLASH, &mf, 0);
    V3 p = m4_point(mf, v3(0, 0, -0.05f));
    r_glow(p.x, p.y, p.z, 0.12f, 4.0f, 2.6f, 1.0f);
  }
}
