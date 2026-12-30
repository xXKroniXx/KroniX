/* KroniX Engine — kolizje statyczne w płaszczyźnie XZ: koła i obrócone prostokąty w siatce
 * kubełków 1x1 (szybkie zapytania niezależnie od liczby rekwizytów).
 *
 *   KxColl *c = kxc_create(szer, wys);          // obszar [0,szer)x[0,wys)
 *   kxc_circle(c, x, z, 0.12f, KXC_SOLID);       // latarnia
 *   kxc_box(c, x, z, 0.5f, 0.15f, yaw, KXC_SOLID); // ławka: połówki wymiarów + obrót (jak m4_roty)
 *   kxc_resolve(c, &px, &pz, 0.25f, KXC_SOLID);  // wypchnij postać z przeszkód (ślizganie)
 *
 * Maski pozwalają mieć przeszkody tylko dla pieszych, tylko dla aut itd. */
#ifndef KX_COLL_H
#define KX_COLL_H

enum { KXC_SOLID = 1, KXC_CAR = 2, KXC_BULLET = 4, KXC_SIGHT = 8 /* zasłania widok: dom, wysoki mur */,
       KXC_HOLLOW = 64 /* bryła, która ma urządzone wnętrze (kxc_hollow) */, KXC_INSIDE = 128 /* w zapytaniu: pomiń takie bryły, ich ścian pilnuje kx_level */ };

typedef struct KxColl KxColl;
KxColl *kxc_create(int w, int h);
void kxc_free(KxColl *c);
void kxc_clear(KxColl *c);
void kxc_circle(KxColl *c, float x, float z, float r, unsigned mask);
void kxc_box(KxColl *c, float cx, float cz, float hx, float hz, float yaw, unsigned mask);
int kxc_overlap(const KxColl *c, float x, float z, float r, unsigned mask);    /* czy koło koliduje */
int kxc_resolve(const KxColl *c, float *x, float *z, float r, unsigned mask);  /* 1 = przesunięto */
/* sterowanie: kierunek (vx,vz) długości 1 odchylony tak, żeby ominąć przeszkodę przed kołem o promieniu r (look = na jaką odległość
 * patrzy); *side pamięta stronę omijania między klatkami (0 na początku). 0 = wszędzie zajęte */
int kxc_steer(const KxColl *c, float x, float z, float *vx, float *vz, float r, float look, int *side, unsigned mask);
/* czy z (x0,z0) widać (x1,z1): dokładnie po bryłach z KXC_SIGHT zmniejszonych o cut z każdej strony; bryły, w których stoi patrzący albo cel
 * (ktoś w drzwiach), nie zasłaniają. kxc_los_wide: czy widać choć brzeg celu o połowie szerokości w (zapas na wyjście zza rogu) */
int kxc_los(const KxColl *c, float x0, float z0, float x1, float z1, float cut);
int kxc_los_wide(const KxColl *c, float x0, float z0, float x1, float z1, float cut, float w);
int kxc_count(const KxColl *c);
/* przeszkody w promieniu r: środek, kierunek i połówki wymiarów (koło = kwadrat o boku średnicy), najwyżej max; do planowania drogi */
typedef struct { float x, z, fx, fz, hx, hz; } KxcNear;
int kxc_near(const KxColl *c, float x, float z, float r, unsigned mask, KxcNear *o, int max);
/* wyłącza (on = 0) albo przywraca kształty o środku w tym punkcie: zerwana latarnia, otwarta brama; zwraca, ile ich było */
int kxc_enable(KxColl *c, float x, float z, int on);
/* dom o środku w tym punkcie jest w środku pusty (on = 1): zatrzymuje dalej auta i przechodniów, ale nie tego, kto pyta z KXC_INSIDE */
int kxc_hollow(KxColl *c, float x, float z, int on);

#endif
