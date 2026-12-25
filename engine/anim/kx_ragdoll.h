/* KroniX Engine — szmaciana lalka: punkty z masą (Verlet), więzy odległości z zakresem i napięciem mięśni, które gaśnie po starcie,
 * kolizje z ziemią i ścianami przez funkcje gry, usypianie po znieruchomieniu. Rusza dokładnie z bieżącej pozy animacji,
 * więc przejście jest niewidoczne; obroty kości prowadzone są przyrostowo (bez skręcania się kończyn). Zero alokacji. */
#ifndef KX_RAGDOLL_H
#define KX_RAGDOLL_H
#include <stdint.h>
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
#define KXR_MAXP 18
#define KXR_MAXC 40
#define KXR_MAXB 24
/* punkt: czop kości `bone` (+ przesunięcie w pozie spoczynkowej), promień i odwrotność masy */
typedef struct { uint8_t bone; V3 off; float r, im; } KxrPoint;
/* więz: odległość a–b trzymana w zakresie lo..hi długości spoczynkowej, k = sztywność 0..1; tone = ile sekund mięśnie trzymają odległość ze startu */
typedef struct { uint8_t a, b; float lo, hi, k, tone; } KxrLink;
/* kość: a -> b to jej oś; c >= 0: trzeci punkt wyznacza pełny obrót (miednica, klatka), inaczej skręt idzie za rodzicem; b == a: sztywno za rodzicem */
typedef struct { uint8_t bone, a, b; int8_t c, parent; } KxrBone;
/* staw zawiasowy: punkt b (kolano, łokieć) ma leżeć po stronie `sign` osi przód–tył kości ref względem odcinka a–c */
typedef struct { uint8_t a, b, c, ref; float sign; } KxrHinge;
typedef struct { int np, nl, nb, nh; KxrPoint p[KXR_MAXP]; KxrLink l[KXR_MAXC]; KxrBone b[KXR_MAXB]; KxrHinge h[6]; } KxRagDef;

typedef struct {
  V3 p[KXR_MAXP], o[KXR_MAXP];       /* położenia teraz i krok wcześniej [świat] */
  float q[KXR_MAXB][4];              /* obroty kości z listy definicji */
  V3 d[KXR_MAXB], n[KXR_MAXB];       /* osie z poprzedniego kroku */
  float len[KXR_MAXC], hold[KXR_MAXC];
  V3 fall;                           /* kierunek przewracania: przez pierwszą chwilę góra ciała leci w tę stronę, nogi zostają [jedn./s²] */
  float base, high;                  /* wysokość stóp i głowy na starcie */
  float t, still, s;                 /* czas od startu, bezruch, skala postaci */
  int on, asleep;
} KxRagdoll;
/* świat gry: wysokość podłoża pod punktem; wypchnięcie punktu ze ścian (1 = dotknął) */
typedef struct { void *ctx; float (*ground)(void *ctx, float x, float y, float z); int (*wall)(void *ctx, float *x, float y, float *z, float r); float g; } KxrWorld;

/* bones: macierze skinowania w układzie modelu; root: położenie i obrót postaci (bez skali); vel [jedn./s] */
void kxr_start(KxRagdoll *r, const KxRagDef *d, const V3 *piv, const M4 *bones, const M4 *root, float scale, V3 vel);
void kxr_push(KxRagdoll *r, const KxRagDef *d, V3 at, V3 vel, float radius); /* uderzenie: nadaje prędkość punktom w pobliżu */
void kxr_step(KxRagdoll *r, const KxRagDef *d, const KxrWorld *w, float dt);
/* macierze kości względem punktu `origin` (rysowanie: model = przesunięcie(origin) * skala) */
void kxr_bones(const KxRagdoll *r, const KxRagDef *d, const V3 *piv, V3 origin, M4 *out);
#ifdef __cplusplus
}
#endif
#endif
