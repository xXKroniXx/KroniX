/* Przejście przez drzwi bez ściemnienia: bohater podchodzi, kładzie dłoń na klamce, skrzydło obraca się na zawiasach i widać prawdziwe
 * wnętrze (albo ulicę) po drugiej stronie, a potem po prostu przechodzi przez próg.
 *
 * Wszystko liczone jest w „układzie drzwi”, wspólnym dla obu stron: x = w głąb przejścia (0 na skrzydle), y = nad progiem, z = w prawo,
 * miara miasta (w pomieszczeniach kafel jest 1,5 raza większy). Macierz strony A albo B przenosi to do jej świata.
 * Do pokoju wchodzi się późno: przygotowany wcześniej pokój podmienia świat dopiero na progu (ulica do końca żyje). Na ulicę odwrotnie:
 * miasto wczytuje się od razu, a pokój za plecami zostaje nieruchomym obrazem. */
#include "engine.h"
#include "assets.h"
#include "town_int.h"
#include "kx_board.h"
#include "kx_prof.h"
#include <string.h>
#include <stdio.h>
#include <time.h>

#define GRUB 0.05f   /* odległość między skrzydłami obu stron */
#define STOJ 0.33f   /* tak blisko skrzydła staje, żeby sięgnąć klamki (63 cm) */
#define PROG 0.05f   /* tyle przed skrzydłem zaczyna się wycięty otwór (razem z klamką i listwami) */
enum { DR_NIC, DR_DOJSCIE, DR_KLAMKA, DR_PCHA };
static struct {
  int st, ready, bang, out, early, done, hero; /* out: drzwi na ulicę; early: prawdziwy świat to już ten za drzwiami; done: jesteśmy po drugiej stronie */
  float t, rate, th, run;       /* th: wychylenie skrzydła, run: prędkość kroku */
  DoorSpot a, b;
  float x, z, px, pz, x0, z0, dur, end, eyeA, eyeB, bob, foot;
  float hw, ha;                 /* waga dłoni, kąt ciała */
  GMesh leaf, frame; HumanAnim an;
} P = {.hero = -1};
int przejscie_active(void) { return P.st != DR_NIC; }
static struct { int on, left, hits, bang; float t, k, x0, z0, yaw0, pit0; HumanAnim an; } L; /* łom */
static GMesh lomM;
static float stow; /* broń opuszczona, gdy ręka idzie do klamki */
float przejscie_stow(void) { return stow; }
void przejscie_tick(float dt) { int down = L.on || P.st == DR_DOJSCIE || P.st == DR_KLAMKA || (P.st == DR_PCHA && P.x < 0.02f); stow = CLAMP(stow + (down ? dt / 0.16f : -dt / 0.32f), 0, 1); }
static float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static float ez(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }

/* ---- układ drzwi → świat strony A (sprzed drzwi) i B (zza drzwi) */
static struct { float k; float ang; V3 o; } SA, SB;
static void sides_setup(int cityA, int cityB) {
  SA.k = cityA ? 1 : 1.5f; SA.o = v3(P.a.x, P.a.y, P.a.z); SA.ang = atan2f(P.a.nz, -P.a.nx);
  SB.k = cityB ? 1 : 1.5f; SB.o = v3(P.b.x, P.b.y, P.b.z); SB.ang = atan2f(-P.b.nz, P.b.nx);
}
static M4 side_m(int b) {
  M4 r = b ? m4_mul(m4_roty(SB.ang), m4_translate(-GRUB, 0, 0)) : m4_roty(SA.ang); V3 o = b ? SB.o : SA.o; float k = b ? SB.k : SA.k;
  return m4_mul(m4_translate(o.x, o.y, o.z), m4_mul(m4_scale(k, 1, k), r));
}
static float side_yaw(int b) { return b ? atan2f(P.b.nx, P.b.nz) : atan2f(-P.a.nx, -P.a.nz); } /* patrzy prosto w przejście */
static V3 from_world(int b, float x, float z) { /* → układ drzwi (y pominięte) */
  V3 o = b ? SB.o : SA.o; float k = b ? SB.k : SA.k, a = b ? SB.ang : SA.ang, dx = (x - o.x) / k, dz = (z - o.z) / k;
  return v3(dx * cosf(a) - dz * sinf(a) + (b ? GRUB : 0), 0, dx * sinf(a) + dz * cosf(a));
}

/* ---- siatki: skrzydło (r wzdłuż +z od zawiasu, grubość w głąb) i ościeżnica z progiem */
static void build(void) {
  if (!g_render) return;
  if (P.leaf.vao) gm_free(&P.leaf);
  if (P.frame.vao) gm_free(&P.frame);
  const float w = P.a.hw * 2, h = P.a.h, T = 0.022f; float u0 = P.a.flip ? 1 : 0, u1 = 1 - u0;
  MB m; mb_init(&m);
  door_paint(P.a.col);
  mb_quad(&m, v3(0, 0, 0), v3(0, 0, w), v3(0, h, w), v3(0, h, 0), u0, 0, u1, 1);
  mb_quad(&m, v3(T, 0, w), v3(T, 0, 0), v3(T, h, 0), v3(T, h, w), u1, 0, u0, 1);
  mb_paint(0xFF4A3420, L_WOOD); mb_box_faces(&m, v3(0, 0, 0), v3(T, h, w), 63 & ~3);
  for (int s = 0; s < 2; s++) { /* szyld z zamkiem i uchwyt po obu stronach */
    float d = s ? T : 0, q = s ? 1 : -1, z = w - 0.055f; mb_paint(0xFFE2BE6A, L_CHROME);
    mb_box(&m, v3(fminf(d, d + q * 0.004f), 0.41f, z - 0.016f), v3(fmaxf(d, d + q * 0.004f), 0.61f, z + 0.016f));
    mb_box(&m, v3(fminf(d, d + q * 0.026f), 0.445f, z - 0.005f), v3(fmaxf(d, d + q * 0.026f), 0.455f, z + 0.005f));
    mb_box(&m, v3(fminf(d, d + q * 0.026f), 0.565f, z - 0.005f), v3(fmaxf(d, d + q * 0.026f), 0.575f, z + 0.005f));
    mb_cyl(&m, v3(d + q * 0.026f, 0.435f, z), 0.0065f, 0.0065f, 0.15f, 8, 3);
  }
  for (int k = 0; k < 3; k++) { mb_paint(0xFFB89850, L_CHROME); mb_cyl(&m, v3(0.004f, 0.10f + k * (h - 0.28f) * 0.5f, 0.002f), 0.007f, 0.007f, 0.07f, 6, 3); }
  P.leaf = gm_upload(&m); mb_reset(&m);
  float x0 = -PROG, x1 = GRUB + PROG, hw = P.a.hw;
  mb_paint(0xFF8A7660, L_WOOD); /* słoje wzdłuż desek */
  float tw = (x1 - x0) * 0.9f, th = h * 0.9f;
  mb_quad(&m, v3(x0, 0, -hw), v3(x1, 0, -hw), v3(x1, h, -hw), v3(x0, h, -hw), 0, 0, tw, th);
  mb_quad(&m, v3(x1, 0, hw), v3(x0, 0, hw), v3(x0, h, hw), v3(x1, h, hw), 0, 0, tw, th);
  mb_quad(&m, v3(x0, h, -hw), v3(x1, h, -hw), v3(x1, h, hw), v3(x0, h, hw), 0, 0, tw, hw * 1.8f);
  mb_paint(0xFF9A8A74, L_STONE); mb_quad_world(&m, v3(x0, 0, hw), v3(x1, 0, hw), v3(x1, 0, -hw), v3(x0, 0, -hw));
  mb_paint(0xFFD0C090, L_BRASS); mb_box(&m, v3(-0.006f, -0.01f, -hw), v3(T + 0.006f, 0.006f, hw));
  P.frame = gm_upload(&m); mb_free(&m);
}
static V3 leaf_pt(float r, float off, float y) { float c = cosf(P.th), s = sinf(P.th); return v3(r * s - off * c, y, -P.a.hw + r * c + off * s); }

/* ---- początek: czy z tego miejsca da się przejść naprawdę (obie strony mają drzwi) */
static int room_door_near(const MapDef *m, float x, float z, float yaw, float r, DoorSpot *o) {
  static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}}; int ok = 0; float bd = r;
  for (int tz = (int)floorf(z) - 2; tz <= (int)floorf(z) + 2; tz++) for (int tx = (int)floorf(x) - 2; tx <= (int)floorf(x) + 2; tx++) for (int k = 0; k < 4; k++) {
    int nx = tx + D[k][0], nz = tz + D[k][1]; DoorSpot q; if (nx < 0 || nz < 0 || nx >= m->w || nz >= m->h || tile_solid(m->tiles[nz][nx]) || !city_room_door(m, tx, tz, D[k][0], D[k][1], &q)) continue;
    float dx = q.x - x, dz = q.z - z, d = sqrtf(dx * dx + dz * dz); if (dx * q.nx + dz * q.nz > 0) continue;
    if (yaw < 90 && d > 0.05f && -q.nx * sinf(yaw) - q.nz * cosf(yaw) < 0.25f) continue;
    if (d < bd) { bd = d; *o = q; ok = 1; }
  }
  return ok;
}
static int plain(const MapDef *m) { return m->city || (strcmp(m->id, "salon_aut") && strcmp(m->id, "warsztat")); } /* pokoje z autami: przez ściemnienie */
static double ms(void) { return (double)clock() * 1000.0 / CLOCKS_PER_SEC; }
int przejscie_begin(void) {
  double t0 = ms();
  if (W.tMap == W.map || W.tMap < 0 || car_player() >= 0 || W.ride || W.jumpY > 0.05f || g_storyboard || akcja_active()) return 0;
  MapDef *ma = &S.maps[W.map], *mb = &S.maps[W.tMap]; DoorSpot a, b;
  if (!plain(ma) || !plain(mb) || (ma->city && mb->city)) return 0;
  if (ma->city) { if (!city_door_near(W.px, W.pz, 1.9f, &a) || -a.nx * sinf(W.yaw) - a.nz * cosf(W.yaw) < 0.15f) return 0; }
  else if (!room_door_near(ma, W.px, W.pz, W.yaw, 2.2f, &a)) return 0;
  if (mb->city) { if (!city_door_near(W.tExact ? W.tPx : W.tX + 0.5f, W.tExact ? W.tPz : W.tY + 0.5f, 2.2f, &b)) return 0; }
  else {
    int tx = W.tX, ty = W.tY, dir = W.tDir; world_prepare(W.tMap, &tx, &ty, &dir); mb = &S.maps[W.tMap];
    static const int D[4][2] = {{0, 1}, {-1, 0}, {1, 0}, {0, -1}}; /* DIR_*: dół, lewo, prawo, góra */
    if (!city_room_door(mb, tx - D[dir & 3][0], ty - D[dir & 3][1], D[dir & 3][0], D[dir & 3][1], &b) && !room_door_near(mb, tx + 0.5f, ty + 0.5f, 99, 1.6f, &b)) return 0;
  }
  P.a = a; P.b = b; P.bang = L.bang; L.bang = 0; P.out = mb->city != NULL; P.early = P.done = 0; P.st = P.bang ? DR_KLAMKA : DR_DOJSCIE; P.ready = 0; P.t = 0; P.th = 0; P.hw = 0; P.bob = P.foot = 0; memset(&P.an, 0, sizeof P.an);
  sides_setup(ma->city != NULL, mb->city != NULL); build();
  V3 l = from_world(0, W.px, W.pz); P.x = P.px = P.x0 = l.x; P.z = P.pz = P.z0 = l.z;
  P.eyeA = W.gy + 0.78f - 0.33f * W.crouch - a.y; P.rate = in.held[BTN_RUN] || law_stars() ? 1.45f : 1.1f; P.run = 0;
  float d = sqrtf((P.x0 + STOJ) * (P.x0 + STOJ) + P.z0 * P.z0); P.dur = d < 0.04f ? 0.01f : fmaxf(0.12f, d / (1.75f * P.rate));
  P.end = GRUB + b.rec + (mb->city ? 0.42f : 0.34f);
  W.vx = W.vz = 0; W.crouch *= 0.5f;
  P.eyeB = 0.78f;
  if (KX_ENV("KX_DOORDBG")) fprintf(stderr, "[drzwi] A %.2f %.2f %.2f n %.0f %.0f hw %.2f h %.2f rec %.3f | B %.2f %.2f %.2f n %.0f %.0f hw %.2f h %.2f | start %.2f %.2f oczy %.2f -> %.2f early %d, %.1f ms\n", a.x, a.y, a.z, a.nx, a.nz, a.hw, a.h, a.rec, b.x, b.y, b.z, b.nx, b.nz, b.hw, b.h, P.x0, P.z0, P.eyeA, P.eyeB, P.early, ms() - t0);
  return 1;
}
static void put_player(void) { /* położenie w prawdziwym świecie, żeby reszta gry wiedziała, gdzie jest bohater */
  M4 m = side_m(P.early || P.done); V3 w = m4_point(m, v3(P.x, 0, P.z));
  W.ppx = W.px; W.ppz = W.pz; W.px = w.x; W.pz = w.z;
  if (P.x > GRUB) W.gy = world_ground_at(W.px, (P.early || P.done ? P.b.y : P.a.y) + 0.3f, W.pz);
}
/* dłoń leży na klamce i obraz stoi: dobry moment na ciężką pracę. Ulica wczytuje się naprawdę (ożywa za drzwiami, pokój zostaje obrazem), pokój tylko się buduje */
static void other_side(void) {
  double t0 = ms();
  if (P.out) {
    float rel = wrap_pi(W.yaw - side_yaw(0)); 
    world_keep_side(); world_load_map(W.tMap, W.tX, W.tY, W.tDir); W.yaw = wrap_pi(side_yaw(1) + rel); W.tExact = 0; P.early = 1;
    P.eyeB = world_ground_at(P.b.x + P.b.nx * (P.b.rec + 0.42f), P.b.y + 0.3f, P.b.z + P.b.nz * (P.b.rec + 0.42f)) - P.b.y + 0.78f;
  } else world_prepare_build();
  if (KX_ENV("KX_DOORDBG")) fprintf(stderr, "[drzwi] druga strona %.1f ms\n", ms() - t0);
}
static float eye_h(float x) { return P.eyeA + (P.eyeB - P.eyeA) * ez((x + 0.25f) / (P.end + 0.1f)); }
static void finish(void) {
  P.st = DR_NIC; W.trans = 0; world_drop_side(); world_door_done();
  world_eye_set(eye_h(P.x) + P.b.y); W.vx = sinf(side_yaw(1)) * P.run * SB.k * 0.6f; W.vz = cosf(side_yaw(1)) * P.run * SB.k * 0.6f; W.ppx = W.px; W.ppz = W.pz;
  if (!P.bang) sfx_play(SFX_DOORSHUT);
}
void przejscie_update(float dt) {
  if (P.st == DR_NIC) return;
  P.px = P.x; P.pz = P.z; dt *= P.rate; P.t += dt; W.vx = W.vz = 0;
  int bside = P.early || P.done; float lim = P.x > -0.2f ? 0.95f : 1.25f, rel;
  world_look(in.mdx, in.mdy); rel = wrap_pi(W.yaw - side_yaw(bside)); rel *= 1 - (P.st == DR_DOJSCIE ? 7.5f : P.done || P.x > 0 ? 0.5f : 3.0f) * dt; W.yaw = wrap_pi(side_yaw(bside) + CLAMP(rel, -lim - 1.2f * (P.st == DR_DOJSCIE), lim + 1.2f * (P.st == DR_DOJSCIE)));
  { float goal = P.st == DR_KLAMKA || (P.st == DR_DOJSCIE && P.t > P.dur - 0.25f) || (P.st == DR_PCHA && P.t < 0.15f) ? -0.20f : 0; W.pitch += (goal - W.pitch) * fminf(1, (goal ? 5.5f : 3.0f) * dt); } /* zerka na klamkę */ P.ha += (CLAMP(-rel, -0.5f, 0.5f) - P.ha) * fminf(1, 6 * dt);
  switch (P.st) {
    case DR_DOJSCIE: {
      float k = ez(P.t / P.dur); P.x = P.x0 + (-STOJ - P.x0) * k; P.z = P.z0 * (1 - k); P.hw = ez((P.t - P.dur + 0.16f) / 0.30f);
      if (P.t >= P.dur) { P.st = DR_KLAMKA; P.t = 0; P.ready = 0; }
      break; }
    case DR_KLAMKA:
      P.hw = ez((P.t + 0.16f) / 0.30f);
      if (!P.ready && P.t >= (P.bang ? 0 : 0.12f)) { P.ready = 1; other_side(); }
      if (P.bang) P.hw = 0;
      if (P.t >= (P.bang ? 0.02f : 0.20f)) { P.st = DR_PCHA; P.t = 0; sfx_play(P.bang ? SFX_BURST : SFX_DOOR); }
      break;
    case DR_PCHA: {
      if (P.bang) { float q = CLAMP(P.t / 0.17f, 0, 1), w = fmaxf(0, P.t - 0.17f); P.th = 1.78f * q * (2 - q) - 0.22f * expf(-w * 5) * fabsf(sinf(w * 11)); } /* wpada z hukiem i odbija się od ściany */
      else P.th = 1.90f * ez(P.t / 0.72f);
      float go = ez((P.t - (P.bang ? 0.45f : 0.12f)) / 0.30f); P.run = 1.55f * go; P.x += P.run * dt; P.foot += P.run * dt * 7.6f;
      P.hw = P.bang ? 0 : 1 - ez((P.x + 0.24f) / 0.16f);
      if (!P.done && P.x > -0.07f) { /* próg */
        P.done = 1;
        if (!P.out) { float r2 = wrap_pi(W.yaw - side_yaw(0)); double t0 = ms(); world_load_map(W.tMap, W.tX, W.tY, W.tDir); if (KX_ENV("KX_DOORDBG")) fprintf(stderr, "[drzwi] próg %.1f ms\n", ms() - t0); W.yaw = wrap_pi(side_yaw(1) + r2); W.tExact = 0; }
      }
      if (P.x >= P.end) { P.x = P.end; put_player(); finish(); return; }
      break; }
  }
  put_player();
}

/* ---- widok */
static void cam_of(int b, float a, RCam *c) {
  float x = P.px + (P.x - P.px) * a, z = P.pz + (P.z - P.pz) * a; V3 p = m4_point(side_m(b), v3(x, eye_h(x) + 0.006f * sinf(P.foot * 2) * (g_headbob > 0), z)); int t = P.early || P.done;
  c->pos = p; c->yaw = side_yaw(b) + wrap_pi(W.yaw - side_yaw(t)); c->pitch = W.pitch; c->fov = (float)g_cfg.fov; c->roll = 0;
}
int przejscie_view(float a, RCam *cam, RCam *other, RPortal *q, float *clip) {
  if (P.st == DR_NIC) return PZ_NIC;
  cam_of(P.done, a, cam);
  float x = P.px + (P.x - P.px) * a; int open = P.th > 0.004f;
  /* płaszczyzna tuż za skrzydłem po stronie B: co przed nią, należy do muru */
  float d = 0.05f * SB.k; clip[0] = P.b.nx; clip[1] = 0; clip[2] = P.b.nz; clip[3] = -(P.b.nx * P.b.x + P.b.nz * P.b.z) - d;
  if (P.done) return x < GRUB + 0.10f ? PZ_ZA : PZ_PO;
  cam_of(1, a, other);
  M4 m = side_m(0); q->c = m4_point(m, v3(-PROG, P.a.h * 0.5f, 0)); q->u = v3norm(m4_dir(m, v3(0, 0, 1))); q->v = v3(0, 1, 0); q->hw = P.a.hw * SA.k; q->hh = P.a.h * 0.5f;
  return P.early ? (open ? PZ_WYJSCIE : PZ_WYJSCIE_ZAMK) : open ? PZ_WEJSCIE : PZ_ZAMK;
}
/* skrzydło, ościeżnica i ręka bohatera; b: rysowane w świecie za drzwiami */
void przejscie_draw(int b) {
  if (P.st == DR_NIC || !g_render) return;
  M4 m = side_m(b);
  if (P.th > 0.004f) { M4 l = m4_mul(m, m4_mul(m4_translate(0, 0, -P.a.hw), m4_roty(P.th))); r_draw(&P.leaf, &l, 0); r_draw(&P.frame, &m, 0); }
  if (P.hw > 0.02f) {
    if (P.hero < 0) P.hero = human_find("vincenzo");
    KxFigure f; human_figure(P.hero, &f); KxStance s; memset(&s, 0, sizeof s); float ey = eye_h(P.x), ln = 0.10f * P.hw;
    s.yaw = P.ha * 0.6f - 0.22f * P.hw; s.lean = ln; s.twist = -0.28f * P.hw; float up = f.torso - 0.075f;
    s.hip = v3(P.x - 0.055f - up * sinf(ln), ey - up * cosf(ln), P.z - 0.012f); s.footW = 1;
    for (int k = 0; k < 2; k++) { float ph = P.foot + k * 3.14159f; s.foot[k] = v3(s.hip.x + 0.02f + 0.15f * sinf(ph) * (P.run > 0.1f), ey - 0.78f + f.ankH + 0.05f * fmaxf(0, cosf(ph)) * (P.run > 0.1f), s.hip.z + (k ? 1 : -1) * f.hipW); }
    s.hand[1] = leaf_pt(P.a.hw * 2 - 0.055f, 0.030f, 0.50f); s.bar[1] = v3(0, 1, 0); s.handW[1] = P.hw; s.grip[1] = P.hw > 0.75f; s.hip.x += fminf(0.13f, kxb_reach(&s, &f)); /* tułów idzie za ręką; oczu nie rusza */
    M4 r = m4_identity(); if (b) r = m4_translate(-GRUB, 0, 0);
    V3 o = b ? SB.o : SA.o; float k = b ? SB.k : SA.k; M4 car = m4_mul(m4_roty(b ? SB.ang : SA.ang), r), pre = m4_mul(m4_translate(o.x, o.y, o.z), m4_scale(k, 1, k));
    human_body(P.hero, &s, &car, &pre, &P.an, 0, 0, 2, NULL);
  }
}

/* ---------------------------------------------------------------- łom: koniec wbity w szczelinę nad zamkiem, obie ręce ciągną za drugi */
int lom_begin(int hits) {
  const MapDef *m = &S.maps[W.map]; DoorSpot a;
  if (m->city ? !city_door_near(W.px, W.pz, 1.9f, &a) : !room_door_near(m, W.px, W.pz, W.yaw, 2.2f, &a)) return 0;
  memset(&L, 0, sizeof L); L.on = 1; L.left = L.hits = hits; P.a = a; sides_setup(m->city != NULL, 0);
  V3 l = from_world(0, W.px, W.pz); L.x0 = l.x; L.z0 = l.z; L.yaw0 = wrap_pi(W.yaw - side_yaw(0)); L.pit0 = W.pitch; W.vx = W.vz = 0; W.crouch = 0;
  if (g_render && !lomM.vao) { /* sześciokątny pręt z kutym, rozklepanym końcem i hakiem */
    MB b; mb_init(&b); mb_paint(0xFF6A3A30, L_METAL); mb_cyl(&b, v3(0, 0.030f, 0), 0.0085f, 0.0085f, 0.345f, 6, 3);
    mb_paint(0xFF8A8E92, L_METAL); mb_box(&b, v3(-0.011f, -0.012f, -0.0035f), v3(0.011f, 0.032f, 0.0035f));
    mb_paint(0xFF6A3A30, L_METAL); mb_arch_z(&b, v3(0.028f, 0.373f, 0), 0.028f, 0.008f, 0.008f, 0.25f, PI_F, 12);
    lomM = gm_upload(&b); mb_free(&b);
  }
  return 1;
}
float lom_progress(void) { return L.on ? 1 - (float)L.left / L.hits : 0; }
#define SZARP 0.66f
int lom_step(float dt, int hold) {
  if (!L.on) return -1;
  if (!hold && L.t < 0) hold = 1;
  L.k = CLAMP(L.k + (hold ? dt / 0.34f : -dt / 0.22f), 0, 1); float e = ez(L.k);
  M4 m = side_m(0); V3 w = m4_point(m, v3(L.x0 + (-0.35f - L.x0) * e, 0, L.z0 + (-0.02f - L.z0) * e)); W.ppx = W.px; W.ppz = W.pz; W.px = w.x; W.pz = w.z; W.vx = W.vz = 0;
  float q = L.k >= 1 ? L.t / SZARP : 0, pull = q < 0.72f ? ez(q / 0.72f) : 1 - ez((q - 0.72f) / 0.28f);
  W.yaw = wrap_pi(side_yaw(0) + L.yaw0 * (1 - e) - (0.20f - 0.05f * pull) * e); W.pitch = L.pit0 * (1 - e) + (-0.46f + 0.06f * pull + (q > 0.72f ? 0.03f * sinf(q * 40) * (1 - q) : 0)) * e;
  if (!hold && L.k <= 0) { L.on = 0; return -1; }
  if (L.k < 1 || !hold) return 0;
  float t0 = L.t; L.t += dt;
  if (t0 <= 0.10f && L.t > 0.10f) sfx_play(SFX_PRY);
  if (t0 < 0.72f * SZARP && L.t >= 0.72f * SZARP) {
    V3 p = m4_point(m, v3(-0.03f, 0.52f, P.a.hw)); for (int i = 0; i < 5; i++) r_puff_seed(p.x, p.y + 0.02f * i, p.z, 0.03f + 0.008f * i, 0.42f, 0.32f, 0.22f, 0.5f, i * 1.7f);
    if (--L.left <= 0) { L.on = 0; L.bang = 1; return 2; }
    return 1;
  }
  if (L.t >= SZARP) L.t = 0;
  return 0;
}
void lom_draw(void) {
  if (!L.on || !g_render || r_shadow_active()) return;
  if (P.hero < 0) P.hero = human_find("vincenzo");
  float e = ez(L.k), q = L.k >= 1 ? L.t / SZARP : 0, pull = q < 0.72f ? ez(q / 0.72f) : 1 - ez((q - 0.72f) / 0.28f), done = lom_progress();
  float ph = 0.30f + 0.10f * done + (0.42f + 0.10f * done) * pull, dn = (1 - e) * 0.13f;
  V3 l = from_world(0, W.px, W.pz), tip = v3(-0.004f + (l.x + STOJ + 0.02f) * (1 - e), 0.590f - dn, P.a.hw - 0.006f + (l.z + 0.02f) * (1 - e)), d = v3norm(v3(-sinf(ph), -0.03f, -cosf(ph))), up = v3(0, 1, 0), sx = v3norm(v3cross(d, up)), sz = v3cross(sx, d);
  M4 m = side_m(0), b = m4_identity(); b.m[0] = sz.x; b.m[1] = sz.y; b.m[2] = sz.z; b.m[4] = d.x; b.m[5] = d.y; b.m[6] = d.z; b.m[8] = -sx.x; b.m[9] = -sx.y; b.m[10] = -sx.z; b.m[12] = tip.x; b.m[13] = tip.y; b.m[14] = tip.z; b = m4_mul(m, b);
  r_draw(&lomM, &b, 0);
  KxFigure f; human_figure(P.hero, &f); KxStance s; memset(&s, 0, sizeof s); float ln = 0.14f - 0.20f * pull, tors = f.torso - 0.075f, ey = W.gy + 0.78f - P.a.y;
  s.yaw = 0.12f; s.lean = ln; s.twist = -0.10f; s.footW = 1; s.hip = v3(l.x - 0.055f - tors * sinf(ln), ey - tors * cosf(ln), l.z);
  for (int k = 0; k < 2; k++) { s.foot[k] = v3(s.hip.x + (k ? 0.10f : -0.06f), ey - 0.78f + f.ankH, s.hip.z + (k ? 1 : -1) * f.hipW); float a = k ? 0.180f : 0.300f; s.hand[k] = v3add(tip, v3mul(d, a)); s.bar[k] = v3mul(d, -1); s.handW[k] = 1; s.grip[k] = 1; }
  s.hip.x += fminf(0.13f, kxb_reach(&s, &f));
  V3 o = SA.o; M4 car = m4_roty(SA.ang), pre = m4_mul(m4_translate(o.x, o.y, o.z), m4_scale(SA.k, 1, SA.k));
  human_body(P.hero, &s, &car, &pre, &L.an, 0, 0, 2, NULL);
}
