/* Części i zniszczenia aut: drzwi, maska i bagażnik na zawiasach, blacha gięta w miejscu uderzenia (r_deform), zderzaki i drzwi, które
 * odpadają jako osobne bryły, stłuczone szyby i reflektory, przebite opony, para, dym, ogień i wybuch, paliwo w baku. */
#include "auta_int.h"
#include "auta_dane.h"
#include "kx_ui.h"
#include "town_int.h"
#include "kx_weather.h"
#include "kx_trail.h"
#include "kx_prof.h"
#include "kx_water.h"
extern KxWeather g_wx;

/* wymiary z modeli: tools/props/auta.py */
const HingeSpec HINGE[VT_N] = HINGE_DATA;
const float FILLER[VT_N][4] = FILLER_DATA;
const CabSpec CAB[VT_N] = CAB_DATA;
const WellSpec GRODZ[VT_N] = GRODZ_DATA;
const DoorSpec DOORP[VT_N] = DOORP_DATA;
const float DESK[VT_N][3] = DESK_DATA;
const char *const CARMESH[VT_N] = {CARMESH_LIST};

typedef struct { GMesh paint, rest, glass; V3 lo, hi; int has; } PartM;
static PartM PM[VT_N][CP_N];
/* wycieraczka: jedna, u góry szyby przed kierowcą, jak w tamtych latach; płaszczyzna szyby dopasowana do siatki: x = q0 + q1*y + q2*|z| */
static struct { float q[3], y, z, len; } WIPE[VT_N];
static GMesh wiperM;
static void glass_plane(int t, const MB *b, V3 lo, V3 hi) {
  double a[3][4] = {{0}}; if (hi.y - lo.y < 0.05f) return;
  for (int i = 0; i < b->n; i++) { const float *p = b->v[i].p; double r[3] = {1, p[1], fabsf(p[2])}; for (int j = 0; j < 3; j++) { for (int k = 0; k < 3; k++) a[j][k] += r[j] * r[k]; a[j][3] += r[j] * p[0]; } }
  for (int j = 0; j < 3; j++) a[j][j] += 1e-6;
  for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if (i != j) { double f = a[i][j] / a[j][j]; for (int k = j; k < 4; k++) a[i][k] -= f * a[j][k]; }
  for (int j = 0; j < 3; j++) WIPE[t].q[j] = (float)(a[j][3] / a[j][j]);
  float w = hi.z - 0.03f; WIPE[t].y = hi.y - 0.003f; WIPE[t].z = CLAMP(CAB[t].z, -w, w); WIPE[t].len = fminf((hi.y - lo.y) * 0.93f, 0.19f);
}
static void wiper_mesh(void) { /* wzdłuż −y, długość 1; x = od szyby na zewnątrz */
  MB b; mb_init(&b); mb_paint(0xFF9A9CA2, L_METAL);
  mb_box(&b, v3(0.0040f, -0.62f, -0.011f), v3(0.0062f, 0.030f, 0.011f)); mb_box(&b, v3(0.0010f, -0.030f, -0.030f), v3(0.0075f, 0.040f, 0.030f)); mb_box(&b, v3(0.0030f, -0.985f, -0.016f), v3(0.0046f, -0.20f, 0.016f));
  mb_paint(0xFF101012, L_LEATHER); mb_box(&b, v3(0.0004f, -1.0f, -0.009f), v3(0.0032f, -0.185f, 0.009f));
  wiperM = gm_upload(&b); mb_free(&b);
}
static float paneWet, paneFlow, wipePh = PI_F / 2; static int wipeOn;
static const float WIPE_AMP = 1.02f, WIPE_V = 4.3f;
/* raz na klatkę: woda na szybach, spływ (pęd powietrza przy szybkiej jeździe go hamuje) i wycieraczka bohatera */
static void panes_tick(void) {
  static float last = -9; float now = (W.time % 360000 + CLAMP(g_alpha, 0, 1)) / 60, gap = now - last, dt = CLAMP(gap, 0, 0.1f); if (last == now) return; last = now;
  float k = fmaxf(g_wx.now.rain, g_wx.now.snow * 0.55f), to = k > 0.02f ? 0.30f + 0.70f * k : 0, sp = drive >= 0 ? fabsf(cars[drive].speed) : 0;
  if (gap < 0 || gap > 2) paneWet = to; /* dawno nie było widać żadnego auta */
  paneWet += (to - paneWet) * (1 - expf(-fminf(gap, 5) * (to > paneWet ? 0.8f : 0.07f))); if (paneWet < 0.01f) paneWet = to;
  paneFlow += dt * fmaxf(0.006f, 0.045f * (0.4f + k) - 0.005f * fmaxf(0, sp - 5)); wipeOn = k > 0.05f;
  if (wipeOn || fabsf(sinf(wipePh)) < 0.985f) wipePh = fmodf(wipePh + dt * WIPE_V, 2 * PI_F);
}
static void pane_wet(const Car *c, const M4 *body, int arm) {
  float ph = wipePh; int i = (int)(c - cars), own = i == drive; RGlassWet w = {paneWet * (1 - 0.35f * CLAMP(fabsf(c->speed) / 13, 0, 1)), paneFlow, WIPE_V, 0, 0, 0, 0, WIPE_AMP};
  if (!own) { w.flow = W.time * 0.0005f + i * 0.37f; if (c->eng > 0 && wipeOn) ph = fmodf(W.time / 60.0f * WIPE_V + i * 1.9f, 2 * PI_F); else ph = PI_F / 2; }
  if (WIPE[c->type].len > 0) { w.front = CAB[c->type].wx - 0.05f;
    w.phase = ph; w.px = WIPE[c->type].z; w.py = WIPE[c->type].y; if (own ? wipeOn : c->eng > 0 && wipeOn) w.len = WIPE[c->type].len;
    if (arm) {
      const float *q = WIPE[c->type].q; float sz = w.px < 0 ? -1 : 1, x = q[0] + q[1] * w.py + q[2] * fabsf(w.px), a = WIPE_AMP * sinf(ph);
      V3 n = v3norm(v3(1, -q[1], -q[2] * sz)), t = v3norm(v3sub(v3(0, 1, 0), v3mul(n, n.y))), r = v3cross(n, t); M4 m = m4_identity(); float L = WIPE[c->type].len;
      V3 y = v3sub(v3mul(t, cosf(a)), v3mul(r, sinf(a))), z = v3add(v3mul(r, cosf(a)), v3mul(t, sinf(a)));
      m.m[0] = n.x; m.m[1] = n.y; m.m[2] = n.z; m.m[4] = y.x * L; m.m[5] = y.y * L; m.m[6] = y.z * L; m.m[8] = z.x * L; m.m[9] = z.y * L; m.m[10] = z.z * L; m.m[12] = x; m.m[13] = w.py; m.m[14] = w.px;
      m = m4_mul(*body, m); r_draw(&wiperM, &m, 0);
    }
  }
  r_glass_wet(S.maps[W.map].interior || paneWet < 0.01f ? NULL : &w);
}
void auto_pane_wet(float v, int seed, int on) { /* krople na zwykłej szybie bez wycieraczki: okna wagonu; po niej r_glass_wet(NULL) */
  if (!on) return; panes_tick(); if (paneWet < 0.01f) return; RGlassWet w; memset(&w, 0, sizeof w); w.wet = paneWet * (0.62f - 0.22f * CLAMP(v / 9, 0, 1)); w.flow = W.time * 0.0005f + seed * 0.37f; r_glass_wet(&w);
}
void auto_glass(const Car *c, const M4 *body) { /* przed szybami auta: krople i wycieraczka; po nich r_glass_wet(NULL) */
  float dx = body->m[12] - g_camPos.x, dz = body->m[14] - g_camPos.z, d2 = dx * dx + dz * dz; if (c->burnt || r_shadow_active() || d2 > 22 * 22) return;
  panes_tick(); pane_wet(c, body, d2 < 13 * 13 && !(c->gone >> CP_GLF & 1));
}
typedef struct { int used, body, type, part, burnt; u32 tint; V3 c; float t; } Debris;
#define NDEBRIS 24
static Debris deb[NDEBRIS];
static struct { float x, y, z, t; } boom[6];
static float rnd01(void) { return (rand() % 1000) / 1000.0f; }

/* ---------------------------------------------------------------- układ auta */
V3 car_to_world(const Car *c, V3 p) {
  KxVehicle *v = kxv(c->veh);
  if (!v) return v3(c->x + fwdx(c->ang) * p.x - fwdz(c->ang) * p.z, c->y + p.y, c->z + fwdz(c->ang) * p.x + fwdx(c->ang) * p.z);
  return kxp_to_world(v->body, v3(p.x, p.y - rideH[c->type], p.z));
}
V3 car_to_local(const Car *c, V3 w) {
  KxVehicle *v = kxv(c->veh);
  if (!v) return v3(0, 0, 0);
  M4 m = kxp_matrix(v->body); V3 d = v3(w.x - m.m[12], w.y - m.m[13], w.z - m.m[14]);
  return v3(d.x * m.m[0] + d.y * m.m[1] + d.z * m.m[2], d.x * m.m[4] + d.y * m.m[5] + d.z * m.m[6] + rideH[c->type], d.x * m.m[8] + d.y * m.m[9] + d.z * m.m[10]);
}

/* ---------------------------------------------------------------- siatki części */
static KxTris *carTri[VT_N];
KxTris *auto_tris(int type) { return carTri[type]; }
void auta_build(void) {
  wiper_mesh(); long tb = 0, tn = 0;
  for (int t = 0; t < VT_N; t++) {
    MB ray; mb_init(&ray);
    for (int p = 0; p < CP_N; p++) {
      PartM *q = &PM[t][p]; GMesh *g[3] = {&q->paint, &q->rest, &q->glass};
      q->lo = v3(9, 9, 9); q->hi = v3(-9, -9, -9);
      for (int k = 0; k < 3; k++) {
        MB b; mb_init(&b); car_part(CARMESH[t], 1 << k, 0xFFFFFFFF, 1u << p, &b);
        for (int i = 0; i < b.n; i++) {
          const float *a = b.v[i].p; q->has = 1;
          q->lo = v3(fminf(q->lo.x, a[0]), fminf(q->lo.y, a[1]), fminf(q->lo.z, a[2])); q->hi = v3(fmaxf(q->hi.x, a[0]), fmaxf(q->hi.y, a[1]), fmaxf(q->hi.z, a[2]));
        }
        if (p == CP_GLF && k == 2) glass_plane(t, &b, q->lo, q->hi);
        *g[k] = gm_upload(&b);
        if (g_render && b.n) { Vert *v = mb_push(&ray, b.n); memcpy(v, b.v, sizeof(Vert) * b.n); for (int i = 0; i < b.n; i++) { int l = (int)(v[i].uv[2] + 0.5f); v[i].uv[2] = p * 8 + (k == 0 ? CM_SHEET : k == 2 ? CM_GLASS : p == CP_ENGINE ? CM_IRON : l == L_TIRE ? CM_RUBBER : l == L_LEATHER || l == L_LEATHER_PALE || l == L_CLOTH || l == L_CARPET || l == L_TWEED || l == L_VELVET ? CM_SOFT : l == L_WOOD || l == L_WOOD_LIGHT || l == L_CRATE ? CM_WOOD : CM_METAL); v[i].flags = 0; } }
        mb_free(&b);
      }
    }
    if (g_render) { carTri[t] = kxtris_build(&ray, 0.12f, NULL); tb += kxtris_bytes(carTri[t]); tn += kxtris_count(carTri[t]); } mb_free(&ray);
  }
  if (KX_ENV("KX_STAT")) fprintf(stderr, "promienie aut: %ld trójkątów, %ld KB\n", tn, tb / 1024);
}
static M4 about(V3 h, M4 r) { return m4_mul(m4_translate(h.x, h.y, h.z), m4_mul(r, m4_translate(-h.x, -h.y, -h.z))); }
M4 auto_part_tf(const Car *c, int part) {
  const HingeSpec *h = &HINGE[c->type];
  switch (part) {
    case CP_HOODL: case CP_HOODR: { /* skrzydła maski: zawias wzdłuż grzbietu */
      float a = c->open[DR_HOOD] * 2.95f * (part == CP_HOODL ? 1 : -1), sl = atan2f(h->hood[3] - h->hood[1], h->hood[2] - h->hood[0]);
      return about(v3(h->hood[0], h->hood[1], 0), m4_mul(m4_rotz(sl), m4_mul(m4_rotx(a), m4_rotz(-sl))));
    }
    case CP_DOORL: return about(v3(h->door[1], 0, -h->door[3]), m4_roty(-c->open[DR_L] * DOOR_ANG));
    case CP_DOORR: return about(v3(h->door[1], 0, h->door[3]), m4_roty(c->open[DR_R] * DOOR_ANG));
    case CP_LID:
      if (car_vanlike(c->type)) return about(v3(h->lid[0], 0, -h->lid[3]), m4_roty(-c->open[DR_TRUNK] * 1.95f));
      if (car_bed(c->type)) return about(v3(h->lid[0], h->lid[1], 0), m4_rotz(c->open[DR_TRUNK] * 1.60f));
      return about(v3(h->lid[0], h->lid[1], 0), m4_rotz(-c->open[DR_TRUNK] * 1.25f));
    case CP_FUEL: { /* klapka wlewu: zawias od przodu */
      const float *f = FILLER[c->type]; return about(v3(f[0] + 0.0305f, 0, f[2] - 0.0065f), m4_roty(-c->open[DR_FUEL] * 2.05f));
    }
    case CP_LID2: return about(v3(h->lid[0], 0, h->lid[3]), m4_roty(c->open[DR_TRUNK] * 1.95f));
  }
  return m4_identity();
}
int auto_split(const Car *c) {
  if (c->gone & (CP_ALL | GB_WINL | GB_WINR)) return 1;
  for (int k = 0; k < DR_N; k++) if (c->open[k] > 0.004f) return 1;
  return 0;
}
static void part_draw(const Car *c, int p, const M4 *m, u32 tint) {
  const PartM *q = &PM[c->type][p];
  if (!q->has) return;
  r_draw(&q->paint, m, tint);
  r_draw(&q->rest, m, c->burnt ? 0xFF4A4440 : 0);
  if (!c->burnt && !(p == CP_DOORL && (c->gone & GB_WINL)) && !(p == CP_DOORR && (c->gone & GB_WINR))) r_draw_glass(&q->glass, m, 0x24FFFFFF);
}
void auto_draw(Car *c, const M4 *body, u32 tint) {
  auto_glass(c, body);
  r_deform(c->dent, c->ndent);
  for (int p = 0; p < CP_N; p++) {
    if (c->gone >> p & 1) continue;
    if (p == CP_ENGINE && c->type != VT_SPECIAL && c->open[DR_HOOD] < 0.02f && !(c->gone & (1u << CP_HOODL | 1u << CP_HOODR))) continue;
    if (p == CP_BAY && c->open[DR_TRUNK] < 0.02f && !(c->gone & (1u << CP_LID | 1u << CP_LID2))) continue;
    M4 m = m4_mul(*body, auto_part_tf(c, p));
    if (p == CP_ENGINE || p == CP_BAY) r_deform(NULL, 0);
    part_draw(c, p, &m, tint);
    if (p == CP_ENGINE || p == CP_BAY) r_deform(c->dent, c->ndent);
  }
  r_deform(NULL, 0); r_glass_wet(NULL);
}

/* ---------------------------------------------------------------- urwane części: osobne bryły */
/* opony: ślady na jezdni, koleiny w śniegu i na trawie, dym i pył spod kół; te same cząstki niosą parę i dym spod maski (smoke_update) */
#define NDUST 200
static struct { V3 p, v; float t, life, size, a, c, g; } dust[NDUST]; /* g: ciężar (woda spada, kurz się unosi) */
static int dustN;
static void dust_add(V3 p, V3 v, float life, float size, float a, float c) { int k = dustN++ % NDUST; dust[k].p = p; dust[k].v = v; dust[k].t = 0.001f; dust[k].life = life; dust[k].size = size; dust[k].a = a; dust[k].c = c; dust[k].g = 0; }
static void water_add(V3 p, V3 v, float life, float size, float a, float c) { int k = dustN % NDUST; dust_add(p, v, life, size, a, c); dust[k].g = 4.2f; }
/* woda: korona rozbryzgu rozchodzi się na boki i opada; drobna mgiełka zostaje */
void splash_at(float x, float y, float z, float vx, float vz, float k) {
  int n = 3 + (int)(k * 9); if (n > 9) n = 9;
  for (int q = 0; q < n; q++) { float a = 6.2832f * (q + rnd01()) / n, s = (0.35f + 0.75f * rnd01()) * (0.5f + k); water_add(v3(x + cosf(a) * 0.05f, y, z + sinf(a) * 0.05f), v3(vx + cosf(a) * s, (0.55f + 0.8f * rnd01()) * (0.45f + k), vz + sinf(a) * s), 0.30f + 0.22f * k, 0.022f + 0.050f * k, 0.30f + 0.2f * k, 0.62f); }
}
int car_roofless(int i) { return i >= 0 && i < ncars && car_open(cars[i].type); }
static void wheel_water(int i, Car *c, KxBody *b, int k, V3 w, float sp, float wet) {
  static unsigned char in[MAXCARS][4]; float p = wet > 0.2f && w.y < 0.4f ? r_puddle_at(w.x, w.z) : 0; static int cisza[MAXCARS]; if (sp < 1.2f || wet < 0.2f) { in[i][k] = 0; return; }
  float side = k & 1 ? 1 : -1, rx = -fwdz(c->ang) * side, rz = fwdx(c->ang) * side, f = fminf(1, sp / 13), bx = b->v.x, bz = b->v.z; int now = p > (in[i][k] ? 0.16f : 0.38f); /* brzeg kałuży faluje: wyjazd liczy się dopiero na suchym */
  if (now && !in[i][k]) { /* wjazd w kałużę: chlust na bok */
    float d = sqrtf((w.x - W.px) * (w.x - W.px) + (w.z - W.pz) * (w.z - W.pz)); static int last = -99; /* jeden chlust na wjazd osi, cichy przy wolnej jeździe; w swoim aucie słychać go spod podłogi */
    if (sp > 2.5f && k < 2 && d < 26 && (W.time - cisza[i] > 38 || W.time < cisza[i]) && (W.time - last > 7 || W.time < last)) { last = cisza[i] = W.time; float g = (0.12f + 0.88f * f * f) * (i == car_player() ? 0.62f : 1 / (1 + 0.22f * d)), l = fmaxf(d, 0.5f); sfx_play_pan(SFX_PUDDLE, g, CLAMP(((w.x - W.px) * -cosf(W.yaw) + (w.z - W.pz) * sinf(W.yaw)) / l * 0.7f, -0.7f, 0.7f)); }
    for (int q = 0; q < 3 + (int)(f * 5); q++) { float r = rnd01(), s = (0.6f + 2.2f * f) * (0.5f + 0.7f * r); water_add(w, v3(bx * 0.42f + rx * s, 0.35f + (0.5f + 1.1f * f) * rnd01(), bz * 0.42f + rz * s), 0.34f + 0.22f * f, 0.05f + 0.07f * f, 0.26f + 0.16f * f, 0.58f); }
  } else if (now && (W.time + k) % 2 == 0) { float r = rnd01(), s = (0.4f + 1.8f * f) * (0.5f + 0.7f * r); water_add(w, v3(bx * 0.45f + rx * s, 0.25f + 1.0f * f * rnd01(), bz * 0.45f + rz * s), 0.32f + 0.2f * f, 0.04f + 0.06f * f, 0.18f + 0.18f * f, 0.55f); }
  in[i][k] = (unsigned char)now;
  if (k >= 2 && sp > 3.5f && (W.time + k * 2 + i) % (sp > 8 ? 3 : 5) == 0) dust_add(v3(w.x, w.y + 0.03f, w.z), v3(bx * 0.40f + (rnd01() - 0.5f) * 0.5f, 0.35f + 0.35f * f, bz * 0.40f + (rnd01() - 0.5f) * 0.5f), 0.50f + 0.25f * f, 0.09f + 0.07f * f, wet * (0.05f + 0.13f * f), 0.50f); /* mgiełka za kołami */
}
static void tyres_update(int i, Car *c, KxVehicle *v, float dt) {
  static const float RUB[3] = {0.012f, 0.012f, 0.013f}, MUD[3] = {0.050f, 0.036f, 0.022f}, SLUSH[3] = {0.10f, 0.105f, 0.115f};
  float dx = c->x - W.px, dz = c->z - W.pz, sp = fabsf(c->speed), wet = CLAMP(g_wx.wet, 0, 1), snow = CLAMP(g_wx.snow * 1.6f, 0, 1); int near_ = dx * dx + dz * dz < 34 * 34;
  if (!near_ || S.maps[W.map].interior) { for (int k = 0; k < 4; k++) kxtr_add(i * 4 + k, v3(0, 0, 0), v3(0, 0, 0), 0, RUB); return; }
  KxBody *b = kxp_body(v->body); if (b->sleeping) return;
  (void)dt;
  for (int k = 0; k < 4; k++) {
    float sl = v->slip[k], soft = v->surfRoll[k] > 1.9f ? 1 : 0, a; const float *col;
    if (soft) { a = (0.10f + 0.20f * wet) * CLAMP(sp * 0.4f, 0, 1) + sl * 0.45f; col = MUD; }
    else if (snow > 0.12f) { a = snow * 0.5f * CLAMP(sp * 0.5f, 0, 1) + sl * 0.3f; col = SLUSH; }
    else { a = CLAMP((sl - 0.22f) * 1.2f, 0, 0.88f) * (1 - 0.7f * wet); col = RUB; }
    if (!v->ground[k]) a = 0;
    V3 w = kxp_to_world(v->body, v3(v->mount[k].x, 0, v->mount[k].z)), s = kxp_dir(v->body, v3(0, 0, VS[c->type].wr * 0.20f)); w.y = world_ground_at(w.x, w.y, w.z) + 0.006f; s.y = 0;
    kxtr_add(i * 4 + k, w, s, a, col);
    if (v->ground[k] && !soft) wheel_water(i, c, b, k, w, sp, wet);
    if (sl > 0.4f && (W.time + k * 3 + i) % (soft ? 5 : 4) == 0) {
      float r1 = rnd01() - 0.5f, r2 = rnd01() - 0.5f; V3 vv = v3(b->v.x * 0.25f + r1 * 0.6f, 0.35f + 0.3f * rnd01(), b->v.z * 0.25f + r2 * 0.6f);
      if (soft) dust_add(w, vv, 0.9f, 0.20f, 0.34f * sl * (1 - 0.8f * wet), 0.16f); else if (wet > 0.5f || snow > 0.2f) dust_add(w, v3(vv.x * 1.5f, 0.9f, vv.z * 1.5f), 0.45f, 0.13f, 0.26f, 0.45f); else dust_add(w, vv, 1.2f, 0.14f, 0.20f * sl * sl, 0.62f);
    } else if (soft && sp > 4 && wet < 0.4f && k >= 2 && (W.time + k * 5 + i) % 7 == 0) dust_add(w, v3(b->v.x * 0.1f, 0.25f, b->v.z * 0.1f), 1.3f, 0.18f, fminf(0.22f, sp * 0.02f), 0.24f);
  }
}
void tyres_draw(void) {
  if (r_shadow_active()) return;
  kxtr_draw(46); liscie_draw();
  float day = 0.10f + 0.90f * (1 - g_nightK); const Car *me = drive >= 0 && crew_fpp() ? &cars[drive] : NULL; float wx = 0, roof = 0;
  if (me) { wx = DESK[me->type][0] + 0.075f * DESK[me->type][2]; roof = car_heavy(me->type) ? 1.10f : 0.90f; }
  for (int k = 0; k < NDUST; k++) if (dust[k].t > 0) {
    float u = dust[k].t / dust[k].life, c = dust[k].c * day, sz = dust[k].size * (1 + (dust[k].g > 0 ? 1.7f : 2.6f) * u), a = dust[k].a * (1 - u) * fminf(1, dust[k].t * 14); V3 p = dust[k].p;
    if (me) { /* z fotela kierowcy: kłąb za szybą opływa auto, zamiast wlatywać do środka */
      float dx = p.x - me->x, dz = p.z - me->z, fx = fwdx(me->ang), fz = fwdz(me->ang), lx = dx * fx + dz * fz, lz = dz * fx - dx * fz;
      if (lx > -1.4f && fabsf(lz) < 0.40f + sz * 0.6f && p.y - me->y < roof + sz * 0.6f) a *= CLAMP((lx - wx - sz * 0.35f) / 0.10f, 0, 1);
    }
    if (a > 0.004f) r_puff_seed(p.x, p.y + 0.06f, p.z, sz, c, c, c * 1.01f, a, k * 0.381966f);
  }
}
/* Stan silnika widać spod maski: 1 smużka pary z korka chłodnicy, 2 gęsta para spod maski, 3 ciemny dym, 4 czarny dym z ogniem; dalej pożar. */
int car_smoke_stage(const Car *c) { return c->burnt || c->fireT > 0 ? 0 : c->hp >= 60 ? 0 : c->hp >= 45 ? 1 : c->hp >= 28 ? 2 : c->hp >= 12 ? 3 : 4; }
static void smoke_update(int i, Car *c, KxVehicle *v, float dt) {
  static const struct { float rate, size, life, a, c, up; } ST[5] = {{0}, {8, 0.050f, 0.9f, 0.26f, 0.80f, 1.00f}, {19, 0.080f, 1.4f, 0.32f, 0.74f, 0.85f}, {30, 0.120f, 1.9f, 0.72f, 0.085f, 0.80f}, {42, 0.135f, 2.1f, 0.95f, 0.012f, 0.95f}};
  float dx = c->x - W.px, dz = c->z - W.pz, d2 = dx * dx + dz * dz, sp = fabsf(c->speed); int run = v->on == 2 || c->ai; if (d2 > 46 * 46) return;
  const HingeSpec *h = &HINGE[c->type]; V3 bv = kxp_body(v->body)->v;
  int was = c->was; c->was = v->on; /* rozruch: kłąb z rury wydechowej, w zużytym silniku siwy i większy */
  if (was == 1 && v->on == 2 && !S.maps[W.map].interior) for (int k = 0; k < 5; k++) { V3 p = car_to_world(c, v3(-VS[c->type].L - 0.02f, 0.17f, 0.18f)); float q = 0.25f + 0.25f * rnd01(); dust_add(p, v3(-fwdx(c->ang) * (0.5f + 0.5f * rnd01()) + (rnd01() - 0.5f) * 0.3f, 0.12f + 0.2f * rnd01(), -fwdz(c->ang) * (0.5f + 0.5f * rnd01()) + (rnd01() - 0.5f) * 0.3f), 1.1f + rnd01() * 0.6f, 0.07f, 0.30f + q * 0.3f, c->hp < 60 ? 0.22f : 0.42f); }
  int st = car_smoke_stage(c); if (!st || (c->flood > 0.05f && c->y < -0.3f) || (!run && st < 3 && c->heat < 130)) return;
  float k = (run ? 1 : st < 3 ? 0.4f : c->heat > 120 ? 0.75f : 0.45f) * (d2 > 24 * 24 ? 0.5f : 1); c->smk -= dt * (ST[st].rate + sp * (st > 1 ? 2.2f : 1.2f)) * k;
  for (int g = 0; c->smk < 0 && g < 4; g++) {
    c->smk += 1; float r = rnd01(), q = rnd01(), sd = r < 0.5f ? -1 : 1, hx = h->hood[2] - h->hood[0], y = h->hood[1]; V3 o; float up = ST[st].up * (0.75f + 0.5f * q), side = 0;
    if (st == 1 || (st == 2 && q < 0.4f)) { o = v3(h->hood[2] - 0.015f, y + 0.035f, (r - 0.5f) * 0.02f); up *= 1.25f; } /* syczy korek chłodnicy */
    else if (q < 0.65f) { o = v3(h->hood[0] + hx * rnd01(), y - 0.015f, sd * 0.13f); side = sd * 0.25f; } /* szpary maski */
    else { o = v3(h->hood[0] + hx * (0.15f + 0.6f * rnd01()), y - 0.11f, sd * 0.20f); side = sd * 0.40f; up *= 0.7f; } /* żaluzje na bokach */
    V3 p = car_to_world(c, o); float fz = fwdz(c->ang), fx = fwdx(c->ang), j = 0.22f, keep = 0.45f;
    dust_add(p, v3(bv.x * keep - fz * side + (rnd01() - 0.5f) * j, bv.y * 0.3f + up, bv.z * keep + fx * side + (rnd01() - 0.5f) * j), ST[st].life * (0.75f + 0.5f * rnd01()), ST[st].size * (0.8f + 0.4f * q), ST[st].a, ST[st].c * (0.85f + 0.3f * r));
  }
}
static void dust_update(float dt) {
  for (int k = 0; k < NDUST; k++) if (dust[k].t > 0) { dust[k].t += dt; if (dust[k].t >= dust[k].life || (dust[k].p.y < -0.45f && S.maps[W.map].city && kxwa_sd(dust[k].p.x, dust[k].p.z) > 0)) { dust[k].t = 0; continue; } float q = 1 - 1.6f * dt; dust[k].v = v3(dust[k].v.x * q + g_wx.now.wind * dt * 0.5f, dust[k].v.y * q - dust[k].g * dt, dust[k].v.z * q); dust[k].p = v3add(dust[k].p, v3mul(dust[k].v, dt)); }
  kxtr_update(dt, 0.004f + 0.05f * g_wx.now.rain + 0.04f * g_wx.now.snow);
}
void auto_reset(void) { kxtr_clear(); memset(dust, 0, sizeof dust); memset(deb, 0, sizeof deb); memset(boom, 0, sizeof boom); }
static void deb_free(Debris *d) { if (d->used) kxp_remove(d->body); d->used = 0; }
void auto_part_off(int i, int part, V3 push) {
  Car *c = &cars[i]; KxVehicle *v = kxv(c->veh); const PartM *q = &PM[c->type][part];
  if (c->gone >> part & 1 || !v || !q->has) return;
  M4 tf = auto_part_tf(c, part);
  V3 mid = v3((q->lo.x + q->hi.x) / 2, (q->lo.y + q->hi.y) / 2, (q->lo.z + q->hi.z) / 2), he = v3((q->hi.x - q->lo.x) / 2, (q->hi.y - q->lo.y) / 2, (q->hi.z - q->lo.z) / 2), w = car_to_world(c, m4_point(tf, mid));
  c->gone |= 1u << part;
  Debris *d = &deb[0]; float old = -1;
  for (int k = 0; k < NDEBRIS; k++) { if (!deb[k].used) { d = &deb[k]; break; } if (deb[k].t > old) { old = deb[k].t; d = &deb[k]; } }
  deb_free(d);
  int b = kxp_box(w, v3(fmaxf(he.x, 0.03f), fmaxf(he.y, 0.03f), fmaxf(he.z, 0.03f)), part == CP_BUMPF || part == CP_BUMPR ? 14 : 24, 0);
  if (b < 0) return;
  KxBody *B = kxp_body(b), *C = kxp_body(v->body); V3 pv = kxp_point_vel(v->body, w);
  memcpy(B->q, C->q, sizeof B->q); B->noCollide = C->noCollide; B->fric = 0.7f;
  B->v = v3add(pv, v3(push.x + (rnd01() - 0.5f) * 0.8f, push.y + 0.7f + rnd01(), push.z + (rnd01() - 0.5f) * 0.8f));
  B->w = v3((rnd01() - 0.5f) * 7, (rnd01() - 0.5f) * 7, (rnd01() - 0.5f) * 7);
  *d = (Debris){1, b, c->type, part, c->burnt, car_tint(c), mid, 0};
}
static void debris_update(float dt) {
  for (int k = 0; k < NDEBRIS; k++) {
    Debris *d = &deb[k];
    if (!d->used) continue;
    KxBody *b = kxp_body(d->body);
    if (!b) { d->used = 0; continue; }
    d->t += dt;
    float dx = b->p.x - W.px, dz = b->p.z - W.pz, d2 = dx * dx + dz * dz;
    if (b->p.y < -5 || d2 > 60 * 60 || (d->t > 25 && d2 > 14 * 14 && !r_visible_sphere(b->p.x, b->p.y, b->p.z, 0.6f)) || d->t > 240) deb_free(d);
  }
}
void auto_debris_draw(void) {
  for (int k = 0; k < NDEBRIS; k++) {
    Debris *d = &deb[k];
    KxBody *b = d->used ? kxp_body(d->body) : NULL;
    if (!b || !r_visible_sphere(b->p.x, b->p.y, b->p.z, 0.8f)) continue;
    M4 m = m4_mul(kxp_matrix(d->body), m4_translate(-d->c.x, -d->c.y, -d->c.z)); const PartM *q = &PM[d->type][d->part];
    r_draw(&q->paint, &m, d->tint); r_draw(&q->rest, &m, d->burnt ? 0xFF4A4440 : 0);
  }
  if (r_shadow_active()) return;
  for (int k = 0; k < 6; k++) { /* wybuch: błysk, kula ognia, pióropusz dymu, iskry */
    float t = boom[k].t;
    if (t <= 0 || t > 5) continue;
    float x = boom[k].x, y = boom[k].y, z = boom[k].z;
    if (t < 0.25f) r_glow(x, y + 0.6f, z, 7 - t * 12, 5 * (1 - t * 4), 3.6f * (1 - t * 4), 1.9f * (1 - t * 4));
    for (int i = 0; i < 16; i++) {
      float a = i * 2.399f, u = i / 16.0f, r = (0.25f + 1.25f * u) * fminf(1, t * 4.5f), h = 0.35f + u * 0.9f + t * (0.9f + 0.8f * u);
      if (t < 0.9f) { float f = (1 - t / 0.9f) * (0.6f + 0.4f * sinf(i * 7.0f + t * 30)); r_glow(x + cosf(a) * r, y + h * 0.8f, z + sinf(a) * r, 1.0f + 0.9f * t, 2.6f * f, 1.0f * f, 0.22f * f); }
      float s = 0.10f + 0.03f * (i % 3), al = 0.62f * fminf(1, t * 5) * CLAMP(1 - (t - 1.2f) / 3.6f, 0, 1);
      r_puff(x + cosf(a) * r * 1.2f, y + h * 1.25f, z + sinf(a) * r * 1.2f, 0.7f + t * 0.42f, s, s * 0.94f, s * 0.88f, al);
      if (t < 1.1f) { float vy = 3.5f + 2.5f * sinf(i * 3.1f), py = vy * t - 2.6f * t * t; if (py > -0.5f) r_glow(x + cosf(a * 1.7f) * t * (2.5f + 2 * u), y + 0.5f + py, z + sinf(a * 1.7f) * t * (2.5f + 2 * u), 0.10f, 2.4f, 1.3f, 0.4f); }
    }
  }
}

/* ---------------------------------------------------------------- uszkodzenia */
void auto_init(Car *c) {
  unsigned h = (unsigned)((int)(c->x * 7) * 73856093 ^ (int)(c->z * 5) * 19349663 ^ c->type * 83492791 ^ c->col * 977);
  h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
  c->fuel = 28 + h % 68; c->eng = c->ai ? 1 : 0;
  c->locked = !c->ai && !c->keep && (h >> 8) % 100 < (c->type == VT_POLICE || car_rich(c->type) ? 100 : car_work(c->type) && c->type != VT_VAN ? 35 : c->type == VT_TUDOR ? 25 : 60);
  c->keys = c->ai || c->keep || (!c->locked && (h >> 16) % 100 < 22);
}
void auto_fix(Car *c, int body) {
  c->hp = 100; c->flood = 0; c->fireT = 0; c->burnt = 0; c->flat = 0;
  if (body) { c->gone = c->loose = 0; c->ndent = 0; for (int k = 0; k < DR_N; k++) c->openTo[k] = 0; }
}
void auto_open(Car *c, int dr, float to) { c->openTo[dr] = to; if (to > 0) c->loose &= ~(1u << dr); }
float auto_power(const Car *c) {
  if (c->hp <= 0 || c->burnt || c->flood > 0.06f || c->fuel <= 0.01f || c->eng < 1 || (c == &cars[drive < 0 ? 0 : drive] && drive >= 0 && station_filling())) return 0;
  float k = c->hp >= 55 ? 1 : 0.55f + 0.45f * c->hp / 55;
  if (c->hp < 32 && fmodf(W.time * (1.7f / 60) + c->hp, 1.0f) < 0.16f) k *= 0.15f; /* gubi zapłon */
  if (c->fuel < 3 && fmodf(W.time * (1.1f / 60), 1.0f) < 0.3f) k *= 0.2f;          /* dławi się resztką paliwa */
  return k;
}
static void dent_add(Car *c, V3 p, V3 d, float r, float rough) {
  float bd = 1e9f; int b = -1;
  for (int k = 0; k < c->ndent; k++) { float dx = c->dent[k].x - p.x, dy = c->dent[k].y - p.y, dz = c->dent[k].z - p.z, q = dx * dx + dy * dy + dz * dz; if (q < bd) { bd = q; b = k; } }
  if (b >= 0 && (bd < 0.16f * 0.16f || c->ndent >= R_MAXDENT)) { /* to samo miejsce: głębiej */
    RDent *q = &c->dent[b]; float l;
    q->dx += d.x * 0.6f; q->dy += d.y * 0.6f; q->dz += d.z * 0.6f; q->r = fminf(0.62f, fmaxf(q->r, r) + 0.02f); q->rough = fminf(0.8f, q->rough + rough * 0.4f);
    l = sqrtf(q->dx * q->dx + q->dy * q->dy + q->dz * q->dz);
    if (l > 0.26f) { q->dx *= 0.26f / l; q->dy *= 0.26f / l; q->dz *= 0.26f / l; }
    return;
  }
  c->dent[c->ndent++] = (RDent){p.x, p.y, p.z, r, d.x, d.y, d.z, rough};
}
static void crack(Car *c, unsigned bit) { if (!(c->gone & bit)) { c->gone |= bit; float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz)); if (d < 40) sfx_play_at(SFX_GLASS, d); } }
static int chance(float k) { return rnd01() < k; }
void auto_hit(int i, V3 wp, float dv) {
  Car *c = &cars[i];
  float L = VS[c->type].L, Wd = VS[c->type].W;
  V3 p = car_to_local(c, wp);
  int end = fabsf(p.x) / L > fabsf(p.z) / Wd, front = p.x > 0, left = p.z < 0;
  float depth = CLAMP((dv - 1.6f) * 0.030f, 0.012f, 0.20f);
  p.x = CLAMP(p.x, -L, L); p.z = CLAMP(p.z, -Wd, Wd); p.y = CLAMP(p.y + 0.12f, 0.30f, 0.52f);
  if (end) dent_add(c, v3((front ? 1 : -1) * (L - 0.04f), p.y, p.z * 0.8f), v3((front ? -1 : 1) * depth, -depth * 0.12f, -p.z * depth * 0.4f), 0.34f + depth, CLAMP(dv * 0.05f, 0.08f, 0.45f));
  else dent_add(c, v3(p.x, p.y + 0.04f, (left ? -1 : 1) * (Wd - 0.05f)), v3(0, 0, (left ? 1 : -1) * depth * 0.8f), 0.30f + depth, CLAMP(dv * 0.045f, 0.08f, 0.4f));
  c->hp = fmaxf(0, c->hp - dv * (end ? front ? 3.0f : 1.1f : 1.6f));
  V3 out = v3(0, 0, 0);
  { float s = end ? (front ? 1 : -1) : 0, q = end ? 0 : (left ? -1 : 1); out = v3((fwdx(c->ang) * s - fwdz(c->ang) * q) * 1.4f, 0.4f, (fwdz(c->ang) * s + fwdx(c->ang) * q) * 1.4f); }
  if (end && front) {
    if (dv > 2.6f) c->gone |= p.z < 0.12f && chance(0.7f) ? GB_LAMPL : 0;
    if (dv > 2.6f) c->gone |= p.z > -0.12f && chance(0.7f) ? GB_LAMPR : 0;
    if (dv > 3.8f && chance((dv - 3.0f) * 0.22f)) auto_part_off(i, CP_BUMPF, out);
    if (dv > 4.6f) { if (chance(0.7f)) c->loose |= 1u << DR_HOOD; if (dv > 6.5f && chance(0.35f)) { auto_part_off(i, chance(0.5f) ? CP_HOODL : CP_HOODR, v3(-out.x, 2.2f, -out.z)); } }
    if (dv > 5.2f && chance(0.6f)) crack(c, 1u << CP_GLF);
  } else if (end) {
    if (dv > 3.4f && chance((dv - 2.6f) * 0.24f)) auto_part_off(i, CP_BUMPR, out);
    if (dv > 4.2f && chance(0.7f)) c->loose |= 1u << DR_TRUNK;
    if (dv > 4.0f && chance(0.6f)) crack(c, 1u << CP_GLB);
    if (dv > 7.0f && chance(0.4f)) auto_part_off(i, CP_LID, out);
  } else {
    int dr = left ? DR_L : DR_R, dp = left ? CP_DOORL : CP_DOORR;
    if (dv > 3.0f && chance(0.6f)) crack(c, left ? GB_WINL : GB_WINR);
    if (dv > 3.6f && chance(0.6f)) crack(c, 1u << (left ? CP_GLL : CP_GLR));
    if (dv > 4.4f && !(c->gone >> dp & 1)) { if (dv > 7.2f && chance(0.6f)) auto_part_off(i, dp, out); else if (chance(0.7f)) c->loose |= 1u << dr; }
  }
  if (dv > 9.5f && c->hp < 40 && end && front && chance(0.35f) && !c->fireT && !c->burnt) c->fireT = 0.01f;
}
/* cios łomem, łokciem albo kulą: pojedyncza szyba */
void cars_glass(int i, int which) { static const unsigned B[6] = {1u << CP_GLF, GB_WINL, GB_WINR, 1u << CP_GLL, 1u << CP_GLR, 1u << CP_GLB}; if (i >= 0 && i < ncars) crack(&cars[i], B[CLAMP(which, 0, 5)]); }

void cars_explode(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  if (c->burnt || !v) return;
  float pd = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
  c->burnt = 1; c->hp = 0; c->fireT = 0.01f; c->fuel = 0; c->gone |= 1u << CP_GLF | 1u << CP_GLL | 1u << CP_GLR | 1u << CP_GLB | GB_WINL | GB_WINR | GB_LAMPL | GB_LAMPR;
  sfx_play_at(SFX_EXPLOSION, pd * 0.4f);
  if (pd < 26) gfx_shake((int)(20 - pd * 0.6f));
  int k = 0; while (k < 5 && boom[k].t > 0 && boom[k].t < 5) k++;
  boom[k].x = c->x; boom[k].y = c->y; boom[k].z = c->z; boom[k].t = 0.001f;
  KxBody *b = kxp_body(v->body); b->sleeping = 0;
  b->v.y += 2.6f; b->w.z += (rnd01() - 0.5f) * 3; b->w.x += (rnd01() - 0.5f) * 3;
  static const int P[] = {CP_HOODL, CP_HOODR, CP_DOORL, CP_DOORR, CP_LID, CP_LID2, CP_BUMPF, CP_BUMPR};
  for (int q = 0; q < 8; q++) if (chance(0.72f)) auto_part_off(i, P[q], v3((rnd01() - 0.5f) * 6, 2.0f + rnd01() * 3, (rnd01() - 0.5f) * 6));
  for (int q = 0; q < 4; q++) dent_add(c, v3((rnd01() * 2 - 1) * 0.8f, 0.5f + rnd01() * 0.25f, (rnd01() * 2 - 1) * 0.35f), v3(0, -0.04f - rnd01() * 0.07f, 0), 0.4f, 0.5f);
  for (int j = 0; j < ncars; j++) { /* fala uderzeniowa: sąsiednie auta */
    Car *o = &cars[j]; float dx = o->x - c->x, dz = o->z - c->z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
    KxVehicle *ov = o->alive ? kxv(o->veh) : NULL;
    if (j == i || !ov || d > 4.5f) continue;
    float f = 1 - d / 4.5f;
    kxp_wake(ov->body); kxp_impulse(ov->body, kxp_body(ov->body)->p, v3(dx / d * f * VMASS[o->type] * 2.6f, f * VMASS[o->type] * 1.1f, dz / d * f * VMASS[o->type] * 2.6f));
    o->hp = fmaxf(0, o->hp - 70 * f); crack(o, 1u << CP_GLF); if (f > 0.5f && !o->mis && j != drive && !o->fireT && !o->burnt && chance(0.4f)) o->fireT = 4;
  }
  for (int e = 0; e < W.n; e++) { Ent *q = &W.ents[e]; float dx = q->x - c->x, dz = q->z - c->z, d = sqrtf(dx * dx + dz * dz); if (q->vis && !q->dead && q->d->type == ENT_MOB && d < 3.6f) combat_damage_ent(q, (int)(130 * (1 - d / 3.6f)) + 10); }
  streetlife_blast(c->x, c->z, 3.4f);
  if (pd < 4.2f && !g_autoplay) world_hurt_player(i == drive ? 75 : (int)(85 * (1 - pd / 4.2f)));
  if (i == drive) cars_force_out();
}

/* kula w auto: p i dir w jego układzie, part = CP_*, mat = CM_*, e = energia oddana (0..1), dmg = siła naboju. Zwraca 1, gdy szyba się rozsypała */
int auto_shot(int i, V3 p, V3 dir, int part, int mat, float e, float dmg) {
  Car *c = &cars[i]; const HingeSpec *h = &HINGE[c->type]; float L = VS[c->type].L; KxVehicle *v = kxv(c->veh);
  if (v) kxp_wake(v->body);
  if (c->mis == 2) c->hp = fmaxf(0, c->hp - dmg * e * 0.42f); /* ścigany w misji: każde trafienie w wóz się liczy */
  if (mat == CM_RUBBER) {
    int w = (p.x > 0 ? 0 : 2) + (p.z > 0); if (!(c->flat >> w & 1) && e > 0.05f) { c->flat |= 1 << w; sfx_play_at(SFX_TICK, 1); if (i == drive) { sfx_play(SFX_SWING); ui_toast("Przestrzelili oponę!"); } }
    return 0;
  }
  if (mat == CM_GLASS) {
    unsigned b = part == CP_DOORL ? GB_WINL : part == CP_DOORR ? GB_WINR : 1u << part; float k = part == CP_GLF ? 0.16f : 0.42f;
    if (chance(k * (dmg > 25 ? 1.3f : 0.8f))) { crack(c, b); return 1; }
    return 0;
  }
  if (mat == CM_IRON || (p.x > h->hood[0] + 0.04f && p.y < h->hood[1] + 0.03f && dir.x * p.x < 0.5f)) { /* pod maską: chłodnica, przewody, blok */
    c->hp = fmaxf(0, c->hp - dmg * e * (mat == CM_IRON ? 0.17f : 0.06f)); if (c->hp <= 0 && !c->fireT && !c->burnt && chance(0.12f)) c->fireT = 0.01f;
  } else c->hp = fmaxf(0, c->hp - dmg * e * 0.022f);
  if (mat == CM_SHEET) dent_add(c, p, v3mul(dir, 0.010f), 0.06f, 0.5f);
  if (p.x < -L * 0.72f && p.y < 0.38f && mat <= CM_METAL) { c->fuel = fmaxf(0, c->fuel - 9 * e); if (c->fuel > 0 && !c->fireT && !c->burnt && chance(0.05f)) c->fireT = 0.01f; }
  return 0;
}

/* ---------------------------------------------------------------- krok logiki */
void auto_update(void) {
  const float dt = 1.0f / 60;
  for (int k = 0; k < 6; k++) if (boom[k].t > 0) { boom[k].t += dt; if (boom[k].t > 5) boom[k].t = 0; }
  debris_update(dt); dust_update(dt);
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    KxVehicle *v = kxv(c->veh);
    if (v) { tyres_update(i, c, v, dt); smoke_update(i, c, v, dt); if (c->ai) c->heat = 178; c->trip += fabsf(c->speed) * dt * 1.9f / 1609.34f; }
    float sp = fabsf(c->speed), acc = (c->speed - c->prevSpeed) * 60;
    for (int k = 0; k < DR_N; k++) { /* skrzydła na sprężynie; luźne klapią od pędu i hamowania */
      float to = c->openTo[k];
      if (c->loose >> k & 1) {
        float w = sinf(g_time * (7 + k * 1.3f) + i) * 0.5f + 0.5f;
        to = k == DR_HOOD ? CLAMP(sp * 0.028f, 0.03f, 0.42f) * (0.7f + 0.3f * w) : k == DR_TRUNK ? 0.12f + CLAMP(sp * 0.02f, 0, 0.2f) * w : CLAMP(0.10f + acc * 0.06f + w * sp * 0.012f, 0.02f, 0.75f);
        if (sp > 9 && k != DR_TRUNK && rand() % 900 == 0) { static const int P[DR_N] = {CP_HOODL, CP_DOORL, CP_DOORR, CP_LID, CP_FUEL}; auto_part_off(i, P[k], v3(0, 1.5f, 0)); if (k == DR_HOOD) auto_part_off(i, CP_HOODR, v3(0, 1.2f, 0)); c->loose &= ~(1u << k); }
      } else if (k != DR_HOOD && k != DR_TRUNK && to > 0 && sp > 2.5f && c->ai) c->openTo[k] = 0; /* ruszył: drzwi się zatrzaskują */
      if (to == c->open[k] && c->openV[k] == 0) continue;
      c->openV[k] += ((to - c->open[k]) * 70 - c->openV[k] * 13.5f) * dt; c->open[k] += c->openV[k] * dt;
      if (c->open[k] < 0) { c->open[k] = 0; c->openV[k] = 0; } if (c->open[k] > 1.04f) { c->open[k] = 1.04f; c->openV[k] = 0; }
      if (fabsf(to - c->open[k]) < 0.002f && fabsf(c->openV[k]) < 0.01f) { c->open[k] = to; c->openV[k] = 0; }
    }
    if (v && c->flat) { /* kapcie: gorsza przyczepność, ściąga w bok, opór */
      int l = 0; for (int w = 0; w < 4; w++) if (c->flat >> w & 1) l += w & 1 ? -1 : 1;
      v->steerIn = CLAMP(v->steerIn + l * 0.10f * fminf(1, sp * 0.3f), -1, 1);
    }
    if (i == drive && !g_autoplay && v) {
      float was = c->fuel;
      if (auto_power(c) > 0) c->fuel = fmaxf(0, c->fuel - (0.012f + 0.085f * v->gas) * dt * (0.55f + VMASS[c->type] / 3100));
      if (was > 12 && c->fuel <= 12) ui_toast("Resztka paliwa. Szukaj stacji benzynowej");
      if (was > 0.01f && c->fuel <= 0.01f) { ui_toast("Bak jest pusty"); sfx_play(SFX_EMPTY); }
    }
    if (c->fireT > 0 && !c->burnt) {
      float was = c->fireT;
      c->fireT += dt; c->hp = fmaxf(0, c->hp - 9 * dt);
      if (i == drive && was < 0.03f) ui_toast("Silnik się pali! Uciekaj z auta!");
      if (((int)(c->fireT * 2)) % 3 == 0 && (int)(was * 2) != (int)(c->fireT * 2)) streetlife_scare(c->x, c->z, 6);
      if (g_wx.now.rain > 0.5f && c->fireT > 5 && c->fireT < 5.1f && chance(0.5f)) c->fireT = 0; /* ulewa gasi */
      if (c->fireT > 9.0f) { if (c->mis || c->show || S.maps[W.map].interior) { c->burnt = 1; c->fireT = 0.01f; } else cars_explode(i); }
    } else if (c->burnt && c->fireT > 0) { c->fireT += dt; if (c->fireT > 26) c->fireT = 0; }
  }
}

/* ---------------------------------------------------------------- para, dym, ogień */
void auto_fx(int i, float d2) {
  Car *c = &cars[i];
  if (r_shadow_active() || d2 > 60 * 60 || (c->flood > 0.05f && c->y < -0.3f)) return; /* w wodzie nic się nie pali ani nie dymi */
  const HingeSpec *h = &HINGE[c->type]; float ex = (h->hood[0] + h->hood[2]) * 0.5f, ey = h->hood[1];
  if (c->fireT > 0) {
    float f = c->burnt ? CLAMP(1.15f - c->fireT / 26, 0, 1) : CLAMP(c->fireT * 0.35f, 0.15f, 1), sx = c->burnt ? 1.5f : 0.5f; int n = d2 < 25 * 25 ? 18 : 9;
    for (int k = 0; k < n; k++) {
      float ph = fmodf(g_time * (1.1f + 0.13f * (k % 5)) + k * 0.381f, 1.0f), a = k * 2.4f + floorf(g_time * 1.3f + k * 0.381f) * 1.7f, r = 0.24f * (1 - ph * 0.6f), hot = (1 - ph) * f;
      V3 p = car_to_world(c, v3(ex * (c->burnt ? 0.3f : 1) + cosf(a) * r * 1.6f * sx, ey * 0.85f, sinf(a) * r));
      r_flame(p.x + sinf(g_time * 5 + k) * 0.03f * ph, p.y + 0.14f + ph * 0.45f * (0.5f + 0.5f * f), p.z, (0.20f + 0.20f * sinf(ph * PI_F)) * (0.6f + 0.4f * f), 3.0f - 1.7f * g_nightK, fminf(1, ph * 7) * CLAMP(hot * 1.8f, 0, 1), k * 0.381966f); if (k % 3 == 0) r_glow(p.x, p.y + 0.2f, p.z, 0.55f, 0.55f * hot * (1 - 0.6f * g_nightK), 0.20f * hot * (1 - 0.6f * g_nightK), 0.03f * hot);
      if (k % 3 == 0) { float s = 0.05f; r_puff(p.x + g_wx.now.wind * ph * 0.2f, p.y + 0.45f + ph * 1.7f, p.z, 0.25f + ph * 0.75f, s, s, s, 0.55f * f * (1 - ph) * fminf(1, ph * 5)); }
    }
    return;
  }
  if (c->burnt) for (int k = 0; k < 2; k++) { /* wrak dopala się dymem */
    float ph = fmodf(g_time * 0.7f + i * 0.37f + k * 0.5f, 1.0f); V3 p = car_to_world(c, v3(0, ey + 0.02f, k ? 0.12f : -0.10f)); r_puff(p.x + ph * ph * 0.35f, p.y + ph * 0.75f, p.z, 0.10f + ph * 0.42f, 0.16f, 0.16f, 0.157f, 0.25f * (1 - ph) * fminf(1, ph * 6));
  }
  else if (car_smoke_stage(c) == 4 && !c->show && (c->eng > 0 || c->ai || c->hp > 0)) for (int k = 0; k < 16; k++) { /* płomyki spod maski i iskry */
    float ph = fmodf(g_time * (1.7f + 0.13f * (k % 7)) + k * 0.37f + i, 1.0f), sd = k & 1 ? 0.13f : -0.13f, gust = CLAMP(sinf(g_time * 2.3f + (k / 4) * 1.9f + i) * 1.8f + 0.2f, 0, 1) * (1 - ph), x = h->hood[0] + (h->hood[2] - h->hood[0]) * (0.18f + 0.045f * k);
    V3 p = car_to_world(c, v3(x - ph * 0.05f, ey - 0.030f + ph * 0.07f, sd * (1 - 0.12f * ph) + sinf(g_time * 9 + k * 2.3f) * 0.012f * ph)); if (gust > 0.02f) r_flame(p.x, p.y + 0.05f, p.z, 0.050f + 0.045f * sinf(ph * PI_F), 2.8f - 1.4f * g_nightK, fminf(1, ph * 8) * fminf(1, gust * 1.7f), k * 0.381966f); if (!(k & 3)) r_glow(p.x, p.y + 0.03f, p.z, 0.16f, 0.50f * gust, 0.17f * gust, 0.02f * gust);
    if (k < 3) { float q = fmodf(g_time * 1.1f + k * 0.33f, 1.0f); V3 w = car_to_world(c, v3(x + sinf(k * 4.0f + floorf(g_time * 1.1f + k * 0.33f)) * 0.1f, ey + q * 0.8f - q * q * 0.3f, sd + sinf(g_time * 6 + k) * 0.05f * q)); r_glow(w.x, w.y, w.z, 0.020f, 3.0f * (1 - q), 1.3f * (1 - q), 0.2f * (1 - q)); }
  }
}
void auta_lights(void) { /* łuna ognia */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || c->fireT <= 0 || fabsf(c->x - W.px) + fabsf(c->z - W.pz) > 40) continue;
    float f = (c->burnt ? CLAMP(1 - c->fireT / 26, 0, 1) : 1) * (0.8f + 0.2f * sinf(g_time * 17 + i) * sinf(g_time * 11));
    r_light(c->x, c->y + 0.9f, c->z, 2.6f * f, 1.25f * f, 0.35f * f, 5.5f);
  }
  for (int k = 0; k < 6; k++) if (boom[k].t > 0 && boom[k].t < 0.8f) { float f = 1 - boom[k].t / 0.8f; r_light(boom[k].x, boom[k].y + 1.2f, boom[k].z, 9 * f, 5.5f * f, 2 * f, 11); }
}

/* ---------------------------------------------------------------- stan auta w zapisie gry (garage.c) */
void cars_extra_get(int i, CarExtra *o) {
  if (i < 0 || i >= ncars || !cars[i].alive) return;
  Car *c = &cars[i];
  o->fuel = c->fuel; o->gone = c->gone; o->loose = c->loose; o->flat = c->flat; o->nd = c->ndent; o->burnt = c->burnt; memcpy(o->dent, c->dent, sizeof o->dent); o->tr = c->tr; o->used = 1;
}
void cars_extra_set(int i, const CarExtra *o) {
  if (i < 0 || i >= ncars || !cars[i].alive || !o->used) return;
  Car *c = &cars[i];
  c->fuel = o->fuel; c->gone = o->gone; c->loose = o->loose; c->flat = o->flat; c->ndent = CLAMP(o->nd, 0, R_MAXDENT); c->burnt = o->burnt; memcpy(c->dent, o->dent, sizeof c->dent); c->tr = o->tr; c->trInit = 1; c->locked = 0; c->keys = 1;
}
