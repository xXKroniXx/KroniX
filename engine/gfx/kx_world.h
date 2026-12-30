/* KroniX Engine — świat wielkości miasta (kilka kilometrów): komórki na kilku poziomach szczegółowości.
 *
 * Poziom 0 to małe komórki z pełnym szczegółem wokół gracza, każdy następny ma większe komórki, prostszą geometrię i większy zasięg. Komórka wyższego
 * poziomu składa się z k x k podkomórek (rozmiar niższego poziomu) i dla każdej pamięta osobny zakres indeksów, więc gdy bliższy szczegół jest gotowy,
 * znika tylko ten kawałek, który on zastępuje. Nic się nie nakłada i nie ma dziur w czasie wczytywania.
 *
 * Nic nie przeskakuje na oczach: zamiana poziomów i podmiana odświeżonej komórki trwa ułamek sekundy i miesza piksele starej i nowej siatki (r_fade).
 * Dobry poziom 1 to ta sama geometria co z bliska, tylko bez drobiazgów mniejszych niż piksel (drop[1] = najmniejsze pole trójkąta), a dopiero
 * dalej osobne, uproszczone bryły. Komórka powstaje po kawałku w wątku gry (build), a sklejanie wierzchołków i trójkąty do promieni liczy wątek w tle.
 * Koszt klatki i pamięć zależą od zasięgów, a nie od wielkości mapy.
 *
 *   static void build(void *ctx, int lev, float x0, float z0, float x1, float z1, MB *out);   dopisz geometrię prostokąta na danym poziomie
 *   static void event(void *ctx, int cell, int loaded);                                       tylko poziom 0: światła, bryły, kolizje
 *   KxWorld w; float size[4] = {16, 48, 96, 192}; kxwd_init(&w, 4, size, 2640, 2640, build, event, NULL, 1); w.drop[1] = 0.012f; w.thin[1] = 0.04f;
 *   float r[4] = {46, 120, 260, 1400}; kxwd_update(&w, px, pz, r, 1);   sync = 1: od razu wszystko w zasięgu (wczytanie, teleport)
 *   co klatkę: kxwd_tick(&w, 1 / 60.0f); kxwd_update(&w, px, pz, r, 0);
 *   kxwd_draw(&w, 1400);
 */
#ifndef KX_WORLD_H
#define KX_WORLD_H
#include "render.h"
#include "kx_ray.h"
#include "../core/kx_jobs.h"

enum { KXWD_LEV = 5, KXWD_SUB = 6, KXWD_JOBS = 4 };
typedef void (*KxwdBuild)(void *ctx, int lev, float x0, float z0, float x1, float z1, MB *out);
typedef void (*KxwdEvent)(void *ctx, int cell, int loaded);
typedef struct { GMesh m; float b0[3], b1[3]; int sub[KXWD_SUB * KXWD_SUB + 1], sub2[KXWD_SUB * KXWD_SUB + 1]; /* podkomórki: duże trójkąty, potem drobne */ KxTris *tri; int cx, cz; } KxwdMesh;
typedef struct {
  unsigned char on, stale, busy; /* wczytana; do odświeżenia; właśnie powstaje */
  signed char dir;               /* 1 pojawia się, -1 ustępuje poziomowi wyżej, 0 stoi */
  float f, fo;                   /* ile jej już widać (0..1); ile nowej siatki widać po odświeżeniu */
  KxwdMesh *m, *old;             /* old: poprzednia siatka w czasie podmiany */
} KxwdCell;
typedef struct {
  int cols, rows, k; float size, r; KxwdCell *c;
  int *act, nact, cact;     /* wczytane komórki */
} KxwdLevel;
typedef struct {
  int st, lev, id, part, stale, again; /* 0 wolne, 1 budowa, 2 w tle, 3 gotowe do wysłania; again: w trakcie przyszła następna zmiana */
  int sub[KXWD_SUB * KXWD_SUB + 1], sub2[KXWD_SUB * KXWD_SUB + 1]; MB mb; GmPrep prep; KxTris *tri; KxTask task; unsigned nr; struct KxWorld *w;
} KxwdJob;
typedef struct KxWorld {
  int nlev, gpu; float w, h;
  KxwdLevel L[KXWD_LEV];
  KxwdBuild build; KxwdEvent event; void *ctx; int events; /* ile poziomów zgłasza zdarzenia (domyślnie 1 = tylko pełny szczegół); numer komórki poziomu l ma w bitach 24.. liczbę l */
  int rebuild;              /* 1 w czasie build(): odświeżana jest sama siatka komórki, jej światła i bryły już są */
  const unsigned char *raySkip; /* warstwy, przez które promień przechodzi; trójkąty poziomu 0 są trzymane do kxwd_ray, gdy rays */
  int rays;
  /* poziomy > 0: bez trójkątów o polu < drop albo węższych niż thin; węższe niż thin2 znikają, gdy komórka jest dalej niż cut (0 = nie używaj) */
  float drop[KXWD_LEV], thin[KXWD_LEV], thin2[KXWD_LEV], cut[KXWD_LEV];
  float fade;               /* czas podmiany w sekundach */
  int shFar;                /* od tego poziomu w dalekiej kaskadzie cieni */
  KxwdJob job[KXWD_JOBS]; unsigned nr;
  int nstale;
  float msBuild, msUpload;  /* najgorsze czasy w wątku gry: do wykrywania przycięć */
  int drawn[KXWD_LEV];      /* statystyka ostatniego rysowania */
} KxWorld;

void kxwd_init(KxWorld *w, int nlev, const float *size, float width, float height, KxwdBuild build, KxwdEvent event, void *ctx, int gpu);
void kxwd_free(KxWorld *w);
int kxwd_update(KxWorld *w, float x, float z, const float *r, int sync); /* jeden krok wczytywania (sync: wszystko); zwraca liczbę wczytanych i zwolnionych komórek */
void kxwd_tick(KxWorld *w, float dt);                   /* raz na klatkę: postęp podmian */
void kxwd_draw(KxWorld *w, float maxDist);
int kxwd_cell(const KxWorld *w, float x, float z);      /* numer komórki poziomu 0 (kz * kolumny + kx) albo -1 */
int kxwd_cell_at(const KxWorld *w, int lev, float x, float z); /* to samo na dowolnym poziomie */
int kxwd_loaded(const KxWorld *w, float x, float z);    /* czy w tym punkcie jest pełny szczegół */
void kxwd_invalidate(KxWorld *w, float x, float z, int levels); /* coś się zmieniło na poziomach 0 .. levels-1: nowa siatka powstaje w tle, stara jest rysowana aż do podmiany */
int kxwd_stale(const KxWorld *w, float x, float z);     /* 0 aktualna, 1 czeka na nową siatkę, 2 podmiana trwa (nową już widać) */
int kxwd_ray(const KxWorld *w, V3 a, V3 b, KxRayHit *h); /* najbliższy trójkąt na odcinku (tylko w pełnym szczególe) */
void kxwd_mem(const KxWorld *w, int lev, long *tris, long *bytes); /* ile trzyma karta na danym poziomie */
#endif
