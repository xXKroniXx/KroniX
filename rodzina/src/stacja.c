/* Stacje benzynowe: tankowanie z auta (H) i przy dystrybutorze (E), kanister na wynos (R). Dystrybutory stawia town_lot.c. */
#include "auta_int.h"
#include "kx_ui.h"

#define PRICE 0.08f  /* $ za procent baku (pełny bak: 8 $) */
#define RATE 11.0f   /* procent baku na sekundę */
#define CAN_ID "kanister"
static struct { int car; float px, pz, cost, put, t, endT; } F = {-1, 0, 0, 0, 0, 0, 0};

int station_filling(void) { return F.car >= 0; }
static void stop(const char *why) {
  char b[80];
  if (F.car < 0) return;
  if (F.cost >= 0.01f) { H.gold = H.gold > 0 ? H.gold - (F.cost >= 0.5f) : 0; } /* reszta: zaokrąglenie do dolara */
  snprintf(b, sizeof b, "%s  \xe2\x80\x94  bak %d%%", why, (int)(cars[F.car].fuel + 0.5f)); ui_toast(b);
  F.car = -1; F.endT = g_time; sfx_play(SFX_LOCK);
}
static void start(int i, float px, float pz) {
  if (cars[i].fuel >= 99.5f) { ui_toast("Bak jest pełny"); sfx_play(SFX_CANCEL); return; }
  if (H.gold < 1) { ui_toast("Nie masz ani dolara na benzynę"); sfx_play(SFX_CANCEL); return; }
  if (cars[i].fireT > 0 || cars[i].burnt) { ui_toast("Z ogniem do dystrybutora? Nie."); sfx_play(SFX_CANCEL); return; }
  F.car = i; F.px = px; F.pz = pz; F.cost = F.put = F.t = 0; sfx_play(SFX_LOCK);
  if (i == drive) cars[i].eng = 0;
}
static int car_by(float px, float pz) { /* auto podstawione pod dystrybutor */
  int b = -1; float bd = 3.1f * 3.1f;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; float dx = c->x - px, dz = c->z - pz, d = dx * dx + dz * dz;
    if (c->alive && !c->ai && !c->cop && !c->burnt && d < bd) { bd = d; b = i; }
  }
  return b;
}
static int pump_look(float *px, float *pz) { /* pieszo, twarzą do dystrybutora */
  if (drive >= 0 || !S.maps[W.map].city || !town_pump_near(W.px, W.pz, 1.05f, px, pz)) return 0;
  float dx = *px - W.px, dz = *pz - W.pz, l = sqrtf(dx * dx + dz * dz) + 1e-4f;
  return (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / l > 0.6f;
}
static float need(int i, char *b, int n) { float k = (100 - cars[i].fuel) * PRICE; snprintf(b, (size_t)n, "$%d", (int)ceilf(k)); return k; }

const char *station_prompt(void) {
  static char b[128]; char p[16]; float px, pz;
  if (F.car >= 0) return "Odłóż pistolet";
  if (!pump_look(&px, &pz)) return NULL;
  int i = car_by(px, pz);
  if (i >= 0 && cars[i].fuel < 99.5f) { need(i, p, sizeof p); snprintf(b, sizeof b, "Zatankuj do pełna  \xe2\x80\x94  %s", p); }
  else { int it = item_find(CAN_ID); snprintf(b, sizeof b, "Kup kanister benzyny  \xe2\x80\x94  $%d", it >= 0 ? S.items[it].price : 0); }
  return b;
}
int station_use(void) { /* E */
  float px, pz;
  if (F.car >= 0) { stop("Zatankowane"); return 1; }
  if (!pump_look(&px, &pz)) return 0;
  int i = car_by(px, pz);
  if (i >= 0 && cars[i].fuel < 99.5f) { start(i, px, pz); return 1; }
  int it = item_find(CAN_ID);
  if (it < 0) return 0;
  if (H.gold < S.items[it].price) { ui_toast("Za mało pieniędzy"); sfx_play(SFX_CANCEL); return 1; }
  H.gold -= S.items[it].price; H.inv[it]++; sfx_play(SFX_CHEST); ui_toast("Kanister benzyny w bagażu");
  return 1;
}
void station_update(float dt) {
  if (F.car < 0) { /* z auta: H przy dystrybutorze */
    float px, pz;
    if (drive >= 0 && in.pressed[BTN_QUICK] && fabsf(cars[drive].speed) < 0.6f && town_pump_near(W.px, W.pz, 3.1f, &px, &pz)) { in.pressed[BTN_QUICK] = 0; start(drive, px, pz); }
    return;
  }
  Car *c = &cars[F.car];
  float dx = c->x - F.px, dz = c->z - F.pz;
  if (!c->alive || fabsf(c->speed) > 0.8f || dx * dx + dz * dz > 3.6f * 3.6f) { stop("Wąż puścił"); return; }
  if (F.car == drive && in.pressed[BTN_QUICK]) { in.pressed[BTN_QUICK] = 0; stop("Zatankowane"); return; }
  if (drive < 0) { float ax = W.px - F.px, az = W.pz - F.pz; if (ax * ax + az * az > 2.2f * 2.2f) { stop("Odłożony pistolet"); return; } }
  float d = fminf(RATE * dt, 100 - c->fuel);
  if (F.car == drive) c->eng = 0;
  F.t += dt; c->fuel += d; F.put += d; F.cost += d * PRICE;
  while (F.cost >= 1) { F.cost -= 1; if (H.gold > 0) H.gold--; if (H.gold <= 0) { F.cost = 0; stop("Skończyły się pieniądze"); return; } }
  if (fmodf(F.t, 0.62f) < dt) sfx_play(SFX_BLIP);
  if (c->fuel >= 99.95f) { c->fuel = 100; stop("Pełny bak"); }
}
void station_hud(void) {
  float px, pz; char b[64], p[16];
  int i = F.car >= 0 ? F.car : drive;
  int on = i >= 0 && (F.car >= 0 || (fabsf(cars[i].speed) < 0.6f && cars[i].fuel < 99.5f && town_pump_near(W.px, W.pz, 3.1f, &px, &pz)));
  float e = kxu_to(kxu_id("stacja", 0), on, 0, 9);
  static int last; if (on) last = i;
  if (e < 0.01f || last < 0 || last >= ncars) return;
  Car *c = &cars[last];
  float w = 450, h = F.car >= 0 ? 104 : 92, x = UI_W / 2 - w / 2, y = UI_H - 190 + 20 * (1 - e);
  kxu_panel(x, y, w, h, e);
  kxu_caps(FONT_BOLD, 13, x + 22, y + 16, "Benzyna  18 centów za galon", 0.12f, kxu_a(UI_GOLD, e));
  need(last, p, sizeof p);
  if (F.car >= 0) snprintf(b, sizeof b, "%.1f gal", F.put * 0.15f); else snprintf(b, sizeof b, "do pełna %s", p);
  d2_text_r(FONT_COND, 20, x + w - 22, y + 12, b, kxu_a(UI_CREAM, e));
  kxu_meter(x + 22, y + 46, w - 44, 10, c->fuel / 100, 15, kxu_a(c->fuel < 12 ? UI_RED : 0xFFE2A94C, e));
  if (F.car >= 0) { snprintf(b, sizeof b, "$ %.2f", F.put * PRICE); d2_text_c(FONT_BOLD, 19, UI_W / 2, y + 66, b, kxu_a(UI_CREAM, e)); }
  else kxu_hints_c(UI_W / 2, y + 66, 15, "H|zatankuj", e);
}
int car_low_fuel(void) { return drive >= 0 && cars[drive].fuel < 18; }
