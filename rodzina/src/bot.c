/* Bot testowy: gra jak człowiek — klawiszami, bez skrótów. Chodzi po siatce, prowadzi auto po ulicach, śledzi, ściga,
 * walczy, otwiera sejfy i rozmawia. Wypisuje czas każdego celu, obrażenia w walkach i miejsca, w których utknął,
 * więc jeden przebieg bez okna sprawdza, czy cała fabuła jest do przejścia i jak długo trwa. `debug bot 1`. */
#include "engine.h"
#include "kx_prof.h"
#include <string.h>
#include "kx_coll.h"
#include "kx_phys.h"
#include "law_int.h"

int g_bot;
#define BW 400
#define BH 260
static short dist[BH][BW];
static int dGX = -1, dGZ = -1, dMap = -1, dT;
static float dR;
static int lastGoal = -9, idleT, stuckN, jit, hpPrev = -1, fightT, fightDmg, wasFight, noMark, overT, tele;
static float sx, sz;
static char lastObj[160];
static int goalId = -9, goalT, fails;
static double talk; /* sekundy czytania rozmów */

static float sec(void) { return g_frame / 60.0f; }
void bot_set(int on) { g_bot = on; lastGoal = -9; lastObj[0] = 0; dMap = -1; hpPrev = -1; wasFight = 0; noMark = 0; overT = 0; if (!on) cars_pilot(0, 0, 0); }
static void press(int b) { in.pressed[b] = in.held[b] = in.rep[b] = 1; }

static int cell_solid(int x, int z) {
  if (x < 0 || z < 0 || x >= S.maps[W.map].w || z >= S.maps[W.map].h) return 1;
  return tile_move_solid(S.maps[W.map].tiles[z][x]) || kxc_overlap(city_coll(), x + 0.5f, z + 0.5f, 0.29f, KXC_SOLID);
}
/* pole odległości od celu; r — z jakiej odległości cel wystarczy zobaczyć */
static void field(float gx, float gz, float r) {
  static short q[BW * BH][2];
  int gxi = (int)floorf(gx), gzi = (int)floorf(gz), h = 0, t = 0;
  if (gxi == dGX && gzi == dGZ && dMap == W.map && r == dR && ++dT < 600) return;
  dGX = gxi; dGZ = gzi; dMap = W.map; dR = r; dT = 0;
  memset(dist, -1, sizeof dist);
  int R = (int)ceilf(r);
  for (int z = gzi - R; z <= gzi + R; z++) for (int x = gxi - R; x <= gxi + R; x++) {
    if (x < 0 || z < 0 || x >= BW || z >= BH || cell_solid(x, z)) continue;
    float dx = x + 0.5f - gx, dz = z + 0.5f - gz;
    if ((x == gxi && z == gzi) || (dx * dx + dz * dz <= r * r && world_los(x + 0.5f, z + 0.5f, gx, gz)) || (cell_solid(gxi, gzi) && fabsf(dx) + fabsf(dz) < 1.1f)) { dist[z][x] = 0; q[t][0] = (short)x; q[t++][1] = (short)z; }
  }
  while (h < t) {
    int x = q[h][0], z = q[h++][1];
    static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int k = 0; k < 4; k++) {
      int nx = x + D[k][0], nz = z + D[k][1];
      if (nx < 0 || nz < 0 || nx >= BW || nz >= BH || dist[nz][nx] >= 0 || cell_solid(nx, nz)) continue;
      dist[nz][nx] = (short)(dist[z][x] + 1); q[t][0] = (short)nx; q[t++][1] = (short)nz;
    }
  }
}
/* idzie do celu; 1 — na miejscu */
static int walk(float gx, float gz, float r) {
  field(gx, gz, r);
  int x = (int)floorf(W.px), z = (int)floorf(W.pz), bx = x, bz = z, b = dist[z][x];
  if (b == 0 && (W.px - gx) * (W.px - gx) + (W.pz - gz) * (W.pz - gz) <= (r + 0.7f) * (r + 0.7f)) { idleT = 0; return 1; }
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    int nx = x + dx, nz = z + dz;
    if (nx < 0 || nz < 0 || dist[nz][nx] < 0 || (b >= 0 && dist[nz][nx] >= b)) continue;
    if (dx && dz && (dist[z][nx] < 0 || dist[nz][x] < 0)) continue;
    b = dist[nz][nx]; bx = nx; bz = nz;
  }
  if (idleT == 0) { sx = W.px; sz = W.pz; }
  if (++idleT % 90 == 0) {
    if ((W.px - sx) * (W.px - sx) + (W.pz - sz) * (W.pz - sz) < 0.6f) { stuckN++; jit = 25 + rand() % 25 + (stuckN > 1 ? 45 : 0); if (KX_ENV("KX_BOTDBG")) printf("[bot] stoi %.2f,%.2f yaw %.2f v %.2f,%.2f goal %.1f,%.1f d=%d vis=%d seated=%d gy=%.2f kafel=%d kolizja=%d auto=%d tyl=%d\n", W.px, W.pz, W.yaw, W.vx, W.vz, gx, gz, b, W.trans, W.seated, W.gy, cell_solid((int)W.px, (int)W.pz), kxc_overlap(city_coll(), W.px, W.pz, 0.22f, KXC_SOLID), cars_block(W.px, W.pz, 0.22f), cars_block(W.px, W.pz - 0.1f, 0.22f)); } else stuckN = 0;
    sx = W.px; sz = W.pz;
  }
  if (b < 0 || stuckN > 8) {
    printf("[bot] UTKNĄŁ %s %.1f,%.1f -> %.1f,%.1f (%s)\n", S.maps[W.map].id, W.px, W.pz, gx, gz, b < 0 ? "brak drogi" : "blokada");
    stuckN = idleT = 0; tele++;
    float bd = 1e9f, tx = gx, tz = gz;
    for (int nz = 0; nz < BH; nz++) for (int nx = 0; nx < BW; nx++) if (dist[nz][nx] == 0) { float d = (nx + 0.5f - gx) * (nx + 0.5f - gx) + (nz + 0.5f - gz) * (nz + 0.5f - gz); if (d < bd) { bd = d; tx = nx + 0.5f; tz = nz + 0.5f; } }
    W.px = W.ppx = tx; W.pz = W.ppz = tz; W.gy = world_ground(tx, tz);
    return 1;
  }
  W.yaw = atan2f(bx + 0.5f - W.px, bz + 0.5f - W.pz); W.pitch = 0;
  in.held[BTN_UP] = 1; in.held[BTN_RUN] = 1;
  if (jit > 0) { jit--; in.held[BTN_UP] = jit % 10 < 5; in.held[(stuckN & 2) ? BTN_SL : BTN_SR] = 1; if (stuckN > 1) { in.held[BTN_UP] = jit < 30; if (jit >= 70) in.held[BTN_DOWN] = 1; } }
  return 0;
}
static int leave_car(void) {
  CarInfo c;
  int k = car_player();
  if (k < 0) return 1;
  cars_pilot(0, 0, 0);
  if (cars_info(k, &c) && fabsf(c.speed) > 1.5f) in.held[c.speed > 0 ? BTN_DOWN : BTN_UP] = 1;
  else if (g_frame % 30 == 0) press(BTN_A);
  return 0;
}
static void fight(void) {
  Ent *b = NULL;
  float bd = 1e9f;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || !e->hostile || e->dead || e->cop || e->spawnT > 0) continue;
    if (cell_solid((int)e->x, (int)e->z) && e->state == 3) continue; /* dopiero wychodzi z drzwi */
    float d = sqrtf((e->x - W.px) * (e->x - W.px) + (e->z - W.pz) * (e->z - W.pz)) + (world_los(W.px, W.pz, e->x, e->z) ? 0 : 20);
    if (d < bd) { bd = d; b = e; }
  }
  if (!b || !leave_car()) return;
  static const int P[4] = {WPN_TOMMY, WPN_SHOTGUN, WPN_PISTOL, WPN_FISTS};
  for (int i = 0; i < 4; i++) if (P[i] == WPN_FISTS || (H.hasWpn[P[i]] && H.ammo[P[i]] + H.clip[P[i]] > 0)) { if (H.weapon != P[i]) press(BTN_W1 + (P[i] == WPN_FISTS ? 0 : P[i] == WPN_PISTOL ? 1 : P[i] == WPN_SHOTGUN ? 2 : 3)); break; }
  float reach = H.weapon == WPN_FISTS ? 1.0f : H.weapon == WPN_SHOTGUN ? 7 : 13;
  if (bd > reach) { walk(b->x, b->z, H.weapon == WPN_FISTS ? 0.9f : 6); return; }
  idleT = 0;
  /* celuje jak przeciętny gracz: drobny błąd ręki */
  W.yaw = atan2f(b->x - W.px, b->z - W.pz) + sinf(g_frame * 0.11f) * 0.05f;
  W.pitch = atan2f(world_ground(b->x, b->z) + 0.55f - (W.gy + 0.78f), fmaxf(0.5f, bd));
  in.held[BTN_FIRE] = 1;
  if (g_frame % 14 == 0) in.pressed[BTN_FIRE] = 1;
  in.held[(g_frame / 70) & 1 ? BTN_SL : BTN_SR] = 1;
}
static void drive_to(float x, float z, float v) { cars_pilot(x, z, v); idleT = 0; }
/* ostatnie metry poza jezdnią: prosto na cel, klawiszami */
static void drive_direct(const CarInfo *c, float x, float z) {
  float a = atan2f(-(z - c->z), x - c->x) - c->ang, d = sqrtf((x - c->x) * (x - c->x) + (z - c->z) * (z - c->z));
  while (a > PI_F) a -= 2 * PI_F;
  while (a < -PI_F) a += 2 * PI_F;
  static int back;
  cars_pilot(0, 0, 0);
  if (KX_ENV("KX_BOTDBG") && g_frame % 60 == 0) printf("[bot] wprost %.1f,%.1f kat %.2f v %.2f cel %.1f,%.1f odchyl %.2f back %d\n", c->x, c->z, c->ang, c->speed, x, z, a, back);
  if (KX_ENV("KX_BOTDBG") && g_frame % 60 == 0) for (int b = 0; b < 400; b++) { KxBody *o = kxp_body(b); if (o && fabsf(o->p.x - c->x) < 4 && fabsf(o->p.z - c->z) < 4) printf("      bryla %d m%.0f %.2f,%.2f,%.2f he %.2f %.2f %.2f\n", b, o->mass, o->p.x, o->p.y, o->p.z, o->he.x, o->he.y, o->he.z); }
  if (fabsf(a) > 2.0f && d < 12) back = 40;
  if (back > 0) back--;
  float want = back ? -2.0f : d > 8 ? 4.0f : 2.0f;
  if (fabsf(a) > 0.08f) in.held[(a > 0) != (back > 0) ? BTN_SL : BTN_SR] = g_frame % 3 != 0 || fabsf(a) > 0.4f;
  if (c->speed < want - 0.2f) in.held[BTN_UP] = 1; else if (c->speed > want + 0.6f) in.held[BTN_DOWN] = 1;
}

/* skradanie: najtańsza droga, w której każdy widziany kafel kosztuje; stoi w ukryciu, gdy przejście jest obserwowane */
static float seen_rate(float x, float z) {
  float r = 0;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || !e->hostile || e->dead || e->state) continue;
    float dx = x - e->x, dz = z - e->z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
    if (d < 1.5f) r += 6;
    if (d < 8.0f && (dx * sinf(e->ang) + dz * cosf(e->ang)) / d > 0.3f && world_los_low(e->x, e->z, x, z)) r += d < 2.4f ? 5 : d < 4.8f ? 1 : 0.5f;
  }
  return r;
}
static void sneak(float gx, float gz, float r) {
  enum { N = 48 };
  static float cost[N][N], rate[N][N];
  static u8 fin[N][N];
  for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) { cost[z][x] = 1e9f; fin[z][x] = 0; rate[z][x] = cell_solid(x, z) ? -1 : seen_rate(x + 0.5f, z + 0.5f); }
  for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (rate[z][x] >= 0 && (x + 0.5f - gx) * (x + 0.5f - gx) + (z + 0.5f - gz) * (z + 0.5f - gz) < r * r * 0.7f) cost[z][x] = 0;
  static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (;;) {
    int bx = -1, bz = 0; float b = 1e8f;
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (!fin[z][x] && cost[z][x] < b) { b = cost[z][x]; bx = x; bz = z; }
    if (bx < 0) break;
    fin[bz][bx] = 1;
    for (int k = 0; k < 4; k++) { int nx = bx + D[k][0], nz = bz + D[k][1]; if (nx < 0 || nz < 0 || nx >= N || nz >= N || rate[nz][nx] < 0) continue; float c = b + 1 + rate[bz][bx] * 14; if (c < cost[nz][nx]) cost[nz][nx] = c; }
  }
  int x = (int)W.px, z = (int)W.pz, tx = x, tz = z;
  float susp = 0;
  for (int i = 0; i < W.n; i++) if (W.ents[i].vis && W.ents[i].hostile && !W.ents[i].dead && W.ents[i].state == 0) susp = fmaxf(susp, W.ents[i].stateT);
  if (x < 0 || z < 0 || x >= N || z >= N) return;
  if (KX_ENV("KX_BOTDBG") && g_frame % 20 == 0) {
    printf("[bot] skrada %.1f,%.1f podejrzenie %.0f koszt %.0f:", W.px, W.pz, susp, cost[z][x]);
    for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->vis && e->hostile && !e->dead) printf(" (%.1f,%.1f a%.1f st%d/%d hp%d/%d%s)", e->x, e->z, e->ang, e->state, e->stateT, e->hp, e->maxhp, e->d->wander ? " chodzi" : ""); }
    printf("\n");
  }
  float best = cost[z][x] + 0.01f, here = seen_rate(W.px, W.pz);
  for (int k = 0; k < 4; k++) { int nx = x + D[k][0], nz = z + D[k][1]; if (rate[nz][nx] >= 0 && cost[nz][nx] < best) { best = cost[nz][nx]; tx = nx; tz = nz; } }
  if (here > 0.3f && susp > 25) { /* podejrzewają: do najbliższego ukrytego kafla */
    float b = 1e9f;
    for (int k = 0; k < 4; k++) { int nx = x + D[k][0], nz = z + D[k][1]; if (rate[nz][nx] >= 0 && rate[nz][nx] < here && rate[nz][nx] < b) { b = rate[nz][nx]; tx = nx; tz = nz; } }
  } else if (rate[tz][tx] > 0.3f && here < 0.3f && rate[tz][tx] * 45 + susp > 30) { in.held[BTN_CROUCH] = 1; return; } /* przeczekaj */
  W.yaw = atan2f(tx + 0.5f - W.px, tz + 0.5f - W.pz); W.pitch = 0;
  in.held[BTN_UP] = 1; in.held[BTN_CROUCH] = 1;
}

static float goX, goZ;
void bot_go(float x, float z) { goX = x; goZ = z; g_bot = 3; } /* tylko dojście do punktu, ze śladem */

/* pomiar trudności policji: przeciętny gracz ucieka przed pościgiem — biegnie albo jedzie tam, gdzie najmniej niebieskich,
 * i wyrywa się z opóźnieniem jak człowiek. Wypisuje, czy zwiał, po ilu sekundach i ile razy go złapano. `debug ucieczka ODZNAKI` */
static struct { int stars, t, grabs, wasGrab, react, goalT, top, hp0, shoves; float gx, gz, dist, ox, oz, held; } Fl;
void bot_flee(int stars) { memset(&Fl, 0, sizeof Fl); Fl.stars = stars; Fl.top = stars; Fl.hp0 = H.hp + H.armor; Fl.ox = W.px; Fl.oz = W.pz; g_bot = 4; law_wanted(stars); }
static float flee_cops(float x, float z) { /* odległość najbliższego policjanta albo radiowozu */
  float b = 1e9f; for (int i = 0; i < NCOP; i++) { Ent *e = patrol_ent(i); if (e) b = fminf(b, (e->x - x) * (e->x - x) + (e->z - z) * (e->z - z)); }
  for (int i = 0; i < cars_count(); i++) { CarInfo c; if (i != car_player() && cars_info(i, &c) && c.cop) b = fminf(b, (c.x - x) * (c.x - x) + (c.z - z) * (c.z - z)); }
  return sqrtf(b);
}
static void flee_goal(int car) {
  float best = -1e9f; for (int k = 0; k < 40; k++) {
    float a = rand() % 628 / 100.0f, r = car ? 45 + rand() % 60 : 18 + rand() % 22, x = W.px + sinf(a) * r, z = W.pz + cosf(a) * r; if (x < 4 || z < 4 || x > S.maps[W.map].w - 4 || z > S.maps[W.map].h - 4 || cell_solid((int)x, (int)z)) continue;
    float q = fminf(flee_cops(x, z), 60) + fminf(flee_cops(W.px + sinf(a) * 5, W.pz + cosf(a) * 5), 12) * 2.5f - (car ? 0 : 6 * world_los(W.px, W.pz, x, z)); if (q > best) { best = q; Fl.gx = floorf(x) + 0.5f; Fl.gz = floorf(z) + 0.5f; }
  }
  Fl.goalT = 0;
}
static void flee_frame(void) {
  int car = car_player() >= 0, st = patrol_stage(0), end = H.hp <= 0 || g_mode == MODE_GAMEOVER ? 3 : st ? 1 : !law_stars() ? 2 : Fl.t > 60 * 180 ? 4 : 0; static const char *const E[] = {"", "ARESZT", "UCIEKŁ", "POSTRZELONY", "TRWA"};
  Fl.dist += sqrtf((W.px - Fl.ox) * (W.px - Fl.ox) + (W.pz - Fl.oz) * (W.pz - Fl.oz)); Fl.ox = W.px; Fl.oz = W.pz; if (law_stars() > Fl.top) Fl.top = law_stars();
  if (end) { printf("[ucieczka] odznaki %d (szczyt %d) %s po %.0f s, droga %.0f, chwytów %d, stracone zdrowie %d%s\n", Fl.stars, Fl.top, E[end], Fl.t / 60.0f, Fl.dist, Fl.grabs, Fl.hp0 - H.hp - H.armor, car ? ", w aucie" : ""); fflush(stdout); g_bot = 0; cars_pilot(0, 0, 0); return; }
  Fl.t++; if (g_mode != MODE_WORLD || W.trans) return;
  int gr = patrol_stage(2); if (gr && !Fl.wasGrab) { Fl.grabs++; Fl.react = 20 + rand() % 14; } Fl.wasGrab = gr;
  if (gr) { if (--Fl.react <= 0) { press(BTN_FIRE); Fl.react = 16 + rand() % 12; } return; } /* reakcja po ok. 0,45 s, potem trzy kliknięcia na sekundę */
  if (!Fl.gx || (car && Fl.goalT > 60 && cars_pilot_there()) || (W.px - Fl.gx) * (W.px - Fl.gx) + (W.pz - Fl.gz) * (W.pz - Fl.gz) < (car ? 64 : 2) || ++Fl.goalT > (car ? 60 * 25 : 60 * 9) || (Fl.goalT % 90 == 0 && !car && flee_cops(W.px, W.pz) < 2.5f)) flee_goal(car);
  if (KX_ENV("KX_BOTDBG") && Fl.t % 60 == 0) { CarInfo c = {0}; if (car) cars_info(car_player(), &c); printf("[ucieczka] %3d s (%.0f %.0f) v %.1f cel %.0f %.0f glina %.1f hp auta %.0f odznaki %d widzą %.1f szukają %.1f\n", Fl.t / 60, W.px, W.pz, c.speed, Fl.gx, Fl.gz, flee_cops(W.px, W.pz), c.hp, law_stars(), L.seenT, L.searchT); }
  if (car) cars_pilot(Fl.gx, Fl.gz, 2); else walk(Fl.gx, Fl.gz, 0.6f);
}

static int helpT;
void bot_frame(void) {
  MisInfo q;
  memset(in.held, 0, sizeof in.held); memset(in.pressed, 0, sizeof in.pressed); memset(in.rep, 0, sizeof in.rep); in.click = 0;
  if (g_bot == 4) { flee_frame(); return; }
  mission_info(&q);
  if (g_bot == 3) { if (g_frame % 20 == 0) printf("[bot] %.2f,%.2f yaw %.2f v %.2f,%.2f gy %.2f\n", W.px, W.pz, W.yaw, W.vx, W.vz, W.gy); if (walk(goX, goZ, 0.4f)) g_bot = 0; return; }
  if (g_mode == MODE_GAMEOVER) {
    static char failObj[120];
    if (!overT && strcmp(failObj, H.objective)) { snprintf(failObj, sizeof failObj, "%s", H.objective); fails = 0; }
    if (!overT++ && ++fails > 3) { printf("[bot] %6.0fs MISJA ZA TRUDNA (4 porażki): %s\n", sec(), H.objective); fails = 0; if (g_bot == 2) { g_bot = 0; return; } helpT = 60 * 90; }
    if (overT == 1) printf("[bot] %6.0fs PORAŻKA: %s (cel: %s)\n", sec(), mission_fail_text() ? mission_fail_text() : "śmierć", H.objective);
    if (overT % 90 == 0) press(BTN_A);
    return;
  }
  overT = 0;
  if (helpT > 0) { helpT--; W.grace = 30; } /* całe przejście: po czterech porażkach bot dostaje chwilę nietykalności i gra dalej */
  static int idle; /* tryb 2: jedna misja, koniec razem ze skryptem */
  idle = g_bot == 2 && g_mode == MODE_WORLD && !script_active() && !W.trans && !world_enemies_alive() ? idle + 1 : 0;
  if (g_mode == MODE_TYCOON || g_mode == MODE_ENDING || idle > 60) { printf("[bot] %6.0fs + rozmowy %.0fs: %s, teleporty %d\n", sec(), talk, idle > 60 ? "MISJA GOTOWA" : g_mode == MODE_TYCOON ? "KSIĘGA" : "ZAKOŃCZENIE", tele); g_bot = 0; cars_pilot(0, 0, 0); return; }
  if (g_mode != MODE_WORLD) { if (g_frame % 20 == 0) press(BTN_B); return; }
  if (W.trans) return;
  int alive = world_enemies_alive();
  if (hpPrev >= 0 && H.hp + H.armor < hpPrev) fightDmg += hpPrev - H.hp - H.armor;
  hpPrev = H.hp + H.armor;
  if (alive && !wasFight) { wasFight = 1; fightT = g_frame; fightDmg = 0; }
  if (!alive && wasFight) { wasFight = 0; printf("[bot] %6.0fs walka %.0fs, obrażenia %d, zdrowie %d+%d\n", sec(), (g_frame - fightT) / 60.0f, fightDmg, H.hp, H.armor); }
  static int same;
  if (++same > 60 * 420) { printf("[bot] UWAGA: brak postępu od 7 minut: %s %.1f,%.1f (%s)\n", S.maps[W.map].id, W.px, W.pz, H.objective); same = 0; g_bot = 0; return; }
  if (strcmp(lastObj, H.objective) || lastGoal != q.goal) {
    same = 0;
    snprintf(lastObj, sizeof lastObj, "%s", H.objective); lastGoal = q.goal;
    printf("[bot] %6.0fs %s %.0f,%.0f gwiazdki=%d %s: %s\n", sec(), S.maps[W.map].id, W.px, W.pz, law_stars(), q.goal >= 0 ? MI_NAMES[q.goal] : "-", H.objective);
    fflush(stdout);
  }
  if (q.goal != goalId || script_blocking()) { goalId = q.goal; goalT = 0; }
  if (q.goal >= 0 && ++goalT % 1800 == 0) {
    CarInfo c;
    int me = car_player();
    if (me < 0 || !cars_info(me, &c)) c.speed = c.hp = 0;
    printf("[bot]          %s trwa %d s: %.0f,%.0f auto v=%.1f hp=%.0f tam=%d gwiazdki=%d\n", MI_NAMES[q.goal], goalT / 60, W.px, W.pz, c.speed, c.hp, cars_pilot_there(), law_stars());
    if (goalT >= 60 * 150) { printf("[bot] NIEZALICZONY CEL: %s %s\n", MI_NAMES[q.goal], H.objective); goalT = 0; tele++; mission_skip(); }
  }
  if (script_blocking()) {
    cars_pilot(0, 0, 0);
    if (q.goal == MI_SAFE || q.goal == MI_SETCLOCK) {
      float cyc = q.goal == MI_SAFE ? 100.0f : 720.0f, d = q.want - q.dial;
      while (d > cyc / 2) d -= cyc;
      while (d < -cyc / 2) d += cyc;
      if (fabsf(d) < (q.goal == MI_SAFE ? 0.8f : 0.9f)) { if (g_frame % 12 == 0) press(BTN_A); }
      else { in.held[d > 0 ? BTN_SR : BTN_SL] = (fabsf(d) > 4) || g_frame % 4 == 0; in.held[BTN_RUN] = fabsf(d) > cyc / 9; }
      return;
    }
    if (g_frame % 4 == 0) { if (rand() % 6 == 0) press(BTN_DOWN); else press(BTN_A); talk += script_reading(); }
    return;
  }
  CarInfo c;
  int me = car_player();
  float x, z;
  if (alive && !q.stealth) { fight(); return; }
  switch (q.goal) {
    case MI_BOARD:
      if (me >= 0 && me != q.car) { leave_car(); return; }
      if (q.car >= 0 && cars_info(q.car, &c)) {
        if ((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz) > 1.7f * 1.7f) { if (walk(c.x, c.z, 1.7f)) { W.yaw = atan2f(c.x - W.px, c.z - W.pz); in.held[BTN_UP] = 1; } }
        else { W.yaw = atan2f(c.x - W.px, c.z - W.pz); if (g_frame % 20 == 0) press(BTN_A); if (KX_ENV("KX_BOTDBG") && g_frame % 120 == 0) printf("[bot] wsiada: ja %.2f,%.2f y%.2f auto %d %.2f,%.2f najblizsze %d siedzi %d\n", W.px, W.pz, W.gy, q.car, c.x, c.z, cars_near(), W.seated); }
      }
      return;
    case MI_TAIL: case MI_WRECK:
      if (me < 0) { if (q.car >= 0 && cars_info(q.car, &c)) { if (walk(c.x, c.z, 1.6f) && g_frame % 20 == 0) { W.yaw = atan2f(c.x - W.px, c.z - W.pz); press(BTN_A); } } return; }
      if (q.npc >= 0 && cars_info(q.npc, &c)) {
        float d = sqrtf((c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz));
        if (g_frame % 600 == 0) printf("[bot]          %s: dystans %.0f, auto %.0f, %.0f,%.0f v=%.1f\n", MI_NAMES[q.goal], d, c.hp, c.x, c.z, c.speed);
        drive_to(c.x, c.z, q.goal == MI_WRECK ? 1.25f : d < 8 ? 0.02f : d < 13 ? 0.35f : d < 20 ? 0.6f : 1.1f);
      }
      return;
    case MI_LOSECOPS:
      if (me >= 0) { static float fx, fz; if (!fx || (fx - W.px) * (fx - W.px) + (fz - W.pz) * (fz - W.pz) < 400) { fx = 30 + rand() % 260; fz = 30 + rand() % 160; } drive_to(fx, fz, 1.2f); }
      else { static float fx, fz; if (!fx || (fx - W.px) * (fx - W.px) + (fz - W.pz) * (fz - W.pz) < 9 || g_frame % 1800 == 0) { fx = W.px + rand() % 40 - 20; fz = W.pz + rand() % 40 - 20; for (int k = 0; k < 40 && cell_solid((int)fx, (int)fz); k++) { fx = W.px + rand() % 40 - 20; fz = W.pz + rand() % 40 - 20; } } walk(fx, fz, 1); }
      return;
    case MI_REACH: case MI_PARK:
      if (!world_marker_pos(&x, &z)) break;
      if (me >= 0) {
        float d = sqrtf((x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz));
        static int direct;
        cars_info(me, &c);
        if (direct && d > 45) direct = 0;
        if (q.map == W.map && d < q.r * 0.8f + (q.goal == MI_REACH ? 1 : 0)) { cars_pilot(0, 0, 0); if (fabsf(c.speed) > 0.6f) in.held[c.speed > 0 ? BTN_DOWN : BTN_UP] = 1; if (q.goal == MI_PARK || q.r >= 6) return; }
        if (cars_pilot_there() && fabsf(c.speed) < 0.5f && (d > q.r * 0.8f)) { direct = 60 * 20; }
        if (direct > 0) { if (--direct == 0) printf("[bot] PARK: ulica za daleko od celu (%.1f > %.1f)\n", d, q.r); else if (q.goal == MI_REACH && d < 30 && q.r < 5) leave_car(); else drive_direct(&c, x, z); return; }
        static int still;
        still = fabsf(c.speed) < 0.5f ? still + 1 : 0;
        if (still > 300 && q.goal == MI_REACH && q.map == W.map && d < 70) { leave_car(); return; } /* reszta drogi pieszo */
        drive_to(x, z, q.timer > 0 ? 1.2f : 1);
        return;
      }
      if (q.goal == MI_PARK) { /* wypadł z auta: wraca do niego */
        int k = q.car;
        if (k < 0) { static int near; if (g_frame % 60 == 0) near = cars_near(); k = near; }
        if (k >= 0 && cars_info(k, &c)) { if (walk(c.x, c.z, 1.6f) && g_frame % 20 == 0) { W.yaw = atan2f(c.x - W.px, c.z - W.pz); press(BTN_A); } }
        return;
      }
      if (q.map == W.map && q.stealth) { sneak(x, z, q.r); return; }
      if (q.map == W.map) { walk(x, z, q.r > 2 ? q.r * 0.6f : 0.4f); return; }
      if (walk(x, z, 1.0f)) { W.yaw = atan2f(x - W.px, z - W.pz); if (g_frame % 15 == 0) press(BTN_A); }
      return;
  }
  if (q.goal >= 0) return;
  if (me >= 0 && !script_active()) { leave_car(); return; }
  if (script_active()) return;
  /* między misjami: idź do znacznika i porozmawiaj albo wejdź */
  if (!world_marker_pos(&x, &z)) { if (!noMark++) printf("[bot] %6.0fs BRAK ZNACZNIKA: %s\n", sec(), H.objective); return; }
  noMark = 0;
  if (walk(x, z, 1.15f)) { W.yaw = atan2f(x - W.px, z - W.pz); W.pitch = 0; if (g_frame % 15 == 0) press(BTN_A); if (++idleT > 900) { printf("[bot] UWAGA: nic się nie dzieje przy znaczniku %s %.1f,%.1f (%s)\n", S.maps[W.map].id, x, z, H.objective); idleT = 0; g_bot = 0; } }
}
