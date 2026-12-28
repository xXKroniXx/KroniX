/* KroniX Engine — pociski (opis w kx_bullet.h) */
#include "kx_bullet.h"
#include <string.h>

static KxBullet B[KXBL_MAX]; static int nb; static unsigned rs = 0x2545F491u;
static float rf(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (int)rs * 4.6566e-10f; }

KxBullet *kxbl_fire(const KxblShot *s) {
  int k = -1; float fd = -1;
  for (int i = 0; i < KXBL_MAX; i++) { if (!B[i].on) { k = i; break; } if (B[i].flown > fd) { fd = B[i].flown; k = i; } } /* pełno: ustępuje najdalszy */
  if (k < 0) return NULL;
  if (!B[k].on) nb++;
  KxBullet *b = &B[k]; memset(b, 0, sizeof *b);
  b->p = b->prev = s->p; b->v = s->v; b->vis = s->vis; b->e = 1; b->pen = s->pen; b->drag = s->drag; b->dmg = s->dmg; b->range = s->range > 0 ? s->range : 80;
  b->on = 1; b->delay = s->delay; b->kind = s->kind; b->owner = s->owner; b->tag = s->tag; b->skipWhat = -1;
  return b;
}
void kxbl_clear(void) { memset(B, 0, sizeof B); nb = 0; }
int kxbl_count(void) { return nb; }
KxBullet *kxbl_at(int i) { return i >= 0 && i < KXBL_MAX && B[i].on && B[i].delay < 0 ? &B[i] : NULL; }
static void off(KxBullet *b) { b->on = 0; nb--; }

void kxbl_step(const KxblWorld *w, float dt) {
  if (!nb) return;
  for (int i = 0; i < KXBL_MAX; i++) {
    KxBullet *b = &B[i]; if (!b->on) continue;
    if (b->delay > 0) { b->delay--; continue; }
    if (b->delay == 0) { b->delay = -1; if (w->start) w->start(w->ctx, b); if (!b->on) continue; }
    b->prev = b->p; float left = dt;
    for (int k = 0; k < 8 && left > 1e-5f && b->on; k++) {
      V3 a = b->p, c = v3add(a, v3mul(b->v, left)); c.y -= 0.5f * w->g * left * left;
      V3 d = v3sub(c, a); float len = v3len(d); KxblHit h; memset(&h, 0, sizeof h); h.t = 1;
      if (len < 1e-6f) { off(b); break; }
      int got = w->trace(w->ctx, b, a, c, &h); float t = got ? h.t : 1, s = len * t, sp = v3len(b->v), k1 = expf(-b->drag * s);
      b->flown += s; b->v = v3mul(b->v, k1); b->e *= k1 * k1; b->v.y -= w->g * left * t; b->p = got ? v3add(a, v3mul(d, t)) : c; left *= 1 - t;
      if (!got) { if (b->flown > b->range || b->e < 0.03f) off(b); break; }
      V3 dir = v3mul(d, 1 / len); const KxblMat *m = &w->mat[h.mat]; float cs = fabsf(v3dot(dir, h.n)), cost = m->res * (h.thick > 0 ? h.thick : 1) / fmaxf(cs, 0.25f), was = b->e; int res;
      b->nhit++;
      if (cs < m->rico && b->nrico < 2) { /* rykoszet: odbicie z rozrzutem, zawsze od powierzchni */
        V3 r = v3sub(dir, v3mul(h.n, 2 * v3dot(dir, h.n))); r = v3norm(v3(r.x + rf() * 0.16f, r.y + rf() * 0.16f, r.z + rf() * 0.16f)); float up = v3dot(r, h.n); if (up < 0.05f) r = v3norm(v3add(r, v3mul(h.n, 0.08f - up)));
        b->e *= m->ricoE; b->v = v3mul(r, sp * sqrtf(m->ricoE)); b->p = v3add(b->p, v3mul(h.n, 0.004f)); b->nrico++; b->skipWhat = -1; res = KXBL_RICO;
      } else if (m->res < 9 && b->pen * b->e > cost) { /* na wylot: słabszy i lekko zbity z toru */
        float ne = b->e - cost / b->pen; V3 r = v3norm(v3(dir.x + rf() * m->wob, dir.y + rf() * m->wob, dir.z + rf() * m->wob));
        b->v = v3mul(r, sp * sqrtf(fmaxf(ne, 0.01f) / b->e)); b->e = ne; b->p = v3add(b->p, v3mul(dir, 0.003f)); b->skipWhat = h.what; b->skipId = h.id; res = KXBL_PASS;
      } else { b->e = 0; res = KXBL_STOP; }
      w->hit(w->ctx, b, res == KXBL_RICO ? v3sub(b->p, v3mul(h.n, 0.004f)) : b->p, &h, res, was - b->e);
      if (b->on && (res == KXBL_STOP || b->e < 0.04f)) off(b);
    }
  }
}
V3 kxbl_lead(V3 from, V3 to, V3 tv, float speed, float g) {
  float t = 0; V3 q = to;
  for (int k = 0; k < 3; k++) { t = v3len(v3sub(q, from)) / fmaxf(speed, 1); q = v3add(to, v3mul(tv, t)); q.y += 0.5f * g * t * t; }
  return v3norm(v3sub(q, from));
}
