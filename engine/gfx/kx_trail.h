/* KroniX Engine — ślady na ziemi: hamowanie, koleiny w śniegu i błocie. Każdy „tor” (np. auto×4+koło) dokłada kolejne odcinki do wspólnego pierścienia,
 * najstarsze znikają. Rysuje się jedną paczką trójkątów (r_mark), więc setki odcinków nic nie kosztują. */
#ifndef KX_TRAIL_H
#define KX_TRAIL_H
#include "render.h"
void kxtr_add(int lane, V3 p, V3 side, float a, const float *rgb); /* p: punkt na ziemi, side: pół szerokości w bok, a: krycie 0..1 (0 = przerwij tor) */
void kxtr_draw(float maxDist);
void kxtr_update(float dt, float fade); /* fade: ułamek krycia tracony na sekundę (deszcz zmywa szybciej) */
void kxtr_clear(void);
#endif
