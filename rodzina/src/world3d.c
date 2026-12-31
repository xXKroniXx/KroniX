/* Świat 3D: logika mapy (kolizje, encje, ruch gracza FPP, interakcja, drzwi, zdarzenia)
 * oraz rysowanie sceny przez renderer GPU (geometria z city.c, postacie z human.c). */
#include "lokale.h"
#include "engine.h"
#include "kolej.h"
#include "tramwaj.h"
#include "kx_ui.h"
#include "kx_weather.h"
#include "kx_prof.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include "kx_water.h"

static Ent entsA[MAX_ENTS], entsB[MAX_ENTS]; /* ludzie bieżącego miejsca i ci po drugiej stronie drzwi */
World W = {.ents = entsA};

static MapDef *M(void) { return &S.maps[W.map]; }
int tile_at(int x, int z) {
  MapDef *m = M();
  if (x < 0 || z < 0 || x >= m->w || z >= m->h) return 'x';
  return TL(m, x, z);
}

int world_solid_at(float x, float z) { return tile_solid(tile_at((int)floorf(x), (int)floorf(z))); }

int world_los(float x0, float z0, float x1, float z1) {
  float dx = x1 - x0, dz = z1 - z0;
  float d = sqrtf(dx * dx + dz * dz);
  int steps = (int)(d * 6) + 1;
  for (int i = 1; i < steps; i++) {
    float t = (float)i / steps; int tx = (int)floorf(x0 + dx * t), tz = (int)floorf(z0 + dz * t);
    if (tx == (int)floorf(x1) && tz == (int)floorf(z1)) continue; /* cel stoi na meblu (sejf w regale) */
    if (tile_blocks_sight(tile_at(tx, tz))) return 0;
  }
  return 1;
}
int world_los_low(float x0, float z0, float x1, float z1) {
  float dx = x1 - x0, dz = z1 - z0;
  float d = sqrtf(dx * dx + dz * dz);
  int steps = (int)(d * 6) + 1;
  for (int i = 1; i < steps; i++) {
    float t = (float)i / steps;
    if (tile_solid(tile_at((int)floorf(x0 + dx * t), (int)floorf(z0 + dz * t)))) return 0;
  }
  return 1;
}

/* ---------------------------------------------------------------- encje */
static int ent_cond(EntDef *d) {
  for (int k = 0; k < 3; k++)
    if (d->condVar[k] >= 0) {
      int v = H.vars[d->condVar[k]] != 0;
      if (d->condNeg[k] ? v : !v) return 0;
    }
  return 1;
}
static int event_var(EntDef *d) {
  char name[48];
  snprintf(name, sizeof name, "_ev_%s_%d_%d", M()->id, d->x, d->y);
  return var_find(name, 1);
}

void world_refresh_visibility(void) {
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->d || (e->cop && !e->vis)) continue; /* policjant siedzi w radiowozie */
    int prev = e->vis;
    e->vis = ent_cond(e->d) && (!e->dead || e->d->type == ENT_MOB) && !e->taken;
    if (e->d->type == ENT_NPC && W.time > 0) { if (e->vis && !prev) scena_comes(e); else if (e->vis && prev) scena_stays(e); else if (prev && !e->vis && !e->dead && !e->taken) e->vis = scena_goes(e); }
    if (e->d->type == ENT_EVENT && e->d->once) {
      int v = event_var(e->d);
      if (v >= 0 && H.vars[v]) e->vis = 0;
    }
    if (e->d->type == ENT_MOB && e->vis && !prev && !e->hostile) {
      int ed = enemy_find(e->d->enemies);
      e->enemyDef = ed;
      e->hostile = !e->d->ally;
      e->ally = e->d->ally;
      e->hp = e->maxhp = ed >= 0 ? S.enemies[ed].hp : 30;
      e->state = 0;
    }
  }
}

Ent *world_find_ent(const char *id) {
  for (int i = 0; i < W.n; i++)
    if (W.ents[i].d && !strcmp(W.ents[i].d->id, id)) return &W.ents[i];
  return NULL;
}

/* ---------------------------------------------------------------- znacznik celu */
void world_marker_set(int map, int x, int y, const char *npcId) {
  int t = 0, mx = 0, my = 0, mm = -1;
  if (npcId) {
    /* NPC: najpierw widoczny wariant (spełnione warunki), potem dowolny */
    for (int pass = 0; pass < 2 && mm < 0; pass++)
      for (int i = 0; i < S.nmaps && mm < 0; i++)
        for (int k = 0; k < S.maps[i].nents; k++) {
          EntDef *d = &S.maps[i].ents[k];
          if (strcmp(d->id, npcId) || (pass == 0 && !ent_cond(d))) continue;
          mm = i; mx = d->x; my = d->y; t = 2;
          break;
        }
    if (mm < 0) fprintf(stderr, "znacznik: brak NPC '%s'\n", npcId);
  } else if (map >= 0) { mm = map; mx = x; my = y; t = 1; }
  H.vars[var_find("_CEL_T", 1)] = t;
  H.vars[var_find("_CEL_M", 1)] = mm;
  H.vars[var_find("_CEL_X", 1)] = mx;
  H.vars[var_find("_CEL_Y", 1)] = my;
  H.vars[var_find("_CEL_E", 1)] = 0;
  if (npcId) for (int i = 0; i < S.nmaps; i++) for (int k = 0; k < S.maps[i].nents; k++)
    if (!strcmp(S.maps[i].ents[k].id, npcId)) { H.vars[var_find("_CEL_E", 1)] = i * 1000 + k + 1; i = S.nmaps; break; }
}

int world_marker_pos(float *x, float *z) {
  if (mission_marker(x, z)) return 1;
  int t = H.vars[var_find("_CEL_T", 1)];
  if (!t) return 0;
  int mm = H.vars[var_find("_CEL_M", 1)];
  float tx = H.vars[var_find("_CEL_X", 1)] + 0.5f, tz = H.vars[var_find("_CEL_Y", 1)] + 0.5f;
  if (mm == W.map) {
    if (t == 2) { /* żywy NPC na tej mapie */
      int e = H.vars[var_find("_CEL_E", 1)] - 1;
      if (e >= 0) for (int i = 0; i < W.n; i++) if (W.ents[i].d == &S.maps[e / 1000].ents[e % 1000]) { tx = W.ents[i].x; tz = W.ents[i].z; break; }
    }
    *x = tx; *z = tz;
    return 1;
  }
  /* cel na innej mapie: drzwi prowadzące do niej, a z wnętrza — wyjście */
  float best = 1e9f;
  int found = 0;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (e->d->type != ENT_WARP || e->d->toMap < 0 || !e->vis) continue;
    float d = (e->d->toMap == mm ? 0 : 1000) + fabsf(e->x - W.px) + fabsf(e->z - W.pz);
    if (d < best) { best = d; *x = e->x; *z = e->z; found = 1; }
  }
  return found;
}

static float dir_angle(int dir) {
  return dir == DIR_DOWN ? 0.0f : dir == DIR_UP ? PI_F : dir == DIR_RIGHT ? PI_F * 0.5f : -PI_F * 0.5f;
}

static EntDef spawnDefs[32];
static int nspawn;
int crew_fpp(void);
/* krok bohatera: w kałuży chlupie i pryska */
static void hero_step(float k) {
  float p = M()->interior ? 0 : fmaxf(r_puddle_at(W.px, W.pz), plyw_wade() > 0.01f ? 0.5f + 0.5f * plyw_wade() : 0), sp = sqrtf(W.vx * W.vx + W.vz * W.vz);
  if (plyw_wade() > 0.01f) kxwa_ring(W.px, W.pz, 0.25f + 0.5f * plyw_wade());
  sfx_play(p > 0.3f ? SFX_WETSTEP : SFX_STEP); if (p <= 0.3f && plyw_soak() > 0) sfx_play_pan(SFX_WETSTEP, 0.45f * plyw_soak() / 1500.0f, 0);
  if (p > 0.3f) splash_at(W.px + W.vx * 0.06f, W.gy, W.pz + W.vz * 0.06f, W.vx * 0.3f, W.vz * 0.3f, 0.10f * k + 0.05f * sp);
}

extern KxWeather g_wx;
static void world_audio_ambience_only(void) {
  MapDef *m = M();
  Region *g = W.region >= 0 ? &S.regions[W.region] : NULL;
  int amb = g && g->ambient ? g->ambient : m->ambient ? m->ambient : m->interior ? AMB_ROOM : AMB_STREET;
  float rain = g_rainK * (m->interior ? 0.55f : 1.0f); /* pod dachem słychać stłumiony szum */
  audio_ambience(amb, rain, amb == AMB_CHURCH || amb == AMB_WAREHOUSE ? 2 : m->interior ? 1 : 0);
}
/* muzyka i tło dźwiękowe bieżącej mapy */
void world_audio(void) {
  MapDef *m = M();
  Region *g = W.region >= 0 ? &S.regions[W.region] : NULL;
  if (g && g->music[0]) music_play(g->music);
  else if (m->music[0]) music_play(m->music);
  int amb = g && g->ambient ? g->ambient : m->ambient ? m->ambient : m->interior ? AMB_ROOM : AMB_STREET;
  float space = amb == AMB_CHURCH || amb == AMB_WAREHOUSE ? 2 : m->interior ? 1 : 0;
  float rain = g_rainK * (m->interior ? 0.55f : 1.0f); /* pod dachem słychać stłumiony szum */
  audio_ambience(amb, rain, space);
}

/* ---- druga strona drzwi: przygotowany pokój (jeszcze go nie ma) albo pokój, z którego właśnie wychodzimy (już tylko obraz) */
static struct { int on, pre, built, map, slot, tx, ty, dir, n; Ent *e; } Sd; static int keepSide;
static struct { int map, n; Ent *e; } sdOld;
static Ent *spare(void) { return W.ents == entsA ? entsB : entsA; }
static void side_push(void) { sdOld.map = W.map; sdOld.n = W.n; sdOld.e = W.ents; W.map = Sd.map; W.n = Sd.n; W.ents = Sd.e; city_side(&S.maps[Sd.map], Sd.slot); }
static void side_pop(void) { W.map = sdOld.map; W.n = sdOld.n; W.ents = sdOld.e; city_side_back(); }
static void variants_free(Ent *e, int n) { for (int i = 0; i < n; i++) if (e[i].variant > 0) human_variant_free(e[i].variant); }
void world_drop_side(void) { if (Sd.on) variants_free(Sd.e, Sd.n); Sd.on = 0; }
void world_keep_side(void) { keepSide = 1; }
static void ents_build(MapDef *m) {
  W.n = 0;
  for (int i = 0; i < m->nents && W.n < MAX_ENTS; i++) {
    Ent *e = &W.ents[W.n++];
    memset(e, 0, sizeof *e);
    e->d = &m->ents[i];
    e->x = e->homeX = e->d->x + 0.5f;
    e->z = e->homeZ = e->d->y + 0.5f;
    e->ang = dir_angle(e->d->dir);
    e->walkT = 60 + rand() % 120;
    e->enemyDef = -1;
    e->htype = e->d->vk ? (e->variant = human_variant(e->d->vk - 1, e->d->vseed, e->d->athome ? -1 : 0)) : human_find(e->d->sprite);
    e->animT = (rand() % 1000) / 100.0f;
    if (e->d->lie || e->d->seat) { /* w łóżku albo na krześle, sofie, ławie */
      float h; int s = -1;
      if (e->d->lie ? city_bed_near(e->x, e->z, &e->x, &e->z, &e->ang, &h) : (s = city_seat_near(e->x, e->z, 1.9f)) >= 0 && city_seat(s, &e->x, &e->z, &e->ang, &h)) {
        e->atTable = 1; e->homeX = e->x; e->homeZ = e->z; e->lift = e->d->lie ? h : h - 0.25f;
      }
      if (e->d->seat && e->d->clip) human_gesture(&e->an, e->d->clip - 1, 1);
    }
    if (e->d->pose == AN_SIT) /* gość lokalu: na najbliższym krześle przy stoliku, przodem do blatu */
      for (int k = 0; k < 4 && !e->atTable; k++) {
        static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
        if (tile_at(e->d->x - D[k][0], e->d->y - D[k][1]) != 't') continue;
        e->atTable = 1; e->ang = atan2f((float)-D[k][0], (float)-D[k][1]);
        e->x = e->homeX = e->d->x - D[k][0] * (1 - 0.42f * g_spaceK) + 0.5f; e->z = e->homeZ = e->d->y - D[k][1] * (1 - 0.42f * g_spaceK) + 0.5f;
      }
  }
}
void world_prepare(int map, int *tx, int *ty, int *dir) {
  world_drop_side();
  if (domy_slot(map) >= 0) domy_commit(tx, ty, dir);
  Sd.map = map; Sd.e = spare(); Sd.n = 0; Sd.on = Sd.pre = 1; Sd.built = 0; Sd.tx = *tx; Sd.ty = *ty; Sd.dir = *dir;
}
void world_prepare_build(void) {
  if (!Sd.on || !Sd.pre || Sd.built) return;
  Sd.slot = city_prepare(&S.maps[Sd.map]); Sd.built = 1;
  side_push(); ents_build(M()); world_refresh_visibility(); Sd.n = W.n; side_pop();
}

void world_load_map(int map, int tx, int ty, int dir) {
  humans_physics_reset(); ranni_reset();
  if (map < 0 || map >= S.nmaps) return;
  garage_map_leaving();
  mission_map_leaving();
  scena_reset();
  int pre = Sd.on && Sd.pre && Sd.map == map, keep = keepSide && !M()->city, door = pre || keep; keepSide = 0;
  if (!pre) world_drop_side();
  int om = W.map, os = city_slot(), on = W.n; Ent *oe = W.ents;
  if (keep) { city_freeze(); for (int i = 0; i < W.n; i++) W.ents[i].moving = 0; } else variants_free(W.ents, W.n);
  if (pre) { tx = Sd.tx; ty = Sd.ty; dir = Sd.dir; } else if (domy_slot(map) >= 0) domy_commit(&tx, &ty, &dir);
  W.map = map;
  nspawn = 0;
  MapDef *m = M();
  city_build(m);
  if (!door) r_adapt_snap();
  if (pre && Sd.built) { W.ents = Sd.e; W.n = Sd.n; Sd.on = 0; } else {
    if (pre) Sd.on = 0;
    if (keep) W.ents = spare(); ents_build(m); }
  if (keep) { Sd.on = 1; Sd.pre = 0; Sd.map = om; Sd.slot = os; Sd.e = oe; Sd.n = on; }
  W.seated = 0; sen_reset();
  W.vx = W.vz = W.vy = W.jumpY = W.crouch = 0;
  W.px = tx + 0.5f; W.pz = ty + 0.5f;
  W.ppx = W.px; W.ppz = W.pz; W.pbob = W.bob = 0;
  W.ride = 0;
  W.gy = world_ground(W.px, W.pz);
  city_stream(W.px, W.pz, 1); /* kwartały wokół gracza od razu */
  W.region = region_at(W.map, W.px, W.pz);
  snprintf(W.banner, sizeof W.banner, "%s", W.region >= 0 ? S.regions[W.region].name : m->name);
  W.yaw = dir_angle(dir); W.pitch = 0;
  W.grace = 30;
  W.bannerT = 170;
  world_audio();
  world_refresh_visibility();
  station_map();
  cars_init_map();
  g_people_warm = keep ? 300 : 900; streetlife_map();
  law_map_changed();
  garage_map_loaded();
  mission_map_loaded();
  events_reset(); scenki_reset();
  domy_loaded();
  autosave_request();
}

/* skąd wróg ma wbiec: najbliższe drzwi przy miejscu docelowym (nie tuż przy graczu),
 * a bez drzwi — miejsce poza zasięgiem wzroku gracza. 1 = znaleziono (wsp. środka kafla) */
static int spawn_entry(int tx, int ty, float *ox, float *oz) {
  MapDef *m = M();
  float best = 1e9f;
  int found = 0;
  for (int z = ty - 11; z <= ty + 11; z++)
    for (int x = tx - 11; x <= tx + 11; x++) {
      if (x < 1 || z < 1 || x >= m->w - 1 || z >= m->h - 1 || tile_at(x, z) != 'D') continue;
      static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (int k = 0; k < 4; k++) {
        int nx = x + D[k][0], nz = z + D[k][1];
        if (tile_solid(tile_at(nx, nz))) continue;
        float px = nx + 0.5f - D[k][0] * 0.3f, pz = nz + 0.5f - D[k][1] * 0.3f;
        float dp = (px - W.px) * (px - W.px) + (pz - W.pz) * (pz - W.pz);
        if (dp < 3.5f * 3.5f) continue; /* nie wyskakuj graczowi zza pleców */
        float d = (px - tx - 0.5f) * (px - tx - 0.5f) + (pz - ty - 0.5f) * (pz - ty - 0.5f);
        if (d < best) { best = d; *ox = px; *oz = pz; found = 1; }
      }
    }
  if (found) return 1;
  /* zza rogu: najbliższy wolny kafel 4..12 od celu, którego gracz nie widzi */
  for (int r = 4; r <= 12 && !found; r++)
    for (int k = 0; k < 24 && !found; k++) {
      float a = k * 0.2618f;
      int x = tx + (int)lroundf(cosf(a) * r), z = ty + (int)lroundf(sinf(a) * r);
      if (x < 1 || z < 1 || x >= m->w - 1 || z >= m->h - 1 || tile_solid(tile_at(x, z))) continue;
      if (world_los(W.px, W.pz, x + 0.5f, z + 0.5f)) continue;
      *ox = x + 0.5f; *oz = z + 0.5f; found = 1;
    }
  return found;
}

Ent *world_spawn(const char *enemyId, int tx, int ty, int ally) {
  int ed = enemy_find(enemyId), slot = -1;
  if (nspawn >= 32 || W.n >= MAX_ENTS) { /* zajmij miejsce po dawno pokonanym (otwarte miasto działa godzinami) */
    for (int i = 0; i < W.n && slot < 0; i++) { Ent *q = &W.ents[i]; if (q->d >= spawnDefs && q->d < spawnDefs + 32 && q->dead && (q->x - W.px) * (q->x - W.px) + (q->z - W.pz) * (q->z - W.pz) > 25 * 25) slot = i; }
    if (slot < 0) return NULL;
  }
  EntDef *d = slot >= 0 ? W.ents[slot].d : &spawnDefs[nspawn++];
  memset(d, 0, sizeof *d);
  d->type = ENT_MOB;
  snprintf(d->id, sizeof d->id, "spawn%d", nspawn);
  snprintf(d->sprite, sizeof d->sprite, "%s", ed >= 0 ? S.enemies[ed].sprite : "zbir");
  snprintf(d->enemies, sizeof d->enemies, "%s", enemyId);
  d->x = tx; d->y = ty;
  d->condVar[0] = d->condVar[1] = d->condVar[2] = -1;
  d->script = -1;
  d->ally = ally;
  Ent *e = &W.ents[slot >= 0 ? slot : W.n++]; ranni_forget(&e->an);
  memset(e, 0, sizeof *e);
  e->d = d;
  e->x = e->homeX = tx + 0.5f;
  e->z = e->homeZ = ty + 0.5f;
  e->ang = atan2f(W.px - e->x, W.pz - e->z);
  e->vis = 1;
  e->enemyDef = ed;
  e->hostile = !ally;
  e->ally = ally;
  e->hp = e->maxhp = ed >= 0 ? S.enemies[ed].hp : 30;
  e->state = 1; /* od razu czujni */
  e->htype = human_find(d->sprite);
  /* wrogowie nie pojawiają się znikąd: wbiegają przez drzwi albo zza rogu, po kolei */
  float ox, oz;
  if (!ally && spawn_entry(tx, ty, &ox, &oz)) {
    static int burst, lastFrame;
    if (W.time - lastFrame > 30) burst = 0;
    lastFrame = W.time;
    e->x = ox; e->z = oz;
    e->goalX = tx + 0.5f; e->goalZ = ty + 0.5f;
    e->spawnT = 1 + burst * 28;
    burst++;
    e->state = 3;
  }
  return e;
}

int world_enemies_alive(void) {
  int n = 0;
  for (int i = 0; i < W.n; i++) if (W.ents[i].vis && W.ents[i].hostile && !W.ents[i].dead && !W.ents[i].cop) n++;
  return n;
}

void world_kill_all(void) {
  for (int i = 0; i < W.n; i++)
    if (W.ents[i].hostile) { W.ents[i].dead = 1; W.ents[i].vis = 0; }
}

/* łaska po porażce: każda kolejna śmierć w tym samym miejscu osłabia trafienia wrogów (do -45%), wygrana walka to kasuje */
static int mercy;
void world_mercy_reset(void) { mercy = 0; }
void world_retry(int pct) { /* powrót do zapisu: nie wstajemy z 3 punktami życia i pustym magazynkiem */
  if (H.hp < H.mhp * pct / 100) H.hp = H.mhp * pct / 100;
  combat_min_ammo();
}
void world_hurt_player(int dmg) {
  if (W.grace > 0 || g_autoplay > 1 || scena_frozen()) return;
  dmg = (dmg * (100 - 15 * mercy) + 50) / 100;
  if (H.armor > 0) {
    int a = dmg / 2 < H.armor ? dmg / 2 : H.armor;
    H.armor -= a;
    dmg -= a;
  }
  H.hp -= dmg;
  W.hurtT = 18;
  sfx_play(SFX_HURT);
  if (H.hp <= 0) {
    H.hp = 0;
    if (tycoon_mission_active()) { tycoon_mission_fail(); return; }
    if (law_player_down()) return;
    if (mercy < 3) mercy++;
    script_abort();
    game_set_mode(MODE_GAMEOVER);
  }
}

/* ---------------------------------------------------------------- ruch */
#define PR (g_spaceK > 1 ? 0.27f : 0.22f) /* promień gracza (w pomieszczeniach kafle są większe) */
static int heroMove; /* rusza się bohater: może wejść do wody */
static int move_solid(float x, float z) { int c = tile_at((int)floorf(x), (int)floorf(z)); return heroMove && M()->city ? plyw_solid(c, x, z) : tile_move_solid(c); }
static int tile_blocked(float x, float z, float r) {
  return move_solid(x - r, z - r) || move_solid(x + r, z - r) || move_solid(x - r, z + r) || move_solid(x + r, z + r);
}
/* w otwartym domu ścian pilnuje kx_level, a bryła budynku nie przeszkadza */
#define MASKA(X, Z) (KXC_SOLID | (heroMove || (Mi && lok_inside(X, W.gy, Z)) ? KXC_INSIDE : 0))
static int blocked_circle(float x, float z, float r) { return tile_blocked(x, z, r) || kxc_overlap(city_coll(), x, z, r, MASKA(x, z)); }

void move_circle(float *x, float *z, float dx, float dz, float r, Ent *self) {
  float ox = *x, oz = *z;
  if (x == &W.px && Mi) { /* nad ulicą są tylko ściany i ludzie kolei; słupy i domy zostają na dole */
    float y = W.gy + W.jumpY;
    if (lok_inside(*x, W.gy, *z)) { *x += dx; *z += dz; for (int k = 0; k < 2; k++) { if (x == &W.px) lok_people_push(x, z, W.gy, 0.15f); lok_resolve(x, z, y, 0.17f); } return; }
    int up = kol_level(*x, W.gy, *z);
    if (up || W.gy > world_ground_at(*x, -50, *z) + 1.2f) { *x += dx; *z += dz; for (int k = 0; k < 2; k++) { kol_people_push(x, z, W.gy, r); kol_resolve(x, z, y, r); } return; }
  }
  if (x == &W.px && !Mi && town_level(W.px, W.gy, W.pz)) { /* na wiadukcie: tylko balustrady i auta */
    float nx, nz, dep;
    if (!cars_block(*x + dx, *z, r)) *x += dx;
    if (!cars_block(*x, *z + dz, r)) *z += dz;
    if (town_barrier(*x, W.gy, *z, r, &nx, &nz, &dep)) { *x += nx * dep; *z += nz * dep; }
    return;
  }
  if (x != &W.px && tile_blocked(*x, *z, r) && !move_solid(*x, *z)) { /* wciśnięty w ścianę (auto przepchnęło): najpierw odsuń, inaczej żaden krok nie jest wolny */
    float ax = 0, az = 0;
    for (int k = 0; k < 4; k++) {
      float sx = k & 1 ? 1 : -1, sz = k & 2 ? 1 : -1, cx = *x + sx * r, cz = *z + sz * r; if (!move_solid(cx, cz)) continue;
      float px = sx > 0 ? cx - floorf(cx) : floorf(cx) + 1 - cx, pz = sz > 0 ? cz - floorf(cz) : floorf(cz) + 1 - cz; /* zagłębienie narożnika w kafel */
      int wx = move_solid(cx, *z), wz = move_solid(*x, cz); if (wx || (!wz && px < pz)) ax = -sx * (px + 0.001f); else az = -sz * (pz + 0.001f);
    }
    *x += CLAMP(ax, -0.05f, 0.05f); *z += CLAMP(az, -0.05f, 0.05f);
  }
  float nx = *x + dx;
  if (!tile_blocked(nx, *z, r) && !(self == NULL && cars_block(nx, *z, r))) *x = nx;
  float nz = *z + dz;
  if (!tile_blocked(*x, nz, r) && !(self == NULL && cars_block(*x, nz, r))) *z = nz;
  if (x == &W.px && Mi) { float kx = *x, kz = *z; if (lok_resolve(&kx, &kz, W.gy + W.jumpY, 0.19f) && !tile_blocked(kx, kz, 0.19f)) { *x = kx; *z = kz; } }
  if (x == &W.px && Mi) { float kx = *x, kz = *z; if (kol_resolve(&kx, &kz, W.gy + W.jumpY, r) && !tile_blocked(kx, kz, r)) { *x = kx; *z = kz; } }
  /* rekwizyty (ławki, hydranty, latarnie...): wypchnięcie po kształcie, postać ślizga się po krawędzi */
  float rx = *x, rz = *z;
  if (kxc_resolve(city_coll(), &rx, &rz, r, MASKA(rx, rz))) {
    if (!tile_blocked(rx, rz, r)) { *x = rx; *z = rz; }
    else { *x = ox; *z = oz; }
  }
  if (x == &W.px && Mi && car_player() < 0) { float kx = *x, kz = *z; if (people_push(&kx, &kz, W.gy, 0.15f) && !tile_blocked(kx, kz, r) && !kxc_overlap(city_coll(), kx, kz, r * 0.8f, MASKA(kx, kz))) { *x = kx; *z = kz; } }
  /* odpychanie od postaci */
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (e == self || !e->vis || e->dead) continue;
    if (e->d->type != ENT_NPC && e->d->type != ENT_MOB) continue;
    float ex = *x - e->x, ez = *z - e->z;
    float d = sqrtf(ex * ex + ez * ez);
    float min = r + 0.22f * g_spaceK;
    if (d < min && d > 0.001f) {
      float px = *x + ex / d * (min - d), pz = *z + ez / d * (min - d);
      if (!blocked_circle(px, pz, r)) { *x = px; *z = pz; }
    }
  }
}

/* wypchnięcie punktu ze ścian i rekwizytów (szmaciana lalka); 1 = dotknął */
int world_push_out(float *x, float y, float *z, float r) {
  float x0 = *x, z0 = *z;
  if (y > world_ground_at(*x, y, *z) + 1.6f || town_level(*x, y, *z)) return 0;
  int cx = (int)floorf(*x), cz = (int)floorf(*z);
  if (tile_move_solid(tile_at(cx, cz))) { /* w ścianie: na najbliższą wolną stronę */
    float fx = *x - cx, fz = *z - cz, best = 9; int k = -1;
    float d[4] = {fx, 1 - fx, fz, 1 - fz}; static const int D[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int i = 0; i < 4; i++) if (d[i] < best && !tile_move_solid(tile_at(cx + D[i][0], cz + D[i][1]))) { best = d[i]; k = i; }
    if (k == 0) *x = cx - r; else if (k == 1) *x = cx + 1 + r; else if (k == 2) *z = cz - r; else if (k == 3) *z = cz + 1 + r;
  } else {
    if (*x - cx < r && tile_move_solid(tile_at(cx - 1, cz))) *x = cx + r;
    if (cx + 1 - *x < r && tile_move_solid(tile_at(cx + 1, cz))) *x = cx + 1 - r;
    if (*z - cz < r && tile_move_solid(tile_at(cx, cz - 1))) *z = cz + r;
    if (cz + 1 - *z < r && tile_move_solid(tile_at(cx, cz + 1))) *z = cz + 1 - r;
  }
  if (Mi && lok_inside(*x, y, *z)) lok_resolve(x, z, y, r);
  else if (y < world_ground_at(*x, y, *z) + 0.45f) kxc_resolve(city_coll(), x, z, r, KXC_SOLID);
  return *x != x0 || *z != z0;
}

static Ent *look_target(float *outDist) {
  Ent *best = NULL;
  float bd = g_spaceK > 1 ? 2.1f : 1.7f; /* przez ladę */
  float fx = sinf(W.yaw), fz = cosf(W.yaw);
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->dead || (e->d->script < 0 && !e->d->person)) continue;
    if (e->d->type != ENT_NPC && e->d->type != ENT_OBJ) continue;
    if (e->hostile) continue;
    float dx = e->x - W.px, dz = e->z - W.pz;
    float d = sqrtf(dx * dx + dz * dz);
    if (d > bd || d < 0.01f || scena_leaving(e)) continue;
    float dot = (dx * fx + dz * fz) / d;
    if (dot < 0.86f) continue;
    if (!world_los(W.px, W.pz, e->x, e->z)) continue;
    best = e; bd = d;
  }
  if (outDist) *outDist = bd;
  return best;
}

static Ent *look_door(void) {
  float fx = sinf(W.yaw), fz = cosf(W.yaw);
  for (float t = 0.3f; t < 1.3f; t += 0.1f) {
    int tx = (int)floorf(W.px + fx * t), tz = (int)floorf(W.pz + fz * t);
    if (!tile_solid(tile_at(tx, tz))) continue;
    for (int i = 0; i < W.n; i++) {
      Ent *e = &W.ents[i];
      if (e->vis && e->d->type == ENT_WARP && e->d->x == tx && e->d->y == tz) return e;
    }
    return NULL;
  }
  return NULL;
}

/* wejście do lokalu: wnętrze wg rodzaju, start przy drzwiach wyjściowych (warp @powrot) */
int shop_enter(int sign, float x, float z, float yaw) {
  const char *id = shop_interior(sign);
  int m = id ? map_find(id) : -1;
  if (m < 0) return 0;
  MapDef *md = &S.maps[m];
  int ex = -1, ey = -1, dir = DIR_UP;
  for (int i = 0; i < md->nents && ex < 0; i++) {
    EntDef *d = &md->ents[i];
    if (d->type != ENT_WARP || d->toMap != WARP_BACK) continue;
    static const int D[4][3] = {{0, -1, DIR_UP}, {0, 1, DIR_DOWN}, {-1, 0, DIR_LEFT}, {1, 0, DIR_RIGHT}};
    for (int k = 0; k < 4; k++) {
      int nx = d->x + D[k][0], ny = d->y + D[k][1];
      if (nx < 0 || ny < 0 || nx >= md->w || ny >= md->h || tile_solid(TL(md, nx, ny))) continue;
      ex = nx; ey = ny; dir = D[k][2];
      break;
    }
  }
  if (ex < 0) return 0;
  W.retMap = W.map; W.retX = x; W.retZ = z; W.retYaw = yaw;
  W.trans = 1; W.tExact = 0;
  W.tMap = m; W.tX = ex; W.tY = ey; W.tDir = dir;
  return 1;
}

static void start_warp(EntDef *d) {
  if (d->toMap == WARP_DOM) { domy_warp(d); return; }
  W.trans = 1;
  W.tExact = 0;
  if (d->toMap == WARP_BACK) { /* wyjście z lokalu: dokładnie przed drzwi, którymi weszliśmy */
    if (W.retMap < 0 || W.retMap >= S.nmaps) { W.trans = 0; return; }
    W.tMap = W.retMap; W.tX = (int)floorf(W.retX); W.tY = (int)floorf(W.retZ); W.tDir = DIR_DOWN;
    W.tExact = 1; W.tPx = W.retX; W.tPz = W.retZ; W.tYaw = W.retYaw;
    return;
  }
  W.tMap = d->toMap; W.tX = d->toX; W.tY = d->toY; W.tDir = d->toDir;
}

static int lastTileX = -1, lastTileZ = -1;
static void check_tile_events(void) {
  int tx = (int)floorf(W.px), tz = (int)floorf(W.pz);
  if (tx == lastTileX && tz == lastTileZ) return;
  lastTileX = tx; lastTileZ = tz;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->d->x != tx || e->d->y != tz) continue;
    if (e->d->type == ENT_WARP && (e->d->toMap >= 0 || e->d->toMap == WARP_BACK) && !tile_solid(tile_at(tx, tz))) { start_warp(e->d); return; }
    if (e->d->type == ENT_EVENT && e->d->script >= 0) {
      if (e->d->once) { int v = event_var(e->d); if (v >= 0) H.vars[v] = 1; }
      script_start(e->d->script, NULL);
      return;
    }
  }
}

void world_look(float dx, float dy) {
  W.yaw -= dx * 0.0032f;
  W.pitch -= dy * 0.0032f;
  W.pitch = CLAMP(W.pitch, -0.9f, 0.9f);
}

/* najbliższe (x,z) miejsce, do którego gracz może dojść (wrogowie nie stają w ścianach); min = najmniejszy odstęp od gracza */
int world_reachable_spot(float *x, float *z, float min) {
  enum { R = 16, N = 2 * R + 1 };
  static u8 seen[N][N];
  static short q[N * N][2];
  int px = (int)floorf(W.px), pz = (int)floorf(W.pz), h = 0, t = 0;
  float best = 1e9f, bx = *x, bz = *z;
  memset(seen, 0, sizeof seen);
  seen[R][R] = 1; q[t][0] = R; q[t++][1] = R;
  while (h < t) {
    int cx = q[h][0], cz = q[h++][1];
    float wx = px + cx - R + 0.5f, wz = pz + cz - R + 0.5f, d = (wx - *x) * (wx - *x) + (wz - *z) * (wz - *z);
    int taken = 0;
    for (int i = 0; i < W.n && !taken; i++) { Ent *e = &W.ents[i]; if (e->vis && !e->dead && (e->x - wx) * (e->x - wx) + (e->z - wz) * (e->z - wz) < 0.5f) taken = 1; }
    if (d < best && !taken && !cars_block(wx, wz, 0.25f) && (wx - W.px) * (wx - W.px) + (wz - W.pz) * (wz - W.pz) >= min * min) { best = d; bx = wx; bz = wz; }
    static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int k = 0; k < 4; k++) {
      int nx = cx + D[k][0], nz = cz + D[k][1];
      if (nx < 0 || nz < 0 || nx >= N || nz >= N || seen[nz][nx] || blocked_circle(px + nx - R + 0.5f, pz + nz - R + 0.5f, 0.22f)) continue;
      seen[nz][nx] = 1; q[t][0] = (short)nx; q[t++][1] = (short)nz;
    }
  }
  if (best > 1e8f) return 0;
  *x = bx; *z = bz;
  return 1;
}
/* test (debug reach): w każdym wnętrzu z każdego miejsca wejścia gracz dojdzie do wszystkich drzwi, postaci i przedmiotów;
 * liczy na prawdziwych kształtach mebli, co 1/8 kafla */
int world_reach_test(void) {
  enum { Q = 8, NM = 64 * Q }; static u8 seen[NM][NM]; static int q[NM * NM]; int bad = 0;
  for (int mi = 0; mi < S.nmaps; mi++) {
    MapDef *m = &S.maps[mi]; if (!m->interior || m->city || !strcmp(m->id, "cela") || m->w > 64 || m->h > 64) continue;
    int sx[64], sz[64], ns = 0;
    #define ADDS(a, b) do { int dup = 0; for (int k_ = 0; k_ < ns; k_++) dup |= sx[k_] == (a) && sz[k_] == (b); if (!dup && ns < 64) { sx[ns] = (a); sz[ns++] = (b); } } while (0)
    for (int k = 0; k < S.nmaps; k++) for (int i = 0; i < S.maps[k].nents; i++) if (S.maps[k].ents[i].type == ENT_WARP && S.maps[k].ents[i].toMap == mi) ADDS(S.maps[k].ents[i].toX, S.maps[k].ents[i].toY);
    for (int i = 0; i < S.ncmds; i++) if (S.cmds[i].op == OP_WARP && S.cmds[i].i[0] == mi) ADDS(S.cmds[i].i[1], S.cmds[i].i[2]);
    for (int i = 0; i < m->nents; i++) if (m->ents[i].type == ENT_WARP && m->ents[i].toMap == WARP_BACK) for (int k = 0; k < 4; k++) { int a = m->ents[i].x + (k == 0) - (k == 1), b = m->ents[i].y + (k == 2) - (k == 3); if (a >= 0 && b >= 0 && a < m->w && b < m->h && !tile_solid(TL(m, a, b))) ADDS(a, b); }
    if (!ns) for (int z = 0; z < m->h && !ns; z++) for (int x = 0; x < m->w && !ns; x++) if (TL(m, x, z) == 'D') for (int k = 0; k < 4; k++) { int a = x + (k == 0) - (k == 1), b = z + (k == 2) - (k == 3); if (a >= 0 && b >= 0 && a < m->w && b < m->h && !tile_solid(TL(m, a, b))) ADDS(a, b); } /* wejście z kodu gry */
    if (!ns) continue;
    world_load_map(mi, sx[0], sz[0], 0);
    int n = 0, r = 0, freeC = 0; memset(seen, 0, sizeof seen);
    for (int k = 0; k < ns; k++) {
      float x = sx[k] + 0.5f, z = sz[k] + 0.5f;
      if (blocked_circle(x, z, PR)) { bad++; printf("[dojście] %s: wejście %d,%d zastawione\n", m->id, sx[k], sz[k]); continue; }
      int cx = (int)(x * Q), cz = (int)(z * Q); if (!seen[cz][cx] && !n) { seen[cz][cx] = 1; q[n++] = cz * NM + cx; }
    }
    while (r < n) { int cx = q[r] % NM, cz = q[r++] / NM; freeC++;
      for (int k = 0; k < 4; k++) { int a = cx + (k == 0) - (k == 1), b = cz + (k == 2) - (k == 3); if (a < 0 || b < 0 || a >= m->w * Q || b >= m->h * Q || seen[b][a] || blocked_circle((a + 0.5f) / Q, (b + 0.5f) / Q, PR)) continue; seen[b][a] = 1; q[n++] = b * NM + a; } }
    for (int k = 1; k < ns; k++) if (!seen[(int)((sz[k] + 0.5f) * Q)][(int)((sx[k] + 0.5f) * Q)] && !blocked_circle(sx[k] + 0.5f, sz[k] + 0.5f, PR)) { bad++; printf("[dojście] %s: wejście %d,%d odcięte od reszty\n", m->id, sx[k], sz[k]); }
    for (int i = 0; i < W.n; i++) {
      Ent *e = &W.ents[i]; int t = e->d->type; if (t != ENT_NPC && t != ENT_OBJ && t != ENT_WARP && t != ENT_EVENT) continue;
      if ((t == ENT_NPC || t == ENT_OBJ) && e->d->script < 0) continue;
      float tx = t == ENT_WARP || t == ENT_EVENT ? e->d->x + 0.5f : e->x, tz = t == ENT_WARP || t == ENT_EVENT ? e->d->y + 0.5f : e->z, lim = t == ENT_EVENT ? 0.5f : t == ENT_WARP ? 1.0f : 2.0f; int ok = 0;
      for (int j = 0; j < n && !ok; j++) { float x = (q[j] % NM + 0.5f) / Q, z = (q[j] / NM + 0.5f) / Q, dx = x - tx, dz = z - tz; ok = dx * dx + dz * dz < lim * lim && (t == ENT_WARP || t == ENT_EVENT || world_los(x, z, tx, tz)); }
      if (!ok) { bad++; printf("[dojście] %s: brak dojścia do %s (%s %d,%d)\n", m->id, e->d->id, t == ENT_WARP ? "drzwi" : t == ENT_NPC ? "postać" : t == ENT_OBJ ? "przedmiot" : "zdarzenie", e->d->x, e->d->y); }
    }
    float x, z, yw, h; int ns2 = 0, un = 0; for (int i = 0; city_seat(i, &x, &z, &yw, &h); i++) { int ok = 0; ns2++; for (int j = 0; j < n && !ok; j++) { float dx = (q[j] % NM + 0.5f) / Q - x, dz = (q[j] / NM + 0.5f) / Q - z; ok = dx * dx + dz * dz < 1.1f * 1.1f; } un += !ok; }
    printf("[dojście] %-14s %4.0f kafli chodnych, siedzenia %d%s\n", m->id, freeC / (float)(Q * Q), ns2, un ? " (część poza zasięgiem)" : "");
  }
  printf("[dojście] razem problemów: %d\n", bad);
  return bad;
}
void world_door_done(void) { lastTileX = (int)floorf(W.px); lastTileZ = (int)floorf(W.pz); }
static void update_player(void) {
  if (przejscie_active()) { W.bob = 0; przejscie_update(1.0f / 60); return; }
  if (station_busy()) { station_control(); return; } /* ręka z pistoletem przy dystrybutorze albo wlewie */
  if (patrol_scene()) { W.bob = 0; W.ppx = W.px; W.ppz = W.pz; return; } /* zatrzymany: prowadzi go policja */
  if (akcja_active() || domy_busy() || cars_is_captive()) { W.bob = 0; if (!cars_is_captive()) { W.ppx = W.px; W.ppz = W.pz; } return; } /* scena przy aucie albo grzebanie w zamku */
  if (car_player() >= 0) {
    /* za kierownicą: auto prowadzi vehicle.c, tu tylko zdarzenia i menu */
    W.bob = 0;
    check_tile_events();
    if (W.trans || script_running()) return;
    if (in.pressed[BTN_B]) { ui_open_pause(); return; }
    if (in.pressed[BTN_BOOK] && !wyrok_active() && tycoon_active() && !tycoon_mission_active() && !script_active()) { tycoon_open(); return; }
    if (in.pressed[BTN_MAP] && !wyrok_active()) ui_open_plan();
    return;
  }
  if (W.ride) { /* pasażer kolejki: rozgląda się; E = przewiń do stacji */
    world_look(in.mdx, in.mdy);
    W.bob = 0; W.vx = W.vz = 0;
    if (W.trans || script_running()) return;
    if (in.pressed[BTN_A]) streetlife_ride_skip();
    if (in.pressed[BTN_B]) ui_open_pause();
    return;
  }
  if (sen_active()) { if (!W.trans || script_running()) sen_update(); return; }
  if (W.seated) {
    /* siedzi: można się rozglądać; E albo ruch = wstań */
    world_look(in.mdx, in.mdy);
    W.bob = 0;
    if (W.trans || script_running()) return;
    if (lok_siedzi()) return;
    if (in.pressed[BTN_A] || in.held[BTN_UP] || in.held[BTN_DOWN] || in.held[BTN_SL] || in.held[BTN_SR]) {
      W.seated = 0; W.px = W.ppx = W.standX; W.pz = W.ppz = W.standZ;
      return;
    }
    if (in.pressed[BTN_QUICK]) ui_quick_heal();
    if (in.pressed[BTN_B]) ui_open_pause();
    return;
  }
  W.crouch += ((in.held[BTN_CROUCH] ? 1.0f : 0.0f) - W.crouch) * 0.22f;
  float careful = fmaxf(combat_guard(), combat_aim()); /* w gardzie i przy celowaniu idzie się powoli */
  float spd = (in.held[BTN_CROUCH] ? 1.05f : in.held[BTN_RUN] && careful < 0.4f ? 2.9f : 1.7f) / 60.0f * (1 - 0.42f * careful) * g_spaceK * patrol_slow();
  plyw_move(&spd);
  float fx = sinf(W.yaw), fz = cosf(W.yaw);
  float rx = -cosf(W.yaw), rz = sinf(W.yaw);
  float mx = 0, mz = 0;
  if (in.held[BTN_UP]) { mx += fx; mz += fz; }
  if (in.held[BTN_DOWN]) { mx -= fx; mz -= fz; }
  if (in.held[BTN_SR]) { mx += rx; mz += rz; }
  if (in.held[BTN_SL]) { mx -= rx; mz -= rz; }
  float ml = sqrtf(mx * mx + mz * mz);
  W.ppx = W.px; W.ppz = W.pz; W.pbob = W.bob;
  /* bezwładność: prędkość dąży do zadanej (szybciej na ziemi, słabo w powietrzu) */
  float air = W.jumpY > 0.001f;
  float tvx = ml > 0.01f ? mx / ml * spd * 60 : 0, tvz = ml > 0.01f ? mz / ml * spd * 60 : 0;
  float acc = air ? 1.6f : (ml > 0.01f ? 11.0f : 14.0f);
  float k = fminf(1, acc / 60.0f);
  W.vx += (tvx - W.vx) * k; W.vz += (tvz - W.vz) * k;
  float sp2 = W.vx * W.vx + W.vz * W.vz;
  if (ml <= 0.01f && !air && !plyw_on() && sp2 < 0.0009f) { W.vx = W.vz = sp2 = 0; } /* stoi: 3 cm/s i mniej to już zero */
  if (sp2 > 1e-6f) {
    float ox = W.px, oz = W.pz, wx = W.vx / 60.0f, wz = W.vz / 60.0f;
    heroMove = 1; move_circle(&W.px, &W.pz, W.vx / 60.0f, W.vz / 60.0f, PR, NULL);
    /* zbyt stromo (skała, wysoki stopień): nie wejdzie */
    if (!plyw_on()) { float g1 = world_ground_at(W.px, W.gy + W.jumpY, W.pz); if (g1 > W.gy + 0.32f + W.jumpY) { W.px = ox; W.pz = oz; } else if (g1 > W.gy + 0.02f) { W.px -= (W.px - ox) * fminf(0.6f, (g1 - W.gy) * 6); W.pz -= (W.pz - oz) * fminf(0.6f, (g1 - W.gy) * 6); } }
    /* zderzenie ze ścianą wytraca prędkość w tym kierunku */
    /* tylko gdy ruch naprawdę się nie udał: różnica położeń ma dokładność ok. 0,0002, więc liczona z niej prędkość nigdy by nie wygasła i postać by dryfowała */
    if (fabsf(W.px - ox - wx) > 0.002f) W.vx = (W.px - ox) * 60;
    if (fabsf(W.pz - oz - wz) > 0.002f) W.vz = (W.pz - oz) * 60;
    if (!air && ml > 0.01f) {
      float step = sqrtf(sp2) / 60.0f * 7.6f / g_spaceK;
      W.bobT += step;
      if ((int)(W.bobT / PI_F) != (int)((W.bobT - step) / PI_F) && W.crouch < 0.5f && !plyw_on()) hero_step(1);
    }
    heroMove = 0;
  }
  if (car_player() < 0 && W.jumpY < 0.3f) { /* auto podjechało pod nogi: nie zostajemy w jego obrysie */
    float cx = W.px, cz = W.pz;
    if (cars_push_out(&cx, &cz, W.gy, PR) && !tile_blocked(cx, cz, PR)) { W.px = cx; W.pz = cz; }
  }
  plyw_after();
  /* skok (Spacja): wysokość ok. 45 cm, lądowanie z lekkim ugięciem kamery */
  if (in.pressed[BTN_JUMP] && !patrol_holds() && !air && !W.seated && W.crouch < 0.3f && plyw_wade() < 0.6f) { W.vy = 1.55f; W.jumpY = 0.001f; }
  if (W.jumpY > 0) {
    W.jumpY += W.vy / 60.0f;
    W.vy -= 5.16f / 60.0f;
    if (W.jumpY <= 0) { if (W.vy < -4.6f && M()->city) { world_hurt_player((int)((-W.vy - 4.0f) * 26)); sfx_play(SFX_HURT); } /* skok z wiaduktu boli */ W.jumpY = 0; W.vy = 0; W.landT = 1; hero_step(1.6f); }
  }
  if (W.landT > 0) W.landT -= 1.0f / 12;
  /* przepychanie przedmiotów (kosze, skrzynie) i blokowanie na ciężkich (auta) */
  {
    V3 push = kxp_push_sphere(v3(W.px, W.gy + 0.45f + W.jumpY, W.pz), PR + 0.05f, v3(W.vx, 0, W.vz), 75);
    float nx = W.px + push.x, nz = W.pz + push.z;
    if (town_level(W.px, W.gy, W.pz) || !blocked_circle(nx, nz, PR)) { W.px = nx; W.pz = nz; }
  }
  static const float BOB[3] = {0, 0.005f, 0.012f};
  W.bob = ml > 0.01f ? sinf(W.bobT * 2) * BOB[CLAMP(g_headbob, 0, 2)] : W.bob * 0.8f;
  float turn = 2.4f / 60.0f;
  if (in.held[BTN_TL]) W.yaw += turn;
  if (in.held[BTN_TR]) W.yaw -= turn;
  world_look(in.mdx, in.mdy);
  check_tile_events();
  if (W.trans || script_running()) return;
  if (in.pressed[BTN_A] && plyw_use()) return;
  if (plyw_on()) { if (in.pressed[BTN_B]) ui_open_pause(); else if (in.pressed[BTN_MAP]) ui_open_plan(); return; }
  if (in.pressed[BTN_A] && station_holding()) { station_use(); return; }
  if (in.pressed[BTN_A]) {
    Ent *t = look_target(NULL);
    if (!t && ranny_use()) return;
    if (!t && !station_holding() && scenki_use()) return;
    if (domy_use(t, t ? NULL : look_door())) return;
    if (t && t->d->script >= 0) {
      if (t->d->type == ENT_NPC && !t->atTable) t->ang = atan2f(W.px - t->x, W.pz - t->z);
      script_start(t->d->script, t);
      return;
    }
    Ent *door = look_door();
    if (door && (door->d->toMap >= 0 || door->d->toMap == WARP_BACK || door->d->toMap == WARP_DOM)) { start_warp(door->d); return; }
    if (trm_use()) return; /* bilet i ławka w tramwaju przed rozmową z pasażerem */
    int sg, si;
    if (!Mi && world_enemies_alive() == 0 && (si = city_shop_at(W.px, W.pz, fx, fz, &sg)) >= 0 && shop_interior(sg)) {
      if (!shop_is_open(sg)) {
        int o, c; shop_hours(sg, &o, &c);
        char b[96]; snprintf(b, sizeof b, "Zamknięte. Otwarte %d:00–%d:00", o, c % 24);
        ui_toast(b); sfx_play(SFX_CANCEL); return;
      }
      float sx, sz, nx, nz;
      city_shop_spot(si, &sx, &sz, &nx, &nz);
      if (shop_enter(sg, sx, sz, atan2f(nx, nz))) return;
    }
    if (world_enemies_alive() == 0 && streetlife_station() >= 0) { ui_open_stations(streetlife_station()); return; }
    if (world_enemies_alive() == 0 && station_use()) return;
    if (world_enemies_alive() == 0 && auta_use()) return;
    if (world_enemies_alive() == 0 && people_talk()) return;
    if (sen_can()) { sen_use(0); return; }
    if (kol_use()) return;
    int seat = world_enemies_alive() == 0 ? city_seat_at(W.px, W.pz, fx, fz) : -1;
    if (seat >= 0) {
      float sx, sz, sy, sh;
      city_seat(seat, &sx, &sz, &sy, &sh);
      W.standX = W.px; W.standZ = W.pz;
      W.px = W.ppx = sx; W.pz = W.ppz = sz; W.yaw = sy; W.pitch = 0;
      W.seatEye = sh + 0.34f;
      W.seated = 1;
      return;
    }
  }
  if (in.pressed[BTN_RELOAD] && domy_keys(look_door())) return;
  if (in.pressed[BTN_RELOAD] && S.maps[W.map].city && world_enemies_alive() == 0 && station_can()) { in.pressed[BTN_RELOAD] = 0; return; }
  if (in.pressed[BTN_QUICK]) ui_quick_heal();
  if (in.pressed[BTN_B]) { ui_open_pause(); return; }
  if (wyrok_active()) return; /* w celi nie ma mapy, ekwipunku ani Księgi */
  if (in.pressed[BTN_MAP]) { ui_open_plan(); return; }
  /* poza walką rany powoli się zasklepiają (do 35% zdrowia) */
  {
    static int calmT;
    if (world_enemies_alive() > 0 || W.hurtT > 0) calmT = 0; else calmT++;
    if (calmT > 600 && H.hp < H.mhp * 35 / 100 && calmT % 90 == 0) H.hp++;
  }
  if (in.pressed[BTN_TAB]) { inv_open(0); return; }
  if (in.pressed[BTN_BOOK]) { if (tycoon_active() && !tycoon_mission_active() && !script_active()) tycoon_open(); else ui_toast(tycoon_active() ? "Księga poczeka, najpierw robota" : "Księgę Rodziny dostaniesz, gdy staniesz na jej czele"); return; }
}

/* jezdnia: przechodnie nie spacerują po niej, a zepchnięci na nią wracają na chodnik */
static int on_road(float x, float z) {
  int c = tile_at((int)floorf(x), (int)floorf(z));
  return M()->city && (c == '.' || c == '+' || c == 'c' || c == 'C' || c == '-' || c == '|');
}
static void update_npcs(void) {
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis) continue;
    if (e->d->type == ENT_MOB) { combat_ent_update(e); continue; }
    if (e->d->type != ENT_NPC || scena_directs(e)) continue;
    float dx = W.px - e->x, dz = W.pz - e->z;
    float d = sqrtf(dx * dx + dz * dz);
    if (e->d->lie || e->atTable) { e->moving = 0; continue; }
    if (d < 2.2f && !(e->d->clip && e->talkT <= 0)) { /* patrzy na gracza */
      float target = atan2f(dx, dz);
      float da = target - e->ang;
      while (da > PI_F) da -= 2 * PI_F;
      while (da < -PI_F) da += 2 * PI_F;
      e->ang += da * 0.12f;
      e->moving = 0;
      continue;
    }
    int stray = on_road(e->x, e->z) && !on_road(e->homeX, e->homeZ);
    if (!e->d->wander && !stray) continue;
    if (stray && !e->moving) { e->tx = e->homeX; e->tz = e->homeZ; e->moving = 1; e->walkT = 400; }
    if (e->moving) {
      float mx = e->tx - e->x, mz = e->tz - e->z;
      float ml = sqrtf(mx * mx + mz * mz);
      if (ml < 0.05f || --e->walkT <= 0) { e->moving = 0; e->walkT = 90 + rand() % 180; continue; }
      e->ang = atan2f(mx, mz);
      float ox = e->x, oz = e->z;
      move_circle(&e->x, &e->z, mx / ml * 0.012f * g_spaceK, mz / ml * 0.012f * g_spaceK, 0.2f, e);
      if (fabsf(ox - e->x) + fabsf(oz - e->z) < 0.001f) e->moving = 0;
    } else if (--e->walkT <= 0) {
      e->tx = e->homeX + (rand() % 400 - 200) / 100.0f;
      e->tz = e->homeZ + (rand() % 400 - 200) / 100.0f;
      if (on_road(e->tx, e->tz) && !on_road(e->homeX, e->homeZ)) { e->walkT = 30; continue; }
      e->moving = 1;
      e->walkT = 200;
    }
  }
}

void world_update(void) {
  W.time++;
  for (int i = 0; i < W.n; i++) W.ents[i].animT += 1.0f / 60.0f;
  if (W.grace > 0) W.grace--;
  if (W.bannerT > 0) W.bannerT--;
  if (W.hurtT > 0) W.hurtT--;
  /* wjazd do innej dzielnicy na dużej mapie: baner, muzyka, tło */
  if (S.nregions && !W.trans) {
    int r = region_at(W.map, W.px, W.pz);
    if (r >= 0 && r != W.region) {
      W.region = r;
      snprintf(W.banner, sizeof W.banner, "%s", S.regions[r].name);
      W.bannerT = 170;
      world_audio();
    }
  }
  if (W.trans == 1 && g_fade <= 0) { if (przejscie_begin()) W.trans = 3; else sfx_play(SFX_DOOR); } /* drzwi po obu stronach: wchodzimy bez ściemnienia */
  przejscie_tick(1.0f / 60);
  if (W.trans == 1) {
    g_fade += 24;
    if (g_fade >= 255) {
      g_fade = 255;
      world_load_map(W.tMap, W.tX, W.tY, W.tDir);
      if (W.tExact) { W.px = W.ppx = W.tPx; W.pz = W.ppz = W.tPz; W.yaw = W.tYaw; W.tExact = 0; }
      W.trans = 2; lastTileX = (int)floorf(W.px); lastTileZ = (int)floorf(W.pz);
    }
    return;
  }
  if (W.trans == 2) { g_fade -= 24; if (g_fade <= 0) { g_fade = 0; W.trans = 0; } }
  if (script_active()) {
    int talk = script_blocking();
    script_update();
    if (talk) { /* klawisz zamykający rozmowę nie może od razu zagadać tej samej osoby ani oddać strzału */
      in.pressed[BTN_A] = in.pressed[BTN_B] = in.pressed[BTN_JUMP] = in.pressed[BTN_FIRE] = 0;
      in.click = 0;
    }
  }
  mission_tick();
  scena_tick(); ranni_tick();
  if (g_mode != MODE_WORLD) return;
  if (!script_blocking()) {
    update_player();
    if (g_mode != MODE_WORLD) return;
    if (!W.seated && !W.ride && !akcja_active() && !przejscie_active() && !station_holding() && !patrol_scene() && !patrol_holds()) combat_update();
  }
  combat_fx();
  station_update(1 / 60.0f);
  cars_update();
  if (!M()->interior) { city_stream(W.px, W.pz, 0); }
  city_props_sounds();
  streetlife_update();
  humans_physics(1.0f / 60);
  /* pogoda się zmienia: odśwież szum deszczu, gdy zmiana jest wyraźna */
  {
    static float lastRain = -1;
    woda_tick();
    audio_wind(g_wx.now.wind); g_windK = M()->interior ? 0 : g_wx.now.wind;
    clock_update_env();
    if (W.time % 10 == 0) { int c = car_player(); audio_rain_roof(M()->interior ? KX_ROOF_NONE : c >= 0 && crew_fpp() && !car_roofless(c) ? KX_ROOF_METAL : town_roof(W.px, W.gy, W.pz) ? KX_ROOF_FAR : KX_ROOF_NONE); }
    if (fabsf(g_rainK - lastRain) > 0.08f) { lastRain = g_rainK; world_audio_ambience_only(); }
  }
  update_npcs();
  domy_update();
  law_update();
  wyrok_update();
  events_update();
  tycoon_world_tick();
}

/* ---------------------------------------------------------------- rysowanie */
extern int g_hudOff;
extern KxWeather g_wx;
static REnv env_for_map(const MapDef *m) {
  REnv e;
  memset(&e, 0, sizeof e);
  e.exposure = 1.14f;
  if (m->interior) {
    e.interior = 1 + city_slot();
    float f[3] = {0.045f, 0.036f, 0.031f};
    memcpy(e.fogCol, f, sizeof f);
    e.fogDensity = 0.018f;
    e.ambSky[0] = 0.27f; e.ambSky[1] = 0.235f; e.ambSky[2] = 0.20f;
    e.ambGround[0] = 0.13f; e.ambGround[1] = 0.105f; e.ambGround[2] = 0.085f;
    e.sunDir[0] = 0.3f; e.sunDir[1] = 0.8f; e.sunDir[2] = 0.4f;
    e.sunCol[0] = 0.05f; e.sunCol[1] = 0.045f; e.sunCol[2] = 0.04f;
    e.exposure = 1.05f; e.roomShadow = 0.85f;
    for (int k = 0; k < 3; k++) e.ambSky[k] += g_wx.flash * 0.10f; /* błysk za oknem */
    return e;
  }
  /* na zewnątrz wszystko liczy pogoda silnika: wysokość słońca, chmury, mgła, wilgoć, śnieg */
  kxw_env(&g_wx, H.clock / 60.0f, game_doy(), &e);
  if (town_wide()) e.fogDensity *= g_cfg.detail < 0.7f ? 0.62f : 0.42f; /* duże miasto widać na kilometr, nie na jedną przecznicę */
  g_viewFar = town_wide() ? CLAMP(3.4f / e.fogDensity, 300, 1600) : 450;
  return e;
}

static float drawDt = 1.0f / 60, camY, gradeDay;
void world_eye_set(float y) { camY = y; }
/* debug: rząd postaci przed kamerą (sprawdzanie modeli i animacji) */
static int lineup[8], nlineup, lineupAnim, lineupClip = -1;
static float lineupYaw, lineupT = -1;
static int lineupProp, lineupWpn; static float lineupD;
void world_debug_clip(int clip, float t) { lineupClip = clip; lineupT = t; }
void world_debug_hold(int prop, int wpn, float dist) { lineupProp = prop; lineupWpn = wpn; lineupD = dist; }
/* debug: postać do prób upadku (drop TYP siła) i wstawania (raise) */
static struct { int type, clip; float x, z, yaw, t, vx, vz; int anim; HumanAnim an; } dbgMan = {-1, -1, 0, 0, 0, 0, 0, 0, 0, {{0}}};
void world_debug_go(float yaw, float fwd, float side, int anim) { /* obrót (względem kamery) i prędkość w układzie postaci */
  dbgMan.yaw = W.yaw + PI_F + yaw; dbgMan.anim = anim;
  dbgMan.vx = sinf(dbgMan.yaw) * fwd + cosf(dbgMan.yaw) * side; dbgMan.vz = cosf(dbgMan.yaw) * fwd - sinf(dbgMan.yaw) * side;
}
void world_debug_man(int type, float yaw) {
  memset(&dbgMan, 0, sizeof dbgMan); dbgMan.type = type; dbgMan.clip = -1; dbgMan.yaw = W.yaw + PI_F + yaw;
  dbgMan.x = W.px + sinf(W.yaw) * 1.7f; dbgMan.z = W.pz + cosf(W.yaw) * 1.7f;
}
void world_debug_drop(float push, float ang, float h) {
  float a = W.yaw + ang, gy = world_ground_at(dbgMan.x, W.gy, dbgMan.z);
  human_drop(&dbgMan.an, dbgMan.type, dbgMan.x, gy, dbgMan.z, dbgMan.yaw, v3(0, 0, 0), v3(dbgMan.x, gy + h, dbgMan.z), v3(sinf(a) * push, push * 0.15f, cosf(a) * push));
}
void world_debug_raise(void) {
  int st = human_dropped(&dbgMan.an, NULL, NULL, NULL, NULL, NULL);
  dbgMan.clip = human_rise(&dbgMan.an, dbgMan.type, &dbgMan.x, &dbgMan.z, &dbgMan.yaw); dbgMan.t = g_time;
  fprintf(stderr, "wstaje: stan %d klip %d dl %.2f poz %.2f %.2f yaw %.2f\n", st, dbgMan.clip, human_clip_dur(dbgMan.clip), dbgMan.x, dbgMan.z, dbgMan.yaw);
}
void world_debug_lineup(const int *types, int n, int anim, float yaw) {
  nlineup = n > 8 ? 8 : n; for (int i = 0; i < nlineup; i++) lineup[i] = types[i];
  lineupAnim = anim; lineupYaw = yaw;
}
/* debug: rząd modeli przed kamerą (wystawa OD ILE ODLEGŁOŚĆ OBRÓT ODSTĘP) */
static float wyst[5];
void world_debug_models(const float *w) { memcpy(wyst, w, sizeof wyst); }
static void draw_models(void) {
  int n = (int)wyst[1]; float fx = sinf(W.yaw), fz = cosf(W.yaw), rx = cosf(W.yaw), rz = -sinf(W.yaw);
  for (int i = 0; i < n; i++) {
    int md = (int)wyst[0] + i; if (md >= MD_COUNT) break; float o = (i - (n - 1) * 0.5f) * wyst[4], x = W.px + fx * wyst[2] + rx * o, z = W.pz + fz * wyst[2] + rz * o;
    M4 m = m4_mul(m4_translate(x, world_ground_at(x, W.gy, z) - fminf(MODELS[md].bmin[1], 0), z), m4_roty(W.yaw + wyst[3])); r_draw(&MODELS[md], &m, 0);
  }
}
static void draw_lineup(void) {
  if (wyst[1] > 0) draw_models();
  float fx = sinf(W.yaw), fz = cosf(W.yaw), rx = cosf(W.yaw), rz = -sinf(W.yaw);
  for (int i = 0; i < nlineup; i++) {
    float o = (i - (nlineup - 1) * 0.5f) * 0.42f;
    float dd = lineupD > 0 ? lineupD : nlineup == 1 ? 0.55f : nlineup <= 3 ? 0.85f : nlineup > 5 ? 3.1f : 1.5f;
    float x = W.px + fx * dd + rx * o, z = W.pz + fz * dd + rz * o;
    HumanPose hp; memset(&hp, 0, sizeof hp);
    hp.anim = lineupAnim; hp.t = g_time + i * 0.37f; if (lineupAnim == AN_AIM) hp.weapon = i % 3 + 1; if (lineupWpn) hp.weapon = lineupWpn; hp.prop = lineupProp;
    if (lineupClip >= 0) { hp.anim = AN_CLIP; hp.clip = lineupClip; hp.t = lineupT >= 0 ? human_clip_dur(lineupClip) * (nlineup > 1 ? (float)i / nlineup : lineupT) : g_time; }
    human_draw(lineup[i], x, world_ground_at(x, W.gy, z), z, W.yaw + PI_F + lineupYaw, &hp, 0);
  }
}
float world_draw_dt(void) { return drawDt; }
/* debug: swobodna kamera (zrzuty z lotu ptaka) */
static float dbgCam[5];
static int dbgCamOn;
void world_debug_cam(const float *c) { dbgCamOn = c != NULL; if (c) memcpy(dbgCam, c, sizeof dbgCam); }
static void draw_ent(Ent *e) {
  if (e->spawnT > 0) return;
  float dx = e->x - g_camPos.x, dz = e->z - g_camPos.z;
  if (dx * dx + dz * dz > 40 * 40) return;
  float eg = world_ground(e->x, e->z);
  if (!r_visible_sphere(e->x, eg + 0.9f, e->z, 1.2f)) return;
  if (e->htype < 0) {
    if (e->d->sprite[0] == '-') return; /* niewidoczny uchwyt na meblu */
    int md = objmodel_find(e->d->sprite);
    if (md < 0) return;
    float y = tile_prop_height(tile_at((int)floorf(e->x), (int)floorf(e->z)));
    if (y > 2) y = 0;
    y += eg;
    M4 mm = m4_mul(m4_translate(e->x, y, e->z), m4_mul(r_space(), m4_roty(e->ang)));
    r_draw(&MODELS[md], &mm, 0);
    if (e->d->script >= 0) {
      float p = 0.5f + 0.5f * sinf(g_time * 3);
      r_glow(e->x, y + 0.08f, e->z, 0.25f, 0.25f * p, 0.2f * p, 0.08f * p);
    }
    return;
  }
  HumanPose p;
  memset(&p, 0, sizeof p);
  p.t = e->animT;
  p.weapon = e->enemyDef >= 0 ? S.enemies[e->enemyDef].weapon : 0;
  p.hitT = e->hitT / 8.0f;
  if (e->dead) { p.anim = AN_DEAD; p.deadT = 1.0f - e->deadT / 24.0f; }
  else if (e->shootT > 0) p.anim = AN_SHOOT;
  else if ((e->hostile || e->ally) && e->state >= 2) p.anim = e->moving == 1 ? AN_RUN : AN_AIM; /* 2: krok w bok albo w tył z bronią na celu */
  else if (e->moving) p.anim = AN_WALK;
  else if (script_self() == e && script_blocking() && !e->atTable) p.anim = AN_TALK;
  else p.anim = e->d->pose ? e->d->pose : AN_IDLE;
  if (e->d->vk && !e->dead && !e->moving) { /* mieszkaniec z generatora: swoje zajęcie, dopóki ktoś nie zagada */
    p.prop = e->d->prop;
    if (e->d->lie) { p.anim = AN_IDLE; p.lie = 1; }
    else if (e->atTable) p.anim = AN_SIT;
    else if (e->d->clip && e->talkT <= 0) { p.anim = AN_CLIP; p.clip = e->d->clip - 1; }
    else if (e->talkT > 0) { p.anim = AN_TALK; p.prop = 0; }
    if (e->talkT > 0 && !e->d->lie) { p.look = 1; p.lx = W.px; p.lz = W.pz; p.ly = -0.04f; }
  }
  if (e->cop) patrol_pose(e, &p);
  if (e->dead && !ranny_zyje(&e->an)) p.mood = -1;
  else if (e->hostile && e->state >= 2 && !e->dead) { p.mood = KXF_ANGRY; p.moodK = 0.8f; }
  scena_pose(e, &p);
  if (p.anim == AN_AIM || p.anim == AN_SHOOT) {
    float d = sqrtf(dx * dx + dz * dz);
    p.aimPitch = atan2f(0.0f, d > 0.1f ? d : 0.1f);
  }
  float gy = eg + e->lift;
  if (e->d->pose == AN_SIT && !e->atTable && !e->dead && p.anim == AN_SIT) {
    M4 cm = m4_mul(m4_translate(e->x, gy, e->z), m4_mul(r_space(), m4_roty(e->ang + PI_F)));
    r_draw(&MODELS[MD_CHAIR], &cm, 0);
  }
  if (r_shadow_active()) { p.hairX = e->hairAx; p.hairZ = e->hairAz; }
  else {
    /* bezwładność włosów: prędkość z animacji, obrót z różnicy kąta */
    HairState hs = {e->hairAx, e->hairVx, e->hairAz, e->hairVz};
    float da = e->ang - e->prevAng;
    while (da > PI_F) da -= 2 * PI_F;
    while (da < -PI_F) da += 2 * PI_F;
    e->prevAng = e->ang;
    float spd = p.anim == AN_RUN ? 2.9f : p.anim == AN_WALK ? 1.4f : 0;
    human_hair_step(&hs, spd, da / (drawDt > 0 ? drawDt : 1.0f / 60), drawDt);
    e->hairAx = hs.ax; e->hairVx = hs.vx; e->hairAz = hs.az; e->hairVz = hs.vz;
    p.hairX = hs.ax; p.hairZ = hs.az;
  }
  p.st = &e->an;
  human_draw(e->htype, e->x, gy, e->z, e->ang, &p, 0);
}

/* świat (1) i ruchome postacie, auta, rekwizyty (2): te same funkcje w kadrze i w przebiegach cieni */
static void draw_ents(void) {
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis && (e->taken || !(e->dead && e->d->type == ENT_MOB))) continue;
    if (e->d->type == ENT_WARP || e->d->type == ENT_EVENT) continue;
    draw_ent(e);
  }
}
static void draw_scene(int what) {
  if (what & 1) { r_tag("miasto"); if (!lok_rzut()) city_draw(); if (Mi) { r_tag("wnętrza"); lok_draw(); lok_akcje_draw(); r_rooms_use(0); } }
  if (!(what & 2)) return;
  if (Mi) r_rooms_use(1); /* ludzie, auta i rzeczy pod dachem dostają światło pokoju, a nie nieba */
  r_tag("rekwizyty"); city_draw_props(); if (!S.maps[W.map].interior) brk_draw();
  r_tag("auta"); cars_draw(); woda_draw();
  akcja_draw(); crew_draw(); kompan_draw(); patrol_draw(); akcja_trunk_draw();
  r_tag("ulica"); streetlife_draw();
  r_tag("działki"); if (S.maps[W.map].city) { lots_draw(); station_draw(); }
  r_tag("postacie");
  scena_hero_draw(); fit_world_draw(what == 1);
  domy_draw();
  if (nlineup || wyst[1] > 0) draw_lineup();
  if (dbgMan.type >= 0) {
    HumanPose hp; memset(&hp, 0, sizeof hp); hp.t = g_time; hp.st = &dbgMan.an; hp.anim = dbgMan.anim; hp.weapon = dbgMan.anim == AN_AIM;
    if (!r_shadow_active()) { dbgMan.x += dbgMan.vx * drawDt; dbgMan.z += dbgMan.vz * drawDt; }
    if (dbgMan.clip >= 0 && g_time - dbgMan.t < human_clip_dur(dbgMan.clip)) { hp.anim = AN_CLIP; hp.clip = dbgMan.clip; }
    human_draw(dbgMan.type, dbgMan.x, world_ground_at(dbgMan.x, W.gy, dbgMan.z), dbgMan.z, dbgMan.yaw, &hp, 0);
  }
  draw_ents();
  r_tag("inne");
  r_rooms_use(0);
}

static void scene_lights(const MapDef *m) {
  int night = m->interior ? m->night : g_nightK > 0.45f;
  city_lights(g_time); combat_lights(); cars_lights(night); streetlife_lights(night); domy_lights(); fit_light(); wyrok_lights(); scena_lights(); patrol_lights();
}
/* pokój po drugiej stronie drzwi (po side_push): bez fizyki, więc rzeczy stoją tam, gdzie je zostawiono */
static void side_scene(int what) {
  if (what & 1) { r_tag("miasto"); city_draw(); }
  if (what & 2) { r_tag("postacie"); city_draw_frozen(); domy_draw(); draw_ents(); r_tag("inne"); }
}
static void side_lights(const RCam *c) { r_light(c->pos.x, c->pos.y + 0.3f, c->pos.z, 0.22f, 0.2f, 0.18f, 4.0f); city_lights(g_time); domy_lights(); r_lights_commit(); }
static void side_shadows(const RCam *c) { REnv e = env_for_map(M()); for (int k = RSH_STATIC; k <= RSH_RAIN; k++) if (r_shadow_begin(c, &e, k)) { side_scene(k == RSH_DYN ? 2 : 1); r_shadow_end(); } }
static void marker_draw(void) { /* słup światła nad celem misji */
  float mx, mz;
  if (world_marker_pos(&mx, &mz) && !M()->interior && !scena_on() && !akcja_active() && !patrol_scene()) {
    float p = 0.75f + 0.25f * sinf(g_time * 3.0f);
    /* miękki słup światła (od ziemi w górę, wygasa z wysokością) + poświata u podstawy */
    float mg = world_ground(mx, mz) + 0.05f;
    r_cone(mx, mg, mz, 0.34f, 0.22f, -10.0f, 2.6f * p, 1.8f * p, 0.55f * p);
    r_cone(mx, mg, mz, 0.12f, 0.08f, -10.0f, 2.0f * p, 1.6f * p, 0.7f * p);
    r_glow(mx, mg + 0.1f, mz, 0.9f, 0.5f * p, 0.34f * p, 0.1f * p);
  }
}
float camY_(void) { return camY; }
void world_draw(void) {
  MapDef *m = M();
  clock_update_env(); kol_dry();
  REnv env = env_for_map(m);
  r_set_night(m->interior ? 1.0f : g_nightK);
  /* interpolacja między krokami logiki (płynność przy monitorach > 60 Hz) */
  float a = g_alpha < 0 ? 0 : g_alpha > 1 ? 1 : g_alpha;
  if (fabsf(W.px - W.ppx) + fabsf(W.pz - W.ppz) > 1.0f) a = 1;
  float cx = W.ppx + (W.px - W.ppx) * a, cz = W.ppz + (W.pz - W.ppz) * a, cb = W.pbob + (W.bob - W.pbob) * a;
  float gy = plyw_on() ? W.gy : world_ground_at(cx, W.gy, cz);
  static double lastT; camY += winda_oko(&gy);
  float target = W.seated ? gy + W.seatEye : gy + 0.78f - 0.33f * W.crouch;
  if (fabsf(camY - target) > 0.5f) camY = target;
  float dt = (float)(g_time - lastT);
  lastT = g_time;
  if (dt < 0 || dt > 0.1f) dt = 1.0f / 60;
  drawDt = dt;
  camY += (target - camY) * (1 - powf(0.75f, dt * 60)); /* wygładzanie krawężników niezależne od FPS */
  float jump = W.jumpY - (W.landT > 0 ? sinf(W.landT * PI_F) * 0.035f : 0); /* skok bez wygładzania (krawężniki wygładzamy) */
  float ey = camY + cb + jump; /* pływak trzyma głowę nad falą: oko tuż pod powierzchnią dawało zielony pas na dole obrazu; w nurkowaniu po skoku nic się nie zmienia */
  if (plyw_on()) { float top = kxwa_h(cx, cz) + 0.085f, d = top - ey; if (d > 0 && d < 0.40f) { float k = CLAMP((d - 0.18f) / 0.22f, 0, 1); ey = top - d * k * k * (3 - 2 * k); } }
  RCam cam = {v3(cx, ey, cz), W.yaw, W.pitch, (float)g_cfg.fov * (1 - 0.24f * combat_aim())};
  int scene = (!scena_on() && patrol_cam(&cam)) || scena_cam(&cam) || garage_cam(&cam) || fit_cam(&cam), driving = scene || cars_camera(&cam, a) || streetlife_ride_cam(&cam, a);
  if (scene) cam.roll = 0;
  if (!scene && (akcja_cam(&cam) || sen_cam(&cam))) driving = 1;
  if (dbgCamOn) { cam.pos = v3(dbgCam[0], dbgCam[1], dbgCam[2]); cam.yaw = dbgCam[3]; cam.pitch = dbgCam[4]; driving = 1; }
  if (KX_ENV("KX_CAM")) fprintf(stderr, "cam %.4f %.4f %.4f fov %.1f dt %.4f\n", cam.pos.x, cam.pos.y, cam.pos.z, cam.fov, dt);
  RCam oth; RPortal po; float cut[4]; int pz = scene || dbgCamOn ? PZ_NIC : przejscie_view(a, &cam, &oth, &po, cut);
  { static float dn, ex; static int lm = -1; float d1 = m->interior ? 0 : 1 - g_nightK, k = lm != W.map && !pz ? 1 : fminf(1, dt * 3.5f); lm = W.map; dn += (d1 - dn) * k; ex += (env.exposure - ex) * k; env.exposure = ex; gradeDay = dn; } /* oko przyzwyczaja się do pokoju */
  if (pz == PZ_WYJSCIE || pz == PZ_WYJSCIE_ZAMK) { /* stoimy jeszcze w pokoju, choć świat już jest tym za drzwiami */
    for (int k = RSH_STATIC; k <= RSH_RAIN; k++) if (r_shadow_begin(&oth, &env, k)) { draw_scene(k == RSH_DYN ? 2 : 1); r_shadow_end(); }
    side_push(); side_shadows(&cam);
    REnv es = env_for_map(M()); es.exposure = env.exposure; r_set_night(1.0f);
    r_frame_begin(&cam, &es); side_lights(&cam); side_scene(3);
    if (pz == PZ_WYJSCIE && r_portal_begin(&po, &oth, &env, m->interior ? g_spaceK : 1, m->interior ? 1.0f : g_nightK)) {
      side_pop();
      r_light(oth.pos.x, oth.pos.y + 0.3f, oth.pos.z, 0.22f, 0.2f, 0.18f, 4.0f); scene_lights(m); r_lights_commit();
      r_clip(cut); draw_scene(3); r_clip(NULL);
      marker_draw(); city_glows(); if (!m->interior) town_dynamic_draw();
      r_glow_flush(); if (!m->interior) r_precip(env.rain, env.snowfall, 0);
      side_push(); r_portal_end();
    }
    przejscie_draw(0); city_glows(); r_glow_flush();
    if (!g_hudOff) combat_draw_view();
    side_pop();
    r_grade(0.96f + 0.06f * gradeDay, 0.8f - 0.45f * gradeDay, 0.80f - 0.35f * gradeDay, 0); r_frame_end();
    return;
  }
  for (int k = RSH_STATIC; k <= RSH_RAIN; k++) if (r_shadow_begin(&cam, &env, k)) { draw_scene(k == RSH_DYN ? 2 : 1); r_shadow_end(); }
  if (pz == PZ_WEJSCIE) { side_push(); side_shadows(&oth); side_pop(); }
  RMirror mir; if (cars_mirror(&cam, &mir) && r_mirror_begin(cam.pos, &env, &mir)) { scene_lights(m); r_lights_commit(); draw_scene(3); r_mirror_end(); }
  r_frame_begin(&cam, &env);
  if (!driving) r_light(cx, cam.pos.y + 0.3f, cz, 0.22f, 0.2f, 0.18f, 4.0f); /* delikatne doświetlenie wokół gracza */
  scene_lights(m);
  r_lights_commit();
  if (pz == PZ_ZA) r_clip(cut); /* mur wokół drzwi jest jeszcze przed oczami */
  draw_scene(3);
  r_clip(NULL);
  if (pz == PZ_WEJSCIE) {
    side_push(); REnv es = env_for_map(M()); float sk = g_spaceK; side_pop();
    if (r_portal_begin(&po, &oth, &es, sk, 1.0f)) { side_push(); side_lights(&oth); r_clip(cut); side_scene(3); r_clip(NULL); city_glows(); r_glow_flush(); side_pop(); r_portal_end(); }
  }
  if (pz) przejscie_draw(pz >= PZ_ZA);
  lom_draw(); plyw_draw();
  marker_draw();
  combat_draw_world();
  city_glows();
  city_steam(g_time);
  if (!m->interior) town_dynamic_draw(); /* światła sygnalizacji, dym, fontanna, latarnia morska */
  r_glow_flush();
  if (!m->interior && !W.ride) r_precip(env.rain, env.snowfall, scena_on() ? 1.7f : driving ? 1.2f : 0);
  if (!script_blocking() && g_mode == MODE_WORLD && !driving && !W.seated && !W.ride && !g_hudOff) { if (Mi) r_rooms_use(1); combat_draw_view(); r_rooms_use(0); }
  float hurt = W.hurtT / 18.0f;
  { float dn = gradeDay; r_grade(0.96f + 0.06f * dn, 0.8f - 0.45f * dn, 0.80f - 0.35f * dn + hurt * 0.8f, 0); }
  r_frame_end();
}

/* nakładki UI świata: podpowiedź interakcji, nazwa lokacji, HUD */
int g_hudOff; /* debug: kadry bez HUD-u i broni */
void world_draw_ui(void) {
  if (g_hudOff) return;
  if (!script_blocking()) { if (!akcja_active() && !wyrok_active() && !patrol_scene()) hud_draw(); if (g_mode == MODE_WORLD && !patrol_scene()) { patrol_hud(); wyrok_hud(); mission_hud(); akcja_hud(); domy_hud(); if (S.maps[W.map].city) station_hud(); } } /* scena przy aucie ma własny interfejs */
  if (!script_blocking() && !W.trans && g_mode == MODE_WORLD) {
    Ent *t = look_target(NULL);
    char b[200] = "";
    const char *dp = station_holding() ? station_prompt() : car_player() < 0 && world_enemies_alive() == 0 ? domy_prompt(t, t ? NULL : look_door()) : NULL;
    if (plyw_on()) snprintf(b, sizeof b, "%s", plyw_hint() ? plyw_hint() : "");
    else if (!t && !station_holding() && ranny_prompt()) snprintf(b, sizeof b, "%s", ranny_prompt());
    else if (!t && !station_holding() && scenki_prompt()) snprintf(b, sizeof b, "%s", scenki_prompt());
    else if (dp) snprintf(b, sizeof b, "%s", dp);
    else if (station_holding()) b[0] = 0;
    else if (t) {
      const char *nm = t->d->type == ENT_NPC ? "Rozmawiaj" : "Zbadaj";
      if (t->d->script >= 0) { /* czytelniejsze podpowiedzi dla przedmiotów domowych */
        const char *sn = S.scripts[t->d->script].name;
        if (!strcmp(sn, "s_dom_radio")) nm = "Włącz radio";
        else if (!strcmp(sn, "s_dom_gramofon")) nm = "Włącz gramofon";
      }
      int sp = speaker_find(t->d->id);
      if (sp >= 0 && t->d->type == ENT_NPC) snprintf(b, sizeof b, "%s  \xe2\x80\x94  %s", nm, S.speakers[sp].name);
      else snprintf(b, sizeof b, "%s", nm);
    } else {
      Ent *door = look_door();
      if (door && door->d->toMap >= 0 && S.maps[W.map].interior && S.maps[door->d->toMap].city) snprintf(b, sizeof b, "Wyjdź na ulicę");
      else if (door && door->d->toMap >= 0) snprintf(b, sizeof b, "Wejdź  \xe2\x80\x94  %s", S.maps[door->d->toMap].name);
      else if (door && door->d->toMap == WARP_BACK) snprintf(b, sizeof b, "Wyjdź na ulicę");
      else {
        int sg;
        if (trm_prompt()) snprintf(b, sizeof b, "%s", trm_prompt());
        else if (car_player() < 0 && world_enemies_alive() == 0 && city_shop_at(W.px, W.pz, sinf(W.yaw), cosf(W.yaw), &sg) >= 0 && shop_interior(sg)) {
          int o, c; shop_hours(sg, &o, &c);
          if (o == 0 && c == 24) snprintf(b, sizeof b, "Wejdź  \xe2\x80\x94  %s  (całą dobę)", shop_name(sg));
          else if (shop_is_open(sg)) snprintf(b, sizeof b, "Wejdź  \xe2\x80\x94  %s  (do %d:00)", shop_name(sg), c % 24);
          else snprintf(b, sizeof b, "%s  \xe2\x80\x94  zamknięte (%d:00–%d:00)", shop_name(sg), o, c % 24);
        }
        else if (car_player() < 0 && world_enemies_alive() == 0 && streetlife_station() >= 0) snprintf(b, sizeof b, "Kolejka „L”  \xe2\x80\x94  stacja %s", town_station_name(streetlife_station()));
        else if (car_player() < 0 && world_enemies_alive() == 0 && station_prompt()) snprintf(b, sizeof b, "%s", station_prompt());
        else if (car_player() < 0 && world_enemies_alive() == 0 && auta_prompt()) snprintf(b, sizeof b, "%s", auta_prompt());
        else if (car_player() < 0 && world_enemies_alive() == 0 && people_talk_near()) snprintf(b, sizeof b, "Zagadnij");
        else if (car_player() < 0 && sen_can()) snprintf(b, sizeof b, "Idź spać");
        else if (kol_prompt()) snprintf(b, sizeof b, "%s", kol_prompt());
        else if (!W.seated && world_enemies_alive() == 0 && city_seat_at(W.px, W.pz, sinf(W.yaw), cosf(W.yaw)) >= 0) snprintf(b, sizeof b, "Usiądź");
      }
    }
    if (car_player() >= 0 || akcja_active() || domy_busy() || sen_active() || wyrok_active() || patrol_scene() || patrol_holds()) b[0] = 0;
    if (W.ride) snprintf(b, sizeof b, "Przewiń przejazd");
    hud_prompt(b); hud_info(kol_info());
  } else hud_prompt(NULL);
  {
    const char *who, *ln; float al;
    if (people_subtitle(&who, &ln, &al)) hud_subtitle(who, ln, UI_H - 150, al); /* słowo od przechodnia */
  }
  if (autosave_indicator() > 0) {
    int t = autosave_indicator();
    float a = t > 130 ? (150 - t) / 20.0f : t < 30 ? t / 30.0f : 1.0f;
    float x = UI_W / 2.0f - 62, y = UI_H - 46;
    for (int k = 0; k < 8; k++) { /* kręcące się promienie */
      float ang = k * 0.785f;
      d2_line(x + cosf(ang) * 5, y + sinf(ang) * 5, x + cosf(ang) * 9, y + sinf(ang) * 9, 1.8f, kxu_a(UI_GOLD, a * (0.2f + 0.8f * fmodf(1 + k / 8.0f - g_time * 1.1f + 1000, 1))));
    }
    kxu_caps(FONT_BOLD, 12, x + 20, y - 8, "Zapisywanie", 0.16f, kxu_a(UI_CREAM, a));
  }
  if (!akcja_active() && !patrol_scene()) hud_banner(W.banner, script_active() || domy_busy() ? 0 : W.bannerT, 170);
}
