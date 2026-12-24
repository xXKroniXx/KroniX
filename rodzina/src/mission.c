/* Misje w świecie 3D: cele (dojedź, zaparkuj, śledź, zatrzymaj, zgub policję), licznik czasu, skradanie, rozmowy w tle
 * podczas jazdy, punkty kontrolne, karty tytułowe, kamera scen oraz zamki szyfrowe i zegary (rzemiosło bohatera).
 * Polecenia skryptów opisuje MI_NAMES; skrypt czeka, a gracz normalnie chodzi, jeździ i wchodzi do lokali. */
#include "engine.h"
#include "kx_prof.h"
#include <string.h>

const char *MI_NAMES[MI_COUNT] = {"reach", "park", "board", "mcar", "npccar", "tail", "wreck", "losecops", "wanted", "timer", "guard", "stealth", "sub", "waitsub",
  "checkpoint", "failed", "title", "time", "weather", "ride", "cam", "safe", "setclock", "dismiss", "survive", "crew"};

#define NSUB 24
static struct {
  int goal, skip;                      /* MI_* albo -1; skip: test pomija cel */
  int label, jump;                     /* etykieta porażki celu; etykieta, do której skaczemy */
  int map, npcGoal; float gx, gz, gr;
  const char *text;
  /* auto gracza przydzielone na misję */
  int car, cType, cCol; float cx, cz, cang, chp; int cUsed;
  /* auto fabularne: śledzone albo ścigane */
  int npc; float farT, nearT, hp0, maxD, shotT, px, pz;
  int timerOn, timerLabel; float timer, timer0;
  int stealth, stealthLabel, roam;
  float survive;
  int t;                               /* klatki od początku celu */
  const char *t1, *t2;                 /* karta tytułowa */
  /* sejf / zegar */
  int code[4], nc, step, tries, uiFail; float dial, dialV, needle; int lastTick;
  int hh, mm; float mins;
  const char *hint;
  /* kamera */
  int cam; float c[10]; float camT;
} Q;
static struct { const char *s; int sp; } sub[NSUB];
static int nsub; static float subT, subLen;
static char failText[160];

void mission_reset(void) { memset(&Q, 0, sizeof Q); Q.goal = -1; Q.car = Q.npc = -1; nsub = 0; subT = 0; failText[0] = 0; }
const char *mission_fail_text(void) { return failText[0] ? failText : NULL; }
void mission_fail_clear(void) { failText[0] = 0; }
int mission_jump(void) { return Q.jump; }

/* porażka spoza skryptu: areszt, szpital, rozbite auto */
void mission_fail(const char *why) {
  script_abort();
  snprintf(failText, sizeof failText, "%s", why);
  if (g_testdrv) printf("misja nieudana: %s\n", failText);
  game_set_mode(MODE_GAMEOVER);
}

/* ---------------------------------------------------------------- pomocnicze */
static float d2p(float x, float z) { return sqrtf((x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz)); }
static int in_city(void) { return S.maps[W.map].city != NULL; }
static int npc_info(CarInfo *c) { return cars_is_mission(Q.npc) && cars_info(Q.npc, c); }
static void npc_drop(void) { if (Q.npc >= 0) { cars_remove(Q.npc); Q.npc = -1; } }
static void car_put(void) {
  if (!in_city() || !Q.cUsed) return;
  Q.car = cars_place(Q.cType, Q.cCol, Q.cx, Q.cz, Q.cang, 1);
  if (Q.car >= 0) cars_set(Q.car, 3, Q.chp, 0); /* own 3: auto Rodziny — nie kradzione, nie wchodzi do garażu */
}
void mission_map_leaving(void) {
  CarInfo c;
  if (Q.cUsed && Q.car >= 0 && in_city() && cars_info(Q.car, &c)) { Q.cx = c.x; Q.cz = c.z; Q.cang = c.ang; Q.chp = c.hp; }
  Q.car = Q.npc = -1;
}
void mission_map_loaded(void) { car_put(); }
int mission_marker(float *x, float *z) {
  CarInfo c;
  if (Q.goal == MI_BOARD && Q.car >= 0 && cars_info(Q.car, &c)) { *x = c.x; *z = c.z; return 1; }
  if ((Q.goal == MI_TAIL || Q.goal == MI_WRECK) && npc_info(&c)) { *x = c.x; *z = c.z; return 1; }
  return 0;
}
static void objective(const char *t) { snprintf(H.objective, sizeof H.objective, "%s", t ? t : ""); if (t && t[0]) ui_toast("Nowy cel"); }
static void goto_goal(void) { /* autoplay: od razu na miejscu */
  if (Q.map < 0) return;
  if (W.map != Q.map) world_load_map(Q.map, (int)Q.gx, (int)Q.gz, DIR_DOWN);
  else { W.px = W.ppx = Q.gx; W.pz = W.ppz = Q.gz; W.gy = world_ground(W.px, W.pz); W.region = region_at(W.map, W.px, W.pz); }
}
static void say_next(void) {
  if (!nsub) return;
  int n = 0;
  for (const char *p = sub[0].s; *p; p++) if ((*p & 0xC0) != 0x80) n++;
  subLen = subT = 1.5f + n * 0.052f;
}
static Ent *guard_ent(const char *type, int x, int y, int dir, int wander) {
  Ent *e = world_spawn(type, x, y, 0);
  if (!e) return NULL;
  static const float A[4] = {0, -PI_F / 2, PI_F / 2, PI_F};
  e->x = e->homeX = x + 0.5f; e->z = e->homeZ = y + 0.5f; e->ang = A[dir & 3]; e->state = 0; e->stateT = 0; e->spawnT = 0; e->patrol = 0;
  e->d->wander = wander;
  return e;
}
static int in_auto(void) { return g_autoplay > 0; }

/* ---------------------------------------------------------------- polecenia */
int mission_exec(Cmd *k) {
  int x, y, m;
  switch (k->n) {
    case MI_REACH: case MI_PARK:
      Q.goal = k->n; Q.label = -1; Q.t = 0; Q.npcGoal = k->i[3]; Q.text = k->s[0]; Q.gr = k->i[2] / 10.0f; Q.map = -1;
      objective(k->s[0]);
      if (k->i[3]) {
        world_marker_set(-1, 0, 0, k->s[1]);
        Q.map = H.vars[var_find("_CEL_M", 1)]; Q.gx = H.vars[var_find("_CEL_X", 1)] + 0.5f; Q.gz = H.vars[var_find("_CEL_Y", 1)] + 0.5f;
      } else {
        x = k->i[0]; y = k->i[1]; m = map_resolve(k->s[1], &x, &y);
        world_marker_set(m, x, y, NULL);
        Q.map = m; Q.gx = x + 0.5f; Q.gz = y + 0.5f;
      }
      if (in_auto()) { goto_goal(); return 0; }
      return 1;
    case MI_BOARD:
      if (in_auto()) return 0;
      Q.goal = MI_BOARD; Q.label = -1; Q.t = 0; objective(k->s[0]);
      return Q.cUsed ? 1 : 0;
    case MI_MCAR:
      if (Q.car >= 0 && Q.car == car_player()) return 0; /* już nim jedziesz (powrót do punktu kontrolnego) */
      if (Q.car >= 0) cars_remove(Q.car);
      x = k->i[2]; y = k->i[3]; m = map_resolve(k->s[1], &x, &y);
      Q.cUsed = 1; Q.cType = k->i[0]; Q.cCol = k->i[1]; Q.chp = 100; Q.car = -1;
      Q.cx = x + 0.5f; Q.cz = y + 0.5f; Q.cang = 0;
      if (W.map == m) {
        /* auto stoi przodem w stronę, w którą zaraz pojedzie: najbliższy cel w skrypcie albo kierunek ucieczki */
        float tx = 0, tz = 0;
        for (Cmd *n = k + 1; n < S.cmds + S.ncmds && n < k + 14; n++) {
          if (n->op != OP_MISSION) { if (n->op == OP_END) break; continue; }
          int gx, gz;
          if (n->n == MI_NPCCAR) { gx = n->i[4]; gz = n->i[5]; if (map_resolve(n->s[2], &gx, &gz) != m) break; }
          else if ((n->n == MI_REACH || n->n == MI_PARK) && !n->i[3]) { gx = n->i[0]; gz = n->i[1]; if (map_resolve(n->s[1], &gx, &gz) != m) break; }
          else continue;
          tx = gx + 0.5f; tz = gz + 0.5f;
          break;
        }
        cars_curb_facing(tx, tz);
        cars_curb_spot(Q.cx, Q.cz, &Q.cx, &Q.cz, &Q.cang);
        cars_curb_facing(0, 0);
        car_put();
      }
      return 0;
    case MI_NPCCAR: {
      int x2 = k->i[4], y2 = k->i[5];
      x = k->i[2]; y = k->i[3]; m = map_resolve(k->s[1], &x, &y); map_resolve(k->s[2], &x2, &y2);
      npc_drop();
      if (W.map != m || in_auto()) return 0;
      Q.npc = cars_mission(k->i[0], k->i[1], x + 0.5f, y + 0.5f, x2 + 0.5f, y2 + 0.5f, k->i[7], k->i[6] / 100.0f);
      Q.roam = k->i[7] == 2;
      if (Q.cUsed && (Q.car < 0 || car_player() != Q.car)) cars_mission_hold(Q.npc, 1); /* ruszy, gdy zacznie się pogoń */
      return 0;
    }
    case MI_TAIL: case MI_WRECK:
      if (in_auto()) return 0;
      cars_mission_hold(Q.npc, 0);
      Q.goal = k->n; Q.label = k->i[9]; Q.t = 0; Q.farT = Q.nearT = 0; Q.shotT = 1; Q.maxD = (float)k->i[0]; objective(k->s[0]);
      { CarInfo c; Q.hp0 = npc_info(&c) ? c.hp : 0; Q.px = c.x; Q.pz = c.z; }
      return 1;
    case MI_LOSECOPS:
      if (in_auto()) { law_clear(); return 0; }
      Q.goal = MI_LOSECOPS; Q.label = -1; Q.t = 0; objective(k->s[0]); world_marker_set(-1, 0, 0, NULL);
      return 1;
    case MI_WANTED: if (!in_auto()) law_wanted(k->i[0]); return 0;
    case MI_TIMER:
      Q.timerOn = k->i[0] > 0 && !in_auto(); Q.timer = Q.timer0 = (float)k->i[0]; Q.timerLabel = k->i[9];
      return 0;
    case MI_GUARD: {
      x = k->i[0]; y = k->i[1];
      if (k->s[1]) map_resolve(k->s[1], &x, &y);
      else if (W.region >= 0) { x += S.regions[W.region].x; y += S.regions[W.region].y; }
      Ent *e = guard_ent(k->s[0], x, y, k->i[2], k->i[3]);
      if (e && k->i[6]) { e->patrol = 1; e->patX = x + k->i[4] - k->i[0] + 0.5f; e->patZ = y + k->i[5] - k->i[1] + 0.5f; e->patT = 40; }
      return 0;
    }
    case MI_STEALTH: Q.stealth = k->i[0] && !in_auto(); Q.stealthLabel = k->i[9]; return 0;
    case MI_SUB:
      if (in_auto()) return 0;
      if (nsub < NSUB) { sub[nsub].s = k->s[0]; sub[nsub].sp = k->i[0]; if (!nsub++) say_next(); }
      return 0;
    case MI_WAITSUB: if (in_auto() || !nsub) return 0; Q.goal = MI_WAITSUB; Q.label = -1; Q.t = 0; return 1;
    case MI_CHECKPOINT:
      if (!g_autoplay && (!g_testdrv || KX_ENV("KX_AUTOSAVE_TEST"))) { save_game(); ui_toast("Punkt kontrolny"); }
      return 0;
    case MI_FAILED:
      script_abort(); /* czyści stan misji, więc powód wpisujemy dopiero potem */
      snprintf(failText, sizeof failText, "%s", k->s[0]);
      if (g_testdrv) printf("misja nieudana: %s\n", failText);
      if (!in_auto()) game_set_mode(MODE_GAMEOVER);
      return 0;
    case MI_TITLE: if (in_auto()) return 0; Q.goal = MI_TITLE; Q.label = -1; Q.t = 0; Q.t1 = k->s[0]; Q.t2 = k->s[1]; sfx_play(SFX_BELL); return 2;
    case MI_TIME: H.clock = (k->i[0] * 60 + k->i[1]) % 1440; clock_update_env(); return 0;
    case MI_WEATHER: g_rainForce = k->i[0] == 1 ? 0.95f : k->i[0] == 0 ? 0.0f : -1; return 0;
    case MI_RIDE: {
      int a = -1, b = -1;
      for (int i = 0; i < town_station_count(); i++) { if (!strcmp(town_station_name(i), k->s[0])) a = i; if (!strcmp(town_station_name(i), k->s[1])) b = i; }
      if (a < 0 || b < 0 || !in_city() || in_auto()) return 0;
      if (!streetlife_board(a, b)) return 0;
      Q.goal = MI_RIDE; Q.label = -1; Q.t = 0;
      return 1;
    }
    case MI_CAM: Q.cam = k->i[9]; Q.camT = 0; for (int i = 0; i < 9; i++) Q.c[i] = k->i[i] / 100.0f; return 0;
    case MI_SAFE:
      if (in_auto()) return 0;
      Q.goal = MI_SAFE; Q.label = k->i[9]; Q.t = 0; Q.nc = CLAMP(k->i[0], 2, 4); Q.step = 0; Q.tries = 5; Q.dial = 0; Q.dialV = 0; Q.lastTick = 0; Q.uiFail = 0;
      for (int i = 0, last = 0; i < Q.nc; i++) { int d; do d = 5 + rand() % 90; while (abs(d - last) < 15); Q.code[i] = last = d; }
      return 2;
    case MI_SETCLOCK:
      if (in_auto()) return 0;
      Q.goal = MI_SETCLOCK; Q.label = -1; Q.t = 0; Q.hh = k->i[0]; Q.mm = k->i[1]; Q.mins = 10 * 60 + 8; Q.hint = k->s[0]; Q.uiFail = 0;
      return 2;
    case MI_DISMISS: for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->d->type == ENT_MOB && !e->cop && (e->ally || e->hostile) && !e->dead) { e->dead = 1; e->vis = 0; e->deadT = 0; } } return 0;
    case MI_SURVIVE: if (in_auto()) return 0; Q.goal = MI_SURVIVE; Q.label = -1; Q.t = 0; Q.survive = (float)k->i[0]; objective(k->s[0]); return 1;
    case MI_CREW: { /* załoga wysiada z auta fabularnego */
      CarInfo c;
      int ok = npc_info(&c) && d2p(c.x, c.z) < 40;
      float cx = ok ? c.x : W.px + sinf(W.yaw) * 6, cz = ok ? c.z : W.pz + cosf(W.yaw) * 6, a = ok ? c.ang : W.yaw;
      for (int i = 0; i < k->i[0]; i++) {
        float sd = i & 1 ? 1.1f : -1.1f, al = (i / 2) * -1.0f + 0.3f, ex = cx + sinf(a) * sd + cosf(a) * al, ez = cz + cosf(a) * sd - sinf(a) * al;
        if (world_solid_at(ex, ez)) { ex = cx + cosf(a) * (i & 1 ? 1.9f : -1.9f); ez = cz - sinf(a) * (i & 1 ? 1.9f : -1.9f); }
        world_reachable_spot(&ex, &ez, 2.5f);
        Ent *e = guard_ent(k->s[0], (int)ex, (int)ez, 0, 0);
        if (e) { e->x = e->homeX = ex; e->z = e->homeZ = ez; e->state = 1; e->stateT = 20 + i * 12; }
      }
      return 0;
    }
  }
  return 0;
}

/* ---------------------------------------------------------------- przebieg */
static int enemies_alerted(void) {
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->vis && e->hostile && !e->dead && !e->cop && e->state >= 1) return 1; }
  return 0;
}
static int fail_to(int label) { if (label < 0) return 0; Q.jump = label; Q.goal = -1; return 2; }
static int done(void) { Q.goal = -1; return 1; }

static int poll_dial(void) { /* sejf: kręć A/D, igła drga przy właściwej cyfrze, E zatwierdza */
  float a = (in.held[BTN_SR] || in.held[BTN_RIGHT] ? 1 : 0) - (in.held[BTN_SL] || in.held[BTN_LEFT] ? 1 : 0);
  float vmax = in.held[BTN_RUN] ? 46 : 15;
  Q.dialV += (a * vmax - Q.dialV) * 0.18f;
  Q.dial += Q.dialV / 60 + in.mdx * 0.03f;
  while (Q.dial < 0) Q.dial += 100;
  while (Q.dial >= 100) Q.dial -= 100;
  float d = fabsf(Q.dial - Q.code[Q.step]);
  if (d > 50) d = 100 - d;
  float k = d < 4 ? 1 - d / 4 : 0;
  Q.needle += (k * (0.75f + 0.25f * sinf(Q.t * 1.7f)) - Q.needle) * 0.35f;
  int tick = (int)Q.dial;
  if (tick != Q.lastTick) { Q.lastTick = tick; sfx_play(d < 0.8f ? SFX_RELOAD : SFX_TEXT); }
  if (in.pressed[BTN_B]) return fail_to(Q.label);
  if (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.click) {
    if (d < 1.6f) { Q.step++; sfx_play(SFX_CHEST); Q.uiFail = 0; if (Q.step >= Q.nc) { sfx_play(SFX_DOOR); return done(); } }
    else { sfx_play(SFX_CANCEL); Q.uiFail = 40; if (--Q.tries <= 0) return fail_to(Q.label); }
  }
  if (Q.uiFail > 0) Q.uiFail--;
  return 0;
}
static int poll_clock(void) {
  float a = (in.held[BTN_SR] || in.held[BTN_RIGHT] ? 1 : 0) - (in.held[BTN_SL] || in.held[BTN_LEFT] ? 1 : 0);
  float sp = in.held[BTN_RUN] ? 150 : 24;
  int m0 = (int)Q.mins;
  Q.mins += a * sp / 60 + in.mdx * 0.08f;
  while (Q.mins < 0) Q.mins += 720;
  while (Q.mins >= 720) Q.mins -= 720;
  if ((int)Q.mins != m0) sfx_play(SFX_TEXT);
  if (Q.uiFail > 0) Q.uiFail--;
  if (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.click) {
    float d = fabsf(Q.mins - (Q.hh % 12 * 60 + Q.mm));
    if (d < 1.5f || d > 718.5f) { sfx_play(SFX_CHEST); sfx_play(SFX_BELL); return done(); }
    sfx_play(SFX_CANCEL); Q.uiFail = 90;
  }
  return 0;
}

int mission_poll(void) {
  CarInfo c;
  Q.t++;
  if (Q.cUsed && Q.car >= 0 && cars_info(Q.car, &c) && c.hp <= 0) { /* auto z misji rozbite: dokończ dowolnym innym */
    if (car_player() == Q.car) ui_toast("Auto rozbite. Znajdź inne i jedź dalej");
    Q.cUsed = 0; Q.car = -1;
  }
  if (Q.skip) { Q.skip = 0; world_marker_set(-1, 0, 0, NULL); return done(); }
  if (Q.goal != MI_TITLE && Q.goal != MI_SAFE && Q.goal != MI_SETCLOCK) {
    if (Q.timerOn) {
      float t0 = Q.timer;
      Q.timer -= 1.0f / 60;
      if (Q.timer < 10 && (int)t0 != (int)Q.timer) sfx_play(SFX_BLIP);
      if (Q.timer <= 0) { Q.timerOn = 0; return fail_to(Q.timerLabel); }
    }
    if (Q.stealth && enemies_alerted()) {
      Q.stealth = 0;
      for (int i = 0; i < W.n; i++) if (W.ents[i].hostile && !W.ents[i].dead && W.ents[i].state == 0) { W.ents[i].state = 1; W.ents[i].stateT = 25; }
      sfx_play(SFX_ENCOUNTER);
      return fail_to(Q.stealthLabel);
    }
  }
  switch (Q.goal) {
    case MI_REACH: case MI_PARK: {
      if (Q.map < 0) return done();
      if (W.map != Q.map || W.trans || W.ride) return 0;
      float x = Q.gx, z = Q.gz;
      if (Q.npcGoal) world_marker_pos(&x, &z);
      int cp = car_player();
      float r = Q.gr + (cp >= 0 && Q.goal == MI_REACH ? 1.5f : 0);
      if (d2p(x, z) > r) return 0;
      if (Q.goal == MI_PARK) { if (cp < 0 || (Q.cUsed && Q.car >= 0 && cp != Q.car) || !cars_info(cp, &c) || fabsf(c.speed) > 1.0f) return 0; }
      else if (cp >= 0 && Q.gr < 6 && cars_info(cp, &c) && fabsf(c.speed) > 6.0f) return 0; /* duży promień: punkt trasy, można przelecieć */
      world_marker_set(-1, 0, 0, NULL);
      return done();
    }
    case MI_BOARD: if (Q.car < 0 && in_city()) car_put(); return (Q.car >= 0 ? car_player() == Q.car : !Q.cUsed && car_player() >= 0) ? done() : 0;
    case MI_TAIL: {
      if (!npc_info(&c)) return fail_to(Q.label);
      float d = d2p(c.x, c.z);
      if (cars_mission_done(Q.npc)) return done();
      Q.farT = d > Q.maxD ? Q.farT + 1.0f / 60 : fmaxf(0, Q.farT - 1.0f / 30);
      Q.nearT = d < 5.5f && Q.t > 300 ? Q.nearT + 1.0f / 60 : fmaxf(0, Q.nearT - 1.0f / 30);
      if (c.hp < Q.hp0 - 4) { if (d < 4.5f) Q.nearT = 9; else Q.hp0 = c.hp; } /* stłuczka z kimś innym to nie nasza wina */
      if (Q.farT > 6 || Q.nearT > 4) return fail_to(Q.label);
      return 0;
    }
    case MI_WRECK: {
      if (!npc_info(&c)) { if (g_testdrv) printf("pościg: brak auta celu (npc %d)\n", Q.npc); return fail_to(Q.label); }
      float d = d2p(c.x, c.z);
      if (g_testdrv && (cars_mission_done(Q.npc) || Q.farT > 9)) printf("pościg: koniec, dojechał %d, daleko %.1f s, dystans %.0f, cel %.0f,%.0f\n", cars_mission_done(Q.npc), Q.farT, d, c.x, c.z);
      Q.farT = d > 85 ? Q.farT + 1.0f / 60 : fmaxf(0, Q.farT - 1.0f / 30);
      if (cars_mission_done(Q.npc) && Q.roam) cars_mission_roam(Q.npc);
      if (cars_mission_done(Q.npc) || Q.farT > 9) return fail_to(Q.label);
      Q.nearT = fabsf(c.speed) < 0.7f && Q.t > 240 ? Q.nearT + 1.0f / 60 : fmaxf(0, Q.nearT - 1.0f / 60);
      if (Q.nearT > 4 && d < 26) { cars_damage(Q.npc, 100); return done(); } /* wbił się w coś i nie ruszy */
      /* człowiek na siedzeniu pasażera strzela w opony i silnik */
      Q.shotT -= 1.0f / 60;
      if (Q.shotT <= 0 && car_player() >= 0 && d < 14 && world_los(W.px, W.pz, c.x, c.z)) { Q.shotT = 0.45f + (rand() % 40) / 100.0f; sfx_play(SFX_PISTOL); if (rand() % 3) cars_damage(Q.npc, 4.8f); }
      if (c.hp <= 22) { cars_damage(Q.npc, 100); return done(); }
      return 0;
    }
    case MI_LOSECOPS: return law_stars() == 0 && Q.t > 60 ? done() : 0;
    case MI_WAITSUB: return nsub == 0 ? done() : 0;
    case MI_RIDE: return !W.ride && !W.trans ? done() : 0;
    case MI_SURVIVE: Q.survive -= 1.0f / 60; return Q.survive <= 0 ? done() : 0;
    case MI_TITLE: return Q.t > 270 || (Q.t > 50 && (in.pressed[BTN_A] || in.click || in.pressed[BTN_JUMP])) ? (g_fade = 255, done()) : 0;
    case MI_SAFE: return poll_dial();
    case MI_SETCLOCK: return poll_clock();
  }
  return done();
}

void mission_info(MisInfo *o) { /* podgląd stanu dla bota testowego */
  o->goal = Q.goal; o->map = Q.map; o->car = Q.car; o->npc = Q.npc; o->stealth = Q.stealth; o->r = Q.gr; o->timer = Q.timerOn ? Q.timer : 0;
  o->dial = Q.goal == MI_SETCLOCK ? Q.mins : Q.dial;
  o->want = Q.goal == MI_SETCLOCK ? Q.hh % 12 * 60 + Q.mm : Q.code[Q.step & 3];
}

void mission_skip(void) { if (Q.goal == MI_WRECK && Q.npc >= 0) cars_damage(Q.npc, 100); if (Q.goal == MI_LOSECOPS) law_clear(); Q.skip = 1; }

/* co klatkę świata, także gdy cel nie jest aktywny */
void mission_tick(void) {
  if (nsub && !script_blocking()) {
    subT -= 1.0f / 60;
    if (subT <= 0) { memmove(sub, sub + 1, sizeof sub[0] * --nsub); say_next(); }
  } else if (nsub && script_blocking() && Q.goal != MI_RIDE) { nsub = 0; } /* zaczęła się właściwa rozmowa */
  /* sojusznicy wsiadają razem z graczem i wysiadają obok */
  static int wasCar;
  int cp = car_player() >= 0;
  for (int i = 0, k = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->ally || e->dead || e->d->type != ENT_MOB) continue;
    if (cp && e->vis && d2p(e->x, e->z) < 9) { e->vis = 0; e->busy = 77; }
    if (e->busy == 77) {
      if (cp) { e->x = W.px; e->z = W.pz; }
      else if (wasCar) {
        e->busy = 0; e->vis = 1; k++;
        for (int q = 0; q < 8; q++) { float a = W.yaw + 2.2f + q * 0.8f + k, x = W.px + sinf(a) * 1.3f, z = W.pz + cosf(a) * 1.3f; if (!world_solid_at(x, z) && !cars_block(x, z, 0.25f)) { e->x = x; e->z = z; break; } }
      }
    }
  }
  wasCar = cp;
  if (Q.cam) { Q.camT += 1.0f / 60; if (!script_blocking() && !script_active()) Q.cam = 0; }
}

/* ---------------------------------------------------------------- kamera scen: 1 orbita, 2 ujęcie z dojazdem */
int mission_cam(RCam *cam) {
  if (!Q.cam || !script_blocking()) return 0;
  V3 p, t;
  float ox = 0, oz = 0;
  if (W.region >= 0) { ox = (float)S.regions[W.region].x; oz = (float)S.regions[W.region].y; }
  if (Q.cam == 1) { /* X Y promień wysokość stopnie/s kąt */
    float cx = Q.c[0] + ox, cz = Q.c[1] + oz, a = (Q.c[5] + Q.c[4] * Q.camT) * PI_F / 180, g = world_ground(cx, cz);
    p = v3(cx + sinf(a) * Q.c[2], g + Q.c[3], cz + cosf(a) * Q.c[2]); t = v3(cx, g + 0.8f, cz);
  } else { /* X Y H cel: X Y H dojazd: X Y H */
    float k = 1 - expf(-Q.camT * 0.28f), x = Q.c[0], z = Q.c[1], h = Q.c[2];
    if (Q.c[6] || Q.c[7]) { x += (Q.c[6] - x) * k; z += (Q.c[7] - z) * k; h += (Q.c[8] - h) * k; }
    p = v3(x + ox, world_ground(x + ox, z + oz) + h, z + oz); t = v3(Q.c[3] + ox, world_ground(Q.c[3] + ox, Q.c[4] + oz) + Q.c[5], Q.c[4] + oz);
  }
  float dx = t.x - p.x, dy = t.y - p.y, dz = t.z - p.z;
  cam->pos = p; cam->yaw = atan2f(dx, dz); cam->pitch = atan2f(dy, sqrtf(dx * dx + dz * dz)); cam->fov = 52;
  return 1;
}
/* w ujęciach z zewnątrz widać bohatera */
void mission_world_draw(void) {
  if (!Q.cam || !script_blocking() || car_player() >= 0 || W.ride) return;
  static int ht = -2;
  if (ht == -2) ht = human_find("vincenzo");
  HumanPose p;
  memset(&p, 0, sizeof p);
  p.t = g_time; p.anim = W.seated ? AN_SIT : AN_IDLE;
  if (ht >= 0) human_draw(ht, W.px, world_ground_at(W.px, W.gy, W.pz), W.pz, W.yaw, &p, 0);
}

/* ---------------------------------------------------------------- HUD */
void mission_blips(float cx, float cy, float ts, float ca, float sa, float lim) {
  CarInfo c;
  for (int k = 0; k < 2; k++) {
    int i = k ? Q.npc : Q.car;
    if (i < 0 || i == car_player() || !cars_info(i, &c)) continue;
    float wx = c.x - W.px, wz = c.z - W.pz, sx = -(wx * ca - wz * sa) * ts, sy = -(wx * sa + wz * ca) * ts, l = fmaxf(fabsf(sx), fabsf(sy));
    if (l > lim) { sx *= lim / l; sy *= lim / l; }
    d2_rrect(cx + sx - 6, cy + sy - 6, 12, 12, 4, 0xC0000000);
    d2_rrect(cx + sx - 4.5f, cy + sy - 4.5f, 9, 9, 3, k ? 0xFFF07040 : 0xFFFFD060);
  }
}
static void bar(float y, const char *t, float k, u32 col) {
  float w = 340, x = (UI_W - w) / 2;
  d2_rrect(x - 14, y - 6, w + 28, 48, 10, 0xC8121016);
  d2_text_c(FONT_BOLD, 16, UI_W / 2, y, t, UI_CREAM);
  d2_rrect(x, y + 24, w, 9, 4, 0xFF2A2228);
  if (k > 0.01f) d2_rrect(x, y + 24, w * fminf(1, k), 9, 4, col);
}
static void watch_face(float cx, float cy, float r, float mins, u32 face, int marks) {
  d2_circle(cx, cy, r + 5, 0xFF8A6A2C); d2_circle(cx, cy, r + 2, 0xFFE8B84A); d2_circle(cx, cy, r, face);
  for (int k = 0; k < 12; k++) { float a = k * PI_F / 6, l = k % 3 ? 0.9f : 0.82f; d2_line(cx + sinf(a) * r * l, cy - cosf(a) * r * l, cx + sinf(a) * r * 0.97f, cy - cosf(a) * r * 0.97f, k % 3 ? 1.5f : 3, 0xFF2A2220); }
  if (marks) { static const char *N[12] = {"XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI"}; for (int k = 0; k < 12; k++) { float a = k * PI_F / 6; d2_text_c(FONT_SERIF, r * 0.13f, cx + sinf(a) * r * 0.69f, cy - cosf(a) * r * 0.69f - r * 0.08f, N[k], 0xFF2A2220); } }
  float ah = mins / 720 * 2 * PI_F, am = mins / 60 * 2 * PI_F;
  d2_line(cx, cy, cx + sinf(ah) * r * 0.5f, cy - cosf(ah) * r * 0.5f, fmaxf(2, r * 0.05f), 0xFF1A1614);
  d2_line(cx, cy, cx + sinf(am) * r * 0.78f, cy - cosf(am) * r * 0.78f, fmaxf(1.6f, r * 0.03f), 0xFF1A1614);
  d2_circle(cx, cy, fmaxf(2, r * 0.05f), 0xFF8A2A20);
}
void mission_hud(void) {
  CarInfo c;
  char b[96];
  if (Q.timerOn && (Q.goal >= 0 || world_enemies_alive() > 0)) {
    int s = (int)ceilf(Q.timer), low = Q.timer < 15;
    float x = UI_W / 2 - 84;
    d2_shadow(x, 22, 168, 52, 14, 12, 0x90000000);
    d2_rrect(x, 22, 168, 52, 14, 0xD0121016);
    d2_rrect_line(x, 22, 168, 52, 14, 1.5f, low ? 0xFFE0605A : 0x90E8B84A);
    watch_face(x + 30, 48, 15, (1 - Q.timer / fmaxf(1, Q.timer0)) * 60, 0xFFF0E6D0, 0);
    snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    d2_text_sh(FONT_BOLD, 32, x + 62, 29, b, low && ((g_frame / 15) & 1) ? UI_RED : UI_CREAM);
  }
  float y = Q.timerOn ? 92 : 30;
  if (Q.goal == MI_TAIL && npc_info(&c)) {
    float d = d2p(c.x, c.z);
    if (Q.nearT > 0.2f) bar(y, "Za blisko! Zauważy cię", Q.nearT / 4, UI_RED);
    else if (d > Q.maxD * 0.8f) bar(y, d > Q.maxD ? "Gubisz go! Przyspiesz" : "Coraz dalej", d > Q.maxD ? Q.farT / 6 : 0.02f, UI_RED);
    else bar(y, "Trzymaj dystans", 1 - d / Q.maxD, UI_GREEN);
  } else if (Q.goal == MI_WRECK && npc_info(&c)) bar(y, d2p(c.x, c.z) > 60 ? "Ucieka!" : "Zepchnij go z drogi", (c.hp - 22) / 78, 0xFFF07040);
  else if (Q.goal == MI_SURVIVE) { snprintf(b, sizeof b, "Wytrzymaj: %d s", (int)ceilf(Q.survive)); bar(y, b, Q.survive / 60, UI_GOLD); }
  if (Q.stealth) { /* oko: na ile ktoś cię dostrzega */
    float m = 0;
    for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->vis && e->hostile && !e->dead && !e->cop && e->state == 0) m = fmaxf(m, e->stateT / 60.0f); }
    float x = UI_W / 2, yy = UI_H - 128;
    d2_rrect(x - 74, yy - 16, 148, 34, 10, 0xB8121016);
    d2_circle(x - 50, yy + 1, 9, 0xFFE8E0D0); d2_circle(x - 50, yy + 1, 3 + 4 * fminf(1, m), m > 0.6f ? 0xFFE04030 : 0xFF2A2228);
    d2_rrect(x - 32, yy - 3, 92, 8, 4, 0xFF2A2228); if (m > 0.02f) d2_rrect(x - 32, yy - 3, 92 * fminf(1, m), 8, 4, m > 0.6f ? UI_RED : UI_GOLD);
  }
  if (nsub && !script_blocking()) { /* rozmowa w tle */
    char ln[3][256];
    int n = d2_wrap(FONT_SANS, 21, sub[0].s, 660, ln, 3);
    const Speaker *sp = sub[0].sp >= 0 ? &S.speakers[sub[0].sp] : NULL;
    unsigned por = sp && sp->sprite[0] && strcmp(sp->sprite, "-") ? human_portrait(human_find(sp->sprite)) : 0;
    float h = 38 + n * 26, w = 780, x = (UI_W - w) / 2, yy = UI_H - 108 - h, a = fminf(1, fminf((subLen - subT) * 5, subT * 5));
    int ia = (int)(255 * CLAMP(a, 0, 1));
    d2_rrect(x, yy, w, h, 12, WITH_A(0x100C10, ia * 3 / 4));
    d2_rect(x + 14, yy, w - 28, 1.5f, WITH_A(0xE8B84A, ia / 2));
    float tx = x + 24;
    if (por) { d2_rrect(x + 12, yy + 8, 66, 66, 8, WITH_A(0x4A3A42, ia)); d2_image(por, x + 14, yy + 10, 62, 62, 0, 1, 1, 0, WITH_A(0xFFFFFF, ia)); tx = x + 94; }
    if (sp && sp->name[0]) d2_text_sh(FONT_SERIF, 19, tx, yy + 6, sp->name, WITH_A(0xE8B84A, ia));
    for (int i = 0; i < n; i++) d2_text_sh(FONT_SANS, 21, tx, yy + 30 + i * 26, ln[i], WITH_A(0xF0E6D0, ia));
  }
}

/* karta tytułowa aktu: rysowana NAD ściemnieniem, bo skrypt zwykle najpierw wygasza ekran (1 = widoczna) */
int mission_title_draw(void) {
  if (Q.goal != MI_TITLE || !script_active()) return 0;
  int a = Q.t * 9 > 255 ? 255 : Q.t * 9;
  d2_rect(-400, -400, UI_W + 800, UI_H + 800, WITH_A(0x060407, a));
  float k = CLAMP((Q.t - 30) / 40.0f, 0, 1), o = CLAMP((270 - Q.t) / 30.0f, 0, 1);
  int ia = (int)(255 * k * o);
  float w = 420 * k;
  d2_text_c(FONT_SANS, 24, UI_W / 2, 258, Q.t1, WITH_A(0xE8B84A, ia));
  d2_rect(UI_W / 2 - w / 2, 300, w, 1.5f, WITH_A(0xE8B84A, ia));
  d2_text_c(FONT_SERIF, 66, UI_W / 2, 312, Q.t2, WITH_A(0xF0E6D0, ia));
  d2_rect(UI_W / 2 - w / 2, 408, w, 1.5f, WITH_A(0xE8B84A, ia));
  return 1;
}
void mission_overlay(void) {
  if (Q.goal == MI_TITLE) return;
  float cx = UI_W / 2, cy = UI_H / 2 - 10;
  if (Q.goal == MI_SAFE) {
    d2_rect(-200, -200, UI_W + 400, UI_H + 400, 0xC8060407);
    float r = 170;
    d2_rrect(cx - 260, cy - 260, 520, 520, 24, 0xFF2C3036); d2_rrect_line(cx - 260, cy - 260, 520, 520, 24, 4, 0xFF4A5058);
    for (int k = 0; k < 4; k++) { float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f; d2_circle(cx + sx * 228, cy + sy * 228, 10, 0xFF5A6068); d2_line(cx + sx * 228 - 6, cy + sy * 228, cx + sx * 228 + 6, cy + sy * 228, 2, 0xFF2C3036); }
    d2_circle(cx, cy, r + 14, 0xFF16181C); d2_circle(cx, cy, r, 0xFF24262C);
    for (int i = 0; i < 100; i++) {
      float a = (i - Q.dial) * 2 * PI_F / 100, l = i % 10 == 0 ? 0.82f : i % 5 == 0 ? 0.88f : 0.93f;
      d2_line(cx + sinf(a) * r * l, cy - cosf(a) * r * l, cx + sinf(a) * r * 0.98f, cy - cosf(a) * r * 0.98f, i % 10 ? 1.5f : 2.5f, 0xFFE8E0D0);
      if (i % 10 == 0) { char n[8]; snprintf(n, sizeof n, "%d", i); d2_text_c(FONT_BOLD, 20, cx + sinf(a) * r * 0.7f, cy - cosf(a) * r * 0.7f - 12, n, 0xFFE8E0D0); }
    }
    d2_circle(cx, cy, 62, 0xFF8A8E96); d2_circle(cx, cy, 56, 0xFFB8BCC4); d2_circle(cx, cy, 40, 0xFF8A8E96);
    for (int k = 0; k < 3; k++) { float a = k * 2.0944f - Q.dial * 2 * PI_F / 100; d2_line(cx, cy, cx + sinf(a) * 52, cy - cosf(a) * 52, 9, 0xFF6A6E76); }
    d2_line(cx, cy - r - 26, cx, cy - r + 6, 5, 0xFFE04030);
    /* słuch: igła stetoskopu */
    float na = -0.9f + 1.8f * Q.needle;
    d2_rrect(cx + 300, cy - 80, 190, 150, 14, 0xF01C1820); d2_rrect_line(cx + 300, cy - 80, 190, 150, 14, 2, UI_GOLD_D);
    for (int k = 0; k < 9; k++) { float a = -0.9f + k * 0.225f; d2_line(cx + 395 + sinf(a) * 86, cy + 44 - cosf(a) * 86, cx + 395 + sinf(a) * 96, cy + 44 - cosf(a) * 96, 2, k > 6 ? UI_GOLD : UI_GREY); }
    d2_line(cx + 395, cy + 44, cx + 395 + sinf(na) * 88, cy + 44 - cosf(na) * 88, 3, Q.needle > 0.8f ? 0xFFFFD060 : UI_CREAM);
    d2_text_c(FONT_SANS, 16, cx + 395, cy + 48, "zapadki", UI_GREY);
    for (int k = 0; k < Q.nc; k++) d2_circle(cx - 390 + k * 40, cy, 13, k < Q.step ? 0xFF6AD08A : k == Q.step ? UI_GOLD : 0xFF3A3640);
    char b[64]; snprintf(b, sizeof b, "Próby: %d", Q.tries);
    d2_text_c(FONT_SANS, 18, cx - 390 + (Q.nc - 1) * 20, cy + 28, b, Q.uiFail ? UI_RED : UI_GREY);
    d2_text_c(FONT_SANS, 21, cx, UI_H - 66, "A / D — kręć (Shift szybciej), E — zatwierdź, gdy igła skoczy do końca, Esc — zrezygnuj", UI_CREAM);
  } else if (Q.goal == MI_SETCLOCK) {
    d2_rect(-200, -200, UI_W + 400, UI_H + 400, 0xD0060407);
    d2_rrect(cx - 250, cy - 262, 500, 524, 40, 0xFF3A2416); d2_rrect(cx - 236, cy - 248, 472, 496, 32, 0xFF4E321E); d2_rrect_line(cx - 236, cy - 248, 472, 496, 32, 3, 0xFF8A6A2C);
    watch_face(cx, cy, 200, Q.mins, 0xFFF4ECD8, 1);
    d2_text_c(FONT_SERIF, 19, cx, cy - 78, "E. VITALE", 0xFF5A4A3A); d2_text_c(FONT_SANS, 13, cx, cy + 62, "CHICAGO", 0xFF5A4A3A);
    d2_text_c(FONT_SANS, 22, cx, UI_H - 92, Q.uiFail ? "Cisza. To nie ta godzina." : Q.hint ? Q.hint : "", Q.uiFail ? UI_RED : UI_GOLD);
    d2_text_c(FONT_SANS, 19, cx, UI_H - 60, "A / D — przesuń wskazówki (Shift szybciej), E — zatwierdź", UI_CREAM);
  }
}
