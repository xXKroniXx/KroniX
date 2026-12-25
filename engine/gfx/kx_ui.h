/* KroniX Engine — animowany interfejs 2D: motyw, wygładzanie ruchu, ozdobne elementy, klawisze, matowe tło.
 * Warstwa nad d2_* (ui2d.c), bez stanu gry — każda gra podmienia motyw g_kxu i ma ten sam zestaw klocków.
 *
 *   kxu_begin();                                    raz na klatkę obrazu, po d2_begin
 *   float a = kxu_to(kxu_id("panel", 0), open, 0, 10);   płynne 0..1 bez trzymania zmiennych w grze */
#ifndef KX_UI_H
#define KX_UI_H
#include <stdint.h>

typedef struct {
  uint32_t panelTop, panelBot, accent, accentHi, accentLo, text, muted, dim, good, bad, info, mark; /* mark: podświetlenie wyboru */
  int fText, fBold, fTitle, fNum;  /* kroje */
  int corner;                      /* D2_ROUND.. dla paneli */
  float radius;
} KxuTheme;
extern KxuTheme g_kxu;
extern int g_kxu_snap; /* 1 = animacje od razu w stanie końcowym (zrzuty testowe) */

void kxu_begin(void);
float kxu_dt(void);                                  /* czas od poprzedniej narysowanej klatki [s] */
uint32_t kxu_id(const char *s, int n);
/* wartość dążąca do target; pierwszy raz (albo po 0.4 s nierysowania) startuje ze start; speed ~ 1/czas [1/s] */
float kxu_to(uint32_t id, float target, float start, float speed);
float kxu_age(uint32_t id);                          /* sekundy ciągłego rysowania elementu o tym id (do wejść po kolei) */
void kxu_forget(uint32_t id);                        /* element zacznie od nowa */
float kxu_out(float t);  /* 0..1 -> miękkie lądowanie */
float kxu_back(float t); /* z lekkim przestrzeleniem */
uint32_t kxu_a(uint32_t col, float a);               /* barwa razy krycie 0..1 */
uint32_t kxu_mix(uint32_t a, uint32_t b, float t);

const char *kxu_upper(const char *utf8);             /* wielkie litery (także polskie i łacińskie z akcentami); bufor obrotowy */
void kxu_caps(int font, float size, float x, float y, const char *s, float track, uint32_t col); /* rozstrzelone kapitaliki */
float kxu_caps_w(int font, float size, const char *s, float track);
void kxu_caps_c(int font, float size, float cx, float y, const char *s, float track, uint32_t col);
void kxu_caps_r(int font, float size, float xr, float y, const char *s, float track, uint32_t col);

void kxu_backdrop(unsigned tex, float dark, uint32_t tint); /* rozmyty kadr (r_backdrop) z przyciemnieniem i winietą; tex 0 = samo przyciemnienie */
void kxu_panel(float x, float y, float w, float h, float a);
void kxu_chip(float x, float y, float w, float h, float a);  /* mała podkładka pod tekst na tle gry */
void kxu_soft(float x, float y, float w, float h, float a);  /* sam miękki cień pod tekstem, bez krawędzi */
void kxu_rule(float x, float y, float w, float a);           /* linia z rombem */
void kxu_diamond(float cx, float cy, float r, uint32_t col, int filled);
void kxu_fan(float cx, float cy, float r, float a0, float sweep, int rays, uint32_t col); /* promienie */
void kxu_select(float x, float y, float w, float h, float k); /* podświetlenie wiersza, k = 0..1 */
void kxu_meter(float x, float y, float w, float h, float v, int seg, uint32_t col); /* pasek dzielony na segmenty (seg 0 = ciągły) */
/* klawisz: "E", "Tab", "LPM"/"PPM"/"KOL" = rysunek myszy; zwraca szerokość */
float kxu_key(float x, float y, float h, const char *label, float a);
float kxu_key_w(float h, const char *label);
/* podpowiedzi "E|użyj|Esc|wróć": wyrównane do prawej krawędzi xr albo od x */
float kxu_hints(float x, float y, float size, const char *spec, float a);
void kxu_hints_r(float xr, float y, float size, const char *spec, float a);
void kxu_hints_c(float cx, float y, float size, const char *spec, float a);
#endif
