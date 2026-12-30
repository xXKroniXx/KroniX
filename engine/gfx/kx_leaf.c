/* KroniX Engine — lecące liście (opis w kx_leaf.h). */
#include "kx_leaf.h"
#include "glapi.h"
#include <string.h>
enum { NLEAF = 512, NTREE = 96 };
enum { LF_NIC, LF_LECI, LF_LEZY };
typedef struct { V3 p, v; float yaw, spin, ph, om, amp, t, gy, size, tilt; uint32_t col; uint8_t st, tick; } Leaf;
static Leaf lf[NLEAF]; static int head, ntr; static float tr[NTREE][4], acc, zegar; static uint32_t los = 2463534242u; static int lay;
static GMesh gm; static MB mb;
static float rnd(void) { los ^= los << 13; los ^= los >> 17; los ^= los << 5; return (float)(los >> 8 & 0xFFFF) / 65535.0f; }
static float rr(float a, float b) { return a + (b - a) * rnd(); }
void kxlf_trees_clear(void) { ntr = 0; }
void kxlf_tree(float x, float y, float z, float r) { if (ntr >= NTREE) return; float *q = tr[ntr++]; q[0] = x; q[1] = y; q[2] = z; q[3] = r; }
void kxlf_clear(void) { memset(lf, 0, sizeof lf); ntr = 0; acc = 0; }
int kxlf_count(int *air) { int n = 0, a = 0; for (int i = 0; i < NLEAF; i++) { n += lf[i].st != LF_NIC; a += lf[i].st == LF_LECI; } if (air) *air = a; return n; }
/* złoto, żółć, pomarańcz, rdza, brąz i trochę jeszcze zielonych */
static const uint32_t BARWY[8] = {0xD2A63C, 0xC9912E, 0xDDBB55, 0xB8662A, 0x9C4A26, 0x86603A, 0xC27A30, 0x9A9A48};
static Leaf *nowy(V3 p, V3 v, float size) {
  Leaf *q = &lf[head]; for (int k = 0; k < 24 && q->st == LF_LECI; k++) { head = (head + 1) % NLEAF; q = &lf[head]; }
  head = (head + 1) % NLEAF; memset(q, 0, sizeof *q); q->st = LF_LECI; q->p = p; q->v = v; q->gy = -1000; q->size = size * rr(0.75f, 1.3f);
  q->yaw = rr(0, 6.283f); q->spin = rr(-1.6f, 1.6f); q->ph = rr(0, 6.283f); q->om = rr(3.0f, 5.2f); q->amp = rr(0.18f, 0.46f); q->tilt = rr(0.5f, 1.0f); q->tick = (uint8_t)(rnd() * 8);
  uint32_t c = BARWY[(int)(rnd() * 7.99f)]; float l = rr(0.78f, 1.0f); q->col = 0xFF000000u | (uint32_t)((c >> 16 & 255) * l) << 16 | (uint32_t)((c >> 8 & 255) * l) << 8 | (uint32_t)((c & 255) * l); return q;
}
static float poryw(V3 p, float w) { return w * (0.55f + 0.45f * sinf(p.x * 0.21f + zegar * 1.3f + 1.7f * sinf(p.z * 0.13f + zegar * 0.31f))); } /* wiatr wieje falami: sąsiednie liście reagują razem */
void kxlf_update(const KxlfScene *s, float dt, float rate, float wind, V3 eye) {
  zegar += dt; lay = s->layer; if (dt <= 0) return;
  for (acc += rate * (0.35f + 2.6f * wind * wind) * ntr * dt; acc >= 1; acc -= 1) { /* odrywa się z obrzeża korony */
    if (!ntr) { acc = 0; break; } const float *q = tr[(int)(rnd() * (ntr - 0.01f))]; float a = rr(0, 6.283f), u = rr(-0.75f, 0.35f), r = q[3] * sqrtf(1 - u * u) * rr(0.55f, 0.95f);
    nowy(v3(q[0] + cosf(a) * r, q[1] + u * q[3], q[2] + sinf(a) * r), v3(0, -0.1f, 0), s->size);
  }
  for (int i = 0; i < NLEAF; i++) {
    Leaf *q = &lf[i]; if (q->st == LF_NIC) continue; float dx = q->p.x - eye.x, dz = q->p.z - eye.z; if (dx * dx + dz * dz > 46 * 46) { q->st = LF_NIC; continue; }
    q->t += dt; float g = poryw(q->p, wind);
    if (q->st == LF_LEZY) { /* leży; mocny podmuch przesuwa go po ziemi, potem niknie wśród innych */
      if (g > 0.62f && rnd() < dt * 0.8f * g) { q->st = LF_LECI; q->t = 0; q->v = v3(0.93f * g * 1.1f, rr(0.25f, 0.7f) * g, 0.36f * g * 1.1f); q->p.y += 0.01f; continue; }
      if (q->t > 26) { q->p.y -= dt * 0.012f; if (q->t > 29) q->st = LF_NIC; } continue;
    }
    if (!(++q->tick & 7) || q->gy < -999) { q->gy = s->ground(s->ctx, q->p.x, q->p.z); if (q->gy < -500) { q->st = LF_NIC; continue; } }
    q->ph += q->om * dt; q->yaw += q->spin * dt * (0.6f + g);
    float sn = sinf(q->ph), cs = cosf(q->yaw * 0.35f + q->om), zs = sinf(q->yaw * 0.35f + q->om), k = 1 - expf(-dt * 3.2f), low = q->p.y - q->gy; float w = g * (low < 0.4f ? 0.35f + 1.6f * low : 1); /* przy ziemi wieje słabiej */
    V3 e = v3(0.93f * w * 1.9f + cs * sn * q->amp, -(0.42f + 0.30f * cosf(2 * q->ph) * q->tilt) + 0.25f * (g - 0.4f) * (low > 0.5f), 0.36f * w * 1.9f + zs * sn * q->amp); /* na końcu wahnięcia zwalnia, w środku spada szybciej */
    q->v = v3add(q->v, v3mul(v3sub(e, q->v), k)); q->p = v3add(q->p, v3mul(q->v, dt));
    if (q->p.y <= q->gy + 0.006f) { q->gy = s->ground(s->ctx, q->p.x, q->p.z); if (q->gy < -500) { q->st = LF_NIC; continue; } if (q->p.y <= q->gy + 0.006f) { q->p.y = q->gy + 0.006f + (i & 7) * 0.0006f; q->st = LF_LEZY; q->t = 0; } }
  }
}
void kxlf_wake(V3 p, V3 v, float r, float litter) {
  float sp = sqrtf(v.x * v.x + v.z * v.z); if (sp < 1.2f) return; float f = fminf(1, (sp - 1.2f) / 7);
  for (int i = 0; i < NLEAF; i++) {
    Leaf *q = &lf[i]; if (q->st == LF_NIC) continue; float dx = q->p.x - p.x, dz = q->p.z - p.z, d = dx * dx + dz * dz; if (d > r * r || fabsf(q->p.y - p.y) > 1.0f) continue;
    if (q->st == LF_LEZY) { if (rnd() > 0.14f) continue; q->st = LF_LECI; q->t = 0; q->p.y += 0.01f; q->v = v3(v.x * rr(0.15f, 0.5f) + rr(-0.6f, 0.6f), rr(0.5f, 1.7f) * f + 0.2f, v.z * rr(0.15f, 0.5f) + rr(-0.6f, 0.6f)); }
    else { float k = 0.05f * (1 - d / (r * r)); q->v.x += (v.x * 0.6f - q->v.x) * k; q->v.z += (v.z * 0.6f - q->v.z) * k; q->v.y += 0.05f * f; }
  }
  if (litter > 0.05f && rnd() < litter * f * 0.22f) { float a = rr(-0.7f, 0.7f) * r; V3 q = v3(p.x - v.z / sp * a, p.y + 0.02f, p.z + v.x / sp * a); nowy(q, v3(v.x * rr(0.1f, 0.45f) + rr(-0.5f, 0.5f), rr(0.6f, 1.9f) * f, v.z * rr(0.1f, 0.45f) + rr(-0.5f, 0.5f)), 0.05f)->gy = p.y; }
}
static void wierz(Vert *v, V3 p, V3 n, float u, float w, uint32_t c) {
  memset(v, 0, sizeof *v); v->p[0] = p.x; v->p[1] = p.y; v->p[2] = p.z; v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z; v->uv[0] = u; v->uv[1] = w; v->uv[2] = (float)lay; v->c[0] = (uint8_t)(c >> 16); v->c[1] = (uint8_t)(c >> 8); v->c[2] = (uint8_t)c;
}
void kxlf_draw(void) {
  if (r_shadow_active()) return; if (!mb.v) mb_init(&mb); mb_reset(&mb);
  for (int i = 0; i < NLEAF; i++) {
    const Leaf *q = &lf[i]; if (q->st == LF_NIC) continue; float dx = q->p.x - g_camPos.x, dy = q->p.y - g_camPos.y, dz = q->p.z - g_camPos.z, d2 = dx * dx + dy * dy + dz * dz; if (d2 > 32 * 32 || !r_visible_sphere(q->p.x, q->p.y, q->p.z, 0.1f)) continue;
    float cy = cosf(q->yaw), sy = sinf(q->yaw), ro = q->st == LF_LECI ? sinf(q->ph + 1.2f) * 1.05f * q->tilt : 0.10f * sinf(q->ph), pi = q->st == LF_LECI ? cosf(q->ph * 0.7f) * 0.6f : 0.06f * cosf(q->ph), h = q->size * 0.5f, b = h * 0.72f, fold = q->st == LF_LECI ? 0.38f : 0.22f;
    float cr = cosf(ro), sr = sinf(ro), cp = cosf(pi), sp = sinf(pi); V3 f = v3(sy * cp, sp, cy * cp), s = v3(cy * cr, sr, -sy * cr), n = v3norm(v3cross(f, s)); s = v3cross(n, f);
    V3 A = v3sub(q->p, v3mul(f, h)), B = v3add(q->p, v3mul(f, h)), m = v3add(q->p, v3mul(f, -h * 0.18f)), up = v3mul(n, b * fold), C = v3add(v3add(m, v3mul(s, b)), up), D = v3add(v3sub(m, v3mul(s, b)), up);
    if (n.y < 0 && q->st == LF_LEZY) n = v3mul(n, -1);
    Vert *v = mb_push(&mb, 6); if (!v) break; float U = (i & 15) * 0.06f, W = (i >> 4 & 15) * 0.06f; V3 n1 = v3norm(v3sub(n, v3mul(s, fold))), n2 = v3norm(v3add(n, v3mul(s, fold)));
    wierz(v, A, n1, U, W, q->col); wierz(v + 1, B, n1, U + 0.05f, W, q->col); wierz(v + 2, C, n1, U + 0.03f, W + 0.03f, q->col); wierz(v + 3, B, n2, U + 0.05f, W, q->col); wierz(v + 4, A, n2, U, W, q->col); wierz(v + 5, D, n2, U + 0.03f, W + 0.03f, q->col);
  }
  if (!mb.n) return; gm_update(&gm, &mb); M4 id = m4_identity(); glDisable(GL_CULL_FACE); r_draw(&gm, &id, 0xFFFFFFFFu); glEnable(GL_CULL_FACE);
}
