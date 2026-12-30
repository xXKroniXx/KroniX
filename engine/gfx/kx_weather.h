/* KroniX Engine — pogoda: ciągła oś czasu (pogodnie, chmury, mgła, mżawka, ulewa, burza, śnieg), pory roku,
 * woda i śnieg, które się gromadzą i znikają, błyskawice oraz pełne oświetlenie REnv z pozycji słońca.
 *
 *   KxWeather w = {0};
 *   kxw_catchup(&w, ziarno, godziny, dzienRoku);              // po wczytaniu gry albo przewinięciu zegara
 *   co krok:   kxw_at(ziarno, godziny, dzienRoku, &cel);  kxw_integrate(&w, &cel, minuty, dzienRoku, godzina);
 *              kxw_tick(&w, sekundy);                          // błyskawice; w.thunder > 0 = zagraj grzmot
 *   co klatkę: kxw_env(&w, godzina, dzienRoku, &env);          // niebo, słońce, mgła, mokro, kałuże, śnieg
 *
 * Oś czasu zależy tylko od ziarna i godziny, więc zapis gry nie musi przechowywać pogody. */
#ifndef KX_WEATHER_H
#define KX_WEATHER_H
#include <stdint.h>
#include "render.h"

typedef struct { float cloud, rain, snow, fog, wind, storm; } KxWx; /* wszystko 0..1 */
enum { KXW_CLEAR, KXW_FAIR, KXW_OVERCAST, KXW_FOG, KXW_DRIZZLE, KXW_RAIN, KXW_STORM, KXW_SNOW, KXW_BLIZZARD, KXW_COUNT };
extern const KxWx KXW_PRESET[KXW_COUNT];
extern const char *const KXW_NAME[KXW_COUNT]; /* clear fair overcast fog drizzle rain storm snow blizzard */
int kxw_find(const char *name);               /* -1 = nieznana */

typedef struct {
  KxWx now;
  float wet, puddle, snow;   /* nawierzchnia: wilgoć, kałuże, pokrywa śnieżna */
  float flash;               /* blask błyskawicy w tej chwili */
  float thunder;             /* > 0 tylko w kroku, w którym dochodzi grzmot (głośność) */
  float flashT, thunderT, thunderV, nextT;
  float boltAz, boltSeed, boltV; /* ostatni piorun: kierunek, kształt, jak dobrze go widać */
  uint32_t rng;
} KxWeather;

float kxw_temperature(int doy, float hour);                             /* °C, klimat umiarkowany półkuli północnej */
void kxw_sun(float hour, int doy, float *elevDeg, float dir[3]);        /* położenie słońca (x = wschód, z = południe) */
void kxw_body(float hour, float doy, float dir[3]);                     /* prawdziwy kierunek słońca (x = wschód, y = góra, z = południe), także spod horyzontu */
float kxw_moon(float hour, int doy, float dir[3]);                      /* księżyc: kierunek i faza 0 (nów) .. 1 (pełnia) */
void kxw_sky(const float d[3], const float sun[3], float haze, float rgb[3]); /* barwa czystego nieba w kierunku d (to samo rozpraszanie co w mapie nieba) */
float kxw_night(float hour, int doy);                                   /* 0 dzień .. 1 noc */
void kxw_at(uint32_t seed, double hours, int doy, KxWx *out);           /* pogoda naturalna w danej godzinie gry */
void kxw_integrate(KxWeather *w, const KxWx *target, float minutes, int doy, float hour);
void kxw_catchup(KxWeather *w, uint32_t seed, double hours, int doy);   /* odtwarza ostatnie 16 godzin (wilgoć, kałuże, śnieg) */
void kxw_tick(KxWeather *w, float dt);
void kxw_env(const KxWeather *w, float hour, int doy, REnv *out);
float kxw_leaf_rate(int doy); /* jak obficie sypią się liście z drzew: 0 poza jesienią, 1 w szczycie (druga połowa października) */
void kxw_leaves(int doy, float *turn, float *fall, float *litter); /* pora roku na drzewach zrzucających liście; kxw_env wpisuje to samo do REnv */
float kxw_grip(const KxWeather *w);                                     /* mnożnik przyczepności opon */
#endif
