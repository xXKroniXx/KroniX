/* KroniX Engine — szukanie drogi: po siatce kafli (okno wokół postaci) i po grafie ulic. Bez alokacji. */
#ifndef KX_NAV_H
#define KX_NAV_H
#ifdef __cplusplus
extern "C" {
#endif
/* Siatka: pierwszy krok najkrótszej drogi z (sx,sz) do (gx,gz). Szuka w oknie 49×49 wokół startu, więc koszt
 * nie zależy od wielkości mapy. solid(ctx,x,z) = 1, gdy kafel zajęty (także poza mapą); cel może być zajęty.
 * Zwraca 1 i kafel następnego kroku albo 0 (brak drogi, cel poza oknem, już na miejscu). */
#define KXN_R 24
int kxn_grid_step(int (*solid)(void *ctx, int x, int z), void *ctx, int sx, int sz, int gx, int gz, int *nx, int *nz);
/* Graf: odległości wszystkich węzłów od punktu leżącego na odcinku `edge` w odległości `s` od jego początku.
 * Odcinki i: (a[i*stride], b[i*stride]) i długość len[i]; indeksy typu short, stride liczony w short-ach. */
void kxn_graph_dist(int nnode, int nedge, const short *a, const short *b, int stride, const float *len, int edge, float s, float *dist);
#ifdef __cplusplus
}
#endif
#endif
