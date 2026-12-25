/* Policja: przestępstwa i świadkowie, poziom poszukiwania (0–5 odznak), pościg radiowozów (jazda w vehicle.c),
 * policjanci na piechotę, chowanie się, zatrzymanie; dalszy ciąg (dowody, wyrok, konwój, więzienie) w wyrok.c.
 * Wykroczenie drogowe to jedna gwiazdka: patrol każe zjechać i wypisuje mandat. Poważniejsze sprawy to pościg,
 * ale policja sięga po broń dopiero wtedy, gdy gracz pierwszy strzeli (L.fire).
 * Punkty P sumują przewinienia; progi zamieniają je na odznaki. Dopóki nikt nie widzi gracza, biegnie czas
 * poszukiwań — po nim pościg się kończy. */
#include "engine.h"
#include "kx_ui.h"
#include "town_int.h"

static const float PTS[CR_COUNT] = {14, 20, 32, 16, 9, 12, 34, 45, 18, 10, 10, 10, 10, 26, 0, 0, 0};
static const char *CNAME[CR_COUNT] = {"kradzież auta", "napad na kierowcę", "kradzież radiowozu", "potrącenie", "strzały", "staranowany radiowóz", "atak na policjanta", "zabójstwo policjanta", "włamanie", "przekroczenie prędkości", "przejazd na czerwonym", "stłuczka", "jazda po chodniku", "ucieczka przed patrolem", "niezapłacony mandat", "próba przekupstwa", "ucieczka z konwoju"};
const char *law_crime_name(int k) { return CNAME[CLAMP(k, 0, CR_COUNT - 1)]; }
static const float LIMIT[5] = {10, 34, 68, 110, 170};
static struct {
  float pts, pend, pendT;   /* punkty; zgłoszenie świadka w drodze */
  int stars, kind;
  float lx, lz, ly;         /* ostatnio widziany */
  float seenT, searchT, limit;
  float cuff;               /* postęp zatrzymania 0..1 */
  float shotT, sirenT, clearT, crimeT;
  int held;                 /* zatrzymany: trwa scena */
  int fire;                 /* gracz strzelał: policja odpowiada ogniem */
  int stop, minor, mph, lim; /* kontrola drogowa: 1 patrol jedzie za autem, 2 policjant idzie do okna, 3 rozmowa, 4 wraca do wozu */
  float stopT, quietT, run; /* czas etapu; spokój po mandacie; droga przejechana mimo syreny */
} L;
enum { ST_BRAK, ST_JEDZIE, ST_IDZIE, ST_ROZMOWA, ST_WRACA };

#define NCOP 8
static EntDef copDef[NCOP];
static int copIdx[NCOP], copCar[NCOP]; /* encja w W.ents i radiowóz, z którego wysiadł (-1 brak) */

int law_stars(void) { return L.stars; }
int law_hidden(void) { return L.stars > 0 && L.seenT > 1.5f; }
int law_stopping(void) { return L.stop; }
static int law_on(void) { return !wyrok_active() && S.nregions > 0 && !tycoon_mission_active() && world_enemies_alive() == 0 && g_autoplay < 2; }
static void cops_leave(void) {
  for (int k = 0; k < NCOP; k++) if (copIdx[k] >= 0 && copIdx[k] < W.n) { Ent *e = &W.ents[copIdx[k]]; if (!e->dead) { e->vis = 0; e->dead = 1; e->deadT = 0; } copIdx[k] = -1; }
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (cars_info(i, &c) && c.cop == 2) cars_cop_set(i, 1); }
}
void law_clear(void) {
  float q = L.quietT;
  if (L.stars || L.stop) cops_leave();
  if (L.stop) cars_window_look(0);
  memset(&L, 0, sizeof L); L.quietT = q;
  cars_chase(0, 0, 0, 0);
}
void law_map_changed(void) {
  for (int k = 0; k < NCOP; k++) copIdx[k] = copCar[k] = -1;
  L.cuff = 0;
}

/* czy policja widzi gracza (radiowóz do 26 kafli, policjant pieszo do 15) */
static int cop_sees(float x, float y, float z, int patrol) {
  for (int i = 0; i < cars_count(); i++) {
    CarInfo c;
    if (i == car_player() || !cars_info(i, &c) || !c.police || c.hp <= 0 || !(c.cop || (patrol && c.ai))) continue;
    float dx = c.x - x, dz = c.z - z, d2 = dx * dx + dz * dz;
    if (d2 < (c.cop ? 26 * 26 : 17 * 17) && fabsf(c.y - y) < 6 && world_los(c.x, c.z, x, z)) return 1;
  }
  for (int k = 0; k < NCOP; k++) {
    if (copIdx[k] < 0) continue;
    Ent *e = &W.ents[copIdx[k]];
    float dx = e->x - x, dz = e->z - z;
    if (!e->dead && dx * dx + dz * dz < 15 * 15 && world_los(e->x, e->z, x, z)) return 1;
  }
  return 0;
}
static void arm_cops(void) { /* pałki do kabur, rewolwery w ręce */
  int ed = enemy_find("glina");
  for (int k = 0; k < NCOP; k++) if (copIdx[k] >= 0 && !W.ents[copIdx[k]].dead) { W.ents[copIdx[k]].enemyDef = ed; W.ents[copIdx[k]].state = 2; }
}
void law_fire(void) { if (!L.fire) { L.fire = 1; arm_cops(); if (L.stars) ui_toast("Padły strzały. Policja odpowiada ogniem!"); } }
static void add_pts(float p, int kind) {
  if (L.stop && !law_minor(kind)) { L.stop = 0; cars_chase_soft(0); cars_window_look(0); }
  L.pts = fminf(L.pts + p, 230);
  int s = 0;
  while (s < 5 && L.pts >= LIMIT[s]) s++;
  if (s > L.stars) {
    int first = !L.stars;
    L.stars = s; L.kind = kind;
    L.lx = W.px; L.lz = W.pz; L.ly = W.gy;
    L.seenT = L.searchT = 0;
    if (first) {
      char b[128];
      const char *st = town_street_name(W.px, W.pz, 1);
      if (!st || !*st) st = town_street_name(W.px, W.pz, 0);
      if (law_minor(kind)) snprintf(b, sizeof b, "Patrol: %s. Zjedź na bok i zatrzymaj się", CNAME[kind]);
      else if (st && *st) snprintf(b, sizeof b, "Policja: %s, okolice %s", CNAME[kind], st); else snprintf(b, sizeof b, "Policja: %s", CNAME[kind]);
      ui_toast(b);
      sfx_play(SFX_SIREN);
      if (!law_minor(kind)) tycoon_script_cmd("heat", "3", 1);
    } else ui_toast(s >= 4 ? "Całe miasto cię szuka!" : s == 3 ? "Pościg w całej dzielnicy" : "Policja wzywa posiłki");
  }
}
int law_minor(int kind) { return kind >= CR_SPEED && kind <= CR_WALK; }
void law_crime(int kind, float x, float z) {
  if (kind < 0 || kind >= CR_COUNT || !law_on() || S.maps[W.map].interior || L.held) return;
  if (law_minor(kind)) { /* drogówka: liczy się tylko to, co widział patrol; w trakcie misji i pościgu ma ważniejsze sprawy */
    if (L.stars || L.stop || L.quietT > 0 || L.pendT > 0 || script_active() || car_player() < 0) return;
    if (!cop_sees(x, W.gy, z, 1)) return;
    CarInfo me; L.lim = cars_limit(); L.mph = cars_info(car_player(), &me) ? (int)(fabsf(me.speed) * 1.9f * 2.237f + 0.5f) : 0;
    L.stop = ST_JEDZIE; L.minor = kind; L.stopT = L.run = 0; cars_chase_soft(1);
    add_pts(PTS[kind], kind);
    return;
  }
  if (kind == CR_SHOT && L.crimeT > 0) return; /* seria strzałów to jedno zgłoszenie na chwilę */
  if (kind == CR_SHOT || kind == CR_RAM) { if (L.crimeT > 0) return; L.crimeT = 1.6f; }
  int cop = cop_sees(x, W.gy, z, 1), direct = kind == CR_RAM || kind == CR_COPHIT || kind == CR_COPKILL || kind == CR_COPCAR || kind == CR_FLEE;
  int wit = cop || direct ? 0 : streetlife_witness(x, z, kind == CR_SHOT ? 26 : 14);
  wyrok_note(kind, cop || direct ? WYK_POLICJA : wit || kind == CR_CARJACK ? WYK_SWIADEK : WYK_NIC);
  if (kind == CR_COPKILL || (kind == CR_SHOT && (cop || L.stars))) law_fire();
  if (cop || direct || (L.stars > 0 && wit)) { add_pts(PTS[kind], kind); return; }
  if (L.stars == 0 && (kind == CR_CARJACK || wit)) {
    if (L.pendT <= 0) { L.pendT = 4.5f + rand() % 40 / 10.0f; ui_toast(kind == CR_CARJACK ? "Ofiara biegnie do budki policyjnej" : "Ktoś to widział i dzwoni na policję"); }
    L.pend += PTS[kind]; L.kind = kind;
    if (kind == CR_SHOT) L.fire = 1; /* zgłoszono strzelaninę: patrol przyjedzie z bronią w ręku */
  }
}
int law_flee(const char *msg) { /* koniec uprzejmości: kontrola zmienia się w pościg */
  if (!L.stop) return 0;
  int k = L.minor;
  L.stop = 0; cars_chase_soft(0); cars_window_look(0);
  if (law_minor(k)) wyrok_note(CR_TICKET, WYK_POLICJA);
  wyrok_note(CR_FLEE, WYK_POLICJA);
  add_pts(PTS[CR_FLEE], CR_FLEE);
  if (msg) ui_toast(msg);
  return 1;
}

void law_report(int kind, float delay) { if (!law_on() || L.held) return; if (L.pendT <= 0) L.pendT = delay; L.pend += PTS[kind]; L.kind = kind; }
void law_wanted(int stars) { if (stars > 0) { L.held = 0; add_pts(LIMIT[CLAMP(stars, 1, 5) - 1] + 1 - L.pts, CR_SHOT); } }

/* ---------------------------------------------------------------- policjanci pieszo */
static void officer_out(int slot, int car, float x, float z) {
  int ed = enemy_find(L.fire ? "glina" : "glina_palka");
  int i = -1;
  for (int k = 0; k < W.n && i < 0; k++) if (W.ents[k].d >= copDef && W.ents[k].d < copDef + NCOP && W.ents[k].dead && W.ents[k].d == &copDef[slot]) i = k;
  if (i < 0) { if (W.n >= MAX_ENTS) return; i = W.n++; }
  EntDef *d = &copDef[slot];
  memset(d, 0, sizeof *d);
  d->type = ENT_MOB; d->script = -1; d->x = (int)x; d->y = (int)z;
  d->condVar[0] = d->condVar[1] = d->condVar[2] = -1;
  snprintf(d->id, sizeof d->id, "cop%d", slot);
  snprintf(d->sprite, sizeof d->sprite, "gliniarz");
  Ent *e = &W.ents[i];
  memset(e, 0, sizeof *e);
  e->d = d; e->x = e->homeX = x; e->z = e->homeZ = z; e->vis = 1; e->enemyDef = ed;
  e->hostile = 1; e->cop = 1; e->hp = e->maxhp = ed >= 0 ? S.enemies[ed].hp : 40; e->state = 2;
  e->htype = human_find("gliniarz"); e->ang = atan2f(W.px - x, W.pz - z);
  copIdx[slot] = i; copCar[slot] = car;
}
/* ---------------------------------------------------------------- kontrola drogowa */
static void cop_walk(Ent *e, int slot, float tx, float tz, float v);
static int stop_car(void) { /* radiowóz prowadzący kontrolę */
  int b = -1; float bd = 1e9f;
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (i == car_player() || !cars_info(i, &c) || !c.cop || c.hp <= 0) continue; float d = (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz); if (d < bd) { bd = d; b = i; } }
  return b;
}
static void window_spot(float *x, float *z) { /* przy oknie kierowcy albo o krok od pieszego */
  CarInfo c; int i = car_player();
  if (i >= 0 && cars_info(i, &c)) { float fx = cosf(c.ang), fz = -sinf(c.ang); *x = c.x + fz * 1.02f + fx * 0.16f; *z = c.z - fx * 1.02f + fz * 0.16f; return; }
  float dx = W.px, dz = W.pz; if (copIdx[0] >= 0) { dx = W.ents[copIdx[0]].x - W.px; dz = W.ents[copIdx[0]].z - W.pz; } float l = sqrtf(dx * dx + dz * dz) + 1e-4f;
  *x = W.px + dx / l * 0.85f; *z = W.pz + dz / l * 0.85f;
}
static void ticket_done(int res) {
  if (!res) { L.minor = CR_THEFT; wyrok_note(CR_THEFT, WYK_POLICJA); law_flee(NULL); return; }
  L.stop = ST_WRACA; L.stopT = 0; L.stars = 0; L.pts = 0; L.quietT = 45; cars_window_look(0);
}
static int car_seed(void) { CarInfo c; return cars_info(car_player(), &c) ? (int)(c.type * 31 + c.col * 7) : 0; }
static void stop_update(float dt) {
  int sc = stop_car(), pc = car_player(); CarInfo c, me; memset(&me, 0, sizeof me);
  L.stopT += dt;
  if (sc < 0 || !cars_info(sc, &c)) { if (L.stopT > 9 || L.stop != ST_JEDZIE) { law_clear(); L.quietT = 20; } return; }
  if (pc >= 0) cars_info(pc, &me);
  float d = sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz)), v = pc >= 0 ? fabsf(me.speed) : 0;
  Ent *e = copIdx[0] >= 0 && !W.ents[copIdx[0]].dead ? &W.ents[copIdx[0]] : NULL;
  if (L.stop == ST_JEDZIE) {
    L.run += v * dt;
    if (L.stopT > 7 && v > 2.2f && (L.stopT > 17 || L.run > 95)) { law_flee("Nie zatrzymałeś się do kontroli!"); return; }
    if (v < 0.5f && d < 7.5f && fabsf(c.speed) < 0.6f && c.cop == 1) {
      static const int SD[2] = {1, -1}; /* od strony kierowcy, a gdy tam ściana, z drugiej */
      for (int s = 0; s < 2; s++) { float ox = c.x + sinf(c.ang) * -0.95f * SD[s], oz = c.z + cosf(c.ang) * -0.95f * SD[s]; if (world_solid_at(ox, oz)) continue; officer_out(0, sc, ox, oz); break; }
      if (copIdx[0] >= 0) { W.ents[copIdx[0]].state = 0; cars_cop_set(sc, 2); sfx_play_at(SFX_CARDOOR2, d); L.stop = ST_IDZIE; L.stopT = 0; }
    }
    return;
  }
  if (L.stop == ST_WRACA) {
    if (!e || L.stopT > 16) { law_clear(); return; }
    float tx = c.x - sinf(c.ang) * 0.95f, tz = c.z - cosf(c.ang) * 0.95f;
    e->state = 0;
    if ((tx - e->x) * (tx - e->x) + (tz - e->z) * (tz - e->z) < 0.45f * 0.45f) { sfx_play_at(SFX_CARDOOR2, d); law_clear(); return; }
    cop_walk(e, 0, tx, tz, 1.25f / 60);
    return;
  }
  if (!e) { law_clear(); return; }
  if (L.stop == ST_IDZIE || L.stop == ST_ROZMOWA) if (v > 1.4f || (pc < 0 && d > 13)) { law_flee("Ucieczka! Policja rusza w pościg"); return; }
  if (L.stop == ST_IDZIE) {
    float tx, tz; window_spot(&tx, &tz);
    float ex = tx - e->x, ez = tz - e->z, q = ex * ex + ez * ez;
    e->state = 0;
    if (q > 0.16f * 0.16f && !(L.stopT > 11 && q < 2.5f * 2.5f)) { cop_walk(e, 0, tx, tz, 1.25f / 60); if (L.stopT > 20) { law_clear(); L.quietT = 20; ui_toast("Patrol odjechał na wezwanie"); } return; }
    e->moving = 0; e->ang = atan2f(W.px - e->x, W.pz - e->z);
    if (pc < 0) W.yaw = atan2f(e->x - W.px, e->z - W.pz); else cars_window_look(1);
    L.stop = ST_ROZMOWA; L.stopT = 0;
    human_gesture(&e->an, human_clip("talk_explain"), 0);
    mandat_open(L.minor, L.mph, L.lim, pc >= 0 && me.own == 2 && (me.police || (car_seed() * 37 + H.day * 11) % 100 < 45), ticket_done);
    return;
  }
  /* rozmowa trwa w skrypcie; policjant patrzy na kierowcę */
  e->moving = 0; e->state = 0; e->ang = atan2f(W.px - e->x, W.pz - e->z);
}
int law_guards_out(int car, int n) {
  CarInfo c; int out = 0;
  if (!cars_info(car, &c)) return 0;
  L.fire = 1;
  for (int s = 0; s < 4 && out < n; s++) {
    float sd = s & 1 ? -0.95f : 0.95f, al = s < 2 ? 0.25f : -0.7f, ox = c.x + sinf(c.ang) * sd + cosf(c.ang) * al, oz = c.z + cosf(c.ang) * sd - sinf(c.ang) * al;
    if (world_solid_at(ox, oz)) continue;
    for (int k = 0; k < NCOP; k++) if (copIdx[k] < 0 || W.ents[copIdx[k]].dead) { officer_out(k, car, ox, oz); out++; break; }
  }
  if (out) sfx_play_at(SFX_CARDOOR2, 3);
  return out;
}
static void officers_update(void) {
  int foot = car_player() < 0;
  for (int i = 0; i < cars_count(); i++) {
    CarInfo c;
    if (!cars_info(i, &c) || !c.cop) continue;
    float dx = W.px - c.x, dz = W.pz - c.z, d = sqrtf(dx * dx + dz * dz);
    int mine = 0;
    for (int k = 0; k < NCOP; k++) if (copIdx[k] >= 0 && copCar[k] == i && !W.ents[copIdx[k]].dead) mine++;
    if (c.cop == 1 && foot && d < 9 && fabsf(c.speed) < 0.7f && !mine && world_los(c.x, c.z, W.px, W.pz)) { /* wyskakują z obu stron auta */
      int out = 0;
      for (int s = -1; s <= 1; s += 2) {
        float ox = c.x + sinf(c.ang) * 0.95f * s, oz = c.z + cosf(c.ang) * 0.95f * s;
        if (world_solid_at(ox, oz)) continue;
        for (int k = 0; k < NCOP; k++) if (copIdx[k] < 0 || W.ents[copIdx[k]].dead) { officer_out(k, i, ox, oz); out++; break; }
      }
      if (out) { cars_cop_set(i, 2); sfx_play_at(SFX_DOOR, d); }
    } else if (c.cop == 2 && !mine) cars_cop_set(i, d > 12 || !foot ? 1 : 2);
    else if (c.cop == 2 && (!foot || d > 16)) { /* uciekasz: wracają do wozu i ruszają w pościg */
      int left = 0;
      for (int k = 0; k < NCOP; k++) {
        if (copIdx[k] < 0 || copCar[k] != i) continue;
        Ent *e = &W.ents[copIdx[k]];
        if (e->dead) continue;
        float ex = c.x - e->x, ez = c.z - e->z;
        if (ex * ex + ez * ez < 1.5f * 1.5f || d > 45) { e->vis = 0; e->dead = 1; e->deadT = 0; copIdx[k] = -1; } else left++;
      }
      if (!left) { cars_cop_set(i, 1); sfx_play_at(SFX_DOOR, d); }
    }
  }
}
/* droga policjanta do celu: gdy zasłania ją radiowóz albo auto gracza, obchodzi je od bliższego końca */
static void cop_walk(Ent *e, int slot, float tx, float tz, float v) {
  int obst[2] = {copCar[slot], car_player()};
  for (int o = 0; o < 2; o++) {
    CarInfo c;
    if (obst[o] < 0 || !cars_info(obst[o], &c)) continue;
    float fx = cosf(c.ang), fz = -sinf(c.ang), ex = e->x - c.x, ez = e->z - c.z, gx = tx - c.x, gz = tz - c.z;
    float ex1 = ex * fx + ez * fz, ez1 = -ex * fz + ez * fx, gx1 = gx * fx + gz * fz, gz1 = -gx * fz + gz * fx, L1 = 1.4f;
    if (ex1 * ex1 + ez1 * ez1 > 3 * 3 || ez1 * gz1 >= 0 || fabsf(ex1) >= L1) continue;
    float t = ez1 / (ez1 - gz1), xc = ex1 + (gx1 - ex1) * t;
    if (fabsf(xc) >= L1) continue;
    float sx = xc + ex1 * 0.5f >= 0 ? L1 + 0.15f : -L1 - 0.15f, sz = ez1 > 0 ? fmaxf(ez1, 0.75f) : fminf(ez1, -0.75f);
    tx = c.x + fx * sx - fz * sz; tz = c.z + fz * sx + fx * sz;
    break;
  }
  combat_move(e, tx, tz, v);
}
/* 1 = ruch obsłużony tutaj; 0 = zwykła sztuczna inteligencja walki (strzela) */
int law_ent_update(Ent *e) {
  int slot = (int)(e->d - copDef);
  if (slot < 0 || slot >= NCOP) return 0;
  if (cars_is_captive()) return 0; /* konwój: broni się przed zasadzką */
  if (L.stop) return 1;            /* kontrola drogowa: prowadzi go stop_update */
  CarInfo c;
  int hasCar = copCar[slot] >= 0 && cars_info(copCar[slot], &c) && c.cop && c.hp > 0;
  float dx = W.px - e->x, dz = W.pz - e->z, d = sqrtf(dx * dx + dz * dz);
  if (L.held) { e->moving = 0; return 1; }
  if (hasCar && (car_player() >= 0 || d > 16)) { combat_move(e, c.x + sinf(c.ang) * 0.9f, c.z + cosf(c.ang) * 0.9f, 2.7f / 60); return 1; }
  if (L.fire && !law_hidden()) return 0; /* wymiana ognia */
  if (law_hidden()) { combat_move(e, L.lx + sinf(slot * 2.1f + W.time * 0.004f) * 4, L.lz + cosf(slot * 2.1f + W.time * 0.004f) * 4, 1.6f / 60); return 1; }
  e->shootT = 0;
  if (d > 0.62f) cop_walk(e, slot, W.px, W.pz, 2.45f / 60);
  else { e->moving = 0; e->ang = atan2f(dx, dz); }
  return 1;
}

/* ---------------------------------------------------------------- zatrzymanie i jego skutki */
static void arrest(void) {
  L.held = 1; L.cuff = 0;
  sfx_play(SFX_RELOAD);
  int s = script_find(L.stars >= 4 ? "s_areszt_3" : L.stars == 3 ? "s_areszt_2" : "s_areszt_1");
  cars_force_out();
  if (s >= 0) script_start(s, NULL); else law_script("jail");
}
static void warp_front(const char *map, int door) { /* przed drzwiami budynku miejskiego */
  MapDef *m = &S.maps[W.map];
  int mi = map_find(map);
  if (mi < 0) return;
  m = &S.maps[mi];
  int bx = -1, bz = -1, want = door;
  for (int i = 0; m->city && i < m->city->nb; i++) if (m->city->b[i].style == want) { bx = m->city->b[i].x; bz = m->city->b[i].z; 
      static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (int z = bz; z < bz + m->city->b[i].d; z++) for (int x = bx; x < bx + m->city->b[i].w; x++) if (m->tiles[z][x] == 'D')
        for (int k = 0; k < 4; k++) if (!tile_solid(m->tiles[z + D[k][1]][x + D[k][0]])) {
          W.trans = 1; W.tExact = 0; W.tMap = mi; W.tX = x + D[k][0]; W.tY = z + D[k][1];
          W.tDir = k == 0 ? DIR_DOWN : k == 1 ? DIR_UP : k == 2 ? DIR_RIGHT : DIR_LEFT;
          return;
        }
    }
}
void law_warp_police(void) { warp_front("miasto", BS_POLICE); }
static void pass_hours(int h) { clock_sleep_until((H.clock / 60 + h) % 24); }
void law_script(const char *what) {
  int st = L.stars ? L.stars : 1;
  char b[128];
  if (!strcmp(what, "free")) { law_clear(); wyrok_clear(); W.grace = 120; return; }
  if (!strcmp(what, "jail")) {
    if (script_has_bg() || script_active()) { law_clear(); if (script_has_bg()) { L.held = 0; mission_fail("Policja zgarnęła cię w trakcie roboty."); return; } }
    garage_impound();
    L.held = 0; law_clear();
    wyrok_start(st, 0);
    return;
  }
  if (!strcmp(what, "hospital")) {
    int bill = H.gold / 8 + 15;
    if (bill > H.gold) bill = H.gold;
    H.gold -= bill;
    garage_impound();
    law_clear();
    pass_hours(12);
    H.hp = H.mhp * 7 / 10;
    snprintf(b, sizeof b, "Szpital poskładał cię za $%d. Jest %s.", bill, clock_text());
    ui_toast(b);
    warp_front("miasto", BS_HOSPITAL);
  }
}
int law_player_down(void) {
  if (!L.stars || script_active() || world_enemies_alive() > 0 || S.maps[W.map].interior) return 0;
  H.hp = 1;
  cars_force_out();
  if (script_has_bg()) { law_clear(); mission_fail("Policja cię dopadła."); H.hp = H.mhp / 2; return 1; }
  { int st = L.stars; garage_impound(); law_clear(); wyrok_start(st, 1); }
  return 1;
}

/* ---------------------------------------------------------------- krok logiki */
void law_update(void) {
  const float dt = 1.0f / 60;
  if (L.crimeT > 0) L.crimeT -= dt;
  if (L.quietT > 0) L.quietT -= dt;
  if (L.held) { if (!script_running() && !W.trans) { L.held = 0; if (L.stars) law_clear(); } return; }
  if (wyrok_active()) return;
  if (L.pendT > 0 && (L.pendT -= dt) <= 0) { float p = L.pend; L.pend = 0; if (law_on()) add_pts(p, L.kind); }
  if (!L.stars && !L.stop) return;
  if (tycoon_mission_active() || world_enemies_alive() > 0) { law_clear(); return; } /* akcja albo misja: policja ma co innego na głowie */
  int inside = S.maps[W.map].interior;
  int seen = !inside && !W.ride && W.time % 6 == 0 ? cop_sees(W.px, W.gy, W.pz, 0) : -1;
  if (seen == 1) { L.lx = W.px; L.lz = W.pz; L.ly = W.gy; L.seenT = 0; L.searchT = 0; }
  else { L.seenT += dt; if (L.seenT > 1.5f) L.searchT += dt * (inside || W.ride ? 1.6f : 1); }
  if (L.seenT < 1.5f) { L.lx = W.px; L.lz = W.pz; L.ly = W.gy; } /* przez chwilę wiedzą, dokąd pobiegłeś */
  L.limit = 11 + 6.0f * L.stars;
  if (L.searchT > L.limit) { if (L.stop == ST_JEDZIE) { wyrok_note(CR_TICKET, WYK_POLICJA); ui_toast("Patrol spisał numery"); } else ui_toast("Zgubiłeś pościg"); law_clear(); wyrok_evaded(); sfx_play(SFX_OK); return; }
  if (inside) return;
  cars_chase(L.stars <= 1 ? 1 : L.stars + 1, L.lx, L.ly, L.lz);
  if (L.stop) stop_update(dt); else officers_update();
  /* syrena i strzały z najbliższego radiowozu */
  float nd = 1e9f, ncar = 1e9f;
  int ni = -1;
  for (int i = 0; i < cars_count(); i++) {
    CarInfo c;
    if (i == car_player() || !cars_info(i, &c) || !c.cop || c.hp <= 0) continue;
    float d = sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz));
    if (c.cop == 1 && d < nd) nd = d;
    if (d < ncar) { ncar = d; ni = i; }
  }
  if (nd < 60 && L.stop <= ST_JEDZIE && (L.sirenT -= dt) <= 0) { sfx_play_at(SFX_SIREN, nd * 0.45f); L.sirenT = 2.35f; }
  int pc = car_player();
  CarInfo me;
  if (L.stop) { L.cuff = 0; return; }
  if (pc >= 0 && L.fire && ni >= 0 && ncar < 13 && L.seenT < 0.5f && (L.shotT -= dt) <= 0 && cars_info(pc, &me)) {
    L.shotT = 1.7f - 0.2f * L.stars + rand() % 60 / 100.0f;
    sfx_play_at(SFX_PISTOL, ncar);
    if (rand() % 100 < 48) { cars_damage(pc, 3.5f); sfx_play(rand() % 3 ? SFX_HIT : SFX_GLASS); if (rand() % 4 == 0) world_hurt_player(5); }
  }
  /* zatrzymanie: policjant tuż obok albo stojące auto zablokowane radiowozem */
  int grab = 0;
  if (pc < 0) {
    for (int k = 0; k < NCOP; k++) {
      if (copIdx[k] < 0) continue;
      Ent *e = &W.ents[copIdx[k]];
      if (!e->dead && (e->x - W.px) * (e->x - W.px) + (e->z - W.pz) * (e->z - W.pz) < 0.85f * 0.85f) grab = 1;
    }
    if (L.fire) grab = 0; /* po strzałach nikt nie podchodzi z kajdankami */
  } else if (cars_info(pc, &me) && fabsf(me.speed) < 0.7f && ncar < 3.6f) grab = 1;
  L.cuff = CLAMP(L.cuff + (grab ? dt / (pc < 0 ? 1.4f : 2.6f) : -dt * 0.8f), 0, 1);
  if (L.cuff >= 1 && !script_running() && !W.trans) arrest();
}

/* ---------------------------------------------------------------- HUD */
void law_draw_hud(float y) {
  float a = kxu_to(kxu_id("hud-gwiazdy", 0), L.stars ? 1 : 0, 0, 8);
  if (a < 0.02f) return;
  int hid = law_hidden(), blink = hid && ((g_frame / 18) & 1);
  float xr = UI_W - 40;
  for (int k = 0; k < 5; k++) { /* odznaki: zapalają się po kolei z lekkim odbiciem */
    float on = kxu_to(kxu_id("hud-gwiazdy", 1 + k), k < L.stars ? 1 : 0, 0, 9), sz = 25 + 9 * on * (1 - on) * 4, x = xr - (4 - k) * 30 - 14;
    u32 c = kxu_mix(0x5A1A130E, blink ? 0xFF8A743C : 0xFFFFCB4E, on);
    d2_text_c(FONT_SANS, sz, x, y + 14 - sz * 0.62f, "\xe2\x98\x85", kxu_a(c, a));
  }
  if (hid) {
    kxu_meter(xr - 148, y + 36, 148, 4, 1 - L.searchT / fmaxf(1, L.limit), 0, kxu_a(UI_BLUE, a));
    d2_text_r(FONT_SANS, 15, xr, y + 42, "Szukają cię. Nie daj się zobaczyć", kxu_a(UI_BLUE, a));
  }
  if (L.stop == ST_JEDZIE) {
    float by = UI_H * 0.64f;
    kxu_caps_c(FONT_BOLD, 17, UI_W / 2, by - 26, "Patrol każe ci zjechać", 0.12f, UI_GOLD);
    d2_text_c(FONT_SANS, 15, UI_W / 2, by - 4, car_player() >= 0 ? "Zatrzymaj auto przy krawężniku i poczekaj w środku" : "Zaczekaj na policjanta", UI_CREAM);
    kxu_meter(UI_W / 2 - 110, by + 22, 220, 4, 1 - fminf(1, L.stopT / 17), 0, UI_GOLD);
  }
  if (L.cuff > 0.02f) {
    float by = UI_H * 0.64f;
    kxu_caps_c(FONT_BOLD, 17, UI_W / 2, by - 26, car_player() >= 0 ? "Zatrzymują cię! Gaz do dechy!" : "Zatrzymują cię! Uciekaj!", 0.1f, UI_RED);
    kxu_meter(UI_W / 2 - 150, by + 4, 300, 8, L.cuff, 15, UI_RED);
  }
}
/* radiowozy i obszar poszukiwań na minimapie */
void law_blips(float cx, float cy, float ts, float ca, float sa, float lim) {
  float ox, oz;
  for (int k = 0, r; (r = garage_marker(k, &ox, &oz)) != 0; k++) { /* własne auta */
    if (r < 0) continue;
    float wx = ox - W.px, wz = oz - W.pz, sx = -(wx * ca - wz * sa) * ts, sy = -(wx * sa + wz * ca) * ts, l = sqrtf(sx * sx + sy * sy);
    if (l > lim) { sx *= lim / l; sy *= lim / l; }
    d2_rrect(cx + sx - 6, cy + sy - 4.5f, 12, 9, 3, 0xC0000000);
    d2_rrect(cx + sx - 4.5f, cy + sy - 3, 9, 6, 2, 0xFF6AD08A);
  }
  if (!L.stars) return;
  for (int i = 0; i < cars_count(); i++) {
    CarInfo c;
    if (i == car_player() || !cars_info(i, &c) || !c.cop || c.hp <= 0) continue;
    float wx = c.x - W.px, wz = c.z - W.pz, sx = -(wx * ca - wz * sa) * ts, sy = -(wx * sa + wz * ca) * ts, l = sqrtf(sx * sx + sy * sy);
    if (l > lim) { sx *= lim / l; sy *= lim / l; }
    int on = (g_frame / 12 + i) & 1;
    d2_circle(cx + sx, cy + sy, 6.5f, 0xC0000000);
    d2_circle(cx + sx, cy + sy, 5, on ? 0xFFF04848 : 0xFF4888F0);
  }
}

void law_debug(void) {
  fprintf(stderr, "law: kontrola %d (%.1fs) ogień %d stars %d pts %.0f pend %.0f seenT %.1f searchT %.1f cuff %.2f held %d | gracz %.1f %.1f hp %d auto %d\n", L.stop, L.stopT, L.fire, L.stars, L.pts, L.pend, L.seenT, L.searchT, L.cuff, L.held, W.px, W.pz, H.hp, car_player());
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (cars_info(i, &c) && c.cop) fprintf(stderr, "  radiowóz %d stan %d (%.1f, %.1f) d %.1f v %.1f hp %.0f\n", i, c.cop, c.x, c.z, sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz)), c.speed, c.hp); }
  for (int k = 0; k < NCOP; k++) if (copIdx[k] >= 0) { Ent *e = &W.ents[copIdx[k]]; fprintf(stderr, "  policjant %d (%.1f, %.1f) d %.1f hp %d %s\n", k, e->x, e->z, sqrtf((e->x - W.px) * (e->x - W.px) + (e->z - W.pz) * (e->z - W.pz)), e->hp, e->dead ? "padł" : ""); }
}
void law_face(void) { /* test: spójrz na najbliższego policjanta albo radiowóz */
  float b = 1e9f, bx = 0, bz = 0;
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (cars_info(i, &c) && c.cop) { float d = (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz); if (d < b) { b = d; bx = c.x; bz = c.z; } } }
  if (b < 1e8f) { W.yaw = atan2f(bx - W.px, bz - W.pz); W.pitch = -0.05f; }
}
