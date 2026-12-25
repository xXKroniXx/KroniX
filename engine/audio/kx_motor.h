/* KroniX Engine — głos silnika spalinowego i jazdy, liczony na żywo.
 * Każdy cylinder zapala osobno (z nierównością), impuls idzie przez kolektor i rurę wydechową (linia opóźniająca z odbiciem), a do tego dochodzą
 * ssanie, klepanie zaworów, wycie przekładni o prostych zębach, rozrusznik i strzały w tłumik przy odjęciu gazu. Bez próbek z dysku. */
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
typedef struct {
  KxMotorSpec s; KxMotorIn t, c; int used;
  double cyc, tap, gph, sph; unsigned rng; int fired; float amp, p1[2], p2[2], ref[2], hp, hpx, hp2, hp2x, lp1, lp2, bz1, bz2, in1, in2, inEnv, tk, tk1, tk2, out1, stEnv, jit;
  float line[2][KXMO_PIPE]; int w;
  float cPipe, cM, cOut, cAtk, cDec, bb1, bb2; int tick; /* współczynniki filtrów przeliczane co kilkadziesiąt próbek */
} KxMotor;
float kxmo_sample(KxMotor *m);

/* opony, wiatr i nawierzchnia pod autem gracza */
typedef struct { float skid, roll, rough, wet, wind, gain, cut; } KxRoadIn; /* poślizg 0..1, prędkość [m/s], szorstkość drogi 0..1, mokro 0..1, pęd powietrza 0..1 */
typedef struct { KxRoadIn t, c; unsigned rng; float a1, a2, b1, b2, l1, l2, h1, w1, w2, f1, f2, lfo, flut, fl, o1, c1, c2, g1, g2; int tick; float cl, ch, co, cw; } KxRoad;
float kxmo_road(KxRoad *r);
#endif
