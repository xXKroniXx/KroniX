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
#define KXP_MAXVEH 64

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
  V3 impactP, impactN;
  int hitStatic;   /* uderzenie w świat statyczny w ostatnim kroku */
  int touching;    /* w bieżącym podkroku miała kontakt */
  V3 F, T;         /* siły i momenty zebrane do najbliższego kroku */
  unsigned noCollide; /* bryły z tym samym niezerowym kluczem nie zderzają się ze sobą */
  int tag;
  void *user;
} KxBody;

typedef struct {
  int used, body;
  V3 mount[4];     /* mocowania kół w układzie bryły: 0 lewy przód, 1 prawy przód, 2 lewy tył, 3 prawy tył */
  float wheelR, rest, k, c;      /* promień koła, długość zawieszenia, sztywność, tłumienie (na koło) */
  float engine, brake, mu, drag, maxSteer, rollRes;
  float steerFade;                /* o ile skręt maleje z prędkością: maxSteer / (1 + v * steerFade); 0 = 0.09 */
  float gearTop[4]; int ngears;  /* prędkości maksymalne biegów (przyspieszenie dzieli się na biegi) */
  /* sterowanie ustawiane przez grę: gaz -1..1 (ujemny = wsteczny), hamulec 0..1, skręt -1..1 (+ = w lewo) */
  float throttle, brakeIn, steerIn, handbrake;
  /* pomoc kierowcy 0..1: opony nie gubią trakcji bocznej od samego gazu, a nadmiar obrotu jest tłumiony.
   * 0 = surowy model (łatwo o bączka na mokrym), 1 = auto wybacza błędy; ręczny zawsze pozwala zarzucić tyłem */
  float assist;
  /* stan — do rysowania, dźwięku i AI */
  float compress[4], spin[4], slip[4], prevComp[4];
  int ground[4], gear;
  float steer, rpm, speed, lateral;
  float gripScale; /* mnożnik przyczepności (np. mokra nawierzchnia) */
} KxVehicle;

typedef struct {
  V3 gravity;
  void *ctx;
  float (*ground)(void *ctx, float x, float y, float z); /* wysokość podłoża pod punktem (y rozstrzyga: na wiadukcie czy pod nim) */
  int (*level)(void *ctx, float x, float y, float z);    /* opcjonalnie: 1 = punkt jest na wyższym poziomie (wiadukt) i nie zderza się z kaflami ani z siatką kolizji pod nim */
  int (*barrier)(void *ctx, V3 p, V3 *n, float *depth);  /* opcjonalnie: bariery na wysokości (balustrady wiaduktów) */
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

int kxv_create(V3 pos, float yaw, V3 he, float mass, const KxVehicle *tmpl);
KxVehicle *kxv(int id);
float kxv_steer_limit(const KxVehicle *v, float speed); /* największy skręt kół przy tej prędkości (dla AI) */
void kxv_remove(int id);

#endif
