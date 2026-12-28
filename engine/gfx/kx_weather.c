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

void kxw_sun(float h, int doy, float *elev, float dir[3]) {
  float s = season(doy), rise = 6.25f - 1.2f * s, set = 18.6f + 1.3f * s, len = set - rise, mx = 46.0f + 24.0f * s, e, f;
  h = fmodf(h + 24, 24);
  if (h >= rise && h <= set) { f = (h - rise) / len; e = mx * sinf(3.14159265f * f); }
  else { float d = h > set ? h - set : h + 24 - set; f = d / (24 - len); e = -40.0f * sinf(3.14159265f * f); }
  if (elev) *elev = e;
  if (dir) {
    float day = h >= rise && h <= set, er = (day ? cl(e, 4.0f, 80.0f) : 38.0f) * 0.01745329f, c = cosf(er);
    float a = (day ? cl(f, 0.03f, 0.97f) : cl(f, 0.12f, 0.88f)) * 3.14159265f, x = cosf(a), z = 0.22f + 0.85f * sinf(a), l = sqrtf(x * x + z * z);
    dir[0] = x / l * c; dir[1] = sinf(er); dir[2] = (day ? z : z * 0.8f) / l * c; /* nocą to samo światło daje księżyc */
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
  o->fog = cl(mor * ss(0.62f, 0.72f, day) * ss(0.7f, 0.2f, s) * (1 - pr) + pr * 0.10f + o->snow * 0.15f, 0, 1);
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
  if ((w->nextT -= dt) <= 0) { float km = 0.3f + 3.6f * rnd(w) * rnd(w) + rnd(w); w->flashT = 0.55f; w->thunderV = cl(1.15f - km * 0.22f, 0.25f, 1); w->thunderT = 0.15f + km * 2.0f; w->nextT = 0; }
}
float kxw_grip(const KxWeather *w) { return 1 - 0.09f * w->wet - 0.03f * w->puddle - 0.28f * w->snow; /* w ulewie około 0,88: czuć, że mokro, ale auto dalej słucha */ }

void kxw_env(const KxWeather *w, float hour, int doy, REnv *e) {
  float el, dir[3]; const KxWx *n = &w->now;
  kxw_sun(hour, doy, &el, dir);
  float day = ss(-7.0f, 14.0f, el), tw = expf(-(el - 1.5f) * (el - 1.5f) / 46.0f), nt = 1 - ss(-9.0f, 0.0f, el);
  float ov = ss(0.50f, 0.95f, n->cloud), pr = fmaxf(n->rain, n->snow), dark = 0.22f * n->rain + 0.38f * n->storm;
  /* słońce: osłabienie w atmosferze rośnie z drogą promienia, stąd złota godzina bez ręcznych kolorów */
  float am = 1.0f / (sinf(cl(el, 0.4f, 90) * 0.01745329f) + 0.50572f * powf(cl(el, 0.4f, 90) + 6.07995f, -1.6364f));
  static const float TAU[3] = {0.050f, 0.100f, 0.205f};
  float sk = 2.9f * ss(-0.8f, 5.0f, el) * (1 - 0.975f * ov) * (1 - 0.75f * n->fog);
  static const float DT[3] = {0.075f, 0.185f, 0.455f}, DH[3] = {0.46f, 0.60f, 0.77f}, TT[3] = {0.045f, 0.075f, 0.190f}, TH[3] = {0.42f, 0.30f, 0.30f};
  static const float NT[3] = {0.010f, 0.014f, 0.030f}, NH[3] = {0.085f, 0.066f, 0.085f}, GT[3] = {0.30f, 0.335f, 0.385f}, GH[3] = {0.49f, 0.525f, 0.565f};
  static const float SA[3] = {0.80f, 0.92f, 1.12f}, OA[3] = {0.76f, 0.80f, 0.86f}, NA[3] = {0.125f, 0.130f, 0.175f}, NG[3] = {0.065f, 0.053f, 0.047f};
  static const float MOON[3] = {0.105f, 0.130f, 0.215f}, GL[3] = {1.35f, 0.50f, 0.13f}, SNOWA[3] = {0.10f, 0.11f, 0.13f};
  memset(e, 0, sizeof *e);
  for (int k = 0; k < 3; k++) {
    float T = expf(-TAU[k] * am), top = mixf(TT[k], DT[k], ss(0, 22, el)), hor = mixf(TH[k], DH[k], ss(-1, 16, el));
    top = mixf(top, GT[k], ov) * (1 - dark); hor = mixf(hor, GH[k], fmaxf(ov, n->fog)) * (1 - dark * 0.8f);
    e->skyTop[k] = top * day + NT[k] * (1 + 1.6f * ov) * nt;
    e->skyHorizon[k] = hor * day + NH[k] * (1 + 0.55f * ov) * nt;
    e->skyGlow[k] = GL[k] * tw * (1 - 0.92f * ov) * (1 - n->fog) + (k == 0 ? 0.13f : k == 1 ? 0.066f : 0.03f) * nt;
    e->sunCol[k] = sk * T + MOON[k] * nt * (1 - 0.85f * ov) * ss(-2.0f, -9.0f, el);
    e->ambSky[k] = mixf(SA[k] * (0.72f + 0.28f * ss(4, 30, el)), OA[k], ov) * (1 - dark) * day + NA[k] * nt;
    e->ambGround[k] = (0.36f * e->ambSky[k] + 0.085f * e->sunCol[k] * ss(0, 30, el)) * (1 - 0.3f * nt) + NG[k] * nt * 0.6f + w->snow * SNOWA[k] * day * 1.6f;
    e->fogCol[k] = e->skyHorizon[k] * mixf(0.88f, 0.98f, n->fog) + 0.06f * e->skyGlow[k];
    float fl = w->flash * (k == 0 ? 0.80f : k == 1 ? 0.92f : 1.2f); /* błyskawica rozświetla chmury i ulicę */
    e->skyTop[k] += fl * 0.5f; e->skyHorizon[k] += fl * 0.6f; e->ambSky[k] += fl * 1.1f; e->fogCol[k] += fl * 0.30f;
  }
  memcpy(e->sunDir, dir, sizeof dir);
  e->fogDensity = 0.0034f + 0.0016f * ov + 0.0045f * nt + 0.0065f * n->rain + 0.014f * n->snow + 0.050f * n->fog * n->fog + 0.004f * n->fog;
  e->rain = n->rain; e->snowfall = n->snow; e->wet = w->wet; e->puddle = w->puddle; e->snow = w->snow; e->wind = n->wind; e->storm = n->storm;
  e->clouds = n->cloud;
  e->moon = nt * (1 - 0.9f * ov); e->stars = nt * (1 - ov) * (1 - n->fog);
  e->exposure = mixf(mixf(mixf(1.14f, 0.94f, ss(2, 24, el)), 1.22f, ov), 1.12f, nt) + 0.06f * pr * (1 - nt); /* oko przyzwyczaja się do słońca i do cienia */
}
