/* Rdzeń: stan bohatera, zapis/wczytanie, tryby gry, pętla klatki, sterownik testów. */
#include "engine.h"
#include "lokale.h"
#include "miasto.h"
#include "kx_pop.h"
#include "kolej.h"
#include "tramwaj.h"
#include "statek.h"
#include "kx_prof.h"
#include "kx_ui.h"
#include "kx_weather.h"
#include "kx_coll.h"
#include "kx_prof.h"
#include <time.h>

int g_headbob = 0;
int g_carview = 1, g_sport = 0;

void kx_game_look(void) {
  if (g_mode != MODE_WORLD || !g_want_mouse_capture) return;
  float sens = g_mouse_sens / 5.0f;
  world_look(g_mouse_dx * sens, g_mouse_dy * sens);
  g_mouse_dx = g_mouse_dy = 0;
}
Hero H;
int g_mode = MODE_TITLE;
long g_frame;
int g_fade;
int g_autoplay, g_storyboard;
int g_testdrv;
int g_autofade;
extern int g_forceChoice;
extern int g_forceQ[64], g_forceN, g_forceI;
extern const char STORY_TXT[];

/* ---------------------------------------------------------------- bohater */
int g_free; /* zwiedzanie nowego miasta: bez fabuły i bez zapisu */
void hero_new(void) {
  memset(&H, 0, sizeof H); g_free = 0;
  H.hp = H.mhp = 100;
  H.gold = 20;
  H.clock = 17 * 60 + 40; /* początek gry: późne popołudnie, zaraz zmierzch */
  H.day = 1;
  W.retMap = -1;
  law_clear(); garage_reset(); mission_reset(); events_reset(); domy_new(); wyrok_new();
  H.hasWpn[WPN_FISTS] = 1;
  H.weapon = WPN_FISTS;
}

void game_free(void) { /* nowe miasto bez fabuły: przy stacji, z autem przy krawężniku i pistoletem w kieszeni */
  int m = map_find("chicago"); if (m < 0) return;
  script_abort(); hero_new(); combat_init(); tycoon_init(); g_free = 1; stroj_zaloz(1); stroj_daj(0); /* kamizelka i podwinięte rękawy: garnitur trzeba sobie kupić */ H.gold = 500; H.clock = 11 * 60; H.hasWpn[WPN_PISTOL] = 1; H.ammo[WPN_PISTOL] = 42;
  world_load_map(m, 1945, 1168, DIR_LEFT); game_set_mode(MODE_WORLD); g_fade = 255; g_autofade = 1;
  float x, y, z, yw; kol_station(5, 0, &x, &y, &z, &yw); W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = y; W.yaw = yw; W.vx = W.vz = W.jumpY = 0; city_stream(x, z, 1);
  W.px = W.ppx = x - sinf(yw) * 1.2f; W.pz = W.ppz = z - cosf(yw) * 1.2f; auta_debug("put", 0); auta_debug("own", 1);
  snprintf(H.objective, sizeof H.objective, "Zwiedzaj nowe Chicago. Schody obok prowadzą na peron kolei, plan miasta jest pod M."); hud_new_goal();
}

void quest_set(const char *id, const char *text) {
  for (int i = 0; i < H.nq; i++)
    if (!strcmp(H.q[i].id, id)) {
      snprintf(H.q[i].text, sizeof H.q[i].text, "%s", text);
      H.q[i].done = 0;
      Quest q = H.q[i];
      for (int k = i; k < H.nq - 1; k++) H.q[k] = H.q[k + 1];
      H.q[H.nq - 1] = q;
      ui_toast("Dziennik zaktualizowany");
      return;
    }
  if (H.nq >= MAX_QUESTS) {
    for (int k = 0; k < H.nq - 1; k++) H.q[k] = H.q[k + 1];
    H.nq--;
  }
  Quest *q = &H.q[H.nq++];
  snprintf(q->id, sizeof q->id, "%s", id);
  snprintf(q->text, sizeof q->text, "%s", text);
  q->done = 0;
  ui_toast("Nowe zadanie w dzienniku");
}

void quest_done(const char *id) {
  for (int i = 0; i < H.nq; i++)
    if (!strcmp(H.q[i].id, id) && !H.q[i].done) { H.q[i].done = 1; ui_toast("Zadanie wykonane"); }
}

/* ---------------------------------------------------------------- zapis */
static void save_path(char *out, size_t n) { snprintf(out, n, "%skronix_rodzina_zapis.txt", g_data_dir); }

int save_exists(void) {
  char p[600];
  save_path(p, sizeof p);
  FILE *f = fopen(p, "r");
  if (!f) return 0;
  fclose(f);
  return 1;
}

int save_game(void) {
  if (g_free) return 0;
  if (wyrok_active()) return 0; /* w celi i w konwoju nie ma zapisu */
  char p[600];
  save_path(p, sizeof p);
  FILE *f = fopen(p, "w");
  if (!f) return 0;
  fprintf(f, "KRONIX3D 1\n");
  int gen = domy_slot(W.map) >= 0 && W.retMap >= 0; /* wnętrze z generatora: po wczytaniu stoimy przed drzwiami */
  float sx = gen ? W.retX : W.px, sz = gen ? W.retZ : W.pz, sy = gen ? W.retYaw : W.yaw; lok_prog(&sx, &sz, &sy); /* w domu nowego miasta tak samo: przed progiem */
  fprintf(f, "map %s %d %d %d\n", S.maps[gen ? W.retMap : W.map].id, (int)floorf(sx), (int)floorf(sz), 0);
  fprintf(f, "yaw %f\n", sy);
  fprintf(f, "clock %d %d\n", H.clock, H.day);
  if (W.retMap >= 0 && W.retMap < S.nmaps) fprintf(f, "ret %s %f %f %f\n", S.maps[W.retMap].id, W.retX, W.retZ, W.retYaw);
  fprintf(f, "hero %d %d %d %d %ld %d\n", H.hp, H.mhp, H.armor, H.gold, H.playFrames, H.weapon);
  for (int w = 0; w < WPN_COUNT; w++) fprintf(f, "wpn %d %d %d %d\n", w, H.hasWpn[w], H.ammo[w], H.clip[w]);
  fprintf(f, "obj %s\n", H.objective);
  for (int i = 0; i < S.nitems; i++) if (H.inv[i]) fprintf(f, "inv %s %d\n", S.items[i].id, H.inv[i]);
  for (int i = 0; i < S.nvars; i++) if (H.vars[i]) fprintf(f, "var %s %d\n", S.varnames[i], H.vars[i]);
  for (int i = 0; i < H.nq; i++) fprintf(f, "quest %s %d %s\n", H.q[i].id, H.q[i].done, H.q[i].text);
  { char nm[40]; int off; if (script_pos(nm, sizeof nm, &off)) fprintf(f, "resume %s %d\n", nm, off); }
  garage_save(f);
  domy_save(f); wyrok_save(f);
  tycoon_save(f);
  fclose(f);
  return 1;
}

/* autozapis: po zmianie mapy, nowym celu, końcu dnia i co 4 minuty gry — tylko w bezpiecznej
 * chwili (bez walki, bez trwającej sceny, nie w trakcie akcji „op_”) */
static int asPending;
static long asLastFrame;
static int asShowT;
void autosave_request(void) { asPending = 1; }
int autosave_indicator(void) { return asShowT; }
static void autosave_tick(void) {
  if (asShowT > 0) asShowT--;
  if (((g_testdrv || g_autoplay) && !KX_ENV("KX_AUTOSAVE_TEST")) || g_mode != MODE_WORLD) return;
  if (H.playFrames - asLastFrame > 60L * 60 * 4) asPending = 1;
  if (!asPending) return;
  if (script_active() || wyrok_active() || W.trans || g_fade > 0 || world_enemies_alive() > 0 || law_stars() > 0 || H.hp <= 0) return;
  if (!strncmp(S.maps[W.map].id, "op_", 3)) return;
  if (save_game()) asShowT = 150;
  asPending = 0;
  asLastFrame = H.playFrames;
}

int load_game(void) {
  char p[600];
  save_path(p, sizeof p);
  FILE *f = fopen(p, "r");
  if (!f) return 0;
  static char line[1400];
  if (!fgets(line, sizeof line, f) || strncmp(line, "KRONIX3D", 8)) { fclose(f); return 0; }
  hero_new();
  combat_init();
  tycoon_init();
  char mapId[64] = "", rsName[64] = "";
  int rsOff = 0;
  int mx = 0, my = 0, md = 0;
  int retMapId = -1;
  float retXf = 0, retZf = 0, retYf = 0;
  float yaw = 0;
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    char a[64];
    int v, w, x1, x2;
    if (!strncmp(line, "map ", 4)) sscanf(line + 4, "%63s %d %d %d", mapId, &mx, &my, &md);
    else if (!strncmp(line, "yaw ", 4)) yaw = (float)atof(line + 4);
    else if (!strncmp(line, "clock ", 6)) sscanf(line + 6, "%d %d", &H.clock, &H.day);
    else if (!strncmp(line, "ret ", 4)) { char rm[64]; float a, b, c; if (sscanf(line + 4, "%63s %f %f %f", rm, &a, &b, &c) == 4) { retMapId = map_find(rm); retXf = a; retZf = b; retYf = c; } }
    else if (!strncmp(line, "hero ", 5)) sscanf(line + 5, "%d %d %d %d %ld %d", &H.hp, &H.mhp, &H.armor, &H.gold, &H.playFrames, &H.weapon);
    else if (!strncmp(line, "wpn ", 4) && sscanf(line + 4, "%d %d %d %d", &w, &v, &x1, &x2) == 4 && w >= 0 && w < WPN_COUNT) { H.hasWpn[w] = v; H.ammo[w] = x1; H.clip[w] = x2; }
    else if (!strncmp(line, "resume ", 7)) sscanf(line + 7, "%63s %d", rsName, &rsOff);
    else if (!strncmp(line, "obj ", 4)) snprintf(H.objective, sizeof H.objective, "%s", line + 4);
    else if (!strncmp(line, "inv ", 4) && sscanf(line + 4, "%63s %d", a, &v) == 2) { int it = item_find(a); if (it >= 0) H.inv[it] = v; }
    else if (!strncmp(line, "var ", 4) && sscanf(line + 4, "%63s %d", a, &v) == 2) { int k = var_find(a, 1); if (k >= 0) H.vars[k] = v; }
    else if (!strncmp(line, "quest ", 6) && H.nq < MAX_QUESTS) {
      int done = 0, off = 0;
      if (sscanf(line + 6, "%23s %d %n", a, &done, &off) >= 2) {
        Quest *q = &H.q[H.nq++];
        snprintf(q->id, sizeof q->id, "%s", a);
        q->done = done;
        snprintf(q->text, sizeof q->text, "%s", line + 6 + off);
      }
    } else if (!garage_load_line(line) && !(domy_load_line(line) || wyrok_load_line(line))) tycoon_load_line(line);
  }
  fclose(f);
  int m = map_resolve(mapId, &mx, &my);
  if (!strncmp(mapId, "op_", 3) && S.hqMap[0]) { m = map_find(S.hqMap); mx = S.hqX; my = S.hqY; md = S.hqDir; } /* zapis z akcji: wracamy do kwatery */
  if (m < 0) return 0;
  if (H.hp <= 0) H.hp = H.mhp;
  script_abort();
  world_load_map(m, mx, my, md);
  W.yaw = yaw;
  W.retMap = retMapId; W.retX = retXf; W.retZ = retZf; W.retYaw = retYf;
  game_set_mode(MODE_WORLD);
  g_autofade = 1;
  if (rsName[0]) script_resume(rsName, rsOff); /* misja od punktu kontrolnego */
  return 1;
}

/* ---------------------------------------------------------------- tryby */
void game_set_mode(int m) {
  g_mode = m;
  if (m == MODE_ENDING || m == MODE_TITLE || m == MODE_GAMEOVER) { g_fade = 0; g_autofade = 0; } /* te ekrany mają własne wejście: kurtyna po „fade out” ze skryptu zasłoniłaby je na zawsze */
  input_clear();
}

/* ---------------------------------------------------------------- debug / testy */
void game_debug(const char *cmdline) {
  char buf[256];
  snprintf(buf, sizeof buf, "%s", cmdline);
  char *t[14];
  int n = 0;
  for (char *s = strtok(buf, " "); s && n < 14; s = strtok(NULL, " ")) t[n++] = s;
  if (!n) return;
  if (!strcmp(t[0], "newgame")) {
    script_abort();
    hero_new();
    combat_init();
    tycoon_init();
    world_load_map(map_find(S.startMap), S.startX, S.startY, S.startDir);
    game_set_mode(MODE_WORLD);
    g_fade = 0;
    if (S.startScript[0]) script_start(script_find(S.startScript), NULL);
  } else if (!strcmp(t[0], "kule")) { pociski_debug(n, t);
  } else if (!strcmp(t[0], "warp") && n >= 4) {
    script_abort();
    { int wx = atoi(t[2]), wy = atoi(t[3]); int wm = map_resolve(t[1], &wx, &wy); world_load_map(wm, wx, wy, n > 4 ? atoi(t[4]) : DIR_DOWN); }
    game_set_mode(MODE_WORLD);
    g_fade = 0;
  } else if (!strcmp(t[0], "look") && n >= 3) { W.yaw = (float)atof(t[1]); W.pitch = (float)atof(t[2]); }
  else if (!strcmp(t[0], "pos") && n >= 3) { W.px = W.ppx = (float)atof(t[1]); W.pz = W.ppz = (float)atof(t[2]); W.gy = world_ground(W.px, W.pz); city_stream(W.px, W.pz, 1); }
  else if (!strcmp(t[0], "set") && n >= 3) H.vars[var_find(t[1], 1)] = atoi(t[2]);
  else if (!strcmp(t[0], "give") && n >= 2) { int it = item_find(t[1]); if (it >= 0) H.inv[it] += n > 2 ? atoi(t[2]) : 1; }
  else if (!strcmp(t[0], "weapon") && n >= 2) { int w = atoi(t[1]); if (w >= 0 && w < WPN_COUNT) { H.hasWpn[w] = 1; H.ammo[w] += 100; H.weapon = w; } }
  else if (!strcmp(t[0], "clip") && n >= 2 && t[1][0] >= '0' && t[1][0] <= '9') H.clip[H.weapon] = atoi(t[1]);
  else if (!strcmp(t[0], "cash") && n >= 2) H.gold += atoi(t[1]);
  else if (!strcmp(t[0], "kasa") && n >= 2) H.gold = atoi(t[1]); /* dokładna kwota: testy nie zależą od wyborów w prologu */
  else if (!strcmp(t[0], "tofiller")) station_debug_filler();
  else if (!strcmp(t[0], "tostation")) { float x, z; if (town_pump_near(W.px, W.pz, 1e4f, &x, &z)) { W.px = W.ppx = x + (n > 1 ? (float)atof(t[1]) : 0.8f); W.pz = W.ppz = z; W.yaw = -1.5707963f; W.pitch = 0; printf("dystrybutor %.1f %.1f\n", x, z); } } /* twarzą do najbliższego dystrybutora */
  else if (!strcmp(t[0], "script") && n >= 2) { int s = script_find(t[1]); if (s >= 0) script_start(s, NULL); else fprintf(stderr, "debug: brak skryptu %s\n", t[1]); }
  else if (!strcmp(t[0], "shop") && n >= 2) ui_open_shop((const char **)t + 1, n - 1);
  else if (!strcmp(t[0], "spawn") && n >= 4) world_spawn(t[1], atoi(t[2]), atoi(t[3]), n > 4);
  else if (!strcmp(t[0], "heal")) { H.hp = H.mhp; }
  else if (!strcmp(t[0], "quality") && n >= 2) quality_apply(atoi(t[1]));
  else if (!strcmp(t[0], "bloom") && n >= 2) g_cfg.bloom = atoi(t[1]);
  else if (!strcmp(t[0], "fpp") && n >= 9) { float v[9] = {0}; for (int i = 0; i < 9 && i + 3 < n; i++) v[i] = (float)atof(t[i + 3]); weapon_tune(atoi(t[1]), atoi(t[2]), v); }
  else if (!strcmp(t[0], "killall")) { for (int i = 0; i < W.n; i++) if (W.ents[i].hostile && !W.ents[i].dead) { W.ents[i].dead = 1; W.ents[i].deadT = 24; } }
  else if (!strcmp(t[0], "god")) g_autoplay = 2;
  else if (!strcmp(t[0], "title")) ui_title_enter();
  else if (!strcmp(t[0], "free")) game_free();
  else if (!strcmp(t[0], "hurt") && n >= 2) world_hurt_player(atoi(t[1]));
  else if (!strcmp(t[0], "tycoon")) { if (!tycoon_active()) tycoon_start(10); tycoon_open(); }
  else if (!strcmp(t[0], "mission") && n >= 3) printf("mission: %d\n", tycoon_debug_mission(atoi(t[1]), atoi(t[2])));
  else if (!strcmp(t[0], "beat") && n >= 2) { printf("beat %s (tryb %d)\n", t[1], g_mode); tycoon_debug_beat(atoi(t[1])); }
  else if (!strcmp(t[0], "ledger")) tycoon_open();
  else if (!strcmp(t[0], "carshow")) cars_showcase(n > 1 ? atoi(t[1]) : 0, n > 2 ? (float)atof(t[2]) : 99);
  else if (!strcmp(t[0], "auto")) auta_debug(n > 1 ? t[1] : "", n > 2 ? (float)atof(t[2]) : 0);
  else if (!strcmp(t[0], "drive")) printf("drive: %d\n", cars_enter());
  else if (!strcmp(t[0], "car")) cars_debug();
  else if (!strcmp(t[0], "ruch")) { void cars_ruch(int); cars_ruch(n > 1 ? atoi(t[1]) : 0); }
  else if (!strcmp(t[0], "man") && n >= 3) world_debug_man(human_find(t[1]), (float)atof(t[2]));
  else if (!strcmp(t[0], "drop") && n >= 4) world_debug_drop((float)atof(t[1]), (float)atof(t[2]), (float)atof(t[3])); /* siła, kierunek, wysokość */
  else if (!strcmp(t[0], "raise")) world_debug_raise();
  else if (!strcmp(t[0], "traf") && n >= 2) combat_debug_hit(t[1][0], n > 2 ? atoi(t[2]) : 0); /* traf h|b|a|l|f [1 = przeżyje] */
  else if (!strcmp(t[0], "trafp") && n >= 2) people_debug_hit(t[1][0], n > 2 ? atoi(t[2]) : 0);
  else if (!strcmp(t[0], "scenka") && n >= 3 && !strcmp(t[1], "do")) scenki_goto(t[2]);
  else if (!strcmp(t[0], "scenka") && n >= 3 && !strcmp(t[1], "oko")) { /* scenka oko ROLA [ODLEGŁOŚĆ] [WYSOKOŚĆ]: kamera naprzeciw aktora */
    float x, z, y, c[5]; if (scenki_eye(atoi(t[2]), n > 3 ? (float)atof(t[3]) : 2.6f, &x, &z, &y)) { c[0] = x; c[1] = world_ground(x, z) + (n > 4 ? (float)atof(t[4]) : 0.85f); c[2] = z; c[3] = y; c[4] = -0.12f; world_debug_cam(c); W.yaw = y; }
  }
  else if (!strcmp(t[0], "scenka") && n >= 2) { int ok = scenki_force(t[1]); printf("scenka %s: %s\n", t[1], ok < 0 ? "BŁĄD: nie ma takiej" : ok ? "gra" : "brak obsady"); }
  else if (!strcmp(t[0], "scenka")) scenki_debug();
  else if (!strcmp(t[0], "gdzie")) { CarInfo c; int k = car_player(); memset(&c, 0, sizeof c); if (k >= 0) cars_info(k, &c); printf("gdzie: %.2f,%.2f,%.2f patrzy %.2f auto %d (%.2f,%.2f,%.2f predkosc %.2f) kurtyna %d skrypt %d\n", W.px, W.gy, W.pz, W.yaw, k, c.x, c.y, c.z, c.speed, g_fade, script_running()); }
  else if (!strcmp(t[0], "ranni")) ranni_debug();
  else if (!strcmp(t[0], "rposa") && n >= 2) ranni_debug_pose(atoi(t[1])); /* poza rannego 0..7; -1 = opatrzony */
  else if (!strcmp(t[0], "go") && n >= 5) world_debug_go((float)atof(t[1]), (float)atof(t[2]), (float)atof(t[3]), atoi(t[4])); /* obrót, przód, bok, animacja */
  else if (!strcmp(t[0], "clip") && n >= 2) world_debug_clip(human_clip(t[1]), n > 2 ? (float)atof(t[2]) : -1); /* clip NAZWA [0..1]: poza ustawionych postaci */
  else if (!strcmp(t[0], "hold") && n >= 2) world_debug_hold(atoi(t[1]), n > 2 ? atoi(t[2]) : 0, n > 3 ? (float)atof(t[3]) : 0); /* hold RZECZ [BROŃ [ODLEGŁOŚĆ]] */
  else if (!strcmp(t[0], "potrac")) { if (!people_debug_bump(n > 1 ? atoi(t[1]) : 0)) printf("potrac: brak przechodnia\n"); }
  else if (!strcmp(t[0], "mina")) { extern int g_faceTest, g_faceTalk; g_faceTest = n > 1 ? kxf_mood(t[1]) : -1; g_faceTalk = n > 2; if (n > 1 && g_faceTest < 0) printf("mina: BŁĄD, nie ma %s\n", t[1]); } /* mina NAZWA [mowi]: ta sama mina u wszystkich, samo mina = zwykłe */
  else if (!strcmp(t[0], "reach")) world_reach_test();
  else if (!strcmp(t[0], "lineup") && n >= 4) { /* lineup ANIM YAW typ1 typ2 ... */
    int ty[8], k = 0;
    for (int i = 3; i < n && k < 8; i++) { int h = t[i][0] == '@' ? human_variant(atoi(t[i] + 1), (unsigned)atoi(strchr(t[i], '.') ? strchr(t[i], '.') + 1 : "1"), t[i][strlen(t[i]) - 1] == 'z') : human_find(t[i]); if (h >= 0) ty[k++] = h; } /* @RODZAJ.ZIARNO[z] = przechodzień (z: ubrany na chłód) */
    world_debug_lineup(ty, k, atoi(t[1]), (float)atof(t[2]));
  }
  else if (!strcmp(t[0], "wystawa") && n >= 3) { float w[5] = {0, 1, 2, 0.5f, 1}; for (int i = 1; i < n && i < 6; i++) w[i - 1] = (float)atof(t[i]); extern int model_debug_find(const char *); int k = model_debug_find(t[1]); if (k >= 0) w[0] = (float)k; world_debug_models(w); } /* wystawa NAZWA ILE ODLEGŁOŚĆ OBRÓT ODSTĘP */
  else if (!strcmp(t[0], "hud") && n >= 2) { extern int g_hudOff; g_hudOff = !atoi(t[1]); }
  else if (!strcmp(t[0], "toshop") && n >= 2) { float x, z, y; if (city_shop_find(atoi(t[1]), &x, &z, &y)) { W.px = x; W.pz = z; W.yaw = y; W.pitch = 0; } else printf("brak sklepu %s\n", t[1]); }
  else if (!strcmp(t[0], "cfg") && n >= 3) {
    int v = atoi(t[2]);
    if (!strcmp(t[1], "ssr")) g_cfg.ssr = v; else if (!strcmp(t[1], "fov")) g_cfg.fov = v; else if (!strcmp(t[1], "ssao")) g_cfg.ssao = v; else if (!strcmp(t[1], "shadows")) g_cfg.shadows = v;
    else if (!strcmp(t[1], "lights")) g_cfg.maxLights = v; else if (!strcmp(t[1], "msaa")) { g_cfg.msaa = v; r_resize(g_winW, g_winH); }
    else if (!strcmp(t[1], "scale")) r_set_quality_scale(v);
    else if (!strcmp(t[1], "detail")) g_cfg.detail = v / 100.0f; /* w procentach */
    else if (!strcmp(t[1], "auto")) g_cfg.autoq = g_cfg.dynres = v;
    else if (!strcmp(t[1], "jakosc")) quality_apply(v); /* 0 niska .. 3 ultra */
  }
  else if (!strcmp(t[0], "mark") && n >= 3) world_marker_set(W.map, atoi(t[1]), atoi(t[2]), NULL);
  else if (!strcmp(t[0], "night") && n >= 2) { H.clock = atoi(t[1]) ? 23 * 60 : 12 * 60; clock_weather_rain(n > 2 ? (float)atof(t[2]) : 0.0f); }
  else if (!strcmp(t[0], "time") && n >= 2) { H.clock = (int)(atof(t[1]) * 60) % 1440; }
  else if (!strcmp(t[0], "rain") && n >= 2) clock_weather_rain((float)atof(t[1]));
  else if (!strcmp(t[0], "wx") && n >= 2) { extern KxWeather g_wx; int k = kxw_find(t[1]); if (k == KXW_CLEAR || k == KXW_FAIR) g_wx.wet = g_wx.puddle = g_wx.snow = 0; clock_weather(k, 1); } /* wx clear|fair|overcast|fog|drizzle|rain|storm|snow|blizzard|auto */
  else if (!strcmp(t[0], "day") && n >= 2) { H.day = atoi(t[1]); clock_update_env(); }
  else if (!strcmp(t[0], "brk")) { extern void brk_debug(int, float, int); brk_debug(atoi(t[1]), n > 2 ? (float)atof(t[2]) : 8, n > 3 ? atoi(t[3]) : 0); }
  else if (!strcmp(t[0], "flash")) { extern KxWeather g_wx; g_wx.flash = 1; g_wx.flashT = 0.54f; g_wx.thunderV = g_wx.boltV = 1; g_wx.boltSeed = W.time * 0.37f; g_wx.boltAz = n > 1 ? (float)atof(t[1]) : 0; }
  else if (!strcmp(t[0], "state")) printf("stan: px=%.4f pz=%.4f yaw=%.4f pitch=%.4f bob=%.4f ppx=%.4f alpha=%.2f shake=%d\n", W.px, W.pz, W.yaw, W.pitch, W.bob, W.ppx, g_alpha, g_shake);
  else if (!strcmp(t[0], "endday")) { int k = n > 1 ? atoi(t[1]) : 1; for (int i = 0; i < k; i++) tycoon_end_day(); }
  else if (!strcmp(t[0], "options")) ui_open_options();
  else if (!strcmp(t[0], "mode") && n >= 2) game_set_mode(!strcmp(t[1], "world") ? MODE_WORLD : !strcmp(t[1], "menu") ? MODE_MENU : MODE_TITLE);
  else if (!strcmp(t[0], "pause")) ui_open_pause();
  else if (!strcmp(t[0], "plan")) ui_open_plan();
  else if (!strcmp(t[0], "crime") && n >= 2) law_crime(atoi(t[1]), W.px, W.pz);
  else if (!strcmp(t[0], "law")) law_debug();
  else if (!strcmp(t[0], "wyrok") && n >= 2) wyrok_debug(t[1], n > 2 ? t[2] : "0");
  else if (!strcmp(t[0], "lokal")) { void lok_debug(const char *, const char *, const char *); lok_debug(n > 1 ? t[1] : "", n > 2 ? t[2] : "0", n > 3 ? t[3] : "0"); }
  else if (!strcmp(t[0], "dom")) domy_debug(n > 1 ? t[1] : "", n > 2 ? t[2] : "0", n > 3 ? t[3] : "0"); /* dom KTÓRE NUMER [piętro|mieszkanie], dom test */
  else if (!strcmp(t[0], "event") && n >= 2) printf("event %s: %d\n", t[1], events_force(t[1]));
  else if (!strcmp(t[0], "facecop")) law_face();
  else if (!strcmp(t[0], "kufer")) law_trunk();
  else if (!strcmp(t[0], "animqa")) human_anim_qa(human_find("vincenzo"));
  else if (!strcmp(t[0], "kabina")) kokpit_qa(n > 1 ? atoi(t[1]) : -1, n > 2 ? 2 : 1);
  else if (!strcmp(t[0], "kierowcy")) kokpit_drivers();
  else if (!strcmp(t[0], "stroj")) kokpit_tune(n > 1 ? atoi(t[1]) : 0, n > 2 ? atoi(t[2]) : 1, n > 3 ? (float)atof(t[3]) : 10);
  else if (!strcmp(t[0], "wsiadanie")) kokpit_board_qa(n > 1 ? atoi(t[1]) : -1);
  else if (!strcmp(t[0], "skoki") && n >= 4) { /* skoki X Z YAW [KROK KROKI KLATKI PITCH NAZWA]: idzie prosto i szuka tego, co zmienia się na oczach */
    static char nm[40]; float c[5] = {(float)atof(t[1]), 0, (float)atof(t[2]), (float)atof(t[3]), n > 7 ? (float)atof(t[7]) : 0}, dl = n > 4 ? (float)atof(t[4]) : 0.5f; int N = n > 5 ? atoi(t[5]) : 100, K = n > 6 ? atoi(t[6]) : 15; snprintf(nm, sizeof nm, "%s", n > 8 ? t[8] : "skoki");
    W.px = W.ppx = c[0]; W.pz = W.ppz = c[2]; W.yaw = c[3]; W.gy = world_ground(c[0], c[2]); city_stream(c[0], c[2], 1); KxPop p; kxpop_begin(&p, nm);
    for (int i = 0; i < N; i++) { c[0] += sinf(c[3]) * dl; c[2] += cosf(c[3]) * dl; W.px = W.ppx = c[0]; W.pz = W.ppz = c[2]; W.gy = world_ground(c[0], c[2]); c[1] = W.gy + 0.78f; world_debug_cam(c); if (!i) kx_game_draw(); kx_game_draw(); kxpop_before(&p); for (int k = 0; k < K; k++) { mi_stream(c[0], c[2], 0); lok_update(); } kx_game_draw(); char tg[64]; snprintf(tg, sizeof tg, "%.1f %.1f", c[0], c[2]); kxpop_after(&p, tg); }
    kxpop_end(&p); world_debug_cam(NULL);
  }
  else if (!strcmp(t[0], "bldstat")) { extern void bld_stat(void); bld_stat(); }
  else if (!strcmp(t[0], "rosliny")) { extern int mi_audyt(int); mi_audyt(1); } /* krzaki, żywopłoty i kwiaty nad chodnikami na całej mapie */
  else if (!strcmp(t[0], "ubranie") && n >= 2) fit_debug(t[1], n > 2 ? atoi(t[2]) : 0); /* otworz 0/1/2/4/8, komplet NR, rzad NR, obrot STOPNIE, wszystko */
  else if (!strcmp(t[0], "przeswity")) human_wear_qa(n > 1 ? t[1] : NULL);
  else if (!strcmp(t[0], "stawy")) { if (n > 1) human_joint_watch(atoi(t[1])); else human_joint_qa(1); }
  else if (!strcmp(t[0], "slepi")) law_blind(n > 1 ? (float)atof(t[1]) : 10);
  else if (!strcmp(t[0], "blokada")) law_block(n > 1 ? (float)atof(t[1]) : 14);
  else if (!strcmp(t[0], "pilot") && n >= 2) cars_autopilot(atoi(t[1]));
  else if (!strcmp(t[0], "place") && n >= 2) { float x, z, a; if (cars_curb_spot(W.px, W.pz, &x, &z, &a)) { cars_place(atoi(t[1]), 1, x, z, a, 0); W.px = W.ppx = x + sinf(a) * -1.1f; W.pz = W.ppz = z - cosf(a) * 1.1f; } }
  else if (!strcmp(t[0], "garage") && n >= 2) garage_open(atoi(t[1]));
  else if (!strcmp(t[0], "kto")) cars_who(n > 1 ? atoi(t[1]) : 0, n > 2 ? human_find(t[2]) : -1); /* kto 0|1 POSTAĆ: kto siedzi w aucie gracza */
  else if (!strcmp(t[0], "oko")) { float v[5]; for (int i = 0; i < 5; i++) v[i] = n > i + 1 ? (float)atof(t[i + 1]) : 0; cars_oko(n > 5 ? v : NULL); }
  else if (!strcmp(t[0], "cam") || !strcmp(t[0], "eye")) { /* eye: Y liczone od gruntu; cam X Y Z YAW PITCH (kwartały wokół kamery) albo samo cam = wyłącz */
    float c[5];
    for (int i = 0; i < 5; i++) c[i] = i + 1 < n ? (float)atof(t[i + 1]) : 0;
    if (t[0][0] == 'e') c[1] += world_ground(c[0], c[2]);
    world_debug_cam(n > 1 ? c : NULL);
    if (n > 1) { W.px = W.ppx = c[0]; W.pz = W.ppz = c[2]; W.gy = world_ground(c[0], c[2]); city_stream(c[0], c[2], 1); }
  }
  else if (!strcmp(t[0], "people")) people_debug();
  else if (!strcmp(t[0], "drogi") && Mi) { /* ulice zachodzące na siebie i odcinki za krótkie na dwa skrzyżowania */
    static float at[256][2]; static int w[256][2]; const KxRoads *r = &Mi->road; int k = kxr_conflicts(r, n > 1 ? (float)atof(t[1]) : 0.3f, at, w, 256);
    printf("drogi: %d miejsc, gdzie ulica zachodzi na inną; %d odcinków za krótkich\n", k, r->ntight);
    for (int i = 0; i < k && i < 256; i++) { printf("  x=%.0f z=%.0f:", at[i][0], at[i][1]); for (int q = 0; q < 2; q++) if (w[i][q] > 0) printf(" odcinek %d (%s)", w[i][q] - 1, Mi->txt + Mi->ename[w[i][q] - 1]); else printf(" skrzyżowanie %d (%.0f %.0f)", -1 - w[i][q], r->node[-1 - w[i][q]].x, r->node[-1 - w[i][q]].z); printf("\n"); }
    for (int e = 0; e < r->nedge; e++) { const KxrEdge *E = &r->edge[e]; if (E->len - E->ta - E->tb < 1.6f) printf("  krótki: %d (%s) %.0f %.0f - %.0f %.0f, %.1f\n", e, Mi->txt + Mi->ename[e], r->node[E->a].x, r->node[E->a].z, r->node[E->b].x, r->node[E->b].z, E->len); } }
  else if (!strcmp(t[0], "tlum") && n >= 2) g_pedBudget = atoi(t[1]);
  else if (!strcmp(t[0], "obst") && n >= 3) people_debug_map((float)atof(t[1]), (float)atof(t[2]));
  else if (!strcmp(t[0], "spot") && n >= 2) people_debug_spot(t[1]);
  else if (!strcmp(t[0], "baygo") && n >= 3) work_debug_go(atoi(t[1]), atoi(t[2])); /* baygo NR 0 | ŁADUNEK */
  else if (!strcmp(t[0], "bay") && n >= 2) { /* bay NR [KĄT] [ODLEGŁOŚĆ]: gracz przed miejscem załadunku */
    float x, z, a, ang = n >= 3 ? (float)atof(t[2]) : 0.9f, r = n >= 4 ? (float)atof(t[3]) : 3.6f;
    if (work_debug(atoi(t[1]), &x, &z, &a)) {
      float cx = x + sinf(a) * 1.7f, cz = z + cosf(a) * 1.7f; W.px = W.ppx = cx + sinf(a + ang) * r; W.pz = W.ppz = cz + cosf(a + ang) * r; W.yaw = a + ang + PI_F; W.pitch = -0.08f; W.gy = world_ground(W.px, W.pz); city_stream(W.px, W.pz, 1); cars_init_map(); people_map(); if (n >= 6) work_debug_mode(atoi(t[1]), atoi(t[4]), atoi(t[5]));
    }
  }
  else if (!strcmp(t[0], "ride") && n >= 3) printf("przejazd: %d\n", streetlife_board(atoi(t[1]), atoi(t[2])));
  else if (!strcmp(t[0], "tramwaj")) trm_debug(n, t);
  else if (!strcmp(t[0], "statek")) { stk_debug(n - 1, t + 1); city_stream(W.px, W.pz, 1); }
  else if (!strcmp(t[0], "kolej")) { if (n >= 3 && !strcmp(t[1], "przewin")) kol_skip((float)atof(t[2])); else if (n >= 3 && !strcmp(t[1], "bot")) kol_bot(atoi(t[2])); else if (n >= 3 && !strcmp(t[1], "yaw")) { W.yaw = (float)atof(t[2]); W.pitch = n > 3 ? (float)atof(t[3]) : 0; } else if (n >= 2) { float x, y, z, yw; kol_station(atoi(t[1]), n > 2 ? atoi(t[2]) : 0, &x, &y, &z, &yw); W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = y; W.yaw = yw; W.jumpY = 0; } else kol_debug(); }
  else if (!strcmp(t[0], "station") && n >= 2) { float x, z, y; if (town_station_spot(atoi(t[1]), 0, &x, &z, &y)) { W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = y; W.gy = world_ground(x, z); city_stream(x, z, 1); } }
  else if (!strcmp(t[0], "deck")) { W.gy = world_ground_at(W.px, 50, W.pz); } /* na wiadukt nad graczem */
  else if (!strcmp(t[0], "save")) printf("save: %d\n", save_game());
  else if (!strcmp(t[0], "load")) printf("load: %d\n", load_game());
  else if (!strcmp(t[0], "kolizje") && n >= 5) /* kolizje X0 Y0 X1 Y1: mapa przeszkód co 0,25 kafla */
    for (float z = (float)atof(t[2]); z <= atof(t[4]); z += 0.25f) {
      printf("%6.2f ", z);
      for (float x = (float)atof(t[1]); x <= atof(t[3]); x += 0.25f) { int c = tile_at((int)x, (int)z); putchar(tile_solid(c) ? '#' : kxc_overlap(city_coll(), x, z, 0.03f, KXC_SOLID) ? 'O' : cars_block(x, z, 0) ? 'a' : c == '.' ? '.' : ' '); }
      printf("|\n");
    }
  else if (!strcmp(t[0], "botgo") && n >= 3) bot_go((float)atof(t[1]), (float)atof(t[2]));
  else if (!strcmp(t[0], "ucieczka") && n >= 2) bot_flee(atoi(t[1]));
  else if (!strcmp(t[0], "gwiazdki") && n >= 2) law_wanted(atoi(t[1]));
  else if (!strcmp(t[0], "bot") && n >= 2) bot_set(atoi(t[1]));
  else if (!strcmp(t[0], "dump")) {
    printf("[dump] mapa=%s pos=%.1f,%.1f tryb=%d hp=%d $=%d skrypt=%d wrogowie=%d\n", S.maps[W.map].id, W.px, W.pz, g_mode, H.hp, H.gold, script_running(), world_enemies_alive());
    for (int i = 0; i < S.nvars; i++) if (H.vars[i] && S.varnames[i][0] != '_') printf("  %s=%d\n", S.varnames[i], H.vars[i]);
    for (int i = 0; i < W.n; i++) {
      Ent *e = &W.ents[i];
      if (e->hostile || e->ally) printf("  ent %s %.1f,%.1f hp=%d st=%d dead=%d vis=%d\n", e->d->id, e->x, e->z, e->hp, e->state, e->dead, e->vis);
    }
  } else fprintf(stderr, "debug: nieznane polecenie '%s'\n", t[0]);
}

static char *tdLines[4096];
static int tdN, tdI, tdWait, tdHold[BTN_COUNT];
static float tdMouseX, tdMouseY;
static int btn_parse(const char *s) {
  static const char *names[BTN_COUNT] = {"up", "down", "left", "right", "a", "b", "run", "fire", "reload",
                                         "sl", "sr", "tl", "tr", "tab", "w1", "w2", "w3", "w4", "wnext", "n", "quick", "jump", "map", "crouch", "aim", "book", "wprev"};
  for (int i = 0; i < BTN_COUNT; i++) if (!strcmp(s, names[i])) return i;
  return -1;
}

void testdrv_load(const char *path) {
  FILE *f = fopen(path, "r");
  if (!f) { fprintf(stderr, "brak skryptu testowego %s\n", path); return; }
  char line[1400];
  while (fgets(line, sizeof line, f) && tdN < 4096) {
    line[strcspn(line, "\r\n")] = 0;
    if (!line[0] || line[0] == '#') continue;
    tdLines[tdN] = (char *)malloc(strlen(line) + 1);
    strcpy(tdLines[tdN++], line);
  }
  fclose(f);
  g_testdrv = 1;
}

static int td_probe(const char *n) { /* wartości dla expect i until: stan gry albo zmienna fabuły */
  if (!strcmp(n, "mode")) return g_mode;
  if (!strcmp(n, "dryf")) { static float x, z; int d = (int)(hypotf(W.px - x, W.pz - z) * 1900 + 0.5f); x = W.px; z = W.pz; return d; } /* o ile milimetrów przesunął się gracz od poprzedniego pytania */
  if (!strcmp(n, "tramwaj") || !strcmp(n, "tprzystanek") || !strcmp(n, "tbot") || !strcmp(n, "tbilet") || !strcmp(n, "tsiedzi") || !strcmp(n, "tpodjechal") || !strcmp(n, "tstoi")) return trm_var(n);
  if (!strcmp(n, "wagon") || !strcmp(n, "stacja") || !strcmp(n, "drzwi") || !strcmp(n, "sklad") || !strcmp(n, "bot") || !strcmp(n, "naulicy") || !strcmp(n, "pasazerowie")) return kol_var(n);
  { int lok_var(const char *, int *), w; if (lok_var(n, &w)) return w; if (stk_var(n, &w)) return w; }
  if (!strcmp(n, "stawy")) return human_joint_qa(0);
  if (!strcmp(n, "stroje")) return stroj_proba(200);
  if (!strcmp(n, "przeswity")) return human_wear_qa(NULL);
  if (!strcmp(n, "rosliny")) { extern int mi_audyt(int); return mi_audyt(1); }
  if (!strcmp(n, "kabina")) return kokpit_qa(-1, 0);
  if (!strcmp(n, "kurtyna")) return g_fade;
  if (!strcmp(n, "gold")) return H.gold;
  if (!strcmp(n, "script")) return script_running();
  if (!strcmp(n, "map")) return W.map;
  if (!strcmp(n, "enemies")) return world_enemies_alive();
  if (!strcmp(n, "hp")) return H.hp;
  if (!strcmp(n, "ranni")) return ranni_licz(0); /* ilu rannych jeszcze żyje */
  if (!strcmp(n, "wstaje")) return ranni_licz(3);
  if (!strncmp(n, "scenka", 6)) return scenki_probe(n + (n[6] == '.' ? 7 : 0)); /* scenka, scenka_mam, scenka_goni, scenka.ZNAK */
  if (!strcmp(n, "kuleje")) { int k = 0; for (int i = 0; i < W.n; i++) k += W.ents[i].vis && !W.ents[i].dead && W.ents[i].limp > 0; return k; }
  if (!strcmp(n, "stars")) return law_stars();
  if (!strcmp(n, "kontrola")) return law_stopping();
  if (!strcmp(n, "scenap")) return patrol_stage(0); /* zatrzymanie: 1 wyciąganie … 5 rozmowa, 6 do wozu … */
  if (!strcmp(n, "gliny")) return patrol_stage(1);
  if (!strcmp(n, "chwyt")) return patrol_stage(2);
  if (!strcmp(n, "blokada")) return patrol_stage(3);
  if (!strcmp(n, "auto")) return car_player() >= 0;
  if (!strcmp(n, "plywa")) return plyw_on(); /* 1: bohater płynie */
  if (!strcmp(n, "kompan")) return kompan_state(); /* 1 czeka, 2 idzie, 3 wsiada, 4 siedzi obok, 5 wysiada, 6 idzie za bohaterem */
  if (!strcmp(n, "wyrok")) return wyrok_state();
  if (!strcmp(n, "paliwo") || !strcmp(n, "silnik") || !strcmp(n, "klucz") || !strcmp(n, "akcja")) return auto_probe(n);
  if (!strncmp(n, "praca", 5)) return work_state(n[5] - '0'); /* praca0 stos, 1 paka, 2 rozładunek, 3 ludzie, 4 spłoszeni */
  if (!strcmp(n, "pistolet")) return station_state(0); /* 0 na haku, 2 w ręku, 4 we wlewie */
  if (!strcmp(n, "dlug")) return station_state(1);
  if (!strncmp(n, "ma_", 3)) { int it = item_find(n + 3); return it >= 0 ? H.inv[it] : -1; } /* ile sztuk w ekwipunku */
  int v = var_find(n, 0); return v >= 0 ? H.vars[v] : 0;
}
void testdrv_frame(void) {
  for (int b = 0; b < BTN_COUNT; b++) {
    g_btn_raw[b] = tdHold[b] > 0;
    if (tdHold[b] > 0) tdHold[b]--;
  }
  if (kol_bot(0) || trm_bot(0)) g_btn_raw[BTN_UP] = 1;
  g_mouse_dx = tdMouseX; g_mouse_dy = tdMouseY;
  if (tdWait > 0) { tdWait--; if (!tdWait) tdMouseX = tdMouseY = 0; return; }
  tdMouseX = tdMouseY = 0;
  while (tdI < tdN) {
    char *l = tdLines[tdI++];
    char cmd[32] = "", arg[400] = "";
    sscanf(l, "%31s %399[^\n]", cmd, arg);
    if (!strcmp(cmd, "wait")) { tdWait = atoi(arg); return; }
    if (!strcmp(cmd, "press")) { int b = btn_parse(arg); if (b >= 0) { tdHold[b] = 1; g_btn_raw[b] = 1; } tdWait = 2; return; }
    if (!strcmp(cmd, "hold")) {
      char bn[48]; int fr = 10; /* kilka naraz: hold up+left 60 */
      sscanf(arg, "%47s %d", bn, &fr);
      for (char *q = strtok(bn, "+"); q; q = strtok(NULL, "+")) { int b = btn_parse(q); if (b >= 0) { tdHold[b] = fr; g_btn_raw[b] = 1; } }
      tdWait = fr;
      return;
    }
    if (!strcmp(cmd, "mouse")) { int fr = 10; sscanf(arg, "%f %f %d", &tdMouseX, &tdMouseY, &fr); g_mouse_dx = tdMouseX; g_mouse_dy = tdMouseY; tdWait = fr; return; }
    if (!strcmp(cmd, "obraz")) { /* obraz NAZWA x0 y0 x1 y1 R G B [TOLERANCJA]: część obrazu ma mieć mniej więcej tę barwę, bez czarnych i wypalonych plam; łapie zepsute shadery */
      char nm[48] = ""; float q[4] = {0, 0, 1, 1}, r[3] = {0.5f, 0.5f, 0.5f}, t = 0.08f, c, b, m[3]; sscanf(arg, "%47s %f %f %f %f %f %f %f %f", nm, &q[0], &q[1], &q[2], &q[3], &r[0], &r[1], &r[2], &t); if (!g_render) continue;
      kx_game_draw(); r_image_stats(q[0], q[1], q[2], q[3], &c, &b, m); int zle = c > 0.02f || b > 0.02f || fabsf(m[0] - r[0]) > t || fabsf(m[1] - r[1]) > t || fabsf(m[2] - r[2]) > t;
      printf("[obraz] %s %-12s czarne %.1f%%, wypalone %.1f%%, barwa %.2f %.2f %.2f\n", zle ? "ŹLE" : "ok ", nm, c * 100, b * 100, m[0], m[1], m[2]); continue;
    }
    if (!strcmp(cmd, "shot")) { if (g_render) { kx_game_draw(); r_screenshot(arg); } continue; }
    if (!strcmp(cmd, "keep")) { /* keep PRZYCISK KLATKI: trzyma i idzie dalej ze skryptem (zdjęcia w trakcie) */
      char bn[48]; int fr = 10; sscanf(arg, "%47s %d", bn, &fr);
      for (char *q = strtok(bn, "+"); q; q = strtok(NULL, "+")) { int b = btn_parse(q); if (b >= 0) { tdHold[b] = fr; g_btn_raw[b] = 1; } }
      continue;
    }
    if (!strcmp(cmd, "film")) { /* film PLIK.mp4 [ILE RAZY WOLNIEJ] | film stop */
      char p[300] = ""; int sl = 1; sscanf(arg, "%299s %d", p, &sl); if (g_headless) kx_film(strcmp(p, "stop") ? p : NULL, sl); continue;
    }
    if (!strcmp(cmd, "debug")) { game_debug(arg); continue; }
    if (!strcmp(cmd, "autoplay")) { g_autoplay = atoi(arg); continue; }
    if (!strcmp(cmd, "choose")) {
      g_forceN = g_forceI = 0;
      for (char *t = strtok(arg, " "); t && g_forceN < 64; t = strtok(NULL, " ")) g_forceQ[g_forceN++] = atoi(t);
      continue;
    }
    if (!strcmp(cmd, "bench")) { char nm[40] = ""; int fr = 60; sscanf(arg, "%39s %d", nm, &fr); kx_prof_bench(nm, fr); tdWait = fr + 3; return; } /* bench NAZWA KLATEK */
    if (!strcmp(cmd, "log")) { printf("[test] %s\n", arg); continue; }
    if (!strcmp(cmd, "expect")) {
      char vn[64]; int want = 0;
      sscanf(arg, "%63s %d", vn, &want);
      int got = td_probe(vn);
      printf("[test] %s %s: oczekiwano %d, jest %d\n", got == want ? "OK  " : "BŁĄD", vn, want, got);
      continue;
    }
    if (!strcmp(cmd, "untilidle")) {
      if ((script_running() && g_mode != MODE_TYCOON) || W.trans) { tdI--; tdWait = 1; return; }
      continue;
    }
    if (!strcmp(cmd, "until")) { /* until ZMIENNA WARTOŚĆ KLATEK [PRZYCISK...]: czekaj, najwyżej tyle klatek; przyciski wciskane na zmianę co 20 klatek */
      static int left; char vn[64], bt[2][16] = {"", ""}; int want = 0, lim = 1800, nb;
      nb = sscanf(arg, "%63s %d %d %15s %15s", vn, &want, &lim, bt[0], bt[1]) - 3;
      if (!left) left = lim;
      if (td_probe(vn) != want && --left > 0) {
        if (nb > 0 && left % 20 == 0) { int b = btn_parse(bt[left / 20 % nb]); if (b >= 0) { tdHold[b] = 1; g_btn_raw[b] = 1; } } tdI--; tdWait = 1; return; }
      printf("[test] %s until %s = %d (jest %d, %d klatek)\n", td_probe(vn) == want ? "OK  " : "BŁĄD", vn, want, td_probe(vn), lim - left); left = 0;
      continue;
    }
    if (!strcmp(cmd, "untilbot")) { /* czekaj, aż bot skończy; limit w klatkach gry */
      static int left;
      if (!left) left = atoi(arg) > 0 ? atoi(arg) : 1000000;
      if (g_bot && --left > 0) { tdI--; tdWait = 1; return; }
      if (g_bot) printf("[bot] LIMIT: %s\n", H.objective);
      bot_set(0); left = 0;
      continue;
    }
    if (!strcmp(cmd, "scenorys")) { /* scenorys SKRYPT KATALOG [ILE ZRZUTÓW]: cała scena klatka po klatce, każda kwestia i wstawka na osobnym zrzucie */
      static int on, n, hold, was; char sn[64] = "", dir[200] = ""; int lim = 60, full = 0;
      sscanf(arg, "%63s %199s %d", sn, dir, &lim);
      if (!on) { int s = script_find(sn); g_storyboard = 1; if (s >= 0) script_start(s, NULL); on = 1; n = hold = was = 0; tdI--; return; }
      int v = script_view(&full), st = scena_busy() ? 5 : v; char p[300];
      hold = st == was ? hold + 1 : 0; was = st;
      int go = (st == 5 && hold == 70) || (st == 1 && full && hold > 45) || (st == 2 && hold == 40) || (st == 4 && g_fade < 40 && hold == 60);
      if (go && n < lim) { snprintf(p, sizeof p, "%s/%03d.png", dir, ++n); if (g_render) { kx_game_draw(); r_screenshot(p); } }
      if (go && st == 1) { g_btn_raw[BTN_A] = 1; tdHold[BTN_A] = 1; hold = 0; }
      if (st == 1 && !full && hold > 14) { g_btn_raw[BTN_A] = 1; tdHold[BTN_A] = 1; hold = 0; }
      if (st == 2 && hold >= 40 && hold % 12 == 4) { int c = go ? (g_forceI < g_forceN ? g_forceQ[g_forceI++] : 0) : (hold - 40) / 12 % 4; /* niedostępna opcja: następna */ g_btn_raw[BTN_W1 + c] = 1; tdHold[BTN_W1 + c] = 1; }
      if (v && n < lim && hold < 3000) { tdI--; return; }
      on = 0; g_storyboard = 0; printf("[test] %s  scenorys %s: %d ujęć\n", n > 1 ? "OK" : "BŁĄD", sn, n); if (v) script_stop();
      continue;
    }
    if (!strcmp(cmd, "quit")) { g_quit = 1; return; }
    fprintf(stderr, "test: nieznane polecenie %s\n", cmd);
  }
}

/* Uruchamia każdy skrypt z losowymi wyborami, sprawdzając czy się kończy. */
int g_fuzz;
int story_fuzz(int rounds) { /* cele misji w trybie automatycznym spełniają się od razu */
  int stuck = 0;
  g_autoplay = 2; g_fuzz = 1;
  for (int r = 0; r < rounds; r++)
    for (int i = 0; i < S.nscripts; i++) {
      script_abort();
      hero_new();
      H.gold = 5000;
      world_load_map(map_find(S.startMap), S.startX, S.startY, S.startDir);
      game_set_mode(MODE_WORLD);
      script_start(i, NULL);
      int f;
      for (f = 0; f < 20000; f++) {
        kx_game_frame();
        if (g_mode == MODE_TYCOON || g_mode == MODE_TRAVEL || g_mode == MODE_PLAN || g_mode == MODE_GARAGE || g_mode == MODE_SHOP || g_mode == MODE_INV || g_mode == MODE_FIT || g_mode == MODE_ENDING) game_set_mode(MODE_WORLD);
        if (!script_running()) break;
      }
      if (f >= 20000) { fprintf(stderr, "fuzz: skrypt '%s' się nie kończy\n", S.scripts[i].name); stuck++; script_stop(); }
    }
  g_autoplay = g_fuzz = 0;
  return stuck;
}

/* ---------------------------------------------------------------- init / klatka */
static char *read_file(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *b = (char *)malloc(n + 1);
  if (fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
  b[n] = 0;
  fclose(f);
  return b;
}

void kx_game_init(int argc, char **argv) {
  srand((unsigned)time(NULL));
  settings_load(); /* przed teksturami: niska jakość wysyła je od razu w połowie rozmiaru */
  if (g_render) {
    r_resize(g_winW, g_winH);
    r_init();
    tex_generate();
    models_build();
    humans_build();
    weapons_build();
    cars_build();
    streetlife_build();
    hand_props_build();
    humans_portraits_build();
  }
  game_audio_setup();
  audio_init();
  combat_init();
  const char *storyPath = NULL;
  int validate = 0, simDays = 0;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--story") && i + 1 < argc) storyPath = argv[++i];
    else if (!strcmp(argv[i], "--validate")) validate = 1;
    else if (!strcmp(argv[i], "--seed") && i + 1 < argc) srand((unsigned)atoi(argv[++i]));
    else if (!strcmp(argv[i], "--simtycoon") && i + 1 < argc) simDays = atoi(argv[++i]);
  }
  char *ext = storyPath ? read_file(storyPath) : NULL;
  int errs = story_load(ext ? ext : STORY_TXT);
  miasto_load();
  if (errs) {
    fprintf(stderr, "Fabuła: %d błędów\n", errs);
    if (!validate && g_render) {
      char m[1400];
      snprintf(m, sizeof m, "W plikach danych gry jest %d błędów:\n\n%s\nGra spróbuje mimo to wystartować.", errs, story_errors_text());
      kx_message("KroniX: Rodzina — błąd w danych", m);
    }
  }
  hero_new();
  tycoon_init();
  world_load_map(map_find(S.startMap), S.startX, S.startY, S.startDir);
  if (validate) {
    int stuck = story_fuzz(2);
    printf("walidacja: %d błędów, %d zawieszonych skryptów, %d skryptów, %d komend, %d map\n", errs, stuck, S.nscripts, S.ncmds, S.nmaps);
    exit(errs || stuck ? 1 : 0);
  }
  if (simDays) { exit(tycoon_sim_days(simDays, 1)); }
  for (int i = 1; i < argc; i++)
    if (!strcmp(argv[i], "--script") && i + 1 < argc) testdrv_load(argv[++i]);
  ui_title_enter();
}

int g_shake;
void gfx_shake(int amount) { if (amount > g_shake) g_shake = amount; }

int art_exists(const char *name) { return human_find(name) >= 0 || objmodel_find(name) >= 0; }

/* logika jednej klatki (60 Hz) */
void kx_game_frame(void) {
  if (g_testdrv) { g_kxu_snap = 1; testdrv_frame(); } /* zrzuty: interfejs od razu w stanie końcowym */
  input_update();
  if (g_bot) bot_frame();
  cars_audio_tick();
  switch (g_mode) {
    case MODE_TITLE: ui_title_update(); break;
    case MODE_WORLD: H.playFrames++; clock_tick(); world_update(); autosave_tick(); break;
    case MODE_MENU: ui_pause_update(); break;
    case MODE_SHOP: ui_shop_update(); break;
    case MODE_GAMEOVER: ui_gameover_update(); break;
    case MODE_ENDING: ui_ending_update(); break;
    case MODE_TYCOON: tycoon_update(); break;
    case MODE_TRAVEL: tycoon_travel_update(); break;
    case MODE_PLAN: plan_update(); break;
    case MODE_GARAGE: garage_update(); break;
    case MODE_INV: inv_update(); break;
    case MODE_FIT: fit_update(); break;
    case MODE_COURT: wyrok_ui_update(); break;
  }
  g_want_mouse_capture = g_mode == MODE_WORLD && !script_blocking() && !winda_zajeta();
  if (g_autofade && g_mode == MODE_WORLD) {
    g_fade -= 12;
    if (g_fade <= 0) { g_fade = 0; g_autofade = 0; }
  }
  if (g_autoplay && (g_mode == MODE_MENU || g_mode == MODE_INV || g_mode == MODE_FIT)) game_set_mode(MODE_WORLD);
  if (g_shake > 0) g_shake--;
  g_frame++;
}

/* rysowanie klatki: scena 3D + postprocess, potem UI 2D */
void kx_game_draw(void) {
  if (!g_render) return;
  g_time = (g_frame - 1 + (g_alpha < 0 ? 0 : g_alpha > 1 ? 1 : g_alpha)) / 60.0f;
  int world = g_mode == MODE_WORLD || g_mode == MODE_MENU || g_mode == MODE_SHOP || g_mode == MODE_GAMEOVER || g_mode == MODE_TITLE || g_mode == MODE_GARAGE || g_mode == MODE_FIT;
  float sy = 0, sp = 0;
  if (g_shake > 0) { sy = ((rand() % 200) - 100) / 100.0f * 0.004f * g_shake; sp = ((rand() % 200) - 100) / 100.0f * 0.003f * g_shake; W.yaw += sy; W.pitch += sp; }
  /* menu nad światem: świat stoi, więc wystarcza jeden kadr i jego rozmyta kopia; potem rysujemy już tylko interfejs */
  static int backW, backH, backQ, backMode = -1;
  int still = g_mode == MODE_MENU || g_mode == MODE_SHOP || g_mode == MODE_INV || g_mode == MODE_GAMEOVER || g_mode == MODE_TYCOON || g_mode == MODE_PLAN || g_mode == MODE_COURT;
  if (!still) backMode = -1;
  if (still && backMode >= 0 && g_uiBackTex && backW == g_winW && backH == g_winH && backQ == g_quality) world = 2;
  if (world == 2) ;
  else if (world || still) {
    quality_auto(still || g_mode == MODE_TITLE || g_fade > 200);
    world_draw();
    if (still) { g_uiBackTex = r_backdrop(); backMode = g_mode; backW = g_winW; backH = g_winH; backQ = g_quality; }
  } else {
    /* tło 2D (księga, zakończenie) — czysty ekran */
    REnv e;
    memset(&e, 0, sizeof e);
    e.interior = 1; e.exposure = 1;
    RCam c = {v3(0, -50, 0), 0, 0, 60};
    r_frame_begin(&c, &e);
    r_lights_commit();
    r_frame_end();
  }
  if (g_shake > 0) { W.yaw -= sy; W.pitch -= sp; }
  if (g_mode == MODE_INV) inv_prerender();
  icons_flush();
  d2_begin();
  kxu_begin();
  switch (g_mode) {
    case MODE_TITLE: ui_title_draw(); break;
    case MODE_WORLD: world_draw_ui(); script_draw(); break;
    case MODE_MENU: ui_pause_draw(); break;
    case MODE_SHOP: ui_shop_draw(); break;
    case MODE_GAMEOVER: ui_gameover_draw(); break;
    case MODE_ENDING: ui_ending_draw(); break;
    case MODE_TYCOON: tycoon_draw(); break;
    case MODE_TRAVEL: tycoon_travel_draw(); break;
    case MODE_PLAN: plan_draw(); break;
    case MODE_GARAGE: garage_draw(); break;
    case MODE_INV: inv_draw(); break;
    case MODE_FIT: fit_draw(); break;
    case MODE_COURT: wyrok_ui_draw(); break;
  }
  if (g_fade > 0) d2_rect(-400, -400, UI_W + 800, UI_H + 800, WITH_A(0x000000, g_fade));
  if ((g_mode != MODE_WORLD || !mission_title_draw()) && !patrol_scene()) ui_toast_draw();
  if (g_prof_show) d2_prof_overlay(14, UI_H - 200);
  if (g_mode != MODE_WORLD || script_blocking() || winda_zajeta()) ui_cursor();
  d2_end();
}
