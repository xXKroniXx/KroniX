/* Wydarzenia miejskie: co jakiś czas przy chodniku w pobliżu gracza ktoś ma sprawę (@event w danych).
 * Zdarzenie to 1–3 postacie i skrypt, który uruchamia rozmowa; skrypt może używać poleceń misji. */
#include "engine.h"
#include <string.h>

int city_tile(int x, int z);
static struct { int on, ev, ent[3], started, cool, last[6]; float x, z; } E;
static EntDef evDef[3];

void events_reset(void) { int c = E.cool, l[6]; memcpy(l, E.last, sizeof l); memset(&E, 0, sizeof E); E.cool = c < 900 ? 900 : c; memcpy(E.last, l, sizeof l); for (int i = 0; i < 3; i++) E.ent[i] = -1; }
int events_blip(float *x, float *z) { if (!E.on || E.started) return 0; *x = E.x; *z = E.z; return 1; }

static int allowed(const EventDef *d) {
  int h = H.clock / 60;
  if (d->h0 <= d->h1 ? h < d->h0 || h >= d->h1 : h < d->h0 && h >= d->h1) return 0;
  for (int k = 0; k < 3; k++) if (d->condVar[k] >= 0 && (H.vars[d->condVar[k]] != 0) == d->condNeg[k]) return 0;
  if (d->region >= 0 && d->region != W.region) return 0;
  return 1;
}
static int spot(float *ox, float *oz) { /* wolny chodnik niedaleko, ale za rogiem, za plecami albo daleko: nikt nie wyskakuje na oczach gracza */
  for (int t = 0; t < 140; t++) {
    float a = W.yaw + ((rand() % 2000) / 1000.0f - 1) * (t < 70 ? 1.0f : 3.1f), r = 14 + rand() % (t < 50 ? 22 : 40);
    int x = (int)(W.px + sinf(a) * r), z = (int)(W.pz + cosf(a) * r);
    if (city_tile(x, z) != ',' || town_road_over((float)x, (float)z)) continue;
    if (city_tile(x + 1, z) != ',' && city_tile(x, z + 1) != ',') continue;
    if (streetlife_ped_near(x + 0.5f, z + 0.5f, 1.5f) || !people_unseen(x + 0.5f, z + 0.5f)) continue;
    *ox = x + 0.5f; *oz = z + 0.5f;
    return 1;
  }
  return 0;
}
static void start(int ev, float x, float z) {
  EventDef *d = &S.events[ev];
  for (int i = 0; i < 3; i++) {
    E.ent[i] = -1;
    if (!d->sprite[i][0] || W.n >= MAX_ENTS) continue;
    EntDef *q = &evDef[i];
    memset(q, 0, sizeof *q);
    q->type = ENT_NPC; q->script = i ? -1 : d->script; q->toMap = -1;
    snprintf(q->id, sizeof q->id, "event%d", i); snprintf(q->sprite, sizeof q->sprite, "%s", d->sprite[i]);
    q->condVar[0] = q->condVar[1] = q->condVar[2] = -1;
    int alongX = city_tile((int)x + 1, (int)z) == ',';
    float ex = x + (alongX ? (i == 1 ? 0.75f : i == 2 ? -0.75f : 0) : 0), ez = z + (alongX ? 0 : (i == 1 ? 0.75f : i == 2 ? -0.75f : 0));
    q->x = (int)ex; q->y = (int)ez;
    Ent *e = &W.ents[W.n];
    memset(e, 0, sizeof *e);
    e->d = q; e->x = e->homeX = ex; e->z = e->homeZ = ez; e->vis = 1; e->enemyDef = -1; e->htype = human_find(q->sprite);
    e->ang = atan2f(W.px - ex, W.pz - ez);
    E.ent[i] = W.n++;
  }
  E.on = 1; E.ev = ev; E.x = x; E.z = z; E.started = 0;
  memmove(E.last + 1, E.last, sizeof E.last - sizeof E.last[0]); E.last[0] = ev + 1;
  if (d->call[0]) ui_toast(d->call);
}
static void finish(void) {
  for (int i = 0; i < 3; i++) if (E.ent[i] >= 0 && E.ent[i] < W.n) { Ent *e = &W.ents[E.ent[i]]; e->vis = 0; e->dead = 1; e->deadT = 0; }
  E.on = 0; E.cool = 60 * (75 + rand() % 90);
}
int events_turn(const char *sprite, float *x, float *z, float *ang) { /* postać zdarzenia staje się przeciwnikiem tam, gdzie stoi (bez sobowtóra) */
  for (int i = 0; E.on && i < 3; i++) if (E.ent[i] >= 0 && E.ent[i] < W.n && !strcmp(evDef[i].sprite, sprite)) { Ent *e = &W.ents[E.ent[i]]; if (!e->vis || e->dead) continue; *x = e->x; *z = e->z; *ang = e->ang; e->vis = 0; E.ent[i] = -1; return 1; }
  return 0;
}
int events_force(const char *id) { /* test */
  float x, z;
  for (int i = 0; i < S.nevents; i++) if (!strcmp(S.events[i].id, id) && spot(&x, &z)) { if (E.on) finish(); start(i, x, z); return 1; }
  return 0;
}
void events_update(void) {
  if (!S.maps[W.map].city || !S.nevents) return;
  if (E.on) {
    float dx = E.x - W.px, dz = E.z - W.pz, d2 = dx * dx + dz * dz;
    Ent *e = E.ent[0] >= 0 ? &W.ents[E.ent[0]] : NULL;
    if (!E.started && e && script_self() == e) { E.started = 1; if (S.events[E.ev].once) H.vars[S.events[E.ev].doneVar] = 1; }
    if (E.started && !script_active()) { if (e) e->d->script = -1; if (d2 > 14 * 14 && (d2 > 90 * 90 || people_unseen(E.x, E.z))) finish(); }
    else if (!E.started && d2 > 75 * 75 && (d2 > 110 * 110 || people_unseen(E.x, E.z))) finish();
    return;
  }
  if (g_autoplay || g_testdrv || script_active() || tycoon_mission_active() || world_enemies_alive() || law_stars() || W.trans || W.ride || W.seated) return;
  if (E.cool > 0) { E.cool--; return; }
  if (W.time % 60) return;
  int tot = 0, w[MAX_EVENTS];
  for (int i = 0; i < S.nevents; i++) {
    w[i] = 0;
    if (!allowed(&S.events[i])) continue;
    w[i] = S.events[i].weight;
    for (int k = 0; k < 6; k++) if (E.last[k] == i + 1) w[i] = 0; /* bez powtórek z rzędu */
    tot += w[i];
  }
  if (tot <= 0) { E.cool = 600; return; }
  int r = rand() % tot, ev = 0;
  for (; ev < S.nevents - 1 && r >= w[ev]; ev++) r -= w[ev];
  float x, z;
  if (spot(&x, &z)) start(ev, x, z);
  else E.cool = 240;
}
