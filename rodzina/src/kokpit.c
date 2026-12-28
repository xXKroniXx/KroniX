/* Kokpit z bliska: szczegółowa deska (D_* z auta.bin, tools/props/kokpit.py), tarcze zegarów rysowane czcionkami, żywe wskazówki, licznik mil, zegarek i lusterko.
 * Stan auta czyta się tu jak w prawdziwym wozie: temperatura wody, ciśnienie oleju, ładowanie, paliwo; żadnych napisów na ekranie. */
#define KXP_SHORT_NAMES
#include "kx_proc.h"
#include "kx_prof.h"
#include "auta_int.h"
#include "auta_dane.h"

static const float LUSTRO[VT_N][8] = LUSTRO_DATA;
static const char *const DMESH[VT_N] = DMESH_DATA;
/* Każda klasa auta ma własne zegary, konsolę i drobiazgi: rodzaje i miejsca zapisuje generator modeli (tools/props/wnetrza.py, kokpit.py), tu tylko się je rysuje. */
enum { ZG_MPH, ZG_FUEL, ZG_WATER, ZG_OIL, ZG_AMPS, ZG_RPM, ZG_FAN /* prędkość na półkolistej tarczy */, ZG_CLOCK };
typedef struct { int k; float x, y, z, r, tilt; } KZeg;
typedef struct { int id; float x, y, z, w, rot; } KNap;
typedef struct { int dial, wheel; uint32_t rim; } KStyl;
static const KZeg ZEG[VT_N][KZEG_N] = ZEGARY_DATA;
static const KNap NAP[VT_N][KNAP_N] = NAPISY_DATA;
static const KStyl STYL[VT_N] = WYSTROJ_DATA; /* tarcze: 0 kremowe, 1 czarne, 2 srebrne, 3 kość słoniowa ze złotem */
static const char *const WHEELS[] = {KIEROWNICE};
const char *kokpit_wheel(int type, uint32_t *rim) { *rim = STYL[type].rim; return WHEELS[STYL[type].wheel]; }
static const float SPMAX[4] = {80, 80, 100, 100};
#define RPMMAX 5000.0f
#define SPA0 3.927f
#define SPSW 4.712f
#define SMA0 2.618f /* małe zegary: łuk od 150 do 30 stopni wokół osi leżącej 0.30 promienia niżej */
#define SMSW 2.094f
#define SMPIV -0.30f
#define FNA0 3.010f /* wachlarz: od lewej do prawej nad osią */
#define FNSW 2.878f

/* ---------------------------------------------------------------- tarcze: warstwy L_DIAL .. L_DIAL + 4 */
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
enum { TB_LIGHTS, TB_CHOKE, TB_THROTTLE, TB_HEATER, TB_START, TB_OFFON, TB_WIPER, TB_DIM, TB_FARE, TB_SIREN, TB_MAGNETO, TB_PUMP, TB_N }; /* kolejność jak w wnetrza.py */
static void dial_rpm(int st, int x0, int y0) { /* obrotomierz w setkach */
  float c = 128, cx = x0 + c, cy = y0 + c, R = 124; C4 ink = rgb(INK[st]), sub = rgb(SUB[st]); face_bg(st, x0, y0, 256); aarc(cx, cy, R * 0.93f, 2.0f, SPA0 - SPSW, SPA0, ink);
  for (int v = 0; v <= 50; v++) { float a = SPA0 - SPSW * v / 50; int M_ = v % 10 == 0, h = v % 5 == 0; tick(cx, cy, a, R * (M_ ? 0.76f : h ? 0.82f : 0.87f), R * 0.93f, M_ ? 4.6f : h ? 2.8f : 1.4f, ink); if (M_) { char b[8]; snprintf(b, sizeof b, "%d", v); num(FONT_COND, 36, cx + cosf(a) * R * 0.60f, cy - sinf(a) * R * 0.60f, b, ink, 0.06f); } }
  aarc(cx, cy, R * 0.895f, 7.0f, SPA0 - SPSW, SPA0 - SPSW * 0.80f, rgb(RED[st])); num(FONT_BOLD, 13, cx, cy + R * 0.36f, "REV. PER MIN.", sub, 0.03f); num(FONT_BOLD, 13, cx, cy + R * 0.48f, "x 100", sub, 0.03f);
}
#define FNR 206.0f
#define FNY 226
static void dial_fan(int st, int y0) { /* półkolista tarcza prędkości: oś w (256, y0 + FNY), promień skali FNR */
  static const uint32_t FACE[4] = {0xE9DEC2, 0x17181B, 0xBCC4CC, 0xF1E9D2}; float cx = 256, cy = (float)(y0 + FNY); C4 ink = rgb(INK[st]), sub = rgb(SUB[st]); int mx = (int)SPMAX[st];
  for (int y = 0; y < 256; y++) for (int x = 0; x < N; x++) { float dx = x + 0.5f - cx, dy = cy - y0 - y - 0.5f, d = sqrtf(dx * dx + dy * dy) / FNR, k = st == 2 ? 0.90f + 0.10f * fabsf(sinf(atan2f(dy, dx) * 9)) : 0.965f + 0.05f * fbm((float)x / N, (float)(y0 + y) / N, 20, 4, 931); if (d > 0.93f) k *= 1 - 0.4f * fminf(1, (d - 0.93f) * 9); if (d < 0.30f) k *= 0.90f; C4 q = kxp_mul(rgb(FACE[st]), k); q.a = st == 2 ? 0.55f : 0.35f; PX(x, y0 + y) = q; }
  aarc(cx, cy, FNR * 0.95f, 2.4f, FNA0 - FNSW, FNA0, ink); aarc(cx, cy, FNR * 0.62f, 1.8f, FNA0 - FNSW, FNA0, sub); aarc(cx, cy, FNR * 0.58f, 1.0f, FNA0 - FNSW, FNA0, sub);
  for (int v = 0; v <= mx; v += 2) { float a = FNA0 - FNSW * v / mx; int M_ = v % 10 == 0; tick(cx, cy, a, FNR * (M_ ? 0.84f : 0.90f), FNR * 0.95f, M_ ? 4.6f : 2.0f, ink); if (M_) { char b[8]; snprintf(b, sizeof b, "%d", v); num(FONT_COND, 28, cx + cosf(a) * FNR * 0.735f, cy - sinf(a) * FNR * 0.735f, b, ink, 0.05f); } }
  aarc(cx, cy, FNR * 0.925f, 5.0f, FNA0 - FNSW, FNA0 - FNSW * 0.88f, rgb(RED[st])); num(FONT_BOLD, 14, cx, cy - FNR * 0.46f, "MILES PER HOUR", sub, 0.03f);
  for (int y = (int)(cy - FNR * 0.37f); y < (int)(cy - FNR * 0.37f + 26); y++) for (int x = (int)(cx - 46); x < (int)(cx + 46); x++) { int e = y < cy - FNR * 0.37f + 2 || y >= cy - FNR * 0.37f + 24 || x < cx - 44 || x >= cx + 44; put(x, y, rgb(e ? 0x6A5C44 : 0x0C0C0E), 1); }
}
static void blob(float cx, float cy, float rx, float ry, C4 c) { for (int y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++) for (int x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) { float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry; put(x, y, c, (1 - sqrtf(dx * dx + dy * dy)) * fminf(rx, ry) + 0.5f); } }
static void cell(const float r[4], uint32_t bg, uint32_t rim, float gl);
static void portrait(float x0, float y0, float x1, float y1, uint32_t bg, int hat) { /* zdjęcie w sepii: popiersie na jaśniejszym tle */
  float w = x1 - x0, h = y1 - y0, cx = (x0 + x1) / 2; cell((float[4]){x0, y0, x1, y1}, bg, 0xE8DCC0, 0.45f);
  for (int y = (int)y0 + 2; y < (int)y1 - 2; y++) for (int x = (int)x0 + 2; x < (int)x1 - 2; x++) { float t = (y - y0) / h, d = fabsf(x - cx) / w; if (t > 0.66f && d < 0.18f + 0.30f * sqrtf((t - 0.66f) / 0.34f)) put(x, y, rgb(d < 0.05f ? 0xD8C8A4 : 0x2E2218), 1); }
  blob(cx, y0 + h * 0.60f, w * 0.10f, h * 0.10f, rgb(0xA88A66)); blob(cx, y0 + h * 0.43f, w * 0.17f, h * 0.18f, rgb(0xC8A880)); blob(cx + w * 0.05f, y0 + h * 0.45f, w * 0.10f, h * 0.15f, rgb(0xB4946C));
  for (int s = -1; s <= 1; s += 2) blob(cx + s * w * 0.07f, y0 + h * 0.41f, w * 0.025f, h * 0.018f, rgb(0x2A1E14)); aline(cx - w * 0.05f, y0 + h * 0.53f, cx + w * 0.05f, y0 + h * 0.53f, 1.2f, rgb(0x6A3A2A));
  if (hat) { blob(cx, y0 + h * 0.27f, w * 0.27f, h * 0.045f, rgb(0x241A12)); blob(cx, y0 + h * 0.20f, w * 0.17f, h * 0.10f, rgb(0x2E2218)); } else { blob(cx, y0 + h * 0.29f, w * 0.19f, h * 0.09f, rgb(0x2E1E12)); for (int s = -1; s <= 1; s += 2) blob(cx + s * w * 0.17f, y0 + h * 0.42f, w * 0.055f, h * 0.15f, rgb(0x2E1E12)); }
}
static const float PAPER[6][4] = {{0, 256, 150, 461}, {152, 256, 312, 464}, {314, 399, 409, 511}, {314, 256, 504, 397}, {416, 399, 496, 511}, {0, 464, 48, 511}}; /* licencja, list przewozowy, zdjęcie, mapa, list gończy, obrazek */
static void papers(void) {
  const float *q = PAPER[0]; cell(q, 0xE6DABA, 0x3A3A3E, 0.3f); num(FONT_BOLD, 15, 75, 272, "CITY OF CHICAGO", rgb(0x1A2A4A), 0.04f); num(FONT_COND, 17, 75, 292, "PUBLIC CHAUFFEUR", rgb(0x7A1A14), 0.04f); portrait(38, 304, 112, 396, 0x9A8260, 1); num(FONT_COND, 24, 75, 412, "No. 4417", rgb(0x1A1A1C), 0.05f); num(FONT_HAND, 21, 75, 434, "expires 1934", rgb(0x24345A), 0.03f); num(FONT_BOLD, 9, 75, 452, "TO BE DISPLAYED IN CAB", rgb(0x3A3A3E), 0.02f);
  q = PAPER[1]; cell(q, 0xE9E1CB, 0xB8AC90, 0.25f); num(FONT_BOLD, 17, 232, 274, "DELIVERY NOTE", rgb(0x26262A), 0.04f); aline(162, 286, 302, 286, 1.5f, rgb(0x26262A)); static const char *const D[6] = {"12 cases oranges", "4 barrels pickles", "2 crates soap", "8 sacks flour", "1 piano (!)", "sign here"}; for (int i = 0; i < 6; i++) { num(FONT_HAND, 19, 232, 304 + i * 25.0f, D[i], rgb(i == 4 ? 0x8A1A14 : 0x24345A), 0.03f); aline(162, 315 + i * 25.0f, 302, 315 + i * 25.0f, 0.8f, rgb(0x9A9482)); }
  q = PAPER[2]; cell(q, 0xEDE4CC, 0xF4EEDC, 0.45f); portrait(320, 405, 403, 500, 0xA08A68, 0);
  q = PAPER[3]; cell(q, 0xE4D8B4, 0xB8A880, 0.25f); for (int y = 258; y < 395; y++) for (int x = 440; x < 502; x++) if (x > 452 + 14 * sinf(y * 0.045f) + (y - 258) * 0.16f) put(x, y, rgb(0x9AB8C4), 1); for (int i = 0; i < 9; i++) aline(320, 268 + i * 15.0f, 450 + i * 2.0f, 268 + i * 15.0f, i % 3 ? 1.0f : 2.2f, rgb(i % 3 ? 0xA08C68 : 0x8A4A30)); for (int i = 0; i < 8; i++) aline(326 + i * 17.0f, 260, 326 + i * 17.0f, 394, i % 3 ? 1.0f : 2.2f, rgb(i % 3 ? 0xA08C68 : 0x8A4A30)); aline(318, 384, 392, 312, 4, rgb(0x7AA0B4)); aline(392, 312, 454, 308, 4, rgb(0x7AA0B4)); aline(322, 262, 446, 392, 1.6f, rgb(0x5A5A5E)); cell((float[4]){322, 262, 404, 284}, 0xE4D8B4, 0x3A2A1A, 0.25f); num(FONT_BOLD, 14, 363, 273, "CHICAGO", rgb(0x3A2A1A), 0.05f);
  q = PAPER[4]; cell(q, 0xE2D4B0, 0x8A7A5A, 0.25f); num(FONT_BOLD, 16, 456, 411, "WANTED", rgb(0x1A1210), 0.06f); portrait(434, 420, 478, 476, 0x9A8260, 1); num(FONT_COND, 14, 456, 485, "REWARD", rgb(0x1A1210), 0.04f); num(FONT_BOLD, 15, 456, 500, "$500", rgb(0x8A1A14), 0.05f);
}
static void tab_rect(int k, float r[4]) { r[0] = 64 + (k % 4) * 112; r[1] = 128 + (k / 4) * 28; r[2] = r[0] + 110; r[3] = r[1] + 26; }
static void make_rect(int k, float r[4]) { r[0] = 64 + (k % 2) * 224; r[1] = 216 + (k / 2) * 46; r[2] = r[0] + 222; r[3] = r[1] + 44; }
static void radio_rect(int k, float r[4]) { r[0] = 64; r[1] = 360 + k * 46; r[2] = 64 + 222; r[3] = r[1] + 44; }
static void cell(const float r[4], uint32_t bg, uint32_t rim, float gl) {
  for (int y = (int)r[1]; y < (int)r[3]; y++) for (int x = (int)r[0]; x < (int)r[2]; x++) { int e = x < r[0] + 2 || x >= r[2] - 2 || y < r[1] + 2 || y >= r[3] - 2; C4 c = rgb(e ? rim : bg); c.a = gl; PX(x, y) = c; }
}
void kokpit_tex(int k) { /* 0, 1: tarcze po dwa style; 2: zegarki, cyfry, tabliczki; 3: wachlarze; 4: obrotomierze i papiery; 5: blacha */
  if (k == 3) { dial_fan(2, 0); dial_fan(3, 256); return; }
  if (k == 4) { fill(rgb(0x101012), 0.35f); dial_rpm(1, 0, 0); dial_rpm(2, 256, 0); papers(); return; }
  if (k < 2) { for (int s = 0; s < 2; s++) { int st = k * 2 + s; dial_speed(st, s * 256, 0); for (int g = 0; g < 4; g++) dial_small(st, g, s * 256 + (g & 1) * 128, 256 + (g >> 1) * 128); } return; }
  if (k == 5) { /* blacha giloszowana: zachodzące na siebie kręgi szczotkowania */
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
  static const char *const TB[TB_N] = {"LIGHTS", "CHOKE", "THROTTLE", "HEATER", "START", "OFF \xe2\x80\xa2 ON", "WIPER", "DIM", "FARE", "SIREN", "MAGNETO", "PUMP"};
  for (int i = 0; i < TB_N; i++) { float r[4]; tab_rect(i, r); cell(r, 0x141416, 0xC8B88A, 0.5f); num(FONT_BOLD, 19, (r[0] + r[2]) / 2, (r[1] + r[3]) / 2, TB[i], rgb(0xEFE6CC), 0.02f); }
  static const struct { const char *t; uint32_t bg, fg; } MK[6] = {{"Bolt", 0x3A1210, 0xE8C878}, {"Falcon", 0x14243E, 0xE8E2D0}, {"Celeste", 0x7A1A16, 0xF0E4C4}, {"Lassiter", 0x101014, 0xE0B860}, {"City Cab Co.", 0x1A1A1C, 0xE8B428}, {"Hartman", 0x1E3428, 0xE8D8B0}};
  for (int i = 0; i < 6; i++) { float r[4]; make_rect(i, r); cell(r, MK[i].bg, 0xD8C080, 0.75f); num(FONT_HAND, 40, (r[0] + r[2]) / 2, (r[1] + r[3]) / 2 + 1, MK[i].t, rgb(MK[i].fg), 0.05f); }
  for (int k2 = 0; k2 < 2; k2++) { /* skale: odbiornik i radio policyjne */
    static const char *const V[2][7] = {{"55", "60", "70", "80", "100", "120", "150"}, {"15", "16", "17", "18", "19", "20", "21"}}; float r[4]; radio_rect(k2, r); cell(r, 0xEADFC0, 0x8A6A34, 0.4f);
    for (int i = 0; i < 7; i++) { float x = r[0] + 20 + i * 30.5f; num(FONT_COND, 20, x, r[1] + 15, V[k2][i], rgb(0x3A1E10), 0.03f); aline(x, r[1] + 27, x, r[1] + 38, 2, rgb(0x3A1E10)); if (i < 6) for (int q = 1; q < 4; q++) aline(x + q * 7.6f, r[1] + 32, x + q * 7.6f, r[1] + 38, 1, rgb(0x3A1E10)); }
  }
}

/* ---------------------------------------------------------------- siatki */
static GMesh dPaint[VT_N], dRest[VT_N], dKey[VT_N][4] /* kluczyk, przewody, lakierowane obicia lewych i prawych drzwi */, dDoor[VT_N][2] /* reszta obić drzwi z listwami okien */, faces[VT_N][2], needle[2], digit[2][2][10];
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
static V3 zeg_up(const KZeg *g) { return v3(sinf(g->tilt), cosf(g->tilt), 0); }
static V3 zeg_pt(const KZeg *g, float up, float fwd) { return v3(g->x + sinf(g->tilt) * up - cosf(g->tilt) * fwd, g->y + cosf(g->tilt) * up + sinf(g->tilt) * fwd, g->z); } /* punkt tarczy: up w górę po tarczy, fwd ku kierowcy */
static void paper_rect(int id, float r[4], int *L) { /* wycinek napisu: tabliczki, marki, skale odbiorników, papiery */
  *L = L_DIAL + 2; if (id >= 140) { memcpy(r, PAPER[id - 140], 4 * sizeof *r); *L = L_DIAL + 4; } else if (id >= 120) radio_rect(id - 120, r); else if (id >= 100) make_rect(id - 100, r); else tab_rect(id, r);
}
static void zeg_face(MB *b, const KZeg *g, int st) {
  V3 U = v3(0, 0, 1), V = zeg_up(g), o = zeg_pt(g, 0, 0); float r = g->r * 0.97f; int ox = (st & 1) * 256, L = L_DIAL + st / 2;
  if (g->k == ZG_MPH) uvdisc(b, o, U, V, r, L, ox + 128.0f, 128, 124 * 0.97f);
  else if (g->k >= ZG_FUEL && g->k <= ZG_AMPS) { int q = g->k - ZG_FUEL; uvdisc(b, o, U, V, r, L, ox + (q & 1) * 128 + 64.0f, 256 + (q >> 1) * 128 + 64.0f, 60 * 0.97f); }
  else if (g->k == ZG_RPM) uvdisc(b, o, U, V, r, L_DIAL + 4, st == 1 ? 128 : 384, 128, 124 * 0.97f);
  else if (g->k == ZG_CLOCK) uvdisc(b, o, U, V, g->r, L_DIAL + 2, st * 128 + 64.0f, 64, 60);
  else { /* wachlarz: kopuła z prostą podstawą */
    P_.layer = L_DIAL + 3; float y0 = (st == 3 ? 256 : 0) + (float)FNY, k = FNR / g->r; enum { SEG = 40 }; float z[SEG + 4], y[SEG + 4]; int n = 0;
    for (int i = 0; i <= SEG; i++) { float a = PI_F * i / SEG; z[n] = 1.03f * g->r * cosf(a); y[n++] = 1.01f * g->r * sinf(a); } z[n] = -1.03f * g->r; y[n++] = -0.10f * g->r; z[n] = 1.03f * g->r; y[n++] = -0.10f * g->r;
    V3 c = v3add(o, v3mul(V, 0.35f * g->r)); float A[2] = {256.0f / N, (y0 - 0.35f * FNR) / N};
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; float B[2] = {(256 + z[i] * k) / N, (y0 - y[i] * k) / N}, C[2] = {(256 + z[j] * k) / N, (y0 - y[j] * k) / N}; mb_tri(b, c, v3add(o, v3add(v3mul(U, z[i]), v3mul(V, y[i]))), v3add(o, v3add(v3mul(U, z[j]), v3mul(V, y[j]))), A, B, C); }
  }
}
void kokpit_build(void) {
  V3 U = v3(0, 0, 1), V = v3(0, 1, 0);
  for (int t = 0; t < VT_N; t++) {
    MB b; int same = t; for (int k = 0; k < t; k++) if (!strcmp(DMESH[k], DMESH[t])) { same = k; break; }
    if (same != t) { dPaint[t] = dPaint[same]; dRest[t] = dRest[same]; for (int k = 0; k < 4; k++) dKey[t][k] = dKey[same][k]; }
    else {
      mb_init(&b); car_part(DMESH[t], 1, 0xFFFFFFFF, 1, &b); dPaint[t] = gm_upload(&b); mb_reset(&b); car_part(DMESH[t], 2, 0, 1, &b); dRest[t] = gm_upload(&b);
      for (int k = 0; k < 4; k++) { mb_reset(&b); car_part(DMESH[t], k < 2 ? 2 : 1, 0xFFFFFFFF, 2u << k, &b); dKey[t][k] = gm_upload(&b); if (k >= 2) { mb_reset(&b); car_part(DMESH[t], 2, 0, 2u << k, &b); dDoor[t][k - 2] = gm_upload(&b); } } mb_free(&b);
    }
    if (same != t) { dDoor[t][0] = dDoor[same][0]; dDoor[t][1] = dDoor[same][1]; }
    int st = STYL[t].dial;
    for (int lit = 0; lit < 2; lit++) {
      mb_init(&b); mb_paint(lit ? 0xFFFFE6BC : 0xFFFFFFFF, L_DIAL); if (lit) { P_.emis = st == 1 ? 0.16f : 0.050f; /* jasna tarcza oddaje więcej światła żarówki */ P_.flags = VF_NIGHT; }
      for (int g = 0; g < KZEG_N && ZEG[t][g].k >= 0; g++) zeg_face(&b, &ZEG[t][g], st);
      for (int i = 0; i < KNAP_N && NAP[t][i].id >= 0; i++) {
        const KNap *q = &NAP[t][i]; if (q->id >= 160) continue;
        float r[4], s = sinf(q->rot), c = cosf(q->rot); int L; paper_rect(q->id, r, &L); P_.emis = lit ? (q->id >= 140 ? 0.02f : 0.06f) : 0; uvrect(&b, v3(q->x, q->y, q->z), v3add(v3mul(U, c), v3mul(V, s)), v3add(v3mul(V, c), v3mul(U, -s)), q->w, q->w * (r[3] - r[1]) / (r[2] - r[0]), L, r);
      }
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
static float show[6], batt = 1; static int showCar = -1;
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
  float want[6] = {mph / SPMAX[STYL[c->type].dial] + (mph > 1 ? 0.0035f * wob(9, 0) : 0), run || crank ? CLAMP(c->fuel / 100 + slosh, 0, 1) : 0, run || crank ? (c->heat - 100) / 140 : 0, oil / 60, 0.5f + amp / 60, (run ? rpm + 14 * wob(23, 1) : crank ? 160 + 40 * wob(19, 0) : 0) / RPMMAX};
  static const float RATE[6] = {14, 1.6f, 2.5f, 6, 10, 16};
  int i = (int)(c - cars); if (showCar != i) { showCar = i; for (int k = 0; k < 6; k++) show[k] = want[k]; if (run && c->heat < 150) c->heat = 176; r_mirror_lost(); }
  for (int k = 0; k < 6; k++) show[k] += (CLAMP(want[k], k == 4 ? 0 : -0.02f, 1.03f) - show[k]) * (1 - expf(-dt * RATE[k]));
}
/* odczyt dla testów: prędkość, paliwo, woda [F], olej [lb], ładowanie [A] */
void kokpit_read(float o[5]) { o[0] = show[0] * SPMAX[drive >= 0 ? STYL[cars[drive].type].dial : 0]; o[1] = show[1] * 100; o[2] = 100 + show[2] * 140; o[3] = show[3] * 60; o[4] = (show[4] - 0.5f) * 60; }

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
  for (int s = 0; s < 2; s++) if (c->open[s ? DR_R : DR_L] < 0.01f && !(c->gone >> (s ? CP_DOORR : CP_DOORL) & 1)) { r_draw(&dKey[t][2 + s], body, car_tint(c)); r_draw(&dDoor[t][s], body, 0); }
  if (!own) return;
  if (c->keys || c->own == 1) r_draw(&dKey[t][0], body, 0); else if (c->eng > 0) r_draw(&dKey[t][1], body, 0);
  static const uint32_t ND[4] = {0xFFB4281A, 0xFFF4EEDC, 0xFFB81E14, 0xFF20304E}; int st = STYL[t].dial; float hr = H.clock / 60.0f;
  double odo = 3140 + (t * 7919 + c->col * 10477 + i * 331) % 34000 + (double)c->trip;
  for (int n = 0; n < KZEG_N && ZEG[t][n].k >= 0; n++) {
    const KZeg *g = &ZEG[t][n]; float r = g->r;
    if (g->k == ZG_MPH || g->k == ZG_RPM) hand(body, zeg_pt(g, 0, 0.0022f), SPA0 - SPSW * show[g->k == ZG_RPM ? 5 : 0], r, 0.80f, ND[g->k == ZG_RPM && st != 1 ? 2 : st], lit, g->tilt);
    else if (g->k == ZG_FAN) hand(body, zeg_pt(g, 0, 0.0022f), FNA0 - FNSW * show[0], r * 1.02f, 0.62f, ND[st], lit, g->tilt);
    else if (g->k == ZG_CLOCK) { hand(body, zeg_pt(g, 0, 0.0009f), PI_F / 2 - fmodf(hr, 12) * PI_F / 6, r * 0.55f, 1.7f, st == 1 ? 0xFFF4EEDC : 0xFF1A1614, lit, 0); hand(body, zeg_pt(g, 0, 0.0015f), PI_F / 2 - fmodf(hr, 1) * 2 * PI_F, r * 0.87f, 0.95f, st == 1 ? 0xFFF4EEDC : 0xFF1A1614, lit, 0); }
    else hand(body, zeg_pt(g, SMPIV * r, 0.0018f), SMA0 - SMSW * show[g->k], r * 1.02f, 1.15f, ND[st], lit, g->tilt);
    if (g->k == ZG_MPH) digits(body, zeg_pt(g, -r * 46 / 124, 0.0004f), r * 15.2f / 124, r * 19 / 124, g->tilt, fmod(odo, 10000), 5, 1, lit);
    if (g->k == ZG_FAN) digits(body, zeg_pt(g, r * 0.37f - r * 13 / FNR, 0.0004f), r * 17 / FNR, r * 21 / FNR, g->tilt, fmod(odo, 10000), 5, 1, lit);
  }
  for (int n = 0; n < KNAP_N && NAP[t][n].id >= 0; n++) if (NAP[t][n].id == 160) digits(body, v3(NAP[t][n].x, NAP[t][n].y, NAP[t][n].z), NAP[t][n].w * 0.72f, NAP[t][n].w, 0, 35 + 5 * (int)(c->trip * 6), 3, 0, lit); /* taksometr */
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

/* ---------------------------------------------------------------- test: czy ktoś nie wchodzi w kabinę (debug kabina [typ]) */
enum { KT_PAINT = 1, KT_SEAT, KT_CAR, KT_GLASS, KT_DASH, KT_DOOR, KT_FLOOR, KT_WHEEL };
static void kt_add(MB *all, const char *name, int part, unsigned mask, const M4 *tf, int id) {
  MB b; mb_init(&b); car_part(name, part, 0xFFFFFFFF, mask, &b);
  for (int i = 0; i + 2 < b.n; i += 3) { /* skóra i sukno kanap: osobno, bo w miękkie siedzenie wolno się zagłębić */
    Vert *q = &b.v[i]; int l = (int)(q->uv[2] + 0.5f), k = id; if (id == KT_CAR) { const char *const *n = CARMESH; int t = 0; while (t < VT_N && strcmp(n[t], name)) t++; const float bx = t < VT_N ? CAB[t].b : 0; V3 m = v3((q[0].p[0] + q[1].p[0] + q[2].p[0]) / 3, (q[0].p[1] + q[1].p[1] + q[2].p[1]) / 3, 0);
      if (l == L_LEATHER || l == L_LEATHER_PALE || l == L_CLOTH || l == L_TWEED || l == L_LINEN || l == L_HERRINGBONE) k = m.x < bx + 0.32f && m.y < CAB[t].y + 0.28f ? KT_SEAT : KT_CAR; if (m.y < DOORP[t].floor + 0.02f) k = KT_FLOOR; }
    if (id == KT_DASH && q[0].p[1] < 0.262f + (tf ? 0 : 0) && q[1].p[1] < 0.262f && q[2].p[1] < 0.262f) k = KT_FLOOR;
    for (int e = 0; e < 3; e++) { if (tf) { V3 w = m4_point(*tf, v3(q[e].p[0], q[e].p[1], q[e].p[2])); q[e].p[0] = w.x; q[e].p[1] = w.y; q[e].p[2] = w.z; } q[e].uv[2] = (float)k; }
  }
  if (b.n) memcpy(mb_push(all, b.n), b.v, sizeof(Vert) * b.n);
  mb_free(&b);
}
KxTris *kokpit_tris(int t, float wheel, int doors) { /* cała kabina z kierownicą obróconą o wheel; doors = 0: bez drzwi */
  MB b; mb_init(&b); uint32_t rim; unsigned m = doors ? CP_CLOSED : CP_CLOSED & ~(1u << CP_DOORL | 1u << CP_DOORR); const char *w = kokpit_wheel(t, &rim);
  kt_add(&b, CARMESH[t], 1, m & ~(1u << CP_HOODL | 1u << CP_HOODR), NULL, KT_PAINT); kt_add(&b, CARMESH[t], 2, m, NULL, KT_CAR); kt_add(&b, CARMESH[t], 4, m, NULL, KT_GLASS); kt_add(&b, DMESH[t], 3, 1, NULL, KT_DASH); if (doors) kt_add(&b, DMESH[t], 3, 24, NULL, KT_DOOR);
  M4 wm = m4_mul(m4_translate(CAB[t].wx, CAB[t].wy, CAB[t].z), m4_mul(m4_rotz(-WHEEL_TILT), m4_rotx(-wheel))); kt_add(&b, w, 3, CP_ALL, &wm, KT_WHEEL); KxTris *r = kxtris_build(&b, 0.05f, NULL); mb_free(&b); return r;
}
typedef struct { const KxTris *t, *door; const KxSeat *seat; float open; /* skrzydło drzwi otwarte o tyle */ float d[HS_N][KT_WHEEL + 1]; V3 at[HS_N][KT_WHEEL + 1]; int cnt[HS_N][KT_WHEEL + 1], bone[HS_N][KT_WHEEL + 1]; } KtScan;
static void kt_hit(void *u, V3 a, V3 p, int part) {
  KtScan *s = u; KxRayHit h = {.t = 1};
  if (!kxtris_ray(s->t, a, p, &h)) { if (!s->door) return; V3 q[2] = {a, p}; const KxSeat *e = s->seat; float an = s->open * e->maxOpen, c = cosf(an), n = sinf(an); /* cofamy punkt do zamkniętych drzwi */
    for (int i = 0; i < 2; i++) { float x = q[i].x - e->hingeX, w = q[i].z * e->side - e->wall; q[i].x = e->hingeX + x * c - w * n; q[i].z = (e->wall + x * n + w * c) * e->side; }
    if (!kxtris_ray(s->door, q[0], q[1], &h) || (q[0].z + (q[1].z - q[0].z) * h.t) * e->side < 0) return; h.layer = KT_DOOR; }
  int bone = part & HS_BONE, k = h.layer; part &= 15; if (k > KT_WHEEL) return; if (bone) { s->bone[part][k]++; if (s->d[part][k] <= 0) { s->d[part][k] = 0.001f; s->at[part][k] = v3add(a, v3mul(v3sub(p, a), h.t)); } return; }
  float d = (1 - h.t) * v3len(v3sub(p, a)); if (d > 0.004f) s->cnt[part][k]++; if (d > s->d[part][k]) { s->d[part][k] = d; s->at[part][k] = v3add(a, v3mul(v3sub(p, a), h.t)); }
}
void kokpit_drivers(void) { /* debug kierowcy: komu ubranie zahacza o wieniec (długi płaszcz, szeroka spódnica) */
  static const int T[] = {VT_SEDAN, VT_COUPE, VT_ROADSTER, VT_LIMO}; M4 I = m4_identity(); static KtScan s; KxTris *K[4]; for (int i = 0; i < 4; i++) K[i] = kokpit_tris(T[i], 0, 1);
  for (int ty = 0; ty < human_count(); ty++) { printf("[kierowca] %-12s", human_name(ty)); for (int i = 0; i < 4; i++) { Car c; memset(&c, 0, sizeof c); c.type = T[i]; c.alive = 1; KxStance b; seat_stance(&c, ty, 0, 0, &b); memset(&s, 0, sizeof s); s.t = K[i]; human_skin_scan(ty, &b, &I, 2, kt_hit, &s); printf(" %3.0f", s.d[HS_THIGH][KT_WHEEL] * 1900); } printf(" mm\n"); }
  for (int i = 0; i < 4; i++) kxtris_free(K[i]);
}
/* debug stroj 0|1 ZIARNO SEKUNDY: szuka czasów wsiadania (0) albo wysiadania (1), przy których ciało najmniej przechodzi przez auto; wypisuje tablicę do kx_board.c */
static KxTris *door_tris(int t) { MB b; mb_init(&b); unsigned m = 1u << CP_DOORL | 1u << CP_DOORR; kt_add(&b, CARMESH[t], 1, m, NULL, KT_DOOR); kt_add(&b, CARMESH[t], 2, m, NULL, KT_DOOR); kt_add(&b, DMESH[t], 3, 24, NULL, KT_DOOR); for (int i = 0; i < b.n; i++) b.v[i].uv[2] = KT_DOOR; KxTris *r = kxtris_build(&b, 0.05f, NULL); mb_free(&b); return r; }
static float stroj_cost(KxTris *const *T, KxTris *const *D, const Car *c, int nc, int ex, const int *who, int print) {
  static const float WP[HS_N] = {1.6f, 2.5f, 0.35f, 0, 1.0f, 1.0f, 0.8f}; float sum = 0; M4 I = m4_identity(); static KtScan s; int n; float *q = kxb_tune(ex, &n);
  for (int i = 0; i < nc; i++) for (int side = 0; side < 2; side++) {
    KxSeat e; KxFigure f; KxStance b, pb; int ty = who[(i + side) & 1]; car_seat_spec(&c[i], side, side ? 1 : -1, &e); human_figure(ty, &f); float end = ex ? kxb_exit_time(&e) : kxb_enter_time(&e), a0 = ex ? 0.2f : 1.0f, a1 = ex ? 2.1f + (end - 2.86f) : end - 0.1f, one = 0;
    for (int k = 0; k <= 22; k++) { float u = a0 + (a1 - a0) * k / 22; if (ex) kxb_exit(&e, &f, u, &b); else kxb_enter(&e, &f, u, &b);
      if (k) { float dt = (a1 - a0) / 22, v = v3len(v3sub(b.hip, pb.hip)) / dt; if (v > 0.62f) one += (v - 0.62f) * 0.5f; for (int j = 0; j < 2; j++) { v = v3len(v3sub(b.foot[j], pb.foot[j])) / dt; if (v > 1.35f) one += (v - 1.35f) * 0.2f; } } pb = b; one += 0.10f * fmaxf(0, b.lean + b.spine - 0.85f) + 0.05f * (fmaxf(0, b.knee[0] - 0.3f) + fmaxf(0, b.knee[1] - 0.3f));
      memset(&s, 0, sizeof s); s.t = T[i]; s.door = D[i]; s.seat = &e; s.open = b.door; human_skin_scan(ty, &b, &I, 53, kt_hit, &s);
      for (int p = 0; p < HS_N; p++) for (int g = 1; g <= KT_WHEEL; g++) { if (g == KT_SEAT ? p != HS_SHIN && p != HS_FOOT : g == KT_FLOOR && p != HS_FOOT && p != HS_SHIN) continue; float d = fmaxf(0, s.d[p][g] - (g == KT_SEAT ? 0.03f : g == KT_FLOOR ? 0.012f : 0.006f)); one += WP[p] * (fminf(d, 0.12f) + (s.bone[p][g] ? 0.05f : 0)); } }
    if (print) printf("[stroj] typ %d strona %d: %.3f\n", c[i].type, side, one);
    sum += one;
  }
  if (ex) { if (q[1] - q[0] < 0.4f || q[3] - q[2] < 0.4f || q[5] - q[4] < 0.34f || q[13] - q[12] < 0.36f || q[16] - q[15] < 0.40f || q[21] - q[20] < 0.40f || q[7] - q[6] < 0.34f || q[9] - q[8] < 0.36f || q[8] < q[7]) sum += 5; }
  else if (q[1] - q[0] < 0.4f || q[3] - q[2] < 0.34f || q[5] - q[4] < 0.36f || q[7] - q[6] < 0.34f || q[9] - q[8] < 0.30f || q[8] < q[7] || q[15] - q[14] < 0.42f || q[20] - q[19] < 0.36f || q[22] - q[21] < 0.26f || q[15] > 2.62f || q[1] > 2.6f || q[22] > 2.6f || q[20] > 2.6f || q[9] > 2.6f) sum += 5;
  return sum;
}
static float los(unsigned *r) { *r = *r * 1664525u + 1013904223u; return (float)(*r >> 8 & 0xFFFF) / 65535.0f; }
void kokpit_tune(int ex, int seed, float sec) {
  static const int VT[5] = {VT_SEDAN, VT_COUPE, VT_VAN, VT_TRUCK, VT_ROADSTER}; KxTris *T[5], *D[5]; Car c[5]; memset(c, 0, sizeof c); int n, who[2] = {human_find("vincenzo"), human_find("agent")}; float *q = kxb_tune(ex, &n), best[32], step[32]; unsigned r = (unsigned)seed * 7919u + 17;
  for (int i = 0; i < 5; i++) { c[i].type = VT[i]; c[i].alive = 1; T[i] = kokpit_tris(VT[i], 0, 0); D[i] = door_tris(VT[i]); }
  { int kn = ex ? 18 : 17; q[kn] = fminf(q[kn], 0.4f); q[kn + 1] = fminf(q[kn + 1], 0.4f); q[10] = fminf(q[10], 1.05f); }
  memcpy(best, q, sizeof(float) * n); for (int i = 0; i < n; i++) step[i] = fabsf(q[i]) > 10 ? 12 : q[i] < 0.3f && i != 23 ? (q[i] == 0 ? 0.5f : 0.03f) : 0.10f;
  float bc = stroj_cost(T, D, c, 5, ex, who, 1); printf("[stroj] start %.3f\n", bc); double t0 = kx_time_now(); int it = 0, ok = 0;
  while (kx_time_now() - t0 < sec) { it++; memcpy(q, best, sizeof(float) * n); int m = 1 + (int)(los(&r) * 3.99f); float am = los(&r) < 0.3f ? 2.0f : 0.8f;
    for (int k = 0; k < m; k++) { int i = (int)(los(&r) * (n - 0.01f)); float dv = (los(&r) - 0.5f) * step[i] * am; dv += (los(&r) - 0.5f) * step[i] * am; dv += (los(&r) - 0.5f) * step[i] * am; q[i] += dv; if (los(&r) < 0.5f && i < n - 1 && fabsf(q[i + 1] - q[i]) < 0.9f && q[i] > 0.35f) q[i + 1] += dv; }
    int kn = ex ? 18 : 17; for (int k = kn; k < kn + 2; k++) q[k] = CLAMP(q[k], -0.2f, 0.6f); if (ex) q[22] = CLAMP(q[22], 20, 80);
    q[10] = CLAMP(q[10], 0.75f, 1.10f); q[23] = CLAMP(q[23], 0.1f, 0.8f); float v = stroj_cost(T, D, c, 5, ex, who, 0); if (v < bc) { bc = v; ok++; memcpy(best, q, sizeof(float) * n); } }
  memcpy(q, best, sizeof(float) * n); stroj_cost(T, D, c, 5, ex, who, 1); printf("[stroj] %d prób, %d lepszych, wynik %.3f: {", it, ok, bc); for (int i = 0; i < n; i++) printf("%.3ff%s", best[i], i < n - 1 ? ", " : "}\n"); fflush(stdout); for (int i = 0; i < 5; i++) { kxtris_free(T[i]); kxtris_free(D[i]); }
}
int kokpit_board_qa(int only) { /* debug wsiadanie [typ]: to samo przez całe wsiadanie i wysiadanie, z otwartymi drzwiami */
  static const char *const WHO[] = {"vincenzo", "agent", "helena"}, *const PN[HS_N] = {"tułów", "głowa", "ręka", "dłoń", "udo", "łydka", "stopa"}, *const KN[KT_WHEEL + 1] = {"", "blacha", "fotel", "kabina", "szyba", "deska", "drzwi", "podłoga", "kierownica"}; int bad = 0; M4 I = m4_identity();
  for (int t = 0; t < VT_N; t++) if (only < 0 || only == t) {
    KxTris *T = kokpit_tris(t, 0, 0), *D = door_tris(t); Car c; memset(&c, 0, sizeof c); c.type = t; c.alive = 1;
    for (int m = 0; m < 6; m++) { int ex = m & 1, seat = m >> 1; /* kierowca lewymi, pasażer prawymi, kierowca prawymi z przesiadką */
      static KtScan s, best; static float tm[HS_N][KT_WHEEL + 1]; memset(&best, 0, sizeof best);
      for (unsigned w = 0; w < 3; w++) { int ty = human_find(WHO[w]); KxSeat q; KxFigure f; KxStance b; car_seat_spec(&c, seat == 1, seat ? 1 : -1, &q); human_figure(ty, &f); float end = ex ? kxb_exit_time(&q) : kxb_enter_time(&q);
        for (int i = 0; i <= 36; i++) { float u = end * i / 36; if (ex) kxb_exit(&q, &f, u, &b); else kxb_enter(&q, &f, u, &b); { float r = kxb_reach(&b, &f); b.hip.x += r; } memset(&s, 0, sizeof s); s.t = T; s.door = D; s.seat = &q; s.open = b.door; human_skin_scan(ty, &b, &I, 9, kt_hit, &s);
          for (int p = 0; p < HS_N; p++) for (int k = 1; k <= KT_WHEEL; k++) { best.bone[p][k] += s.bone[p][k]; if (s.d[p][k] > best.d[p][k]) { best.d[p][k] = s.d[p][k]; best.at[p][k] = s.at[p][k]; tm[p][k] = u; } } } }
      for (int p = 0; p < HS_N; p++) for (int k = 1; k <= KT_WHEEL; k++) if (k != KT_SEAT && k != KT_FLOOR && p != HS_HAND && (best.d[p][k] > 0.016f || best.bone[p][k] > 0)) { bad++; printf("[wsiadanie] %-9s %s %s %-6s w %-10s %4.1f cm, kość %d, t = %.2f przy %.3f %.3f %.3f\n", CARMESH[t], ex ? "wysiada" : "wsiada ", seat == 0 ? "kierowca" : seat == 1 ? "pasażer " : "od prawej", PN[p], KN[k], best.d[p][k] * 190, best.bone[p][k], tm[p][k], best.at[p][k].x, best.at[p][k].y, best.at[p][k].z); }
    }
    kxtris_free(T); kxtris_free(D);
  }
  printf("[wsiadanie] przenikania: %d\n", bad); return bad;
}
int kokpit_qa(int only, int all) { /* liczba miejsc, w których ciało przechodzi przez twardą część kabiny */
  static const char *const WHO[] = {"vincenzo", "gliniarz", "elegant", "robotnik2", "pani3", "agent"} /* chudy, w mundurze, w długim płaszczu (tylko pasażer), robotnik, w spódnicy (nie w niskich autach), w prochowcu */, *const PN[HS_N] = {"tułów", "głowa", "ręka", "dłoń", "udo", "łydka", "stopa"}, *const KN[KT_WHEEL + 1] = {"", "blacha", "fotel", "kabina", "szyba", "deska", "drzwi", "podłoga", "kierownica"};
  static const float TURN[3] = {0, 0.9f, -0.9f}; int bad = 0; M4 I = m4_identity(); if (human_find("vincenzo") < 0) return -1;
  for (int t = 0; t < VT_N; t++) if (only < 0 || only == t) for (int seat = 0; seat < 3; seat++) {
    if (seat == 2 && car_rear(t) == 0) continue;
    static KtScan s, best; memset(&best, 0, sizeof best); int who[HS_N][KT_WHEEL + 1] = {{0}}; float per[HS_N][KT_WHEEL + 1][6]; memset(per, 0, sizeof per);
    for (int w = 0; w < (seat ? 1 : 3); w++) {
      KxTris *T = kokpit_tris(t, TURN[w], 1); Car c; memset(&c, 0, sizeof c); c.type = t; c.alive = 1;
      for (unsigned m = 0; m < sizeof WHO / sizeof WHO[0]; m++) {
        int ty = human_find(WHO[m]), low = t == VT_COUPE || t == VT_ROADSTER || t == VT_SPEEDSTER || t == VT_SPECIAL; if (ty < 0 || (!seat && (m == 2 || (m == 4 && (low || car_work(t))))) || (t == VT_SPECIAL && (m == 2 || m == 4))) continue; /* wyścigówka: tylko w spodniach */
        KxStance b; seat_stance(&c, ty, seat, TURN[w], &b); memset(&s, 0, sizeof s); s.t = T; human_skin_scan(ty, &b, &I, 3, kt_hit, &s);
        for (int p = 0; p < HS_N; p++) for (int k = 1; k <= KT_WHEEL; k++) { if (s.d[p][k] > per[p][k][m]) per[p][k][m] = s.d[p][k]; best.cnt[p][k] += s.cnt[p][k]; best.bone[p][k] += s.bone[p][k]; if (s.d[p][k] > best.d[p][k]) { best.d[p][k] = s.d[p][k]; best.at[p][k] = s.at[p][k]; who[p][k] = (int)m; } }
      }
      kxtris_free(T);
    }
    for (int p = 0; p < HS_N; p++) for (int k = 1; k <= KT_WHEEL; k++) {
      float lim = k == KT_SEAT ? 0.056f : p == HS_THIGH || (p == HS_ARM && k == KT_DOOR) /* rękaw na podłokietniku */ ? 0.0125f : k == KT_FLOOR ? 0.020f : p == HS_HAND && k == KT_WHEEL ? 0.050f : 0.006f; int e = best.d[p][k] > lim || (best.bone[p][k] && k != KT_SEAT); bad += e;
      if (e || (all && best.d[p][k] > 0.002f)) printf("[kabina] %s %-9s fotel %d %-6s w %-10s %4.1f cm (%d wierzch., kość %d) przy %.3f %.3f %.3f, %s [%.0f %.0f %.0f %.0f %.0f %.0f mm]\n", e ? "ŹLE" : "ok ", CARMESH[t], seat, PN[p], KN[k], best.d[p][k] * 190, best.cnt[p][k], best.bone[p][k], best.at[p][k].x, best.at[p][k].y, best.at[p][k].z, WHO[who[p][k]], per[p][k][0] * 1900, per[p][k][1] * 1900, per[p][k][2] * 1900, per[p][k][3] * 1900, per[p][k][4] * 1900, per[p][k][5] * 1900);
    }
  }
  if (all > 1) for (unsigned m = 0; m < sizeof WHO / sizeof WHO[0]; m++) { int ty = human_find(WHO[m]); if (ty < 0) continue; KxFigure f; human_figure(ty, &f); printf("%-10s biodra %.3f kostka %.3f rozstaw %.3f but %.3f %.3f tułów %.3f siad L %.3f %.3f %.3f P %.3f %.3f %.3f\n", WHO[m], f.hipH, f.ankH, f.hipW, f.toe, f.bootW, f.torso, f.sit[0].x, f.sit[0].y, f.sit[0].z, f.sit[1].x, f.sit[1].y, f.sit[1].z); }
  printf("[kabina] przenikania: %d\n", bad); return bad;
}
