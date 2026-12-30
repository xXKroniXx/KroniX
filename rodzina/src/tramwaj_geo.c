/* Tramwaj z początku lat trzydziestych: czerwono-kremowe pudło ze ściętymi narożnikami, otwarty tylny pomost, przednie drzwi harmonijkowe, ławy z plecionki
 * wzdłuż ścian, mosiądz i reklamy nad oknami. Do tego przewody nad torami, wysepki i słupki przystanków. Układ wagonu opisuje tramwaj.h. */
#include "tramwaj.h"
#include "kolej.h"

GMesh tr_mesh[TM_N], tr_sign[TR_LIN][2];
#define CZER 0xFF6E1F1A
#define KREM 0xFFE8D8AE
#define ZLOTO 0xFFC8A05A
#define DAB 0xFF7E5836
#define WY0 0.90f
#define WY1 1.42f
#define DY1 1.50f
#define SX 2.86f  /* koniec prostego boku */
#define FZ 0.40f  /* pół czoła */
#define GR 0.05f  /* grubość ściany */
static MB *B;
static void bx(float x0, float y0, float z0, float x1, float y1, float z1, int f) { mb_box_faces(B, v3(fminf(x0, x1), y0, fminf(z0, z1)), v3(fmaxf(x0, x1), y1, fmaxf(z0, z1)), f); }

/* ---------------------------------------------------------------- ściany: odcinek planu od a do b, na zewnątrz jest prawa strona */
enum { WN_OKNO, WN_DRZWI, WN_WEJSCIE };
typedef struct { float u0, u1; int typ; } Otw;
typedef struct { float ax, az, dx, dz, L; } Sc;
static V3 pt(const Sc *s, float u, float in, float y) { return v3(s->ax + s->dx * u + s->dz * in, y, s->az + s->dz * u - s->dx * in); } /* in: w głąb wagonu */
static void tafla(const Sc *s, float u0, float u1, float y0, float y1, float in, int wn) { if (u1 - u0 < 0.002f || y1 - y0 < 0.002f) return; V3 a = pt(s, u0, in, y0), b = pt(s, u1, in, y0), c = pt(s, u1, in, y1), d = pt(s, u0, in, y1); if (wn) mb_quad_world(B, b, a, d, c); else mb_quad_world(B, a, b, c, d); }
static void kolumna(const Sc *s, float u0, float u1, float lo, float hi, int wn) { /* pasy barw od dołu do góry */
  static const struct { float y; uint32_t c; int l; } Z[5] = {{0.28f, CZER, L_PAINT}, {0.84f, ZLOTO, L_PAINT}, {0.862f, KREM, L_PAINT}, {DY1, CZER, L_PAINT}, {TW_TOP, 0, 0}}, W[5] = {{TW_FLR, DAB, L_WOOD_LIGHT}, {0.84f, 0xFF6A4A2E, L_WOOD_LIGHT}, {0.88f, 0xFF96704A, L_WOOD_LIGHT}, {DY1, 0xFFEDE3CC, L_PAINT}, {TW_TOP + 0.03f, 0, 0}};
  for (int i = 0; i < 4; i++) { float y0 = fmaxf(lo, wn ? W[i].y : Z[i].y), y1 = fminf(hi, wn ? W[i + 1].y : Z[i + 1].y); if (y1 <= y0) continue; mb_paint(wn ? W[i].c : Z[i].c, wn ? W[i].l : Z[i].l); tafla(s, u0, u1, y0, y1, wn ? GR : 0, wn); }
}
static void sciana(float ax, float az, float bx_, float bz, const Otw *o, int n, int co) { /* co: 0 z zewnątrz, 1 od środka, 2 szyby, 3 z daleka */
  Sc s; float L = hypotf(bx_ - ax, bz - az); s = (Sc){ax, az, (bx_ - ax) / L, (bz - az) / L, L}; float u = 0;
  if (co == 2) { mb_paint(0xFF10181A, L_WHITE); for (int i = 0; i < n; i++) if (o[i].typ == WN_OKNO) { tafla(&s, o[i].u0, o[i].u1, WY0, WY1, 0.020f, 0); tafla(&s, o[i].u0, o[i].u1, WY0, WY1, 0.022f, 1); } return; }
  int wn = co == 1;
  for (int i = 0; i <= n; i++) {
    float e = i < n ? o[i].u0 : L; kolumna(&s, u, e, 0, 9, wn); if (i == n) break; u = o[i].u1;
    if (o[i].typ == WN_OKNO) { kolumna(&s, o[i].u0, o[i].u1, 0, WY0, wn); kolumna(&s, o[i].u0, o[i].u1, WY1, 9, wn); } else kolumna(&s, o[i].u0, o[i].u1, DY1 + (o[i].typ == WN_WEJSCIE ? 0.04f : 0), 9, wn);
    if (co == 3 && o[i].typ == WN_OKNO) { mb_paint(0xFFE8C888, L_PLASTER); P_.emis = 0.5f; P_.flags = VF_NIGHT; tafla(&s, o[i].u0, o[i].u1, WY0, WY1, 0.02f, 0); P_.emis = 0; P_.flags = 0; }
    if (co) continue;
    float y0 = o[i].typ == WN_OKNO ? WY0 : 0.28f, y1 = o[i].typ == WN_OKNO ? WY1 : DY1 + (o[i].typ == WN_WEJSCIE ? 0.04f : 0); mb_paint(o[i].typ == WN_OKNO ? 0xFF6A4428 : CZER, o[i].typ == WN_OKNO ? L_WOOD_LIGHT : L_PAINT); /* ościeże */
    for (int k = 0; k < 2; k++) { float q = k ? o[i].u1 : o[i].u0; V3 a = pt(&s, q, 0, y0), b = pt(&s, q, GR, y0), c = pt(&s, q, GR, y1), d = pt(&s, q, 0, y1); if (k) mb_quad_world(B, b, a, d, c); else mb_quad_world(B, a, b, c, d); }
    { V3 a = pt(&s, o[i].u0, 0, y1), b = pt(&s, o[i].u1, 0, y1), c = pt(&s, o[i].u1, GR, y1), d = pt(&s, o[i].u0, GR, y1); mb_quad_world(B, a, d, c, b); if (o[i].typ == WN_OKNO) { a = pt(&s, o[i].u0, -0.012f, WY0); b = pt(&s, o[i].u1, -0.012f, WY0); c = pt(&s, o[i].u1, GR + 0.012f, WY0); d = pt(&s, o[i].u0, GR + 0.012f, WY0); mb_quad_world(B, a, b, c, d); } }
    if (o[i].typ == WN_OKNO && o[i].u1 - o[i].u0 > 0.4f) { mb_paint(0xFF6A4428, L_WOOD_LIGHT); V3 a = pt(&s, o[i].u0, 0.024f, 1.17f), b = pt(&s, o[i].u1, 0.024f, 1.17f); mb_beam(B, a, b, 0.010f); } /* okno opuszczane: poprzeczka */
  }
}
static void pudlo(int co) {
  Otw p[9], l[9]; int n = 0; p[n++] = (Otw){TW_D0 - 0.30f + SX, TW_D0 + 0.30f + SX, WN_WEJSCIE}; for (int i = 0; i < 7; i++) p[n++] = (Otw){-1.8f + i * 0.6f - 0.238f + SX, -1.8f + i * 0.6f + 0.238f + SX, WN_OKNO}; p[n++] = (Otw){TW_D1 - TW_DW + SX, TW_D1 + TW_DW + SX, WN_DRZWI};
  l[0] = (Otw){SX - 2.76f, SX - 2.28f, WN_OKNO}; for (int i = 0; i < 7; i++) l[1 + i] = (Otw){SX - 1.8f + i * 0.6f - 0.238f, SX - 1.8f + i * 0.6f + 0.238f, WN_OKNO}; l[8] = (Otw){SX + 2.28f, SX + 2.76f, WN_OKNO};
  static const Otw r = {0.045f, 0.331f, WN_OKNO}, c[1] = {{0.06f, 0.74f, WN_OKNO}};
  sciana(-SX, TW_W, SX, TW_W, p, n, co); sciana(SX, TW_W, TW_L, FZ, &r, 1, co); sciana(TW_L, FZ, TW_L, -FZ, c, 1, co); sciana(TW_L, -FZ, SX, -TW_W, &r, 1, co);
  sciana(SX, -TW_W, -SX, -TW_W, l, 9, co); sciana(-SX, -TW_W, -TW_L, -FZ, &r, 1, co); sciana(-TW_L, -FZ, -TW_L, FZ, c, 1, co); sciana(-TW_L, FZ, -SX, TW_W, &r, 1, co);
}
static V3 dach_f(float u, float v, const void *ctx, float *uv) { /* łuk w poprzek, zaokrąglony ku czołom */
  float in = *(const float *)ctx, x = (v * 2 - 1) * (3.19f - in), t = fmaxf(0, (fabsf(x) - 2.70f) / 0.49f), w = (0.745f - in) * sqrtf(fmaxf(0, 1 - 0.70f * t * t)), k = 0.25f * (1 - 0.86f * t * t) - in * 0.4f, s = sinf(u * PI_F); (void)uv; return v3(x, TW_TOP - 0.008f + k * powf(fmaxf(s, 0), 0.85f), w * cosf(u * PI_F));
}
static void dach(int lev) {
  float in = 0; mb_paint(0xFF44423E, L_LINEN); mb_surf(B, lev ? 6 : 14, lev ? 6 : 28, dach_f, &in, 0, 0, 1.4f, 6, SURF_FLIP);
  mb_paint(KREM, L_PAINT); mb_rbox(B, v3(-2.32f, 1.78f, -0.33f), v3(2.32f, 1.965f, 0.33f), 0.03f); mb_paint(0xFF44423E, L_LINEN); mb_rbox(B, v3(-2.38f, 1.955f, -0.375f), v3(2.38f, 2.0f, 0.375f), 0.02f);
  if (lev) return;
  mb_paint(0xFF6A6458, L_WINDOW); for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 8; i++) { float x = -2.2f + i * 0.56f; bx(x, 1.868f, s * 0.331f, x + 0.44f, 1.94f, s * 0.334f, s > 0 ? 32 : 16); }
  mb_paint(0xFF6E665A, L_PLANKS); for (int s = -1; s <= 1; s += 2) bx(-1.5f, 2.0f, s * 0.07f, 1.5f, 2.018f, s * 0.16f, 63 & ~4); mb_paint(0xFF2A2826, L_PAINT); mb_cyl(B, v3(0.15f, 1.99f, 0), 0.075f, 0.05f, 0.05f, 10, 2); bx(0.02f, 2.0f, -0.05f, 0.40f, 2.045f, 0.05f, 63 & ~4); mb_beam(B, v3(-2.6f, 1.83f, 0), v3(-2.6f, 1.95f, 0), 0.02f);
}
static void podwozie(int lev) {
  mb_paint(0xFF1E1D1C, L_PAINT); bx(-SX, 0.24f, -0.58f, SX, 0.34f, 0.58f, 63); if (lev) { for (int e = -1; e <= 1; e += 2) bx(e * 1.7f - 0.5f, 0, -0.45f, e * 1.7f + 0.5f, 0.28f, 0.45f, 63 & ~8); return; }
  bx(-0.75f, 0.10f, -0.56f, 0.15f, 0.26f, -0.30f, 63 & ~8); bx(-0.35f, 0.12f, 0.30f, 0.65f, 0.26f, 0.56f, 63 & ~8); mb_cyl_x(B, v3(0.95f, 0.19f, -0.42f), 0.07f, 0.55f, 10, 3);
  for (int e = -1; e <= 1; e += 2) {
    float c = e * 1.7f; mb_paint(0xFF2A2725, L_PAINT); for (int s = -1; s <= 1; s += 2) { bx(c - 0.52f, 0.13f, s * 0.45f, c + 0.52f, 0.20f, s * 0.50f, 63); bx(c - 0.12f, 0.08f, s * 0.44f, c + 0.12f, 0.26f, s * 0.52f, 63); for (int w = -1; w <= 1; w += 2) bx(c + w * 0.36f - 0.07f, 0.10f, s * 0.44f, c + w * 0.36f + 0.07f, 0.24f, s * 0.53f, 63); } bx(c - 0.09f, 0.12f, -0.45f, c + 0.09f, 0.26f, 0.45f, 63);
    for (int w = -1; w <= 1; w += 2) { float x = c + w * 0.36f; mb_paint(0xFF6A6662, L_PAINT); for (int s = -1; s <= 1; s += 2) { mb_cyl_z(B, v3(x, 0.168f, s * 0.378f), 0.165f, 0.055f, 16, 3); mb_cyl_z(B, v3(x, 0.168f, s * 0.342f), 0.185f, 0.014f, 16, 3); } mb_paint(0xFF2A2826, L_PAINT); mb_cyl_z(B, v3(x, 0.168f, 0), 0.03f, 0.95f, 8, 3); }
  }
  for (int e = -1; e <= 1; e += 2) { /* zderzak i kosz ochronny przed kołami */
    mb_paint(0xFF2A2826, L_PAINT); mb_rbox(B, v3(e > 0 ? 3.06f : -3.17f, 0.32f, -0.46f), v3(e > 0 ? 3.17f : -3.06f, 0.41f, 0.46f), 0.02f); if (e < 0) continue;
    for (int s = -1; s <= 1; s += 2) { mb_beam(B, v3(3.10f, 0.32f, s * 0.44f), v3(3.44f, 0.07f, s * 0.44f), 0.012f); mb_beam(B, v3(2.75f, 0.10f, s * 0.44f), v3(3.44f, 0.07f, s * 0.44f), 0.012f); } mb_paint(0xFF6E5A40, L_PLANKS); for (int i = 0; i < 7; i++) { float z = -0.42f + i * 0.14f; mb_beam(B, v3(3.13f, 0.28f, z), v3(3.44f, 0.075f, z), 0.010f); }
  }
}
static void z_zewnatrz(void) {
  pudlo(0); dach(0); podwozie(0);
  mb_paint(0xFF3A2E28, L_PAINT); for (int s = -1; s <= 1; s += 2) { bx(-SX, TW_TOP - 0.015f, s * TW_W, SX, TW_TOP + 0.012f, s * (TW_W + 0.035f), 63); } mb_paint(ZLOTO, L_PAINT); bx(-SX, 0.40f, -TW_W, SX, 0.412f, -TW_W - 0.004f, 16); bx(-2.22f, 0.40f, TW_W, 2.20f, 0.412f, TW_W + 0.004f, 32);
  mb_paint(0xFF4A3A2C, L_PLANKS); for (int k = 0; k < 2; k++) { float c = k ? TW_D1 : TW_D0; bx(c - 0.31f, TW_STP - 0.022f, 0.64f, c + 0.31f, TW_STP, 0.94f, 63); mb_paint(0xFF2A2826, L_PAINT); for (int s = -1; s <= 1; s += 2) mb_beam(B, v3(c + s * 0.30f, TW_STP, 0.90f), v3(c + s * 0.30f, 0.34f, 0.62f), 0.010f); mb_paint(0xFF4A3A2C, L_PLANKS); } /* stopnie */
  mb_paint(0xFFD0A860, L_BRASS); for (int s = -1; s <= 1; s += 2) mb_cyl(B, v3(TW_D0 + s * 0.285f, 0.44f, 0.655f), 0.012f, 0.012f, 1.06f, 8, 0); mb_cyl(B, v3(TW_D1 - 0.33f, 0.62f, 0.71f), 0.010f, 0.010f, 0.62f, 8, 3);
  mb_paint(0xFFC09A58, L_BRASS); mb_cyl_x(B, v3(TW_L + 0.035f, 0.74f, 0), 0.090f, 0.08f, 16, 3); mb_paint(0xFFFFF2D0, L_PLASTER); P_.emis = 0.9f; mb_cyl_x(B, v3(TW_L + 0.045f, 0.74f, 0), 0.070f, 0.066f, 16, 3); P_.emis = 0; /* reflektor na tarczy */
  mb_paint(0xFF2A2826, L_PAINT); mb_cyl_x(B, v3(-TW_L - 0.03f, 0.78f, 0.30f), 0.036f, 0.06f, 10, 3); mb_paint(0xFFC01810, L_PLASTER); P_.emis = 0.8f; mb_cyl_x(B, v3(-TW_L - 0.04f, 0.78f, 0.30f), 0.026f, 0.05f, 10, 3); P_.emis = 0;
  mb_paint(0xFF2A2320, L_PAINT); bx(TW_L, DY1 + 0.005f, -0.37f, TW_L + 0.022f, 1.615f, 0.37f, 63); bx(-0.62f, DY1 + 0.008f, TW_W, 0.62f, 1.605f, TW_W + 0.016f, 63); bx(-0.62f, DY1 + 0.008f, -TW_W - 0.016f, 0.62f, 1.605f, -TW_W, 63);
  mb_paint(0xFFD0A860, L_BRASS); mb_cyl(B, v3(TW_D1 + 0.02f, 0.18f, 0.0f), 0.05f, 0.05f, 0.02f, 10, 3);
}
static void od_srodka(void) {
  mb_paint(0xFF6E543C, L_WOODFLOOR); for (int e = -1; e <= 1; e += 2) for (int q = -1; q <= 1; q += 2) { /* trójkąty w ściętych narożnikach */
    V3 a = v3(e * (SX + 0.20f), TW_FLR, q * 0.45f), b = v3(e * SX, TW_FLR, q * 0.45f), c = v3(e * SX, TW_FLR, q * TW_W); float ua[2] = {a.x * 0.5f, a.z * 0.5f}, ub[2] = {b.x * 0.5f, b.z * 0.5f}, uc[2] = {c.x * 0.5f, c.z * 0.5f}; if (e * q > 0) mb_tri(B, a, b, c, ua, ub, uc); else mb_tri(B, a, c, b, ua, uc, ub); }
  bx(-SX - 0.21f, TW_FLR - 0.02f, -0.45f, SX + 0.21f, TW_FLR, 0.45f, 8); bx(-SX, TW_FLR - 0.02f, 0.45f, SX, TW_FLR, TW_W, 8 | 32); bx(-SX, TW_FLR - 0.02f, -TW_IN, SX, TW_FLR, -0.45f, 8);
  mb_paint(0xFF8A857C, L_PAINT); for (int k = 0; k < 2; k++) { float c = k ? TW_D1 : TW_D0; bx(c - 0.29f, TW_FLR, 0.60f, c + 0.29f, TW_FLR + 0.004f, 0.69f, 8 | 32); } /* próg */
  pudlo(1); float in = GR; mb_paint(0xFFF0E6CE, L_PAINT); mb_surf(B, 12, 20, dach_f, &in, 0, 0, 1.4f, 6, 0);
  mb_paint(0xFF8A6440, L_WOOD_LIGHT); for (int i = 0; i < 8; i++) { float x = -2.1f + i * 0.6f; V3 p[9]; for (int k = 0; k <= 8; k++) { p[k] = dach_f(k / 8.0f, (x / (3.19f - in) + 1) * 0.5f, &in, NULL); p[k].y -= 0.008f; } for (int k = 0; k < 8; k++) mb_beam(B, p[k], p[k + 1], 0.010f); } /* żebra sufitu */
  for (int e = -1; e <= 1; e += 2) for (int s = -1; s <= 1; s += 2) { /* przegrody z oknem i przejściem */
    float x0 = e * TW_BH - 0.018f, x1 = e * TW_BH + 0.018f, z0 = s * 0.28f, z1 = s * TW_IN; mb_paint(DAB, L_WOOD_LIGHT); bx(x0, TW_FLR, z0, x1, WY0, z1, 63); bx(x0, DY1, z0, x1, 1.70f, z1, 63); bx(x0, WY0, z0, x1, DY1, s * 0.325f, 63); bx(x0, WY0, s * 0.60f, x1, DY1, z1, 63); if (s > 0) bx(x0, 1.54f, -0.28f, x1, 1.78f, 0.28f, 63);
    mb_paint(0xFFD0A860, L_BRASS); mb_cyl(B, v3(e * (TW_BH - 0.05f), TW_FLR, s * 0.30f), 0.012f, 0.012f, 1.22f, 8, 0);
  }
  for (int s = -1; s <= 1; s += 2) {
    float zi = s * TW_IN; mb_paint(0xFFB48E52, L_LINEN); mb_rbox(B, v3(-2.05f, 0.605f, s > 0 ? 0.385f : -TW_IN), v3(2.05f, 0.665f, s > 0 ? TW_IN : -0.385f), 0.022f); mb_rbox(B, v3(-2.05f, 0.665f, s > 0 ? TW_IN - 0.052f : -TW_IN), v3(2.05f, 0.875f, s > 0 ? TW_IN : -TW_IN + 0.052f), 0.018f);
    mb_paint(0xFF5A3E28, L_WOOD_LIGHT); bx(-2.05f, TW_FLR, s * 0.415f, 2.05f, 0.605f, s * 0.435f, 63 & ~8 & ~4); for (int i = -1; i <= 1; i++) { float x = i * 1.16f; mb_paint(0xFF5A3E28, L_WOOD_LIGHT); if (i) bx(x - 0.012f, 0.60f, s * 0.39f, x + 0.012f, 0.76f, zi, 63 & ~4); }
    static const int PO[3] = {L_POSTER1, L_POSTER3, L_POSTER2}; for (int i = 0; i < 6; i++) { float x = -1.74f + i * 0.6f, y = 1.445f, z = s * (TW_IN - 0.004f); mb_paint(0xFFE8E0D0, PO[(i + (s > 0)) % 3]); V3 a = v3(x, y, z), b = v3(x + 0.42f, y, z), c = v3(x + 0.42f, y + 0.135f, z), d = v3(x, y + 0.135f, z); float v0 = 0.10f + 0.25f * (i % 3), v1 = v0 + 0.30f; if (s < 0) mb_quad(B, a, b, c, d, 0, v0, 1, v1); else mb_quad(B, b, a, d, c, 0, v0, 1, v1); }
    mb_paint(0xFFD0A860, L_BRASS); mb_cyl_x(B, v3(0, 1.60f, s * 0.30f), 0.010f, 4.2f, 6, 0); for (int i = 0; i < 9; i++) { float x = -1.8f + i * 0.45f, z = s * 0.30f; mb_paint(0xFF3A2A1C, L_LEATHER); bx(x - 0.009f, 1.47f, z - 0.004f, x + 0.009f, 1.60f, z + 0.004f, 63); mb_paint(0xFFEFE6D0, L_PAINT); bx(x - 0.042f, 1.44f, z - 0.007f, x + 0.042f, 1.458f, z + 0.007f, 63); }
  }
  mb_paint(0xFF4A3626, L_LEATHER); mb_cyl_x(B, v3(0, 1.72f, -0.12f), 0.005f, 5.4f, 5, 0); /* linka dzwonka */
  for (int i = 0; i < 5; i++) { float x = -2.5f + i * 1.25f; mb_paint(0xFFD0A860, L_BRASS); mb_cyl(B, v3(x, 1.775f, 0), 0.045f, 0.03f, 0.05f, 8, 1); mb_paint(0xFFFFEAC0, L_PLASTER); P_.emis = 1.5f; mb_sphere(B, v3(x, 1.745f, 0), 0.045f, 0.045f, 0.045f, 8); P_.emis = 0; }
  /* stanowisko motorniczego: nastawnik z korbą, koło hamulca, manometr; na pomoście szafka i kasownik konduktora */
  mb_paint(0xFF24282A, L_PAINT); mb_rbox(B, v3(2.88f, TW_FLR, -0.36f), v3(3.02f, 0.86f, -0.20f), 0.02f); mb_paint(0xFFD0A860, L_BRASS); mb_cyl(B, v3(2.95f, 0.86f, -0.28f), 0.055f, 0.045f, 0.025f, 12, 2); mb_beam(B, v3(2.95f, 0.895f, -0.28f), v3(2.86f, 0.905f, -0.33f), 0.010f); mb_paint(0xFF2A1C12, L_WOOD_LIGHT); mb_cyl(B, v3(2.86f, 0.90f, -0.33f), 0.013f, 0.013f, 0.05f, 8, 3);
  mb_paint(0xFF2A2826, L_PAINT); mb_cyl(B, v3(2.95f, TW_FLR, -0.06f), 0.018f, 0.018f, 0.50f, 8, 0); mb_paint(0xFFB08A4E, L_BRASS); for (int i = 0; i < 12; i++) { float a = i * PI_F / 6, b = a + PI_F / 6; mb_beam(B, v3(2.95f + cosf(a) * 0.075f, 0.905f, -0.06f + sinf(a) * 0.075f), v3(2.95f + cosf(b) * 0.075f, 0.905f, -0.06f + sinf(b) * 0.075f), 0.008f); if (i % 3 == 0) mb_beam(B, v3(2.95f, 0.905f, -0.06f), v3(2.95f + cosf(a) * 0.075f, 0.905f, -0.06f + sinf(a) * 0.075f), 0.006f); }
  mb_paint(0xFFE8E0CC, L_PLASTER); mb_cyl_x(B, v3(3.035f, 0.80f, 0.13f), 0.035f, 0.02f, 12, 3); mb_paint(0xFF5A3E28, L_WOOD_LIGHT); mb_rbox(B, v3(-2.99f, TW_FLR, -0.34f), v3(-2.84f, 0.86f, -0.08f), 0.012f); mb_paint(0xFF8A2A22, L_PAINT); mb_rbox(B, v3(-2.20f, 0.90f, -0.36f), v3(-2.165f, 1.06f, -0.29f), 0.008f);
}
static void szyby(void) { pudlo(2); mb_paint(0xFF10181A, L_WHITE); for (int e = -1; e <= 1; e += 2) for (int s = -1; s <= 1; s += 2) bx(e * TW_BH - 0.001f, WY0, s * 0.325f, e * TW_BH + 0.001f, DY1, s * 0.60f, 3); }
static void skrzydlo(int g) { /* pół drzwi: zawias w x = 0 */
  float w = TW_DW - 0.006f, a = 0.045f, b = w - 0.035f; if (g) { mb_paint(0xFF10181A, L_WHITE); bx(a, WY0 - 0.02f, -0.001f, b, WY1 + 0.02f, 0.001f, 48); return; }
  mb_paint(CZER, L_PAINT); bx(0, TW_FLR + 0.008f, -0.011f, w, WY0 - 0.02f, 0.011f, 63); bx(0, WY1 + 0.02f, -0.011f, w, DY1 - 0.004f, 0.011f, 63); bx(0, WY0 - 0.02f, -0.011f, a, WY1 + 0.02f, 0.011f, 63); bx(b, WY0 - 0.02f, -0.011f, w, WY1 + 0.02f, 0.011f, 63); mb_paint(0xFFC09A58, L_BRASS); for (int s = -1; s <= 1; s += 2) bx(0.03f, TW_FLR + 0.03f, s * 0.011f, w - 0.03f, TW_FLR + 0.12f, s * 0.013f, 48);
}
static void drag(void) { mb_paint(0xFF3A3632, L_PAINT); V3 a = v3(0, 0, 0), b = v3(1, 0, 0); mb_beam(B, a, b, 0.012f); mb_paint(0xFFB08A4E, L_PAINT); bx(0.985f, -0.02f, -0.012f, 1.0f, 0.02f, 0.012f, 63); }
static void szyld(const char *nm, V3 c, V3 r, float hw, float y0, float y1) { float uv[4]; int la; if (!street_sign_uv(nm, &la, uv)) return; mb_paint(0xFFFFFFFF, la); P_.emis = 0.35f; P_.flags = VF_NIGHT; mb_quad(B, v3(c.x - r.x * hw, y0, c.z - r.z * hw), v3(c.x + r.x * hw, y0, c.z + r.z * hw), v3(c.x + r.x * hw, y1, c.z + r.z * hw), v3(c.x - r.x * hw, y1, c.z - r.z * hw), uv[0], uv[1], uv[2], uv[3]); P_.emis = 0; P_.flags = 0; }
void trm_models(void) {
  if (tr_mesh[0].vao) return;
  MB b; mb_init(&b); B = &b;
  for (int k = 0; k < TM_N; k++) { mb_reset(&b); if (k == TM_BODY) z_zewnatrz(); else if (k == TM_IN) { od_srodka(); for (int i = 0; i < b.n; i++) { Vert *v = &b.v[i]; if (!v->c[3]) { v->c[3] = (u8)(CLAMP((v->p[1] - 0.3f) / 1.2f, 0.15f, 1) * 34); v->flags |= VF_NIGHT; } } /* nocą światło żarówek rozchodzi się po wnętrzu */ } else if (k == TM_GLASS) szyby(); else if (k == TM_DOOR) skrzydlo(0); else if (k == TM_DGLASS) skrzydlo(1); else if (k == TM_POLE) drag(); else { pudlo(3); dach(1); podwozie(1); } tr_mesh[k] = gm_upload(&b); }
  for (int l = 0; l < TR_LIN; l++) for (int d = 0; d < 2; d++) { const char *n = Tm.line[l].szyld[d]; mb_reset(&b); if (!n) continue; szyld(n, v3(TW_L + 0.024f, 0, 0), v3(0, 0, -1), 0.36f, DY1 + 0.012f, 1.608f); szyld(n, v3(0, 0, TW_W + 0.018f), v3(1, 0, 0), 0.40f, DY1 + 0.014f, 1.600f); szyld(n, v3(0, 0, -TW_W - 0.018f), v3(-1, 0, 0), 0.40f, DY1 + 0.014f, 1.600f); tr_sign[l][d] = gm_upload(&b); }
  mb_free(&b);
}

/* ---------------------------------------------------------------- na ulicy */
static V3 sp(const TStop *S, float a, float b, float y) { return v3(S->x + S->dx * a - S->dz * b, S->y + y, S->z + S->dz * a + S->dx * b); }
static void bryla(const TStop *S, float a0, float a1, float b0, float b1, float y0, float y1) { V3 p[4] = {sp(S, a0, b0, y0), sp(S, a1, b0, y0), sp(S, a1, b1, y0), sp(S, a0, b1, y0)}, q[4]; for (int i = 0; i < 4; i++) { q[i] = p[i]; q[i].y += y1 - y0; } mb_quad_world(O, q[3], q[2], q[1], q[0]); for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; mb_quad_world(O, p[j], p[i], q[i], q[j]); } }
static void przystanek(const TStop *S, int lev) {
  V3 p = sp(S, 1.5f, S->kb + 0.28f, 0); p.y = mi_ground(p.x, S->y + 0.3f, p.z); mb_paint(0xFF35403A, L_PAINT); mb_cyl(O, p, 0.028f, 0.022f, 1.52f, lev ? 4 : 8, 2); V3 r = v3(-S->dz, 0, S->dx);
  mb_paint(0xFFE8B428, L_PAINT); V3 a = v3(p.x - r.x * 0.15f, p.y + 1.14f, p.z - r.z * 0.15f), b = v3(p.x + r.x * 0.15f, p.y + 1.14f, p.z + r.z * 0.15f), f = v3(S->dx * 0.03f, 0, S->dz * 0.03f), h = v3(0, 0.32f, 0);
  for (int k = -1; k <= 1; k += 2) { V3 o = v3mul(f, (float)k), A = v3add(k > 0 ? b : a, o), C = v3add(k > 0 ? a : b, o); mb_paint(0xFFE8B428, L_PAINT); mb_quad_world(O, A, C, v3add(C, h), v3add(A, h)); if (lev) continue;
    float uv[4]; int la; if (street_sign_uv("CAR STOP", &la, uv)) { V3 u = v3mul(v3sub(C, A), 0.04f), e = v3mul(f, k * 0.12f), A2 = v3add(v3add(A, u), e), C2 = v3add(v3sub(C, u), e); float um = (uv[0] + uv[2]) * 0.5f, uh = (uv[2] - uv[0]) * 0.24f; mb_paint(0xFFFFFFFF, la); A2.y += 0.20f; C2.y += 0.20f; V3 y1 = v3(0, 0.07f, 0); mb_quad(O, A2, C2, v3add(C2, y1), v3add(A2, y1), um - uh, uv[1], um + uh, uv[3]); A2.y -= 0.10f; C2.y -= 0.10f; const char *c = Tm.line[S->line].szyld[trm_dir(&Tm.line[S->line], S->s)]; if (c && street_sign_uv(c, &la, uv)) { mb_paint(0xFFFFFFFF, la); V3 y2 = v3(0, 0.05f, 0); mb_quad(O, A2, C2, v3add(C2, y2), v3add(A2, y2), uv[0], uv[1], uv[2], uv[3]); } } }
  if (!S->isl) return;
  mb_paint(0xFFB4B0A8, L_STONE); bryla(S, -3.4f, 3.0f, S->b - 0.33f, S->b + 0.33f, -0.05f, KXR_CURB); if (lev) return;
  mb_paint(0xFFD8B030, L_PAINT); bryla(S, -3.42f, 3.02f, S->b + 0.30f, S->b + 0.345f, 0, KXR_CURB + 0.003f); /* żółty brzeg od strony aut */
  V3 q = sp(S, -3.42f, S->b, 0); mb_paint(0xFF2A2826, L_PAINT); mb_cyl(O, q, 0.17f, 0.15f, 0.16f, 14, 2); for (int i = 0; i < 6; i++) { mb_paint(i & 1 ? 0xFF1C1A18 : 0xFFE8B428, L_PAINT); mb_cyl(O, v3(q.x, q.y + 0.16f + i * 0.10f, q.z), 0.085f, 0.085f, 0.10f, 14, 0); } mb_paint(0xFF2A2826, L_PAINT); mb_cyl(O, v3(q.x, q.y + 0.76f, q.z), 0.10f, 0.10f, 0.03f, 14, 3);
  mb_paint(0xFFFF9040, L_PLASTER); P_.emis = 1.2f; P_.flags = VF_NIGHT; mb_sphere(O, v3(q.x, q.y + 0.845f, q.z), 0.058f, 0.062f, 0.058f, 16); P_.emis = 0; P_.flags = 0; addlight(q.x, q.y + 0.85f, q.z, 1.9f, 0.9f, 0.35f, 3.2f, 1); /* słupek z latarnią na najazdowym końcu */
}
void trm_build(float x0, float z0, float x1, float z1, int lev) {
  if (!Tm.R.nt || !Tm.lv) return;
  for (int i = 0; i < Tm.nstop; i++) { const TStop *S = &Tm.stop[i]; if (S->x >= x0 && S->x < x1 && S->z >= z0 && S->z < z1 && lev < 2) przystanek(S, lev); }
  if (lev > 1) return;
  for (int l = 0; l < TR_LIN; l++) { /* przewód: długie odcinki na prostej, gęściej na łuku */
    const TLine *L = &Tm.line[l]; if (L->axis < 0) continue; const KxrlAxis *A = &Tm.R.ax[L->axis];
    for (int i = 0; i < A->n;) {
      const KxrlPt *a = &A->p[i]; int st = 8; if (a->x < x0 - 6 || a->x > x1 + 6 || a->z < z0 - 6 || a->z > z1 + 6) { i += 8; continue; } const KxrlPt *b = &A->p[(i + st) % A->n]; if (a->dx * b->dx + a->dz * b->dz < 0.9998f) { st = 2; b = &A->p[(i + st) % A->n]; }
      i += st; if (a->x < x0 || a->x >= x1 || a->z < z0 || a->z >= z1) continue; mb_paint(0xFF2C2622, L_PAINT); mb_wire(O, v3(a->x, a->y + TW_WIRE, a->z), v3(b->x, b->y + TW_WIRE, b->z), 0.0075f);
    }
  }
}
