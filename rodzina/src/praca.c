/* Praca przy ciężarówkach: miejsca załadunku (deko „loadbay”) w dokach, rzeźniach i hucie. Dwóch tragarzy nosi skrzynie ze stosu
 * na paletach pod opuszczoną burtę, trzeci układa je na pace, brygadzista liczy. Gdy paka jest pełna, chwila przerwy i rozładunek.
 * Układ miejsca: początek w środku stosu, +z w stronę ciężarówki (przodem dalej ku +z), +x w prawo patrząc na stos od auta.
 * Ciała prowadzi ludzie.c (gesty, trafienia, ucieczka); tu jest tylko choreografia, liczona wyłącznie, gdy ktoś jest w pobliżu. */
#include "engine.h"
#include "assets.h"
#include "auta_int.h"
#include "town_int.h"

#define NBAY 12
#define NCR 18               /* pełny stos i pełna paka */
#define CW 0.30f
#define CH 0.20f
#define CD 0.22f
#define REACH 0.262f         /* odległość nóg od środka skrzyni przy podnoszeniu */
#define PALY 0.045f          /* wysokość palety */
#define TAILZ 3.35f          /* koniec podłogi ciężarówki */
#define BEDY 0.61f
#define GATEZ (TAILZ - 0.22f) /* skrzynia odstawiona na opuszczonej burcie */
enum { W_A, W_B, W_BED, W_BOSS, WN };
enum { OP_STAND, OP_GO, OP_UP, OP_DN };

typedef struct {
  int here, op, step, lev, carry, idx, grabbed; float t, x, y, z, ang, tx, tz, ta, sp; /* układ miejsca */
  int prop, clip, gest; float gestT, blend; V3 at; int brk; float blockT;
} Wk;
typedef struct {
  float x, z, y, yaw, c, s; int deco, pile, bed, gate, mode, off, live, pileBusy, gateBusy, told; float brkT, bossT, offT; Wk w[WN]; int seeded;
} Bay;
static Bay bay[NBAY]; static int nbay;
static GMesh pileM[NCR + 1], bedM[NCR + 1], oneM[2];
static int cUp[4], cDn[4], cHold, cClip, cPoint, cSmoke, cCoffee, cFold, cAngry;

/* ---------------------------------------------------------------- skrzynia */
static void crate_mesh(MB *b, int k) { /* początek w środku dna; k: 0 zakłady mięsne, 1 „ostrożnie” */
  const float x = CW / 2, z = CD / 2, h = CH, t = 0.009f; uint32_t A[3] = {0xFFE8DCC8, 0xFFD8C8B0, 0xFFF0E8D8};
  for (int s = -1; s <= 1; s += 2) { /* szerokie boki z malowanym napisem, węższe z klepek */
    float u0 = 256 / 512.0f + (k & 1) * 0.25f, v0 = 424 / 512.0f, zz = s * (z - t);
    mb_paint(0xFFFFFFFF, L_LIVERY);
    if (s > 0) mb_quad(b, v3(-x + t, 0.004f, zz), v3(x - t, 0.004f, zz), v3(x - t, h - 0.008f, zz), v3(-x + t, h - 0.008f, zz), u0, v0, u0 + 0.25f, 1);
    else mb_quad(b, v3(x - t, 0.004f, zz), v3(-x + t, 0.004f, zz), v3(-x + t, h - 0.008f, zz), v3(x - t, h - 0.008f, zz), u0, v0, u0 + 0.25f, 1);
    for (int q = 0; q < 3; q++) { mb_paint(A[(q + k) % 3], L_WOOD_LIGHT); P_.uvs = 1.7f; float y0 = 0.004f + q * 0.064f, xx = s * (x - t); mb_box_faces(b, v3(xx - 0.004f, y0, -z + t), v3(xx + 0.004f, y0 + 0.060f, z - t), s > 0 ? 2 | 8 : 1 | 8); }
  }
  for (int q = 0; q < 3; q++) { mb_paint(A[(q * 2 + k) % 3], L_WOOD_LIGHT); P_.uvs = 1.7f; float z0 = -z + 0.003f + q * 0.0725f; mb_box_faces(b, v3(-x, h - 0.010f, z0), v3(x, h, z0 + 0.069f), 1 | 2 | 8 | 16 | 32); }
  mb_paint(0xFF2A2018, L_WOOD); mb_box_faces(b, v3(-x + t, 0.004f, -z + t), v3(x - t, h - 0.012f, z - t), 4);
  mb_paint(0xFFC8B498, L_WOOD_LIGHT); P_.uvs = 1.7f;
  for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) { /* listwy narożne */
    float a = e * (x - 0.018f), zz = s * (z - t * 0.5f), c = s * (z - 0.018f), xx = e * (x - t * 0.5f + 0.003f);
    mb_box_faces(b, v3(a - 0.018f, 0, zz - t * 0.5f), v3(a + 0.018f, h - 0.010f, zz + t * 0.5f), 1 | 2 | (s > 0 ? 32 : 16));
    mb_box_faces(b, v3(xx - 0.005f, 0, c - 0.014f), v3(xx + 0.005f, h - 0.010f, c + 0.014f), 16 | 32 | (e > 0 ? 2 : 1));
  }
}
static V3 pile_slot(int i, float *yaw, int *lev) { /* 0..17: tylny rząd od dołu, potem przedni; ostatnia zawsze na wierzchu od strony ludzi */
  int row = i / 9, l = i % 9 / 3, c = i % 3; unsigned h = (unsigned)i * 2654435761u >> 24;
  *yaw = ((int)(h & 15) - 8) * 0.006f; *lev = l;
  return v3((c == 0 ? 0 : c == 1 ? -0.335f : 0.335f) + ((int)(h >> 4) - 8) * 0.001f, PALY + l * CH, row ? 0.125f : -0.115f);
}
static V3 bed_slot(int i, float *yaw, int *lev) { /* od kabiny ku burcie, dwie warstwy */
  int row = i / 6, l = i % 6 / 3, c = i % 3; unsigned h = (unsigned)(i + 31) * 2654435761u >> 24;
  *yaw = ((int)(h & 15) - 8) * 0.005f; *lev = l;
  return v3((c == 0 ? 0.335f : c == 1 ? -0.335f : 0) + ((int)(h >> 4) - 8) * 0.0008f, BEDY + 0.008f + l * CH, TAILZ + 1.585f - 0.135f - row * 0.240f);
}
static void bay_meshes(void) {
  if (oneM[0].vao) return;
  MB one[2], b; mb_init(&b);
  for (int k = 0; k < 2; k++) { mb_init(&one[k]); crate_mesh(&one[k], k); oneM[k] = gm_upload(&one[k]); }
  for (int bed = 0; bed < 2; bed++) for (int n = 1; n <= NCR; n++) {
    mb_reset(&b);
    for (int i = 0; i < n; i++) { float yaw; int l; V3 p = bed ? bed_slot(i, &yaw, &l) : pile_slot(i, &yaw, &l); mb_append_tf(&b, &one[(i * 5 + i / 3) & 1], m4_mul(m4_translate(p.x, p.y, p.z), m4_roty(yaw))); }
    (bed ? bedM : pileM)[n] = gm_upload(&b);
  }
  mb_free(&one[0]); mb_free(&one[1]); mb_free(&b);
}
void crate_draw(const M4 *m, int kind, uint32_t tint) { bay_meshes(); r_draw(&oneM[kind & 1], m, tint); }
/* skrzynie na pace: m = układ auta (+x przód, y od podłoża) */
void crates_bed_draw(const M4 *m, int n, uint32_t tint) {
  if (n < 1) return;
  bay_meshes();
  M4 t = m4_mul(*m, m4_mul(m4_roty(1.5707963f), m4_translate(0, 0, -(TAILZ + 1.585f - 0.024f)))); /* koniec podłogi przy kabinie: x = 0,024 */
  r_draw(&bedM[n > NCR ? NCR : n], &t, tint);
}

/* ---------------------------------------------------------------- miejsca */
void work_map(void) {
  const CityDef *C = S.maps[W.map].city; nbay = 0;
  if (!C || S.maps[W.map].interior) return;
  for (int k = 0; k < 4; k++) { char n[16]; snprintf(n, sizeof n, "crate_up%d", k); cUp[k] = human_clip(n); snprintf(n, sizeof n, "crate_dn%d", k); cDn[k] = human_clip(n); }
  cHold = human_clip("crate_hold"); cClip = human_clip("clipboard"); cPoint = human_clip("point_there"); cSmoke = human_clip("smoke"); cCoffee = human_clip("coffee"); cFold = human_clip("arms_cross"); cAngry = human_clip("talk_angry");
  for (int i = 0; i < C->ndeco && nbay < NBAY; i++) if (C->deco[i].kind == DK_LOADBAY) {
    const CDeco *d = &C->deco[i]; Bay *b = &bay[nbay++]; memset(b, 0, sizeof *b);
    b->x = d->x; b->z = d->z; b->yaw = d->yaw; b->c = cosf(d->yaw); b->s = sinf(d->yaw); b->y = town_terrain(d->x, d->z); b->deco = i; b->bed = (int)(d->s * 977) % 7 + 3; b->pile = NCR - b->bed;
  }
}
static void to_world(const Bay *b, float lx, float lz, float *x, float *z) { *x = b->x + lx * b->c + lz * b->s; *z = b->z - lx * b->s + lz * b->c; }
int work_bay_truck(int i, float *x, float *z, float *ang) { /* gdzie stoi ciężarówka miejsca i (vehicle.c) */
  const CityDef *C = S.maps[W.map].city; int n = 0;
  if (!C) return 0;
  for (int k = 0; k < C->ndeco; k++) if (C->deco[k].kind == DK_LOADBAY && n++ == i) {
    const CDeco *d = &C->deco[k]; float l = TAILZ + 1.585f - 0.024f;
    *x = d->x + l * sinf(d->yaw); *z = d->z + l * cosf(d->yaw); *ang = d->yaw - 1.5707963f; return 1;
  }
  return 0;
}
int work_slots(void) { return nbay * WN; }
static void home(const Bay *b, int k, float *x, float *z, float *a, float *y) {
  *y = 0;
  switch (k) {
    case W_A: *x = -0.62f; *z = 1.05f; *a = 0.5f; break;
    case W_B: *x = 0.66f; *z = 1.20f; *a = -0.7f; break;
    case W_BED: *x = 0; *z = GATEZ + REACH; *a = PI_F; *y = BEDY; break;
    default: *x = -1.45f; *z = 1.75f; *a = 1.45f; break;
  }
}
/* gdzie postawić człowieka; role: 0 tragarz, 1 na pace, 2 brygadzista. 0 = nie teraz */
int work_spot(int i, float *x, float *z, float *yaw, int *role) {
  if (i < 0 || i >= nbay * WN) return 0;
  Bay *b = &bay[i / WN]; int k = i % WN; float lx, lz, a, y;
  home(b, k, &lx, &lz, &a, &y); to_world(b, lx, lz, x, z); *yaw = b->yaw + a; *role = k < 2 ? 0 : k - 1;
  return 1;
}
int work_ready(int i) { return i >= 0 && i < nbay * WN && !bay[i / WN].off && !bay[i / WN].w[i % WN].here && (i % WN != W_BED || cars_bay(i / WN)); }
void work_join(int i) {
  Bay *b = &bay[i / WN]; int k = i % WN; Wk *w = &b->w[k];
  if (!b->live && !b->seeded) { unsigned h = (unsigned)(H.day * 31 + H.clock / 20 + i * 7) * 2654435761u >> 16; b->mode = h >> 4 & 1; b->bed = 2 + (int)(h % 13); b->pile = NCR - b->bed; b->seeded = 1; b->gate = b->pileBusy = b->gateBusy = 0; }
  memset(w, 0, sizeof *w); home(b, k, &w->x, &w->z, &w->ang, &w->y); w->here = 1; w->clip = -1; w->ta = w->ang; w->tx = w->x; w->tz = w->z;
}
static void bay_off(Bay *b) { b->off = 1; b->offT = 0; for (int k = 0; k < WN; k++) { Wk *w = &b->w[k]; w->carry = 0; w->op = OP_STAND; w->t = 0; } b->pileBusy = b->gateBusy = 0; }
void work_leave(int i, int gone) { /* ciało zniknęło (gone 0) albo człowiek uciekł, oberwał */
  if (i < 0 || i >= nbay * WN) return;
  Bay *b = &bay[i / WN]; Wk *w = &b->w[i % WN];
  if (w->carry) { if (b->mode) b->pile++; else if (b->pile < NCR) b->pile++; }
  w->here = w->carry = 0; if (b->pileBusy == i % WN + 1) b->pileBusy = 0;
  if (b->gateBusy == i % WN + 1) b->gateBusy = 0;
  if (gone) bay_off(b);
  int n = 0; for (int k = 0; k < WN; k++) n += b->w[k].here;
  if (!n) { b->live = 0; if (!gone) { b->seeded = 0; b->told = 0; } if (b->off && !gone) b->off = 0; }
}

/* ---------------------------------------------------------------- ruch */
static float wrapa(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static void go(Wk *w, float x, float z, float a) { w->tx = x; w->tz = z; w->ta = a; if (w->op != OP_GO) { w->op = OP_GO; w->t = 0; } }
static int walk(Bay *b, Wk *w, float dt) { /* 1 = na miejscu i we właściwą stronę */
  float dx = w->tx - w->x, dz = w->tz - w->z, d = sqrtf(dx * dx + dz * dz), want, da, sp = w->carry ? 0.52f : 0.66f; int stop = 0;
  if (w->y < 0.1f && d > 0.2f) { /* gracz albo auto na drodze: czeka */
    float wx, wz; to_world(b, w->x, w->z, &wx, &wz); float a = b->yaw + atan2f(dx, dz), px = W.px - wx, pz = W.pz - wz, f = px * sinf(a) + pz * cosf(a), sd = fabsf(px * cosf(a) - pz * sinf(a));
    if (car_player() < 0 && f > 0.02f && f < 0.55f && sd < 0.24f) stop = 1;
  }
  if (stop) { w->blockT += dt; w->sp = 0; return 0; }
  w->blockT = 0;
  if (d > 0.10f) {
    float gx = dx, gz = dz; if (w->y < 0.1f && fabsf(dz) > 0.85f) { gx = (dz > 0 ? -0.40f : 0.40f) - w->x; gz = dz > 0 ? 0.75f : -0.75f; float l = sqrtf(gx * gx + gz * gz); gx *= d / l; gz *= d / l; } /* ruch prawostronny: mijają się bez przenikania */
    dx = gx; dz = gz; want = atan2f(dx, dz); da = wrapa(want - w->ang); w->ang = wrapa(w->ang + CLAMP(da * (1 - expf(-dt * 8)), -dt * 4.6f, dt * 4.6f));
    float c = cosf(da), k = c > 0.8f ? 1 : c > 0.3f ? (c - 0.3f) * 2 : 0; if (d < 0.35f) k *= 0.45f + 0.55f * d / 0.35f;
    float s = fminf(sp * k * dt, d); w->x += dx / d * s; w->z += dz / d * s; w->sp = sp * k; return 0;
  }
  float q = 1 - expf(-dt * 9); w->x += dx * q; w->z += dz * q; w->sp = 0; da = wrapa(w->ta - w->ang); w->ang = wrapa(w->ang + CLAMP(da * (1 - expf(-dt * 9)), -dt * 4.2f, dt * 4.2f));
  return fabsf(da) < 0.05f && d < 0.02f;
}
static void lift(Wk *w, int lev, V3 at) { w->op = OP_UP; w->t = 0; w->lev = lev; w->at = at; w->grabbed = 0; w->clip = cUp[lev]; w->blend = 1; }
static void lower(Wk *w, int lev, V3 at) { w->op = OP_DN; w->t = 0; w->lev = lev; w->at = at; w->grabbed = 0; w->clip = cDn[lev]; w->blend = 0; }
/* podnoszenie i odstawianie; 1 = chwyt (skrzynia zmienia właściciela), 2 = koniec */
static int hands(Wk *w, float dt) {
  float T = fmaxf(human_clip_dur(w->clip), 1.05f), t0 = w->t; /* bez grafiki (testy) klipy nie są wczytane */ w->t += dt; w->sp = 0;
  if (w->op == OP_UP) {
    float g = 0.62f - 0.06f * w->lev;
    if (w->t >= g) w->blend = 1 - CLAMP((w->t - g) / 0.30f, 0, 1);
    if (t0 < g && w->t >= g) { w->carry = 1; return 1; }
  } else {
    w->blend = CLAMP((w->t - 0.50f) / 0.28f, 0, 1);
    if (t0 < 0.86f && w->t >= 0.86f) { w->carry = 0; return 1; }
  }
  if (w->t >= T - 0.02f) { w->op = OP_STAND; w->t = 0; w->clip = -1; return 2; }
  return 0;
}
static V3 gate_at(void) { return v3(0, BEDY + 0.012f, GATEZ); }
static void thud(Bay *b, Wk *w, float v) { float x, z; to_world(b, w->x, w->z, &x, &z); float d = sqrtf((x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz)); if (d < 16) sfx_play_at(SFX_CRATE, d + 1.5f / v); }

static void carrier(Bay *b, int k, float dt) {
  Wk *w = &b->w[k]; int me = k + 1; float side = k ? 0.42f : -0.42f, yw; int lv;
  w->t += w->op == OP_STAND ? dt : 0;
  if (w->op == OP_UP || w->op == OP_DN) {
    int up = w->op == OP_UP, atPile = b->mode ? !up : up, r = hands(w, dt);
    if (r == 1) { if (atPile) b->pile += up ? -1 : 1; else b->gate = !up; if (!up) thud(b, w, atPile ? 1 : 0.8f); }
    if (r == 2) { if (atPile) b->pileBusy = 0; else b->gateBusy = 0; w->step = !w->step; }
    return;
  }
  if (w->brk) { if (b->brkT > 0) { if (w->op == OP_GO && walk(b, w, dt)) { w->op = OP_STAND; w->prop = k ? PR_CUP : PR_CIG; w->clip = k ? cCoffee : cSmoke; } return; } w->brk = 0; w->prop = 0; w->clip = -1; w->op = OP_STAND; }
  int needPile = b->mode ? w->step : !w->step; /* dokąd teraz: stos czy burta */
  if (needPile) {
    int mine = b->pileBusy == me, busy = b->mode ? 0 : b->pile < 1 || b->bed + b->gate + b->w[!k].carry + (b->w[W_BED].carry != 0) >= NCR;
    if (!mine && !b->pileBusy && !busy) { b->pileBusy = me; mine = 1; }
    if (!mine) { go(w, side * 1.35f, 1.05f + k * 0.12f, k ? PI_F + 0.4f : PI_F - 0.4f); walk(b, w, dt); return; }
    V3 p = pile_slot(b->mode ? b->pile : b->pile - 1, &yw, &lv);
    go(w, p.x, p.z + REACH, PI_F);
    if (walk(b, w, dt)) { if (b->mode) lower(w, lv, p); else lift(w, lv, p); w->idx = (int)(yw * 1000); }
  } else {
    int mine = b->gateBusy == me, ok = b->mode ? b->gate : !b->gate;
    if (!mine && !b->gateBusy && ok) { b->gateBusy = me; mine = 1; }
    if (!mine) { go(w, k ? 0.62f : -0.50f, GATEZ - (k ? 1.10f : 0.78f), k ? -0.5f : 0.35f); walk(b, w, dt); return; }
    V3 p = gate_at(); go(w, 0, GATEZ - REACH, 0);
    if (walk(b, w, dt)) { if (b->mode) lift(w, 3, p); else lower(w, 3, p); }
  }
}
static void stacker(Bay *b, float dt) { /* człowiek na pace */
  Wk *w = &b->w[W_BED]; float yw; int lv;
  w->t += w->op == OP_STAND ? dt : 0;
  if (w->op == OP_UP || w->op == OP_DN) {
    int up = w->op == OP_UP, atGate = b->mode ? !up : up, r = hands(w, dt);
    if (r == 1) { if (atGate) b->gate = !up; else b->bed += up ? -1 : 1; if (!up) thud(b, w, 0.9f); }
    if (r == 2) { if (atGate) b->gateBusy = 0; w->step = !w->step; }
    return;
  }
  if (w->brk) { if (b->brkT > 0) { if (w->op == OP_GO && walk(b, w, dt)) { w->op = OP_STAND; w->clip = cFold; } return; } w->brk = 0; w->clip = -1; w->op = OP_STAND; }
  int atGate = b->mode ? w->step : !w->step;
  if (atGate) {
    int mine = b->gateBusy == WN, ok = b->mode ? !b->gate : b->gate;
    go(w, 0, GATEZ + REACH, PI_F);
    if (!walk(b, w, dt)) return;
    if (!mine && !b->gateBusy && ok) { b->gateBusy = WN; mine = 1; }
    if (mine) { if (b->mode) lower(w, 0, gate_at()); else lift(w, 0, gate_at()); }
  } else {
    if (b->mode && b->bed < 1) { go(w, 0, GATEZ + REACH, PI_F); walk(b, w, dt); return; }
    V3 p = bed_slot(b->mode ? b->bed - 1 : b->bed, &yw, &lv); go(w, p.x, p.z - REACH, 0);
    if (walk(b, w, dt)) { if (b->mode) lift(w, lv, p); else lower(w, lv, p); }
  }
}
static void boss(Bay *b, float dt) {
  Wk *w = &b->w[W_BOSS]; w->prop = PR_CLIPBOARD; w->clip = cClip; w->sp = 0; b->bossT -= dt;
  if (w->gestT > 0) { w->gestT -= dt; if (w->gestT <= 0) w->gest = -1; }
  else if (b->bossT <= 0) { w->gest = cPoint; w->gestT = human_clip_dur(cPoint); b->bossT = 9 + (W.time % 7) * 1.7f; }
}
void work_update(float dt) {
  for (int i = 0; i < nbay; i++) {
    Bay *b = &bay[i]; int n = 0; for (int k = 0; k < WN; k++) n += b->w[k].here;
    Car *c = cars_bay(i);
    if (c && !b->off) { c->load = b->bed; if (n) { c->openTo[DR_TRUNK] = 1; if (!b->live) c->open[DR_TRUNK] = 1; } }
    if (!n) { b->live = 0; continue; }
    b->live = 1;
    if (!b->off && n > 1) {
      float tx, tz, ta, d2 = 0; work_bay_truck(i, &tx, &tz, &ta); if (c) d2 = (c->x - tx) * (c->x - tx) + (c->z - tz) * (c->z - tz);
      if (c && (d2 > 0.35f * 0.35f || c - cars == car_player())) { /* ktoś odjeżdża z ładunkiem */
        c->bay = 0; bay_off(b);
        if (b->w[W_BOSS].here) people_say("Brygadzista", b->bed > 4 ? "Ej! Nasza ciężarówka! Z całym ładunkiem!" : "Ej! Oddawaj ciężarówkę, bandyto!");
        b->told = 1; b->w[W_BOSS].clip = cAngry; b->w[W_BOSS].prop = 0; b->w[W_BOSS].gest = -1; people_work_fall(i * WN + W_BED);
      }
    }
    if (b->off) { b->offT += dt; for (int k = 0; k < 2; k++) if (b->w[k].here && b->told) { Wk *w = &b->w[k]; w->clip = cAngry; w->sp = 0; } continue; }
    if (b->brkT > 0) { b->brkT -= dt; if (b->brkT <= 0) { b->mode = !b->mode; for (int k = 0; k < 3; k++) b->w[k].step = 0; if (b->w[W_BOSS].here) { b->bossT = 0; } } }
    else if (!b->gate && !b->w[0].carry && !b->w[1].carry && !b->w[2].carry && !b->pileBusy && !b->gateBusy && (b->mode ? b->bed < 1 : b->pile < 1 || b->bed >= NCR)) { /* gotowe: przerwa */
      b->brkT = 26;
      for (int k = 0; k < 3; k++) { Wk *w = &b->w[k]; if (!w->here) continue; w->brk = 1; if (k < 2) go(w, k ? 1.05f : 0.62f, k ? 0.85f : 1.25f, k ? -2.2f : 1.0f); else go(w, 0.18f, GATEZ + 0.45f, PI_F + 0.4f); }
    }
    for (int k = 0; k < 2; k++) if (b->w[k].here) carrier(b, k, dt);
    if (b->w[W_BED].here) stacker(b, dt);
    if (b->w[W_BOSS].here) boss(b, dt);
    for (int k = 0; k < 2; k++) if (b->w[k].blockT > 2.2f && !b->told) { b->told = 2; people_say("Tragarz", "Z drogi, panie, bo ciężkie!"); }
    if (b->told == 2 && b->w[0].blockT <= 0 && b->w[1].blockT <= 0) b->told = 0;
  }
}
int work_pose(int i, WorkPose *o) {
  if (i < 0 || i >= nbay * WN || !bay[i / WN].w[i % WN].here) return 0;
  const Bay *b = &bay[i / WN]; const Wk *w = &b->w[i % WN]; memset(o, 0, sizeof *o);
  to_world(b, w->x, w->z, &o->x, &o->z); o->y = b->y + w->y; o->ang = wrapa(b->yaw + w->ang); o->walk = w->sp > 0.02f || (w->op == OP_GO && fabsf(w->tx - w->x) + fabsf(w->tz - w->z) > 0.1f && w->blockT <= 0);
  o->clip = o->walk ? -1 : w->clip; o->prop = w->carry ? PR_CRATE : w->prop; o->gest = w->gest > 0 ? w->gest : -1;
  if (w->carry && w->op != OP_UP && w->op != OP_DN) o->gest = cHold;
  if (w->op == OP_UP || w->op == OP_DN) { o->once = 1; o->t = w->t; }
  if (w->carry) { V3 a = w->at; float x, z; to_world(b, a.x, a.z, &x, &z); o->blend = w->op == OP_UP || w->op == OP_DN ? w->blend : 0; o->at = v3(x, b->y + a.y, z); o->atYaw = b->yaw; }
  return 1;
}
/* brygadzista kupuje cudzy ładunek „bez pytań”: 1 = dobito targu */
int work_deal(int i, char *line, int n) {
  if (i < 0 || i >= nbay * WN || i % WN != W_BOSS) return 0;
  const Bay *b = &bay[i / WN];
  for (int k = 0; k < ncars; k++) {
    Car *c = &cars[k];
    if (!c->alive || c->type != VT_TRUCK || c->own == 0 || c->bay || c->load < 1 || (c->x - b->x) * (c->x - b->x) + (c->z - b->z) * (c->z - b->z) > 13 * 13) continue;
    int d = c->load * 7; H.gold += d; c->load = 0; sfx_play(SFX_CHEST);
    snprintf(line, (size_t)n, "Nie pytam, skąd to masz. %d dolarów za ładunek i nigdy cię tu nie było.", d);
    return 1;
  }
  return 0;
}
void work_draw(void) {
  for (int i = 0; i < nbay; i++) {
    Bay *b = &bay[i]; float dx = b->x - g_camPos.x, dz = b->z - g_camPos.z, d2 = dx * dx + dz * dz;
    if (d2 > (r_shadow_active() ? 26 * 26 : 60 * 60)) continue;
    M4 m = m4_mul(m4_translate(b->x, b->y, b->z), m4_roty(b->yaw));
    if (b->pile > 0 && r_visible_sphere(b->x, b->y + 0.35f, b->z, 0.8f)) { bay_meshes(); r_draw(&pileM[b->pile > NCR ? NCR : b->pile], &m, 0); }
    if (b->gate && !b->off) { V3 p = gate_at(); M4 q = m4_mul(m, m4_translate(p.x, p.y, p.z)); crate_draw(&q, 0, 0); }
  }
}
void work_debug_mode(int i, int mode, int bed) { if (i < nbay) { bay[i].mode = mode; bay[i].bed = bed; bay[i].pile = NCR - bed; bay[i].seeded = 1; } }
int work_debug(int i, float *x, float *z, float *yaw) { if (i >= nbay) return 0; *x = bay[i].x; *z = bay[i].z; *yaw = bay[i].yaw; return nbay; }
void work_debug_go(int i, int boss) { /* 0: gracz przy drzwiach kierowcy ciężarówki, 1: przy brygadziście z cudzym ładunkiem obok */
  if (i >= nbay) return;
  Bay *b = &bay[i];
  if (!boss) { Car *c = cars_bay(i); if (!c) return; V3 q = car_to_world(c, v3(0.25f, 0, -1.05f)); W.px = W.ppx = q.x; W.pz = W.ppz = q.z; W.yaw = atan2f(c->x - q.x, c->z - q.z); }
  else {
    float x, z; to_world(b, 4.6f, 1.0f, &x, &z); int k = cars_place(VT_TRUCK, 3, x, z, 0, 1); if (k >= 0) { cars[k].own = 1; cars[k].load = boss; cars[k].keep = 1; }
    const Wk *w = &b->w[W_BOSS]; float bx, bz, a = b->yaw + w->ang; to_world(b, w->x, w->z, &bx, &bz); W.px = W.ppx = bx + sinf(a) * 0.9f; W.pz = W.ppz = bz + cosf(a) * 0.9f; W.yaw = a + PI_F;
  }
  W.pitch = -0.05f; W.gy = world_ground(W.px, W.pz);
}
int work_state(int what) { /* testy: najbliższe miejsce: 0 stos, 1 paka, 2 tryb, 3 ludzie, 4 spłoszeni */
  int q = -1; float bd = 1e9f; for (int i = 0; i < nbay; i++) { float d = fabsf(bay[i].x - W.px) + fabsf(bay[i].z - W.pz); if (d < bd) { bd = d; q = i; } }
  if (q < 0) return -1;
  const Bay *b = &bay[q]; int n = 0; for (int k = 0; k < WN; k++) n += b->w[k].here;
  return what == 0 ? b->pile : what == 1 ? b->bed : what == 2 ? b->mode : what == 3 ? n : b->off;
}
