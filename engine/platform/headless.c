/* KroniX Engine — Platforma bez okna (Linux): testy automatyczne, walidacja fabuły i — z --render —
 * rysowanie przez OSMesa (OpenGL programowy) do zrzutów ekranu. */
#define _POSIX_C_SOURCE 200809L /* popen */
#include "kx.h"
#include "kx_prof.h"
#include "render.h"
#include "kx_audio.h"
#include "glapi.h"
#include <math.h>
#include <time.h>

typedef struct osmesa_context *OSMesaContext;
extern OSMesaContext OSMesaCreateContextAttribs(const int *attribList, OSMesaContext sharelist);
extern unsigned char OSMesaMakeCurrent(OSMesaContext ctx, void *buffer, unsigned type, int width, int height);
extern void *OSMesaGetProcAddress(const char *funcName);
static void *gp(const char *n) { return OSMesaGetProcAddress(n); }

void kx_message(const char *title, const char *text) { fprintf(stderr, "[%s] %s\n", title, text); }

/* nagrywanie filmu z testu (skrypt: „film PLIK.mp4 WOLNIEJ”): każdy krok logiki rysuje się `slow` razy z interpolacją, więc zwolnione tempo
 * jest płynne; dźwięk idzie razem z obrazem (w zwolnieniu niższy). Wymaga programu ffmpeg. */
static struct { FILE *v, *a; char path[300]; int slow; unsigned char *px; } FM;
void kx_film(const char *path, int slow) {
  if (FM.v && (!path || strcmp(path, FM.path))) {
    char cmd[1200]; pclose(FM.v); fclose(FM.a); FM.v = NULL;
    snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -i '%s.v.mp4' -f s16le -ar %d -ac 2 -i '%s.pcm' -c:v copy -c:a aac -b:a 160k -shortest '%s' && rm -f '%s.v.mp4' '%s.pcm'", FM.path, AUDIO_RATE, FM.path, FM.path, FM.path, FM.path);
    if (system(cmd)) printf("film: ffmpeg nie złożył %s\n", FM.path);
    free(FM.px); FM.px = NULL;
  }
  if (!path || !g_render) return;
  FM.slow = slow < 1 ? 1 : slow;
  if (FM.v) return;
  char cmd[800], pcm[320]; snprintf(FM.path, sizeof FM.path, "%s", path); snprintf(pcm, sizeof pcm, "%s.pcm", path);
  snprintf(cmd, sizeof cmd, "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - -vf vflip -c:v libx264 -preset veryfast -crf 17 -pix_fmt yuv420p '%s.v.mp4'", g_winW, g_winH, path);
  FM.v = popen(cmd, "w"); FM.a = fopen(pcm, "wb"); FM.px = malloc((size_t)g_winW * g_winH * 3);
}
static void film_frame(void) {
  for (int k = 0; FM.v && k < FM.slow; k++) {
    g_alpha = (k + 1.0f) / FM.slow; kx_game_draw();
    glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, g_winW, g_winH, GL_RGB, GL_UNSIGNED_BYTE, FM.px);
    fwrite(FM.px, 3, (size_t)g_winW * g_winH, FM.v);
  }
  g_alpha = 1;
}
static void film_audio(const int16_t *s, int n) { if (FM.v) for (int i = 0; i < n; i++) for (int k = 0; k < FM.slow; k++) fwrite(s + i * 2, 2, 2, FM.a); }

int main(int argc, char **argv) {
  snprintf(g_data_dir, sizeof g_data_dir, "./");
  long maxFrames = 60L * 60 * 30, shotAt = -1;
  const char *shotPath = NULL;
  int w = 1280, h = 720;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = atol(argv[++i]);
    else if (!strcmp(argv[i], "--render")) g_render = 1;
    else if (!strcmp(argv[i], "--shot") && i + 2 < argc) { shotAt = atol(argv[++i]); shotPath = argv[++i]; } /* zrzut po N klatkach */
    else if (!strcmp(argv[i], "--size") && i + 2 < argc) { w = atoi(argv[++i]); h = atoi(argv[++i]); }
  }
  if (g_render) {
    int at[] = {0x22, 0x1908, 0x30, 24, 0x33, 0x34, 0x36, 3, 0x37, 3, 0};
    OSMesaContext c = OSMesaCreateContextAttribs(at, NULL);
    static void *buf;
    buf = malloc((size_t)w * h * 4);
    const char *miss = NULL;
    if (!c || !OSMesaMakeCurrent(c, buf, 0x1401, w, h) || gl_load(gp, &miss)) {
      fprintf(stderr, "OSMesa/GL niedostępne (%s) — bez renderingu\n", miss ? miss : "?");
      g_render = 0;
    }
    g_winW = w; g_winH = h;
  }
  kx_game_init(argc, argv);
  g_headless = 1;
  g_cfg.dynres = g_cfg.autoq = 0; /* testy i zrzuty: zawsze pełna, stała rozdzielczość */
  for (int i = 1; i + 3 < argc; i++)
    if (!strcmp(argv[i], "--wav")) { /* --wav utwór|sfx:nazwa|amb:N sekundy plik.wav */
      const char *what = argv[i + 1];
      int sec = atoi(argv[i + 2]), frames = sec * AUDIO_RATE;
      if (!strncmp(what, "sfx:", 4)) { sfx_play(sfx_find(what + 4)); music_play(NULL); }
      else if (!strncmp(what, "amb:", 4)) { music_play(NULL); audio_ambience(atoi(what + 4), what[4] == '1' ? 1.0f : 0.0f, 0); }
      else music_play(what);
      int16_t *pcm = malloc((size_t)frames * 4);
      clock_t c0 = clock();
      for (int f = 0; f < frames; f += 1024) audio_render(pcm + f * 2, frames - f < 1024 ? frames - f : 1024);
      double el = (double)(clock() - c0) / CLOCKS_PER_SEC;
      long peak = 0; double rms = 0;
      for (int k = 0; k < frames * 2; k++) { long v = labs((long)pcm[k]); if (v > peak) peak = v; rms += (double)pcm[k] * pcm[k]; }
      printf("%s: %d s, CPU %.2f s (%.1f%%), szczyt %ld, RMS %.0f\n", what, sec, el, el * 100 / sec, peak, sqrt(rms / (frames * 2.0)));
      FILE *f = fopen(argv[i + 3], "wb");
      unsigned hdr[11] = {0x46464952, 36 + frames * 4, 0x45564157, 0x20746d66, 16, 0x00020001, AUDIO_RATE, AUDIO_RATE * 4, 0x00100004, 0x61746164, frames * 4};
      fwrite(hdr, 4, 11, f); fwrite(pcm, 4, frames, f); fclose(f);
      exit(0);
    }
  static int16_t audio[AUDIO_RATE / 60 * 2 + 16];
  /* pomiary (skrypt: „bench NAZWA KLATEK”): KX_BENCH=cpu — bez kosztu karty graficznej, KX_BENCH=gpu — każdy etap rysowania osobno */
  const char *bench = getenv("KX_BENCH");
  int cpuOnly = bench && g_render && !strcmp(bench, "cpu");
  if (cpuOnly) gl_null_draws(); else if (g_render && KX_ENV("KX_GLCHECK")) gl_check_draws();
  /* KX_WAV=plik: zapisuje cały miks dźwięku z przebiegu testu */
  const char *wavPath = KX_ENV("KX_WAV"); FILE *wav = wavPath ? fopen(wavPath, "wb") : NULL; unsigned wavN = 0, wavH[11] = {0x46464952, 0, 0x45564157, 0x20746d66, 16, 0x00020001, AUDIO_RATE, AUDIO_RATE * 4, 0x00100004, 0x61746164, 0};
  if (wav) fwrite(wavH, 4, 11, wav);
  for (long f = 0; f < maxFrames && !g_quit; f++) {
    g_mouse_dx = g_mouse_dy = 0;
    kx_prof_begin(KXP_UPDATE);
    kx_game_frame();
    kx_prof_end(KXP_UPDATE);
    if ((kx_prof_benching() || KX_ENV("KX_DRAWALL")) && g_render && !g_quit) { /* KX_DRAWALL=1: rysuj każdą klatkę (wykrywacze błędów animacji i rysowania) */ kx_prof_begin(KXP_DRAW); kx_game_draw(); if (!cpuOnly && glFinish) glFinish(); kx_prof_end(KXP_DRAW); }
    film_frame();
    if (f == shotAt && g_render && shotPath) { kx_game_draw(); r_screenshot(shotPath); g_quit = 1; }
    kx_prof_begin(KXP_MAX - 1);
    audio_render(audio, AUDIO_RATE / 60); film_audio(audio, AUDIO_RATE / 60); if (wav) wavN += (unsigned)fwrite(audio, 4, AUDIO_RATE / 60, wav);
    kx_prof_end(KXP_MAX - 1);
    kx_prof_frame();
  }
  kx_film(NULL, 0);
  if (wav) { wavH[1] = 36 + wavN * 4; wavH[10] = wavN * 4; rewind(wav); fwrite(wavH, 4, 11, wav); fclose(wav); }
  return 0;
}
