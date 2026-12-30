/* KroniX Engine — głos silnika spalinowego i jazdy, liczony na żywo.
 * Każdy cylinder oddaje gładki garb ciśnienia (z drobną, stałą dla auta nierównością), garby idą rurą i dwustopniowym tłumikiem, a w odpowiedzi
 * dudnią rama i kabina. Pod gazem wydech się przesterowuje i warczy, przy równej jeździe głos przycicha i mięknie, żeby nie męczył ucha. Do tego szum
 * gazów, ssanie, ciche zawory, przekładnia, rozrusznik i odbicie od domów. Bez próbek z dysku. */
#ifndef KX_MOTOR_H
#define KX_MOTOR_H

typedef struct {
  int cyl, vee;          /* liczba cylindrów; vee = dwa wydechy o nierównym rytmie (bulgot V8) */
  float pipe, muffle;    /* długość rury wydechowej [m], głuchość tłumika: częstotliwość odcięcia [Hz] */
  float rough, valves, whine; /* nierówność biegu, głośność zaworów i przekładni (0..1) */
} KxMotorSpec;
typedef struct {
  int on;                /* 0 zgaszony (wał dobiega), 1 rozrusznik, 2 pracuje */
  float rpm, load;       /* obroty na minutę, obciążenie 0..1 */
  float gear;            /* wycie przekładni: ile razy zębatka szybsza od wału (0 = bieg bezpośredni) */
  float miss;            /* 0..1: gubi zapłony (uszkodzenia, resztka paliwa) */
  float gain, pan, cut;  /* głośność, strona -1..1, odcięcie góry [Hz]: z kabiny i z daleka głucho */
} KxMotorIn;
#define KXMO_PIPE 2048
typedef struct { float x, dx, amp; } KxMoPulse; /* wydech jednego cylindra: gładki garb ciśnienia */
typedef struct {
  KxMotorSpec s; KxMotorIn t, c; int used;
  double cyc, gph, sph; unsigned rng; int fired, tick, w, np;
  KxMoPulse pl[6]; float jit, flow, tk, tk1, tk2, wob, wobT, calm, was, stEnv;
  float ref, sub, dc, dcx, a1, a2, b1, b2, c1, br1, br2, br3, in1, in2, mech, out1, out2; /* pamięć filtrów */
  float bod[3][2], bk[3][3];                                               /* pudła: rama, kabina, tłumik */
  float line[KXMO_PIPE], room[KXMO_PIPE];
  float cA, cB, cC, cOut, cBr; int d0;                                     /* współczynniki przeliczane co kilkadziesiąt próbek */
} KxMotor;
float kxmo_sample(KxMotor *m);

/* klakson elektryczny: membrana w tubie. Dźwięk składa się z kilku harmonicznych pod łagodnym garbem tuby (okolice 900 Hz), bez piłokształtnego jazgotu:
 * membrana rusza się miękko, dochodzi do tonu w parę setnych sekundy i po puszczeniu przycisku od razu cichnie. Dwie trąbki w tercji brzmią pełniej niż jedna. */
typedef struct { float hz, ratio, bright, gain; } KxHornSpec; /* ton niższej trąbki [Hz], stosunek drugiej (1.26 tercja, 0 = jedna trąbka), jasność 0..1, głośność */
typedef struct { KxHornSpec s; int on, tick, keep; float want, cut, pan, ph[2], e, t, jit, a[2][9], hp, hpx, l1, l2, cl; unsigned rng; } KxHorn;
float kxmo_horn(KxHorn *h);

/* opony, wiatr i nawierzchnia pod autem gracza */
typedef struct { float skid, roll, rough, wet, wind, gain, cut; } KxRoadIn; /* poślizg 0..1, prędkość [m/s], szorstkość drogi 0..1, mokro 0..1, pęd powietrza 0..1 */
typedef struct { KxRoadIn t, c; unsigned rng; float a1, a2, b1, b2, l1, l2, h1, w1, w2, f1, f2, lfo, flut, fl, o1, c1, c2, g1, g2; int tick; float cl, ch, co, cw; } KxRoad;
float kxmo_road(KxRoad *r);

/* pociąg: dudnienie wagonów, stukot kół na złączach szyn, wycie przekładni, pisk obrzeży na łuku i klocków przy hamowaniu; stalowa estakada dodaje dzwoniący pogłos */
typedef struct { float v, pull, brake, curve, steel, in, gain, pan, cut; } KxTrainIn; /* prędkość [m/s]; rozruch, hamowanie, łuk, stalowa konstrukcja, słuchacz w wagonie: 0..1 */
typedef struct { KxTrainIn t, c; unsigned rng; double d; float k[6][3], y[6][2], lp1, lp2, l3, hit, hitE, gph, gph2, sq1, sq2, sqA, sqT, br, bA[3], b1, b2, o1, o2, cA, cB, cO; int tick, last[4]; } KxTrain;
float kxmo_train(KxTrain *m);
#endif
