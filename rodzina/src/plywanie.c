/* Życie na wodzie: bohater brodzi, skacze z nabrzeża, pływa żabką i wychodzi plażą albo po drabince; auta unoszą się chwilę, nabierają
 * wody i toną; łodzie kołyszą się na tych samych falach, które widać (kx_water), a po stawach pływają kaczki. */
#include "engine.h"
#include "assets.h"
#include "auta_int.h"
#include "town_int.h"
#include "woda.h"
#include "kx_water.h"
#include "kx_board.h"
#include "kx_weather.h"
#include "kx_prof.h"
#include <stdio.h>

extern KxWeather g_wx;
#define SINK 0.64f  /* tyle pod lustrem wody są stopy pływaka: oczy 27 cm nad falą */
#define DEEP 0.58f  /* płycej się brodzi */
static struct { int on; float y, v, ph, wade, tired, bub, cold; int soak; int lad; float lt, lx, lz, ly; int told; HumanAnim an; } P;
static int city(void) { return S.maps[W.map].city != NULL; }
static float ez(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }
static float rnd1(void) { return (rand() & 1023) / 1023.0f; }
int plyw_on(void) { return P.on; }
int plyw_seen(float x, float z) {
  if (!city() || W.gy > -0.35f) return 1;
  float y0 = world_ground(x, z) + 0.82f, y1 = W.gy + 0.72f, dx = W.px - x, dz = W.pz - z; int n = (int)(sqrtf(dx * dx + dz * dz) * 3) + 1;
  for (int i = 1; i < n; i++) { float t = (float)i / n; if (world_ground(x + dx * t, z + dz * t) > y0 + (y1 - y0) * t + 0.02f) return 0; }
  return 1;
}
int plyw_shore(float x, float z, float *sx, float *sz) {
  if (!city() || !(P.on || W.gy < -0.9f)) return 0;
  float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz); if (d < 0.01f) { dx = 1; d = 1; } dx /= d; dz /= d;
  for (float t = 0; t < d; t += 0.2f) { float X = W.px + dx * t, Z = W.pz + dz * t; if (woda_kind((int)floorf(X), (int)floorf(Z)) == 0 && !world_solid_at(X, Z) && world_ground(X, Z) > -0.4f) { *sx = X + dx * 0.25f; *sz = Z + dz * 0.25f; return 1; } }
  *sx = x; *sz = z; return 1;
}
int plyw_soak(void) { return P.soak; }
float plyw_wade(void) { return P.on ? 1 : P.wade; }
static int wet_tile(int c, float gy) { return c == '~' || (woda_deck(c) && gy < -0.45f); }
/* E przy drabince; w wodzie widać podpowiedź */
static int ladder(float x, float z) {
  int n, b = -1; const WaLadder *l = woda_ladders(&n); float bd = 1.0f;
  for (int k = 0; k < n; k++) { float dx = l[k].x - x, dz = l[k].z - z, d = sqrtf(dx * dx + dz * dz); if (d < bd) { bd = d; b = k; } }
  return b;
}
int plyw_solid(int c, float x, float z) {
  float low = P.on ? W.gy + SINK - 0.32f : W.gy;
  if (c == '~') {
    if (P.on || P.wade > 0.02f || W.gy - kxwa_bed(x, z) < 0.35f) return 0;
    int ix = (int)floorf(W.px), iz = (int)floorf(W.pz), h = TT(ix, iz);
    if (h == '+' || h == '*') return W.jumpY < 0.12f; /* balustrada mostu: trzeba skoczyć */
    return !(W.jumpY > 0.02f || in.held[BTN_RUN]);    /* z nabrzeża i mola nie spada się przypadkiem */
  }
  if (tile_move_solid(c)) return 1;
  if ((P.on || W.gy < -0.4f) && !(woda_deck(c) && W.gy < -0.45f)) return world_ground_at(x, W.gy, z) > low + 0.34f + W.jumpY; /* mur nabrzeża */
  return 0;
}
void plyw_move(float *spd) {
  if (!city()) { P.on = 0; P.wade = 0; return; }
  if (P.on) {
    float vx, vz, st = 0.72f + 0.55f * fmaxf(0, sinf(P.ph * 6.2832f)); int fast = in.held[BTN_RUN] && P.tired < 1; kxwa_flow(W.px, W.pz, &vx, &vz);
    *spd = (fast ? 1.45f : 0.95f) / 60 * st; W.crouch = 0; W.vx += vx * 0.045f; W.vz += vz * 0.045f;
    int mv = in.held[BTN_UP] || in.held[BTN_DOWN] || in.held[BTN_SL] || in.held[BTN_SR]; float was = P.ph;
    P.ph += (mv ? fast ? 0.95f : 0.68f : 0.36f) / 60; P.tired = CLAMP(P.tired + (fast && mv ? 1 / 9.0f : -1 / 7.0f) / 60, 0, 1.15f);
    if (was < 0.55f && P.ph >= 0.55f) { sfx_play_pan(SFX_WETSTEP, mv ? 0.55f : 0.25f, 0); kxwa_ring(W.px + sinf(W.yaw) * 0.35f, W.pz + cosf(W.yaw) * 0.35f, mv ? 0.55f : 0.3f); if (mv && fast) splash_at(W.px + sinf(W.yaw) * 0.42f, W.gy + SINK, W.pz + cosf(W.yaw) * 0.42f, 0, 0, 0.08f); }
    if (P.ph >= 1) P.ph -= 1;
  } else *spd *= 1 - 0.62f * P.wade;
}
void plyw_after(void) {
  float was = W.gy; int c = TT((int)floorf(W.px), (int)floorf(W.pz));
  if (!city()) { W.gy = world_ground_at(W.px, W.gy, W.pz); return; }
  if (P.lad) return;
  float g = world_ground_at(W.px, P.on ? fminf(W.gy, -0.5f) : W.gy + W.jumpY, W.pz), lv = kxwa_level(W.px, W.pz), d = lv - g; int wet = lv > -90 && d > 0 && (wet_tile(c, was) || g < lv);
  if (!wet) { if (P.soak > 0) P.soak--; P.on = 0; P.wade = 0; P.cold = fmaxf(0, P.cold - 1 / 1500.0f); if (g < was - 0.35f && !town_level(W.px, was, W.pz)) { if (W.jumpY <= 0) W.vy = 0; W.jumpY = fmaxf(W.jumpY, 0) + was - g; } else if (g > was && W.jumpY > 0) W.jumpY = fmaxf(0.001f, W.jumpY - (g - was)); /* wskoczył na wyższy stopień */ W.gy = g; return; }
  if (!P.on) {
    float y = was + W.jumpY;
    if (d > DEEP && y <= lv - 0.42f) { /* woda sięga piersi: płynie; po skoku najpierw znika pod powierzchnią */
      float v = W.jumpY > 0 ? W.vy : 0; P.on = 1; P.y = y; P.v = v * 0.85f; W.jumpY = 0; W.vy = 0; W.landT = 0; W.gy = y; P.ph = 0;
      if (v < -0.9f) { float k = CLAMP(-v / 3.5f, 0.3f, 1); sfx_play(SFX_SPLASH); for (int q = 0; q < 2 + (int)(k * 4); q++) splash_at(W.px + sinf(W.yaw) * 0.25f + (rnd1() - 0.5f) * 0.3f, lv + 0.02f, W.pz + cosf(W.yaw) * 0.25f + (rnd1() - 0.5f) * 0.3f, 0, 0, 0.5f + 0.9f * k); kxwa_ring(W.px, W.pz, 1.2f + k); P.bub = 0.8f * k; }
      if (!P.told) { P.told = 1; ui_toast("Z wody wychodzi się plażą albo po drabince w murze (E)"); }
    } else {
      if (was - g > 0.35f) { if (W.jumpY <= 0) W.vy = 0; W.jumpY = fmaxf(W.jumpY, 0) + was - g; }
      W.gy = g; float w = CLAMP((d - W.jumpY) / DEEP, 0, 1); if (w > 0.12f && P.wade < 0.02f && W.vy < -1) { sfx_play(SFX_SPLASH); splash_at(W.px, lv, W.pz, 0, 0, 0.7f); kxwa_ring(W.px, W.pz, 1); } P.wade += (w - P.wade) * 0.3f; return;
    }
  }
  float target = lv + (kxwa_h(W.px, W.pz) - lv) * 0.85f - SINK + (P.tired > 0.9f ? -0.05f : 0) + 0.018f * sinf(P.ph * 6.2832f), a = (target - P.y) * 15 - P.v * (P.y < target - 0.1f ? 4.4f : 5.5f);
  P.v += a / 60; P.y += P.v / 60; if (P.y < g) { P.y = g; P.v = fmaxf(0, P.v); }
  if (P.bub > 0) P.bub -= 1.0f / 60;
  if (W.time % 60 == 0 && !scena_frozen()) { /* zimna woda: latem można pływać długo, w październiku półtorej minuty, zimą krótko */
    float t = kxw_temperature(game_doy(), 14), was_ = P.cold; P.cold += 1 / CLAMP(95 + (t - 11) * 14, 28, 600); P.soak = 1500;
    if (was_ < 0.7f && P.cold >= 0.7f) ui_toast("Woda jest lodowata. Drętwieją ci ręce");
    if (P.cold > 1) world_hurt_player(3);
  }
  if (d < DEEP - 0.03f) { P.on = 0; P.wade = 1; W.gy = g; return; }
  W.gy = P.y; P.wade = 1;
}
int plyw_use(void) {
  int k; const WaLadder *l; int n;
  if (!P.on || P.lad || (k = ladder(W.px, W.pz)) < 0) return P.on;
  l = woda_ladders(&n) + k; P.lad = k + 1; P.lt = 0; P.lx = W.px; P.lz = W.pz; P.ly = W.gy; (void)l; sfx_play(SFX_WETSTEP); return 1;
}
const char *plyw_hint(void) { return P.on && !P.lad && ladder(W.px, W.pz) >= 0 ? "Wejdź po drabince" : NULL; }
static void climb(void) { /* po szczeblach: podciąga się skokami, na koniec przekracza koronę muru */
  int n; const WaLadder *l = woda_ladders(&n) + P.lad - 1; P.lt += 1.0f / 60; const float A = 0.35f, T = 2.1f; float t = P.lt; W.ppx = W.px; W.ppz = W.pz; W.vx = W.vz = 0;
  float a = ez(t / A), up = CLAMP((t - A) / (T - A), 0, 1), s = up * 4, y0 = kxwa_level(P.lx, P.lz) - SINK, top = world_ground_at(l->x + l->nx * 0.4f, 0, l->z + l->nz * 0.4f), y1 = y0 + (top - y0) * ((floorf(s) + ez(s - floorf(s))) / 4), out = ez((up - 0.72f) / 0.28f) * 0.70f;
  float bx = l->x - l->nx * 0.31f, bz = l->z - l->nz * 0.31f; W.px = P.lx + (bx - P.lx) * a + l->nx * out; W.pz = P.lz + (bz - P.lz) * a + l->nz * out; W.gy = P.ly + (y0 - P.ly) * a + (y1 - y0);
  float yw = atan2f(l->nx, l->nz), dy = yw - W.yaw; while (dy > PI_F) dy -= 2 * PI_F; while (dy < -PI_F) dy += 2 * PI_F; W.yaw += dy * 0.08f; W.pitch += (0.12f * (1 - up) - 0.25f * out - W.pitch) * 0.08f;
  static float ls; if (floorf(s) != floorf(ls) && t > A) sfx_play_pan(SFX_STEP, 0.5f, 0); ls = s;
  if (t < 1.0f && (W.time & 3) == 0) splash_at(W.px, y0 + SINK, W.pz, 0, 0, 0.05f);
  if (up >= 1) { P.lad = 0; P.on = 0; P.wade = 0; W.gy = top; world_eye_set(top + 0.78f); }
}
/* wyjście z auta, które stoi w wodzie: od razu do wody, bez zabawy z klamką */
void plyw_leave_car(int i) {
  Car *c = &cars[i]; float best = -9, bx = c->x, bz = c->z; /* burta bliżej brzegu i niezastawiona */
  for (int k = 0; k < 4; k++) { float a = c->ang + (k < 2 ? k ? -1 : 1 : k == 2 ? 0 : 2) * PI_F / 2, r = k < 2 ? 0.85f : 1.55f, x = c->x + cosf(a) * r, z = c->z - sinf(a) * r; if (!woda_kind((int)floorf(x), (int)floorf(z)) && c->y < -0.4f) continue; float s = -kxwa_sd(x, z) - (k > 1 ? 0.6f : 0); if (s > best) { best = s; bx = x; bz = z; } }
  W.px = W.ppx = bx; W.pz = W.ppz = bz; W.yaw = c->ang + PI_F / 2; W.pitch = 0; W.vx = W.vz = 0; W.jumpY = 0; W.vy = 0; c->openTo[DR_L] = 0.6f;
  float lv = kxwa_level(bx, bz); P.on = 0; P.wade = 0.5f; W.gy = fminf(c->y, lv - 0.45f); if (lv > -90 && lv - kxwa_bed(bx, bz) > DEEP) { P.on = 1; P.y = W.gy; P.v = 0; P.ph = 0; P.told = 1; } world_eye_set(W.gy + 0.78f);
  sfx_play(SFX_CARDOOR2); sfx_play_at(SFX_SPLASH, 2);
}
int car_afloat(int i) { if (i < 0 || i >= ncars) return 0; KxVehicle *v = kxv(cars[i].veh); KxBody *b = v ? kxp_body(v->body) : NULL; return b && b->wet > 0.25f; }

/* ---------------------------------------------------------------- auta w wodzie */
void auta_woda(float dt) {
  if (!city()) return;
  static float was[MAXCARS], deep[MAXCARS];
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; if (!c->alive) { was[i] = deep[i] = 0; continue; }
    if (c->y > -0.10f && c->flood <= 0) { was[i] = 0; deep[i] = 0; continue; }
    KxVehicle *v = kxv(c->veh); KxBody *b = v ? kxp_body(v->body) : NULL; if (!b) continue;
    float wet = b->wet, d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz)), lv = kxwa_level(c->x, c->z), sp = sqrtf(b->v.x * b->v.x + b->v.z * b->v.z); int me = i == drive;
    if (b->sleeping && b->wet > 0) b->wet = wet = b->p.y < lv - 0.3f ? 1 : wet;
    if (wet > 0.05f && was[i] <= 0.05f) { /* wpada z hukiem */
      float k = CLAMP((sp + 1.5f * fmaxf(0, -b->v.y)) / 7, 0.15f, 1.3f); if (d < 45) { sfx_play_at(SFX_SPLASH, d * 0.5f); if (k > 0.5f) sfx_play_at(SFX_SPLASH, d * 0.5f + 1.5f); }
      V3 f = kxp_to_world(v->body, v3(1.0f, 0, 0)); for (int q = 0; q < (int)(3 + 9 * k); q++) { float a = rnd1() * 6.28f, r = 0.4f + rnd1() * 0.7f; splash_at(f.x + cosf(a) * r, lv + 0.03f, f.z + sinf(a) * r, b->v.x * 0.35f, b->v.z * 0.35f, 0.5f + 1.3f * k); } kxwa_ring(c->x, c->z, 1.5f + 2 * k); if (me) gfx_shake((int)(5 + 8 * k));
    }
    was[i] = wet;
    if (wet > 0.22f) { /* silnik zalany; woda wdziera się szparami, otwartą kabiną szybciej */
      float rate = car_open(c->type) || (c->gone & (GB_WINL | GB_WINR | 1u << CP_GLF)) || c->open[DR_L] > 0.2f ? 1 / 7.0f : 1 / 15.0f; c->flood = fminf(1, c->flood + dt * rate * (0.4f + wet));
      if (c->flood > 0.06f && c->eng >= 1) { c->eng = 0; static int told; if (me && (W.time - told > 1800 || W.time < told || !told)) { told = W.time; ui_toast("Silnik zalany. Uciekaj z auta — E"); if (d < 20) sfx_play_at(SFX_CRIT, 6); } }
      c->hp = fminf(c->hp, 100 - 90 * c->flood); c->fireT = 0; /* gaśnie */ c->wedgeT = 0;
      if (c->ai && !c->mis) { if (c->type == VT_POLICE) c->hp = 0; else c->ai = 0; }
      b->sleepT = 0; b->sleeping = b->sleeping && c->flood >= 1;
      if (d < 40 && c->flood > 0.25f && (W.time + i * 7) % (c->flood > 0.9f ? 13 : 7) == 0 && deep[i] < 14) { float a = rnd1() * 6.28f, r = rnd1() * 0.7f, x = c->x + cosf(a) * r, z = c->z + sinf(a) * r; splash_at(x, lv + 0.01f, z, 0, 0, 0.04f); kxwa_ring(x, z, 0.2f); if (rnd1() < 0.4f) sfx_play_at(SFX_WETSTEP, d * 0.6f + 4); } /* bąble */
    } else if (c->flood > 0) { c->flood = fmaxf(0, c->flood - dt / 25); c->hp = fmaxf(c->hp, 5); }
    b->buoy = 1.95f - 1.25f * c->flood; b->trim = 0.16f + 0.30f * c->flood;
    if (sp > 0.4f && wet > 0.05f && wet < 0.9f) kxwa_boat(c->x, c->z, b->v.x / sp, b->v.z / sp, sp, 2.0f, 0.8f);
    if (wet > 0.98f && c->flood >= 1) {
      deep[i] += dt;
      if (me && deep[i] > 0.4f) { if (deep[i] > 5 || W.time % 30 == 0) H.hp = H.hp > 8 ? H.hp - 3 : H.hp; if (deep[i] > 4.5f) { plyw_leave_car(i); drive = -1; audio_engine(0, 0); } }
      if (!me && deep[i] > 20 && (d > 25 || deep[i] > 60)) { int own = c->own; deep[i] = 0; if (!garage_sunk(i) && own != 1) cars_remove(i); }
    } else deep[i] = 0;
  }
}

/* w kabinie nie widać jeziora: woda podnosi się w niej osobno, od podłogi */
void auta_woda_draw(const Car *c, const M4 *body) {
  if (r_shadow_active()) return;
  static GMesh q; if (!q.vao) { MB m; mb_init(&m); mb_paint(0xFF3E5A5E, L_WATER); P_.flags = VF_WATER; P_.uvs = 0.6f; mb_quad_world(&m, v3(-1, 0, 1), v3(1, 0, 1), v3(1, 0, -1), v3(-1, 0, -1)); q = gm_upload(&m); mb_free(&m); }
  const HingeSpec *h = &HINGE[c->type]; float x0 = CAB[c->type].b - 0.52f, x1 = h->hood[0] + 0.02f, w = h->door[3] - 0.015f, y0 = h->door[2] - 0.06f; V3 mid = v3((x0 + x1) / 2, y0 + 0.5f, 0), p = m4_point(*body, mid);
  r_water_dry(p, m4_dir(*body, v3(1, 0, 0)), m4_dir(*body, v3(0, 1, 0)), m4_dir(*body, v3(0, 0, 1)), v3((x1 - x0) / 2, 0.5f, w));
  if (c->flood > 0.04f) { V3 fl = m4_point(*body, v3(mid.x, y0 + 0.02f, 0)); float lv = kxwa_h(p.x, p.z), y = fl.y + (lv - fl.y) * CLAMP(c->flood * 1.15f, 0, 1); if (y > fl.y) { V3 f = m4_dir(*body, v3(1, 0, 0)); M4 m = m4_mul(m4_translate(p.x, y, p.z), m4_mul(m4_roty(atan2f(-f.z, f.x)), m4_scale((x1 - x0) / 2, 1, w * 0.97f))); r_draw(&q, &m, 0); } }
}
/* ---------------------------------------------------------------- łodzie */
enum { B_KUTER, B_WIOSLO, B_ZAGIEL, B_KACZKA, B_N };
typedef struct { int kind, moored, wake; float x, z, yaw, cx, cz, rx, rz, a, sp, y, vy, rl, vr, pt, vp, s; float ph; } Boat;
#define MAXB 64
static Boat B[MAXB]; static int nb; static GMesh BM[B_N];
/* kadłub z przekrojów: szerokość i kil zmieniają się wzdłuż łodzi; in: widać też wnętrze */
static void hull(float L, float Bw, float dr, float fb, uint32_t col, uint32_t low, int open_) {
  enum { N = 12 }; V3 p[N + 1][5];
  for (int s = 0; s <= N; s++) {
    float u = (float)s / N, x = -L / 2 + L * u, w = Bw * 0.5f * (u < 0.5f ? 0.78f + 0.22f * sinf(u * PI_F) : powf(cosf((u - 0.5f) * PI_F), 0.62f)), k = -dr * (u < 0.85f ? 1 : 1 - (u - 0.85f) / 0.15f * 0.9f), sh = fb + fb * 0.45f * (u - 0.4f) * (u - 0.4f) * 2.2f; w = fmaxf(w, 0.004f); float xs = x + (u > 0.7f ? (u - 0.7f) * 0.10f * L : 0);
    p[s][0] = v3(x, k, 0); p[s][1] = v3(x, k * 0.80f, w * 0.52f); p[s][2] = v3((x + xs) / 2, 0.015f, w * 0.90f); p[s][3] = v3(xs, sh, w); p[s][4] = v3(xs, sh, w * 0.93f);
  }
  for (int side = -1; side <= 1; side += 2) for (int s = 0; s < N; s++) for (int q = 0; q < 3; q++) {
    V3 a = p[s][q], b = p[s + 1][q], c = p[s + 1][q + 1], d = p[s][q + 1]; a.z *= side; b.z *= side; c.z *= side; d.z *= side; mb_paint(q < 2 ? low : col, L_PAINT); P_.uvs = 0.8f;
    if (side > 0) mb_quad_world(O, a, b, c, d); else mb_quad_world(O, b, a, d, c);
    if (q == 2) { V3 e = p[s][4], f = p[s + 1][4]; e.z *= side; f.z *= side; mb_paint(0xFF8A6A48, L_WOOD); if (side > 0) mb_quad_world(O, d, c, f, e); else mb_quad_world(O, c, d, e, f); if (open_) { V3 g = v3(p[s][2].x, 0.05f, p[s][2].z * side * 0.92f), h = v3(p[s + 1][2].x, 0.05f, p[s + 1][2].z * side * 0.92f); mb_paint(0xFFB8976A, L_WOOD_LIGHT); if (side > 0) mb_quad_world(O, h, g, e, f); else mb_quad_world(O, g, h, f, e); } }
  }
  for (int side = -1; side <= 1; side += 2) for (int q = 0; q < 3; q++) { V3 a = p[0][q], b = p[0][q + 1], c = v3(b.x, b.y, 0), d = v3(a.x, a.y, 0); a.z *= side; b.z *= side; mb_paint(q < 2 ? low : col, L_PAINT); if (side > 0) mb_quad_world(O, d, a, b, c); else mb_quad_world(O, a, d, c, b); }
  for (int s = 0; s < N; s++) { float y0 = open_ ? 0.05f : p[s][3].y - 0.05f, y1 = open_ ? 0.05f : p[s + 1][3].y - 0.05f, w0 = open_ ? p[s][2].z * 0.92f : p[s][4].z, w1 = open_ ? p[s + 1][2].z * 0.92f : p[s + 1][4].z, x0 = open_ ? p[s][2].x : p[s][4].x, x1 = open_ ? p[s + 1][2].x : p[s + 1][4].x; mb_paint(open_ ? 0xFF9A7A50 : 0xFFB89A70, L_WOODFLOOR); mb_quad_world(O, v3(x0, y0, -w0), v3(x0, y0, w0), v3(x1, y1, w1), v3(x1, y1, -w1)); }
}
static void meshes(void) {
  if (BM[0].vao) return;
  MB m; mb_init(&m); MB *so = O; O = &m;
  /* kuter rybacki: sterówka z oknami, komin, maszt z bomem, skrzynie na ryby, opony na burtach */
  hull(5.6f, 1.7f, 0.42f, 0.42f, 0xFF2E4A5E, 0xFF7A2A22, 0);
  mb_paint(0xFFF0ECE0, L_PAINT); mb_box_faces(O, v3(-1.9f, 0.3f, -0.48f), v3(-0.4f, 1.22f, 0.48f), 63 & ~4); mb_paint(0xFF6A7A84, L_WINDOW); mb_box(O, v3(-1.75f, 0.80f, -0.487f), v3(-0.95f, 1.08f, 0.487f)); mb_box(O, v3(-0.41f, 0.80f, -0.38f), v3(-0.393f, 1.08f, 0.38f));
  mb_paint(0xFFA83A2C, L_PAINT); mb_box(O, v3(-2.0f, 1.22f, -0.55f), v3(-0.25f, 1.28f, 0.55f)); mb_paint(0xFF22201E, L_METAL); mb_cyl(O, v3(-1.5f, 1.28f, 0), 0.10f, 0.09f, 0.55f, 10, 2); mb_paint(0xFFB03028, L_PAINT); mb_cyl(O, v3(-1.5f, 1.56f, 0), 0.105f, 0.105f, 0.12f, 10, 0);
  mb_paint(0xFF7A5C3C, L_WOOD); mb_cyl(O, v3(0.9f, 0.32f, 0), 0.05f, 0.03f, 2.2f, 7, 2); mb_beam(O, v3(0.9f, 0.95f, 0), v3(-0.15f, 1.75f, 0), 0.025f); mb_paint(0xFF2A2826, L_METAL); mb_beam(O, v3(0.9f, 2.45f, 0), v3(2.75f, 0.62f, 0), 0.006f); mb_beam(O, v3(0.9f, 2.45f, 0), v3(-1.0f, 1.28f, 0), 0.006f); mb_beam(O, v3(0.9f, 2.2f, 0), v3(-0.12f, 1.75f, 0), 0.006f);
  for (int k = 0; k < 3; k++) { mb_paint(0xFFB08A58, L_CRATE); mb_box(O, v3(0.05f + k * 0.02f, 0.34f + (k == 2) * 0.17f, k == 1 ? 0.08f : -0.42f + (k == 2) * 0.2f), v3(0.55f, 0.50f + (k == 2) * 0.17f, k == 1 ? 0.42f : -0.08f + (k == 2) * 0.2f)); }
  mb_paint(0xFF4A5A3A, L_LINEN); mb_sphere(O, v3(1.5f, 0.36f, 0.05f), 0.34f, 0.12f, 0.28f, 8); mb_paint(0xFF1C1A1A, L_TIRE); for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) mb_cyl_z(O, v3(-1.6f + k * 1.3f, 0.20f, s * (0.86f - 0.02f * (k == 0))), 0.13f, 0.08f, 10, 3);
  mb_paint(0xFFFFE8B8, L_WHITE); P_.emis = 0.9f; P_.flags = VF_NIGHT; mb_sphere(O, v3(0.9f, 2.55f, 0), 0.05f, 0.06f, 0.05f, 7); BM[B_KUTER] = gm_upload(&m); mb_reset(&m);
  /* łódź wiosłowa: ławki, wiosła złożone wzdłuż burt */
  hull(2.1f, 0.78f, 0.12f, 0.24f, 0xFFD8D0BC, 0xFF3E5A4A, 1);
  mb_paint(0xFF9A7448, L_WOOD); for (int k = 0; k < 3; k++) { float x = -0.72f + k * 0.62f, w = k == 0 ? 0.30f : 0.35f - 0.03f * (k == 2); mb_box(O, v3(x - 0.08f, 0.17f, -w), v3(x + 0.08f, 0.19f, w)); }
  mb_paint(0xFFC8A878, L_WOOD_LIGHT); for (int s = -1; s <= 1; s += 2) { mb_beam(O, v3(-0.75f, 0.21f, s * 0.20f), v3(0.62f, 0.22f, s * 0.16f), 0.012f); mb_box(O, v3(0.55f, 0.205f, s * 0.16f - 0.045f), v3(0.86f, 0.22f, s * 0.16f + 0.045f)); } BM[B_WIOSLO] = gm_upload(&m); mb_reset(&m);
  /* jacht: kadłub, kabina, maszt, grot i fok wybrzuszone wiatrem */
  hull(4.6f, 1.35f, 0.40f, 0.34f, 0xFFF4F0E6, 0xFF2A3A5A, 0);
  mb_paint(0xFFF0E6CC, L_PAINT); mb_box_faces(O, v3(-0.4f, 0.26f, -0.36f), v3(0.9f, 0.50f, 0.36f), 63 & ~4); mb_paint(0xFFD8B888, L_WOOD_LIGHT); mb_cyl(O, v3(0.5f, 0.28f, 0), 0.045f, 0.028f, 5.2f, 7, 2); mb_beam(O, v3(0.5f, 0.75f, 0), v3(-2.1f, 0.80f, 0.22f), 0.028f);
  for (int side = 0; side < 2; side++) for (int r = 0; r < 10; r++) for (int q = 0; q < 8; q++) for (int f = 0; f < 2; f++) { /* f: 0 grot, 1 fok */
    V3 c[4]; for (int k = 0; k < 4; k++) { float v = (r + (k > 1)) / 10.0f, u = (q + (k == 1 || k == 2)) / 8.0f, w = f ? 1.45f * (1 - v) : 2.5f * powf(1 - v, 0.85f) + 0.06f, x = f ? 2.15f - 1.6f * v - w * u : 0.44f - w * u, y = f ? 0.62f + 3.6f * v + (u - 0.2f) * 0.1f * (1 - v) : 0.86f + 4.3f * v; c[k] = v3(x, y, 0.30f * sinf(u * PI_F * 0.8f) * sinf((v * 0.8f + 0.15f) * PI_F) + (f ? 0.05f : 0.22f * u * (1 - v))); }
    mb_paint(0xFFF2EAD6, L_LINEN); P_.uvs = 0.5f; if (side) mb_quad_world(O, c[0], c[1], c[2], c[3]); else mb_quad_world(O, c[1], c[0], c[3], c[2]); }
  BM[B_ZAGIEL] = gm_upload(&m); mb_reset(&m);
  /* kaczka krzyżówka */
  mb_paint(0xFF9A8A74, L_WHITE); mb_sphere(O, v3(0, 0.035f, 0), 0.115f, 0.055f, 0.062f, 9); mb_paint(0xFF5A4A3E, L_WHITE); mb_sphere(O, v3(0.055f, 0.040f, 0), 0.062f, 0.048f, 0.050f, 8); mb_paint(0xFF2A2624, L_WHITE); mb_sphere(O, v3(-0.105f, 0.055f, 0), 0.040f, 0.018f, 0.024f, 6);
  mb_paint(0xFF1E5A3A, L_WHITE); mb_cyl(O, v3(0.080f, 0.050f, 0), 0.022f, 0.018f, 0.065f, 7, 0); mb_sphere(O, v3(0.092f, 0.128f, 0), 0.032f, 0.027f, 0.025f, 8); mb_paint(0xFFE0A830, L_WHITE); mb_sphere(O, v3(0.132f, 0.121f, 0), 0.026f, 0.007f, 0.013f, 6); mb_paint(0xFFF4F0E8, L_WHITE); mb_cyl(O, v3(0.081f, 0.078f, 0), 0.0225f, 0.0205f, 0.009f, 7, 0);
  BM[B_KACZKA] = gm_upload(&m); mb_free(&m); O = so;
}
static Boat *add(int kind, float x, float z, float yaw) { if (nb >= MAXB) return NULL; Boat *b = &B[nb++]; memset(b, 0, sizeof *b); b->kind = kind; b->x = x; b->z = z; b->yaw = yaw; b->moored = 1; b->s = 1; b->ph = nb * 1.7f; b->y = kxwa_level(x, z); return b; }
static void sail(int kind, float cx, float cz, float rx, float rz, float a, float sp) { Boat *b = add(kind, cx, cz, 0); if (b) { b->moored = 0; b->cx = cx; b->cz = cz; b->rx = rx; b->rz = rz; b->a = a; b->sp = sp; b->wake = 1; b->y = kxwa_level(cx - rx, cz); if (b->y < -90) b->y = -0.8f; } }
void woda_reset(void) {
  nb = 0; memset(&P, 0, sizeof P); if (!city() || !G) return;
  for (int i = 0; i < G->ndeco; i++) if (G->deco[i].kind == DK_BOAT) add(B_KUTER, G->deco[i].x, G->deco[i].z, G->deco[i].yaw);
  int n; const WaLadder *l = woda_ladders(&n);
  for (int k = 0; k < n && nb < 26; k++) if (k % 4 == 1) { float x = l[k].x - l[k].nx * 0.62f + l[k].nz * 1.7f, z = l[k].z - l[k].nz * 0.62f + l[k].nx * 1.7f; if (kxwa_sd(x, z) > 0.35f && woda_kind((int)floorf(x), (int)floorf(z)) >= 2) add(B_WIOSLO, x, z, atan2f(-l[k].nx, l[k].nz) + (k & 4 ? PI_F : 0)); }
  sail(B_KUTER, 384, 112, 27, 74, 0.6f, 1.7f); sail(B_ZAGIEL, 378, 30, 22, 46, 2.4f, 1.1f); sail(B_ZAGIEL, 356, 206, 19, 52, 4.4f, 1.25f); sail(B_KUTER, 402, 214, 30, 60, 3.0f, 1.9f);
  for (int z = 0; z < S.maps[W.map].h; z++) for (int x = 0; x < S.maps[W.map].w && nb < MAXB - 2; x++) if (woda_kind(x, z) == 1 && (x * 7 + z * 13) % 23 == 0 && kxwa_sd(x + 0.5f, z + 0.5f) > 1) { Boat *b = add(B_KACZKA, x + 0.5f, z + 0.5f, (float)(x + z)); if (b) { b->moored = 0; b->cx = b->x; b->cz = b->z; b->s = 0.9f + 0.02f * (x % 9); } }
}
static void boats_list(void) { for (int i = 0; i < nb; i++) fprintf(stderr, "[lodz] %d rodzaj %d: %.1f %.1f\n", i, B[i].kind, B[i].x, B[i].z); }
static void boats(float dt) {
  for (int i = 0; i < nb; i++) {
    Boat *b = &B[i]; float dx = b->x - W.px, dz = b->z - W.pz, d2 = dx * dx + dz * dz; int duck = b->kind == B_KACZKA;
    if (!b->moored && !duck) { float r = sqrtf(b->rx * b->rx * sinf(b->a) * sinf(b->a) + b->rz * b->rz * cosf(b->a) * cosf(b->a)); b->a += b->sp / fmaxf(r, 4) * dt; b->x = b->cx + b->rx * cosf(b->a); b->z = b->cz + b->rz * sinf(b->a); b->yaw = atan2f(-b->rz * cosf(b->a), -b->rx * sinf(b->a)); if (d2 < 95 * 95) kxwa_boat(b->x, b->z, cosf(b->yaw), -sinf(b->yaw), b->sp, b->kind == B_KUTER ? 5.6f : 4.6f, b->kind == B_KUTER ? 1.7f : 1.35f); }
    if (duck) { /* pływa od punktu do punktu, czasem odpoczywa, przed człowiekiem ucieka */
      if (d2 > 45 * 45) continue;
      float tx = b->cx - b->x, tz = b->cz - b->z, d = sqrtf(tx * tx + tz * tz), want = 0; b->ph -= dt;
      if (d2 < 2.6f * 2.6f) { float x = b->x + dx, z = b->z + dz; if (kxwa_sd(x, z) > 0.5f) { b->cx = x; b->cz = z; } want = 0.75f; } else if (b->ph <= 0) { b->ph = 3 + 9 * rnd1(); float a = rnd1() * 6.28f, x = b->x + cosf(a) * 2.5f, z = b->z + sinf(a) * 2.5f; if (kxwa_sd(x, z) > 0.6f && woda_kind((int)floorf(x), (int)floorf(z)) == 1) { b->cx = x; b->cz = z; } }
      if (d > 0.15f) { if (want < 0.1f) want = 0.24f; float dy = atan2f(-tz, tx) - b->yaw; while (dy > PI_F) dy -= 2 * PI_F; while (dy < -PI_F) dy += 2 * PI_F; b->yaw += CLAMP(dy, -1.8f * dt, 1.8f * dt); } b->sp += (want - b->sp) * 1.5f * dt;
      float nx = b->x + cosf(b->yaw) * b->sp * dt, nz = b->z - sinf(b->yaw) * b->sp * dt; if (kxwa_sd(nx, nz) > 0.3f) { b->x = nx; b->z = nz; } if (b->sp > 0.12f && (W.time + i * 11) % 34 == 0) kxwa_ring(b->x, b->z, 0.10f + 0.1f * b->sp); b->y = kxwa_h(b->x, b->z); continue;
    }
    if (d2 > 120 * 120) { b->y = -0.8f; continue; }
    /* fala pod dziobem, rufą i burtami; masa wygładza ruch */
    float L = b->kind == B_WIOSLO ? 0.8f : 1.9f, w = b->kind == B_WIOSLO ? 0.3f : 0.6f, c = cosf(b->yaw), s = -sinf(b->yaw), f = kxwa_h(b->x + c * L, b->z + s * L), r = kxwa_h(b->x - c * L, b->z - s * L), p = kxwa_h(b->x - s * w, b->z + c * w), q = kxwa_h(b->x + s * w, b->z - c * w), k = b->kind == B_WIOSLO ? 30 : 9, cd = b->kind == B_WIOSLO ? 5 : 2.6f;
    float y = (f + r + p + q) * 0.25f; if (y < -90) y = -0.8f; float pt = atan2f(f - r, 2 * L), rl = atan2f(p - q, 2 * w) * 0.8f + (b->kind == B_ZAGIEL ? -0.16f : 0);
    b->vy += ((y - b->y) * k * 2 - b->vy * cd * 1.6f) * dt; b->y += b->vy * dt; b->vp += ((pt - b->pt) * k - b->vp * cd) * dt; b->pt += b->vp * dt; b->vr += ((rl - b->rl) * k - b->vr * cd) * dt; b->rl += b->vr * dt;
    if (d2 < 9 && P.on) { /* pływak nie wpływa w kadłub */
      float lx = -dx * c - dz * s, lz = dx * s - dz * c, hl = L * 1.4f, hw = b->kind == B_WIOSLO ? 0.40f : 0.85f, R = 0.25f; if (fabsf(lx) < hl + R && fabsf(lz) < hw + R) { float ox = hl + R - fabsf(lx), oz = hw + R - fabsf(lz); if (oz < ox) lz += lz < 0 ? -oz : oz; else lx += lx < 0 ? -ox : ox; W.px = b->x + lx * c - lz * s; W.pz = b->z + lx * s + lz * c; }
    }
  }
}
void woda_draw(void) {
  if (!city() || !g_render || !nb) return;
  meshes(); float al = 0; (void)al;
  for (int i = 0; i < nb; i++) {
    Boat *b = &B[i]; float R = b->kind == B_KUTER ? 3.2f : b->kind == B_ZAGIEL ? 4 : b->kind == B_WIOSLO ? 1.2f : 0.2f, dx = b->x - g_camPos.x, dz = b->z - g_camPos.z, lim = b->kind == B_KACZKA ? 30 : b->kind == B_WIOSLO ? 70 : 150; if (dx * dx + dz * dz > lim * lim || !r_visible_sphere(b->x, b->y + R * 0.4f, b->z, R)) continue;
    if (b->kind == B_WIOSLO && dx * dx + dz * dz < 14 * 14) { V3 u = v3(0, 1, 0); float c = cosf(b->yaw), s = -sinf(b->yaw); r_water_dry(v3(b->x + c * 0.05f, b->y + 0.30f, b->z + s * 0.05f), v3(c, 0, s), u, v3(-s, 0, c), v3(0.62f, 0.32f, 0.27f)); } /* w łódce jest sucho */
    M4 m = m4_mul(m4_translate(b->x, b->y, b->z), m4_mul(m4_roty(b->yaw), m4_mul(m4_rotz(b->pt), m4_mul(m4_rotx(b->rl), m4_scale(b->s, b->s, b->s))))); r_draw(&BM[b->kind], &m, 0);
  }
}

/* ---------------------------------------------------------------- brzeg: odgłosy; krok */
void woda_tick(void) {
  static int mapWas = -1;
  if (mapWas != W.map) { mapWas = W.map; woda_reset(); if (KX_ENV("KX_WATERDBG")) boats_list(); }
  if (!city()) { audio_shore(0, 0); audio_under(0); return; }
  { int c = car_player(); audio_under((c < 0 ? kxwa_sd(g_camPos.x, g_camPos.z) > 0 && g_camPos.y < kxwa_h(g_camPos.x, g_camPos.z) - 0.02f : cars[c].flood > 0.95f) ? 1 : 0); }
  kxwa_update(1.0f / 60, 0.12f + 0.88f * g_wx.now.wind, -0.86f, 0.36f);
  boats(1.0f / 60);
  if (P.lad) climb();
  if (KX_ENV("KX_WATERDBG") && W.time % 15 == 0) {
    int n; const WaLadder *l = woda_ladders(&n); float bd = 1e9f; int b = 0; for (int k = 0; k < n; k++) { float d = (l[k].x - W.px) * (l[k].x - W.px) + (l[k].z - W.pz) * (l[k].z - W.pz); if (d < bd) { bd = d; b = k; } }
    fprintf(stderr, "[woda] %d: %.2f %.2f gy %.2f skok %.2f plyw %d brodzi %.2f dno %.2f lustro %.2f sd %.2f | drabinka %.1f %.1f (%.0f %.0f)", W.time, W.px, W.pz, W.gy, W.jumpY, P.on, P.wade, kxwa_bed(W.px, W.pz), kxwa_h(W.px, W.pz), kxwa_sd(W.px, W.pz), l[b].x, l[b].z, l[b].nx, l[b].nz);
    for (int i = 0; i < ncars; i++) if (cars[i].alive && (cars[i].flood > 0 || i == drive)) { KxVehicle *v = kxv(cars[i].veh); KxBody *q = v ? kxp_body(v->body) : NULL; fprintf(stderr, " | auto %d: %.2f %.2f %.2f mokre %.2f woda %.2f v %.1f ai%d typ%d ja%d", i, cars[i].x, cars[i].y, cars[i].z, q ? q->wet : 0, cars[i].flood, cars[i].speed, cars[i].ai, cars[i].type, i == drive); }
    fputc('\n', stderr);
  }
  if (W.time % 15 == 0) {
    float lake = 0, river = 0; static const float R[6] = {0.5f, 2, 4.5f, 8, 13, 20};
    for (int r = 0; r < 6; r++) for (int k = 0; k < 12; k++) { float a = k * 0.5236f; int q = woda_kind((int)floorf(W.px + cosf(a) * R[r]), (int)floorf(W.pz + sinf(a) * R[r])); float g = 1 / (1 + R[r] * 0.22f); if (q == 3 && g > lake) lake = g; else if (q && q != 3) { g = g * g * (q == 1 ? 0.35f : 1); if (g > river) river = g; } }
    float up = 1 / (1 + 0.5f * fmaxf(0, W.gy)), wind = g_wx.now.wind; if (car_player() >= 0) up *= 0.45f; audio_shore(lake * up * (0.30f + 0.75f * wind), fmaxf(river, lake * lake * 0.7f) * up * (0.55f + 0.5f * wind));
  }
}
/* ręce pływaka: żabka tuż pod powierzchnią, na drabince chwyt szczebli */
void plyw_draw(void) {
  if (!g_render || (!P.on && !P.lad) || car_player() >= 0 || scena_on()) return;
  static int hero = -1; if (hero < 0) hero = human_find("vincenzo");
  KxFigure f; human_figure(hero, &f); KxStance s; memset(&s, 0, sizeof s); float fx = sinf(W.yaw), fz = cosf(W.yaw), al = CLAMP(g_alpha, 0, 1), px = W.ppx + (W.px - W.ppx) * al, pz = W.ppz + (W.pz - W.ppz) * al, ey = 0.78f, ln = P.lad ? 0.12f : 0.95f, up = f.torso - 0.075f, u = P.ph;
  s.lean = ln; s.hip = v3((P.lad ? -0.075f : 0.045f) - up * sinf(ln), ey - 0.045f - up * cosf(ln), 0); s.footW = 1;
  for (int k = 0; k < 2; k++) {
    float sd = k ? 1 : -1; s.foot[k] = v3(s.hip.x - (P.lad ? 0.02f : 0.30f), s.hip.y - (P.lad ? 0.40f : 0.24f), sd * f.hipW * 1.3f);
    if (P.lad) { /* dłonie trzymają szczeble i przechodzą na zmianę co drugi; na górze łapią wygięte poręcze */
      int n; const WaLadder *l = woda_ladders(&n) + P.lad - 1; float base = kxwa_level(P.lx, P.lz) - 0.6f, top = world_ground_at(l->x + l->nx * 0.4f, 0, l->z + l->nz * 0.4f), v = (W.gy + ey + 0.05f - base) / 0.32f + k * 0.5f, q = v - floorf(v), mv = ez((q - 0.72f) / 0.28f);
      float y = base + 0.32f * (floorf(v) + mv) - k * 0.16f, hi = CLAMP((y - (top - 0.16f)) / 0.12f, 0, 1), off = -0.09f + 0.09f * hi - 0.05f * mv * (1 - mv) * 4 * (1 - hi), dx = l->x + l->nx * off - px, dz = l->z + l->nz * off - pz, cx = -dx * fz + dz * fx;
      s.hand[k] = v3(dx * fx + dz * fz, fminf(y, top + 0.025f) - W.gy, cx + sd * (0.075f + 0.045f * hi)); s.bar[k] = hi > 0.5f ? v3(1, 0, 0) : v3(0, 0, 1); s.grip[k] = 1 - 0.7f * mv * (1 - mv) * 4; s.handW[k] = ez(P.lt / 0.3f) * (1 - ez((P.lt - 1.75f) / 0.30f)); continue;
    }
    /* 0–0,35 ślizg z rękami w przód; do 0,7 zagarnięcie na boki; potem dłonie wracają pod brodą */
    float w = ez((u - 0.30f) / 0.40f) * (1 - ez((u - 0.72f) / 0.26f)), back = ez((u - 0.55f) / 0.18f) * (1 - ez((u - 0.76f) / 0.24f));
    s.hand[k] = v3(0.44f - 0.14f * w - 0.20f * back, ey - 0.135f - 0.05f * w - 0.02f * back, sd * (0.065f + 0.27f * w * (1 - 0.75f * back))); s.bar[k] = v3(0, 0, 1); s.handW[k] = 1;
  }
  M4 car = m4_roty(atan2f(-fz, fx)), pre = m4_translate(px, W.gy, pz); human_body(hero, &s, &car, &pre, &P.an, 0, 0, 2, NULL);
}
