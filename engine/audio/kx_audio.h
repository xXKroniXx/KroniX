/* KroniX Engine — dźwięk: syntezator muzyki (MML, instrumenty akustyczne), efekty
 * syntetyzowane do buforów, tło dźwiękowe miejsc, pogłos, głos silnika auta. Stereo 44,1 kHz.
 *
 * Gra:
 *   1. kx_audio_tracks(tabela utworów)              — przed audio_init
 *   2. kx_audio_sfx(tabela efektów, generator)        — przed audio_init
 *   3. audio_init()                                   — kompiluje utwory i syntetyzuje efekty
 *   4. music_play / sfx_play / audio_ambience ...     — w trakcie gry
 * Platforma woła audio_render() do wypełniania bufora karty dźwiękowej. */
#ifndef KX_AUDIO_H
#define KX_AUDIO_H
#include <stdint.h>
#include "kx_motor.h"

#define AUDIO_RATE 44100 /* stereo, próbki przeplatane L,P */
#define KX_MUS_CH 6
#define KX_MAX_SFX 96
#define KX_SFX_VARIANTS 3

/* utwór: do 6 linii MML (opis składni w kx_audio.c) */
typedef struct { const char *name; int loop; float reverb, vinyl; const char *ch[KX_MUS_CH]; } KxTrack;

/* efekt: nazwa (dla skryptów), głośność, liczba wariantów, rozrzut wysokości przy odtwarzaniu,
 * exclusive = nowy egzemplarz ucina poprzedni (np. stukot maszyny do pisania) */
typedef struct { const char *name; float gain; int variants; float pitchJitter; int exclusive; } KxSfxDef;
typedef struct { float *d; int n; } KxBuf;
/* generator: wypełnia bufor b dla efektu id i wariantu v (r — ziarno losowe) */
typedef void (*KxSfxGen)(int id, int v, KxBuf *b, unsigned *r);

void kx_audio_tracks(const KxTrack *tracks, int n);
void kx_audio_sfx(const KxSfxDef *defs, int n, KxSfxGen gen);
void audio_init(void);
void audio_render(int16_t *out, int frames);

void music_play(const char *name); /* NULL = cisza (wybrzmiewanie) */
int music_exists(const char *name);
int sfx_find(const char *name);
void sfx_play(int id);
void sfx_play_at(int id, float dist);
void sfx_play_pan(int id, float gain, float pan);
extern int g_volume; /* 0..10 */

/* tło dźwiękowe: rodzaj miejsca, deszcz 0..1, akustyka 0 plener / 1 pokój / 2 hala.
 * Wydarzenia tła używają efektów o nazwach: horn, car, bell, text, glass (jeśli są). */
enum { AMB_NONE, AMB_STREET, AMB_HARBOR, AMB_ROOM, AMB_CROWD, AMB_OFFICE, AMB_CHURCH, AMB_WAREHOUSE };
void audio_ambience(int kind, float rain, float space);
enum { KX_ROOF_NONE, KX_ROOF_METAL, KX_ROOF_CANVAS, KX_ROOF_FAR };
void audio_rain_roof(int kind); /* w co bije deszcz nad słuchaczem (w plenerze): nic, blacha auta, płótno, wysoki strop obok ulicy */
void audio_under(float k);               /* 0..1: słuchacz pod wodą — wszystko głuchnie */
void audio_shore(float surf, float lap); /* 0..1: przybój na plaży i chlupot wody o mur, łódź albo pale */
void audio_wind(float k); /* 0..1: szum i poświsty wiatru (we wnętrzach stłumione) */
/* silniki pojazdów na żywo (kx_motor.h): slot 0 = auto gracza, dalsze = najbliższe w okolicy; in = NULL ucisza */
#define KX_MOTORS 4
void audio_motor(int slot, const KxMotorSpec *spec, const KxMotorIn *in);
void audio_horn(const KxHornSpec *spec, int on, float gain, float cut); /* klakson auta gracza: gra, dopóki co klatkę dostaje on = 1; bez odświeżenia (menu, pauza) sam milknie */
#define KX_TRAINS 2
void audio_train(int slot, const KxTrainIn *in); /* pociąg w pobliżu albo ten, którym jedzie gracz; NULL = cisza */
void audio_road(const KxRoadIn *in);      /* opony, nawierzchnia, pęd powietrza; NULL = cisza */
void audio_engine(float rpm, float gain); /* wersja prosta: obroty 0..1; audio_engine(0, 0) ucisza wszystkie silniki i opony */

/* narzędzia do syntezy efektów (dla generatorów gry) */
float *kx_fx_new(KxBuf *b, float sec);
void kx_fx_norm(KxBuf *b, float peak);
void kx_fx_softclip(KxBuf *b, float drive);
void kx_fx_bell(float *d, int n, float t0, float f, float amp, float dec, float ratio);   /* FM dzwonek */
void kx_fx_vibe(float *d, int n, float t0, float f, float amp);                           /* wibrafon */
void kx_fx_click(float *d, int n, float t0, float hz, float amp, float dec, unsigned *r); /* klik mechaniczny */
void kx_fx_thump(float *d, int n, float t0, float f0, float f1, float amp, float dec);    /* uderzenie basowe */
void kx_fx_noise(float *d, int n, float t0, float lpHz, float hpHz, float amp, float att, float dec, unsigned *r);
void kx_fx_horn(KxBuf *b, const KxHornSpec *s, const float *beat, int n); /* klakson z ulicy: n odcinków na przemian dźwięk i cisza [s], z odbiciem od domów */
void kx_fx_whistle(KxBuf *b, float hz, float sec, unsigned *r); /* gwizdek parowy statku albo parowozu: akord trzech piszczałek od tonu hz, syk pary, długie echo; 80 = duży parowiec, 300 = lokomotywa */
void kx_fx_water(float *d, int n, float t0, float size, float amp, unsigned *r); /* chlust wody: miękka fala, wachlarz kropel i bąble; size 0..1 */
void kx_fx_grunt(float *d, int n, float t0, float f0, float dur, float amp, float F1, float F2, unsigned *r); /* głos */
void kx_fx_gunshot(KxBuf *b, float sec, float crackDec, float boomHz, float boomDec, float body, unsigned *r);
float kx_fx_rand(unsigned *r);  /* -1..1 */
float kx_fx_lp(float hz);       /* współczynnik filtra jednobiegunowego */
float kx_fx_sin(float phase);   /* sinus z tablicy, faza w cyklach */

#endif
