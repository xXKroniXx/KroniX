/* KroniX Engine — promień po trójkątach: pocisk, wzrok, kamera albo dłoń trafiają dokładnie w to, co widać na ekranie.
 *
 *   KxTris *t = kxtris_build(&mb, 1.0f, NULL);        // z tej samej siatki, która idzie na kartę
 *   KxRayHit h = {.t = 1};                            // t: 0 = początek odcinka, 1 = koniec
 *   if (kxtris_ray(t, a, b, &h)) ...                  // h.n normalna w stronę strzelca, h.layer warstwa tekstury (= materiał)
 *
 * Trójkąt zajmuje 20 bajtów (współrzędne w 16 bitach względem obrysu, dokładność ułamka milimetra na kwartale), a promień
 * przegląda tylko kratki, przez które przechodzi. Liście, woda i ogień (VF_FOLIAGE, VF_WATER, VF_FIRE) są pomijane. */
#ifndef KX_RAY_H
#define KX_RAY_H
#include "render.h"

typedef struct KxTris KxTris;
typedef struct { float t; V3 n; int layer, flags; const unsigned char *skip; } KxRayHit; /* skip: warstwy pomijane tylko w tym strzale (otwarte drzwi, wybita szyba); NULL = żadne */

KxTris *kxtris_build(const MB *b, float cell, const unsigned char *skip); /* skip[warstwa] != 0: przelatuje na wylot (siatki, kraty); NULL = nic nie pomija */
void kxtris_free(KxTris *s);
int kxtris_ray(const KxTris *s, V3 a, V3 b, KxRayHit *h); /* bliżej niż h->t; 1 = trafił i zmienił h */
int kxtris_count(const KxTris *s);
int kxtris_bytes(const KxTris *s);

/* proste bryły: odcinek a..b, *t jak wyżej */
int kxray_capsule(V3 a, V3 b, V3 p, V3 q, float r, float *t, V3 *n);
int kxray_box(V3 a, V3 b, V3 mn, V3 mx, float *t, V3 *n); /* zaczyna w środku: brak trafienia */
#endif
