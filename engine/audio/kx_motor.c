/* KroniX Engine — głos silnika i jazdy (opis w kx_motor.h) */
#include "kx_motor.h"
#include "kx_audio.h"
#include <math.h>

#define SR AUDIO_RATE
#define TAU 6.2831853f
static inline float rn(unsigned *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return (int)*s * 4.6566e-10f; }
static float lpc(float hz) { return 1 - expf(-TAU * hz / SR); }
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
/* rytm strzałów V8 z wałem krzyżowym: cylindry nie rozkładają się równo na dwie strony */
static const unsigned char VEE8[8] = {0, 1, 0, 0, 1, 0, 1, 1};

static void coeffs(KxMotor *m) {
  KxMotorIn *c = &m->c; float r = c->rpm / 60, k = cl(c->rpm / 3600, 0, 1.3f);
  m->cM = lpc(m->s.muffle * (1.15f + 0.9f * k + 1.5f * c->load)); m->cOut = lpc(cl(c->cut > 0 ? c->cut : 6000, 120, 12000));
  m->cAtk = lpc(900 + 1700 * k + 1900 * c->load); m->cDec = expf(-1.0f / (SR * cl(0.16f / fmaxf(1, r * m->s.cyl * 0.5f), 0.0008f, 0.0034f)));
  float f = 122 + 46 * k, q = 0.988f; m->bb1 = 2 * q * cosf(TAU * f / SR); m->bb2 = -q * q; /* pudło tłumika dudni przy tej częstotliwości */
  m->cPipe = lpc(1150);
}
float kxmo_sample(KxMotor *m) {
  KxMotorIn *c = &m->c; const KxMotorIn *t = &m->t;
  if (!m->rng) m->rng = 0x9E3779B9u ^ (unsigned)(m->s.cyl * 7919);
  if (t->gain < 0.0005f && c->gain < 0.0005f) { c->gain = 0; return 0; }
  c->rpm += (t->rpm - c->rpm) * 0.0020f; c->load += (t->load - c->load) * 0.0024f; c->gain += (t->gain - c->gain) * 0.0010f; c->gear += (t->gear - c->gear) * 0.003f; c->cut += (t->cut - c->cut) * 0.001f; c->miss = t->miss; c->on = t->on;
  if (m->tick-- <= 0) { m->tick = 47; coeffs(m); }
  int N = m->s.cyl > 0 ? m->s.cyl : 6; float rps = c->rpm / 60, n = rn(&m->rng); if (rps < 0.4f) rps = 0;
  /* wał: pełny obieg to dwa obroty; zapłony w równych odstępach z drobnym rozrzutem */
  m->cyc += rps * 0.5 / SR; if (m->cyc >= 1) m->cyc -= 1;
  float ph = (float)(m->cyc * N); int k = (int)(ph + m->jit * 0.10f + N) % N;
  if (k != m->fired) {
    m->fired = k; float idle = cl(1.6f - c->rpm / 900, 0, 1), rg = m->s.rough * (0.16f + 0.9f * idle); m->jit = rn(&m->rng) * rg;
    float own = 1 + 0.16f * m->s.rough * sinf(k * 2.4f + 1); /* cylindry nie są identyczne: stąd „charakter” */
    float a = c->on == 2 ? (0.40f + 0.58f * c->load) * own * (1 + 0.55f * rg * rn(&m->rng)) : c->on == 1 ? 0.10f : 0.07f * cl(c->rpm / 400, 0, 1);
    if (c->on == 2 && c->miss > 0 && rn(&m->rng) * 0.5f + 0.5f < c->miss * 0.55f) a *= 0.12f; /* nie zapaliło… */
    else if (c->on == 2 && c->load < 0.12f && c->rpm > 1500 && rn(&m->rng) > 1.0f - (c->rpm - 1400) * 0.000022f) a *= 2.6f; /* …i strzał w tłumik po odjęciu gazu */
    int b = m->s.vee ? (N == 8 ? VEE8[k] : k & 1) : 0; m->p1[b] += a; m->inEnv += 0.5f * c->load + 0.12f; m->stEnv = 1;
  }
  /* wylot z cylindra i rura z odbiciem od otwartego końca */
  float ex = 0; int d0 = (int)(m->s.pipe * 2 / 470 * SR); if (d0 > KXMO_PIPE - 80) d0 = KXMO_PIPE - 80; if (d0 < 8) d0 = 8;
  for (int b = 0; b <= (m->s.vee ? 1 : 0); b++) {
    m->p1[b] *= m->cDec; m->p2[b] += (m->p1[b] - m->p2[b]) * m->cAtk;
    float src = m->p2[b] * (1 + 0.42f * n * (0.35f + c->load)), back = m->line[b][(m->w - d0 - b * 61) & (KXMO_PIPE - 1)];
    m->ref[b] += (back - m->ref[b]) * m->cPipe; float y = src - 0.58f * m->ref[b]; m->line[b][m->w] = y; ex += y * (b ? 0.85f : 1);
  }
  m->w = (m->w + 1) & (KXMO_PIPE - 1);
  float dc = ex - m->hpx + 0.9925f * m->hp; m->hpx = ex; m->hp = dc; dc += dc * fabsf(dc) * 0.35f; /* bez dudnienia poniżej słyszalności; mocny impuls stromieje w rurze */
  float d2 = dc - m->hp2x + 0.9945f * m->hp2; m->hp2x = dc; m->hp2 = d2; ex = d2;
  float bz = ex * 0.0009f + m->bb1 * m->bz1 + m->bb2 * m->bz2; m->bz2 = m->bz1; m->bz1 = bz;
  m->lp1 += (ex + bz * 0.42f - m->lp1) * m->cM; m->lp2 += (m->lp1 - m->lp2) * m->cM;
  float out = (m->lp2 * 0.62f + m->lp1 * 0.30f + ex * (0.03f + 0.07f * c->load)) * 0.21f;
  /* ssanie: sapanie gaźnika w rytm zapłonów */
  m->inEnv *= 0.99885f; float nn = n * m->inEnv; m->in1 += (nn - m->in1) * 0.085f; m->in2 += (m->in1 - m->in2) * 0.030f; out += (m->in1 - m->in2) * 0.13f * cl(c->rpm / 1500, 0.2f, 1.3f);
  /* zawory i popychacze: drobne, suche stuknięcia dwa razy na cykl cylindra */
  if (rps > 0) { m->tap += rps * N / SR; if (m->tap >= 1) { m->tap -= 1; m->tk = (0.6f + 0.4f * rn(&m->rng)) * m->s.valves; } }
  m->tk *= 0.9935f; float x = n * m->tk * 0.20f + 1.742f * m->tk1 - 0.905f * m->tk2; m->tk2 = m->tk1; m->tk1 = x; out += x * 0.020f;
  /* przekładnia o prostych zębach wyje na niskich biegach */
  if (c->gear > 0.05f) { m->gph += rps * c->gear / SR; if (m->gph >= 1) m->gph -= 1; float g = kx_fx_sin((float)m->gph) + 0.35f * kx_fx_sin((float)(m->gph * 2 - (int)(m->gph * 2))); out += g * m->s.whine * (0.008f + 0.020f * c->load) * cl(c->rpm / 1800, 0, 1.2f); }
  /* rozrusznik: wieniec koła zamachowego jęczy i zwalnia przed każdym sprężeniem */
  if (c->on == 1) { float s = fmodf(ph, 1), chug = 0.45f + 0.55f * sinf(s * 3.14159f); m->sph += (165 + 70 * chug) / SR; if (m->sph >= 1) m->sph -= 1; float w = (float)(2 * m->sph - 1); m->stEnv += (w * 0.5f + n * 0.35f - m->stEnv) * 0.16f; out += m->stEnv * (0.12f + 0.17f * chug); }
  m->out1 += (out - m->out1) * m->cOut; out = m->out1 * c->gain; return out / (1 + fabsf(out) * 0.55f);
}

float kxmo_road(KxRoad *r) {
  KxRoadIn *c = &r->c; const KxRoadIn *t = &r->t; if (!r->rng) r->rng = 77123;
  if (t->gain < 0.0005f && c->gain < 0.0005f) { c->gain = 0; return 0; }
  c->gain += (t->gain - c->gain) * 0.001f; c->skid += (t->skid - c->skid) * (t->skid > c->skid ? 0.0016f : 0.0006f); c->roll += (t->roll - c->roll) * 0.001f; c->rough += (t->rough - c->rough) * 0.0005f; c->wet += (t->wet - c->wet) * 0.0005f; c->wind += (t->wind - c->wind) * 0.0005f; c->cut += (t->cut - c->cut) * 0.001f;
  float n = rn(&r->rng);
  if (r->tick-- <= 0) { /* pisk wędruje: opona łapie i puszcza */
    r->tick = 63; r->lfo += (rn(&r->rng) - r->lfo) * 0.035f; r->flut += (rn(&r->rng) - r->flut) * 0.25f; float f = 640 + 130 * c->skid + 190 * r->lfo; r->a1 = 2 * 0.9966f * cosf(TAU * f / SR); r->b1 = 2 * 0.9950f * cosf(TAU * f * 1.51f / SR);
    r->cl = lpc(90 + 26 * c->roll + 500 * c->rough); r->ch = lpc(2600); r->co = lpc(cl(c->cut > 0 ? c->cut : 8000, 200, 12000)); r->cw = lpc(260 + 900 * c->wind);
  }
  float out = 0, sp = cl(c->roll / 26, 0, 1.3f);
  /* szum toczenia, szorstkość bruku i trawy */
  r->l1 += (n - r->l1) * r->cl; r->l2 += (r->l1 - r->l2) * r->cl; out += r->l2 * (0.35f + 2.3f * c->rough) * sp * 1.15f;
  r->h1 += (n - r->h1) * r->ch; out += (n - r->h1) * c->wet * sp * 0.075f; /* woda spod kół */
  r->w1 += (n - r->w1) * r->cw; r->w2 += (r->w1 - r->w2) * r->cw * 0.3f; out += (r->w1 - r->w2) * c->wind * c->wind * 0.55f;
  float s = c->skid * (1 + 0.5f * r->flut), dry = 1 - 0.85f * c->wet, g = n * s * 0.012f;
  float y1 = g + r->a1 * r->f1 - 0.9966f * 0.9966f * r->f2; r->f2 = r->f1; r->f1 = y1; float y2 = g + r->b1 * r->g1 - 0.9950f * 0.9950f * r->g2; r->g2 = r->g1; r->g1 = y2;
  float sq = (y1 + 0.5f * y2) * dry * (1 - 0.8f * c->rough); sq = sq / (1 + fabsf(sq)); out += sq * 0.36f + (r->l1 * 0.5f + (n - r->h1) * 0.10f) * s * (0.35f + c->wet * 0.5f + c->rough);
  r->o1 += (out - r->o1) * r->co; return r->o1 * c->gain;
}
