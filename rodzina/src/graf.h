/* Sieć ulic oczami kierowcy: odcinki, pasy, łuki przez skrzyżowania, pierwszeństwo, światła, najkrótsza droga.
 * Pod spodem jest albo opis nowego miasta (kx_road + ulica.c), albo dawny graf miasta z pliku — kod aut nie musi wiedzieć który. */
#ifndef GRAF_H
#define GRAF_H
#include "miasto.h"
#define GR_N 700
#define GR_E 1200
typedef struct { KxrTurn k; float p0[2], p1[2], p2[2], sT /* gdzie zaczyna się łuk */, s0 /* skąd liczy się następny odcinek */, len; int straight, right, left; } Turn;

extern int grN, grE;                      /* skrzyżowania i odcinki; 0 = mapa bez ulic */
extern float edgeL[GR_E];
extern short nodeE[GR_N][6]; extern u8 nodeN[GR_N];
void gr_init(const CityDef *c);           /* c == NULL: brak ulic */
int gr_a(int e); int gr_b(int e);
void gr_node(int n, float *x, float *z);
static inline int edge_end(int e, int dir) { return dir ? gr_a(e) : gr_b(e); }
static inline int gr_out(int e, int n) { return gr_a(e) == n ? 0 : 1; } /* kierunek jazdy przy wyjeździe z n */
char gr_typ(int e);                       /* N zaułek, S boczna, M główna, B bulwar, H szosa, R wiejska, G parkowa */
int lanes_of(int e);
float lane_off(int e, int lane);
float lane_speed(int e, int lane);        /* jak szybko jeździ się tędy przepisowo */
int gr_limit(int e);                      /* mile na godzinę */
int gr_curvy(int e);                      /* oś nie jest prostą */
float gr_half(int e);                     /* pół jezdni */
void edge_pt(int e, int dir, float s, float *x, float *y, float *z, float *dx, float *dz); /* punkt osi, s od początku jazdy */
void lane_pt(int e, int dir, int lane, float s, float *x, float *y, float *z);
void gr_turn(Turn *T, int e, int dir, int lane, int ne, int nd, int nlane);
void gr_turn_at(const Turn *T, float s, float *x, float *z);
int graph_nearest(float x, float y, float z, int *E, float *S);
void gr_dist(int e, float s, float *dist);                                  /* odległości wszystkich skrzyżowań od punktu s (od a) odcinka e */
float gr_via(int e, int d, float s, int ge, float gs, const float *dist);   /* droga do celu, gdy z punktu s (od a) ruszy się w stronę d */
int gr_next(int n, int ge, float gs, const float *dist, int from, float back); /* którym odcinkiem z n najbliżej do celu; back: kara za zawrócenie */
int gr_node_at(float x, float z);         /* skrzyżowanie, w którego obrębie leży punkt, albo -1 */
float gr_stop(int e, int dir);            /* linia zatrzymania */
int gr_rule(int e, int dir);              /* na końcu odcinka: 0 pierwszeństwo, 1 stop, 2 światła, 3 kto pierwszy */
float gr_green(int e, int dir);           /* za ile sekund zapali się czerwone */
int gr_light(int e, int dir);             /* 0 czerwone, 1 żółte, 2 zielone */
#endif
