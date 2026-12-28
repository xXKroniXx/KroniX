/* Policjanci z krwi i kości: wysiadają z radiowozu swoimi drzwiami, biegną, łapią za ubranie, otwierają auto i wyciągają kierowcę, zakuwają,
 * prowadzą do wozu i odjeżdżają. Do tego przeszukiwanie okolicy z latarką, blokady dróg, wejście do budynku i poddanie się (N).
 * Żadnych pasków: wszystko widać i słychać, a do ostatniej chwili da się uciec. Punkty, odznaki i kontrola drogowa są w law.c. */
#include "auta_int.h"
#include "law_int.h"
#include "kx_ui.h"
#include "kx_nav.h"
#include "kx_coll.h"

typedef struct {
  int st, car, seat, crew, ent, type, side, next, warned; /* ent: indeks w W.ents albo -1 */
  int navT, cornT; float nx, nz;
  float t, stam, shot, x, z, yaw, gx, gz, gT, whis, wall;
} Of;
static Of of[NCOP];
static EntDef copDef[NCOP];
static struct { int k, tries; float t, cool; } G = {-1, 0, 0, 0};                     /* uścisk */
static struct { int on, resist; float t, up, move; } Su;                              /* ręce do góry */
static struct { int on, car[2], seen; float t, cool, x, z; } BL = {0, {-1, -1}, 0, 0, 0, 0, 0}; /* blokada drogi */
static struct { int st; float t, x, z; } Rd;                                          /* wejście do budynku */
static float barkT, stopT;
enum { AR_NONE, AR_PULL, AR_FALL, AR_KNEEL, AR_CUFF, AR_TALK, AR_ESCORT, AR_BOARD, AR_LEAVE, AR_OUT };
static struct {
  int st, k, vic, car, clip, soft, shot, drv, side, walk, closed, sfx;
  float t, clipT, x, z, yaw, ox, oz, oyaw; HumanAnim an;
  V3 c0, t0, c1, t1; V3 eye; float fov, ct, dur; int track; RCam last;
} R;

static float d2p(float x, float z) { return sqrtf((x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz)); }
static float ease(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }
static int inside(void) { return S.maps[W.map].interior; }
static int hero_type(void) { static int t = -2; if (t == -2) t = human_find("vincenzo"); return t; }
static int clipn(const char *n) { return human_clip(n); }
int cop_face(int car, int seat) {
  static int f[4] = {-2}; if (f[0] == -2) { static const char *const N[4] = {"gliniarz", "gliniarz2", "gliniarz3", "gliniarz4"}; for (int i = 0; i < 4; i++) { f[i] = human_find(N[i]); if (f[i] < 0) f[i] = f[0]; } }
  return f[car < 0 ? seat & 3 : (car * 5 + (car < ncars ? cars[car].col * 3 : 0) + seat * (1 + car % 3)) & 3]; /* bez wozu: twarz według numeru */
}
static const char *const POL = "POLICJANT";
void patrol_bark(int k, const char *line, float quiet) { /* okrzyk słyszalny z ulicy; nie wszyscy naraz */
  (void)k; if (barkT > 0 && quiet > 0) return;
  people_say(POL, line); barkT = quiet > 0 ? quiet : 2.5f;
}
#define BARK(k, a, q) patrol_bark(k, a[rand() % (int)(sizeof a / sizeof a[0])], q)

/* ---------------------------------------------------------------- policjant jako postać */
Ent *patrol_ent(int k) { return k >= 0 && k < NCOP && of[k].st && of[k].ent >= 0 && of[k].ent < W.n && !W.ents[of[k].ent].dead ? &W.ents[of[k].ent] : NULL; }
int patrol_slot(const Ent *e) { int k = (int)(e->d - copDef); return k >= 0 && k < NCOP ? k : -1; }
int patrol_free(int k) { return k < 0 || k >= NCOP || of[k].st == O_NONE; }
static int body_of(int k) { for (int i = 0; i < W.n; i++) if (W.ents[i].d == &copDef[k]) return i; return -1; }
static int slot_new(void) { /* najpierw takie, którego poprzednik nie leży gdzieś na bruku */
  int b = -1; float bd = -1;
  for (int k = 0; k < NCOP; k++) {
    if (of[k].st) continue;
    int i = body_of(k); float d = i < 0 || !W.ents[i].vis ? 1e6f : d2p(W.ents[i].x, W.ents[i].z);
    if (d > bd) { bd = d; b = k; }
  }
  return b;
}
static void go(int k, int st) { of[k].st = st; of[k].t = 0; Ent *e = patrol_ent(k); if (e) { e->moving = 0; e->shootT = 0; } }
static int ent_make(int k, float x, float z, float yaw, const HumanAnim *an) {
  int i = body_of(k), ed = enemy_find(L.fire ? "glina" : "glina_palka");
  if (i < 0) { if (W.n >= MAX_ENTS) return 0; i = W.n++; }
  EntDef *d = &copDef[k]; memset(d, 0, sizeof *d);
  d->type = ENT_MOB; d->script = -1; d->x = (int)x; d->y = (int)z; d->condVar[0] = d->condVar[1] = d->condVar[2] = -1;
  snprintf(d->id, sizeof d->id, "cop%d", k); snprintf(d->sprite, sizeof d->sprite, "gliniarz");
  Ent *e = &W.ents[i]; memset(e, 0, sizeof *e);
  e->d = d; e->x = e->homeX = x; e->z = e->homeZ = z; e->vis = 1; e->enemyDef = ed; e->hostile = 1; e->cop = 1;
  e->hp = e->maxhp = ed >= 0 ? S.enemies[ed].hp : 40; e->state = 2; e->htype = of[k].type; e->ang = e->prevAng = yaw; if (an) e->an = *an;
  of[k].ent = i; return 1;
}
static void ent_hide(int k) { Ent *e = patrol_ent(k); if (e) { e->vis = 0; e->dead = 0; e->hostile = 0; } of[k].ent = -1; } /* nie "dead": poległych rysuje się dalej */
static void drop(int k) { if (of[k].crew >= 0) crew_free(of[k].crew); ent_hide(k); of[k].st = O_NONE; of[k].crew = -1; if (G.k == k) G.k = -1; }
static int car_ok(int i) { return i >= 0 && i < ncars && cars[i].alive && cars[i].type == VT_POLICE && !cars[i].burnt && cars[i].hp > 0 && !cars[i].own && i != drive; }
int patrol_out(int car, int seat) { return car >= 0 && car < ncars && (cars[car].out >> seat & 1); }
int patrol_man(int car, int seat) { return patrol_out(car, seat) || (seat && cars[car].pass) ? (seat && cars[car].pass ? hero_type() : -1) : cop_face(car, seat); }
int patrol_busy(int car) { return car >= 0 && car < ncars && cars[car].out != 0; }
int patrol_near(float x, float z, float r) { int n = 0; for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (e && (e->x - x) * (e->x - x) + (e->z - z) * (e->z - z) < r * r) n++; } return n; }
static int patrol_near_other(int me, float x, float z, float r) { for (int k = 0; k < NCOP; k++) { Ent *e = k == me ? NULL : patrol_ent(k); if (e && (e->x - x) * (e->x - x) + (e->z - z) * (e->z - z) < r * r) return 1; } return 0; }
int patrol_exit(int car, int seat, int next) {
  if (!car_ok(car) || cars[car].out >> seat & 1) return -1;
  Car *c = &cars[car]; int side = seat ? 1 : -1; if (!car_side_free(c, seat, side)) side = -side;
  if (!car_side_free(c, seat, side) || crew_door(car, side)) return -1;
  int k = slot_new(); if (k < 0) return -1;
  int ty = cop_face(car, seat), n = crew_start(ty, car, seat, side, 1, 0, next == O_STOP ? 1.15f : 1.6f, NULL); if (n < 0) return -1;
  of[k] = (Of){O_OUT, car, seat, n, -1, ty, side, next, 0, .stam = 4.8f + 1.5f * L.stars, .x = c->x, .z = c->z};
  c->out |= 1 << seat; return k;
}
int patrol_spawn(int car, float x, float z, int next) {
  int k = slot_new(); if (k < 0) return -1;
  of[k] = (Of){next, car, 0, -1, -1, car >= 0 ? cop_face(car, k & 1) : cop_face(-1, k), -1, 0, 0, .stam = 4.8f + 1.5f * L.stars, .x = x, .z = z};
  if (!ent_make(k, x, z, atan2f(W.px - x, W.pz - z), NULL)) { of[k].st = O_NONE; return -1; }
  return k;
}
int patrol_spawn_type(int type, float x, float z) { int k = patrol_spawn(-1, x, z, O_ORDER); if (k >= 0) { of[k].type = type; Ent *e = patrol_ent(k); if (e) e->htype = type; } return k; }
void patrol_reset(void) { /* nowa mapa */
  int raid = 0;
  for (int k = 0; k < NCOP; k++) { of[k].st = O_NONE; of[k].ent = of[k].crew = -1; }
  G.k = -1; Su.on = 0; Su.up = 0; BL.on = 0; BL.car[0] = BL.car[1] = -1; stopT = 0; if (R.st) { R.st = AR_NONE; L.held = 0; }
  if (inside() && L.stars > 0 && L.seenT < 1.6f && !g_autoplay && !script_has_bg() && !tycoon_mission_active() && !cars_is_captive() && !wyrok_active()) raid = 1; /* widzieli, w które drzwi wszedłeś */
  memset(&Rd, 0, sizeof Rd); if (raid) { Rd.st = 1; Rd.x = W.px; Rd.z = W.pz; }
}
void patrol_calm(void) {
  G.k = -1; Su.on = 0; if (BL.on) { BL.on = 0; BL.cool = 20; } Rd.st = 0;
  for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].cop == 3) cars[i].cop = 2;
  for (int k = 0; k < NCOP; k++) if (of[k].st == O_OUT) of[k].next = O_BACK; else if (of[k].st && of[k].st != O_IN && of[k].st != O_BACK && of[k].st != O_LEAVE) { if (of[k].crew >= 0) { Of *o = &of[k]; HumanAnim *a = crew_anim(o->crew); if (o->ent < 0) ent_make(k, o->x, o->z, o->yaw, a); crew_free(o->crew); o->crew = -1; } go(k, car_ok(of[k].car) ? O_BACK : O_LEAVE); }
}
void patrol_back(int k) { if (patrol_ent(k)) go(k, car_ok(of[k].car) ? O_BACK : O_LEAVE); }
void patrol_arm(void) { int ed = enemy_find("glina"); for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (e) { e->enemyDef = ed; e->state = 2; } } }
int patrol_sees(float x, float z, float kr) {
  for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (!e || of[k].st == O_LEAVE) continue; float dx = e->x - x, dz = e->z - z, r = 15 * kr; if (dx * dx + dz * dz < r * r && world_los(e->x, e->z, x, z) && plyw_seen(e->x, e->z)) return 1; }
  return 0;
}
int patrol_raid(void) { return Rd.st; }

/* droga policjanta do celu: auta obchodzi po narożnikach (kxn_box_step), ściany omija siatką kafli (combat_move) */
static int foot_free(void *ctx, float x, float z) { (void)ctx; return !world_solid_at(x - 0.15f, z - 0.15f) && !world_solid_at(x + 0.15f, z - 0.15f) && !world_solid_at(x - 0.15f, z + 0.15f) && !world_solid_at(x + 0.15f, z + 0.15f); }
void patrol_walk(int k, float tx, float tz, float v) {
  Ent *e = patrol_ent(k); if (!e) return;
  Of *o = &of[k]; float nx = tx, nz = tz;
  if (!inside()) {
    if (o->cornT > 0) o->cornT--;
    if (--o->navT <= 0 || (o->nx - e->x) * (o->nx - e->x) + (o->nz - e->z) * (o->nz - e->z) < 0.05f * 0.05f) { /* trasa co kilka klatek */
      KxnBox b[KXN_BOXES]; int n = 0;
      for (int r = 0; r < 2 && n < KXN_BOXES; r++) for (int i = 0; i < ncars && n < KXN_BOXES; i++) { /* najpierw stojące tuż obok */
        Car *c = &cars[i]; if (!c->alive || fabsf(c->speed) > 2.5f) continue; float dx = c->x - e->x, dz = c->z - e->z, d = dx * dx + dz * dz; if (d > 36 || (d < 9) == r) continue;
        b[n++] = (KxnBox){c->x, c->z, fwdx(c->ang), fwdz(c->ang), VS[c->type].L + 0.17f, VS[c->type].W + 0.14f};
      }
      if (n) { KxcNear s[8]; int m = kxc_near(city_coll(), e->x, e->z, 2.6f, KXC_SOLID, s, 8); for (int i = 0; i < m && n < KXN_BOXES; i++) b[n++] = (KxnBox){s[i].x, s[i].z, s[i].fx, s[i].fz, s[i].hx + 0.20f, s[i].hz + 0.20f}; } /* latarnia przy zderzaku zamyka przejście tak samo jak auto */
      kxn_box_step(b, n, e->x, e->z, tx, tz, foot_free, NULL, &nx, &nz);
      /* dwie drogi prawie równej długości: raz wybranego narożnika trzyma się, aż do niego dojdzie */
      int direct = nx == tx && nz == tz; float ax = o->nx - e->x, az = o->nz - e->z, ca = (nx - o->nx) * (nx - o->nx) + (nz - o->nz) * (nz - o->nz);
      if (direct) o->cornT = 0;
      else if (o->cornT > 0 && ca > 0.3f && ax * ax + az * az > 0.30f * 0.30f) { nx = o->nx; nz = o->nz; }
      else o->cornT = 50;
      o->nx = nx; o->nz = nz; o->navT = 5 + (k & 3);
    } else { nx = o->nx; nz = o->nz; }
  }
  combat_move(e, nx, nz, v / 60);
  if (!inside()) { float x = e->x, z = e->z; if (cars_push_out(&x, &z, world_ground(x, z), 0.12f) && !world_solid_at(x, z)) { e->x = x; e->z = z; } }
  o->x = e->x; o->z = e->z;
}
static void face_player(Ent *e) { float a = atan2f(W.px - e->x, W.pz - e->z), d = wrap_pi(a - e->ang); e->ang = wrap_pi(e->ang + CLAMP(d, -0.14f, 0.14f)); }

/* ---------------------------------------------------------------- ręce do góry */
int patrol_surrender(void) { return Su.on && Su.t > 0.7f && drive < 0; }
int patrol_holds(void) { return G.k >= 0 || Su.on; }
float patrol_slow(void) { return Su.on ? 0 : G.k >= 0 ? 0.10f : 1; }
float patrol_hands(void) { return R.st ? 0 : ease(Su.up); }
static int calm(void) { return Su.on && Su.t > 0.7f; }
int patrol_fights(int k) { (void)k; return L.fire && !calm() && !law_hidden(); }
static void surrender_update(float dt) {
  int can = L.stars > 0 && !L.stop && !R.st && !script_running() && !W.trans && !cars_is_captive() && !wyrok_active() && !W.ride && (!inside() || Rd.st);
  Su.up = CLAMP(Su.up + (Su.on && drive < 0 ? dt / 0.40f : -dt / 0.30f), 0, 1);
  if (!can) { Su.on = 0; return; }
  if (in.pressed[BTN_N] && !akcja_active()) {
    if (Su.on) Su.on = 0;
    else if (drive >= 0 && fabsf(cars[drive].speed) > 1.2f) ui_toast("Najpierw się zatrzymaj, potem podnieś ręce");
    else { Su.on = 1; Su.t = Su.move = 0; if (drive >= 0) akcja_exit(); if (patrol_near(W.px, W.pz, 12)) patrol_bark(-1, "Nie strzelać! Poddaje się!", 0); }
  }
  if (!Su.on) return;
  if (akcja_active()) return;
  Su.t += dt;
  Su.move = in.held[BTN_UP] || in.held[BTN_DOWN] || in.held[BTN_SL] || in.held[BTN_SR] ? Su.move + dt : 0;
  if (Su.move > 0.45f || in.pressed[BTN_FIRE] || drive >= 0) { Su.on = 0; patrol_bark(-1, "Ucieka! Za nim!", 0); return; }
  if (calm() && L.fire) { L.fire = 0; int ed = enemy_find("glina_palka"); for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (e) { e->enemyDef = ed; e->shootT = 0; } } }
}

/* ---------------------------------------------------------------- strzały ostrzegawcze i w opony */
static void shot_at(int k, Ent *e, int what) { /* 0 w powietrze, 1 w auto, 2 w nogi */
  float d = d2p(e->x, e->z); (void)k;
  e->shootT = 8; sfx_play_at(SFX_PISTOL, d); face_player(e);
  float gy = world_ground_at(e->x, W.gy, e->z), a = atan2f(W.px - e->x, W.pz - e->z); V3 m = v3(e->x + sinf(a) * 0.34f * g_spaceK, gy + 0.66f, e->z + cosf(a) * 0.34f * g_spaceK); int me = (int)(e - W.ents);
  if (what == 1 && drive >= 0) pocisk_at_car(m, drive, rand() % 3 ? 1 : 0, CLAMP(0.42f - d * 0.016f, 0.05f, 1), WPN_PISTOL, 12, 1, me);
  else if (what == 2) pocisk_npc(m, v3(W.px, W.gy + W.jumpY + 0.24f, W.pz), 0.07f, v3(W.vx, 0, W.vz), CLAMP(0.34f - d * 0.014f, 0.04f, 1), WPN_PISTOL, 12, 1, me, 0);
  else pocisk_npc(m, v3(m.x + sinf(a), m.y + 2.6f, m.z + cosf(a)), 0.1f, v3(0, 0, 0), 1, WPN_PISTOL, 5, 1, me, 0);
}

/* ---------------------------------------------------------------- uścisk: złapał za ubranie */
static int two_hold(void) { return patrol_near(W.px, W.pz, 0.95f) > 1; }
static void grab_release(int shoved) {
  if (G.k < 0) return;
  int k = G.k; Ent *e = patrol_ent(k); G.k = -1; G.cool = 0.9f;
  if (!e) return;
  if (shoved) {
    float dx = e->x - W.px, dz = e->z - W.pz, d = sqrtf(dx * dx + dz * dz) + 1e-3f; go(k, O_STUN); of[k].t = 0;
    move_circle(&e->x, &e->z, dx / d * 0.42f * g_spaceK, dz / d * 0.42f * g_spaceK, 0.18f, e); sfx_play(SFX_PUNCH);
  } else go(k, O_CHASE);
}
static void grab_update(float dt) {
  if (G.cool > 0) G.cool -= dt;
  if (G.k < 0) return;
  Ent *e = patrol_ent(G.k); float K = g_spaceK;
  if (!e || of[G.k].st != O_GRAB || drive >= 0 || d2p(e->x, e->z) > 1.25f * K || W.trans || akcja_active()) { grab_release(0); return; }
  G.t += dt; face_player(e); e->moving = 0;
  { float a = wrap_pi(atan2f(e->x - W.px, e->z - W.pz) - W.yaw); W.yaw += CLAMP(a * 0.13f, -0.16f, 0.16f); W.pitch += (0.02f - W.pitch) * 0.08f; } /* szarpnięcie obraca cię twarzą do niego */
  { float dx = e->x - W.px, dz = e->z - W.pz, d = sqrtf(dx * dx + dz * dz) + 1e-3f, w = 0.47f * K; if (d > w) move_circle(&e->x, &e->z, -dx / d * fminf(0.05f, d - w), -dz / d * fminf(0.05f, d - w), 0.12f, e); }
  if (W.time % 5 == 0) gfx_shake(1);
  if (in.pressed[BTN_FIRE] || in.click) {
    int ch = G.tries == 0 ? 100 : G.tries == 1 ? 72 : 46; G.tries++; if (two_hold()) ch = ch * 60 / 100;
    if (rand() % 100 < ch) {
      static const char *const A[] = {"Au! Stawia opór!", "Ty draniu! Trzymaj go!", "Wyrwał się!"};
      grab_release(1); if (!Su.resist) { Su.resist = 1; wyrok_note(CR_FLEE, WYK_POLICJA); } law_add_pts(5, CR_FLEE); barkT = 0; BARK(0, A, 2.0f); return;
    }
    sfx_play(SFX_BLOCK); gfx_shake(5); G.t += 0.08f;
  }
  if (G.t > 1.75f - 0.10f * L.stars) patrol_arrest(G.k, 0);
}

/* ---------------------------------------------------------------- zachowanie jednego policjanta */
static int door_man(void) { for (int k = 0; k < NCOP; k++) if (of[k].st == O_DOOR || of[k].st == O_SMASH || of[k].st == O_PULL) return k; return -1; }
static int torch_on(int k) { return !inside() && g_nightK > 0.5f && (of[k].st == O_SEARCH || of[k].st == O_LEAVE); }
static void chase(int k, Ent *e, float dt) {
  Of *o = &of[k]; float K = g_spaceK, d = d2p(e->x, e->z) / K; int own = car_ok(o->car);
  if (law_hidden() && !Rd.st) { go(k, O_SEARCH); return; }
  { float sx, sz; if (plyw_shore(e->x, e->z, &sx, &sz)) { /* do wody nikt za nim nie skacze: czekają na brzegu */
    float q = (sx - e->x) * (sx - e->x) + (sz - e->z) * (sz - e->z); if (q > 0.16f && o->wall < 0.8f) { float ox = e->x, oz = e->z; patrol_walk(k, sx, sz, d > 5 ? 2.5f : 1.3f); o->wall = (e->x - ox) * (e->x - ox) + (e->z - oz) * (e->z - oz) < 1e-6f ? o->wall + dt : 0; return; }
    if (q > 2.2f) o->wall = 0;
    e->moving = 0; face_player(e);
    if (L.stars >= 3 && drive < 0 && d > 2.5f && d < 13 && o->shot <= 0 && plyw_seen(e->x, e->z)) { o->shot = L.stars >= 4 ? 2.6f + rand() % 100 / 60.0f : 6; shot_at(k, e, o->warned && L.stars >= 4 ? 2 : 0); o->warned = 1; o->gT = 0.45f; return; }
    static const char *const A[] = {"Wyłaź z wody! Ręce na widoku!", "Nigdzie nie odpłyniesz, ptaszku!", "Poczekamy. Woda zimna, a my mamy czas!"}; if (d < 14) BARK(k, A, 7.0f);
    return;
  } o->wall = 0; }
  if (drive >= 0) {
    Car *m = &cars[drive]; float sp = fabsf(m->speed);
    if (sp < 1.0f && d < 13) {
      if (door_man() < 0 && stopT > 0.9f && L.stars) { static const char *const A[] = {"Wysiadaj z wozu! Ręce na widoku!", "Zgaś silnik i wysiadaj! Już!", "Koniec jazdy! Otwieraj drzwi!"}; BARK(k, A, 3.0f); go(k, O_DOOR); return; }
      go(k, O_COVER); return;
    }
    if (own && (sp > 1.6f || d > 13)) { go(k, O_BACK); return; }
    if (d > 15) { go(k, O_SEARCH); return; }
    patrol_walk(k, W.px, W.pz, 2.4f); return;
  }
  if (own && d > (o->seat == 0 ? 17 : 25)) { go(k, O_BACK); return; } /* za daleko na piechotę: kierowca wraca po wóz */
  if (calm()) { /* podchodzi spokojnie */
    if (door_man() < 0 && d < 0.72f) { patrol_arrest(k, 0); return; }
    if (d > 0.66f) patrol_walk(k, W.px, W.pz, 1.45f); else { e->moving = 0; face_player(e); }
    return;
  }
  if (L.stars >= 3 && !inside() && d > 3.5f && d < 13 && o->shot <= 0 && world_los(e->x, e->z, W.px, W.pz) && plyw_seen(e->x, e->z)) { /* najpierw w powietrze, przy czterech odznakach po nogach */
    static const char *const A[] = {"Stój, bo strzelam!", "Stój! Następny będzie w ciebie!"};
    if (!o->warned) { o->warned = 1; o->shot = 3.2f; BARK(k, A, 2.0f); shot_at(k, e, 0); } else if (L.stars >= 4) { o->shot = 2.4f + rand() % 100 / 80.0f; shot_at(k, e, 2); } else o->shot = 6;
    e->moving = 0; o->gT = 0.45f; return;
  }
  if (o->gT > 0) { o->gT -= dt; e->moving = 0; face_player(e); return; } /* celuje */
  o->whis -= dt; if (o->whis <= 0 && d > 5 && d < 22 && !inside()) { o->whis = 11 + rand() % 60 / 10.0f; if (rand() % 2) { sfx_play_at(SFX_WHISTLE, d * 0.6f); human_gesture(&e->an, clipn("whistle"), 1); } }
  if (d > 0.60f) {
    float v = o->stam > 0 ? 2.56f + 0.065f * L.stars : 1.92f + 0.09f * L.stars; /* sprint, potem zadyszka; im więcej odznak, tym lepsi biegacze */ o->stam -= dt; if (W.crouch > 0.6f) v *= 0.8f; if (inside()) v = 2.2f;
    patrol_walk(k, W.px, W.pz, v);
  } else {
    e->moving = 0; face_player(e);
    if (G.k < 0 && G.cool <= 0 && !W.trans && !script_running() && !akcja_active() && W.jumpY < 0.18f) {
      static const char *const A[] = {"Mam cię!", "Dokąd to, ptaszku?", "Koniec biegania!"};
      if (g_autoplay) { patrol_arrest(k, 0); return; }
      G.k = k; G.t = 0; go(k, O_GRAB); sfx_play(SFX_BLOCK); gfx_shake(6); BARK(k, A, 2.0f); if (W.seated) { W.seated = 0; W.px = W.ppx = W.standX; W.pz = W.ppz = W.standZ; }
    }
  }
}
static void door_step(int k, Ent *e, float dt) {
  Of *o = &of[k]; if (drive < 0 || !L.stars) { go(k, O_CHASE); return; }
  Car *m = &cars[drive]; if (fabsf(m->speed) > 1.4f) { static const char *const A[] = {"Do wozu! Ucieka!", "Rusza! Do radiowozu!"}; BARK(k, A, 2.0f); go(k, car_ok(o->car) ? O_BACK : O_CHASE); return; }
  int side = car_side_free(m, 0, -1) ? -1 : 1; o->side = side;
  KxSeat s; float tx, tz, ty; car_seat_spec(m, 0, side, &s); kxb_stand(&s, 0, &tx, &tz, &ty); V3 w = car_to_world(m, v3(tx, 0, tz));
  float d = sqrtf((w.x - e->x) * (w.x - e->x) + (w.z - e->z) * (w.z - e->z));
  if (d > 0.40f && o->t < 12) { patrol_walk(k, w.x, w.z, d > 1.6f ? 2.5f : 1.9f); return; }
  e->moving = 1;
  if (!walk_step(m, &e->x, &e->z, &e->ang, tx, tz, 1.9f, dt)) return;
  e->moving = 0; o->x = e->x; o->z = e->z;
  if (crew_door(drive, side)) return;
  if (!car_open(m->type) && !(m->gone & (side < 0 ? GB_WINL : GB_WINR)) && rand() % 100 < 30 && !o->warned) { o->warned = 1; go(k, O_SMASH); return; } /* zamknięte od środka: pałką w szybę */
  o->crew = crew_start(o->type, drive, 0, side, 0, 0, 1.15f, &e->an);
  if (o->crew < 0) { patrol_arrest(k, 0); return; }
  crew_hold(o->crew); crew_from(o->crew, e->x, e->z, e->ang); o->yaw = e->ang; ent_hide(k); go(k, O_PULL);
}
static void search(int k, Ent *e, float dt) { /* okolica miejsca, w którym zniknął */
  Of *o = &of[k];
  if (!law_hidden()) { go(k, O_CHASE); static const char *const A[] = {"Tam jest!", "Mam go! Tędy!", "Widzę go!"}; BARK(k, A, 2.5f); return; }
  if (car_ok(o->car) && o->seat == 0 && o->t > 5 && patrol_near(L.lx, L.lz, 14) > 1) { go(k, O_BACK); return; } /* jeden zostaje i szuka, drugi jeździ */
  o->gT -= dt; float dx = o->gx - e->x, dz = o->gz - e->z;
  if (o->gT <= 0 || dx * dx + dz * dz < 0.3f) {
    if (o->gT > 0 && o->gT < 90) { o->gT = 100 + 1.4f + rand() % 100 / 70.0f; e->moving = 0; return; } /* rozgląda się */
    float r = fminf(13, 3.0f + L.searchT * 0.55f), a = rand() % 628 / 100.0f; o->gT = 6; o->gx = L.lx; o->gz = L.lz;
    for (int q = 0; q < 8 && o->t > 1.2f; q++, a += 0.8f) { float x = L.lx + sinf(a) * r * (0.5f + rand() % 50 / 100.0f), z = L.lz + cosf(a) * r * (0.5f + rand() % 50 / 100.0f); if (!world_solid_at(x, z)) { o->gx = x; o->gz = z; break; } }
    static const char *const A[] = {"Musi tu gdzieś być.", "Sprawdź za śmietnikiem!", "Nie mógł uciec daleko."}; if (rand() % 3 == 0 && d2p(e->x, e->z) < 14) BARK(k, A, 7.0f);
  }
  if (o->gT > 100) { e->moving = 0; if (o->gT - dt <= 100) o->gT = 0; return; }
  patrol_walk(k, o->gx, o->gz, L.seenT < 4 ? 2.3f : 1.25f);
}
static int living(int car, int seat) { int n = 0; for (int k = 0; k < NCOP; k++) if (of[k].st && of[k].car == car && (seat < 0 || of[k].seat == seat)) n++; return n; }
static void back(int k, Ent *e, float dt) {
  Of *o = &of[k]; float d = d2p(e->x, e->z);
  if (!car_ok(o->car)) { go(k, L.stars ? O_CHASE : O_LEAVE); return; }
  Car *c = &cars[o->car]; int hot = L.stars && !L.stop;
  if (hot && o->t > 0.8f && !law_hidden() && drive < 0 && d < 7 && !L.held) { go(k, O_CHASE); return; }
  if (hot && o->t > 0.8f && drive >= 0 && fabsf(cars[drive].speed) < 0.8f && stopT > 0.6f && d < 7 && !L.held) { go(k, O_CHASE); return; }
  if (o->seat == 1 && (c->out & 1) && !living(o->car, 0)) o->seat = 0; /* partner został na bruku: siada za kierownicą */
  int side = o->seat ? 1 : -1; if (!car_side_free(c, o->seat, side)) side = -side;
  KxSeat s; float tx, tz, ty; car_seat_spec(c, o->seat, side, &s); kxb_stand(&s, 0, &tx, &tz, &ty); V3 w = car_to_world(c, v3(tx, 0, tz));
  float q = sqrtf((w.x - e->x) * (w.x - e->x) + (w.z - e->z) * (w.z - e->z)), v = hot ? 2.65f : 1.25f;
  if (o->t > (hot ? 14 : 34) && (q > 2 || o->t > 40)) { e->x = w.x; e->z = w.z; q = 0; }
  if (q > 0.40f) { patrol_walk(k, w.x, w.z, q > 1.6f ? v : fminf(v, 1.9f)); return; }
  e->moving = 1; if (!walk_step(c, &e->x, &e->z, &e->ang, tx, tz, fminf(v, 1.9f), dt)) return;
  e->moving = 0; if (crew_door(o->car, side)) return;
  o->crew = crew_start(o->type, o->car, o->seat, side, 0, 0, hot ? 1.75f : 1.2f, &e->an);
  o->x = e->x; o->z = e->z; float yw = e->ang; if (o->crew >= 0) crew_from(o->crew, e->x, e->z, yw);
  ent_hide(k); if (o->crew < 0) { c->out &= ~(1 << o->seat); o->st = O_NONE; return; }
  o->st = O_IN; o->t = 0;
}
static void of_step(int k, float dt) {
  Of *o = &of[k]; o->t += dt; if (o->shot > 0) o->shot -= dt;
  if (o->car >= 0 && !car_ok(o->car) && o->st != O_OUT && o->st != O_IN) o->car = -1;
  if (o->st == O_OUT || o->st == O_IN) {
    int out = o->st == O_OUT;
    if (crew_used(o->crew)) { crew_where(o->crew, &o->x, &o->z, &o->yaw); if (!crew_done(o->crew)) return; }
    if (out) { HumanAnim *a = crew_used(o->crew) ? crew_anim(o->crew) : NULL, an; if (a) an = *a; if (!ent_make(k, o->x, o->z, o->yaw, a ? &an : NULL)) { drop(k); return; } if (crew_used(o->crew)) crew_free(o->crew); o->crew = -1; o->ent = body_of(k); go(k, o->next); }
    else { if (o->car >= 0 && o->car < ncars) cars[o->car].out &= ~(1 << o->seat); if (crew_used(o->crew)) crew_free(o->crew); o->crew = -1; o->st = O_NONE; }
    return;
  }
  if (o->st == O_PULL) {
    if (R.st) return; /* dalej prowadzi scena */
    if (crew_used(o->crew)) crew_where(o->crew, &o->x, &o->z, &o->yaw);
    Car *m = drive >= 0 ? &cars[drive] : NULL;
    if (!crew_used(o->crew) || !m || fabsf(m->speed) > 1.0f) { /* ruszył z ręką na klamce: odskakuje */
      if (crew_used(o->crew)) crew_free(o->crew); o->crew = -1; if (m) auto_open(m, o->side < 0 ? DR_L : DR_R, 0);
      if (!ent_make(k, o->x, o->z, o->yaw, NULL)) { drop(k); return; } go(k, O_STUN); static const char *const A[] = {"Hej! Stój!", "Uważaj! Rusza!"}; BARK(k, A, 0); return;
    }
    if (crew_opened(o->crew) && crew_time(o->crew) > 0.92f) patrol_arrest(k, 1);
    return;
  }
  Ent *e = patrol_ent(k);
  if (!e) { o->st = O_NONE; o->ent = -1; if (G.k == k) G.k = -1; return; } /* poległ albo ogłuszony */
  o->x = e->x; o->z = e->z; o->yaw = e->ang;
  if (L.held || R.st) { if (o->st != O_BACK) { if (k != R.k) { e->moving = 0; if (R.st < AR_ESCORT) face_player(e); } return; } }
  if (patrol_fights(k) && o->st != O_BACK && o->st != O_STOP && o->st != O_LEAVE) { /* wymiana ognia: rusza nim combat.c */
    if (drive >= 0 && car_ok(o->car) && (fabsf(cars[drive].speed) > 2 || d2p(e->x, e->z) > 15)) go(k, O_BACK); else if (o->st != O_CHASE && o->st != O_FIGHT && o->st != O_BLOCK) go(k, O_CHASE);
    if (drive < 0 && car_ok(o->car) && d2p(e->x, e->z) > 22) go(k, O_BACK);
    return;
  }
  switch (o->st) {
    case O_ORDER: { /* pierwsza sekunda po wyjściu z wozu: krzyk, dopiero potem bieg */
      if (!L.stars) { patrol_back(k); break; }
      e->moving = 0; face_player(e); if (o->t < dt * 1.5f && drive < 0) { static const char *const A[] = {"Stać! Policja!", "Stój! Ręce do góry!", "Nie ruszaj się!"}; BARK(k, A, 2.5f); }
      if (o->t > 0.40f + 0.1f * (k & 1) || drive >= 0) go(k, O_CHASE); break;
    }
    case O_FIGHT: case O_CHASE: chase(k, e, dt); break;
    case O_COVER: { /* osłania kolegę przy drzwiach: staje przy przednim błotniku i mierzy */
      if (drive < 0 || fabsf(cars[drive].speed) > 1.2f || !L.stars) { go(k, O_CHASE); break; }
      if (door_man() < 0 && o->t > 0.8f) { go(k, O_CHASE); break; }
      Car *m = &cars[drive]; V3 w = car_to_world(m, v3(VS[m->type].L + 0.25f, 0, (k & 1 ? 1 : -1) * (VS[m->type].W + 0.55f)));
      if ((w.x - e->x) * (w.x - e->x) + (w.z - e->z) * (w.z - e->z) > 0.35f && o->t < 5 && !world_solid_at(w.x, w.z)) patrol_walk(k, w.x, w.z, 2.2f); else { e->moving = 0; face_player(e); }
      if (o->t > 6) o->t = 1;
      break;
    }
    case O_DOOR: door_step(k, e, dt); break;
    case O_SMASH: {
      if (drive < 0 || fabsf(cars[drive].speed) > 1.2f) { go(k, O_CHASE); break; }
      Car *m = &cars[drive]; float a = wrap_pi(m->ang + (o->side < 0 ? 0 : PI_F)); e->ang = wrap_pi(e->ang + CLAMP(wrap_pi(a - e->ang), -0.2f, 0.2f)); e->moving = 0;
      if (o->t - dt < 0.46f && o->t >= 0.46f) { cars_glass(drive, o->side < 0 ? 1 : 2); sfx_play(SFX_GLASS); gfx_shake(7); }
      if (o->t > 1.0f) go(k, O_DOOR);
      break;
    }
    case O_GRAB: if (G.k != k) go(k, O_CHASE); break;
    case O_STUN: e->moving = 0; if (o->t > 1.35f) go(k, L.stars ? O_CHASE : O_BACK); break;
    case O_SEARCH: search(k, e, dt); break;
    case O_BACK: back(k, e, dt); break;
    case O_STOP: if (!L.stop) { if (L.stars) { static const char *const A[] = {"Hej! Stój! Do wozu, ucieka!", "Stać! Zatrzymaj go!"}; BARK(k, A, 2); go(k, O_CHASE); } else patrol_back(k); } break; /* kierowca nie czekał na koniec kontroli */
    case O_BLOCK: {
      float d = d2p(e->x, e->z); e->moving = 0; face_player(e); if (!L.stars) { patrol_back(k); break; }
      if (!BL.on) { go(k, O_CHASE); break; }
      if (law_hidden()) break;
      if (d < 10 && (drive < 0 || (fabsf(cars[drive].speed) < 0.9f && stopT > 0.8f))) { go(k, O_CHASE); break; }
      if (drive >= 0 && L.stars >= 4 && d < 15 && o->shot <= 0 && world_los(e->x, e->z, W.px, W.pz)) { o->shot = 1.3f + rand() % 100 / 120.0f; shot_at(k, e, 1); }
      break;
    }
    case O_LEAVE: { /* bez wozu: odchodzi w swoją stronę i znika dopiero poza kadrem */
      float d = d2p(e->x, e->z); if (L.stars && d < 15 && !law_hidden()) { go(k, O_CHASE); break; }
      if ((d > 7 && !(g_render && r_visible_sphere(e->x, world_ground(e->x, e->z) + 0.5f, e->z, 0.8f))) || d > 34) { drop(k); break; }
      if (o->gT <= 0) { o->gT = 5; float a = atan2f(e->x - W.px, e->z - W.pz) + (rand() % 100 - 50) / 40.0f; o->gx = e->x + sinf(a) * 9; o->gz = e->z + cosf(a) * 9; } o->gT -= dt;
      patrol_walk(k, o->gx, o->gz, 1.2f); break;
    }
    default: break;
  }
}
/* 1 = rusza nim ten plik; 0 = zwykła wymiana ognia z combat.c */
int law_ent_update(Ent *e) {
  int k = patrol_slot(e); if (k < 0) return 0;
  if (cars_is_captive()) return 0; /* konwój: broni się przed zasadzką */
  if (L.held || R.st || L.stop || !L.stars) return 1;
  return !(patrol_fights(k) && (of[k].st == O_CHASE || of[k].st == O_FIGHT || of[k].st == O_BLOCK));
}

/* ---------------------------------------------------------------- radiowozy: kiedy załoga wysiada, kiedy rusza */
static void cars_step(float dt) {
  int foot = drive < 0, n = 0, in_ = inside(); float ms = foot ? 0 : fabsf(cars[drive].speed);
  stopT = !foot && ms < 0.9f ? stopT + dt : 0;
  for (int k = 0; k < NCOP; k++) n += of[k].st != O_NONE && of[k].st != O_LEAVE;
  int lim = L.stars <= 2 ? 2 : L.stars == 3 ? 4 : 6, best = -1; float bd = 1e9f;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; if (!c->alive || c->type != VT_POLICE || i == drive) continue;
    if (c->out && !c->pass) {
      int lv = living(i, -1), dr = living(i, 0);
      if (!lv && c->cop != 3) { /* cała załoga poległa albo została gdzieś daleko */
        if (c->out & 1) { c->cop = 0; c->ai = 0; c->keys = 1; c->out = 0; c->idleT = 0; } else { c->out = 2; if (c->cop == 2) cars_cop_set(i, 1); c->out = 0; }
      } else if (c->cop == 2 && !(c->out & 1) && !dr) { /* kierowca już siedzi: na partnera czeka tylko chwilę */
        c->waitT += dt; int late = 1; for (int k = 0; k < NCOP; k++) if (of[k].st && of[k].car == i && (of[k].st == O_IN || (of[k].st == O_BACK && (of[k].x - c->x) * (of[k].x - c->x) + (of[k].z - c->z) * (of[k].z - c->z) < 49 && c->waitT < 4))) late = 0;
        if (late && L.stars) { for (int k = 0; k < NCOP; k++) if (of[k].st && of[k].car == i) of[k].car = -1; c->out = 0; c->noPass = 1; cars_cop_set(i, 1); c->waitT = 0; }
      } else c->waitT = 0;
    } else if (c->cop == 2 && !living(i, -1)) cars_cop_set(i, 1);
    if (c->cop != 1 || c->hp <= 0 || in_ || c->out) continue;
    float d = d2p(c->x, c->z); if (fabsf(c->speed) < 0.7f && d < (S.maps[W.map].city && W.gy < -0.5f ? 14 : foot ? 9.5f : 8.5f) && d < bd && fabsf(c->y - (S.maps[W.map].city ? fmaxf(W.gy, 0) : W.gy)) < 1.2f && world_los(c->x, c->z, W.px, W.pz)) { bd = d; best = i; }
  }
  if (best < 0 || L.stop || !L.stars || law_hidden() || n >= lim || W.trans || (!foot && stopT < 1.9f - 0.18f * L.stars) || (akcja_active() && foot && L.stars < 3)) return;
  int a = patrol_exit(best, 0, O_ORDER), b = cars[best].noPass ? -1 : patrol_exit(best, 1, O_ORDER);
  if (a >= 0 || b >= 0) { cars_cop_set(best, 2); cars[best].waitT = 0; }
}

/* ---------------------------------------------------------------- blokada drogi: dwa radiowozy w poprzek jezdni przed uciekającym */
static void block_make(float x, float z, float ang) {
  cars_clear_road(x, z, 7); float ux = cosf(ang), uz = -sinf(ang);
  BL.car[0] = cars_place(VT_POLICE, 0, x - uz * 1.22f, z + ux * 1.22f, ang + PI_F / 2 + 0.22f, 1); BL.car[1] = cars_place(VT_POLICE, 1, x + uz * 1.36f, z - ux * 1.36f, ang + PI_F / 2 - 0.24f, 1);
  if (BL.car[0] < 0 && BL.car[1] < 0) { BL.cool = 4; return; }
  BL.on = 1; BL.t = 0; BL.seen = 0; BL.x = x; BL.z = z;
  for (int q = 0; q < 2; q++) if (BL.car[q] >= 0) {
    Car *c = &cars[BL.car[q]]; c->ai = 1; c->cop = 3; c->out = 3; c->fuel = 100; cars_route_here(BL.car[q]);
    float s = (q ? -1 : 1) * 0.95f, bx = 1.15f, ex = x + ux * bx - uz * s, ez = z + uz * bx + ux * s; for (int t = 0; t < 5 && world_solid_at(ex, ez); t++) { ex += ux * 0.4f; ez += uz * 0.4f; }
    int k = patrol_spawn(BL.car[q], ex, ez, O_BLOCK); if (k < 0) { c->out = 0; continue; }
    of[k].type = cop_face(BL.car[q], 0); Ent *e = patrol_ent(k); if (e) e->htype = of[k].type; c->noPass = 1;
  }
}
static void block_step(float dt) {
  if (BL.cool > 0) BL.cool -= dt;
  if (BL.on) {
    BL.t += dt; float d = d2p(BL.x, BL.z);
    if (!BL.seen && d < 42 && drive >= 0 && world_los(BL.x, BL.z, W.px, W.pz)) { BL.seen = 1; ui_toast("Blokada! Omiń ją chodnikiem albo zawróć"); }
    if ((BL.t > 5 && d > (BL.seen ? 30 : 95)) || BL.t > 60 || !L.stars) { BL.on = 0; BL.cool = 40 - 4 * L.stars; for (int q = 0; q < 2; q++) if (car_ok(BL.car[q]) && cars[BL.car[q]].cop == 3) { cars[BL.car[q]].cop = 2; cars[BL.car[q]].keep = 0; } }
    return;
  }
  if (L.stars < 3 || drive < 0 || BL.cool > 0 || inside() || law_hidden() || L.stop || g_autoplay > 1 || fabsf(cars[drive].speed) < 5.0f || W.time % 20) return;
  float x, z, ang, hw; if (!cars_ahead(50 + rand() % 26, &x, &z, &ang, &hw)) { BL.cool = 0.5f; return; }
  if (g_render && r_visible_sphere(x, world_ground(x, z) + 0.6f, z, 2.5f) && world_los(x, z, W.px, W.pz)) { BL.cool = 0.4f; return; } /* nie na oczach gracza */
  block_make(x, z, ang);
}
/* do testów i zdjęć: blokada tuż przed autem gracza */
void patrol_test_block(float dist) { float x, z, a, w; if (cars_ahead(dist, &x, &z, &a, &w)) { BL.on = 0; BL.cool = 0; block_make(x, z, a); } }

/* ---------------------------------------------------------------- wejście do budynku: walą w drzwi, potem wchodzą */
static void raid_step(float dt) {
  if (!Rd.st) return;
  if (!inside() || !L.stars) { Rd.st = 0; return; }
  Rd.t += dt;
#define AT(q) (Rd.t - dt < (q) && Rd.t >= (q))
  if (Rd.st == 1) {
    float d = d2p(Rd.x, Rd.z) / g_spaceK;
    if (AT(3.0f) || AT(3.35f) || AT(3.7f) || AT(8.0f) || AT(8.3f) || AT(8.6f) || AT(8.9f)) sfx_play_at(SFX_BLOCK, d * 0.5f);
    if (AT(3.9f)) patrol_bark(-1, "Policja! Otwierać drzwi!", 0);
    if (AT(9.2f)) patrol_bark(-1, "Ostatni raz mówię! Wyważamy!", 0);
    if (Rd.t < 12.5f || script_running()) return;
    Rd.st = 2; sfx_play_at(SFX_CRATE, d * 0.4f); sfx_play_at(SFX_DOOR, d * 0.4f); gfx_shake(4); patrol_bark(-1, "Na ziemię! Policja!", 0);
    int n = L.stars >= 3 ? 3 : 2; for (int q = 0; q < n; q++) { /* w progu; gdy ktoś stoi tuż za drzwiami, wpadają obok niego */
      float bx = Rd.x, bz = Rd.z, bs = -1; for (int t = 0; t < 25; t++) { float a = t * 0.785f, r = t ? 0.38f * (1 + (t - 1) / 8) : 0, x = Rd.x + sinf(a) * r, z = Rd.z + cosf(a) * r; if (world_solid_at(x, z) || (r > 0 && !world_los(Rd.x, Rd.z, x, z)) || patrol_near_other(-1, x, z, 0.34f)) continue; float s_ = fminf(1.0f, d2p(x, z)) - r * 0.4f; if (s_ > bs) { bs = s_; bx = x; bz = z; } }
      int k = patrol_spawn(-1, bx, bz, O_ORDER); if (k >= 0) of[k].t = -0.35f * q;
    }
  }
#undef AT
}

/* ---------------------------------------------------------------- scena zatrzymania */
int patrol_stage(int w) { if (!w) return R.st; if (w == 2) return G.k >= 0; if (w == 3) return BL.on; int n = 0; for (int k = 0; k < NCOP; k++) n += patrol_ent(k) != NULL; return n; }
int patrol_cuffed(void) { return R.st >= AR_CUFF && R.st <= AR_BOARD; }
int patrol_scene(void) { return R.st != AR_NONE; }
static void at(float t, V3 c0, V3 t0, V3 c1, V3 t1, float fov) { R.c0 = c0; R.t0 = t0; R.c1 = c1; R.t1 = t1; R.fov = fov; R.ct = 0; R.dur = t; R.track = 0; }
/* ujęcie: kamera patrzy na punkt f z kierunku yaw, szuka po obu stronach miejsca, z którego widać */
static void frame_(V3 f, float yaw, float dist, float h, float fov, float push, float t) {
  static const float A[9] = {0, 0.35f, -0.35f, 0.75f, -0.75f, 1.2f, -1.2f, 1.8f, -1.8f}; float K = g_spaceK, bs = -1; V3 bp = f; float g = world_ground_at(f.x, W.gy, f.z);
  for (int q = 0; q < 18; q++) {
    float a = yaw + A[q % 9], dd = dist * (q < 9 ? 1 : 0.7f); V3 p = v3(f.x + sinf(a) * dd * K, g + h, f.z + cosf(a) * dd * K); float s = scena_clear(p, f) - 0.05f * (q % 9) - (q < 9 ? 0 : 0.25f);
    if (s > bs) { bs = s; bp = p; }
  }
  V3 d = v3mul(v3sub(f, bp), push); at(t, bp, f, v3add(bp, d), f, fov);
}
static void hero_at(float x, float z, float yaw) { R.x = x; R.z = z; R.yaw = yaw; W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = yaw; W.pitch = 0; W.gy = world_ground_at(x, W.gy, z); W.vx = W.vz = 0; }
static void hero_clip(const char *n) { R.clip = clipn(n); R.clipT = 0; }
static int open_spot(float x, float z) { if (world_solid_at(x, z) || world_solid_at(x + 0.14f, z) || world_solid_at(x - 0.14f, z) || world_solid_at(x, z + 0.14f) || world_solid_at(x, z - 0.14f)) return 0; float a = x, b = z; return !cars_push_out(&a, &b, W.gy, 0.16f); }
static void kneel_setup(void) { /* bohater klęczy, policjant za nim; oboje na wolnym miejscu */
  float K = g_spaceK, y0 = R.yaw; Ent *e = patrol_ent(R.k);
  float bx = W.px, bz = W.pz, by = y0; int ok = 0;
  for (int r = 0; r < 5 && !ok; r++) for (int q = 0; q < 8 && !ok; q++) {
    float a = y0 + (q & 1 ? 1 : -1) * ((q + 1) / 2) * 0.785f, x = R.x + sinf(a) * 0.28f * r * K, z = R.z + cosf(a) * 0.28f * r * K;
    for (int w = 0; w < 8 && !ok; w++) { float b = y0 + (w & 1 ? 1 : -1) * ((w + 1) / 2) * 0.785f; if (open_spot(x, z) && open_spot(x - sinf(b) * 0.36f * K, z - cosf(b) * 0.36f * K) && open_spot(x + sinf(b) * 0.4f * K, z + cosf(b) * 0.4f * K)) { bx = x; bz = z; by = b; ok = 1; } }
  }
  hero_at(bx, bz, by); R.ox = bx - sinf(by) * 0.315f * K; R.oz = bz - cosf(by) * 0.315f * K; R.oyaw = by;
  if (!e) { if (of[R.k].crew >= 0) { crew_free(of[R.k].crew); of[R.k].crew = -1; } if (ent_make(R.k, R.ox, R.oz, R.oyaw, NULL)) of[R.k].ent = body_of(R.k); e = patrol_ent(R.k); }
  if (e) { e->x = R.ox; e->z = R.oz; e->ang = e->prevAng = R.oyaw; memset(&e->an, 0, sizeof e->an); e->moving = 0; }
  for (int k = 0, n = 0; k < NCOP; k++) { /* koledzy stają z tyłu po lewej: nie zasłaniają kamery i nie wchodzą w ludzi */
    Ent *q = k == R.k ? NULL : patrol_ent(k); if (!q) continue;
    float dx = q->x - bx, dz = q->z - bz, d = sqrtf(dx * dx + dz * dz), rel = wrap_pi(atan2f(dx, dz) - by); if (d > 2.6f * K || (d > 1.15f * K && rel < -1.2f)) continue;
    static const float A[6] = {-1.9f, -1.35f, -2.5f, -1.0f, 3.1f, 1.3f};
    for (int t = 0; t < 12; t++) { float a = by + A[(t + n) % 6], r = (t < 6 ? 1.3f : 0.95f) * K, x = bx + sinf(a) * r, z = bz + cosf(a) * r; if (open_spot(x, z) && !patrol_near_other(k, x, z, 0.5f) && world_los(x, z, bx, bz)) { q->x = x; q->z = z; q->ang = q->prevAng = atan2f(bx - x, bz - z); n++; break; } }
  }
}
static void body_shot(int n) {
  float g = W.gy; V3 head = v3(R.x, g + 0.60f, R.z), hands = v3(R.x - sinf(R.yaw) * 0.09f, g + 0.36f, R.z - cosf(R.yaw) * 0.09f), mid = v3(R.x - sinf(R.yaw) * 0.12f * g_spaceK, g + 0.62f, R.z - cosf(R.yaw) * 0.12f * g_spaceK);
  if (n == 0) frame_(mid, R.yaw + 0.55f, 1.65f, 0.46f, 40, 0.12f, 2.4f);
  else if (n == 1) frame_(hands, R.yaw + 2.15f, 0.95f, 0.60f, 34, 0.10f, 1.6f);
  else frame_(v3(head.x, g + 0.72f, head.z), R.yaw - 0.45f, 1.55f, 0.78f, 38, 0.10f, 4);
}
static void setst(int st) { R.st = st; R.t = 0; R.shot = 0; R.sfx = 0; }
void patrol_arrest(int k, int fromCar) {
  if (R.st || L.held) return;
  int soft = calm(); memset(&R.an, 0, sizeof R.an); R.k = k; R.soft = soft; R.car = -1; R.vic = -1; R.clip = -1; R.drv = -1; R.closed = 0; R.side = of[k].side; L.held = 1; Su.on = 0; Su.up = 0; Su.resist = 0; G.k = -1; G.tries = 0; BL.on = 0; W.seated = 0; W.crouch = 0; L.fire = 0;
  if (soft) wyrok_soft();
  if (g_autoplay) { cars_force_out(); if (of[k].crew >= 0) { crew_free(of[k].crew); of[k].crew = -1; ent_make(k, of[k].x, of[k].z, of[k].yaw, NULL); } go(k, O_SCENE); R.st = AR_TALK; R.t = 0; R.x = W.px; R.z = W.pz; R.yaw = W.yaw; return; }
  sfx_play(SFX_HURT);
  if (fromCar && drive >= 0 && crew_used(of[k].crew)) {
    int i = drive; Car *c = &cars[i]; int v = crew_drag(of[k].crew, hero_type(), 1);
    KxSeat s; float x, z, y; car_seat_spec(c, 0, of[k].side, &s); kxb_stand(&s, 1, &x, &z, &y); V3 p = car_to_world(c, v3(x, 0, z)); float cy = c->ang;
    R.vic = v; R.car = i; drive = -1; c->speed = 0; audio_engine(0, 0); hero_at(p.x, p.z, wrap_pi(cy + PI_F / 2 - y)); setst(AR_PULL); cars[i].eng = 0;
    V3 f = car_to_world(c, v3(s.edgeX + 0.1f, 0.62f, of[k].side * (VS[c->type].W + 0.12f))), cd = car_to_world(c, v3(s.edgeX - 2.2f, 0, of[k].side * 2.3f)); frame_(f, atan2f(cd.x - f.x, cd.z - f.z), 2.5f, 0.95f, 44, 0.08f, 3);
    if (v < 0) { cars_out_spot(i, &x, &z); hero_at(x, z, W.yaw); setst(AR_FALL); R.t = 9; }
    return;
  }
  cars_force_out(); Ent *e = patrol_ent(k); go(k, O_SCENE);
  float a = e ? atan2f(W.px - e->x, W.pz - e->z) : W.yaw; hero_at(W.px, W.pz, a); kneel_setup(); hero_clip("kneel_in"); setst(AR_KNEEL); body_shot(0);
}
static void talk_begin(void) {
  setst(AR_TALK); if (R.vic >= 0) { crew_free(R.vic); R.vic = -1; } Of *o = &of[R.k]; if (o->st) o->st = O_SCENE;
  if (!g_autoplay) { if (!patrol_ent(R.k)) kneel_setup(); }
  int sp = speaker_find("posterunkowy"), h = script_find(R.soft ? "s_areszt_0" : L.stars >= 4 ? "s_areszt_3" : L.stars == 3 ? "s_areszt_2" : "s_areszt_1"); if (h < 0) h = script_find("s_areszt_1");
  if (sp >= 0) snprintf(S.speakers[sp].sprite, sizeof S.speakers[sp].sprite, "%s", human_name(o->type));
  if (!g_autoplay) { /* do rozmowy odsuwa się na wyciągnięcie ręki */
    Ent *e = patrol_ent(R.k); for (int q = 0; e && q < 7; q++) { float a = R.yaw + PI_F + (q & 1 ? 1 : -1) * ((q + 1) / 2) * 0.5f, x = R.x + sinf(a) * 0.60f * g_spaceK, z = R.z + cosf(a) * 0.60f * g_spaceK; if (open_spot(x, z) && !patrol_near_other(R.k, x, z, 0.35f)) { e->x = x; e->z = z; e->ang = atan2f(R.x - x, R.z - z); break; } }
  }
  if (!g_autoplay) { scena_place("hero", R.x, R.z, R.yaw); scena_act("hero", "hands_back", 0, 0); }
  if (h >= 0) script_start(h, NULL); else law_script("jail");
}
static void scene_free(void) { if (R.vic >= 0) crew_free(R.vic); R.vic = -1; R.st = AR_NONE; }
void patrol_release(void) { if (!R.st) return; float x = R.x, z = R.z, y = R.yaw; int k = R.k; scene_free(); hero_at(x, z, y); if (patrol_ent(k)) go(k, car_ok(of[k].car) ? O_BACK : O_LEAVE); sfx_play(SFX_LOCKOK); }
static void finish(void) {
  scene_free(); for (int i = 0; i < ncars; i++) { cars[i].out = 0; cars[i].pass = 0; cars[i].noPass = 0; } for (int k = 0; k < NCOP; k++) if (of[k].st) drop(k);
  L.held = 0; g_fade = 255; g_autofade = 0; law_jail_now();
}
int patrol_jail(void) {
  if (R.st != AR_TALK || g_autoplay) { if (R.st) scene_free(); return 0; }
  float bd = 18; R.car = -1;
  if (!inside()) for (int i = 0; i < ncars; i++) if (car_ok(i) && cars[i].cop && fabsf(cars[i].speed) < 0.6f && (car_side_free(&cars[i], 1, 1) || car_side_free(&cars[i], 1, -1))) { float d = d2p(cars[i].x, cars[i].z); if (d < bd) { bd = d; R.car = i; } }
  cars_chase(0, 0, 0, 0); setst(R.car >= 0 ? AR_ESCORT : AR_OUT); R.walk = 0; return 1;
}
static void escort_setup(void) {
  Car *c = &cars[R.car]; int side = car_side_free(c, 1, 1) ? 1 : -1; R.side = side; Ent *e = patrol_ent(R.k); Of *o = &of[R.k]; int own = o->car == R.car;
  for (int k = 0; k < NCOP; k++) if (k != R.k && of[k].st && of[k].car == R.car) { if (own && o->seat == 0) { int q = of[k].seat; of[k].seat = 0; o->seat = q; } if (of[k].seat == 0) { R.drv = k; if (patrol_ent(k)) go(k, O_BACK); } }
  if (c->out == 0) c->out = 2; c->cop = 2;
  KxSeat s; float tx, tz, ty; car_seat_spec(c, 1, side, &s); kxb_stand(&s, 0, &tx, &tz, &ty); V3 w = car_to_world(c, v3(tx, 0, tz)); float dx = R.x - w.x, dz = R.z - w.z, d = sqrtf(dx * dx + dz * dz);
  if (d > 3.2f || (dx == 0 && dz == 0)) { /* daleko: cięcie kilka kroków przed drzwiami */
    float best = -1, bx = R.x, bz = R.z; for (int q = 0; q < 12; q++) { V3 p = car_to_world(c, v3(tx - 1.6f + (q % 4) * 0.55f, 0, side * (fabsf(tz) + 1.0f + (q / 4) * 0.75f))); if (!open_spot(p.x, p.z) || !world_los(p.x, p.z, w.x, w.z)) continue; float g = sqrtf((p.x - w.x) * (p.x - w.x) + (p.z - w.z) * (p.z - w.z)); if (g > best) { best = g; bx = p.x; bz = p.z; } }
    hero_at(bx, bz, atan2f(w.x - bx, w.z - bz));
  } else hero_at(R.x, R.z, atan2f(w.x - R.x, w.z - R.z));
  R.clip = -1; human_gesture(&R.an, clipn("hands_back"), 1); if (e) human_gesture(&e->an, clipn("hold_arm"), 1);
  auto_open(c, side < 0 ? DR_L : DR_R, 1); V3 f = v3((R.x + w.x) / 2, W.gy + 0.62f, (R.z + w.z) / 2), q = car_to_world(c, v3(tx + 2.6f, 0, side * 2.0f)); frame_(f, atan2f(q.x - f.x, q.z - f.z), 2.6f, 0.86f, 46, 0.05f, 6); R.track = 1;
}
static void scene_update(float dt) {
  if (!R.st) return;
  R.t += dt; R.clipT += dt; R.ct += dt;
  if (R.track) { /* obiektyw płynnie prowadzi idącego albo odjeżdżający wóz */
    V3 h = R.track == 2 && R.car >= 0 && cars[R.car].alive ? v3(cars[R.car].x, cars[R.car].y + 0.5f, cars[R.car].z) : v3(W.px, W.gy + 0.60f, W.pz);
    R.eye = R.ct < dt * 1.5f ? h : v3add(R.eye, v3mul(v3sub(h, R.eye), 1 - expf(-5 * dt)));
  }
  Ent *e = patrol_ent(R.k); Of *o = &of[R.k];
  int skip = R.t > 0.35f && R.st != AR_TALK && !script_running() && (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.pressed[BTN_FIRE] || in.pressed[BTN_B] || in.click);
  if (skip) in.pressed[BTN_A] = in.pressed[BTN_JUMP] = in.pressed[BTN_FIRE] = in.pressed[BTN_B] = in.click = 0;
  switch (R.st) {
    case AR_PULL: { /* wyciągany za klapy: z oczu bohatera albo z boku */
      if (!crew_used(R.vic) || !crew_used(o->crew) || R.t > 5 || skip) { if (o->crew >= 0) { crew_free(o->crew); o->crew = -1; } if (R.vic >= 0) { crew_free(R.vic); R.vic = -1; } o->st = O_SCENE; if (R.car >= 0) auto_open(&cars[R.car], R.side < 0 ? DR_L : DR_R, 0); kneel_setup(); if (skip) talk_begin(); else { hero_clip("kneel"); setst(AR_CUFF); body_shot(0); } break; }
      if (crew_time(R.vic) > 1.30f) {
        crew_fall(R.vic, &R.an, 1.5f); crew_free(R.vic); R.vic = -1; sfx_play(SFX_HIT); gfx_shake(9); setst(AR_FALL);
        Car *c = &cars[R.car]; V3 f = car_to_world(c, v3(0.0f, 0.22f, R.side * (VS[c->type].W + 0.75f))), q = car_to_world(c, v3(-1.6f, 0, R.side * 3.2f)); frame_(f, atan2f(q.x - f.x, q.z - f.z), 2.1f, 0.42f, 46, 0.12f, 2.2f);
      }
      break;
    }
    case AR_FALL: {
      if (o->crew >= 0 && R.t > 0.35f) { float x, z, y; if (crew_where(o->crew, &x, &z, &y)) { o->x = x; o->z = z; o->yaw = y; } HumanAnim *a = crew_anim(o->crew), an; if (a) an = *a; crew_free(o->crew); o->crew = -1; ent_make(R.k, o->x, o->z, o->yaw, a ? &an : NULL); o->st = O_SCENE; e = patrol_ent(R.k); auto_open(&cars[R.car], R.side < 0 ? DR_L : DR_R, 0); }
      float x, y, z; if (human_dropped(&R.an, &x, &y, &z, NULL, NULL)) { R.x = x; R.z = z; if (e) e->ang = atan2f(x - e->x, z - e->z); }
      if (R.t < 1.45f && !skip) break;
      { Car *c = R.car >= 0 ? &cars[R.car] : NULL; if (c) { V3 l = car_to_local(c, v3(R.x, c->y, R.z)); if (fabsf(l.z) < VS[c->type].W + 0.75f) { V3 p = car_to_world(c, v3(l.x, 0, R.side * (VS[c->type].W + 0.80f))); R.x = p.x; R.z = p.z; } V3 q = car_to_world(c, v3(l.x, 0, 0)); R.yaw = atan2f(R.x - q.x, R.z - q.z); } }
      memset(&R.an, 0, sizeof R.an); o->st = O_SCENE; kneel_setup(); if (skip) { talk_begin(); break; }
      hero_clip("kneel"); human_gesture(&R.an, clipn("hands_back"), 1); setst(AR_CUFF); body_shot(0); static const char *const A[] = {"Ręce na plecy! Spokojnie!", "Ani drgnij! Ręce do tyłu!"}; barkT = 0; BARK(0, A, 2);
      break;
    }
    case AR_KNEEL:
      if (e && R.t > 0.7f && !R.sfx) { R.sfx = 1; static const char *const A[] = {"Na kolana! Ręce na plecy!", "Klękaj! Powoli!"}; barkT = 0; BARK(0, A, 2); }
      if (skip) { talk_begin(); break; }
      if (R.t > 1.15f) { hero_clip("kneel"); human_gesture(&R.an, clipn("hands_back"), 1); setst(AR_CUFF); body_shot(0); }
      break;
    case AR_CUFF:
      if (!R.sfx && R.t > 0.92f) { R.sfx = 1; sfx_play(SFX_CUFFS); }
      if (R.shot == 0 && R.t > 0.80f) { R.shot = 1; body_shot(1); }
      if (R.shot == 1 && R.t > 1.85f) { R.shot = 2; R.clip = -1; body_shot(2); }
      if (R.t > 2.75f || skip) talk_begin();
      break;
    case AR_TALK:
      if (R.t < 0.02f + dt && g_autoplay) { talk_begin(); break; }
      if (R.t > 0.4f && !script_running() && !script_active()) { patrol_release(); law_clear(); L.held = 0; }
      break;
    case AR_ESCORT: {
      if (script_running()) { R.t = 0; break; }
      if (!R.walk) { R.walk = 1; escort_setup(); break; }
      Car *c = &cars[R.car]; if (!c->alive) { setst(AR_OUT); break; }
      KxSeat s; float tx, tz, ty; car_seat_spec(c, 1, R.side, &s); kxb_stand(&s, 0, &tx, &tz, &ty);
      int there = walk_step(c, &R.x, &R.z, &R.yaw, tx, tz, 0.98f, dt); hero_at(R.x, R.z, R.yaw);
      if (e) { float K = 1, fx = sinf(R.yaw), fz = cosf(R.yaw), gx = R.x - fx * 0.30f * K + fz * 0.17f, gz = R.z - fz * 0.30f * K - fx * 0.17f, k = fminf(1, dt * 9); e->x += (gx - e->x) * k; e->z += (gz - e->z) * k; e->ang = R.yaw; e->moving = 1; }
      if (skip) { setst(AR_OUT); break; }
      if (there || R.t > 7) {
        R.vic = crew_start(hero_type(), R.car, 1, R.side, 0, 0, 1.05f, &R.an); if (R.vic < 0) { setst(AR_OUT); break; }
        crew_cuffed(R.vic); crew_from(R.vic, R.x, R.z, R.yaw); if (e) { e->moving = 0; human_gesture(&e->an, -1, 1); } setst(AR_BOARD); R.closed = 0;
      }
      break;
    }
    case AR_BOARD: {
      Car *c = &cars[R.car]; float x, z, y; if (R.vic >= 0 && crew_where(R.vic, &x, &z, &y)) { W.px = W.ppx = x; W.pz = W.ppz = z; }
      if (e && R.vic >= 0) { V3 w = car_to_world(c, v3(HINGE[c->type].door[0] - 0.22f, 0, R.side * (VS[c->type].W + 0.42f))); float dx = w.x - e->x, dz = w.z - e->z, d = sqrtf(dx * dx + dz * dz); e->moving = d > 0.06f; if (e->moving) { float st = fminf(d, 0.9f * dt); e->x += dx / d * st; e->z += dz / d * st; } V3 q = car_to_world(c, v3(HINGE[c->type].door[0] + 0.1f, 0, 0)); e->ang = wrap_pi(e->ang + CLAMP(wrap_pi(atan2f(q.x - e->x, q.z - e->z) - e->ang), -4 * dt, 4 * dt)); }
      if (R.vic >= 0 && crew_done(R.vic)) { crew_free(R.vic); R.vic = -1; c->pass = 1; R.closed = 1; R.t = 0; if (R.drv < 0 && e && o->car == R.car) { o->seat = 0; go(R.k, O_BACK); R.drv = R.k; } }
      if (skip || R.t > 8) { setst(AR_OUT); break; }
      if (R.closed && (!(c->out & 1) || R.t > 5)) {
        for (int k = 0; k < NCOP; k++) if (of[k].car == R.car) of[k].car = -1;
        c->out = 0; c->cop = 0; c->ai = 1; c->keep = 0; cars_route_here(R.car); setst(AR_LEAVE); W.ppx = W.px; W.ppz = W.pz; if (e) { e->moving = 0; }
        V3 f = car_to_world(c, v3(0.2f, 0.55f, 0)), q = car_to_world(c, v3(-3.2f, 0, R.side * 1.7f)); frame_(f, atan2f(q.x - f.x, q.z - f.z), 3.3f, 0.95f, 48, 0, 4); R.track = 2;
      }
      break;
    }
    case AR_LEAVE: if (R.t > 2.1f || skip) setst(AR_OUT); break;
    case AR_OUT: g_autofade = 0; g_fade = CLAMP(g_fade + (R.car >= 0 ? 5 : 9), 0, 255); if (g_fade >= 255) { finish(); return; } break;
  }
}
/* widok sceny; cam na wejściu to oczy gracza */
int patrol_cam(RCam *cam) {
  static float lastT; float dt = CLAMP(g_time - lastT, 0, 0.1f); lastT = g_time; (void)dt;
  if (!R.st || (g_autoplay && R.st == AR_TALK)) return 0;
  if (R.st == AR_PULL && crew_fpp()) { V3 e; float y, p; if (crew_eye(R.vic, &e, &y, &p)) { cam->pos = e; cam->yaw = y; cam->pitch = p; R.last = *cam; return 1; } }
  if (R.dur <= 0) { if (R.last.fov > 0) { *cam = R.last; return 1; } return 0; }
  float k = ease(R.ct / R.dur * 0.5f + 0.0f) * 1.0f; k = CLAMP(R.ct / R.dur, 0, 1);
  V3 p = v3add(R.c0, v3mul(v3sub(R.c1, R.c0), k)), t = v3add(R.t0, v3mul(v3sub(R.t1, R.t0), k));
  if (R.track) t = R.eye;
  V3 d = v3sub(t, p); cam->pos = p; cam->yaw = atan2f(d.x, d.z) + sinf(g_time * 0.9f) * 0.004f; cam->pitch = atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z)) + sinf(g_time * 1.3f) * 0.003f; cam->fov = R.fov; cam->roll = 0;
  R.last = *cam; if (R.st == AR_CUFF || R.st == AR_KNEEL) r_dof(sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), 0.7f);
  return 1;
}
void patrol_draw(void) {
  if (scena_on() || hero_type() < 0 || g_autoplay || !(R.st == AR_FALL || R.st == AR_KNEEL || R.st == AR_CUFF || R.st == AR_TALK || R.st == AR_ESCORT)) return;
  HumanPose p; memset(&p, 0, sizeof p); p.st = &R.an; p.t = g_time; p.anim = R.st == AR_ESCORT && R.walk ? AN_WALK : AN_IDLE;
  if (R.st == AR_TALK) { p.anim = AN_CLIP; p.clip = clipn("hands_back"); }
  else if (R.clip >= 0 && R.st != AR_ESCORT) { p.anim = AN_CLIP; p.clip = R.clip; p.clipT = fmaxf(R.clipT, 0.001f); if (R.st == AR_CUFF) p.clipT = 0; }
  human_draw(hero_type(), R.x, world_ground_at(R.x, W.gy, R.z), R.z, R.yaw, &p, 0);
}
/* co robi z rękami i co w nich trzyma */
void patrol_pose(Ent *e, HumanPose *p) {
  int k = patrol_slot(e); if (k < 0 || e->dead || cars_is_captive()) return;
  Of *o = &of[k]; int gun = L.stars >= 3 && !calm();
  if (patrol_fights(k) && !R.st && (o->st == O_CHASE || o->st == O_FIGHT || o->st == O_BLOCK)) return;
  p->weapon = 0; p->t = e->animT;
  if (e->shootT > 0) { p->anim = AN_SHOOT; p->weapon = 1; if (L.stars == 3) p->aimPitch = 1.1f; return; }
  if (e->moving) {
    int run = o->st == O_CHASE || o->st == O_COVER || o->st == O_DOOR || (o->st == O_BACK && L.stars && !L.stop && !L.held) || (o->st == O_SEARCH && L.seenT < 4);
    if (calm() && drive < 0) run = 0;
    p->anim = run ? AN_RUN : AN_WALK; if (run && !gun && L.stars == 2) p->prop = PR_BATON; if (run && gun) p->weapon = 1; if (torch_on(k)) p->prop = PR_TORCH; return;
  }
  p->anim = AN_IDLE;
  switch (o->st) {
    case O_ORDER: if (gun) { p->anim = AN_AIM; p->weapon = 1; } else { p->anim = AN_CLIP; p->clip = clipn("point"); p->clipT = fmaxf(0.001f, o->t); } break;
    case O_CHASE: case O_COVER: case O_BLOCK: if (gun) { p->anim = AN_AIM; p->weapon = 1; } else if (L.stars == 2) p->prop = PR_BATON; break;
    case O_SMASH: p->anim = AN_CLIP; p->clip = clipn("car_smash"); p->clipT = fmaxf(0.001f, o->t); p->mirror = o->side > 0; p->prop = PR_BATON; break;
    case O_GRAB: p->anim = AN_CLIP; p->clip = clipn("collar_grab"); break;
    case O_STUN: p->anim = AN_CLIP; p->clip = clipn("shoved"); p->clipT = fmaxf(0.001f, fminf(o->t, 1.04f)); break;
    case O_SEARCH: if (torch_on(k)) { p->anim = AN_CLIP; p->clip = clipn("torch"); p->prop = PR_TORCH; } else { p->anim = AN_CLIP; p->clip = clipn("idle_look"); } break;
    case O_SCENE: if (k == R.k && !scena_on()) { if (R.st == AR_CUFF) { p->anim = AN_CLIP; p->clip = clipn("cuff"); p->clipT = fmaxf(0.001f, fminf(R.t, 2.34f)); } else if (R.st == AR_KNEEL) { p->anim = AN_CLIP; p->clip = clipn("hold_arm"); } } break;
  }
  if (p->clip < 0) { p->anim = AN_IDLE; p->clip = 0; p->clipT = 0; }
}
void patrol_lights(void) {
  for (int k = 0; k < NCOP; k++) { Ent *e = patrol_ent(k); if (!e || !torch_on(k) || d2p(e->x, e->z) > 26) continue; float a = e->ang + sinf(g_time * 1.4f + k) * 0.22f, dx = sinf(a), dz = cosf(a), g = world_ground(e->x, e->z); r_spot(e->x + dx * 0.24f, g + 0.68f, e->z + dz * 0.24f, dx, -0.13f, dz, 0.90f, 2.6f, 2.4f, 1.9f, 9.0f); r_glow(e->x + dx * 0.30f, g + 0.68f, e->z + dz * 0.30f, 0.09f, 0.8f, 0.72f, 0.5f); }
}
void patrol_hud(void) { /* jedno zdanie zamiast paska */
  if (R.st || !L.stars || L.stop || script_running()) return;
  const char *a = NULL, *b = NULL; int dm = door_man();
  if (G.k >= 0) { a = two_hold() ? "Trzymają cię we dwóch!" : "Trzyma cię!"; b = "LPM  \xe2\x80\x94  wyrwij się"; }
  else if (Su.on) { a = "Ręce w górze"; b = "Stój spokojnie. Ruch albo N przerywa"; }
  else if (drive >= 0 && dm >= 0) { a = of[dm].st == O_PULL || of[dm].st == O_SMASH ? "Jest przy drzwiach!" : "Policjant idzie do drzwi"; b = "Gaz, póki możesz, albo N  \xe2\x80\x94  poddaj się"; }
  float k = kxu_to(kxu_id("hud-patrol", 0), a ? 1 : 0, 0, 10); static const char *la, *lb; if (a) { la = a; lb = b; } if (k < 0.02f || !la) return;
  float y = UI_H * 0.585f + (1 - k) * 8; kxu_caps_c(FONT_BOLD, 18, UI_W / 2, y, la, 0.12f, kxu_a(UI_GOLD, k)); d2_text_c(FONT_SANS, 16, UI_W / 2, y + 24, lb, kxu_a(UI_CREAM, k));
}
void patrol_update(float dt) {
  if (barkT > 0) barkT -= dt;
  surrender_update(dt); scene_update(dt); if (g_mode != MODE_WORLD) return;
  if (!R.st) grab_update(dt); if (!L.stars) { G.tries = 0; Su.resist = 0; }
  for (int k = 0; k < NCOP; k++) if (of[k].st) of_step(k, dt);
  if (R.st) return;
  cars_step(dt); block_step(dt); raid_step(dt);
}
void patrol_debug(void) {
  static const char *const N[] = {"-", "wysiada", "krzyczy", "goni", "osłania", "do drzwi", "szyba", "otwiera", "trzyma", "odepchnięty", "szuka", "wraca", "wsiada", "kontrola", "blokada", "odchodzi", "scena", "strzela"};
  fprintf(stderr, "scena %d t %.1f | chwyt %d t %.1f prób %d | ręce %d | blokada %d (%.0f,%.0f) za %.1f s | nalot %d %.1f s | postój %.1f\n", R.st, R.t, G.k, G.t, G.tries, Su.on, BL.on, BL.x, BL.z, BL.cool, Rd.st, Rd.t, stopT);
  for (int k = 0; k < NCOP; k++) if (of[k].st) fprintf(stderr, "  policjant %d %s %.1f s, wóz %d fotel %d, (%.1f, %.1f) d %.1f oddech %.1f\n", k, N[of[k].st], of[k].t, of[k].car, of[k].seat, of[k].x, of[k].z, d2p(of[k].x, of[k].z), of[k].stam);
}
