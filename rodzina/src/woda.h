/* Woda w mieście (woda.c) */
#ifndef WODA_H
#define WODA_H
#define MAXLAD 96
typedef struct { float x, z, nx, nz; } WaLadder; /* punkt na krawędzi nabrzeża i kierunek na ląd */
void woda_scan(void);
void woda_tile_geo(int x, int z, int lod);
void woda_wet(Vert *v, float level); /* przyciemnia wierzchołek gruntu, który oblewają fale */
int woda_deck(int c);
int woda_tile(int x, int z);
const WaLadder *woda_ladders(int *n);
extern float *g_shore; extern int g_shoreW, g_shoreH; /* obniżenie narożników kafli przy łagodnym brzegu */
/* mur nabrzeża pod koroną: jak daleko do wody i w którą stronę */
int woda_wall(float x, float z, float *nx, float *nz, float *depth);
int woda_barrier(float x, float y, float z, float *nx, float *nz, float *depth); /* mur od strony wody i balustrada mostu */
int woda_kind(int x, int z);        /* 0 ląd, 1 staw, 2 rzeka, 3 jezioro */
/* plywanie.c: bohater w wodzie, tonące auta, łodzie i ptactwo, odgłosy brzegu */
int car_afloat(int i);
void plyw_leave_car(int i);
void auta_woda(float dt);
#endif
