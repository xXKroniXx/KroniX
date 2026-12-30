/* KroniX Engine — neony z giętych rurek szklanych zamiast obrazka z poświatą.
 *
 * Litery są jednokreskowe, tak jak gnie je szklarz: łamane z zaokrąglonymi rogami, które moduł zamienia na prawdziwe rurki (LOD 0) albo na wstążki
 * zwrócone do oka, które nigdy nie są cieńsze od piksela (LOD 1, z daleka). Rurka świeci w shaderze: jasny rdzeń i barwny brzeg, w dzień zostaje matowe szkło.
 * Mruganie i biegnące żarówki liczy karta z jednej liczby w wierzchołku, więc żywy szyld nie wymaga przebudowy siatki. Światło na ścianę i chodnik daje r_lamps.
 *
 *   KxneTube t = {0xFFFF4A22, 0.011f, 0, 0, 0};
 *   kxne_text(o, "HOTEL", srodek, prawo, gora, 0.30f, &t);       // napis poziomy, środek w punkcie
 *   kxne_stack(o, "HOTEL", srodek, prawo, gora, 0.30f, 0.08f, &t); // litery jedna pod drugą
 *   kxne_frame(o, srodek, prawo, gora, szer, wys, promien, &t);  // ramka z zaokrąglonymi rogami
 *   kxne_bulbs(o, punkt_a, punkt_b, na_zewnatrz, odstep, 0.03f, 0xFFFFE0A0, 1, lod); // rząd żarówek, 1 = biegnące światełka
 * Przód napisu patrzy w stronę prawo x gora. */
#ifndef KX_NEON_H
#define KX_NEON_H
#include "render.h"
typedef struct {
  uint32_t col;  /* barwa światła, sRGB */
  float r;       /* promień rurki */
  int paint;     /* 1 = nie świeci: litera malowana albo blaszana (tło pod rurką), pędzlem ustawionym przez mb_paint */
  float blink;   /* 0 = świeci równo, (0, 1) = zepsuta rurka przygasa seriami; każdy szyld inną liczbę. To samo liczy kxne_flicker */
  int lod;       /* 0 rurki, 1 wstążki */
} KxneTube;
float kxne_width(const char *s, float h); /* szerokość napisu o wysokości h */
void kxne_text(MB *o, const char *s, V3 at, V3 right, V3 up, float h, const KxneTube *t);
void kxne_stack(MB *o, const char *s, V3 at, V3 right, V3 up, float h, float gap, const KxneTube *t);
void kxne_path(MB *o, V3 at, V3 right, V3 up, const float *xy, int n, int closed, float round, const KxneTube *t); /* dowolny kształt: n punktów (x, y) w jednostkach świata */
void kxne_frame(MB *o, V3 at, V3 right, V3 up, float w, float h, float round, const KxneTube *t);
void kxne_bulbs(MB *o, V3 a, V3 b, V3 out, float step, float r, uint32_t col, int chase, int lod);
float kxne_flicker(float time, float blink); /* jasność mrugającej rurki teraz (do r_lamp_dim); shader liczy to samo */
#endif
