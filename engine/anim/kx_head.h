/* KroniX Engine — głowa kogoś, kto jedzie w pojeździe (widok z pierwszej osoby).
 * Kamera nie jest przyspawana do nadwozia: przyspieszenia auta działają na głowę na sprężynie, więc przy hamowaniu leci do przodu,
 * w zakręcie na zewnątrz, na krawężniku podskakuje; do tego spojrzenie wyprzedza skręt. Zero alokacji.
 * Układ pojazdu: +x przód, +y góra, +z prawa strona. Jednostki długości takie jak w grze (unit = ile jednostek ma metr). */
#ifndef KX_HEAD_H
#define KX_HEAD_H
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  V3 p, v;             /* wychylenie głowy od miejsca przy zagłówku i jego prędkość */
  float pitch, roll;   /* pochylenie [rad]: pitch + w górę, roll + w prawo */
  float look;          /* o ile spojrzenie wyprzedza skręt [rad], + w lewo */
  V3 vel, acc; int on; /* poprzednia prędkość pojazdu, wygładzone przyspieszenie */
} KxHead;
void kxhd_reset(KxHead *h);
/* vel: prędkość punktu przy głowie w układzie pojazdu; yawRate [rad/s, + w lewo]; steer -1..1 (+ w lewo); amount 0..1 = siła efektu */
void kxhd_update(KxHead *h, V3 vel, float yawRate, float steer, float unit, float amount, float dt);
#ifdef __cplusplus
}
#endif
#endif
