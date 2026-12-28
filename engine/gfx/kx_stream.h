/* KroniX Engine — strumieniowanie dużych światów.
 *
 * Świat podzielony na kwadratowe kwartały. Dla każdego kwartału gra buduje dwie siatki:
 *   lod 1 — uproszczoną (bryły z teksturą, płaski grunt), budowaną raz i trzymaną zawsze,
 *   lod 0 — szczegółową, budowaną dopiero w pobliżu gracza i zwalnianą, gdy się oddali.
 * Pamięć GPU i czas wczytywania zależą więc od promienia widzenia, a nie od rozmiaru mapy.
 *
 *   static void build(void *ctx, int cx, int cz, int lod, MB *out);  // dopisz geometrię kwartału
 *   static void event(void *ctx, int cx, int cz, int loaded);        // opcjonalnie: światła, bryły...
 *   KxStream s; kxs_init(&s, 22, 14, 16.0f, build, event, NULL, 1);
 *   kxs_update(&s, px, pz, 48, 99);   // po teleportacji: od razu wszystko w promieniu 48
 *   kxs_update(&s, px, pz, 60, 1);    // co klatkę: najwyżej jeden nowy kwartał (bez przycięć)
 *   kxs_draw(&s, 200);                // bliskie szczegółowo, dalekie z LOD, poza kadrem wcale
 */
#ifndef KX_STREAM_H
#define KX_STREAM_H
#include "render.h"
#include "kx_ray.h"

typedef void (*KxsBuild)(void *ctx, int cx, int cz, int lod, MB *out);
typedef void (*KxsEvent)(void *ctx, int cx, int cz, int loaded);
typedef struct { GMesh hi, lo; KxTris *tri; float b0[3], b1[3], l0[3], l1[3]; unsigned char loaded, hasLo, stale; } KxsChunk;
typedef struct {
  int cols, rows, gpu, nloaded;
  int pend, ready;   /* kwartał zbudowany, czekający na wysłanie do GPU (-1 brak); ready: ile wierzchołków już przygotował gm_stream_prepare */
  int nstale, rebuild; /* kwartały do odświeżenia; rebuild = 1 w czasie build(): zmień samą siatkę, światła i bryły kwartału już są */
  int rays;                    /* 1 = trzymaj trójkąty kwartałów do kxs_ray (ustaw po kxs_init); triReady: już policzone dla budowanego */
  int triReady; KxTris *triNew; const unsigned char *raySkip; /* warstwy tekstur, przez które promień przechodzi */
  float msBuild, msUpload; /* najgorsze czasy od kxs_init: do wykrywania przycięć */
  float size;
  KxsBuild build;
  KxsEvent event;
  void *ctx;
  KxsChunk *ch;
  MB tmp;
} KxStream;

void kxs_init(KxStream *s, int cols, int rows, float size, KxsBuild build, KxsEvent event, void *ctx, int gpu);
void kxs_free(KxStream *s);
/* wczytuje brakujące kwartały w promieniu r (od najbliższych, najwyżej maxNew), zwalnia dalekie; zwraca liczbę zmian */
int kxs_update(KxStream *s, float x, float z, float r, int maxNew);
/* coś w kwartale się zmieniło (zerwana latarnia, zburzona ściana): nowa siatka powstaje w tle, stara jest rysowana aż do podmiany */
void kxs_invalidate(KxStream *s, float x, float z);
int kxs_stale(const KxStream *s, float x, float z); /* 1 = jeszcze widać starą siatkę */
int kxs_ray(const KxStream *s, V3 a, V3 b, KxRayHit *h); /* najbliższy widoczny trójkąt na odcinku a..b (bliżej niż h->t); działa w szczegółowych kwartałach */
int kxs_loaded(const KxStream *s, float x, float z); /* czy kwartał z tym punktem jest szczegółowy */
void kxs_draw(KxStream *s, float maxDist);
/* odległość punktu od kwadratu kwartału w poziomie */
float kxs_dist(const KxStream *s, int cx, int cz, float x, float z);

#endif
