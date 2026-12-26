/* KroniX Engine — animacja szkieletowa.
 * Biblioteka klipów z jednego pliku (obroty jako int16, spakowane), próbkowanie z interpolacją, przenikanie póz bez szarpnięć
 * (także gdy przejście przerwie następne), nakładki na wybrane kości i krok liczony z przebytej drogi, więc stopy nie ślizgają się.
 * Zero alokacji w trakcie gry; jedna postać kosztuje około 1–2 µs. Szmaciana lalka: kx_ragdoll.h. */
#ifndef KX_ANIM_H
#define KX_ANIM_H
#include <stdint.h>
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
#define KXA_MAXB 24
/* poza: lokalne obroty kości (kwaterniony x, y, z, w względem pozy spoczynkowej) i przesunięcie korzenia */
typedef struct { float q[KXA_MAXB][4]; float root[3]; } KxPose;

enum { KXA_LOOP = 1, KXA_STRIDE = 2 /* czas = cykle kroku, stride = droga na odtworzenie klipu */, KXA_UPPER = 4 /* tylko góra ciała */ };
typedef struct { char name[24]; int frames, flags, cycles; float fps, dur, stride; const int16_t *data; } KxClip;
/* Plik KXA1: u32 rozmiar po rozpakowaniu, zlib { "KXA1", u32 klipy, u32 kości, f32 wysokość bioder wzorca, u8 kość[], u8 odbicie[],
 * nagłówki { char[24], u32 klatki, f32 fps, u32 flagi | cykle << 8, f32 stride }, dane kolumnami jako różnice int16 (młodsze bajty, starsze bajty):
 * 3 składowe kwaternionu * 32000 na kość (w >= 0 odtwarzane) i przesunięcie korzenia * 16000 }. */
typedef struct { KxClip *clip; int nclip, nbone; float ref; uint8_t bone[KXA_MAXB], mirror[KXA_MAXB]; int16_t *mem; } KxClipLib;
int kxa_load(KxClipLib *l, const unsigned char *data, int len); /* 1 = wczytane */
int kxa_find(const KxClipLib *l, const char *name);             /* numer klipu albo -1 */
void kxa_identity(KxPose *p);
/* t: sekundy, a dla klipów KXA_STRIDE cykle kroku; pętle zawijają się same, jednorazowe stoją na ostatniej klatce */
void kxa_sample(const KxClipLib *l, int clip, float t, int mirror, KxPose *out);
void kxa_blend(KxPose *a, const KxPose *b, float w, uint32_t mask, int root); /* a := mieszanka a i b (w = udział b) na kościach z maski */

/* kwaterniony */
void kxq_euler(float rx, float ry, float rz, float *q);          /* Ry * Rx * Rz, jak m4_mul(m4_roty, m4_mul(m4_rotx, m4_rotz)) */
void kxq_mul(const float *a, const float *b, float *out);
/* wzrok trzyma poziom jak u człowieka: z pochylenia i przechyłu głowy zostaje ułamek keep (0..1), poprawkę dzielą szyja i głowa.
 * chain: kości od miednicy po szyję (szyja ostatnia), head: głowa; bias = docelowe pochylenie (+ w dół) */
void kxq_level_head(float (*q)[4], const int *chain, int n, int head, float keep, float bias);
void kxq_nlerp(const float *a, const float *b, float t, float *out);
V3 kxq_rot(const float *q, V3 v);                               /* wektor obrócony kwaternionem */
M4 kxq_mat(const float *q, V3 pivot);                            /* obrót wokół punktu */

/* Stan animacji jednej postaci (wystarczy wyzerować). Kolejność w klatce:
 *   dt = kxa_begin(a, czas, x, z, kierunek);  kxa_play(a, klucz, czas przejścia);  gra układa pozę docelową z a->t;  kxa_end(a, &poza, miednica).
 * Drugie wywołanie w tej samej klatce (np. przebieg cieni) dostaje dt = 0 i gotową pozę: kxa_cached(). */
typedef struct {
  int key, fresh;            /* co gra (numer nadany przez grę + 1, 0 = nic); fresh: zaczęło się w tej klatce */
  float t, fade, fadeDur;    /* czas w klipie albo faza kroku; trwające przejście */
  float now, x, z, spd, dist; /* zegar i położenie poprzedniej klatki, wygładzona prędkość, droga z tej klatki (minus = cofa się) */
  int over, omir; float ot, ow, ospd; uint32_t omask; int oloop, oend; /* nakładka: klip + 1, maska kości, waga */
  int16_t last[KXA_MAXB][4], snap[KXA_MAXB][4];
  float lroot[3], sroot[3];
  int valid;
  float fy, dir, tph, trate;  /* kierunek stóp [świat], kierunek ruchu względem przodu, faza i tempo przestawiania stóp (kxa_feet) */
  int back, turning;
  uint32_t fmask;             /* kości, na których trwa przejście (zmiana samej nakładki nie zatrzymuje nóg) */
  float vx, vz;               /* wygładzona prędkość w świecie: rozpychani tam i z powrotem stoją, zamiast przebierać nogami */
  int flie; float frel;               /* skręt ciała między starą a nową pozą, prowadzony bez przeskoku o pełny obrót */
  float yaw, lyaw, syaw;      /* kierunek postaci teraz oraz ten, względem którego zapisano pozy last i snap */
} KxAnimator;
float kxa_begin(KxAnimator *a, float now, float x, float z, float yaw);
int kxa_play(KxAnimator *a, int key, float fade);                /* 1 = zmiana: nowy klip rusza od t = 0, stara poza przenika w nową */
int kxa_cached(const KxAnimator *a, KxPose *p);                  /* 1 = poza z poprzedniego wywołania wciąż aktualna */
/* dokłada przejście i zapamiętuje pozę; hip = kość, od której zaczyna się ciało (miednica), -1 = żadna. Stara poza trzyma swój kierunek
 * w świecie: gdy gra obróci postać razem ze zmianą klipu, ciało płynnie się dokręca, a ręce i nogi nie przeskakują na drugą stronę. */
void kxa_end(KxAnimator *a, KxPose *p, int hip);
void kxa_set(KxAnimator *a, const KxPose *p, float now, float x, float z, float yaw); /* poza narzucona z zewnątrz (np. ze szmacianej lalki): następny klip przeniknie z niej */
/* Stopy: gdzie patrzy miednica, gdy postać skręca albo idzie w bok. Stojąca postać najpierw odwraca głowę i barki, a przy większym
 * kącie (do 180 stopni) przestawia stopy krokami; w ruchu w bok miednica idzie skosem, przy cofaniu klip kroku leci wstecz (a->dist < 0).
 * Zwraca obrót miednicy względem `yaw`; lift[2] = uniesienie lewej i prawej stopy 0..1, swing[2] = skręt nogi w biodrze [rad]. */
float kxa_feet(KxAnimator *a, float yaw, int moving, float dt, float *lift, float *swing);
/* gest nałożony na wybrane kości: jednorazowy znika sam, pętla trwa do kxa_overlay_stop */
void kxa_overlay(KxAnimator *a, const KxClipLib *l, int clip, uint32_t mask, float speed, int mirror);
void kxa_overlay_stop(KxAnimator *a);
void kxa_overlay_apply(KxAnimator *a, const KxClipLib *l, float dt, KxPose *p);
#ifdef __cplusplus
}
#endif
#endif
