/* KroniX: Rodzina — nagłówek gry (dane fabuły, świat, walka, tycoon).
 * Silnik (okno, grafika, UI, dźwięk) jest w ../engine — patrz engine/README.md. */
#ifndef ENGINE_H
#define ENGINE_H

#include "kx.h"
#include "kx_audio.h"

#define SCREEN_W UI_W
#define SCREEN_H UI_H

/* ------------------------------------------------------------------ grafika (GPU) */
#include "render.h"
#include "assets.h"
#define LINE_H 22
/* paleta UI (ARGB) */
#define UI_GOLD 0xFFD8B26Au
#define UI_GOLD_D 0xFF8A6B38u
#define UI_CREAM 0xFFF3EADAu
#define UI_GREY 0xFFBCAF9Au
#define UI_DIM 0xFF7A7062u
#define UI_RED 0xFFE0564Au
#define UI_GREEN 0xFF9DBF7Eu
#define UI_BLUE 0xFF8FB4CCu
#define UI_PANEL 0xE8120E0Bu
#define UI_PANEL2 0xF01E1712u
void ui_panel(float x, float y, float w, float h);        /* panel art-deco z cieniem */
void ui_button(float x, float y, float w, float h, const char *label, int selected, int enabled);
void ui_cursor(void);
extern unsigned g_uiBackTex;                              /* rozmyty kadr gry pod ekranami menu */
void ui_back(float dark);
void ui_header(float x, float y, const char *title, const char *sub);
void ui_paper(float x, float y, float w, float h, float a);
void ui_portrait(unsigned tex, float x, float y, float s, float a);
void ui_open_options(void);
int ui_use_item(int item);
/* ikony 3D przedmiotów i broni (ikony.c): powstają przy pierwszym użyciu */
void item_mesh(const char *id, MB *out);                  /* model: środek podstawy w (0,0,0), mieści się w kuli ~0.5 */
void icon_draw_item(int item, float cx, float cy, float size, float a);
void icon_draw_weapon(int weapon, float cx, float cy, float w, float a, uint32_t tint);
void icons_flush(void);                                   /* przed d2_begin: dorysowuje zamówione ikony */
/* ekwipunek (ekwipunek.c): otwarta walizka w 3D */
void inv_open(int fromPause);
void inv_update(void);
void inv_draw(void);
void inv_prerender(void);
const char *clock_date_text(void);                        /* "poniedziałek, 10 października 1932" */
void gfx_shake(int amount);
extern int g_shake;

/* ------------------------------------------------------------------ dźwięk */
enum { SFX_BLIP, SFX_OK, SFX_CANCEL, SFX_HIT, SFX_CRIT, SFX_FIRE, SFX_HEAL, SFX_DOOR,
       SFX_CHEST, SFX_LEVEL, SFX_ENCOUNTER, SFX_FLEE, SFX_DIE, SFX_MAGIC, SFX_TEXT,
       SFX_PISTOL, SFX_TOMMY, SFX_SHOTGUN, SFX_PUNCH, SFX_RELOAD, SFX_EMPTY, SFX_STEP, SFX_HURT,
       SFX_HORN, SFX_PHONE, SFX_GLASS, SFX_BELL, SFX_TYPE, SFX_PAPER, SFX_CAR, SFX_TRAIN, SFX_SIREN, SFX_EXPLOSION, SFX_THUNDER,
       SFX_SWING, SFX_BLOCK, SFX_CARDOOR, SFX_CARDOOR2 /* zatrzaśnięcie */, SFX_DOORSHUT, SFX_PRY /* łom */, SFX_BURST /* wyważone drzwi */, SFX_STARTER, SFX_LOCK, SFX_LOCKOK, SFX_SLIDE, SFX_TICK,
       SFX_MAGOUT, SFX_MAGIN, SFX_RACK, SFX_SHELL, SFX_PUMP, SFX_NOZZLE, SFX_FLOW, SFX_GALLON, SFX_CRATE, SFX_WHISTLE, SFX_CUFFS, SFX_SPLASH, SFX_WETSTEP, SFX_WHIZ /* świst kuli */, SFX_RICO, SFX_PLINK /* kula w blachę */, SFX_CHIP /* kula w mur albo deskę */, SFX_PUDDLE /* koło w kałuży */, SFX_WINDA /* silnik windy: sekunda szumu z miękkimi końcami */, SFX_KRATA /* harmonijkowa krata */, SFX_STUK /* kabina staje */, SFX_SYRENA /* gwizdek parowy statku */, SFX_COUNT };
void game_audio_setup(void); /* sounds.c: rejestruje utwory i efekty w silniku */
int art_exists(const char *name);
extern int g_sport;     /* tryb jazdy: 0 eko (przepisowo, ogranicznik na limicie ulicy), 1 sport (bez limitu); Shift przełącza, zapamiętane */
extern int g_carview;   /* kamera w aucie: 1 z kabiny, 0 zza auta (C przełącza, zapamiętane) */
extern int g_headbob;   /* kołysanie kamery przy chodzeniu: 0 wył., 1 słabe, 2 normalne */
void world_look(float dx, float dy);

/* ------------------------------------------------------------------ dane fabuły */
#define MAX_MAPS 48
#define MAX_MAP_W 360
#define MAX_MAP_H 296
#define MAX_ENTS 256
#define MAX_REGIONS 32
#define MAX_ITEMS 64
#define MAX_ENEMIES 48
#define MAX_SPEAKERS 96
#define MAX_SCRIPTS 600
#define MAX_CMDS 16000
#define MAX_VARS 512
#define MAX_ARGS 10
#define MAX_QUESTS 16

enum { DIR_DOWN, DIR_LEFT, DIR_RIGHT, DIR_UP };
enum { ENT_NPC, ENT_OBJ, ENT_WARP, ENT_EVENT, ENT_MOB };

typedef struct {
  int type;
  char id[24];
  int x, y, dir;
  char sprite[24];
  int script;
  int wander;
  int condVar[3], condNeg[3];
  int toMap, toX, toY, toDir;
  char enemies[64];
  int once;
  int ally; /* mob sojuszniczy */
  int pose; /* stała animacja NPC: AN_SIT / AN_DANCE / AN_PLAY (0 = zwykła) */
  /* mieszkańcy i pracownicy wnętrz z generatora (domy.c) */
  int vk; unsigned vseed;       /* wygląd: VK_* + 1 i ziarno (human_variant) */
  int athome;                  /* u siebie: bez kapelusza i płaszcza */
  short clip, prop, seat, lie;  /* zajęcie: klip + 1, rzecz w dłoniach, 1 = na najbliższym siedzeniu, 1 = leży w łóżku */
  int person;                   /* domy.c: numer osoby + 1 */
} EntDef;

/* region dużej mapy (dawne osobne mapy ulic) */
typedef struct { char id[24], name[64], music[24]; int map, x, y, w, h, district, ambient, rain, ex, ey, edir; } Region;

/* opis dużego miasta (tools/miasto.py): z niego town.c buduje ulice, budynki, teren i graf ruchu */
typedef struct { u8 ns, typ, sw, rw; short pos, a, b; char name[28]; } CStreet; /* ns: 1 = wzdłuż osi z; pos = lewy/górny kafel */
typedef struct { float x, z, h; } CPt;
typedef struct { char typ; short p0, n; } CPath;           /* H autostrada, R droga górska */
typedef struct { float x, z, hx, hz; u8 light; } CNode;    /* skrzyżowanie: środek, połowy jezdni, sygnalizacja */
typedef struct { short a, b, path; char typ; } CEdge;      /* odcinek między skrzyżowaniami */
typedef struct {
  short x, z, w, d, seed; u8 floors, style, front; signed char sign;
  /* nowe miasto (tools/mapa): dom stoi dowolnie obrócony */
  float cx, cz, y, fw, fd, yaw;   /* środek, poziom gruntu, wymiary, kierunek frontu */
  u8 kl, ul, ty, cof, sas[4], typ; /* klasa mieszkańców, ściany od ulicy (bity: front, prawa, tył, lewa), miejsce za domem, cofnięcie * 16, wysokość sąsiada * 4 */
  short place;                    /* nazwane miejsce albo -1 */
} CBld;
enum { BS_TENEMENT, BS_TWOFLAT, BS_BUNGALOW, BS_COMMERCIAL, BS_OFFICE, BS_DECO, BS_WAREHOUSE, BS_FACTORY, BS_SHED, BS_CIVIC, BS_THEATRE, BS_CHURCH, BS_GAS, BS_HOUSE, BS_HOTEL, BS_DEPOT,
       BS_SHOWROOM, BS_POLICE, BS_HOSPITAL, BS_GARAGE, BS_BANK, /* style budynków (ta sama kolejność co S_* w town_bld.c i STYLE w tools/mapa/dzielnice.py) */
       BS_ROWHOUSE, BS_MANSION, BS_VILLA, BS_COTTAGE, BS_FARMHOUSE, BS_BARN, BS_CABIN, BS_COURT, BS_SKY, BS_MARKET, BS_DINER, BS_SCHOOL, BS_ELEVATOR, BS_STADIUM, BS_GLASSHOUSE, BS_PAVILION,
       BS_LIGHTHOUSE, BS_BOATHOUSE, BS_CHAPEL, BS_RESORT /* biały dom nad wodą: restauracja, sala taneczna, kąpielisko */, BS_WARSZTAT /* garaż wujka: warsztat.c */ };
typedef struct { short p0, n; } CRail;
typedef struct { float x, z; u8 rail; char name[24]; } CStation;
typedef struct { u8 kind; float x, z, yaw, s; } CDeco;
typedef struct { short x0, z0, x1, z1; u8 kind; } CFence;
#define CM_STREET 40
#define CM_PT 160
#define CM_PATH 12
#define CM_NODE 160
#define CM_EDGE 320
#define CM_BLD 700
#define CM_RAIL 8
#define CM_STATION 16
#define CM_DECO 260
#define CM_FENCE 80
typedef struct CityDef {
  CStreet *st; int nst;
  CPt *pt; int npt;
  CPath *path; int npath;
  CNode *node; int nnode;
  CEdge *edge; int nedge;
  CBld *b; int nb;
  CRail *rail; int nrail;
  CStation *sta; int nsta;
  CDeco *deco; int ndeco;
  CFence *fence; int nfence;
  struct Miasto *mi;       /* nowe miasto 5 x 5 km (miasto.c) albo NULL */
  int hx, hz, hw, hh, hn;  /* mapa wysokości: początek, rozmiar w wierzchołkach, wczytane wartości */
  unsigned short *hm;      /* wysokość * 200 */
} CityDef;
enum { DK_CHIMNEY, DK_GASHOLDER, DK_WATERTOWER, DK_STOCKGATE, DK_CATTLE, DK_BOXCAR, DK_TANKCAR, DK_LOCO, DK_SILO, DK_CRANE,
       DK_FOUNTAIN, DK_STATUE, DK_BANDSTAND, DK_GAZEBO, DK_LIGHTHOUSE, DK_BOAT, DK_FREIGHTER, DK_CABIN, DK_WOODPILE,
       DK_LOOKOUT, DK_RADIOMAST, DK_LUMBER, DK_COAL, DK_STALL,
       /* town_lot.c */
       DK_GASSTATION, DK_PARKROW, DK_PARKBOOTH, DK_TERMINAL, DK_HANGAR, DK_TRIMOTOR, DK_BIPLANE, DK_WINDSOCK, DK_RACETRACK, DK_GRANDSTAND,
       DK_WHITECITY, DK_FERRIS, DK_CAROUSEL, DK_TENT, DK_LOADBAY /* praca.c: stos skrzyń i ciężarówka */, DK_TRUCKSPOT /* zaparkowana ciężarówka: s = typ */, DK_COUNT };

typedef struct {
  char id[24], name[48], music[24], bg[24];
  int w, h, night, rain, interior, floors, district, ambient; /* ambient: AMB_* (0 = automatycznie) */
  float ceil;
  int ceilStyle, lampStyle;  /* wnętrza: sufit (0 auto, 1 blacha, 2 tynk, 3 belki, 4 ciemne drewno), lampy (0 żyrandol, 1 przemysłowa, 2 lampiony, 3 kule) */
  float tint[3];             /* barwa światła wnętrza (0,0,0 = domyślna) */
  int goods;                 /* towar na regałach: GD_* + 1 (0 = według nazwy) */
  int theme, seed, dressed;  /* urządzanie wnętrz (wnetrze.c): rodzaj TH_* (0 = według nazwy), ziarno, już urządzone */
  int sen;                   /* mieszkanie bohatera: w tym łóżku wolno spać */
  int ex, ey, edir; /* punkt wejścia przy podróży (-1 = brak) */
  u8 tiles[MAX_MAP_H][MAX_MAP_W];
  u8 *big;                   /* duża mapa (w * h kafli) poza tablicą; zawsze przez TL(m, x, z) */
  EntDef ents[MAX_ENTS];
  int nents;
  CityDef *city;             /* duże miasto (NULL = zwykła mapa) */
} MapDef;

#define TL(m, x, z) (*((m)->big ? &(m)->big[(size_t)(z) * (size_t)(m)->w + (size_t)(x)] : &(m)->tiles[z][x]))

enum { IT_HEAL, IT_MANA, IT_ELIXIR, IT_WEAPON, IT_ARMOR, IT_CHARM, IT_KEY, IT_AMMO };
typedef struct { char id[24], name[40], desc[120]; int type, power, price; } ItemDef;

/* wróg w walce FPS */
enum { WPN_FISTS, WPN_PISTOL, WPN_SHOTGUN, WPN_TOMMY, WPN_COUNT };
typedef struct {
  char id[24], name[40], sprite[24];
  int hp, dmg, acc, speed, cash, weapon, boss;
  int hp_unused_pad;
} EnemyDef;

typedef struct { char id[24], name[40], sprite[24]; } Speaker;
typedef struct { int op, n, line; int i[MAX_ARGS]; const char *s[MAX_ARGS]; } Cmd;
typedef struct { char name[40]; int start, len; } Script;
typedef struct { const char *text; int target; int condType, condA, condB; } MenuOpt;
typedef struct { char var[32]; char label[40]; } StatDef;
/* wydarzenie miejskie (events.c) */
#define MAX_EVENTS 48
typedef struct { char id[24], sprite[3][24], call[96]; int script, h0, h1, region, weight, once, doneVar, condVar[3], condNeg[3]; char scriptName[40], regionName[24]; int line; } EventDef;
#define MAX_OPTS 3000
#define ASK_MAX 10
#define MAX_STATS 8

typedef struct {
  char title[64];
  MapDef maps[MAX_MAPS]; int nmaps;
  Region regions[MAX_REGIONS]; int nregions;
  ItemDef items[MAX_ITEMS]; int nitems;
  EnemyDef enemies[MAX_ENEMIES]; int nenemies;
  Speaker speakers[MAX_SPEAKERS]; int nspeakers;
  Script scripts[MAX_SCRIPTS]; int nscripts;
  Cmd cmds[MAX_CMDS]; int ncmds;
  char varnames[MAX_VARS][32]; int nvars;
  int varWrites[MAX_VARS], varReads[MAX_VARS];
  MenuOpt opts[MAX_OPTS + ASK_MAX]; int nopts; /* na końcu: wybory układane w locie (script_ask) */
  StatDef stats[MAX_STATS]; int nstats;
  EventDef events[MAX_EVENTS]; int nevents;
  char startMap[24]; int startX, startY, startDir; char startScript[40];
  char hqMap[24]; int hqX, hqY, hqDir;
  int errors;
} Story;
extern Story S;

int miasto_load(void); /* miasto.c: nowe miasto 5 x 5 km jako mapa „chicago” */
int story_load(const char *text);
int cond_check(int type, int a, int b);
enum { CND_NONE, CND_IF, CND_IFNOT, CND_GE, CND_LT, CND_GOLD, CND_HAS };
enum { OP_END, OP_SAY, OP_AS, OP_MENU, OP_GOTO, OP_IF, OP_SET, OP_ADD, OP_GIVE, OP_TAKE, OP_CASH, OP_HEAL,
       OP_BATTLE, OP_WARP, OP_FADE, OP_WAIT, OP_SFX, OP_MUSIC, OP_SHAKE, OP_QUEST, OP_DONE, OP_SHOP,
       OP_SAVE, OP_ENDING, OP_LEARN, OP_FACE, OP_WALK, OP_CALL, OP_TOAST, OP_CHANCE, OP_HURT, OP_EQUIP, OP_XP,
       OP_SPAWN, OP_WAITKILL, OP_WEAPON, OP_TYCOON, OP_OBJECTIVE, OP_KILLALL, OP_TRUST, OP_SLEEP, OP_LAW, OP_MISSION, OP_DOM, OP_RANNY, OP_NOP };
int map_find(const char *id);
int map_resolve(const char *id, int *x, int *y); /* mapa albo region: dodaje przesunięcie regionu */
int region_at(int map, float x, float z);          /* -1 = brak */
int region_find(const char *id);
int item_find(const char *id);
int enemy_find(const char *id);
int script_find(const char *name);
int speaker_find(const char *id);
int var_find(const char *name, int create);
int tile_valid(int c);
void rooms_dress(void);    /* wnetrze.c: meble i detale w pustych miejscach wnętrz */
int tile_solid(int c);
int tile_at(int x, int y);
int tile_blocks_sight(int c);
float tile_prop_height(int c);
void city_build(MapDef *m);
/* drugie miejsce w pamięci: pokój po drugiej stronie otwieranych drzwi */
typedef struct { float x, y, z, nx, nz, hw, h, rec; uint32_t col; int flip, tag; } DoorSpot; /* dół skrzydła, normalna do stojącego przed nim, pół szerokości (miara miasta), cofnięcie w ścianie */
int city_prepare(MapDef *m);
int city_slot(void);
void city_side(MapDef *m, int slot);
void city_side_back(void);
void city_freeze(void);
void city_draw_frozen(void);
int city_door_near(float x, float z, float r, DoorSpot *o);
int city_room_door(const MapDef *m, int tx, int tz, int dx, int dz, DoorSpot *o);
void city_relight(void);
void city_lights(float time);
void city_glows(void);
void city_steam(float time);
void city_draw(void);
float world_ground(float x, float z);
float world_ground_at(float x, float y, float z); /* y rozstrzyga: na wiadukcie czy pod nim */
/* town.c: duże miasto */
void city_stream(float x, float z, int sync);     /* wczytaj kwartały wokół punktu (sync: od razu wszystkie) */
int town_wide(void);
const char *miasto_street(int i);   /* bieżąca mapa to nowe miasto 5 x 5 km */
int town_active(void);
int town_level(float x, float y, float z);        /* 1 = na wiadukcie (nie dotyczą kafle pod spodem) */
int town_barrier(float x, float y, float z, float r, float *nx, float *nz, float *depth);
int town_light_state(int node, int ns);           /* sygnalizacja: 0 czerwone, 1 żółte, 2 zielone dla kierunku ns */
int town_path_pt(int path, float s, float *x, float *y, float *z, float *dx, float *dz); /* punkt drogi krzywoliniowej */
float town_path_len(int path);
int town_roof(float x, float y, float z);        /* jezdnia albo tory nad głową */
void splash_at(float x, float y, float z, float vx, float vz, float k); /* rozbryzg wody z kałuży (auta.c); k = siła */
int car_roofless(int i);
int town_road_over(float x, float z);              /* droga krzywoliniowa (wiadukt, droga górska) w tym punkcie */
void ui_open_stations(int from);                   /* wybór stacji docelowej (plan.c) */
void ui_open_plan(void);                           /* plan miasta: klawisz M */
void plan_update(void);
void plan_draw(void);
int town_zebra(int x, int z);                    /* pasy dla pieszych na tym kaflu jezdni: 1 = idzie się wzdłuż x, 2 = wzdłuż z, 0 = brak */
float town_walk_time(float x, float z, int ns);  /* sekundy do końca zielonego dla pieszych (99 = bez świateł, 0 = czerwone) */
int town_crossing(float x, float z, int ns, int *state); /* skrzyżowanie w pobliżu: 1 = ze światłami, 0 = bez, -1 = brak */
int town_station_count(void);                      /* stacje kolejki „L” */
const char *town_station_name(int i);
int town_park_spot(int k, float *x, float *z, float *ang);   /* k-te stanowisko na parkingach (town_lot.c) */
int town_pump_near(float x, float z, float r, float *px, float *pz);
typedef struct { int deco; float x, y, z, yaw; } TownPump;
int town_pumps(float x, float z, float r, TownPump out[2]); /* oba dystrybutory najbliższej stacji */
int town_place(int i, int kind, float *x, float *z);
void lots_draw(void);
int station_filling(void);                        /* stacja.c: tankowanie pistoletem z wężem */
int station_holding(void);                        /* pistolet dystrybutora w ręku (broń schowana) */
int station_busy(void);                           /* ręka zajęta: station_control() zamiast sterowania */
float station_lower(void);
int station_state(int what);                      /* test: 0 = stan pistoletu, 1 = niezapłacone centy */
void station_control(void);
int station_can(void);                            /* R: kanister na wynos */
void station_reset(void);
void station_map(void);
void station_draw(void);
void station_debug_filler(void);
const char *station_prompt(void);
int station_use(void);
void station_update(float dt);
void station_hud(void);
int car_low_fuel(void);                           /* gracz jedzie na resztce paliwa */
int town_station_spot(int i, int side, float *x, float *z, float *yaw); /* dół schodów na peron */
float town_station_s(int i, int *rail);            /* położenie stacji na trasie */
const char *town_street_name(float x, float z, int ns);
void town_dynamic_draw(void);                     /* sygnalizacja, fontanna, drobne animacje */

/* ------------------------------------------------------------------ bohater */
typedef struct { char id[24]; char text[120]; int done; } Quest;
typedef struct {
  int hp, mhp, armor;
  int clock, day;   /* pora dnia: minuty od północy, numer dnia */
  int gold;
  int inv[MAX_ITEMS];
  int vars[MAX_VARS];
  int hasWpn[WPN_COUNT], ammo[WPN_COUNT], clip[WPN_COUNT];
  int weapon;
  Quest q[MAX_QUESTS]; int nq;
  long playFrames;
  char objective[120];
} Hero;
extern Hero H;
void quest_set(const char *id, const char *text);
void quest_done(const char *id);
int save_exists(void);
int save_game(void);
const char *story_errors_text(void); /* pierwsze błędy danych: plik, linia, opis */
/* clock.c: pora dnia i pogoda */
extern float g_nightK, g_rainK, g_duskK; /* 0..1: noc, deszcz, złota godzina */
/* pełny stan pogody: KxWeather g_wx (kx_weather.h) */
void clock_weather(int kind, int snap); /* wymuszona pogoda (KXW_*, -1 = naturalna); snap = od razu */
void clock_weather_rain(float k);       /* debug: deszcz o zadanej sile */
void clock_weather_tick(void);          /* 60 Hz: błyskawice i grzmoty */
int game_doy(void);                     /* dzień roku (1..365) wg kalendarza gry */
float clock_night(int minutes);
void clock_tick(void);
void clock_update_env(void);
int clock_hour(void);
const char *clock_text(void);
int clock_sleep_until(int hour);
int shop_hours(int sign, int *open, int *close);
int shop_is_open(int sign);
void autosave_request(void);  /* zapis przy najbliższej bezpiecznej okazji */
int autosave_indicator(void); /* >0: pokaż ikonę zapisu */
int load_game(void);
void hero_new(void);

enum { MODE_TITLE, MODE_WORLD, MODE_BATTLE, MODE_MENU, MODE_SHOP, MODE_GAMEOVER, MODE_ENDING, MODE_TYCOON, MODE_TRAVEL, MODE_PLAN, MODE_GARAGE, MODE_INV, MODE_COURT, MODE_FIT };
extern int g_mode;
extern long g_frame;
void game_set_mode(int m);
extern int g_fade;
extern int g_autofade;

/* ------------------------------------------------------------------ świat 3D */
typedef struct {
  EntDef *d;
  float x, z, ang;       /* pozycja (środek w jednostkach kafli), kierunek patrzenia */
  float homeX, homeZ;
  int vis, dead, busy;
  /* walka */
  int hostile, ally, hp, maxhp, state, stateT, cool, hitT, deadT, enemyDef;
  float tx, tz;          /* cel ruchu */
  int walkT, moving, shootT;
  int talkT;
  int htype;        /* typ postaci 3D (-1 = przedmiot) */
  float animT;
  int cop;          /* policjant z pościgu (law.c): nie liczy się jako wróg misji */
  int spawnT;       /* >0: jeszcze za drzwiami (pojawi się za tyle klatek) */
  float hairAx, hairVx, hairAz, hairVz, prevAng; /* bezwładność włosów */
  int patrol, patT; float patX, patZ; /* patrol między homeX/Z a patX/Z: 1 tam, 2 z powrotem; patT = postój z rozglądaniem */
  int atTable;        /* siedzi na krześle przy stoliku z mapy (nie rysuj własnego) */
  float goalX, goalZ; /* wbieganie z drzwi na pozycję (state 3) */
  HumanAnim an;       /* przejścia animacji, spojrzenie, szmaciana lalka */
  int taken;          /* przejął go wróg o tej samej twarzy: nie wraca na scenę */
  int limp;           /* po opatrzeniu: 1 trzyma się za brzuch, 2 ciągnie nogę */
  int variant; float lift; /* wygląd z human_variant (do zwolnienia); wysokość siedzenia */
} Ent;

typedef struct {
  int map;
  Ent *ents; int n;
  float px, pz, yaw, pitch, bob, bobT;
  float gy;             /* wysokość podłoża pod stopami (wzgórza, wiadukt) */
  int way; float wayX, wayZ; /* własny znacznik z planu miasta */
  int ride;             /* jazda kolejką „L”: indeks pociągu + 1 (streetlife.c) */
  float ppx, ppz, pbob; /* poprzedni krok logiki (interpolacja rysowania) */
  float vx, vz, vy, jumpY, landT; /* ruch gracza z bezwładnością, skok */
  int region;          /* region dużej mapy, w którym jest gracz (-1 brak) */
  char banner[64];     /* nazwa miejsca na banerze */
  int time, trans, tMap, tX, tY, tDir, grace;
  int tExact; float tPx, tPz, tYaw;      /* przejście w dokładne miejsce (wyjście ze sklepu) */
  int retMap; float retX, retZ, retYaw;  /* skąd weszliśmy do lokalu (warp @powrot) */
  float crouch; /* 0 stoi .. 1 kuca */
  int seated; float seatEye, standX, standZ; /* siedzenie na krześle/ławce */
  int bannerT;
  int hurtT, flashT;
  int enemiesAlive;
} World;
extern World W;
/* ---- druga strona drzwi (world3d.c, przejscie.c) */
void world_prepare(int map, int *tx, int *ty, int *dir); /* ustala, dokąd prowadzą drzwi (plan wnętrza już istnieje) */
void world_prepare_build(void); /* buduje to wnętrze razem z ludźmi, bez wchodzenia; następne world_load_map(map) tylko je podstawi */
extern int g_people_warm; /* ile kroków przechodnie „odgrywają” przed wejściem gracza na ulicę */
void world_keep_side(void);  /* następne world_load_map zostawi obecny pokój jako nieruchomy obraz za drzwiami */
void world_drop_side(void);
void world_eye_set(float y); /* ciągłość wysokości oczu przy zmianie świata */
void world_door_done(void);
void world_look(float dx, float dy);
/* plywanie.c */
int plyw_on(void);                       /* bohater płynie (nie sięga dna) */
int plyw_seen(float x, float z);             /* czy stojący w (x,z) widzi bohatera w wodzie: mur nabrzeża i pokład mostu zasłaniają */
int plyw_shore(float x, float z, float *sx, float *sz); /* brzeg, z którego (x,z) ma najbliżej do bohatera w wodzie; 0 = bohater nie jest w wodzie */
int plyw_soak(void);                       /* 0..1500: przemoczone buty chlupią jeszcze chwilę po wyjściu */
float plyw_wade(void);                   /* zanurzenie 0..1 podczas brodzenia, 1 = pływa */
int plyw_solid(int c, float x, float z); /* czy kafel zatrzymuje bohatera: woda, mur nabrzeża, balustrada */
void plyw_move(float *spd);              /* przed ruchem: prędkość w wodzie, nurt */
void plyw_after(void);                   /* po ruchu: wysokość, upadek do wody, wyjście */
int plyw_use(void);                      /* E: drabinka */
const char *plyw_hint(void);
void plyw_draw(void);
void woda_tick(void);                    /* co krok logiki: fale, łodzie, dźwięk brzegu */
void woda_draw(void);                    /* łodzie i kaczki */
void woda_reset(void);
int garage_sunk(int car);                /* własne auto zatonęło: 1 = trafiło do garażu */
int przejscie_active(void);
int przejscie_begin(void);
void przejscie_update(float dt);
void przejscie_draw(int b);
void przejscie_tick(float dt);
int lom_begin(int hits);     /* łomem w drzwi przed nami; 0 = tu nie ma jak podważyć */
int lom_step(float dt, int hold); /* 0 trwa, 1 właśnie szarpnął, 2 drzwi puściły, -1 odłożony */
float lom_progress(void);
void lom_draw(void);
float przejscie_stow(void); /* 0 broń w ręku, 1 schowana */
/* co jest w kadrze: PZ_ZAMK drzwi jeszcze zamknięte; PZ_WEJSCIE widać przygotowany pokój; PZ_WYJSCIE stoimy w obrazie pokoju, za drzwiami żywa ulica; PZ_ZA minęliśmy próg; PZ_PO już w środku */
enum { PZ_NIC, PZ_ZAMK, PZ_WEJSCIE, PZ_WYJSCIE_ZAMK, PZ_WYJSCIE, PZ_ZA, PZ_PO };
int przejscie_view(float a, RCam *cam, RCam *other, RPortal *q, float *clip);

void world_audio(void);
/* bagażnik i stan auta zapamiętywany w garażu */
#define TRUNK_N 10
typedef struct { int cash; u8 wpn[WPN_COUNT]; short ammo[WPN_COUNT]; struct { short id, n; } it[TRUNK_N]; } CarTrunk; /* id -1/0 z n = 0: puste */
typedef struct { int used; float fuel; unsigned gone, loose; int flat, nd, burnt; RDent dent[R_MAXDENT]; CarTrunk tr; } CarExtra;
/* samochody (vehicle.c) */
void cars_build(void);
void cars_init_map(void);
void cars_update(void);
void cars_audio_tick(void); /* co klatkę, w każdym trybie: ucisza silniki, gdy świat stoi */
void cars_draw(void);
void cars_lights(int night);
void cars_hud(void);
int cars_camera(RCam *cam, float alpha);
int cars_mirror(const RCam *cam, RMirror *m); /* lusterko wsteczne w kadrze z kabiny */
int cars_near(void);
int cars_enter(void);
int cars_stand_at(float x, float z, float r); int cars_gen(void); /* zmienia się, gdy lista aut zaczyna się od nowa */
int cars_place_y(int type, int col, float x, float y, float z, float ang, int keep); void cars_lid(int i, int dr, float k); void cars_carry(int i, float dy); /* nad podłogą na wysokości y; pokrywa DR_*; podnoszenie razem z podłogą */
int cars_place(int type, int col, float x, float z, float ang, int keep); /* postaw auto; keep = nie znika z daleka */
typedef struct { float x, y, z, ang, speed, hp; int type, col, own, cop, ai, police; } CarInfo; /* own: 1 własne, 2 kradzione */
enum { VT_SEDAN, VT_COUPE, VT_ROADSTER, VT_LIMO, VT_TAXI, VT_POLICE, VT_VAN, VT_PICKUP, VT_TRUCK, VT_COAL, VT_TANKER, VT_BOXTRUCK,
  VT_TUDOR, VT_WAGON, VT_AERO, VT_SPEEDSTER, VT_SPECIAL, VT_PHAETON, VT_HEARSE, VT_AMBUL, VT_N }; /* kolejność jak w tools/props/auta.py (MODELS); numery trafiają do zapisów, więc nowe zawsze na koniec */
typedef struct { const char *name; float vmax, accel, grip, mass; int price, fixed; float L; } VehInfo; /* fixed: stały lakier */
int cars_count(void);
void cars_extra_get(int i, CarExtra *o);
void cars_extra_set(int i, const CarExtra *o);
void cars_fix(int i, int body);                          /* warsztat: body = także blacha i szyby */
/* auta.c, auta_akcje.c: części, zniszczenia, wsiadanie, kradzież, maska, bagażnik, paliwo */
void auta_build(void);
void auta_lights(void);
/* pociski.c: prawdziwe naboje. owner: 0 gracz, 1 wróg albo policja, 2 sojusznik; ent = numer strzelca w W.ents albo -1 */
void pocisk_player(int w, float yaw, float pitch, float dmg);
void pocisk_npc(V3 muz, V3 to, float r, V3 tv, float chance, int w, float dmg, int owner, int ent, int delay);
V3 pocisk_hero(float *r, V3 *vel, float *ck);
void pocisk_at_car(V3 muz, int car, int what, float chance, int w, float dmg, int owner, int ent);
void pocisk_kompan(int car, int what); /* pasażer gracza strzela przez okno do auta */
int pocisk_friend(const Ent *me, V3 muz, V3 to);
int pocisk_human(const HumanAnim *an, int type, float x, float y, float z, float yaw, float grow, V3 a, V3 c, float *t, V3 *n);
int pocisk_threat(float *x, float *z);
void pociski_update(void);
void pociski_debug(int n, char **t);
void pociski_draw(void);
void pociski_reset(void);
void pociski_car_gone(int car);
void combat_bullet(Ent *e, int w, float dmg, int owner, V3 at, V3 dir, int part);
void combat_fx(void);
void pocisk_streak(V3 a, V3 b, float w); /* świetlista kreska */
void combat_blood(V3 at, V3 dir);
void combat_chips(uint32_t c); /* barwa odprysków dla combat_burst(..., 2) */
void pocisk_from_car(int car); /* następne strzały padają z tego auta: nie trafiają w nie same */
void cars_occupant_hit(int i, int seat, float dmg, int byPlayer); /* postrzelony kierowca albo pasażer */
void cars_shot_at(int i);  /* ktoś strzela do tego auta */
float cars_duck(void);     /* 0..1: gracz schylony za drzwiami */
int streetlife_ray(V3 a, V3 c, int skip, float *t, V3 *n, int *part);
void streetlife_dead(const HumanAnim *an); /* ten człowiek nie żyje */
void streetlife_bullet(int k, V3 at, V3 dir, float dmg, int byPlayer, int part);
int city_ray(V3 a, V3 b, KxRayHit *h); /* 1 trafione, 2 szyba, 0 nic, -1 brak siatek */
void cars_glass(int i, int which);
void cars_explode(int i);
int auta_use(void);                                      /* E przy aucie; 1 = obsłużone */
const char *auta_prompt(void);                           /* podpowiedź interakcji albo NULL */
int akcja_active(void);
void akcja_update(void);
int akcja_cam(RCam *cam);
void akcja_draw(void);
void akcja_hud(void);
void auta_debug(const char *what, float a);
int kokpit_qa(int only, int all);
void kokpit_drivers(void);
int kokpit_board_qa(int only);
void kokpit_tune(int ex, int seed, float sec);
void cars_who(int seat, int type);
void cars_oko(const float *v);
int auto_probe(const char *what); /* testy: paliwo, silnik (hp), klucz (1 = trafiony moment naprawy) auta gracza albo najbliższego */
/* ludzie.c: kierowca wysiada z rękami w górze (type: typ postaci); wybuch przewraca ludzi */
void *streetlife_surrender(float x, float z, float ang, int type, int thrown); /* HumanAnim * przechodnia; thrown: leży, upadek nadaje wołający */
void cars_scare(float x, float z);
void akcja_exit(void);
void akcja_trunk_draw(void);
const GMesh *item_gmesh(int item, float *radius); /* ekwipunek.c */
void streetlife_blast(float x, float z, float r);
int cars_info(int i, CarInfo *o);
int cars_seat(int i, int seat, V3 *head, float *yaw);    /* położenie oczu: 0 kierowca, 1 pasażer z przodu */
int cars_spec(int type, VehInfo *o);
u32 cars_color(int k);
void cars_set(int i, int own, float hp, int show);
void cars_paint(int i, int col);
void cars_remove(int i);
void cars_damage(int i, float d);
void cars_cop_set(int i, int st);
void cars_chase(int lvl, float x, float y, float z);   /* pościg: odznaki 0..5 (ile radiowozów i jak ostro) i dokąd */
#define CORNER_POLE 0.72f /* słup sygnalizacji i tablic: odsunięty od krawężnika, żeby skręcające auta o niego nie zahaczały */
int cars_curb_spot(float x, float z, float *ox, float *oz, float *oang);
void cars_curb_facing(float x, float z); /* następne miejsce przy krawężniku: przodem ku trasie do (x,z); 0,0 wyłącza */
int cars_mission(int type, int col, float x, float z, float tx, float tz, int flee, float speed); /* auto fabularne jadące do celu */
int cars_is_mission(int i);
int cars_mission_done(int i);
void cars_mission_hold(int i, int on);
int cars_mission_roam(int i);
int cars_push_out(float *x, float *z, float gy, float r);
int cars_route(float x, float y, float z, float tx, float tz, float (*pt)[2], int max); /* trasa po ulicach */
void cars_autopilot(int on);                              /* test: ucieczka po ulicach bez gracza */
void cars_chase_soft(int on);                            /* kontrola drogowa zamiast pościgu */
void cars_captive(int i);                                /* gracz wieziony autem i; -1 = na wolność */
int cars_is_captive(void);
void cars_convoy_hold(int on);
void cars_convoy_empty(int on);                          /* konwojenci wysiedli */
void cars_clear_road(float x, float z, float r);
void cars_convoy_escort(int i);
void cars_ready(int i);
void cars_window_look(int on);
int cars_limit(void);                                    /* ograniczenie prędkości na tej ulicy [mph], 0 = poza ulicą */
int cars_far_spot(float x, float z, float dmin, float dmax, float *ox, float *oz);
void cars_force_out(void);                               /* wysadź gracza z auta (aresztowanie) */
/* domy.c: wnętrze każdego budynku, mieszkańcy, włamania, własne mieszkania */
void domy_init(void);                                    /* po wczytaniu danych: dwie wolne mapy na wnętrza */
int domy_slot(int map);                                  /* 0/1 = mapa z generatora, -1 = zwykła */
void domy_warp(EntDef *d);                               /* przejście WARP_DOM */
void domy_commit(int *tx, int *ty, int *dir);                                  /* tuż przed world_load_map: ułóż zamówione wnętrze */
void domy_loaded(void);                                  /* tuż po world_load_map */
int domy_use(Ent *t, Ent *door);                         /* E: postać, rzecz albo drzwi; 1 = obsłużone */
int domy_keys(Ent *door);                                /* R przy drzwiach: wytrych */
const char *domy_prompt(Ent *t, Ent *door);
void domy_update(void);
void domy_draw(void);
void domy_lights(void);
void domy_hud(void);
int domy_busy(void);                                     /* minigra z zamkiem: gracz stoi */
void domy_script(const char *what);
void domy_new(void);
void domy_save(FILE *f);
int domy_load_line(const char *line);
int domy_flats(int i, float *x, float *z, const char **label); /* własne mieszkania na planie miasta; 0 = koniec */
void domy_debug(const char *a, const char *b, const char *c);
/* script.c: rozmowa i wybór układane w locie */
void script_ask(const char *name, int type, const char *text, const char *const *opt, unsigned on, int n, void (*cb)(int));
/* zamek.c: minigra z zapadkami */
typedef struct { int pins, set; float ph[5], sp, err, okT, t; const char *title; } LockGame;
enum { LOCK_WAIT, LOCK_OPEN, LOCK_SLIP, LOCK_QUIT };
void lock_begin(LockGame *g, int pins, int tools, const char *title);
int lock_step(LockGame *g, float dt);                    /* co krok logiki: LOCK_* */
void lock_hud(const LockGame *g, const char *hints);
void stash_open(CarTrunk *t, const char *title);         /* przekładanie rzeczy między bohaterem a schowkiem (auta_akcje.c) */
/* law.c: przestępstwa, poziom poszukiwania, policjanci, aresztowanie */
enum { CR_THEFT, CR_CARJACK, CR_COPCAR, CR_HIT, CR_SHOT, CR_RAM, CR_COPHIT, CR_COPKILL, CR_BURGLARY,
       CR_SPEED, CR_RED, CR_BUMP, CR_WALK, /* wykroczenia drogowe: jedna gwiazdka, patrol zatrzymuje i wypisuje mandat */
       CR_FLEE, CR_TICKET, CR_BRIBE, CR_ESCAPE, CR_COUNT };
int sen_can(void); int sen_use(int any); int sen_active(void); void sen_update(void); void sen_reset(void); int sen_cam(RCam *c); int sen_under(float *x, float *z, float *yaw); /* sen.c */
float camY_(void); /* wysokość oczu gracza */
void brk_draw(void); /* lamane.c */
void combat_burst(V3 p, V3 dir, int n, int kind); /* combat.c: iskry 0, szkło 1, pył 2 */
void law_crime(int kind, float x, float z);
void law_report(int kind, float delay);                   /* ktoś już zadzwonił: patrol za tyle sekund */
void law_update(void);
void law_map_changed(void);
int law_stars(void);
int law_hidden(void);                                    /* policja straciła gracza z oczu */
void law_clear(void);
void law_debug(void);
void law_face(void);
void law_block(float dist);
void law_blind(float s);
void law_trunk(void);
void law_draw_hud(float y);
void law_blips(float cx, float cy, float ts, float ca, float sa, float lim);
void combat_move(Ent *e, float tx, float tz, float speed);
void combat_kill(Ent *e);
/* patrol.c: zatrzymanie jako scena, szarpanina, ręce do góry */
int patrol_scene(void);                                  /* trwa aresztowanie: gracz nie steruje */
int patrol_surrender(void);                              /* gracz stoi z rękami w górze i czeka na policję */
int patrol_holds(void);                                  /* policjant trzyma gracza albo gracz stoi z rękami w górze: bez broni */
float patrol_slow(void);                                 /* ile z kroku zostaje w uścisku */
float patrol_hands(void);                                /* 0..1 uniesione ręce (widok z oczu) */
int patrol_cam(RCam *cam);
void patrol_draw(void);
void patrol_pose(Ent *e, HumanPose *p);
void patrol_lights(void);
void patrol_hud(void);
int patrol_cuffed(void);                /* bohater ma ręce skute z tyłu */
int patrol_stage(int what);             /* testy: 0 etap sceny, 1 ilu policjantów na nogach, 2 uścisk */
int patrol_out(int car, int seat);                       /* z tego fotela ktoś już wysiadł */
int patrol_man(int car, int seat);                       /* kto siedzi w radiowozie; seat 1: -1 = nikt */
int patrol_busy(int car);                                /* załoga jest na zewnątrz: auto czeka */
int law_ent_update(Ent *e);                              /* policjant: 1 = ruch obsłużony (aresztowanie), 0 = walczy */
const char *law_crime_name(int k);
int law_minor(int kind);
int law_stopping(void);
int law_stay_in(void);                                   /* kontrola drogowa: pierwsze E tylko ostrzega; 1 = można wysiąść */
void law_warp_police(void);
void law_fire(void);                                     /* padły strzały: policja odpowiada ogniem */
int law_flee(const char *msg);                           /* ucieczka przed kontrolą albo wykryte auto z listy */
int law_guards_out(int car, int n);                      /* z radiowozu wysiadają uzbrojeni policjanci (konwój) */
int law_player_down(void);                               /* gracz padł od kul policji: szpital zamiast końca gry */
void law_script(const char *what);                       /* polecenie skryptu: law free|jail|hospital */
void law_wanted(int stars);                              /* misja: od razu tyle odznak */
/* wyrok.c: kartoteka i dowody, mandaty, akt oskarżenia, konwój, odbicie przez rodzinę, więzienie */
enum { WYK_NIC, WYK_SWIADEK, WYK_POLICJA };              /* kto to widział */
void wyrok_note(int kind, int proof);
void wyrok_evaded(void);                                 /* policja zgubiła gracza: z dowodów robią się poszlaki */
void wyrok_clear(void);                                  /* teczka wpadła za szafę */
void wyrok_new(void);
void wyrok_soft(void);                                   /* poddał się dobrowolnie: łagodniejszy wyrok */
int wyrok_state(void);
int wyrok_active(void);                                  /* gracz w rękach sądu: bez zapisu, menu i ekwipunku */
void wyrok_start(int stars, int hurt);
void wyrok_update(void);
void wyrok_ui_update(void);
void wyrok_ui_draw(void);
void wyrok_hud(void);
void wyrok_lights(void);
int wyrok_hold_allies(void);                             /* ludzie rodziny czekają w zasadzce */
int wyrok_dmg(const Ent *e, int dmg);
void wyrok_save(FILE *f);
int wyrok_load_line(const char *line);
void wyrok_debug(const char *a, const char *b);
void mandat_open(int kind, int mph, int lim, int stolen, void (*done)(int res)); /* res: 1 załatwione, 0 auto z listy skradzionych */
/* mission.c: cele misji, liczniki, śledzenie i pościgi, sejf, punkty kontrolne, karty tytułowe, kamera scen */
enum { MI_REACH, MI_PARK, MI_BOARD, MI_MCAR, MI_NPCCAR, MI_TAIL, MI_WRECK, MI_LOSECOPS, MI_WANTED, MI_TIMER, MI_GUARD, MI_STEALTH, MI_SUB, MI_WAITSUB,
       MI_CHECKPOINT, MI_FAILED, MI_TITLE, MI_TIME, MI_WEATHER, MI_RIDE, MI_CAM, MI_SAFE, MI_SETCLOCK, MI_DISMISS, MI_SURVIVE, MI_CREW,
       MI_SHOT, MI_ACTOR, MI_EXIT, MI_GO, MI_WAITGO, MI_ACT, MI_TURN, MI_PLACE, MI_CHAPTER, MI_PASSED, MI_COUNT };
extern const char *MI_NAMES[MI_COUNT];
void mission_reset(void);
int mission_exec(Cmd *c);                /* polecenie skryptu: 0 = dalej, 1 = skrypt czeka na cel, 2 = czeka i blokuje gracza */
int mission_poll(void);                  /* cel: 0 trwa, 1 gotowe, 2 porażka (skok do etykiety) */
int mission_jump(void);                  /* etykieta porażki bieżącego celu */
void mission_tick(void);
void mission_hud(void);                  /* licznik, paski, napisy rozmów w tle */
void mission_overlay(void);              /* karta tytułowa, sejf, zegar */
int mission_title_draw(void);
int mission_marker(float *x, float *z);
int mission_cam(RCam *cam);
void hud_new_goal(void);
float hud_card_bottom(void);                 /* następny cel wjedzie na środek ekranu, zanim schowa się w rogu */
void hud_goal_seen(void);
int mission_cam_on(void);                /* trwa ujęcie z polecenia cam */
/* scena.c: reżyser rozmów, obsada scen, wstawki pokazujące cel, karty misji */
int scena_on(void);                      /* kamera sceny działa (rozmowa albo wstawka) */
int scena_busy(void);                    /* trwa wstawka: gracz i cele misji czekają */
int scena_frozen(void);                  /* świat walki stoi: nikt nie strzela do bohatera w trakcie sceny */
void scena_reset(void);
void scena_tick(void);
int scena_cam(RCam *cam);
void scena_lights(void);
void scena_hero_draw(void);
int scena_directs(const Ent *e);         /* postać prowadzi scena, nie jej zwykłe zachowanie */
void scena_line(int sp, int to, const char *text, int chars);
void scena_page(int chars);
void scena_menu(void);
void scena_cut_short(void);              /* przewijanie: skończ bieżącą wstawkę */
int scena_walking(void);
void scena_finish_walks(void);
void scena_draw_ui(void);
int scena_card_on(void);
void scena_card(const char *t1, const char *t2, int done);
int scena_show_car(int car, const char *cap, float dur);
int scena_show_place(float x, float z, float r, int level, int move, const char *cap, float dur);
int scena_show_ents(Ent **e, int n, const char *cap, float dur, int kind);
int scena_show_enemies(const char *cap);
int scena_shot(const char *what, int level, int move, float dur, const char *cap, float x, float z, int size);
int scena_rel(const char *at, float dx, float dz, float *x, float *z, float *ang);
void scena_actor(const char *id, int sp, float x, float z, float ang, const char *clip, int door);
void scena_exit(const char *id);
void scena_go(const char *id, float x, float z, int run);
void scena_goto(const char *id, const char *id2, int run);
void scena_place(const char *id, float x, float z, float ang);
int scena_seen(float x, float z);     /* gracz może teraz zobaczyć to miejsce: nikt nie ma prawa się tu pojawić ani zniknąć */
void scena_comes(Ent *e);
int scena_goes(Ent *e);
int scena_leaving(const Ent *e);
void scena_stays(Ent *e);
void scena_takeover(Ent *q);
int scena_arriving(void);             /* rozmówca dopiero nadchodzi: kwestia czeka */
void scena_ranny(int sp);             /* mówcę z misji gra ranny z ostatniej walki */
void scena_leave(Ent *e);             /* odchodzi w swoją stronę i znika dopiero poza wzrokiem */
void scena_limp(Ent *e, int kind);
/* ---- ranni.c: trafiony w ciało może przeżyć, leży ranny i mówi */
void ranni_reset(void);
void ranni_tick(void);
int ranni_fall(HumanAnim *an, int type, float *x, float *z, float *ang, Ent *e, int ped, int part, int w); /* padł: 1 = jeszcze żyje */
void ranni_forget(const HumanAnim *an);
int ranny_zyje(const HumanAnim *an);
void ranny_bullet(const HumanAnim *an, V3 at, V3 dir, int part);
int ranny_pose(const HumanAnim *an, HumanPose *p);
int ranny_eye(const Ent *e, V3 *o);
int ranny_lezy(const HumanAnim *an);   /* głowa na ziemi (nie siedzi i nie podpiera się) */
const char *ranny_prompt(void);
int ranny_use(void);
void ranny_talk(Ent *e);
Ent *ranny_talk_ent(void);
int ranny_pada(void);
Ent *ranny_pick(int type);
void ranny_script(const char *what);
int ranni_licz(int st);
void ranni_debug(void);
void combat_debug_hit(int c, int sure);
void ranni_debug_pose(int k);
void people_healed(int k);
void scena_act(const char *id, const char *clip, int once, int prop);
void scena_turn(const char *id, const char *to, float ang);
void scena_passenger(int sp);            /* mówca, który siedzi obok bohatera w aucie (-1 = nikt) */
void scena_companion(int sp, int car);   /* jw., ale najpierw czeka na zewnątrz i sam wsiada */
int scena_passenger_want(void);          /* typ postaci, która ma jechać z bohaterem, albo -1 */
void kompan_meet(int type, int car, float x, float z);          /* pasażer czeka przy aucie (zaloga.c); x = z = 0: przy swoich drzwiach */
int kompan_take(int type, float *x, float *z, float *yaw);      /* scena przejmuje go jako aktora */
void kompan_reset(void);
void kompan_draw(void);
int kompan_state(void);
void crew_draw(void);
float scena_seat_talk(int seat);
float scena_clear(V3 a, V3 b);           /* czy z punktu a widać b: 0..1 (własne ujęcia kamery) */
void scena_pose(const Ent *e, HumanPose *p); /* mowa, spojrzenie i klip narzucony przez scenę */
void mission_map_leaving(void);
void mission_map_loaded(void);
void mission_blips(float cx, float cy, float ts, float ca, float sa, float lim);
const char *mission_fail_text(void);     /* powód porażki na ekranie końca albo NULL */
void mission_fail_clear(void);
/* wydarzenia miejskie (events w danych) */
void events_reset(void);
void events_update(void);
int events_blip(float *x, float *z);
int events_force(const char *id);
int events_turn(const char *sprite, float *x, float *z, float *ang);
/* garage.c: własne auta, salon i warsztat */
void garage_reset(void);
void garage_map_leaving(void);
void garage_map_loaded(void);
void garage_save(FILE *f);
int garage_load_line(const char *line);
void garage_open(int salon);
void garage_update(void);
void garage_draw(void);
int garage_cam(RCam *cam);
void garage_impound(void);
int garage_marker(int k, float *x, float *z);          /* 1 auto w mieście, -1 pomiń, 0 koniec listy */
int cars_coming(float x, float z, float t); /* czy jadące auto dojedzie tu w ciągu t sekund */
void streetlife_flee(float x, float z, float ang);         /* ktoś wyskakuje z auta i ucieka */
void streetlife_scare(float x, float z, float r);         /* strzały: przechodnie uciekają */
int streetlife_witness(float x, float z, float r);
int people_cop_sees(float x, float z, float r);            /* policjant na chodniku (ruch, obchód) widzi to miejsce */
int people_cop_take(float x, float z, float r);            /* rusza w pościg pieszo: przechodzi do patrol.c; 1 = był taki */
int streetlife_shot(float ox, float oz, float dx, float dz, float maxT, float *hitT); /* kula trafia przechodnia */
int streetlife_ped_near(float x, float z, float r); /* przechodzień w promieniu r (dla kierowców) */
void cars_debug(void);
int cars_block(float x, float z, float r);
int car_player(void);
void cars_showcase(int from, float ang); /* test: typy aut od podanego, w rzędzie przed graczem */
/* streetlife.c: przechodnie i kolejka nadziemna */
int tile_move_solid(int c);
void city_phys_begin(void);   /* po kxp_reset: bryły wszystkich ruchomych rekwizytów od nowa */
void city_phys_props(void);   /* bryły rekwizytów z nowo wczytanych kwartałów */
void city_draw_props(void);
void city_props_sounds(void);
int streetlife_car_hit(float x, float z, float ang, float hl, float hw, float speed); /* auto potrąca przechodniów */  /* kafel blokuje ruch postaci (rekwizyty mają osobne kształty) */
struct KxColl *city_coll(void); /* siatka kolizji rekwizytów bieżącej mapy (kx_coll.h) */
/* ludzie.c: mieszkańcy z planem dnia */
/* mieszkaniec oglądany z bliska (domy.c): prawdziwy z ulicy (res >= 0) albo dorobiony z ziarna */
enum { J_CLERK, J_BOSS, J_WORKER, J_SHOP, J_HOUSEWIFE, J_PENSIONER, J_KID, J_THUG, J_BUM, J_NIGHT, J_ARTIST, J_N };
typedef struct { unsigned seed, sur; u8 kind, job, sex; short res; } Osoba; /* sur: ziarno nazwiska rodziny (0 = własne) */
int people_home(int bld, Osoba *o, int max);             /* mieszkańcy budynku */
int people_work(int bld, Osoba *o, int max);             /* pracownicy budynku */
void people_make(unsigned seed, int job, int sex, Osoba *o); /* job, sex: -1 = losowo */
enum { AT_HOME, AT_WORK, AT_OUT };
int people_at(const Osoba *o);                           /* gdzie jest teraz według planu dnia */
int people_asleep(const Osoba *o);
void people_names(const Osoba *o, const char **first, const char **last);
const char *people_job(const Osoba *o);
const char *people_line(const Osoba *o, unsigned h);
void people_say(const char *who, const char *line);
/* praca.c: tragarze przy ciężarówkach; i = miejsce * 4 + rola (0, 1 tragarze, 2 na pace, 3 brygadzista) */
typedef struct { float x, y, z, ang, t, blend, atYaw; int clip, gest, prop, walk, once; V3 at; } WorkPose;
void work_map(void);
int work_slots(void);
int work_spot(int i, float *x, float *z, float *yaw, int *role);
int work_ready(int i);
void work_join(int i);
void work_leave(int i, int gone);
void work_update(float dt);
int work_pose(int i, WorkPose *o);
int work_deal(int i, char *line, int n);
void work_draw(void);
int work_debug(int i, float *x, float *z, float *yaw);
int work_state(int what);
void work_debug_mode(int i, int mode, int bed);
void work_debug_go(int i, int boss);
int work_bay_truck(int i, float *x, float *z, float *ang);
void people_work_fall(int i);              /* człowiek z paki spada na bruk */
void crates_bed_draw(const M4 *m, int n, uint32_t tint);
void people_map(void);
void people_update(float dt);
void people_spawn_step(int first);
void people_draw(void);
extern int g_free;
void game_free(void);
void auta_debug(const char *w, float a);
/* aktorzy scenek ulicznych (ludzie.c): zwykli przechodnie, którymi na chwilę kieruje scenki.c */
int people_act_find(unsigned kinds, float x, float z, float r0, float r1, int seen);
int people_act_new(int kind, float x, float z, float r0, float r1, int cls_);
void people_act_take(int i);
int people_act_state(int i);
void people_act_drop(int i);
int people_act_at(int i, float *x, float *z, float *ang);
float people_act_go(int i, float x, float z, float stop, int run, float v, float dt);
void people_act_face(int i, float x, float z, float dt);
void people_act_look(int i, float x, float z, float t);
void people_act_clip(int i, int clip, int once);
void people_act_gest(int i, int clip);
void people_act_talk(int i, float t, const char *txt); /* mówi przez t s; tekst daje minę i ruch ust */
int people_debug_bump(int co);
int people_push(float *x, float *z, float y, float r);
int *people_act_prop(int i);
int people_unseen(float x, float z);
int people_act_kind(int i);
int people_act_type(int i);
void people_act_dress(int i, const char *typ);
void people_act_walk(int i, const char *clip);
int people_act_cop(int i);
void people_act_fall(int i, float dx, float dz, float up);
void people_act_flee(int i, float x, float z, float v);
void people_act_stop(int i);
void people_act_bare(int i, int bare);
void people_stare(float x, float z, float r, float t, int skip);
int people_jostle(int who, float r, float *hx, float *hz);
/* scenki.c: scenki uliczne z danych (@scenka) */
int scenki_load(const char *text);
const char *scenki_err(void);
void scenki_reset(void);
void scenki_update(float dt);
void scenki_draw(void);
const char *scenki_prompt(void);
int scenki_use(void);
int scenki_blip(float *x, float *z);
int scenki_force(const char *name);
int scenki_probe(const char *what);
void scenki_debug(void);
int scenki_winny(int ped); /* gracz goni go słusznie: uderzenie nie jest przestępstwem */
void scenki_goto(const char *who);
int scenki_eye(int role, float dist, float *x, float *z, float *yaw);
int people_count(void);
float people_crowd(void);                 /* tłok o tej porze i w tej dzielnicy: 0..1,25 */
int people_rail_new(unsigned seed);       /* postać prowadzona przez kolej (kolej.c) */
float people_rail_speed(int i);
int people_rail_ok(int i);
int people_on_track(float x, float z, float r);
int cars_at(float x, float y, float z, float r, float dx, float dz, float *v);
int cars_across(float x, float z, float t, float px, float pz, float fx, float fz);
void people_rail_set(int i, V3 at, float yaw, int pose, int jump);
int people_rail_at(int i, V3 *at, float *yaw);
void weapons_dress(void);                                  /* rękawy bohatera po zmianie ubrania */
/* stroje.c: garderoba bohatera */
void fit_update(void); void fit_draw(void); void fit_world_draw(int shadow); void fit_light(void); int fit_cam(RCam *cam); int fit_oko(V3 *oko); void fit_debug(const char *a, int v); int stroj_proba(int ile); /* przymierzalnia: postać stoi w grze, a zmiany widać od razu */
int stroj_klasa(void);                                     /* 0 robociarz .. 4 najlepszy dom mody */
int stroj_ile(void); const char *stroj_nazwa(int k); int stroj_mam(int k);
void stroj_daj(int k); void stroj_zaloz(int k); void stroj_update(void); void stroj_szafa(void); void stroj_sklep(const char *kto, const char *co, int gdzie);
int garage_ile(void); /* ile aut należy do bohatera */
int garage_kup(int type, int col);                         /* auto z salonu: od razu przy krawężniku; 0 = nie wyszło */
void people_rail_free(int i, int toStreet);
int people_in_new(const Osoba *o, int hat, const char *typ); /* ktoś we wnętrzu; dalej jak people_rail_* */
void people_in_act(int i, int clip, int prop, int how /* 0 stoi, 1 leży, 2 siedzi */);
void people_in_hid(int i, int hid); /* nie widać go: nie rysuje się */
int people_in_front(float r); void people_in_role(int i, const char *r); int people_in_sex(int i);
void people_in_name(int i, char *b, int n);
void people_in_say(int i, const char *line);
void people_in_look(int i, float t);
void people_in_flee(int i);
void hud_info(const char *s);             /* wąska tabliczka z informacją, bez klawisza */
int people_talk_near(void);               /* ktoś, z kim można zamienić słowo */
int people_talk(void);
int people_subtitle(const char **who, const char **line, float *alpha);
void people_debug(void);
void people_debug_hit(int c, int sure);
void people_debug_map(float x, float z);
void people_debug_spot(const char *n);
extern int g_pedBudget;
void streetlife_build(void);
void streetlife_map(void);
void streetlife_update(void);
void streetlife_lights(int night);
int streetlife_station(void);              /* stacja, przy której wejściu stoi gracz (-1 brak) */
int streetlife_board(int from, int to);    /* przejazd: wsiada do pociągu tej samej linii; 0 = brak bezpośredniego */
void streetlife_ride_skip(void);           /* przewiń przejazd do stacji docelowej */
int streetlife_ride_cam(RCam *cam, float alpha); /* kamera pasażera; 1 = w pociągu */
void streetlife_draw(void);
void world_debug_cam(const float *c); /* x y z yaw pitch; NULL = wyłącz */
float world_draw_dt(void); /* czas od poprzedniej klatki rysowania [s] */
void world_debug_clip(int clip, float t); void world_debug_hold(int prop, int wpn, float dist); /* rzecz (PR_*) i broń ustawionych postaci */
void world_debug_man(int type, float yaw);
void world_debug_drop(float push, float ang, float h);
void world_debug_raise(void);
void world_debug_go(float yaw, float fwd, float side, int anim);
void world_debug_lineup(const int *types, int n, int anim, float yaw); void world_debug_models(const float *w);
void combat_damage_ent(Ent *e, int dmg);
void combat_min_ammo(void); /* co najmniej dwa magazynki do posiadanej broni */
/* znacznik celu misji: mapa+kafel albo NPC (id); map<0 i id NULL = brak */
void world_marker_set(int map, int x, int y, const char *npcId);
int world_marker_pos(float *x, float *z); /* pozycja na bieżącej mapie (albo drzwi prowadzące do celu) */
void world_load_map(int map, int tx, int ty, int dir);
void world_update(void);
void world_draw(void);
void world_refresh_visibility(void);
Ent *world_find_ent(const char *id);
int world_solid_at(float x, float z);
int world_los(float x0, float z0, float x1, float z1);
Ent *world_spawn(const char *enemyId, int tx, int ty, int ally); /* NULL = brak miejsca */
int world_enemies_alive(void);
void world_hurt_player(int dmg);
void world_retry(int pct);
void world_mercy_reset(void);
void world_kill_all(void);
int world_reach_test(void); /* debug reach: dojście do wszystkiego we wnętrzach */
void move_circle(float *x, float *z, float dx, float dz, float r, Ent *self);
int world_push_out(float *x, float y, float *z, float r);
void world_draw_ui(void);

/* walka */
void combat_init(void);
void combat_update(void);
void combat_draw_view(void);
float combat_guard(void); /* 0..1 garda gracza (PPM z pustymi rękami) */
float combat_aim(void);   /* 0..1 celowanie z broni (PPM) */
void combat_schowaj(void); float combat_schowana(void); /* broń pod marynarką: 0 w ręku .. 1 schowana */
void combat_ent_update(Ent *e);
int combat_sight(float dist, int run);
int world_reachable_spot(float *x, float *z, float min);
int world_los_low(float x0, float z0, float x1, float z1); /* jak world_los, ale zasłaniają też niskie meble (gracz kuca) */
typedef struct { float aim, kick, reload /* 0 = nie, 0..1 postęp */; int hitMark, aimEnemy; } CombatHud;
void combat_hud_state(CombatHud *o);
/* hud.c */
void hud_draw(void);
void hud_prompt(const char *s);                             /* co klatkę; NULL albo "" = znika */
void hud_banner(const char *name, int t, int len);
void hud_subtitle(const char *who, const char *text, float bottom, float a);
void combat_lights(void);
void combat_draw_world(void);
void combat_top_up(int w);
extern const char *WPN_NAMES[WPN_COUNT];

/* ------------------------------------------------------------------ skrypty */
void script_start(int idx, Ent *self);
int script_running(void);
/* bot testowy (bot.c) i podgląd misji */
typedef struct { int goal, map, car, npc, stealth; float r, timer, dial, want; } MisInfo;
void mission_info(MisInfo *o);
void mission_skip(void);
void mission_fail(const char *why);
int script_has_bg(void); /* misja w tle pod bieżącym skryptem */
extern int g_bot;
void bot_set(int on);
void bot_go(float x, float z);
void bot_flee(int stars);
void bot_frame(void);
float script_reading(void); /* szacowany czas czytania bieżącej kwestii [s], liczony raz na kwestię */
void cars_pilot(float x, float z, float v); /* prowadzi auto gracza do celu; v = 0 wyłącza */
int cars_pilot_there(void);
int script_active(void);   /* trwa skrypt albo misja w tle (cel w świecie) */
int script_resume(const char *name, int off); /* wznowienie od punktu kontrolnego */
int script_pos(char *name, int n, int *off);
void script_abort(void);   /* przerwij skrypt i misję */
int script_blocking(void); /* czy skrypt zatrzymuje gracza (dialog) */
Ent *script_self(void);
void script_update(void);
void script_draw(void);
void script_stop(void);

/* ------------------------------------------------------------------ ui */
typedef struct {
  const char *items[24];
  int enabled[24];
  int n, cur, scroll, visible;
  float dx, dy, dw, rh; /* ostatnie położenie (mysz) */
  int lmx, lmy;
} Menu;
void menu_init(Menu *m);
void menu_add(Menu *m, const char *label, int enabled);
int menu_input(Menu *m);
void menu_draw(Menu *m, float x, float y, float w);
void settings_save(void);
void settings_load(void);
void quality_apply(int preset);
extern int g_quality;
void quality_auto(int calm); /* automatyczny dobór jakości; calm = menu, wolno podnieść */
void ui_open_pause(void);
void ui_pause_update(void);
void ui_pause_draw(void);
void ui_shop_title(const char *t);
void ui_open_shop(const char **ids, int n);
const char *shop_name(int sign);  /* NULL: witryna bez sklepu (fryzjer, pralnia...) */
int shop_open_sign(int sign);
int ui_quick_heal(void);
int heal_items_count(void);
int city_shop_at(float px, float pz, float fx, float fz, int *sign);
int city_shop_find(int sign, float *x, float *z, float *yaw);
int city_shop_spot(int i, float *x, float *z, float *nx, float *nz);
int city_seat_at(float px, float pz, float fx, float fz);
int city_bed_near(float x, float z, float *bx, float *bz, float *yaw, float *h);
int city_seat_near(float x, float z, float r);
int city_seat(int i, float *x, float *z, float *yaw, float *h);
#define WARP_DOM (-3)  /* przejście obsługiwane przez domy.c: toX = czynność, toY = numer */
#define WARP_BACK (-2) /* cel przejścia „@powrot”: tam, skąd gracz wszedł */
int shop_enter(int sign, float x, float z, float yaw); /* wejście do wnętrza lokalu danego rodzaju */
const char *shop_interior(int sign);
void ui_shop_update(void);
void ui_shop_draw(void);
void ui_title_enter(void);
void ui_title_update(void);
void ui_title_draw(void);
void ui_gameover_update(void);
void ui_gameover_draw(void);
void ui_ending_start(const char *title, const char *text);
void ui_ending_update(void);
void ui_ending_draw(void);
void ui_toast(const char *msg);
void ui_toast_clear(void);
void ui_toast_draw(void);

/* ------------------------------------------------------------------ tycoon */
void tycoon_init(void);
void tycoon_start(int trust);
void tycoon_open(void);
void tycoon_script_cmd(const char *key, const char *arg, int n);
void tycoon_update(void);
void tycoon_draw(void);
void tycoon_end_day(void);
void tycoon_save(FILE *f);
int tycoon_load_line(const char *line);
int tycoon_active(void);
int tycoon_day(void);
int tycoon_fame(void);
int tycoon_absence(int days);                            /* szef siedzi: rodzina radzi sobie sama; zwraca zysk albo stratę */         /* 0..~110: sława i siła rodziny (szacunek, ludzie, dzielnice) */
int tycoon_strength(void);     /* siła zbrojna rodziny: żołnierze i zaufani ludzie na wolności */
void tycoon_travel_open(void);
void tycoon_travel_update(void);
void tycoon_travel_draw(void);
int tycoon_sim_days(int days, int verbose); /* test: symulacja z prostą AI gracza */
void tycoon_world_tick(void);   /* co klatkę w świecie 3D (akcje osobiste) */
int tycoon_mission_active(void);
void tycoon_mission_fail(void); /* gracz zginął podczas akcji */
int tycoon_debug_beat(int b);
int tycoon_debug_mission(int type, int target);

/* ------------------------------------------------------------------ test / debug */
void testdrv_load(const char *path);
void testdrv_frame(void);
extern int g_testdrv;
extern int g_autoplay, g_storyboard; /* g_storyboard: scenorys — sceny lecą normalnie, cele same się wypełniają */
int script_view(int *full); /* stan dla scenorysu: 0 nic, 1 kwestia (full = cała widoczna), 2 menu, 3 walka, 4 inne */
extern int g_fuzz; /* walidacja: każdy skrypt osobno */
void game_debug(const char *cmd);
int story_fuzz(int rounds);

#endif
