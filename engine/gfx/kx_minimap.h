/* KroniX Engine — minimapa: gładki plan okolicy z kafli i linii, w okrągłym, obracanym kadrze.
 * Okolica powstaje na procesorze po kawałku (kilka klatek), do tego czasu widać poprzednią, więc jazda nie szarpie. */
#ifndef KX_MINIMAP_H
#define KX_MINIMAP_H
#include <stdint.h>

#define KXM_N 1024  /* bok tekstury */
#define KXM_PX 8    /* pikseli na kafel: okno 128 x 128 kafli */
#define KXM_ROWS 96 /* tyle wierszy na klatkę */

/* kind: różne rodzaje oddziela cienka krawędź; round: narożniki ścięte łukiem o tylu pikselach (0..8); edge: przyciemnienie krawędzi 0..255 */
typedef struct { uint32_t col; uint8_t kind, round, edge; } KxmTile;
typedef void (*KxmTileFn)(void *ctx, int x, int z, KxmTile *out);
struct KxMinimap;
typedef void (*KxmDecoFn)(void *ctx, struct KxMinimap *m); /* linie i znaki na gotowym tle: kxm_stroke, kxm_disc; wołane dla każdego kawałka okna, kolejność rysowania zostaje */

typedef struct KxMinimap {
  unsigned tex; uint8_t *buf; KxmTile *tl;
  int ox, oz, nx, nz, row, ready; /* początek okna: gotowego i budowanego */
  int c0, c1; /* wiersze pikseli budowane w tej klatce: tylko w nich rysują kxm_stroke i kxm_disc */
  const void *map;
} KxMinimap;

void kxm_update(KxMinimap *m, const void *mapId, float x, float z, KxmTileFn fn, KxmDecoFn deco, void *ctx); /* co klatkę; inny mapId = od razu nowa mapa */
void kxm_stroke(KxMinimap *m, float x0, float z0, float x1, float z1, float width, uint32_t col); /* współrzędne i grubość w kaflach */
void kxm_disc(KxMinimap *m, float x, float z, float r, uint32_t col);
/* koło o promieniu r wokół (cx, cy); w środku punkt (x, z), góra ekranu = kierunek yaw (0 = +z, pi/2 = +x); scale = piksele UI na kafel */
void kxm_draw(const KxMinimap *m, float cx, float cy, float r, float x, float z, float yaw, float scale, uint32_t tint);
/* punkt świata na tym planie, względem środka; clamp > 0: przycięty do koła o tym promieniu; wynik: 1 = przycięty */
int kxm_point(float x, float z, float yaw, float scale, float wx, float wz, float clamp, float *sx, float *sy);
#endif
