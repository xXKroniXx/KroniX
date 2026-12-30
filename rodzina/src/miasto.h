/* Nowe miasto 5 x 5 km (2640 x 2640 kafli): dane z tools/mapa/buduj.py (assets/miasto.bin) i ich obsługa w miasto.c.
 * Teren jest gładką powierzchnią (B-splajn po siatce co 4 kafle), ulice to krzywe silnika (kx_road), a domy stoją dowolnie obrócone. */
#ifndef MIASTO_H
#define MIASTO_H
#include "town_int.h"
#include "kx_road.h"
#include "kx_world.h"
typedef unsigned short u16;

typedef struct { u16 name; u8 typ, kl; } MZone;                    /* dzielnica: rodzaj (kolejność TYPY z dzielnice.py) i klasa mieszkańców 0..4 */
typedef struct { float x, z, y, w, d, yaw; u16 id, n; } MPark;     /* parking boczny */
typedef struct { u16 id, name; short idx; u8 typ, r; float x, z, yaw; } MPlace; /* nazwane miejsce: typ 0 budynek, 1 obiekt, 2 parking; punkt przed wejściem */
typedef struct { u16 name, r; int p0, n; float w; } MRail;
typedef struct { short rail, r; float s0, s1; } MSpan;             /* wiadukt: tor idzie nad drogą albo wodą */
enum { DT_LOOP, DT_OBRZEZE, DT_GOLD, DT_RIVERNORTH, DT_OLDTOWN, DT_WILLE, DT_POLONIA, DT_ITALIA, DT_ZACHOD, DT_ZACHODB, DT_FABRYKI, DT_LEVEE, DT_CHINATOWN, DT_MOTORY, DT_POLUDNIE, DT_KENWOOD,
       DT_RZEZNIE, DT_BARAKOWA, DT_BEVERLY, DT_MIASTECZKO, DT_RYNEK, DT_HUTA, DT_NIC, DT_COUNT };
typedef struct Miasto {
  int w, h, c, gn;          /* kafle, krok siatki terenu, punktów w wierszu */
  short *hy, *wl;           /* teren i lustro wody * 256 */
  u8 *tile, *dz, *las;      /* kafle; numer dzielnicy i gęstość drzew (bit 7: brzeg murowany) na siatce terenu */
  signed char *sd;          /* odległość od brzegu * 8 (> 0 woda), co 2 kafle */
  KxRoads road; u16 *ename; u8 *eflag; /* nazwa i bity odcinka: 1 tramwaj, 2 kolej nad ulicą, 4 stały poziom */
  MZone *zone; int nzone;
  MPark *park; int npark;
  MPlace *pl; int npl;
  float (*wall)[2]; int (*wrun)[2], nwrun; /* mury nabrzeży: ląd po lewej */
  MRail *rail; int nrail; float (*rp)[3]; MSpan *span; int nspan;
  char *txt;
  int *bcell, *bnext, bcw;  /* domy w komórkach 16 x 16: głowa listy i następny */
  int *dcell, *dnext;       /* obiekty tak samo */
} Miasto;
extern Miasto *Mi;          /* wczytane miasto, gdy to ono jest bieżącą mapą, inaczej NULL */

int miasto_load(void);      /* dodaje mapę „chicago” do S.maps; 0 = brak pliku */
void mi_build(MapDef *m, KxColl *coll);
void mi_stream(float x, float z, int sync);
void mi_draw(float maxD);
float mi_terrain(float x, float z);           /* powierzchnia gruntu bez dróg */
float mi_ground(float x, float y, float z);   /* na czym się stoi: jezdnia, chodnik, most, grunt */
float mi_sd(float x, float z);
int mi_zone(float x, float z);                /* numer dzielnicy albo -1 */
int mi_wall(float x, float z);                /* brzeg w tym miejscu jest murem */
const MPlace *mi_place(const char *id);
const char *mi_street(float x, float z, int k); /* k-ta nazwa ulicy w tym miejscu (na skrzyżowaniu są dwie) albo NULL */
const char *mi_zone_name(float x, float z);
void mi_rebuild(float x, float z);
int mi_loaded(float x, float z);
int mi_stale(float x, float z);
int mi_ray(V3 a, V3 b, KxRayHit *h);
void mi_road_style(void *ctx, const KxRoads *r, int e, KxrStyle *s);

/* ulica.c: wyposażenie ulic, działki, parkingi oraz pierwszeństwo i światła */
enum { U_LAMP, U_SIGNAL, U_STOP, U_NAME, U_LIMIT, U_PARKSIGN, U_HYDRANT, U_MAILBOX, U_TRASH, U_BENCH, U_POLE, U_KIOSK, U_TREE, U_POLER, U_N };
void ul_init(void);
void ul_scan(KxColl *c);
void ul_build(float x0, float z0, float x1, float z1, int lev);
void ul_yard(int i, int lev);
void ul_draw(void);
void ul_post_mesh(float x, float z);
void ul_near(int kind, float x, float z, float r, void (*cb)(void *ctx, float x, float z, float yaw), void *ctx);
int mi_arm(int e, int end);                   /* numer ramienia odcinka przy jego końcu (0 = a, 1 = b) */
int mi_rule(int e, int end);                  /* wjazd na skrzyżowanie: 0 pierwszeństwo, 1 stop, 2 światła */
int mi_curb(int e, float s, int side);        /* przy krawężniku (side > 0: prawy, patrząc od a do b) wolno stać: brak podjazdu i bramy */
void ul_mark(float x, float z, float hw);      /* zajmuje miejsce przy krawężniku */
int ul_busy(float x, float z, float hw, int gate);
int mi_limit(int e);                          /* dozwolona prędkość w milach na godzinę */
int mi_light(int node, int grp);              /* 0 czerwone, 1 żółte, 2 zielone */
int mi_light_arm(int arm, int node);
float mi_walk(int arm, int node);             /* sekundy, które pieszy ma na przejście w poprzek ramienia */
int mi_stall(int lot, int k, float *x, float *z, float *ang);
int mi_driveway(int bld, float *x, float *z, float *ang, uint32_t *h);
#endif
