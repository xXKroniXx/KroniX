/* Walka FPP: bronie gracza (naboje: pociski.c), widok broni, HUD, sztuczna inteligencja
 * przeciwników i sojuszników (wykrywanie, pościg po siatce, strzelanie). */
#include "engine.h"
#include "lokale.h"
#include "kx_nav.h"

const char *WPN_NAMES[WPN_COUNT] = {"Pięści", "Colt 1911", "Strzelba", "Thompson"};
typedef struct { int dmg, delay, pellets, clip, sfx, autof; float spread, range; } WpnDef;
static const WpnDef WD[WPN_COUNT] = {
  {16, 22, 1, 0, SFX_PUNCH, 0, 0.0f, 1.15f},
  {30, 14, 1, 7, SFX_PISTOL, 0, 0.012f, 40.0f},
  {14, 46, 7, 6, SFX_SHOTGUN, 0, 0.08f, 16.0f},
  {18, 6, 1, 50, SFX_TOMMY, 1, 0.04f, 35.0f},
};
/* broń wroga: opóźnienie między strzałami i zasięg */
static const int EN_DELAY[WPN_COUNT] = {40, 58, 85, 34};
static const float EN_RANGE[WPN_COUNT] = {1.0f, 14.0f, 9.0f, 15.0f};

static struct {
  int since; /* klatki od ostatniego strzału */
  int reloadF, reloadTot, reloadN, reloadE; /* przeładowanie: która klatka i z ilu, naboje do włożenia, czy komora była pusta */
  int cool, reloadT, kick, flashT, hitMark, swapT, punchT, aimEnemy;
  int fistsT;          /* ile klatek pięści zostają na widoku (pokazuje je dopiero cios albo garda) */
  int guardT, blockT;  /* od ilu klatek trwa garda; odrzut po bloku */
  int hand, combo, comboT, hitIn; /* bijąca ręka, numer ciosu w serii, chwila trafienia */
  float raise, guard, aim;
  int calm; float hol;  /* ile klatek spokoju brakuje do schowania broni pod marynarkę; 0 w ręku .. 1 schowana */
} C;
#define PUNCH_T 16

/* cząstki: krew (kropelki), iskry (świecące), dym */
typedef struct { float x, y, z, vx, vy, vz; int t, life; u32 c; int kind; } Spark;
#define NSPARK 160
static Spark sparks[NSPARK];
static int sparkNext;

void combat_init(void) { pociski_reset(); memset(&C, 0, sizeof C); C.since = 9999; memset(sparks, 0, sizeof sparks); }

static void spark1(float x, float y, float z, float vx, float vy, float vz, int life, u32 c, int kind) {
  Spark *s = &sparks[sparkNext];
  sparkNext = (sparkNext + 1) % NSPARK;
  *s = (Spark){x, y, z, vx, vy, vz, life, life, c, kind};
}
static float frand(void) { return (rand() % 2001) / 1000.0f - 1.0f; }
/* c == czerwony -> krew, inaczej iskry/pył */
/* snop z uderzenia (p w świecie): 0 iskry, 1 odłamki szkła, 2 odpryski w barwie combat_chips */
static u32 chipC = 0xFF8A8478;
void combat_chips(u32 c) { chipC = c; }
void combat_burst(V3 p, V3 dir, int n, int kind) {
  if (!g_render) return;
  for (int i = 0; i < n; i++) { float a = 0.02f + 0.04f * (rand() % 100) * 0.01f; spark1(p.x, p.y - W.gy, p.z, dir.x * a + frand() * 0.02f, dir.y * a + 0.012f + frand() * 0.016f, dir.z * a + frand() * 0.02f, kind ? 30 + rand() % 25 : 8 + rand() % 10, kind == 1 ? 0xFFBFD0D8 : kind == 2 ? chipC : 0xFFFFC060, kind == 0 ? 1 : kind == 1 ? 3 : 4); }
}
static void spark(float x, float y, float z, u32 c) {
  int blood = ((c >> 16) & 255) > 150 && ((c >> 8) & 255) < 120;
  for (int k = 0; k < (blood ? 9 : 6); k++) {
    if (blood) spark1(x, y, z, frand() * 0.02f, 0.01f + frand() * 0.015f, frand() * 0.02f, 30 + rand() % 20, 0xFF6A0A0E, 0);
    else spark1(x, y, z, frand() * 0.03f, 0.02f + frand() * 0.02f, frand() * 0.03f, 10 + rand() % 8, 0xFFFFC060, 1);
  }
  if (!blood) spark1(x, y, z, 0, 0.003f, 0, 40, 0xFF8A8478, 2);
}

static void alert_noise(float x, float z, float radius) {
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->dead || !(e->hostile || e->ally)) continue;
    float dx = e->x - x, dz = e->z - z;
    if (dx * dx + dz * dz < radius * radius && e->state < 2) { e->state = 1; e->stateT = 10 + rand() % 20; }
  }
}

static float bullet_block_t(float ox, float oy, float oz, float dx, float dy, float dz, float range) {
  /* wysokości bezwzględne: wzgórza, nasyp i estakada mają własny poziom gruntu */
  float g = W.gy;
  int k = 0;
  for (float t = 0.05f; t < range; t += 0.04f, k++) {
    float x = ox + dx * t, ya = oy + dy * t, z = oz + dz * t;
    if (k % 6 == 0) g = world_ground_at(x, ya, z);
    float y = ya - g;
    if (y < 0.0f) return t;
    if (k % 3 == 0 && t > 0.4f && y < 0.84f && cars_block(x, z, -0.05f)) return t; /* karoseria osłania */
    int tx = (int)floorf(x), tz = (int)floorf(z);
    if (world_solid_at(x, z)) {
      MapDef *m = &S.maps[W.map];
      int c = (tx >= 0 && tz >= 0 && tx < m->w && tz < m->h) ? TL(m, tx, tz) : 'x';
      /* niskie rekwizyty zatrzymują tylko nisko lecące kule */
      float h = 9.0f;
      if (strchr("XktbhPdeBAm", c)) h = 0.6f;
      if (strchr("TpLFIY", c)) h = (c == 'T') ? 2.4f : 0.0f;
      if (c == 'c' || c == 'C') h = 0.8f;
      if (c >= 128 || (c >= '1' && c <= '8')) h = tile_prop_height(c); /* meble: kula przelatuje nad niskimi */
      if (y < h) return t;
    }
  }
  return range;
}

/* ostatnie trafienie: miejsce i pęd (szmaciana lalka upada zgodnie z nim) */
static V3 hitP, hitD;
static int hitPart = HC_BODY, hitWpn = WPN_PISTOL;
static void set_hit(V3 at, float dx, float dy, float dz, float k) { hitP = at; hitD = v3(dx * k, dy * k, dz * k); }
static const float HIT_PUSH[WPN_COUNT] = {1.5f, 1.3f, 3.4f, 1.0f};
static void kill_ent(Ent *e, int byPlayer) {
  e->dead = 1;
  e->deadT = 24;
  { float sp = e->an.a.spd * (e->moving ? 1 : 0), gy = world_ground_at(e->x, W.gy, e->z);
    if (hitD.x == 0 && hitD.y == 0 && hitD.z == 0) { hitP = v3(e->x, gy + 0.6f, e->z); hitD = v3(-sinf(e->ang) * 0.8f, 0, -cosf(e->ang) * 0.8f); }
    human_drop(&e->an, e->htype, e->x, gy, e->z, e->ang, v3(sinf(e->ang) * sp, 0, cosf(e->ang) * sp), hitP, hitD);
    hitD = v3(0, 0, 0); }
  int zyje = ranni_fall(&e->an, e->htype, &e->x, &e->z, &e->ang, e, -1, hitPart, hitWpn); hitPart = HC_BODY; hitWpn = WPN_PISTOL;
  e->state = 0;
  sfx_play(zyje ? SFX_HURT : SFX_DIE);
  if (byPlayer && e->cop) law_crime(zyje || (H.weapon == WPN_FISTS && car_player() < 0) ? CR_COPHIT : CR_COPKILL, e->x, e->z); /* pięściami tylko ogłuszony */
  if (byPlayer && e->enemyDef >= 0 && e->hostile) {
    int cash = S.enemies[e->enemyDef].cash;
    if (cash > 0) {
      H.gold += cash;
      char b[32];
      snprintf(b, sizeof b, "+%d $", cash);
      ui_toast(b);
    }
    int w = H.weapon;
    if (w == WPN_PISTOL) H.ammo[w] += 4;
    else if (w == WPN_TOMMY) H.ammo[w] += 12;
    else if (w == WPN_SHOTGUN) H.ammo[w] += 2;
  }
}

static void damage_ent(Ent *e, int dmg, int byPlayer);
void combat_blood(V3 at, V3 dir) { if (g_render) for (int k = 0; k < 10; k++) spark1(at.x, at.y - W.gy, at.z, dir.x * 0.010f + frand() * 0.013f, 0.006f + frand() * 0.012f, dir.z * 0.010f + frand() * 0.013f, 28 + rand() % 20, 0xFF6A0A0E, 0); }
/* kula w postać: owner 0 gracz, 1 wróg, 2 sojusznik */
void combat_bullet(Ent *e, int w, float dmg, int owner, V3 at, V3 dir, int part) {
  int head = part == HC_HEAD; if (e->spawnT > 0) return;
  if (e->dead) { if (ranny_zyje(&e->an)) { combat_blood(at, dir); ranny_bullet(&e->an, at, dir, part); if (owner == 0) { C.hitMark = head ? 14 : 8; if (e->cop && !ranny_zyje(&e->an)) law_crime(CR_COPKILL, e->x, e->z); } } return; }
  combat_blood(at, dir);
  if (!e->hostile && !e->ally) { e->hitT = 8; return; } /* postacie z rozmów są nietykalne */
  if (owner == 0 && e->ally) return;
  if ((owner == 1 && e->hostile) || (owner == 2 && e->ally)) dmg *= 0.25f; /* swój trafił swojego */
  set_hit(at, dir.x, dir.y + 0.05f, dir.z, HIT_PUSH[w] * (w == WPN_SHOTGUN ? 0.55f : 1));
  hitPart = part; hitWpn = w; damage_ent(e, (int)(dmg + 0.5f), owner == 0); hitPart = HC_BODY; hitWpn = WPN_PISTOL;
  if (owner == 0) C.hitMark = head ? 14 : 8;
}
/* próby: najbliższy wróg dostaje kulę w głowę (h), tułów (b), rękę (a) albo nogę (l); sure = na pewno przeżyje */
void combat_debug_hit(int c, int sure) {
  Ent *b = NULL; float bd = 1e9f; for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (!e->vis || !e->hostile || (e->dead && !ranny_zyje(&e->an))) continue; float d = hypotf(e->x - W.px, e->z - W.pz); if (d < bd) { bd = d; b = e; } }
  if (!b) { printf("traf: brak wroga\n"); return; }
  extern int g_ranny_pewny; int part = c == 'h' ? HC_HEAD : c == 'a' ? HC_ARM : c == 'l' ? HC_LEG : HC_BODY, w = c == 'f' ? WPN_FISTS : WPN_PISTOL; float dx = (b->x - W.px) / bd, dz = (b->z - W.pz) / bd;
  b->spawnT = 0; if (!b->dead) b->hp = 1; g_ranny_pewny = sure; combat_bullet(b, w, 50, 0, v3(b->x, world_ground_at(b->x, W.gy, b->z) + (part == HC_HEAD ? 0.84f : part == HC_LEG ? 0.3f : 0.62f), b->z), v3(dx, 0, dz), part); g_ranny_pewny = 0;
}
void combat_min_ammo(void) {
  for (int w = 1; w < WPN_COUNT; w++) if (H.hasWpn[w] && H.ammo[w] < WD[w].clip * 2) H.ammo[w] = WD[w].clip * 2;
}
void combat_kill(Ent *e) { if (!e->dead) { e->hp = 0; kill_ent(e, 0); } }
void combat_damage_ent(Ent *e, int dmg) { damage_ent(e, dmg, 1); }
static void damage_ent(Ent *e, int dmg, int byPlayer) {
  if (e->dead) return;
  if (!byPlayer) dmg = wyrok_dmg(e, dmg);
  e->hp -= dmg;
  e->hitT = 8;
  if (e->state < 2) e->state = 2;
  if (byPlayer && e->cop && e->hp > 0) law_crime(CR_COPHIT, e->x, e->z);
  if (e->hp <= 0) kill_ent(e, byPlayer);
}

static Ent *ray_ent(float ox, float oy, float oz, float dx, float dy, float dz, float maxT, int wantHostile, float *hitT, float *hitY) {
  Ent *best = NULL;
  float bt = maxT;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->dead || e->spawnT > 0) continue;
    if (wantHostile ? !e->hostile : !(e->ally)) continue;
    float fx = ox - e->x, fz = oz - e->z, r = 0.26f * g_spaceK;
    float a = dx * dx + dz * dz, b = 2 * (dx * fx + dz * fz), c = fx * fx + fz * fz - r * r;
    float disc = b * b - 4 * a * c;
    if (disc < 0 || a < 1e-6f) continue;
    float t = (-b - sqrtf(disc)) / (2 * a);
    if (t < 0 || t > bt) continue;
    float y = oy + dy * t - world_ground_at(e->x, oy, e->z);
    if (y < 0 || y > 0.93f) continue;
    bt = t; best = e;
    if (hitY) *hitY = y;
  }
  if (hitT) *hitT = bt;
  return best;
}

/* zwraca odległość trafienia (range = pudło) */
static float player_shot(float spreadYaw, float spreadPitch, int dmg, float range) {
  float yaw = W.yaw + spreadYaw, pitch = W.pitch + spreadPitch;
  float dx = sinf(yaw) * cosf(pitch) * g_spaceK, dy = sinf(pitch), dz = cosf(yaw) * cosf(pitch) * g_spaceK; /* wnętrza: skala pozioma */
  float oy = W.gy + 0.78f;
  float wt = bullet_block_t(W.px, oy, W.pz, dx, dy, dz, range);
  float ht, hy;
  Ent *e = ray_ent(W.px, oy, W.pz, dx, dy, dz, wt, 1, &ht, &hy);
  float pt, ch = cosf(pitch) * g_spaceK; int kto = 0;
  if (ch > 0.8f && (kto = streetlife_shot(W.px, W.pz, dx / ch, dz / ch, e ? ht * ch : wt * ch, &pt)) && oy + dy * pt - W.gy > 0 && oy + dy * pt - W.gy < 0.95f) {
    spark(W.px + dx / ch * pt, oy + dy * pt, W.pz + dz / ch * pt, 0xFFB13E53);
    if (kto == 1) law_crime(CR_HIT, W.px, W.pz);
    return pt;
  }
  if (e) {
    int head = hy > 0.74f;
    set_hit(v3(W.px + dx * ht, oy + dy * ht, W.pz + dz * ht), dx, dy + (H.weapon == WPN_FISTS ? 0.25f : 0.05f), dz, HIT_PUSH[H.weapon]);
    if (H.weapon == WPN_FISTS && e->state == 0 && !e->cop) { dmg = e->hp; ui_toast("Ogłuszony po cichu"); }
    hitPart = head ? HC_HEAD : HC_BODY; hitWpn = H.weapon; damage_ent(e, head ? dmg * 2 : dmg, 1); hitPart = HC_BODY; hitWpn = WPN_PISTOL;
    C.hitMark = head ? 14 : 8;
    spark(W.px + dx * ht, oy + dy * ht, W.pz + dz * ht, 0xFFB13E53);
  }
  return e ? ht : wt;
}

/* wymiana ciosów: czy gracz trzyma gardę i czy celuje z broni */
float combat_guard(void) { return station_holding() ? 0 : C.guard; }
void combat_schowaj(void) { C.calm = 0; C.hol = 1; } /* siada do stolika, wchodzi do kościoła */
float combat_schowana(void) { return Mi && H.weapon != WPN_FISTS ? C.hol : 0; }
float combat_aim(void) { return H.weapon != WPN_FISTS && !station_holding() && C.hol < 0.5f ? C.aim : 0; }
/* cios wręcz w gracza: garda od przodu zbija większość siły, uniesiona w ostatniej chwili (paruje) odrzuca napastnika */
static void melee_hit_player(Ent *e, int dmg) {
  float dx = e->x - W.px, dz = e->z - W.pz, d = sqrtf(dx * dx + dz * dz) + 1e-4f;
  if (C.guard > 0.45f && (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d > 0.2f) {
    C.blockT = 12;
    if (C.guardT < 14) { e->cool += 50; e->hitT = 8; C.hitMark = 8; sfx_play(SFX_PUNCH); return; }
    sfx_play(SFX_BLOCK);
    dmg = dmg / 6;
    if (dmg <= 0) return;
  }
  world_hurt_player(dmg);
}

static void reload_start(void) {
  int w = H.weapon, need = WD[w].clip - H.clip[w];
  C.reloadN = need < H.ammo[w] ? need : H.ammo[w]; C.reloadE = H.clip[w] <= 0; C.reloadF = 0;
  C.reloadTot = C.reloadT = weapon_reload_frames(w, C.reloadN, C.reloadE);
}
static void reload_step(void) {
  int w = H.weapon, ev = weapon_reload_event(w, ++C.reloadF, C.reloadN, C.reloadE), got = 0;
  if (ev >= 0) sfx_play(ev);
  if (ev == SFX_MAGOUT && w == WPN_PISTOL) weapon_mag_drop(w);
  if (ev == SFX_MAGIN) got = WD[w].clip - H.clip[w];
  if (ev == SFX_SHELL) got = 1;
  if (got > H.ammo[w]) got = H.ammo[w];
  H.clip[w] += got; H.ammo[w] -= got;
  if (w == WPN_SHOTGUN && in.pressed[BTN_FIRE]) { /* po jednym naboju: strzał przerywa ładowanie, ten w dłoni jeszcze wchodzi */
    int n = weapon_reload_shell(C.reloadF);
    if (n < C.reloadN) { C.reloadN = n; C.reloadTot = weapon_reload_frames(w, n, C.reloadE); }
  }
  C.reloadT = C.reloadTot - C.reloadF;
}

static void fire(void) {
  int w = H.weapon;
  const WpnDef *d = &WD[w];
  if (w != WPN_FISTS) {
    if (H.clip[w] <= 0) {
      if (H.ammo[w] > 0) reload_start();
      else { sfx_play(SFX_EMPTY); C.cool = 20; }
      return;
    }
    H.clip[w]--;
    C.flashT = 4; C.since = 0;

    alert_noise(W.px, W.pz, 16.0f); lok_strzal();
    if (!S.maps[W.map].interior) { streetlife_scare(W.px, W.pz, 15); cars_scare(W.px, W.pz); law_crime(CR_SHOT, W.px, W.pz); }
  } else { /* cios: lewy, prawy, a co trzeci to sierpowy; trafia dopiero po wyproście ręki */
    if (C.comboT <= 0) C.combo = 0;
    C.hand = C.combo % 3 == 1 ? 0 : C.combo % 3 == 0;
    C.punchT = PUNCH_T; C.fistsT = 270; C.comboT = 46; C.hitIn = C.raise < 0.4f ? 8 : 5;
    C.cool = C.combo % 3 == 2 ? 26 : 15;
    C.combo++;
    sfx_play(SFX_SWING);
    return;
  }
  sfx_play(d->sfx);
  C.cool = d->delay;
  C.kick = w == WPN_SHOTGUN ? 14 : w == WPN_TOMMY ? 4 : 8;
  for (int p = 0; p < d->pellets; p++) {
    float tight = 1 - 0.65f * C.aim; /* celowanie przez przyrządy skupia strzały */
    float sy = ((rand() % 2001) / 1000.0f - 1.0f) * d->spread * tight;
    float sp = ((rand() % 2001) / 1000.0f - 1.0f) * d->spread * 0.6f * tight;
    pocisk_player(w, W.yaw + sy, W.pitch + sp, d->dmg);
  }
}

/* napełnia pusty magazynek od razu (nowa broń, zakup amunicji) */
void combat_top_up(int w) {
  if (w <= WPN_FISTS || w >= WPN_COUNT || H.clip[w] > 0) return;
  int take = WD[w].clip < H.ammo[w] ? WD[w].clip : H.ammo[w];
  H.clip[w] += take; H.ammo[w] -= take;
}

/* naboje w locie i okruchy: lecą zawsze, także gdy gracz siedzi w aucie albo trwa rozmowa */
void combat_fx(void) {
  pociski_update();
  for (int i = 0; i < NSPARK; i++) {
    Spark *p = &sparks[i];
    if (p->t <= 0) continue;
    p->t--;
    p->x += p->vx; p->y += p->vy; p->z += p->vz;
    if (p->kind == 0 || p->kind >= 3) { p->vy -= 0.0018f; if (p->y < 0.01f) { p->y = 0.01f; p->vx = p->vz = p->vy = 0; } }
    if (p->kind == 1) p->vy -= 0.002f;
  }
}
void combat_update(void) {
  if (car_player() >= 0) return;
  if (C.cool > 0) C.cool--;
  if (C.since < 9999) C.since++;
  casings_update();
  if (C.kick > 0) C.kick--;
  if (C.flashT > 0) C.flashT--;
  if (C.hitMark > 0) C.hitMark--;
  if (C.punchT > 0) C.punchT--;
  if (C.swapT > 0) C.swapT--;
  if (C.comboT > 0) C.comboT--;
  if (C.blockT > 0) C.blockT--;
  if (C.fistsT > 0) C.fistsT--;
  { /* prawy przycisk: z pustymi rękami garda, z bronią celowanie */
    int rmb = in.held[BTN_AIM] && C.swapT <= 0, fists = H.weapon == WPN_FISTS;
    if (fists && rmb) { C.guardT++; C.fistsT = 150; } else C.guardT = 0;
    if (!fists) C.fistsT = 0;
    C.guard += ((fists && rmb ? 1.0f : 0.0f) - C.guard) * 0.30f;
    C.aim += ((!fists && rmb && C.reloadT <= 0 ? 1.0f : 0.0f) - C.aim) * 0.20f;
    C.raise += ((C.fistsT > 0 ? 1.0f : 0.0f) - C.raise) * (C.fistsT > 0 ? 0.34f : 0.12f);
  }
  if (C.hitIn > 0 && --C.hitIn == 0 && H.weapon == WPN_FISTS) {
    int hook = C.combo % 3 == 0;
    float t = player_shot(0, 0, WD[WPN_FISTS].dmg * (hook ? 19 : 10) / 10, WD[WPN_FISTS].range);
    if (t < WD[WPN_FISTS].range) { sfx_play(SFX_PUNCH); C.kick = hook ? 10 : 6; }
  }
  { /* w spokojnym mieście broń wędruje pod marynarkę; wyciąga ją celowanie, strzał albo zmiana broni */
    int ruch = in.held[BTN_AIM] || in.pressed[BTN_FIRE] || in.pressed[BTN_W1] || in.pressed[BTN_W2] || in.pressed[BTN_W3] || in.pressed[BTN_W4] || in.pressed[BTN_WNEXT] || in.pressed[BTN_WPREV] || in.pressed[BTN_RELOAD] || C.reloadT > 0;
    if (!Mi || H.weapon == WPN_FISTS || world_enemies_alive() || C.since < 60) { C.calm = 360; if (H.weapon == WPN_FISTS || !Mi) C.hol = 0; } else if (ruch) C.calm = 360; else if (C.calm > 0) C.calm--;
    int byla = C.hol > 0.5f; C.hol = CLAMP(C.hol + (C.calm ? -0.11f : 0.045f), 0, 1); if (byla && H.weapon != WPN_FISTS) { in.pressed[BTN_FIRE] = 0; if (WD[H.weapon].autof) in.held[BTN_FIRE] = 0; if (C.calm == 360 && C.hol > 0.8f) sfx_play(SFX_RELOAD); }
  }
  /* zmiana broni */
  int want = -1;
  if (in.pressed[BTN_W1]) want = WPN_FISTS;
  if (in.pressed[BTN_W2]) want = WPN_PISTOL;
  if (in.pressed[BTN_W3]) want = WPN_SHOTGUN;
  if (in.pressed[BTN_W4]) want = WPN_TOMMY;
  if (in.pressed[BTN_WNEXT] || in.pressed[BTN_WPREV])
    for (int k = 1, s = in.pressed[BTN_WPREV] ? WPN_COUNT - 1 : 1; k <= WPN_COUNT; k++) { int w = (H.weapon + k * s) % WPN_COUNT; if (H.hasWpn[w]) { want = w; break; } }
  if (want >= 0 && H.hasWpn[want] && want != H.weapon) { C.reloadT = 0; H.weapon = want; C.swapT = 12; C.cool = 12; C.since = 9999; sfx_play(SFX_RELOAD); }
  if (C.reloadT > 0) { reload_step(); return; }
  if (in.pressed[BTN_RELOAD] && H.weapon != WPN_FISTS && H.clip[H.weapon] < WD[H.weapon].clip && H.ammo[H.weapon] > 0) { reload_start(); return; }
  if (H.weapon != WPN_FISTS && H.clip[H.weapon] <= 0 && H.ammo[H.weapon] > 0 && C.cool <= 0) { reload_start(); return; }
  int trig = WD[H.weapon].autof ? in.held[BTN_FIRE] : in.pressed[BTN_FIRE];
  if (trig && C.cool <= 0 && C.swapT <= 0) fire();
  /* celownik nad wrogiem */
  float dx = sinf(W.yaw) * cosf(W.pitch) * g_spaceK, dy = sinf(W.pitch), dz = cosf(W.yaw) * cosf(W.pitch) * g_spaceK;
  { float oy = W.gy + 0.78f; if (W.time % 3 == 0) C.aimEnemy = ray_ent(W.px, oy, W.pz, dx, dy, dz, bullet_block_t(W.px, oy, W.pz, dx, dy, dz, 30), 1, NULL, NULL) != NULL; }
}

/* ---------------------------------------------------------------- AI */
static int nav_solid(void *ctx, int x, int z) {
  const MapDef *m = (const MapDef *)ctx;
  return x < 0 || z < 0 || x >= m->w || z >= m->h || tile_solid(TL(m, x, z));
}
static int bfs_next(int sx, int sz, int gx, int gz, int *nx, int *nz) { return kxn_grid_step(nav_solid, &S.maps[W.map], sx, sz, gx, gz, nx, nz); }

static Ent *nearest_foe(Ent *self, int wantHostile, float *dist) {
  Ent *best = NULL;
  float bd = 1e9f;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (e == self || !e->vis || e->dead || e->spawnT > 0) continue;
    if (wantHostile ? !e->hostile : !e->ally) continue;
    float dx = e->x - self->x, dz = e->z - self->z;
    float d = sqrtf(dx * dx + dz * dz);
    if (d < bd && world_los(self->x, self->z, e->x, e->z)) { bd = d; best = e; }
  }
  if (dist) *dist = bd;
  return best;
}

static float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
/* obrót ma swoją prędkość: człowiek nie przestawia się w jednej klatce o pół koła */
static float face(Ent *e, float tx, float tz) { float d = wrap_pi(atan2f(tx - e->x, tz - e->z) - e->ang); e->ang = wrap_pi(e->ang + CLAMP(d * 0.30f, -0.14f, 0.14f)); return fabsf(d); }

void combat_move(Ent *e, float tx, float tz, float speed);
static void move_towards(Ent *e, float tx, float tz, float speed) {
  speed *= g_spaceK;
  float dx = tx - e->x, dz = tz - e->z;
  float d = sqrtf(dx * dx + dz * dz);
  if (d < 0.05f) { e->moving = 0; return; }
  int ex = (int)floorf(e->x), ez = (int)floorf(e->z);
  if (!world_los(e->x, e->z, tx, tz)) {
    if (--e->walkT <= 0 || (e->tx == 0 && e->tz == 0)) {
      int nx, nz;
      if (bfs_next(ex, ez, (int)floorf(tx), (int)floorf(tz), &nx, &nz)) { e->tx = nx + 0.5f; e->tz = nz + 0.5f; }
      e->walkT = 20;
    }
    dx = e->tx - e->x; dz = e->tz - e->z;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 0.05f) { e->walkT = 0; return; }
  }
  float turn = face(e, e->x + dx, e->z + dz); if (turn > 0.9f) speed *= CLAMP(1.45f - turn * 0.5f, 0.25f, 1); /* ostry zwrot: najpierw hamuje */
  float ox = e->x, oz = e->z;
  move_circle(&e->x, &e->z, dx / d * speed, dz / d * speed, 0.2f, e);
  e->moving = fabsf(ox - e->x) + fabsf(oz - e->z) > 0.0005f;
  if (!e->moving) e->walkT = 0;
}

void combat_move(Ent *e, float tx, float tz, float speed) { move_towards(e, tx, tz, speed); }
/* jak szybko strażnik nabiera podejrzeń: z daleka kilka sekund, z bliska ułamek; bieg rzuca się w oczy */
int combat_sight(float dist, int run) {
  if (dist < 2.2f) return 5;
  if (dist < 4.5f) return run ? 3 : 2;
  if (dist < 7.0f) return run ? 2 : 1;
  return run || W.time % 3 == 0;
}
void combat_ent_update(Ent *e) {
  if (e->dead) { if (e->deadT > 0) e->deadT--; human_dropped(&e->an, &e->x, NULL, &e->z, NULL, NULL); return; }
  if (e->spawnT > 0) { /* za drzwiami: za chwilę wejdzie (trzask drzwi) */
    if (--e->spawnT == 0) { float pd = sqrtf((W.px - e->x) * (W.px - e->x) + (W.pz - e->z) * (W.pz - e->z)); sfx_play_at(SFX_DOOR, pd); }
    return;
  }
  if (e->state == 3) { /* wbiega na pozycję; strzela dopiero, gdy dobiegnie lub zobaczy gracza z bliska */
    EnemyDef *dd = e->enemyDef >= 0 ? &S.enemies[e->enemyDef] : NULL;
    float sp = (dd && dd->speed > 0 ? dd->speed : 10) / 600.0f * 1.7f;
    float gx = e->goalX - e->x, gz = e->goalZ - e->z;
    float pdx = W.px - e->x, pdz = W.pz - e->z;
    if (gx * gx + gz * gz < 0.35f * 0.35f || (pdx * pdx + pdz * pdz < 5.0f * 5.0f && world_los(e->x, e->z, W.px, W.pz))) {
      e->state = 1; e->stateT = 10 + rand() % 15;
    } else { move_towards(e, e->goalX, e->goalZ, sp); return; }
  }
  if (e->hitT > 0) e->hitT--;
  if (e->shootT > 0) e->shootT--;
  if (e->cool > 0) e->cool--;
  if (scena_frozen() && !e->cop) { e->moving = 0; e->shootT = 0; if (e->cool < 25) e->cool = 25; return; } /* scena: nikt nie strzela, dopóki gracz nie odzyska sterowania */
  if (e->cop && law_ent_update(e)) return;
  if (e->enemyDef < 0) return;
  EnemyDef *d = &S.enemies[e->enemyDef];
  float speed = (d->speed > 0 ? d->speed : 10) / 600.0f;
  int wpn = d->weapon;

  /* cel: wróg sojusznika albo gracz/sojusznik dla wroga */
  float tx, tz, dist;
  Ent *target = NULL;
  if (e->ally) {
    if (wyrok_hold_allies()) { e->moving = 0; return; } /* czekają w zasadzce */
    target = nearest_foe(e, 1, &dist);
    if (!target) { /* idź za graczem */
      float dx = W.px - e->x, dz = W.pz - e->z;
      float dp = sqrtf(dx * dx + dz * dz);
      if (dp > 2.0f) move_towards(e, W.px, W.pz, speed * 1.3f); else e->moving = 0;
      e->state = 0;
      return;
    }
    tx = target->x; tz = target->z;
  } else {
    tx = W.px; tz = W.pz;
    float dx = tx - e->x, dz = tz - e->z;
    dist = sqrtf(dx * dx + dz * dz);
    float da;
    Ent *ally = nearest_foe(e, 0, &da);
    if (cars_is_captive() && !ally) { e->moving = 0; return; }
    if (ally && (cars_is_captive() || da < dist * 0.7f)) { target = ally; tx = ally->x; tz = ally->z; dist = da; }
  }
  int los = world_los(e->x, e->z, tx, tz);

  if (e->state == 0) {
    if (!e->ally) {
      float fx = sinf(e->ang), fz = cosf(e->ang);
      float dot = dist > 0.01f ? ((tx - e->x) * fx + (tz - e->z) * fz) / dist : 1;
      int loud = dist < 4.5f && in.held[BTN_RUN] && (in.held[BTN_UP] || in.held[BTN_SL] || in.held[BTN_SR]);
      int low = W.crouch > 0.6f;
      int sees = low ? dist < 7.5f && dot > 0.45f && world_los_low(e->x, e->z, tx, tz) : (dist < 11 && dot > 0.45f) || dist < 1.1f || loud;
      int gain = los && (sees || dist < 0.6f) ? combat_sight(dist, in.held[BTN_RUN] && !low) : 0;
      if (low && dist > 2.2f && (W.time & 1)) gain = 0;
      if (gain) e->stateT += gain; /* oko na HUD misji: 60 = zauważył */
      else if (e->stateT > 0) e->stateT--;
      if (e->stateT >= 60 || e->hp < e->maxhp) { e->state = 1; e->stateT = 14 + rand() % 14; }
      else if (e->stateT > 30) { /* coś mignęło: staje i powoli odwraca się w tę stronę */
        float want = atan2f(tx - e->x, tz - e->z), da = want - e->ang;
        while (da > PI_F) da -= 2 * PI_F;
        while (da < -PI_F) da += 2 * PI_F;
        e->ang += CLAMP(da, -0.018f, 0.018f); e->moving = 0;
      }
      else if (e->patrol) { /* trasa: dojdź, postój, rozejrzyj się, wróć */
        float gx = e->patrol == 1 ? e->patX : e->homeX, gz = e->patrol == 1 ? e->patZ : e->homeZ;
        if (e->patT > 0) { e->moving = 0; e->ang += sinf(e->patT * 0.05f) * 0.012f; if (--e->patT == 0) e->patrol = 3 - e->patrol; }
        else if ((gx - e->x) * (gx - e->x) + (gz - e->z) * (gz - e->z) < 0.1f) e->patT = 130;
        else move_towards(e, gx, gz, 0.013f);
      }
      else if (e->d->wander) move_towards(e, e->homeX + sinf(W.time * 0.01f + e->d->x) * 1.5f, e->homeZ + cosf(W.time * 0.013f + e->d->y) * 1.5f, speed * 0.4f);
    } else e->state = 2;
    return;
  }
  if (e->state == 1) {
    face(e, tx, tz);
    e->moving = 0;
    if (--e->stateT <= 0) e->state = 2;
    return;
  }
  /* walka */
  float range = EN_RANGE[wpn] * (wpn == WPN_FISTS ? g_spaceK : 1);
  if (!los || dist > range * 0.85f) { move_towards(e, tx, tz, speed); return; }
  if (wpn == WPN_FISTS && dist > 0.75f * g_spaceK) { move_towards(e, tx, tz, speed * 1.2f); return; }
  face(e, tx, tz);
  e->moving = 0;
  if ((W.time + e->d->x * 7) % 90 < 20 && wpn != WPN_FISTS) { /* krok w bok */
    float sx = cosf(e->ang), sz = -sinf(e->ang);
    float s = ((e->d->y + W.time / 90) % 2) ? 1.0f : -1.0f;
    move_circle(&e->x, &e->z, sx * speed * g_spaceK * 0.6f * s, sz * speed * g_spaceK * 0.6f * s, 0.2f, e);
    e->moving = 2;
  }
  if (wpn != WPN_FISTS && dist < 1.7f * g_spaceK) { /* za blisko: cofa się, dalej celując */
    move_circle(&e->x, &e->z, -sinf(e->ang) * speed * g_spaceK * 0.55f, -cosf(e->ang) * speed * g_spaceK * 0.55f, 0.2f, e);
    e->moving = 2;
  }
  if (e->cool > 0) return;
  e->cool = EN_DELAY[wpn] + rand() % 25;
  e->shootT = 6;
  if (wpn == WPN_FISTS) { static const char *const P[3] = {"punch_a", "punch_b", "punch_c"}; human_gesture(&e->an, human_clip(P[rand() % 3]), 0); }
  float pd = sqrtf((W.px - e->x) * (W.px - e->x) + (W.pz - e->z) * (W.pz - e->z)), chance = d->acc / 100.0f * (1.0f - dist / (range * 1.6f)); int dmg = d->dmg * (85 + rand() % 31) / 100;
  if (!e->ally && in.held[BTN_RUN] && (in.held[BTN_UP] || in.held[BTN_SL] || in.held[BTN_SR])) chance *= 0.65f;
  if (wpn == WPN_FISTS) {
    sfx_play_at(SFX_PUNCH, pd); if ((rand() % 1000) / 1000.0f >= chance) return;
    if (target) { float dx = target->x - e->x, dz = target->z - e->z, l = sqrtf(dx * dx + dz * dz) + 1e-4f; set_hit(v3(target->x, world_ground_at(target->x, W.gy, target->z) + 0.62f, target->z), dx / l, 0.05f, dz / l, HIT_PUSH[wpn]); damage_ent(target, dmg, 0); }
    else melee_hit_player(e, dmg);
    return;
  }
  /* broń palna: nabój wylatuje z lufy na wysokości ramienia */
  float gy = world_ground_at(e->x, W.gy, e->z), fx = sinf(e->ang), fz = cosf(e->ang), r = 0.10f, ck = 1; V3 tv = v3(0, 0, 0), to, muz = v3(e->x + (fx * 0.34f - fz * 0.07f) * g_spaceK, gy + 0.66f, e->z + (fz * 0.34f + fx * 0.07f) * g_spaceK);
  if (world_solid_at(muz.x, muz.z)) { muz.x = e->x; muz.z = e->z; }
  if (target) to = v3(target->x, world_ground_at(target->x, W.gy, target->z) + 0.54f, target->z); else to = pocisk_hero(&r, &tv, &ck);
  if (pocisk_friend(e, muz, to)) { e->cool = 12 + rand() % 14; e->shootT = 0; float s = rand() & 1 ? 1 : -1; move_circle(&e->x, &e->z, cosf(e->ang) * s * 0.05f * g_spaceK, -sinf(e->ang) * s * 0.05f * g_spaceK, 0.2f, e); return; } /* swój w linii strzału */
  if (wpn == WPN_SHOTGUN && dist < 4) chance += 0.2f;
  sfx_play_at(wpn == WPN_TOMMY ? SFX_TOMMY : wpn == WPN_SHOTGUN ? SFX_SHOTGUN : SFX_PISTOL, pd);
  for (int b = 0; b < (wpn == WPN_TOMMY ? 3 : 1); b++) pocisk_npc(muz, to, r, tv, chance * ck, wpn, dmg, e->ally ? 2 : 1, (int)(e - W.ents), b * 6);
}

/* ---------------------------------------------------------------- rysowanie (GPU) */
static GMesh blob;
static void ensure_blob(void) {
  if (blob.vao) return;
  MB b;
  mb_init(&b);
  mb_paint(0xFFFFFFFF, L_WHITE);
  mb_sphere(&b, v3(0, 0, 0), 1, 1, 1, 6);
  blob = gm_upload(&b);
  mb_free(&b);
}

/* światła: błysk lufy gracza i wrogów */
void combat_lights(void) {
  if (C.flashT > 0 && H.weapon != WPN_FISTS) {
    M4 cw = r_cam_to_world();
    V3 p = m4_point(cw, v3(0.1f, -0.05f, -0.6f));
    r_light(p.x, p.y, p.z, 4.5f, 3.2f, 1.6f, 5.0f);
  }
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->dead || e->shootT < 4) continue;
    if (e->enemyDef >= 0 && S.enemies[e->enemyDef].weapon == WPN_FISTS) continue;
    r_light(e->x + sinf(e->ang) * 0.4f, world_ground(e->x, e->z) + 0.6f, e->z + cosf(e->ang) * 0.4f, 4.0f, 2.8f, 1.4f, 4.0f);
  }
}

void combat_draw_world(void) {
  casings_draw(); pociski_draw();
  ensure_blob();
  for (int i = 0; i < NSPARK; i++) {
    Spark *p = &sparks[i];
    if (p->t <= 0) continue;
    float k = (float)p->t / p->life;
    if (p->kind == 1) { V3 q = v3(p->x, p->y + W.gy, p->z); pocisk_streak(v3sub(q, v3mul(v3(p->vx, p->vy, p->vz), 1.5f)), q, 0.0011f + 0.0014f * k); if (i & 1) r_glow(q.x, q.y, q.z, 0.012f, 2.2f * k, 1.3f * k, 0.4f * k); continue; }
    if (p->kind >= 3) { /* odłamek: płaski okruch, koziołkuje w locie */
      float s = p->kind == 3 ? 0.0075f : 0.0060f + (i % 5) * 0.0011f, r = (p->life - p->t) * 0.31f + i; M4 q = m4_mul(m4_translate(p->x, p->y + W.gy, p->z), m4_mul(m4_mul(m4_roty(r), m4_rotx(r * 1.7f)), m4_scale(s, s * 0.35f, s * 0.8f))); r_draw(&blob, &q, p->c); continue;
    }
    float sz = p->kind == 0 ? 0.012f + (1 - k) * 0.01f : 0.03f + (1 - k) * 0.1f;
    if (p->kind == 2 && k < 0.05f) continue;
    M4 m = m4_mul(m4_translate(p->x, p->y + W.gy, p->z), m4_scale(sz, p->kind == 0 && p->y < 0.02f ? sz * 0.15f : sz, sz));
    r_draw(&blob, &m, p->c);
  }
  /* błysk lufy wrogów */
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->dead || e->shootT < 3) continue;
    if (e->enemyDef >= 0 && S.enemies[e->enemyDef].weapon == WPN_FISTS) continue;
    float fx = sinf(e->ang), fz = cosf(e->ang);
    float rx = -cosf(e->ang), rz = sinf(e->ang);
    r_glow(e->x + fx * 0.42f + rx * 0.12f, world_ground(e->x, e->z) + 0.62f, e->z + fz * 0.42f + rz * 0.12f, 0.18f, 3.0f, 2.0f, 0.8f);
  }
}

void combat_draw_view(void) {
  if (g_mode != MODE_WORLD) return;
  float reload = 0, swap = 0;
  if (C.reloadT > 0) reload = C.reloadF + fmaxf(g_alpha, 0.01f);
  if (C.swapT > 0) swap = C.swapT / 12.0f;
  float low = fmaxf(fmaxf(station_lower(), fmaxf(przejscie_stow(), Mi ? C.hol : 0)), CLAMP(plyw_wade() * 2 - 0.9f, 0, 1)); if (low > 0.93f) return; swap = fmaxf(swap, low); /* w ręku pistolet dystrybutora */
  /* cios: krótki zamach, szybki wyprost, wolniejszy powrót */
  float pt = C.punchT > 0 ? (PUNCH_T - C.punchT + g_alpha) / PUNCH_T : 1, punch = pt < 0.12f ? -pt / 0.12f * 0.6f : pt < 0.36f ? (pt - 0.12f) / 0.24f : pt < 1 ? (1 - pt) / 0.64f : 0;
  if (punch > 0) punch = punch * punch * (3 - 2 * punch);
  WeaponView v = {.weapon = H.weapon, .flash = C.flashT > 0, .bob = W.bobT, .kick = C.kick / 14.0f, .reload = reload, .rounds = C.reloadN, .empty = C.reloadE, .swap = swap, .since = C.since + g_alpha, .clip = H.clip[H.weapon], .raise = C.raise * (1 - low), .guard = C.guard,
                  .block = C.blockT / 12.0f, .punch = punch, .hand = C.hand, .hook = C.combo % 3 == 0 && C.combo > 0, .aim = C.aim, .up = patrol_hands()};
  if (patrol_holds()) v.swap = fmaxf(v.swap, patrol_hands() > 0 ? 0 : 1);
  r_viewmodel_begin(52);
  weapon_draw_fpp(&v);
  r_viewmodel_end();
}

/* ---------------------------------------------------------------- HUD */
/* kolory kafli miasta na minimapie i na planie miasta */
void combat_hud_state(CombatHud *o) {
  o->aim = C.aim; o->kick = (float)(C.kick > 0 ? C.kick : 0); o->hitMark = C.hitMark; o->aimEnemy = C.aimEnemy;
  o->reload = C.reloadT > 0 ? 1 - (float)C.reloadT / C.reloadTot : 0;
  if (C.reloadT > 0 && o->reload < 0.01f) o->reload = 0.01f;
}
