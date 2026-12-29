/* Sen: gracz podchodzi do łóżka, siada na brzegu, kładzie się, wybiera godzinę (skrypt s_dom_sen) i wstaje po tej samej stronie. */
#include "engine.h"
#include "lokale.h"
#include <math.h>
#include <string.h>

static struct { int st; float t, x, z, yaw, h, hw, hl; /* łóżko: środek, kierunek od wezgłowia, wysokość materaca */ V3 stand; float syaw, spitch; V3 edge, pil; float eyaw; int started; } Z;
enum { SN_NIC, SN_KLADZIE, SN_LEZY, SN_WSTAJE };

int sen_active(void) { return Z.st != SN_NIC; }
void sen_reset(void) { memset(&Z, 0, sizeof Z); }
/* łóżko przed graczem: patrzy na nie i stoi tuż obok */
static int look_bed(float *x, float *z, float *yaw, float *h) {
  if (Mi) return lok_lozko(x, z, yaw, h);
  float fx = sinf(W.yaw), fz = cosf(W.yaw);
  for (float r = 0.35f; r < 1.25f; r += 0.3f) if (city_bed_near(W.px + fx * r, W.pz + fz * r, x, z, yaw, h)) { /* odległość do obrysu, nie do środka */
    float dx = W.px + fx * r - *x, dz = W.pz + fz * r - *z, a = dx * sinf(*yaw) + dz * cosf(*yaw), b = dx * cosf(*yaw) - dz * sinf(*yaw);
    if (fabsf(a) < 0.62f * g_spaceK && fabsf(b) < 0.36f * g_spaceK) return 1;
  }
  return 0;
}
int sen_can(void) { float a, b, c, d; const MapDef *m = &S.maps[W.map]; return m->sen && !W.seated && !Z.st && world_enemies_alive() == 0 && look_bed(&a, &b, &c, &d); }
int sen_use(int any) { /* any: wynajęty pokój albo kupione mieszkanie (domy.c) */
  float x, z, yaw, h; const MapDef *m = &S.maps[W.map];
  if (Z.st || (!m->sen && !any) || world_enemies_alive()) return 0;
  if (!look_bed(&x, &z, &yaw, &h) && !(any && city_bed_near(W.px + sinf(W.yaw) * 0.8f, W.pz + cosf(W.yaw) * 0.8f, &x, &z, &yaw, &h))) return 0;
  sen_reset(); Z.st = SN_KLADZIE; Z.x = x; Z.z = z; Z.yaw = yaw; Z.h = h;
  float K = g_spaceK, sx = cosf(yaw), sz = -sinf(yaw), dx = W.px - x, dz = W.pz - z, side = dx * sx + dz * sz >= 0 ? 1 : -1, along = CLAMP(dx * sinf(yaw) + dz * cosf(yaw), -0.15f * K, 0.25f * K);
  Z.stand = v3(W.px, camY_(), W.pz); Z.syaw = W.yaw; Z.spitch = W.pitch;
  Z.edge = v3(x + sx * side * 0.30f * K + sinf(yaw) * along, W.gy + h + 0.36f, z + sz * side * 0.30f * K + cosf(yaw) * along); Z.eyaw = atan2f(sx * side, sz * side);
  Z.pil = v3(x - sinf(yaw) * 0.40f * K, W.gy + h + 0.15f, z - cosf(yaw) * 0.40f * K);
  W.vx = W.vz = 0; W.crouch = 0; sfx_play(SFX_SLIDE);
  return 1;
}
void sen_update(void) {
  if (Z.st == SN_NIC) return;
  W.bob = 0; W.vx = W.vz = 0;
  if (Z.st == SN_KLADZIE) { Z.t += 1 / 60.0f / 1.7f; if (Z.t >= 1) { Z.t = 1; Z.st = SN_LEZY; script_start(script_find("s_dom_sen"), NULL); } }
  else if (Z.st == SN_LEZY) { if (!script_running() && !W.trans) { Z.st = SN_WSTAJE; sfx_play(SFX_SLIDE); } }
  else { Z.t -= 1 / 60.0f / 1.5f; if (Z.t <= 0) { Z.st = SN_NIC; W.yaw = Z.syaw; W.pitch = 0; } }
}
static float turn(float a, float b, float k) { float d = b - a; while (d > PI_F) d -= 2 * PI_F; while (d < -PI_F) d += 2 * PI_F; return a + d * k; }
static float ease(float k) { k = CLAMP(k, 0, 1); return k * k * (3 - 2 * k); }
int sen_cam(RCam *c) { /* stoi → siedzi na brzegu tyłem do łóżka → głowa na poduszce, wzrok w suficie */
  if (Z.st == SN_NIC) return 0;
  float t = CLAMP(Z.t + (Z.st == SN_KLADZIE ? g_alpha / 60 / 1.7f : 0), 0, 1), a = ease(t / 0.5f), b = ease((t - 0.45f) / 0.55f), w = sinf(b * PI_F);
  V3 p = v3add(Z.stand, v3mul(v3sub(Z.edge, Z.stand), a)); p = v3add(p, v3mul(v3sub(Z.pil, Z.edge), b));
  c->pos = v3(p.x, p.y + 0.05f * w + (Z.st == SN_LEZY ? 0.004f * sinf(g_time * 1.5f) : 0), p.z);
  c->yaw = turn(turn(Z.syaw, Z.eyaw, a), Z.yaw, b); c->pitch = Z.spitch * (1 - a) - 0.25f * sinf(a * PI_F) + b * 0.62f; c->roll = 0;
  return 1;
}
int sen_under(float *x, float *z, float *yaw) { if (Z.st == SN_NIC || Z.t < 0.86f) return 0; *x = Z.x; *z = Z.z; *yaw = Z.yaw; return 1; } /* leży pod kocem */
