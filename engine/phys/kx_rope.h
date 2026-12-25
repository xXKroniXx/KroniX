/* KroniX Engine — miękki wąż, lina, kabel.
 * Verlet z odcinkami o stałej długości i sztywnością na zginanie, zderzenia z ziemią, pudłami i walcami, a do rysowania jedna gotowa rura
 * wyginana kośćmi (r_draw_bones): jedno wywołanie, zero wysyłania siatki w trakcie gry. Uśpiony wąż nie kosztuje nic.
 *   KxRope r; kxrope_init(&r, 22, a, b, dlugosc, promien);
 *   co krok:   kxrope_step(&r, a, b, 1/60.0f, bryly, ile, ziemia, ctx);
 *   co klatkę: kxrope_draw(&r, &siatka, alpha, a_teraz, b_teraz, 0);          siatka = kxrope_mesh(22, 10, kolor, warstwa) */
#ifndef KX_ROPE_H
#define KX_ROPE_H
#include <stdint.h>
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
#define KXR_MAXN 32
typedef struct {
  int n, still;            /* węzły; ile kroków z rzędu wąż leży nieruchomo */
  float len, r;            /* długość swobodna i promień: wolno je zmieniać w trakcie */
  float damp, bend;        /* tłumienie na krok (0.02 żwawo, 0.10 ciężko) i sztywność na zginanie 0..1 */
  float g;                 /* grawitacja w jednostkach świata */
  V3 ta, tb;               /* kierunki wyjścia z obu końców (zera = swobodne) */
  V3 p[KXR_MAXN], o[KXR_MAXN], s[KXR_MAXN]; /* położenie, poprzednie i sprzed ostatniego kroku (do płynnego rysowania) */
} KxRope;
typedef struct { int cyl; V3 c, ax[3], h; } KxrSolid; /* pudło: środek, osie, połówki; walec pionowy: h.x = promień, h.y = pół wysokości */
typedef float (*KxrGround)(void *ctx, float x, float y, float z);

void kxrope_init(KxRope *r, int n, V3 a, V3 b, float len, float radius);
KxrSolid kxrope_box(const M4 *m, V3 mn, V3 mx);       /* pudło mn..mx w układzie macierzy (obrót i przesunięcie) */
KxrSolid kxrope_cyl(V3 base, float radius, float h);
void kxrope_step(KxRope *r, V3 a, V3 b, float dt, const KxrSolid *sol, int nsol, KxrGround ground, void *ctx);
void kxrope_settle(KxRope *r, V3 a, V3 b, int steps, const KxrSolid *sol, int nsol, KxrGround ground, void *ctx); /* od razu ułożony */
float kxrope_tension(const KxRope *r);                /* 1 = na styk, więcej = naciągnięty ponad długość */
GMesh kxrope_mesh(int n, int sides, uint32_t col, int layer);
void kxrope_draw(const KxRope *r, const GMesh *tube, float alpha, V3 a, V3 b, uint32_t tint); /* a, b: końce w tej klatce */
#ifdef __cplusplus
}
#endif
#endif
