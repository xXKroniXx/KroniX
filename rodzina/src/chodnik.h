/* Gdzie wolno iść pieszemu: w nowym mieście chodniki i przejścia silnika (kx_walk), w starym kafle. */
#ifndef CHODNIK_H
#define CHODNIK_H
#include "kx_walk.h"
enum { WK_OFF /* grunt, podwórko */, WK_WALK, WK_ZEBRA, WK_ROAD };
void wk_map(void);                          /* po wczytaniu miasta */
int wk_kind(float x, float z);
int wk_wall(float x, float z);              /* pełny kafel (stare miasto; w nowym ściany są w siatce kolizji) */
int wk_place(float x, float z, float r, float *ox, float *oz); /* najbliższe miejsce na chodniku */
int wk_reach(int b, const float door[4]);   /* 1 = do tych drzwi da się dojść chodnikiem */
int wk_round(float x, float z, float dist, int dir, float *ox, float *oz); /* spacer wokół kwartału bez wchodzenia na jezdnię; 0 = nie ma tu chodnika */
int wk_corner(int node, unsigned h, float *x, float *z); /* róg skrzyżowania nowego miasta */
/* droga do (gx,gz) albo do drzwi budynku bld; from: budynek, z którego właśnie wychodzi (-1); *more = 1: to pierwszy odcinek dłuższej drogi */
typedef struct { float x, z, gx, gz, lane /* 0,10..0,26 */; int bld, from, panic; const float *door; } WkAsk;
int wk_path(const WkAsk *q, KxwkPt *o, int max, int *more);
float wk_green(const KxwkPt *p, float x, float z, int ns); /* ile sekund ma jeszcze pieszy na tym przejściu; 99 = bez świateł */
#endif
