/* Ruch postaci: baza klipów z nagrań (assets/people/ruch.bin, tools/people/mocap.py), style chodu dobrane do osoby,
 * płynne przejścia, krok liczony z przebytej drogi, spojrzenia, gesty na górze ciała i szmaciana lalka po trafieniu.
 * Pozy z bronią i za kierownicą układa kod (kinematyka odwrotna w human.c). */
#include "engine.h"
#include "ruch.h"
#include "kx_prof.h"
#include "kx_pak.h"
#include "kx_ragdoll.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static KxClipLib LIB;
#define BIT(b) (1u << (b))
#define M_ARMS (BIT(B_ARM_L) | BIT(B_FORE_L) | BIT(B_HAND_L) | BIT(B_ARM_R) | BIT(B_FORE_R) | BIT(B_HAND_R))
#define M_UPPER (M_ARMS | BIT(B_SPINE) | BIT(B_CHEST) | BIT(B_NECK) | BIT(B_HEAD))

float g_windK;
static int PARENT[NBONES] = {[B_ROOT] = -1, [B_PELVIS] = B_ROOT, [B_SPINE] = B_PELVIS, [B_CHEST] = B_SPINE, [B_NECK] = B_CHEST, [B_HEAD] = B_NECK,
  [B_JAW] = B_HEAD, [B_LID] = B_HEAD, [B_HAIR] = B_HEAD, [B_ARM_L] = B_CHEST, [B_FORE_L] = B_ARM_L, [B_HAND_L] = B_FORE_L, [B_ARM_R] = B_CHEST, [B_FORE_R] = B_ARM_R,
  [B_HAND_R] = B_FORE_R, [B_GUN] = B_FORE_R, [B_LEG_L] = B_PELVIS, [B_SHIN_L] = B_LEG_L, [B_FOOT_L] = B_SHIN_L, [B_LEG_R] = B_PELVIS, [B_SHIN_R] = B_LEG_R, [B_FOOT_R] = B_SHIN_R,
  [B_SKIRT_L] = B_PELVIS, [B_SKIRT_R] = B_PELVIS};
static const uint8_t ORDER[NBONES] = {B_ROOT, B_PELVIS, B_SPINE, B_CHEST, B_NECK, B_HEAD, B_JAW, B_LID, B_HAIR, B_ARM_L, B_FORE_L, B_HAND_L, B_ARM_R, B_FORE_R, B_HAND_R, B_GUN,
  B_LEG_L, B_SHIN_L, B_FOOT_L, B_LEG_R, B_SHIN_R, B_FOOT_R, B_SKIRT_L, B_SKIRT_R};


/* ---------------------------------------------------------------- style */
#define NV 10
static const char *const WALK[HG_COUNT] = {
  "walk_normal walk_brisk walk_casual walk_plain walk_straight walk_stroll walk_proud walk_jaunty walk_cool walk_teen",
  "walk_strong walk_macho walk_cool walk_proud walk_heavy walk_casual", "walk_slow walk_proud walk_stroll walk_strong",
  "walk_elder walk_slow walk_sad walk_stroll", "walk_lady walk_grace walk_fem walk_fem2 walk_lady walk_fem walk_shy", "walk_elder walk_fem2 walk_slow",
  "walk_kid walk_teen", "walk_heavy walk_slow walk_stroll walk_plain", "walk_straight walk_proud walk_slow", "walk_casual walk_brisk walk_plain walk_heavy walk_normal", "walk_drunk walk_limp walk_sad"};
static const char *const RUN[HG_COUNT] = {"run_normal run_jog run_fast", "run_normal run_fast", "run_jog", "run_jog", "run_jog run_panic", "run_jog", "run_fast", "run_jog", "run_normal run_fast", "run_normal run_jog", "run_jog"};
static const char *const IDLE[HG_COUNT] = {
  "idle_wait idle_shift idle_bus idle_wait2 idle_bus2 idle_shift idle_wait", "idle_wait idle_shift idle_bus idle_strong", "idle_shift hands_back idle_bus",
  "idle_shift idle_old idle_bus", "idle_fem idle_wait idle_fold idle_bus idle_shift idle_lady", "idle_fold idle_fem idle_shift", "idle_teen idle_wait", "idle_shift idle_wait idle_bus", "idle_wait hands_back idle_shift idle_bus",
  "idle_wait idle_bus idle_wait2 idle_shift", "idle_drunk idle_bus2"};
static const char *const TALK[HG_COUNT] = {"talk_calm talk_explain talk_teach", "talk_explain talk_calm talk_argue", "talk_calm talk_teach", "talk_calm talk_explain", "talk_explain talk_calm", "talk_calm", "talk_explain",
  "talk_calm talk_explain", "talk_calm talk_teach", "talk_explain talk_calm", "talk_explain talk_upset"};
static const char *const SIT[HG_COUNT] = {"sit_idle sit_rest sit_look sit_relax sit_lean", "sit_relax sit_look sit_rest", "sit_relax sit_look", "sit_rest sit_lean", "sit_cross sit_cross2 sit_look", "sit_cross sit_rest", "sit_idle",
  "sit_rest sit_relax", "sit_look sit_rest", "sit_rest sit_idle sit_chin", "sit_chin sit_lean"};
static short vWalk[HG_COUNT][NV], vRun[HG_COUNT][NV], vIdle[HG_COUNT][NV], vTalk[HG_COUNT][NV], vSit[HG_COUNT][NV], vDance[5];
static int nWalk[HG_COUNT], nRun[HG_COUNT], nIdle[HG_COUNT], nTalk[HG_COUNT], nSit[HG_COUNT];
static short cFall, cPiano, cBox;
#define KXA_MAXCLIP_G 320
static void fists_init(void);

static int split(const char *s, short *out) {
  int n = 0;
  while (*s && n < NV) {
    char b[24]; int k = 0;
    while (*s && *s != ' ') { if (k < 23) b[k++] = *s; s++; }
    while (*s == ' ') s++;
    b[k] = 0;
    int c = kxa_find(&LIB, b);
    if (c < 0) fprintf(stderr, "ruch.bin: brak klipu %s\n", b); else out[n++] = (short)c;
  }
  if (!n) out[n++] = 0;
  return n;
}
void ruch_init(void) {
  int len = 0;
  const unsigned char *d = kx_asset("ruch.bin", &len);
  if (!d || !kxa_load(&LIB, d, len)) { fprintf(stderr, "ruch.bin: nie wczytano\n"); return; }
  for (int g = 0; g < HG_COUNT; g++) {
    nWalk[g] = split(WALK[g], vWalk[g]); nRun[g] = split(RUN[g], vRun[g]); nIdle[g] = split(IDLE[g], vIdle[g]); nTalk[g] = split(TALK[g], vTalk[g]); nSit[g] = split(SIT[g], vSit[g]);
  }
  short d5[NV]; split("dance1 dance2 dance3 dance4 dance5", d5); memcpy(vDance, d5, sizeof vDance);
  cFall = (short)kxa_find(&LIB, "fall_slip"); cPiano = (short)kxa_find(&LIB, "piano"); cBox = (short)kxa_find(&LIB, "box_idle"); fists_init();
}
/* przy jakich klipach dłonie są zaciśnięte: bójka, chwyt za kołnierz, pukanie, trzymanie za ramię; 1 lewa, 2 prawa */
static unsigned char fistOf[KXA_MAXCLIP_G];
static void fists_init(void) {
  static const struct { const char *n; int m; } F[] = {{"box_idle", 3}, {"box_idle2", 3}, {"box_combo", 3}, {"punch_a", 3}, {"punch_b", 3}, {"punch_c", 3}, {"collar_grab", 3}, {"car_drag", 3}, {"knock", 2}, {"hold_arm", 2}, {"car_pick", 2}};
  for (unsigned i = 0; i < sizeof F / sizeof F[0]; i++) { int c = kxa_find(&LIB, F[i].n); if (c >= 0 && c < KXA_MAXCLIP_G) fistOf[c] = (unsigned char)F[i].m; }
}
int ruch_fists(const HumanPose *p) {
  int c = p->anim == AN_CLIP ? p->clip : (p->anim == AN_AIM || p->anim == AN_SHOOT) && p->weapon == 0 ? cBox : -1, m = c >= 0 && c < KXA_MAXCLIP_G ? fistOf[c] : 0;
  if (p->mirror && m && m < 3) m = 3 - m;
  if (p->st && p->st->a.over > 0 && p->st->a.ow > 0.35f && p->st->a.over <= KXA_MAXCLIP_G) m |= fistOf[p->st->a.over - 1];
  return m;
}
/* laska w układzie modelu: w staniu oparta z boku, w chodzie stawiana na przemian z lewą nogą i stojąca w miejscu, dopóki jest na ziemi */
void ruch_cane(const HumanPose *p, const V3 *piv, V3 *tip, V3 *grip) {
  const HumanAnim *A = p->st; float w = 0, tz = 0, up = 0, x = piv[B_HAND_R].x * 1.02f;
  if (A && p->anim == AN_WALK && A->a.key > 0 && A->a.key <= LIB.nclip && LIB.clip[A->a.key - 1].flags & KXA_STRIDE) {
    const KxClip *c = &LIB.clip[A->a.key - 1]; float per = c->stride * piv[B_PELVIS].y / LIB.ref / c->cycles, f = A->a.t - floorf(A->a.t), h = fminf(per * 0.55f, 0.34f) * 0.5f;
    w = CLAMP(A->a.spd / 0.25f, 0, 1);
    if (f < 0.55f) tz = h - 2 * h * f / 0.55f; else { float u = (f - 0.55f) / 0.45f; tz = -h + 2 * h * u * u * (3 - 2 * u); up = 0.035f * sinf(u * PI_F); }
  }
  *tip = v3(x - 0.012f, up * w, 0.115f * (1 - w) + (0.045f + tz) * w);
  *grip = v3(x + 0.004f, 0.415f + (up * 0.6f - 0.02f * fabsf(tz)) * w + 0.0015f * sinf(p->t * 1.7f + p->seed), 0.085f * (1 - w) + (0.075f + tz * 0.42f) * w);
}
int human_clip(const char *name) { return kxa_find(&LIB, name); }
const char *human_clip_name(int c) { return c >= 0 && c < LIB.nclip ? LIB.clip[c].name : NULL; }
float human_clip_dur(int c) { return c >= 0 && c < LIB.nclip ? LIB.clip[c].dur : 0; }

static unsigned mix(unsigned h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ h >> 15; }
void human_style(int type, unsigned seed, HumanStyle *o) {
  memset(o, 0, sizeof *o);
  if (!LIB.nclip) return;
  int g = human_group(type);
  unsigned h = 2166136261u;
  for (const char *q = human_name(type); *q; q++) h = (h ^ (uint8_t)*q) * 16777619u;
  h = mix(h + seed * 0x9e3779b9u);
  o->group = (uint8_t)g;
  o->walk = vWalk[g][(h & 255) % (unsigned)nWalk[g]]; o->run = vRun[g][(h >> 8 & 255) % (unsigned)nRun[g]];
  unsigned i = (h >> 16 & 255) % (unsigned)nIdle[g];
  o->idle[0] = vIdle[g][i]; o->idle[1] = vIdle[g][(i + 1) % (unsigned)nIdle[g]];
  i = (h >> 24) % (unsigned)nTalk[g]; o->talk[0] = vTalk[g][i]; o->talk[1] = vTalk[g][(i + 1) % (unsigned)nTalk[g]];
  h = mix(h); o->sit = vSit[g][(h & 255) % (unsigned)nSit[g]];
  o->rate = 0.93f + (h >> 8 & 255) / 255.0f * 0.14f; o->mirror = h >> 16 & 1;
  if (!strcmp(human_name(type), "vincenzo")) { o->walk = (short)kxa_find(&LIB, "walk_normal"); o->run = (short)kxa_find(&LIB, "run_normal"); o->mirror = 0; o->rate = 1; }
}
float human_walk_speed(int type, const HumanStyle *s, int run) {
  if (!LIB.nclip) return run ? 1.9f : 0.75f;
  float sc; const V3 *piv = human_pivots(type, &sc);
  const KxClip *c = &LIB.clip[run ? s->run : s->walk];
  return c->stride / c->dur * sc * piv[B_PELVIS].y / LIB.ref;
}

/* ---------------------------------------------------------------- pozy układane kodem */
typedef struct { float rx[NBONES], ry[NBONES], rz[NBONES]; float lift; } Rot;
static void pose_aim(const HumanPose *p, Rot *r) {
  float t = p->t, kick = 0.18f * (p->st ? p->st->kick : p->anim == AN_SHOOT), ap = p->aimPitch;
  r->rx[B_SPINE] = 0.022f * sinf(t * 1.7f);
  if (p->weapon <= 1) {
    r->rx[B_ARM_R] = -1.5f - ap - kick; r->rz[B_ARM_R] = 0.15f;
    r->rx[B_ARM_L] = -1.3f - ap; r->rz[B_ARM_L] = -0.45f; r->rx[B_FORE_L] = -0.25f;
  } else {
    r->rx[B_ARM_R] = -0.55f - ap * 0.4f - kick * 0.3f; r->rz[B_ARM_R] = -0.25f; r->rx[B_FORE_R] = -1.02f - ap * 0.6f - kick * 0.2f; r->rz[B_FORE_R] = 0.30f;
    r->ry[B_SPINE] = -0.12f; r->ry[B_CHEST] = -0.12f; r->ry[B_HEAD] = 0.22f;
  }
  r->rx[B_HEAD] = -ap * 0.5f;
  r->rx[B_SPINE] += kick * -0.2f;
  r->rx[B_LEG_L] = -0.24f; r->rx[B_LEG_R] = 0.14f; r->rx[B_SHIN_L] = 0.26f; r->rx[B_SHIN_R] = 0.14f; r->rx[B_FOOT_L] = -0.02f; r->rx[B_FOOT_R] = -0.28f;
  r->rz[B_LEG_L] = 0.07f; r->rz[B_LEG_R] = -0.07f; r->ry[B_LEG_R] = -0.25f; r->lift = -0.012f;
}
static void pose_drive(const HumanPose *p, Rot *r) { /* nogi wyciągnięte do pedałów, plecy oparte */
  float t = p->t;
  r->rx[B_LEG_L] = -1.62f; r->rx[B_LEG_R] = -1.70f; r->rx[B_SHIN_L] = 0.80f; r->rx[B_SHIN_R] = 0.72f;
  r->rz[B_LEG_L] = 0.10f; r->rz[B_LEG_R] = -0.08f;
  r->rx[B_SPINE] = -0.08f + 0.007f * sinf(t * 1.6f); r->rx[B_CHEST] = -0.06f + 0.005f * sinf(t * 1.6f);
  float hy = sinf(t * 0.43f) * 0.10f;
  float idle = 1 - CLAMP(p->aimPitch, 0, 1); /* bez kierownicy dłonie leżą na udach */
  r->rx[B_ARM_L] = r->rx[B_ARM_R] = -0.42f * idle; r->rx[B_FORE_L] = r->rx[B_FORE_R] = -0.85f * idle; hy += (sinf(t * 0.31f) * 0.5f - hy) * idle;
  r->rx[B_NECK] = 0.05f; r->rx[B_HEAD] = 0.07f + sinf(t * 0.7f) * 0.03f; r->ry[B_NECK] = hy * 0.45f; r->ry[B_HEAD] = hy * 0.55f;
}
static void rot_pose(const Rot *r, KxPose *o) {
  kxa_identity(o);
  for (int b = 0; b < NBONES; b++) if (r->rx[b] != 0 || r->ry[b] != 0 || r->rz[b] != 0) kxq_euler(r->rx[b], r->ry[b], r->rz[b], o->q[b]);
  o->root[1] = r->lift;
}
static void add_rot(KxPose *o, int b, float rx, float ry, float rz) { float d[4], q[4]; kxq_euler(rx, ry, rz, d); memcpy(q, o->q[b], 16); kxq_mul(q, d, o->q[b]); }

/* ustawienie z kx_board: poza stojąca przechodzi w siedzącą, na to skłon, przechył i skręt tułowia; stopy i dłonie dokłada human_body */
static void pose_body(const HumanPose *p, const HumanStyle *s, float now, KxPose *o) {
  const KxStance *b = p->body; Rot r; memset(&r, 0, sizeof r); KxPose d;
  HumanPose q = *p; q.t = now + p->seed; q.aimPitch = b->wheelW; pose_drive(&q, &r); rot_pose(&r, &d);
  kxa_sample(&LIB, s->idle[0], now, 0, o);
  float e = b->seat, up = 1 - e;
  kxa_blend(o, &d, e, ~0u, 1);
  o->root[0] *= up; o->root[1] = 0; o->root[2] = 0;
  float pq[4]; kxq_euler(b->lean, 0, b->roll, pq); kxq_mul(pq, o->q[B_PELVIS], o->q[B_PELVIS]);
  add_rot(o, B_SPINE, b->spine * 0.45f, -b->twist * 0.45f, b->roll * 0.25f); add_rot(o, B_CHEST, b->spine * 0.55f, -b->twist * 0.55f, b->roll * 0.25f);
  /* szyja i głowa: wzrok wraca do poziomu mimo skłonu */
  float back = (b->lean + b->spine) * 0.62f; if (back > 0.75f) back = 0.75f;
  add_rot(o, B_NECK, (b->headPitch - back) * 0.45f, -b->headYaw * 0.42f, -b->roll * 0.6f); add_rot(o, B_HEAD, (b->headPitch - back) * 0.55f, -b->headYaw * 0.58f, -b->roll * 0.5f);
}

/* macierze kości z pozy; k = skala przesunięcia miednicy (długość nóg) */
static void pose_mats(const KxPose *p, const V3 *piv, float k, M4 *out) {
  for (int o = 0; o < NBONES; o++) {
    int b = ORDER[o];
    if (b == B_ROOT) { out[b] = m4_identity(); continue; }
    const float *q = p->q[b];
    if (b == B_PELVIS) { out[b] = kxq_mat(q, piv[b]); out[b].m[12] += p->root[0] * k; out[b].m[13] += p->root[1] * k; out[b].m[14] += p->root[2] * k; continue; }
    if (q[0] == 0 && q[1] == 0 && q[2] == 0) { out[b] = out[PARENT[b]]; continue; }
    out[b] = m4_mul(out[PARENT[b]], kxq_mat(q, piv[b]));
  }
}
/* twarz (mruganie 0,15 s co kilka sekund, usta przy mowie), włosy, spódnica i poły płaszcza */
static float wrap(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static void pose_extras(const HumanPose *p, KxPose *o, float now, int seated, float yaw, float dt) {
  float t = now, lid, jaw;
  float bt = fmodf(t + p->seed, 4.3f), bd = fmodf(t + p->seed, 11.7f), bk = bt < 0.16f ? sinf(bt / 0.16f * 3.1416f) : bd < 0.14f ? sinf(bd / 0.14f * 3.1416f) : 0;
  lid = -0.085f + 0.58f * bk;
  if (p->anim == AN_TALK || p->talk > 0) { float a = p->talk > 0 ? p->talk : 1; jaw = a * 0.13f * fabsf(sinf(t * 7.3f) * sinf(t * 2.9f + 0.7f)) - 0.012f; }
  else jaw = -0.016f; /* usta domknięte */
  kxq_euler(lid, 0, 0, o->q[B_LID]); kxq_euler(jaw, 0, 0, o->q[B_JAW]);
  kxq_euler(p->hairX, 0, p->hairZ, o->q[B_HAIR]);
  static const float I[4] = {0, 0, 0, 1};
  for (int s = 0; s < 2; s++) { /* materiał zostaje trochę za udem, ale przy dużym wykroku udo go napina */
    const float *q = o->q[s ? B_LEG_R : B_LEG_L];
    float a = 2 * sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]), sf = seated ? 0.97f : 0.74f + 0.22f * CLAMP((a - 0.25f) / 0.45f, 0, 1);
    float *k = o->q[s ? B_SKIRT_R : B_SKIRT_L];
    kxq_nlerp(I, q, sf, k);
    HumanAnim *A = p->st;
    if (!A || seated || k[3] < 0.3f) continue;
    /* tkanina ma masę: goni udo na sprężynie, przy zwrocie odchyla się na zewnątrz, na wietrze lekko faluje */
    float turn = dt > 0 ? CLAMP(wrap(yaw - A->cyaw) / dt, -6, 6) : 0, sg = s ? -1.0f : 1.0f, wn = g_windK * 0.05f;
    float T[3] = {2 * k[0] + wn * sinf(t * 3.1f + p->seed), 2 * k[1], 2 * k[2] + sg * fabsf(turn) * 0.022f + wn * sinf(t * 4.3f + p->seed * 2 + s)};
    float *c = A->cl[s], *v = A->cv[s], h = fminf(dt, 0.1f), far = 0;
    for (int i = 0; i < 3; i++) far += fabsf(c[i] - T[i]);
    if (far > 0.9f || dt > 0.25f) { memcpy(c, T, sizeof T); memset(v, 0, sizeof T); }
    for (; h > 1e-4f; h -= 1.0f / 90) { float d = fminf(h, 1.0f / 90); for (int i = 0; i < 3; i++) { v[i] += ((T[i] - c[i]) * 210 - v[i] * 13) * d; c[i] += v[i] * d; } }
    float lim = 0.045f + 0.05f * CLAMP(a, 0, 1);
    for (int i = 0; i < 3; i++) c[i] = T[i] + CLAMP(c[i] - T[i], -lim, lim);
    float l2 = (c[0] * c[0] + c[1] * c[1] + c[2] * c[2]) * 0.25f;
    k[0] = c[0] * 0.5f; k[1] = c[1] * 0.5f; k[2] = c[2] * 0.5f; k[3] = sqrtf(fmaxf(0, 1 - l2));
  }
  if (p->st) p->st->cyaw = yaw;
}

/* KX_ANIMDBG=1: wykrywacz bugów animacji — przeskok kości z klatki na klatkę i pozy, których człowiek nie zrobi */
static void anim_watch(int type, const HumanPose *p, const KxAnimator *a, const V3 *piv, float x, float z, float yaw, const M4 *m, int raw) {
  static const int J[] = {B_HAND_L, B_HAND_R, B_FOOT_L, B_FOOT_R, B_HEAD, B_FORE_L, B_FORE_R}; enum { NJ = 7 }; static const char *const JN[] = {"dłoń L", "dłoń P", "stopa L", "stopa P", "głowa", "łokieć L", "łokieć P"};
  static struct W { const void *id; float t, x, z, yaw, d[NJ], said, up; V3 q[NJ]; int key, over, anim; } T[256];
  if (!p->st) return; unsigned h = (unsigned)((uintptr_t)p->st >> 4) % 256; int g = 0; while (T[h].id && T[h].id != p->st && g++ < 255) h = (h + 1) % 256;
  struct W *w = &T[h]; float dt = g_time - w->t, sy = sinf(yaw), cy = cosf(yaw); int cont = w->id == p->st && dt > 0 && dt < 0.06f && fabsf(x - w->x) + fabsf(z - w->z) < 0.25f, bad = -1; float big = 0; (void)raw;
  if (w->id == p->st && dt <= 0) return;
  for (int j = 0; j < NJ; j++) {
    V3 l = m4_point(m[J[j]], piv[J[j]]), q = v3(l.x * cy + l.z * sy, l.y, -l.x * sy + l.z * cy); /* względem środka postaci, w osiach świata */
    float dx = q.x - w->q[j].x, dy = q.y - w->q[j].y, dz = q.z - w->q[j].z, d = cont ? sqrtf(dx * dx + dy * dy + dz * dz) : 0;
    if (cont && d > 0.045f && d > 3.5f * w->d[j] + 0.02f && d > big) { big = d; bad = j; }
    w->q[j] = q; w->d[j] = d;
  }
  const char *cn = a->key > 0 && a->key <= LIB.nclip ? LIB.clip[a->key - 1].name : "kod", *on = a->over > 0 ? LIB.clip[a->over - 1].name : "-", *pn = w->key > 0 && w->key <= LIB.nclip ? LIB.clip[w->key - 1].name : "kod", *po = w->over > 0 ? LIB.clip[w->over - 1].name : "-";
  if (bad >= 0) printf("[anim] SKOK %.3f %s %s: %s/%s <- %s/%s anim %d<-%d t%.2f fade%.2f spd%.2f yaw %.2f<-%.2f fy %.2f rag %d (%.1f %.1f)\n", big, human_name(type), JN[bad], cn, on, pn, po, p->anim, w->anim, a->t, a->fade, a->spd, yaw, w->yaw, a->fy, p->st->rag, x, z);
  if (bad >= 0 && p->anim == AN_BODY && p->body) printf("[anim]   siedzenie %.2f pochylenie %.2f kręgosłup %.2f skręt %.2f kier %.2f poprz. ruch %.3f\n", p->body->seat, p->body->lean, p->body->spine, p->body->twist, p->body->yaw, w->d[bad]);
  if (bad >= 0 && p->anim == AN_BODY) printf("[anim]   dłonie waga %.2f %.2f kierownica %.2f\n", p->body->handW[0], p->body->handW[1], p->body->wheelW);
  V3 c0 = m4_point(m[B_PELVIS], piv[B_PELVIS]), c1 = m4_point(m[B_NECK], piv[B_NECK]); V3 u = v3norm(v3sub(c1, c0)); float tilt = acosf(CLAMP(u.y, -1, 1)) * 57.3f;
  int hu = w->q[0].y > c1.y + 0.02f || w->q[1].y > c1.y + 0.02f; w->up = hu && p->anim == AN_IDLE && a->over <= 0 ? w->up + dt : 0;
  if (g_time > w->said && a->fade <= 0 && p->anim != AN_DEAD && p->anim != AN_BODY && ((tilt > 38 && (p->anim == AN_IDLE || p->anim == AN_WALK || p->anim == AN_TALK)) || (w->up > 1.5f && w->up < 1e3f))) { w->said = g_time + 20; printf("[anim] POZA %s skłon %.0f ręka w górze %.1f s: %s/%s anim %d (%.1f %.1f)\n", human_name(type), tilt, w->up, cn, on, p->anim, x, z); }
  w->id = p->st; w->t = g_time; w->yaw = yaw; w->x = x; w->z = z; w->key = a->key; w->over = a->over; w->anim = p->anim;
}
static HumanStyle def[160]; static char defOk[160];
void ruch_forget(int type) { if (type >= 0 && type < 160) defOk[type] = 0; }
void ruch_bones(int type, const HumanPose *p, const V3 *piv, float scale, float x, float z, float yaw, M4 *out) {
  KxPose o;
  if (!LIB.nclip) { kxa_identity(&o); pose_mats(&o, piv, 1, out); return; }
  const HumanStyle *s = p->style;
  if (!s) { if (type < 160 && !defOk[type]) { human_style(type, 0, &def[type]); defOk[type] = 1; } s = &def[type < 160 ? type : 0]; }
  KxAnimator tmp, *a = p->st ? &p->st->a : &tmp;
  if (!p->st) memset(&tmp, 0, sizeof tmp);
  float k = piv[B_PELVIS].y / LIB.ref, now = p->st ? g_time : p->t, dt = p->st ? kxa_begin(a, now, x, z, yaw) : 0;
  int anim = p->anim, seated = anim == AN_SIT || anim == AN_DRIVE || (anim == AN_BODY && p->body->seat > 0.5f), aimMove = 0;
  if (p->st && dt <= 0 && a->valid) { kxa_cached(a, &o); pose_extras(p, &o, now, seated, yaw, 0); pose_mats(&o, piv, k, out); return; }
  if (p->st && (anim == AN_WALK || anim == AN_RUN)) { /* zablokowany nie drepcze w miejscu */
    if (a->spd < 0.05f && a->valid) p->st->stopT += dt; else p->st->stopT = 0;
    if (p->st->stopT > 0.15f) anim = AN_IDLE;
  }
  if (p->st) { float to = anim == AN_SHOOT, *q = &p->st->kick; *q += (to - *q) * (1 - expf(-dt * (to > *q ? 55 : 13))); } /* odrzut: szybki szarpnięciem, powrót łagodny */
  unsigned sd = (unsigned)(p->seed * 97) + (unsigned)type * 7u;
  int clip = -1, key; float fade = 0.28f, speed = (p->rate > 0 ? p->rate : 1) * s->rate;
  switch (anim) {
    case AN_WALK: clip = s->walk; break;
    case AN_RUN: clip = s->run; fade = 0.22f; break;
    case AN_IDLE: case AN_HIT: clip = s->idle[((int)((now + p->seed * 5) / 23.0f)) & 1]; if (a->key && a->spd < 0.2f) fade = 0.55f; break;
    case AN_TALK: clip = s->talk[((int)((p->t + p->seed) / 11.0f)) & 1]; fade = 0.45f; break;
    case AN_SIT: clip = p->clip > 0 ? p->clip : s->sit; fade = 0.5f; break; /* clip: konkretna poza na krześle */
    case AN_DANCE: clip = vDance[sd % 5]; break;
    case AN_PLAY: clip = cPiano; break;
    case AN_DEAD: clip = cFall; fade = 0.1f; break;
    case AN_CLIP: clip = p->clip; fade = p->fade > 0 ? p->fade : 0.3f; break;
    case AN_AIM: case AN_SHOOT:
      if (p->weapon == 0) clip = cBox;
      fade = 0.16f; aimMove = p->st && a->spd > 0.12f; /* celuje w ruchu: nogi z chodu, góra z bronią */
      break;
    default: break;
  }
  if (clip >= LIB.nclip) clip = -1;
  key = clip >= 0 ? clip : 1000 + (anim == AN_SHOOT ? AN_AIM : anim);
  int loco = clip >= 0 && LIB.clip[clip].flags & KXA_STRIDE;
  int prevLoco = a->key > 0 && a->key <= LIB.nclip && LIB.clip[a->key - 1].flags & KXA_STRIDE;
  float phase = a->t;
  if (kxa_play(a, key, fade)) {
    if (loco) a->t = prevLoco ? phase - floorf(phase) : 0.2f + (s->mirror ? 0.5f : 0);
    else if (clip >= 0 && LIB.clip[clip].flags & KXA_LOOP) a->t = (mix(sd + (unsigned)clip) & 1023) / 1023.0f * LIB.clip[clip].dur; /* każdy w innym miejscu pętli */
  }
  if (clip >= 0) {
    const KxClip *c = &LIB.clip[clip];
    if (loco) {
      float per = c->stride * k * scale / c->cycles; /* droga na cykl */
      if (p->st) a->t += a->dist / per; else a->t = p->t * c->cycles / c->dur * speed;
    } else if (anim == AN_DEAD) a->t = p->deadT * c->dur;
    else if (anim == AN_CLIP && p->clipT > 0) a->t = p->clipT;
    else if (p->st) a->t += dt * speed; else a->t = p->t * speed;
    int mir = s->mirror && !p->weapon && (anim == AN_IDLE || anim == AN_WALK || anim == AN_RUN || anim == AN_TALK || anim == AN_SIT); if (anim == AN_CLIP) mir = p->mirror;
    kxa_identity(&o);
    if (c->flags & KXA_UPPER) {
      KxPose u = o;
      kxa_sample(&LIB, s->idle[0], now * 0.9f + (sd & 63), 0, &o); kxa_sample(&LIB, clip, a->t, 0, &u);
      kxa_blend(&o, &u, 1, M_UPPER, 0);
    } else kxa_sample(&LIB, clip, a->t, mir, &o);
    if (anim == AN_SIT) o.root[1] = (LIB.ref + o.root[1] - piv[B_PELVIS].y) / k; /* siedzisko ma stałą wysokość niezależnie od wzrostu */
  } else if (anim == AN_BODY) pose_body(p, s, now, &o);
  else {
    Rot r; memset(&r, 0, sizeof r);
    if (anim == AN_DRIVE) pose_drive(p, &r); else pose_aim(p, &r);
    rot_pose(&r, &o); o.root[1] /= k;
  }
  if (aimMove) {
    const KxClip *c = &LIB.clip[s->walk];
    KxPose w; kxa_identity(&w);
    p->st->wph += a->dist / (c->stride * k * scale / c->cycles);
    kxa_sample(&LIB, s->walk, p->st->wph, 0, &w);
    kxa_blend(&o, &w, CLAMP((a->spd - 0.12f) / 0.25f, 0, 1), ~M_UPPER, 1);
  }
  if (anim != AN_DEAD && anim != AN_CLIP && anim != AN_DRIVE && anim != AN_BODY && !(p->weapon && (anim == AN_AIM || anim == AN_SHOOT))) {
    static const int CH[4] = {B_PELVIS, B_SPINE, B_CHEST, B_NECK};
    kxq_level_head(o.q, CH, 4, B_HEAD, anim == AN_SIT ? 0.45f : 0.25f, 0.02f);
  }
  float hit = p->hitT; if (p->st) { float *q = &p->st->hit; *q = hit > *q ? *q + (hit - *q) * (1 - expf(-dt * 30)) : hit; hit = *q; }
  if (hit > 0) { float h = hit, sg = sd & 1 ? 1.0f : -1.0f; add_rot(&o, B_SPINE, -0.22f * h, 0.12f * h * sg, 0); add_rot(&o, B_CHEST, -0.18f * h, 0.18f * h * sg, 0.08f * h * sg); add_rot(&o, B_HEAD, 0.25f * h, -0.15f * h * sg, 0); }
  if (p->st) {
    HumanAnim *A = p->st;
    kxa_overlay_apply(a, &LIB, dt, &o);
    /* skręty i chód w bok: miednica patrzy tam, gdzie stopy, barki i głowa prowadzą obrót */
    int free = anim != AN_SIT && anim != AN_DRIVE && anim != AN_BODY && anim != AN_DEAD && anim != AN_CLIP;
    float off = 0;
    if (free) {
      float lift[2], sw[2], w0 = a->fy;
      off = kxa_feet(a, yaw, loco || aimMove, dt, lift, sw);
      { float e = 1 - expf(-dt * 24); for (int l = 0; l < 2; l++) { A->ft[l] += (lift[l] - A->ft[l]) * e; A->ft[l + 2] += (sw[l] - A->ft[l + 2]) * e; lift[l] = A->ft[l]; sw[l] = A->ft[l + 2]; } } /* krok w miejscu kończy się miękko, gdy postać rusza */
      if (loco && dt > 0) { /* w zakręcie ciało pochyla się do środka */
        float w = wrap(a->fy - w0) / dt * a->spd; A->lean += (CLAMP(w * 0.055f, -0.16f, 0.16f) - A->lean) * (1 - expf(-dt * 6));
      } else A->lean *= expf(-dt * 6);
      if (fabsf(A->lean) > 0.002f) add_rot(&o, B_PELVIS, 0, 0, -A->lean);
      for (int l = 0; l < 2; l++) if (lift[l] > 0.001f || fabsf(sw[l]) > 0.001f) {
        int lg = l ? B_LEG_R : B_LEG_L;
        add_rot(&o, lg, -0.42f * lift[l], sw[l], 0); add_rot(&o, l ? B_SHIN_R : B_SHIN_L, 0.80f * lift[l], 0, 0); add_rot(&o, l ? B_FOOT_R : B_FOOT_L, -0.12f * lift[l], 0, 0);
      }
      if (lift[0] + lift[1] > 0.01f) o.root[1] -= 0.004f;
      if (fabsf(off) > 0.002f) {
        float c = cosf(off), sn = sinf(off), x0 = o.root[0], z0 = o.root[2];
        o.root[0] = x0 * c + z0 * sn; o.root[2] = -x0 * sn + z0 * c;
        add_rot(&o, B_PELVIS, 0, off, 0);
        float tw = CLAMP(-off, -1.0f, 1.0f), hd = CLAMP(-off - tw * 0.72f, -1.0f, 1.0f);
        add_rot(&o, B_SPINE, 0, tw * 0.34f, 0); add_rot(&o, B_CHEST, 0, tw * 0.38f, 0);
        if (A->lw < 0.5f) { add_rot(&o, B_NECK, 0, hd * 0.4f, 0); add_rot(&o, B_HEAD, 0, hd * 0.5f, 0); }
      }
    } else { a->fy = yaw; a->turning = 0; }
    /* spojrzenie: szyja i głowa idą za celem, najwyżej tyle, ile może człowiek */
    float wy = 0, wp = 0, ww = 0;
    if (p->look) {
      float dx = p->lx - x, dz = p->lz - z, d = sqrtf(dx * dx + dz * dz);
      wy = wrap(atan2f(dx, dz) - yaw - off * 0.28f); wp = -atan2f(p->ly, d > 0.2f ? d : 0.2f); ww = fabsf(wy) < 2.0f ? 1 : 0;
      wy = CLAMP(wy, -1.15f, 1.15f); wp = CLAMP(wp, -0.5f, 0.5f);
    }
    float e = 1 - expf(-dt * 5.5f);
    if (A->lw < 0.02f && ww > 0) { A->ly = wy * 0.3f; A->lp = 0; }
    if (ww > 0) { A->ly += (wy - A->ly) * e; A->lp += (wp - A->lp) * e; }
    A->lw += (ww - A->lw) * (1 - expf(-dt * 3.5f));
    if (A->lw > 0.02f) {
      float n[4], h[4], w = A->lw * 0.9f;
      kxq_euler(A->lp * 0.4f, A->ly * 0.42f, 0, n); kxq_euler(A->lp * 0.6f, A->ly * 0.5f, 0, h);
      kxq_nlerp(o.q[B_NECK], n, w, o.q[B_NECK]); kxq_nlerp(o.q[B_HEAD], h, w, o.q[B_HEAD]);
    }
    kxa_end(a, &o, B_PELVIS);
  }
  pose_extras(p, &o, now, seated, yaw, p->st ? dt : 0);
  pose_mats(&o, piv, k, out);
  if (p->st && anim != AN_BODY && KX_ENV("KX_ANIMDBG")) anim_watch(type, p, a, piv, x, z, yaw, out, anim);
}
/* `debug animqa`: przegląd wszystkich klipów — szarpnięcia, szew pętli, skłon tułowia, stopy pod ziemią albo w powietrzu */
void human_anim_qa(int type) {
  float sc; const V3 *piv = human_pivots(type, &sc); static const int J[] = {B_HAND_L, B_HAND_R, B_FOOT_L, B_FOOT_R, B_HEAD, B_FORE_L, B_FORE_R, B_SHIN_L, B_SHIN_R}; enum { NJ = 9 }; float rest = fminf(piv[B_FOOT_L].y, piv[B_FOOT_R].y);
  for (int c = 0; c < LIB.nclip; c++) {
    const KxClip *k = &LIB.clip[c]; int loop = k->flags & KXA_LOOP || k->flags & KXA_STRIDE, n = (int)(k->dur * 60) + (loop ? 2 : 0); V3 q0[NJ]; float jerk = 0, jt = 0, seam = 0, tilt = 0, tt = 0, low = 9, high = -9, pd[NJ] = {0}, mt = 0, hi = 0, wide = 0; memset(q0, 0, sizeof q0);
    for (int f = 0; f < n; f++) {
      float t = f / 60.0f; KxPose o; kxa_identity(&o); kxa_sample(&LIB, c, k->flags & KXA_STRIDE ? t * k->cycles / k->dur : t, 0, &o); M4 m[NBONES]; pose_mats(&o, piv, piv[B_PELVIS].y / LIB.ref, m);
      float g = 9; for (int j = 0; j < NJ; j++) {
        V3 q = m4_point(m[J[j]], piv[J[j]]); float d = f ? sqrtf((q.x - q0[j].x) * (q.x - q0[j].x) + (q.y - q0[j].y) * (q.y - q0[j].y) + (q.z - q0[j].z) * (q.z - q0[j].z)) : 0; if (f > 1 && fabsf(d - pd[j]) > jerk) { jerk = fabsf(d - pd[j]); jt = t; }
        if (loop && f > 1 && t > k->dur - 1.5f / 60 && fabsf(d - pd[j]) > seam) seam = fabsf(d - pd[j]);
        q0[j] = q; pd[j] = d; if (j == 2 || j == 3) g = fminf(g, q.y - rest);
      }
      low = fminf(low, g); high = fmaxf(high, g);
      float ny = m4_point(m[B_NECK], piv[B_NECK]).y; hi += (q0[0].y > ny || q0[1].y > ny) / (float)n; wide += (fabsf(q0[0].x) > 0.26f || fabsf(q0[1].x) > 0.26f) / (float)n;
      V3 u = v3norm(v3sub(m4_point(m[B_NECK], piv[B_NECK]), m4_point(m[B_PELVIS], piv[B_PELVIS]))); float a = acosf(CLAMP(u.y, -1, 1)) * 57.3f; mt += a / n; if (a > tilt) { tilt = a; tt = t; }
    }
    printf("QA %-14s dl %5.1f szarp %.3f@%.1f szew %.3f skłon śr %4.1f max %4.1f@%.1f stopy %.3f..%.3f ręka wyżej barku %.0f%% rozpostarta %.0f%%%s\n", k->name, k->dur, jerk, jt, seam, mt, tilt, tt, low, high, hi * 100, wide * 100, k->flags & KXA_UPPER ? " góra" : "");
  }
}
void ruch_watch_body(int type, const KxStance *b, HumanAnim *st, const V3 *piv, float x, float z, float yaw, const M4 *m) { /* kx_board: po ustawieniu dłoni i stóp */
  if (!KX_ENV("KX_ANIMDBG")) return; HumanPose p; memset(&p, 0, sizeof p); p.anim = AN_BODY; p.body = b; p.st = st; anim_watch(type, &p, &st->a, piv, x, z, yaw, m, AN_BODY);
}
void human_gesture(HumanAnim *st, int clip, int armsOnly) {
  if (clip < 0) kxa_overlay_stop(&st->a);
  else kxa_overlay(&st->a, &LIB, clip, armsOnly ? M_ARMS : M_UPPER, 1.0f, 0);
}

/* ---------------------------------------------------------------- szmaciana lalka */
enum { P_PEL, P_HL, P_HR, P_NECK, P_SL, P_SR, P_HEAD, P_EL, P_WL, P_ER, P_WR, P_KL, P_AL, P_KR, P_AR, P_N };
static const KxRagDef RAGD = {
  P_N, 33, 17, 4,
  {{B_PELVIS, {0, 0.02f, -0.02f}, 0.070f, 0.55f}, {B_LEG_L, {0, 0, 0}, 0.055f, 0.7f}, {B_LEG_R, {0, 0, 0}, 0.055f, 0.7f}, {B_NECK, {0, 0, -0.01f}, 0.055f, 0.6f}, {B_ARM_L, {0, 0, 0}, 0.045f, 0.8f}, {B_ARM_R, {0, 0, 0}, 0.045f, 0.8f},
   {B_HEAD, {0, 0.065f, 0.012f}, 0.060f, 0.9f}, {B_FORE_L, {0, 0, 0}, 0.028f, 1.4f}, {B_HAND_L, {0, 0, 0}, 0.022f, 1.8f}, {B_FORE_R, {0, 0, 0}, 0.028f, 1.4f}, {B_HAND_R, {0, 0, 0}, 0.022f, 1.8f},
   {B_SHIN_L, {0, 0, 0}, 0.036f, 1.0f}, {B_FOOT_L, {0, 0, 0}, 0.032f, 1.2f}, {B_SHIN_R, {0, 0, 0}, 0.036f, 1.0f}, {B_FOOT_R, {0, 0, 0}, 0.032f, 1.2f}},
  {/* tułów: dwa trójkąty spięte na krzyż; lekko podatny, więc zgina się i skręca */
   {P_HL, P_HR, 1, 1, 1, 0}, {P_PEL, P_HL, 1, 1, 1, 0}, {P_PEL, P_HR, 1, 1, 1, 0}, {P_NECK, P_SL, 1, 1, 1, 0}, {P_NECK, P_SR, 1, 1, 1, 0}, {P_SL, P_SR, 0.95f, 1, 1, 0},
   {P_PEL, P_NECK, 0.90f, 1, 0.9f, 0}, {P_HL, P_SL, 0.80f, 1.04f, 0.8f, 0}, {P_HR, P_SR, 0.80f, 1.04f, 0.8f, 0}, {P_HL, P_SR, 0.86f, 1.06f, 0.7f, 0}, {P_HR, P_SL, 0.86f, 1.06f, 0.7f, 0}, {P_HL, P_NECK, 0.84f, 1.03f, 0.7f, 0}, {P_HR, P_NECK, 0.84f, 1.03f, 0.7f, 0},
   /* głowa */
   {P_NECK, P_HEAD, 1, 1, 1, 0}, {P_HEAD, P_SL, 0.72f, 1.22f, 0.8f, 0.5f}, {P_HEAD, P_SR, 0.72f, 1.22f, 0.8f, 0.5f}, {P_HEAD, P_PEL, 0.80f, 1.02f, 0.5f, 0.35f},
   /* ręce */
   {P_SL, P_EL, 1, 1, 1, 0}, {P_EL, P_WL, 1, 1, 1, 0}, {P_SR, P_ER, 1, 1, 1, 0}, {P_ER, P_WR, 1, 1, 1, 0}, {P_SL, P_WL, 0.36f, 1, 0.9f, 0.25f}, {P_SR, P_WR, 0.36f, 1, 0.9f, 0.25f},
   /* nogi: przez pierwsze pół sekundy mięśnie jeszcze trzymają, kolana uginają się stopniowo */
   {P_HL, P_KL, 1, 1, 1, 0}, {P_KL, P_AL, 1, 1, 1, 0}, {P_HR, P_KR, 1, 1, 1, 0}, {P_KR, P_AR, 1, 1, 1, 0}, {P_HL, P_AL, 0.60f, 1, 0.9f, 0.95f}, {P_HR, P_AR, 0.66f, 1, 0.9f, 0.70f},
   {P_KL, P_KR, 0.45f, 3.4f, 0.8f, 0}, {P_AL, P_AR, 0.45f, 4.6f, 0.8f, 0}, {P_NECK, P_KL, 0.74f, 1.05f, 0.6f, 0.6f}, {P_NECK, P_KR, 0.78f, 1.05f, 0.6f, 0.6f}},
  {{B_PELVIS, P_HL, P_HR, P_NECK, -1}, {B_SPINE, P_PEL, P_NECK, -1, 0}, {B_CHEST, P_SL, P_SR, P_PEL, 1}, {B_NECK, P_NECK, P_HEAD, -1, 2}, {B_HEAD, P_NECK, P_HEAD, -1, 2},
   {B_ARM_L, P_SL, P_EL, -1, 2}, {B_FORE_L, P_EL, P_WL, -1, 5}, {B_HAND_L, P_WL, P_WL, -1, 6}, {B_ARM_R, P_SR, P_ER, -1, 2}, {B_FORE_R, P_ER, P_WR, -1, 8}, {B_HAND_R, P_WR, P_WR, -1, 9},
   {B_LEG_L, P_HL, P_KL, -1, 0}, {B_SHIN_L, P_KL, P_AL, -1, 11}, {B_FOOT_L, P_AL, P_AL, -1, 12}, {B_LEG_R, P_HR, P_KR, -1, 0}, {B_SHIN_R, P_KR, P_AR, -1, 14}, {B_FOOT_R, P_AR, P_AR, -1, 15}},
  {{P_HL, P_KL, P_AL, 0, 1}, {P_HR, P_KR, P_AR, 0, 1}, {P_SL, P_EL, P_WL, 2, -1}, {P_SR, P_ER, P_WR, 2, -1}}};
/* bryły ciała do trafiania: z pozy, która właśnie jest na ekranie, w układzie postaci (stopy w zerze, jednostki świata, obrót yaw już policzony) */
int human_caps(const HumanAnim *st, int type, float yaw, HumCap *o) {
  if (!LIB.nclip || type < 0) return 0;
  float sc; const V3 *piv = human_pivots(type, &sc); M4 b[NBONES], root = m4_roty(yaw); KxPose p;
  if (!kxa_cached(&st->a, &p)) return 0;
  pose_mats(&p, piv, piv[B_PELVIS].y / LIB.ref, b);
  V3 q[P_N]; for (int i = 0; i < P_N; i++) q[i] = m4_point(root, v3mul(m4_point(b[RAGD.p[i].bone], v3add(piv[RAGD.p[i].bone], RAGD.p[i].off)), sc));
  static const struct { uint8_t a, b, part; float r; } C[] = {{P_NECK, P_HEAD, HC_HEAD, 0.050f}, {P_HEAD, P_HEAD, HC_HEAD, 0.066f}, {P_PEL, P_NECK, HC_BODY, 0.082f}, {P_SL, P_SR, HC_BODY, 0.056f}, {P_HL, P_SR, HC_BODY, 0.060f}, {P_HR, P_SL, HC_BODY, 0.060f}, {P_HL, P_HR, HC_BODY, 0.062f},
    {P_SL, P_EL, HC_ARM, 0.034f}, {P_EL, P_WL, HC_ARM, 0.028f}, {P_SR, P_ER, HC_ARM, 0.034f}, {P_ER, P_WR, HC_ARM, 0.028f}, {P_HL, P_KL, HC_LEG, 0.052f}, {P_KL, P_AL, HC_LEG, 0.038f}, {P_HR, P_KR, HC_LEG, 0.052f}, {P_KR, P_AR, HC_LEG, 0.038f}};
  int n = (int)(sizeof C / sizeof C[0]);
  for (int i = 0; i < n; i++) o[i] = (HumCap){q[C[i].a], q[C[i].b], C[i].r * sc, C[i].part};
  return n;
}
#define NRAG 20
static struct { KxRagdoll r; HumanAnim *own; unsigned age; float ox, oz; } RAG[NRAG]; /* ox, oz: środek skali poziomej wnętrza (g_spaceK) */
static unsigned ragAge;

/* lalka liczy się w metrach; świat wnętrza jest w poziomie rozciągnięty g_spaceK razy względem miejsca upadku */
static float to_w(float v, float o) { return o + (v - o) * g_spaceK; }
static float to_m(float v, float o) { return o + (v - o) / g_spaceK; }
static float rag_ground(void *c, float x, float y, float z) { int i = (int)(intptr_t)c; return world_ground_at(to_w(x, RAG[i].ox), y + 0.25f, to_w(z, RAG[i].oz)); }
static int rag_wall(void *c, float *x, float y, float *z, float r) {
  int i = (int)(intptr_t)c; float X = to_w(*x, RAG[i].ox), Z = to_w(*z, RAG[i].oz);
  if (!world_push_out(&X, y, &Z, r)) return 0;
  *x = to_m(X, RAG[i].ox); *z = to_m(Z, RAG[i].oz); return 1;
}

static int rag_of(const HumanAnim *st) { int i = st->rag - 1; return i >= 0 && i < NRAG && RAG[i].own == st && RAG[i].r.on ? i : -1; }
static int rag_new(HumanAnim *st, float x, float z) {
  int i = 0;
  for (int k = 0; k < NRAG; k++) { if (!RAG[k].r.on) { i = k; break; } if (RAG[k].age < RAG[i].age) i = k; }
  if (RAG[i].r.on && RAG[i].own && RAG[i].own->rag == i + 1) RAG[i].own->rag = 0;
  RAG[i].ox = x; RAG[i].oz = z; RAG[i].own = st; RAG[i].age = ++ragAge; st->rag = (short)(i + 1); return i;
}
void ruch_drop_pose(HumanAnim *st, int type, const M4 *bones, const M4 *root, V3 vel, V3 fall) { /* upadek z dowolnej, już policzonej pozy */
  if (!LIB.nclip || type < 0) return;
  int i = rag_of(st); if (i < 0) i = rag_new(st, root->m[12], root->m[14]);
  float sc; const V3 *piv = human_pivots(type, &sc); M4 b[NBONES], r = *root; for (int k = 0; k < NBONES; k++) b[k] = bones[k];
  kxr_start(&RAG[i].r, &RAGD, piv, b, &r, sc, vel); RAG[i].r.fall = fall;
}
void human_drop(HumanAnim *st, int type, float x, float y, float z, float yaw, V3 vel, V3 hit, V3 push) {
  if (!LIB.nclip || type < 0) return; /* bez grafiki (testy) nie ma modeli */
  int i = rag_of(st);
  if (i < 0) {
    i = rag_new(st, x, z);
    float sc; const V3 *piv = human_pivots(type, &sc);
    M4 b[NBONES], root = m4_mul(m4_translate(x, y, z), m4_roty(yaw));
    KxPose o;
    if (!kxa_cached(&st->a, &o)) { HumanStyle s; human_style(type, 0, &s); kxa_identity(&o); if (LIB.nclip) kxa_sample(&LIB, s.idle[0], 0, 0, &o); }
    pose_mats(&o, piv, LIB.nclip ? piv[B_PELVIS].y / LIB.ref : 1, b);
    kxr_start(&RAG[i].r, &RAGD, piv, b, &root, sc, vel);
  }
  { /* przewraca się tam, dokąd pchnęło uderzenie; słabe trafienie: osuwa się w przód albo w tył */
    float l = sqrtf(push.x * push.x + push.z * push.z), vl = sqrtf(vel.x * vel.x + vel.z * vel.z);
    V3 f = l > 0.05f ? v3(push.x / l, 0, push.z / l) : v3(-sinf(yaw), 0, -cosf(yaw));
    if (vl > 1.2f) f = v3norm(v3add(f, v3mul(vel, 0.6f)));
    RAG[i].r.fall = v3mul(f, 3.6f);
  }
  hit.x = to_m(hit.x, RAG[i].ox); hit.z = to_m(hit.z, RAG[i].oz);
  kxr_push(&RAG[i].r, &RAGD, hit, push, 0.42f);
}
int human_dropped(const HumanAnim *st, float *x, float *y, float *z, int *faceUp, float *yaw) {
  int i = rag_of(st);
  if (i < 0) return 0;
  const KxRagdoll *r = &RAG[i].r;
  V3 p = r->p[P_PEL], u = v3sub(r->p[P_NECK], p), sd = v3sub(r->p[P_HL], r->p[P_HR]), f = v3cross(sd, u);
  if (x) *x = to_w(p.x, RAG[i].ox);
  if (y) *y = p.y;
  if (z) *z = to_w(p.z, RAG[i].oz);
  if (faceUp) *faceUp = f.y > 0;
  if (yaw) *yaw = atan2f(u.x, u.z);
  return r->asleep ? 2 : 1;
}
/* leżący (lalka albo ktoś z klipu) przejdzie do klipu clip: postać trafia tam, gdzie pierwsza klatka klipu pokrywa się z ciałem na ziemi,
 * a bieżące ułożenie zostaje zapamiętane jako poza, z której klip przeniknie bez przeskoku */
static int body_pose(HumanAnim *st, int type, float x, float z, float yaw, V3 *pel, V3 *nk, KxPose *p, float *wq, int *up) {
  int i = rag_of(st); float sc; const V3 *piv = human_pivots(type, &sc); float k = piv[B_PELVIS].y / LIB.ref;
  if (i >= 0) {
    const KxRagdoll *r = &RAG[i].r; float w[NBONES][4], inv[4]; char has[NBONES] = {0};
    kxa_identity(p); *pel = r->p[P_PEL]; *nk = r->p[P_NECK]; pel->x = to_w(pel->x, RAG[i].ox); pel->z = to_w(pel->z, RAG[i].oz); nk->x = to_w(nk->x, RAG[i].ox); nk->z = to_w(nk->z, RAG[i].oz);
    for (int b = 0; b < RAGD.nb; b++) { memcpy(w[RAGD.b[b].bone], r->q[b], 16); has[RAGD.b[b].bone] = 1; }
    memcpy(wq, w[B_PELVIS], 16);
    for (int b = 0; b < NBONES; b++) {
      if (!has[b] || b == B_PELVIS) continue;
      const float *q = w[PARENT[b]]; inv[0] = -q[0]; inv[1] = -q[1]; inv[2] = -q[2]; inv[3] = q[3]; kxq_mul(inv, w[b], p->q[b]);
    }
    *up = v3cross(v3sub(r->p[P_HL], r->p[P_HR]), v3sub(r->p[P_NECK], r->p[P_PEL])).y > 0;
    return 1;
  }
  if (!kxa_cached(&st->a, p)) return 0;
  M4 m[NBONES], root = m4_mul(m4_translate(x, 0, z), m4_roty(yaw)); float yq[4], g = world_ground_at(x, W.gy, z);
  pose_mats(p, piv, k, m); V3 a = v3mul(m4_point(m[B_PELVIS], piv[B_PELVIS]), sc), c = v3mul(m4_point(m[B_NECK], piv[B_NECK]), sc);
  a.x *= g_spaceK; a.z *= g_spaceK; c.x *= g_spaceK; c.z *= g_spaceK; *pel = m4_point(root, a); *nk = m4_point(root, c); pel->y += g; nk->y += g;
  kxq_euler(0, yaw, 0, yq); kxq_mul(yq, p->q[B_PELVIS], wq); V3 f = kxq_rot(wq, v3(0, 0, 1)); *up = f.y > 0;
  return 1;
}
int human_rest(HumanAnim *st, int type, int clip, float *x, float *z, float *yaw) {
  if (clip < 0 || clip >= LIB.nclip || type < 0) return -1;
  KxPose b, p; V3 pel, nk; float wq[4], inv[4], yq[4]; int up;
  if (!body_pose(st, type, *x, *z, *yaw, &pel, &nk, &b, wq, &up)) return -1;
  float sc; const V3 *piv = human_pivots(type, &sc); float k = piv[B_PELVIS].y / LIB.ref; M4 m[NBONES];
  kxa_identity(&p); kxa_sample(&LIB, clip, 0, 0, &p); pose_mats(&p, piv, k, m);
  V3 a = m4_point(m[B_PELVIS], piv[B_PELVIS]), c = m4_point(m[B_NECK], piv[B_NECK]); float ra = atan2f(nk.x - pel.x, nk.z - pel.z), dx = c.x - a.x, dz = c.z - a.z, ya;
  if (dx * dx + dz * dz > 0.12f * 0.12f) ya = ra - atan2f(dx, dz); /* klip na leżąco: głowa tam, gdzie leży */
  else ya = up ? ra + PI_F : ra;                                     /* siada albo klęka: przodem tam, gdzie ma nogi (z pleców) albo głowę (z brzucha) */
  if ((nk.x - pel.x) * (nk.x - pel.x) + (nk.z - pel.z) * (nk.z - pel.z) < 0.02f * g_spaceK) ya = dx * dx + dz * dz > 0.12f * 0.12f ? *yaw + PI_F : *yaw; /* siedział: kładzie się do tyłu */
  float cs = cosf(ya), sn = sinf(ya); ya = wrap(ya);
  *yaw = ya; *x = pel.x - (a.x * cs + a.z * sn) * sc * g_spaceK; *z = pel.z - (-a.x * sn + a.z * cs) * sc * g_spaceK;
  kxq_euler(0, ya, 0, yq); inv[0] = -yq[0]; inv[1] = -yq[1]; inv[2] = -yq[2]; inv[3] = yq[3]; kxq_mul(inv, wq, b.q[B_PELVIS]);
  float g = world_ground_at(*x, pel.y, *z); b.root[0] = a.x / k; b.root[1] = ((pel.y - g) / sc - piv[B_PELVIS].y) / k; b.root[2] = a.z / k;
  kxa_set(&st->a, &b, g_time, *x / g_spaceK, *z / g_spaceK, ya);
  int i = rag_of(st); if (i >= 0) { RAG[i].r.on = 0; RAG[i].own = NULL; } st->rag = 0;
  return clip;
}
/* wstawanie: klip dobrany do ułożenia ciała */
int human_rise(HumanAnim *st, int type, float *x, float *z, float *yaw) {
  int up = 1, i = rag_of(st); if (i >= 0) human_dropped(st, NULL, NULL, NULL, &up, NULL); else { KxPose b; V3 a, c; float q[4]; if (!LIB.nclip || type < 0 || !body_pose(st, type, *x, *z, *yaw, &a, &c, &b, q, &up)) { st->rag = 0; return -1; } }
  int c = human_rest(st, type, kxa_find(&LIB, up ? "getup2" : ((uintptr_t)st >> 4) & 1 ? "getup1" : "getup3"), x, z, yaw); if (c < 0) st->rag = 0; return c;
}
/* gdzie jest głowa w pozie, która właśnie jest na ekranie [świat] */
int human_head_at(const HumanAnim *st, int type, float x, float z, float yaw, V3 *o) {
  int i = rag_of(st); if (i >= 0) { *o = RAG[i].r.p[P_HEAD]; o->x = to_w(o->x, RAG[i].ox); o->z = to_w(o->z, RAG[i].oz); return 1; }
  HumCap c[HUMCAPS]; if (!human_caps(st, type, yaw, c)) return 0;
  *o = v3(x + c[1].a.x * g_spaceK, world_ground_at(x, W.gy, z) + c[1].a.y, z + c[1].a.z * g_spaceK); return 1;
}
void humans_physics(float dt) { for (int i = 0; i < NRAG; i++) if (RAG[i].r.on && !RAG[i].r.asleep) { KxrWorld w = {(void *)(intptr_t)i, rag_ground, rag_wall, 5.2f}; kxr_step(&RAG[i].r, &RAGD, &w, dt); } }
void humans_physics_reset(void) { for (int i = 0; i < NRAG; i++) { RAG[i].r.on = 0; RAG[i].own = NULL; } }

int ruch_rag_bones(HumanAnim *st, int type, const V3 *piv, const HumanPose *p, M4 *model, M4 *out) {
  int i = rag_of(st);
  if (i < 0) return 0;
  (void)type;
  const KxRagdoll *r = &RAG[i].r;
  V3 org = r->p[P_PEL];
  *model = m4_mul(m4_translate(to_w(org.x, RAG[i].ox), org.y, to_w(org.z, RAG[i].oz)), m4_mul(r_space(), m4_scale(r->s, r->s, r->s)));
  kxr_bones(r, &RAGD, piv, org, out);
  float lid = 0.62f * CLAMP(r->t * 2 - 0.6f, 0, 1), q[4];
  kxq_euler(lid, 0, 0, q); out[B_LID] = m4_mul(out[B_HEAD], kxq_mat(q, piv[B_LID]));
  kxq_euler(0.09f * CLAMP(r->t * 3, 0, 1), 0, 0, q); out[B_JAW] = m4_mul(out[B_HEAD], kxq_mat(q, piv[B_JAW]));
  out[B_HAIR] = out[B_HEAD]; out[B_GUN] = out[B_FORE_R]; out[B_ROOT] = out[B_PELVIS];
  /* poły i spódnica: między miednicą a udem */
  for (int s = 0; s < 2; s++) {
    int leg = s ? B_LEG_R : B_LEG_L, sk = s ? B_SKIRT_R : B_SKIRT_L;
    float w[4]; kxq_nlerp(r->q[0], r->q[s ? 14 : 11], 0.75f, w);
    M4 m = kxq_mat(w, v3(0, 0, 0)); V3 at = m4_point(out[leg], piv[leg]), e = m4_point(m, piv[sk]);
    m.m[12] = at.x - e.x; m.m[13] = at.y - e.y; m.m[14] = at.z - e.z;
    out[sk] = m;
  }
  (void)p;
  return 1;
}
