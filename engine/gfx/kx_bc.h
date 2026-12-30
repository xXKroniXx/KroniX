/* KroniX Engine — kompresja tekstur BC3 i BC5 w locie (S3TC / RGTC): ta sama tekstura zajmuje na karcie cztery razy mniej (kolor + alfa) albo dwa razy mniej (normalne).
 * Jakość: osie główne bloku i poprawka najmniejszych kwadratów. Funkcje nie mają stanu, więc działają w wielu wątkach (kx_parallel). */
#ifndef KX_BC_H
#define KX_BC_H
#include <stdint.h>
#include <stddef.h>
void kx_bc_init(void);                                         /* tablice pomocnicze: raz, przed wątkami */
size_t kx_bc_size(int w, int h);                               /* bajty obrazu (16 na blok 4x4) */
void kx_bc3(const uint8_t *rgba, int w, int h, uint8_t *out);  /* kolor BC1 + alfa BC4 */
void kx_bc5(const uint8_t *rg, int w, int h, uint8_t *out);    /* dwa niezależne kanały BC4 */
void kx_bc3_decode(const uint8_t *in, int w, int h, uint8_t *rgba); /* do pomiaru błędu */
#endif
