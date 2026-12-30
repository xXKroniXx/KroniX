/* KroniX Engine — wspólna praca na wszystkich rdzeniach (ładowanie: tekstury, siatki, dekodowanie). Bez zależności.
 *   kx_parallel(n, praca, dane);   praca(i, w, dane) dla i = 0 .. n-1; w = numer wątku (0 .. kx_cores()-1), na bufory robocze
 * Wraca, gdy wszystko jest gotowe; wołający też pracuje. Praca nie może wołać OpenGL ani zmieniać wspólnych danych poza swoim i. */
#ifndef KX_JOBS_H
#define KX_JOBS_H
#define KX_TLS __thread /* zmienna osobna dla każdego wątku */
int kx_cores(void); /* ile wątków użyje kx_parallel (1 .. 8); KX_THREADS=n w środowisku zmienia */
void kx_parallel(int n, void (*fn)(int i, int worker, void *ctx), void *ctx);
#endif
