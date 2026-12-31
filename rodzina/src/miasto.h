/* Nowe miasto 5 x 5 km (2640 x 2640 kafli): dane z tools/mapa/buduj.py (assets/miasto.bin) i ich obsługa w miasto.c.
 * Teren jest gładką powierzchnią (B-splajn po siatce co 4 kafle), ulice to krzywe silnika (kx_road), a domy stoją dowolnie obrócone. */
#ifndef MIASTO_H
#define MIASTO_H
#include "town_int.h"
#include "kx_road.h"
#include "kx_path.h"
#include "kx_world.h"
typedef unsigned short u16;

typedef struct { u16 name; u8 typ, kl; } MZone;                    /* dzielnica: rodzaj (kolejność TYPY z dzielnice.py) i klasa mieszkańców 0..4 */
typedef struct { float x, z, y, w, d, yaw; u16 id, n; } MPark;     /* parking boczny */
typedef struct { u16 id, name; short idx; u8 typ, r; float x, z, yaw; } MPlace; /* nazwane miejsce: typ 0 budynek, 1 obiekt, 2 parking; punkt przed wejściem */
enum { PL_ZAGRODY, PL_BOCZNICA, PL_DRZEWO, PL_WEGIEL, PL_ZLOM, PL_OGRODKI, PL_BOISKO, PL_PRANIE, PL_RUINA, PL_UGOR, PL_CIEZAROWKI, PL_SKLAD, PL_BUDY, PL_PLACZABAW, PL_GARAZE, PL_SKWER, PL_BUDOWA, PL_KORT, PL_SAD, PL_RONDO, PL_MUSZLA, PL_PERGOLA, PL_OGROD, PL_POMOST,
       PL_MPLAC, PL_MPASAZ, PL_TARG, PL_NABRZEZE, PL_LODZIE, PL_LUNAPARK, PL_TARAS, PL_CYPEL, /* molo.c: nabrzeża, targi i wesołe miasteczko */ PL_CMENTARZ, PL_PLOT, PL_GOLF, PL_PLAZA, PL_WARSZTAT, /* tereny.c */ PL_N };
typedef struct { float x, z, w, d, yaw; u16 h; u8 k, r; } MPlac;    /* zagospodarowana działka (tools/mapa/place.py): rodzaj PL_* z place.c, h = ziarno; r bit 0: front przy ulicy */
typedef struct { u16 n; u8 naw, r; float hw; } MAleja;              /* alejka: liczba punktów, nawierzchnia (park.c), połowa szerokości */
typedef struct { u16 x, z; u8 r, s; } MDrzewo;                      /* drzewo w parku: miejsce * 16, rodzaj, wielkość w % */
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
  MPlac *plac; int nplac;
  MAleja *prom; int nprom; float (*promp)[2]; /* promenady: którędy spacerują ludzie poza chodnikami i parkami (molo, nabrzeża, targi) */
  MAleja *al; int nal; float (*alp)[2]; MDrzewo *drz; int ndrz; /* parki: alejki, ich punkty i drzewa */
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
int mi_zone_typ(float x, float z);            /* DT_* */
int mi_wall(float x, float z);                /* brzeg w tym miejscu jest murem */
const MPlace *mi_place(const char *id);
const char *mi_street(float x, float z, int k); /* k-ta nazwa ulicy w tym miejscu (na skrzyżowaniu są dwie) albo NULL */
const char *mi_zone_name(float x, float z);
void mi_rebuild(float x, float z);
void mi_rebuild_all(float x, float z);
int mi_widzi(float x, float z, float w); /* czy gracz albo kamera ma na punkt otwarty widok (dokładnie po bryłach domów), niezależnie od tego, gdzie patrzy; w: zapas na boki */
int mi_na_oczach(float x, float z, float w); /* to samo, ale tylko przed nim, w kadrze z zapasem */
extern int mi_mid; /* 1 w czasie budowy poziomu pośredniego (te same bryły co z bliska, bez drobiazgów na ziemi) */
int mi_loaded(float x, float z);
int mi_stale(float x, float z);
int mi_ray(V3 a, V3 b, KxRayHit *h);
void mi_road_style(void *ctx, const KxRoads *r, int e, KxrStyle *s);

/* ulica.c: wyposażenie ulic, działki, parkingi oraz pierwszeństwo i światła */
enum { U_LAMP, U_SIGNAL, U_STOP, U_NAME, U_LIMIT, U_PARKSIGN, U_HYDRANT, U_MAILBOX, U_TRASH, U_BENCH, U_POLE, U_KIOSK, U_TREE, U_POLER, U_TROLEJ, U_CALL /* sub: 0 skrzynka pożarowa, 1 telefon policyjny, 2 zegar uliczny, 3 zielona skrzynka listonosza, 4 latarenka na wysepce */, U_N };
void ul_init(void);
void ul_scan(KxColl *c);
void ul_build(float x0, float z0, float x1, float z1, int lev);
int ul_lamps(RLamp *o, int max);
void ul_yard(int i, int lev);
void gr_front(int i, int lev, KxColl *c);       /* graty pod fasadą (graty.c); c: tylko kolizje */
void pk_trees(float X, float Z, float rad, void (*cb)(float x, float y, float z, float r)); /* park.c: korony drzew zrzucających liście */
void liscie_update(float dt); /* liscie.c: lecące liście */
void gr_leaves(float x, float z, float R, int n, uint32_t h); /* opadłe liście pod drzewem */
int gr_dziury(float x0, float z0, float x1, float z1, KxHole *o, int max); /* otwory w chodniku: zejścia do piwnic */
void gr_litter(float x0, float z0, float x1, float z1); /* papiery i liście na chodnikach */
void ul_hedge(V3 p, V3 q, float hh, float gr, int lev, int konce, float s0, float dx, float dz); /* sama bryła żywopłotu, bez terenu */
void ul_fence(V3 a, V3 b, int kind, uint32_t col, int lev, KxColl *c, int konce /* bity: wolny początek, wolny koniec */, float przed /* długość płotu przed tym odcinkiem */); /* płot po ziemi: 1 deski, 2 sztachety, 3 żelazny, 4 żywopłot, 5 drut */
void ul_shed(float x, float z, float yaw, float hx, float hz, float h, float roof, uint32_t col, uint32_t rcol, int door); /* szopa albo garaż z dwuspadowym dachem */
/* place.c: zagospodarowane działki */
enum { PS_LAWKA, PS_OGIEN, PS_GRZEJE, PS_PRACA, PS_OGROD, PS_MECZ, PS_PRANIE, PS_ZABAWA, PS_FONTANNA, PS_HANDEL /* za ladą */, PS_KLIENT, PS_WEDKARZ, PS_KELNER, PS_GOSC /* przy stoliku */, PS_TRAGARZ, PS_FOTOGRAF }; /* co się na nich dzieje */
void pl_build(float x0, float z0, float x1, float z1, int lev);
int pl_at(float x, float z);
void pl_scan(KxColl *c);
void pl_spots(float x, float z, float r, void (*cb)(void *ctx, int kind, float x, float z, float yaw), void *ctx);
int pl_truck(int i, int k, float *x, float *z, float *ang);
void pl_dynamic(void);
void pl_ground(const float p[3][2], const float w[3], float up, int la, uint32_t col, int lb, uint32_t cb); /* trójkąt nawierzchni na terenie: w = udział gruntu lb */
/* park.c */
#define PK_KRAW 0.09f                         /* szerokość krawężnika alejki */
const KxPaths *pk_paths(void);
const KxPaths *pk_spacer(void); /* którędy spacerują ludzie: alejki parków i promenady */
/* trawa.c: zajęty grunt, odstępy dla krzaków i mapa gruntu dla źdźbeł */
void zj_reset(void);
void zj_add(float x, float z, float yaw, float hx, float hz, int elipsa);
float mi_wolne(float x, float z);             /* wolny grunt do najbliższego chodnika, drogi albo krawężnika alejki, najwyżej 1; < 0: na nich */
float mi_miejsce(float x, float z);           /* to samo, ale liczą się też rzeczy stojące na ziemi */
void mi_grass(int sync);
void mi_zielen(MB *out, float x0, float z0, float x1, float z1);
int mi_audyt(int gadaj);                      /* rośliny nad chodnikami: 0 = wszystko się mieści */
int pl_srodki(float (*o)[3], int max); /* co stoi na środku placyków i klombów (x, z, promień razem z miejscem na przejście) */
void pl_alejki(void (*cb)(void *ctx, const float (*p)[2], int n, float hw), void *ctx); /* żwirowe ścieżki parków i skwerów z place.c */
float pk_path(float x, float z);              /* odległość od brzegu alejki (< 0: na niej), najwyżej 3 */
void pk_build(float x0, float z0, float x1, float z1, int lev);
void pk_scan(KxColl *c);
void mi_clump(float x, float z, int kind, float s, uint32_t h); /* kępa drzew z bardzo daleka */
float mi_water(float x, float z);             /* lustro wody */
void mi_surf(float x, float z, int *layer, uint32_t *col); /* podłoże w tym miejscu */
void ul_draw(void);
void ul_post_mesh(float x, float z);
void ul_near(int kind, float x, float z, float r, void (*cb)(void *ctx, float x, float z, float yaw), void *ctx);
int mi_arm(int e, int end);                   /* numer ramienia odcinka przy jego końcu (0 = a, 1 = b) */
int mi_rule(int e, int end);                  /* wjazd na skrzyżowanie: 0 pierwszeństwo, 1 stop, 2 światła */
int mi_curb(int e, float s, int side);        /* przy krawężniku (side > 0: prawy, patrząc od a do b) wolno stać: brak podjazdu i bramy */
void ul_mark(float x, float z, float hw);      /* zajmuje miejsce przy krawężniku */
void ul_gate(int e, float s, float lat, float hw);
int ul_busy(float x, float z, float hw, int gate);
int mi_limit(int e);                          /* dozwolona prędkość w milach na godzinę */
int mi_light(int node, int grp);              /* 0 czerwone, 1 żółte, 2 zielone */
int mi_light_arm(int arm, int node); float mi_green_arm(int arm, int node);
float mi_walk(int arm, int node);             /* sekundy, które pieszy ma na przejście w poprzek ramienia */
int mi_stall(int lot, int k, float *x, float *z, float *ang);
int mi_driveway(int bld, float *x, float *z, float *ang, uint32_t *h);
#endif
