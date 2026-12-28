/* KroniX Engine — piesi na sieci ulic (kx_road): chodniki po obu stronach, narożniki i przejścia.
 *
 * Droga pieszego powstaje z tej samej geometrii, którą widać, więc nikt nie idzie jezdnią ani po trawniku sąsiada, a przez ulicę
 * przechodzi się tylko po pasach. Koszt jednej trasy to ułamek milisekundy (A* po narożnikach), bez alokacji po kxwk_init.
 *
 *   KxWalk w; kxwk_init(&w, &drogi, pas, ctx);             pas: gdzie i jak chętnie chodzi się przy danym odcinku
 *   KxwkPos a, b; kxwk_near(&w, x, z, 20, 0, &a);            najbliższy chodnik
 *   n = kxwk_route(&w, &a, &b, 0.5f, pkt, 72);             kolejne punkty; kind = jak dojść DO punktu (KXWK_CROSS: pasami ramienia arm)
 *
 * Strona: +1 = prawa, patrząc od początku do końca odcinka. keep 0..1: własny tor człowieka na szerokości chodnika (ruch prawostronny). */
#ifndef KX_WALK_H
#define KX_WALK_H
#include "kx_road.h"

enum { KXWK_WALK, KXWK_CROSS };
typedef struct { short e; signed char side; float s; } KxwkPos;
typedef struct { float x, z; short arm, node; uint8_t kind; } KxwkPt;
/* l0, l1: od osi jezdni do bliższego i dalszego brzegu pasa dla pieszych; cross: ile razy droższe jest przejście w poprzek (0 = nie wolno).
 * Wynik: ile razy droższy jest marsz wzdłuż odcinka (0 = nie chodzi się tędy). */
typedef float (*KxwkStrip)(void *ctx, const KxRoads *r, int e, float *l0, float *l1, float *cross);
typedef struct { float l0, l1, cost, cross; } KxwkEdge;
typedef struct KxWalk {
  const KxRoads *r; KxwkEdge *ed; uint32_t profs;
  short *arm[2], *nodeOf, *prev, *next; /* ramię odcinka przy końcu 0/1; skrzyżowanie ramienia; sąsiednie ramiona */
  float *g; short *from; uint8_t *how; unsigned *mark, gen; int *heap, nheap; float *hf;
} KxWalk;

void kxwk_init(KxWalk *w, const KxRoads *r, KxwkStrip strip, void *ctx);
void kxwk_free(KxWalk *w);
int kxwk_near(const KxWalk *w, float x, float z, float maxd, uint32_t profs, KxwkPos *p); /* profs: maska przekrojów, 0 = wszystkie, którymi się chodzi */
void kxwk_pt(const KxWalk *w, const KxwkPos *p, float f, float *x, float *z);        /* f: 0 przy krawężniku, 1 pod ścianami */
int kxwk_corner(const KxWalk *w, int node, int k, float f, float *x, float *z);      /* k-ty narożnik skrzyżowania; 0 = nie ma */
int kxwk_route(KxWalk *w, const KxwkPos *a, const KxwkPos *b, float keep, KxwkPt *out, int max); /* liczba punktów, 0 = nie ma drogi; za długa urywa się po max */
void kxwk_round(const KxWalk *w, KxwkPos *p, int dir, float dist); /* przesuwa się chodnikiem wokół kwartału, nie schodząc na jezdnię (spacer bez czekania na światłach); dir: +1 ku końcowi odcinka, -1 ku początkowi */
float kxwk_len(const KxWalk *w, int arm);    /* szerokość jezdni na przejściu przez ramię */
#endif
