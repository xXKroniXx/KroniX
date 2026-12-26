/* Policja od środka: law.c (przestępstwa, odznaki, kontrola drogowa, HUD) i patrol.c (policjanci z krwi i kości). */
#ifndef LAW_INT_H
#define LAW_INT_H
#include "engine.h"
#include "assets.h"

typedef struct {
  float pts, pend, pendT;   /* punkty; zgłoszenie świadka w drodze */
  int stars, kind;
  float lx, lz, ly;         /* ostatnio widziany */
  float seenT, searchT, limit;
  float shotT, sirenT, crimeT;
  int held;                 /* zatrzymany: trwa scena */
  int fire;                 /* gracz strzelał: policja odpowiada ogniem */
  int stop, minor, mph, lim; /* kontrola drogowa: ST_* */
  float stopT, quietT, run; /* czas etapu; spokój po mandacie; droga przejechana mimo syreny */
  int slot, warn;           /* policjant od mandatu; ile razy już krzyczał, żeby zjechać */
  int look;                 /* rysopis: ostatnio widziany w tym aucie (typ i lakier + 1), 0 = pieszo */
} Law;
extern Law L;
enum { ST_BRAK, ST_JEDZIE, ST_IDZIE, ST_ROZMOWA, ST_WRACA, ST_BAGAZ };
void law_add_pts(float p, int kind);
void law_jail_now(void);                    /* koniec sceny aresztowania: akt oskarżenia */
int law_on(void);

/* ---- patrol.c */
#define NCOP 10
int cop_face(int car, int seat);            /* typ postaci policjanta z tego fotela */
void patrol_reset(void);
void patrol_update(float dt);
void patrol_calm(void);                     /* koniec pościgu: spokojnie wracają do wozów */
void patrol_arm(void);
int patrol_exit(int car, int seat, int next); /* wysiada swoimi drzwiami; numer policjanta albo -1 */
int patrol_spawn_type(int type, float x, float z); /* z chodnika, bez wozu */
int patrol_spawn(int car, float x, float z, int next); /* stoi tu od razu (konwój, blokada, wejście do budynku) */
Ent *patrol_ent(int k);                     /* NULL, dopóki siedzi, wysiada albo gdy padł */
void patrol_back(int k);                    /* do wozu */
int patrol_free(int k);                     /* miejsce puste: wrócił */
int patrol_slot(const Ent *e);
void patrol_walk(int k, float tx, float tz, float v);
int patrol_sees(float x, float z, float k);
int patrol_fights(int k);
int patrol_near(float x, float z, float r); /* ilu na nogach w promieniu */
int patrol_raid(void);                      /* policja pod drzwiami albo w środku */
void patrol_arrest(int k, int fromCar);
int patrol_jail(void);                      /* 1 = najpierw droga do radiowozu */
void patrol_release(void);
void patrol_bark(int k, const char *line, float quiet);
void patrol_debug(void);
void patrol_test_block(float dist);
enum { O_NONE, O_OUT, O_ORDER, O_CHASE, O_COVER, O_DOOR, O_SMASH, O_PULL, O_GRAB, O_STUN, O_SEARCH, O_BACK, O_IN, O_STOP, O_BLOCK, O_LEAVE, O_SCENE, O_FIGHT };
#endif
