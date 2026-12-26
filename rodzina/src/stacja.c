/* Stacje benzynowe. Pistolet zdejmuje się z haka dystrybutora, niesie do auta (wąż idzie za ręką: silnik, kx_rope), wkłada we wlew,
 * a benzyna leci tak długo, jak długo gracz trzyma spust. Płaci się po odwieszeniu, za tyle, ile naprawdę poszło.
 * Dystrybutory stawia town_lot.c; tu żyją ich ruchome części: wąż, pistolet i poziom benzyny w szklanym cylindrze. */
#include "auta_int.h"
#include "kx_rope.h"
#include "kx_ui.h"

#define PRICE 0.08f  /* $ za procent baku (pełny bak: 8 $) */
#define GAL 0.15f    /* galonów w procencie baku */
#define RATE 11.0f   /* procent baku na sekundę przy wciśniętym spuście */
#define CAN_ID "kanister"
#define WS 0.57f                 /* skala widoku z oczu → świat */
#define MM (1.75f / 1900.0f * WS) /* milimetr pistoletu w świecie */
#define REACH 3.15f              /* tak daleko od dystrybutora sięga wąż */
#define NN 22
enum { T_IDLE, T_TAKE, T_HOLD, T_INSERT, T_IN, T_OUT, T_HANG };
static struct {
  int st, car, pump, grabbed, clank, eStop;
  float t, dur, walk;              /* czas w stanie; ile trwa dojście, zanim ruszy ręka */
  float x0, z0, y0, p0, x1, z1, y1, p1, a0; /* skąd i dokąd: miejsce, kurs i pochylenie głowy */
  float flow, put, cost, bell, lower, lx, ly;
  M4 from;                         /* położenie pistoletu na początku ruchu */
} F = {.car = -1};
/* dystrybutory najbliższej stacji */
static struct { int deco, on; TownPump at; KxRope rope; float level, ready; } P[2] = {{-1}, {-1}};
static GMesh hoseG, fuelG, glassG;

int station_holding(void) { return F.st != T_IDLE; }
int station_filling(void) { return F.st == T_IN && F.flow > 0.05f; }
int station_busy(void) { return F.st != T_IDLE && F.st != T_HOLD; }
int station_state(int what) { return what ? (int)(F.cost * 100) : F.st; }
float station_lower(void) { return F.lower; } /* 1 = broń schowana */

/* ---------------------------------------------------------------- macierze */
static M4 basis(V3 x, V3 y, V3 z, V3 p) { M4 m = {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1}}; return m; }
static V3 col(const M4 *m, int i) { return v3(m->m[i * 4], m->m[i * 4 + 1], m->m[i * 4 + 2]); }
static M4 mix(const M4 *a, const M4 *b, float t) { /* ruch przedmiotu: oś lufy i góra osobno, potem znów kąt prosty */
  V3 z = v3norm(v3add(v3mul(col(a, 2), 1 - t), v3mul(col(b, 2), t))), y = v3add(v3mul(col(a, 1), 1 - t), v3mul(col(b, 1), t)), x = v3norm(v3cross(y, z));
  return basis(x, v3cross(z, x), z, v3add(v3mul(col(a, 3), 1 - t), v3mul(col(b, 3), t)));
}
static float ss(float u, float a, float b) { u = CLAMP((u - a) / (b - a), 0, 1); return u * u * (3 - 2 * u); }
static M4 logic_cam(void) { /* oko z kroku logiki (węża liczy się co krok, nie co klatkę) */
  float cy = cosf(W.yaw), sy = sinf(W.yaw), cp = cosf(W.pitch), sp = sinf(W.pitch); V3 f = v3(sy * cp, sp, cy * cp), r = v3(-cy, 0, sy);
  return basis(r, v3cross(r, f), v3mul(f, -1), v3(W.px, W.gy + 0.78f - 0.33f * W.crouch, W.pz));
}
static M4 in_cam(const M4 *cam, float x, float y, float z, float rx, float ry, float rz) { /* położenie w skali widoku z oczu */
  M4 l = m4_mul(m4_translate(x * WS, y * WS, z * WS), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_rotz(rz)))); return m4_mul(*cam, l);
}
static M4 rest_pose(const M4 *cam) { float b = F.st == T_HOLD ? 1 : 0.4f; return in_cam(cam, 0.165f + sinf(W.bobT) * 0.008f * b, -0.150f - fabsf(cosf(W.bobT)) * 0.007f * b + sinf(g_time * 1.3f) * 0.002f, -0.400f, -0.40f - W.pitch * 0.35f, 0.26f, 0.08f); }
static M4 low_pose(const M4 *cam) { return in_cam(cam, 0.21f, -0.47f, -0.20f, -0.35f, 0.25f, 0.1f); }
static M4 hook_pose(int k) { /* wisi na haku: wylewka do góry, kabłąk od pompy */
  float c = cosf(P[k].at.yaw), s = sinf(P[k].at.yaw); V3 n = v3(s, 0, c);
  return basis(v3(-c, 0, s), v3mul(n, -1), v3(0, -1, 0), v3(P[k].at.x + n.x * 0.168f, P[k].at.y + 0.515f, P[k].at.z + n.z * 0.168f));
}
static V3 outlet(int k, V3 *dir) { float c = cosf(P[k].at.yaw), s = sinf(P[k].at.yaw); if (dir) *dir = v3norm(v3(c * 0.55f, -0.83f, -s * 0.55f)); return v3(P[k].at.x + c * 0.196f, P[k].at.y + 0.792f, P[k].at.z - s * 0.196f); }
static V3 hose_end(const M4 *n, V3 *dir) { if (dir) *dir = col(n, 2); return m4_point(*n, v3(0, 8 * MM, 104 * MM)); }
/* wlew: środek i normalna blachy w świecie */
static int filler(int i, V3 *o, V3 *n) {
  Car *c = &cars[i]; KxVehicle *v = kxv(c->veh); if (!v) return 0;
  const float *f = FILLER[c->type]; M4 b = m4_mul(kxp_matrix(v->body), m4_translate(0, -rideH[c->type], 0));
  *o = m4_point(b, v3(f[0], f[1], f[2])); V3 q = m4_point(b, v3(f[0], f[1] + sinf(f[3]), f[2] - cosf(f[3]))); *n = v3norm(v3sub(q, *o));
  return 1;
}
static M4 fill_pose(int i, float out) { /* pistolet we wlewie; out = wysunięty o tyle wzdłuż wylewki */
  V3 o, n; if (!filler(i, &o, &n)) return hook_pose(F.pump);
  V3 h = v3norm(v3(-n.x, 0, -n.z)), r = v3(-h.z, 0, h.x); /* h: w głąb auta, r: w prawo od stojącego przy wlewie */
  h = v3norm(v3add(h, v3mul(r, -0.10f))); V3 z = v3norm(v3(-h.x, -0.13f, -h.z)), x = v3norm(v3cross(v3(0, 1, 0), z)), y = v3cross(z, x);
  V3 tip = v3add(v3mul(z, -252 * MM), v3mul(y, -27 * MM)), sd = v3norm(v3add(v3mul(z, -0.86f), v3mul(y, -0.51f))); /* punkt wylewki, który staje w otworze, i jej kierunek */
  return basis(x, y, z, v3sub(v3sub(o, tip), v3mul(sd, out)));
}

/* ---------------------------------------------------------------- wąż */
static float ground_cb(void *ctx, float x, float y, float z) { (void)ctx; (void)y; return world_ground_at(x, W.gy, z); }
static int solids(int k, KxrSolid *s, int cap) { /* pompa i auta obok */
  int n = 0; s[n++] = kxrope_cyl(v3(P[k].at.x, P[k].at.y, P[k].at.z), 0.128f, 0.80f);
  for (int i = 0; i < ncars && n + 2 <= cap; i++) {
    Car *c = &cars[i]; KxVehicle *v = kxv(c->veh); float dx = c->x - P[k].at.x, dz = c->z - P[k].at.z;
    if (!c->alive || !v || dx * dx + dz * dz > 5 * 5) continue;
    const VSpec *q = &VS[c->type]; M4 b = m4_mul(kxp_matrix(v->body), m4_translate(0, -rideH[c->type], 0)); float w = q->W - 0.06f, hy = car_heavy(c->type) ? 0.62f : 0.55f;
    s[n++] = kxrope_box(&b, v3(-q->L + 0.10f, 0.12f, -w), v3(q->L - 0.05f, hy, w));
    if (car_vanlike(c->type) || car_heavy(c->type)) s[n++] = kxrope_box(&b, v3(-q->L + 0.05f, 0.40f, -w), v3(q->L * 0.35f, 0.95f, w)); else s[n++] = kxrope_box(&b, v3(-q->L * 0.62f, 0.50f, -w * 0.80f), v3(q->L * 0.30f, 0.86f, w * 0.80f));
  }
  return n;
}
static M4 nozzle_now(const M4 *cam) { /* gdzie jest pistolet w tej chwili */
  float t = F.t; M4 a, b, h = hook_pose(F.pump);
  switch (F.st) {
    case T_TAKE: { /* dłoń łapie, zdejmuje do siebie i opuszcza */
      float u = t - F.walk; if (u < 0.52f) return h;
      M4 off = h; V3 y = col(&h, 1), z = col(&h, 2); for (int i = 0; i < 3; i++) off.m[12 + i] += -(&y.x)[i] * 0.10f - (&z.x)[i] * 0.05f;
      a = mix(&h, &off, ss(u, 0.52f, 0.86f)); b = rest_pose(cam); return mix(&a, &b, ss(u, 0.66f, 1.25f)); }
    case T_HOLD: return rest_pose(cam);
    case T_INSERT: b = fill_pose(F.car, 0.115f * (1 - ss(t, 0.72f, 1.02f) * 1.0f)); a = rest_pose(cam); return mix(&a, &b, ss(t, 0.18f, 0.80f));
    case T_IN: return fill_pose(F.car, 0);
    case T_OUT: a = fill_pose(F.car, 0.115f * ss(t, 0.02f, 0.30f)); b = rest_pose(cam); return mix(&a, &b, ss(t, 0.18f, 0.66f));
    case T_HANG: { float u = t - F.walk; M4 off = h; V3 y = col(&h, 1), z = col(&h, 2); for (int i = 0; i < 3; i++) off.m[12 + i] += -(&y.x)[i] * 0.10f - (&z.x)[i] * 0.05f;
      a = rest_pose(cam); b = mix(&a, &off, ss(u, 0.0f, 0.48f)); return mix(&b, &h, ss(u, 0.42f, 0.66f)); }
  }
  return h;
}
static void pumps_near(void) { /* wybór stacji i spokojne węże na hakach */
  TownPump a[2]; int n = town_pumps(W.px, W.pz, 48, a);
  for (int k = 0; k < 2; k++) {
    if (k >= n) { P[k].on = 0; P[k].deco = -1; continue; }
    if (P[k].on && P[k].deco == a[k].deco) continue;
    P[k].at = a[k]; P[k].deco = a[k].deco; P[k].on = 1; P[k].level = 1; P[k].ready = 0;
  }
}
static void hose_update(int k, float dt) {
  M4 cam = logic_cam(), nz = station_holding() && F.pump == k ? nozzle_now(&cam) : hook_pose(k); KxRope *r = &P[k].rope; V3 ta, tb, a = outlet(k, &ta), b = hose_end(&nz, &tb);
  KxrSolid s[12]; int n = 0;
  if (!P[k].ready) { kxrope_init(r, NN, a, b, 1.04f, 0.0092f); r->ta = ta; r->tb = tb; n = solids(k, s, 1); kxrope_settle(r, a, b, 150, s, n, ground_cb, NULL); P[k].ready = 1; return; }
  if (r->still > 40 && !(station_holding() && F.pump == k)) return; /* śpi */
  float d = v3len(v3sub(b, a)), want = station_holding() && F.pump == k ? CLAMP(d * 1.10f + 0.30f, 1.04f, 3.7f) : 1.04f;
  r->len += (want - r->len) * fminf(1, dt * (want > r->len ? 9 : 2.5f)); r->ta = ta; r->tb = tb;
  n = solids(k, s, 12); kxrope_step(r, a, b, dt, s, n, ground_cb, NULL);
}

/* ---------------------------------------------------------------- co jest pod ręką */
static int car_ok(const Car *c) { return c->alive && !c->ai && !c->cop && !c->burnt && !c->show; }
static int pump_look(void) { /* pieszo, twarzą do dystrybutora */
  if (drive >= 0 || !S.maps[W.map].city) return -1;
  for (int k = 0; k < 2; k++) if (P[k].on) {
    float dx = P[k].at.x - W.px, dz = P[k].at.z - W.pz, l = sqrtf(dx * dx + dz * dz) + 1e-4f;
    if (l < 1.15f && fabsf(P[k].at.y - W.gy) < 0.6f && (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / l > 0.55f) return k;
  }
  return -1;
}
static int filler_look(int *wrong) { /* auto, do którego wlewu gracz stoi przodem; wrong = stoi przy aucie, ale z innej strony */
  int b = -1; float bd = 1.15f; *wrong = -1;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; V3 o, n; if (!car_ok(c) || fabsf(c->x - W.px) > 3 || fabsf(c->z - W.pz) > 3 || !filler(i, &o, &n)) continue;
    float dx = o.x - W.px, dz = o.z - W.pz, d = sqrtf(dx * dx + dz * dz) + 1e-4f, side = -(dx * n.x + dz * n.z), face = (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d;
    float cd = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    if (d < bd && side > 0.12f && face > 0.45f && fabsf(c->speed) < 0.4f) { bd = d; b = i; } else if (cd < 1.9f) *wrong = i;
  }
  return b;
}

/* ---------------------------------------------------------------- przejścia */
static float wrap(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static void go(int st, float dur) { F.st = st; F.t = 0; F.dur = dur; F.walk = 0; F.clank = F.grabbed = 0; }
static void stand(float x, float z, V3 look, float eye) { /* skąd i dokąd się przesunąć, na co patrzeć */
  F.x0 = W.px; F.z0 = W.pz; F.y0 = W.yaw; F.p0 = W.pitch; F.x1 = x; F.z1 = z;
  float dx = look.x - x, dz = look.z - z; F.y1 = F.y0 + wrap(atan2f(dx, dz) - F.y0); F.p1 = CLAMP(atan2f(look.y - (W.gy + eye), sqrtf(dx * dx + dz * dz)), -0.9f, 0.4f);
}
static void at_pump(int k) { /* przed hak, łukiem wokół dystrybutora */
  M4 hk = hook_pose(k); V3 h = col(&hk, 3); float s = sinf(P[k].at.yaw), c = cosf(P[k].at.yaw);
  stand(P[k].at.x + s * 0.60f - c * 0.05f, P[k].at.z + c * 0.60f + s * 0.05f, v3(h.x, h.y + 0.09f, h.z), 0.78f);
  F.a0 = wrap(atan2f(W.px - P[k].at.x, W.pz - P[k].at.z) - P[k].at.yaw);
  F.walk = fmaxf(0.10f, fabsf(F.a0) * 0.42f);
}
static void pay(int quiet) {
  int d = F.cost < 0.05f ? 0 : (int)fmaxf(1, F.cost + 0.5f); char b[96]; if (d > H.gold) d = H.gold;
  H.gold -= d;
  if (d && !quiet) { snprintf(b, sizeof b, "Zapłacono $%d za %.1f galona", d, F.put * GAL); ui_toast(b); sfx_play(SFX_CHEST); }
  F.cost = F.put = 0;
}
void station_reset(void) { /* zmiana miejsca, walka, areszt: pistolet wraca na hak, rachunek i tak zapłacony */
  if (F.st != T_IDLE) { if (F.car >= 0 && F.car < ncars && cars[F.car].alive) auto_open(&cars[F.car], DR_FUEL, 0); pay(1); }
  F.st = T_IDLE; F.car = -1; F.flow = 0; F.lower = 0;
}
void station_map(void) { station_reset(); P[0].on = P[1].on = 0; P[0].deco = P[1].deco = -1; }

const char *station_prompt(void) {
  static char b[128]; int w, i, k = pump_look();
  if (F.st == T_HOLD) {
    if ((i = filler_look(&w)) >= 0) return cars[i].fuel < 99.5f ? "Włóż pistolet do wlewu" : "Bak jest pełny";
    if (k >= 0) return F.cost >= 0.05f ? "Odwieś pistolet i zapłać" : "Odwieś pistolet";
    return NULL;
  }
  if (F.st != T_IDLE || k < 0) return NULL;
  int it = item_find(CAN_ID); if (it >= 0) snprintf(b, sizeof b, "Weź pistolet   [R]  Kanister benzyny $%d", S.items[it].price); else snprintf(b, sizeof b, "Weź pistolet");
  return b;
}
int station_use(void) { /* E */
  int w, i, k = pump_look();
  if (F.st == T_HOLD) {
    if ((i = filler_look(&w)) >= 0) {
      Car *c = &cars[i]; V3 o, n;
      if (c->fuel >= 99.5f) { ui_toast("Bak jest pełny"); sfx_play(SFX_CANCEL); return 1; }
      if (c->fireT > 0) { ui_toast("Z ogniem do benzyny? Nie."); sfx_play(SFX_CANCEL); return 1; }
      filler(i, &o, &n); F.car = i; if (c->own || c->keys) c->eng = 0;
      float l = sqrtf(n.x * n.x + n.z * n.z) + 1e-4f, nx = n.x / l, nz = n.z / l, rx = nz, rz = -nx; /* prawa ręka stojącego twarzą do auta */
      go(T_INSERT, 1.06f); stand(o.x + nx * 0.50f - rx * 0.075f, o.z + nz * 0.50f - rz * 0.075f, v3(o.x + nx * 0.05f, o.y + 0.03f, o.z + nz * 0.05f), 0.66f);
      auto_open(c, DR_FUEL, 1); sfx_play(SFX_LOCK);
      return 1;
    }
    if (k >= 0) { F.pump = k == F.pump ? k : F.pump; if (k != F.pump) { ui_toast("Ten pistolet jest od sąsiedniego dystrybutora"); return 1; } go(T_HANG, 0); at_pump(k); F.dur = F.walk + 1.05f; return 1; }
    ui_toast(w >= 0 ? "Wlew jest na lewym boku, bliżej tyłu" : "Najpierw odwieś pistolet na dystrybutorze"); sfx_play(SFX_CANCEL);
    return 1;
  }
  if (F.st != T_IDLE) return 1;
  if (k < 0) return 0;
  if (H.gold < 1) { ui_toast("Nie masz ani dolara na benzynę"); sfx_play(SFX_CANCEL); return 1; }
  go(T_TAKE, 0); F.pump = k; F.cost = F.put = F.bell = 0; F.car = -1; at_pump(k); F.dur = F.walk + 1.28f;
  return 1;
}
int station_can(void) { /* R przy dystrybutorze: kanister na wynos */
  if (F.st != T_IDLE || pump_look() < 0) return 0;
  int it = item_find(CAN_ID); if (it < 0) return 0;
  if (H.gold < S.items[it].price) { ui_toast("Za mało pieniędzy"); sfx_play(SFX_CANCEL); return 1; }
  H.gold -= S.items[it].price; H.inv[it]++; sfx_play(SFX_CHEST); ui_toast("Kanister benzyny w bagażu");
  return 1;
}
static void glide(float u) { /* płynne podejście; przy dystrybutorze łukiem, żeby go nie przeniknąć */
  float e = ss(u, 0, 1), ox = W.px, oz = W.pz;
  if (F.st == T_TAKE || F.st == T_HANG) {
    TownPump *p = &P[F.pump].at; float r0 = hypotf(F.x0 - p->x, F.z0 - p->z), r1 = hypotf(F.x1 - p->x, F.z1 - p->z), a1 = wrap(atan2f(F.x1 - p->x, F.z1 - p->z) - p->yaw), a = p->yaw + F.a0 + wrap(a1 - F.a0) * e, r = fmaxf(0.52f, r0 + (r1 - r0) * e);
    W.px = p->x + sinf(a) * r; W.pz = p->z + cosf(a) * r;
  } else { W.px = F.x0 + (F.x1 - F.x0) * e; W.pz = F.z0 + (F.z1 - F.z0) * e; }
  W.yaw = F.y0 + (F.y1 - F.y0) * e; W.pitch = F.p0 + (F.p1 - F.p0) * e;
  W.bobT += hypotf(W.px - ox, W.pz - oz) * 6;
}
/* wolane co krok zamiast sterowania, gdy ręka jest zajęta (world3d.c) */
void station_control(void) {
  const float dt = 1 / 60.0f; W.ppx = W.px; W.ppz = W.pz; W.vx = W.vz = 0; W.bob = 0;
  F.t += dt;
  if (F.st == T_TAKE) {
    float u = F.t - F.walk; glide(F.t / (F.walk + 0.30f)); W.crouch += (0.12f - W.crouch) * 0.12f;
    if (u > 0.50f && !F.clank) { F.clank = 1; sfx_play(SFX_NOZZLE); }
    if (F.t >= F.dur) F.st = T_HOLD;
  } else if (F.st == T_HANG) {
    float u = F.t - F.walk; glide(F.t / (F.walk + 0.30f)); W.crouch += (0.12f - W.crouch) * 0.12f;
    if (u > 0.62f && !F.clank) { F.clank = 1; sfx_play(SFX_NOZZLE); }
    if (F.t >= F.dur) { pay(0); F.st = T_IDLE; F.car = -1; }
  } else if (F.st == T_INSERT || F.st == T_IN || F.st == T_OUT) {
    Car *c = &cars[F.car]; V3 o, n;
    if (F.car >= ncars || !c->alive || !filler(F.car, &o, &n) || fabsf(c->speed) > 1.0f) { if (F.car < ncars && c->alive) auto_open(c, DR_FUEL, 0); F.st = T_HOLD; F.car = -1; F.flow = 0; ui_toast("Pistolet wypadł z wlewu"); return; }
    W.crouch += (CLAMP((0.78f - 0.24f - (o.y - W.gy)) / 0.33f, 0.05f, 0.85f) - W.crouch) * 0.10f;
    if (F.st == T_INSERT) {
      glide(F.t / 0.70f); if (F.t > 0.98f && !F.clank) { F.clank = 1; sfx_play(SFX_NOZZLE); }
      if (F.t >= F.dur) { go(T_IN, 0); F.eStop = in.held[BTN_FIRE]; F.lx = F.ly = 0; }
    } else if (F.st == T_IN) {
      if (!in.held[BTN_FIRE]) F.eStop = 0;
      int hold = in.held[BTN_FIRE] && !F.eStop, money = F.cost < H.gold;
      F.lx = CLAMP(F.lx - in.mdx * 0.0032f, -0.35f, 0.35f); F.ly = CLAMP(F.ly - in.mdy * 0.0032f, -0.25f, 0.45f); W.yaw = F.y1 + F.lx; W.pitch = CLAMP(F.p1 + F.ly, -0.9f, 0.9f); /* można się lekko rozejrzeć */
      if (hold && !money) { ui_toast("Na więcej cię nie stać"); sfx_play(SFX_CANCEL); F.eStop = 1; hold = 0; }
      if (hold && c->fuel >= 99.95f) { c->fuel = 100; ui_toast("Pełny bak"); sfx_play(SFX_NOZZLE); F.eStop = 1; hold = 0; }
      F.flow += ((hold ? 1.0f : 0.0f) - F.flow) * (hold ? 0.12f : 0.25f);
      if (F.flow > 0.02f && c->fuel < 100) {
        float d = fminf(RATE * F.flow * dt, 100 - c->fuel); c->fuel += d; F.put += d; F.cost += d * PRICE; F.bell += d * GAL; P[F.pump].level = fmaxf(0.04f, P[F.pump].level - d * 0.0085f);
        if (F.bell >= 1) { F.bell -= 1; sfx_play(SFX_GALLON); }
        F.dur += dt; if (F.dur > 0.27f) { F.dur = 0; sfx_play(SFX_FLOW); }
      } else F.dur = 1;
      if (in.pressed[BTN_A]) { in.pressed[BTN_A] = 0; F.flow = 0; go(T_OUT, 0.70f); sfx_play(SFX_LOCK); }
    } else {
      F.flow *= 0.7f; if (F.t > 0.34f && c->openTo[DR_FUEL] > 0) { auto_open(c, DR_FUEL, 0); sfx_play(SFX_LOCK); }
      W.yaw += (F.y1 - W.yaw) * 0.05f;
      if (F.t >= F.dur) { F.st = T_HOLD; F.car = -1; }
    }
  }
}
void station_update(float dt) {
  if (!S.maps[W.map].city) { if (F.st != T_IDLE) station_reset(); return; }
  if (W.time % 30 == 0 || (!P[0].on && !P[1].on && W.time % 10 == 0)) pumps_near();
  F.lower += ((F.st != T_IDLE && !(F.st == T_HANG && F.t > F.walk + 0.85f) ? 1.0f : 0.0f) - F.lower) * 0.20f; if (F.lower < 0.01f && F.st == T_IDLE) F.lower = 0;
  if (drive >= 0 && F.st == T_IDLE && in.pressed[BTN_QUICK] && fabsf(cars[drive].speed) < 0.6f) { float x, z; if (town_pump_near(W.px, W.pz, 3.1f, &x, &z)) { in.pressed[BTN_QUICK] = 0; ui_toast("Wysiądź i weź pistolet z dystrybutora"); } }
  if (F.st != T_IDLE && (!P[F.pump].on || drive >= 0 || world_enemies_alive() > 0 || W.seated)) { station_reset(); return; }
  if (F.st == T_HOLD) { /* dalej wąż nie puści */
    TownPump *p = &P[F.pump].at; float dx = W.px - p->x, dz = W.pz - p->z, d = hypotf(dx, dz); static int said;
    if (d > REACH) { W.px = p->x + dx / d * REACH; W.pz = p->z + dz / d * REACH; if (!said) ui_toast("Dalej wąż nie sięgnie"); said = 1; } else if (d < REACH - 0.4f) said = 0;
  }
  for (int k = 0; k < 2; k++) if (P[k].on) {
    float dx = P[k].at.x - W.px, dz = P[k].at.z - W.pz;
    if (!station_filling() || F.pump != k) P[k].level = fminf(1, P[k].level + dt * 0.05f); /* pompiarz dopompowuje cylinder */
    if (dx * dx + dz * dz < 30 * 30) hose_update(k, dt);
  }
}

/* ---------------------------------------------------------------- rysowanie */
static void meshes(void) {
  MB b; mb_init(&b);
  mb_paint(0xFFE89A28, L_CARPAINT); P_.emis = 0.16f; mb_cyl(&b, v3(0, 0, 0), 0.086f, 0.086f, 1.0f, 20, 2); fuelG = gm_upload(&b); mb_reset(&b);
  mb_paint(0xFFFFFFFF, L_CHROME); mb_cyl(&b, v3(0, 0.835f, 0), 0.096f, 0.096f, 0.390f, 22, 0); glassG = gm_upload(&b); mb_free(&b);
  hoseG = kxrope_mesh(NN, 9, 0xFF1A1A1C, L_TIRE);
}
/* wąż, pistolety na hakach i benzyna w cylindrach (także w cieniach); pistolet w ręku tylko w kadrze */
void station_draw(void) {
  if (!P[0].on && !P[1].on) return;
  if (!hoseG.vao) meshes();
  M4 cam = r_cam_to_world(); int sh = r_shadow_active();
  for (int k = 0; k < 2; k++) if (P[k].on && P[k].ready) {
    float dx = P[k].at.x - W.px, dz = P[k].at.z - W.pz, d2 = dx * dx + dz * dz; int mine = station_holding() && F.pump == k;
    if (!mine && !r_visible_sphere(P[k].at.x, P[k].at.y + 0.7f, P[k].at.z, 0.8f)) continue;
    if (sh && d2 > 14 * 14) continue;
    M4 nz = mine ? nozzle_now(&cam) : hook_pose(k), base = m4_mul(m4_translate(P[k].at.x, P[k].at.y, P[k].at.z), m4_roty(P[k].at.yaw)), f = m4_mul(base, m4_mul(m4_translate(0, 0.837f, 0), m4_scale(1, 0.372f * P[k].level, 1)));
    r_draw(&fuelG, &f, 0); if (!sh) r_draw_glass(&glassG, &base, 0x30E8F4F8);
    kxrope_draw(&P[k].rope, &hoseG, P[k].rope.still > 40 ? 1 : g_alpha, outlet(k, NULL), hose_end(&nz, NULL), 0);
    if (!mine) { nozzle_draw(&nz, NULL, NULL, 0, 0, 0); continue; }
    if (sh) { if (F.st == T_IN) nozzle_draw(&nz, NULL, NULL, 0, 0, 0); continue; }
    /* dłoń: przy zdejmowaniu i odwieszaniu porusza się osobno, poza tym trzyma pistolet */
    M4 hb = nz, low = low_pose(&cam); float grip = 1;
    if (F.st == T_TAKE) { float u = F.t - F.walk; if (u < 0.52f) { hb = mix(&low, &nz, ss(u, 0.0f, 0.40f)); grip = ss(u, 0.34f, 0.50f); } }
    if (F.st == T_HANG) { float u = F.t - F.walk; if (u > 0.68f) { hb = mix(&nz, &low, ss(u, 0.74f, 1.05f)); grip = 1 - ss(u, 0.67f, 0.78f); } }
    nozzle_draw(&nz, &cam, &hb, grip, F.flow, W.pitch);
  }
  if (!sh && F.st == T_HOLD) for (int i = 0; i < ncars; i++) { /* podpowiedź: gdzie jest wlew */
    V3 o, n; Car *c = &cars[i]; if (!car_ok(c) || fabsf(c->x - W.px) > 4 || fabsf(c->z - W.pz) > 4 || c->fuel > 99.5f || !filler(i, &o, &n)) continue;
    float p = 0.6f + 0.4f * sinf(g_time * 4); r_glow(o.x + n.x * 0.03f, o.y, o.z + n.z * 0.03f, 0.10f, 0.42f * p, 0.30f * p, 0.10f * p);
  }
}
void station_hud(void) {
  float px, pz; char b[64]; int w, i = F.car >= 0 ? F.car : F.st == T_HOLD ? filler_look(&w) : drive;
  if (F.st == T_HOLD && i < 0 && w >= 0) i = w;
  int on = i >= 0 && (F.st != T_IDLE || (fabsf(cars[i].speed) < 0.6f && cars[i].fuel < 99.5f && town_pump_near(W.px, W.pz, 3.1f, &px, &pz)));
  float e = kxu_to(kxu_id("stacja", 0), on, 0, 9);
  static int last; if (on) last = i;
  if (e < 0.01f || last < 0 || last >= ncars) return;
  Car *c = &cars[last]; int hand = F.st != T_IDLE;
  static int hd; if (on) hd = hand; else hand = hd;
  float wd = 440, x = UI_W / 2 - wd / 2 + (hand ? 34 : 0), y = hand ? 34 - 20 * (1 - e) : UI_H - 196 + 20 * (1 - e); /* z pistoletem w ręku u góry: nie zasłania roboty */
  const char *hint = F.st == T_IN ? "LPM|trzymaj i lej|E|wyjmij pistolet" : !hand ? "E|wysiądź i weź pistolet z dystrybutora" : F.st != T_HOLD || station_prompt() ? "" : F.put > 0.1f ? "|odwieś pistolet na dystrybutorze i zapłać" : "|wlew: lewy bok auta, bliżej tyłu";
  kxu_panel(x, y, wd, hint[0] ? 112 : 76, e);
  kxu_caps(FONT_BOLD, 13, x + 22, y + 16, "Benzyna  18 centów za galon", 0.12f, kxu_a(UI_GOLD, e));
  if (hand) snprintf(b, sizeof b, "%.1f gal   $ %.2f", F.put * GAL, F.cost); else snprintf(b, sizeof b, "do pełna $%d", (int)ceilf((100 - c->fuel) * PRICE));
  d2_text_r(FONT_COND, 21, x + wd - 22, y + 11, b, kxu_a(UI_CREAM, e));
  kxu_meter(x + 22, y + 46, wd - 44, 10, c->fuel / 100, 15, kxu_a(c->fuel < 12 ? UI_RED : 0xFFE2A94C, e));
  if (hint[0]) kxu_hints_c(x + wd / 2, y + 76, 15, hint, e);
}
int car_low_fuel(void) { return drive >= 0 && cars[drive].fuel < 18; }
void station_debug_filler(void) { /* test: ustaw gracza przy wlewie auta stojącego obok */
  for (int i = 0; i < ncars; i++) { V3 o, n; Car *c = &cars[i]; if (!car_ok(c) || hypotf(c->x - W.px, c->z - W.pz) > 4 || !filler(i, &o, &n)) continue;
    W.px = W.ppx = o.x + n.x * 0.75f; W.pz = W.ppz = o.z + n.z * 0.75f; W.yaw = atan2f(-n.x, -n.z); W.pitch = -0.3f; printf("wlew auta %d (typ %d)\n", i, c->type); return; }
  printf("brak auta przy graczu\n");
}
