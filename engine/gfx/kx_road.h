/* KroniX Engine — drogi: sieć ulic jako krzywe z przekrojem (pasy, zatoka, krawężnik, chodnik, pas zieleni).
 *
 * Z jednego opisu powstaje wszystko, co musi się zgadzać: siatka jezdni i chodników, skrzyżowania z zaokrąglonymi narożnikami, linie, przejścia,
 * tor jazdy każdego pasa, łuki skrętów, wysokość gruntu pod kołem i odpowiedź na pytanie „co jest w tym punkcie”. Pasy nigdy się nie rozjeżdżają
 * z tym, co widać, bo nie ma drugiego opisu.
 *
 *   KxRoads r = {0}; r.node = ...; r.edge = ...; r.pt = ...; r.prof = ...; r.h = wysokość_terenu;
 *   kxr_init(&r);                                    długości, skrzyżowania, siatka wyszukiwania
 *   kxr_emit(&r, &mb, x0, z0, x1, z1, lod, styl, ctx);   geometria kwartału (do KxStream)
 *   kxr_query(&r, x, z, &q);                         q.kind, q.edge, q.s, q.lat, q.y
 *   kxr_lane(&r, e, dir, pas, s, &x, &y, &z, &dx, &dz);  tor pasa ruchu
 *   kxr_turn(&r, &t, e, dir, pas, ne, nd, npas); kxr_turn_pt(&t, s, ...);   łuk przez skrzyżowanie
 *
 * Skrzyżowanie ma jeden dokładny obrys: z niego są siatka, odpowiedź kxr_query i brzeg gruntu (kxr_out). Boczna ulica z innej nawierzchni dochodzi
 * do krawędzi głównej, a tam, gdzie zmienia się przekrój, jezdnia i chodnik zwężają się łagodnie.
 *
 * Teren (r.h) jest poziomem chodnika i pobocza; jezdnia z krawężnikiem leży KXR_CURB niżej. Ruch prawostronny; „prawo” = (-dz, dx). */
#ifndef KX_ROAD_H
#define KX_ROAD_H
#include "render.h"
#include <stdint.h>

#define KXR_CURB 0.085f
typedef struct { uint8_t lanes; float lane, park, med, walk, sh; uint8_t curb, paint; } KxrProf; /* pasy w jedną stronę (0 = jeden wspólny), szerokości; paint: 0 brak linii, 1 oś przerywana, 2 oś podwójna */
typedef struct { float x, z; } KxrPt;
typedef struct { short a, b; uint8_t prof, flags; int p0, n; float len, ta, tb; } KxrEdge; /* ta, tb: gdzie zaczyna się i kończy odcinek poza skrzyżowaniami */
typedef struct { float x, z; uint8_t sig, deg; int c0; } KxrNode;                            /* c0: pierwszy narożnik; ramiona w kolejności kąta */
typedef struct { short e; uint8_t kind; float s0, s1, y0, y1, hump; } KxrBridge;
typedef struct {            /* ramię skrzyżowania i narożnik między nim a następnym ramieniem */
  short e; uint8_t end;     /* odcinek i jego koniec przy tym skrzyżowaniu (0 = a, 1 = b) */
  uint8_t kind;             /* narożnik: 0 brak (prosto), 1 wypukły łuk, 2 zewnętrzny łuk zakrętu, 3 ślepy koniec */
  float ang, ux, uz;        /* kierunek od środka skrzyżowania */
  float x, z, r, ox, oz, tx, tz, t2x, t2z; /* przecięcie krawężników, promień, środek łuku, punkty styczności */
  float qx, qz;             /* przecięcie zewnętrznych krawędzi chodników */
  float rk; int p0, pn;     /* skala promienia (krótkie odcinki); punkty narożnika w jin i jou */
} KxrArm;
typedef struct KxRoads {
  KxrProf *prof; int nprof;
  KxrNode *node; int nnode;
  KxrEdge *edge; int nedge;
  KxrPt *pt; int npt;
  KxrBridge *br; int nbr;
  float (*h)(void *ctx, float x, float z); void *ctx;
  /* liczone przez kxr_init */
  KxrArm *arm; int narm;
  float *S; KxrPt *T;       /* droga i kierunek (uśredniony) w punktach */
  int *cell, *list; int cw, ch; float cs; /* siatka wyszukiwania: odcinki łamanych i skrzyżowania */
  short *br0;               /* pierwszy most odcinka albo -1 */
  KxrPt *jin, *jou; float *jrad; int ntight; /* obrys skrzyżowań: krawężnik, zewnętrzny brzeg chodnika, zasięg od środka; odcinki za krótkie na oba skrzyżowania */
  struct KxrIsle *isle; int nisle; short *isle0; /* wysepki na skrzyżowaniach (kxr_isles): pierwsza wysepka węzła, isle0[nnode] = koniec */
  void *np; int *np0; /* miejsca bez parkowania (kxr_nopark), po odcinkach */
  struct KxrRail *rail; int nrail; int *rail0; /* kawałki torów na odcinkach i skrzyżowaniach (kxr_rail) */
} KxRoads;

enum { KXR_NONE, KXR_ROAD, KXR_PARK, KXR_CROSS /* przejście dla pieszych */, KXR_JUNCTION, KXR_MEDIAN, KXR_WALK, KXR_SHOULDER };
typedef struct { uint8_t kind, bridge; short edge, node; float s, lat /* + = prawa strona */, y /* powierzchnia */, d /* odległość od krawędzi jezdni, <0 w środku */, out /* od zewnętrznego brzegu chodnika lub pobocza, <0 w środku */, dx, dz; } KxrHit;

/* wygląd: gra wybiera warstwy tekstur i barwy dla odcinka (albo skrzyżowania: e = najważniejsze ramię) */
typedef struct {
  short road, walk, curb, lawn, paint, med; uint32_t croad, cwalk, ccurb, clawn, cline, caxis;
  float uroad, uwalk;       /* skala tekstury na jednostkę */
  float lawnw;              /* szerokość pasa trawy między krawężnikiem a chodnikiem (0 = brak) */
  uint8_t tram, zebra, wear; /* tory: ustawia silnik tam, gdzie leżą szyny; pasy: 0 brak, 1 dwie linie, 2 zebra; wear: zużycie 0..255 */
  uint8_t detail;           /* ślady życia na jezdni: łaty, pęknięcia, studzienki, kratki, olej (0 = brak, 255 = stara, połatana ulica) */
  uint8_t loose;            /* nawierzchnia sypka (żwir, ziemia): na styku z inną przechodzi miękko; twarde dzieli kamienny próg */
  short rail, setts; uint32_t csetts; /* stal szyn i studzienek; bruk w torowisku (0 = szyny wprost w jezdni) */
} KxrStyle;
typedef void (*KxrStyleFn)(void *ctx, const KxRoads *r, int e, KxrStyle *s);

void kxr_init(KxRoads *r);
void kxr_free(KxRoads *r);
float kxr_half(const KxrProf *p);           /* pół jezdni */
float kxr_full(const KxrProf *p);           /* pół pasa drogowego (z chodnikiem i poboczem) */
void kxr_pt(const KxRoads *r, int e, float s, float *x, float *z, float *dx, float *dz); /* oś odcinka; kierunek a -> b, gładki */
float kxr_y(const KxRoads *r, int e, float s, float lat);   /* poziom terenu (chodnika) na drodze, z mostami */
int kxr_near(const KxRoads *r, float x, float z, float maxd, float *s, float *lat); /* najbliższy odcinek albo -1 */
float kxr_out(const KxRoads *r, float x, float z);     /* odległość od zewnętrznego brzegu chodnika lub pobocza (< 0: w pasie drogowym), najwyżej 1 */
int kxr_near_mask(const KxRoads *r, float x, float z, float maxd, uint32_t profs, float *s, float *lat); /* tylko odcinki o przekrojach z maski (bit = numer przekroju) */
int kxr_query(const KxRoads *r, float x, float z, KxrHit *q);  /* 0 = poza drogą */
int kxr_corner(const KxRoads *r, int arm, float f, KxrPt *out); /* chodnik za rogiem, od ramienia arm do następnego: do 8 punktów; f: 0 krawężnik, 1 ściany */
const KxrBridge *kxr_bridge(const KxRoads *r, int e, float s);
/* ruch */
int kxr_lanes(const KxRoads *r, int e);      /* pasy w jedną stronę (co najmniej 1) */
float kxr_tram_off(const KxRoads *r, int e);  /* oś toru tramwajowego od osi ulicy */
/* szyny w jezdni: gra podaje oś toru gęstymi punktami (x, z co stride liczb), a silnik sam dzieli ją na odcinki i skrzyżowania i kładzie bruk ze szynami dokładnie na ich
 * nawierzchni. Zwraca, ile punktów wypadło poza jezdnią (0 = tor cały na ulicy). Wołać po kxr_init, przed kxr_emit. */
int kxr_rail(KxRoads *r, const float *p, int stride, int n, int closed);
/* wysepki na dużych skrzyżowaniach: silnik sam znajduje miejsca, przez które nie prowadzi żaden tor jazdy, skręt ani szyny, i wpisuje w nie obrys w krawężniku.
 * body: pół szerokości auta z zapasem; big: od jakiego średniego cofnięcia ramion skrzyżowanie jest „duże”. Wołać po kxr_rail, przed kxr_emit.
 * Omijają je skręty z właściwych pasów i łagodniejsze niż 135 stopni; na takim skrzyżowaniu gra nie powinna puszczać innych. */
enum { KXR_ISR = 24 };
typedef struct KxrIsle { float x, z, r[KXR_ISR], mean; short node; } KxrIsle; /* r[k]: promień w kierunku kąta k / KXR_ISR obrotu (x = cos, z = sin) */
int kxr_isles(KxRoads *r, float body, float big);
int kxr_has_rail(const KxRoads *r, int e);   /* 1 = w odcinku leżą szyny */
float kxr_lane_off(const KxRoads *r, int e, int lane); /* 0 = przy osi */
void kxr_lane(const KxRoads *r, int e, int dir, int lane, float s, float *x, float *y, float *z, float *dx, float *dz); /* s od początku w kierunku jazdy */
typedef struct { float p[4][2], len; float s[17]; short e, ne; uint8_t dir, nd; float y0, y1; } KxrTurn;
void kxr_turn(const KxRoads *r, KxrTurn *t, int e, int dir, int lane, int ne, int nd, int nlane);
void kxr_turn_pt(const KxRoads *r, const KxrTurn *t, float s, float *x, float *y, float *z, float *dx, float *dz);
float kxr_stop(const KxRoads *r, int e, int dir);  /* położenie linii zatrzymania od początku odcinka w kierunku jazdy */
/* geometria; lod 0 pełna, 1 bez krawężników i drobiazgów, 2 sama wstęga */
/* odcinki krawężnika bez parkowania (przystanek, wjazd): znika malowana zatoka, a yellow maluje krawężnik na żółto. side: 1 = prawa strona, -1 lewa; s od punktu a */
typedef struct { short e; signed char side; uint8_t yellow; float s0, s1; } KxrNoPark;
void kxr_nopark(KxRoads *r, const KxrNoPark *p, int n); /* całość naraz, po kxr_init, przed kxr_emit */
/* gdzie droga zachodzi na inną, która się z nią nie łączy (głębiej niż m): do sprawdzania mapy; who: 1 + odcinek albo -1 - skrzyżowanie. Zwraca liczbę miejsc. */
int kxr_conflicts(const KxRoads *r, float m, float (*at)[2], int (*who)[2], int max);
float kxr_lawn(const KxRoads *r, float x, float z, KxrStyleFn style, void *ctx); /* jak głęboko punkt leży w pasie trawy (przy krawężniku albo na wysepce); <= 0: poza nim */
void kxr_emit(const KxRoads *r, MB *o, float x0, float z0, float x1, float z1, int lod, KxrStyleFn style, void *ctx);
#endif
