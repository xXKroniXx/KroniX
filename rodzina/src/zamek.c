/* Minigra z zamkiem: zapadki chodzą na sprężynach, blokuje się je po kolei w chwili, gdy złota kreska mija linię obrotu.
 * Ten sam zamek służy przy autach (auta_akcje.c) i przy drzwiach budynków (domy.c). */
#include "engine.h"
#include "kx_ui.h"

void lock_begin(LockGame *g, int pins, int tools, const char *title) {
  static int hint;
  memset(g, 0, sizeof *g);
  g->pins = CLAMP(pins, 2, 5); g->title = title;
  g->sp = (2.5f + 0.4f * g->pins) * (tools ? 0.72f : 1); /* porządne wytrychy: zapadki ustępują wolniej i pewniej */
  for (int k = 0; k < 5; k++) g->ph[k] = (rand() % 1000) / 1000.0f * 6;
  if (!hint++) ui_toast("Ustaw zapadki w linii: wciśnij E, gdy złota kreska mija środek");
}
static float lock_y(const LockGame *g, int k) { return sinf(g->t * g->sp * (1 + 0.14f * k) + g->ph[k]); }
int lock_step(LockGame *g, float dt) {
  g->t += dt;
  if (g->err > 0) g->err -= dt;
  if (g->okT > 0) return (g->okT += dt) > 0.45f ? LOCK_OPEN : LOCK_WAIT;
  if (in.pressed[BTN_B]) return LOCK_QUIT;
  if (!(in.pressed[BTN_A] || in.pressed[BTN_FIRE] || in.pressed[BTN_JUMP])) return LOCK_WAIT;
  if (fabsf(lock_y(g, g->set)) < 0.30f) { sfx_play(SFX_LOCK); if (++g->set >= g->pins) { g->okT = 0.01f; sfx_play(SFX_LOCKOK); } return LOCK_WAIT; }
  g->err = 0.4f; sfx_play(SFX_TICK); if (g->set > 0) g->set--;
  return LOCK_SLIP;
}
void lock_hud(const LockGame *g, const char *hints) { /* przekrój zamka: sprężyny, kołki i linia obrotu */
  float w = 74 + g->pins * 74, h = 186, x = UI_W / 2 - w / 2, y = UI_H - h - 70, sh = y + 92, e = kxu_out(g->t / 0.3f), sk = g->err > 0 ? sinf(g->err * 60) * 5 * g->err : 0;
  y += 30 * (1 - e); sh += 30 * (1 - e); x += sk;
  d2_shadow(x, y, w, h, 14, 26, kxu_a(0xC0000000, e));
  d2_rrect_grad(x, y, w, h, 14, kxu_a(0xFFC79C4C, e), kxu_a(0xFF7A5822, e)); d2_rrect_line(x + 3, y + 3, w - 6, h - 6, 12, 1.5f, kxu_a(0x60FFF0C0, e));
  d2_rrect_grad(x + 18, y + 12, w - 36, h - 24, 8, kxu_a(0xFF2A1D10, e), kxu_a(0xFF120C07, e));
  float t = CLAMP(g->okT / 0.35f, 0, 1), turn = t * t * (3 - 2 * t);
  for (int k = 0; k < g->pins; k++) {
    float cx = x + 74 + k * 74, off = k < g->set ? 0 : lock_y(g, k) * 40; int cur = k == g->set && g->okT <= 0;
    float ty = y + 18, jy = sh + off;
    d2_rrect(cx - 15, ty, 30, h - 36, 5, kxu_a(0xFF0A0604, e));
    for (int s = 0; s < 6; s++) { float a = ty + (jy - 44 - ty) * s / 6, b = ty + (jy - 44 - ty) * (s + 1) / 6; d2_line(cx + (s & 1 ? 9 : -9), a, cx + (s & 1 ? -9 : 9), b, 2, kxu_a(0xFF9AA0A6, e)); }
    d2_rrect_grad(cx - 12, jy - 44, 24, 42, 4, kxu_a(0xFFC8CED4, e), kxu_a(0xFF7C858C, e));             /* kołek zabieraka */
    d2_rrect_grad(cx - 12, jy + 2, 24, y + h - 26 - jy, 4, kxu_a(0xFFE8BE62, e), kxu_a(0xFF9A7028, e)); /* kołek klucza */
    d2_rect(cx - 12, jy - 2, 24, 4, kxu_a(cur && fabsf(off) < 12 ? 0xFFFFF2B0 : 0xFFE2A94C, e));
    if (k < g->set) d2_rrect_line(cx - 16, sh - 14, 32, 28, 6, 2, kxu_a(UI_GOLD, e));
    if (cur) { float py = y + h - 22; d2_line(x - 60, py + 18, cx, py + 12, 4, kxu_a(0xFFB9C2C8, e)); d2_line(cx, py + 12, cx, py - 4, 4, kxu_a(0xFFB9C2C8, e)); }
  }
  d2_rect(x + 22, sh - 1, w - 44, 2, kxu_a(kxu_mix(0xB0FFE6A0, 0xFFFFFFFF, turn), e));
  if (turn > 0) d2_rrect(x + 18, sh, w - 36, y + h - 12 - sh, 8, kxu_a(0x50FFE8A0, turn * (1 - turn) * 4));
  kxu_caps_c(FONT_BOLD, 14, UI_W / 2, y - 30, g->title, 0.16f, kxu_a(UI_CREAM, e));
  kxu_hints_c(UI_W / 2, UI_H - 46, 17, hints, e);
}
