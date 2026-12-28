/* KroniX Engine — plan miasta z sieci dróg (kx_road): ulice, tory i obrysy domów rysowane wektorowo, więc ostre w każdym przybliżeniu.
 *
 *   KxPlan v = {vx, vy, skala, x0, y0, x1, y1};     (vx, vy) = piksel punktu (0, 0) świata, skala = piksele na jednostkę, dalej kadr
 *   kxpl_roads(&v, &roads, maska_przekrojów, min_px, otoczka, obrys, kolor);
 *
 * Najpierw rysuj wszystkie obrysy, potem wypełnienia: skrzyżowania same się wtedy łączą. Te same drogi na minimapę: kxpl_mini. */
#ifndef KX_PLAN_H
#define KX_PLAN_H
#include "kx_road.h"
#include "kx_minimap.h"

typedef struct { float vx, vy, s, x0, y0, x1, y1; } KxPlan;
void kxpl_roads(const KxPlan *v, const KxRoads *r, uint32_t profs, float minpx, float rim, uint32_t rimcol, uint32_t col); /* rim: grubość obrysu w pikselach (0 = samo wypełnienie) */
void kxpl_line(const KxPlan *v, const float *xz, int stride, int n, float px, float dash, uint32_t col); /* łamana: stride liczb float na punkt (x pierwsze, z ostatnie) */
void kxpl_box(const KxPlan *v, float x, float z, float yaw, float w, float d, uint32_t col);
int kxpl_street(const KxRoads *r, int e, float every, float (*out)[2], int max); /* gdzie wpisać nazwę ulicy: środki co tyle jednostek */
void kxpl_mini(KxMinimap *m, const KxRoads *r, uint32_t profs, uint32_t walk, uint32_t road, uint32_t axis); /* ulice na tle minimapy, z gładkimi krawędziami i osią */
#endif
