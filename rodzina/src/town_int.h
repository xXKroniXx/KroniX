/* Wspólne wnętrzności miasta: city.c (kafle, wnętrza, rejestry), town.c (duże miasto), town_bld.c, town_deco.c. */
#ifndef TOWN_INT_H
#define TOWN_INT_H
#include "engine.h"
#include "assets.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include "kx_stream.h"
#include <string.h>
#include <stdlib.h>

/* rodzaje kafli */
enum { K_FLOOR, K_BLOCK, K_PROP, K_WATER, K_BB, K_CAR };
int tile_kind(int c);
uint32_t H32(int a, int b, int c);

/* ---- rejestry bieżącej mapy (city.c); znacznik = kwartał, z którym wpis znika */
#define TAG_MESHONLY -2 /* odświeżana jest sama siatka: światła, rekwizyty i drzwi zostają, jak są */
void city_tag(int tag);
void city_drop_tag(int tag);
int city_tag_now(void);
/* kind: 0 zwykłe, 1 neon, 2 ogień, 3 latarnia (stożek), 4 lampa ostrzegawcza, 5 iluminacja */
void addlight(float x, float y, float z, float r, float g, float b, float rad, int kind);
void add_seat(float x, float z, float yaw, float h);
void add_dyn(int md, float x, float y, float z, float yaw, float scale, V3 he, float mass);
void add_shop(float x, float z, float nx, float nz, int sign);
void add_vent(float x, float z);
void city_frame(float x, float y, float z, float yaw, float kx, float kz, float ox, float oz); /* wpisy w układzie obróconego domu; kx = 0 wyłącza */

/* ---- town.c */
void town_build(MapDef *m, KxColl *coll);
void town_stream(float x, float z, int sync);
void mi_grass(int sync);                 /* źdźbła trawy wokół kamery (trawa.c) */
void town_draw(float maxD);
float town_ground(float x, float y, float z);
const unsigned char *town_ray_skip(void);
int town_ray(V3 a, V3 b, KxRayHit *h);
extern MB *O;          /* siatka, do której dopisują budowniczowie */
extern CityDef *G;
extern KxColl *Tcoll;  /* tylko w przebiegu wstępnym (town_scan), potem NULL */
extern int Tscan;      /* 1 = przebieg wstępny: kolizje, siedzenia, sklepy (bez geometrii) */
int TT(int x, int z);
int floor_char(int x, int z);      /* podłoże kafla z rekwizytem: takie, jak u sąsiada */
void woda_build(const MapDef *m);
int town_bld_at(int x, int z);      /* indeks budynku albo -1 */
float town_terrain(float x, float z);
const char *town_street_name(float x, float z, int ns); /* nazwa ulicy N–S / E–W w tym punkcie albo NULL */
float bld_height(const CBld *b);
int bld_door_x(int i, float *dx);
extern int bld_door_fast;
int bld_door(int i, float *x, float *z, float *nx, float *nz); /* drzwi od ulicy: punkt na progu i normalna */
int bld_class(int i); /* BC_*: do czego służy budynek */
enum { BC_HOME, BC_SHOP, BC_OFFICE, BC_PLANT, BC_FUN, BC_CIVIC, BC_RICHHOME, BC_OTHER };
static inline int is_road(int c) { return c == '.' || c == '+' || c == 'c' || c == 'C' || c == '-' || c == '|'; }
static inline int is_walk(int c) { return c == ',' || c == '*' || c == 'L' || c == 'T' || c == 'J'; }

/* ściana: początek krawędzi, kierunek wzdłuż (patrząc na ścianę: w prawo), normalna na zewnątrz */
typedef struct { float ox, oz, ux, uz, nx, nz; } Face;
static inline V3 fp(const Face *f, float s, float y, float d) { d *= g_spaceK; return v3(f->ox + f->ux * s + f->nx * d, y, f->oz + f->uz * s + f->nz * d); }
static inline void fq(const Face *f, float s0, float s1, float y0, float y1, float d) {
  mb_quad_world(O, fp(f, s0, y0, d), fp(f, s1, y0, d), fp(f, s1, y1, d), fp(f, s0, y1, d));
}
/* drzwi z szybą: w dzień szkło ciemnieje i odbija ulicę, w nocy lekko świeci */
static inline void door_paint(uint32_t c) { mb_paint(c, L_DOOR); P_.emis = 0.14f; P_.flags = VF_WINDOWS | VF_NIGHT; }
void add_door(const Face *f, float s0, float s1, float y0, float y1, float d, uint32_t col, int flip); /* city.c */
static inline void fquv(const Face *f, float s0, float s1, float y0, float y1, float d, float u0, float v0, float u1, float v1) {
  mb_quad(O, fp(f, s0, y0, d), fp(f, s1, y0, d), fp(f, s1, y1, d), fp(f, s0, y1, d), u0, v0, u1, v1);
}
/* skrzydło drzwi: rysuje i zapamiętuje, że można je otworzyć (przejscie.c) */
static inline void drzwi(const Face *f, float s0, float s1, float y0, float y1, float d, uint32_t col, int flip) {
  door_paint(col); fquv(f, s0, s1, y0, y1, d, flip ? 1 : 0, 0, flip ? 0 : 1, 1); add_door(f, s0, s1, y0, y1, d, col, flip);
}
/* bryła na ścianie bez niewidocznego tyłu; mask jak w fb_ (1 lewy, 2 prawy, 4 dół, 8 góra, 16 przód) */
void fb_(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1, int mask);
static inline void fb(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1) { fb_(f, s0, s1, y0, y1, d0, d1, 31); }
/* odcinek belki o przekroju prostokątnym w poziomie: od a do b, przesunięcie w bok, wysokości y0..y1 dodawane do a.y/b.y */
void bar(V3 a, V3 b, float off, float hw, float y0, float y1, int mask); /* mask: 1 góra, 2 dół, 4 boki, 8 czoła */

/* ---- town_bld.c / town_deco.c */
void bld_build(int i);             /* szczegółowo */
void bld_far(int i);               /* z daleka */
void bld_box(int i);               /* sylwetka na horyzont (nowe miasto) */
void bld_local(const CBld *b, CBld *o); /* ten sam dom w układzie własnym: róg w (0,0), front ku +z */
void bld_scan(int i);              /* kolizje i sklepy */
/* otwory elewacji (nowe miasto): spis i ściana z prawdziwymi dziurami; układ domu: środek (0,0), front ku +z, y od progu domu */
enum { BO_WIN, BO_SHOP, BO_DOOR, BO_FROST, BO_GATE };
enum { BLD_NOPEN = 1024 };
typedef struct { u8 side /* 0 tył, 1 front, 2 lewa, 3 prawa */, kind, flip; uint32_t col; float a, b, y0, y1, p; } BldOpen; /* a..b wzdłuż x (tył, front) albo z; p: płaszczyzna szyby albo skrzydła */
int bld_open_scan(int i, BldOpen *v, int max);
void bld_open_set(const u8 *(*cb)(int i, const BldOpen **v, int *n)); /* cb zwraca, które otwory są prawdziwe, albo NULL */
typedef struct { float a, b, door; int sign; } BldUnit;
int bld_units(int i, BldUnit *u);  /* lokale handlowe na parterze, wzdłuż x w układzie domu */
void deco_build(int i, int lod);
void deco_scan(int i);
void deco_dynamic(void);
void trees_init(void);
void tree_add_s(float x, float y, float z, int kind, int lod, uint32_t h, float s);
void tree_add(float x, float y, float z, int kind, int lod, uint32_t h); /* kind: 0 liściaste, 1 iglaste, 2 miejskie */
void rail_init(void);
void rail_chunk(float x0, float z0, float x1, float z1, int lod);
void rail_scan(void);
void fence_chunk(float x0, float z0, float x1, float z1);
void fence_scan(void);
/* town_lot.c: stacje, parkingi, lotnisko, tor, wesołe miasteczko */
void lot_scan(const CDeco *d, void (*cb)(float, float, float, float, unsigned), void (*cc)(float, float, float, unsigned));
void lot_build(int i, int lod);
void lot_lights(const CDeco *d, float gy);
void sign_quad(const Face *f, float c, float w, float y0, float y1, float d, int sg); /* szyld na ścianie */
/* lamane.c: rzeczy uliczne, które auto zrywa z podstawy */
enum { BRK_LAMP, BRK_SIGNAL, BRK_POLE, BRK_HYDRANT, BRK_MAILBOX, BRK_BENCH, BRK_KIOSK, BRK_SIGN /* znak na słupku */, BRK_N };
void brk_clear(KxColl *c);
void brk_add(int kind, float x, float y, float z, float yaw, float drawYaw); /* w przebiegu wstępnym: dodaje też kolizję */
int brk_gone(float x, float z);        /* 1 = zerwane, nie rysuj */
float brk_draw_yaw(float x, float z);
void brk_repair(float x0, float z0, float x1, float z1);
void brk_phys_lost(void);
void town_post_mesh(int kind, float x, float z, MB *out); /* sygnalizator i słup jako osobna siatka, podstawa w (0,0,0) */
void town_rebuild(float x, float z);   /* kwartał z tym punktem: nowa siatka w tle */
int town_stale(float x, float z);
void addneon(float x, float y, float z, float r, float g, float b, float rad, float phase);
void city_light_off(float x, float z); void city_lamps_dirty(void);
void furniture_tile(int x, int z); /* wyposażenie chodnika: Tscan → kolizje, inaczej geometria i rekwizyty */
/* tory kolejki: punkt na trasie */
int rail_count(void);
float rail_len(int r);
int rail_pt(int r, float s, V3 *p, V3 *dir);

/* krzywoliniowe drogi */
typedef struct { float x, y, z, dx, dz, s; } PSample;
typedef struct { char typ; PSample *p; int n; float len, hw; } PathRT;
extern PathRT Tpath[CM_PATH];
int path_query(float x, float z, int typ, float *h, float *lat, float *dx, float *dz, int *pi); /* 1 = punkt nad/pod jezdnią drogi */
#define DECK_MIN 0.3f  /* od tej wysokości jezdnia jest „wyższym poziomem” */

/* ---- wnetrze.c: styl i wyposażenie wnętrz */
enum { TH_NONE, TH_HOME, TH_RICH, TH_BAR, TH_CLUB, TH_CASINO, TH_RESTAURANT, TH_TEA, TH_OFFICE, TH_POLICE, TH_ARCHIVE, TH_BANK, TH_HOSPITAL, TH_PHARMACY, TH_SHOP, TH_TOBACCO,
       TH_HARDWARE, TH_BAKERY, TH_PAWN, TH_STATION, TH_GASSHOP, TH_BREWERY, TH_WAREHOUSE, TH_FOUNDRY, TH_GARAGE, TH_SALON, TH_GYM, TH_CHURCH, TH_BOOKIE, TH_ATELIER,
       TH_LOBBY, TH_HOTEL, TH_CINEMA, TH_STAIRS, TH_JAIL, TH_COUNT };
/* kafle mebli dostawianych przez dekoratora */
enum { DR_FIRST = 128, DR_FILL = DR_FIRST, DR_POOL, DR_POOLV, DR_COFFEE, DR_CARD, DR_KTABLE, DR_PUB, DR_TEA, DR_TABLE, DR_PALLET, DR_SACKS, DR_HANDTRUCK, DR_TROLLEY, DR_SCREEN, DR_LUGGAGE,
       DR_FRUIT, DR_CANS, DR_SHOWCASE, DR_TYPEDESK, DR_ENGINE, DR_TIRES, DR_SEATS, DR_ROPE, DR_PUNCH, DR_SIDEBOARD, DR_CLOCK, DR_PHONO, DR_SLOT, DR_CIG, DR_WORKBENCH, DR_IRONSTOVE,
       DR_TUB, DR_WC, DR_BASIN, DR_ICEBOX, DR_SEWING, DR_NIGHT, DR_BARRELRACK, DR_TOOLCHEST, DR_MAILBOX, DR_BOOTH, DR_SAFE, DR_VITRINE, DR_SCALE, DR_BREAD, DR_CANDLES, DR_CONFESS,
       DR_CABINET, DR_LOCKERS, DR_NEWSSTAND, DR_RADIO,
       DR_STUP, DR_STDN /* bieg schodów w górę i w dół: ciąg takich kafli */, DR_LIFT /* drzwi windy: kafel ściany */, DR_BEDROLL /* prycza */, DR_BARS, DR_GATE /* krata celi i krata z zamkiem */, DR_BUNK /* piętrowa prycza: dwa kafle, znak na lewym */, DR_COUNT };
typedef struct { short md; float h, back; u8 place, near_, rug; } DressDef; /* wysokość, odsunięcie ku ścianie */
typedef struct { int wall; uint32_t wallC; int wain; /* 0 drewno, 1 kafelki, 2 malowana, 3 marmur */ uint32_t wainC, railC, cornC; int fl; uint32_t floorC; int tile, curtain; } RoomStyle;
const DressDef *dress_def(int c);
int room_theme(const MapDef *m);
int room_windows(const MapDef *m);
int room_brick(const MapDef *m, int c);
int room_wall_window(const MapDef *m, int tx, int tz, int nx, int nz);
const RoomStyle *room_style(const MapDef *m);
RoomStyle room_style_of(int th, uint32_t h);
int room_hang_md(int th, uint32_t h);   /* model na ścianę (MD_W*) albo -1 */
int room_small_md(int th, uint32_t h);  /* drobiazg na podłogę */
int room_table(const MapDef *m, uint32_t h);
void room_dress(MapDef *m, int mi);
void room_decor_begin(MapDef *m);
void room_face_decor(MB *mb, const Face *f, int tx, int tz);
void room_clutter(MB *mb, KxColl *co);
void room_rug(MB *mb, float x, float z, float hw, float hd, uint32_t h);
void room_rug2(MB *mb, float hw, float hd, int layer, uint32_t c); /* L_DYWAN0 + k i barwa tła z room_rug_col(k, los) */
uint32_t room_rug_col(int k, uint32_t h);
#endif
