/* KroniX Engine — pociski: każdy nabój naprawdę leci. Ma prędkość, opór powietrza i opada, a droga z klatki jest sprawdzana całym odcinkiem,
 * więc nawet najszybszy nie przeskoczy przez cienką ścianę. Przebija to, na co starcza mu energii (szyba, blacha, drewno), pod ostrym kątem
 * odbija się rykoszetem, a każda przeszkoda zabiera mu siłę.
 *
 *   static int trace(void *ctx, const KxBullet *b, V3 a, V3 c, KxblHit *h);   // najbliższa przeszkoda na odcinku: h->t, h->n, h->mat
 *   static void hit(void *ctx, KxBullet *b, V3 at, const KxblHit *h, int what, float e); // rana, dziura w ścianie, iskry, dźwięk
 *   static const KxblMat MAT[] = {...};  static const KxblWorld W = {NULL, trace, hit, MAT, 9.81f};
 *   kxbl_fire(&(KxblShot){.p = lufa, .v = kierunek * 250, .power = 1, .pen = 1, .dmg = 30});
 *   kxbl_step(&W, 1.0f / 60);                                                // co krok logiki */
#ifndef KX_BULLET_H
#define KX_BULLET_H
#include "render.h"
#define KXBL_MAX 96
typedef struct {
  V3 p, v;            /* położenie i prędkość [jedn./s] */
  V3 prev;            /* skąd wyleciał w tym kroku: smuga */
  V3 vis;             /* przesunięcie rysowanej smugi (z oka do lufy); znika z drogą */
  float e, pen;       /* energia 1..0; przebijalność: ile oporu pokona pełną energią */
  float drag;         /* ułamek prędkości tracony na jednostkę drogi */
  float dmg, flown, range;
  int on, delay;      /* delay: kroki do wystrzału (seria) */
  int kind, owner, tag;      /* dowolne znaczenie w grze */
  int skipWhat, skipId;      /* ostatnio przebity obiekt: nie trafia go drugi raz */
  int nhit, nrico;
} KxBullet;
typedef struct { V3 p, v, vis; float pen, drag, dmg, range; int delay, kind, owner, tag; } KxblShot;
typedef struct { float t; V3 n; int mat; int what, id, part; float thick; } KxblHit; /* thick: mnożnik oporu (0 = 1); what/id/part: znaczenie w grze */
/* res: opór przy trafieniu na wprost (>= 9 nie do przebicia); rico: rykoszet, gdy sinus kąta do powierzchni mniejszy; ricoE: energia po odbiciu; wob: rozrzut po przebiciu [rad] */
typedef struct { float res, rico, ricoE, wob; } KxblMat;
enum { KXBL_STOP, KXBL_PASS, KXBL_RICO };
typedef struct {
  void *ctx;
  int (*trace)(void *ctx, const KxBullet *b, V3 a, V3 c, KxblHit *h);
  void (*hit)(void *ctx, KxBullet *b, V3 at, const KxblHit *h, int result, float e); /* e: energia oddana przeszkodzie (0..1) */
  const KxblMat *mat;
  float g;
  void (*start)(void *ctx, KxBullet *b); /* chwila wystrzału (także opóźnionego); może być NULL */
} KxblWorld;
KxBullet *kxbl_fire(const KxblShot *s); /* NULL: brak miejsca */
void kxbl_step(const KxblWorld *w, float dt);
void kxbl_clear(void);
int kxbl_count(void);
KxBullet *kxbl_at(int i); /* 0..KXBL_MAX-1; NULL = wolne albo jeszcze nie wystrzelone */
/* kierunek z lufy do celu z poprawką na opadanie i ruch celu */
V3 kxbl_lead(V3 from, V3 to, V3 tv, float speed, float g);
#endif
