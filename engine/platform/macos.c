/* KroniX Engine — Platforma macOS (Apple Silicon i Intel): okno Cocoa z kontekstem OpenGL core, klawiatura, mysz,
 * pad (GameController), dźwięk (AudioQueue). Logika w stałym kroku 60 Hz, rysowanie raz na klatkę ekranu.
 *
 * Całość w czystym C: biblioteki systemowe są ładowane przy starcie (dlopen), a Cocoa wołana przez środowisko
 * Objective-C. Dzięki temu grę na Maca buduje się i na Macu (clang), i z Linuksa (zig cc), bez SDK Apple.
 * Zapisy, ustawienia i dziennik: ~/Library/Application Support/KX_APP_NAME. */
#define _DARWIN_C_SOURCE
#include "kx.h"
#include "kx_prof.h"
#include "kx_pak.h"
#include "render.h"
#include "kx_audio.h"
#include "glapi.h"
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef KX_APP_NAME
#define KX_APP_NAME "KroniX"
#endif
#ifndef KX_APP_TITLE
#define KX_APP_TITLE KX_APP_NAME
#endif

/* ---------------------------------------------------------------- Objective-C bez nagłówków */
typedef struct { double x, y; } Pt;
typedef struct { double x, y, w, h; } Rc;
#if defined(__aarch64__)
typedef _Bool OBool;
#else
typedef signed char OBool;
#endif
typedef void *Id;
typedef void *Sel;
static void *msgSend, *msgSendStret;
static Id (*getClass)(const char *);
static Sel (*selReg)(const char *);
static Id (*allocClass)(Id, const char *, size_t);
static void (*regClass)(Id);
static OBool (*addMethod)(Id, Sel, void *, const char *);

static Id m0(Id o, const char *s) { return ((Id (*)(Id, Sel))msgSend)(o, selReg(s)); }
static Id mp(Id o, const char *s, Id a) { return ((Id (*)(Id, Sel, Id))msgSend)(o, selReg(s), a); }
static Id ml(Id o, const char *s, long a) { return ((Id (*)(Id, Sel, long))msgSend)(o, selReg(s), a); }
static void mb(Id o, const char *s, int a) { ((void (*)(Id, Sel, OBool))msgSend)(o, selReg(s), (OBool)(a != 0)); }
static long gl_(Id o, const char *s) { return ((long (*)(Id, Sel))msgSend)(o, selReg(s)); }
static int gb(Id o, const char *s) { return ((OBool (*)(Id, Sel))msgSend)(o, selReg(s)) != 0; }
static double gd(Id o, const char *s) { return ((double (*)(Id, Sel))msgSend)(o, selReg(s)); }
static float gf(Id o, const char *s) { return ((float (*)(Id, Sel))msgSend)(o, selReg(s)); }
static Pt gpt(Id o, const char *s) { return ((Pt (*)(Id, Sel))msgSend)(o, selReg(s)); }
static Rc grc(Id o, const char *s) {
#if defined(__aarch64__)
  return ((Rc (*)(Id, Sel))msgSend)(o, selReg(s));
#else
  Rc r; ((void (*)(Rc *, Id, Sel))msgSendStret)(&r, o, selReg(s)); return r; /* x86_64: struktury > 16 B wracają przez wskaźnik */
#endif
}
static int responds(Id o, const char *s) { return o && ((OBool (*)(Id, Sel, Sel))msgSend)(o, selReg("respondsToSelector:"), selReg(s)) != 0; }
static Id cls(const char *n) { return getClass(n); }
static Id str(const char *s) { return ((Id (*)(Id, Sel, const char *))msgSend)(cls("NSString"), selReg("stringWithUTF8String:"), s); }

/* ---------------------------------------------------------------- CoreGraphics, AudioToolbox */
static unsigned (*cgMainDisplay)(void);
static Rc (*cgDisplayBounds)(unsigned);
static int (*cgWarp)(Pt);
static int (*cgAssociate)(int);

typedef struct { double rate; uint32_t fmt, flags, bytesPkt, framesPkt, bytesFrame, channels, bits, res; } AFormat;
typedef struct { const uint32_t cap; void *const data; uint32_t size; void *user; const uint32_t pcap; void *const pd; uint32_t npd; } ABuffer;
typedef void (*ACallback)(void *, void *, ABuffer *);
static int (*aqNew)(const AFormat *, ACallback, void *, void *, void *, uint32_t, void **);
static int (*aqAlloc)(void *, uint32_t, ABuffer **);
static int (*aqEnqueue)(void *, ABuffer *, uint32_t, const void *);
static int (*aqStart)(void *, const void *);
static int (*aqDispose)(void *, unsigned char);

/* ---------------------------------------------------------------- stan */
static Id app, window, view, glctx, modeDefault;
static void *glLib;
static int keys[128], keyHit[128], mouseBtn[3], mouseHit[3], captured, skipDelta, cursorHidden, clientW, clientH;
static unsigned long mods;
static double backScale = 1;
static float padLookX, padLookY, wheelAcc;
static int padBtn[BTN_COUNT];

static void *gl_getproc(const char *name) { return dlsym(glLib, name); }

void kx_film(const char *path, int slow) { (void)path; (void)slow; }
void kx_message(const char *title, const char *text) {
  fprintf(stderr, "[%s] %s\n", title, text);
  if (!app) return;
  Id a = m0(m0(cls("NSAlert"), "alloc"), "init");
  mp(a, "setMessageText:", str(title)); mp(a, "setInformativeText:", str(text)); mp(a, "addButtonWithTitle:", str("OK"));
  if (cursorHidden) { m0(cls("NSCursor"), "unhide"); cursorHidden = 0; }
  m0(a, "runModal"); m0(a, "release");
}
static void fatal(const char *msg) {
  char b[2600];
  snprintf(b, sizeof b, "%s\n\nSzczegóły: %skronix_log.txt", msg, g_data_dir);
  kx_message(KX_APP_TITLE, b);
  exit(1);
}

static int cocoa_load(void) {
  void *obj = dlopen("/usr/lib/libobjc.A.dylib", RTLD_LAZY | RTLD_GLOBAL);
  void *cocoa = dlopen("/System/Library/Frameworks/Cocoa.framework/Cocoa", RTLD_LAZY | RTLD_GLOBAL);
  void *cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY | RTLD_GLOBAL);
  void *at = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_LAZY | RTLD_GLOBAL);
  dlopen("/System/Library/Frameworks/GameController.framework/GameController", RTLD_LAZY | RTLD_GLOBAL);
  glLib = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY | RTLD_GLOBAL);
  if (!obj || !cocoa || !cg || !glLib) { fprintf(stderr, "brak bibliotek systemowych: %s\n", dlerror()); return 0; }
#define SYM(lib, v, n) *(void **)&v = dlsym(lib, n)
  SYM(obj, msgSend, "objc_msgSend"); SYM(obj, msgSendStret, "objc_msgSend_stret"); SYM(obj, getClass, "objc_getClass"); SYM(obj, selReg, "sel_registerName");
  SYM(obj, allocClass, "objc_allocateClassPair"); SYM(obj, regClass, "objc_registerClassPair"); SYM(obj, addMethod, "class_addMethod");
  SYM(cg, cgMainDisplay, "CGMainDisplayID"); SYM(cg, cgDisplayBounds, "CGDisplayBounds"); SYM(cg, cgWarp, "CGWarpMouseCursorPosition"); SYM(cg, cgAssociate, "CGAssociateMouseAndMouseCursorPosition");
  if (at) { SYM(at, aqNew, "AudioQueueNewOutput"); SYM(at, aqAlloc, "AudioQueueAllocateBuffer"); SYM(at, aqEnqueue, "AudioQueueEnqueueBuffer"); SYM(at, aqStart, "AudioQueueStart"); SYM(at, aqDispose, "AudioQueueDispose"); }
  Id *mode = (Id *)dlsym(cocoa, "NSDefaultRunLoopMode");
  if (!mode) mode = (Id *)dlsym(RTLD_DEFAULT, "NSDefaultRunLoopMode");
#undef SYM
  if (!msgSend || !getClass || !selReg || !allocClass || !regClass || !addMethod || !cgWarp || !cgAssociate || !cgDisplayBounds || !cgMainDisplay) return 0;
  modeDefault = mode ? *mode : NULL;
  return 1;
}

/* ---------------------------------------------------------------- okno i kontekst */
static unsigned long on_terminate(Id self, Sel s, Id sender) { (void)self; (void)s; (void)sender; g_quit = 1; return 0; } /* Cmd+Q: gra kończy się sama, porządnie */
static OBool on_close(Id self, Sel s, Id w) { (void)self; (void)s; (void)w; g_quit = 1; return 0; }
static OBool on_yes(Id self, Sel s, Id a) { (void)self; (void)s; (void)a; return 1; }

static Id menu_item(Id menu, const char *title, const char *action, const char *key, unsigned long mask) {
  Id it = ((Id (*)(Id, Sel, Id, Sel, Id))msgSend)(m0(cls("NSMenuItem"), "alloc"), selReg("initWithTitle:action:keyEquivalent:"), str(title), selReg(action), str(key));
  ml(it, "setKeyEquivalentModifierMask:", (long)mask); mp(menu, "addItem:", it); return it;
}
static void window_create(void) {
  Id dc = allocClass(cls("NSObject"), "KxDelegate", 0);
  if (dc) {
    addMethod(dc, selReg("applicationShouldTerminate:"), (void *)on_terminate, "Q@:@");
    addMethod(dc, selReg("windowShouldClose:"), (void *)on_close, "c@:@");
    addMethod(dc, selReg("applicationSupportsSecureRestorableState:"), (void *)on_yes, "c@:@");
    regClass(dc);
  }
  Id del = m0(m0(cls("KxDelegate"), "alloc"), "init");
  mp(app, "setDelegate:", del);
  /* pasek menu: bez niego Cmd+Q i zielony przycisk nie działają jak w zwykłej aplikacji */
  Id bar = m0(m0(cls("NSMenu"), "alloc"), "init"), top = m0(m0(cls("NSMenuItem"), "alloc"), "init"), menu = m0(m0(cls("NSMenu"), "alloc"), "init");
  mp(bar, "addItem:", top); mp(app, "setMainMenu:", bar); mp(top, "setSubmenu:", menu);
  menu_item(menu, "Pełny ekran", "toggleFullScreen:", "f", 1ul << 18 | 1ul << 20);
  menu_item(menu, "Zminimalizuj", "performMiniaturize:", "m", 1ul << 20);
  menu_item(menu, "Ukryj", "hide:", "h", 1ul << 20);
  menu_item(menu, "Zakończ " KX_APP_TITLE, "terminate:", "q", 1ul << 20);
  m0(app, "finishLaunching");

  /* okno ~85% obszaru roboczego, proporcje 16:9 */
  Id screen = m0(cls("NSScreen"), "mainScreen");
  Rc wa = screen ? grc(screen, "visibleFrame") : (Rc){0, 0, 1280, 800};
  double cw = floor(wa.w * 0.88), ch = floor(cw * 9 / 16);
  if (ch > wa.h * 0.88) { ch = floor(wa.h * 0.88); cw = floor(ch * 16 / 9); }
  Rc r = {wa.x + (wa.w - cw) * 0.5, wa.y + (wa.h - ch) * 0.5, cw, ch};
  window = ((Id (*)(Id, Sel, Rc, unsigned long, unsigned long, OBool))msgSend)(m0(cls("NSWindow"), "alloc"), selReg("initWithContentRect:styleMask:backing:defer:"), r, 1 | 2 | 4 | 8, 2, 0);
  if (!window) fatal("Nie udało się utworzyć okna.");
  mb(window, "setReleasedWhenClosed:", 0); mb(window, "setRestorable:", 0);
  mp(window, "setTitle:", str(KX_APP_TITLE)); mp(window, "setDelegate:", del);
  mb(window, "setAcceptsMouseMovedEvents:", 1); ml(window, "setCollectionBehavior:", 1l << 7 /* własny pełny ekran */);
  mp(window, "setBackgroundColor:", m0(cls("NSColor"), "blackColor"));
  Id cs = m0(cls("NSColorSpace"), "sRGBColorSpace"); if (cs) mp(window, "setColorSpace:", cs); /* ekrany P3: bez tego barwy są przesycone */
  ((void (*)(Id, Sel, Pt))msgSend)(window, selReg("setContentMinSize:"), (Pt){640, 360});
  view = m0(window, "contentView");
  mb(view, "setWantsBestResolutionOpenGLSurface:", 1);
}
static void gl_create(void) {
  static const uint32_t A[2][16] = {
    {99, 0x3200 /* rdzeń: najwyższa wersja, 4.1 */, 5 /* podwójny bufor */, 73 /* sprzętowy */, 8, 24, 11, 8, 12, 24, 0},
    {99, 0x3200, 5, 8, 24, 11, 8, 12, 24, 0}};
  Id pf = NULL;
  for (int i = 0; i < 2 && !pf; i++) pf = ((Id (*)(Id, Sel, const uint32_t *))msgSend)(m0(cls("NSOpenGLPixelFormat"), "alloc"), selReg("initWithAttributes:"), A[i]);
  if (pf) glctx = ((Id (*)(Id, Sel, Id, Id))msgSend)(m0(cls("NSOpenGLContext"), "alloc"), selReg("initWithFormat:shareContext:"), pf, NULL);
  if (!glctx) fatal("Nie udało się utworzyć kontekstu OpenGL.");
  mp(glctx, "setView:", view);
  m0(glctx, "makeCurrentContext");
  const char *miss = NULL;
  if (gl_load(gl_getproc, &miss)) { char b[256]; snprintf(b, sizeof b, "Karta graficzna nie obsługuje OpenGL 3.3 (brak funkcji %s).", miss ? miss : "?"); fatal(b); }
  fprintf(stderr, "OpenGL: %s | %s | %s\n", glGetString(0x1F02), glGetString(0x1F01), glGetString(0x8B8C));
}
static void swap_interval(int on) { int v = on ? 1 : 0; ((void (*)(Id, Sel, const int *, long))msgSend)(glctx, selReg("setValues:forParameter:"), &v, 222); }
static int size_poll(void) { /* 1 = zmienił się rozmiar bufora (okno, pełny ekran, przeniesienie na inny monitor) */
  Rc b = grc(view, "bounds"); double s = gd(window, "backingScaleFactor");
  if (s < 0.5) s = 1;
  int w = (int)(b.w * s + 0.5), h = (int)(b.h * s + 0.5);
  if (w < 64 || h < 64 || (w == clientW && h == clientH)) return 0;
  clientW = w; clientH = h; backScale = s;
  /* Retina: interfejs w pełnej ostrości, a świat 3D najwyżej w ~2,6 mln pikseli (tyle, ile ma ekran 2150×1210) */
  g_cfg.maxPix = s > 1.01 ? 2600000 : 0;
  m0(glctx, "update");
  return 1;
}

/* ---------------------------------------------------------------- pad */
static float pad_axis(Id stick, const char *axis) { return gf(m0(stick, axis), "value"); }
static int pad_down(Id pad, const char *btn) { if (!responds(pad, btn)) return 0; Id b = m0(pad, btn); return b && gb(b, "isPressed"); }
static void pad_poll(void) {
  memset(padBtn, 0, sizeof padBtn); padLookX = padLookY = 0;
  Id gc = cls("GCController"); if (!gc) return;
  Id list = m0(gc, "controllers"), p = NULL; long n = list ? gl_(list, "count") : 0;
  for (long i = 0; i < n && !p; i++) p = m0(ml(list, "objectAtIndex:", i), "extendedGamepad");
  if (!p) return;
  Id ls = m0(p, "leftThumbstick"), rs = m0(p, "rightThumbstick"), dp = m0(p, "dpad"); if (!ls || !rs || !dp) return;
  float lx = pad_axis(ls, "xAxis"), ly = pad_axis(ls, "yAxis"), rx = pad_axis(rs, "xAxis"), ry = pad_axis(rs, "yAxis"), dz = 0.36f;
  int dl = pad_down(dp, "left"), dr = pad_down(dp, "right"), b = pad_down(p, "buttonB");
  padBtn[BTN_UP] = pad_down(dp, "up") || ly > dz; padBtn[BTN_DOWN] = pad_down(dp, "down") || ly < -dz;
  padBtn[BTN_LEFT] = dl || lx < -dz; padBtn[BTN_RIGHT] = dr || lx > dz;
  padBtn[BTN_TL] = dl; padBtn[BTN_TR] = dr; padBtn[BTN_SL] = lx < -dz; padBtn[BTN_SR] = lx > dz;
  padBtn[BTN_A] = pad_down(p, "buttonA");
  static int menuB; if (!b) menuB = -1; else if (menuB < 0) menuB = !g_want_mouse_capture; /* B w menu cofa, w grze to skok / hamulec ręczny */
  padBtn[BTN_B] = (b && menuB == 1) || pad_down(p, "buttonMenu"); padBtn[BTN_JUMP] = b && menuB == 0;
  padBtn[BTN_RUN] = pad_down(p, "leftThumbstickButton"); padBtn[BTN_CROUCH] = pad_down(p, "rightThumbstickButton");
  padBtn[BTN_FIRE] = gf(m0(p, "rightTrigger"), "value") > 0.24f; padBtn[BTN_AIM] = gf(m0(p, "leftTrigger"), "value") > 0.24f;
  padBtn[BTN_RELOAD] = pad_down(p, "buttonX"); padBtn[BTN_WNEXT] = pad_down(p, "buttonY"); padBtn[BTN_TAB] = pad_down(p, "buttonOptions");
  padBtn[BTN_N] = pad_down(p, "rightShoulder"); padBtn[BTN_QUICK] = pad_down(p, "leftShoulder");
  padLookX = fabsf(rx) > 0.24f ? rx * 9.0f : 0; padLookY = fabsf(ry) > 0.24f ? -ry * 6.0f : 0;
}

/* ---------------------------------------------------------------- dźwięk */
enum { NBUF = 5, BUFSAMP = 1024 /* ramek stereo */ };
static void *audioQ;
static ABuffer *abuf[NBUF];
static volatile int abufDone[NBUF];
static void audio_done(void *user, void *q, ABuffer *b) { (void)user; (void)q; for (int i = 0; i < NBUF; i++) if (abuf[i] == b) __atomic_store_n(&abufDone[i], 1, __ATOMIC_RELEASE); } /* wątek systemu: tylko znacznik */
static void audio_open(void) {
  if (!aqNew || !aqAlloc || !aqEnqueue || !aqStart) return;
  AFormat f = {AUDIO_RATE, 0x6C70636D /* lpcm */, 4 | 8 /* całkowite ze znakiem, upakowane */, 4, 1, 4, 2, 16, 0};
  int e = aqNew(&f, audio_done, NULL, NULL, NULL, 0, &audioQ);
  for (int i = 0; i < NBUF && !e; i++) { e = aqAlloc(audioQ, BUFSAMP * 4, &abuf[i]); abufDone[i] = 1; }
  if (e) { fprintf(stderr, "dźwięk: AudioQueue zwróciło %d\n", e); audioQ = NULL; }
}
static void audio_pump(void) {
  static int started;
  if (!audioQ) return;
  for (int i = 0; i < NBUF; i++)
    if (__atomic_load_n(&abufDone[i], __ATOMIC_ACQUIRE)) {
      abufDone[i] = 0; audio_render((int16_t *)abuf[i]->data, BUFSAMP); abuf[i]->size = BUFSAMP * 4;
      if (aqEnqueue(audioQ, abuf[i], 0, NULL)) abufDone[i] = 1;
    }
  if (!started) { int e = aqStart(audioQ, NULL); started = 1; if (e) fprintf(stderr, "dźwięk: start zwrócił %d\n", e); }
}

/* ---------------------------------------------------------------- mysz i klawiatura */
static void cursor_hide(int hide) {
  if (hide == cursorHidden) return;
  m0(cls("NSCursor"), hide ? "hide" : "unhide"); cursorHidden = hide;
}
static void update_capture(void) {
  int key = gb(window, "isKeyWindow") && gb(app, "isActive"), want = g_want_mouse_capture && key;
  if (!key && !captured) { memset(keys, 0, sizeof keys); memset(mouseBtn, 0, sizeof mouseBtn); mods = 0; }
  if (want && !captured) {
    Rc f = grc(window, "frame"), b = grc(view, "bounds");
    cgWarp((Pt){f.x + b.w * 0.5, cgDisplayBounds(cgMainDisplay()).h - (f.y + b.h * 0.5)}); /* kursor stoi w środku okna, więc kliknięcia nie trafiają w inne programy */
    cgAssociate(0); captured = 1; skipDelta = 3; g_mouse_dx = g_mouse_dy = 0;
  } else if (!want && captured) { cgAssociate(1); captured = 0; }
  Pt p = gpt(window, "mouseLocationOutsideOfEventStream"); Rc b = grc(view, "bounds");
  int in = p.x >= 0 && p.y >= 0 && p.x < b.w && p.y < b.h;
  if (captured) g_mouse_x = g_mouse_y = -1;
  else if (g_uiScale > 0) {
    g_mouse_x = (int)((p.x * backScale - g_uiOffX) / g_uiScale); g_mouse_y = (int)(((b.h - p.y) * backScale - g_uiOffY) / g_uiScale);
    if (!in || g_mouse_x < 0 || g_mouse_y < 0 || g_mouse_x >= UI_W || g_mouse_y >= UI_H) g_mouse_x = g_mouse_y = -1;
  }
  cursor_hide(key && (captured || in)); /* gra rysuje własny kursor */
  long held = gl_(cls("NSEvent"), "pressedMouseButtons"); /* puszczenie zjedzone przez przeciąganie okna */
  for (int i = 0; i < 3; i++) if (!(held >> i & 1)) mouseBtn[i] = 0;
}
static int in_view(Id e) { Pt p = gpt(e, "locationInWindow"); Rc b = grc(view, "bounds"); return p.x >= 2 && p.y >= 2 && p.x < b.w - 2 && p.y < b.h; }
static void toggle_fullscreen(void) { mp(window, "toggleFullScreen:", NULL); }
static void pump_events(void) {
  for (;;) {
    Id e = ((Id (*)(Id, Sel, unsigned long, Id, Id, OBool))msgSend)(app, selReg("nextEventMatchingMask:untilDate:inMode:dequeue:"), ~0ul, NULL, modeDefault, 1);
    if (!e) break;
    long t = gl_(e, "type"); int pass = 1;
    switch (t) {
      case 1: case 3: case 25: { int b = t == 1 ? 0 : t == 3 ? 1 : 2; if (captured || in_view(e)) mouseBtn[b] = mouseHit[b] = 1; pass = !captured; break; }
      case 2: case 4: case 26: mouseBtn[t == 2 ? 0 : t == 4 ? 1 : 2] = 0; pass = !captured; break;
      case 5: case 6: case 7: case 27: if (captured) { pass = 0; if (skipDelta > 0) skipDelta--; else { g_mouse_dx += (float)gd(e, "deltaX"); g_mouse_dy += (float)gd(e, "deltaY"); } } break;
      case 22: { /* kółko: jeden ząbek na zdarzenie; gładzik: droga palców */
        double dy = gd(e, "scrollingDeltaY");
        if (!gb(e, "hasPreciseScrollingDeltas")) { if (dy != 0) g_wheel_raw += dy > 0 ? 1 : -1; break; }
        wheelAcc += (float)dy / 28;
        while (wheelAcc >= 1) { g_wheel_raw++; wheelAcc -= 1; }
        while (wheelAcc <= -1) { g_wheel_raw--; wheelAcc += 1; }
        break; }
      case 10: { /* klawisz: do okna idą tylko skróty z Cmd, inaczej system pika */
        unsigned k = (unsigned short)gl_(e, "keyCode"); mods = (unsigned long)gl_(e, "modifierFlags"); int rep = gb(e, "isARepeat");
        if (mods & 1ul << 20) break;
        pass = 0; if (rep || k > 127) break;
        if (k == 99) g_prof_show ^= 1; else if (k == 103) toggle_fullscreen(); else keys[k] = keyHit[k] = 1;
        break; }
      case 11: { unsigned k = (unsigned short)gl_(e, "keyCode"); if (k < 128) keys[k] = 0; pass = 0; break; }
      case 12: mods = (unsigned long)gl_(e, "modifierFlags"); if (mods & 1ul << 20) memset(keys, 0, sizeof keys); break; /* przy Cmd system nie zgłasza puszczenia klawiszy */
    }
    if (pass) mp(app, "sendEvent:", e);
  }
  m0(app, "updateWindows");
}
static void map_input(void) {
  pad_poll();
#define K(c) (keys[c] || keyHit[c])
#define M(i) (mouseBtn[i] || mouseHit[i])
  g_btn_raw[BTN_UP] = K(126) || K(13) || padBtn[BTN_UP];
  g_btn_raw[BTN_DOWN] = K(125) || K(1) || padBtn[BTN_DOWN];
  g_btn_raw[BTN_LEFT] = K(123) || K(0) || padBtn[BTN_LEFT];
  g_btn_raw[BTN_RIGHT] = K(124) || K(2) || padBtn[BTN_RIGHT];
  g_btn_raw[BTN_SL] = K(0) || padBtn[BTN_SL];
  g_btn_raw[BTN_SR] = K(2) || padBtn[BTN_SR];
  g_btn_raw[BTN_TL] = K(123) || padBtn[BTN_TL];
  g_btn_raw[BTN_TR] = K(124) || padBtn[BTN_TR];
  g_btn_raw[BTN_A] = K(36) || K(76) || K(14) || padBtn[BTN_A];
  g_btn_raw[BTN_JUMP] = K(49) || padBtn[BTN_JUMP];
  static int rmbMenu = -1; /* prawy przycisk: w grze celowanie/garda, w menu „wstecz”; decyduje chwila wciśnięcia */
  if (!M(1)) rmbMenu = -1; else if (rmbMenu < 0) rmbMenu = !captured;
  g_btn_raw[BTN_AIM] = (M(1) && rmbMenu == 0) || (captured && (mods & 1ul << 19)) || padBtn[BTN_AIM]; /* Option celuje jak prawy przycisk: wygodniej na gładziku */
  g_btn_raw[BTN_B] = K(53) || K(51) || padBtn[BTN_B] || (M(1) && rmbMenu == 1);
  g_btn_raw[BTN_RUN] = (mods & 1ul << 17) != 0 || padBtn[BTN_RUN];
  g_btn_raw[BTN_FIRE] = M(0) || padBtn[BTN_FIRE];
  g_btn_raw[BTN_CROUCH] = (mods & 1ul << 18) != 0 || K(8) || padBtn[BTN_CROUCH];
  g_btn_raw[BTN_RELOAD] = K(15) || padBtn[BTN_RELOAD];
  g_btn_raw[BTN_TAB] = K(48) || padBtn[BTN_TAB];
  g_btn_raw[BTN_W1] = K(18); g_btn_raw[BTN_W2] = K(19); g_btn_raw[BTN_W3] = K(20); g_btn_raw[BTN_W4] = K(21);
  g_btn_raw[BTN_WNEXT] = K(12) || padBtn[BTN_WNEXT];
  g_btn_raw[BTN_N] = K(45) || padBtn[BTN_N];
  g_btn_raw[BTN_QUICK] = K(4) || padBtn[BTN_QUICK];
  g_btn_raw[BTN_MAP] = K(46);
  g_btn_raw[BTN_BOOK] = K(40);
  g_mouse_dx += padLookX; g_mouse_dy += padLookY;
  memset(keyHit, 0, sizeof keyHit); memset(mouseHit, 0, sizeof mouseHit); /* stuknięcie krótsze od kroku logiki też się liczy */
#undef K
#undef M
}

/* ---------------------------------------------------------------- start */
extern int _NSGetExecutablePath(char *buf, uint32_t *size);
static void paths_init(void) {
  const char *home = getenv("HOME");
  snprintf(g_data_dir, sizeof g_data_dir, "%s/Library/Application Support/" KX_APP_NAME "/", home ? home : ".");
  mkdir(g_data_dir, 0755);
  if (!isatty(2)) { char p[700]; snprintf(p, sizeof p, "%skronix_log.txt", g_data_dir); if (!freopen(p, "w", stderr)) return; setvbuf(stderr, NULL, _IOLBF, 0); }
}
static int pak_init(void) {
  char exe[900], p[1000]; uint32_t n = sizeof exe;
  if (_NSGetExecutablePath(exe, &n)) return 0;
  char *sl = strrchr(exe, '/'); if (sl) *sl = 0;
  static const char *const W[3] = {"%s/../Resources/assets.pak", "%s/assets.pak", "%s/build/assets.pak"};
  for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, W[i], exe); if (kx_pak_open(p)) return 1; }
  return 0;
}

int main(int argc, char **argv) {
  paths_init();
  fprintf(stderr, KX_APP_TITLE " | KroniX Engine " KX_VERSION "\n");
  if (!cocoa_load()) return 1;
  Id pool = m0(cls("NSAutoreleasePool"), "new");
  app = m0(cls("NSApplication"), "sharedApplication");
  ml(app, "setActivationPolicy:", 0);
  if (!pak_init()) fatal("Brakuje pliku assets.pak (tekstury i modele). Pobierz grę jeszcze raz.");
  window_create();
  gl_create();
  mp(window, "makeKeyAndOrderFront:", NULL); mb(app, "activateIgnoringOtherApps:", 1);
  pump_events(); size_poll();
  g_winW = clientW; g_winH = clientH;
  for (int i = 0; i < 2; i++) { /* ekran ładowania */
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, clientW, clientH); glClearColor(0.02f, 0.018f, 0.015f, 1); glClear(GL_COLOR_BUFFER_BIT); m0(glctx, "flushBuffer"); pump_events();
  }
  g_render = 1;
  kx_game_init(argc, argv);
  if (g_glError[0]) { char b[1400]; snprintf(b, sizeof b, "Błąd shaderów karty graficznej:\n\n%s", g_glError); fatal(b); }
  if (getenv("KX_GLCHECK")) gl_check_draws();
  { GLenum e = glGetError(); if (e) fprintf(stderr, "OpenGL: błąd 0x%x po wczytaniu\n", e); }
  swap_interval(g_cfg.vsync);
  audio_open();
  Id pi = m0(cls("NSProcessInfo"), "processInfo"); /* bez usypiania aplikacji w trakcie gry */
  if (responds(pi, "beginActivityWithOptions:reason:")) m0(((Id (*)(Id, Sel, unsigned long, Id))msgSend)(pi, selReg("beginActivityWithOptions:reason:"), 0xFF00FFFFFFul, str("gra")), "retain");

  const double step = 1.0 / 60.0;
  double last = kx_time_now(), acc = step; long frame = 0;
  while (!g_quit) {
    Id fp = m0(cls("NSAutoreleasePool"), "new");
    pump_events(); update_capture();
    if (gb(window, "isMiniaturized")) { usleep(30000); last = kx_time_now(); audio_pump(); m0(fp, "drain"); continue; }
    if (size_poll()) r_resize(clientW, clientH);
    double now = kx_time_now();
    acc += now - last; last = now;
    if (acc > step * 6) acc = step * 6; /* po zacięciu nie nadrabiaj w nieskończoność */
    kx_prof_begin(KXP_UPDATE);
    while (acc >= step) {
      map_input();
      kx_game_frame();
      acc -= step;
      if (g_fullscreen_toggle) { g_fullscreen_toggle = 0; toggle_fullscreen(); }
    }
    kx_prof_end(KXP_UPDATE);
    audio_pump();
    if (captured) kx_game_look(); /* obrót myszą w każdej klatce ekranu — bez szarpania */
    g_alpha = (float)(acc / step);
    kx_prof_begin(KXP_DRAW);
    kx_game_draw();
    kx_prof_end(KXP_DRAW);
    m0(glctx, "flushBuffer");
    kx_prof_frame();
    if (++frame == 30 || frame == 600) { GLenum e = glGetError(); int d, t, s; r_stats(&d, &t, &s); fprintf(stderr, "klatka %ld: %.0f FPS, obraz %dx%d, świat %d%%, błąd GL 0x%x\n", frame, kx_prof_fps(), clientW, clientH, s, e); }
    double spent = kx_time_now() - now; /* okno zasłonięte: system nie czeka na odświeżenie, więc sami nie palimy procesora */
    if (spent < (g_cfg.vsync ? 1.0 / 250 : 1.0 / 144)) usleep((unsigned)((1.0 / 144 - spent) * 1e6));
    audio_pump();
    m0(fp, "drain");
  }
  if (captured) cgAssociate(1);
  cursor_hide(0);
  if (audioQ && aqDispose) aqDispose(audioQ, 1);
  m0(cls("NSOpenGLContext"), "clearCurrentContext");
  m0(pool, "drain");
  return 0;
}
