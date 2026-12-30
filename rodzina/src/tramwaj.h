/* Tramwaje: pięć linii na zamkniętych pętlach. Osie torów, składy i ruch liczy silnik (kx_rail), szyny kładzie kx_road (kxr_rail), podłogi wagonu trzyma kx_level.
 * Układ wagonu: +x przód, +z prawa strona (tam są drzwi), y = 0 na główce szyny. */
#ifndef TRAMWAJ_H
#define TRAMWAJ_H
#include "miasto.h"
#include "kx_rail.h"
#include "kx_level.h"

#define TR_LIN 5
#define TR_MAX 48          /* wagonów w mieście */
#define TW_L 3.10f         /* pół długości pudła */
#define TW_W 0.69f         /* pół szerokości */
#define TW_IN 0.64f
#define TW_FLR 0.40f       /* podłoga */
#define TW_STP 0.20f       /* stopień */
#define TW_TOP 1.62f       /* dach nad oknami */
#define TW_WIRE 2.86f      /* przewód nad główką szyny */

#define TW_D0 -2.54f       /* tylny pomost: otwarte wejście (środek i pół szerokości) */
#define TW_D1 2.51f        /* przednie drzwi: wyjście */
#define TW_DW 0.29f
#define TW_BH 2.14f        /* przegrody między pomostami a wnętrzem */

typedef struct { float s /* czoło stojącego wagonu */, x, z, dx, dz, y /* środek wagonu */, b /* gdzie się czeka: w prawo od toru */, kb /* krawężnik */, q /* czoło wzdłuż odcinka */; short line, e, node; u8 d, isl /* wysepka między pasami */; char name[56]; } TStop;
typedef struct { float s; short e, node; u8 d, rule; signed char turn; } TSig; /* linia zatrzymania na torze */
typedef struct { const char *name, *cel[2], *szyld[2]; int axis, leg, stop0, nstop, sig0, nsig, ncar; float sa, sb; /* połowa pętli na obu końcach */ } TLine;
typedef struct { KxRail R; TLine line[TR_LIN]; TStop *stop; int nstop; TSig *sig; int nsig; KxLevel *lv; short *at; /* przystanek na końcu odcinka [e * 2 + d] */ } Tram;
extern Tram Tm;
typedef struct { float x, y, z, ang, v, p[26][2]; int np, t; } TBox; /* wagon w okolicy gracza i tor, który zaraz zajmie */

/* tramwaj.c */
void trm_plan(void);                       /* trasy i tory: przed ustawianiem latarń */
int trm_line(int i, float (*o)[2], int max); /* linia na plan miasta */
int trm_dir(const TLine *l, float s);      /* dokąd jedzie wagon w tym miejscu pętli: 0 / 1 = cel[] */
/* tramwaj_ruch.c */
void trm_levels(void);                     /* podłogi i ściany wagonów, po kol_plan */
void trm_scan(KxColl *c);
void trm_update(void);
void trm_draw(void);
int trm_box(const TBox **o);
float trm_side(int e, int dir, int lane, float s); /* o ile auto omija wysepkę przystanku */
int trm_hero(void);                        /* wagon, w którym stoi gracz, albo -1 */
int trm_use(void); const char *trm_prompt(void); const char *trm_info(void);
int trm_people_push(float *x, float *z, float y, float r);
int trm_src(int i, float *x, float *y, float *z, float *v, float *turn, int *in); /* źródło dźwięku */
int trm_dry(int i, KxrlPose *p);
void trm_debug(int n, char **t); int trm_var(const char *n); int trm_bot(int goal);
/* tramwaj_geo.c */
enum { TM_BODY, TM_IN, TM_GLASS, TM_DOOR, TM_DGLASS, TM_POLE, TM_FAR, TM_N };
extern GMesh tr_mesh[TM_N], tr_sign[TR_LIN][2];
void trm_models(void);
void trm_build(float x0, float z0, float x1, float z1, int lev); /* przewody, wysepki i słupki przystanków */
#endif
