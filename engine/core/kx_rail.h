/* KroniX Engine — kolej: tory, rozjazdy, blokady odcinków i składy, które same jeżdżą między stacjami (kolej nadziemna, metro, tramwaj, towarowy).
 *
 * Oś toru to łagodzona łamana. Z osi powstają odcinki trasy (leg): kierunek, strona toru i ewentualna zmiana toru na początku. Silnik sam znajduje
 * miejsca, w których trasy jadą po tym samym torze, i te, w których się przecinają, więc dwa składy nigdy się nie spotkają:
 * każdy rezerwuje tylko tyle toru przed sobą, ile potrzebuje na zahamowanie, a na rozjazd wjeżdża dopiero, gdy ma dokąd z niego zjechać.
 *
 *   KxRail R; kxrl_init(&R, &param);
 *   int o = kxrl_axis(&R, pkt, n, 0, 12, wysokosc, ctx, 10);      oś z łukami o promieniu 12
 *   int a = kxrl_leg(&R, o, 0, dl, 1.05f, 0), b = kxrl_leg(&R, o, dl, 0, 1.05f, 24);   tam prawym torem i z powrotem (po 24 zmienia tor)
 *   R.leg[a].next = b; R.leg[b].next = a; kxrl_stop(&R, a, s, stacja, 9);
 *   kxrl_finish(&R); kxrl_train(&R, a, 100, 3); ... kxrl_step(&R, dt); kxrl_car(&R, t, wagon, alfa, &poza);
 *
 * Tramwaj: oś zamknięta biegnie środkiem jednego toru tam i z powrotem (leg z side = 0), a R.t[t].ahead co krok mówi, ile miejsca zostawia ruch uliczny. */
#ifndef KX_RAIL_H
#define KX_RAIL_H
#define KXRL_STEP 0.5f
#define KXRL_STOPS 48
typedef struct { float x, z, y, dx, dz; } KxrlPt;
typedef float (*KxrlH)(void *ctx, float x, float z);
typedef struct { KxrlPt *p; int n, closed; float len; } KxrlAxis;     /* punkty co KXRL_STEP */
typedef struct { int blk; float s0, s1; } KxrlRun;
typedef struct { float s, dwell; int id; } KxrlStop;                   /* s: położenie czoła stojącego składu */
typedef struct { KxrlPt *p; float *v, *tt; int n, closed, next, axis; float len, a0, a1; KxrlRun *run; int nrun; KxrlStop stop[KXRL_STOPS]; int nstop; } KxrlLeg;
enum { KXRL_RUN, KXRL_OPENING, KXRL_OPEN, KXRL_CLOSING, KXRL_READY };
typedef struct {
  int leg, ncar, rev /* skład jedzie tyłem naprzód: kolejność wagonów odwrócona */, state, at /* przystanek, na którym stoi, albo -1 */, hold /* ktoś stoi w drzwiach: gra ustawia co krok */;
  float s, ps, v, door /* 0 zamknięte, 1 otwarte */, tm, idle /* ile stoi poza stacją */, len;
  float ahead;            /* ile wolnej drogi przed czołem widzi gra: światła, auta, ludzie (tramwaj w ulicy); domyślnie bez ograniczeń */
  int held[48], nheld;
} KxrlTrain;
typedef struct { float vmax, acc, brk, alat, car, gap, bogie, clear /* odstęp osi, przy którym składy się ocierają */; int ncar /* najdłuższy skład: dopóki nie zjedzie z łuku, nie przyspiesza (0 = trzy wagony) */; } KxrlPar;
typedef struct KxRail {
  KxrlPar par; KxrlAxis *ax; int nax; KxrlLeg *leg; int nleg; KxrlTrain *t; int nt;
  int nblk, *own, (*conf)[8]; unsigned char *nconf;
} KxRail;
typedef struct { float x, y, z, yaw, slope; } KxrlPose;               /* yaw jak m4_roty: +x wagonu patrzy w stronę jego pierwotnego czoła */

void kxrl_init(KxRail *R, const KxrlPar *par);
void kxrl_free(KxRail *R);
int kxrl_axis(KxRail *R, const float (*v)[2], int n, int closed, float radius, KxrlH h, void *ctx, float smooth); /* wysokość: najwyższy grunt w pobliżu, wygładzony na smooth */
int kxrl_axis_r(KxRail *R, const float (*v)[2], const float *rad, int n, int closed, KxrlH h, void *ctx, float smooth); /* to samo, każdy wierzchołek ma własny promień łuku */
void kxrl_at(const KxrlAxis *a, float s, KxrlPt *o);
float kxrl_near(const KxrlAxis *a, float x, float z, float *lat);     /* położenie na osi najbliżej punktu; lat > 0 po prawej */
int kxrl_leg(KxRail *R, int axis, float s0, float s1, float side, float cross); /* side: odległość toru w prawo od osi; cross > 0: pierwsze tyle jedzie lewym torem, potem zmienia */
int kxrl_stop(KxRail *R, int leg, float s, int id, float dwell, int ncar);      /* s: środek peronu na osi */
void kxrl_finish(KxRail *R);                                           /* po ułożeniu wszystkich tras i przystanków */
int kxrl_train(KxRail *R, int leg, float s, int ncar);                 /* -1 = tor zajęty */
void kxrl_step(KxRail *R, float dt);
void kxrl_leg_at(const KxrlLeg *l, float s, KxrlPt *o);
void kxrl_car(const KxRail *R, int t, int car, float alpha, KxrlPose *o);
float kxrl_eta(const KxRail *R, int leg, int stop, int *train);        /* za ile sekund podjedzie najbliższy skład; 0 = stoi z otwartymi drzwiami, < 0 = nie ma */
int kxrl_next(const KxRail *R, int t);                                 /* numer następnego przystanku na odcinku albo -1 */
#endif
