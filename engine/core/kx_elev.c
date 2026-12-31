/* KroniX Engine — winda (kx_elev.h) */
#include "kx_elev.h"
#include <math.h>
#include <string.h>

void kxel_init(KxElev *E, const float *lvl, int n, int at) {
  memset(E, 0, sizeof *E); if (n > KXEL_MAX) n = KXEL_MAX; if (n < 1) n = 1; if (at < 0 || at >= n) at = 0;
  E->n = n; memcpy(E->lvl, lvl, sizeof(float) * (size_t)n); E->at = at; E->y = lvl[at]; E->goal = -1; E->vmax = 1.3f; E->acc = 0.8f; E->doorT = 0.9f; E->hold = 4.0f;
}
void kxel_call(KxElev *E, int f) { if (f < 0 || f >= E->n) return; if (E->state != KXEL_S_JEDZIE && E->at == f) { kxel_open(E); return; } E->hall[f] = 1; }
void kxel_press(KxElev *E, int f) { if (f < 0 || f >= E->n) return; if (E->state != KXEL_S_JEDZIE && E->at == f) { kxel_open(E); return; } E->cab[f] = 1; if (E->state == KXEL_S_CZEKA && E->t > 0.7f) E->t = 0.7f; }
void kxel_open(KxElev *E) { if (E->state == KXEL_S_JEDZIE) return; if (E->state == KXEL_S_CZEKA) E->t = E->hold; else E->state = KXEL_S_OTWIERA; }
void kxel_close(KxElev *E) { if (E->state == KXEL_S_CZEKA) E->t = 0; }
static int wezwany(const KxElev *E, int f) { return E->cab[f] || E->hall[f]; }
static int nastepny(KxElev *E, int od) { /* najbliższe wezwanie w dotychczasowym kierunku, potem w przeciwnym */
  for (int k = 0; k < 2; k++) {
    int d = E->dir ? E->dir : 1; int a = -1, b = -1;
    for (int f = od + 1; f < E->n && a < 0; f++) if (wezwany(E, f)) a = f;
    for (int f = od - 1; f >= 0 && b < 0; f--) if (wezwany(E, f)) b = f;
    if (a < 0 && b < 0) return -1;
    if (!E->dir) { E->dir = b < 0 || (a >= 0 && a - od <= od - b) ? 1 : -1; d = E->dir; }
    if (d > 0 ? a >= 0 : b >= 0) return d > 0 ? a : b;
    E->dir = -d;
  }
  return -1;
}
int kxel_step(KxElev *E, float dt, int may, int blocked) {
  int ev = 0;
  switch (E->state) {
    case KXEL_S_STOI:
      if (wezwany(E, E->at)) { E->cab[E->at] = E->hall[E->at] = 0; E->state = KXEL_S_OTWIERA; break; }
      E->goal = nastepny(E, E->at); if (E->goal < 0) { E->dir = 0; break; }
      E->state = KXEL_S_JEDZIE; E->v = 0; ev |= KXEL_RUSZYL; break;
    case KXEL_S_OTWIERA:
      if (!may) break; if (E->door <= 0) ev |= KXEL_OTWIERA;
      E->door += dt / E->doorT; if (E->door >= 1) { E->door = 1; E->t = E->hold; E->state = KXEL_S_CZEKA; ev |= KXEL_OTWARTE; } break;
    case KXEL_S_CZEKA:
      if (blocked) { if (E->t < 1.2f) E->t = 1.2f; break; }
      E->t -= dt; if (E->t <= 0) { E->state = KXEL_S_ZAMYKA; ev |= KXEL_ZAMYKA; } break;
    case KXEL_S_ZAMYKA:
      if (blocked && E->door > 0.25f) { E->state = KXEL_S_OTWIERA; break; }
      E->door -= dt / E->doorT; if (E->door <= 0) { E->door = 0; E->state = KXEL_S_STOI; ev |= KXEL_ZAMKNIETE; } break;
    case KXEL_S_JEDZIE: {
      int d = E->lvl[E->goal] > E->y ? 1 : -1; /* po drodze ktoś jeszcze wcisnął guzik: staje, jeśli zdąży wyhamować */
      float br = E->v * E->v / (2 * E->acc);
      for (int f = E->goal - d; f >= 0 && f < E->n && (E->lvl[f] - E->y) * d > br + 0.05f; f -= d) if (wezwany(E, f)) E->goal = f;
      float left = (E->lvl[E->goal] - E->y) * d, v = E->v; float stop = sqrtf(2 * E->acc * fmaxf(left, 0));
      v = fminf(fminf(v + E->acc * dt, E->vmax), fmaxf(stop, 0.05f)); float st = v * dt; int p0 = (int)floorf(kxel_dial(E) + 0.5f);
      if (st >= left) { E->y = E->lvl[E->goal]; E->v = 0; E->at = E->goal; E->cab[E->at] = E->hall[E->at] = 0; E->goal = -1; E->state = KXEL_S_OTWIERA; ev |= KXEL_STANAL; }
      else { E->y += st * d; E->v = v; int p1 = (int)floorf(kxel_dial(E) + 0.5f); E->at = p1; if (p1 != p0) ev |= KXEL_MIJA; }
      break;
    }
  }
  return ev;
}
float kxel_dial(const KxElev *E) {
  if (E->n < 2 || E->y <= E->lvl[0]) return 0; for (int f = 0; f + 1 < E->n; f++) if (E->y <= E->lvl[f + 1]) return (float)f + (E->y - E->lvl[f]) / (E->lvl[f + 1] - E->lvl[f]);
  return (float)(E->n - 1);
}
int kxel_busy(const KxElev *E) { if (E->state != KXEL_S_STOI) return 1; for (int f = 0; f < E->n; f++) if (wezwany(E, f)) return 1; return 0; }
float kxel_eta(const KxElev *E, int f) { if (f < 0 || f >= E->n) return 0; float d = fabsf(E->lvl[f] - E->y); return d / E->vmax + (d > 0.01f ? E->vmax / E->acc : 0); }
