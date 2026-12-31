/* Co gracz robi przy aucie, w scenach z kamerą obok wozu i z widocznym bohaterem: wsiadanie i wysiadanie, wytrych, wybicie szyby, odpalanie
 * na krótko, wyciągnięcie kierowcy, napad z bronią (szansa zależy od broni, auta i sławy rodziny), silnik pod maską, bagażnik, tankowanie. */
#include "auta_int.h"
#include "kx_ui.h"

enum { AK_NONE, AK_WALK, AK_BOARD, AK_OUT, AK_PICK, AK_SMASH, AK_WIRE, AK_HOOD, AK_TRUNK, AK_BACK, AK_STASH };
static struct {
  int st, car, side, crime, next; float t, rate;
  float hx, hz;                /* bohater w układzie auta */
  int crew, drag; float wx, wz, wyaw; /* zaloga.c: bohater wsiada; dojście do drzwi */
  int clip; float clipT; HumanAnim an;
  float k; V3 cp, ca;          /* wejście kamery 0..1; położenie i cel w układzie auta */
  RCam last; int lastOk;
  /* minigry */
  LockGame lk; int lid; float ph0, sus, susT;
  float needle, band, prog, spark;
  /* maska */
  float ring, zone, zw, msgT; const char *msg; int combo;
  /* bagażnik */
  int cur, col, top[2]; CarTrunk *box; const char *boxName;
} A;
static struct { int crew, type, mode; } drv[4]; /* kierowcy wysiadający pod lufą (mode 0) albo wyrzucani (1) */
static struct { int car; float t; } hold = {-1, 0};
static int hero = -1;
static float rnd01(void) { return (rand() % 1000) / 1000.0f; }
static float ease(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }

int akcja_active(void) { return A.st != AK_NONE; }
void akcja_map(void) { memset(&A, 0, sizeof A); for (int k = 0; k < 4; k++) drv[k].crew = -1; A.car = A.crew = -1; hold.car = -1; }
static void stop(void) { if (A.crew >= 0) crew_free(A.crew); A.crew = -1; A.st = AK_NONE; A.t = 0; }
int akcja_entering(void) { return A.st == AK_WALK || A.st == AK_BOARD ? A.car : -1; }
int akcja_shown(void) { return A.k > 0.30f || crew_fpp(); }
static Car *C_(void) { return A.car >= 0 && A.car < ncars && cars[A.car].alive ? &cars[A.car] : NULL; }
static const char *item_id(int k) { static const char *const N[] = {"narzedzia", "kanister", "wytrychy"}; return N[k]; }
static int have(int k) { int i = item_find(item_id(k)); return i >= 0 && H.inv[i] > 0 ? i : -1; }

/* ---------------------------------------------------------------- które auto i z której strony */
enum { Z_NONE, Z_DOOR, Z_HOOD, Z_TRUNK };
static int zone(int *car, V3 *lp) {
  float best = 0.62f; int z = Z_NONE;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || c->show || c->burnt || fabsf(c->x - W.px) > 3 || fabsf(c->z - W.pz) > 3 || c->y - W.gy > 0.42f || W.gy - c->y > 0.8f) continue;
    V3 l = car_to_local(c, v3(W.px, W.gy, W.pz)); float L = VS[c->type].L, Wd = VS[c->type].W;
    float ox = fmaxf(0, fabsf(l.x) - L), oz = fmaxf(0, fabsf(l.z) - Wd), d = sqrtf(ox * ox + oz * oz);
    if (d >= best) continue;
    V3 q = car_to_world(c, v3(CLAMP(l.x, -L * 0.8f, L * 0.8f), 0.4f, 0)); float dx = q.x - W.px, dz = q.z - W.pz, dl = sqrtf(dx * dx + dz * dz) + 1e-4f;
    if ((dx * sinf(W.yaw) + dz * cosf(W.yaw)) / dl < (d < 0.34f ? -0.12f : 0.25f)) continue; /* tuż przy aucie wystarczy stać bokiem */
    best = d; *car = i; *lp = l;
    z = c->ai || fabsf(c->speed) > 0.5f ? Z_DOOR : l.x > HINGE[c->type].hood[0] + 0.24f ? Z_HOOD : l.x < -L + 0.34f ? Z_TRUNK : Z_DOOR;
  }
  return z;
}

/* ---------------------------------------------------------------- kamera obok auta */
static int cam_free(const Car *c, V3 p) { /* czy z tego miejsca widać auto (ściany, inne wozy) */
  V3 a = car_to_world(c, v3(0, 0.6f, p.z > 0 ? 0.5f : -0.5f)), b = car_to_world(c, p);
  for (int k = 2; k <= 12; k++) {
    float t = k / 12.0f, x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t;
    if (world_solid_at(x, z)) return 0;
    for (int j = 0; j < ncars; j++) if (cars[j].alive && &cars[j] != c && fabsf(cars[j].x - x) < 3 && fabsf(cars[j].z - z) < 3) { V3 l = car_to_local(&cars[j], v3(x, c->y + 0.5f, z)); if (fabsf(l.x) < VS[cars[j].type].L + 0.15f && fabsf(l.z) < VS[cars[j].type].W + 0.15f) return 0; }
  }
  return 1;
}
static void cam_side(int close) {
  Car *c = C_(); const HingeSpec *h = &HINGE[c->type]; float s = (float)A.side, dx = (h->door[0] + h->door[1]) / 2;
  V3 F[5] = {{dx - 1.40f, 1.02f, s * 1.50f}, {dx + 1.55f, 1.05f, s * 1.65f}, {dx - 0.15f, 1.12f, s * 2.25f}, {dx - 1.9f, 1.30f, s * 0.9f}, {dx - 0.4f, 1.9f, s * 1.1f}};
  if (close) for (int k = 0; k < 3; k++) { F[k].x = dx + (F[k].x - dx) * 0.72f; F[k].z = s * (0.42f + (fabsf(F[k].z) - 0.42f) * 0.70f); F[k].y -= 0.10f; }
  int k = 0; while (k < 4 && !cam_free(c, F[k])) k++;
  A.cp = F[k]; A.ca = v3(dx - 0.02f, close ? 0.50f : 0.52f, s * (close ? 0.44f : 0.36f));
}
int akcja_cam(RCam *cam) { /* cam: zwykły widok; wynik: widok sceny z płynnym przejściem */
  static float lastT; float dt = CLAMP(g_time - lastT, 0, 0.1f); lastT = g_time;
  int on = A.st != AK_NONE && A.st != AK_BACK;
  Car *c = C_();
  A.k = CLAMP(A.k + (on ? dt / 0.42f : -dt / 0.45f), 0, 1);
  if (g_kxu_snap) A.k = on;
  if (A.k <= 0 || !c) { A.k = 0; return 0; }
  if (crew_fpp() && (A.st == AK_BOARD || A.st == AK_OUT || A.st == AK_BACK) && crew_used(A.crew)) { /* wsiadanie z oczu */
    V3 e; float y, pt; crew_eye(A.crew, &e, &y, &pt); float k = A.st == AK_BACK ? ease(A.k) : ease(A.k * 1.4f);
    cam->pos = v3add(v3mul(cam->pos, 1 - k), v3mul(e, k)); cam->yaw += wrap_pi(y - cam->yaw) * k; cam->pitch += (pt - cam->pitch) * k; return 1;
  }
  V3 p = car_to_world(c, A.cp), t = car_to_world(c, A.ca), d = v3sub(t, p); float k = ease(A.k), yaw = atan2f(d.x, d.z), pit = atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z));
  float g = world_ground_at(p.x, p.y, p.z) + 0.25f; if (p.y < g) p.y = g;
  cam->pos = v3(cam->pos.x + (p.x - cam->pos.x) * k, cam->pos.y + (p.y - cam->pos.y) * k, cam->pos.z + (p.z - cam->pos.z) * k);
  cam->yaw += wrap_pi(yaw - cam->yaw) * k; cam->pitch += (pit - cam->pitch) * k; cam->fov += (56 - cam->fov) * k;
  return 1;
}

/* ---------------------------------------------------------------- bohater i kierowcy w kadrze */
static void clip_set(const char *n) { A.clip = human_clip(n); A.clipT = 0; }
static int hero_t(void) { if (hero < 0) hero = human_find("vincenzo"); return hero; }
static void hero_stand(void) { /* przy klamce */
  KxSeat q; float y; car_seat_spec(C_(), 0, A.side, &q); kxb_stand(&q, 0, &A.hx, &A.hz, &y); A.hx += 0.06f; A.hz += A.side * 0.02f;
}
static void hero_draw(float x, float y, float z, float yaw) {
  Car *c = C_(); if (!c) return;
  V3 w = car_to_world(c, v3(x, 0, z)); float gy = world_ground_at(w.x, c->y + 0.3f, w.z);
  HumanPose p; memset(&p, 0, sizeof p);
  p.anim = AN_CLIP; p.clip = A.clip; p.t = A.clipT; p.clipT = A.clipT + 1e-3f; p.mirror = A.side > 0; p.st = &A.an;
  human_draw(hero_t(), w.x, fmaxf(gy, c->y) + y, w.z, c->ang + PI_F / 2 + yaw, &p, 0);
}
void akcja_draw(void) {
  if (!akcja_shown() || !C_()) return;
  if (A.st == AK_WALK && !crew_fpp()) {
    HumanPose p; memset(&p, 0, sizeof p); p.anim = A.rate > 1.8f ? AN_RUN : AN_WALK; p.st = &A.an; p.t = g_time;
    human_draw(hero_t(), A.wx, world_ground_at(A.wx, C_()->y + 0.3f, A.wz), A.wz, A.wyaw, &p, 0);
  }
  if (A.st == AK_PICK || A.st == AK_SMASH) hero_draw(A.hx, 0, A.hz, A.side < 0 ? 0 : PI_F);
}
static void driver_out(int i, int mode) { /* 0: sam wysiada z rękami w górze, 1: wyciągany przez bohatera (A.crew) */
  for (int k = 0; k < 4; k++) if (drv[k].crew < 0) {
    int ty = cabin_man(&cars[i], i), n = mode ? crew_drag(A.crew, ty, 0) : crew_start(ty, i, 0, -1, 1, 0, 1.45f, NULL);
    if (n >= 0) { drv[k].crew = n; drv[k].type = ty; drv[k].mode = mode; }
    cars[i].ai = 0; cars[i].keys = 1; cars[i].locked = 0; cars[i].eng = 1; return;
  }
}

/* ---------------------------------------------------------------- przejścia między krokami */
static void begin(int i, int st) { A.st = st; A.car = i; A.t = 0; A.sus = A.susT = 0; A.rate = law_stars() ? 1.95f : 1.35f; W.vx = W.vz = 0; memset(&A.an, 0, sizeof A.an); A.crew = -1; A.drag = 0; }
static void go_board(float x, float z, float yaw) { /* z tego miejsca łapie za klamkę */
  A.st = AK_BOARD; A.t = 0; cam_side(0); A.crew = crew_start(hero_t(), A.car, 0, A.side, 0, 1, A.rate, &A.an);
  if (A.crew < 0) { cars_take(A.car); stop(); return; }
  crew_from(A.crew, x, z, yaw);
}
static void go_walk(void) { A.st = AK_WALK; A.t = 0; A.wx = W.px; A.wz = W.pz; A.wyaw = W.yaw; cam_side(0); }
static void go_open(void) { V3 w = car_to_world(C_(), v3(A.hx, 0, A.hz)); go_board(w.x, w.z, wrap_pi(C_()->ang + (A.side < 0 ? 0 : PI_F))); } /* prosto z pozy przy zamku */
static void go_wire(void) {
  Car *c = C_(); const CabSpec *q = &CAB[c->type];
  A.st = AK_WIRE; A.t = 0; A.needle = 0; A.prog = 0; A.spark = 0;
  A.cp = v3(q->b + 0.10f, q->y + 0.27f, CAB[c->type].z + 0.02f); A.ca = v3(q->wx + 0.05f, q->wy - 0.02f, CAB[c->type].z + 0.09f);
}
static void go_out_fpp(Car *c, float x, float z) { W.gy = world_ground_at(x, c->y, z); W.px = W.ppx = x; W.pz = W.ppz = z; }
void akcja_exit(void) { /* gracz wysiada (vehicle.c sprawdził prędkość) */
  int i = drive; Car *c = &cars[i]; float x, z, y;
  int side = car_side_free(c, 0, -1) ? -1 : car_side_free(c, 0, 1) ? 1 : 0;
  if (!side) { cars_force_out(); return; }
  begin(i, AK_OUT); A.side = side; A.rate *= 0.92f; cam_side(0);
  KxSeat s; car_seat_spec(c, 0, side, &s); kxb_stand(&s, 1, &x, &z, &y);
  A.crew = crew_start(hero_t(), i, 0, side, 1, 1, A.rate, NULL);
  drive = -1; c->speed = 0; if (c->own == 1) c->eng = 0;
  V3 p = car_to_world(c, v3(x, 0, z)); go_out_fpp(c, p.x, p.z);
  W.yaw = wrap_pi(c->ang + PI_F / 2 - y); W.pitch = 0;
  audio_engine(0, 0);
}
static void pick_begin(int lid) {
  Car *c = C_();
  A.st = AK_PICK; A.t = 0; A.lid = lid;
  lock_begin(&A.lk, car_rich(c->type) || c->type == VT_POLICE ? 5 : car_sport(c->type) ? 4 : c->type == VT_TUDOR ? 2 : 3, have(2) >= 0, lid ? "Zamek bagażnika" : "Zamek w drzwiach");
  if (lid) { const HingeSpec *h = &HINGE[c->type]; A.cp = v3(-VS[c->type].L - 0.75f, 0.92f, 0.55f); A.ca = v3(h->lid[2] + 0.05f, 0.46f, 0); }
  else { clip_set("car_pick"); hero_stand(); cam_side(1); }
}

/* E przy aucie */
int auta_use(void) {
  int i = -1; V3 l;
  if (akcja_active() || W.trans) return akcja_active();
  if (g_autoplay) return cars_enter();
  int z = zone(&i, &l);
  if (z == Z_NONE) return 0;
  Car *c = &cars[i];
  int side = l.z < 0 ? -1 : 1;
  if (c->ai || c->slump[0] > 0) { /* z kierowcą w środku: otwórz drzwi i wyciągnij go */
    if (fabsf(c->speed) > 1.5f) { ui_toast("Za szybko jedzie"); return 1; }
    if (c->type == VT_POLICE && c->ai) return cars_enter();
    begin(i, AK_WALK); A.side = -1; A.drag = 1; go_walk();
    c->aimT = 9; c->stuckT = 0;
    return 1;
  }
  if (z == Z_HOOD) {
    begin(i, AK_HOOD); auto_open(c, DR_HOOD, 1); sfx_play(SFX_CARDOOR); A.ring = 0; A.zone = 0.3f + rnd01() * 0.5f; A.zw = 0.13f; A.msgT = 0; A.combo = 0;
    const HingeSpec *h = &HINGE[c->type]; float s = (float)side;
    A.cp = v3((h->hood[0] + h->hood[2]) / 2 + 0.26f, h->hood[1] + 0.50f, s * 0.66f); A.ca = v3((h->hood[0] + h->hood[2]) / 2 + 0.04f, h->hood[1] - 0.18f, s * 0.06f);
    return 1;
  }
  if (z == Z_TRUNK) {
    begin(i, AK_TRUNK);
    if (!c->own && !c->trInit && !c->keys) { pick_begin(1); return 1; }
    A.lid = 0; return 1;
  }
  begin(i, c->locked && !c->own ? AK_PICK : AK_WALK); A.side = side;
  if (A.st == AK_PICK) { sfx_play(SFX_LOCK); pick_begin(0); } else go_walk();
  return 1;
}
const char *auta_prompt(void) {
  int i = -1; V3 l;
  static char b[128];
  if (akcja_active()) return NULL;
  int z = zone(&i, &l);
  if (z == Z_NONE) return NULL;
  Car *c = &cars[i];
  if (c->ai || c->slump[0] > 0) { if (fabsf(c->speed) > 1.5f) return NULL; return c->type == VT_POLICE && c->ai ? "Wskocz do radiowozu" : "Wyciągnij kierowcę"; }
  if (z == Z_HOOD) return "Podnieś maskę";
  if (z == Z_TRUNK) return c->own || c->trInit || c->keys ? "Otwórz bagażnik" : "Bagażnik  \xe2\x80\x94  zamknięty na klucz";
  if (c->own) { snprintf(b, sizeof b, "Wsiądź  \xe2\x80\x94  %s", VS[c->type].name); return b; }
  return c->locked ? "Kradnij  \xe2\x80\x94  drzwi zamknięte" : "Kradnij  \xe2\x80\x94  drzwi otwarte";
}

/* ---------------------------------------------------------------- podejrzenia: świadkowie w czasie włamania */
static void suspicion(float dt, float noise) {
  Car *c = C_();
  if (!c || c->own || A.sus >= 1) return;
  A.susT -= dt; A.sus = fminf(1, A.sus + noise);
  static int seen;
  if (A.susT <= 0) { A.susT = 0.4f; seen = streetlife_witness(c->x, c->z, g_nightK > 0.5f ? 6.5f : 9.5f); }
  A.sus = CLAMP(A.sus + (seen ? dt * 0.085f : -dt * 0.05f), 0, 1);
  if (A.sus >= 1) { ui_toast("Złodziej! Ktoś wzywa policję!"); law_crime(CR_THEFT, c->x, c->z); streetlife_scare(c->x, c->z, 5); }
}

/* ---------------------------------------------------------------- napad na kierowcę */
int holdup_chance(int i) {
  Car *c = &cars[i];
  int k = 54 + (H.weapon == WPN_SHOTGUN ? 12 : H.weapon == WPN_TOMMY ? 18 : 0) + CLAMP(tycoon_fame() / 6, 0, 18);
  float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
  k += c->type == VT_TAXI ? 10 : car_rich(c->type) ? -14 : car_sport(c->type) ? -10 : car_work(c->type) ? -4 : c->type == VT_TUDOR ? 6 : 0;
  k -= (int)(fmaxf(0, d - 3.0f) * 5) + (int)(fabsf(c->speed) * 9);
  if (c->flat) k += 25;
  if (c->stuckT > 10) k += 8;
  V3 l = car_to_local(c, v3(W.px, W.gy, W.pz)); if (l.x > 0.6f && fabsf(l.z) < 0.9f) k += 7; /* stoi przed maską */
  k += c->rolled * 14; /* strzał ostrzegawczy */
  return CLAMP(k, 6, 94);
}
static int driver_aimed(void) {
  if (drive >= 0 || combat_aim() < 0.55f || S.maps[W.map].interior) return -1;
  float best = 0.09f; int b = -1, fx = 0; (void)fx;
  float dx = sinf(W.yaw) * cosf(W.pitch), dy = sinf(W.pitch), dz = cosf(W.yaw) * cosf(W.pitch);
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || !c->ai || c->type == VT_POLICE || c->mis || c->panicT > 0 || fabsf(c->x - W.px) > 9 || fabsf(c->z - W.pz) > 9) continue;
    V3 p = car_to_world(c, v3(CAB[c->type].b + 0.10f, CAB[c->type].y + 0.22f, CAB[c->type].z)); float x = p.x - W.px, y = p.y - W.gy - 0.78f, z = p.z - W.pz, d = sqrtf(x * x + y * y + z * z);
    float cs = (x * dx + y * dy + z * dz) / fmaxf(d, 0.01f), an = acosf(CLAMP(cs, -1, 1)) - 0.34f / fmaxf(d, 0.5f);
    if (d < 8.5f && an < best && world_los(W.px, W.pz, c->x, c->z)) { best = an; b = i; }
  }
  return b;
}
static void holdup_update(float dt) {
  int i = world_enemies_alive() || A.st ? -1 : driver_aimed();
  if (i != hold.car) { hold.car = i; hold.t = 0; if (i >= 0) sfx_play(SFX_TICK); }
  if (i < 0) return;
  Car *c = &cars[i];
  c->chance = holdup_chance(i); c->aimT = 0.6f; /* przymiera ze strachu: ai_drive hamuje */
  hold.t += dt;
  if (hold.t < 0.95f) return;
  hold.car = -1; hold.t = 0;
  if (rand() % 100 < c->chance) { driver_out(i, 0); sfx_play(SFX_OK); ui_toast("Kierowca się poddaje. Wóz jest twój"); }
  else { c->panicT = 8 + rnd01() * 5; c->aimT = 0; c->rolled = 0; sfx_play(SFX_HORN); ui_toast("Dał gazu! Ucieka!"); law_crime(CR_CARJACK, c->x, c->z); }
}
void cars_scare(float x, float z) { /* strzał w pobliżu: kierowcy w panice */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || !c->ai || c->cop || c->mis || i == drive || fabsf(c->x - x) > 11 || fabsf(c->z - z) > 11) continue;
    if (i == hold.car) { if (c->rolled < 2) c->rolled++; hold.t = fmaxf(hold.t, 0.5f); }
    else if (c->panicT <= 0 && rand() % 100 < 60 && c->type != VT_POLICE) c->panicT = 5 + rnd01() * 5;
  }
}

/* ---------------------------------------------------------------- bagażnik */
static const int TITEMS[4] = {WPN_PISTOL, WPN_SHOTGUN, WPN_TOMMY, 0};
typedef struct { int kind, id, n; } Row; /* kind: 0 gotówka, 1 broń, 2 przedmiot */
static int tr_count(const CarTrunk *t, int it) { for (int k = 0; k < TRUNK_N; k++) if (t->it[k].n > 0 && t->it[k].id == it) return k; return -1; }
static int rows(int side, const CarTrunk *t, Row *r) {
  int n = 0;
  if (side ? t->cash > 0 : H.gold > 0) r[n++] = (Row){0, 0, side ? t->cash : H.gold};
  for (int k = 0; k < 3; k++) if (side ? t->wpn[TITEMS[k]] : H.hasWpn[TITEMS[k]]) r[n++] = (Row){1, TITEMS[k], side ? t->ammo[TITEMS[k]] : H.ammo[TITEMS[k]] + H.clip[TITEMS[k]]};
  if (side) { for (int k = 0; k < TRUNK_N; k++) if (t->it[k].n > 0) r[n++] = (Row){2, t->it[k].id, t->it[k].n}; }
  else for (int i = 0; i < S.nitems && n < 40; i++) if (H.inv[i] > 0 && (S.items[i].type != IT_KEY || !strcmp(S.items[i].id, "narzedzia") || !strcmp(S.items[i].id, "kanister") || !strncmp(S.items[i].id, "lup_", 4))) r[n++] = (Row){2, i, H.inv[i]};
  return n;
}
static void loot(Car *c) { /* co cudzy kierowca wozi w kufrze */
  if (c->trInit) return;
  c->trInit = 1; if (c->own == 1) return;
  static const char *const T[] = {"whisky", "chleb", "bandaz", "cygaro", "gin", "naboje_p", "apteczka", "kanister", "narzedzia", "piwo", "naboje_s", "kawa"};
  int n = rand() % 100 < 30 ? 0 : 1 + rand() % 2, k = 0;
  if (c->type == VT_POLICE) { c->tr.wpn[WPN_SHOTGUN] = 1; c->tr.ammo[WPN_SHOTGUN] = 12; n = 1; }
  else if (rand() % 100 < (car_rich(c->type) ? 60 : 18)) c->tr.cash = (car_rich(c->type) ? 80 : 10) + rand() % (car_rich(c->type) ? 220 : 45);
  if (c->type == VT_HEARSE && rand() % 100 < 45) { int w = rand() % 3 ? WPN_SHOTGUN : WPN_TOMMY; c->tr.wpn[w] = 1; c->tr.ammo[w] = w == WPN_TOMMY ? 50 : 16; } /* w trumnie nie zawsze leży nieboszczyk */
  if (c->type == VT_AMBUL) { int a = item_find("apteczka"), b = item_find("bandaz"); if (a >= 0) { c->tr.it[k].id = (short)a; c->tr.it[k++].n = 2; } if (b >= 0) { c->tr.it[k].id = (short)b; c->tr.it[k++].n = 4; } n = k; }
  if (car_work(c->type)) n++;
  for (; k < n; k++) { int it = item_find(T[rand() % 12]); if (it >= 0 && tr_count(&c->tr, it) < 0) { c->tr.it[k].id = (short)it; c->tr.it[k].n = (short)(1 + rand() % 2); } }
}
static void move_row(CarTrunk *t, int side, Row r, int all) {
  if (r.kind == 0) { int d = all || r.n < 50 ? r.n : 50; if (side) { t->cash -= d; H.gold += d; } else { H.gold -= d; t->cash += d; } sfx_play(SFX_CHEST); return; }
  if (r.kind == 1) {
    int w = r.id;
    if (side) { t->wpn[w] = 0; H.hasWpn[w] = 1; H.ammo[w] += t->ammo[w]; t->ammo[w] = 0; combat_top_up(w); }
    else { if (t->wpn[w]) { sfx_play(SFX_CANCEL); return; } t->wpn[w] = 1; t->ammo[w] = (short)(H.ammo[w] + H.clip[w]); H.ammo[w] = H.clip[w] = 0; H.hasWpn[w] = 0; if (H.weapon == w) H.weapon = WPN_FISTS; }
    sfx_play(SFX_RELOAD); return;
  }
  int k = tr_count(t, r.id), d = all ? r.n : 1;
  if (side) { t->it[k].n -= d; H.inv[r.id] += d; }
  else {
    if (k < 0) for (k = 0; k < TRUNK_N && t->it[k].n > 0; k++) {}
    if (k >= TRUNK_N) { ui_toast("Nie zmieści się nic więcej"); sfx_play(SFX_CANCEL); return; }
    t->it[k].id = (short)r.id; t->it[k].n += d; H.inv[r.id] -= d;
  }
  sfx_play(SFX_OK);
}
static void trunk_cam(Car *c) {
  const HingeSpec *h = &HINGE[c->type]; float L = VS[c->type].L;
  if (c->type == VT_BOXTRUCK) { A.cp = v3(-L - 1.10f, 1.28f, 0.10f); A.ca = v3(-L + 0.45f, 0.78f, -0.10f); }
  else if (car_heavy(c->type)) { A.cp = v3(-L - 0.95f, 1.45f, 0.25f); A.ca = v3(-L + 0.50f, 0.62f, -0.12f); }
  else if (car_vanlike(c->type)) { A.cp = v3(-L - 0.95f, 0.98f, 0.10f); A.ca = v3(-L + 0.35f, 0.42f, -0.10f); }
  else if (c->type == VT_PICKUP) { A.cp = v3(-L - 0.80f, 1.22f, 0.25f); A.ca = v3(-L + 0.45f, 0.40f, -0.12f); }
  else { float w = fabsf(h->lid[0] - h->lid[2]); A.cp = v3(h->lid[2] - 0.46f, h->lid[1] + 0.66f, 0.30f); A.ca = v3(h->lid[0] - w * 0.40f, h->lid[1] - 0.16f, 0.20f); }
}
#define TX 660
#define TY0 150
#define TW 270
#define TROW 46
#define TVIS 9
static int box_update(CarTrunk *tr) { /* dwie kolumny: przy tobie i w schowku; 1 = coś przełożono, -1 = zamknięto; strona w A.col */
  Row r[2][48]; int n[2];
  for (int k = 0; k < 2; k++) n[k] = rows(k, tr, r[k]);
  if (in.pressed[BTN_B] || in.pressed[BTN_TAB]) return -1;
  if (in.rep[BTN_LEFT] || in.rep[BTN_SL]) { A.col = 0; sfx_play(SFX_TICK); }
  if (in.rep[BTN_RIGHT] || in.rep[BTN_SR]) { A.col = 1; sfx_play(SFX_TICK); }
  if (in.rep[BTN_UP]) { A.cur--; sfx_play(SFX_TICK); }
  if (in.rep[BTN_DOWN]) { A.cur++; sfx_play(SFX_TICK); }
  int go = in.pressed[BTN_A], all = in.held[BTN_RUN];
  for (int k = 0; k < 2; k++) for (int q = 0; q < TVIS; q++) {
    float x = TX + k * (TW + 14), y = TY0 + 52 + q * TROW;
    if (in.mx >= x && in.mx < x + TW && in.my >= y && in.my < y + TROW - 4 && A.top[k] + q < n[k]) { if (in.mdx || in.mdy || in.click) { A.col = k; A.cur = A.top[k] + q; } if (in.click) go = 1; }
  }
  if (in.wheel) { A.top[A.col] = CLAMP(A.top[A.col] - in.wheel, 0, n[A.col] > TVIS ? n[A.col] - TVIS : 0); }
  if (!n[A.col] && n[!A.col] && !in.held[BTN_LEFT]) A.col = !A.col;
  A.cur = n[A.col] ? (A.cur + n[A.col]) % n[A.col] : 0;
  if (A.cur < A.top[A.col]) A.top[A.col] = A.cur; if (A.cur >= A.top[A.col] + TVIS) A.top[A.col] = A.cur - TVIS + 1;
  if (go && n[A.col] && A.t > 0.25f) {
    move_row(tr, A.col, r[A.col][A.cur], all);
    return 1;
  }
  return 0;
}
static void trunk_update(Car *c) {
  if (A.lid == 0) { A.lid = 1; A.t = 0; loot(c); auto_open(c, DR_TRUNK, 1); sfx_play(SFX_CARDOOR); trunk_cam(c); A.col = 1; A.cur = 0; A.top[0] = A.top[1] = 0; }
  int r = box_update(&c->tr);
  if (r < 0) { auto_open(c, DR_TRUNK, 0); sfx_play(SFX_CARDOOR2); stop(); return; }
  if (r && !c->own && A.col) law_crime(CR_THEFT, c->x, c->z);
}
/* skrytka w mieszkaniu: ten sam schowek bez auta */
void stash_open(CarTrunk *t, const char *title) { stop(); A.st = AK_STASH; A.box = t; A.boxName = title; A.car = -1; A.t = 0; A.col = 1; A.cur = 0; A.top[0] = A.top[1] = 0; sfx_play(SFX_CHEST); }

/* ---------------------------------------------------------------- silnik: naprawa w rytmie klucza */
static int fix_max(void) { return have(0) >= 0 ? 92 : 58; }
static void hood_update(Car *c, float dt) {
  if (in.pressed[BTN_B]) { auto_open(c, DR_HOOD, 0); sfx_play(SFX_CARDOOR2); stop(); return; }
  if (A.msgT > 0) A.msgT -= dt;
  int can = c->hp < fix_max() - 0.5f && !c->fireT;
  if (in.pressed[BTN_RELOAD] && have(1) >= 0 && c->fuel < 95) { H.inv[have(1)]--; c->fuel = fminf(100, c->fuel + 45); A.msg = "Paliwo dolane"; A.msgT = 1.6f; sfx_play(SFX_HEAL); }
  if (!can) return;
  A.ring += dt * (0.55f + 0.05f * A.combo); if (A.ring >= 1) { A.ring -= 1; A.combo = 0; }
  if (in.pressed[BTN_A] || in.pressed[BTN_FIRE]) {
    float d = fabsf(A.ring - A.zone);
    if (d < A.zw * 0.5f) {
      int perf = d < A.zw * 0.16f; float add = perf ? 15 : 9;
      c->hp = fminf((float)fix_max(), c->hp + add); A.combo++; A.msg = perf ? "Idealnie dokręcone" : "Dobrze"; A.msgT = 0.9f; sfx_play(perf ? SFX_LOCKOK : SFX_LOCK);
      A.zone = fmodf(A.zone + 0.33f + rnd01() * 0.4f, 1.0f); A.zone = CLAMP(A.zone, 0.09f, 0.91f); A.zw = fmaxf(0.075f, 0.13f - 0.008f * A.combo);
      if (c->hp >= fix_max() - 0.5f) { A.msg = have(0) >= 0 ? "Silnik jak nowy" : "Więcej bez narzędzi się nie da"; A.msgT = 3; if (c->own && c->loose & 1u << DR_HOOD) c->loose &= ~(1u << DR_HOOD); }
    } else { c->hp = fmaxf(c->hp > 0 ? 1 : 0, c->hp - 3); A.combo = 0; A.msg = "Klucz się omsknął"; A.msgT = 0.9f; sfx_play(SFX_TICK); sfx_play(SFX_HIT); gfx_shake(2); }
  }
}

/* ---------------------------------------------------------------- krok logiki */
static void enter_done(Car *c) {
  int i = A.car, foreign = c->own == 0;
  cars_take(i);
  if (A.crew >= 0) { crew_free(A.crew); A.crew = -1; }
  if (!c->keys && foreign) { go_wire(); return; }
  c->keys = 1; A.st = AK_BACK; A.t = 0;
}
void akcja_update(void) {
  const float dt = 1.0f / 60;
  for (int k = 0; k < 4; k++) if (drv[k].crew >= 0) {
    int n = drv[k].crew; float x, z, y;
    if (!crew_where(n, &x, &z, &y)) { drv[k].crew = -1; continue; }
    if (!(drv[k].mode ? crew_time(n) > 1.30f : crew_done(n))) continue;
    HumanAnim *an = streetlife_surrender(x, z, y, drv[k].type, drv[k].mode > 0);
    if (!an) streetlife_flee(x, z, y); else if (drv[k].mode) crew_fall(n, an, 1.9f); else if (crew_anim(n)) *an = *crew_anim(n);
    if (drv[k].mode == 2 && an) streetlife_dead(an); /* zastrzelony kierowca już nie wstanie */
    crew_free(n); drv[k].crew = -1;
  }
  for (int i = 0; i < ncars; i++) { if (cars[i].aimT > 0) cars[i].aimT -= dt; if (cars[i].panicT > 0) cars[i].panicT -= dt; }
  if (!g_autoplay) holdup_update(dt);
  if (!A.st) return;
  if (A.st == AK_STASH) { A.t += dt; if (W.trans || script_blocking() || g_autoplay || box_update(A.box) < 0) { sfx_play(SFX_DOOR); stop(); } return; }
  Car *c = C_();
  if (!c || c->burnt || W.trans || script_blocking() || g_autoplay) { if (c) { auto_open(c, DR_L, 0); auto_open(c, DR_R, 0); } stop(); return; }
  A.t += dt; A.clipT += dt * A.rate;
  float dur = A.clip >= 0 ? human_clip_dur(A.clip) : 1;
  switch (A.st) {
    case AK_WALK: { /* kilka kroków do drzwi */
      KxSeat q; float tx, tz, ty; car_seat_spec(c, 0, A.side, &q); kxb_stand(&q, 0, &tx, &tz, &ty); float v = A.rate > 1.8f || A.drag ? 2.7f : 1.55f;
      if (walk_step(c, &A.wx, &A.wz, &A.wyaw, tx, tz, v, dt) || A.t > 3) {
        go_board(A.wx, A.wz, A.wyaw);
        if (A.drag) { A.drag = 0; if (c->ai) { law_crime(CR_CARJACK, c->x, c->z); driver_out(A.car, 1); } else if (c->slump[0] > 0) { driver_out(A.car, 2); c->slump[0] = c->hurt[0] = 0; } }
      }
      break;
    }
    case AK_BOARD:
      if (c->aimT > 0) c->aimT = 0.5f;
      if (!c->own && crew_time(A.crew) < 1) suspicion(dt, 0);
      if (crew_done(A.crew)) enter_done(c);
      break;
    case AK_OUT:
      if (crew_done(A.crew)) { A.st = AK_BACK; A.t = 0; }
      break;
    case AK_BACK: if (A.k < 0.32f || A.t > 0.6f || A.crew < 0) stop(); break; /* wysiadł: stoi, dopóki kamera nie wróci do jego oczu */
    case AK_SMASH:
      if (A.clipT > 0.52f && !A.next) { A.next = 1; cars_glass(A.car, A.side < 0 ? 1 : 2); gfx_shake(3); streetlife_scare(c->x, c->z, 3); if (streetlife_witness(c->x, c->z, 16)) { A.sus = fminf(1, A.sus + 0.55f); if (A.sus >= 1) law_crime(CR_THEFT, c->x, c->z); } }
      if (A.clipT >= dur * 0.95f) { c->locked = 0; go_open(); }
      break;
    case AK_PICK: {
      if (A.clip >= 0 && A.clipT > dur) A.clipT -= dur;
      if (A.lk.okT <= 0) { suspicion(dt, 0); if (!A.lid && in.pressed[BTN_RELOAD]) { A.st = AK_SMASH; A.t = 0; A.next = 0; clip_set("car_smash"); break; } }
      switch (lock_step(&A.lk, dt)) {
        case LOCK_OPEN: if (A.lid) { A.st = AK_TRUNK; A.lid = 0; A.t = 0; } else { c->locked = 0; go_open(); } break;
        case LOCK_QUIT: stop(); break;
        case LOCK_SLIP: suspicion(0, 0.07f); break;
      }
      break;
    }
    case AK_WIRE: {
      A.band = 0.58f + 0.20f * sinf(A.t * 1.1f + A.ph0) + 0.05f * sinf(A.t * 2.7f);
      A.needle = fmaxf(0, A.needle - dt * (0.20f + 0.42f * A.needle)); if (A.spark > 0) A.spark -= dt * 3;
      suspicion(dt, 0);
      if (in.pressed[BTN_A] || in.pressed[BTN_FIRE] || in.pressed[BTN_UP] || in.pressed[BTN_JUMP]) { A.needle = fminf(1.05f, A.needle + 0.135f); A.spark = 1; static float last; if (g_time - last > 0.55f || g_time < last) { sfx_play(SFX_LOCK); last = g_time; } }
      int in_ = fabsf(A.needle - A.band) < 0.125f;
      A.prog = CLAMP(A.prog + (in_ ? dt / 1.5f : -dt * 0.10f), 0, 1);
      if (in.pressed[BTN_B]) { stop(); A.k = 0; akcja_exit(); break; }
      if (A.prog >= 1) { c->keys = 1; ui_toast("Silnik chodzi. Zjeżdżaj stąd"); A.st = AK_BACK; A.t = 0; }
      break;
    }
    case AK_HOOD: hood_update(c, dt); break;
    case AK_TRUNK: trunk_update(c); break;
  }
}

/* ---------------------------------------------------------------- obraz 2D */
static void sus_bar(float cx, float y) {
  if (A.sus < 0.03f) return;
  kxu_caps_c(FONT_BOLD, 12, cx, y, A.sus > 0.65f ? "Zaraz ktoś zawoła policję" : "Ktoś się przygląda", 0.12f, kxu_mix(UI_GREY, UI_RED, A.sus));
  kxu_meter(cx - 110, y + 20, 220, 5, A.sus, 0, kxu_mix(UI_GOLD, UI_RED, A.sus));
}
static void pick_hud(void) { sus_bar(UI_W / 2, UI_H - 336); lock_hud(&A.lk, A.lid ? "E|zablokuj zapadkę|Esc|odejdź" : "E|zablokuj zapadkę|R|wybij szybę|Esc|odejdź"); }
static void wire_hud(void) {
  float cx = UI_W / 2, cy = UI_H - 178, R = 104, a0 = -1.9f, sw = 3.8f, e = kxu_out(A.t / 0.3f); int ok = fabsf(A.needle - A.band) < 0.125f;
  d2_shadow(cx - R, cy - R, R * 2, R * 2, R, 22, kxu_a(0xC0000000, e));
  d2_circle(cx, cy, R, kxu_a(0xF0160F0B, e)); d2_arc(cx, cy, R, 3, 0, 7, kxu_a(UI_GOLD, e));
  d2_arc(cx, cy, R - 16, 9, a0, sw, kxu_a(0x603A2E22, e));
  d2_arc(cx, cy, R - 16, 9, a0 + sw * (A.band - 0.125f), sw * 0.25f, kxu_a(ok ? 0xFFB9CF6C : 0xFF7C8A48, e));
  d2_arc(cx, cy, R - 30, 4, a0, sw * A.prog, kxu_a(0xFFFFD98A, e));
  for (int i = 0; i <= 10; i++) { float a = a0 + sw * i / 10; d2_line(cx + sinf(a) * (R - 24), cy - cosf(a) * (R - 24), cx + sinf(a) * (R - 32), cy - cosf(a) * (R - 32), 1.4f, kxu_a(UI_CREAM, e * 0.7f)); }
  float an = a0 + sw * A.needle; d2_line(cx - sinf(an) * 14, cy + cosf(an) * 14, cx + sinf(an) * (R - 20), cy - cosf(an) * (R - 20), 3.4f, kxu_a(0xFFE04A32, e)); d2_circle(cx, cy, 9, kxu_a(UI_GOLD, e));
  /* dwa przewody i iskra między nimi */
  float gap = 9 - 7 * CLAMP(A.spark, 0, 1), wy = cy + 52;
  for (int s = -1; s <= 1; s += 2) { u32 col = s < 0 ? 0xFFB02A20 : 0xFF3A4A8A; float px = cx + s * 78, py = wy + 26; for (int k = 1; k <= 8; k++) { float t = k / 8.0f, qx = cx + s * (78 - (78 - gap - 10) * t), qy = wy + 26 * (1 - t) * (1 - t); d2_line(px, py, qx, qy, 6, kxu_a(col, e)); px = qx; py = qy; } d2_line(px, py, cx + s * gap, wy, 3, kxu_a(0xFFE8A860, e)); }
  if (A.spark > 0) for (int k = 0; k < 7; k++) { float a = rnd01() * 6.28f, l = 6 + rnd01() * 18 * A.spark; d2_line(cx, wy, cx + cosf(a) * l, wy + sinf(a) * l, 1.6f, kxu_a(0xFFFFF0B8, A.spark)); }
  kxu_caps_c(FONT_BOLD, 14, cx, cy - R - 34, "Odpalanie na krótko", 0.16f, kxu_a(UI_CREAM, e));
  sus_bar(cx, cy - R - 82);
  kxu_hints_c(cx, UI_H - 46, 17, "E|zwieraj przewody i trzymaj wskazówkę w zielonym|Esc|wysiądź", e);
}
static void hood_hud(const Car *c) {
  float e = kxu_out(A.t / 0.35f), x = UI_W - 400 + 40 * (1 - e), y = 170, w = 350; char b[96];
  kxu_panel(x, y, w, 286, e);
  kxu_caps(FONT_BOLD, 15, x + 24, y + 20, "Silnik", 0.16f, kxu_a(UI_GOLD, e));
  d2_text_r(FONT_COND, 22, x + w - 24, y + 16, VS[c->type].name, kxu_a(UI_GREY, e));
  static const char *const N[4] = {"Chłodnica", "Zapłon", "Gaźnik", "Rozrząd"}; unsigned h = (unsigned)(c->type * 31 + c->col * 7 + 3);
  for (int k = 0; k < 4; k++) {
    float v = CLAMP((c->hp + ((int)(h * (k * 13 + 7) % 34) - 17) * (1 - c->hp / 100)) / 100, 0.02f, 1), yy = y + 60 + k * 32;
    d2_text(FONT_SANS, 17, x + 24, yy - 4, N[k], kxu_a(UI_CREAM, e)); kxu_meter(x + 140, yy + 4, w - 164, 7, kxu_to(kxu_id("silnik", k), v, v, 6), 12, kxu_a(v < 0.35f ? UI_RED : v < 0.65f ? UI_GOLD : 0xFFB9CF8C, e));
  }
  kxu_rule(x + 24, y + 192, w - 48, e * 0.6f);
  snprintf(b, sizeof b, "Sprawność %d%%", (int)(c->hp + 0.5f)); d2_text(FONT_BOLD, 20, x + 24, y + 204, b, kxu_a(c->hp < 35 ? UI_RED : UI_CREAM, e));
  snprintf(b, sizeof b, "Paliwo %d%%", (int)(c->fuel + 0.5f)); d2_text_r(FONT_BOLD, 20, x + w - 24, y + 204, b, kxu_a(c->fuel < 12 ? UI_RED : UI_CREAM, e));
  d2_text(FONT_SANS, 15, x + 24, y + 240, have(0) >= 0 ? "Ze skrzynką narzędziową: do 92%" : "Bez narzędzi: najwyżej do 58%", kxu_a(UI_GREY, e));
  int can = c->hp < fix_max() - 0.5f;
  if (can) { /* tarcza klucza */
    float cx = UI_W * 0.34f, cy = UI_H - 170, R = 74, z0 = (A.zone - A.zw / 2) * 6.2832f;
    d2_shadow(cx - R, cy - R, R * 2, R * 2, R, 18, kxu_a(0xB0000000, e)); d2_circle(cx, cy, R, kxu_a(0xE0160F0B, e)); d2_arc(cx, cy, R, 2.5f, 0, 7, kxu_a(UI_GOLD, e)); d2_arc(cx, cy, R - 13, 11, 0, 7, kxu_a(0x503A2E22, e));
    d2_arc(cx, cy, R - 13, 11, z0, A.zw * 6.2832f, kxu_a(0xFFE2A94C, e)); d2_arc(cx, cy, R - 13, 11, (A.zone - A.zw * 0.16f) * 6.2832f, A.zw * 0.32f * 6.2832f, kxu_a(0xFFFFF0C0, e));
    float an = A.ring * 6.2832f; d2_line(cx, cy, cx + sinf(an) * (R - 6), cy - cosf(an) * (R - 6), 5, kxu_a(0xFFC8CED4, e)); d2_circle(cx, cy, 13, kxu_a(0xFFC8CED4, e)); d2_circle(cx, cy, 6, kxu_a(0xFF160F0B, e));
    if (A.combo > 1) { snprintf(b, sizeof b, "\xc3\x97%d", A.combo); d2_text_c(FONT_COND, 22, cx, cy + 22, b, kxu_a(UI_GOLD, e)); }
  }
  if (A.msgT > 0) d2_text_c(FONT_BOLD, 21, can ? UI_W * 0.34f : UI_W / 2, UI_H - 286, A.msg, kxu_a(UI_CREAM, fminf(1, A.msgT * 3)));
  char hs[160]; snprintf(hs, sizeof hs, "%s%sEsc|zamknij maskę", can ? "E|dokręć w złotym polu|" : "", have(1) >= 0 && c->fuel < 95 ? "R|dolej z kanistra|" : "");
  kxu_hints_c(UI_W / 2, UI_H - 46, 17, hs, e);
}
static void trunk_hud(const CarTrunk *tr, const char *title) {
  float e = kxu_out((A.t - 0.15f) / 0.35f); char b[64];
  for (int s = 0; s < 2; s++) {
    Row r[48]; int n = rows(s, tr, r); float x = TX + s * (TW + 14) + 30 * (1 - e), y = TY0, h = 66 + TVIS * TROW;
    kxu_panel(x, y, TW, h, e);
    kxu_caps(FONT_BOLD, 15, x + 18, y + 18, s ? title : "Przy tobie", 0.14f, kxu_a(A.col == s ? UI_GOLD : UI_GREY, e));
    if (s) { int u = 0; for (int k = 0; k < TRUNK_N; k++) u += tr->it[k].n > 0; snprintf(b, sizeof b, "%d / %d", u, TRUNK_N); d2_text_r(FONT_COND, 17, x + TW - 18, y + 15, b, kxu_a(UI_GREY, e)); }
    if (!n) d2_text_c(FONT_SANS, 17, x + TW / 2, y + 180, s ? "Pusto" : "Nic nie masz", kxu_a(UI_DIM, e));
    for (int q = 0; q < TVIS && A.top[s] + q < n; q++) {
      int k = A.top[s] + q, sel = A.col == s && A.cur == k; float yy = y + 52 + q * TROW;
      if (sel) kxu_select(x + 8, yy, TW - 16, TROW - 4, e);
      if (r[k].kind == 0) d2_text_c(FONT_BOLD, 26, x + 36, yy + 4, "$", kxu_a(0xFFB9CF8C, e)); else if (r[k].kind == 1) icon_draw_weapon(r[k].id, x + 37, yy + 21, 44, e, 0xFFF0E7D4); else icon_draw_item(r[k].id, x + 36, yy + 20, 38, e);
      const char *nm = r[k].kind == 0 ? "Gotówka" : r[k].kind == 1 ? WPN_NAMES[r[k].id] : S.items[r[k].id].name;
      if (r[k].kind == 0) snprintf(b, sizeof b, "$%d", r[k].n); else if (r[k].kind == 1) snprintf(b, sizeof b, "%d szt.", r[k].n); else snprintf(b, sizeof b, "\xc3\x97%d", r[k].n);
      if (r[k].kind < 2 || r[k].n > 1) d2_text_r(FONT_COND, 17, x + TW - 18, yy + 10, b, kxu_a(UI_GREY, e)); else b[0] = 0;
      { float av = TW - 66 - 24 - (b[0] ? d2_text_w(FONT_COND, 17, b) : 0), tw = d2_text_w(FONT_SANS, 17, nm), fs = tw > av ? 17 * av / tw : 17; d2_text(FONT_SANS, fs, x + 66, yy + 9 + (17 - fs) * 0.6f, nm, kxu_a(sel ? 0xFFFFE6A8 : UI_CREAM, e)); }
    }
  }
  kxu_hints_c(UI_W / 2, UI_H - 46, 17, "A||D|strona|W||S|wybór|E|przełóż|Shift+E|wszystko|Esc|zamknij", e);
}
void akcja_hud(void) {
  Car *c = C_();
  if (hold.car >= 0 && !A.st) { /* szansa, że kierowca się podda */
    float cx = UI_W / 2, cy = UI_H / 2, a = kxu_to(kxu_id("napad", 0), 1, 0, 12); int k = cars[hold.car].chance; char b[32]; u32 col = k >= 60 ? 0xFFB9CF6C : k >= 35 ? 0xFFE2A94C : UI_RED;
    d2_arc(cx, cy, 34, 5, 0, 7, kxu_a(0x70140E0B, a)); d2_arc(cx, cy, 34, 5, 0, 6.2832f * hold.t / 0.95f, kxu_a(col, a));
    kxu_soft(cx + 40, cy - 30, 190, 60, a); kxu_caps(FONT_BOLD, 12, cx + 54, cy - 24, "Podda się", 0.12f, kxu_a(UI_CREAM, a));
    snprintf(b, sizeof b, "%d%%", k); d2_text_sh(FONT_COND, 30, cx + 54, cy - 10, b, kxu_a(col, a));
  }
  if (A.st == AK_STASH) { trunk_hud(A.box, A.boxName); return; }
  if (!c) return;
  if (A.st == AK_PICK) pick_hud(); else if (A.st == AK_WIRE) wire_hud(); else if (A.st == AK_HOOD) hood_hud(c); else if (A.st == AK_TRUNK && A.lid) trunk_hud(&c->tr, "Bagażnik");
}
/* rzeczy leżące w otwartym bagażniku */
void akcja_trunk_draw(void) {
  if (A.st != AK_TRUNK || r_shadow_active()) return;
  Car *c = C_(); if (!c) return;
  static GMesh bag, wg[WPN_COUNT]; static int built;
  if (!built) {
    built = 1; MB b; mb_init(&b);
    mb_paint(0xFF6A4A2A, L_LEATHER); mb_rbox(&b, v3(-0.10f, 0, -0.055f), v3(0.10f, 0.075f, 0.055f), 0.028f); mb_paint(0xFF4A3018, L_LEATHER); mb_arch_z(&b, v3(0, 0.075f, 0), 0.035f, 0.006f, 0.008f, 0, PI_F, 10); mb_paint(0xFFC9A050, L_BRASS); mb_box(&b, v3(-0.075f, 0.072f, -0.006f), v3(0.075f, 0.080f, 0.006f));
    bag = gm_upload(&b);
    for (int w = 1; w < WPN_COUNT; w++) { mb_reset(&b); weapon_model(w, &b); wg[w] = gm_upload(&b); }
    mb_free(&b);
  }
  KxVehicle *v = kxv(c->veh); if (!v) return;
  const HingeSpec *h = &HINGE[c->type]; M4 body = m4_mul(kxp_matrix(v->body), m4_translate(0, -rideH[c->type], 0));
  float fl = c->type == VT_BOXTRUCK ? 0.620f : c->type == VT_TANKER ? 0.502f : car_heavy(c->type) ? 0.612f : c->type == VT_VAN ? 0.245f : car_vanlike(c->type) ? 0.260f : c->type == VT_PICKUP ? 0.405f : 0.268f, mx = car_work(c->type) || car_vanlike(c->type) ? -VS[c->type].L + 0.30f : (h->lid[0] + h->lid[2]) / 2, hw = fminf(h->lid[3] * 0.75f, 0.26f);
  if (c->tr.cash > 0) { M4 m = m4_mul(body, m4_mul(m4_translate(mx, fl, -hw * 0.6f), m4_roty(PI_F / 2 + 0.2f))); r_draw(&bag, &m, 0); }
  for (int w = 1, n = 0; w < WPN_COUNT; w++) if (c->tr.wpn[w]) { const GMesh *g = &wg[w]; float cz = (g->bmin[2] + g->bmax[2]) / 2; M4 m = m4_mul(body, m4_mul(m4_translate(mx + 0.045f - 0.05f * n, fl + 0.012f + 0.012f * n, 0.02f), m4_mul(m4_roty(0.08f * n), m4_mul(m4_rotz(PI_F / 2), m4_mul(m4_scale(0.95f, 0.95f, 0.95f), m4_translate(0, 0, -cz)))))); r_draw(g, &m, 0); n++; }
  for (int k = 0, n = 0; k < TRUNK_N; k++) if (c->tr.it[k].n > 0) { float r; const GMesh *g = item_gmesh(c->tr.it[k].id, &r); float s = 0.050f / r; M4 m = m4_mul(body, m4_mul(m4_translate(mx + (n & 1 ? 0.045f : -0.040f), fl, -hw * 0.15f + hw * 0.36f * (n / 2)), m4_mul(m4_roty(k * 1.3f), m4_mul(m4_scale(s, s, s), m4_translate(-(g->bmin[0] + g->bmax[0]) / 2, -g->bmin[1], -(g->bmin[2] + g->bmax[2]) / 2))))); r_draw(g, &m, 0); n++; }
}
int auto_probe(const char *w) {
  if (!strcmp(w, "klucz")) return A.st == AK_HOOD && fabsf(A.ring - A.zone) < A.zw * 0.3f;
  if (!strcmp(w, "akcja")) return A.st;
  int i = drive; float bd = 1e9f;
  if (i < 0) for (int k = 0; k < ncars; k++) { float d = (cars[k].x - W.px) * (cars[k].x - W.px) + (cars[k].z - W.pz) * (cars[k].z - W.pz); if (cars[k].alive && d < bd) { bd = d; i = k; } }
  if (i < 0) return -1;
  return (int)((!strcmp(w, "paliwo") ? cars[i].fuel : cars[i].hp) + 0.5f);
}
void auta_debug(const char *w, float a) {
  int i = -1; float bd = 1e9f;
  for (int k = 0; k < ncars; k++) if (cars[k].alive && k != drive) { float d = (cars[k].x - W.px) * (cars[k].x - W.px) + (cars[k].z - W.pz) * (cars[k].z - W.pz); if (d < bd) { bd = d; i = k; } }
  static int put = -1;
  if (!strcmp(w, "topi")) { KxVehicle *v = drive >= 0 ? kxv(cars[drive].veh) : NULL; KxBody *b = v ? kxp_body(v->body) : NULL; if (b) { b->p = v3(346, 0.6f, 40); b->v = v3(0, 0, 0); } return; } /* auto gracza nad jezioro */
  if (!strcmp(w, "pusto")) { cars_showcase(VT_N, 0); return; } /* bez innych aut: pomiary osiągów */
  static float lookp;
  if (!strcmp(w, "patrz")) { cars_cabin_look(a < 90, a, lookp); return; }
  if (!strcmp(w, "pochyl")) { lookp = a; return; } /* przed „patrz”: spojrzenie w górę (+) albo w dół */
  if (!strcmp(w, "put")) { float x, z, an; if (a >= 100 || !cars_curb_spot(W.px, W.pz, &x, &z, &an)) { x = W.px + sinf(W.yaw) * 2.5f; z = W.pz + cosf(W.yaw) * 2.5f; an = W.yaw; } put = cars_place(a >= 100 ? (int)a - 100 : (int)a, (int)a * 3 + 1, x, z, an, 1); if (put >= 0) { cars[put].keep = 1; } i = put; }
  if (!strcmp(w, "patrol")) { /* patrol jadący za autem gracza */
    if (drive < 0) { int k = cars_mission(VT_POLICE, 0, W.px - a, W.pz + 2.5f, W.px + 60, W.pz + 2.5f, 0, 1); if (k >= 0) { cars[k].mis = 0; cars[k].keep = 0; } return; } /* gracz stoi: patrol nadjeżdża jego ulicą */
    Car *m = &cars[drive]; int k = cars_mission(VT_POLICE, 0, m->x - fwdx(m->ang) * a, m->z - fwdz(m->ang) * a, m->x + fwdx(m->ang) * 60, m->z + fwdz(m->ang) * 60, 0, 1);
    if (k >= 0) { cars[k].mis = 0; cars[k].keep = 0; } fprintf(stderr, "patrol %d\n", k); return;
  }
  if (!strcmp(w, "stop")) { bd = 1e9f; put = -1; for (int k = 0; k < ncars; k++) if (cars[k].alive && cars[k].ai && !cars[k].cop) { float d = (cars[k].x - W.px) * (cars[k].x - W.px) + (cars[k].z - W.pz) * (cars[k].z - W.pz); if (d < bd) { bd = d; put = k; } } if (put >= 0) cars[put].aimT = 60; }
  if (!strcmp(w, "typ")) { bd = 1e9f; for (int k = 0; k < ncars; k++) if (cars[k].alive && !cars[k].ai && cars[k].type == (int)a) { float d = (cars[k].x - W.px) * (cars[k].x - W.px) + (cars[k].z - W.pz) * (cars[k].z - W.pz); if (d < bd) { bd = d; put = k; } } return; } /* następne polecenia dotyczą najbliższego auta tego typu */
  if (put >= 0 && put < ncars && cars[put].alive) i = put;
  if (drive >= 0) i = drive;
  if (i < 0) return;
  Car *c = &cars[i];
  if (!strcmp(w, "cam")) { /* kadry testowe wokół drzwi: 1 z tyłu, 2 z przodu, 3 z góry, 4 przez przednią szybę; ujemne = prawa strona, 0 = zwykła kamera */
    int k = abs((int)a); float s = a < 0 ? 1 : -1, dx = (HINGE[c->type].door[0] + HINGE[c->type].door[1]) / 2; if (!k) { world_debug_cam(NULL); return; }
    if (k > 4) { /* 5, 6: przy ziemi obok przedniego i tylnego koła */
      float wx = k == 5 ? VS[c->type].wfx : VS[c->type].wrx; V3 p = car_to_world(c, v3(wx + 0.25f, 0.20f, s * (VS[c->type].W + 0.75f))), t = car_to_world(c, v3(wx, 0.10f, s * VS[c->type].W));
      float v[5] = {p.x, p.y, p.z, atan2f(t.x - p.x, t.z - p.z), atan2f(t.y - p.y, sqrtf((t.x - p.x) * (t.x - p.x) + (t.z - p.z) * (t.z - p.z)))}; world_debug_cam(v); return;
    }
    V3 P[5] = {{0, 0, 0}, {dx - 0.95f, 0.85f, s * 1.45f}, {dx + 1.25f, 0.95f, s * 1.35f}, {dx - 0.1f, 1.75f, s * 1.25f}, {dx + 1.05f, 0.85f, -s * 0.10f}}, p = car_to_world(c, P[k > 4 ? 4 : k]), t = car_to_world(c, v3(dx - 0.05f, 0.47f, s * 0.36f));
    float v[5] = {p.x, p.y, p.z, atan2f(t.x - p.x, t.z - p.z), atan2f(t.y - p.y, sqrtf((t.x - p.x) * (t.x - p.x) + (t.z - p.z) * (t.z - p.z)))}; world_debug_cam(v); return;
  }
  if (!strcmp(w, "hood")) auto_open(c, DR_HOOD, a); else if (!strcmp(w, "trunk")) { auto_open(c, DR_TRUNK, a); } else if (!strcmp(w, "doors")) { auto_open(c, DR_L, a); auto_open(c, DR_R, a); }
  else if (!strcmp(w, "aim")) { V3 q = car_to_world(c, v3(a > 0 ? a : 2.4f, 0, -1.3f)), p = car_to_world(c, v3(CAB[c->type].b + 0.10f, CAB[c->type].y + 0.22f, CAB[c->type].z)); W.px = W.ppx = q.x; W.pz = W.ppz = q.z; W.yaw = atan2f(p.x - q.x, p.z - q.z); W.pitch = atan2f(p.y - W.gy - 0.78f, sqrtf((p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z))); }
  else if (!strcmp(w, "hp")) c->hp = a; else if (!strcmp(w, "fuel")) c->fuel = a; else if (!strcmp(w, "lock")) { c->locked = a > 0; c->keys = 0; } else if (!strcmp(w, "fire")) c->fireT = 0.01f + a; else if (!strcmp(w, "boom")) cars_explode(i);
  else if (!strcmp(w, "hit")) { static int n; float L = VS[c->type].L; V3 P[4] = {{L, 0.4f, -0.2f}, {0.1f, 0.4f, -0.42f}, {-L, 0.4f, 0.1f}, {L, 0.4f, 0.25f}}; auto_hit(i, car_to_world(c, P[n++ & 3]), a); }
  else if (!strcmp(w, "own")) { c->own = (int)a; c->trInit = 1; c->tr.cash = 340; c->tr.wpn[WPN_TOMMY] = 1; c->tr.ammo[WPN_TOMMY] = 50; int k = 0; for (int q = 0; q < 4; q++) { c->tr.it[k].id = (short)item_find((const char *[]){"whisky", "apteczka", "naboje_t", "chleb"}[q]); c->tr.it[k++].n = 2; } }
  else if (!strcmp(w, "near")) { V3 P[4] = {{0.05f, 0, -0.95f}, {VS[c->type].L + 0.35f, 0, 0.1f}, {-VS[c->type].L - 0.4f, 0, 0}, {0.05f, 0, 0.95f}}, q = car_to_world(c, P[(int)a & 3]); W.px = W.ppx = q.x; W.pz = W.ppz = q.z; W.gy = world_ground_at(q.x, c->y, q.z); W.yaw = atan2f(c->x - q.x, c->z - q.z); W.pitch = -0.2f; }
  fprintf(stderr, "auto %d typ %d hp %.0f paliwo %.0f zamek %d klucze %d gone %x loose %x akcja %d t%.2f set %d sus %.2f\n", i, c->type, c->hp, c->fuel, c->locked, c->keys, c->gone, c->loose, A.st, A.t, A.lk.set, A.sus);
}
