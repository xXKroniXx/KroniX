/* Wsiadanie i wysiadanie ze szkieletu pojazdu: patrz kx_board.h.
 * Całość liczona dla lewych drzwi w układzie (x, y, w), w = odległość od osi na zewnątrz; prawe drzwi to lustrzane odbicie. Kończyna 0 jest wtedy
 * „zewnętrzna” (od drzwi), 1 „wewnętrzna” (od środka auta). Każdy ruch to łagodne przejście w swoim przedziale czasu; przedziały zachodzą na siebie. */
#include "kx_board.h"
#include <math.h>
#include <string.h>

static float cl01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static float S(float t, float a, float b) { t = cl01((t - a) / (b - a)); return t * t * (3 - 2 * t); }
static float hump(float t, float a, float b, float c, float d) { return S(t, a, b) * (1 - S(t, c, d)); }
static float lp(float a, float b, float k) { return a + (b - a) * k; }
static V3 lv(V3 a, V3 b, float k) { return v3(lp(a.x, b.x, k), lp(a.y, b.y, k), lp(a.z, b.z, k)); }
#define DEG 0.0174533f

/* układ roboczy: V3.z = w */
static V3 door_w(const KxSeat *s, V3 p, float open) {
  float a = open * s->maxOpen, c = cosf(a), n = sinf(a), dx = p.x - s->hingeX, dw = p.z - s->wall;
  return v3(s->hingeX + dx * c + dw * n, p.y, s->wall - dx * n + dw * c);
}
V3 kxb_door_point(const KxSeat *s, V3 p, float open) { p = door_w(s, p, open); p.z *= s->side; return p; }

typedef struct { V3 p; float yaw, pitch; } Foot;
/* krok: najpierw stopa w górę, potem do przodu; wyższy próg = wyższy łuk */
static void step_to(Foot *f, V3 to, float yaw, float t, float a, float b, float lift) {
  if (t <= a) return;
  float k = S(t, a + (b - a) * 0.12f, b), kv = to.y > f->p.y ? S(t, a, a + (b - a) * 0.72f) : S(t, a + (b - a) * 0.34f, b), h = sinf(3.14159f * cl01((t - a) / (b - a)));
  f->p = v3(lp(f->p.x, to.x, k), lp(f->p.y, to.y, kv) + lift * h, lp(f->p.z, to.z, k)); f->yaw = lp(f->yaw, yaw, k); f->pitch += 0.42f * h * (1 - k * 1.6f);
}
static V3 stand_foot(V3 hip, float yaw, int k, float w, float y) { /* yaw: 0 przodem do przodu auta, + ku autu; 0 = lewa stopa */
  float sg = k ? -1.0f : 1.0f; return v3(hip.x + sinf(yaw) * sg * w, y, hip.z + cosf(yaw) * sg * w);
}
static int high(const KxSeat *s) { return s->floor - s->ground > 0.275f; } /* ciężarówka: najpierw na stopień */
static float dl(const KxSeat *s) { return high(s) ? 0.46f : 0; }
static float edge_w(const KxSeat *s) { return fmaxf(s->wall, s->stepZ); }

#define ENTER_T 3.02f
#define EXIT_T 2.86f
#define SLIDE_T 0.62f
float kxb_enter_time(const KxSeat *s) { return ENTER_T + dl(s) + (s->slide != 0 ? SLIDE_T : 0); }
float kxb_exit_time(const KxSeat *s) { return EXIT_T + dl(s) + (s->slide != 0 ? SLIDE_T : 0); }
void kxb_events(const KxSeat *s, int exit, float *latch, float *shut) {
  if (exit) { float sl = s->slide != 0 ? SLIDE_T : 0; *latch = 0.24f + sl; *shut = 2.40f + sl + dl(s); }
  else { *latch = 0.40f; *shut = 2.72f + dl(s); }
}
static V3 at_door(const KxSeat *s, const KxFigure *f) { return v3(s->handle.x - 0.060f, s->ground + f->hipH, edge_w(s) + 0.125f); }
static V3 at_out(const KxSeat *s, const KxFigure *f) { return v3(s->edgeX - 0.115f, s->ground + f->hipH, edge_w(s) + 0.190f); }
void kxb_stand(const KxSeat *s, int out, float *x, float *z, float *yaw) {
  KxFigure f; memset(&f, 0, sizeof f); V3 p = out ? at_out(s, &f) : at_door(s, &f);
  *x = p.x; *z = p.z * s->side; *yaw = (out ? 12 : 84) * DEG * -s->side;
}
void kxb_wheel_follow(KxWheel *w, float target, float dt) {
  if (!w->on) { w->on = 1; w->angle = target; w->vel = 0; return; }
  const float O = 26; float e = w->angle - target, t = (w->vel + O * e) * dt, k = expf(-O * dt); w->vel = (w->vel - O * t) * k; w->angle = target + (e + t) * k;
}
float kxb_wheel_turn(float steer, float maxSteer) {
  float x = maxSteer > 0 ? steer / maxSteer : 0; x = x < -1 ? -1 : x > 1 ? 1 : x; return KXB_LOCK * x * (1.5f - 0.5f * fabsf(x));
}
float kxb_wheel_at(int right, float angle) { /* dłoń jedzie z wieńcem; ta, która schodzi na sam dół, czeka i przepuszcza go przez palce */
  float a = KXB_HOLD + (right ? angle : -angle), lo = -1.00f, r = 0.30f; return a < lo ? lo - r * tanhf((lo - a) / r) : a;
}
void kxb_wheel_grip(const KxSeat *s, int right, float angle, V3 *p, V3 *bar) {
  float k = right ? 1.0f : -1.0f, a = kxb_wheel_at(right, angle), u = k * cosf(a) * s->wheelR, v = sinf(a) * s->wheelR, ct = cosf(s->wheelTilt), st = sinf(s->wheelTilt);
  *p = v3(s->wheelC.x + v * st, s->wheelC.y + v * ct, s->wheelC.z + u); *bar = v3norm(v3(cosf(a) * st, cosf(a) * ct, -k * sinf(a)));
}
#define KNEES 0.15f /* tyle, żeby wieniec schodził między uda */
/* Stopa siedzącego. Kąt wynika z łydki (staw skokowy blisko kąta prostego), pięta stoi na podłodze, a podeszwa opiera się o pochyłą podłogę przy grodzi;
 * kto ma dłuższe nogi, trzyma kolana wyżej, bo czubek buta nie może przejść przez ścianę. *pitch: palce w górę [rad] */
static V3 seat_foot(const KxSeat *s, const KxFigure *f, V3 hip, int k, float *pitch) {
  V3 q = v3(hip.x + f->sit[k].x, hip.y + f->sit[k].y, hip.z - f->sit[k].z); float p = 0.42f, heel = 0.30f * f->toe, rise = s->rise;
  for (int i = 0; i < 3; i++) {
    float dx = q.x - hip.x, dy = hip.y - q.y, D = sqrtf(dx * dx + dy * dy), c = f->leg > 0 ? D / f->leg : 1; c = c > 1 ? 1 : c;
    if (f->leg > 0) { p = (atan2f(dx, dy) - acosf(c)) * 0.92f - 0.03f; p = p < 0.05f ? 0.05f : p > 0.70f ? 0.70f : p; if (rise > 0 && fabsf(p - KXB_TOEBOARD) < 0.28f) p = KXB_TOEBOARD; }
    float cp = cosf(p), sp = sinf(p); q.y = fmaxf(hip.y + f->sit[k].y, s->floor + f->ankH * cp + heel * sp);
    if (s->toe != 0) { float up = q.y - s->floor + f->toe * sp - f->ankH * 0.9f * cp, x = s->toe - (rise > 0 ? fmaxf(0, rise - up) / tanf(KXB_TOEBOARD) : 0) - f->toe * cp - f->ankH * 0.9f * sp; if (q.x > x) q.x = x; }
  }
  if (s->well > 0) { float a = fabsf(q.z), m = f->bootW + 0.10f * f->toe, lo = s->well + m, hi = s->wellOut - m; a = a < lo ? lo : a > hi && hi > lo ? hi : a; q.z = q.z < 0 ? -a : a; }
  *pitch = p; return q;
}
/* z układu roboczego do układu auta; prawe drzwi: zamiana lewej i prawej strony ciała */
static void finish(const KxSeat *s, KxStance *o) {
  float m = s->side; int sw = m > 0;
  o->hip.z *= m; o->yaw *= -m; if (sw) { o->roll = -o->roll; o->twist = -o->twist; o->headYaw = -o->headYaw; }
  for (int k = 0; k < 2; k++) { o->foot[k].z *= m; o->footYaw[k] *= -m; o->hand[k].z *= m; o->bar[k].z *= m; if (o->bar[k].y < 0) o->bar[k] = v3mul(o->bar[k], -1); }
  if (sw) {
#define SWP(T, a) { T q = a[0]; a[0] = a[1]; a[1] = q; }
    o->rim = (o->rim & 1) << 1 | o->rim >> 1; SWP(V3, o->foot) SWP(float, o->footYaw) SWP(float, o->footPitch) SWP(float, o->knee) SWP(V3, o->hand) SWP(V3, o->bar) SWP(float, o->handW) SWP(float, o->grip)
#undef SWP
  }
  if (s->wheel && o->wheelW > 0) for (int k = 0; k < 2; k++) {
    V3 p, b; kxb_wheel_grip(s, k, 0, &p, &b); float w = o->wheelW, l = sinf(3.14159f * w) * 0.035f * (o->handW[k] > 0.3f);
    if (o->handW[k] < 0.02f) { o->hand[k] = p; o->bar[k] = b; } else { o->hand[k] = lv(o->hand[k], p, w); o->hand[k].x -= l; o->bar[k] = v3norm(lv(o->bar[k], b, w)); }
    o->handW[k] = fmaxf(o->handW[k], w); o->grip[k] = w > 0.8f ? 1 : o->grip[k] * (1 - S(w, 0, 0.3f));
  }
}
void kxb_seated(const KxSeat *s, const KxFigure *f, float wheel, KxStance *o) {
  memset(o, 0, sizeof *o);
  o->hip = v3(s->hip.x, s->hip.y, s->hip.z + s->slide); o->seat = 1; o->footW = 1;
  V3 h = v3(o->hip.x, o->hip.y, -o->hip.z);
  for (int k = 0; k < 2; k++) { float p; o->foot[k] = seat_foot(s, f, h, k, &p); o->foot[k].z = -o->foot[k].z; o->footPitch[k] = -p; }
  if (s->wheel) for (int k = 0; k < 2; k++) { kxb_wheel_grip(s, k, wheel, &o->hand[k], &o->bar[k]); o->handW[k] = o->grip[k] = 1; }
  o->wheelW = s->wheel; o->tight = s->tight; o->knee[0] = o->knee[1] = s->wheel ? KNEES : 0;
}
/* ile trzeba się schylić, żeby głowa przeszła pod dachem */
static float duck(const KxSeat *s, const KxFigure *f, float hipY) { float c = (s->roof - 0.020f - hipY) / f->torso; return c >= 0.97f ? 0.24f : c < 0.5f ? 1.05f : acosf(c) + 0.04f; }

static V3 grip_edge(const KxSeat *s) { return v3(s->edgeX + 0.006f, s->roof > 5 ? s->belt - 0.015f : s->belt + 0.045f, s->wall - 0.012f); }
static void hand_to(KxStance *o, int k, V3 p, V3 bar, float w) {
  if (w <= 0) return;
  if (o->handW[k] < 0.001f) { o->hand[k] = p; o->bar[k] = bar; } else { o->hand[k] = lv(o->hand[k], p, w); o->bar[k] = v3norm(lv(o->bar[k], bar, w)); }
  o->handW[k] = fmaxf(o->handW[k], w); o->grip[k] = w > 0.86f ? 1 : w > 0.10f ? 0 : o->grip[k]; /* w drodze dłoń jest otwarta */
}
static int on_rim(const KxSeat *s) { return v3dot(s->restBar, s->restBar) > 0.1f ? 2 : 0; }
static V3 rest_bar(const KxSeat *s) { return on_rim(s) ? s->restBar : v3(0, 0, 1); }
static V3 bar_door(const KxSeat *s, float open) { float a = open * s->maxOpen; return v3(cosf(a), 0, -sinf(a)); } /* wzdłuż skrzydła drzwi */

/* 0,1 biodra w głąb; 2,3 do oparcia; 4,5 w dół; 6..9 skłon pod dachem; 10 siła skłonu; 11 miejsce bioder w drzwiach; 12,13 stopa wewnętrzna; 14,15 stopa zewnętrzna wchodzi, 16 jak wysoko;
 * 17 kolano zewnętrzne i 18 wewnętrzne bokiem; 19,20 obrót przodem; 21,22 stopa wewnętrzna na miejsce; 23 plecy: ile pochylenia bierze miednica */
static float EN[] = {1.601f, 2.275f, 1.688f, 2.208f, 1.514f, 1.907f, 1.096f, 1.611f, 1.615f, 2.011f, 1.009f, 0.097f, 0.205f, 0.137f, 1.759f, 2.552f, 0.085f, 0.264f, 0.397f, 2.081f, 2.581f, 1.736f, 2.118f, 0.130f};
void kxb_enter(const KxSeat *s, const KxFigure *f, float t, KxStance *o) {
  memset(o, 0, sizeof *o);
  int st = high(s); float d = dl(s), g = s->ground, an = f->ankH;
  V3 A = at_door(s, f), B = v3(A.x - 0.050f, A.y, A.z + 0.060f), Q = v3(s->hip.x, s->hip.y, fabsf(s->hip.z));
  V3 T = v3(s->edgeX + EN[11], fminf(Q.y + 0.055f, g + f->hipH - 0.02f), s->wall + 0.040f);
  /* biodra */
  V3 h = lv(A, B, S(t, 0.50f, 1.02f));
  if (st) h = lv(h, v3(s->edgeX + 0.020f, s->stepY + f->hipH - 0.030f, s->stepZ + 0.015f), S(t, 1.16f, 1.72f));
  h = lv(h, T, S(t, 1.08f + d, 1.74f + d));
  h.z = lp(h.z, Q.z, S(t, EN[0] + d, EN[1] + d)); h.x = lp(h.x, Q.x, S(t, EN[2] + d, EN[3] + d)); h.y = lp(h.y, Q.y, S(t, EN[4] + d, EN[5] + d));
  h.y -= 0.010f * hump(t, 0.05f, 0.35f, 0.5f, 0.9f);
  /* ciało */
  float yaw = lp(84, 58, S(t, 0.48f, 1.0f)); yaw = lp(yaw, 34, S(t, 1.02f, 1.66f + d)); yaw = lp(yaw, 0, S(t, EN[19] + d, EN[20] + d));
  float pk = duck(s, f, T.y) * EN[10], k1 = hump(t, EN[6] + d, EN[7] + d, EN[8] + d, EN[9] + d), rc = hump(t, 0.02f, 0.34f, 0.50f, 0.95f), cd = hump(t, 2.10f + d, 2.40f + d, 2.62f + d, 2.92f + d);
  o->lean = 0.10f * rc + pk * EN[23] * k1; o->spine = 0.16f * rc + pk * (1.04f - EN[23]) * k1; o->roll = 0.17f * k1 - 0.10f * cd; o->twist = 0.16f * rc - 0.30f * cd;
  o->headPitch = 0.20f * rc + 0.24f * k1 + 0.10f * cd; o->headYaw = 0.10f * hump(t, 1.0f, 1.3f, 1.8f + d, 2.1f + d) - 0.55f * cd;
  o->seat = S(t, EN[4] + d, EN[5] + 0.04f + d); { float e = s->wheel ? KNEES * S(t, 2.30f + d, 2.90f + d) : 0; o->knee[0] = e + EN[17] * hump(t, EN[14] + d, lp(EN[14], EN[15], 0.35f) + d, lp(EN[14], EN[15], 0.70f) + d, EN[15] + 0.18f + d); o->knee[1] = e + EN[18] * hump(t, EN[0] + d, EN[1] + d, EN[21] + d, EN[22] + 0.10f + d); }
  o->hip = h; o->yaw = yaw * DEG; o->tight = s->tight * o->seat;
  /* stopy */
  Foot F[2]; float ga = g + an;
  for (int k = 0; k < 2; k++) F[k] = (Foot){stand_foot(A, 84 * DEG, k, f->hipW, ga), 84 * DEG, 0};
  step_to(&F[0], stand_foot(B, 58 * DEG, 0, f->hipW, ga), 58 * DEG, t, 0.52f, 0.80f, 0.028f);
  step_to(&F[1], stand_foot(B, 58 * DEG, 1, f->hipW, ga), 58 * DEG, t, 0.74f, 1.00f, 0.028f);
  float pe[2]; V3 e0 = seat_foot(s, f, Q, 0, &pe[0]), e1 = seat_foot(s, f, Q, 1, &pe[1]);
  if (st) step_to(&F[0], v3(s->edgeX + 0.055f, s->stepY + an, s->stepZ - 0.040f), 22 * DEG, t, 1.02f, 1.42f, 0.030f);
  step_to(&F[1], v3(fminf(s->edgeX + EN[12], e1.x), s->floor + an, Q.z + EN[13]), 10 * DEG, t, 1.04f + d, 1.58f + d, 0.085f);
  step_to(&F[1], e1, 0, t, EN[21] + d, EN[22] + d, 0.018f);
  step_to(&F[0], e0, 0, t, EN[14] + d, EN[15] + d, st ? EN[16] * 0.55f : EN[16]);
  for (int k = 0; k < 2; k++) { o->foot[k] = F[k].p; o->footYaw[k] = F[k].yaw; o->footPitch[k] = F[k].pitch - pe[k] * o->seat; }
  o->footW = 1;
  /* drzwi: ciągnie je dłoń na klamce, potem na krawędzi; zamykane uchwytem od środka */
  float c = cl01((t - 2.34f - d) / 0.38f);
  o->door = S(t, 0.42f, 1.04f) * (1 - (0.35f * c + 0.65f * c * c * c));
  V3 up = v3(0, 1, 0), hd = s->handle; hd.z += 0.010f;
  hand_to(o, 0, door_w(s, hd, o->door), bar_door(s, o->door), S(t, 0.04f, 0.34f));
  hand_to(o, 0, door_w(s, grip_edge(s), o->door), up, S(t, 0.84f, 1.12f));
  hand_to(o, 0, door_w(s, s->pull, o->door), bar_door(s, o->door), S(t, 1.98f + d, 2.28f + d));
  float re = S(t, 1.10f + (st ? 0.10f : 0), 1.50f + d * 0.8f); V3 rs = s->rest;
  hand_to(o, 1, rs, rest_bar(s), re); o->rim |= on_rim(s);
  float sl = s->slide != 0 ? 1 : 0;
  if (sl > 0) { /* przesiadka na drugi fotel */
    float a = 2.86f + d, k = S(t, a, a + 0.52f), b = hump(t, a, a + 0.2f, a + 0.3f, a + 0.55f);
    float W = s->slide * s->side; /* w układzie roboczym */
    o->hip.z += W * k; o->hip.y += 0.030f * b; o->lean += 0.16f * b; o->headYaw += 0.25f * b;
    step_to(&F[1], v3(e1.x, e1.y, e1.z + W), 0, t, a - 0.06f, a + 0.28f, 0.035f); step_to(&F[0], v3(e0.x, e0.y, e0.z + W), 0, t, a + 0.18f, a + 0.52f, 0.035f);
    for (int q = 0; q < 2; q++) o->foot[q] = F[q].p;
  }
  float end = ENTER_T + d + sl * SLIDE_T;
  if (s->wheel) o->wheelW = S(t, sl > 0 ? end - 0.42f : 2.70f + d, end - 0.02f);
  { float q = S(t, 2.70f + d, 2.98f + d); if (!s->wheel || sl > 0) o->handW[0] *= 1 - q; if (!s->wheel) o->handW[1] *= 1 - S(t, 2.10f + d, 2.55f + d); }
  finish(s, o);
}

float kxb_reach(const KxStance *b, const KxFigure *f) {
  float need = 0, ln = b->lean + b->spine * 0.7f, tw = b->yaw + b->twist;
  for (int k = 0; k < 2; k++) {
    float w = b->handW[k]; if (w <= 0.01f) continue;
    float sd = (k ? 1 : -1) * f->sho.z, px = f->sho.x * cosf(ln) + f->sho.y * sinf(ln); /* bark po skłonie i skręcie */
    V3 s = v3(b->hip.x + px * cosf(tw) - sd * sinf(tw), b->hip.y + f->sho.y * cosf(ln) - f->sho.x * sinf(ln), b->hip.z + px * sinf(tw) + sd * cosf(tw)), t = b->hand[k];
    float r = f->arm * 0.965f, dy = t.y - s.y, dz = t.z - s.z, q = r * r - dy * dy - dz * dz, dx = q > 1e-4f ? sqrtf(q) : 0.01f; /* 3,5% zapasu: łokieć nigdy całkiem prosty */
    float n = (t.x - s.x - dx) * w; if (n > need) need = n;
  }
  return need;
}
void kxb_mix(KxStance *o, const KxStance *a, float w) {
  if (w <= 0) return;
  w = w > 1 ? 1 : w;
  o->hip = lv(o->hip, a->hip, w);
#define MX(m) o->m = lp(o->m, a->m, w)
  MX(yaw); MX(lean); MX(roll); MX(spine); MX(twist); MX(headYaw); MX(headPitch); MX(seat); MX(tight); MX(footW); MX(wheelW);
  for (int k = 0; k < 2; k++) {
    o->foot[k] = lv(o->foot[k], a->foot[k], w); MX(footYaw[k]); MX(footPitch[k]); MX(knee[k]);
    if (a->handW[k] > 0.02f) { if (o->handW[k] > 0.02f) { o->hand[k] = lv(o->hand[k], a->hand[k], w); o->bar[k] = v3norm(lv(o->bar[k], a->bar[k], w)); } else { o->hand[k] = a->hand[k]; o->bar[k] = a->bar[k]; } }
    MX(handW[k]); if (w > 0.5f) o->grip[k] = a->grip[k];
  }
  if (w > 0.5f) o->rim = a->rim;
#undef MX
}

/* 0,1 biodra na próg; 2,3 w bok; 4,5 w górę; 6..9 skłon; 10 siła skłonu; 11 miejsce bioder w drzwiach; 12,13 stopa zewnętrzna wychodzi, 14 jak wysoko; 15,16 stopa wewnętrzna, 17 jak wysoko;
 * 18 kolano zewnętrzne i 19 wewnętrzne bokiem; 20,21 obrót do drzwi, 22 o ile stopni; 23 ile pochylenia bierze miednica */
static float EX[] = {0.384f, 1.623f, 0.662f, 1.434f, 1.488f, 2.273f, 0.692f, 1.393f, 1.617f, 2.013f, 0.757f, 0.055f, 0.547f, 1.162f, 0.029f, 1.039f, 1.891f, 0.062f, 0.110f, 0.298f, 0.908f, 1.341f, 20.993f, 0.445f};
float *kxb_tune(int exit, int *n) { *n = exit ? (int)(sizeof EX / sizeof EX[0]) : (int)(sizeof EN / sizeof EN[0]); return exit ? EX : EN; }
void kxb_exit(const KxSeat *s, const KxFigure *f, float t, KxStance *o) {
  memset(o, 0, sizeof *o);
  int st = high(s); float d = dl(s), g = s->ground, an = f->ankH, ga = g + an, sl = s->slide != 0 ? 1 : 0, W = s->slide * s->side;
  V3 Q = v3(s->hip.x, s->hip.y, fabsf(s->hip.z)), h = Q, D = at_out(s, f), C = v3(D.x + 0.075f, D.y, D.z - 0.060f);
  V3 T = v3(s->edgeX + EX[11], fminf(Q.y + 0.055f, g + f->hipH - 0.03f), s->wall + 0.055f);
  float pe[2]; V3 e0 = seat_foot(s, f, Q, 0, &pe[0]), e1 = seat_foot(s, f, Q, 1, &pe[1]); Foot F[2] = {{e0, 0, 0}, {e1, 0, 0}};
  float sb = 0;
  if (sl > 0) { /* najpierw na fotel przy drzwiach */
    float k = 1 - S(t, 0.04f, 0.54f); sb = hump(t, 0.04f, 0.22f, 0.34f, 0.60f); h.z += W * k; h.y += 0.030f * sb;
    F[0].p.z += W; F[1].p.z += W; step_to(&F[0], e0, 0, t, 0.0f, 0.34f, 0.035f); step_to(&F[1], e1, 0, t, 0.22f, 0.56f, 0.035f);
  }
  float t0 = t; t -= sl * SLIDE_T;
  h.x = lp(h.x, T.x, S(t, EX[0], EX[1])); h.z = lp(h.z, T.z, S(t, EX[2], EX[3])); h.y = lp(h.y, T.y, S(t, EX[4], EX[5]));
  if (st) h = lv(h, v3(s->edgeX + 0.030f, s->stepY + f->hipH - 0.050f, s->stepZ + 0.020f), S(t, 1.18f, 1.66f));
  h = lv(h, C, S(t, 1.22f + d, 1.80f + d)); h = lv(h, D, S(t, 1.74f + d, 2.20f + d));
  float yaw = lp(0, -EX[22], S(t, EX[20], EX[21])); yaw = lp(yaw, 46, S(t, 1.40f + d, 2.02f + d)); yaw = lp(yaw, 12, S(t, 2.36f + d, 2.82f + d));
  float pk = duck(s, f, T.y) * EX[10], lk = hump(t, 0.0f, 0.24f, 0.62f, 1.0f), k1 = hump(t, EX[6], EX[7], EX[8], EX[9] + d);
  o->lean = pk * EX[23] * k1 + 0.16f * sb; o->spine = pk * (1.04f - EX[23]) * k1 + 0.05f * hump(t, 1.8f + d, 2.0f + d, 2.3f + d, 2.6f + d); o->roll = -0.09f * lk - 0.08f * k1; o->twist = -0.24f * lk + 0.12f * hump(t, 1.7f + d, 2.0f + d, 2.3f + d, 2.6f + d);
  o->headYaw = -0.75f * hump(t, 0.0f, 0.22f, 0.72f, 1.1f) + 0.2f * sb; o->headPitch = 0.08f * lk + 0.20f * k1;
  o->seat = 1 - S(t, EX[4] - 0.02f, EX[5] + 0.04f); { float e = s->wheel ? KNEES * (1 - S(t, 0.10f, 0.60f)) : 0; o->knee[0] = e + EX[18] * hump(t, EX[12] - 0.16f, lp(EX[12], EX[13], 0.30f), lp(EX[12], EX[13], 0.65f), EX[13] + 0.04f); o->knee[1] = e + EX[19] * hump(t, EX[2], EX[3], EX[15], EX[16]); } o->hip = h; o->yaw = yaw * DEG; o->tight = s->tight * o->seat;
  V3 out = v3(s->edgeX + 0.105f, ga, edge_w(s) + 0.060f);
  if (st) step_to(&F[0], v3(s->edgeX + 0.110f, s->stepY + an, s->stepZ - 0.035f), -40 * DEG, t, EX[12] + 0.02f, EX[13] - 0.02f, EX[14] * 0.75f);
  else step_to(&F[0], out, -46 * DEG, t, EX[12], EX[13], EX[14]);
  if (st) { step_to(&F[1], v3(s->edgeX - 0.010f, ga, edge_w(s) + 0.080f), -10 * DEG, t, EX[15] - 0.02f, EX[16] + 0.08f, EX[17]); step_to(&F[0], stand_foot(C, 10 * DEG, 0, f->hipW, ga), 10 * DEG, t, 1.66f, 2.05f, 0.03f); }
  else step_to(&F[1], stand_foot(C, -6 * DEG, 1, f->hipW, ga), -2 * DEG, t, EX[15], EX[16], EX[17]);
  step_to(&F[0], stand_foot(D, 30 * DEG, 0, f->hipW, ga), 32 * DEG, t, 1.70f + d, 1.96f + d, 0.026f); step_to(&F[1], stand_foot(D, 30 * DEG, 1, f->hipW, ga), 32 * DEG, t, 1.92f + d, 2.16f + d, 0.026f);
  step_to(&F[0], stand_foot(D, 12 * DEG, 0, f->hipW, ga), 12 * DEG, t, 2.44f + d, 2.64f + d, 0.018f); step_to(&F[1], stand_foot(D, 12 * DEG, 1, f->hipW, ga), 12 * DEG, t, 2.60f + d, 2.80f + d, 0.018f);
  for (int k = 0; k < 2; k++) { o->foot[k] = F[k].p; o->footYaw[k] = F[k].yaw; o->footPitch[k] = F[k].pitch - pe[k] * o->seat; }
  o->footW = 1;
  float c = cl01((t - 2.00f - d) / 0.40f);
  o->door = S(t, 0.26f, 0.82f) * (1 - (0.45f * c + 0.55f * c * c * c));
  hand_to(o, 0, door_w(s, s->pull, o->door), bar_door(s, o->door), S(t, 0.0f, 0.24f));
  hand_to(o, 0, door_w(s, grip_edge(s), o->door), v3(0, 1, 0), S(t, 0.62f, 0.92f));
  o->handW[0] *= 1 - S(t, 2.42f + d, 2.74f + d);
  hand_to(o, 1, s->rest, rest_bar(s), S(t, 0.42f, 0.70f)); if (t < 1.18f) o->rim |= on_rim(s);
  hand_to(o, 1, v3(h.x + 0.045f, h.y + 0.050f, h.z - 0.100f), v3(1, 0, 0), S(t, 1.18f, 1.50f)); if (t > 1.18f) o->grip[1] = 0; /* dłoń przy własnym udzie, nie w poszyciu drzwi */
  o->handW[1] *= 1 - S(t, 1.92f + d, 2.40f + d);
  if (s->wheel) o->wheelW = 1 - (sl > 0 ? S(t0, 0, 0.25f) : 0);
  if (s->wheel && sl <= 0) { /* każda ręka puszcza koło, gdy ma co robić */
    float a = 1 - S(t, 0.0f, 0.20f), b = 1 - S(t, 0.42f, 0.66f); int L = s->side < 0 ? 0 : 1; o->wheelW = 0; finish(s, o);
    for (int k = 0; k < 2; k++) { float w = k == L ? a : b; if (w <= 0) continue; V3 p, r; kxb_wheel_grip(s, k, 0, &p, &r);
      if (o->handW[k] < 0.02f) { o->hand[k] = p; o->bar[k] = r; } else { o->hand[k] = lv(o->hand[k], p, w); o->bar[k] = v3norm(lv(o->bar[k], r, w)); }
      o->handW[k] = fmaxf(o->handW[k], w); o->grip[k] = w > 0.8f ? 1 : o->grip[k]; if (w > 0.5f) o->rim |= 1 << k; }
    return;
  }
  finish(s, o);
}

/* ---------------------------------------------------------------- dwie kości */
M4 kxb_aim(V3 a, V3 b, V3 p, V3 q) {
  a = v3norm(a); b = v3norm(b);
  V3 ax = v3cross(a, b);
  float c = v3dot(a, b), k = 1.0f / (1.0f + (c < -0.98f ? -0.98f : c));
  M4 R = m4_identity();
  R.m[0] = ax.x * ax.x * k + c;    R.m[4] = ax.y * ax.x * k - ax.z; R.m[8] = ax.z * ax.x * k + ax.y;
  R.m[1] = ax.x * ax.y * k + ax.z; R.m[5] = ax.y * ax.y * k + c;    R.m[9] = ax.z * ax.y * k - ax.x;
  R.m[2] = ax.x * ax.z * k - ax.y; R.m[6] = ax.y * ax.z * k + ax.x; R.m[10] = ax.z * ax.z * k + c;
  return m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(R, m4_translate(-p.x, -p.y, -p.z)));
}
/* obrót przenoszący dwa kierunki naraz (kość i zgięcie), więc kończyna nie skręca się wokół własnej osi */
static M4 frame2(V3 a, V3 na, V3 b, V3 nb, V3 p, V3 q) {
  V3 A[3], B[3]; A[0] = v3norm(a); A[2] = v3norm(v3cross(A[0], na)); A[1] = v3cross(A[2], A[0]); B[0] = v3norm(b); B[2] = v3norm(v3cross(B[0], nb)); B[1] = v3cross(B[2], B[0]);
  M4 R = m4_identity(); const float *x[3] = {&A[0].x, &A[1].x, &A[2].x}, *y[3] = {&B[0].x, &B[1].x, &B[2].x};
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) R.m[c * 4 + r] = y[0][r] * x[0][c] + y[1][r] * x[1][c] + y[2][r] * x[2][c];
  return m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(R, m4_translate(-p.x, -p.y, -p.z)));
}
V3 kxb_pole(V3 *m, V3 O, V3 T, V3 pole, float dt) {
  V3 d = v3norm(v3sub(T, O)), n = v3sub(pole, v3mul(d, v3dot(pole, d))); float l = v3len(n) / fmaxf(v3len(pole), 1e-5f);
  if (v3dot(*m, *m) < 0.5f || dt > 0.3f) return *m = l > 1e-4f ? v3norm(n) : v3(0, -1, 0);
  V3 o = v3sub(*m, v3mul(d, v3dot(*m, d))); o = v3dot(o, o) > 1e-6f ? v3norm(o) : *m;
  if (dt > 0 && l > 0.02f) { /* idzie dokładnie za kierunkiem, ale nie szybciej niż 9 rad/s: przeskok zamienia się w ruch łokcia */
    n = v3norm(n); float a = atan2f(v3dot(v3cross(o, n), d), v3dot(o, n)), m = 9 * dt; a = a > m ? m : a < -m ? -m : a;
    o = v3add(v3mul(o, cosf(a)), v3mul(v3cross(d, o), sinf(a)));
  }
  return *m = o;
}
void kxb_limb(M4 *bones, const V3 *piv, int parent, int up, int lo, int end, V3 T, V3 pole, V3 bend) {
  V3 O = m4_point(bones[parent], piv[up]), u0 = v3sub(piv[lo], piv[up]), w0 = v3sub(piv[end], piv[lo]), d = v3sub(T, O);
  float a = v3len(u0), b = v3len(w0), l = v3len(d), mx = (a + b) * 0.996f, mn = fabsf(a - b) * 1.02f + 1e-4f;
  d = v3norm(d);
  if (l > mx) { l = mx; T = v3add(O, v3mul(d, l)); } else if (l < mn) { l = mn; T = v3add(O, v3mul(d, l)); }
  float x = (a * a - b * b + l * l) / (2 * l), h = a * a - x * x;
  V3 n = v3norm(v3sub(pole, v3mul(d, v3dot(pole, d)))), E = v3add(v3add(O, v3mul(d, x)), v3mul(n, h > 0 ? sqrtf(h) : 0));
  if (v3dot(bend, bend) > 0) { bones[up] = frame2(u0, bend, v3sub(E, O), n, piv[up], O); bones[lo] = frame2(w0, bend, v3sub(T, E), n, piv[lo], E); }
  else { bones[up] = kxb_aim(u0, v3sub(E, O), piv[up], O); bones[lo] = kxb_aim(w0, v3sub(T, E), piv[lo], E); }
  bones[end] = bones[lo];
}
