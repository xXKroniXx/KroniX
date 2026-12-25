/* Pora dnia i pogoda: zegar gry (1 sekunda = 1 minuta), kalendarz, pogoda z silnika (kx_weather),
 * godziny otwarcia sklepów, sen do wybranej godziny. */
#include "engine.h"
#include "kx_weather.h"

float g_nightK = 1.0f, g_rainK = 0.0f, g_duskK = 0.0f;
KxWeather g_wx;
static int sub, wxForce = -1;
static KxWx wxCustom;
static double wxLast = -1;
#define WX_SEED 1932u

/* fabuła rusza 10 października 1932, kronika rodziny 1 czerwca 1933 */
int game_doy(void) { int d = tycoon_active() ? 152 + tycoon_day() : 282 + H.day; return (d - 1) % 365 + 1; }
float clock_night(int m) { return kxw_night(m / 60.0f, game_doy()); }
static double abs_hours(void) { return H.day * 24.0 + H.clock / 60.0 + sub / 3600.0; }

void clock_update_env(void) {
  int doy = game_doy();
  double h = abs_hours();
  float hr = (float)fmod(h, 24.0), el;
  KxWx t;
  if (wxForce >= 0) t = wxForce < KXW_COUNT ? KXW_PRESET[wxForce] : wxCustom;
  else kxw_at(WX_SEED, h, doy, &t);
  float dm = (float)((h - wxLast) * 60);
  if (wxLast < 0 || dm < 0 || dm > 45) { /* wczytanie gry, sen, skok zegara */
    if (wxForce < 0) kxw_catchup(&g_wx, WX_SEED, h, doy);
    else { g_wx.now = t; for (int k = 0; k < 24; k++) kxw_integrate(&g_wx, &t, 5, doy, hr); }
  } else if (dm > 0) kxw_integrate(&g_wx, &t, dm, doy, hr);
  wxLast = h;
  kxw_sun(hr, doy, &el, NULL);
  g_nightK = kxw_night(hr, doy);
  g_duskK = expf(-(el - 2) * (el - 2) / 40.0f);
  g_rainK = g_wx.now.rain;
}
void clock_weather(int kind, int snap) { wxForce = kind; if (snap) wxLast = -1; clock_update_env(); }
void clock_weather_rain(float k) {
  wxCustom = KXW_PRESET[k > 0.05f ? KXW_RAIN : KXW_FAIR];
  if (k > 0.05f) { wxCustom.rain = k; wxCustom.storm = k > 0.97f ? 0.8f : 0; }
  g_wx.wet = g_wx.puddle = g_wx.snow = 0;
  clock_weather(KXW_COUNT, 1);
}
void clock_weather_tick(void) {
  int in = S.maps[W.map].interior;
  kxw_tick(&g_wx, 1.0f / 60);
  if (g_wx.thunder > 0) sfx_play_at(SFX_THUNDER, (1.05f - g_wx.thunder) * 14 + (in ? 12 : 0));
}

void clock_tick(void) {
  clock_weather_tick();
  if (++sub < 60) return;
  sub = 0;
  if (++H.clock >= 1440) { H.clock = 0; H.day++; }
}

/* data z kalendarza gry (10 października 1932 był poniedziałkiem) */
const char *clock_date_text(void) {
  static char b[64];
  static const char *const D[7] = {"poniedziałek", "wtorek", "środa", "czwartek", "piątek", "sobota", "niedziela"};
  static const char *const M[12] = {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca", "lipca", "sierpnia", "września", "października", "listopada", "grudnia"};
  static const int L[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int n = (tycoon_active() ? 365 + 152 + tycoon_day() : 282 + H.day) - 1, y = 1932 + n / 365, d = n % 365, m = 0;
  while (d >= L[m]) d -= L[m++];
  snprintf(b, sizeof b, "%s, %d %s %d", D[((n - 282) % 7 + 7) % 7], d + 1, M[m], y);
  return b;
}
int clock_hour(void) { return H.clock / 60; }
const char *clock_text(void) {
  static char b[16];
  snprintf(b, sizeof b, "%02d:%02d", H.clock / 60, H.clock % 60);
  return b;
}
/* przewiń do najbliższego wystąpienia godziny h:00; zwraca liczbę przespanych minut */
int clock_sleep_until(int h) {
  int target = ((h % 24) + 24) % 24 * 60;
  int d = target - H.clock;
  if (d <= 30) d += 1440;
  H.clock += d;
  while (H.clock >= 1440) { H.clock -= 1440; H.day++; }
  sub = 0;
  clock_update_env();
  city_relight();
  return d;
}

/* godziny otwarcia wg rodzaju lokalu (szyld SIGN_TEXT); przedział może przechodzić przez północ */
static const struct { int sign, open, close; } HOURS[] = {
  {0, 6, 18},   /* piekarnia */
  {1, 8, 20},   /* delikatesy */
  {3, 10, 19},  /* lombard */
  {6, 7, 21},   /* trafika */
  {7, 8, 20},   /* apteka */
  {9, 15, 3},   /* pub */
  {10, 11, 24}, /* restauracja hotelowa */
  {12, 7, 20},  /* sklep spożywczy */
  {13, 11, 2},  /* chop suey */
  {14, 9, 21},  /* herbaciarnia */
  {15, 9, 18},  /* narzędzia Gina */
};
int shop_hours(int sign, int *open, int *close) {
  for (unsigned i = 0; i < sizeof HOURS / sizeof HOURS[0]; i++)
    if (HOURS[i].sign == sign) { *open = HOURS[i].open; *close = HOURS[i].close; return 1; }
  *open = 0; *close = 24;
  return 0;
}
int shop_is_open(int sign) {
  int o, c, h = clock_hour();
  shop_hours(sign, &o, &c);
  if (c > 24) c -= 24;
  if (o < c) return h >= o && h < c;
  return h >= o || h < c; /* przez północ */
}
