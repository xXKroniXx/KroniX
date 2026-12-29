/* Własne auta: salon (wybór modelu i lakieru przy obrotowej kamerze), warsztat (naprawa, lakierowanie,
 * lewe papiery dla kradzionych, sprzedaż) i pamięć o tym, gdzie auta stoją w mieście. */
#include "engine.h"
#include "woda.h"
#include "kx_ui.h"
#include <string.h>

#define MAXOWN 6
typedef struct {
  int used, type, col, out;     /* out: 0 w garażu, 1 stoi w mieście, 2 do podstawienia przed drzwiami */
  float hp, x, z, ang;
  int idx;                      /* auto w vehicle.c na bieżącej mapie albo -1 */
  CarExtra ex;                  /* paliwo, zniszczenia, bagażnik */
} Own;
static Own own[MAXOWN], hot;    /* hot: ostatnie kradzione auto zostawione w mieście */
static int stage = -1, stageKind;  /* auto na podeście: indeks w vehicle.c; 1 salon, 2 warsztat */
static float stX, stZ, stAng, orbit;
static int salon, sel, colr;
static const int OFFER[] = {VT_TUDOR, VT_SEDAN, VT_PICKUP, VT_COUPE, VT_WAGON, VT_VAN, VT_SPECIAL, VT_TRUCK, VT_ROADSTER, VT_HEARSE, VT_AERO, VT_LIMO, VT_PHAETON, VT_SPEEDSTER};
#define NOFFER ((int)(sizeof(OFFER) / sizeof(OFFER[0])))
#define NCOLR 8

static int in_city(void) { return S.maps[W.map].city != NULL; }
static int fresh; /* nowa gra albo wczytany zapis: auta stojące jeszcze w świecie są z poprzedniej rozgrywki */
void garage_reset(void) {
  fresh = 1;
  memset(own, 0, sizeof own); memset(&hot, 0, sizeof hot);
  for (int i = 0; i < MAXOWN; i++) own[i].idx = -1;
  hot.idx = -1; stage = -1;
}
static void own_sync(Own *o) {
  CarInfo c;
  if (!o->used || o->idx < 0 || !in_city()) return;
  if (cars_info(o->idx, &c)) { o->x = c.x; o->z = c.z; o->ang = c.ang; o->hp = c.hp; o->col = c.col; cars_extra_get(o->idx, &o->ex); }
}
/* kradzione auto, którym gracz jeździł: zapamiętaj to najbliższe */
static void hot_sync(void) {
  if (!in_city()) return;
  float bd = 45 * 45;
  int b = -1;
  CarInfo c;
  for (int i = 0; i < cars_count(); i++) {
    if (!cars_info(i, &c) || c.own != 2) continue;
    float d = (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz);
    if (i == car_player()) d = -1;
    if (d < bd) { bd = d; b = i; }
  }
  if (b < 0) { hot.used = 0; return; }
  cars_info(b, &c);
  hot = (Own){1, c.type, c.col, 1, c.hp, c.x, c.z, c.ang, b, {0}};
  cars_extra_get(b, &hot.ex);
}
void garage_map_leaving(void) {
  for (int i = 0; i < MAXOWN; i++) { own_sync(&own[i]); }
  if (!fresh && W.map >= 0 && W.map < S.nmaps && S.maps[W.map].city && cars_count() > 0) hot_sync();
  for (int i = 0; i < MAXOWN; i++) own[i].idx = -1;
  hot.idx = -1; stage = -1; stageKind = 0;
}
#define SUNK_HP 29 /* zalany silnik: do remontu, ale się nie pali */
#define SUNK_MSG "Dźwig wyłowił twoje auto. Stoi w garażu, trzeba je naprawić"
static int city_tile_water(float x, float z) { return woda_kind((int)floorf(x), (int)floorf(z)) != 0; }
static void put_out(Own *o, int own_) {
  if (o->out == 2 && !cars_curb_spot(W.px, W.pz, &o->x, &o->z, &o->ang)) { o->x = W.px + 1.6f; o->z = W.pz + 1.6f; }
  if (o->out == 1 && city_tile_water(o->x, o->z)) { /* zostało na dnie: swoje wyławia dźwig, cudze przepada */
    if (own_ == 1) { o->out = 0; o->idx = -1; o->hp = SUNK_HP; ui_toast(SUNK_MSG); } else { memset(o, 0, sizeof *o); o->idx = -1; }
    return;
  }
  o->out = 1;
  o->idx = cars_place(o->type, o->col, o->x, o->z, o->ang, 1);
  if (o->idx >= 0) { cars_set(o->idx, own_, o->hp, 0); cars_extra_set(o->idx, &o->ex); }
}
static int place_show(int type, int col, float x, float z, float ang) {
  int i = cars_place(type, col, x, z, ang, 1);
  if (i >= 0) cars_set(i, 0, 100, 1);
  return i;
}
void garage_map_loaded(void) {
  const char *id = S.maps[W.map].id;
  fresh = 0; stage = -1; stageKind = 0;
  if (in_city()) {
    for (int i = 0; i < MAXOWN; i++) if (own[i].used && own[i].out) put_out(&own[i], 1);
    if (hot.used) { put_out(&hot, 2); }
  } else if (!strcmp(id, "salon_aut")) {
    stageKind = 1; stX = 9.5f; stZ = 5.6f; stAng = 0.5f;
    place_show(VT_PHAETON, 5, 3.4f, 4.4f, -0.9f);
    place_show(VT_AERO, 2, 15.6f, 4.4f, PI_F + 0.9f);
    stage = place_show(VT_ROADSTER, 1, stX, stZ, stAng);
  } else if (!strcmp(id, "warsztat")) {
    stageKind = 2; stX = 7.5f; stZ = 5.2f; stAng = 0.35f;
    int k = 0;
    while (k < MAXOWN && !(own[k].used && !own[k].out)) k++;
    stage = k < MAXOWN ? place_show(own[k].type, own[k].col, stX, stZ, stAng) : place_show(VT_SEDAN, 3, stX, stZ, stAng);
  }
}
static void save_ex(FILE *f, const Own *o) { /* drugi wiersz auta: paliwo, zniszczenia, wgniecenia, bagażnik */
  const CarExtra *e = &o->ex;
  if (!e->used) return;
  fprintf(f, "autox %d %.1f %u %u %d %d %d", o == &hot, e->fuel, e->gone, e->loose, e->flat, e->burnt, e->tr.cash);
  for (int w = 1; w < WPN_COUNT; w++) fprintf(f, " %d %d", e->tr.wpn[w], e->tr.ammo[w]);
  for (int k = 0; k < e->nd; k++) { const RDent *d = &e->dent[k]; fprintf(f, " d %.2f %.2f %.2f %.2f %.3f %.3f %.3f %.2f", d->x, d->y, d->z, d->r, d->dx, d->dy, d->dz, d->rough); }
  for (int k = 0; k < TRUNK_N; k++) if (e->tr.it[k].n > 0) fprintf(f, " i %s %d", S.items[e->tr.it[k].id].id, e->tr.it[k].n);
  fputc('\n', f);
}
static void load_ex(const char *s) {
  char b[1400], *t[200], *q = b; int n = 0, i = 9;
  snprintf(b, sizeof b, "%s", s);
  while (n < 200 && (t[n] = strtok(q, " \r\n"))) { q = NULL; n++; }
  if (n < 7 + 2 * (WPN_COUNT - 1)) return;
  Own *o = NULL;
  if (atoi(t[0])) o = &hot; else for (int k = 0; k < MAXOWN; k++) if (own[k].used) o = &own[k];
  if (!o || !o->used) return;
  CarExtra *e = &o->ex; memset(e, 0, sizeof *e);
  e->used = 1; e->fuel = CLAMP((float)atof(t[1]), 0, 100); e->gone = (unsigned)strtoul(t[2], 0, 10); e->loose = (unsigned)strtoul(t[3], 0, 10); e->flat = atoi(t[4]) & 15; e->burnt = atoi(t[5]) != 0; e->tr.cash = atoi(t[6]);
  i = 7;
  for (int w = 1; w < WPN_COUNT; w++, i += 2) { e->tr.wpn[w] = (u8)(atoi(t[i]) != 0); e->tr.ammo[w] = (short)atoi(t[i + 1]); }
  for (int m = 0; i < n;) {
    if (t[i][0] == 'd' && !t[i][1] && i + 8 < n) { if (e->nd < R_MAXDENT) { float v[8]; for (int k = 0; k < 8; k++) v[k] = CLAMP((float)atof(t[i + 1 + k]), -2, 2); e->dent[e->nd++] = (RDent){v[0], v[1], v[2], fmaxf(0.02f, v[3]), v[4], v[5], v[6], v[7]}; } i += 9; }
    else if (t[i][0] == 'i' && !t[i][1] && i + 2 < n) { int it = item_find(t[i + 1]), c = atoi(t[i + 2]); if (it >= 0 && c > 0 && m < TRUNK_N) { e->tr.it[m].id = (short)it; e->tr.it[m++].n = (short)c; } i += 3; }
    else i++;
  }
}
void garage_save(FILE *f) {
  for (int i = 0; i < MAXOWN; i++) {
    Own *o = &own[i];
    own_sync(o);
    if (o->used) fprintf(f, "auto %d %d %d %.1f %.2f %.2f %.3f\n", o->type, o->col, o->out, o->hp, o->x, o->z, o->ang);
    if (o->used) save_ex(f, o);
  }
  if (in_city()) hot_sync();
  if (hot.used) { fprintf(f, "autok %d %d %.1f %.2f %.2f %.3f\n", hot.type, hot.col, hot.hp, hot.x, hot.z, hot.ang); save_ex(f, &hot); }
}
int garage_load_line(const char *line) {
  Own o = {.used = 1, .idx = -1, .out = 1};
  VehInfo v;
  if (!strncmp(line, "auto ", 5)) {
    if (sscanf(line + 5, "%d %d %d %f %f %f %f", &o.type, &o.col, &o.out, &o.hp, &o.x, &o.z, &o.ang) == 7 && cars_spec(o.type, &v))
      for (int i = 0; i < MAXOWN; i++) if (!own[i].used) { own[i] = o; break; }
    return 1;
  }
  if (!strncmp(line, "autox ", 6)) { load_ex(line + 6); return 1; }
  if (!strncmp(line, "autok ", 6)) {
    if (sscanf(line + 6, "%d %d %f %f %f %f", &o.type, &o.col, &o.hp, &o.x, &o.z, &o.ang) == 6 && cars_spec(o.type, &v)) hot = o;
    return 1;
  }
  return 0;
}
/* zatrzymanie: kradzione przepada, własne policja odholowuje do garażu */
void garage_impound(void) {
  CarInfo c;
  for (int i = 0; i < cars_count(); i++) if (cars_info(i, &c) && c.own == 2 && i != car_player()) cars_remove(i);
  memset(&hot, 0, sizeof hot); hot.idx = -1;
  for (int i = 0; i < MAXOWN; i++) {
    own_sync(&own[i]);
    float dx = own[i].x - W.px, dz = own[i].z - W.pz;
    if (own[i].used && own[i].out == 1 && dx * dx + dz * dz < 12 * 12) { if (own[i].idx >= 0) cars_remove(own[i].idx); own[i].out = 0; own[i].idx = -1; }
  }
}
/* własne auto na dnie: po cichu wraca wyłowione do garażu, z zalanym silnikiem */
int garage_sunk(int car) {
  for (int i = 0; i < MAXOWN; i++) if (own[i].used && own[i].out == 1 && own[i].idx == car) { own_sync(&own[i]); cars_remove(car); own[i].out = 0; own[i].idx = -1; own[i].hp = SUNK_HP; ui_toast(SUNK_MSG); return 1; }
  if (hot.used && hot.idx == car) { memset(&hot, 0, sizeof hot); hot.idx = -1; }
  return 0;
}
/* znacznik własnego auta na minimapie i planie; k = 0.. — zwraca 0, gdy brak */
int garage_marker(int k, float *x, float *z) {
  if (k < 0 || k >= MAXOWN) return 0;
  own_sync(&own[k]);
  if (!own[k].used || own[k].out != 1 || (own[k].idx >= 0 && own[k].idx == car_player())) return -1;
  *x = own[k].x; *z = own[k].z;
  return 1;
}

int garage_ile(void) { int n = 0; for (int k = 0; k < MAXOWN; k++) n += own[k].used != 0; return n; }
int garage_kup(int type, int col) { /* salon w nowym mieście: auto kupuje się wprost z sali, a czeka przy krawężniku */
  VehInfo v; int k = 0; while (k < MAXOWN && own[k].used) k++; if (!cars_spec(type, &v)) return 0; if (k >= MAXOWN) { ui_toast("Masz już sześć aut. Sprzedaj któreś w warsztacie"); sfx_play(SFX_CANCEL); return 0; }
  if (H.gold < v.price) { sfx_play(SFX_CANCEL); ui_toast("Za mało gotówki"); return 0; } H.gold -= v.price; sfx_play(SFX_CHEST); own[k] = (Own){1, type, col, 2, 100, 0, 0, 0, -1, {0}}; own[k].ex.used = 1; own[k].ex.fuel = 100; put_out(&own[k], 1);
  char b[128]; snprintf(b, sizeof b, "%s jest twój. Kluczyki w stacyjce, stoi przy krawężniku", v.name); ui_toast(b); autosave_request(); return 1;
}

/* ---------------------------------------------------------------- ekran salonu i warsztatu */
enum { A_NONE, A_BUY, A_OUT, A_FIX, A_PAINT, A_SELL, A_LEGAL };
static Own *list(int k, int *n) { /* auta w warsztacie: własne, na końcu kradzione */
  int c = 0;
  Own *r = NULL;
  for (int i = 0; i < MAXOWN; i++) if (own[i].used) { if (c == k) r = &own[i]; c++; }
  if (hot.used) { if (c == k) r = &hot; c++; }
  *n = c;
  return r;
}
static int value_of(const Own *o) { VehInfo v; cars_spec(o->type, &v); return (int)((v.price ? v.price : 500) * (0.25f + 0.0035f * o->hp)); }
static int fix_cost(const Own *o) { /* silnik, blacha, szyby, opony; w cenie pełny bak */
  int d = o->ex.nd * 3 + (o->ex.burnt ? 140 : 0);
  for (int k = 0; k < 24; k++) d += (o->ex.gone >> k & 1) * 4;
  for (int k = 0; k < 4; k++) d += (o->ex.flat >> k & 1) * 3 + (o->ex.loose >> k & 1) * 2;
  return o->hp > 99 && !d ? 0 : 5 + (int)((100 - o->hp) * 0.7f) + d;
}
static void stage_set(int type, int col) {
  if (stage >= 0) cars_remove(stage);
  stage = place_show(type, col, stX, stZ, stAng);
}
static void refresh(void) {
  if (salon) { VehInfo v; cars_spec(OFFER[sel], &v); stage_set(OFFER[sel], colr); return; }
  int n;
  Own *o = list(sel, &n);
  if (o) { colr = o->col; stage_set(o->type, o->col); cars_extra_set(stage, &o->ex); cars_set(stage, 0, o->hp, 1); }
}
void garage_open(int isSalon) {
  int n;
  if (g_autoplay || stageKind != (isSalon ? 1 : 2)) return;
  salon = isSalon; sel = salon ? 8 : 0; /* w salonie najpierw auto z podestu */ colr = 1; orbit = 0.6f;
  if (!salon) { list(0, &n); if (!n) { ui_toast("Nie masz jeszcze żadnego auta"); return; } }
  refresh();
  game_set_mode(MODE_GARAGE);
  sfx_play(SFX_OK);
}
static int pay(int d) {
  if (H.gold < d) { sfx_play(SFX_CANCEL); ui_toast("Za mało gotówki"); return 0; }
  H.gold -= d;
  sfx_play(SFX_CHEST);
  return 1;
}
static void act(int a) {
  char b[128];
  VehInfo v;
  if (a == A_BUY) {
    int k = 0;
    while (k < MAXOWN && own[k].used) k++;
    cars_spec(OFFER[sel], &v);
    if (k >= MAXOWN) { ui_toast("Masz już sześć aut. Sprzedaj któreś w warsztacie"); sfx_play(SFX_CANCEL); return; }
    if (!pay(v.price)) return;
    own[k] = (Own){1, OFFER[sel], colr, 2, 100, 0, 0, 0, -1, {0}};
    own[k].ex.used = 1; own[k].ex.fuel = 100;
    snprintf(b, sizeof b, "%s jest twój. Czeka przed salonem", v.name);
    ui_toast(b);
    game_set_mode(MODE_WORLD);
    autosave_request();
    return;
  }
  int n;
  Own *o = list(sel, &n);
  if (!o) return;
  cars_spec(o->type, &v);
  if (a == A_OUT && o != &hot) {
    if (o->out == 2) return;
    if (o->out == 1 && !pay(10)) return;
    for (int i = 0; i < MAXOWN; i++) if (own[i].out == 2) own[i].out = 0; /* pod drzwiami jest miejsce na jedno */
    o->out = 2;
    ui_toast("Auto będzie stało przed warsztatem"); sfx_play(SFX_CAR);
  } else if (a == A_FIX && fix_cost(o)) {
    if (!pay(fix_cost(o))) return;
    o->hp = 100; { CarTrunk t = o->ex.tr; memset(&o->ex, 0, sizeof o->ex); o->ex.tr = t; o->ex.used = 1; o->ex.fuel = 100; }
    refresh(); sfx_play(SFX_RELOAD); ui_toast("Blacha prosta, silnik chodzi jak zegarek");
  } else if (a == A_PAINT && colr != o->col && !v.fixed) {
    if (!pay(30)) return;
    o->col = colr; refresh();
    if (law_stars()) { law_clear(); wyrok_evaded(); ui_toast("Nowy lakier. Policja szuka auta w innym kolorze"); } else ui_toast("Świeży lakier jeszcze pachnie");
  } else if (a == A_SELL) {
    int d = o == &hot ? value_of(o) / 3 : value_of(o);
    H.gold += d; sfx_play(SFX_CHEST);
    snprintf(b, sizeof b, "Sprzedane za $%d", d); ui_toast(b);
    memset(o, 0, sizeof *o); o->idx = -1;
    list(0, &n);
    if (!n) { game_set_mode(MODE_WORLD); return; }
    if (sel >= n) sel = n - 1;
    refresh();
  } else if (a == A_LEGAL && o == &hot) {
    int k = 0;
    while (k < MAXOWN && own[k].used) k++;
    if (o->type == VT_POLICE) { ui_toast("Radiowóz? Oszalałeś? Mogę go najwyżej pociąć na części"); sfx_play(SFX_CANCEL); return; }
    if (k >= MAXOWN) { ui_toast("Masz już sześć aut"); sfx_play(SFX_CANCEL); return; }
    if (!pay(value_of(o) / 2)) return;
    own[k] = hot; memset(&hot, 0, sizeof hot); hot.idx = -1;
    law_clear();
    ui_toast("Nowe numery, nowe papiery. To auto jest twoje");
    for (int i = 0, c = 0; i < MAXOWN; i++) if (own[i].used) { if (i == k) sel = c; c++; }
    refresh();
  } else sfx_play(SFX_CANCEL);
}
typedef struct { int act; char text[72]; int on; } Btn;
static int buttons(Btn *b) {
  VehInfo v;
  int k = 0, n;
  if (salon) {
    cars_spec(OFFER[sel], &v);
    b[k].act = A_BUY; b[k].on = H.gold >= v.price; snprintf(b[k++].text, 72, "Kupuję  —  $%d", v.price);
    return k;
  }
  Own *o = list(sel, &n);
  if (!o) return 0;
  cars_spec(o->type, &v);
  if (o != &hot) { b[k].act = A_OUT; b[k].on = o->out != 2 && (o->out == 0 || H.gold >= 10); snprintf(b[k++].text, 72, o->out == 2 ? "Czeka przed warsztatem" : o->out ? "Ściągnij lawetą  —  $10" : "Podstaw przed warsztat"); }
  else if (o->type != VT_POLICE) { b[k].act = A_LEGAL; b[k].on = H.gold >= value_of(o) / 2; snprintf(b[k++].text, 72, "Nowe numery i papiery  —  $%d", value_of(o) / 2); }
  b[k].act = A_FIX; b[k].on = fix_cost(o) > 0 && H.gold >= fix_cost(o);
  if (fix_cost(o)) snprintf(b[k++].text, 72, "Naprawa  —  $%d", fix_cost(o)); else snprintf(b[k++].text, 72, "Naprawa: nic mu nie jest");
  if (!v.fixed) { b[k].act = A_PAINT; b[k].on = colr != o->col && H.gold >= 30; snprintf(b[k++].text, 72, colr != o->col ? "Przemaluj  —  $30" : "Lakier: wybierz inny kolor"); }
  b[k].act = A_SELL; b[k].on = 1; snprintf(b[k++].text, 72, o == &hot ? "Na części  —  dostaniesz $%d" : "Sprzedaj  —  dostaniesz $%d", o == &hot ? value_of(o) / 3 : value_of(o));
  return k;
}
static int bcur;
#define PX0 56
#define PW 430
#define BY(k) (452 + (k) * 44)
void garage_update(void) {
  Btn b[6];
  int nb = buttons(b), n = NOFFER, os = sel, oc = colr;
  VehInfo v;
  if (g_autoplay || in.pressed[BTN_B]) { game_set_mode(MODE_WORLD); sfx_play(SFX_CANCEL); return; }
  orbit += 0.0035f;
  if (!salon) { list(0, &n); if (!n) { game_set_mode(MODE_WORLD); return; } }
  int dir = (in.rep[BTN_RIGHT] || in.rep[BTN_SR]) - (in.rep[BTN_LEFT] || in.rep[BTN_SL]);
  if (in.click && in.my > 96 && in.my < 150) { if (in.mx >= PX0 && in.mx < PX0 + 44) dir = -1; else if (in.mx >= PX0 + PW - 44 && in.mx < PX0 + PW) dir = 1; }
  sel = (sel + dir + n) % n;
  if (sel != os) { bcur = 0; if (!salon) { int q; colr = list(sel, &q)->col; } }
  Own *o = salon ? NULL : list(sel, &n);
  cars_spec(salon ? OFFER[sel] : o->type, &v);
  if (!v.fixed) {
    if (in.pressed[BTN_WNEXT] || in.pressed[BTN_JUMP]) colr = (colr + 1) % NCOLR;
    if (in.click && in.my >= 392 && in.my < 428) { int k = (int)((in.mx - PX0 - 22) / 48); if (in.mx >= PX0 + 22 && k >= 0 && k < NCOLR) colr = k; }
  }
  if (in.rep[BTN_UP]) { bcur = (bcur + nb - 1) % nb; sfx_play(SFX_BLIP); }
  if (in.rep[BTN_DOWN]) { bcur = (bcur + 1) % nb; sfx_play(SFX_BLIP); }
  if (sel != os || colr != oc) {
    sfx_play(SFX_BLIP);
    if (salon) refresh();
    else if (sel != os) refresh();
    else if (stage >= 0) cars_paint(stage, colr);
  }
  if (bcur >= nb) bcur = nb - 1;
  int go = in.pressed[BTN_A];
  for (int k = 0; k < nb; k++) if (in.mx >= PX0 + 16 && in.mx < PX0 + PW - 16 && in.my >= BY(k) && in.my < BY(k) + 38) { if (in.mdx || in.mdy) bcur = k; if (in.click) { bcur = k; go = 1; } }
  if (go && nb) act(b[bcur].act);
}
int garage_cam(RCam *cam) {
  if (g_mode != MODE_GARAGE) return 0;
  float r = 2.75f, h = 1.12f + 0.12f * sinf(orbit * 0.7f), k = fminf(g_spaceK, 1.3f), px = stX + cosf(orbit) * r * k, pz = stZ + sinf(orbit) * r * k;
  /* auto w prawej części kadru: panel zajmuje lewą */
  float dx = stX - px, dz = stZ - pz, l = sqrtf(dx * dx + dz * dz), tx = stX + dz / l * 0.0f, tz = stZ - dx / l * 0.0f;
  cam->pos = v3(px, h, pz);
  cam->yaw = atan2f(tx - px, tz - pz) + 0.27f;
  cam->pitch = atan2f(0.42f - h, r);
  cam->fov = 68;
  return 1;
}
static void bar(float x, float y, const char *name, float k) {
  d2_text_sh(FONT_SANS, 17, x, y, name, UI_GREY);
  d2_rrect(x + 150, y + 7, 236, 8, 4, 0xFF2A211B);
  d2_rrect(x + 150, y + 7, 236 * CLAMP(k, 0.03f, 1), 8, 4, UI_GOLD);
}
void garage_draw(void) {
  Btn b[6];
  int nb = buttons(b), n = NOFFER;
  Own *o = salon ? NULL : list(sel, &n);
  VehInfo v;
  if (!salon && !o) return;
  cars_spec(salon ? OFFER[sel] : o->type, &v);
  float x = PX0, y = 60, h = BY(nb) + 24 - y;
  char s[128];
  ui_panel(x, y, PW, h);
  d2_text_sh(FONT_SANS, 15, x + 22, y + 14, salon ? "SALON HARDING MOTORS" : o == &hot ? "AUTO BEZ PAPIERÓW" : "TWOJE AUTA", !salon && o == &hot ? UI_RED : UI_DIM);
  snprintf(s, sizeof s, "%d / %d", sel + 1, n);
  d2_text_r(FONT_SANS, 15, x + PW - 22, y + 14, s, UI_DIM);
  for (int q = 0; q < 2; q++) { float ax = q ? x + PW - 44 : x; int hv = in.my > 96 && in.my < 150 && in.mx >= ax && in.mx < ax + 44; d2_text_c(FONT_BOLD, 30, ax + 22, y + 44, q ? "\xe2\x96\xb6" : "\xe2\x86\x90", hv ? UI_GOLD : UI_GREY); }
  d2_text_c(FONT_SERIF, 34, x + PW / 2, y + 42, v.name, UI_GOLD);
  static const char *DESC[VT_N] = {
    "Solidny czterodrzwiowy sedan. Nikt nie zwraca na niego uwagi i to jego największa zaleta.",
    "Lekkie nadwozie, żwawy silnik. Ulubieniec ludzi, którzy zawsze gdzieś się spieszą.",
    "Składany dach i osiem cylindrów w rzędzie. Zostawia radiowozy daleko w tyle.",
    "Szesnaście cylindrów, skóra i mahoń. Ciężki jak bank, a w środku cicho jak w kościele.",
    "Miejska taksówka. Zna każdy zaułek.", "Policyjny wóz pościgowy. Lepiej, żeby nikt cię w nim nie widział.",
    "Furgon dostawczy. Beczki, skrzynie, cokolwiek trzeba przewieźć.",
    "Prosty wóz do prostej roboty. Tani, wytrzymały, nie do zdarcia.",
    "Ciężarówka skrzyniowa. Na pakę wchodzi osiem skrzyń, a w dokach nikt o nią nie pyta.", "Węglarka ze stalową skrzynią. Wolna, ale nic jej nie zatrzyma.",
    "Cysterna na benzynę. Lepiej nie palić przy niej papierosów.", "Furgon meblowy. W środku zmieści się całe mieszkanie albo cała skrytka.",
    "Blaszane pudełko na drewnianych szprychach. Wolne i twarde, ale jeździ na wszystkim, co się pali.", "Kombi z jesionu i mahoniu. Zabierze całą rodzinę, a z tyłu jeszcze sporo beczek.",
    "Dach spływa aż po zderzak, tylne koła schowane w nadwoziu. Wygląda, jakby przyjechał z przyszłości.", "Osiem cylindrów, rury na wierzchu i tył jak kadłub łodzi. Najszybszy wóz w całym stanie.",
    "Bez błotników, bez boków maski, bez litości. Lekki jak piórko i narowisty jak mustang.", "Otwarta limuzyna dla ludzi, którzy lubią, żeby ich widziano. Druga szyba chroni gości z tyłu.",
    "Elegancki karawan. Nikt nie zagląda do trumny, nawet policja.", "Miejski ambulans. W środku nosze i zawsze coś na opatrzenie ran."};
  int ty = salon ? OFFER[sel] : o->type;
  char ln[3][256];
  int nl = d2_wrap(FONT_SANS, 17, DESC[ty], PW - 44, ln, 3);
  for (int k = 0; k < nl; k++) d2_text_sh(FONT_SANS, 17, x + 22, y + 92 + k * 22, ln[k], UI_CREAM);
  bar(x + 22, 232, "Prędkość", v.vmax / 21.0f);
  bar(x + 22, 260, "Przyspieszenie", v.accel / 12.0f);
  bar(x + 22, 288, "Przyczepność", v.grip / 3.4f);
  bar(x + 22, 316, "Masa", fminf(1, v.mass / 3600));
  if (salon) { snprintf(s, sizeof s, "$%d", v.price); d2_text_sh(FONT_SANS, 17, x + 22, 344, "Cena", UI_GREY); d2_text_sh(FONT_BOLD, 20, x + 172, 342, s, H.gold >= v.price ? 0xFFB9CF8C : UI_RED); }
  else bar(x + 22, 344, "Stan techniczny", o->hp / 100);
  if (!v.fixed) {
    d2_text_sh(FONT_SANS, 15, x + 22, 370, "Lakier", UI_DIM);
    for (int k = 0; k < NCOLR; k++) {
      float cx = x + 22 + 18 + k * 48, cy = 410;
      if (k == colr) d2_circle(cx, cy, 18, UI_GOLD);
      d2_circle(cx, cy, 15, 0xFF120E12);
      d2_circle(cx, cy, 13, 0xFF000000 | cars_color(k));
    }
  } else d2_text_sh(FONT_SANS, 16, x + 22, 398, "Barwy służbowe, bez wyboru lakieru", UI_DIM);
  for (int k = 0; k < nb; k++) {
    float by = BY(k);
    d2_rrect(x + 16, by, PW - 32, 38, 8, k == bcur ? 0xE04A1A20 : 0x80201A20);
    if (k == bcur) d2_rrect_line(x + 16, by, PW - 32, 38, 8, 1.5f, UI_GOLD);
    d2_text_sh(FONT_SANS, 19, x + 32, by + 7, b[k].text, !b[k].on ? UI_DIM : k == bcur ? 0xFFFFE6A8 : UI_CREAM);
  }
  snprintf(s, sizeof s, "$ %d", H.gold);
  d2_text_r(FONT_BOLD, 26, UI_W - 40, 36, s, 0xFFB9CF8C);
  kxu_hints_r(UI_W - 40, UI_H - 44, 16, "A||D|model|Spacja|lakier|W||S|wybór|E|zatwierdź|Esc|wyjdź", 1);
}
