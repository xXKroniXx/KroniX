/* KroniX Engine — piętro domu z prawdziwymi pokojami: od prostokątnego obrysu i otworów w elewacji do siatki, kolizji, światła i ustawionych mebli.
 *
 * Plan jest w układzie własnym domu (x w prawo, z ku frontowi, y w górę), więc ten sam kod służy domom stojącym dowolnie obrócone. Kolejność:
 *
 *   KxhoPlan P; kxho_begin(&P, x0, z0, x1, z1, y, 1.36f);              obrys w świetle murów, poziom podłogi, wysokość
 *   kxho_open(&P, KXHO_FRONT, s0, s1, y0, y1, KXHO_WIN, dep);          otwory, które ma już elewacja (dep = od lica ściany w pokoju do szyby)
 *   float x = kxho_cut(&P, 1, 3.1f, 2.4f, 3.8f);                       miejsce na ściankę, które nie przecina okna
 *   int a = kxho_room(&P, x0, z0, x, z1, SALON), b = kxho_room(…);     pokoje: granice to osie ścianek
 *   kxho_door(&P, a, b, 0.5f, 0.46f, 1.06f, KXHO_DOOR);                przejście w ich wspólnej ściance
 *   kxho_fit(&P, a, w, d, h, KXHO_WALL | KXHO_LOW, 0.4f, seed, &it);   miejsce na mebel: nie zastawia drzwi, okna ani przejścia
 *   kxho_mesh(&P, styl, &mb, &glass);  kxho_solid(&P, lvl, tag, tf);  kxho_light(&P, lampy, n, siatka);
 *
 * Wszystko jest powtarzalne z ziarna i trwa ułamki milisekundy, więc wnętrza można budować dopiero wtedy, gdy gracz podchodzi. */
#ifndef KX_HOUSE_H
#define KX_HOUSE_H
#include "render.h"
#include "kx_level.h"

enum { KXHO_NROOM = 48, KXHO_NHOLE = 150, KXHO_NBOX = 420, KXHO_NLAMP = 72, KXHO_NVOID = 3 };
enum { KXHO_BACK, KXHO_FRONT, KXHO_LEFT, KXHO_RIGHT };                            /* -z, +z, -x, +x */
enum { KXHO_WIN, KXHO_SHOP, KXHO_DOOR, KXHO_ARCH, KXHO_FROST, KXHO_GATE, KXHO_BLIND /* nic: ściana pełna, tylko pamięta miejsce */ };
typedef struct {
  int wall, wain, floor, ceil, trim;                  /* warstwy tekstur; wain < 0: bez boazerii */
  uint32_t wallC, wainC, railC, floorC, ceilC, trimC;
  float wainH, wuv, wauv, fuv, corn;                  /* wysokość boazerii, skale tekstur, wysokość gzymsu pod sufitem (0 = brak) */
  int curt; uint32_t curtC;                           /* warstwa i barwa zasłon; curt < 0: bez zasłon */
  float blind;                                        /* roleta: jaka część okna zasłonięta (0 = brak) */
  uint32_t wallC2, floorC2;                           /* druga barwa ściany i podłogi, gdy ich warstwa jest barwiona (MK_DYE); 0 = zwykła */
  int net; uint32_t netC;                             /* firanka: warstwa z alfą (0 = brak) i barwa; trafia do siatki szyb i jest prawdziwie półprzezroczysta */
  int pane; uint32_t paneC; float slat; uint32_t slatC; /* okna między pokojami: warstwa z alfą na szybę i jej barwa (0 = bez szyby); żaluzje: jaka część okna zasłonięta i barwa listewek */
  float panel, pict;                                  /* szerokość kwater boazerii (0 = gładka) i odstęp listwy do obrazów od sufitu (0 = brak) */
} KxhoStyle;
typedef struct { float x0, z0, x1, z1; int type, style; float h; } KxhoRoom;      /* granice na osiach ścianek */
typedef struct { int r0, r1, side, kind, id; float p, a, b, y0, y1, dep, t; } KxhoHole; /* r1 = -1: na zewnątrz; side: ściana pokoju r0; a..b wzdłuż x albo z */
typedef struct { float x0, z0, x1, z1, h; int room, zone; } KxhoBox;              /* zone: 1 = ma zostać wolne, 2 = stoi tu coś z własną kolizją (auto, postać): meble i ścieżki omijają, ściany nie ma */
typedef struct { float x, y, z, r, g, b; int room; } KxhoLamp;
typedef struct { float x, z, yaw; int side; } KxhoSpot;                           /* yaw: przodem do pokoju (x = sin, z = cos) */
typedef struct {
  float x0, z0, x1, z1, y, h, t, slab;                /* t: grubość ścianki, slab: strop */
  KxhoRoom r[KXHO_NROOM]; int nr;
  KxhoHole o[KXHO_NHOLE]; int no;
  KxhoBox b[KXHO_NBOX]; int nb;
  KxhoLamp l[KXHO_NLAMP]; int nl;
  struct { float x0, z0, x1, z1; int floor, ceil; } v[KXHO_NVOID]; int nv; /* otwory na schody w podłodze i suficie */
} KxhoPlan;

void kxho_begin(KxhoPlan *P, float x0, float z0, float x1, float z1, float y, float h);
int kxho_room(KxhoPlan *P, float x0, float z0, float x1, float z1, int type);
/* dep < 0: drzwi cofnięte w głąb domu; w pokoju stoi wtedy obudowa wejścia */
int kxho_open(KxhoPlan *P, int side, float a, float b, float y0, float y1, int kind, float dep); /* przed pokojami; przypisanie do pokoi robi kxho_assign */
int kxho_open_at(KxhoPlan *P, int side, float edge, float a, float b, float y0, float y1, int kind, float dep); /* na innej krawędzi niż obrys (skrzydła domu) */
void kxho_assign(KxhoPlan *P);                                                     /* po dodaniu wszystkich pokoi: który otwór jest w którym pokoju */
float kxho_cut(const KxhoPlan *P, int alongZ, float want, float lo, float hi);     /* położenie ścianki (alongZ: x = const) omijające okna */
int kxho_unsplit(KxhoPlan *P, const unsigned char *stale);                                    /* po pokojach i przejściach, przed kxho_assign: linie ścian, które doszły do fasady w środku okna, odsuwają się razem z drzwiami; stale[pokój] = 1: nie ruszać (klatka, szyb). Zwraca, ile linii przesunięto */
int kxho_split(KxhoPlan *P, int room, int alongZ, float want, float lo, float hi); /* dzieli gotowy pokój ścianką (przed kxho_assign); zwraca nowy pokój po dalszej stronie albo -1 */
int kxho_door(KxhoPlan *P, int r0, int r1, float at, float w, float h, int kind);  /* at 0..1 wzdłuż wspólnej ściany; zwraca numer otworu albo -1 */
int kxho_pane(KxhoPlan *P, int r0, int r1, float at, float w, float y0, float y1, int kind); /* okno między pokojami (y od podłogi): KXHO_WIN przezroczyste, KXHO_FROST mleczne; szyba i żaluzje według stylu pokoju r0 */
void kxho_void(KxhoPlan *P, float x0, float z0, float x1, float z1, int inFloor, int inCeil);
int kxho_porches(const KxhoPlan *P, float hx, float hz, float y, float (*out)[5], int max); /* wnęki przed cofniętymi drzwiami, od środka planu, w skali połówek hx, hz (dla r_room_out) */
void kxho_lamp(KxhoPlan *P, int room, float x, float y, float z, float r, float g, float b);
int kxho_at(const KxhoPlan *P, float x, float z);                                  /* pokój w punkcie albo -1 */
int kxho_visible(const KxhoPlan *P, float x, float z, int same, const unsigned char *shut, unsigned char *vis); /* które pokoje widać z punktu przez okna, łuki i otwarte drzwi (shut[otwór] = 1: zamknięte): vis[pokój] = 1, zwraca ile. same = 1: oko na tym piętrze albo na dworze; 0: oko w tym domu, ale na innym piętrze, wtedy patrzy się przez otwory w stropie */
void kxho_clear(const KxhoPlan *P, int room, float *x0, float *z0, float *x1, float *z1); /* pokój w świetle ścianek */
/* zajmowanie miejsca */
void kxho_block(KxhoPlan *P, int room, float x0, float z0, float x1, float z1, float h, int zone);
int kxho_freebox(const KxhoPlan *P, int room, float x0, float z0, float x1, float z1);
enum { KXHO_WALL = 1 /* plecami do ściany */, KXHO_MID = 2 /* na środku */, KXHO_LOW = 4 /* niski: może stać pod oknem */, KXHO_CORNER = 8, KXHO_NEARWIN = 16, KXHO_FARDOOR = 32, KXHO_CENTRE = 64 /* na środku ściany */, KXHO_FACEDOOR = 128 };
int kxho_fit(KxhoPlan *P, int room, float w, float d, float h, int flags, float front, unsigned seed, KxhoSpot *s); /* front: wolne miejsce przed meblem; 1 = znalezione i zajęte */
/* wynik */
void kxho_mesh(const KxhoPlan *P, const KxhoStyle *st, MB *o, MB *glass);
void kxho_mesh_rooms(const KxhoPlan *P, const KxhoStyle *S, MB *o, MB *gl, int *mark); /* mark[i] .. mark[i + 1]: wierzchołki pokoju i (mark ma nr + 1 pól): z ulicy rysuje się same pokoje, które widać */
void kxho_solid(const KxhoPlan *P, KxLevel *L, int tag, float cx, float cy, float cz, float yaw, float ox, float oz, int doorIds[]); /* (ox, oz) planu trafia w (cx, cz) świata; doorIds[otwór] = ściana skrzydła (kxlv_enable) */
void kxho_light(const KxhoPlan *P, float gx0, float gz0, float gx1, float gz1, float day, float lamps, uint8_t *rgba /* R_ROOMN * R_ROOMN * 4 */);
/* oprawa lampy zwisająca z punktu na suficie; on 0..1: jak mocno świeci klosz, metal i shade: kolory oprawy i klosza */
enum { KXHO_L_GLOBE /* mleczna kula */, KXHO_L_CONE /* blaszany klosz */, KXHO_L_ARMS /* żyrandol */, KXHO_L_DOME /* plafon przy suficie */, KXHO_L_BULB /* goła żarówka */, KXHO_L_BOWL /* szklana misa na łańcuchach */ };
void kxho_fixture(MB *o, int kind, float x, float y, float z, float drop, float on, uint32_t metal, uint32_t shade, int layMetal, int layGlass);
/* skrzydło drzwi z ramiaków i płycin, zawias przy x = 0, grubość 2t; okucia osobno, żeby barwa skrzydła ich nie farbowała */
enum { KXHO_D_CZTERY /* dwie wysokie i dwie niskie płyciny */, KXHO_D_PIEC /* pięć poziomych */, KXHO_D_DWIE /* jedna wysoka, jedna niska */, KXHO_D_SZESC /* sześć, układ z rezydencji */, KXHO_D_N };
void kxho_leaf(MB *o, int kind, float w, float h, float t, uint32_t c, int layer);
void kxho_knob(MB *o, float w, float h, float t, uint32_t plate, int layPlate, uint32_t knob, int layKnob);
int kxho_path(const KxhoPlan *P, float ax, float az, float bx, float bz, float r, float (*pts)[2], int max); /* droga po piętrze między meblami; liczba punktów, 0 = nie ma */
/* bieg schodów wzdłuż dir (0 +x, 1 -x, 2 +z, 3 -z): z poziomu y na y + rise; poręcz po stronach rail (1 lewa, 2 prawa, patrząc w górę);
 * +4: bieg zabudowany pełną ścianką aż do podłogi po stronach poręczy, +8: także na końcu (parter; wyżej tamtędy wychodzi się z niższego biegu) */
void kxho_stair_solid(const KxhoPlan *P, KxLevel *L, int tag, float cx, float cz, float yaw, float x0, float z0, float x1, float z1, int dir, float y, float rise, int rail, int base); /* rampa i poręcze; y: poziom w świecie, base: 1 ściana pod biegiem, 2 także na końcu */
void kxho_stairs(MB *o, float x0, float z0, float x1, float z1, int dir, float y, float rise, int steps, int rail, uint32_t tread, uint32_t side, int layer, uint32_t runner, int runnerL);
#endif
