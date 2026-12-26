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
/* Cała droga po kaflach z wagami (przechodnie, zwierzęta, pojazdy na parkingu): okno 97×97 wokół startu.
 * cost(ctx,x,z) = koszt wejścia na kafel 1..15, 0 = zajęty. Cel poza oknem albo nieosiągalny: prowadzi do najbliższego mu
 * osiągalnego kafla. out = pary x,z kolejnych kafli (bez startu, najwyżej max par); zwraca ich liczbę. */
#define KXN_P 48
int kxn_grid_path(int (*cost)(void *ctx, int x, int z), void *ctx, int sx, int sz, int gx, int gz, short *out, int max);
/* Graf: odległości wszystkich węzłów od punktu leżącego na odcinku `edge` w odległości `s` od jego początku.
 * Odcinki i: (a[i*stride], b[i*stride]) i długość len[i]; indeksy typu short, stride liczony w short-ach. */
void kxn_graph_dist(int nnode, int nedge, const short *a, const short *b, int stride, const float *len, int edge, float s, float *dist);
/* Obchodzenie obróconych prostopadłościanów (auta, stoły, skrzynie): najkrótsza droga po ich narożnikach.
 * Pudła podaje się już powiększone o promień postaci. (fx,fz) = kierunek długiej osi, hl/hw = połowy boków.
 * Wynik: następny punkt, do którego idzie się w linii prostej (cel, gdy nic nie zasłania). Zwraca 1, gdy droga istnieje;
 * 0 = cel zamknięty między pudłami (prowadzi możliwie blisko). free(ctx,x,z) = 0 odrzuca narożnik w ścianie (może być NULL). */
#define KXN_BOXES 10
typedef struct { float x, z, fx, fz, hl, hw; } KxnBox;
int kxn_box_step(const KxnBox *b, int n, float sx, float sz, float gx, float gz, int (*free_)(void *ctx, float x, float z), void *ctx, float *nx, float *nz);
#ifdef __cplusplus
}
#endif
#endif
