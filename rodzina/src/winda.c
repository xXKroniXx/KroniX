/* Winda w biurowcach, hotelach i wieżowcach z mieszkaniami. Szyb zostawia plan (lokale_plan.c: winda_szyb), logikę daje silnik (kx_elev.h), a tutaj jest reszta:
 * kabina z kratą, brązowe drzwi na piętrach, tarcza ze strzałką, guziki i panel wyboru piętra. Jazda jest prawdziwa: gracz stoi w ruchomej kabinie,
 * za kratą przesuwa się ściana szybu, a piętro docelowe urządza się w tym czasie. Jeździ winda w domu, w którym jest gracz; w innych widać tylko drzwi. */
#include "lokale_int.h"
#include "kx_elev.h"
#include "kx_ui.h"

#define KX_ 0.545f  /* połowa szerokości kabiny w środku */
#define KZT (-0.455f) /* tył kabiny; oś szybu w zerze, przód ku +z */
#define KZP 0.420f  /* przednia ścianka z otworem */
#define KH_ 1.225f  /* wysokość kabiny */
#define DW 0.31f    /* połowa szerokości drzwi */
#define DH 1.08f
#define SCS 0.515f  /* wewnętrzne lico ściany szybu od strony piętra */
#define SLOT (R_NROOM - 1)
enum { G_KRATA, G_SKRZ_L, G_SKRZ_P, G_STRZ, G_LAMPKA, G_CYF0, G_CYFN = G_CYF0 + 11, G_N = G_CYFN };
static GMesh Gs[G_N]; static int gotowe_;
static struct { int on, b; KxElev e; float sx, sz, wx, wz, yaw, y0, py, hum; int fr, krata, w /* gracz w kabinie */, panel, sel, mysz, wzyw; float nap /* pierwsze guziki po otwarciu panelu */; GMesh kab, szyb; int siatka, styl; unsigned h; } Wi = {.b = -1};

/* ---------------------------------------------------------------- pomoc */
static Dom *dom_(void) { if (Wi.on) for (int k = 0; k < NDOM; k++) if (Lk.dom[k].on && Lk.dom[k].b == Wi.b) return &Lk.dom[k]; return NULL; }
static void panel_klawisze(void);
static Pietro *pietro(const Dom *D, int f) { for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (F && F->D == D && F->f == f && F->gotowe) return F; } return NULL; }
static void bx(MB *o, float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(o, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void obraz(MB *o, int k, float x0, float y0, float x1, float y1, float z, int tyl) { const float q[4] = {WND_UV(k)}; mb_paint(0xFFFFFFFF, L_WINDA); if (tyl) mb_quad(o, v3(x1, y0, z), v3(x0, y0, z), v3(x0, y1, z), v3(x1, y1, z), q[0], q[1], q[2], q[3]); else mb_quad(o, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), q[0], q[1], q[2], q[3]); } /* tyl: obrazek patrzy ku -z */
static void cyfra(MB *o, int k, float x, float y, float w, float h, float z, int tyl) { const float u0 = (k * 46 + 3) / 512.0f, u1 = (k * 46 + 43) / 512.0f, v0 = 3 / 512.0f, v1 = 61 / 512.0f; if (tyl) mb_quad(o, v3(x + w, y, z), v3(x, y, z), v3(x, y + h, z), v3(x + w, y + h, z), u0, v0, u1, v1); else mb_quad(o, v3(x, y, z), v3(x + w, y, z), v3(x + w, y + h, z), v3(x, y + h, z), u0, v0, u1, v1); }
static void numer(MB *o, int f, float cx, float y, float h, float z, int tyl) { /* P, 1, 2, … wyśrodkowane */
  const float w = h * 0.66f; if (!f) { cyfra(o, 10, cx - w * 0.5f, y, w, h, z, tyl); return; } if (f < 10) { cyfra(o, f, cx - w * 0.5f, y, w, h, z, tyl); return; }
  cyfra(o, f / 10, tyl ? cx : cx - w, y, w, h, z, tyl); cyfra(o, f % 10, tyl ? cx - w : cx, y, w, h, z, tyl);
}
static void guzik(int i, int n, float *x, float *y) { const int k = n > 9 ? 2 : 1, w = i / k, r = (n + k - 1) / k; *x = -0.430f + (k > 1 ? (i % k ? -0.036f : 0.036f) : 0); *y = 0.665f + (w - (r - 1) * 0.5f) * fminf(0.036f, 0.30f / r); } /* w układzie kabiny */

/* ---------------------------------------------------------------- bryły wspólne dla wszystkich wind */
static void wspolne(void) {
  if (gotowe_) return; gotowe_ = 1; static MB m; float u = mb_uvXZ; mb_uvXZ = 1; const float q[4] = {WND_UV(WND_DRZWI)}, um = (q[0] + q[2]) * 0.5f;
  /* krata harmonijkowa: x od 0 (zawiasy przy lewym odrzwiu) do 1, ściągana skalą */
  m.n = 0; mb_paint(0xFF9A7434, L_BRASS); for (int i = 0; i <= 9; i++) bx(&m, i / 9.0f - 0.009f, 0.012f, -0.006f, i / 9.0f + 0.009f, DH - 0.012f, 0.006f);
  mb_paint(0xFF6E5226, L_BRASS); for (int i = 0; i < 9; i++) for (int j = 0; j < 8; j++) { float y = 0.03f + j * 0.128f; int g = (i + j) & 1; mb_beam(&m, v3(i / 9.0f, g ? y : y + 0.128f, 0), v3((i + 1) / 9.0f, g ? y + 0.128f : y, 0), 0.0045f); } mb_paint(0xFFB48A40, L_BRASS); bx(&m, 0.965f, 0.42f, -0.028f, 1.0f, 0.60f, -0.010f); Gs[G_KRATA] = gm_upload(&m);
  /* skrzydła drzwi na piętrze: od osi ku bokom */
  for (int s = 0; s < 2; s++) { m.n = 0; const float x0 = s ? 0 : -DW, x1 = s ? DW : 0, z0 = 0.492f, z1 = 0.512f; mb_paint(0xFFFFFFFF, L_WINDA); mb_quad(&m, v3(x0, 0, z1), v3(x1, 0, z1), v3(x1, DH, z1), v3(x0, DH, z1), s ? um : q[0], q[1], s ? q[2] : um, q[3]);
    mb_paint(0xFF4E4436, L_PAINT); mb_box_faces(&m, v3(x0, 0, z0), v3(x1, DH, z1), 63 & ~32); mb_paint(0xFF6A5C46, L_RIVET); P_.uvs = 1.2f; for (int k = 0; k < 3; k++) bx(&m, x0 + 0.02f, 0.10f + k * 0.42f, z0 - 0.012f, x1 - 0.02f, 0.14f + k * 0.42f, z0); Gs[s ? G_SKRZ_P : G_SKRZ_L] = gm_upload(&m); }
  m.n = 0; mb_paint(0xFF1E1812, L_PAINT); mb_tri(&m, v3(0, -0.007f, 0), v3(0.098f, 0, 0), v3(0, 0.007f, 0), (float[2]){0, 0}, (float[2]){1, 0}, (float[2]){0, 1}); mb_tri(&m, v3(-0.022f, 0, 0), v3(0, -0.007f, 0), v3(0, 0.007f, 0), (float[2]){0, 0}, (float[2]){1, 0}, (float[2]){0, 1}); mb_cyl_z(&m, v3(0, 0, 0.002f), 0.012f, 0.008f, 12, 3); Gs[G_STRZ] = gm_upload(&m);
  m.n = 0; mb_paint(0xFFFFC860, L_WHITE); P_.emis = 0.85f; mb_cyl_z(&m, v3(0, 0, 0), 0.0105f, 0.004f, 12, 3); Gs[G_LAMPKA] = gm_upload(&m); P_.emis = 0;
  for (int k = 0; k < 11; k++) { m.n = 0; mb_paint(0xFFFFE0A0, L_WINDA); P_.emis = 0.45f; cyfra(&m, k, -0.026f, -0.039f, 0.052f, 0.078f, 0, 1); Gs[G_CYF0 + k] = gm_upload(&m); P_.emis = 0; }
  mb_uvXZ = u;
}
/* ---------------------------------------------------------------- kabina: każdy dom ma swoją */
enum { S_MAHON, S_ORZECH, S_BRZOZA, S_SZPITAL };
static int styl_domu(const Dom *D) { return D->prog == PR_SZPITAL ? S_SZPITAL : D->prog == PR_HOTEL ? S_MAHON : D->wieza ? S_BRZOZA : (D->h >> 9 & 1) ? S_ORZECH : S_MAHON; }
static void kwatera(MB *o, float a, float b, float y0, float y1, int s, uint32_t li, int ll) { /* ramka z listew na ścianie: s 0 tył, 1 lewa (-x), 2 prawa */
  const float t = 0.014f, g = 0.010f; mb_paint(li, ll); P_.uvs = 1.4f; const float P[4][4] = {{a, y0, b, y0 + t}, {a, y1 - t, b, y1}, {a, y0 + t, a + t, y1 - t}, {b - t, y0 + t, b, y1 - t}};
  for (int i = 0; i < 4; i++) { const float *p = P[i]; if (s == 0) bx(o, p[0], p[1], KZT, p[2], p[3], KZT + g); else if (s == 1) bx(o, -KX_, p[1], p[0], -KX_ + g, p[3], p[2]); else bx(o, KX_ - g, p[1], p[0], KX_, p[3], p[2]); }
}
static void kabina(const Dom *D) {
  static MB m; m.n = 0; float u = mb_uvXZ; mb_uvXZ = 1; const int st = Wi.styl, n = Wi.e.n, malow = st == S_SZPITAL; unsigned h = Wi.h; (void)D;
  static const uint32_t DR[4] = {0xFF6A4434, 0xFF5E4C3C, 0xFF8E7054, 0xFFA8AC9C}, LI[4] = {0xFF4A2C1E, 0xFF403022, 0xFF604630, 0xFF8A9084}, ME[4] = {0xFFA48A58, 0xFF968054, 0xFFAE9666, 0xFF9AA0A2}; const int ld = malow ? L_PAINT : L_WOOD, lm = malow ? L_CHROME : L_BRASS; uint32_t d = DR[st], l = LI[st], me = ME[st];
  /* podłoga: posadzka albo linoleum, na wierzchu chodnik; próg z żeberkami sięga do piętra */
  mb_paint(malow ? 0xFFB8B4A4 : st == S_ORZECH ? 0xFF6A5A48 : 0xFFC8BCA8, malow ? L_HEXTILE : st == S_ORZECH ? L_LINO : L_MARBLE); P_.uvs = malow ? 1.6f : 0.9f; mb_box_faces(&m, v3(-KX_, -0.05f, KZT), v3(KX_, 0, KZP + 0.03f), 8); mb_paint(0xFF2A2622, L_PAINT); mb_box_faces(&m, v3(-KX_ - 0.02f, -0.07f, KZT - 0.02f), v3(KX_ + 0.02f, -0.005f, 0.485f), 63 & ~8);
  if (!malow && st != S_ORZECH) { static const uint32_t DY[4] = {0xFFA04A40, 0xFF5A7A66, 0xFF62689A, 0xFFA07C50}; mb_paint(DY[h >> 3 & 3], L_DYWAN0 + (int)(h >> 5 & 1) * 5); P_.dye = 0; mb_quad(&m, v3(-0.44f, 0.006f, 0.34f), v3(0.44f, 0.006f, 0.34f), v3(0.44f, 0.006f, KZT + 0.10f), v3(-0.44f, 0.006f, KZT + 0.10f), 0, 0, 1, 1); }
  mb_paint(me, lm); bx(&m, -DW - 0.02f, -0.012f, KZP - 0.01f, DW + 0.02f, 0.004f, 0.548f); mb_paint(0xFF4A3A20, L_PAINT); for (int k = 0; k < 4; k++) bx(&m, -DW, 0.0041f, KZP + 0.016f + k * 0.030f, DW, 0.0052f, KZP + 0.022f + k * 0.030f);
  /* ściany: lamperia, gładkie pole z forniru, poręcz, gzyms */
  mb_paint(d, ld); P_.uvs = 1.0f;
  mb_quad_world(&m, v3(-KX_, 0, KZT), v3(KX_, 0, KZT), v3(KX_, KH_, KZT), v3(-KX_, KH_, KZT)); mb_quad_world(&m, v3(-KX_, 0, KZP), v3(-KX_, 0, KZT), v3(-KX_, KH_, KZT), v3(-KX_, KH_, KZP)); mb_quad_world(&m, v3(KX_, 0, KZT), v3(KX_, 0, KZP), v3(KX_, KH_, KZP), v3(KX_, KH_, KZT));
  for (int s = -1; s <= 1; s += 2) bx(&m, s < 0 ? -KX_ : DW, 0, KZP, s < 0 ? -DW : KX_, KH_, KZP + 0.022f); bx(&m, -DW, DH, KZP, DW, KH_, KZP + 0.022f);
  mb_paint(l, ld); mb_box_faces(&m, v3(-KX_, 0, KZT), v3(KX_, 0.07f, KZT + 0.012f), 40); mb_box_faces(&m, v3(-KX_, 0, KZT), v3(-KX_ + 0.012f, 0.07f, KZP), 10); mb_box_faces(&m, v3(KX_ - 0.012f, 0, KZT), v3(KX_, 0.07f, KZP), 9);
  for (int s = 1; s <= 2; s++) { kwatera(&m, KZT + 0.04f, -0.035f, 0.10f, 0.43f, s, l, ld); kwatera(&m, 0.0f, KZP - 0.04f, 0.10f, 0.43f, s, l, ld); kwatera(&m, KZT + 0.04f, KZP - 0.04f, 0.56f, 1.08f, s, l, ld); }
  for (int k = 0; k < 3; k++) kwatera(&m, -KX_ + 0.04f + k * 0.345f, -KX_ + 0.36f + k * 0.345f, 0.10f, 0.43f, 0, l, ld);
  if (malow) { kwatera(&m, -KX_ + 0.04f, KX_ - 0.04f, 0.56f, 1.08f, 0, l, ld); }
  else { /* lustro w mosiężnej ramie, po bokach intarsja */
    mb_paint(me, lm); bx(&m, -0.225f, 0.545f, KZT, 0.225f, 1.115f, KZT + 0.012f); mb_paint(0xFFB4C0C4, L_CHROME); mb_quad_world(&m, v3(-0.205f, 0.565f, KZT + 0.0135f), v3(0.205f, 0.565f, KZT + 0.0135f), v3(0.205f, 1.095f, KZT + 0.0135f), v3(-0.205f, 1.095f, KZT + 0.0135f)); kwatera(&m, -KX_ + 0.03f, -0.245f, 0.56f, 1.08f, 0, l, ld); kwatera(&m, 0.245f, KX_ - 0.03f, 0.56f, 1.08f, 0, l, ld);
    if (st != S_ORZECH) { const float q[4] = {WND_UV(WND_INTARSJA)}; mb_paint(st == S_BRZOZA ? 0xFFC8B8A4 : 0xFFA88470, L_WINDA); const float z = (KZT + KZP) * 0.5f; mb_quad(&m, v3(-KX_ + 0.004f, 0.66f, z + 0.17f), v3(-KX_ + 0.004f, 0.66f, z - 0.17f), v3(-KX_ + 0.004f, 0.96f, z - 0.17f), v3(-KX_ + 0.004f, 0.96f, z + 0.17f), q[0], q[1], q[2], q[3]); mb_quad(&m, v3(KX_ - 0.004f, 0.66f, z - 0.17f), v3(KX_ - 0.004f, 0.66f, z + 0.17f), v3(KX_ - 0.004f, 0.96f, z + 0.17f), v3(KX_ - 0.004f, 0.96f, z - 0.17f), q[0], q[1], q[2], q[3]); } }
  mb_paint(me, lm); mb_cyl_x(&m, v3(0, 0.495f, KZT + 0.045f), 0.013f, 2 * KX_ - 0.10f, 10, 3); for (int s = -1; s <= 1; s += 2) { mb_cyl_z(&m, v3(s * (KX_ - 0.045f), 0.495f, (KZT + KZP) * 0.5f), 0.013f, KZP - KZT - 0.12f, 10, 3); mb_sphere(&m, v3(s * (KX_ - 0.045f), 0.495f, KZT + 0.045f), 0.018f, 0.018f, 0.018f, 8); for (int k = 0; k < 2; k++) mb_beam(&m, v3(s * (KX_ - 0.045f), 0.495f, KZT + 0.22f + k * 0.42f), v3(s * KX_, 0.495f, KZT + 0.22f + k * 0.42f), 0.007f); mb_beam(&m, v3(s * 0.33f, 0.495f, KZT + 0.045f), v3(s * 0.33f, 0.495f, KZT), 0.007f); }
  /* sufit: kasetony i klosz */
  mb_paint(malow ? 0xFFC8C8BC : 0xFFB8AC94, L_PAINT); mb_quad_world(&m, v3(-KX_, KH_, KZP + 0.02f), v3(-KX_, KH_, KZT), v3(KX_, KH_, KZT), v3(KX_, KH_, KZP + 0.02f)); mb_paint(l, ld); P_.uvs = 1.2f; for (int s = -1; s <= 1; s += 2) { bx(&m, s < 0 ? -KX_ : KX_ - 0.035f, KH_ - 0.035f, KZT, s < 0 ? -KX_ + 0.035f : KX_, KH_, KZP); bx(&m, s * 0.215f - 0.014f, KH_ - 0.016f, KZT, s * 0.215f + 0.014f, KH_, KZP); } bx(&m, -KX_, KH_ - 0.035f, KZT, KX_, KH_, KZT + 0.035f); bx(&m, -KX_, KH_ - 0.035f, KZP - 0.035f, KX_, KH_, KZP);
  mb_paint(me, lm); mb_cyl(&m, v3(0, KH_ - 0.020f, -0.02f), 0.115f, 0.125f, 0.020f, 24, 3); mb_paint(0xFFFFE6B4, L_WHITE); P_.emis = 0.80f; mb_sphere(&m, v3(0, KH_ - 0.020f, -0.02f), 0.100f, 0.045f, 0.100f, 18); P_.emis = 0;
  /* panel: mosiężna płyta z guzikami i numerami obok; nad drzwiami okienko z numerem piętra */
  { const float zp = KZP - 0.001f; mb_paint(me, lm); float x, y, y0, y1; guzik(0, n, &x, &y0); guzik(n - 1, n, &x, &y1); y0 -= 0.075f; y1 += 0.055f; mb_box_faces(&m, v3(-0.505f, y0, zp - 0.006f), v3(-0.355f, y1, zp), 63 & ~32); mb_paint(0xFF2A2018, L_PAINT); mb_cyl_z(&m, v3(-0.43f, y0 + 0.030f, zp - 0.008f), 0.013f, 0.012f, 12, 3); mb_paint(0xFF8A2018, L_PAINT); mb_cyl_z(&m, v3(-0.43f, y0 + 0.030f, zp - 0.014f), 0.009f, 0.008f, 12, 3);
    for (int i = 0; i < n; i++) { guzik(i, n, &x, &y); mb_paint(0xFF3A2E1C, L_PAINT); mb_cyl_z(&m, v3(x, y, zp - 0.007f), 0.0135f, 0.004f, 12, 3); mb_paint(0xFFD8D0BC, L_PAINT); mb_cyl_z(&m, v3(x, y, zp - 0.010f), 0.0100f, 0.008f, 12, 3); mb_paint(0xFFFFFFFF, L_WINDA); numer(&m, i, x - (n > 9 ? (i & 1 ? 0.024f : -0.024f) : 0.030f) , y - 0.010f, 0.020f, zp - 0.0065f, 1); }
    mb_paint(0xFF2A2018, L_PAINT); bx(&m, -0.075f, 1.100f, zp - 0.010f, 0.075f, 1.195f, zp); mb_paint(me, lm); bx(&m, -0.085f, 1.092f, zp - 0.006f, 0.085f, 1.203f, zp + 0.001f); }
  obraz(&m, WND_FIRMA, DW + 0.03f, 0.985f, KX_ - 0.02f, 1.025f, KZP - 0.003f, 1); obraz(&m, WND_KARTA, DW + 0.055f, 0.66f, DW + 0.055f + 0.125f, 0.825f, KZP - 0.003f, 1); obraz(&m, WND_KROK, DW + 0.055f, 0.565f, DW + 0.055f + 0.125f, 0.645f, KZP - 0.003f, 1);
  /* zewnętrzna skóra: widać ją tylko szparą */
  mb_paint(0xFF3A3630, L_PAINT); bx(&m, -DW - 0.012f, DH, KZP + 0.022f, DW + 0.012f, DH + 0.02f, 0.480f);
  mb_uvXZ = u; Wi.kab = gm_upload(&m);
}
static void szyb(const Dom *D) { /* ściana szybu od strony pięter: cegła, betonowe wieńce, numery malowane przy drzwiach; szyny i lina idą za kabiną, więc ich nie widać */
  static MB m; m.n = 0; float u = mb_uvXZ; mb_uvXZ = 1; const int n = Wi.e.n; const float zf = SCS, H = Wi.e.lvl[n - 1] + 2.2f, L = -0.6f; (void)D;
#define SQ(X0, Y0, X1, Y1) mb_quad_world(&m, v3(X1, Y0, zf), v3(X0, Y0, zf), v3(X0, Y1, zf), v3(X1, Y1, zf))
  mb_paint(0xFF8A7466, L_BRICK_DARK); P_.uvs = 0.9f; for (int s = -1; s <= 1; s += 2) for (int f = -1; f < n; f++) { float a = f < 0 ? L : Wi.e.lvl[f], b = f + 1 < n ? Wi.e.lvl[f + 1] : H; SQ(s < 0 ? -0.64f : DW, a, s < 0 ? -DW : 0.64f, b); }
  for (int f = -1; f < n; f++) { float a = f < 0 ? L : Wi.e.lvl[f] + DH, b = f + 1 < n ? Wi.e.lvl[f + 1] : H; mb_paint(0xFF8A7466, L_BRICK_DARK); P_.uvs = 0.9f; SQ(-DW, a, DW, b); }
  for (int f = 0; f < n; f++) { const float y = Wi.e.lvl[f]; mb_paint(0xFF9A948A, L_CONCRETE); P_.uvs = 0.6f; bx(&m, -0.64f, y - 0.14f, zf - 0.010f, 0.64f, y, zf); bx(&m, -DW, y + DH, zf - 0.008f, DW, y + DH + 0.07f, zf); mb_paint(0xFF3A3632, L_PAINT); bx(&m, -DW - 0.01f, y - 0.03f, zf - 0.014f, DW + 0.01f, y, zf - 0.008f);
    mb_paint(0xFFFFFFFF, L_WINDA); numer(&m, f, 0, y + DH + 0.10f, 0.15f, zf - 0.004f, 1); mb_paint(0xFF6A2018, L_PAINT); SQ(-0.60f, y + 0.36f, -DW - 0.05f, y + 0.375f); SQ(DW + 0.05f, y + 0.36f, 0.60f, y + 0.375f); }
#undef SQ
  mb_uvXZ = u; Wi.szyb = gm_upload(&m);
}
/* stałe części przy drzwiach na piętrze, dokładane do siatki ścian: marmurowe odrzwia, półkole ze strzałką, płytka z guzikami, numer piętra */
void winda_ekstra(Pietro *F, MB *o) {
  if (F->win < 0) return; const Dom *D = F->D; const KxhoRoom *R = &F->P.r[F->winR]; const float m = (R->x0 + R->x1) * 0.5f, z = R->z1 + 0.04f, y = F->P.y, L = R->x0 + 0.05f, P = R->x1 - 0.05f; const int st = styl_domu(D), n = D->nfl; float a = fmaxf(m - DW - 0.115f, L), b = fminf(m + DW + 0.115f, P); static const uint32_t MA[4] = {0xFFB8A48C, 0xFF8A9284, 0xFFC8BCA4, 0xFFB8BCB4};
  if (st == S_SZPITAL) { mb_paint(MA[3], L_PAINT); } else mb_paint(MA[st == S_BRZOZA ? 2 : (D->h >> 11 & 1)], L_MARBLE); P_.uvs = 1.1f;
  bx(o, a, y, z - 0.01f, m - DW + 0.004f, y + DH, z + 0.036f); bx(o, m + DW - 0.004f, y, z - 0.01f, b, y + DH, z + 0.036f); bx(o, a - 0.008f, y + DH - 0.004f, z - 0.01f, b + 0.008f, y + DH + 0.075f, z + 0.044f); bx(o, a - 0.012f, y, z - 0.01f, m - DW - 0.004f, y + 0.10f, z + 0.046f); bx(o, m + DW + 0.004f, y, z - 0.01f, b + 0.012f, y + 0.10f, z + 0.046f);
  mb_paint(0xFFA07C3A, L_BRASS); bx(o, m - DW - 0.002f, y, z - 0.09f, m - DW + 0.010f, y + DH, z + 0.040f); bx(o, m + DW - 0.010f, y, z - 0.09f, m + DW + 0.002f, y + DH, z + 0.040f); bx(o, m - DW, y + DH - 0.012f, z - 0.09f, m + DW, y + DH, z + 0.040f); bx(o, m - DW, y - 0.01f, z - 0.085f, m + DW, y + 0.004f, z + 0.030f);
  /* tarcza: półkole nad drzwiami, kreska na każde piętro */
  const float yc = y + DH + 0.085f, r = 0.142f, zt = z + 0.012f; mb_paint(0xFF6E5428, L_BRASS); for (int i = 0; i < 18; i++) { float q0 = PI_F * i / 18, q1 = PI_F * (i + 1) / 18; V3 A = v3(m + cosf(q0) * r, yc + sinf(q0) * r, zt), B = v3(m + cosf(q1) * r, yc + sinf(q1) * r, zt); mb_tri(o, v3(m, yc, zt), A, B, (float[2]){0.5f, 0.5f}, (float[2]){0.9f, 0.5f}, (float[2]){0.9f, 0.6f}); V3 C = v3(A.x, A.y, z), E = v3(B.x, B.y, z); mb_quad_world(o, C, E, B, A); }
  mb_paint(0xFFB08A44, L_BRASS); for (int i = 0; i < 18; i++) { float q0 = PI_F * i / 18, q1 = PI_F * (i + 1) / 18; mb_beam(o, v3(m + cosf(q0) * r, yc + sinf(q0) * r, zt + 0.004f), v3(m + cosf(q1) * r, yc + sinf(q1) * r, zt + 0.004f), 0.0075f); } bx(o, m - r - 0.008f, yc - 0.012f, z, m + r + 0.008f, yc, zt + 0.008f);
  const int co = n > 16 ? 4 : n > 8 ? 2 : 1; for (int f = 0; f < n; f++) { float q = PI_F * (1 - 0.06f - 0.88f * f / (float)(n > 1 ? n - 1 : 1)), c = cosf(q), s = sinf(q); mb_paint(0xFF1E1812, L_PAINT); mb_beam(o, v3(m + c * 0.128f, yc + s * 0.128f, zt + 0.001f), v3(m + c * (f % co ? 0.121f : 0.115f), yc + s * (f % co ? 0.121f : 0.115f), zt + 0.001f), 0.0014f); if (f % co == 0 || f == n - 1) { mb_paint(0xFFFFFFFF, L_WINDA); numer(o, f, m + c * 0.100f, yc + s * 0.100f - 0.0085f, 0.017f, zt + 0.0025f, 0); } }
  /* guziki na ścianie po prawej */
  { float x = fminf(b + 0.055f, P - 0.030f); if (x - 0.024f > b - 0.05f) { mb_paint(0xFF8A6C34, L_BRASS); bx(o, x - 0.027f, y + 0.545f, z, x + 0.027f, y + 0.641f, z + 0.036f + 0.004f * 0); obraz(o, WND_GUZIK, x - 0.025f, y + 0.547f, x + 0.025f, y + 0.639f, z + 0.037f, 0); for (int s = 0; s < 2; s++) { mb_paint(0xFF1E1A16, L_PAINT); mb_cyl_z(o, v3(x, y + (s ? 0.609f : 0.576f), z + 0.039f), 0.0078f, 0.008f, 12, 3); } } }
}

/* ---------------------------------------------------------------- co krok */
static int w_szybie(float x, float y, float z, float *lx, float *lz) { /* czy punkt jest w kabinie; współrzędne od osi szybu */
  const CBld *b = &G->b[Wi.b]; float c = cosf(b->yaw), s = sinf(b->yaw), dx = x - Wi.wx, dz = z - Wi.wz; *lx = dx * c - dz * s; *lz = dx * s + dz * c; const float cy = Wi.y0 + Wi.e.y; return fabsf(*lx) < 0.62f && *lz > -0.56f && *lz < 0.545f && y > cy - 0.35f && y < cy + 1.45f;
}
static void zacznij(Dom *D, const Pietro *F) {
  const CBld *b = lok_b(D); const KxhoRoom *R = &F->P.r[F->winR]; float lvl[KXEL_MAX]; int n = D->nfl < KXEL_MAX ? D->nfl : KXEL_MAX; for (int f = 0; f < n; f++) lvl[f] = lok_fy(D, f);
  if (g_render) { if (Wi.siatka) { gm_free(&Wi.kab); gm_free(&Wi.szyb); } } Wi.siatka = 0; Wi.on = 1; Wi.b = D->b; Wi.h = lok_h(D->h, 91); Wi.styl = styl_domu(D); Wi.sx = (R->x0 + R->x1) * 0.5f; Wi.sz = (R->z0 + R->z1) * 0.5f; lok_wsp(D, Wi.sx, Wi.sz, &Wi.wx, &Wi.wz); Wi.yaw = b->yaw; Wi.y0 = b->y; Wi.w = Wi.panel = 0; Wi.wzyw = -1; Wi.hum = 0;
  kxel_init(&Wi.e, lvl, n, Wi.h % 5 < 2 ? 0 : (int)(Wi.h >> 6) % n); Wi.py = Wi.e.y; kxlv_jump(Lk.lv, Wi.fr, Wi.wx, Wi.y0 + Wi.e.y, Wi.wz, Wi.yaw, 0);
}
static void rama(void) { /* kształt kabiny jest wspólny, więc układ zakłada się raz */
  const int f = Wi.fr = kxlv_frame(Lk.lv, 1.2f); kxlv_floor(Lk.lv, f, 0, 0, (KZT + 0.572f) * 0.5f, KX_ + 0.02f, (0.572f - KZT) * 0.5f, 0, 0, 0);
  kxlv_wall(Lk.lv, f, 0, 0, KZT - 0.03f, KX_ + 0.06f, 0.03f, 0, 0, KH_); for (int s = -1; s <= 1; s += 2) { kxlv_wall(Lk.lv, f, 0, s * (KX_ + 0.03f), (KZT + 0.50f) * 0.5f, 0.03f, (0.50f - KZT) * 0.5f, 0, 0, KH_); kxlv_wall(Lk.lv, f, 0, s * (DW + KX_) * 0.5f, KZP + 0.045f, (KX_ - DW) * 0.5f, 0.045f, 0, 0, KH_); } Wi.krata = kxlv_wall(Lk.lv, f, 0, 0, KZP + 0.045f, DW + 0.02f, 0.045f, 0, 0, KH_); kxlv_jump(Lk.lv, f, 0, -500, 0, 0, 0);
}
static void drzwi_pieter(const Dom *D) { /* skrzydła na piętrach idą za kabiną; winda.c rysuje je sama, a plan widzi tylko, ile są otwarte */
  for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || F->D != D || !F->gotowe || F->win < 0) continue; const int k = F->win; const float a = F->f == Wi.e.at && Wi.e.state != KXEL_S_JEDZIE ? Wi.e.door * 1.45f : 0; if (F->ang[k] == a && F->tgt[k] == a) continue; F->ang[k] = F->tgt[k] = a; if (F->did[k] >= 0) kxlv_enable(Lk.lv, F->did[k], a < 0.72f); }
}
static void dzwiek(int id, float vol, float d) { float g = vol / (1 + d * 0.55f); if (g > 0.03f) sfx_play_pan(id, g, 0); }
void winda_update(float dt) {
  if (!Lk.lv || !Mi) return; if (!Wi.fr) rama();
  if (Lk.in >= 0 && Lk.dom[Lk.in].winda && (!Wi.on || Wi.b != Lk.dom[Lk.in].b)) { Dom *D = &Lk.dom[Lk.in]; for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (F && F->D == D && F->gotowe && F->win >= 0) { zacznij(D, F); break; } } }
  if (!Wi.on) return; Dom *D = dom_(); if (!D) { winda_reset(); return; } if (Wi.panel) panel_klawisze();
  KxElev *E = &Wi.e; float lx, lz; Wi.w = w_szybie(W.px, W.gy + W.jumpY, W.pz, &lx, &lz) && car_player() < 0; const float dy = Wi.y0 + E->y - W.gy, od = Lk.in >= 0 && Lk.dom[Lk.in].b == Wi.b ? sqrtf(lx * lx + lz * lz + dy * dy * 4) : 99;
  const int cel = E->at, may = !Wi.w || pietro(D, cel) != NULL, wd = fabsf(lx) < DW + 0.14f && lz > 0.27f && lz < 0.86f && fabsf(dy) < 0.6f; Wi.py = E->y;
  int ev = kxel_step(E, dt, may, wd); const float y = Wi.y0 + E->y; kxlv_pose(Lk.lv, Wi.fr, Wi.wx, y, Wi.wz, Wi.yaw, 0);
  if (Wi.w) { float gy = W.gy; kxlv_carry(Lk.lv, Wi.fr, &W.px, &gy, &W.pz, &W.yaw); W.gy = gy; }
  kxlv_enable(Lk.lv, Wi.krata, E->door < 0.5f); drzwi_pieter(D);
  if (ev & KXEL_RUSZYL) { dzwiek(SFX_STUK, 0.6f, od); Wi.hum = 0; } if (ev & KXEL_STANAL) { dzwiek(SFX_STUK, 0.8f, od); dzwiek(SFX_BELL, 0.45f, od); if (Wi.wzyw == E->at) Wi.wzyw = -1; } if (ev & (KXEL_OTWIERA | KXEL_ZAMYKA)) { dzwiek(SFX_KRATA, 0.8f, od); if (Wi.wzyw == E->at) Wi.wzyw = -1; } if (ev & KXEL_MIJA && Wi.w) dzwiek(SFX_TICK, 0.5f, 0);
  if (E->state == KXEL_S_JEDZIE) { Wi.hum -= dt; if (Wi.hum <= 0) { dzwiek(SFX_WINDA, 0.75f, od); Wi.hum = 1.0f; } }
  if (!Wi.w || E->state == KXEL_S_OTWIERA) Wi.panel = 0; if (Wi.nap > 0) Wi.nap -= dt;
  if (g_render) { if (od < 40) r_room(SLOT, Wi.wx, Wi.wz, Wi.yaw, KX_ + 0.10f, 0.500f, y - 0.16f, y + KH_ + 0.06f); else r_room_off(SLOT); }
}
void winda_reset(void) { if (!Wi.on) return; Wi.on = 0; Wi.b = -1; Wi.w = Wi.panel = 0; if (Lk.lv && Wi.fr) kxlv_jump(Lk.lv, Wi.fr, 0, -500, 0, 0, 0); if (g_render) r_room_off(SLOT); }
/* gdzie jest ktoś, kto stoi w kabinie między piętrami: najbliższe urządzone piętro, pokój szybu */
int winda_pokoj(float x, float y, float z, int *room) {
  float lx, lz; if (!Wi.on || !w_szybie(x, y - 0.2f, z, &lx, &lz)) return -1; const Dom *D = dom_(); if (!D) return -1; int best = -1; float bd = 1e9f;
  for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || F->D != D || !F->gotowe || F->win < 0) continue; float d = fabsf(F->P.y - Wi.e.y); if (d < bd) { bd = d; best = i; } } if (best >= 0 && room) *room = Lk.pie[best]->winR; return best;
}
unsigned winda_chce(const Dom *D) { /* w czasie jazdy nie warto urządzać pięter, które się mija; 0 = zwyczajnie, piętro gracza i sąsiednie */
  const KxElev *E = &Wi.e; if (!Wi.on || !Wi.w || D->b != Wi.b) return 0; int g = E->state == KXEL_S_JEDZIE ? E->goal : -1; if (g < 0) return 0; unsigned w = 1u << g; if (!pietro(D, g)) w |= D->mask; for (int f = 0, n = 0; f < E->n && n < 2; f++) if (E->cab[f] && f != g) { w |= 1u << f; n++; } return w;
}
float winda_oko(float *gy) { /* kamera jedzie z kabiną bez opóźnienia, z jakim wygładza schody; zwraca przesunięcie od poprzedniej klatki */
  static float ost; static int byl; if (!Wi.on || !Wi.w) { byl = 0; return 0; } float a = g_alpha < 0 ? 0 : g_alpha > 1 ? 1 : g_alpha, y = Wi.y0 + Wi.py + (Wi.e.y - Wi.py) * a, d = byl ? y - ost : 0; ost = y; byl = 1; *gy = y; return fabsf(d) < 0.5f ? d : 0;
}

/* ---------------------------------------------------------------- guziki */
int winda_zajeta(void) { return Wi.panel; }
int winda_cel(int *co) { /* 1 = wezwanie z korytarza, 2 = panel w kabinie */
  Dom *D = dom_(); if (!D || Lk.in < 0 || Lk.dom[Lk.in].b != Wi.b || W.seated) return 0; if (Wi.w) { float lx, lz; w_szybie(W.px, W.gy, W.pz, &lx, &lz); if (Wi.e.door > 0.6f && lz > 0.33f) return 0; *co = 2; return 1; }
  float x, z; lok_wsp(D, Wi.sx + 0.10f, Wi.sz + 0.60f, &x, &z); float dx = x - W.px, dz = z - W.pz, d = hypotf(dx, dz), lx, lz; lok_lok(D, W.px, W.pz, &lx, &lz); if (d > 1.15f || lz < Wi.sz + 0.60f || dx * sinf(W.yaw) + dz * cosf(W.yaw) < 0.55f * d) return 0; if (Wi.e.at == Lk.inf && Wi.e.door > 0.5f) return 0; *co = 1; return 1;
}
void winda_uzyj(int co) {
  Dom *D = dom_(); if (!D) return; if (co == 1) { sfx_play(SFX_TICK); kxel_call(&Wi.e, Lk.inf); Wi.wzyw = Lk.inf; return; }
  if (Wi.panel) return; Wi.panel = 1; Wi.nap = 0.15f; Wi.sel = Wi.e.at; Wi.mysz = 0; W.vx = W.vz = 0; sfx_play(SFX_SLIDE);
}
const char *winda_opis(int co) {
  static char b[96]; if (co == 2) { if (Wi.e.state == KXEL_S_JEDZIE) { int g = Wi.e.goal; if (g) snprintf(b, sizeof b, "Zmień piętro   (jedziesz na %d.)", g); else snprintf(b, sizeof b, "Zmień piętro   (jedziesz na parter)"); return b; } return "Wybierz piętro"; }
  if (Wi.wzyw == Lk.inf && kxel_busy(&Wi.e)) return "Winda jedzie"; return "Przywołaj windę";
}
static void wybierz(int f) { if (f < 0 || f >= Wi.e.n) return; sfx_play(SFX_TICK); if (f == Wi.e.at && Wi.e.state != KXEL_S_JEDZIE) { kxel_open(&Wi.e); Wi.panel = 0; return; } kxel_press(&Wi.e, f); Wi.panel = 0; }
static void kto(const Dom *D, int f, int q, char *o, int n) { /* spis lokatorów przy panelu */
  o[0] = 0; if (D->prog == PR_KAMIENICA) { int nr = f * 4 + q + 1; if (lok_moje(D, f, nr)) { snprintf(o, (size_t)n, "%d   Twoje mieszkanie", nr); return; } if (lok_pusty(D, f, nr)) { snprintf(o, (size_t)n, "%d   do wynajęcia", nr); return; } Osoba p[6]; const char *fn = "", *sn = ""; if (lok_rodzina(D, f, nr, p)) people_names(&p[0], &fn, &sn); snprintf(o, (size_t)n, "%d   %s", nr, sn); return; }
  static const char *const FI[24] = {"Lipton i Synowie, adwokaci", "Great Lakes Towarzystwo Ubezpieczeń", "Dr H. Weiss, dentysta", "Prairie Handel Zbożem", "Biuro rachunkowe Olsen", "Agencja reklamowa Marlowe", "Redakcja „Inland Review”", "Notariusz C. Dwyer", "Midland Nieruchomości", "Import kawy, R. Santos", "Architekci Bauer & Lind", "Detektywi Harrow", "Pośrednictwo pracy „Nadzieja”", "Dr E. Kaplan, oczy", "Lombard papierów, III p.", "Studio fotograficzne Vance", "Związek Drukarzy, oddział 16", "Maklerzy Finch & Doyle", "Konsulat, pokój przyjęć", "Patenty i wynalazki, J. Bell", "Krawcowa Madame Odette", "Linie żeglugowe Superior", "Futra hurtem, S. Adler", "Archiwum spółki"};
  if (!f) { static const char *const PA[4] = {"Hol i portier", "Telefony", "Kiosk z gazetami", ""}; snprintf(o, (size_t)n, "%s", PA[q]); return; }
  if (D->prog == PR_HOTEL) { if (q < 2) snprintf(o, (size_t)n, q ? "Łazienka na korytarzu" : "Pokoje %d01–%d18", f + 1, f + 1); return; } if (D->prog == PR_SZPITAL) { static const char *const OD[6] = {"Chirurgia", "Oddział wewnętrzny", "Położnictwo", "Oddział dziecięcy", "Zakaźny, wstęp wzbroniony", "Laboratorium"}; if (!q) snprintf(o, (size_t)n, "%s", OD[(f - 1) % 6]); return; }
  if (D->prog == PR_URZAD) { static const char *const UR[6] = {"Podatki i opłaty", "Pozwolenia budowlane", "Archiwum miejskie", "Sala posiedzeń", "Wydział dróg", "Kancelaria"}; if (q < 2) snprintf(o, (size_t)n, "%s", UR[(f * 2 + q) % 6]); return; } snprintf(o, (size_t)n, "%s", FI[(lok_h(D->h, (unsigned)f * 3u) + (unsigned)q * 7u) % 24]);
}
typedef struct { int n, kol, rz; float x, y, w, h, ws; } Panel; /* płyta z guzikami i tablica lokatorów obok */
static Panel uklad(void) { Panel p; p.n = Wi.e.n; p.kol = p.n > 16 ? 3 : p.n > 6 ? 2 : 1; p.rz = (p.n + p.kol - 1) / p.kol; p.w = p.kol * 74 + 46; p.ws = 400; p.h = fmaxf(p.rz * 62 + 110.0f, 340); p.x = UI_W / 2 - (p.w + p.ws + 18) / 2; p.y = UI_H / 2 - p.h / 2; return p; }
static void guzik_xy(const Panel *p, int f, float *x, float *y) { *x = p->x + 23 + 74 * (f % p->kol + 0.5f); *y = p->y + p->h - 56 - (f / p->kol) * 62.0f; }
static void panel_klawisze(void) {
  const Panel p = uklad(); int kr = 0, nad = -1; if (in.pressed[BTN_UP] || in.pressed[BTN_WPREV]) kr = in.pressed[BTN_UP] ? p.kol : 1; if (in.pressed[BTN_DOWN] || in.pressed[BTN_WNEXT]) kr = in.pressed[BTN_DOWN] ? -p.kol : -1; if (in.pressed[BTN_RIGHT] || in.pressed[BTN_SR]) kr = 1; if (in.pressed[BTN_LEFT] || in.pressed[BTN_SL]) kr = -1;
  if (kr && Wi.sel + kr >= 0 && Wi.sel + kr < p.n) { Wi.sel += kr; Wi.mysz = 0; sfx_play(SFX_BLIP); } if (fabsf(in.mdx) + fabsf(in.mdy) > 0) Wi.mysz = 1;
  if (Wi.mysz) for (int f = 0; f < p.n; f++) { float x, y; guzik_xy(&p, f, &x, &y); if (hypotf(in.mx - x, in.my - y) < 30) { nad = f; if (Wi.sel != f) { Wi.sel = f; sfx_play(SFX_BLIP); } } }
  if (Wi.nap > 0) return; if (in.pressed[BTN_B]) { in.pressed[BTN_B] = 0; Wi.panel = 0; sfx_play(SFX_CANCEL); return; } if (in.pressed[BTN_A] || (in.click && nad >= 0)) { in.pressed[BTN_A] = 0; in.click = 0; wybierz(Wi.sel); }
}
void winda_hud(void) {
  if (!Wi.panel) return; const Dom *D = dom_(); if (!D) return; const Panel p = uklad(); const float x0 = p.x, y0 = p.y, h = p.h, wp = p.w, ws = p.ws, r = 27;
  d2_rect(-400, -400, UI_W + 800, UI_H + 800, 0x66000000); d2_shadow(x0, y0, wp, h, 12, 26, 0xA0000000); d2_rrect_grad(x0, y0, wp, h, 12, 0xFFC8A25A, 0xFF8E6A30); d2_rrect_line(x0 + 7, y0 + 7, wp - 14, h - 14, 8, 1.5f, 0x90432E12); for (int i = 0; i < 4; i++) { float sx = x0 + (i & 1 ? wp - 17 : 17), sy = y0 + (i & 2 ? h - 17 : 17); d2_circle(sx, sy, 4, 0xFF6A4C20); d2_line(sx - 2.6f, sy - 1.6f, sx + 2.6f, sy + 1.6f, 1.2f, 0xFF3A280E); }
  kxu_caps_c(FONT_BOLD, 14, x0 + wp / 2, y0 + 24, "Piętro", 0.18f, 0xFF2E1E0A);
  for (int f = 0; f < p.n; f++) { float cx, cy; guzik_xy(&p, f, &cx, &cy); const int zap = Wi.e.cab[f] || (Wi.e.state == KXEL_S_JEDZIE && Wi.e.goal == f), tu = f == Wi.e.at && Wi.e.state != KXEL_S_JEDZIE; char t[8]; if (f) snprintf(t, sizeof t, "%d", f); else snprintf(t, sizeof t, "P");
    if (Wi.sel == f) { d2_circle(cx, cy, r + 7, 0x50FFF2C8); d2_arc(cx, cy, r + 6, 2.5f, 0, 6.3f, 0xFFFFF0C0); } d2_circle(cx, cy + 2, r + 1, 0x80301E08); d2_circle(cx, cy, r, 0xFF3A2A14); d2_circle(cx, cy, r - 3, zap ? 0xFFFFD874 : tu ? 0xFFE8D8B0 : 0xFFF2EAD6); d2_text_c(FONT_BOLD, 26, cx, cy - 16, t, zap ? 0xFF6A3408 : 0xFF241A10); }
  const float xs = x0 + wp + 18; d2_shadow(xs, y0, ws, h, 6, 22, 0x90000000); d2_rrect(xs, y0, ws, h, 6, 0xFF3A2616); d2_rrect(xs + 8, y0 + 8, ws - 16, h - 16, 3, 0xF0131210); char t[96], a[64]; lok_adres(D, a, sizeof a); d2_text_c(FONT_SERIF, 26, xs + ws / 2, y0 + 22, a, UI_CREAM); d2_line(xs + 34, y0 + 62, xs + ws - 34, y0 + 62, 1, 0x80C8A050);
  if (Wi.sel) snprintf(t, sizeof t, "%d. piętro", Wi.sel); else snprintf(t, sizeof t, "Parter"); d2_text(FONT_BOLD, 23, xs + 30, y0 + 78, t, UI_GOLD); if (Wi.sel == Wi.e.at && Wi.e.state != KXEL_S_JEDZIE) d2_text_r(FONT_SANS, 18, xs + ws - 30, y0 + 82, "tu jesteś", 0xE0E8DCC0);
  for (int q = 0; q < 4; q++) { kto(D, Wi.sel, q, t, sizeof t); if (t[0]) d2_text(FONT_SANS, 20, xs + 30, y0 + 118 + q * 31, t, 0xFFE8DCC0); }
  if (G->b[Wi.b].floors > p.n + 1) d2_text_c(FONT_SANS, 17, xs + ws / 2, y0 + h - 76, "Wyższe piętra: klucz ma dozorca", 0xC0E8DCC0); d2_text_c(FONT_SANS, 18, xs + ws / 2, y0 + h - 44, "E jedź     Esc zostań", 0xE0E8DCC0);
}

/* ---------------------------------------------------------------- rysowanie */
static void swiatlo_kabiny(void) { static int ok; if (ok) return; ok = 1; static u8 g[R_ROOMN * R_ROOMN * 4]; for (int j = 0; j < R_ROOMN; j++) for (int i = 0; i < R_ROOMN; i++) { float u = (i + 0.5f) / R_ROOMN * 2 - 1, v = (j + 0.5f) / R_ROOMN * 2 - 1, k = 1 - 0.22f * (u * u + v * v); u8 *p = &g[(j * R_ROOMN + i) * 4]; p[0] = (u8)(236 * k); p[1] = (u8)(214 * k); p[2] = (u8)(174 * k); p[3] = 0; } r_room_light(SLOT, g); }
static void wskaz(const Pietro *F, float dial, int zap) { /* skrzydła, strzałka i lampka przy guziku na jednym piętrze */
  const Dom *D = F->D; const CBld *b = lok_b(D); const KxhoRoom *R = &F->P.r[F->winR]; const float m = (R->x0 + R->x1) * 0.5f, sz = (R->z0 + R->z1) * 0.5f, y = b->y + F->P.y, o = Wi.on && D->b == Wi.b ? F->ang[F->win] / 1.45f : 0; float x, z; lok_wsp(D, m, sz, &x, &z); const M4 B = m4_mul(m4_translate(x, y, z), m4_roty(b->yaw));
  for (int s = 0; s < 2; s++) { M4 t = m4_mul(B, m4_translate((s ? 1 : -1) * o * (DW - 0.012f), 0, 0)); r_draw(&Gs[s ? G_SKRZ_P : G_SKRZ_L], &t, 0); }
  const float n = (float)(D->nfl > 1 ? D->nfl - 1 : 1), q = PI_F * (1 - 0.06f - 0.88f * dial / n), zw = R->z1 + 0.04f - sz; { M4 t = m4_mul(B, m4_mul(m4_translate(0, DH + 0.087f, zw + 0.018f), m4_rotz(q))); r_draw(&Gs[G_STRZ], &t, 0); }
  if (zap) { const float bb = fminf(m + DW + 0.115f, R->x1 - 0.05f), xg = fminf(bb + 0.055f, R->x1 - 0.08f) - m; M4 t = m4_mul(B, m4_translate(xg, Wi.e.y > F->P.y ? 0.576f : 0.609f, zw + 0.043f)); r_draw(&Gs[G_LAMPKA], &t, 0); }
}
void winda_draw(void) {
  if (!Mi || !g_render || r_shadow_active() || lok_rzut()) return; const V3 oko = r_eye(); wspolne(); r_rooms_use(1); const Dom *D = dom_(); const KxElev *E = &Wi.e;
  const float a = g_alpha < 0 ? 0 : g_alpha > 1 ? 1 : g_alpha, y = Wi.y0 + Wi.py + (E->y - Wi.py) * a; int widac = 0, wK = 0;
  if (D) { float lx, lz; wK = w_szybie(oko.x, oko.y - 0.6f, oko.z, &lx, &lz); }
  for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe || F->win < 0) continue; const int moje = D && F->D == D; if (!F->vis[F->winH] && !(moje && wK && fabsf(F->P.y - E->y) < 1.7f)) continue; if (!r_visible_sphere(moje ? Wi.wx : oko.x, lok_b(F->D)->y + F->P.y + 0.6f, moje ? Wi.wz : oko.z, moje ? 1.2f : 40)) continue; wskaz(F, moje ? kxel_dial(E) : (float)(F->D->h >> 5 & 0xffff) / 65536.0f * (F->D->nfl - 1) > F->D->nfl * 0.5f ? (float)(F->D->nfl / 2) : 0.0f, moje && (E->hall[F->f] || (Wi.wzyw == F->f && E->at != F->f))); if (moje && F->vis[F->winR]) widac = 1; }
  if (D && (widac || wK)) {
    swiatlo_kabiny(); if (!Wi.siatka) { kabina(D); szyb(D); Wi.siatka = 1; } const M4 K = m4_mul(m4_translate(Wi.wx, y, Wi.wz), m4_roty(Wi.yaw)); r_draw(&Wi.kab, &K, 0);
    if (wK) { M4 S0 = m4_mul(m4_translate(Wi.wx, Wi.y0, Wi.wz), m4_roty(Wi.yaw)); r_draw(&Wi.szyb, &S0, 0); for (int f = 0; f < E->n; f++) if (fabsf(E->lvl[f] - E->y) < 1.7f && !pietro(D, f)) { M4 t = m4_mul(S0, m4_translate(0, E->lvl[f], 0)); r_draw(&Gs[G_SKRZ_L], &t, 0); r_draw(&Gs[G_SKRZ_P], &t, 0); } }
    { const float w = 2 * DW * (1 - 0.80f * E->door); M4 t = m4_mul(K, m4_mul(m4_translate(-DW, 0, KZP + 0.050f), m4_scale(w, 1, 1))); r_draw(&Gs[G_KRATA], &t, 0); }
    for (int f = 0; f < E->n; f++) if (E->cab[f] || (E->state == KXEL_S_JEDZIE && E->goal == f && Wi.w)) { float gx, gy; guzik(f, E->n, &gx, &gy); M4 t = m4_mul(K, m4_translate(gx, gy, KZP - 0.0155f)); r_draw(&Gs[G_LAMPKA], &t, 0); }
    { int f = (int)(kxel_dial(E) + 0.5f); for (int k = 0; k < (f > 9 ? 2 : 1); k++) { int c = !f ? 10 : f > 9 ? (k ? f % 10 : f / 10) : f; M4 t = m4_mul(K, m4_translate(f > 9 ? (k ? -0.027f : 0.027f) : 0, 1.1475f, KZP - 0.013f)); r_draw(&Gs[G_CYF0 + c], &t, 0); } }
  }
  r_rooms_use(0);
}

/* ---------------------------------------------------------------- testy */
int winda_debug(const char *a, const char *b) {
  if (strcmp(a, "winda")) return 0; if (!strcmp(b, "stan")) { const Dom *D = dom_(); fprintf(stderr, "winda: %s dom %d, pięter %d, na %d, y %.2f, drzwi %.2f, stan %d, cel %d, gracz %s, piętra 0x%x\n", Wi.on ? "jest" : "brak", Wi.b, Wi.e.n, Wi.e.at, Wi.e.y, Wi.e.door, Wi.e.state, Wi.e.goal, Wi.w ? "w środku" : "poza", D ? D->mask : 0); return 1; }
  Dom *D = dom_(); if (!D) { fprintf(stderr, "BŁĄD: tu nie ma windy\n"); return 1; }
  if (!strcmp(b, "przed") || !strcmp(b, "w")) { float x, z; lok_wsp(D, Wi.sx, Wi.sz + (b[0] == 'p' ? 1.25f : -0.05f), &x, &z); W.px = W.ppx = x; W.pz = W.ppz = z; W.vx = W.vz = 0; W.yaw = Wi.yaw + (b[0] == 'p' ? PI_F : 0); W.pitch = 0; if (b[0] == 'w') W.gy = Wi.y0 + Wi.e.y; return 1; }
  if (!strcmp(b, "tu")) { kxel_call(&Wi.e, Lk.inf); return 1; } kxel_press(&Wi.e, atoi(b)); return 1;
}
int winda_var(const char *n, int *v) {
  if (!strcmp(n, "winda_pietro")) { *v = Wi.on ? Wi.e.at : -1; return 1; } if (!strcmp(n, "winda_drzwi")) { *v = Wi.on ? (int)(Wi.e.door * 100) : -1; return 1; } if (!strcmp(n, "winda_stoi")) { *v = Wi.on && Wi.e.state != KXEL_S_JEDZIE; return 1; } if (!strcmp(n, "winda_w")) { *v = Wi.on && Wi.w; return 1; } if (!strcmp(n, "winda_panel")) { *v = Wi.panel; return 1; } return 0;
}
