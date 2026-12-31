/* KroniX Engine — przycięty żywopłot z odcinków, bez szpar na łączeniach.
 * Przekrój wszystkich odcinków jednego żywopłotu jest prostopadły do wspólnego kierunku (dx, dz), więc odcinki stykają się co do punktu nawet wtedy,
 * gdy teren albo chodnik lekko je przesuwa. Wolne końce i narożniki są zaokrąglone: dwa żywopłoty, które spotykają się w jednym punkcie, schodzą się bez szpary pod każdym kątem. */
#ifndef KX_HEDGE_H
#define KX_HEDGE_H
#include "render.h"
typedef struct { int layer; uint32_t col, twig; } KxHedge; /* warstwa z liśćmi (dolne 0.7 pełne ściany, góra: gałązki z przezroczystością), barwa ścian i gałązek */
/* odcinek p..q (y = grunt). h: wysokość, gr: grubość (1 = 0.36), lev: 0 z bliska, 1 z daleka, konce: bit 0 zaokrąglić początek, bit 1 koniec,
 * s0: długość żywopłotu przed tym odcinkiem (wzór liści idzie bez przeskoku) */
void kxhg_piece(MB *o, const KxHedge *h, V3 p, V3 q, float hh, float gr, int lev, int konce, float s0, float dx, float dz);
#endif
