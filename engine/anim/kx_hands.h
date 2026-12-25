/* KroniX Engine — dłonie ze szkieletem w widoku z oczu.
 * Pozy (chwyty) powstają poza grą: dopasowuje je do bryły przedmiotu tools/people/chwyt.py. Silnik miesza je kluczami w czasie:
 * nadgarstek jedzie po gładkiej krzywej, palce zaciskają się i puszczają osobnym tempem, a stawy mają półobroty, więc skóra na zgięciu nie zapada się.
 * Przedmiot niesiony w dłoni (magazynek, nabój, wąż dystrybutora) idzie za nią: kxh_carry. Zero alokacji; dłoń kosztuje ułamek mikrosekundy. */
#ifndef KX_HANDS_H
#define KX_HANDS_H
#include <stdint.h>
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
#define KXH_MAXB 17
#define KXH_MATS (2 * KXH_MAXB - 1)
/* ustawienie dłoni w układzie przedmiotu (obrót, przesunięcie) i lokalne obroty stawów; kość 0 = śródręcze, 1 = przedramię, dalej palce po trzy */
typedef struct { float r[4], p[3], q[KXH_MAXB][4]; } KxHandPose;
typedef struct { int nb; const int8_t *par; const float (*piv)[3]; } KxHandRig; /* rodzice i punkty obrotu w pozie spoczynkowej */
typedef struct { float t; int stop; KxHandPose h; } KxHandKey;                 /* stop = dłoń na chwilę nieruchomieje (chwyt, dobicie) */
typedef struct { float t, p[3], r[3]; int stop; } KxMoveKey;                    /* ruch przedmiotu: położenie i kąty (rx, ry, rz) */

void kxh_shift(KxHandPose *h, V3 off, V3 rot);                     /* przesunięcie i obrót całej dłoni wokół jej środka */
void kxh_fingers(KxHandPose *h, const KxHandPose *from, float w);   /* same palce ku innej pozie */
void kxh_blend(const KxHandPose *a, const KxHandPose *b, float w, float fingers, KxHandPose *o);
void kxh_track(const KxHandKey *k, int n, float t, KxHandPose *o);  /* klucze rosnąco po t */
void kxh_move(const KxMoveKey *k, int n, float t, float *p, float *r);
/* przedramię ku łokciowi: axis = oś nadgarstka w pozie spoczynkowej, elbow w układzie przedmiotu, maxAng w radianach */
void kxh_forearm(const KxHandRig *g, KxHandPose *h, V3 axis, V3 elbow, float maxAng);
V3 kxh_elbow(V3 shoulder, V3 wrist, float upper, float fore, V3 pole); /* łokieć z dwóch kości; pole = w którą stronę odstaje */
V3 kxh_point(const KxHandRig *g, const KxHandPose *h, int bone, V3 p);  /* punkt spoczynkowy po przejściu kości 0 albo 1 */
/* macierze dla r_draw_bones: nb kości i nb-1 półobrotów (kość b: nb + b - 1); mirror = lewa dłoń z siatką odbitą w x. Zwraca ich liczbę */
int kxh_bones(const KxHandRig *g, const KxHandPose *h, int mirror, M4 *out);
/* o ile przedmiot trzymany w chwycie `ref` przesunął się i obrócił, gdy dłoń jest w `h` */
M4 kxh_carry(const KxHandPose *h, const KxHandPose *ref, int mirror);
#ifdef __cplusplus
}
#endif
#endif
