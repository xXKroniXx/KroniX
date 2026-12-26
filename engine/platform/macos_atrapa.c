/* KroniX Engine — atrapa macOS do sprawdzania platform/macos.c na Linuksie (x86_64, OSMesa zamiast karty graficznej).
 * Udaje środowisko Objective-C, okno, zdarzenia, pad i AudioQueue; każde wywołanie trafia do funkcji o prawdziwej
 * sygnaturze, więc wychodzą złe typy argumentów, nieznane selektory i błędy w pętli gry.
 * Budowanie: sh build.sh atrapa. Uruchomienie: KX_ATRAPA=scenariusz.txt build/kronix_mac_atrapa
 * Scenariusz: „KLATKA polecenie”: key KOD, up KOD, mods HEX, move DX DY, at X Y (punkty), lmb 1|0, rmb 1|0, wheel DY,
 * pad 1|0, size W H, active 1|0, shot PLIK, close. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "render.h"

typedef struct { double x, y; } Pt;
typedef struct { double x, y, w, h; } Rc;
typedef struct { const char *what; long type, code, mods; double a, b; } Ob;
typedef struct { const uint32_t cap; void *const data; uint32_t size; } ABuffer;
extern void *OSMesaGetProcAddress(const char *);
extern void *OSMesaCreateContextAttribs(const int *, void *);
extern unsigned char OSMesaMakeCurrent(void *, void *, unsigned, int, int);

static Ob obj = {"obiekt", 0, 0, 0, 0, 0};
static long frame, mods, btns; static int active = 1, padOn; static double scale = 1; static Rc win = {60, 40, 1126, 633}; static Pt cur = {300, 200};
static Ob q[256]; static int qa, qb;
static void push(long type, long code, double a, double b) { q[qb++ & 255] = (Ob){"zdarzenie", type, code, mods, a, b}; }

/* ---- funkcje pod selektorami */
static void *f_obj(void *o, void *s) { (void)s; return o && o != &obj ? o : &obj; }
static void *f_str(void *o, void *s, const char *t) { (void)o; (void)s; (void)t; return &obj; }
static long f_one(void *o, void *s) { (void)o; (void)s; return 1; }
static long f_zero(void *o, void *s) { (void)o; (void)s; return 0; }
static signed char f_active(void *o, void *s) { (void)o; (void)s; return (signed char)active; }
static double f_scale(void *o, void *s) { (void)o; (void)s; return scale; }
static void f_visible(Rc *r, void *o, void *s) { (void)o; (void)s; *r = (Rc){0, 25, 1280, 720}; }
static void f_frame(Rc *r, void *o, void *s) { (void)o; (void)s; *r = win; r->h += 28; }
static void f_bounds(Rc *r, void *o, void *s) { (void)o; (void)s; *r = (Rc){0, 0, win.w, win.h}; }
static void *f_window(void *o, void *s, Rc r, unsigned long st, unsigned long back, signed char def) { (void)o; (void)s; if (st != 15 || back != 2 || def) fprintf(stderr, "atrapa: złe argumenty okna\n"); fprintf(stderr, "atrapa: okno %.0fx%.0f w (%.0f, %.0f)\n", r.w, r.h, r.x, r.y); win = r; return &obj; }
static void f_minsize(void *o, void *s, Pt p) { (void)o; (void)s; if (p.x != 640 || p.y != 360) fprintf(stderr, "atrapa: zły najmniejszy rozmiar\n"); }
static void *f_pixfmt(void *o, void *s, const uint32_t *a) { (void)o; (void)s; int n = 0; while (a[n]) n++; fprintf(stderr, "atrapa: format pikseli, %d liczb, profil 0x%x\n", n, a[1]); return &obj; }
static void f_current(void *o, void *s) {
  (void)o; (void)s; int at[] = {0x22, 0x1908, 0x30, 24, 0x33, 0x34, 0x36, 3, 0x37, 3, 0}; static void *c, *b;
  if (!c) { c = OSMesaCreateContextAttribs(at, NULL); b = malloc(4096 * 2304 * 4); }
  if (!OSMesaMakeCurrent(c, b, 0x1401, (int)(win.w * scale), (int)(win.h * scale))) fprintf(stderr, "atrapa: OSMesa odmawia\n");
}
static void *f_event(void *o, void *s, unsigned long mask, void *date, void *mode, signed char deq) { (void)o; (void)s; (void)mode; if (mask != ~0ul || date || !deq) fprintf(stderr, "atrapa: złe argumenty zdarzenia\n"); return qa < qb ? &q[qa++ & 255] : NULL; }
static long f_type(void *o, void *s) { (void)s; return ((Ob *)o)->type; }
static long f_code(void *o, void *s) { (void)s; return ((Ob *)o)->code | 0x7f0000; } /* śmieci w górnych bitach, jak w prawdziwym rejestrze */
static long f_mods(void *o, void *s) { (void)s; return ((Ob *)o)->mods; }
static double f_a(void *o, void *s) { (void)s; return ((Ob *)o)->a; }
static double f_b(void *o, void *s) { (void)s; return ((Ob *)o)->b; }
static Pt f_loc(void *o, void *s) { (void)o; (void)s; return cur; }
static long f_btns(void *o, void *s) { (void)o; (void)s; return btns; }
static float f_value(void *o, void *s) { (void)o; (void)s; return 0; }
static void f_values(void *o, void *s, const int *v, long p) { (void)o; (void)s; fprintf(stderr, "atrapa: parametr GL %ld = %d\n", p, *v); }
static signed char f_responds(void *o, void *s, void *sel) { (void)o; (void)s; (void)sel; return 1; }
static void *f_item(void *o, void *s, void *title, void *act, void *key) { (void)o; (void)s; if (!title || !act || !key) fprintf(stderr, "atrapa: zła pozycja menu\n"); return &obj; }
static void *f_act(void *o, void *s, unsigned long opt, void *why) { (void)o; (void)s; (void)why; fprintf(stderr, "atrapa: czuwanie 0x%lx\n", opt); return &obj; }
static long f_padn(void *o, void *s) { (void)o; (void)s; return padOn; }
static signed char (*closeFn)(void *, void *, void *);

/* ---- dźwięk */
typedef void (*ACb)(void *, void *, ABuffer *);
static ACb acb; static ABuffer *wait_[16]; static int nwait; static long filled; static FILE *pcm;
static int a_new(const void *f, ACb cb, void *u, void *l, void *m, uint32_t fl, void **out) { (void)u; (void)l; (void)m; (void)fl; acb = cb; *out = &obj; fprintf(stderr, "atrapa: dźwięk %.0f Hz\n", *(const double *)f); if (getenv("KX_ATRAPA_PCM")) pcm = fopen(getenv("KX_ATRAPA_PCM"), "wb"); return 0; }
static int a_alloc(void *aq, uint32_t n, ABuffer **b) { (void)aq; ABuffer t = {n, malloc(n), 0}; *b = calloc(1, 64); memcpy(*b, &t, sizeof t); return 0; }
static int a_enq(void *aq, ABuffer *b, uint32_t n, const void *p) { (void)aq; (void)n; (void)p; if (b->size != b->cap) fprintf(stderr, "atrapa: niepełny bufor dźwięku\n"); wait_[nwait++] = b; filled++; if (pcm) fwrite(b->data, 1, b->size, pcm); return 0; }
static int a_ok(void *aq, const void *x) { (void)aq; (void)x; return 0; }
static int a_disp(void *aq, unsigned char x) { (void)aq; (void)x; fprintf(stderr, "atrapa: %ld buforów dźwięku\n", filled); return 0; }

static void flush_frame(void *o, void *s) { /* koniec klatki: tu działa scenariusz */
  (void)o; (void)s; static FILE *f; static long at = -1; static char cmd[300]; static int init;
  if (!init) { init = 1; const char *p = getenv("KX_ATRAPA"); f = p ? fopen(p, "r") : NULL; if (!f || fscanf(f, "%ld %299[^\n]", &at, cmd) != 2) at = -1; }
  if (nwait && frame % 2 == 0) { ABuffer *b = wait_[0]; memmove(wait_, wait_ + 1, sizeof *wait_ * (size_t)--nwait); acb(NULL, NULL, b); }
  frame++;
  while (at >= 0 && at <= frame) {
    char w[32] = "", r[260] = ""; double a = 0, b = 0; sscanf(cmd, "%31s %259[^\n]", w, r); sscanf(r, "%lf %lf", &a, &b);
    if (!strcmp(w, "key")) push(10, (long)a, 0, 0); else if (!strcmp(w, "up")) push(11, (long)a, 0, 0);
    else if (!strcmp(w, "mods")) { mods = strtol(r, NULL, 16); push(12, 0, 0, 0); }
    else if (!strcmp(w, "move")) push(5, 0, a, b); else if (!strcmp(w, "at")) cur = (Pt){a, b};
    else if (!strcmp(w, "lmb")) { btns = a ? btns | 1 : btns & ~1; push(a ? 1 : 2, 0, 0, 0); }
    else if (!strcmp(w, "rmb")) { btns = a ? btns | 2 : btns & ~2; push(a ? 3 : 4, 0, 0, 0); }
    else if (!strcmp(w, "wheel")) push(22, 0, 0, a); else if (!strcmp(w, "pad")) padOn = (int)a;
    else if (!strcmp(w, "size")) { win.w = a; win.h = b; f_current(NULL, NULL); } else if (!strcmp(w, "active")) active = (int)a;
    else if (!strcmp(w, "shot")) { r_screenshot(r); fprintf(stderr, "atrapa: klatka %ld, zrzut %s\n", frame, r); }
    else if (!strcmp(w, "close")) { if (closeFn) closeFn(&obj, NULL, NULL); else exit(2); }
    if (fscanf(f, "%ld %299[^\n]", &at, cmd) != 2) at = -1;
  }
}
static const struct { const char *n; void *f; } SELS[] = {
  {"stringWithUTF8String:", f_str}, {"visibleFrame", f_visible}, {"frame", f_frame}, {"bounds", f_bounds}, {"backingScaleFactor", f_scale},
  {"initWithContentRect:styleMask:backing:defer:", f_window}, {"setContentMinSize:", f_minsize}, {"initWithAttributes:", f_pixfmt}, {"makeCurrentContext", f_current},
  {"nextEventMatchingMask:untilDate:inMode:dequeue:", f_event}, {"type", f_type}, {"keyCode", f_code}, {"modifierFlags", f_mods}, {"isARepeat", f_zero}, {"hasPreciseScrollingDeltas", f_zero},
  {"deltaX", f_a}, {"deltaY", f_b}, {"scrollingDeltaY", f_b}, {"locationInWindow", f_loc}, {"mouseLocationOutsideOfEventStream", f_loc}, {"pressedMouseButtons", f_btns},
  {"isKeyWindow", f_active}, {"isActive", f_active}, {"isMiniaturized", f_zero}, {"flushBuffer", flush_frame}, {"setValues:forParameter:", f_values}, {"respondsToSelector:", f_responds},
  {"initWithTitle:action:keyEquivalent:", f_item}, {"beginActivityWithOptions:reason:", f_act}, {"count", f_padn}, {"isPressed", f_zero}, {"value", f_value}, {"runModal", f_one},
  {"alloc", f_obj}, {"init", f_obj}, {"new", f_obj}, {"release", f_obj}, {"retain", f_obj}, {"drain", f_obj}, {"sharedApplication", f_obj}, {"mainScreen", f_obj}, {"contentView", f_obj}, {"blackColor", f_obj}, {"sRGBColorSpace", f_obj},
  {"processInfo", f_obj}, {"hide", f_obj}, {"unhide", f_obj}, {"finishLaunching", f_obj}, {"update", f_obj}, {"updateWindows", f_obj}, {"clearCurrentContext", f_obj}, {"initWithFormat:shareContext:", f_obj},
  {"addItem:", f_obj}, {"setMainMenu:", f_obj}, {"setSubmenu:", f_obj}, {"setKeyEquivalentModifierMask:", f_obj}, {"setActivationPolicy:", f_obj}, {"activateIgnoringOtherApps:", f_obj}, {"makeKeyAndOrderFront:", f_obj}, {"setDelegate:", f_obj},
  {"setTitle:", f_obj}, {"setView:", f_obj}, {"setReleasedWhenClosed:", f_obj}, {"setRestorable:", f_obj}, {"setAcceptsMouseMovedEvents:", f_obj}, {"setCollectionBehavior:", f_obj}, {"setBackgroundColor:", f_obj}, {"setColorSpace:", f_obj},
  {"setWantsBestResolutionOpenGLSurface:", f_obj}, {"sendEvent:", f_obj}, {"toggleFullScreen:", f_obj}, {"setMessageText:", f_obj}, {"setInformativeText:", f_obj}, {"addButtonWithTitle:", f_obj},
  {"controllers", f_obj}, {"objectAtIndex:", f_obj}, {"extendedGamepad", f_obj}, {"leftThumbstick", f_obj}, {"rightThumbstick", f_obj}, {"dpad", f_obj}, {"xAxis", f_obj}, {"yAxis", f_obj}, {"left", f_obj}, {"right", f_obj}, {"up", f_obj}, {"down", f_obj},
  {"buttonA", f_obj}, {"buttonB", f_obj}, {"buttonX", f_obj}, {"buttonY", f_obj}, {"buttonMenu", f_obj}, {"buttonOptions", f_obj}, {"leftShoulder", f_obj}, {"rightShoulder", f_obj}, {"leftTrigger", f_obj}, {"rightTrigger", f_obj},
  {"leftThumbstickButton", f_obj}, {"rightThumbstickButton", f_obj}};

__attribute__((used)) void *atrapa_find(const char *sel) {
  for (size_t i = 0; i < sizeof SELS / sizeof *SELS; i++) if (!strcmp(SELS[i].n, sel)) return SELS[i].f;
  fprintf(stderr, "atrapa: nieznany selektor %s\n", sel); exit(3);
}
/* objc_msgSend: zachowaj rejestry z argumentami, znajdź funkcję, skocz do niej */
#define TRAMP(name, selreg) __asm__(".text\n.globl " name "\n" name ":\n push %rdi\n push %rsi\n push %rdx\n push %rcx\n push %r8\n push %r9\n sub $136,%rsp\n" \
  " movups %xmm0,(%rsp)\n movups %xmm1,16(%rsp)\n movups %xmm2,32(%rsp)\n movups %xmm3,48(%rsp)\n mov " selreg ",%rdi\n call atrapa_find\n mov %rax,%r11\n" \
  " movups (%rsp),%xmm0\n movups 16(%rsp),%xmm1\n movups 32(%rsp),%xmm2\n movups 48(%rsp),%xmm3\n add $136,%rsp\n pop %r9\n pop %r8\n pop %rcx\n pop %rdx\n pop %rsi\n pop %rdi\n jmp *%r11\n")
TRAMP("atrapa_send", "%rsi");
TRAMP("atrapa_send_stret", "%rdx");
extern void atrapa_send(void), atrapa_send_stret(void);

static void *c_get(const char *n) { (void)n; return &obj; }
static void *c_sel(const char *n) { return (void *)n; }
static void *c_alloc(void *sup, const char *n, size_t x) { (void)sup; (void)n; (void)x; return &obj; }
static void c_reg(void *c) { (void)c; }
static signed char c_add(void *c, void *sel, void *imp, const char *ty) { (void)c; (void)ty; if (!strcmp(sel, "windowShouldClose:")) *(void **)&closeFn = imp; return 1; }
static unsigned g_main(void) { return 1; }
static Rc g_bounds(unsigned d) { (void)d; return (Rc){0, 0, 1280, 800}; }
static int g_warp(Pt p) { fprintf(stderr, "atrapa: kursor do (%.0f, %.0f)\n", p.x, p.y); return 0; }
static int g_assoc(int on) { fprintf(stderr, "atrapa: mysz %s\n", on ? "wolna" : "przechwycona"); return 0; }
static void *modeStr = &obj;
void *atrapa_dlopen(const char *n, int fl) { (void)n; (void)fl; return &obj; }
void *atrapa_dlsym(void *lib, const char *n) {
  (void)lib;
  static const struct { const char *n; void *f; } T[] = {{"objc_msgSend", atrapa_send}, {"objc_msgSend_stret", atrapa_send_stret}, {"objc_getClass", c_get}, {"sel_registerName", c_sel}, {"objc_allocateClassPair", c_alloc},
    {"objc_registerClassPair", c_reg}, {"class_addMethod", c_add}, {"CGMainDisplayID", g_main}, {"CGDisplayBounds", g_bounds}, {"CGWarpMouseCursorPosition", g_warp}, {"CGAssociateMouseAndMouseCursorPosition", g_assoc},
    {"AudioQueueNewOutput", a_new}, {"AudioQueueAllocateBuffer", a_alloc}, {"AudioQueueEnqueueBuffer", a_enq}, {"AudioQueueStart", a_ok}, {"AudioQueueDispose", a_disp}, {"NSDefaultRunLoopMode", &modeStr}};
  for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i].n, n)) return T[i].f;
  if (!strncmp(n, "gl", 2)) return OSMesaGetProcAddress(n);
  fprintf(stderr, "atrapa: brak symbolu %s\n", n); return NULL;
}
char *atrapa_dlerror(void) { return "atrapa"; }
int _NSGetExecutablePath(char *b, uint32_t *n) { snprintf(b, *n, "/tmp/gra"); return 0; }
__attribute__((constructor)) static void start(void) { if (getenv("KX_ATRAPA_SCALE")) scale = atof(getenv("KX_ATRAPA_SCALE")); }
