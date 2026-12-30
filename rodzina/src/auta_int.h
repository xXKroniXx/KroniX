/* Samochody od środka: vehicle.c (jazda, ruch uliczny), auta.c (części, zniszczenia, ogień, paliwo), auta_akcje.c (wsiadanie, kradzież,
 * napad na kierowcę, maska, bagażnik, tankowanie). Układ auta: +x przód, +y góra, lewa strona (kierowca) = −z. */
#ifndef AUTA_INT_H
#define AUTA_INT_H
#include "engine.h"
#include "assets.h"
#include "kx_phys.h"
#include "kx_head.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MAXCARS 72
#define NCOL 8
enum { DR_HOOD, DR_L, DR_R, DR_TRUNK, DR_FUEL, DR_N };           /* co się otwiera */
enum { GB_LAMPL = 1u << 20, GB_LAMPR = 1u << 21, GB_WINL = 1u << 22, GB_WINR = 1u << 23 }; /* Car.gone powyżej bitów części: reflektory, szyby w drzwiach */
typedef struct {
  float x, y, z, ang, speed, steer, /* y: wysokość kół (wiadukt, wzgórza) */
        wheelT, lean, pitch, prevSpeed;
  int type, col, alive, ai;
  /* ruch uliczny (AI): odcinek grafu ulic i kierunek, następny odcinek, pas, droga wzdłuż odcinka, postęp łuku */
  int e, dir, ne, nd, lane, nlane, turn;
  float s, q;
  int park, keep;     /* zaparkowane: indeks miejsca + 1; keep = nie usuwaj (auto gracza) */
  int stuckT, hornT;
  int stopN, waitN;   /* przed którym skrzyżowaniem (numer + 1) stanął na znaku STOP; ile klatek ustępuje */
  float shockT;       /* kierowca po stłuczce: stoi na hamulcu, zanim ruszy dalej */
  float crashT, avoidT, missT, stallT; float creepT;
  int misHold;                   /* auto fabularne czeka, aż gracz ruszy */
  int wedgeT;                    /* klatki bez ruchu mimo gazu */
  int veh;            /* pojazd w fizyce (kx_phys) */
  float hp, smokeT;   /* stan techniczny 0..100 (zderzenia), dym z silnika */
  int own, show;      /* 0 cudze, 1 własne, 2 kradzione; show = eksponat w salonie (nie wsiadasz) */
  int cop, relocT, idleT, tryN; float tryT;    /* radiowóz: 1 pościg, 2 stoi (policjanci na zewnątrz); po zgubieniu trasy szuka ulicy */
  float ankX, ankZ; /* radiowóz: skąd ruszył, gdy ostatnio naprawdę się przesunął (idleT = klatki bez postępu) */
  float yield;        /* zjazd na bok przed syreną / wyprzedzanie: przesunięcie toru w prawo */
  int mis, misDone;   /* auto z misji: 1 jedzie spokojnie do celu, 2 ucieka; misDone = dojechało */
  float misV;         /* mnożnik prędkości */
  /* auta.c */
  float open[DR_N], openTo[DR_N], openV[DR_N]; /* wychylenie 0..1, cel, prędkość (sprężyna) */
  unsigned gone, loose;          /* urwane i stłuczone (bity CP_* i GB_*); wiszące luzem (bity DR_*) */
  RDent dent[R_MAXDENT]; int ndent;
  float fuel;                    /* 0..100 % baku */
  float fireT; int burnt;        /* pali się od tylu sekund; wrak */
  int locked, keys;              /* zamek; 1 = silnik da się odpalić bez zabawy z przewodami */
  int flat; float eng;           /* przebite opony (bity kół); 0..1 rozruch silnika */
  CarTrunk tr; int trInit;       /* bagażnik; zawartość cudzych aut losuje się przy pierwszym otwarciu */
  /* napad na kierowcę */
  float aimT, panicT; int rolled, chance;
  int load;                      /* skrzynie na pace ciężarówki (VT_TRUCK) */
  int bay;                       /* stoi pod załadunkiem: miejsce + 1 (praca.c) */
  int out, pass, noPass; float waitT; /* radiowóz: bity foteli, z których wysiedli; skuty bohater obok; jedzie sam kierowca */
  float flood;                   /* 0..1: ile wody nabrało do środka */
  float hurt[2], slump[2];       /* rany kierowcy i pasażera (0..100); > 0 = zastrzelony osuwa się w fotelu */
  int was; float heat, trip, smk;         /* woda w chłodnicy [F], przejechane mile, odliczanie do następnego kłębu dymu */
} Car;
void tyres_draw(void);
void auto_glass(const Car *c, const M4 *body);
typedef struct { KxCarSpec s; KxMotorSpec m; } CarDrive;
extern const CarDrive DRIVE[VT_N];
void liscie_draw(void); /* liscie.c: lecące liście */
extern Car cars[MAXCARS];
extern int ncars, drive;
Car *cars_bay(int i); /* ciężarówka miejsca załadunku i albo NULL */

typedef struct {
  const char *name;
  float L, W;          /* połowa długości i szerokości nadwozia */
  float wr, wfx, wrx;  /* promień koła, oś przednia i tylna (x) */
  float vmax, accel, grip; /* prędkość max (kafle/s), przyspieszenie, przyczepność skrętu */
  int fixedCol;        /* 0 = kolor z palety */
  uint32_t col;
  float lx;            /* reflektory (x) */
} VSpec;
extern const VSpec VS[VT_N];
extern const float VMASS[VT_N];
extern float rideH[VT_N];
typedef struct { float b, y, wx, wy, z; } CabSpec; /* oparcie (x), wysokość bioder, kierownica, z kierowcy (< 0) */
typedef struct { float hx, hy, hz, px, py, pz, belt, roof, floor, stepY, stepZ, dash; } DoorSpec; /* klamka, uchwyt od środka, dolna krawędź szyby, góra otworu, podłoga, stopień, deska */
extern const DoorSpec DOORP[VT_N];
extern const CabSpec CAB[VT_N];
#define TUNEL 0.0575f /* |z| ścianki wnęki od strony silnika (auto osobowe) */
typedef struct { float x, out; } WellSpec; extern const WellSpec GRODZ[VT_N]; /* wnęka na stopy pod maską: dno (x) i ścianka od strony błotnika (|z|) */
void kokpit_draw(const Car *c, int i, const M4 *body, float d2); /* kokpit.c */
void kokpit_build(void);
void auta_woda_draw(const Car *c, const M4 *body); /* plywanie.c: kabina zostaje sucha, dopóki nie nabierze wody */
int kokpit_mirror(const RCam *cam, RMirror *m);
void kokpit_read(float o[5]);
int kokpit_qa(int only, int all); /* ile razy ktoś w fotelu przechodzi przez deskę, drzwi, kierownicę...: debug kabina, expect kabina 0 */
void seat_stance(const Car *c, int type, int seat, float wheel, KxStance *b);
void cars_cabin_look(int on, float yaw, float pit); /* testy: stałe spojrzenie z fotela kierowcy, + w lewo i w górę */
const char *kokpit_wheel(int type, uint32_t *rim); /* siatka kierownicy tego modelu i barwa jej wieńca */
int car_smoke_stage(const Car *c); /* 0 sprawny, 1 para z chłodnicy, 2 gęsta para, 3 ciemny dym, 4 czarny dym i płomyki */
extern const float DESK[VT_N][3]; /* tarcza zegarów na desce: x, y, skala */
#define DOOR_ANG 1.15f /* pełne otwarcie drzwi */
#define EYE_X 0.115f /* oczy kierowcy względem oparcia i bioder */
#define EYE_Y 0.300f
#define WHEEL_TILT 0.68f
/* zawiasy z tools/props/auta.py (ZAW): drzwi (tył, przód = zawias, dół, bok), maska (x i y od kabiny, x i y od chłodnicy), klapa (x, y zawiasu, x końca, pół szerokości) */
typedef struct { float door[4], hood[4], lid[4]; } HingeSpec;
extern const HingeSpec HINGE[VT_N];
extern const float FILLER[VT_N][4];     /* wlew paliwa na lewym boku: x, y, z i pochylenie blachy */
extern const char *const CARMESH[VT_N]; /* nazwa siatki w auta.bin */
static inline int car_heavy(int t) { return t >= VT_TRUCK && t <= VT_BOXTRUCK; }
static inline int car_work(int t) { return t >= VT_VAN && t <= VT_BOXTRUCK; }                                 /* wozy robocze */
static inline int car_open(int t) { return t == VT_ROADSTER || t == VT_SPEEDSTER || t == VT_SPECIAL || t == VT_PHAETON; } /* bez dachu */
static inline int car_rich(int t) { return t == VT_LIMO || t == VT_PHAETON || t == VT_SPEEDSTER; }
static inline int car_sport(int t) { return t == VT_ROADSTER || t == VT_COUPE || t == VT_AERO || t == VT_SPECIAL; }
static inline float car_rear_toe(int t) { return t == VT_PHAETON ? -0.212f : t == VT_LIMO ? -0.092f : CAB[t].b - 0.070f; } /* oparcie albo przegroda przed tylną kanapą: tu kończą się buty */
static inline float car_rear(int t) { switch (t) { case VT_SEDAN: case VT_TAXI: case VT_POLICE: return -0.70f; case VT_LIMO: return -0.95f; case VT_TUDOR: return -0.505f; case VT_WAGON: return -0.55f; case VT_AERO: return -0.50f; case VT_PHAETON: return -0.72f; } return 0; } /* tylna kanapa: początek siedziska; 0 = nie ma */
static inline int car_vanlike(int t) { return t == VT_VAN || t == VT_BOXTRUCK || t == VT_WAGON || t == VT_HEARSE || t == VT_AMBUL; }                              /* tył: dwa skrzydła */
static inline int car_bed(int t) { return t == VT_PICKUP || t == VT_TRUCK || t == VT_COAL || t == VT_TANKER; } /* tył: opuszczana burta */

static inline float fwdx(float a) { return cosf(a); }
static inline float fwdz(float a) { return -sinf(a); }
static inline float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
/* punkt z układu auta (y od podłoża pod kołami) do świata i z powrotem */
V3 car_to_world(const Car *c, V3 p);
V3 car_to_local(const Car *c, V3 p);
enum { CM_SHEET, CM_METAL, CM_IRON, CM_GLASS, CM_RUBBER, CM_SOFT, CM_WOOD }; /* z czego jest trafione miejsce auta */
struct KxTris *auto_tris(int type); /* siatka do trafiania: warstwa = część * 8 + CM_* */
int auto_shot(int i, V3 p, V3 dir, int part, int mat, float e, float dmg);

/* lamane.c: latarnie, hydranty, ławki zrywane przez auta */
void brk_update(void); /* przed krokiem fizyki */
void brk_draw(void);
void brk_phys_lost(void);
int brk_count(void);

/* vehicle.c */
Car *car_new(void);
void car_drop(int i);
int car_start(Car *c, float v);
u32 car_tint(const Car *c);
int cabin_man(const Car *c, int i);
int car_mats(const Car *c, M4 *body, M4 *pre); /* macierz auta (y = 0 pod kołami); 1 = wnętrze: pre dokłada skalę poziomą */
int cars_ahead(float dist, float *x, float *z, float *ang, float *hw); /* prosty kawałek jezdni przed graczem */
void cars_route_here(int i);     /* najbliższa ulica i trasa dla auta, które stało */
void cars_take(int i);           /* gracz siada za kierownicą (bez animacji) */
int cars_out_spot(int i, float *x, float *z); /* wolne miejsce obok auta do wysiadania */
/* auta.c */
void auto_init(Car *c);
void auto_hit(int i, V3 p, float dv);       /* zderzenie: punkt świata, zmiana prędkości */
int auto_split(const Car *c);               /* 1 = coś otwarte, urwane albo stłuczone: rysuj częściami */
void auto_draw(Car *c, const M4 *body, u32 tint);
void auto_fx(int i, float d2);
void auto_update(void);
void auto_debris_draw(void);
void auto_reset(void);
void auto_fix(Car *c, int body);            /* naprawa w warsztacie: silnik i opony, body = także blacha */
void auto_part_off(int i, int part, V3 push);
void auto_open(Car *c, int dr, float to);
M4 auto_part_tf(const Car *c, int part);
float auto_power(const Car *c);             /* 0..1: ile z gazu dociera na koła */
/* auta_akcje.c */
int akcja_active(void);
void akcja_update(void);
void akcja_draw(void);                      /* bohater w scenie wsiadania itd. */
int akcja_cam(RCam *cam);
void akcja_hud(void);
void akcja_map(void);
int akcja_entering(void);                   /* auto, do którego bohater właśnie wsiada, albo -1 */
int akcja_shown(void);                      /* bohater widoczny (kamera już obok auta) */
int crew_fpp(void);                         /* wsiadanie oglądane z oczu */
/* zaloga.c: ludzie wsiadający, wysiadający i wyciągani; numery osób z crew_start (-1 = brak miejsca) */
void car_seat_spec(const Car *c, int seat, int side, KxSeat *s); /* fotel: 0 kierowca, 1 obok; side: -1 lewe drzwi, 1 prawe */
int car_side_free(Car *c, int seat, int side);
int crew_start(int type, int car, int seat, int side, int exit, int hero, float rate, const HumanAnim *from);
void crew_from(int k, float x, float z, float yaw);
int crew_drag(int k, int victimType, int victimHero);
void crew_hold(int k);
void crew_cuffed(int k);
int crew_door(int car, int side);
int crew_used(int k);
int crew_done(int k);
float crew_time(int k);
float crew_left(int k); /* sekundy do końca */
int crew_opened(int k);
int crew_hides(int car, int seat);
int crew_where(int k, float *x, float *z, float *yaw);
int crew_eye(int k, V3 *eye, float *yaw, float *pitch);
HumanAnim *crew_anim(int k);
void crew_fall(int k, HumanAnim *st, float push);
void crew_free(int k);
void crew_reset(void);
void crew_update(float dt);
int walk_step(const Car *c, float *x, float *z, float *yaw, float tx, float tz, float v, float dt);
void kompan_update(float dt);
int kompan_seated(int car); /* typ pasażera obok kierowcy albo -1 */
int kompan_waiting(void);
#endif
