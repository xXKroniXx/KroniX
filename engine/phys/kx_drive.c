/* KroniX Engine — jazda: silnik z krzywą momentu, sprzęgło, skrzynia, mechanizm różnicowy, hamulce i opony.
 * Każde koło kręci się własną prędkością; siła opony bierze się z poślizgu (wzdłużnego i bocznego naraz), więc blokowanie kół, buksowanie,
 * podsterowność i zarzucanie na ręcznym wychodzą same. Poślizg liczony jest niejawnie (połowienie), dzięki czemu 240 kroków na sekundę wystarcza. */
#include "kx_phys.h"
#include <math.h>
#include <string.h>

#define RPM 0.10471976f /* obr./min → rad/s */
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- dane auta */
void kxv_tune(KxVehicle *v, const KxCarSpec *s, float mass, float g, float unit) {
  float u2 = 1 / (unit * unit); /* N·m → kg·j²/s² (j = jednostka gry, unit = metrów w jednostce) */
  v->torque = s->torque * u2; v->rpmIdle = s->rpmIdle > 0 ? s->rpmIdle : 600; v->rpmPeak = s->rpmPeak; v->rpmMax = s->rpmMax;
  v->ngears = s->ngears; for (int k = 0; k < KXV_GEARS; k++) v->ratio[k] = s->ratio[k] * s->final; v->ratioR = s->reverse * s->final;
  v->inertiaE = (0.10f + s->torque * 0.0007f) * u2; v->shiftTime = s->shift > 0 ? s->shift : 0.45f; v->driven = s->driven ? s->driven : 2;
  v->inertiaW = 0.6f * 0.018f * mass * v->wheelR * v->wheelR; /* koło z oponą i bębnem: około 1,8% masy auta */
  v->mu = s->mu; v->brake = mass * g * 0.98f; v->brakeBias = 0.60f; v->rollRes = 0.014f;
  /* opór powietrza dobrany tak, żeby na najwyższym biegu kończyło się na podanej prędkości */
  float r = v->ratio[v->ngears - 1], w = s->vmax / v->wheelR * r, F = v->torque * kxv_torque(v, w / RPM) * r * 0.9f / v->wheelR - v->rollRes * mass * g;
  v->drag = fmaxf(F, mass * g * 0.01f) / (s->vmax * s->vmax); v->vmax = s->vmax;
  v->slipX = 0.13f; v->slipY = 0.15f; v->slide = 0.80f; /* opony diagonalne: miękkie, ślizgają się łagodnie i z ostrzeżeniem */
  v->loadSens = 0.16f; v->relax = 0.45f / unit;
  v->on = 2; v->eng = v->rpmIdle * RPM; v->gear = 1; v->clutch = 1;
}
/* krzywa momentu (0..1) dla obrotów: płaska od dołu, po szczycie opada, za ograniczeniem nic */
float kxv_torque(const KxVehicle *v, float rpm) {
  float x = rpm / v->rpmPeak, t = x < 1 ? 1 - 0.38f * (1 - x) * (1 - x) : 1 - 0.30f * (x - 1) * (x - 1);
  if (rpm > v->rpmMax) t *= cl(1 - (rpm - v->rpmMax) / (v->rpmMax * 0.06f), 0, 1);
  return cl(t, 0, 1);
}
/* kierowca nie kręci dalej, niż opony są w stanie skręcić: przy prędkości wystarcza parę stopni */
float kxv_steer_limit(const KxVehicle *v, float speed) {
  float sp = fabsf(speed), wb = fmaxf(0.3f, v->mount[0].x - v->mount[2].x), g = fabsf(kxp_world()->gravity.y);
  if (v->ngears < 1) return v->maxSteer / (1.0f + sp * (v->steerFade > 0 ? v->steerFade : 0.09f));
  float grip = atanf(wb * v->mu * v->gripScale * g * 1.05f / fmaxf(0.5f, sp * sp)) + v->slipY * 0.75f, soft = v->maxSteer / (1.0f + sp * (v->steerFade > 0 ? v->steerFade : 0.09f));
  return fminf(v->maxSteer, fminf(grip, soft + 0.02f));
}

/* ---------------------------------------------------------------- zespół napędowy */
static float gear_ratio(const KxVehicle *v, int g) { return g < 0 ? -v->ratioR : g == 0 ? 0 : v->ratio[g - 1]; }
static void shift_to(KxVehicle *v, int g) {
  if (g == v->gear || v->shiftT > 0) return;
  v->gearNext = g; v->shiftT = v->shiftTime * (g > v->gear ? 1.0f : 0.85f) * (g < 0 || v->gear < 0 ? 0.8f : 1); v->sinceShift = 0; v->clutch = 0; v->locked = 0; v->shifted++;
}
int kxv_shift(KxVehicle *v, int dir) { /* skrzynia ręczna: +1 wyżej, -1 niżej; 0 = zgrzyt, bieg nie wszedł */
  int g = v->shiftT > 0 ? v->gearNext : v->gear, n = g + dir; if (g == -1 && dir > 0) n = 1; if (g == 1 && dir < 0) n = -1;
  if (n < -1 || n > v->ngears || (n < 0 && v->speed > 0.8f) || (g < 0 && v->speed < -0.8f)) return 0;
  if (dir < 0 && n > 0 && v->speed / v->wheelR * gear_ratio(v, n) > v->rpmMax * 1.12f * RPM) return 0;
  if (v->shiftT > 0) { v->gearNext = n; return 1; }
  shift_to(v, n); return 1;
}
/* zwraca moment na jednym kole napędzanym; *Iw = bezwładność koła z podłączonym silnikiem */
static float powertrain(KxVehicle *v, float win, int nd, float dt, float *Iw) {
  float idle = v->rpmIdle * RPM, sp = v->speed, thr = v->throttle, pedal = 0, brk = v->brakeIn; *Iw = v->inertiaW;
  /* pedały: gaz w stronę przeciwną do ruchu hamuje, a po zatrzymaniu wchodzi wsteczny */
  if (v->manual) { pedal = fmaxf(0, thr); if (thr < 0) brk = fmaxf(brk, -thr); }
  else if (thr > 0) { if (sp < -0.5f) brk = fmaxf(brk, thr); else { pedal = thr; if (v->gear < 1 && v->shiftT <= 0) shift_to(v, 1); } }
  else if (thr < 0) { if (sp > 0.5f) brk = fmaxf(brk, -thr); else { pedal = -thr; if (v->gear > -1 && v->shiftT <= 0) shift_to(v, -1); } }
  if (v->eco > 0) pedal *= 1 - 0.30f * v->eco;
  if (v->limit > 0 && sp > 0 && v->gear >= 0) { pedal = fminf(pedal, cl((v->limit - sp) * 1.4f + 0.12f, 0, 1)); if (sp > v->limit + 0.5f && thr > 0) brk = fmaxf(brk, cl((sp - v->limit - 0.5f) * 0.12f, 0, 0.35f)); }
  v->gas += cl(pedal - v->gas, -9 * dt, 6 * dt); v->pedalB += cl(brk - v->pedalB, -10 * dt, 6.5f * dt);
  /* zmiana biegów: decyduje prędkość auta, nie chwilowe buksowanie */
  v->sinceShift += dt;
  if (v->shiftT > 0) { v->shiftT -= dt; if (v->shiftT <= 0) { v->shiftT = 0; v->gear = v->gearNext; v->clutch = 0; } }
  else if (!v->manual && v->gear >= 1 && v->on == 2) {
    float w = sp / v->wheelR / RPM, now = w * v->ratio[v->gear - 1], up = v->rpmMax * (0.50f + 0.43f * v->gas) * (1 - 0.16f * v->eco);
    if (v->gear < v->ngears && now > up && v->pedalB < 0.02f && w * v->ratio[v->gear] > v->rpmIdle * 1.35f && v->sinceShift > 0.7f && v->ground[2] + v->ground[3]) shift_to(v, v->gear + 1);
    else if (v->gear > 1 && v->pedalB > 0.25f) { if (sp < 1.2f) { v->gear = 1; v->locked = 0; v->clutch = 0; v->sinceShift = 0; } } /* hamując, wciska sprzęgło; jedynkę wrzuca przed samym zatrzymaniem */
    else if (v->gear > 1) { float lo = w * v->ratio[v->gear - 2], dn = fmaxf(v->rpmIdle * 1.45f, v->rpmMax * (0.22f + 0.20f * v->gas * v->gas)); if (now < dn && lo < up * 0.94f && lo < v->rpmMax * 0.9f && v->sinceShift > 0.5f) shift_to(v, v->gear - (v->gear > 2 && w * v->ratio[v->gear - 2] < v->rpmIdle * 1.2f ? 2 : 1)); }
  }
  /* silnik */
  if (v->on == 1) { /* rozrusznik: obraca wałem, zwalniając na każdym sprężaniu */
    v->crank += dt; v->eng += ((19 + 5 * sinf(v->crank * 44)) - v->eng) * fminf(1, dt * 14); v->load = 0; v->locked = 0; v->clutch = 0; return 0;
  }
  if (v->on != 2) { v->eng += (0 - v->eng) * fminf(1, dt * 5); v->load = 0; v->locked = 0; v->clutch = 0; v->crank = 0; return 0; }
  float gas = v->shiftT > 0 ? (v->gearNext < v->gear && v->gearNext > 0 && v->eng < sp / v->wheelR * gear_ratio(v, v->gearNext) ? 0.7f : 0) : /* redukcja z międzygazem */ v->gas * v->power, rpm = v->eng / RPM, T = v->torque * kxv_torque(v, rpm), fr = v->torque * (0.05f + 0.17f * rpm / v->rpmMax);
  float gov = v->eng < idle * 1.02f ? cl((idle * 1.02f - v->eng) / (idle * 0.25f), 0, 1) * v->torque * 0.35f : 0, net = fmaxf(gas * T, gov) - (1 - gas) * fr * (v->eng > idle ? 1 : 0.4f);
  v->load += ((T > 0 ? cl(fmaxf(gas, gov / fmaxf(1e-4f, v->torque)), 0, 1) : 0) - v->load) * fminf(1, dt * 18);
  float r = gear_ratio(v, v->gear), in = win * r; /* obroty wału, gdyby sprzęgło trzymało */
  if (v->shiftT > 0 || v->gear == 0) { v->locked = 0; v->clutch = 0; v->eng = fmaxf(0, v->eng + net / v->inertiaE * dt); return 0; }
  if (v->locked && in < idle * 1.02f) v->locked = 0;
  if (!v->locked) { /* ślizga się: przy ruszaniu puszczane w miarę obrotów, po zmianie biegu stopniowo */
    v->clutch = fminf(1, v->clutch + dt / 0.28f); float grab = cl((v->eng - idle * 1.04f) / (idle * 1.25f), 0, 1); if (in > idle * 1.3f) grab = 1; else if (v->gas < 0.02f) grab = 0;
    float cap = v->torque * 1.75f * v->clutch * grab, d = v->eng - in, Tc = cap * cl(d / 6, -1, 1);
    v->eng = fmaxf(0, v->eng + (net - Tc) / v->inertiaE * dt); float d2 = v->eng - in;
    if (in > idle * 1.05f && (d * d2 <= 0 || fabsf(d2) < 3) && v->clutch * grab > 0.4f) v->locked = 1;
    return Tc * r * 0.9f / nd;
  }
  v->clutch = 1; v->eng = in; *Iw += v->inertiaE * r * r / nd; return net * r * (net > 0 ? 0.9f : 1) / nd;
}

/* ---------------------------------------------------------------- opona */
/* siła (część przyczepności) dla poślizgu znormalizowanego: rośnie do 1 przy rho = 1, potem łagodnie opada do ślizgu */
static float grip_curve(float q, float slide) { return q < 1 ? q * (1.5f - 0.5f * q * q) : slide + (1 - slide) * expf((1 - q) * 0.9f); }

/* podłoże pod kołem: koło jest okręgiem, więc krawężnik „wtacza się” łagodnie (próbki przed i za stykiem obniżone o strzałkę łuku) */
static float wheel_ground(const KxPhysWorld *W, V3 mp, V3 f0, float R) {
  float g0 = W->ground ? W->ground(W->ctx, mp.x, mp.y, mp.z) : 0;
  for (int k = -2; k <= 2; k++) {
    if (!k) continue;
    float d = R * 0.42f * k, sag = R - sqrtf(fmaxf(0, R * R - d * d)), gk = (W->ground ? W->ground(W->ctx, mp.x + f0.x * d, mp.y, mp.z + f0.z * d) : 0) - sag; if (gk > g0) g0 = gk;
  }
  return g0;
}
/* odległość mocowania od podłoża wzdłuż resoru; na pochyłości promień trafia w ziemię gdzie indziej niż pionowo pod mocowaniem, stąd druga próbka (sieczna: na płaszczyźnie dokładnie) */
static float wheel_ray(const KxPhysWorld *W, V3 mp, V3 up, V3 f0, float R) {
  float g0 = wheel_ground(W, mp, f0, R), t = (mp.y - g0) / up.y, f = mp.y - g0;
  if (up.y > 0.9995f || !W->ground || t < 0.01f) return t;
  float gc = W->ground(W->ctx, mp.x, mp.y, mp.z), g2 = W->ground(W->ctx, mp.x - up.x * t, mp.y, mp.z - up.z * t), h = sqrtf(up.x * up.x + up.z * up.z) * t;
  if (fabsf(g2 - gc) > 0.7f * h) return t; /* to nie pochyłość, tylko próg (krawężnik obok koła): bez poprawki, inaczej koło by na nim podskakiwało */
  float e = mp.y - up.y * t - (g2 + g0 - gc), k = f / (f - e); /* e: ile nad ziemią jest koniec promienia */
  return t * cl(k, 0.7f, 1.4f);
}
/* auto od razu w położeniu spoczynkowym: nadwozie równolegle do podłoża, resory ugięte pod ciężarem, każde koło na ziemi.
 * Bez tego auto wstawione i uśpione (zaparkowane) nie ma policzonego ugięcia i jest rysowane z kołami pod jezdnią. */
void kxv_settle(int id) {
  KxVehicle *v = kxv(id); if (!v) return;
  KxBody *b = kxp_body(v->body); const KxPhysWorld *W = kxp_world(); if (!b || v->k <= 0) return;
  float yaw = kxp_yaw(v->body), R = v->wheelR, st = v->rest - fminf(v->rest, b->mass * fabsf(W->gravity.y) * 0.25f / v->k), h[4], c = cosf(yaw), s = sinf(yaw); V3 f = v3(c, 0, -s);
  for (int pass = 0; pass < 2; pass++) { /* drugi raz, bo po pochyleniu koła stoją odrobinę gdzie indziej */
    float sum = 0;
    for (int i = 0; i < 4; i++) { V3 m = pass ? kxp_dir(v->body, v->mount[i]) : v3(v->mount[i].x * c + v->mount[i].z * s, v->mount[i].y, -v->mount[i].x * s + v->mount[i].z * c); h[i] = wheel_ground(W, v3add(b->p, m), f, R); sum += h[i] * 0.25f; }
    float wb = v->mount[0].x - v->mount[2].x, tr = v->mount[1].z - v->mount[0].z, y = sum + R + st - (v->mount[0].y + v->mount[2].y) * 0.5f;
    if (fabsf(y - b->p.y) > R + v->rest || wb < 0.01f || tr < 0.01f) return; /* wstawione w powietrzu: niech spadnie */
    float pitch = atanf((h[0] + h[1] - h[2] - h[3]) * 0.5f / wb), roll = -atanf((h[1] + h[3] - h[0] - h[2]) * 0.5f / tr); if (fabsf(pitch) > 0.45f || fabsf(roll) > 0.45f) return;
    float cy = cosf(yaw / 2), sy = sinf(yaw / 2), cz = cosf(pitch / 2), sz = sinf(pitch / 2), cx = cosf(roll / 2), sx = sinf(roll / 2), q[4] = {sy * sz, sy * cz, cy * sz, cy * cz}; /* yaw * pitch * roll */
    b->q[0] = q[3] * sx + q[0] * cx; b->q[1] = q[1] * cx + q[2] * sx; b->q[2] = q[2] * cx - q[1] * sx; b->q[3] = q[3] * cx - q[0] * sx; b->p.y = y;
  }
  V3 up = kxp_dir(v->body, v3(0, 1, 0)); float t = 0; f = kxp_dir(v->body, v3(1, 0, 0));
  for (int i = 0; i < 4; i++) t += 0.25f * wheel_ray(W, v3add(b->p, kxp_dir(v->body, v->mount[i])), up, f, R);
  b->p.y += (R + st - t) / up.y;
  for (int i = 0; i < 4; i++) { float len = wheel_ray(W, v3add(b->p, kxp_dir(v->body, v->mount[i])), up, f, R) - R; v->compress[i] = v->prevComp[i] = cl(v->rest - len, 0, v->rest); v->ground[i] = len < v->rest; }
}

/* środek koła (y w układzie nadwozia) do rysowania: liczony z bieżącego położenia auta, więc opona styka się z jezdnią także na pochyłości i przy hamowaniu
 * (compress pochodzi z początku podkroku i jest o ułamek kroku spóźnione) */
float kxv_wheel_y(const KxVehicle *v, int i) {
  V3 up = kxp_dir(v->body, v3(0, 1, 0)), f = kxp_dir(v->body, v3(1, 0, 0)), mp = v3add(kxp_body(v->body)->p, kxp_dir(v->body, v->mount[i])); float len = v->rest;
  if (up.y > 0.3f) len = cl(wheel_ray(kxp_world(), mp, up, f, v->wheelR) - v->wheelR, -0.03f, v->rest); /* dobite resory: koło chowa się jeszcze trochę w nadkole */
  return v->mount[i].y - len;
}

void kxv_forces(KxVehicle *v, float dt) {
  KxBody *b = kxp_body(v->body); const KxPhysWorld *W = kxp_world();
  V3 up = kxp_dir(v->body, v3(0, 1, 0)), fwd = kxp_dir(v->body, v3(1, 0, 0)), f0 = fwd; float G = fabsf(W->gravity.y), quarter = b->mass * 0.25f;
  v->speed = v3dot(b->v, fwd); v->lateral = v3dot(b->v, kxp_dir(v->body, v3(0, 0, 1)));
  /* kierownica: ramiona potrzebują chwili, wieniec sam wraca do prostej */
  float want = v->steerIn * kxv_steer_limit(v, v->speed), ds = want - v->steer, rate = (v->steerRate > 0 ? (fabsf(want) < fabsf(v->steer) && want * v->steer >= 0 ? 1.5f : 1) * (0.22f + kxv_steer_limit(v, v->speed) * v->steerRate) : 2.6f) * dt;
  if (v->steerRate > 0) { /* ręka rozpędza się i zwalnia; puszczoną kierownicę prostują same koła, tym mocniej, im szybciej jedzie auto */
    float full = rate / dt, back = fabsf(want) < 0.01f ? 0.55f + 0.45f * cl(fabsf(v->speed) / 5, 0, 1) : 1, aim = cl(ds * 14, -full * back, full * back);
    v->steerV += cl(aim - v->steerV, -full * dt / 0.16f, full * dt / 0.16f); if (aim * v->steerV < 0) v->steerV *= 1 - fminf(1, dt * 20);
    float st = v->steerV * dt; if (fabsf(st) > fabsf(ds)) st = ds; v->steer += st;
  } else { v->steerV = 0; v->steer += cl(ds, -rate, rate); }
  int nd = (v->driven & 1 ? 2 : 0) + (v->driven & 2 ? 2 : 0); float win = 0; for (int i = 0; i < 4; i++) if (v->driven >> (i >> 1) & 1) win += v->omega[i] / nd;
  float Iw, Td = powertrain(v, win, nd, dt, &Iw), hb = v->handbrake; v->rpm = cl(v->eng / RPM / v->rpmMax, 0, 1.1f);
  for (int i = 0; i < 4; i++) {
    int drv = v->driven >> (i >> 1) & 1, rear = i >= 2, s = i ^ 1; float I = drv ? Iw : v->inertiaW, R = v->wheelR, T = drv ? Td : 0;
    float Tb = v->brake * v->pedalB * (rear ? 1 - v->brakeBias : v->brakeBias) * 0.5f * R + (rear ? hb * v->brake * 0.55f * R : 0);
    V3 mp = v3add(b->p, kxp_dir(v->body, v->mount[i])), down = v3mul(up, -1);
    v->ground[i] = 0; v->slip[i] = 0;
    int air = down.y > -0.3f; float x = 0, t = 0; /* na boku albo na dachu koła wiszą */
    if (!air) {
      t = wheel_ray(W, mp, up, f0, R); float len = t - R; if (len > v->rest) air = 1; else x = fminf(v->rest, v->rest - len);
    }
    if (air) { /* w powietrzu: kręci się swobodnie */
      v->compress[i] = v->prevComp[i] = 0; v->omega[i] += T / I * dt; float bd = (Tb + 0.002f * I) / I * dt; v->omega[i] = fabsf(v->omega[i]) > bd ? v->omega[i] - (v->omega[i] > 0 ? bd : -bd) : 0; v->spin[i] += v->omega[i] * dt; v->fy[i] = 0; continue;
    }
    float xv = cl((x - v->prevComp[i]) / dt, -2.5f, 2.5f); /* zawór tłumika: twarde uderzenia nie wybijają auta w powietrze */
    v->prevComp[i] = x; v->compress[i] = x; v->ground[i] = 1;
    float Fz = v->k * x + v->c * (xv > 0 ? 0.75f : 1.25f) * xv; if (v->compress[s] > 0) Fz += (rear && v->antirollR > 0 ? v->antirollR : v->antiroll) * v->k * (x - v->compress[s]);
    if (Fz < 0) Fz = 0;
    if (x > v->rest * 0.92f) Fz += (x - v->rest * 0.92f) * v->k * 8; /* dobicie: twardy ogranicznik */
    V3 cp = v3add(mp, v3mul(down, t)); kxp_force(v->body, mp, v3mul(up, Fz));
    /* podłoże: przyczepność i opór toczenia (trawa, szuter, bruk) */
    float sm = 1, sr = 1; if (W->surface) { if (v->surfN <= 0) W->surface(W->ctx, cp.x, cp.y, cp.z, &v->surfMu[i], &v->surfRoll[i]); sm = v->surfMu[i] > 0 ? v->surfMu[i] : 1; sr = v->surfRoll[i] > 0 ? v->surfRoll[i] : 1; }
    float st = i < 2 ? v->steer : 0; V3 wf = kxp_dir(v->body, v3(cosf(st), 0, -sinf(st))); wf.y = 0; wf = v3norm(wf); V3 wr = v3(-wf.z, 0, wf.x), vc = kxp_point_vel(v->body, cp);
    float vl = v3dot(vc, wf), vs = v3dot(vc, wr), as = hb > 0.5f ? 0 : v->assist, flat = v->flat >> i & 1 ? 0.55f : 1; if (flat < 1) sr += 6;
    float over = Fz / fmaxf(1e-4f, quarter * G) - 1, ls = v->loadSens > 0 ? cl(1 - v->loadSens * over, 0.7f, 1.12f) : 1; /* dociążona opona trzyma mocniej, ale nie proporcjonalnie: przechył kosztuje przyczepność */
    float cap = v->mu * v->gripScale * sm * flat * Fz * ls * (rear ? 1 + 0.08f * as : 1);
    /* pomoc: kierowca wyczuwa granicę, więc gaz i hamulec nie zabierają całej przyczepności bocznej */
    if (as > 0) {
      float room = sqrtf(fmaxf(0, cap * cap - v->fy[i] * v->fy[i])) * R, lim = room * 0.97f + (1 - as) * cap * R * 0.6f;
      if (drv) { float inertial = room * I / fmaxf(1e-6f, quarter * R * R); T = cl(T, -lim - inertial, lim + inertial); }
      if (fabsf(vl) > 1) { float dem = fminf(1, fabsf(vs) / (fabsf(vl) + 0.45f) / v->slipY); Tb = fminf(Tb, cap * R * (0.97f * sqrtf(1 - 0.85f * dem * dem) + (1 - as) * 0.5f * dem)); } /* hamuje na granicy, a w skręcie odpuszcza, żeby auto jeszcze słuchało kierownicy */
    }
    float vref = fmaxf(fabsf(vl), 0.35f), qy = vs / (fabsf(vl) + 0.45f) / v->slipY, w0 = v->omega[i], Fx = 0, wn = w0, q = 0;
    float bd = Tb / I * dt, lo = -cap, hi = cap;
    for (int k = 0; k < 11; k++) { /* siła, przy której koło po tym kroku ślizga się dokładnie tyle, ile ta siła wymaga */
      float F = (lo + hi) * 0.5f, w = w0 + (T - F * R) / I * dt; w = fabsf(w) > bd ? w - (w > 0 ? bd : -bd) : 0;
      float qx = (w * R - vl - F * dt / quarter) / vref / v->slipX; q = sqrtf(qx * qx + qy * qy); float c = q > 1e-5f ? cap * grip_curve(q, v->slide) * qx / q : 0;
      Fx = F; wn = w; if (fabsf(c - F) < cap * 0.004f) break; if (c > F) lo = F; else hi = F;
    }
    v->omega[i] = wn; v->spin[i] += wn * dt;
    float Fy = q > 1e-5f ? -cap * grip_curve(q, v->slide) * qy / q : 0, my = fabsf(vs) * quarter / dt; if (fabsf(Fy) > my) Fy = Fy > 0 ? my : -my; /* nie przestrzeliwać zera */
    /* opona potrzebuje kawałka drogi, żeby się ułożyć: siła boczna przychodzi z opóźnieniem, wyraźnym przy małej prędkości */
    if (v->relax > 0) { v->fy[i] += (Fy - v->fy[i]) * fminf(1, dt * (6 + fabsf(vl) / v->relax)); if (fabsf(vl) > 0.8f && fabsf(v->fy[i]) < fabsf(Fy)) Fy = v->fy[i]; }
    else v->fy[i] += (Fy - v->fy[i]) * fminf(1, dt * 30);
    float skid = sqrtf((wn * R - vl) * (wn * R - vl) + vs * vs); v->slip[i] = q > 0.95f && skid > 0.5f ? cl((q - 0.95f) * 0.8f, 0, 1) * cl(skid / 2.0f, 0, 1) : 0;
    Fx -= v->rollRes * sr * Fz * cl(vl / 0.06f, -1, 1) + (sr > 1 ? (sr - 1) * v->rollRes * Fz * vl * 0.06f : 0);
    /* siła nieco nad stykiem: realny przechył bez łatwego dachowania */
    kxp_force(v->body, v3add(cp, v3mul(v3sub(b->p, cp), v->lift)), v3add(v3mul(wf, Fx), v3mul(wr, Fy)));
  }
  v->surfN = v->surfN <= 0 ? 3 : v->surfN - 1;
  /* pomoc: moment przeciw obrotowi większemu, niż wynika ze skrętu kół i przyczepności */
  float sp = fabsf(v->speed);
  if (v->assist > 0 && hb < 0.5f && sp > 1.5f && (v->ground[2] || v->ground[3])) {
    float wb = fmaxf(0.3f, v->mount[0].x - v->mount[2].x), lim = v->mu * v->gripScale * G / sp, w = b->w.y, wt = cl(v->speed * tanf(v->steer) / wb, -lim, lim);
    if (fabsf(w) > fabsf(wt) || w * wt < 0) b->T.y -= (w - wt) / fmaxf(1e-6f, b->iI.y) * 4.0f * v->assist;
  }
  float vv = v3len(b->v); if (vv > 0.01f) b->F = v3sub(b->F, v3mul(b->v, v->drag * vv)); /* opór powietrza */
}
