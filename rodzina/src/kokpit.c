/* Kokpit z bliska: szczegółowa deska (D_* z auta.bin, tools/props/kokpit.py), tarcze zegarów rysowane czcionkami, żywe wskazówki, licznik mil, zegarek i lusterko.
 * Stan auta czyta się tu jak w prawdziwym wozie: temperatura wody, ciśnienie oleju, ładowanie, paliwo; żadnych napisów na ekranie. */
#define KXP_SHORT_NAMES
#include "kx_proc.h"
#include "auta_int.h"
#include "auta_dane.h"

static const float LUSTRO[VT_N][8] = LUSTRO_DATA, KOK[VT_N][3] = KOKPIT_DATA;
static const char *const DMESH[VT_N] = {"D_SEDAN", "D_COUPE", "D_ROADSTER", "D_LIMO", "D_TAXI", "D_POLICE", "D_VAN", "D_PICKUP", "D_TRUCK", "D_TRUCK", "D_TRUCK", "D_TRUCK",
  "D_TUDOR", "D_KOMBI", "D_OPLYW", "D_SPEEDSTER", "D_WYSCIG", "D_PHAETON", "D_KARAWAN", "D_KARAWAN"};
/* styl tarcz: 0 kremowe, 1 czarne, 2 srebrne, 3 kość słoniowa ze złotem; marka na schowku (wiersz w warstwie napisów) */
static const unsigned char STYLE[VT_N] = {0, 2, 2, 3, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 2, 2, 2, 3, 3, 1}, MAKE[VT_N] = {0, 1, 2, 3, 4, 0, 5, 5, 5, 5, 5, 5, 0, 0, 1, 2, 0, 3, 3, 3};
static const float SPMAX[4] = {80, 80, 100, 100};
#define TILT 0.30f
#define DIALX -0.0048f
/* z, y, promień (jak ZEGARY w kokpit.py): prędkość, paliwo, woda, olej, ładowanie */
static const float GAU[5][3] = {{0, 0.001f, 0.0300f}, {-0.0535f, 0.0190f, 0.0168f}, {-0.0535f, -0.0172f, 0.0168f}, {0.0535f, 0.0190f, 0.0168f}, {0.0535f, -0.0172f, 0.0168f}};
#define SPA0 3.927f
#define SPSW 4.712f
#define SMA0 2.618f /* małe zegary: łuk od 150 do 30 stopni wokół osi leżącej 0.30 promienia niżej */
#define SMSW 2.094f
#define SMPIV -0.30f

/* ---------------------------------------------------------------- tarcze: warstwy L_DIAL .. L_DIAL + 2 */
static void put(int x, int y, C4 c, float t) { if (x < 0 || y < 0 || x >= N || y >= N || t <= 0) return; if (t > 1) t = 1; C4 *q = &PX(x, y); float a = q->a; *q = kxp_mix(*q, c, t); q->a = a; }
static void aline(float x0, float y0, float x1, float y1, float w, C4 c) {
  float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
  for (int y = (int)(fminf(y0, y1) - w - 1); y <= (int)(fmaxf(y0, y1) + w + 1); y++) for (int x = (int)(fminf(x0, x1) - w - 1); x <= (int)(fmaxf(x0, x1) + w + 1); x++) {
    float px = x + 0.5f - x0, py = y + 0.5f - y0, t = l2 > 0 ? CLAMP((px * dx + py * dy) / l2, 0, 1) : 0, ex = px - dx * t, ey = py - dy * t; put(x, y, c, w * 0.5f + 0.5f - sqrtf(ex * ex + ey * ey));
  }
}
static void aarc(float cx, float cy, float r, float w, float a0, float a1, C4 c) { /* kąty matematyczne: 0 w prawo, rosną w górę */
  for (int y = (int)(cy - r - w - 1); y <= (int)(cy + r + w + 1); y++) for (int x = (int)(cx - r - w - 1); x <= (int)(cx + r + w + 1); x++) {
    float dx = x + 0.5f - cx, dy = cy - y - 0.5f, d = fabsf(sqrtf(dx * dx + dy * dy) - r), a = atan2f(dy, dx); if (a < a0) a += 2 * PI_F;
    if (a >= a0 && a <= a1) put(x, y, c, w * 0.5f + 0.5f - d);
  }
}
static void tick(float cx, float cy, float a, float r0, float r1, float w, C4 c) { aline(cx + cosf(a) * r0, cy - sinf(a) * r0, cx + cosf(a) * r1, cy - sinf(a) * r1, w, c); }
static void face_bg(int st, int x0, int y0, int n) {
  static const uint32_t FACE[4] = {0xE9DEC2, 0x17181B, 0xC2C5C7, 0xF1E9D2};
  float c = n * 0.5f;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
    float dx = x + 0.5f - c, dy = y + 0.5f - c, d = sqrtf(dx * dx + dy * dy) / c, k = 1; C4 q = rgb(FACE[st]);
    if (st == 2) { float a = atan2f(dy, dx); k = 0.86f + 0.16f * fabsf(sinf(a * 1.0f + 0.7f)) + 0.05f * (rnd01((int)(d * 60), (int)(a * 40 + 200), 91) - 0.5f); }
    else k = 0.965f + 0.05f * fbm((float)(x0 + x) / N, (float)(y0 + y) / N, 20, 4, 900 + st);
    if (d > 0.90f) k *= 1 - 0.45f * fminf(1, (d - 0.90f) * 10); /* cień obrzeża */
    q = kxp_mul(q, k); q.a = st == 2 ? 0.55f : 0.35f; PX(x0 + x, y0 + y) = q;
  }
}
static void num(int font, float sz, float x, float y, const char *s, C4 c, float bold) { text_center(font, sz, x, y + sz * 0.355f, s, c, 0, bold); }
static const uint32_t INK[4] = {0x2A1A10, 0xECE6D4, 0x14151A, 0x1C2744}, SUB[4] = {0x7A3420, 0xD8B26A, 0x5A1814, 0x9A7430}, RED[4] = {0xB02A1C, 0xD8402E, 0xB02018, 0xA82A22};
static void dial_speed(int st, int x0, int y0) {
  float c = 128, cx = x0 + c, cy = y0 + c, R = 124; C4 ink = rgb(INK[st]), sub = rgb(SUB[st]); int mx = (int)SPMAX[st], step = 5; char b[8]; face_bg(st, x0, y0, 256);
  aarc(cx, cy, R * 0.93f, 2.0f, SPA0 - SPSW, SPA0, ink); if (st == 3) aarc(cx, cy, R * 0.60f, 1.6f, -PI_F, PI_F, sub);
  for (int v = 0; v <= mx; v += 1) {
    float a = SPA0 - SPSW * v / mx; int M_ = v % 10 == 0, h = v % step == 0;
    if (!h && v % (mx > 80 ? 5 : 2) && mx <= 80) continue;
    if (!h && mx > 80 && v % 2) continue;
    tick(cx, cy, a, R * (M_ ? 0.79f : h ? 0.83f : 0.87f), R * 0.93f, M_ ? 4.2f : h ? 2.6f : 1.4f, ink);
    if (M_) { snprintf(b, sizeof b, "%d", v); num(FONT_COND, mx > 80 ? 27 : 30, cx + cosf(a) * R * 0.635f, cy - sinf(a) * R * 0.635f, b, ink, 0.05f); }
  }
  aarc(cx, cy, R * 0.905f, 4.0f, SPA0 - SPSW, SPA0 - SPSW * 0.88f, rgb(RED[st])); /* czerwony koniec skali */
  num(FONT_BOLD, 11.5f, cx, cy - R * 0.33f, "MILES", sub, 0.03f); num(FONT_BOLD, 11.5f, cx, cy - R * 0.225f, "PER HOUR", sub, 0.03f);
  for (int y = (int)(cy + 34); y < (int)(cy + 58); y++) for (int x = (int)(cx - 41); x < (int)(cx + 41); x++) { int e = y < cy + 36 || y >= cy + 56 || x < cx - 39 || x >= cx + 39; put(x, y, rgb(e ? 0x6A5C44 : 0x0C0C0E), 1); } /* okienko licznika */
}
static void dial_small(int st, int kind, int x0, int y0) { /* 0 paliwo, 1 woda, 2 olej, 3 ładowanie */
  static const char *const T[4] = {"FUEL", "WATER", "OIL", "AMPS"}, *const L_[4][3] = {{"E", "1/2", "F"}, {"100", "170", "240"}, {"0", "30", "60"}, {"30", "0", "30"}};
  float cx = x0 + 64, R = 60, cy = y0 + 64 - SMPIV * R, r = R * 0.94f; C4 ink = rgb(INK[st]), sub = rgb(SUB[st]), red = rgb(RED[st]); face_bg(st, x0, y0, 128);
  int nt = kind == 0 ? 8 : kind == 1 ? 14 : 12;
  aarc(cx, cy, r, 1.6f, SMA0 - SMSW, SMA0, ink);
  float z0 = kind == 0 ? 0 : kind == 1 ? 0.80f : 0, z1 = kind == 0 ? 0.125f : kind == 1 ? 1 : kind == 2 ? 0.16f : -1;
  if (z1 > z0) aarc(cx, cy, r - 5.0f, 6.5f, SMA0 - SMSW * z1, SMA0 - SMSW * z0, red);
  for (int i = 0; i <= nt; i++) { int M_ = i % (nt / 2) == 0, h = kind == 0 ? i % 2 == 0 : kind == 1 ? i % 7 == 0 : i % 2 == 0; tick(cx, cy, SMA0 - SMSW * i / nt, r - (M_ ? 13 : h ? 10 : 7), r, M_ ? 3.4f : 1.8f, ink); }
  for (int i = 0; i < 3; i++) { float a = SMA0 - SMSW * i / 2, rr = r - (i == 1 ? 24 : 25); num(FONT_COND, kind == 0 && i == 1 ? 15 : 17, cx + cosf(a) * rr + (i == 0 ? 3 : i == 2 ? -3 : 0), cy - sinf(a) * rr + (i == 1 ? 0 : 1), L_[kind][i], ink, 0.05f); }
  if (kind == 3) { num(FONT_BOLD, 19, cx - 30, cy + 2, "\xe2\x80\x93", red, 0.06f); num(FONT_BOLD, 19, cx + 30, cy + 2, "+", ink, 0.06f); }
  num(FONT_BOLD, 13, cx, y0 + 64 + R * 0.66f, T[kind], sub, 0.04f);
}
static void dial_clock(int st, int x0, int y0) {
  float cx = x0 + 64, cy = y0 + 64, R = 60; C4 ink = rgb(INK[st]); char b[4]; face_bg(st, x0, y0, 128);
  for (int i = 0; i < 60; i++) tick(cx, cy, i * PI_F / 30, R * (i % 5 ? 0.88f : 0.83f), R * 0.94f, i % 5 ? 0.9f : 2.4f, ink);
  for (int h = 1; h <= 12; h++) { float a = PI_F / 2 - h * PI_F / 6; snprintf(b, sizeof b, "%d", h); num(FONT_COND, 18, cx + cosf(a) * R * 0.66f, cy - sinf(a) * R * 0.66f, b, ink, 0.05f); }
}
/* tabliczki: komórki 112x28 w siatce 4 kolumn od (64, 128), marki 224x44 niżej, skale odbiorników */
enum { TB_LIGHTS, TB_CHOKE, TB_THROTTLE, TB_HEATER, TB_START, TB_OFFON, TB_WIPER, TB_DIM, TB_FARE, TB_N };
static void tab_rect(int k, float r[4]) { r[0] = 64 + (k % 4) * 112; r[1] = 128 + (k / 4) * 28; r[2] = r[0] + 110; r[3] = r[1] + 26; }
static void make_rect(int k, float r[4]) { r[0] = 64 + (k % 2) * 224; r[1] = 216 + (k / 2) * 46; r[2] = r[0] + 222; r[3] = r[1] + 44; }
static void radio_rect(int k, float r[4]) { r[0] = 64; r[1] = 360 + k * 46; r[2] = 64 + 222; r[3] = r[1] + 44; }
static void cell(const float r[4], uint32_t bg, uint32_t rim, float gl) {
  for (int y = (int)r[1]; y < (int)r[3]; y++) for (int x = (int)r[0]; x < (int)r[2]; x++) { int e = x < r[0] + 2 || x >= r[2] - 2 || y < r[1] + 2 || y >= r[3] - 2; C4 c = rgb(e ? rim : bg); c.a = gl; PX(x, y) = c; }
}
void kokpit_tex(int k) { /* 0, 1: tarcze po dwa style; 2: zegarki, cyfry, tabliczki; 3: blacha */
  if (k < 2) { for (int s = 0; s < 2; s++) { int st = k * 2 + s; dial_speed(st, s * 256, 0); for (int g = 0; g < 4; g++) dial_small(st, g, s * 256 + (g & 1) * 128, 256 + (g >> 1) * 128); } return; }
  if (k == 3) { /* blacha giloszowana: zachodzące na siebie kręgi szczotkowania */
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
      float best = -1, v = 0;
      for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        int gx = x / 64 + i, gy = y / 64 + j; float cx = gx * 64 + 32, cy = gy * 64 + 32, dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy); if (d > 45) continue;
        float o = (gy & 7) * 8 + (gx & 7); if (o < best) continue; best = o; float a = atan2f(dy, dx);
        v = 0.60f + 0.20f * powf(fabsf(cosf(a + 0.6f)), 3) + 0.07f * sinf(d * 1.7f) - (d > 42 ? 0.16f : 0) + 0.04f * (rnd01((int)(d * 1.5f), 3, 17) - 0.5f);
      }
      C4 c = kxp_mul(rgb(0xE8EAEC), v); c.a = 0.80f; PX(x, y) = c;
    }
    return;
  }
  fill(rgb(0x101012), 0.35f);
  for (int st = 0; st < 4; st++) dial_clock(st, st * 128, 0);
  for (int c = 0; c < 2; c++) for (int d = 0; d <= 10; d++) { /* bębenki licznika: białe na czarnym i dziesiąte części czarne na białym */
    char b[2] = {(char)('0' + d % 10), 0}; int x0 = c * 28, y0 = 128 + d * 32; for (int y = y0; y < y0 + 32; y++) for (int x = x0; x < x0 + 26; x++) { C4 q = rgb(c ? 0xE6E0CE : 0x0E0E10); q.a = 0.4f; if (y < N) PX(x, y) = q; }
    num(FONT_COND, 27, x0 + 13, y0 + 16, b, rgb(c ? 0x7A1A14 : 0xF0EADA), 0.05f);
  }
  static const char *const TB[TB_N] = {"LIGHTS", "CHOKE", "THROTTLE", "HEATER", "START", "OFF \xe2\x80\xa2 ON", "WIPER", "DIM", "FARE"};
  for (int i = 0; i < TB_N; i++) { float r[4]; tab_rect(i, r); cell(r, 0x141416, 0xC8B88A, 0.5f); num(FONT_BOLD, 19, (r[0] + r[2]) / 2, (r[1] + r[3]) / 2, TB[i], rgb(0xEFE6CC), 0.02f); }
  static const struct { const char *t; uint32_t bg, fg; } MK[6] = {{"Bolt", 0x3A1210, 0xE8C878}, {"Falcon", 0x14243E, 0xE8E2D0}, {"Celeste", 0x7A1A16, 0xF0E4C4}, {"Lassiter", 0x101014, 0xE0B860}, {"City Cab Co.", 0x1A1A1C, 0xE8B428}, {"Hartman", 0x1E3428, 0xE8D8B0}};
  for (int i = 0; i < 6; i++) { float r[4]; make_rect(i, r); cell(r, MK[i].bg, 0xD8C080, 0.75f); num(FONT_HAND, 40, (r[0] + r[2]) / 2, (r[1] + r[3]) / 2 + 1, MK[i].t, rgb(MK[i].fg), 0.05f); }
  for (int k2 = 0; k2 < 2; k2++) { /* skale: odbiornik i radio policyjne */
    static const char *const V[2][7] = {{"55", "60", "70", "80", "100", "120", "150"}, {"15", "16", "17", "18", "19", "20", "21"}}; float r[4]; radio_rect(k2, r); cell(r, 0xEADFC0, 0x8A6A34, 0.4f);
    for (int i = 0; i < 7; i++) { float x = r[0] + 20 + i * 30.5f; num(FONT_COND, 20, x, r[1] + 15, V[k2][i], rgb(0x3A1E10), 0.03f); aline(x, r[1] + 27, x, r[1] + 38, 2, rgb(0x3A1E10)); if (i < 6) for (int q = 1; q < 4; q++) aline(x + q * 7.6f, r[1] + 32, x + q * 7.6f, r[1] + 38, 1, rgb(0x3A1E10)); }
  }
}

/* ---------------------------------------------------------------- siatki */
static GMesh dPaint[VT_N], dRest[VT_N], dKey[VT_N][4] /* kluczyk, przewody, listwy okna w lewych i prawych drzwiach */, faces[VT_N][2], needle[2], digit[2][2][10];
static void uvrect(MB *b, V3 o, V3 u, V3 v, float hu, float hv, int layer, const float *r) { /* prostokąt twarzą ku u x v; wycinek r w pikselach */
  float a[2] = {r[0] / N, r[3] / N}, c[2] = {r[2] / N, r[3] / N}, d[2] = {r[2] / N, r[1] / N}, e[2] = {r[0] / N, r[1] / N};
  V3 p0 = v3add(o, v3add(v3mul(u, -hu), v3mul(v, -hv))), p1 = v3add(o, v3add(v3mul(u, hu), v3mul(v, -hv))), p2 = v3add(o, v3add(v3mul(u, hu), v3mul(v, hv))), p3 = v3add(o, v3add(v3mul(u, -hu), v3mul(v, hv)));
  P_.layer = layer; mb_tri(b, p0, p1, p2, a, c, d); mb_tri(b, p0, p2, p3, a, d, e);
}
static void uvdisc(MB *b, V3 o, V3 u, V3 v, float r, int layer, float cx, float cy, float R) {
  P_.layer = layer; enum { SEG = 36 };
  for (int i = 0; i < SEG; i++) {
    float a0 = i * 2 * PI_F / SEG, a1 = (i + 1) * 2 * PI_F / SEG, c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1), A[2] = {cx / N, cy / N}, B[2] = {(cx + c0 * R) / N, (cy - s0 * R) / N}, C[2] = {(cx + c1 * R) / N, (cy - s1 * R) / N};
    mb_tri(b, o, v3add(o, v3add(v3mul(u, c0 * r), v3mul(v, s0 * r))), v3add(o, v3add(v3mul(u, c1 * r), v3mul(v, s1 * r))), A, B, C);
  }
}
static V3 dash_pt(int t, float x, float y, float z) { /* punkt puszki zegarów (pochylonej do oczu) w układzie auta */
  const float *q = DESK[t]; float k = q[2], c = cosf(TILT), s = sinf(TILT); return v3(q[0] + (c * x + s * y) * k, q[1] + (-s * x + c * y) * k, CAB[t].z + z * k);
}
void kokpit_build(void) {
  V3 U = v3(0, 0, 1), V = v3(0, 1, 0), VT = v3(sinf(TILT), cosf(TILT), 0);
  for (int t = 0; t < VT_N; t++) {
    MB b; int same = t; for (int k = 0; k < t; k++) if (!strcmp(DMESH[k], DMESH[t])) { same = k; break; }
    if (same != t) { dPaint[t] = dPaint[same]; dRest[t] = dRest[same]; for (int k = 0; k < 4; k++) dKey[t][k] = dKey[same][k]; }
    else {
      mb_init(&b); car_part(DMESH[t], 1, 0xFFFFFFFF, 1, &b); dPaint[t] = gm_upload(&b); mb_reset(&b); car_part(DMESH[t], 2, 0, 1, &b); dRest[t] = gm_upload(&b);
      for (int k = 0; k < 4; k++) { mb_reset(&b); car_part(DMESH[t], 2, 0, 2u << k, &b); dKey[t][k] = gm_upload(&b); } mb_free(&b);
    }
    int st = STYLE[t], L = L_DIAL + st / 2, ox = (st & 1) * 256; const float *K = KOK[t]; float k = K[2], xf = K[0], bl = K[1], r[4];
    for (int lit = 0; lit < 2; lit++) {
      mb_init(&b); mb_paint(lit ? 0xFFFFE6BC : 0xFFFFFFFF, L); if (lit) { P_.emis = st == 1 ? 0.16f : 0.050f; /* jasna tarcza oddaje więcej światła żarówki */ P_.flags = VF_NIGHT; }
      uvdisc(&b, dash_pt(t, DIALX, GAU[0][1], GAU[0][0]), U, VT, GAU[0][2] * 0.97f * k, L, ox + 128, 128, 124 * 0.97f);
      for (int g = 0; g < 4; g++) uvdisc(&b, dash_pt(t, DIALX, GAU[g + 1][1], GAU[g + 1][0]), U, VT, GAU[g + 1][2] * 0.97f * k, L, ox + (g & 1) * 128 + 64, 256 + (g >> 1) * 128 + 64, 60 * 0.97f);
      uvdisc(&b, v3(xf - 0.0093f * k, bl - 0.0455f * k, 0), U, V, 0.0213f * k, L_DIAL + 2, st * 128 + 64, 64, 60);
      P_.emis = lit ? 0.06f : 0;
      static const struct { float z, y, w; int id; } TBL[] = {{-0.0555f, -0.1010f, 0.0088f, TB_LIGHTS}, {-0.0190f, -0.1010f, 0.0088f, TB_CHOKE}, {0.0190f, -0.1010f, 0.0088f, TB_THROTTLE}, {0.0555f, -0.1010f, 0.0088f, TB_HEATER}, {0.0500f, -0.0270f, 0.0088f, TB_START}, {-0.0500f, -0.0270f, 0.0100f, TB_OFFON}};
      for (unsigned i = 0; i < sizeof TBL / sizeof TBL[0]; i++) { tab_rect(TBL[i].id, r); uvrect(&b, v3(xf - 0.0046f * k, bl + TBL[i].y * k, TBL[i].z * k), U, V, TBL[i].w * k, TBL[i].w * k * 26 / 110, L_DIAL + 2, r); }
      make_rect(MAKE[t], r); uvrect(&b, v3(xf - 0.0038f * k, bl - 0.0520f * k, 0.200f * k), U, V, 0.0290f * k, 0.0290f * k * 44 / 222, L_DIAL + 2, r); /* emblemat na schowku */
      if (t == VT_COUPE || t == VT_LIMO || t == VT_AERO || t == VT_PHAETON) { radio_rect(0, r); uvrect(&b, v3(xf - 0.01315f, bl - 0.1355f, 0.0265f), U, V, 0.0205f, 0.0055f, L_DIAL + 2, r); }
      if (t == VT_POLICE) { radio_rect(1, r); uvrect(&b, v3(xf - 0.0277f, bl - 0.1320f, 0.0430f), U, V, 0.0188f, 0.0062f, L_DIAL + 2, r); }
      if (t == VT_TAXI) { tab_rect(TB_FARE, r); uvrect(&b, v3(xf + 0.0077f, bl + 0.0225f, 0.135f), U, V, 0.0110f, 0.0026f, L_DIAL + 2, r); }
      faces[t][lit] = gm_upload(&b); mb_free(&b);
    }
  }
  for (int lit = 0; lit < 2; lit++) {
    MB b; mb_init(&b); mb_paint(0xFFFFFFFF, L_CARPAINT); if (lit) { P_.emis = 0.10f; P_.flags = VF_NIGHT; } /* wskazówka: długość 1 wzdłuż +z, zwężana ku końcowi */
    { V3 q[8] = {v3(-0.0006f, -0.050f, -0.24f), v3(-0.0006f, 0.050f, -0.24f), v3(-0.0006f, 0.032f, 0.10f), v3(-0.0006f, -0.032f, 0.10f), v3(-0.0006f, -0.012f, 0.86f), v3(-0.0006f, 0.012f, 0.86f)}; mb_quad(&b, q[3], q[2], q[1], q[0], 0, 0, 1, 1); mb_quad(&b, q[4], q[5], q[2], q[3], 0, 0, 1, 1); }
    mb_paint(0xFF1C1816, L_CARPAINT); mb_cyl_x(&b, v3(-0.0010f, 0, 0), 0.105f, 0.0022f, 16, 1); needle[lit] = gm_upload(&b);
    for (int c = 0; c < 2; c++) for (int d = 0; d < 10; d++) { mb_reset(&b); mb_paint(lit ? 0xFFFFE6BC : 0xFFFFFFFF, L_DIAL + 2); if (lit) { P_.emis = 0.16f; P_.flags = VF_NIGHT; } float r[4] = {c * 28 + 1, 128 + 3 + d * 32, c * 28 + 25, 128 + 29 + d * 32}; uvrect(&b, v3(0, 0, 0), U, V, 0.5f, 0.5f, L_DIAL + 2, r); digit[c][lit][d] = gm_upload(&b); }
    mb_free(&b);
  }
}

/* ---------------------------------------------------------------- co pokazują zegary */
static float show[5], batt = 1; static int showCar = -1;
static float wob(float f, float p) { return sinf(g_time * f + p) * 0.6f + sinf(g_time * f * 1.73f + p * 2.1f) * 0.4f; }
static void gauges_tick(Car *c, float dt) {
  KxVehicle *v = kxv(c->veh); if (!v) return;
  float hurt = CLAMP((62 - c->hp) / 62, 0, 1), mph = fabsf(c->speed) * 1.9f * 2.237f, rpm = v->eng * 9.549f, lamps = g_nightK > 0.45f ? 1 : 0; int run = v->on == 2, crank = v->on == 1;
  /* woda: grzeje się po rozruchu, chłodnica z dziurą nie nadąża; po zgaszeniu stygnie powoli */
  float T = run ? 178 + v->load * 9 + (c->hp < 70 ? (70 - c->hp) * 1.20f : 0) : 62; c->heat += (T - c->heat) * (1 - expf(-dt / (run ? (T > c->heat && c->heat > 150 ? 9 : 24) : 260)));
  /* olej: rośnie z obrotami, w rozbitym silniku spada i drży */
  float oil = run ? CLAMP(9 + rpm / 3000 * 40, 0, 54) * (1 - 0.82f * hurt) + hurt * 7 * wob(17, 1) : crank ? 5 : 0;
  /* ładowanie: rozrusznik ciągnie do oporu, potem prądnica oddaje swoje; światła odejmują */
  float amp = crank ? -25 + 4 * wob(21, 0) : (run ? CLAMP((rpm - 560) / 75, -2, 15) * (hurt > 0.55f && wob(1.9f, 4) > 0.1f ? 0.1f : 1) + (1 - batt) * 14 : 0) - (run || lamps ? lamps * 5 : 0) + (run ? hurt * 5 * wob(13, 2) : 0);
  batt = CLAMP(batt + dt * (crank ? -0.12f : run ? 0.035f : 0), 0, 1);
  float slosh = 0.012f * CLAMP(fabsf(v->steer) * c->speed * 0.2f, 0, 1) * wob(3.1f, 0);
  float want[5] = {mph / SPMAX[STYLE[c->type]] + (mph > 1 ? 0.0035f * wob(9, 0) : 0), run || crank ? CLAMP(c->fuel / 100 + slosh, 0, 1) : 0, run || crank ? (c->heat - 100) / 140 : 0, oil / 60, 0.5f + amp / 60};
  static const float RATE[5] = {14, 1.6f, 2.5f, 6, 10};
  int i = (int)(c - cars); if (showCar != i) { showCar = i; for (int k = 0; k < 5; k++) show[k] = want[k]; if (run && c->heat < 150) c->heat = 176; r_mirror_lost(); }
  for (int k = 0; k < 5; k++) show[k] += (CLAMP(want[k], k == 4 ? 0 : -0.02f, 1.03f) - show[k]) * (1 - expf(-dt * RATE[k]));
}
/* odczyt dla testów: prędkość, paliwo, woda [F], olej [lb], ładowanie [A] */
void kokpit_read(float o[5]) { o[0] = show[0] * SPMAX[drive >= 0 ? STYLE[cars[drive].type] : 0]; o[1] = show[1] * 100; o[2] = 100 + show[2] * 140; o[3] = show[3] * 60; o[4] = (show[4] - 0.5f) * 60; }

static void hand(const M4 *body, V3 p, float a, float len, float w, uint32_t tint, int lit, float tilt) { /* kąt a: 0 w prawo, rośnie w górę */
  M4 m = m4_mul(*body, m4_mul(m4_translate(p.x, p.y, p.z), m4_mul(m4_rotz(-tilt), m4_mul(m4_rotx(-a), m4_scale(1, len * w, len))))); r_draw(&needle[lit], &m, tint);
}
static void digits(const M4 *body, V3 p, float w, float h, float tilt, double val, int n, int dec, int lit) {
  long q = (long)(val * (dec ? 10 : 1) + 1e-6);
  for (int k = 0; k < n; k++) { int d = (int)(q % 10); q /= 10; float z = ((n - 1) * 0.5f - k) * w; 
    M4 m = m4_mul(*body, m4_mul(m4_translate(p.x, p.y, p.z + z), m4_mul(m4_rotz(-tilt), m4_scale(1, h, w * 0.94f)))); r_draw(&digit[dec && k == 0][lit][d], &m, 0); }
}
static RMirror mir; static int mirSet;
void kokpit_draw(const Car *c, int i, const M4 *body, float d2) {
  int t = c->type, own = i == drive; if (c->burnt || d2 > (own ? 5 * 5 : 2.6f * 2.6f)) return;
  Car *cw = &cars[i]; int lit = c->eng > 0 || c->ai; if (own) { static float lastT; float dt = CLAMP(g_time - lastT, 0, 0.1f); lastT = g_time; gauges_tick(cw, dt); }
  r_draw(&dPaint[t], body, car_tint(c)); r_draw(&dRest[t], body, 0); r_draw(&faces[t][lit], body, 0);
  for (int s = 0; s < 2; s++) if (c->open[s ? DR_R : DR_L] < 0.01f && !(c->gone >> (s ? CP_DOORR : CP_DOORL) & 1)) r_draw(&dKey[t][2 + s], body, 0);
  if (!own) return;
  if (c->keys || c->own == 1) r_draw(&dKey[t][0], body, 0); else if (c->eng > 0) r_draw(&dKey[t][1], body, 0);
  static const uint32_t ND[4] = {0xFFB4281A, 0xFFF4EEDC, 0xFFB81E14, 0xFF20304E}; int st = STYLE[t]; float k = DESK[t][2];
  hand(body, dash_pt(t, DIALX - 0.0022f, GAU[0][1], GAU[0][0]), SPA0 - SPSW * show[0], GAU[0][2] * k, 0.80f, ND[st], lit, TILT);
  for (int g = 1; g < 5; g++) hand(body, dash_pt(t, DIALX - 0.0018f, GAU[g][1] + SMPIV * GAU[g][2], GAU[g][0]), SMA0 - SMSW * show[g], GAU[g][2] * 1.02f * k, 1.15f, ND[st], lit, TILT);
  const float *K = KOK[t]; float hr = H.clock / 60.0f; V3 cp = v3(K[0] - 0.0102f * k, K[1] - 0.0455f * k, 0);
  hand(body, cp, PI_F / 2 - fmodf(hr, 12) * PI_F / 6, 0.0118f * k, 1.7f, st == 1 ? 0xFFF4EEDC : 0xFF1A1614, lit, 0); hand(body, v3(cp.x - 0.0006f, cp.y, cp.z), PI_F / 2 - fmodf(hr, 1) * 2 * PI_F, 0.0186f * k, 0.95f, st == 1 ? 0xFFF4EEDC : 0xFF1A1614, lit, 0);
  double odo = 3140 + (t * 7919 + c->col * 10477 + i * 331) % 34000 + (double)c->trip; digits(body, dash_pt(t, DIALX - 0.0004f, GAU[0][1] - 0.0300f * 46 / 124, 0), 0.0300f * 15.2f / 124 * k, 0.0300f * 19 / 124 * k, TILT, fmod(odo, 10000), 5, 1, lit);
  if (t == VT_TAXI) digits(body, v3(K[0] + 0.0066f, K[1] + 0.0420f, 0.135f), 0.0108f, 0.0150f, 0, 35 + 5 * (int)(c->trip * 6), 3, 0, lit);
  if (mirSet) { RMirror q = mir; q.c = v3add(q.c, v3mul(v3cross(q.u, q.v), 0.0003f)); r_mirror_draw(&q); }
}
/* lusterko auta gracza w układzie świata; 0 = nie widać go z tej kamery */
int kokpit_mirror(const RCam *cam, RMirror *m) {
  mirSet = 0; if (drive < 0 || cars[drive].burnt) return 0;
  const Car *c = &cars[drive]; M4 body, pre; if (car_mats(c, &body, &pre)) return 0; const float *q = LUSTRO[c->type];
  V3 n = v3norm(m4_dir(body, v3(q[5], q[6], q[7]))), y = m4_dir(body, v3(0, 1, 0)); mir.c = m4_point(body, v3(q[0], q[1], q[2])); mir.u = v3norm(v3cross(v3mul(n, -1), y)); mir.v = v3cross(n, mir.u); mir.hw = q[3]; mir.hh = q[4]; mir.r = 0.0115f; mir.range = 95; mirSet = 1; *m = mir;
  V3 d = v3sub(mir.c, cam->pos), f = v3(sinf(cam->yaw) * cosf(cam->pitch), sinf(cam->pitch), cosf(cam->yaw) * cosf(cam->pitch)); float l = v3len(d);
  return l < 0.9f && v3dot(d, f) > 0.35f * l;
}
