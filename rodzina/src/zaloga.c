/* Ludzie przy autach: wsiadają, wysiadają, wyciągają innych z kabiny. Ruch liczy silnik (kx_board) z punktów konkretnego modelu auta:
 * dłoń trzyma klamkę tych drzwi, stopa staje na tym stopniu, biodra trafiają w ten fotel. Tu są też kompani jadący z bohaterem:
 * czekają przy wozie, sami otwierają swoje drzwi, wysiadają razem z nim i idą obok. */
#include "auta_int.h"
#include "kx_ui.h"

#define NCREW 14
#define PULL_T 1.03f  /* chwila, w której drzwi są już otwarte, a noga jeszcze nie weszła do środka */
typedef struct {
  int used, type, car, side, exit, seat, hero, mode, latch, shut; /* mode: 1 wyciągany siłą, 2 wyciąga innego */
  int cuff; float t, rate, end, u; int mate;                                /* mate: kogo wyciąga (numer + 1) */
  KxSeat s; KxFigure f; KxStance b; HumanAnim an;
  KxStance from; float mix;                                       /* poza sprzed nagłej zmiany etapu i ile sekund jeszcze w niej zostaje */
  float lap[2]; V3 lapP[2]; int lost;                             /* dłonie na klapach: waga i miejsce, także chwilę po puszczeniu */
  V3 off; float offYaw;                                           /* z miejsca, w którym stał: znika w pierwszych chwilach */
} Crew;
static Crew crew[NCREW];
static void crew_step(Crew *w, float dt);
static float ease(float t) { t = CLAMP(t, 0, 1); return t * t * (3 - 2 * t); }

/* fotel 0 = kierowca, 1 = obok; side = z której strony; przez cudze drzwi trzeba się przesiąść */
void car_seat_spec(const Car *c, int seat, int side, KxSeat *s) {
  int t = c->type; const HingeSpec *h = &HINGE[t]; const DoorSpec *d = &DOORP[t]; const CabSpec *q = &CAB[t]; float zd = fabsf(q->z), bx = q->b + 0.085f - (t == VT_SPECIAL ? 0.0200f : t == VT_TUDOR ? 0.0026f : 0), sz = t == VT_TUDOR && !seat ? 0.0030f : 0; /* w wyścigówce i małym Tudorze kolana prawie dotykają deski: trochę dalej od niej (i od lewarka) */
  memset(s, 0, sizeof *s);
  s->side = (float)side; s->hingeX = h->door[1]; s->edgeX = h->door[0]; s->wall = h->door[3]; s->maxOpen = DOOR_ANG;
  s->handle = v3(d->hx, d->hy, d->hz); s->pull = v3(d->px, d->py, d->pz); s->belt = d->belt; s->roof = d->roof; s->floor = d->floor; s->stepY = d->stepY; s->stepZ = d->stepZ; s->toe = GRODZ[t].x - (seat ? 0 : 0.012f); s->rise = 0.070f * (d->floor / 0.246f) + (seat ? 0 : 0.006f); /* kierowca trzyma stopy na pedałach */ s->well = TUNEL * (d->floor / 0.246f); s->wellOut = GRODZ[t].out; s->tight = d->belt > 0.54f && h->door[3] - zd < 0.206f ? 1 : t == VT_SPECIAL && seat ? 0.7f : 0;
  s->hip = v3(bx - (seat ? 0.010f : 0), q->y - (seat ? 0.010f : 0), side * (zd + sz - (s->tight > 0 ? 0.0070f : 0))); /* w wąskiej kabinie siada odrobinę dalej od drzwi, rękaw nie wchodzi w obicie */
  float to = (seat ? 1 : -1) * fabsf(s->hip.z); s->slide = fabsf(to - s->hip.z) > 0.01f ? to - s->hip.z : 0;
  s->wheel = !seat; s->wheelC = v3(q->wx, q->wy, -zd); s->wheelR = 0.088f; s->wheelTilt = WHEEL_TILT;
  if (side < 0) { V3 p, b; kxb_wheel_grip(s, 1, 0, &p, &b); s->rest = v3(p.x, p.y, -p.z); s->restBar = v3(b.x, b.y, -b.z); } else s->rest = v3(d->dash, d->belt - 0.006f, zd - 0.02f);
  float x, z, y; kxb_stand(s, 0, &x, &z, &y); V3 w = car_to_world(c, v3(x, 0.02f, z)); w.y = world_ground_at(w.x, w.y + 0.12f, w.z); s->ground = CLAMP(car_to_local(c, w).y, -0.10f, 0.14f);
}

/* ---------------------------------------------------------------- jedna osoba */
int crew_start(int type, int car, int seat, int side, int exit, int hero, float rate, const HumanAnim *from) {
  int k = 0; while (k < NCREW && crew[k].used) k++;
  if (k == NCREW || car < 0 || car >= ncars) return -1;
  Crew *w = &crew[k]; memset(w, 0, sizeof *w);
  w->used = 1; w->type = type; w->car = car; w->seat = seat; w->side = side; w->exit = exit; w->hero = hero; w->rate = rate; if (from) w->an = *from;
  car_seat_spec(&cars[car], seat, side, &w->s); human_figure(type, &w->f);
  w->end = exit ? kxb_exit_time(&w->s) : kxb_enter_time(&w->s);
  if (exit) kxb_exit(&w->s, &w->f, 0, &w->b); else kxb_enter(&w->s, &w->f, 0, &w->b);
  return k;
}
void crew_from(int k, float x, float z, float yaw) { /* stoi tu i patrzy tam: dojście do pozy startowej bez skoku */
  Crew *w = &crew[k]; Car *c = &cars[w->car]; V3 l = car_to_local(c, v3(x, c->y, z)); w->off = v3(CLAMP(l.x - w->b.hip.x, -0.5f, 0.5f), 0, CLAMP(l.z - w->b.hip.z, -0.5f, 0.5f));
  w->offYaw = CLAMP(wrap_pi((c->ang + PI_F / 2 - yaw) - w->b.yaw), -2.2f, 2.2f); crew_step(w, 0); /* od pierwszej klatki stoi tam, gdzie stał */
}
int crew_drag(int k, int victimType, int victimHero) { /* k otwiera drzwi i wyciąga siedzącego w tym fotelu */
  Crew *w = &crew[k]; w->mode = 2; int v = crew_start(victimType, w->car, w->seat, w->side, 1, victimHero, 1.0f, NULL);
  if (v < 0) return -1;
  crew[v].mode = 1; crew[v].t = -9; w->mate = v + 1; return v;
}
void crew_hold(int k) { if (k >= 0) crew[k].mode = 2; }      /* tylko otwiera drzwi i czeka przy nich (crew_drag poda, kogo wyciągnąć) */
void crew_cuffed(int k) { if (k >= 0) crew[k].cuff = 1; }    /* wsiada z rękami skutymi za plecami: drzwi otwiera i zamyka mu ktoś inny */
int crew_door(int car, int side) { for (int k = 0; k < NCREW; k++) if (crew[k].used && crew[k].car == car && crew[k].side == side) return 1; return 0; }
int crew_used(int k) { return k >= 0 && k < NCREW && crew[k].used; }
int crew_done(int k) { return !crew_used(k) || crew[k].t >= crew[k].end; }
float crew_time(int k) { return crew_used(k) ? crew[k].t : 0; }
float crew_left(int k) { return crew_used(k) ? (crew[k].end - crew[k].t) / crew[k].rate : 0; }
int crew_opened(int k) { return crew_used(k) && crew[k].b.door > 0.8f; }
HumanAnim *crew_anim(int k) { return crew_used(k) ? &crew[k].an : NULL; }
void crew_free(int k) { if (k < 0 || k >= NCREW) return; crew[k].used = 0; for (int i = 0; i < NCREW; i++) if (crew[i].used && crew[i].mate == k + 1) crew[i].lost = 1; }
int crew_hides(int car, int seat) { for (int k = 0; k < NCREW; k++) if (crew[k].used && crew[k].mode != 2 && crew[k].car == car && crew[k].seat == seat) return 1; return 0; } /* ktoś się tu rusza: nie rysuj go w fotelu */
void crew_reset(void) { memset(crew, 0, sizeof crew); }
/* gdzie stoi i dokąd patrzy (świat) */
int crew_where(int k, float *x, float *z, float *yaw) {
  if (!crew_used(k)) return 0;
  Crew *w = &crew[k]; Car *c = &cars[w->car]; V3 p = car_to_world(c, w->b.hip); *x = p.x; *z = p.z; if (yaw) *yaw = wrap_pi(c->ang + PI_F / 2 - w->b.yaw); return 1;
}

#define MIX_T 0.24f
static void pull_pose(Crew *w, float dt) { /* wyciągający: odsuwa się od otworu, chwyta za ubranie, szarpie do siebie */
  float u = w->u, in_ = ease(u / 0.34f), pull = ease((u - 0.36f) / 0.42f), back = ease((u - 0.95f) / 0.40f), k = in_ * (1 - back), m = w->s.side;
  KxStance *b = &w->b; float dx = -0.150f * k - 0.040f * pull * (1 - back), dz = m * (-0.035f * in_ * (1 - pull) + 0.10f * pull) * (1 - back);
  b->hip.x += dx; b->hip.z += dz; b->hip.y -= 0.035f * k; b->lean += (0.30f * in_ - 0.42f * pull) * (1 - back); b->spine += (0.26f * in_ - 0.20f * pull) * (1 - back); b->yaw += -m * -0.35f * k; b->headPitch += 0.12f * k;
  for (int q = 0; q < 2; q++) { float s = q ? pull : in_; b->foot[q].x += dx * (q ? 1 : ease(u / 0.26f)); b->foot[q].z += dz + (q ? 0.05f * m * s * (1 - back) : 0); b->foot[q].y += 0.025f * sinf(3.14159f * CLAMP(q ? (u - 0.30f) / 0.3f : u / 0.26f, 0, 1)) + 0.02f * sinf(3.14159f * CLAMP((u - 0.95f - 0.1f * q) / 0.3f, 0, 1)); }
  Crew *v = w->mate && !w->lost ? &crew[w->mate - 1] : NULL;
  if (v && v->used && u < 1.0f) { /* dłonie na klapach marynarki */
    const KxStance *a = &v->b; float cy = cosf(a->yaw), sy = sinf(a->yaw), ln = a->lean + a->spine * 0.6f, up = v->f.torso * 0.56f; V3 ch = v3(a->hip.x + cy * sinf(ln) * up, a->hip.y + cosf(ln) * up, a->hip.z + sy * sinf(ln) * up);
    for (int q = 0; q < 2; q++) { float s = q ? 1.0f : -1.0f, g = ease((u - 0.05f * q) / 0.32f) * (1 - ease((u - 0.86f) / 0.14f));
      V3 p = v3(ch.x + cy * 0.075f - sy * 0.055f * s, ch.y + 0.01f, ch.z + sy * 0.075f + cy * 0.055f * s);
      w->lap[q] = g; w->lapP[q] = p;
      if (g <= 0) continue; b->hand[q] = b->handW[q] < 0.05f ? p : v3add(v3mul(b->hand[q], 1 - g), v3mul(p, g)); b->bar[q] = v3(0, 1, 0); b->handW[q] = fmaxf(b->handW[q], g); b->grip[q] = g > 0.86f; }
  } else for (int q = 0; q < 2; q++) if (w->lap[q] > 0) { /* puścił: ręce opadają, nie znikają */
    w->lap[q] = fmaxf(0, w->lap[q] - dt * 4.5f); float g = ease(w->lap[q]); V3 p = v3add(w->lapP[q], v3(0, -0.05f * (1 - g), 0));
    b->hand[q] = b->handW[q] < 0.05f ? p : v3add(v3mul(b->hand[q], 1 - g), v3mul(p, g)); if (b->handW[q] < 0.05f) b->bar[q] = v3(0, 1, 0); b->handW[q] = fmaxf(b->handW[q], g);
  }
}
static void crew_step(Crew *w, float dt) {
  Car *c = &cars[w->car];
  if (!c->alive || c->burnt || fabsf(c->speed) > 1.5f) { if (!w->hero) w->used = 0; return; }
  int dr = w->side < 0 ? DR_L : DR_R; float a, z; kxb_events(&w->s, w->exit, &a, &z);
  if (w->mode == 1) { if (w->t > -5) w->t = fminf(w->end, w->t + dt * 1.75f); kxb_exit(&w->s, &w->f, fmaxf(0, w->t), &w->b); }
  else if (w->mode == 2 && !w->mate) { w->t = fminf(PULL_T - 0.001f, w->t + dt * w->rate); kxb_enter(&w->s, &w->f, w->t, &w->b); }
  else if (w->mode == 2 && w->t + dt * w->rate >= PULL_T && w->u < 1.36f) {
    w->t = PULL_T; w->u += dt * fminf(w->rate, 1.25f); Crew *v = &crew[w->mate - 1];
    if (w->u > 0.30f && !w->lost && v->used && v->t < -5) { v->from = v->b; v->mix = MIX_T; v->t = 0.52f; c->ai = 0; }
    kxb_enter(&w->s, &w->f, w->t, &w->b); pull_pose(w, dt);
  } else { w->t = fminf(w->end, w->t + dt * w->rate); if (w->exit) kxb_exit(&w->s, &w->f, w->t, &w->b); else kxb_enter(&w->s, &w->f, w->t, &w->b); }
  KxStance *b = &w->b; float r = 1 - ease(w->t / 0.42f);
  if (w->mode == 1 && w->mix > 0) { /* szarpnięty zza kierownicy: ciało i dłonie jeszcze przez chwilę są tam, gdzie były */ w->mix -= dt; kxb_mix(b, &w->from, ease(w->mix / MIX_T)); }
  if (w->mode == 1) { /* wyciągany: nie trzyma się drzwi, leci za rękami napastnika */
    float k = ease((w->t - 0.55f) / 0.4f); b->handW[0] *= 1 - k; b->handW[1] *= 1 - k; b->grip[0] = b->grip[1] = 0; b->spine += 0.22f * k; b->roll += 0.10f * w->side * k; b->hip.z += w->side * 0.12f * k; b->hip.y -= 0.03f * k;
  } else {
    if (!w->exit && r > 0) { b->hip.x += w->off.x * r; b->hip.z += w->off.z * r; b->yaw += w->offYaw * r; for (int q = 0; q < 2; q++) { float rq = 1 - ease((w->t - 0.10f * q) / 0.30f); b->foot[q].x += w->off.x * rq; b->foot[q].z += w->off.z * rq; b->footYaw[q] += w->offYaw * rq; b->foot[q].y += 0.022f * sinf(3.14159f * rq) * (fabsf(w->off.x) + fabsf(w->off.z) + fabsf(w->offYaw) > 0.12f); } }
    if (w->cuff) { float cy = cosf(b->yaw), sy = sinf(b->yaw); for (int q = 0; q < 2; q++) { float s_ = q ? 0.022f : -0.022f; b->hand[q] = v3(b->hip.x - cy * 0.085f - sy * s_, b->hip.y + 0.030f, b->hip.z - sy * 0.085f + cy * s_); b->handW[q] = 1; b->grip[q] = 0; b->bar[q] = v3(0, 1, 0); } if (w->t < z - 0.35f) b->door = fmaxf(b->door, 1); }
    if (!(c->gone >> (w->side < 0 ? CP_DOORL : CP_DOORR) & 1)) { c->open[dr] = b->door; c->openV[dr] = 0; c->openTo[dr] = w->t >= w->end ? 0 : b->door; c->loose &= ~(1u << dr); }
    V3 p = car_to_world(c, v3(0, 0.5f, 0)); float d = w->hero ? 0 : sqrtf((p.x - W.px) * (p.x - W.px) + (p.z - W.pz) * (p.z - W.pz));
    if (!w->latch && w->t >= a) { w->latch = 1; sfx_play_at(SFX_CARDOOR, d); }
    if (!w->shut && w->t >= z) { w->shut = 1; sfx_play_at(SFX_CARDOOR2, d); }
  }
}
void crew_update(float dt) { for (int k = 0; k < NCREW; k++) if (crew[k].used) crew_step(&crew[k], dt); }
/* oczy (widok z pierwszej osoby przy wsiadaniu) */
int crew_eye(int k, V3 *eye, float *yaw, float *pitch) {
  if (!crew_used(k)) return 0;
  Crew *w = &crew[k]; Car *c = &cars[w->car]; const KxStance *b = &w->b; const CabSpec *q = &CAB[c->type];
  float ln = b->lean + b->spine * 0.7f, cy = cosf(b->yaw), sy = sinf(b->yaw), up = (w->f.torso - 0.075f) * (1 - 0.08f * b->seat), fw = up * sinf(ln) + 0.055f * cosf(ln * 0.5f), hh = up * cosf(ln), rl = b->roll * up;
  V3 p = v3(b->hip.x + cy * fw - sy * rl, b->hip.y + hh, b->hip.z + sy * fw + cy * rl), e = v3(q->b + EYE_X, q->y + EYE_Y, w->seat ? fabsf(q->z) : -fabsf(q->z));
  float k2 = ease((b->seat - 0.35f) / 0.65f) * (w->s.slide != 0 ? 0.0f : 1.0f); if (w->s.slide != 0) e.z = b->hip.z, k2 = ease((b->seat - 0.35f) / 0.65f);
  p = v3add(v3mul(p, 1 - k2), v3mul(e, k2));
  { float in_ = 1 - ease((fabsf(p.z) - w->s.wall + 0.10f) / 0.22f), lim = w->s.hingeX - 0.155f; if (p.x > lim) p.x -= (p.x - lim) * in_; if (w->s.roof < 5 && p.y > w->s.roof - 0.055f) p.y -= (p.y - w->s.roof + 0.055f) * in_; } /* głowa mieści się w otworze drzwi: nie wchodzi w słupek, szybę ani dach */
  *eye = car_to_world(c, p);
  V3 f = car_to_world(c, v3(p.x + cy, p.y, p.z + sy)); *yaw = atan2f(f.x - eye->x, f.z - eye->z) - b->headYaw * 0.8f; *pitch = -b->headPitch * 0.8f - 0.10f; return 1;
}
/* puszczony w tej chwili: leci na bruk dokładnie z pozy, w której był (rate wyciągania nadaje mu pęd) */
void crew_fall(int k, HumanAnim *st, float push) {
  if (!crew_used(k)) return;
  Crew *w = &crew[k]; const Car *c = &cars[w->car]; M4 body, pre; car_mats(c, &body, &pre);
  V3 o = car_to_world(c, v3(0, 0, 0)), a = car_to_world(c, v3(-0.25f, 0, w->side)), d = v3norm(v3(a.x - o.x, 0, a.z - o.z));
  human_body_drop(w->type, &w->b, &body, st, v3(d.x * push, 0.15f, d.z * push), v3mul(d, 3.4f));
}
static void one_draw(const Crew *w) {
  const Car *c = &cars[w->car]; if (!c->alive) return;
  M4 body, pre; int sp = car_mats(c, &body, &pre); float dx = c->x - g_camPos.x, dz = c->z - g_camPos.z, d2 = dx * dx + dz * dz;
  human_body(w->type, &w->b, &body, sp ? &pre : NULL, (HumanAnim *)&w->an, 0, human_lod(d2), w->hero && crew_fpp(), NULL);
}
void crew_draw(void) { for (int k = 0; k < NCREW; k++) if (crew[k].used && (!crew[k].hero || (akcja_shown() && !(crew_fpp() && crew[k].exit && crew[k].t >= crew[k].end)))) one_draw(&crew[k]); }

/* ---------------------------------------------------------------- dojście do drzwi: dookoła auta, nie przez nie */
int walk_step(const Car *c, float *x, float *z, float *yaw, float tx, float tz, float v, float dt) { /* cel w układzie auta; 1 = na miejscu */
  float L = VS[c->type].L + 0.30f, Wd = VS[c->type].W + 0.17f; V3 l = car_to_local(c, v3(*x, c->y, *z)); float gx = tx, gz = tz;
  if (l.z * tz < 0 || fabsf(l.z) < Wd * 0.8f) { /* po drugiej stronie: najpierw za bliższy róg */
    float ex = (l.x + tx) * 0.5f > 0.2f ? L : -L;
    if (fabsf(l.x) < L - 0.12f && fabsf(l.z) >= Wd * 0.8f) { gx = ex; gz = l.z; } else if (l.z * tz < 0 || fabsf(l.z) < Wd * 0.8f) { gx = ex; gz = tz; }
  }
  V3 w = car_to_world(c, v3(gx, 0, gz)); float dx = w.x - *x, dz = w.z - *z, d = sqrtf(dx * dx + dz * dz), st = v * dt;
  if (d > 0.03f) { float a = atan2f(dx, dz); *yaw = wrap_pi(*yaw + CLAMP(wrap_pi(a - *yaw), -9 * dt, 9 * dt)); if (d < st) st = d; *x += dx / d * st; *z += dz / d * st; }
  return gx == tx && gz == tz && d <= st + 0.015f;
}

/* ---------------------------------------------------------------- kompan: jedzie z bohaterem */
enum { K_NONE, K_WAIT, K_WALK, K_BOARD, K_IN, K_EXIT, K_FOLLOW };
static struct { int st, type, car, crew, stuck; float x, z, yaw, t, v; int free; HumanAnim an; } K = {K_NONE, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0, {{0}}};
static float hd2(float x, float z) { return (x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz); }
void kompan_reset(void) { memset(&K, 0, sizeof K); K.car = K.crew = K.type = -1; }
int kompan_state(void) { return K.st; }
int kompan_seated(int car) { return K.st == K_IN && K.car == car ? K.type : -1; }
int kompan_waiting(void) { return drive >= 0 && (K.st == K_WALK || K.st == K_BOARD) && K.car == drive && K.t < 7; } /* jeszcze wsiada: auto stoi */
int kompan_take(int type, float *x, float *z, float *yaw) { /* scena przejmuje go jako aktora */
  if (K.st == K_NONE || K.st == K_IN || K.type != type || hd2(K.x, K.z) > 12 * 12) return 0;
  *x = K.x; *z = K.z; *yaw = K.yaw; if (K.crew >= 0) crew_free(K.crew); kompan_reset(); return 1;
}
/* staje przy drzwiach pasażera i czeka (początek jazdy w misji) */
void kompan_meet(int type, int car, float x, float z) {
  if (type < 0) { return; }
  if (K.st == K_IN && K.type == type) return;
  kompan_reset(); K.type = type; K.st = K_WAIT; K.car = car; K.x = x; K.z = z;
  if (car >= 0 && car < ncars && cars[car].alive) { /* swobodna strona pasażera, trochę z tyłu, przodem do ulicy */
    Car *c = &cars[car]; KxSeat s; car_seat_spec(c, 1, 1, &s); V3 p = car_to_world(c, v3(s.edgeX - 0.42f, 0, s.stepZ + 0.20f));
    if (world_solid_at(p.x, p.z)) p = car_to_world(c, v3(s.edgeX - 0.42f, 0, -s.stepZ - 0.55f));
    if (!x && !z) { K.x = p.x; K.z = p.z; }
    K.yaw = atan2f(W.px - K.x, W.pz - K.z);
  }
}
static void k_go(int car) { K.car = car; K.st = K_WALK; K.t = 0; K.stuck = 0; if (hd2(K.x, K.z) > 7 * 7) { Car *c = &cars[car]; V3 p = car_to_world(c, v3(-VS[c->type].L - 0.9f, 0, VS[c->type].W + 0.5f)); if (!world_solid_at(p.x, p.z)) { K.x = p.x; K.z = p.z; } } }
static int door_busy(int car, int side) { for (int k = 0; k < NCREW; k++) if (crew[k].used && crew[k].car == car && crew[k].side == side && k != K.crew) return 1; return 0; }
static int side_free(Car *c, int seat, int side) { KxSeat s; car_seat_spec(c, seat, side, &s); float x, z, y; kxb_stand(&s, 1, &x, &z, &y); V3 p = car_to_world(c, v3(x, 0, z)); return !world_solid_at(p.x, p.z); }
int car_side_free(Car *c, int seat, int side) { return side_free(c, seat, side); }
void kompan_update(float dt) {
  int want = scena_passenger_want(), instant = g_autoplay || S.maps[W.map].interior;
  if (K.st == K_NONE) { if (want >= 0 && drive >= 0) { K.type = want; K.st = K_IN; K.car = drive; } return; }
  K.t += dt;
  if (want < 0 || (want != K.type && K.st != K_BOARD)) {
    if (K.st == K_IN) { if (want >= 0) K.type = want; else kompan_reset(); return; }
    if (want >= 0) { K.type = want; }
    else if (K.st == K_WAIT || K.st == K_FOLLOW || K.st == K_WALK) { /* pożegnany: znika dopiero poza kadrem */
      K.st = K_FOLLOW; K.free = 1; if (hd2(K.x, K.z) > 20 * 20 || !r_visible_sphere(K.x, world_ground(K.x, K.z) + 0.5f, K.z, 0.8f)) kompan_reset(); return;
    }
  }
  int hc = drive >= 0 ? drive : akcja_entering();
  switch (K.st) {
    case K_WAIT: case K_FOLLOW: {
      if (hc >= 0 && cars[hc].alive) { if (instant) { K.st = K_IN; K.car = hc; } else k_go(hc); break; }
      if (scena_on() || W.trans) break;
      float dx = W.px - K.x, dz = W.pz - K.z, d = sqrtf(dx * dx + dz * dz), go = K.v > 0 ? 1.3f : 2.1f;
      { float sx, sz; if (plyw_shore(K.x, K.z, &sx, &sz) && ((sx - K.x) * (sx - K.x) + (sz - K.z) * (sz - K.z) < 0.5f || K.stuck > 12)) { K.v = 0; K.yaw = wrap_pi(K.yaw + CLAMP(wrap_pi(atan2f(dx, dz) - K.yaw), -3 * dt, 3 * dt)); break; } } /* czeka na brzegu */
      if (K.st == K_WAIT && d < 9 && K.car >= 0) { K.v = 0; K.yaw = wrap_pi(K.yaw + CLAMP(wrap_pi(atan2f(dx, dz) - K.yaw), -2.4f * dt, 2.4f * dt)); break; }
      if (d > go) {
        float v = d > 5 ? 2.6f : 1.25f, a = atan2f(dx, dz), ox = K.x, oz = K.z; K.v = v; if (K.stuck > 0) { a += K.stuck & 64 ? 1.2f : -1.2f; }
        K.yaw = wrap_pi(K.yaw + CLAMP(wrap_pi(a - K.yaw), -6 * dt, 6 * dt));
        move_circle(&K.x, &K.z, sinf(K.yaw) * v * dt, cosf(K.yaw) * v * dt, 0.15f, NULL); cars_push_out(&K.x, &K.z, world_ground(K.x, K.z), 0.15f);
        float m = sqrtf((K.x - ox) * (K.x - ox) + (K.z - oz) * (K.z - oz)); if (m < v * dt * 0.35f) K.stuck += 2; else if (K.stuck > 0) K.stuck--;
        if (d > 16 && !r_visible_sphere(K.x, world_ground(K.x, K.z) + 0.5f, K.z, 0.8f)) { float bx = W.px - sinf(W.yaw) * 2.2f, bz = W.pz - cosf(W.yaw) * 2.2f; if (!world_solid_at(bx, bz)) { K.x = bx; K.z = bz; K.stuck = 0; } }
      } else { K.v = 0; K.stuck = 0; K.yaw = wrap_pi(K.yaw + CLAMP(wrap_pi(atan2f(dx, dz) - K.yaw), -3 * dt, 3 * dt)); }
      break;
    }
    case K_WALK: {
      if (hc < 0) { K.st = K_FOLLOW; break; }
      Car *c = &cars[hc]; K.car = hc; if (K.t > 6 || fabsf(c->speed) > 1.2f) { K.st = K_IN; break; }
      int side = side_free(c, 1, 1) ? 1 : -1; if (side < 0 && door_busy(hc, -1)) { K.v = 0; break; }
      KxSeat s; car_seat_spec(c, 1, side, &s); float tx, tz, ty; kxb_stand(&s, 0, &tx, &tz, &ty); K.v = sqrtf(hd2(K.x, K.z)) > 4 ? 2.4f : 1.35f;
      if (walk_step(c, &K.x, &K.z, &K.yaw, tx, tz, K.v, dt)) {
        if (door_busy(hc, side)) { K.v = 0; break; }
        K.crew = crew_start(K.type, hc, 1, side, 0, 0, 1.30f, &K.an); if (K.crew < 0) { K.st = K_IN; break; }
        crew_from(K.crew, K.x, K.z, K.yaw); K.st = K_BOARD; K.t = 0;
      }
      break;
    }
    case K_BOARD: crew_where(K.crew, &K.x, &K.z, &K.yaw); if (crew_done(K.crew) || !crew_used(K.crew)) { crew_free(K.crew); K.crew = -1; K.st = K_IN; } break;
    case K_IN:
      if (drive < 0 && akcja_entering() < 0) { /* bohater wysiadł: on też */
        if (K.car < 0 || K.car >= ncars || !cars[K.car].alive || instant) { kompan_reset(); break; }
        Car *c = &cars[K.car];
        if (c->y < -0.35f) { /* auto w wodzie: dopłynął do najbliższego brzegu */
          for (int r = 1; r < 24; r++) for (int q = 0; q < 8 * r; q++) { int s = q / (2 * r), t = q % (2 * r) - r; float x = floorf(c->x) + 0.5f + (s == 0 ? t : s == 1 ? r : s == 2 ? -t : -r), z = floorf(c->z) + 0.5f + (s == 0 ? -r : s == 1 ? t : s == 2 ? r : -t); if (world_solid_at(x, z) || world_ground(x, z) < -0.4f) continue; K.x = x; K.z = z; K.yaw = atan2f(W.px - x, W.pz - z); K.st = K_FOLLOW; K.v = 0; K.stuck = 0; r = 99; break; }
          if (K.st == K_IN) kompan_reset();
          break;
        }
        int side = side_free(c, 1, 1) ? 1 : -1; if (door_busy(K.car, side)) break;
        K.crew = crew_start(K.type, K.car, 1, side, 1, 0, 1.25f, NULL); if (K.crew < 0) { kompan_reset(); break; }
        K.st = K_EXIT; K.t = 0;
      } else if (drive >= 0) K.car = drive;
      break;
    case K_EXIT: crew_where(K.crew, &K.x, &K.z, &K.yaw); if (crew_done(K.crew)) { HumanAnim *a = crew_anim(K.crew); if (a) K.an = *a; crew_free(K.crew); K.crew = -1; K.st = K_FOLLOW; K.v = 0; } break;
  }
}
void kompan_draw(void) {
  if (K.st != K_WAIT && K.st != K_WALK && K.st != K_FOLLOW) return;
  HumanPose p; memset(&p, 0, sizeof p); p.anim = K.v > 1.8f ? AN_RUN : K.v > 0 ? AN_WALK : AN_IDLE; p.st = &K.an; p.t = g_time;
  if (K.v <= 0 && !scena_on()) { p.look = 1; p.lx = W.px; p.lz = W.pz; p.ly = 0; }
  human_draw(K.type, K.x, world_ground(K.x, K.z), K.z, K.yaw, &p, 0);
}
