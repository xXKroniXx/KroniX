/* KroniX Engine — proceduralne tekstury (patrz kx_proc.c). */
#ifndef KX_PROC_H
#define KX_PROC_H
#include <stdint.h>
#include "render.h"
#include "kx_jobs.h"

#define KXP_N TEXSZ
typedef struct { float r, g, b, a; } KxC4; /* a = połysk albo wycięcie */
extern KX_TLS KxC4 *kxp_img;  /* bieżące płótno KXP_N x KXP_N */
extern KX_TLS float *kxp_hgt; /* mapa wysokości do reliefu */

/* skąd brać skany: gra z paczką zasobów ustawia kxp_asset = kx_asset */
extern const unsigned char *(*kxp_asset)(const char *name, int *len);
void kxp_begin(void);              /* przydziela płótno i dekoduje atlas czcionek */
void kxp_end(void);
void kxp_layers_begin(int n);      /* tablica warstw dla GPU */
void kxp_layers_build(void (*draw)(int layer)); /* rysuje wszystkie warstwy na wszystkich rdzeniach; draw nie może używać zwykłych zmiennych statycznych (KX_TLS) */
void kxp_layer_store(int layer);   /* kopiuje płótno do warstwy */
void kxp_layer_cutout(int layer); /* warstwa z testem alfa: mipmapy zachowają krycie */
void kxp_normal(float strength);   /* siła normalnych liczonych z kxp_hgt przy zapisie warstwy (0 = płasko) */
/* skan materiału (NAZWA_c.jpg, NAZWA_n.jpg z paczki zasobów) na bieżące płótno.
 * mean: docelowa średnia barwa (0 = barwa skanu); detail < 0: podmień płótno, 0..1: domieszaj strukturę
 * skanu do tego, co już narysowano; rep: ile razy powtórzyć skan w warstwie. Zwraca 0, gdy skanu nie ma. */
void kxp_scan_saturation(float k); /* 0..1 dla następnego kxp_scan z kolorem docelowym: tłumi obce barwy zdjęcia (ruda ziemia, liście) */
void kxp_scan_even(float k); /* 0..1 dla następnego kxp_scan: usuwa plamy i zagniecenia większe niż splot (tkaniny ubrań) */
int kxp_scan(const char *name, uint32_t mean, float detail, int rep, float nstr);
unsigned kxp_normals(void);        /* tablica normalnych (RG8) utworzona razem z warstwami */
unsigned kxp_layers_finish(const char *dumpPpm); /* wysyła na GPU (0 bez kontekstu GL) */

/* szum zawijany: u,v w [0,1), per = liczba komórek */
uint32_t kxp_hash(int x, int y, int s);
float kxp_rnd01(int x, int y, int s);
float kxp_vnoise(float x, float y, int per, int seed);
float kxp_fbm(float u, float v, int per, int oct, int seed);
float kxp_worley(float u, float v, int per, int seed, float *f2, int *cid);

KxC4 kxp_rgb(uint32_t c);
KxC4 kxp_mix(KxC4 a, KxC4 b, float t);
KxC4 kxp_mul(KxC4 a, float s);
void kxp_fill(KxC4 c, float gloss);
void kxp_rect(int x0, int y0, int w, int h, KxC4 c, float hgt, int setH); /* c.a < 0 = zachowaj połysk */
void kxp_blendrect(int x0, int y0, int w, int h, KxC4 c, float t);
void kxp_disc(float cx, float cy, float r, KxC4 c, float t);
void kxp_relief(float strength, float ao);
void kxp_grain(float amt, int per, int seed);
void kxp_speckle(float amt, int seed);
float kxp_text_w(int font, float size, const char *s, float track);
void kxp_text(int font, float size, float x, float yb, const char *s, KxC4 col, float track, float bold);
void kxp_text_center(int font, float size, float cx, float yb, const char *s, KxC4 col, float track, float bold);

#define KXP_PX(x, y) kxp_img[(((y) & (KXP_N - 1)) * KXP_N) + ((x) & (KXP_N - 1))]
#define KXP_HX(x, y) kxp_hgt[(((y) & (KXP_N - 1)) * KXP_N) + ((x) & (KXP_N - 1))]

#ifdef KXP_SHORT_NAMES /* krótkie nazwy dla generatorów tekstur gry */
#define C4 KxC4
#define N KXP_N
#define I kxp_img
#define Hm kxp_hgt
#define PX KXP_PX
#define HX KXP_HX
#define hsh kxp_hash
#define rnd01 kxp_rnd01
#define vnoise kxp_vnoise
#define fbm kxp_fbm
#define worley kxp_worley
#define rgb kxp_rgb
#define mixc kxp_mix
#define mulc kxp_mul
#define fill kxp_fill
#define rectc kxp_rect
#define blendrect kxp_blendrect
#define disc kxp_disc
#define relief kxp_relief
#define grain kxp_grain
#define speckle kxp_speckle
#define text_w kxp_text_w
#define text_draw kxp_text
#define text_center kxp_text_center
#endif
#endif
