/* KroniX Engine — świat wielkości miasta (kilka kilometrów): komórki na kilku poziomach szczegółowości.
 *
 * Poziom 0 to małe komórki z pełnym szczegółem wokół gracza, każdy następny ma większe komórki, prostszą geometrię i większy zasięg. Komórka wyższego
 * poziomu składa się z k x k podkomórek (rozmiar niższego poziomu) i dla każdej pamięta osobny zakres indeksów, więc gdy bliższy szczegół jest gotowy,
 * znika tylko ten kawałek, który on zastępuje. Nic się nie nakłada i nie ma dziur w czasie wczytywania.
 * Koszt klatki i pamięć zależą od zasięgów, a nie od wielkości mapy; najwyżej jedna ciężka czynność na wywołanie kxwd_update.
 *
 *   static void build(void *ctx, int lev, float x0, float z0, float x1, float z1, MB *out);   dopisz geometrię prostokąta na danym poziomie
 *   static void event(void *ctx, int cell, int loaded);                                       tylko poziom 0: światła, bryły, kolizje
 *   KxWorld w; float size[3] = {16, 48, 192}; kxwd_init(&w, 3, size, 2640, 2640, build, event, NULL, 1);
 *   float r[3] = {46, 260, 1400}; kxwd_update(&w, px, pz, r, 1);   sync = 1: od razu wszystko w zasięgu (wczytanie, teleport)
 *   kxwd_draw(&w, 1400);
 */
#ifndef KX_WORLD_H
#define KX_WORLD_H
#include "render.h"
#include "kx_ray.h"

enum { KXWD_LEV = 4, KXWD_SUB = 6 };
typedef void (*KxwdBuild)(void *ctx, int lev, float x0, float z0, float x1, float z1, MB *out);
typedef void (*KxwdEvent)(void *ctx, int cell, int loaded);
typedef struct { GMesh m; float b0[3], b1[3]; int sub[KXWD_SUB * KXWD_SUB + 1]; KxTris *tri; int cx, cz; } KxwdMesh;
typedef struct { unsigned char on, stale; KxwdMesh *m; } KxwdCell;
typedef struct {
  int cols, rows, k; float size, r; KxwdCell *c;
  int *act, nact, cact;     /* wczytane komórki */
} KxwdLevel;
typedef struct KxWorld {
  int nlev, gpu; float w, h;
  KxwdLevel L[KXWD_LEV];
  KxwdBuild build; KxwdEvent event; void *ctx;
  int rebuild;              /* 1 w czasie build(): odświeżana jest sama siatka komórki, jej światła i bryły już są */
  const unsigned char *raySkip; /* warstwy, przez które promień przechodzi; trójkąty poziomu 0 są trzymane do kxwd_ray, gdy rays */
  int rays;
  int pLev, pCell, pStep, ready; int psub[KXWD_SUB * KXWD_SUB + 1]; KxTris *ptri; MB tmp; /* budowana komórka */
  int nstale;
  float msBuild, msUpload;  /* najgorsze czasy: do wykrywania przycięć */
  int drawn[KXWD_LEV];       /* statystyka ostatniego rysowania */
} KxWorld;

void kxwd_init(KxWorld *w, int nlev, const float *size, float width, float height, KxwdBuild build, KxwdEvent event, void *ctx, int gpu);
void kxwd_free(KxWorld *w);
int kxwd_update(KxWorld *w, float x, float z, const float *r, int sync); /* zwraca liczbę wczytanych i zwolnionych komórek */
void kxwd_draw(KxWorld *w, float maxDist);
int kxwd_cell(const KxWorld *w, float x, float z);      /* numer komórki poziomu 0 (kz * kolumny + kx) albo -1 */
int kxwd_loaded(const KxWorld *w, float x, float z);    /* czy w tym punkcie jest pełny szczegół */
void kxwd_invalidate(KxWorld *w, float x, float z);     /* coś się zmieniło: nowa siatka powstaje w tle, stara jest rysowana aż do podmiany */
int kxwd_stale(const KxWorld *w, float x, float z);
int kxwd_ray(const KxWorld *w, V3 a, V3 b, KxRayHit *h); /* najbliższy trójkąt na odcinku (tylko w pełnym szczególe) */
#endif
