/* KroniX Engine — poziomy nad ziemią: podłogi, rampy, schody i ściany z wysokością, także w ruchu (peron, piętro domu, wagon, winda, prom).
 *
 * Kolizje kx_coll są płaskie i wystarczają na ulicy. Ten moduł dokłada to, co wisi nad nią albo jedzie:
 *
 *   KxLevel *L = kxlv_create(2640, 2640, 8);
 *   kxlv_floor(L, 0, tag, x, z, 6, 1.2f, yaw, 4, 4);         peron: prostokąt obrócony jak m4_roty, wysokość od y0 (przy -x) do y1 (przy +x)
 *   kxlv_floor(L, 0, tag, x, z, 3.4f, 0.4f, yaw, 4, 0);      schody: ta sama podłoga pochylona
 *   kxlv_wall(L, 0, tag, x, z, 6, 0.03f, yaw, 4, 4.6f);      barierka: zatrzymuje tylko tego, kto jest na jej wysokości
 *   int w = kxlv_frame(L, 4);                                wagon: kształty w jego własnym układzie
 *   kxlv_floor(L, w, 0, 0, 0, 3.3f, 0.75f, 0, 0.5f, 0.5f);
 *   kxlv_pose(L, w, x, y, z, yaw, spadek);                   co krok symulacji
 *   if (kxlv_ground(L, px, py, pz, 0.34f, &h) && h.frame) kxlv_carry(L, h.frame, &px, &py, &pz, &yaw);   pasażer jedzie razem z podłogą
 *
 * Kształty znikają całą grupą (kxlv_drop), więc wnętrza domów można dokładać i zdejmować w miarę podchodzenia gracza. */
#ifndef KX_LEVEL_H
#define KX_LEVEL_H
typedef struct KxLevel KxLevel;
typedef struct { float y; int frame, id; } KxlvHit;
KxLevel *kxlv_create(float w, float h, float cell);
void kxlv_free(KxLevel *L);
int kxlv_frame(KxLevel *L, float radius);                         /* nowy ruchomy układ: numer >= 1 */
void kxlv_pose(KxLevel *L, int frame, float x, float y, float z, float yaw, float slope); /* poprzednie położenie zostaje dla kxlv_carry */
void kxlv_jump(KxLevel *L, int frame, float x, float y, float z, float yaw, float slope); /* przestawienie bez zabierania pasażerów */
int kxlv_floor(KxLevel *L, int frame, int tag, float cx, float cz, float hx, float hz, float yaw, float y0, float y1);
int kxlv_wall(KxLevel *L, int frame, int tag, float cx, float cz, float hx, float hz, float yaw, float y0, float y1);
void kxlv_enable(KxLevel *L, int id, int on);                     /* drzwi: ściana, której czasem nie ma */
void kxlv_drop(KxLevel *L, int tag);                              /* usuwa wszystkie kształty z tym znakiem (tag != 0) */
int kxlv_ground(const KxLevel *L, float x, float y, float z, float up, KxlvHit *h); /* najwyższa podłoga nie wyżej niż y + up; 0 = nie ma */
int kxlv_resolve(const KxLevel *L, float *x, float *z, float y0, float y1, float r); /* wypycha walec stojący od y0 do y1 ze ścian; 1 = przesunięto */
int kxlv_ray(const KxLevel *L, const float a[3], const float b[3], float *t); /* pierwsza ściana na odcinku a-b (podłogi też zatrzymują) */
int kxlv_carry(const KxLevel *L, int frame, float *x, float *y, float *z, float *yaw); /* punkt przesuwa się tak, jak układ od poprzedniej pozy */
void kxlv_local(const KxLevel *L, int frame, float x, float y, float z, float o[3]);
void kxlv_world(const KxLevel *L, int frame, float lx, float ly, float lz, float o[3]);
int kxlv_count(const KxLevel *L);
#endif
