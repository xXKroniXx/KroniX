/* KroniX Engine — wspólna praca na wszystkich rdzeniach (ładowanie: tekstury, siatki, dekodowanie). Bez zależności.
 *   kx_parallel(n, praca, dane);   praca(i, w, dane) dla i = 0 .. n-1; w = numer wątku (0 .. kx_cores()-1), na bufory robocze
 * Wraca, gdy wszystko jest gotowe; wołający też pracuje. Praca nie może wołać OpenGL ani zmieniać wspólnych danych poza swoim i.
 *
 * Praca w tle w czasie gry (strumieniowanie świata): jeden stały wątek bierze zadania po kolei, klatka na nie nie czeka.
 *   static KxTask t; kx_task_start(&t, praca, dane);   ... w następnych klatkach: if (kx_task_done(&t)) ...
 * Na procesorze z jednym rdzeniem zadanie wykonuje się od razu w kx_task_start. */
#ifndef KX_JOBS_H
#define KX_JOBS_H
#define KX_TLS __thread /* zmienna osobna dla każdego wątku */
int kx_cores(void); /* ile wątków użyje kx_parallel (1 .. 8); KX_THREADS=n w środowisku zmienia */
void kx_parallel(int n, void (*fn)(int i, int worker, void *ctx), void *ctx);
typedef struct KxTask { void (*fn)(void *ctx); void *ctx; int state; /* 0 wolne, 1 czeka albo trwa, 2 gotowe */ struct KxTask *next; } KxTask;
void kx_task_start(KxTask *t, void (*fn)(void *ctx), void *ctx);
int kx_task_done(const KxTask *t);
void kx_task_wait(KxTask *t);
#endif
