/* KroniX Engine — wykrywacz przeskoków: czy coś zmienia się na oczach gracza, gdy świat się doczytuje.
 *
 * Kamera i czas stoją, świat pracuje (strumieniowanie, wnętrza, poziomy szczegółowości), a dwa kadry z tego samego miejsca porównuje się kaflami.
 * Wszystko, co je różni, to przeskok. Najgorsze miejsca trafiają do plików (przed | po), a suma mówi, czy zmiana w silniku coś poprawiła.
 *
 *   KxPop p; kxpop_begin(&p, "skoki"); dla każdego kroku trasy: ustaw kamerę, narysuj, kxpop_before(&p); popracuj kilka klatek, narysuj, kxpop_after(&p, "opis kroku");
 *   kxpop_end(&p);   raport na stdout i skoki_0.bmp, skoki_1.bmp, ... */
#ifndef KX_POP_H
#define KX_POP_H
#include <stdint.h>
enum { KXPOP_TOP = 8, KXPOP_B = 8 /* bok kafla w pikselach */ };
typedef struct { float v, area; int step, bx, by; char tag[64]; uint8_t *img; } KxPopHit;
typedef struct { const char *name; int w, h, n; uint8_t *a, *b; double sum; int bad; float worst; KxPopHit top[KXPOP_TOP]; } KxPop;
void kxpop_begin(KxPop *p, const char *name);
void kxpop_before(KxPop *p);
float kxpop_after(KxPop *p, const char *tag); /* siła przeskoku: suma zmian kafli powyżej progu w % kadru */
void kxpop_end(KxPop *p);
#endif
