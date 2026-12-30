/* Ranni. Kto dostał w głowę, nie żyje. Kto dostał w ciało, pada bezwładnie i albo gaśnie, albo zostaje ranny: trzyma się za ranę, jęczy,
 * czołga się, siada. Można się nad nim pochylić (E), wypytać go, opatrzyć albo zostawić. Bez pomocy po minucie z hakiem traci przytomność.
 * Mówi zawsze ten, kto naprawdę tam leży: misje biorą rannego poleceniem `ranny MÓWCA ETYKIETA` (etykieta = nikt nie przeżył). */
#include "engine.h"
#include "kx_prof.h"
#include "ruch.h"

enum { RS_NONE, RS_FALL, RS_HURT, RS_RISE, RS_DEAD };
enum { PZ_PLECY, PZ_LOKIEC, PZ_BOK, PZ_PELZNIE, PZ_NOGA, PZ_SCIANA, PZ_RAMIE, PZ_SZCZEKA, PZ_N };
static const char *const PZN[PZ_N] = {"ranny_plecy", "ranny_lokiec", "ranny_bok", "ranny_pelznie", "ranny_noga", "ranny_sciana", "ranny_ramie", "ranny_szczeka"};
typedef struct {
  int st, type, part, pose, clip, told, band, stun, body, hold, free; /* body: trafiony w ciało (może jeszcze dychać); hold: nie gaśnie, bo misja na niego czeka */
  HumanAnim *an; float *x, *z, *ang; Ent *e; int ped;
  float t, life, moan, fade, crawl; unsigned seed, age;
} Ranny;
#define NR 28
#define MAX_ZYWYCH 4
static Ranny R[NR];
static unsigned age_;
int g_ranny_pewny;                  /* próby: trafiony w ciało zawsze przeżywa */
static int luck, last[24], nlast;   /* luck: im dłużej nikt nie przeżył, tym większa szansa */
static Ranny *talk;                 /* z kim teraz rozmawia bohater */
static float opatrT;                /* trwa opatrywanie */
static int item_count(const char *id) { int i = item_find(id); return i >= 0 ? H.inv[i] : 0; }
static int item_take(const char *id) { int i = item_find(id); if (i < 0 || H.inv[i] <= 0) return 0; H.inv[i]--; return 1; }
static int human_female(int type) { int g = human_group(type); return g == HG_LADY || g == HG_OLDLADY; }
static float rf(void) { return rand() / (float)RAND_MAX; }
static float dist(const Ranny *r) { return hypotf(*r->x - W.px, *r->z - W.pz); }

void ranni_reset(void) { memset(R, 0, sizeof R); talk = NULL; opatrT = 0; }
static Ranny *of(const HumanAnim *an) { for (int i = 0; i < NR; i++) if (R[i].st && R[i].an == an) return &R[i]; return NULL; }
void ranni_forget(const HumanAnim *an) { Ranny *r = of(an); if (r) { if (talk == r) talk = NULL; r->st = RS_NONE; } }
int ranny_zyje(const HumanAnim *an) { const Ranny *r = of(an); return r && (r->st == RS_FALL || r->st == RS_HURT || r->st == RS_RISE); }
static int alive(void) { int n = 0; for (int i = 0; i < NR; i++) n += R[i].st == RS_FALL || R[i].st == RS_HURT; return n; }

/* padł: czy to koniec? part: HC_*, w: broń (pięść tylko ogłusza); 1 = żyje */
int ranni_fall(HumanAnim *an, int type, float *x, float *z, float *ang, Ent *e, int ped, int part, int w) {
  Ranny *r = of(an);
  if (!r) { for (int i = 0; i < NR; i++) if (!R[i].st) { r = &R[i]; break; } }
  if (!r) for (int i = 0; i < NR; i++) if (R[i].st == RS_DEAD && (!r || R[i].age < r->age)) r = &R[i];
  if (!r) return 0;
  int stun = w == WPN_FISTS, ch = part == HC_HEAD && !stun ? 0 : stun ? 100 : part == HC_BODY ? (w == WPN_SHOTGUN ? 22 : 42) + luck : 88;
  if (alive() >= MAX_ZYWYCH) ch = 0;
  if (g_ranny_pewny && part != HC_HEAD) ch = 100;
  int ok = rand() % 100 < ch;
  if (part != HC_HEAD && !stun) luck = ok ? 0 : luck + 20;
  memset(r, 0, sizeof *r);
  r->st = ok ? RS_FALL : RS_DEAD; r->an = an; r->type = type; r->x = x; r->z = z; r->ang = ang; r->e = e; r->ped = ped; r->part = part; r->stun = stun; r->body = part != HC_HEAD; r->clip = -1;
  r->seed = (unsigned)rand(); r->age = ++age_; r->life = 70 + rf() * 40; r->moan = 1.2f + rf() * 2;
  return ok;
}
static void wykrwawiony(Ranny *r) {
  float gy = world_ground_at(*r->x, W.gy, *r->z), a = *r->ang;
  human_drop(r->an, r->type, *r->x, gy, *r->z, a, v3(0, 0, 0), v3(*r->x, gy + 0.2f, *r->z), v3(sinf(a) * 0.05f, 0, cosf(a) * 0.05f));
  r->st = RS_DEAD; r->body = 0; if (talk == r) talk = NULL;
}
/* kula albo cios w leżącego */
void ranny_bullet(const HumanAnim *an, V3 at, V3 dir, int part) {
  Ranny *r = of(an); if (!r || r->st == RS_DEAD) return;
  if (part != HC_HEAD && r->part != HC_BODY && r->st == RS_HURT) { r->part = part; r->life = fminf(r->life, 25); r->moan = 0; return; } /* jeszcze oddycha */
  float gy = world_ground_at(*r->x, W.gy, *r->z);
  human_drop(r->an, r->type, *r->x, gy, *r->z, *r->ang, v3(0, 0, 0), at, v3mul(dir, 1.1f)); sfx_play_at(SFX_DIE, dist(r) + 2);
  r->st = RS_DEAD; r->body = part != HC_HEAD; if (talk == r) talk = NULL;
}
static int wall_behind(const Ranny *r) { /* mur za plecami: siada oparty */
  float a = *r->ang + PI_F, d = 0.36f * g_spaceK; return world_solid_at(*r->x + sinf(a) * d, *r->z + cosf(a) * d) && !world_solid_at(*r->x + sinf(a) * 0.12f, *r->z + cosf(a) * 0.12f);
}
static void pose_to(Ranny *r, int pose, float fade) {
  int c = human_clip(PZN[pose]); r->pose = pose;
  if (c >= 0) human_rest(r->an, r->type, c, r->x, r->z, r->ang);
  r->clip = c; r->fade = fade; r->t = 0;
}
static void settle(Ranny *r) {
  int up = 1; float y = 0; human_dropped(r->an, NULL, &y, NULL, &up, NULL);
  r->st = RS_HURT;
  if (r->stun) { pose_to(r, up || r->seed & 1 ? PZ_SZCZEKA : PZ_BOK, 1.5f); return; }
  int p = up ? (r->part == HC_LEG ? PZ_NOGA : r->part == HC_ARM && r->seed & 1 ? PZ_RAMIE : PZ_PLECY) : r->seed % 5 < 3 ? PZ_PELZNIE : PZ_BOK;
  pose_to(r, p, p == PZ_PLECY || p == PZ_BOK || p == PZ_PELZNIE ? 0.9f : 1.4f);
  if (p == PZ_PELZNIE) r->crawl = 2.5f + 4 * rf();
  if (p == PZ_NOGA && wall_behind(r)) pose_to(r, PZ_SCIANA, 1.4f);
}
/* to, co mówi do siebie, zanim ktoś podejdzie */
static const char *const JEKI[] = {
  "Mamo... ja już nigdy nie będę kłamał w pracy...", "Au! Au. Au, au, au.", "To był mój najlepszy garnitur...", "Halo? Czy ktoś może... halo?", "Mówiła Stella: idź na listonosza. Idź na listonosza, mówiła.",
  "Widzę światło... a nie, to latarnia.", "Nie patrzcie na mnie.", "Oddychaj, Eddie. Oddychaj. Ty jesteś Eddie.", "Szkoda, że nie wziąłem wolnego.", "Lekarza... byle nie doktora Finka...",
  "Dlaczego to zawsze boli po stronie, na której się śpi?", "Święty Antoni, znajdź mi tego, co strzelał.", "Kto teraz nakarmi kota?", "Ojcze nasz... i tak dalej..."};
static const char *const JEKI_P[] = {"Moja szczęka... Ruszam nią i coś w niej jeździ.", "Jeden, dwa... trzech nie ma. Trzech zębów nie ma!", "Kto zgasił światło?", "Co to był za tramwaj?", "Mama? Nie, ty jesteś za wysoki."};
static const char *const JEKI_K[] = {"Czy ktoś może wezwać lekarza?", "Moje rajstopy... jedwabne były...", "Proszę... niech ktoś pomoże...", "Powiedzcie mężowi, że zupa jest na kuchni."};
static void jek(Ranny *r) {
  float d = dist(r); r->moan = 6 + 7 * rf();
  if (d > 14 || script_blocking()) return;
  sfx_play_at(SFX_HURT, d + 5);
  if (d > 6.5f || world_enemies_alive() || r->told || rand() % 3 == 0) return;
  int fem = human_female(r->type); const char *const *L = fem ? JEKI_K : r->stun ? JEKI_P : JEKI; int n = fem ? 4 : r->stun ? 5 : 14;
  static int was = -1; int k = rand() % n; if (k == was) k = (k + 1) % n; was = k; people_say(fem ? "Ranna" : r->stun ? "Ogłuszony" : "Ranny", L[k]);
}
static void wstaje(Ranny *r) {
  int c = human_rise(r->an, r->type, r->x, r->z, r->ang); r->clip = c; r->fade = 0.9f; r->st = RS_RISE; r->t = 0; r->life = c >= 0 ? human_clip_dur(c) : 0.5f;
}
void ranni_tick(void) {
  float dt = 1 / 60.0f;
  if (talk && (!script_active() || (talk->free && !scena_on() && !script_blocking()))) { talk->hold = 0; talk = NULL; }
  if (opatrT > 0) opatrT -= dt;
  for (int i = 0; i < NR; i++) {
    Ranny *r = &R[i]; if (!r->st || r->st == RS_DEAD) continue;
    if (r->e && !r->e->vis) { r->st = RS_NONE; continue; }
    r->t += dt;
    if (r->st == RS_FALL) {
      int k = human_dropped(r->an, NULL, NULL, NULL, NULL, NULL);
      if (r->t > 1.6f && (k == 0 || k == 2 || r->t > 3.8f)) settle(r);
      continue;
    }
    if (r->st == RS_RISE) {
      if (r->t < r->life - 0.1f) continue;
      r->st = RS_NONE; if (r->ped >= 0) { people_healed(r->ped); continue; }
      Ent *e = r->e; e->dead = 0; e->hostile = e->ally = 0; e->enemyDef = -1; e->state = 0; e->hp = 10; scena_limp(e, r->stun ? 0 : r->part == HC_BODY ? 1 : 2); scena_leave(e);
      continue;
    }
    int sc = talk == r || scena_on();
    if (!sc && !r->hold && !r->band && !r->stun) { r->life -= dt; if (r->life <= 0) { wykrwawiony(r); continue; } }
    if ((r->moan -= dt) <= 0) jek(r);
    if (r->crawl > 0 && r->pose == PZ_PELZNIE && r->t > 1 && !sc) { /* ciągnie się na łokciach, przyciąga raz jedną, raz drugą ręką */
      float ph = fmodf(r->an->a.t, 1.7f) / 1.7f, v = ph > 0.2f && ph < 0.72f ? 0.17f : 0.01f, ox = *r->x, oz = *r->z; r->crawl -= dt;
      float hx = sinf(*r->ang), hz = cosf(*r->ang); if (!world_solid_at(ox + hx * 0.52f * g_spaceK, oz + hz * 0.52f * g_spaceK)) { *r->x += hx * v * dt * g_spaceK; *r->z += hz * v * dt * g_spaceK; } else r->crawl = 0;
      if (r->crawl <= 0) pose_to(r, PZ_BOK, 1.2f);
    }
    if (!sc && ((r->band && r->t > 7) || (r->stun && r->t > 24 + r->seed % 12))) wstaje(r);
  }
}
/* wygląd: 1 = ranny, poza wpisana */
int ranny_pose(const HumanAnim *an, HumanPose *p) {
  const Ranny *r = of(an); if (!r || (r->st != RS_HURT && r->st != RS_RISE) || r->clip < 0) return 0;
  p->anim = AN_CLIP; p->clip = r->clip; p->fade = r->fade; p->weapon = 0; p->hitT = 0; p->prop = PR_NONE; p->lie = 0;
  if (r->st == RS_HURT && !ranny_lezy(an) && dist(r) < 3 * g_spaceK) { V3 h; if (human_head_at(r->an, r->type, *r->x, *r->z, *r->ang, &h)) { p->look = 1; p->lx = W.px; p->lz = W.pz; p->ly = W.gy + (talk == r ? 0.6f : 0.8f) - h.y; } }
  if (r->st == RS_RISE) p->clipT = fmaxf(r->t, 0.001f);
  if (r->st == RS_HURT) { p->mood = r->stun ? KXF_ASLEEP : KXF_PAIN; p->moodK = r->stun ? 1 : r->band ? 0.45f : 0.75f + 0.25f * sinf(r->t * 1.3f); }
  return 1;
}
int ranny_eye(const Ent *e, V3 *o) { const Ranny *r = of(&e->an); return r && r->st == RS_HURT ? human_head_at(r->an, r->type, *r->x, *r->z, *r->ang, o) : 0; }

int ranny_lezy(const HumanAnim *an) { const Ranny *r = of(an); return !r || r->pose == PZ_PLECY || r->pose == PZ_BOK || r->pose == PZ_PELZNIE; }
/* ---------------------------------------------------------------- przy rannym */
static Ranny *near_(void) {
  Ranny *b = NULL; float bd = 1.6f * g_spaceK, fx = sinf(W.yaw), fz = cosf(W.yaw);
  for (int i = 0; i < NR; i++) {
    Ranny *r = &R[i]; if (r->st != RS_HURT || r->t < 0.5f || r->told) continue;
    float dx = *r->x - W.px, dz = *r->z - W.pz, d = sqrtf(dx * dx + dz * dz); if (d > bd || fabsf(world_ground_at(*r->x, W.gy, *r->z) - W.gy) > 0.5f) continue;
    if (d > 0.35f && (dx * fx + dz * fz) / d < 0.55f) continue;
    b = r; bd = d;
  }
  return b;
}
static int can(void) { return car_player() < 0 && !world_enemies_alive() && !W.seated && !scena_on() && !script_blocking() && !opatrT; }
const char *ranny_prompt(void) {
  if (!can()) return NULL;
  Ranny *r = near_(); if (!r) return NULL;
  if (r->ped >= 0) return r->band ? NULL : item_count("bandaz") > 0 ? "Opatrz rannego" : "Potrzebujesz bandaża";
  return r->stun ? "Pogadaj z ogłuszonym" : "Pochyl się nad rannym";
}
static void bandage(Ranny *r) { r->band = 1; r->t = 0; r->life = 999; sfx_play(SFX_HEAL); }
int ranny_use(void) {
  if (!can()) return 0;
  Ranny *r = near_(); if (!r) return 0;
  if (r->ped >= 0) { /* przechodzień: opatrunek bez długich rozmów */
    if (r->band) return 0;
    if (!item_take("bandaz")) { people_say("Vincenzo", "Trzymaj się. Ktoś zaraz wezwie karetkę."); return 1; }
    bandage(r); people_say(human_female(r->type) ? "Ranna" : "Ranny", human_female(r->type) ? "Dziękuję... Myślałam, że pan mnie zostawi." : "Dzięki... W tym mieście nikt się nie zatrzymuje, wiesz?"); r->told = 1; opatrT = 1.2f; return 1;
  }
  /* który scenariusz: policjant, ogłuszony, człowiek konkretnej bandy albo kolejny z listy */
  char n[48]; int s = -1;
  if (r->e->cop) s = script_find("ranny_glina");
  else if (r->e->ally) s = script_find("ranny_swoj");
  if (s < 0) {
    int cand[24], nc = 0, all[24], na = 0;
    for (int k = 1; k < 24; k++) { snprintf(n, sizeof n, r->stun ? "ranny_piesc_%d" : "ranny_%d", k); int q = script_find(n); if (q < 0) break; all[na++] = q; int u = 0; for (int j = 0; j < nlast && j < 5; j++) u |= last[(nlast - 1 - j) % 24] == q; if (!u) cand[nc++] = q; }
    if (nc) s = cand[rand() % nc]; else if (na) s = all[rand() % na];
  }
  if (s < 0) return 0;
  last[nlast++ % 24] = s; if (nlast > 2000) nlast = 24;
  ranny_talk(r->e); script_start(s, r->e); r->told = 1;
  return 1;
}
/* zaczyna się rozmowa: podnosi się na łokciu, bohater klęka obok */
void ranny_talk(Ent *e) {
  Ranny *r = of(&e->an); if (!r || r->st != RS_HURT) return;
  talk = r; r->moan = 9;
  if (r->pose == PZ_PLECY) pose_to(r, PZ_LOKIEC, 1.1f); else if (r->pose == PZ_PELZNIE) pose_to(r, PZ_BOK, 1.1f);
  if (!g_autoplay) scena_act("hero", "pochyla", 0, 0);
}
int ranny_pada(void) { return talk && talk->st == RS_FALL; }
Ent *ranny_talk_ent(void) { return talk ? talk->e : NULL; }

/* ---------------------------------------------------------------- skrypty */
/* mówca z misji wśród rannych: żywy ranny tego wyglądu, dowolny żywy ranny, a w ostateczności trafiony w ciało, który jeszcze dycha */
Ent *ranny_pick(int type) {
  Ranny *b = NULL; float bs = 1e9f;
  for (int i = 0; i < NR; i++) {
    Ranny *r = &R[i]; if (!r->st || !r->e || r->e->ally || r->e->cop || !r->body || r->st == RS_RISE) continue;
    float s = dist(r) + (r->st == RS_DEAD ? 1000 : 0) + (type >= 0 && r->type != type ? 300 : 0); if (dist(r) > 45 * g_spaceK) continue;
    if (s < bs) { bs = s; b = r; }
  }
  if (!b) return NULL;
  if (b->st == RS_DEAD) { b->st = RS_FALL; b->t = 1.5f; } /* wyglądał na zabitego; jęknął */
  b->hold = 1; b->life = 999; b->moan = 1; b->told = 1; talk = b;
  return b->e;
}
void ranny_script(const char *what) {
  Ranny *r = talk; if (!r) return;
  if (!strcmp(what, "opatrz")) { if (!g_autoplay) scena_act("hero", "opatruje", 0, 0); bandage(r); }
  else if (!strcmp(what, "ucieka")) { r->band = r->free = 1; r->t = 99; }       /* może iść: wstaje zaraz po rozmowie */
  else if (!strcmp(what, "gasnie")) { r->hold = 0; wykrwawiony(r); }  /* nie dożył końca zdania */
  else if (!strcmp(what, "siada")) pose_to(r, wall_behind(r) ? PZ_SCIANA : PZ_NOGA, 1.6f);
  else if (!strcmp(what, "zostaw")) { r->free = 1; r->hold = 0; r->life = fminf(r->life, 60); }
}
/* pomoc do testów */
int ranni_licz(int st) { int n = 0; for (int i = 0; i < NR; i++) n += st ? R[i].st == st : R[i].st == RS_FALL || R[i].st == RS_HURT; return n; }
void ranni_debug(void) {
  static const char *const SN[] = {"", "pada", "ranny", "wstaje", "martwy"};
  for (int i = 0; i < NR; i++) { Ranny *r = &R[i]; if (r->st) printf("[ranny] %d %s %s czesc %d poza %s t %.1f klip %d faza %.2f przenika %.2f lalka %d zycie %.0f poz %.2f,%.2f d %.1f\n", i, SN[r->st], human_name(r->type), r->part, r->st == RS_HURT ? PZN[r->pose] : "-", r->t, r->clip, r->an->a.t, r->an->a.fade, r->an->rag, r->life, *r->x, *r->z, dist(r)); }
}
void ranni_debug_pose(int k) { Ranny *r = near_(); for (int i = 0; !r && i < NR; i++) if (R[i].st == RS_HURT) r = &R[i]; if (r && k < 0) bandage(r); else if (r) pose_to(r, k % PZ_N, 1); }
