/* Sceny: reżyser kamery w rozmowach, obsada, wejścia i wyjścia postaci, wstawki pokazujące cel, karty misji.
 * Każda rozmowa ze skryptu dostaje filmową kamerę (kx_director): kto mówi, ten jest w kadrze, rozmówcy patrzą na siebie, a bohatera
 * widać z zewnątrz. Mówca, którego nie ma w pobliżu, jest dostawiany obok, a po rozmowie odchodzi. W aucie kamera zagląda przez szybę.
 * Skrypt może też reżyserować ręcznie: shot, actor, go, act, turn, place, exit, chapter, passed (opis w README). */
#include "engine.h"
#include "ruch.h"
#include "kx_director.h"
#include "kx_coll.h"
#include "kx_nav.h"
#include "kx_ui.h"
#include "kx_prof.h"

#define NAKT 10
#define NROLA 14
#define NCAST KXD_MAXA
enum { C_HERO, C_ENT, C_SEAT }; /* C_SEAT: pasażer w aucie gracza */

static KxDirector D;

static struct { Ent *e; int kind; } cast[NCAST];
static int ncast;
static KxdActor act[NCAST];

/* postać prowadzona przez scenę */
typedef struct {
  int used, hero; Ent *e;
  int go, run, vanish, np, ip; short path[2 * 60]; float tx, tz, slow; /* marsz do celu */
  int clip, once; float clipT;     /* odgrywany klip: numer + 1 */
  int prop;
  int then, legs;                  /* klip po dojściu na miejsce; kolejne odcinki odchodzenia */
  int comes; float gone;           /* wchodzi z ukrycia (po dojściu rola się kończy); jak długo już odchodzi */
  int face; float fx, fz; Ent *fe; /* na co patrzy: 1 punkt, 2 postać, 3 bohater, 4 kąt fx */
} Rola;
static Rola rola[NROLA];
static int scenaKl; /* bohater klęczy przy rannym (nie na polecenie skryptu) */
static EntDef aktDef[NAKT];
static int aktSp[NAKT];              /* kogo gra dostawiony aktor; -1 = wolne miejsce */
static float aktGone[NAKT];

static struct {
  int on;                            /* trwa scena */
  int mapSeq;
  int sp, to, prevSp;                /* mówca, słuchacz, poprzedni inny mówca (numery w obsadzie) */
  float sayT, sayLen;                /* ruch ust */
  const char *txt; int txt0, txtN; int mood; float moodK; /* wypowiadany tekst, początek i długość strony [znaki], mina mówiącego */
  int voice, manual, lines, first;
  int car;                           /* scena w aucie */
  float blend; RCam last; int lastOk, lastMap;
  float key;                         /* światło na twarz */
} Z;
static struct { int on, kind, car, freeze; float t, dur; char cap[140]; Ent *e; V3 c; float r, h; } Rv;
static struct { char t1[80], t2[120]; float t; int done; } Card;
static HumanAnim heroAn;
static float heroX, heroZ, heroMoveT;
static int passSp = -1;              /* mówca siedzący obok bohatera */

int scena_busy(void) { return Rv.on; }
int scena_on(void) { return (Z.on && kxd_active(&D) && script_blocking()) || Rv.on; }
int scena_frozen(void) { return Rv.on || (Z.on && script_blocking()); }

/* ---------------------------------------------------------------- widoczność dla kamery */
static int camOwnCar;
static float room_ceil(void) { const MapDef *m = &S.maps[W.map]; return m->city ? 0 : m->ceil > 0.5f ? m->ceil : 1.6f; }
static float clear_ray(void *ctx, V3 a, V3 b);
float scena_clear(V3 a, V3 b) { return clear_ray(NULL, a, b); }
static float clear_ray(void *ctx, V3 a, V3 b) {
  (void)ctx;
  int city = S.maps[W.map].city != NULL;
  float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, L = sqrtf(dx * dx + dz * dz), v = 1;
  const MapDef *m = &S.maps[W.map];
  if (!city && a.y > (m->ceil > 0.5f ? m->ceil : 1.6f) - 0.10f) return 0;
  float ga = world_ground_at(a.x, W.gy, a.z);
  if (a.y < ga + 0.10f) return 0;
  int up = town_level(a.x, W.gy, a.z) && W.gy > world_ground(a.x, a.z) + 1;
  if (!up) { /* obiektyw nie może tkwić w ścianie, słupie ani karoserii */
    static const float O[4][2] = {{0.13f, 0}, {-0.13f, 0}, {0, 0.13f}, {0, -0.13f}};
    for (int k = 0; k < 4; k++) if (tile_prop_height(tile_at((int)floorf(a.x + O[k][0]), (int)floorf(a.z + O[k][1]))) > a.y - ga - 0.06f) return 0;
    if (a.y - ga < 1.5f && kxc_overlap(city_coll(), a.x, a.z, 0.10f, KXC_SOLID)) v *= a.y - ga > 0.62f ? 0.45f : 0.2f;
    if (a.y - ga < 0.95f && cars_block(a.x, a.z, 0.10f) && !camOwnCar) return 0;
  }
  int n = (int)(L / 0.09f) + 2; float soft = 0;
  for (int i = 1; i < n; i++) {
    float t = (float)i / n, x = a.x + dx * t, y = a.y + dy * t, z = a.z + dz * t;
    if ((1 - t) * L < 0.12f) break; /* sam cel nie zasłania siebie */
    if (up) continue;
    float g = city ? world_ground_at(x, W.gy, z) : 0;
    if (y < g) return 0;
    float h = tile_prop_height(tile_at((int)floorf(x), (int)floorf(z)));
    if (h > y - g) return h > 1.5f ? 0 : 0.25f * t;
    if (y - g < 0.72f && !camOwnCar && cars_block(x, z, 0.0f)) return 0.1f;
    if (y - g < 1.6f && kxc_overlap(city_coll(), x, z, t * L < 1.6f ? 0.11f : 0.015f, KXC_SOLID)) soft += t * L < 1.6f ? 0.2f : 0.09f;
  }
  return v * CLAMP(1 - soft * (soft > 0.2f ? 1.6f : 1.0f), 0.1f, 1);
}

/* ---------------------------------------------------------------- obsada */
static float eye_of(int type) {
  float sc = 1; const V3 *p = type >= 0 ? human_pivots(type, &sc) : NULL;
  float e = p ? p[B_HEAD].y * sc + 0.035f : 0.78f;
  return e > 0.4f && e < 1.1f ? e : 0.78f;
}
static int hero_type(void) { static int t = -2; if (t == -2) t = human_find("vincenzo"); return t; }
static int sp_type(int sp) { return sp >= 0 && S.speakers[sp].sprite[0] && strcmp(S.speakers[sp].sprite, "-") ? human_find(S.speakers[sp].sprite) : -1; }
static int is_hero(int sp) { return sp >= 0 && !strcmp(S.speakers[sp].id, "vincenzo"); }
static int is_human(const Ent *e) { return e->d && (e->d->type == ENT_NPC || e->d->type == ENT_MOB) && e->htype >= 0; }

static Rola *rola_of(const Ent *e, int make) {
  int f = -1;
  for (int i = 0; i < NROLA; i++) {
    if (rola[i].used && rola[i].e == e && rola[i].hero == (e == NULL)) return &rola[i];
    if (!rola[i].used && f < 0) f = i;
  }
  if (!make) return NULL;
  if (f < 0) f = NROLA - 1;
  memset(&rola[f], 0, sizeof rola[f]);
  rola[f].used = 1; rola[f].e = (Ent *)e; rola[f].hero = e == NULL;
  return &rola[f];
}
int scena_directs(const Ent *e) { return rola_of(e, 0) != NULL; }

/* pozycje siedzące i klęczące z klipów: oczy są niżej */
static float clip_eye(const Rola *r, float eye) {
  static const struct { const char *n; float k; } T[] = {{"sit_ground", 0.46f}, {"kneel", 0.70f}, {"kneel_in", 0.70f}, {"cower", 0.62f}, {"shine_shoes", 0.62f}, {"dice", 0.6f}, {"pray", 0.72f}, {"pochyla", 0.66f}, {"opatruje", 0.64f}, {"ranny_noga", 0.48f}, {"ranny_sciana", 0.50f}, {"ranny_ramie", 0.66f}, {"ranny_szczeka", 0.5f}, {"ranny_lokiec", 0.38f}, {"ranny_plecy", 0.12f}, {"ranny_bok", 0.12f}};
  enum { NT = sizeof T / sizeof T[0] }; static int id[NT], got;
  if (!r || !r->clip) return eye;
  if (!got) { got = 1; for (int i = 0; i < NT; i++) id[i] = human_clip(T[i].n) + 1; }
  for (int i = 0; i < NT; i++) if (id[i] > 0 && id[i] == r->clip) return eye * T[i].k;
  return eye;
}
static void cast_pos(int i) {
  KxdActor *a = &act[i];
  if (cast[i].kind == C_HERO) {
    V3 h; float yw;
    if (car_player() >= 0 && cars_seat(car_player(), 0, &h, &yw)) { *a = (KxdActor){h, yw, 0}; return; }
    *a = (KxdActor){v3(W.px, world_ground_at(W.px, W.gy, W.pz), W.pz), W.yaw, W.seated ? W.seatEye : clip_eye(rola_of(NULL, 0), eye_of(hero_type()))};
  } else if (cast[i].kind == C_SEAT) {
    V3 h; float yw;
    if (car_player() >= 0 && cars_seat(car_player(), 1, &h, &yw)) *a = (KxdActor){h, yw, 0};
  } else {
    Ent *e = cast[i].e;
    if (!e->vis && !e->dead) { a->p.y = -900; return; }
    float g = world_ground(e->x, e->z) + e->lift;
    V3 h; if (e->dead && ranny_eye(e, &h)) { *a = (KxdActor){v3(h.x, g, h.z), ranny_lezy(&e->an) ? atan2f(W.px - h.x, W.pz - h.z) : e->ang, h.y - g}; return; }
    if (e->dead) { *a = (KxdActor){v3(e->x, g, e->z), e->ang, 0.10f}; return; }
    *a = (KxdActor){v3(e->x, g, e->z), e->ang, e->d->lie ? 0.12f : e->atTable || e->d->pose == AN_SIT ? 0.60f : clip_eye(rola_of(e, 0), eye_of(e->htype))};
  }
}
static int cast_add(int kind, Ent *e) {
  for (int i = 0; i < ncast; i++) if (cast[i].kind == kind && cast[i].e == e) return i;
  if (ncast >= NCAST) return -1;
  cast[ncast].kind = kind; cast[ncast].e = e; cast_pos(ncast);
  return ncast++;
}
static float dist2p(const Ent *e) { return sqrtf((e->x - W.px) * (e->x - W.px) + (e->z - W.pz) * (e->z - W.pz)); }
static void cast_around(void) { /* świadkowie: kamera ma ich omijać */
  for (int i = 0; i < W.n && ncast < NCAST - 3; i++) { Ent *e = &W.ents[i]; if (e->vis && !e->dead && is_human(e) && dist2p(e) < 4.5f * g_spaceK) cast_add(C_ENT, e); }
}

/* ---------------------------------------------------------------- miejsca i droga */
static int nav_cost(void *ctx, int x, int z) {
  const MapDef *m = (const MapDef *)ctx;
  if (x < 0 || z < 0 || x >= m->w || z >= m->h || tile_solid(TL(m, x, z)) || kxc_overlap(city_coll(), x + 0.5f, z + 0.5f, 0.17f, KXC_SOLID)) return 0;
  int c = TL(m, x, z);
  return m->city && (c == '.' || c == '+') ? 3 : 1;
}
static int spot_free(float x, float z, float r) {
  static const float O[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int k = 0; k < 5; k++) if (tile_solid(tile_at((int)floorf(x + O[k][0] * r), (int)floorf(z + O[k][1] * r)))) return 0;
  return !kxc_overlap(city_coll(), x, z, r, KXC_SOLID) && !cars_block(x, z, r);
}
static int spot_alone(float x, float z, float r, const Ent *self) {
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e != self && e->vis && !e->dead && is_human(e) && (e->x - x) * (e->x - x) + (e->z - z) * (e->z - z) < r * r) return 0; }
  return self == NULL || (W.px - x) * (W.px - x) + (W.pz - z) * (W.pz - z) > r * r;
}
static int line_free(float x0, float z0, float x1, float z1) {
  float dx = x1 - x0, dz = z1 - z0, L = sqrtf(dx * dx + dz * dz); int n = (int)(L / 0.14f) + 1;
  for (int i = 1; i <= n; i++) { float t = (float)i / n; if (!spot_free(x0 + dx * t, z0 + dz * t, 0.13f)) return 0; }
  return 1;
}
static void rola_go(Rola *r, float tx, float tz, int run) {
  float x = r->hero ? W.px : r->e->x, z = r->hero ? W.pz : r->e->z;
  r->go = 1; r->run = run; r->tx = tx; r->tz = tz; r->np = r->ip = 0; r->slow = 0; r->clip = r->then = 0;
  if (KX_ENV("KX_SCENA")) printf("[scena] idzie %s do %.1f,%.1f\n", r->hero ? "hero" : r->e->d->id, tx, tz);
  if (!line_free(x, z, tx, tz)) r->np = kxn_grid_path(nav_cost, &S.maps[W.map], (int)floorf(x), (int)floorf(z), (int)floorf(tx), (int)floorf(tz), r->path, 60);
}
/* czy gracz może teraz zobaczyć to miejsce (człowiek nie może się tam pojawić ani zniknąć) */
int scena_seen(float x, float z) {
  float g = world_ground_at(x, W.gy, z), d = hypotf(x - g_camPos.x, z - g_camPos.z); if (g_fade > 200) return 0;
  if (d > 34 * g_spaceK || !r_visible_sphere(x, g + 0.5f, z, 0.6f)) return 0;
  return d < 2.5f || world_los(g_camPos.x, g_camPos.z, x, z);
}
static int nearest_door(float x, float z, float *ox, float *oz) {
  const MapDef *m = &S.maps[W.map]; float b = 1e9f;
  if (m->city) return 0;
  for (int j = 0; j < m->h; j++) for (int i = 0; i < m->w; i++) {
    if (TL(m, i, j) != 'D') continue;
    static const int N[4][2] = {{0, -1}, {0, 1}, {1, 0}, {-1, 0}};
    for (int k = 0; k < 4; k++) {
      int nx = i + N[k][0], nz = j + N[k][1];
      if (nx < 0 || nz < 0 || nx >= m->w || nz >= m->h || tile_solid(TL(m, nx, nz))) continue;
      float d = (nx + 0.5f - x) * (nx + 0.5f - x) + (nz + 0.5f - z) * (nz + 0.5f - z);
      if (d < b) { b = d; *ox = nx + 0.5f - N[k][0] * 0.32f; *oz = nz + 0.5f - N[k][1] * 0.32f; }
    }
  }
  return b < 1e8f;
}
static void stand_up(Ent *e) { if (e && e->atTable && !e->d->lie) { e->atTable = 0; e->lift = 0; } }
void scena_limp(Ent *e, int kind) { e->limp = kind; }
static void rola_leave(Ent *e) { /* odchodzi: we wnętrzu do drzwi, na ulicy chodnikiem, byle nie przez bohatera */
  Rola *r = rola_of(e, 1);
  float x = 0, z = 0;
  r->vanish = 1; r->face = 0; stand_up(e);
  if (nearest_door(e->x, e->z, &x, &z)) { rola_go(r, x, z, 0); return; }
  float a0 = atan2f(e->x - W.px, e->z - W.pz), best = -1, bx = e->x, bz = e->z;
  for (int k = 0; k < 24; k++) {
    float a = a0 + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 0.262f, L = 1;
    for (; L < 13; L += 0.5f) { float qx = e->x + sinf(a) * L, qz = e->z + cosf(a) * L; int c = tile_at((int)floorf(qx), (int)floorf(qz)); if (!spot_free(qx, qz, 0.2f) || c == '.' || c == '+') break; }
    L -= 0.5f; float q = L - k * 0.25f;
    if (q > best) { best = q; bx = e->x + sinf(a) * L; bz = e->z + cosf(a) * L; }
  }
  rola_go(r, bx, bz, 0);
}
void scena_leave(Ent *e) { rola_leave(e); }

/* ---------------------------------------------------------------- dostawieni aktorzy */
static int akt_index(const Ent *e) { return e && e->d >= aktDef && e->d < aktDef + NAKT ? (int)(e->d - aktDef) : -1; }
static Ent *akt_new(int sp, const char *id, float x, float z, float ang) {
  int k = -1, slot = -1;
  for (int i = 0; i < NAKT && k < 0; i++) if (aktSp[i] < 0) k = i;
  if (k < 0) return NULL;
  for (int i = 0; i < W.n; i++) if (W.ents[i].d == &aktDef[k]) slot = i;
  if (slot < 0 && W.n >= MAX_ENTS) return NULL;
  EntDef *d = &aktDef[k];
  memset(d, 0, sizeof *d);
  d->type = ENT_NPC; d->script = -1; d->toMap = -1; d->condVar[0] = d->condVar[1] = d->condVar[2] = -1;
  snprintf(d->id, sizeof d->id, "%s", id); snprintf(d->sprite, sizeof d->sprite, "%s", S.speakers[sp].sprite);
  d->x = (int)floorf(x); d->y = (int)floorf(z);
  Ent *e = &W.ents[slot >= 0 ? slot : W.n++];
  memset(e, 0, sizeof *e);
  e->d = d; e->x = e->homeX = x; e->z = e->homeZ = z; e->ang = e->prevAng = ang; e->vis = 1; e->enemyDef = -1; e->htype = human_find(d->sprite); e->walkT = 9999;
  aktSp[k] = sp; aktGone[k] = 0;
  return e;
}
static void akt_drop(Ent *e) {
  int k = akt_index(e);
  if (k < 0) return;
  e->vis = 0; e->dead = 1; aktSp[k] = -1;
  Rola *r = rola_of(e, 0); if (r) r->used = 0;
}
/* wolne miejsce obok bohatera, w polu widzenia, twarzą do niego */
static int spot_near_hero(float *ox, float *oz, float prefer) {
  static const float A[] = {0, 0.4f, -0.4f, 0.85f, -0.85f, 1.4f, -1.4f, 2.1f, -2.1f, 3.1f}, R[] = {1.12f, 0.95f, 1.35f, 0.8f};
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 10; i++) for (int k = 0; k < 4; k++) {
    float a = W.yaw + prefer + A[i], x = W.px + sinf(a) * R[k] * g_spaceK, z = W.pz + cosf(a) * R[k] * g_spaceK;
    int c = tile_at((int)floorf(x), (int)floorf(z));
    if (!spot_free(x, z, 0.2f) || !line_free(W.px + (x - W.px) * 0.25f, W.pz + (z - W.pz) * 0.25f, x, z) || !spot_alone(x, z, 0.62f * g_spaceK, NULL)) continue;
    if (!pass && S.maps[W.map].city && (c == '.' || c == '+')) continue; /* raczej nie na jezdni */
    *ox = x; *oz = z; return 1;
  }
  return 0;
}

/* skąd może przyjść ktoś, kogo jeszcze nie było: drzwi pomieszczenia, a na ulicy miejsce poza wzrokiem gracza */
static int spot_unseen(float *ox, float *oz) {
  if (S.maps[W.map].interior) return nearest_door(W.px, W.pz, ox, oz);
  static const float R[] = {5.5f, 7.5f, 10, 13};
  for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 4; k++) for (int i = 0; i < 16; i++) {
    float a = W.yaw + PI_F + ((i & 1) ? 1 : -1) * ((i + 1) / 2) * 0.39f, x = W.px + sinf(a) * R[k], z = W.pz + cosf(a) * R[k]; int c = tile_at((int)floorf(x), (int)floorf(z));
    if (!spot_free(x, z, 0.2f) || scena_seen(x, z) || (!pass && (c == '.' || c == '+'))) continue;
    short p[120]; if (!line_free(x, z, W.px, W.pz) && kxn_grid_path(nav_cost, &S.maps[W.map], (int)floorf(x), (int)floorf(z), (int)floorf(W.px), (int)floorf(W.pz), p, 60) <= 0) continue;
    *ox = x; *oz = z; return 1;
  }
  return 0;
}
/* warunki fabuły pokazują albo chowają postać, a gracz patrzy prosto na nią: niech przyjdzie z ukrycia albo odejdzie. 1 = załatwione */
static int live_view(const Ent *e) { return g_render && !g_autoplay && g_mode == MODE_WORLD && g_fade < 90 && W.grace <= 0 && is_human(e) && e->d->type == ENT_NPC && !e->atTable && !e->d->lie && e->htype >= 0; }
void scena_comes(Ent *e) {
  float x, z, tx = e->x, tz = e->z, a = e->ang; if (!live_view(e) || !scena_seen(tx, tz) || !spot_unseen(&x, &z)) return;
  e->x = x; e->z = z; e->ang = atan2f(tx - x, tz - z); memset(&e->an, 0, sizeof e->an); if (S.maps[W.map].interior) sfx_play_at(SFX_DOOR, dist2p(e));
  Rola *r = rola_of(e, 1); r->vanish = 0; rola_go(r, tx, tz, hypotf(tx - x, tz - z) > 9); r->comes = 1; r->face = 4; r->fx = a;
}
int scena_goes(Ent *e) {
  Rola *r = rola_of(e, 0); if (r && r->vanish) return 1;
  if (!live_view(e) || !scena_seen(e->x, e->z)) return 0;
  rola_leave(e); r = rola_of(e, 1); r->comes = 0; r->gone = 0; r->legs = 0; return 1;
}
int scena_leaving(const Ent *e) { const Rola *r = rola_of(e, 0); return r && r->vanish; }
void scena_stays(Ent *e) { Rola *r = rola_of(e, 0); if (r && r->vanish) { r->vanish = 0; r->comes = 1; rola_go(r, e->homeX, e->homeZ, 0); } } /* jednak zostaje */
/* ktoś, kto właśnie stał i rozmawiał, sięga po broń: nowy wróg (albo sojusznik) przejmuje jego miejsce i pozę */
void scena_takeover(Ent *q) {
  Ent *b = NULL; float bd = 16 * g_spaceK; if (g_autoplay || !q) return;
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e != q && e->vis && !e->dead && e->d->type == ENT_NPC && is_human(e) && e->htype == q->htype && dist2p(e) < bd) { bd = dist2p(e); b = e; } }
  if (!b) return;
  q->x = b->x; q->z = b->z; q->ang = b->ang; q->an = b->an; q->spawnT = 0; q->state = 1; q->goalX = q->x; q->goalZ = q->z;
  if (akt_index(b) >= 0) akt_drop(b); else { b->vis = 0; b->taken = 1; Rola *r = rola_of(b, 0); if (r) r->used = 0; }
}
static struct { Ent *e; float t; int sp, to, chars; const char *text; } Arr; /* rozmówca dopiero nadchodzi: kwestia poczeka */
int scena_arriving(void) { return Arr.e != NULL; }
static int rannySp = -1; /* mówca z misji, którego gra prawdziwy ranny */
void scena_ranny(int sp) { rannySp = sp; }

/* numer w obsadzie dla mówcy; -1 = głos spoza kadru */
static int resolve(int sp) {
  if (is_hero(sp)) return cast_add(C_HERO, NULL);
  if (sp < 0) return -1;
  { Ent *q = ranny_talk_ent(); if (q && (sp == rannySp || !strcmp(S.speakers[sp].id, "ranny"))) { ranny_talk(q); return cast_add(C_ENT, q); } }
  int ty = sp_type(sp);
  if (ty < 0) return -1;
  int inCar = car_player() >= 0;
  if (inCar) { passSp = sp; return cast_add(C_SEAT, NULL); }
  Ent *b = NULL; float bd = 16 * g_spaceK;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!is_human(e) || !e->vis || e->dead) continue;
    float d = dist2p(e) * (strcmp(e->d->id, S.speakers[sp].id) ? 1.0f : 0.2f);
    if (strcmp(e->d->id, S.speakers[sp].id) && e->htype != ty && !(e->cop && !strcmp(S.speakers[sp].id, "posterunkowy"))) continue;
    if (e->hostile && !e->ally) d += 3;
    if (d < bd) { bd = d; b = e; }
  }
  if (!b) { Ent *q = script_self(); if (q && q->vis && is_human(q) && !q->dead) { int used = 0; for (int i = 0; i < S.nspeakers; i++) if (human_find(S.speakers[i].sprite) == q->htype) used = 1; if (!used) b = q; } }
  if (!b) { Ent *q = ranny_pick(ty); if (q && q->htype == ty) { rannySp = sp; ranny_talk(q); return cast_add(C_ENT, q); } }
  if (!b) for (int i = 0; i < W.n; i++) { /* pokonany, który jeszcze mówi */
    Ent *e = &W.ents[i];
    if (e->dead && e->vis && e->htype == ty && e->d->type == ENT_MOB && dist2p(e) < bd) { bd = dist2p(e); b = e; }
  }
  if (b) {
    Rola *r = rola_of(b, 0);
    if (r && r->vanish) { r->vanish = 0; r->go = 0; } /* już odchodził: wraca do rozmowy */
    return cast_add(C_ENT, b);
  }
  float x, z, ya;
  if (kompan_take(ty, &x, &z, &ya)) { b = akt_new(sp, S.speakers[sp].id, x, z, ya); return b ? cast_add(C_ENT, b) : -1; } /* wysiadł razem z bohaterem */
  if (!spot_near_hero(&x, &z, 0)) return -1;
  if (g_fade > 90 || W.grace > 0) { b = akt_new(sp, S.speakers[sp].id, x, z, atan2f(W.px - x, W.pz - z)); return b ? cast_add(C_ENT, b) : -1; } /* ekran jest czarny: był tu od początku */
  float hx, hz; if (!spot_unseen(&hx, &hz)) return -1; /* nikt nie wyrasta spod ziemi: albo przyjdzie, albo słychać sam głos */
  b = akt_new(sp, S.speakers[sp].id, hx, hz, atan2f(x - hx, z - hz)); if (!b) return -1;
  if (S.maps[W.map].interior) sfx_play_at(SFX_DOOR, dist2p(b));
  Rola *r = rola_of(b, 1); r->vanish = 0; r->face = 3; rola_go(r, x, z, dist2p(b) > 6); r->face = 3; Arr.e = b; Arr.t = 0;
  return cast_add(C_ENT, b);
}

/* ---------------------------------------------------------------- przebieg rozmowy */
static void face_to(int i, int to) { /* obsada i patrzy na obsadę to */
  if (i < 0 || to < 0 || i == to || cast[i].kind == C_SEAT) return;
  Rola *r = rola_of(cast[i].kind == C_HERO ? NULL : cast[i].e, 1);
  if (r->go && !r->vanish) return;
  if (cast[to].kind == C_HERO) r->face = 3; else { r->face = 2; r->fe = cast[to].e; }
}
static int pendManual; /* skrypt ustawił bohatera jeszcze przed pierwszą kwestią */
static void manual(void) { Z.manual = 1; if (!Z.on) pendManual = 1; }
static void scene_begin(void) {
  if (sen_active()) return; /* leży: menu widzi własnymi oczami */
  Z.on = 1; Z.lines = 0; Z.sp = Z.to = Z.prevSp = -1; Z.voice = 0; Z.manual = pendManual; pendManual = 0; ncast = 0; Z.car = car_player() >= 0;
  Z.blend = 1; heroX = W.px; heroZ = W.pz;
  if (!D.clear) kxd_init(&D, clear_ray, NULL);
  kxd_begin(&D, Z.car ? 1 : g_spaceK); D.ceil = room_ceil();
  cast_add(C_HERO, NULL);
  cast_around();
}
static void hero_approach(int s) { /* rozmowa z kilku kroków: bohater podchodzi, zamiast krzyczeć przez salę */
  if (Z.manual || s < 0 || cast[s].kind != C_ENT || W.seated || Z.car) return;
  Ent *e = cast[s].e; float d = dist2p(e) / g_spaceK;
  V3 rh; if (e->dead && ranny_eye(e, &rh)) { /* przy rannym klęka z boku, twarzą do niego */
    float low = rh.y - world_ground_at(rh.x, W.gy, rh.z) < 0.3f, s0 = sinf(atan2f(W.px - e->x, W.pz - e->z) - e->ang) > 0 ? 1 : -1; Rola *r = rola_of(NULL, 1);
    for (int k = 0; k < 6; k++) {
      float b = e->ang + (k & 1 ? -s0 : s0) * (low ? 1.57f - 0.4f * (k >> 1) : 0.9f + 0.35f * (k >> 1)), R = (low ? 0.40f : 0.52f) * g_spaceK, x = e->x + sinf(b) * R, z = e->z + cosf(b) * R;
      if (!spot_free(x, z, 0.16f)) continue;
      rola_go(r, x, z, d > 4); r->then = human_clip("pochyla") + 1; scenaKl = 1; r->face = 2; r->fe = e; return;
    }
    r->face = 2; r->fe = e; return;
  }
  if (d > 1.75f) {
    float a = atan2f(W.px - e->x, W.pz - e->z), R = (e->dead ? 0.75f : 1.15f) * g_spaceK;
    for (int k = 0; k < 14; k++) {
      float b = a + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 0.35f, x = e->x + sinf(b) * R, z = e->z + cosf(b) * R;
      if (!spot_free(x, z, 0.2f) || !spot_alone(x, z, 0.5f * g_spaceK, e)) continue;
      if (d > 6.5f) { float q = d > 9 ? 0 : 1; x += sinf(b) * q; z += cosf(b) * q; W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = world_ground_at(x, W.gy, z); W.yaw = atan2f(e->x - x, e->z - z); memset(&heroAn, 0, sizeof heroAn); if (!q) return; continue; }
      rola_go(rola_of(NULL, 1), x, z, 0);
      return;
    }
  } else if (d < 0.78f && !e->dead) {
    float a = d > 0.02f ? atan2f(W.px - e->x, W.pz - e->z) : e->ang;
    for (int k = 0; k < 14; k++) {
      float b = a + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 0.45f, x = e->x + sinf(b) * 0.98f * g_spaceK, z = e->z + cosf(b) * 0.98f * g_spaceK;
      if (spot_free(x, z, 0.2f) && spot_alone(x, z, 0.45f * g_spaceK, e)) { W.px = W.ppx = x; W.pz = W.ppz = z; break; } /* kamera i tak tnie w tej klatce */
    }
  }
}
/* nowa kwestia: sp = mówca (-1 narrator), to = adresat albo -1 */
void scena_line(int sp, int to, const char *text, int chars) {
  if (g_autoplay || W.ride) return;
  int thought = !strncmp(text, "{s}", 3); Arr.e = NULL;
  if (!ranny_talk_ent()) { Rola *r = rola_of(NULL, 0); static int a, b; if (!a) { a = human_clip("pochyla") + 1; b = human_clip("opatruje") + 1; } if (r && r->clip > 0 && (r->clip == a || r->clip == b) && scenaKl) { r->clip = 0; scenaKl = 0; } } /* rozmowa z rannym skończona: wstaje z kolan */
  int was = Z.on;
  if (!was) scene_begin(); else cast_around();
  camOwnCar = Z.car;
  int s = to == -2 ? -1 : resolve(sp), flags = 0; Arr.sp = sp; Arr.to = to; Arr.text = text; Arr.chars = chars;
  Z.sayT = 0; Z.sayLen = thought ? 0 : 0.35f + chars / 15.0f; Z.voice = s < 0 && sp >= 0; Z.txt = thought ? NULL : text; Z.txt0 = 0; Z.txtN = chars; Z.mood = kxf_mood_of_text(text, &Z.moodK);
  if (s > 0 && !Arr.e && cast[s].kind == C_ENT) { Rola *r = rola_of(cast[s].e, 0); if (r && r->go && r->comes && dist2p(cast[s].e) > 3.2f * g_spaceK) { Arr.e = cast[s].e; Arr.t = 0; } }
  int L = to >= 0 ? resolve(to) : -1;
  if (s >= 0 && !thought) { /* do kogo: ostatni inny mówca, a na początku bohater */
    if (L < 0) L = Z.prevSp >= 0 && Z.prevSp != s ? Z.prevSp : -1;
    if (L < 0 && s != 0) L = 0;
    if (L < 0 && s == 0) { Ent *q = script_self(); if (q && q->vis && is_human(q)) L = cast_add(C_ENT, q); }
    if (Z.sp >= 0 && Z.sp != s) { Z.prevSp = Z.sp; if (to < 0) L = Z.sp; }
  }
  for (int i = 0; i < ncast; i++) cast_pos(i);
  if (Arr.e) { Rola *r = rola_of(NULL, 1); if (!r->go) { r->face = 2; r->fe = Arr.e; } } /* czeka i patrzy, kto idzie */
  else if (!was) { hero_approach(s > 0 ? s : L); for (int i = 0; i < ncast; i++) cast_pos(i); }
  if (L >= 0) { float gx = act[L].p.x - act[s].p.x, gz = act[L].p.z - act[s].p.z, g = sqrtf(gx * gx + gz * gz) / D.K; if (act[L].p.y < -500 || g > 6.5f) L = -1; }
  if (s >= 0 && !thought) {
    if (L >= 0) { face_to(s, L); face_to(L, s); }
    if (s != 0 && L != 0) face_to(0, s); /* bohater słucha */
    Z.sp = s; Z.to = L;
  }
  if (Z.car) { V3 h; float yw; if (cars_seat(car_player(), 0, &h, &yw)) kxd_axis(&D, sinf(yw), cosf(yw)); }
  if (mission_cam_on()) { Z.lines++; return; } /* ujęcie ustawione w skrypcie zostaje */
  if (!was) flags |= KXD_FIRST;
  if (thought) flags |= KXD_THOUGHT;
  if (sp < 0) flags |= KXD_NARR;
  int subj = s >= 0 ? s : sp >= 0 ? 0 : Z.sp >= 0 ? Z.sp : (L = -1, 0);
  if (s < 0) L = subj == 0 ? (Z.prevSp > 0 ? Z.prevSp : -1) : 0;
  for (int i = 0; i < ncast; i++) cast_pos(i);
  if (act[subj].p.y < -500) subj = 0;
  if (L >= 0 && act[L].p.y < -500) L = -1;
  V3 rh; int lies = cast[subj].kind == C_ENT && cast[subj].e->dead ? 1 + ranny_eye(cast[subj].e, &rh) : 0;
  if (lies == 2) { static const int K[4] = {KXD_HIGH, KXD_CLOSE, KXD_MED, KXD_CLOSE}; kxd_cut(&D, K[Z.lines & 3], act, ncast, subj, (Z.lines & 3) == 0 ? -1 : L); kxd_move(&D, KXD_PUSH, 1); }
  else if (lies) { kxd_cut(&D, Z.lines & 1 ? KXD_CLOSE : KXD_HIGH, act, ncast, subj, -1); kxd_move(&D, KXD_PUSH, 1); }
  else if (Z.car && Z.lines % 5 == 0) kxd_cut(&D, L >= 0 ? KXD_TWO : KXD_LOW, act, ncast, subj, L);
  else if (Z.car) kxd_cut(&D, L >= 0 && Z.lines % 3 == 2 ? KXD_TWO : KXD_MED, act, ncast, subj, L);
  else kxd_line(&D, act, ncast, subj, L, flags);
  Z.lines++;
  if (KX_ENV("KX_SCENA")) printf("[scena] linia %d: rodzaj %d podmiot %d (%.2f,%.2f ang %.2f) do %d (%.2f,%.2f) kamera %.2f,%.2f\n", Z.lines, D.kind, subj, act[subj].p.x, act[subj].p.z, act[subj].yaw, L, L >= 0 ? act[L].p.x : 0, L >= 0 ? act[L].p.z : 0, D.cam.x * D.K, D.cam.z * D.K);
}
void scena_page(int chars) { Z.txt0 += Z.txtN; Z.txtN = chars; Z.sayT = 0; Z.sayLen = Z.sayLen > 0 ? 0.3f + chars / 15.0f : 0; }
void scena_cut_short(void) { Rv.on = 0; if (!Z.on && D.clear) kxd_end(&D); }
void scena_menu(void) { /* wybór: patrzymy na bohatera */
  if (g_autoplay || W.ride || !Z.on || mission_cam_on()) return;
  Z.sayT = 99;
  for (int i = 0; i < ncast; i++) cast_pos(i);
  int L = Z.sp > 0 ? Z.sp : Z.to > 0 ? Z.to : -1;
  if (kxd_active(&D) && D.subj != 0) kxd_cut(&D, KXD_MED, act, ncast, 0, L);
}
static void roles_end(void) {
  for (int i = 0; i < NROLA; i++) {
    Rola *r = &rola[i];
    if (!r->used) continue;
    if (r->hero || !r->vanish) { if (!(r->go && !r->hero)) r->used = 0; }
  }
  for (int i = 0; i < W.n; i++) { int k = akt_index(&W.ents[i]); if (k >= 0 && aktSp[k] >= 0 && W.ents[i].vis) rola_leave(&W.ents[i]); }
}
static void scene_end(void) {
  if (!Z.on) return;
  if (KX_ENV("KX_SCENA")) printf("[scena] koniec\n");
  Z.on = 0; Z.sp = Z.to = -1;
  kxd_end(&D);
  roles_end();
  if (Z.lastOk && Z.lastMap == W.map && car_player() < 0 && !g_fade) Z.blend = 0;
}
void scena_reset(void) { /* nowa mapa albo koniec gry: wskaźniki na postacie są nieważne */
  memset(rola, 0, sizeof rola); memset(&Rv, 0, sizeof Rv); ncast = 0; memset(&heroAn, 0, sizeof heroAn);
  for (int i = 0; i < NAKT; i++) aktSp[i] = -1;
  Z.on = 0; Z.blend = 1; Z.lastOk = 0; Z.manual = 0; pendManual = 0; Arr.e = NULL; rannySp = -1;
  if (D.clear) kxd_end(&D);
}
void scena_passenger(int sp) { passSp = sp; }
/* początek jazdy: aktor ze sceny zostaje kompanem, a gdy go nie było, czeka przy drzwiach pasażera */
void scena_companion(int sp, int car) {
  passSp = sp; int ty = sp_type(sp); if (ty < 0) return;
  float x = 0, z = 0;
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (akt_index(e) >= 0 && e->vis && !e->dead && e->htype == ty && dist2p(e) < 14 * 14) { x = e->x; z = e->z; akt_drop(e); break; } }
  if (car < 0 && !x && !z && !spot_near_hero(&x, &z, 2.2f)) return;
  kompan_meet(ty, car, x, z);
}
int scena_passenger_want(void) { return cars_is_captive() ? -1 : sp_type(passSp); }

/* ---------------------------------------------------------------- polecenia skryptu */
static Ent *who(const char *id, int *hero) {
  *hero = !strcmp(id, "hero") || !strcmp(id, "vincenzo");
  if (*hero) return NULL;
  if (ranny_talk_ent() && (!strcmp(id, "ranny") || (rannySp >= 0 && speaker_find(id) == rannySp))) return ranny_talk_ent();
  for (int i = 0; i < W.n; i++) { int k = akt_index(&W.ents[i]); if (k >= 0 && aktSp[k] >= 0 && W.ents[i].vis && !strcmp(W.ents[i].d->id, id)) return &W.ents[i]; }
  Ent *e = world_find_ent(id);
  if (e && e->vis) return e;
  int sp = speaker_find(id), ty = sp_type(sp); float bd = 1e9f; e = NULL;
  for (int i = 0; i < W.n; i++) { Ent *q = &W.ents[i]; if (is_human(q) && q->vis && !q->dead && q->htype == ty && ty >= 0 && dist2p(q) < bd) { bd = dist2p(q); e = q; } }
  return e;
}
/* obok kogoś albo czegoś, czego miejsca skrypt nie zna: @hero PRAWO PRZÓD (metry), @target = oparty o auto celu od strony bohatera */
int scena_rel(const char *at, float dx, float dz, float *x, float *z, float *ang) {
  if (!strcmp(at, "target")) {
    MisInfo q; mission_info(&q); CarInfo c; VehInfo v;
    if (cars_info(q.npc, &c) && (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz) < 50 * 50) {
      cars_spec(c.type, &v);
      float nx = sinf(c.ang), nz = cosf(c.ang), sg = nx * (W.px - c.x) + nz * (W.pz - c.z) >= 0 ? 1.0f : -1.0f; /* bok auta */
      for (int k = 0; k < 2; k++, sg = -sg) {
        *x = c.x + nx * sg * (v.L * 0.19f + 0.24f + dz) + cosf(c.ang) * dx; *z = c.z + nz * sg * (v.L * 0.19f + 0.24f + dz) - sinf(c.ang) * dx; *ang = atan2f(nx * sg, nz * sg);
        if (spot_free(*x, *z, 0.18f)) return 1;
      }
    }
    dx = 0; dz = 1.5f;
  }
  for (int k = 0; k < 12; k++) {
    float a = W.yaw + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 0.5f;
    *x = W.px + (sinf(a) * dz + cosf(a) * dx) * g_spaceK; *z = W.pz + (cosf(a) * dz - sinf(a) * dx) * g_spaceK; *ang = a + PI_F;
    if (spot_free(*x, *z, 0.2f)) return 1;
  }
  return 0;
}
void scena_actor(const char *id, int sp, float x, float z, float ang, const char *clip, int door) {
  int h; Ent *e = who(id, &h);
  if (h) return;
  float tx = x, tz = z;
  if (door && !nearest_door(x, z, &x, &z)) { x = tx; z = tz; door = 0; }
  if (!door && !e && g_render && g_fade < 90 && W.grace <= 0 && scena_seen(x, z) && (!clip || (strncmp(clip, "ranny", 5) && strcmp(clip, "sit_ground")))) { if (spot_unseen(&x, &z)) door = 2; else { x = tx; z = tz; } } /* wchodzi z ukrycia, nie wyrasta */
  if (e && akt_index(e) >= 0) { e->x = e->homeX = x; e->z = e->homeZ = z; e->ang = ang; Rola *r = rola_of(e, 1); int u = r->hero; memset(r, 0, sizeof *r); r->used = 1; r->hero = u; r->e = e; }
  else e = akt_new(sp, id, x, z, door ? atan2f(tx - x, tz - z) : ang);
  if (!e) return;
  Rola *r = rola_of(e, 1);
  if (door) { if (door == 1 || S.maps[W.map].interior) sfx_play(SFX_DOOR); rola_go(r, tx, tz, door == 2 && hypotf(tx - x, tz - z) > 6); if (door == 2) { r->face = 4; r->fx = ang; r->comes = 1; } }
  else { r->face = 4; r->fx = ang; }
  if (door == 2 && clip && clip[0]) r->then = human_clip(clip) + 1;
  else if (clip && clip[0]) { r->clip = human_clip(clip) + 1; r->clipT = 0; if (!r->clip && g_testdrv && human_clip("walk_normal") >= 0) printf("scena: brak klipu %s\n", clip); }
}
void scena_exit(const char *id) {
  if (!strcmp(id, "dead")) { for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->dead && e->d->type == ENT_MOB && (g_fade > 90 || (!ranny_zyje(&e->an) && !scena_seen(e->x, e->z)))) { e->vis = 0; e->taken = 1; ranni_forget(&e->an); } } return; } /* polegli znikają tylko poza kadrem */
  if (!strcmp(id, "all")) { for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (akt_index(e) < 0 || !e->vis) continue; if (live_view(e) && scena_seen(e->x, e->z)) { rola_leave(e); Rola *r = rola_of(e, 1); r->run = 1; } else akt_drop(e); } return; }
  int h; Ent *e = who(id, &h); if (!h && e) { if (akt_index(e) < 0) { Rola *r = rola_of(e, 1); r->vanish = 1; } rola_leave(e); } }
void scena_go(const char *id, float x, float z, int run) {
  int h; Ent *e = who(id, &h);
  if (!h && !e) return;
  if (h) manual();
  stand_up(e); rola_go(rola_of(e, 1), x, z, run);
}
void scena_goto(const char *id, const char *id2, int run) { /* podejdź do kogoś na odległość rozmowy */
  int h, h2; Ent *a = who(id, &h), *b = who(id2, &h2);
  if ((!h && !a) || (!h2 && !b)) return;
  float bx = h2 ? W.px : b->x, bz = h2 ? W.pz : b->z, ax = h ? W.px : a->x, az = h ? W.pz : a->z, an = atan2f(ax - bx, az - bz);
  for (int k = 0; k < 14; k++) {
    float q = an + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 0.35f, x = bx + sinf(q) * 1.1f * g_spaceK, z = bz + cosf(q) * 1.1f * g_spaceK;
    if (!spot_free(x, z, 0.2f)) continue;
    scena_go(id, x, z, run);
    Rola *r = rola_of(a, 1); if (h2) r->face = 3; else { r->face = 2; r->fe = b; }
    return;
  }
}
void scena_place(const char *id, float x, float z, float ang) {
  int h; Ent *e = who(id, &h);
  if (h) { W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = world_ground(x, z); W.yaw = ang; W.pitch = 0; W.seated = 0; manual(); memset(&heroAn, 0, sizeof heroAn); return; }
  if (e) { e->x = x; e->z = z; e->ang = ang; memset(&e->an, 0, sizeof e->an); Rola *r = rola_of(e, 1); r->go = 0; r->face = 4; r->fx = ang; }
}
void scena_act(const char *id, const char *clip, int once, int prop) {
  int h; Ent *e = who(id, &h);
  if (!h && !e) return;
  Rola *r = rola_of(e, 1);
  r->clip = clip && strcmp(clip, "off") ? human_clip(clip) + 1 : 0; r->clipT = 0; r->once = once; r->prop = prop;
  if (clip && strcmp(clip, "off") && !r->clip && g_testdrv && human_clip("walk_normal") >= 0) printf("scena: brak klipu %s\n", clip);
}
void scena_turn(const char *id, const char *to, float ang) {
  int h, h2 = 0; Ent *e = who(id, &h), *b = to ? who(to, &h2) : NULL;
  if (!h && !e) return;
  Rola *r = rola_of(e, 1);
  if (h2) r->face = 3; else if (b) { r->face = 2; r->fe = b; } else { r->face = 4; r->fx = ang; }
  if (h) manual();
}
int scena_walking(void) { for (int i = 0; i < NROLA; i++) if (rola[i].used && rola[i].go && !rola[i].vanish) return 1; return 0; }
void scena_finish_walks(void) {
  for (int i = 0; i < NROLA; i++) {
    Rola *r = &rola[i];
    if (!r->used || !r->go || r->vanish) continue;
    if (r->hero) { W.px = W.ppx = r->tx; W.pz = W.ppz = r->tz; W.gy = world_ground_at(W.px, W.gy, W.pz); } else { r->e->x = r->tx; r->e->z = r->tz; r->e->moving = 0; }
    r->go = 0;
  }
}

/* ---------------------------------------------------------------- wstawki: pokaż auto, wrogów, miejsce, postać */
static void rv_start(float dur, const char *cap) {
  int keep = Rv.on; (void)keep;
  Rv.on = 1; Rv.t = 0; Rv.dur = dur; Rv.e = NULL; Rv.car = -1; Rv.kind = 0;
  snprintf(Rv.cap, sizeof Rv.cap, "%s", cap ? cap : "");
  if (cap && !strcmp(cap, H.objective)) hud_goal_seen();
  if (!D.clear) kxd_init(&D, clear_ray, NULL);
  if (!Z.on) ncast = 0;
  if (!Z.on || !kxd_active(&D)) { kxd_begin(&D, g_spaceK); D.ceil = room_ceil(); camOwnCar = 0; }
  heroX = W.px; heroZ = W.pz;
}
int scena_show_car(int car, const char *cap, float dur) {
  CarInfo c; VehInfo v;
  if (g_autoplay || !cars_info(car, &c) || (c.x - W.px) * (c.x - W.px) + (c.z - W.pz) * (c.z - W.pz) > 60 * 60) return 0;
  cars_spec(c.type, &v);
  rv_start(dur, cap); Rv.car = car;
  float f = atan2f(cosf(c.ang), -sinf(c.ang)); /* kierunek maski jako yaw */
  float side = sinf(f + 0.65f) * (W.px - c.x) + cosf(f + 0.65f) * (W.pz - c.z) >= sinf(f - 0.65f) * (W.px - c.x) + cosf(f - 0.65f) * (W.pz - c.z) ? 0.65f : -0.65f;
  camOwnCar = 1; /* tylko to auto: reszta i tak rzadko zasłania */
  kxd_object(&D, v3(c.x, c.y, c.z), v.L + 0.2f, 0.75f, f + side, KXD_OBJ_LOW, KXD_ORBIT, 1);
  kxd_move(&D, KXD_ORBIT, side > 0 ? 1.1f : -1.1f);
  return 1;
}
int scena_show_place(float x, float z, float r, int level, int move, const char *cap, float dur) {
  if (g_autoplay) return 0;
  float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz);
  if (S.maps[W.map].city && d > 20) city_stream(x, z, 1);
  rv_start(dur, cap); Rv.kind = 1;
  camOwnCar = 0;
  kxd_object(&D, v3(x, world_ground(x, z), z), r, 1.0f, atan2f(-dx, -dz), level, move, 1);
  return 1;
}
int scena_show_ents(Ent **e, int n, const char *cap, float dur, int kind) {
  if (g_autoplay || n <= 0) return 0;
  float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
  for (int i = 0; i < n; i++) { x0 = fminf(x0, e[i]->x); x1 = fmaxf(x1, e[i]->x); z0 = fminf(z0, e[i]->z); z1 = fmaxf(z1, e[i]->z); }
  float cx = (x0 + x1) * 0.5f, cz = (z0 + z1) * 0.5f, r = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)) * 0.5f;
  rv_start(dur, cap); Rv.kind = kind; Rv.freeze = 1; camOwnCar = 0;
  if (n == 1 || r < 0.4f) { /* jedna osoba: zwykły portret filmowy */
    int i = cast_add(C_ENT, e[0]);
    for (int k = 0; k < ncast; k++) cast_pos(k);
    D.axis = 0; if (i >= 0) kxd_cut(&D, KXD_MED, act, ncast, i, -1); Rv.e = e[0];
  } else kxd_object(&D, v3(cx, world_ground(cx, cz), cz), fminf(r + 0.5f, 3.6f * g_spaceK), 0.9f, atan2f(W.px - cx, W.pz - cz), KXD_OBJ_EYE, KXD_PUSH, 1);
  return 1;
}
int scena_show_enemies(const char *cap) {
  Ent *e[24]; int n = 0; float bd = 1e9f; Ent *b = NULL;
  for (int i = 0; i < W.n && n < 24; i++) { Ent *q = &W.ents[i]; if (q->vis && !q->dead && q->hostile && !q->cop && dist2p(q) < 30) { if (q->spawnT <= 0 && dist2p(q) < bd) { bd = dist2p(q); b = q; } e[n++] = q; } }
  if (!n) return 0;
  if (!b) b = e[0];
  int m = 0; for (int i = 0; i < n; i++) if ((e[i]->x - b->x) * (e[i]->x - b->x) + (e[i]->z - b->z) * (e[i]->z - b->z) < 16 * g_spaceK) e[m++] = e[i]; /* najbliższa grupka */
  return scena_show_ents(e, m, cap, 1.7f, 2);
}
int scena_shot(const char *what, int level, int move, float dur, const char *cap, float x, float z, int size) {
  if (g_autoplay) return 0;
  if (!strcmp(what, "car")) { MisInfo q; mission_info(&q); return scena_show_car(q.car, cap, dur); }
  if (!strcmp(what, "target")) { MisInfo q; mission_info(&q); return scena_show_car(q.npc, cap, dur); }
  if (!strcmp(what, "enemies")) { int r = scena_show_enemies(cap); if (r) Rv.dur = dur; return r; }
  if (what[0] == '@') { int r = scena_show_place(x, z, size == 1 ? 1.0f : size == 3 ? 5.5f : 2.6f, level, move, cap, dur); return r; }
  int h; Ent *e = who(what, &h);
  if (!h && !e) return 0;
  if (!Z.on) scene_begin();
  rv_start(dur, cap);
  int i = h ? cast_add(C_HERO, NULL) : cast_add(C_ENT, e);
  if (i < 0) return 1;
  for (int k = 0; k < ncast; k++) cast_pos(k);
  static const int K[4] = {KXD_CLOSE, KXD_CLOSE, KXD_MED, KXD_LOW};
  D.axis = 0;
  kxd_cut(&D, size == 4 ? KXD_BACK : size == 5 ? KXD_HIGH : K[CLAMP(size, 0, 3)], act, ncast, i, -1);
  kxd_move(&D, move, 1);
  return 1;
}

/* ---------------------------------------------------------------- krok logiki */
static void turn(float *a, float want, float sp) { float d = want - *a; while (d > PI_F) d -= 2 * PI_F; while (d < -PI_F) d += 2 * PI_F; *a += CLAMP(d * 0.16f, -sp, sp); }
static void card_step(void);
static void rola_step(Rola *r) {
  float *x = r->hero ? &W.px : &r->e->x, *z = r->hero ? &W.pz : &r->e->z, *ang = r->hero ? &W.yaw : &r->e->ang;
  if (!r->hero && r->vanish && akt_index(r->e) < 0) { r->gone += 1 / 60.0f; if (r->gone > 1.5f && ((int)(r->gone * 60)) % 20 == 0 && !scena_seen(r->e->x, r->e->z)) { r->e->vis = 0; r->e->moving = 0; r->used = 0; return; } }
  int fixed = r->hero ? W.seated : (r->e->atTable || r->e->d->lie || r->e->dead);
  r->clipT += 1 / 60.0f;
  if (r->clip && r->once && r->clipT > human_clip_dur(r->clip - 1) - 0.05f) r->clip = 0;
  if (r->go && !fixed) {
    float gx = r->tx, gz = r->tz;
    if (r->ip < r->np) { gx = r->path[r->ip * 2] + 0.5f; gz = r->path[r->ip * 2 + 1] + 0.5f; if (r->ip + 1 >= r->np || line_free(*x, *z, r->tx, r->tz)) { gx = r->tx; gz = r->tz; r->ip = r->np; } }
    float dx = gx - *x, dz = gz - *z, d = sqrtf(dx * dx + dz * dz), sp = (r->run ? 0.036f : !r->hero && r->e->limp ? 0.0075f : 0.0128f) * g_spaceK;
    if (d < sp * 1.5f || (r->ip < r->np && d < 0.3f)) {
      if (r->ip < r->np) r->ip++;
      else {
        r->go = 0; if (!r->hero) r->e->moving = 0; if (r->then) { r->clip = r->then; r->then = 0; r->clipT = 0; }
        if (r->comes && !r->vanish) { r->comes = 0; if (akt_index(r->e) < 0) { r->e->homeX = r->tx; r->e->homeZ = r->tz; r->e->ang = r->face == 4 ? r->fx : r->e->ang; r->used = 0; return; } }
        if (r->vanish) { /* znika za drzwiami albo za rogiem; na oczach gracza idzie dalej */
          if (!S.maps[W.map].interior && scena_seen(r->e->x, r->e->z)) { if (++r->legs < 40) rola_leave(r->e); return; }
          if (akt_index(r->e) >= 0) { if (!S.maps[W.map].city) akt_drop(r->e); } else r->e->vis = 0;
        }
        return;
      }
    }
    float ox = *x, oz = *z;
    turn(ang, atan2f(dx, dz), 0.11f);
    if (d > 1e-4f) { *x += dx / d * sp; *z += dz / d * sp; }
    if (r->hero) { W.gy = world_ground_at(W.px, W.gy, W.pz); heroMoveT = r->run ? 2 : 1; } else r->e->moving = 1;
    r->slow = fabsf(*x - ox) + fabsf(*z - oz) < sp * 0.3f ? r->slow + 1 : 0;
    return;
  }
  if (!r->hero && !fixed) r->e->moving = 0;
  if (fixed) return;
  if (r->face == 1) turn(ang, atan2f(r->fx - *x, r->fz - *z), 0.09f);
  else if (r->face == 2 && r->fe) turn(ang, atan2f(r->fe->x - *x, r->fe->z - *z), 0.09f);
  else if (r->face == 3 && !r->hero) turn(ang, atan2f(W.px - *x, W.pz - *z), 0.09f);
  else if (r->face == 4) turn(ang, r->fx, 0.09f);
}
void scena_tick(void) {
  Z.sayT += 1 / 60.0f; heroMoveT = 0;
  if (Arr.e) { /* doszedł (albo nie może): teraz mówi */
    Rola *r = rola_of(Arr.e, 0); Arr.t += 1 / 60.0f;
    if (!Arr.e->vis || !r || !r->go || Arr.t > 8 || dist2p(Arr.e) < 1.5f * g_spaceK || !script_blocking()) { Arr.e = NULL; if (Z.on && script_blocking()) scena_line(Arr.sp, Arr.to, Arr.text, Arr.chars); }
  }
  card_step();
  if (Rv.on) {
    Rv.t += 1 / 60.0f;
    CarInfo c; if (Rv.car >= 0 && cars_info(Rv.car, &c)) kxd_follow(&D, v3(c.x, c.y, c.z));
    if (Rv.t >= Rv.dur || (Rv.t > 0.35f && (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.click || in.pressed[BTN_FIRE] || in.pressed[BTN_B]))) {
      Rv.on = 0; in.pressed[BTN_A] = in.pressed[BTN_JUMP] = in.pressed[BTN_FIRE] = in.pressed[BTN_B] = 0; in.click = 0;
      if (!Z.on) { kxd_end(&D); Z.blend = 1; }
    }
  }
  if (g_headless && scena_on() && kxd_active(&D)) { for (int i = 0; i < ncast; i++) cast_pos(i); kxd_update(&D, act, ncast, 1 / 60.0f); } /* scenorys rysuje co którąś klatkę */
  { static int idle; idle = script_blocking() ? 0 : idle + 1; if (Z.on && idle > 5) scene_end(); } /* klatka przerwy między poleceniami to jeszcze nie koniec sceny */
  for (int i = 0; i < NROLA; i++) if (rola[i].used) rola_step(&rola[i]);
  for (int i = 0; i < W.n; i++) { /* aktorzy, którzy odeszli */
    Ent *e = &W.ents[i]; int k = akt_index(e);
    if (k < 0 || aktSp[k] < 0) continue;
    Rola *r = rola_of(e, 0);
    if (!r || !r->vanish) { aktGone[k] = 0; continue; }
    aktGone[k] += 1 / 60.0f;
    float d = dist2p(e);
    if (!script_blocking() && ((aktGone[k] > 2 && !scena_seen(e->x, e->z)) || d > 34 || (aktGone[k] > 60 && d > 14))) akt_drop(e);
  }
  if (car_player() < 0 && !script_active()) passSp = -1;
  if (Z.blend < 1) Z.blend += 1 / 60.0f / 0.42f;
}

/* ---------------------------------------------------------------- kamera i wygląd postaci w scenie */
int scena_cam(RCam *cam) { /* cam na wejściu: zwykły widok gracza; 1 = scena przejęła kamerę */
  static float lastT; float dt = g_time - lastT; lastT = g_time;
  int sub = 1; if (dt < 0 || dt > 1.5f) dt = 1 / 60.0f; else if (dt > 0.05f) { sub = (int)(dt * 25) + 1; dt /= sub; }
  RCam eye = *cam;
  if (mission_cam(cam)) { Z.last = *cam; Z.lastOk = 1; Z.lastMap = W.map; Z.key = 0; return 1; }
  if (scena_on() && kxd_active(&D)) {
    for (int i = 0; i < ncast; i++) cast_pos(i);
    if (!g_headless) while (sub--) kxd_update(&D, act, ncast, dt);
    kxd_camera(&D, cam);
    float str = D.kind == KXD_CLOSE || D.kind == KXD_OTS || D.kind == KXD_PROFILE || D.kind == KXD_EYES ? 0.95f : D.kind == KXD_MED ? 0.8f : D.kind == KXD_LOW ? 0.55f : D.kind == KXD_OBJ ? 0.42f : 0.3f;
    r_dof(kxd_focus(&D), str);
    Z.last = *cam; Z.lastOk = 1; Z.lastMap = W.map; Z.key = 1;
    return 1;
  }
  Z.key = 0;
  if (Z.blend < 1 && Z.lastOk && !g_autoplay) { /* płynny powrót do oczu bohatera, o ile nic nie stoi na drodze */
    float k = CLAMP(Z.blend, 0, 1), dy = eye.yaw - Z.last.yaw; k = k * k * (3 - 2 * k);
    float dx = eye.pos.x - Z.last.pos.x, dz = eye.pos.z - Z.last.pos.z;
    if (dx * dx + dz * dz > 25 || clear_ray(NULL, Z.last.pos, eye.pos) < 0.5f) { Z.blend = 1; Z.lastOk = 0; return 0; }
    while (dy > PI_F) dy -= 2 * PI_F;
    while (dy < -PI_F) dy += 2 * PI_F;
    if (fabsf(dy) > 2.2f) { Z.blend = 1; Z.lastOk = 0; return 0; }
    cam->pos = v3add(Z.last.pos, v3mul(v3sub(eye.pos, Z.last.pos), k)); cam->yaw = Z.last.yaw + dy * k; cam->pitch = Z.last.pitch + (eye.pitch - Z.last.pitch) * k; cam->fov = Z.last.fov + (eye.fov - Z.last.fov) * k;
    return 1;
  }
  Z.lastOk = 0;
  return 0;
}
void scena_lights(void) { /* miękkie światło na twarz, gdy wokół ciemno */
  if (!Z.key || !kxd_active(&D) || D.subj < 0) return;
  V3 p = act[D.subj].p; p.y += act[D.subj].eye;
  float K = g_spaceK, dx = (g_camPos.x - p.x) / K, dz = (g_camPos.z - p.z) / K, l = sqrtf(dx * dx + dz * dz) + 1e-4f, k = S.maps[W.map].interior ? 0.34f : 0.10f + 0.62f * g_nightK;
  dx /= l; dz /= l;
  r_light(p.x + (dx * 0.55f + dz * 0.55f) * K, p.y + 0.42f, p.z + (dz * 0.55f - dx * 0.55f) * K, 1.05f * k, 0.88f * k, 0.66f * k, 1.7f);
}
/* spojrzenie i mowa; e = NULL to bohater */
/* mimika w rozmowie: mówiący ma minę do słów i usta do liter, słuchacz reaguje słabiej i po chwili */
static void mina(int me, HumanPose *p) {
  if (me < 0) return;
  if (me == Z.sp && !Z.voice) {
    int on = Z.sayT < Z.sayLen; p->talk = on ? 1.0f : 0.01f;
    if (on && Z.txt) { p->say = Z.txt; p->sayAt = (float)Z.txt0 + (float)Z.txtN * fminf(Z.sayT / (Z.sayLen - 0.3f), 1); }
    if (Z.mood && !p->mood) { p->mood = Z.mood; p->moodK = Z.moodK; }
  } else if (Z.mood && !p->mood && Z.sayT > 0.5f && (me == Z.to || me == 0)) {
    static const signed char RE[KXF_MOODS] = {[KXF_HAPPY] = KXF_HAPPY, [KXF_LAUGHING] = KXF_HAPPY, [KXF_ANGRY] = KXF_DOUBT, [KXF_SAD] = KXF_SAD, [KXF_FEAR] = KXF_SURPRISE, [KXF_PAIN] = KXF_SAD, [KXF_SURPRISE] = KXF_DOUBT, [KXF_DISGUST] = KXF_DOUBT, [KXF_DOUBT] = KXF_NEUTRAL, [KXF_SMUG] = KXF_DOUBT, [KXF_TIRED] = KXF_SAD};
    if (RE[Z.mood]) { p->mood = RE[Z.mood]; p->moodK = Z.moodK * 0.55f * fminf((Z.sayT - 0.5f) / 0.4f, 1) + 0.02f; }
  }
}
static void pose_common(const Ent *e, HumanPose *p, float x, float z, float eyeY) {
  int me = -1;
  for (int i = 0; i < ncast; i++) if (e ? cast[i].e == e && cast[i].kind == C_ENT : cast[i].kind == C_HERO) me = i;
  if (!Z.on || me < 0 || !scena_on()) return;
  int tgt = me == Z.sp ? Z.to : Z.sp;
  if (tgt >= 0 && tgt != me) {
    V3 q = act[tgt].p; float dx = q.x - x, dz = q.z - z;
    if (dx * dx + dz * dz < 36 * g_spaceK * g_spaceK) { p->look = 1; p->lx = q.x; p->lz = q.z; p->ly = (q.y + act[tgt].eye - eyeY) * 1.0f; }
  }
  if (p->anim == AN_IDLE) { /* w zbliżeniu spokojne ręce, w szerszym planie pełna gestykulacja; słuchacz stoi i słucha */
    static short ck[6]; static int got;
    if (!got && human_clip("walk_normal") >= 0) { got = 1; static const char *const N[6] = {"talk_calm", "idle_strong", "idle_shift", "arms_cross", "talk_explain", "talk_teach"}; for (int i = 0; i < 6; i++) ck[i] = (short)human_clip(N[i]); }
    int ty = e ? e->htype : hero_type(), g = human_group(ty), lady = g == HG_LADY || g == HG_OLDLADY || g == HG_KID;
    if (me == Z.sp && !Z.voice && Z.sayT < Z.sayLen + 0.5f) {
      int wide = D.kind == KXD_TWO || D.kind == KXD_WIDE || D.kind == KXD_LOW || D.kind == KXD_HIGH;
      if (!got || lady || (wide && Z.sayLen > 3)) p->anim = AN_TALK; else { p->anim = AN_CLIP; p->clip = ck[0]; }
    } else if (got && !lady) { p->anim = AN_CLIP; p->clip = ck[1 + (e ? ty % 5 == 3 && g == HG_TOUGH ? 2 : ty % 2 : 0)]; }
  }
  if (p->anim == AN_SIT && !p->clip) { /* rozmówca przy stole siedzi prosto, z głową do góry */
    int ty = e ? e->htype : hero_type(), g = human_group(ty), c = human_clip(g == HG_LADY || g == HG_OLDLADY ? "sit_cross2" : "sit_cross");
    if (c > 0) p->clip = c;
  }
  mina(me, p);
}
void scena_pose(const Ent *e, HumanPose *p) {
  if (ranny_pose(&e->an, p)) { if (Z.on) { int me = -1; for (int i = 0; i < ncast; i++) if (cast[i].kind == C_ENT && cast[i].e == e) me = i; mina(me, p); } return; }
  if (e->limp && !e->dead) { static HumanStyle st; static int w[3]; if (!w[1]) { w[1] = human_clip("walk_belly"); w[2] = human_clip("walk_drag"); } human_style(e->htype, 0, &st); if (w[e->limp] > 0) st.walk = (short)w[e->limp]; st.mirror = 0; p->style = &st; }
  Rola *r = rola_of(e, 0);
  if (r && r->go && !e->dead) p->anim = r->run ? AN_RUN : AN_WALK;
  else if (r && r->clip && !e->dead) { p->anim = AN_CLIP; p->clip = r->clip - 1; if (r->once) p->clipT = fmaxf(r->clipT, 0.001f); }
  if (r && r->prop) p->prop = r->prop;
  if (Z.on && !e->dead) {
    if (p->anim == AN_TALK) p->anim = AN_IDLE; /* mówi tylko ten, kogo teraz słychać */
    pose_common(e, p, e->x, e->z, world_ground(e->x, e->z) + e->lift + eye_of(e->htype));
  }
}
void scena_hero_draw(void) { /* w ujęciach z zewnątrz widać bohatera */
  if (!(scena_on() || (mission_cam_on() && script_blocking())) || car_player() >= 0 || W.ride || hero_type() < 0) return;
  HumanPose p; memset(&p, 0, sizeof p);
  Rola *r = rola_of(NULL, 0);
  p.t = g_time; p.st = &heroAn; p.anim = W.seated ? AN_SIT : AN_IDLE;
  if (r && r->go) p.anim = r->run ? AN_RUN : AN_WALK;
  else if (r && r->clip) { p.anim = AN_CLIP; p.clip = r->clip - 1; if (r->once) p.clipT = fmaxf(r->clipT, 0.001f); }
  if (r) p.prop = r->prop;
  float g = world_ground_at(W.px, W.gy, W.pz) + (W.seated ? W.seatEye - 0.59f : 0);
  pose_common(NULL, &p, W.px, W.pz, g + 0.78f);
  if (patrol_cuffed()) { p.anim = AN_CLIP; p.clip = human_clip("hands_back"); p.clipT = 0; p.prop = 0; } /* skuty: ręce za plecami przez całą rozmowę */
  human_draw(hero_type(), W.px, g, W.pz, W.yaw, &p, 0);
}
float scena_seat_talk(int seat) { int k = seat ? C_SEAT : C_HERO; return Z.on && Z.sp >= 0 && cast[Z.sp].kind == k && Z.sayT < Z.sayLen ? 1.0f : 0; }

/* ---------------------------------------------------------------- napisy */
static struct { char t1[80], t2[120]; int done; } cardQ[4]; static int ncard;
void scena_card(const char *t1, const char *t2, int done) { /* kolejka: „zadanie wykonane” najpierw, potem tytuł następnego */
  if (g_autoplay || ncard >= 4) return;
  snprintf(cardQ[ncard].t1, sizeof cardQ[0].t1, "%s", t1 ? t1 : ""); snprintf(cardQ[ncard].t2, sizeof cardQ[0].t2, "%s", t2 ? t2 : ""); cardQ[ncard++].done = done;
}
static void card_step(void) {
  static float lastSay; if (script_blocking()) lastSay = 0; else lastSay += 1 / 60.0f;
  if (Card.t > 0) { Card.t -= 1 / 60.0f; return; }
  if (!ncard || g_fade > 40 || (cardQ[0].done && ncard < 2 && lastSay < 0.5f)) return; /* wynik poczeka na koniec rozmowy */
  memcpy(Card.t1, cardQ[0].t1, sizeof Card.t1); memcpy(Card.t2, cardQ[0].t2, sizeof Card.t2); Card.done = cardQ[0].done;
  memmove(cardQ, cardQ + 1, sizeof cardQ[0] * (size_t)--ncard);
  Card.t = Card.done ? 4.6f : 6.2f; if (Card.done) sfx_play(SFX_LEVEL);
}
int scena_card_on(void) { return Card.t > 0.6f || ncard; }
void scena_draw_ui(void) {
  if (Rv.on && Rv.cap[0]) { /* podpis wstawki: co zrobić */
    float a = kxu_out(CLAMP(Rv.t / 0.4f, 0, 1)) * CLAMP((Rv.dur - Rv.t) / 0.25f, 0, 1);
    char ln[2][256]; int n = d2_wrap(FONT_SERIF, 34, Rv.cap, 980, ln, 2);
    kxu_caps_c(FONT_BOLD, 14, UI_W / 2, 556, Rv.kind == 2 ? "Uwaga" : "Cel", 0.3f, kxu_a(Rv.kind == 2 ? UI_RED : UI_GOLD, a));
    for (int i = 0; i < n; i++) d2_text_c(FONT_SERIF, 34, UI_W / 2, 578 + i * 40, ln[i], kxu_a(0xFFFFF4DC, a));
  }
  if (Card.t > 0 && g_fade < 200) {
    int small = Card.done && scena_on(); /* w trakcie rozmowy z boku, żeby nie zasłaniać twarzy */
    float D0 = Card.done ? 4.6f : 6.2f, t = D0 - Card.t, a = CLAMP(t / 0.5f, 0, 1) * CLAMP(Card.t / 0.6f, 0, 1), e = kxu_out(CLAMP(t / 0.8f, 0, 1));
    if (Card.done && !small) {
      float w = 520 * e;
      kxu_soft(UI_W / 2 - 330, 150, 660, 128, 0.72f * a);
      kxu_caps_c(FONT_BOLD, 15, UI_W / 2, 168, "Zadanie wykonane", 0.34f, kxu_a(UI_GOLD, a));
      d2_text_c(FONT_SERIF, 46, UI_W / 2, 190, Card.t1, kxu_a(0xFFFFF4DC, a));
      d2_hgrad(UI_W / 2 - w / 2, 250, w / 2, 1.5f, 0x00D8B26A, kxu_a(UI_GOLD, a)); d2_hgrad(UI_W / 2, 250, w / 2, 1.5f, kxu_a(UI_GOLD, a), 0x00D8B26A);
      if (Card.t2[0]) d2_text_c(FONT_SANS, 19, UI_W / 2, 256, Card.t2, kxu_a(UI_CREAM, a));
    } else {
      float x = 64 - 26 * (1 - e), y = 96, w = d2_text_w(FONT_SERIF, 50, Card.t1);
      kxu_soft(x - 24, y - 12, fmaxf(w, d2_text_w(FONT_SANS, 20, Card.t2)) + 60, 116, 0.6f * a);
      if (small) { kxu_caps(FONT_BOLD, 14, x + 1, y - 16, "Zadanie wykonane", 0.3f, kxu_a(UI_GOLD, a)); }
      d2_text_sh(FONT_SERIF, 50, x, y, Card.t1, kxu_a(0xFFFFF1CC, a));
      d2_hgrad(x, y + 62, (w + 40) * e, 1.8f, kxu_a(UI_GOLD, a), 0x00D8B26A);
      d2_text_sh(FONT_SANS, 20, x + 1, y + 72, Card.t2, kxu_a(UI_CREAM, a));
    }
  }
}
