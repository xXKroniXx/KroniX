/* Kolej nadziemna: wspólne dane ruchu (kolej.c) i brył (kolej_geo.c). Osie, składy i rozkład liczy silnik (kx_rail), podłogi i drzwi: kx_level.
 * Układ poprzeczny: lat > 0 po prawej od kierunku osi; wysokości od główki szyny. */
#ifndef KOLEJ_H
#define KOLEJ_H
#include "miasto.h"
#include "kx_rail.h"
#include "kx_level.h"

#define KO_TR 1.05f    /* oś toru od osi estakady */
#define KO_FLR 0.50f   /* podłoga wagonu i peron */
#define KO_P0 1.89f    /* krawędź peronu */
#define KO_P1 4.40f    /* plecy peronu */
#define KO_HP 12.2f    /* pół długości peronu */
#define KO_DK 2.55f    /* pół szerokości pomostu z poręczą */
#define KO_S0 3.50f    /* schody: od - do w poprzek */
#define KO_S1 4.36f
#define KO_COL 3.62f   /* słupy tuż za krawężnikiem */
#define KO_LIFT 3.72f  /* główka szyny nad ulicą */
#define KO_SLOPE 0.62f
#define KO_LAND 0.9f   /* spocznik w połowie schodów */
#define KO_NCAR 3
/* wagon */
#define KW_L 3.30f
#define KW_W 0.78f
#define KW_IN 0.73f
#define KW_DX 2.05f    /* drzwi: środek i pół szerokości */
#define KW_DW 0.34f
#define KW_TOP 1.80f

typedef struct { float run, y0, foot; u8 ok; } KStair;              /* y0: peron u góry, foot: chodnik u dołu */
typedef struct { short axis; u8 side /* bity: 1 prawy, 2 lewy peron */, term; float s, x, z, dx, dz, y; const char *name, *at; KStair st[2][2]; /* [0 lewy, 1 prawy][0 ku początkowi osi, 1 ku końcowi] */ } KSta;
typedef struct { short axis, sta; u8 over /* 1 w pasie innego toru, 2 łuk */, open /* bity: bez poręczy z lewej, z prawej */; float s0, s1, x, z; } KPc;
typedef struct { short axis, sta; float s, x, z, lat[2], gy[2]; } KBent; /* lat[0] < 0 lewy słup, lat[1] prawy; 0 = brak */
typedef struct { int nsta, npc, nbent, nax; KSta sta[32]; KPc *pc; KBent *bent; KxRail R; KxLevel *lv; float e0[4], e1[4]; } Kolej;
extern Kolej Ko;

static inline V3 ko_at(const KxrlPt *q, float lat, float y) { return v3(q->x - q->dz * lat, q->y + y, q->z + q->dx * lat); }
void ko_pt(const KSta *s, float u, float lat, KxrlPt *p);           /* punkt osi u jednostek od środka stacji */
float ko_stair_y(const KStair *t, float u);                        /* wysokość schodów u jednostek od peronu */

/* kolej.c */
void kol_plan(void);
void kol_scan(KxColl *c);
int kol_ground(float x, float y, float z, float *g);               /* podłoga nad ulicą, na której się tu stoi; 1 = jest */
int kol_level(float x, float y, float z);                          /* 1 = stoi na estakadzie, peronie, schodach albo w wagonie */
int kol_resolve(float *x, float *z, float y, float r);
int kol_ray(V3 a, V3 b, KxRayHit *h);
int kol_roof(float x, float y, float z);                           /* 1 = coś nad głową, 2 = w wagonie */
void kol_update(void);
void kol_draw(void);
void kol_dry(void);
int kol_line(int ax, float (*o)[2], int max); /* linia na plan miasta */
void auto_pane_wet(float v, int seed, int on);
int kol_use(void);                                                 /* E: siada w wagonie albo na ławce */
const char *kol_prompt(void);
const char *kol_info(void);                                        /* tablica: kierunek i czas do odjazdu */
void kol_station(int i, int side, float *x, float *y, float *z, float *yaw);
void kol_debug(void);
void kol_skip(float sec);
int kol_var(const char *n);
int kol_bot(int goal);
int kol_people_push(float *x, float *z, float y, float r);
/* kolej_geo.c */
void kol_build(float x0, float z0, float x1, float z1, int lev);
void kol_models(void);
enum { KM_BODY, KM_IN, KM_GLASS, KM_DOOR, KM_DGLASS, KM_FAR, KM_N };
extern GMesh ko_mesh[KM_N];
#endif
