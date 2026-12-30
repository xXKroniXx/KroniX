/* KroniX Engine — pogoda. Opis w kx_weather.h. */
#include "kx_weather.h"
#include <math.h>
#include <string.h>

const KxWx KXW_PRESET[KXW_COUNT] = {
  /* chmury deszcz śnieg mgła wiatr burza */
  {0.12f, 0, 0, 0, 0.25f, 0}, {0.42f, 0, 0, 0, 0.35f, 0}, {0.92f, 0, 0, 0.05f, 0.40f, 0}, {0.80f, 0, 0, 0.95f, 0.08f, 0},
  {0.90f, 0.32f, 0, 0.12f, 0.30f, 0}, {1.0f, 0.78f, 0, 0.10f, 0.50f, 0}, {1.0f, 1.0f, 0, 0.08f, 0.95f, 1.0f},
  {0.95f, 0, 0.55f, 0.10f, 0.25f, 0}, {1.0f, 0, 1.0f, 0.35f, 0.95f, 0}};
const char *const KXW_NAME[KXW_COUNT] = {"clear", "fair", "overcast", "fog", "drizzle", "rain", "storm", "snow", "blizzard"};
int kxw_find(const char *n) {
  for (int i = 0; i < KXW_COUNT; i++) if (n && !strcmp(n, KXW_NAME[i])) return i;
  return -1;
}

static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ss(float a, float b, float x) { float t = cl((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float h01(uint32_t n) { n ^= n >> 16; n *= 0x45d9f3bu; n ^= n >> 16; n *= 0x45d9f3bu; n ^= n >> 16; return (n & 0xFFFFFF) / 16777215.0f; }
static float vn1(double x, uint32_t s) { double f = floor(x); float t = (float)(x - f); uint32_t i = (uint32_t)(int64_t)f; return mixf(h01(i * 2654435761u + s), h01((i + 1) * 2654435761u + s), t * t * (3 - 2 * t)); }
static float season(int doy) { return sinf((doy - 80) * 6.2831853f / 365.0f); } /* -1 zima, 1 lato */

float kxw_temperature(int doy, float hour) { return 9.5f + 14.5f * sinf((doy - 105) * 6.2831853f / 365.0f) + 3.5f * sinf((hour - 9.0f) * 6.2831853f / 24.0f); }

/* prawdziwe położenie na niebie: 41,9° szerokości, południe słoneczne o 12:24 */
void kxw_body(float h, float doy, float d[3]) {
  float dl = 0.40911f * sinf((doy - 81) * 6.2831853f / 365.25f), H = (h - 12.4f) * 0.26179939f, cd = cosf(dl), sd = sinf(dl); const float sp = 0.66783f, cp = 0.74431f;
  d[0] = -cd * sinf(H); d[1] = sp * sd + cp * cd * cosf(H); d[2] = sp * cd * cosf(H) - cp * sd;
}
float kxw_moon(float h, int doy, float d[3]) { /* księżyc idzie tą samą drogą co słońce, tylko o fazę później; faza z daty (nów 8 stycznia 1932) */
  float a = fmodf(doy + h / 24 - 8.0f + 295.3f, 29.53f) / 29.53f; float dir[3]; kxw_body(h - 24 * a, doy + 365.25f * a, d ? d : dir); return 0.5f - 0.5f * cosf(a * 6.2831853f);
}
void kxw_sun(float h, int doy, float *elev, float dir[3]) {
  float s[3]; kxw_body(h, (float)doy, s); float e = asinf(cl(s[1], -1, 1)) * 57.29578f; if (elev) *elev = e;
  if (!dir) return;
  float lo = 4; if (e < -5) { float m[3]; kxw_moon(h, doy, m); if (m[1] > 0.02f) memcpy(s, m, sizeof s); else { s[0] = 0.35f; s[1] = 0.8f; s[2] = 0.45f; } lo = 14; } /* nocą świeci księżyc, a gdy go nie ma, równy poblask nieba */
  float l = sqrtf(s[0] * s[0] + s[2] * s[2]), er = asinf(cl(s[1] / sqrtf(l * l + s[1] * s[1]), -1, 1)), mn = lo * 0.01745329f; if (er < mn) er = mn; if (l < 1e-4f) l = 1e-4f; /* cienie nie ciągną się w nieskończoność */
  dir[0] = s[0] / l * cosf(er); dir[1] = sinf(er); dir[2] = s[2] / l * cosf(er);
}
/* droga optyczna w kulistej atmosferze (przybliżenie funkcji Chapmana) i jednokrotne rozpraszanie; bliźniak shadera w render_niebo.h */
static float chap(float X, float h, float c) {
  float s = sqrtf(X + h); if (c >= 0) return s / (s * c + 1) * expf(-h);
  float x0 = sqrtf(fmaxf(1 - c * c, 0)) * (X + h); return 2 * sqrtf(x0) * expf(fminf(X - x0, 30)) - s / (1 - s * c) * expf(-h);
}
static const float BR[3] = {5.8e-3f, 13.5e-3f, 33.1e-3f}, BO[3] = {0.65e-3f, 1.881e-3f, 0.085e-3f}, BA[3] = {0.82f, 1.0f, 1.32f};
static void sun_through(float h, float c, float haze, float T[3]) { float a = 8 * chap(795, h / 8, c), b = 1.32f * 4e-3f * haze * chap(5300, h / 1.2f, c), o = 15 * chap(420, 0, c); for (int k = 0; k < 3; k++) T[k] = expf(-(BR[k] * a + b * BA[k] + BO[k] * o)); }
void kxw_sky(const float d[3], const float s[3], float haze, float rgb[3]) {
  const float RE = 6360; float mu = d[0] * s[0] + d[1] * s[1] + d[2] * s[2], dy = fmaxf(d[1], 0.001f), b = RE * dy, tm = 2 * RE * 90 / (b + sqrtf(b * b + 2 * RE * 90)), tau[3] = {0}, g = 0.78f;
  float pR = 0.0597f * (1 + mu * mu), pM = 0.0796f * (1 - g * g) / powf(1 + g * g - 2 * g * mu, 1.5f) * 0.85f + 0.0796f * 0.15f; rgb[0] = rgb[1] = rgb[2] = 0;
  for (int i = 0; i < 14; i++) {
    float u = (i + 0.5f) / 14, t = tm * u * u, dt = tm * 2 * u / 14, h = t * dy + t * t * (1 - dy * dy) / (2 * RE), dr = expf(-h / 8), dm = expf(-h / 1.2f) * haze, dz = fmaxf(0, 1 - fabsf(h - 25) / 15), Ts[3]; sun_through(h, (s[1] + t * mu / RE) / (1 + h / RE), haze, Ts);
    for (int k = 0; k < 3; k++) { float e = BR[k] * dr + 4.4e-3f * dm * BA[k] + BO[k] * dz, T = expf(-(tau[k] + e * dt * 0.5f)); tau[k] += e * dt; rgb[k] += T * Ts[k] * (BR[k] * dr * (pR + 0.030f) + 4e-3f * dm * (pM + 0.030f)) * dt * 22; }
  }
}
float kxw_night(float h, int doy) { float e; kxw_sun(h, doy, &e, NULL); return 1 - ss(-9.0f, 3.0f, e); }

void kxw_at(uint32_t seed, double t, int doy, KxWx *o) {
  /* „ciśnienie”: dwa szumy o okresach ok. 26 i 8 godzin; progi zamieniają je w ciągłe przejścia między stanami */
  float p = vn1(t / 26.0, seed) * 0.62f + vn1(t / 8.0, seed + 71) * 0.38f, s = season(doy), h = (float)fmod(t, 24.0), tc = kxw_temperature(doy, h);
  p += 0.05f * (fabsf(s) < 0.6f); /* wiosną i jesienią częściej pada */
  float pr = ss(0.60f, 0.80f, p), sn = ss(1.5f, -1.0f, tc);
  memset(o, 0, sizeof *o);
  o->cloud = cl(0.10f + ss(0.22f, 0.64f, p) * 0.9f, 0, 1);
  o->rain = pr * (1 - sn); o->snow = pr * sn;
  o->storm = ss(0.74f, 0.86f, p) * ss(0.0f, 0.5f, s + 0.35f) * (1 - sn);
  o->wind = cl(0.12f + 0.55f * vn1(t / 5.0, seed + 5) + 0.35f * pr + 0.3f * o->storm, 0, 1);
  /* mgła: chłodne poranki przy słabym wietrze, w niektóre dni */
  float day = h01((uint32_t)(int64_t)(t / 24.0) * 7919u + seed + 9), mor = ss(3.0f, 5.5f, h) * (1 - ss(8.5f, 11.0f, h));
  float jes = ss(236, 270, (float)doy) * (1 - ss(328, 350, (float)doy)), pg = 0.62f - 0.34f * jes, gest = 0.45f + 0.55f * h01((uint32_t)(int64_t)(t / 24.0) * 6271u + seed + 31); /* jesienią co drugi, trzeci poranek jest mglisty, raz bardziej, raz mniej */
  o->fog = cl(mor * ss(pg, pg + 0.10f, day) * ss(0.7f, 0.2f, s) * (1 - pr) * (1 + (gest - 1) * jes) + pr * 0.10f + o->snow * 0.15f, 0, 1);
  if (o->fog > 0.5f) o->wind *= 0.4f;
}

void kxw_integrate(KxWeather *w, const KxWx *t, float m, int doy, float hour) {
  float k = 1 - expf(-m / 9.0f); /* front przechodzi w kilkanaście minut gry */
  float *n = &w->now.cloud; const float *q = &t->cloud;
  for (int i = 0; i < 6; i++) n[i] += (q[i] - n[i]) * k;
  float el, tc = kxw_temperature(doy, hour); kxw_sun(hour, doy, &el, NULL);
  float sun = ss(2, 35, el) * (1 - 0.85f * w->now.cloud), rn = w->now.rain;
  float melt = w->snow > 0.02f ? cl((tc - 0.5f) * 0.06f + rn * 0.35f + sun * 0.05f, 0, 1) : 0;
  float tw = cl(rn * 2.2f + w->now.fog * 0.28f + melt * 1.5f, 0, 1);
  if (tw > w->wet) w->wet += (tw - w->wet) * (1 - expf(-m / 7.0f));
  else w->wet = tw + (w->wet - tw) * expf(-m / mixf(130.0f, 38.0f, cl(sun + w->now.wind * 0.35f, 0, 1)));
  float cap = cl(rn * 1.25f + melt, 0, 1);
  if (cap > w->puddle) w->puddle += (cap - w->puddle) * (1 - expf(-m * (0.3f + rn) / 45.0f));
  else w->puddle = cap + (w->puddle - cap) * expf(-m / mixf(260.0f, 95.0f, sun));
  w->snow = cl(w->snow + w->now.snow * m / 130.0f - melt * m / 90.0f, 0, 1);
}

void kxw_catchup(KxWeather *w, uint32_t seed, double hours, int doy) {
  KxWx t; double h = hours - 16; uint32_t r = w->rng;
  memset(w, 0, sizeof *w); w->rng = r;
  kxw_at(seed, h, doy, &w->now);
  if (kxw_temperature(doy, 12) < 1) w->snow = 0.5f; /* środek zimy: śnieg leżał już wcześniej */
  for (; h < hours; h += 1.0 / 12) { kxw_at(seed, h, doy, &t); kxw_integrate(w, &t, 5, doy, (float)fmod(h + 2400, 24)); }
}

static float rnd(KxWeather *w) { w->rng = w->rng * 1664525u + 1013904223u; return (w->rng >> 8) / 16777216.0f; }
void kxw_tick(KxWeather *w, float dt) {
  w->thunder = 0;
  if (w->flashT > 0) { /* dwa–trzy błyski i dogasanie */
    w->flashT -= dt; float t = 0.55f - w->flashT;
    w->flash = w->flashT <= 0 ? 0 : (t < 0.07f ? 1 : t < 0.13f ? 0.15f : t < 0.20f ? 0.85f : 0.85f * expf(-(t - 0.20f) * 11)) * (0.45f + 0.55f * w->thunderV);
  }
  if (w->thunderT > 0 && (w->thunderT -= dt) <= 0) { w->thunderT = 0; w->thunder = w->thunderV; }
  if (w->now.storm < 0.2f) { w->nextT = 0; return; }
  if (w->nextT <= 0) w->nextT = (4 + 16 * rnd(w)) / (0.4f + w->now.storm);
  if ((w->nextT -= dt) <= 0) { float km = 0.3f + 3.6f * rnd(w) * rnd(w) + rnd(w); w->flashT = 0.55f; w->boltAz = rnd(w) * 6.2831853f; w->boltSeed = rnd(w) * 40; w->boltV = km < 3.2f ? cl(1.5f - km * 0.35f, 0.3f, 1) : 0; w->thunderV = cl(1.15f - km * 0.22f, 0.25f, 1); w->thunderT = 0.15f + km * 2.0f; w->nextT = 0; }
}
float kxw_grip(const KxWeather *w) { return 1 - 0.09f * w->wet - 0.03f * w->puddle - 0.28f * w->snow; /* w ulewie około 0,88: czuć, że mokro, ale auto dalej słucha */ }

static float ramp(float x, float a, float b) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
/* klimat północnych Stanów: liście ruszają od połowy kwietnia, żółkną od połowy września, w połowie listopada drzewa są gołe */
void kxw_leaves(int doy, float *turn, float *fall, float *litter) {
  float d = (float)doy;
  *turn = doy > 200 ? ramp(d, 254, 296) : 0;
  *fall = doy > 200 ? 0.55f * ramp(d, 272, 306) + 0.42f * ramp(d, 300, 322) : 0.97f * (1 - ramp(d, 102, 132));
  *litter = doy > 200 ? 0.62f * ramp(d, 262, 290) + 0.28f * ramp(d, 288, 312) - 0.35f * ramp(d, 326, 360) : 0.55f - 0.45f * ramp(d, 0, 110) - 0.10f * ramp(d, 110, 140);
}
float kxw_leaf_rate(int doy) { float d = (float)doy; return ramp(d, 258, 290) * (1 - ramp(d, 306, 328)); }
void kxw_env(const KxWeather *w, float hour, int doy, REnv *e) {
  float el, dir[3], ts[3], md[3], full = kxw_moon(hour, doy, md); const KxWx *n = &w->now;
  kxw_sun(hour, doy, &el, dir); kxw_body(hour, (float)doy, ts);
  float day = ss(-7.0f, 14.0f, el), nt = 1 - ss(-9.0f, 0.0f, el);
  float ov = ss(0.50f, 0.95f, n->cloud), pr = fmaxf(n->rain, n->snow), dark = 0.22f * n->rain + 0.38f * n->storm, haze = 1.5f + 1.2f * n->fog + 0.7f * pr;
  /* słońce: osłabienie w atmosferze rośnie z drogą promienia, stąd złota godzina bez ręcznych kolorów */
  float am = 1.0f / (sinf(cl(el, 0.4f, 90) * 0.01745329f) + 0.50572f * powf(cl(el, 0.4f, 90) + 6.07995f, -1.6364f));
  static const float TAU[3] = {0.050f, 0.100f, 0.205f};
  float raw = 2.9f * ss(-0.8f, 5.0f, el), sk = raw * (1 - 0.975f * ov) * (1 - 0.75f * n->fog), mup = ss(0.02f, 0.30f, md[1]);
  static const float NT[3] = {0.0042f, 0.0070f, 0.0170f}, NH[3] = {0.026f, 0.025f, 0.037f}, GT[3] = {0.30f, 0.335f, 0.385f}, GH[3] = {0.49f, 0.525f, 0.565f};
  static const float SA[3] = {0.80f, 0.92f, 1.12f}, OA[3] = {0.76f, 0.80f, 0.86f}, NA[3] = {0.086f, 0.092f, 0.132f}, NG[3] = {0.050f, 0.040f, 0.035f};
  static const float MOON[3] = {0.105f, 0.130f, 0.215f}, SNOWA[3] = {0.10f, 0.11f, 0.13f};
  /* czyste niebo: zenit i horyzont z prawdziwego rozpraszania (średnia z kilku stron) */
  float az = atan2f(ts[2], ts[0]), zen[3] = {0}, hrz[3] = {0}, c[3];
  for (int k = 0; k < 2; k++) { float a = az + (k ? 2.2f : 1.1f), d[3] = {cosf(a) * 0.60f, 0.80f, sinf(a) * 0.60f}; kxw_sky(d, ts, haze, c); for (int i = 0; i < 3; i++) zen[i] += c[i] * 0.5f; }
  for (int k = 0; k < 4; k++) { float a = az + 0.4f + k * 0.85f, d[3] = {cosf(a) * 0.998f, 0.06f, sinf(a) * 0.998f}; kxw_sky(d, ts, haze, c); for (int i = 0; i < 3; i++) hrz[i] += c[i] * 0.25f; }
  memset(e, 0, sizeof *e);
  float gray = ss(-6, 12, el);
  for (int k = 0; k < 3; k++) {
    float T = expf(-TAU[k] * am), top = mixf(zen[k], GT[k] * gray, ov) * (1 - dark), hor = mixf(hrz[k], GH[k] * gray, fmaxf(ov, n->fog)) * (1 - dark * 1.0f), moon = MOON[k] * nt * (0.30f + 1.0f * full * mup);
    e->nightTop[k] = NT[k] * (1 + 1.2f * ov) * nt; e->nightHor[k] = NH[k] * (1 + 0.5f * ov) * nt; e->skyGlow[k] = (k == 0 ? 0.052f : k == 1 ? 0.031f : 0.017f) * nt; /* łuna miasta */
    e->skyTop[k] = top + e->nightTop[k]; e->skyHorizon[k] = hor + e->nightHor[k];
    e->skySun[k] = el > -5 ? 2.9f * ss(-4.0f, 4.0f, el) * T : moon * 0.34f; e->sunDisc[k] = 2.9f * T * ss(-1.4f, -0.2f, el);
    e->sunCol[k] = sk * T + moon * (1 - 0.85f * ov) * ss(-5.0f, -9.0f, el);
    e->ambSky[k] = mixf(SA[k] * (0.72f + 0.28f * ss(4, 30, el)), OA[k], ov) * (1 - dark) * day + NA[k] * nt * (0.80f + 0.35f * full * mup);
    e->ambGround[k] = (0.36f * e->ambSky[k] + 0.085f * e->sunCol[k] * ss(0, 30, el)) * (1 - 0.3f * nt) + NG[k] * nt * 0.6f + w->snow * SNOWA[k] * day * 1.6f;
    e->cloudAmb[k] = mixf(0.62f * zen[k] + 0.42f * hrz[k], (0.62f * GH[k] + 0.18f * GT[k]) * gray, ov) * (1 - dark * 1.5f) + e->nightTop[k] * 1.3f + moon * 0.05f; e->cloudLow[k] = mixf(0.55f * hrz[k] + 0.10f * raw * T * ss(0, 25, el) * 0.5f, (0.40f * GH[k] + 0.12f * GT[k]) * gray, ov) * (1 - dark * 1.6f) + (e->nightHor[k] * 0.38f + e->skyGlow[k] * 0.40f);
    e->fogCol[k] = e->skyHorizon[k] * mixf(0.88f, 0.98f, n->fog) + 0.10f * e->skyGlow[k];
    float fl = w->flash * (k == 0 ? 0.80f : k == 1 ? 0.92f : 1.2f); /* błyskawica rozświetla chmury i ulicę */
    e->skyTop[k] += fl * 0.5f; e->skyHorizon[k] += fl * 0.6f; e->ambSky[k] += fl * 1.1f; e->fogCol[k] += fl * 0.30f;
  }
  memcpy(e->sunDir, dir, sizeof dir); memcpy(e->trueSun, ts, sizeof ts); memcpy(e->moonDir, md, sizeof md);
  e->haze = haze; e->mist = n->fog; e->flash = w->flash; e->starRot = (hour / 24 + doy / 365.25f) * 6.2831853f; e->bolt[0] = cosf(w->boltAz); e->bolt[1] = sinf(w->boltAz); e->bolt[2] = w->flash > 0 ? w->boltV : 0; e->bolt[3] = w->boltSeed;
  e->fogDensity = 0.0034f + 0.0016f * ov + 0.0045f * nt + 0.0065f * n->rain + 0.014f * n->snow + 0.050f * n->fog * n->fog + 0.004f * n->fog;
  e->rain = n->rain; e->snowfall = n->snow; e->wet = w->wet; e->puddle = w->puddle; e->snow = w->snow; e->wind = n->wind; e->storm = n->storm;
  e->clouds = n->cloud;
  e->moon = mixf(0.20f, 1, nt); e->stars = ss(-6.0f, -14.0f, el) * (1 - 0.45f * full * mup);
  e->exposure = mixf(mixf(mixf(1.14f, 0.94f, ss(2, 24, el)), 1.22f, ov), 1.12f, nt) + 0.06f * pr * (1 - nt); /* oko przyzwyczaja się do słońca i do cienia */
  kxw_leaves(doy, &e->leafTurn, &e->leafFall, &e->leafLitter);
}
