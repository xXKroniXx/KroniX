/* KroniX Engine — statki: kadłub, pokłady, relingi i schodnie z kilku liczb, razem z podłogami i ścianami do chodzenia (kx_level).
 *
 * Każda funkcja dostaje siatkę (MB) i układ kolizji (KxshLv); dowolne z nich może być NULL. Kształt i kolizja powstają z tych samych liczb,
 * więc nie da się stanąć obok pokładu ani przejść przez reling. Układ własny statku: +x dziób, +z prawa burta, y = 0 lustro wody.
 *
 *   KxshHull H = {.bow = 28, .stern = -27, .hw = 3.8f, .deck = 2.5f, .draft = 1.3f, .rake = 0.7f, .counter = 3, .entry = 15, .run = -17, .bulw = 0.55f, .shF = 1, .shA = 0.3f, ...};
 *   KxshLv lv = {L, kxlv_frame(L, 31)};
 *   kxsh_hull(NULL, &lv, &H, gap, 1);                       przy wczytaniu mapy: same kolizje
 *   kxsh_hull(&mb, NULL, &H, gap, 1);                       przy budowie siatki
 *   int n = kxsh_outline(-20, 18, 3.6f, 2, 6, o);           obrys pokładu z zaokrąglonym przodem
 *   kxsh_plate(&mb, NULL, o, n, 4, 0.08f, &deski, &spod, &brzeg);
 *   kxsh_rail(&mb, NULL, o, n, 4, &styl, przerwy, 2);
 *
 * Statek rusza się przez kxlv_pose jednej ramki i jedną macierz w r_draw: pasażerowie, reling i schodnie jadą razem z nim. */
#ifndef KX_SHIP_H
#define KX_SHIP_H
#include "render.h"
#include "../core/kx_level.h"
typedef struct { KxLevel *L; int frame; } KxshLv;
typedef struct { uint32_t col; int layer; float uvs; } KxshMat;
typedef struct {
  float bow, stern;    /* x dziobnicy i rufy na wysokości pokładu */
  float hw;            /* pół szerokości na śródokręciu */
  float deck, draft;   /* pokład nad wodą i ile kadłuba rysować pod wodą */
  float rake, counter; /* pochylenie dziobnicy na jednostkę wysokości; nawis rufy nad wodą */
  float entry, run;    /* x, w których prosty środek przechodzi w dziób i w rufę */
  float bulw, shF, shA;/* wysokość nadburcia i o ile burta podnosi się ku dziobowi i ku rufie */
  float sharp;         /* 0 = okrągła rufa, 1 = rufa ostra jak dziób (łodzie) */
  KxshMat bottom, side, band, in, cap, planks; /* dno, burta, nadburcie, jego wnętrze, listwa na wierzchu, pokład (layer < 0 = bez pokładu) */
  float paint;         /* wysokość linii farby dennej nad wodą */
} KxshHull;
typedef struct { float x0, x1; int side; } KxshGap; /* przerwa w nadburciu albo relingu: side -1 lewa burta, 1 prawa, 0 obie, 2 przód, 3 tył (wtedy x0, x1 to zakres z) */
typedef struct { KxshMat post, top, wire; float h, step; int lines; } KxshRail; /* h: wysokość poręczy, step: odstęp słupków, lines: linek pod poręczą */
float kxsh_half(const KxshHull *H, float x, float y);  /* pół szerokości kadłuba w tym miejscu (0 poza nim) */
float kxsh_sheer(const KxshHull *H, float x);          /* o ile podnosi się tu linia burty */
V3 kxsh_normal(const KxshHull *H, float x, float y, int side);
void kxsh_hull(MB *o, const KxshLv *lv, const KxshHull *H, const KxshGap *g, int ng);
int kxsh_outline(float x0, float x1, float hw, float r, int seg, float (*o)[2]);  /* obrys: tył prosty, przód zaokrąglony promieniem r (r = 0: prostokąt); zwraca liczbę punktów (4 + 2 * seg) */
void kxsh_plate(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y, float th, const KxshMat *top, const KxshMat *under, const KxshMat *edge);
void kxsh_walls(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y0, float y1, const KxshMat *m, const KxshGap *g, int ng); /* ściany domku pokładowego po obrysie; ściany burtowe (side -1, 1) z przerwą g zostawia grze */
void kxsh_rail(MB *o, const KxshLv *lv, const float (*p)[2], int n, float y, const KxshRail *R, const KxshGap *g, int ng); /* reling po zamkniętym obrysie */
void kxsh_rail_run(MB *o, const KxshLv *lv, float x0, float z0, float x1, float z1, float y, const KxshRail *R);
void kxsh_stair(MB *o, const KxshLv *lv, float x0, float y0, float x1, float y1, float z, float hw, const KxshMat *tread, const KxshRail *R); /* schodnia wzdłuż osi x, od dołu (x0, y0) do góry */
void kxsh_porthole(MB *o, V3 p, V3 n, float r, const KxshMat *ring, const KxshMat *pane, float lit); /* bulaj na burcie; lit = świecenie w nocy */
void kxsh_window(MB *o, V3 p, V3 n, float w, float h, const KxshMat *frame, const KxshMat *pane, float lit); /* okno na ścianie pionowej: p = środek dolnej krawędzi */
void kxsh_box(MB *o, V3 p, V3 n, float s0, float s1, float y0, float y1, float d0, float d1, int faces); /* prostopadłościan przy ścianie: s wzdłuż, y w górę, d od ściany; faces: 1 front, 2 boki, 4 góra i dół */
void kxsh_rope(MB *o, V3 a, V3 b, float sag, float r, int seg);  /* lina ze zwisem, bieżącym pędzlem */
#endif
