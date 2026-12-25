#include "kx_head.h"
#include <math.h>
#include <string.h>

static float lim(float v, float m) { return v < -m ? -m : v > m ? m : v; }
void kxhd_reset(KxHead *h) { memset(h, 0, sizeof *h); }
void kxhd_update(KxHead *h, V3 vel, float w, float steer, float unit, float k, float dt) {
  if (dt <= 0) return;
  if (!h->on) { h->on = 1; h->vel = vel; }
  /* przyspieszenie w układzie, który sam się obraca: dochodzi człon odśrodkowy; + w lewo to -z */
  V3 a = v3((vel.x - h->vel.x) / dt, (vel.y - h->vel.y) / dt, (vel.z - h->vel.z) / dt - w * vel.x); h->vel = vel;
  float g = 9.81f * unit; a.x = lim(a.x, 3 * g); a.y = lim(a.y, 3 * g); a.z = lim(a.z, 3 * g);
  float s = 1 - expf(-dt * 14); h->acc.x += (a.x - h->acc.x) * s; h->acc.y += (a.y - h->acc.y) * (1 - expf(-dt * 30)); h->acc.z += (a.z - h->acc.z) * s;
  /* sprężyna szyi: ok. 2,2 Hz, lekko niedotłumiona; siła bezwładności przeciwna do przyspieszenia auta */
  const float K = 190, C = 17; float *p = &h->p.x, *v = &h->v.x; const float *q = &h->acc.x; static const float G[3] = {0.55f, 0.22f, 0.42f};
  int n = (int)ceilf(dt / 0.009f); float t = dt / n;
  for (int i = 0; i < n; i++) for (int e = 0; e < 3; e++) { v[e] += (-q[e] * G[e] * k - K * p[e] - C * v[e]) * t; p[e] += v[e] * t; }
  h->p.x = lim(h->p.x, 0.07f * unit); h->p.y = lim(h->p.y, 0.035f * unit); h->p.z = lim(h->p.z, 0.06f * unit);
  float e = 1 - expf(-dt * 6), pt = lim(h->acc.x / g, 1) * 0.045f * k, rl = lim(h->acc.z / g, 1) * 0.06f * k, sp = fabsf(vel.x) / unit, lk = (steer * 0.16f + lim(w, 1.2f) * 0.11f) * fminf(1, sp / 3) * k;
  h->pitch += (pt - h->pitch) * e; h->roll += (rl - h->roll) * e; h->look += (lk - h->look) * (1 - expf(-dt * 4)); /* w zakręcie głowa kładzie się do środka */
}
