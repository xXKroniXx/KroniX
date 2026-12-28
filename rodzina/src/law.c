/* Policja: przestępstwa i świadkowie, poziom poszukiwania (0–5 odznak), pościg radiowozów (jazda w vehicle.c), kontrola drogowa, rysopis;
 * policjanci na nogach i samo zatrzymanie w patrol.c, dalszy ciąg (dowody, wyrok, konwój, więzienie) w wyrok.c.
 * Wykroczenie drogowe to jedna gwiazdka: patrol każe zjechać i wypisuje mandat. Poważniejsze sprawy to pościg,
 * ale policja sięga po broń dopiero wtedy, gdy gracz pierwszy strzeli (L.fire).
 * Punkty P sumują przewinienia; progi zamieniają je na odznaki. Dopóki nikt nie widzi gracza, biegnie czas
 * poszukiwań — po nim pościg się kończy. */
#include "engine.h"
#include "auta_int.h"
#include "law_int.h"
#include "kx_ui.h"
#include "town_int.h"

static const float PTS[CR_COUNT] = {14, 20, 32, 16, 9, 10, 34, 45, 18, 10, 10, 10, 10, 15, 0, 0, 0}; /* ucieczka przed mandatem to jedna odznaka, nie dwie */
static const char *CNAME[CR_COUNT] = {"kradzież auta", "napad na kierowcę", "kradzież radiowozu", "potrącenie", "strzały", "staranowany radiowóz", "atak na policjanta", "zabójstwo policjanta", "włamanie", "przekroczenie prędkości", "przejazd na czerwonym", "stłuczka", "jazda po chodniku", "ucieczka przed patrolem", "niezapłacony mandat", "próba przekupstwa", "ucieczka z konwoju"};
const char *law_crime_name(int k) { return CNAME[CLAMP(k, 0, CR_COUNT - 1)]; }
static const float LIMIT[5] = {10, 34, 68, 110, 170};
Law L;
static struct { int look; float t, seen; } hot; /* auto z listy: patrole znają typ i lakier */
static int car_look(void) { return drive >= 0 ? cars[drive].type * NCOL + cars[drive].col + 1 : 0; }

int law_stars(void) { return L.stars; }
int law_hidden(void) { return L.stars > 0 && L.seenT > 1.5f; }
int law_stopping(void) { return L.stop; }
int law_on(void) { return !wyrok_active() && S.nregions > 0 && !tycoon_mission_active() && world_enemies_alive() == 0 && g_autoplay < 2; }
void law_clear(void) {
  float q = L.quietT; int h = L.held;
  if (L.stop) cars_window_look(0);
  if (L.stars || L.stop) patrol_calm();
  memset(&L, 0, sizeof L); L.quietT = q; L.held = h && patrol_scene();
  L.slot = -1; cars_chase(0, 0, 0, 0);
}
void law_map_changed(void) { patrol_reset(); }

/* czy policja widzi gracza (radiowóz do 26 kafli, policjant pieszo do 15). Kto zniknął im z oczu i zmienił auto albo przesiadł się na
 * piechotę, nie pasuje do rysopisu: poznają go dopiero z bliska */
static float disguise(void) {
  float k = 1; if (L.stars && L.seenT > 2.5f && car_look() != L.look) k *= 0.45f;
  if (drive < 0) { if (W.crouch > 0.6f) k *= 0.62f; if (g_nightK > 0.6f) k *= 0.8f; }
  return k;
}
static float blindT; void law_blind(float s) { blindT = s; } /* testy: przez chwilę nikt nie widzi gracza */
static int cop_sees(float x, float y, float z, int patrol) {
  if (blindT > 0) return 0;
  float dg = patrol ? 1 : disguise();
  for (int i = 0; i < cars_count(); i++) {
    CarInfo c;
    if (i == car_player() || !cars_info(i, &c) || !c.police || c.hp <= 0 || !(c.cop || (patrol && c.ai)) || (patrol_out(i, 0) && c.cop != 3)) continue;
    float dx = c.x - x, dz = c.z - z, d2 = dx * dx + dz * dz, r = (c.cop ? 21 + 0.8f * L.stars : 17) * dg;
    if (d2 < r * r && fabsf(c.y - y) < 6 && world_los(c.x, c.z, x, z) && plyw_seen(c.x, c.z)) return 1;
  }
  return patrol_sees(x, z, dg) || (patrol && people_cop_sees(x, z, 15));
}
void law_fire(void) { if (!L.fire) { L.fire = 1; patrol_arm(); if (L.stars) ui_toast("Padły strzały. Policja odpowiada ogniem!"); } }
void law_add_pts(float p, int kind) {
  if (L.stop && !law_minor(kind)) { L.stop = 0; cars_chase_soft(0); cars_window_look(0); }
  L.pts = fminf(L.pts + p, 230);
  int s = 0;
  while (s < 5 && L.pts >= LIMIT[s]) s++;
  if (s > L.stars) {
    int first = !L.stars;
    L.stars = s; L.kind = kind;
    L.lx = W.px; L.lz = W.pz; L.ly = W.gy;
    L.seenT = L.searchT = 0; L.look = car_look();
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
    law_add_pts(PTS[kind], kind);
    return;
  }
  if (kind == CR_SHOT && L.crimeT > 0) return; /* seria strzałów to jedno zgłoszenie na chwilę */
  if (kind == CR_SHOT || kind == CR_RAM) { if (L.crimeT > 0) return; L.crimeT = 1.6f; }
  int cop = cop_sees(x, W.gy, z, 1), direct = kind == CR_RAM || kind == CR_COPHIT || kind == CR_COPKILL || kind == CR_COPCAR || kind == CR_FLEE;
  int wit = cop || direct ? 0 : streetlife_witness(x, z, kind == CR_SHOT ? 26 : 14);
  if ((cop || direct) && kind != CR_SPEED) people_cop_take(x, z, L.stars ? 9 : 16); /* dzielnicowy rusza na piechotę i gwiżdże */
  wyrok_note(kind, cop || direct ? WYK_POLICJA : wit || kind == CR_CARJACK ? WYK_SWIADEK : WYK_NIC);
  if (kind == CR_COPKILL || (kind == CR_SHOT && (cop || L.stars))) law_fire();
  if (cop || direct || (L.stars > 0 && wit)) { law_add_pts(PTS[kind], kind); return; }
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
  law_add_pts(PTS[CR_FLEE], CR_FLEE);
  if (msg) ui_toast(msg);
  return 1;
}

void law_report(int kind, float delay) { if (!law_on() || L.held) return; if (L.pendT <= 0) L.pendT = delay; L.pend += PTS[kind]; L.kind = kind; }
void law_wanted(int stars) { if (stars > 0) { L.held = 0; law_add_pts(LIMIT[CLAMP(stars, 1, 5) - 1] + 1 - L.pts, CR_SHOT); } }

/* ---------------------------------------------------------------- kontrola drogowa */
static int stop_car(void) { /* radiowóz prowadzący kontrolę */
  int b = -1; float bd = 1e9f;
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (i == car_player() || !cars_info(i, &c) || !c.cop || c.hp <= 0) continue; float d = (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz); if (d < bd) { bd = d; b = i; } }
  return b;
}
static void window_spot(float *x, float *z) { /* przy oknie kierowcy albo o krok od pieszego */
  CarInfo c; int i = car_player();
  if (i >= 0 && cars_info(i, &c)) { float fx = cosf(c.ang), fz = -sinf(c.ang); *x = c.x + fz * 1.02f + fx * 0.16f; *z = c.z - fx * 1.02f + fz * 0.16f; return; }
  float dx = W.px, dz = W.pz; Ent *q = patrol_ent(L.slot); if (q) { dx = q->x - W.px; dz = q->z - W.pz; } float l = sqrtf(dx * dx + dz * dz) + 1e-4f;
  *x = W.px + dx / l * 0.85f; *z = W.pz + dz / l * 0.85f;
}
static void ticket_free(void) { L.stop = ST_WRACA; L.stopT = 0; L.stars = 0; L.pts = 0; L.quietT = 45; cars_window_look(0); patrol_back(L.slot); }
static void stolen(void) { L.minor = CR_THEFT; wyrok_note(CR_THEFT, WYK_POLICJA); law_flee(NULL); }
/* co jest w kufrze: alkohol, broń, łupy; policjant z drogówki czasem chce zajrzeć */
static int contraband(const Car *c, int *wpn) {
  static int id[8], got; if (!got) { static const char *const N[8] = {"whisky", "gin", "lup_bizuteria", "lup_zegarek", "lup_srebra", "lup_futro", "naboje_t", "naboje_s"}; got = 1; for (int i = 0; i < 8; i++) id[i] = item_find(N[i]); }
  int n = 0; *wpn = c->tr.wpn[WPN_SHOTGUN] + c->tr.wpn[WPN_TOMMY];
  for (int k = 0; k < TRUNK_N; k++) for (int i = 0; i < 8; i++) if (c->tr.it[k].n > 0 && c->tr.it[k].id == id[i]) n += c->tr.it[k].n;
  return n + *wpn * 3;
}
static int bribe; static void ask_trunk(const char *t);
static void trunk_take(Car *c) { /* zajęte jako dowód */
  static const char *const N[8] = {"whisky", "gin", "lup_bizuteria", "lup_zegarek", "lup_srebra", "lup_futro", "naboje_t", "naboje_s"};
  for (int k = 0; k < TRUNK_N; k++) for (int i = 0; i < 8; i++) if (c->tr.it[k].n > 0 && c->tr.it[k].id == item_find(N[i])) c->tr.it[k].n = 0;
  c->tr.wpn[WPN_SHOTGUN] = c->tr.wpn[WPN_TOMMY] = 0;
}
static void found_cb(int k) {
  if (drive < 0) { ticket_free(); return; }
  Car *c = &cars[drive];
  if (k == 0) { H.gold -= bribe; sfx_play(SFX_CHEST); people_say("POSTERUNKOWY, DROGÓWKA", "Koc, dwa koce i lewarek. Wszystko w porządku. Szerokiej drogi."); ticket_free(); return; }
  if (k == 1) { trunk_take(c); wyrok_note(CR_TICKET, WYK_POLICJA); ui_toast("Policjant zabrał towar z bagażnika"); people_say("POSTERUNKOWY, DROGÓWKA", "Dowód rzeczowy. Pewnie dziś wieczorem wyparuje. Jedź pan."); ticket_free(); return; }
  law_flee("Ruszył z piskiem opon! Policja za tobą"); law_add_pts(8, CR_FLEE);
}
static void trunk_cb(int k) {
  if (drive < 0) { ticket_free(); return; }
  if (k == 0) { L.stop = ST_BAGAZ; L.stopT = 0; cars_window_look(0); return; }
  if (k == 1) { H.gold -= bribe; sfx_play(SFX_CHEST); people_say("POSTERUNKOWY, DROGÓWKA", "Właśnie. Po co się schylać. Miłego dnia."); ticket_free(); return; }
  int fame = tycoon_active() ? tycoon_fame() : 0;
  if (rand() % 100 < 45 + fame / 3) { people_say("POSTERUNKOWY, DROGÓWKA", "Nakaz... Prawnik się znalazł. Jedź pan, zanim zmienię zdanie."); ticket_free(); return; }
  L.stop = ST_BAGAZ; L.stopT = 0; cars_window_look(0); people_say("POSTERUNKOWY, DROGÓWKA", "Nakaz mam przypięty do pałki. Siedzieć i ręce na kierownicę.");
}
static void ask_trunk(const char *t) {
  static char o1[80]; const char *o[3] = {"Proszę bardzo, niech pan patrzy.", o1, "A nakaz pan ma?"}; bribe = 12 + (H.day > 5 ? 8 : 0);
  snprintf(o1, sizeof o1, "Szkoda pańskiego munduru. ($%d)", bribe);
  script_ask("Posterunkowy", patrol_ent(L.slot) ? patrol_ent(L.slot)->htype : human_find("gliniarz"), t, o, 1u | (unsigned)(H.gold >= bribe) << 1 | 4u, 3, trunk_cb);
}
int law_stay_in(void) {
  static int t = -9999, m; if (L.stop < ST_IDZIE || L.stop == ST_WRACA) return 1;
  int q = W.time - m; m = W.time; if (q >= 0 && q < 45) return 0; /* klepanie E po rozmowie to nie ucieczka */
  if (W.time - t < 240) return 1;
  t = W.time; people_say("POSTERUNKOWY, DROGÓWKA", "Proszę zostać w wozie!"); ui_toast("Naciśnij jeszcze raz, żeby wysiąść i uciekać"); return 0;
}
static int forceTrunk; void law_trunk(void) { forceTrunk = 1; } /* testy: na pewno zajrzy do bagażnika */
static void ticket_done(int res) {
  if (!res) { stolen(); return; }
  if (drive >= 0 && !car_open(cars[drive].type) && cars[drive].type != VT_SPECIAL && !g_autoplay && (rand() % 100 < 26 || forceTrunk)) { forceTrunk = 0; L.warn = 9; L.stop = ST_ROZMOWA; L.stopT = 0; return; } /* jeszcze jedno pytanie */
  ticket_free();
}
static int car_seed(void) { CarInfo c; return cars_info(car_player(), &c) ? (int)(c.type * 31 + c.col * 7) : 0; }
static void stop_update(float dt) {
  int sc = stop_car(), pc = car_player(); CarInfo c, me; memset(&me, 0, sizeof me);
  L.stopT += dt;
  if (sc < 0 || !cars_info(sc, &c)) { if (L.stopT > 9 || L.stop != ST_JEDZIE) { law_clear(); L.quietT = 20; } return; }
  if (pc >= 0) cars_info(pc, &me);
  float d = sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz)), v = pc >= 0 ? fabsf(me.speed) : 0;
  Ent *e = patrol_ent(L.slot);
  if (L.stop == ST_JEDZIE) {
    static const char *const SAY[3] = {"Zjedź na bok! Do krawężnika!", "Zatrzymaj wóz! Natychmiast!", "Ostatni raz mówię! Stawaj!"};
    L.run += v * dt;
    if (d < 13 && L.warn < 3 && L.stopT > 0.8f + L.warn * 5.0f && (v > 0.7f || !L.warn)) { patrol_bark(-1, SAY[L.warn], 0); L.warn++; }
    if (L.stopT > 7 && v > 2.2f && (L.stopT > 17 || L.run > 95)) { law_flee("Nie zatrzymałeś się do kontroli!"); return; }
    if (v < 0.5f && d < 7.5f && fabsf(c.speed) < 0.6f && c.cop == 1) {
      int k = patrol_exit(sc, 0, O_STOP); if (k < 0) k = patrol_exit(sc, 1, O_STOP);
      if (k >= 0) { L.slot = k; cars_cop_set(sc, 2); L.stop = ST_IDZIE; L.stopT = 0; L.warn = 0; }
    }
    return;
  }
  if (L.stop == ST_WRACA) { if (patrol_free(L.slot) || L.stopT > 30) { law_clear(); } return; }
  if (!e) { if (patrol_free(L.slot) || L.stopT > 8) law_clear(); return; } /* jeszcze wysiada */
  if (L.stop != ST_BAGAZ || L.stopT < 6) if (v > 1.4f || (pc < 0 && d > 13)) { law_flee("Ucieczka! Policja rusza w pościg"); return; }
  if (L.stop == ST_IDZIE) {
    float tx, tz; window_spot(&tx, &tz);
    float ex = tx - e->x, ez = tz - e->z, q = ex * ex + ez * ez;
    if (q > 0.16f * 0.16f && !(L.stopT > 11 && q < 2.5f * 2.5f)) { patrol_walk(L.slot, tx, tz, 1.25f); if (L.stopT > 20) { law_clear(); L.quietT = 20; ui_toast("Patrol odjechał na wezwanie"); } return; }
    e->moving = 0; e->ang = atan2f(W.px - e->x, W.pz - e->z);
    if (pc < 0) W.yaw = atan2f(e->x - W.px, e->z - W.pz); else cars_window_look(1);
    L.stop = ST_ROZMOWA; L.stopT = 0;
    human_gesture(&e->an, human_clip("talk_explain"), 0);
    mandat_open(L.minor, L.mph, L.lim, pc >= 0 && me.own == 2 && (me.police || (car_seed() * 37 + H.day * 11) % 100 < 45), ticket_done);
    return;
  }
  if (L.stop == ST_BAGAZ) { /* obchodzi auto, podnosi klapę, zagląda */
    if (pc < 0) { law_flee("Ucieczka! Policja rusza w pościg"); return; }
    Car *m = &cars[pc]; V3 w = car_to_world(m, v3(-VS[m->type].L - 0.42f, 0, 0.05f)); { if (d < VS[m->type].L + VS[VT_POLICE].L + 0.72f) w = car_to_world(m, v3(-VS[m->type].L - 0.10f, 0, -VS[m->type].W - 0.24f)); } /* ciasno z tyłu: sięga z boku */
    float ex = w.x - e->x, ez = w.z - e->z;
    static float look; if (L.stopT < 0.05f) look = 0;
    if (look <= 0 && ex * ex + ez * ez > 0.03f && L.stopT < 12) { patrol_walk(L.slot, w.x, w.z, 1.25f); return; }
    e->moving = 0; { float a = atan2f(m->x - e->x, m->z - e->z), da = a - e->ang; while (da > PI_F) da -= 2 * PI_F; while (da < -PI_F) da += 2 * PI_F; e->ang += CLAMP(da, -0.1f, 0.1f); }
    if (look <= 0) { auto_open(m, DR_TRUNK, 1); sfx_play_at(SFX_CARDOOR, 2); human_gesture(&e->an, human_clip("car_open"), 1); }
    look += dt; if (look < 2.6f) return;
    look = 0; auto_open(m, DR_TRUNK, 0); sfx_play_at(SFX_CARDOOR2, 2);
    int wp, n = contraband(m, &wp);
    if (!n) { people_say("POSTERUNKOWY, DROGÓWKA", "Czysto. Aż podejrzanie czysto. Szerokiej drogi."); ticket_free(); return; }
    static char o0[80]; const char *o[3] = {o0, "Pierwszy raz to widzę. Proszę zabrać.", "(Gaz do dechy)"}; bribe = 15 + n * 7 + wp * 25;
    snprintf(o0, sizeof o0, "Połowa dla pana komendanta. ($%d)", bribe); L.stop = ST_ROZMOWA; L.stopT = 0;
    script_ask("Posterunkowy", e->htype, wp ? "Długa broń pod kocem. Na kaczki, co? W środku miasta?" : "No, no. Lekarstwo na kaszel? Skrzynkami?", o, (unsigned)(H.gold >= bribe) | 2u | 4u, 3, found_cb);
    return;
  }
  /* rozmowa trwa w skrypcie; policjant patrzy na kierowcę */
  e->moving = 0; e->ang = atan2f(W.px - e->x, W.pz - e->z);
  if (L.warn == 9 && !script_running() && L.stopT > 0.3f) { L.warn = 0; ask_trunk("Jeszcze jedno. Co wieziemy w bagażniku?"); }
}
int law_guards_out(int car, int n) {
  CarInfo c; int out = 0;
  if (!cars_info(car, &c)) return 0;
  L.fire = 1;
  for (int s = 0; s < 4 && out < n; s++) {
    float sd = s & 1 ? -0.95f : 0.95f, al = s < 2 ? 0.25f : -0.7f, ox = c.x + sinf(c.ang) * sd + cosf(c.ang) * al, oz = c.z + cosf(c.ang) * sd - sinf(c.ang) * al;
    if (world_solid_at(ox, oz)) continue;
    if (patrol_spawn(car, ox, oz, O_FIGHT) >= 0) out++;
  }
  if (out) sfx_play_at(SFX_CARDOOR2, 3);
  return out;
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
static int jailSt = 1;
void law_jail_now(void) { garage_impound(); int st = jailSt; L.held = 0; law_clear(); wyrok_start(st, 0); }
void law_script(const char *what) {
  jailSt = L.stars ? L.stars : 1;
  char b[128];
  if (!strcmp(what, "free")) { patrol_release(); L.held = 0; law_clear(); wyrok_clear(); W.grace = 120; return; }
  if (!strcmp(what, "jail")) {
    if (script_has_bg()) { patrol_release(); L.held = 0; law_clear(); mission_fail("Policja zgarnęła cię w trakcie roboty."); return; }
    if (!patrol_jail()) law_jail_now();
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
static void hot_update(float dt) { /* auto, którym uciekłeś, przez kilka godzin jest na liście: patrol z bliska je pozna */
  if (hot.t <= 0) return;
  if ((hot.t -= dt) <= 0 || L.stars || L.stop) { if (hot.t <= 0) hot.look = 0; hot.seen = 0; return; }
  if (car_look() != hot.look || !law_on() || script_active()) { hot.seen = 0; return; }
  if (W.time % 10) return;
  int near_ = 0; for (int i = 0; i < cars_count(); i++) { CarInfo c; if (i == drive || !cars_info(i, &c) || !c.police || !c.ai || c.hp <= 0) continue; float dx = c.x - W.px, dz = c.z - W.pz; if (dx * dx + dz * dz < 11 * 11 && world_los(c.x, c.z, W.px, W.pz)) near_ = 1; }
  hot.seen = near_ ? hot.seen + 10 / 60.0f : fmaxf(0, hot.seen - 0.1f);
  if (hot.seen > 1.6f) { hot.seen = 0; hot.look = 0; hot.t = 0; ui_toast("Patrol rozpoznał wóz z listy!"); wyrok_note(CR_FLEE, WYK_POLICJA); law_add_pts(LIMIT[0] + 6, CR_FLEE); }
}
/* jest tu już jakiś radiowóz albo funkcjonariusz (w pobliżu ostatniego znanego miejsca) */
static int cop_there(void) {
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (i != car_player() && cars_info(i, &c) && c.cop && c.hp > 0 && (c.x - L.lx) * (c.x - L.lx) + (c.z - L.lz) * (c.z - L.lz) < 30 * 30) return 1; }
  return patrol_near(L.lx, L.lz, 30) > 0;
}
void law_update(void) {
  const float dt = 1.0f / 60;
  if (L.crimeT > 0) L.crimeT -= dt;
  if (L.quietT > 0) L.quietT -= dt;
  if (blindT > 0) blindT -= dt;
  patrol_update(dt); if (g_mode != MODE_WORLD) return;
  hot_update(dt);
  if (L.held) { if (!patrol_scene() && !script_running() && !W.trans) { L.held = 0; if (L.stars) law_clear(); } return; }
  if (wyrok_active()) return;
  if (L.pendT > 0 && (L.pendT -= dt) <= 0) { float p = L.pend; L.pend = 0; if (law_on()) law_add_pts(p, L.kind); }
  if (!L.stars && !L.stop) return;
  if (tycoon_mission_active() || world_enemies_alive() > 0) { law_clear(); return; } /* akcja albo misja: policja ma co innego na głowie */
  int inside = S.maps[W.map].interior;
  int seen = !inside && !W.ride && W.time % 6 == 0 ? cop_sees(W.px, W.gy, W.pz, 0) : -1;
  if (patrol_raid()) seen = 1; /* wiedzą, w którym budynku siedzisz */
  if (seen == 1) { if (L.seenT > 2.5f && L.stars && car_look() != L.look) ui_toast("Rozpoznali cię!"); L.look = car_look(); L.lx = W.px; L.lz = W.pz; L.ly = W.gy; L.seenT = 0; L.searchT = 0; }
  else if (patrol_surrender() && !inside) { L.lx = W.px; L.lz = W.pz; L.ly = W.gy; L.seenT += dt; } /* stoi z rękami w górze: czeka na nich, a ludzie na ulicy pokazują, gdzie */
  else { L.seenT += dt; if (L.seenT > 1.5f) L.searchT += dt * (inside || W.ride ? 1.6f : cop_there() ? 1 : 0.6f); } /* zegar poszukiwań rusza na dobre, gdy ktoś dojedzie na miejsce */
  if (L.seenT < 1.5f) { L.lx = W.px; L.lz = W.pz; L.ly = W.gy; } /* przez chwilę wiedzą, dokąd pobiegłeś */
  L.limit = 8 + 3.6f * L.stars;
  if (L.searchT > L.limit) { if (L.stop == ST_JEDZIE) { wyrok_note(CR_TICKET, WYK_POLICJA); ui_toast("Patrol spisał numery"); } else { ui_toast(drive >= 0 && L.look ? "Zgubiłeś pościg. Numery wozu trafiły na listę" : "Zgubiłeś pościg"); if (L.look && L.stars >= 2) { hot.look = L.look; hot.t = 300; } }
    law_clear(); wyrok_evaded(); sfx_play(SFX_OK); return; }
  if (inside) return;
  cars_chase(L.stars < 1 ? 1 : L.stars, L.lx, L.ly, L.lz);
  if (L.stop) stop_update(dt);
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
  if (L.stop) return;
  if (pc >= 0 && L.fire && ni >= 0 && ncar < 13 && L.seenT < 0.5f && (L.shotT -= dt) <= 0 && cars_info(pc, &me)) {
    L.shotT = 2.2f - 0.2f * L.stars + rand() % 60 / 100.0f;
    int q = rand() % 100; V3 mz; float yw;
    if (cars_seat(ni, 1, &mz, &yw) && !patrol_out(ni, 1) && !cars[ni].noPass) { /* partner strzela przez okno: najczęściej w karoserię, czasem w kierowcę albo w oponę */
      sfx_play_at(SFX_PISTOL, ncar); Car *k = &cars[ni]; V3 l = car_to_local(k, v3(W.px, W.gy, W.pz)); mz = car_to_world(k, v3(CAB[k->type].b + 0.34f, CAB[k->type].y + EYE_Y, (l.z > 0 ? 1 : -1) * (VS[k->type].W + 0.10f)));
      pocisk_from_car(ni); pocisk_at_car(mz, pc, q < 32 ? 2 : q < 40 ? 1 : 0, q < 32 ? 0.55f : 0.5f, WPN_PISTOL, 12, 1, -1); pocisk_from_car(-1);
    }
  }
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
  fprintf(stderr, "law: kontrola %d (%.1fs) ogień %d stars %d pts %.0f pend %.0f seenT %.1f searchT %.1f warn %d held %d | gracz %.1f %.1f hp %d auto %d\n", L.stop, L.stopT, L.fire, L.stars, L.pts, L.pend, L.seenT, L.searchT, L.warn, L.held, W.px, W.pz, H.hp, car_player());
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (cars_info(i, &c) && c.cop) fprintf(stderr, "  radiowóz %d stan %d (%.1f, %.1f) d %.1f v %.1f hp %.0f\n", i, c.cop, c.x, c.z, sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz)), c.speed, c.hp); }
  patrol_debug();
}
void law_face(void) {
  { int b = -1; float bd = 1e9f; for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (!e) continue; float dx = e->x - W.px, dz = e->z - W.pz, d = dx * dx + dz * dz; if (d < bd) { bd = d; b = k; } } if (b >= 0) { Ent *e = patrol_ent(b); W.yaw = atan2f(e->x - W.px, e->z - W.pz); W.pitch = -0.05f; return; } } /* test: spójrz na najbliższego policjanta albo radiowóz */
  float b = 1e9f, bx = 0, bz = 0;
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (cars_info(i, &c) && c.cop) { float d = (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz); if (d < b) { b = d; bx = c.x; bz = c.z; } } }
  if (b < 1e8f) { W.yaw = atan2f(bx - W.px, bz - W.pz); W.pitch = -0.05f; }
}
void law_block(float dist) { patrol_test_block(dist); }
