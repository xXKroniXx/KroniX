/* KroniX Engine — fizyka brył sztywnych i pojazdów.
 *
 * Bryły (prostopadłościany i kule) z pełnym obrotem (kwaterniony), masą, tensorem bezwładności,
 * tarciem i sprężystością. Zderzenia rozwiązywane impulsami (kilka iteracji w każdym podkroku),
 * z korekcją pozycji i usypianiem nieruchomych brył. Świat statyczny opisuje gra trzema funkcjami:
 * wysokość podłoża (krawężniki, schody), siatka kafli-ścian (budynki) i rekwizyty 2D (kx_coll).
 *
 * Pojazd = bryła nadwozia + 4 koła na zawieszeniu „promieniowym” (sprężyna z tłumikiem
 * na każde koło), opony z poślizgiem bocznym (krzywa w stylu Pacejki) i ograniczeniem
 * przyczepności (elipsa tarcia), napęd na tylną oś, skrzynia automatyczna, hamulec ręczny,
 * opór powietrza. Przechyły, nurkowanie i dachowanie wynikają z samej fizyki.
 *
 * Konwencja: oś Y w górę; pojazd ma przód w +X i prawą stronę w +Z swojego układu
 * (zgodnie z m4_roty). Jednostki gry dowolne — grawitację i masy ustawia gra.
 *
 *   KxPhysWorld *w = kxp_world();  w->ground = ...; w->solid = ...; w->gravity = v3(0, -5.16f, 0);
 *   int crate = kxp_box(v3(10, 0.2f, 5), v3(0.2f, 0.2f, 0.2f), 20, 0);
 *   int car = kxv_create(v3(12, 0.5f, 8), 0, v3(1.05f, 0.2f, 0.42f), 1400, &szablon);
 *   kxv(car)->throttle = 1;   ...   kxp_step(1.0f / 60);   M4 m = kxp_matrix(kxv(car)->body);
 */
#ifndef KX_PHYS_H
#define KX_PHYS_H
#include "render.h"

struct KxColl;

#define KXP_MAXBODY 480
#define KXP_MAXVEH 96

enum { KXP_BOX, KXP_SPHERE };

typedef struct {
  int used, shape, fixed, sleeping;
  V3 p, v, w;      /* środek masy, prędkość liniowa i kątowa (układ świata) */
  float q[4];      /* orientacja (x, y, z, w) */
  V3 he;           /* połówki wymiarów; kula: he.x = promień */
  float mass, im;  /* masa i jej odwrotność */
  V3 iI;           /* odwrotności głównych momentów bezwładności (układ bryły) */
  float fric, rest, drag;
  float sleepT;
  float impact;    /* największy impuls zderzenia od ostatniego kxp_clear_impacts (dźwięk, obrażenia) */
  V3 impactP, impactN; int impactBy; /* bryła, z którą się zderzyła (-1 = świat statyczny) */
  V3 topHe, topC;  /* druga skrzynia, np. kabina auta: połówki wymiarów i środek w układzie bryły; topHe.x = 0: nie ma */
  int hitStatic;   /* uderzenie w świat statyczny w ostatnim kroku */
  int touching;    /* w bieżącym podkroku miała kontakt */
  V3 F, T;         /* siły i momenty zebrane do najbliższego kroku */
  int walkIn;      /* kxp_push_sphere ją pomija: ludzie mogą wejść do środka, a ściany i podłogi liczy gra (wagon, prom, winda) */
  unsigned noCollide; /* bryły z tym samym niezerowym kluczem nie zderzają się ze sobą */
  float buoy, trim, wet;      /* wyporność całej bryły w ciężarach (0 = domyślna 1,6; poniżej 1 tonie), przewaga przodu -1..1; wet: jaka część jest pod wodą */
  int tag;
  void *user;
} KxBody;

#define KXV_GEARS 5
/* dane auta w zwykłych jednostkach (Nm, obr./min), przeliczane przez kxv_tune */
typedef struct {
  float torque, rpmIdle, rpmPeak, rpmMax; /* największy moment i obroty, przy których wypada; ograniczenie obrotów */
  int ngears; float ratio[KXV_GEARS], reverse, final; /* przełożenia skrzyni i przekładnia główna */
  float vmax, mu, shift;                  /* prędkość maksymalna [jednostki/s], przyczepność opon, czas zmiany biegu [s] */
  int driven;                             /* napęd: 1 przód, 2 tył, 3 cztery koła */
} KxCarSpec;

typedef struct {
  int used, body;
  V3 mount[4];     /* mocowania kół w układzie bryły: 0 lewy przód, 1 prawy przód, 2 lewy tył, 3 prawy tył */
  float wheelR, rest, k, c;       /* promień koła, długość zawieszenia, sztywność, tłumienie (na koło) */
  float antiroll, lift;           /* stabilizator przodu (ułamek k); wysokość przyłożenia siły opon: 0 = na ziemi, 1 = w środku masy */
  float antirollR;                /* stabilizator tyłu; 0 = taki sam jak z przodu. Twardszy przód = auto w zakręcie najpierw wyjeżdża przodem */
  float loadSens, relax;          /* o ile przyczepność spada przy podwójnym obciążeniu koła; droga, na której opona układa się w poślizg [jednostki], 0 = od razu */
  float brake, brakeBias, mu, drag, rollRes, maxSteer;
  float steerFade, steerRate;     /* o ile skręt maleje z prędkością (0 = 0.09); szybkość ręki: pełnych skrętów na sekundę (0 = natychmiast, dla AI) */
  /* zespół napędowy (kxv_tune) */
  float torque, rpmIdle, rpmPeak, rpmMax, ratio[KXV_GEARS], ratioR, inertiaE, inertiaW, shiftTime, vmax; int ngears, driven;
  float steerV;                   /* bieżąca prędkość ręki na kierownicy: krótkie stuknięcie w klawisz to mała poprawka, a nie szarpnięcie */
  float slipX, slipY, slide;      /* poślizg wzdłużny i boczny przy największej sile, ile przyczepności zostaje w pełnym ślizgu */
  /* sterowanie ustawiane przez grę: gaz -1..1 (ujemny = hamulec, a na postoju wsteczny), hamulec 0..1, skręt -1..1 (+ = w lewo) */
  float throttle, brakeIn, steerIn, handbrake;
  float power;                    /* sprawność silnika 0..1 (uszkodzenia, brak paliwa) */
  int on, manual;                 /* 0 zgaszony, 1 rozrusznik kręci, 2 pracuje; skrzynia ręczna: kxv_shift */
  int flat;                       /* przebite opony (bity kół) */
  /* pomoc kierowcy 0..1: gaz i hamulec nie zabierają całego trzymania bocznego, a nadmiar obrotu jest tłumiony.
   * 0 = surowy model (łatwo o bączka na mokrym), 1 = auto wybacza błędy; ręczny zawsze pozwala zarzucić tyłem */
  float assist;
  float gripScale;                /* mnożnik przyczepności (np. mokra nawierzchnia) */
  float limit, eco;               /* ogranicznik prędkości [jednostki/s]: sam odpuszcza gaz i lekko przyhamowuje (0 = brak); jazda oszczędna 0..1: łagodny pedał i wcześniejsze biegi */
  /* stan — do rysowania, dźwięku i AI */
  float compress[4], spin[4], omega[4], slip[4], prevComp[4], fy[4], surfMu[4], surfRoll[4];
  int ground[4], gear, gearNext, locked, shifted, surfN; /* bieg: -1 wsteczny, 0 luz, 1.. ; shifted rośnie przy każdej zmianie (dźwięk) */
  float eng, clutch, shiftT, sinceShift, crank, gas, pedalB, load; /* obroty wału [rad/s], sprzęgło 0..1, pedały po wygładzeniu, obciążenie silnika */
  float steer, rpm, speed, lateral; /* rpm = ułamek obrotów maksymalnych */
} KxVehicle;

typedef struct {
  V3 gravity;
  void *ctx;
  float (*ground)(void *ctx, float x, float y, float z); /* wysokość podłoża pod punktem (y rozstrzyga: na wiadukcie czy pod nim) */
  int (*level)(void *ctx, float x, float y, float z);    /* opcjonalnie: 1 = punkt jest na wyższym poziomie (wiadukt) i nie zderza się z kaflami ani z siatką kolizji pod nim */
  int (*barrier)(void *ctx, V3 p, V3 *n, float *depth);  /* opcjonalnie: bariery na wysokości (balustrady wiaduktów) */
  /* opcjonalnie, wnętrza: 1 = punkt p bryły jest w otwartym wnętrzu albo w bramie, więc dom (KXC_HOLLOW) go nie zatrzymuje; *depth > 0: wchodzi w ścianę lub mebel, n wypycha */
  int (*inside)(void *ctx, int body, V3 p, V3 *n, float *depth);
  void (*surface)(void *ctx, float x, float y, float z, float *mu, float *roll); /* opcjonalnie: przyczepność i opór toczenia podłoża (1 = suchy asfalt) */
  float (*water)(void *ctx, float x, float z, float *vx, float *vz); /* opcjonalnie: wysokość lustra wody (z falą) i nurt; brak wody: -1e6 */
  int (*solid)(void *ctx, int ix, int iz);      /* 1 = kafel jest ścianą (dowolnie wysoką) */
  struct KxColl *coll;                          /* rekwizyty statyczne (kx_coll), wysokość collH */
  float collH;
  unsigned collMask;
  int substeps, iters;
} KxPhysWorld;

KxPhysWorld *kxp_world(void);
void kxp_reset(void);                /* usuwa wszystkie bryły i pojazdy */
int kxp_box(V3 p, V3 he, float mass, float yaw);
int kxp_sphere(V3 p, float r, float mass);
void kxp_remove(int id);
KxBody *kxp_body(int id);
void kxp_wake(int id);
void kxp_impulse(int id, V3 point, V3 J);
void kxp_force(int id, V3 point, V3 F);
void kxp_set_yaw(int id, float yaw);
M4 kxp_matrix(int id);
V3 kxp_to_world(int id, V3 lp);      /* punkt z układu bryły */
V3 kxp_dir(int id, V3 ld);           /* kierunek z układu bryły */
float kxp_yaw(int id);               /* obrót wokół pionu: kąt osi +X bryły (jak m4_roty) */
V3 kxp_point_vel(int id, V3 wp);     /* prędkość punktu bryły */
void kxp_step(float dt);
void kxp_clear_impacts(void);
/* kinematyczna kula (postać, przechodzień): odpycha bryły i zwraca, o ile przesunąć samą kulę */
V3 kxp_push_sphere(V3 c, float r, V3 vel, float mass);
/* bryła najbliższa punktowi w promieniu (np. czy auto stoi przy graczu); -1 = brak */
int kxp_query_sphere(V3 c, float r, int skip);
/* pierwsza bryła na odcinku a..b bliżej niż *t (0..1); want(id) = 0 pomija bryłę (NULL = wszystkie). kx: ile razy świat jest szerszy od fizyki
 * w poziomie wokół środka bryły (1 = tak samo). Zwraca numer albo -1; n = normalna */
int kxp_ray(V3 a, V3 b, int (*want)(int id), float kx, float *t, V3 *n);

int kxv_create(V3 pos, float yaw, V3 he, float mass, const KxVehicle *tmpl);
KxVehicle *kxv(int id);
float kxv_wheel_y(const KxVehicle *v, int i); /* wysokość środka koła w układzie nadwozia, do rysowania */
float kxv_steer_limit(const KxVehicle *v, float speed); /* największy skręt kół przy tej prędkości (dla AI) */
void kxv_remove(int id);
void kxv_settle(int id);              /* od razu w spoczynku na podłożu (robi to kxv_create): pochylenie, ugięcie resorów, koła na ziemi; wołaj też po przestawieniu śpiącego auta */
void kxv_tune(KxVehicle *v, const KxCarSpec *s, float mass, float g, float unit); /* silnik, skrzynia, hamulce i opór z danych auta; najpierw ustaw wheelR i mount; unit = metrów w jednostce */
float kxv_torque(const KxVehicle *v, float rpm); /* krzywa momentu 0..1 */
int kxv_shift(KxVehicle *v, int dir);            /* skrzynia ręczna */
void kxv_forces(KxVehicle *v, float dt);         /* wewnętrzne: siły na podkrok (kx_drive.c) */

#endif
