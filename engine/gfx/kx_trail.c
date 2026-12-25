/* KroniX Engine — ślady na ziemi (opis w kx_trail.h) */
#include "kx_trail.h"
#include "render.h"
#include <math.h>
#include <string.h>
#define NSEG 480
#define NLANE 512
#define STEP 0.22f
static struct { V3 a0, a1, b0, b1; float fa, fb, u, rgb[3]; } sg[NSEG];
static struct { V3 p, s; float a, u; int on; } ln[NLANE];
static int head;
void kxtr_clear(void) { memset(sg, 0, sizeof sg); memset(ln, 0, sizeof ln); }
void kxtr_add(int lane, V3 p, V3 side, float a, const float *rgb) {
  if (lane < 0 || lane >= NLANE) return;
  if (a < 0.02f) { ln[lane].on = 0; return; }
  if (!ln[lane].on) { ln[lane].on = 1; ln[lane].p = p; ln[lane].s = side; ln[lane].a = 0; ln[lane].u = 0; return; }
  V3 d = v3sub(p, ln[lane].p); float l = v3len(d);
  if (l < STEP) return;
  if (l > STEP * 8 || fabsf(d.y) > 0.5f) { ln[lane].on = 0; return; } /* przeskok: nowy tor */
  int k = head; head = (head + 1) % NSEG;
  sg[k].a0 = v3sub(ln[lane].p, ln[lane].s); sg[k].a1 = v3add(ln[lane].p, ln[lane].s); sg[k].b0 = v3sub(p, side); sg[k].b1 = v3add(p, side);
  sg[k].fa = ln[lane].a; sg[k].fb = a; sg[k].u = ln[lane].u; memcpy(sg[k].rgb, rgb, sizeof sg[k].rgb);
  ln[lane].p = p; ln[lane].s = side; ln[lane].a = a; ln[lane].u += l;
}
void kxtr_update(float dt, float fade) { static int at; for (int n = 0; n < NSEG / 16; n++) { at = (at + 1) % NSEG; float k = 1 - fminf(1, fade * dt * 16); sg[at].fa *= k; sg[at].fb *= k; } }
void kxtr_draw(float maxDist) {
  if (r_shadow_active()) return;
  for (int i = 0; i < NSEG; i++) {
    if (sg[i].fa < 0.01f && sg[i].fb < 0.01f) continue;
    float dx = sg[i].b0.x - g_camPos.x, dz = sg[i].b0.z - g_camPos.z, d = dx * dx + dz * dz; if (d > maxDist * maxDist) continue;
    float f = fminf(1, (maxDist - sqrtf(d)) / (maxDist * 0.3f)); V3 q[4] = {sg[i].a0, sg[i].a1, sg[i].b1, sg[i].b0};
    r_mark(q, sg[i].rgb, sg[i].fa * f, sg[i].fb * f, sg[i].u);
  }
}
