/* KroniX Engine — woda: rzeki, stawy, jeziora i morze.
 *
 * Gra opisuje zbiorniki kaflami (kxwa_build): gdzie jest woda, na jakim poziomie, czy brzeg jest murem, czy schodzi łagodnie pod wodę,
 * czy płynie nurt. Moduł liczy z tego pole odległości od brzegu, głębokość, falowanie zależne od otwartości akwenu i nurt omijający ściany.
 *
 * Fale są sumą kilku fal grawitacyjnych (długość wyznacza prędkość) i przyboju biegnącego do plaży. Tę samą funkcję liczy shader
 * (render_woda.h) i procesor (kxwa_h), więc łódź, auto i pływak unoszą się dokładnie na tej wodzie, którą widać.
 *
 *   kxwa_build(kafle, w, h, x0, z0);            raz, po wczytaniu mapy (działa też bez grafiki)
 *   kxwa_update(dt, wiatr, kierunek);           co krok logiki
 *   r_water(czas_między_krokami);               w rysowaniu świata, po zwykłych siatkach (przed szkłem dorysuje się samo)
 *   kxwa_h / kxwa_n / kxwa_flow / kxwa_bed      dla fizyki i rekwizytów
 *   kxwa_ring(x, z, siła)                       kręgi: krok, kropla, plusk
 *   kxwa_boat(...)                              co klatkę: kilwater i odkos płynącej łodzi */
#ifndef KX_WATER_H
#define KX_WATER_H
#include "render.h"
#include <stdint.h>

enum { KXWA_LAND, KXWA_WATER, KXWA_SOFT /* ląd, który schodzi do wody łagodnie: plaża, trawa */ };
enum { KXWA_STILL, KXWA_RIVER, KXWA_SOURCE, KXWA_SINK }; /* nurt: skąd dokąd */
typedef struct { uint8_t kind, flow, sea /* 1 = duży akwen: fale i przybój */; float level, slope /* szerokość łagodnego brzegu */; } KxWaterTile;

#define KXWA_NW 6     /* fal */
#define KXWA_NRING 12
#define KXWA_NBOAT 6
typedef struct {
  int w, h; float x0, z0, q;            /* pole: q próbek na jednostkę */
  uint8_t *tex;                         /* 2 warstwy RGBA8: [odległość od brzegu, poziom, otwartość, głębokość] [nurt x, nurt z, odległość od łagodnego brzegu, akwen] */
  int gen;                              /* rośnie po każdym zbudowaniu: renderer wysyła mapę ponownie */
  float wave[KXWA_NW][4];               /* kx, kz, faza, amplituda */
  float surf[4];                        /* przybój: liczba falowa, faza, amplituda, siła wiatru */
  float t, wind;
  float ring[KXWA_NRING][4];            /* x, z, wiek, siła */
  float boat[KXWA_NBOAT][8]; int nboat; /* x, z, kierunek x, z; prędkość, długość, szerokość, poziom */
  float river[4], sea[4];               /* barwa rozproszenia i mętność (na jednostkę drogi) */
  uint8_t *blk; int bw, bh;             /* bloki z wodą (odrzucanie) */
  float bs; int8_t *bly;                /* bok bloku i jego poziom * 2 (NULL: wszędzie ok. -1) */
  uint16_t *lv16; float lv0, lv1;       /* poziom lustra w 16 bitach i zakres; NULL = kanał poziomu w tex */
} KxWater;
/* Gotowe pole (duże mapy): gra sama podaje odległość od brzegu i poziom, moduł liczy resztę. Tablice w * h, próbka i leży w x0 + i / q. */
typedef struct {
  int w, h; float x0, z0, q;
  const float *sd, *lv;                 /* odległość od brzegu (> 0 woda), poziom lustra */
  const uint8_t *kind;                  /* bity: 1 duży akwen, 2 brzeg murowany */
  const int8_t *flow; int fw, fh;       /* nurt (x, z) * 60, własna siatka fw * fh na całe pole; NULL = stoi */
  float (*bed)(void *ctx, float x, float z); void *ctx; /* teren pod wodą */
} KxWaterField;
KxWater *kxwa(void);                    /* stan dla renderera; w == 0: brak wody */

void kxwa_build(const KxWaterTile *t, int w, int h, float x0, float z0);
void kxwa_field(const KxWaterField *f);
void kxwa_clear(void);
void kxwa_color(const float *river, const float *sea);
void kxwa_update(float dt, float wind, float dirX, float dirZ);
float kxwa_sd(float x, float z);        /* odległość od brzegu: > 0 na wodzie; daleko od wody bardzo mała */
int kxwa_big(float x, float z);              /* duży akwen (jezioro, morze)? */
float kxwa_level(float x, float z);     /* poziom spokojnej wody */
float kxwa_bed(float x, float z);       /* wysokość dna (na lądzie przy łagodnym brzegu: wysokość brzegu) */
float kxwa_h(float x, float z);         /* powierzchnia razem z falą */
V3 kxwa_n(float x, float z);            /* normalna powierzchni */
void kxwa_flow(float x, float z, float *vx, float *vz);
void kxwa_ring(float x, float z, float k);
void kxwa_boat(float x, float z, float dx, float dz, float speed, float len, float width); /* po kxwa_update, co krok */
#endif
