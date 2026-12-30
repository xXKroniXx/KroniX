/* KroniX Engine — głos silnika i jazdy (opis w kx_motor.h) */
#include "kx_motor.h"
#include "kx_audio.h"
#include <math.h>

#define SR AUDIO_RATE
#define TAU 6.2831853f
static inline float rn(unsigned *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return (int)*s * 4.6566e-10f; }
static float lpc(float hz) { return 1 - expf(-TAU * hz / SR); }
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
/* rytm strzałów V8 z wałem krzyżowym: strony odzywają się nierówno */
static const unsigned char VEE8[8] = {0, 1, 0, 0, 1, 0, 1, 1};
/* rezonator dwubiegunowy o wzmocnieniu 1 w szczycie */
static void res(float *k, float hz, float q) { float r = expf(-3.14159f * hz / (q * SR)); k[0] = 2 * r * cosf(TAU * hz / SR); k[1] = -r * r; k[2] = (1 - r) * sqrtf(1 - 2 * r * cosf(2 * TAU * hz / SR) + r * r); }
static float drive(float x) { return x / sqrtf(1 + x * x); }

static void coeffs(KxMotor *m) {
  KxMotorIn *c = &m->c; float k = cl(c->rpm / 3600, 0, 1.4f), ld = c->load, mu = cl(m->s.muffle, 200, 900);
  /* tłumik: na luzie głuchy, pod gazem się otwiera */
  m->cA = lpc(mu * (0.55f + 0.30f * k + 0.50f * ld)); m->cB = lpc(mu * (1.15f + 0.45f * k + 0.95f * ld)); m->cC = lpc(900 + 900 * ld + 400 * k);
  m->cBr = lpc(300 + 420 * ld + 260 * k); m->cOut = lpc(cl(c->cut > 0 ? c->cut : 6000, 120, 9000) * 0.72f);
  m->d0 = (int)(cl(m->s.pipe, 0.6f, 4) * 2 / 470 * SR); if (m->d0 > KXMO_PIPE - 80) m->d0 = KXMO_PIPE - 80;
  float big = cl(m->s.pipe / 2.7f, 0.6f, 1.4f); res(m->bk[0], 74 / big, 1.5f); res(m->bk[1], 128 / big, 1.8f); res(m->bk[2], 236 / big, 2.0f);
  /* równa jazda: po paru sekundach głos przysiada o połowę, każda zmiana gazu go budzi */
  float ch = fabsf(ld - m->was) * 3 + fabsf(m->t.rpm - c->rpm) / 260; m->was += (ld - m->was) * 0.004f; m->calm += (cl(1 - ch, 0, 1) - m->calm) * (ch > 0.4f ? 0.006f : 0.00045f);
  /* wał nigdy nie kręci się idealnie równo */
  m->wobT += (rn(&m->rng) - m->wobT) * 0.02f; m->wob += (m->wobT - m->wob) * 0.05f;
}
float kxmo_sample(KxMotor *m) {
  KxMotorIn *c = &m->c; const KxMotorIn *t = &m->t;
  if (!m->rng) m->rng = 0x9E3779B9u ^ (unsigned)(m->s.cyl * 7919);
  if (t->gain < 0.0005f && c->gain < 0.0005f) { c->gain = 0; return 0; }
  c->rpm += (t->rpm - c->rpm) * 0.0014f; c->load += (t->load - c->load) * (t->load > c->load ? 0.0011f : 0.0007f); c->gain += (t->gain - c->gain) * 0.0010f; c->gear += (t->gear - c->gear) * 0.003f; c->cut += (t->cut - c->cut) * 0.001f; c->miss = t->miss; c->on = t->on;
  if (m->tick-- <= 0) { m->tick = 47; coeffs(m); }
  int N = m->s.cyl > 0 ? m->s.cyl : 6; float idle = cl(1.7f - c->rpm / 800, 0, 1), rps = c->rpm / 60 * (1 + m->wob * (0.22f + 0.16f * idle * m->s.rough)), n = rn(&m->rng); if (rps < 0.4f) rps = 0;
  /* wał: pełny obieg to dwa obroty; każdy cylinder ma swój stały charakter i odrobinę przypadku */
  m->cyc += rps * 0.5 / SR; if (m->cyc >= 1) m->cyc -= 1;
  int k = (int)((float)(m->cyc * N) + m->jit + N) % N;
  if (k != m->fired) {
    m->fired = k; m->jit = rn(&m->rng) * m->s.rough * (0.012f + 0.05f * idle);
    int vb = m->s.vee ? (N == 8 ? VEE8[k] : k & 1) : N == 8 ? (k * 3 >> 2) & 1 : -1; /* z którego kolektora idzie ten wydech */
    float own = 1 + (0.13f + m->s.rough * 0.16f) * sinf(k * 2.4f + 1) + (vb < 0 ? 0 : vb ? 0.30f : -0.30f) + (N > 8 ? 0.22f * sinf(k * 1.5708f + 0.6f) : 0); /* nierówny rytm daje bulgot zamiast czystego tonu */
    float a = c->on == 2 ? (0.34f + 0.66f * c->load) * own * (1 + rn(&m->rng) * m->s.rough * (0.08f + 0.20f * idle)) : c->on == 1 ? 0.12f : 0.07f * cl(c->rpm / 400, 0, 1);
    if (c->on == 2 && c->miss > 0 && rn(&m->rng) * 0.5f + 0.5f < c->miss * 0.55f) a *= 0.10f; /* nie zapaliło… */
    else if (c->on == 2 && c->load < 0.10f && c->rpm > 1700 && rn(&m->rng) > 1.0f - (c->rpm - 1600) * 0.000012f) a *= 1.9f; /* …i mruknięcie w tłumiku po odjęciu gazu */
    float ms = cl(rps > 0 ? (52 - 16 * c->load) / 360 / rps : 0.01f, 0.0032f - 0.0009f * c->load, 0.012f); /* długość garbu: ćwierć obrotu z grubsza */
    KxMoPulse *p = &m->pl[m->np = (m->np + 1) % 6]; p->dx = 1 / (ms * SR); p->x = vb > 0 ? -0.0011f * SR * p->dx : 0; /* druga strona ma dłuższą drogę do tłumika */ p->amp = a; m->flow += a; m->mech = (0.55f + 0.45f * rn(&m->rng)) * m->s.valves; m->stEnv = 1;
  }
  float ex = 0; for (int i = 0; i < 6; i++) { KxMoPulse *p = &m->pl[i]; if (p->x >= 1) continue; float x = fmaxf(0, p->x), u = x < 0.32f ? x / 0.32f : (1 - x) / 0.68f; ex += p->amp * u * u * (3 - 2 * u); p->x += p->dx; } /* szybki wzrost, dłuższy spadek, bez kantów */
  m->flow *= 1 - fminf(0.02f, (0.6f + rps * N * 0.5f) * 0.55f / SR);
  /* rura: miękkie, stłumione odbicie od otwartego końca, a potem przesterowanie pod gazem */
  float back = m->line[(m->w - m->d0) & (KXMO_PIPE - 1)]; m->ref += (back - m->ref) * 0.055f; float y = ex - 0.34f * m->ref; m->line[m->w] = y;
  float hp = y - m->dcx + 0.9925f * m->dc; m->dcx = y; m->dc = hp; float gr = 1.1f + 2.0f * c->load; y = drive(hp * gr) / (0.75f + 0.25f * gr);
  /* tłumik: dwie komory, każda po dwa bieguny */
  m->a1 += (y - m->a1) * m->cA; m->a2 += (m->a1 - m->a2) * m->cA; m->b1 += (y - m->b1) * m->cB; m->b2 += (m->b1 - m->b2) * m->cB; m->c1 += (m->b1 - m->c1) * m->cC;
  float low = m->a2, mid = m->b2 - m->a2;
  float bd = 0; for (int i = 0; i < 3; i++) { float v = low * m->bk[i][2] + m->bk[i][0] * m->bod[i][0] + m->bk[i][1] * m->bod[i][1]; m->bod[i][1] = m->bod[i][0]; m->bod[i][0] = v; bd += v * (i == 0 ? 0.95f : i == 1 ? 1.0f : 0.90f); }
  float raw = low * 0.42f + bd * 0.62f + mid * (0.85f + 0.55f * c->load) + (m->c1 - m->b2) * (0.10f + 0.16f * c->load), out = raw - m->sub; m->sub += out * 0.0052f; /* bez dudnienia poniżej 40 Hz: głośniki i tak go nie oddadzą */
  /* szum gazów i ssanie: szeroki oddech, tylko lekko pulsujący, więc nie trzeszczy */
  m->br1 += (n - m->br1) * m->cBr; m->br2 += (m->br1 - m->br2) * m->cBr; m->br3 += (m->br2 - m->br3) * 0.012f; float br = m->br2 - m->br3, fl = cl(m->flow, 0, 3);
  out += br * (0.16f + 0.62f * c->load) * (0.55f + 0.55f * fminf(1.5f, ex)) * (0.25f + 0.30f * fl) * 0.62f;
  /* zawory: słychać je tylko z bliska na wolnych obrotach */
  m->mech *= 0.9915f; m->in1 += (n * m->mech - m->in1) * 0.30f; m->in2 += (m->in1 - m->in2) * 0.09f; out += (m->in1 - m->in2) * 0.020f * (0.35f + 0.65f * idle);
  /* przekładnia o prostych zębach: ciche zawodzenie rozmyte szumem, a nie gwizd */
  if (c->gear > 0.05f && rps > 0) { m->gph += rps * c->gear * (1 + m->br2 * 0.35f) / SR; if (m->gph >= 1) m->gph -= 1; else if (m->gph < 0) m->gph += 1; out += kx_fx_sin((float)m->gph) * m->s.whine * (0.0016f + 0.0050f * c->load) * cl(c->rpm / 2200, 0, 1); }
  /* rozrusznik: jęczy i zwalnia przed każdym sprężeniem */
  if (c->on == 1) { float s = (float)(m->cyc * N); s -= (int)s; float chug = 0.40f + 0.60f * sinf(s * 3.14159f); m->sph += (118 + 46 * chug) / SR; if (m->sph >= 1) m->sph -= 1; float sp = (float)m->sph, w = kx_fx_sin(sp) + 0.42f * kx_fx_sin(sp * 2 - (int)(sp * 2)) + 0.22f * kx_fx_sin(sp * 3 - (int)(sp * 3)) + 0.12f * kx_fx_sin(sp * 7 - (int)(sp * 7)); m->stEnv += (w * 0.5f + m->br1 * 1.6f - m->stEnv) * 0.20f; out += m->stEnv * (0.045f + 0.105f * chug); }
  else m->stEnv = 0;
  out *= 1 - 0.42f * m->calm;
  /* odbicie od domów: krótka, ciemna poświata, dzięki której silnik stoi na ulicy, a nie w słuchawce */
  float rm = 0; static const short TAP[4] = {497, 811, 1213, 1777}; static const float TG[4] = {0.30f, 0.24f, 0.19f, 0.14f}; for (int i = 0; i < 4; i++) rm += m->room[(m->w - TAP[i]) & (KXMO_PIPE - 1)] * TG[i];
  m->out2 += (rm - m->out2) * 0.11f; m->room[m->w] = out + m->out2 * 0.38f; m->w = (m->w + 1) & (KXMO_PIPE - 1); out += m->out2 * 0.55f;
  m->out1 += (out - m->out1) * m->cOut; out = m->out1 * c->gain * 1.0f; return out / (1 + fabsf(out) * 0.35f);
}

float kxmo_horn(KxHorn *h) {
  if (!h->on && h->e < 0.0004f) { h->e = h->t = 0; return 0; } if (!h->rng) h->rng = 991;
  if (h->on && h->e < 0.002f) h->t = 0; h->t += 1.0f / SR; h->e += ((h->on ? 1 : 0) - h->e) * (h->on ? 0.0032f : 0.0011f); /* narasta w 7 ms, gaśnie w 20 ms */
  if (h->tick-- <= 0) { h->tick = 31; h->jit += (rn(&h->rng) - h->jit) * 0.06f; float open = 0.35f + 0.65f * cl(h->t / 0.07f, 0, 1); h->cl = lpc(cl(h->cut > 0 ? h->cut : 7000, 200, 9000));
    for (int q = 0; q < 2; q++) { float f0 = h->s.hz * (q ? h->s.ratio : 1), sum = 0; for (int k = 0; k < 9; k++) { float f = f0 * (k + 1), g = logf(f / 900) / 0.72f, top = f / ((1250 + 1100 * h->s.bright) * open); float a = f0 < 20 ? 0 : (expf(-0.5f * g * g) + (k == 0 ? 0.45f : 0)) / (1 + top * top * top); h->a[q][k] = a; sum += a * a; } sum = sum > 0 ? 1 / sqrtf(sum) : 0; for (int k = 0; k < 9; k++) h->a[q][k] *= sum; } }
  float bend = 1 - 0.030f * expf(-h->t * 60) - (h->on ? 0 : 0.012f * (1 - h->e)) + 0.0011f * h->jit, x = 0;
  for (int q = 0; q < (h->s.ratio > 0 ? 2 : 1); q++) { h->ph[q] += h->s.hz * (q ? h->s.ratio : 1) * bend / SR; h->ph[q] -= floorf(h->ph[q]); float y = 0; for (int k = 0; k < 9; k++) y += h->a[q][k] * kx_fx_sin(h->ph[q] * (k + 1) + k * k * 0.13f); x += y; }
  x = drive(x * 0.55f) * h->e * (1 + 0.05f * h->jit); float y = x - h->hpx + 0.985f * h->hp; h->hpx = x; h->hp = y;
  h->l1 += (y - h->l1) * h->cl; h->l2 += (h->l1 - h->l2) * h->cl; return h->l2 * h->want;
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

float kxmo_train(KxTrain *m) {
  KxTrainIn *c = &m->c; const KxTrainIn *t = &m->t; if (!m->rng) m->rng = 90127;
  if (t->gain < 0.0005f && c->gain < 0.0005f) { c->gain = 0; return 0; }
  float a = 0.0008f; c->gain += (t->gain - c->gain) * 0.0010f; c->v += (t->v - c->v) * a; c->pull += (t->pull - c->pull) * a; c->brake += (t->brake - c->brake) * a * 0.5f; c->curve += (t->curve - c->curve) * a * 0.3f;
  c->steel += (t->steel - c->steel) * a; c->in += (t->in - c->in) * a; c->cut += (t->cut - c->cut) * a; c->pan += (t->pan - c->pan) * a;
  float n = rn(&m->rng), v = c->v, k = cl(v / 17, 0, 1.4f);
  if (m->tick-- <= 0) {
    m->tick = 63; static const float F[6] = {58, 97, 171, 262, 415, 668}, Q[6] = {3.0f, 5.0f, 8.0f, 9.0f, 12.0f, 14.0f}; if (!m->k[0][0]) for (int i = 0; i < 6; i++) res(m->k[i], F[i], Q[i]);
    m->cA = lpc(75 + 9 * v); m->cB = lpc(420 + 60 * v); m->cO = lpc(cl(c->cut > 0 ? c->cut : 7000, 200, 11000)); res(m->bA, 520 + 260 * cl(v / 6, 0, 1), 9);
    m->sqT += (rn(&m->rng) - m->sqT) * 0.05f; float w = cl(m->sqT * 3.0f + 0.35f, 0, 1); m->sqA += (w - m->sqA) * 0.12f; /* pisk łapie i puszcza */
  }
  /* koła na złączach: szyna 10 m, w wagonie dwa wózki po dwie osie; bliższy wózek głośniejszy */
  static const float OFF[4] = {0, 2.0f, 8.4f, 10.4f}, AMP[4] = {1, 0.86f, 0.52f, 0.46f}; m->d += v / SR;
  for (int i = 0; i < 4; i++) { int q = (int)((m->d + OFF[i] * 0.93f) / 10.0); if (q != m->last[i]) { m->last[i] = q; float g = AMP[i] * (0.30f + 0.70f * k) * (0.85f + 0.3f * fabsf(rn(&m->rng))); m->hit += g; m->hitE = 1; } }
  if (m->d > 1e6) { m->d = 0; for (int i = 0; i < 4; i++) m->last[i] = 0; }
  float h = m->hit; m->hit *= 0.9935f; m->hitE *= 0.9990f;
  m->lp1 += (n - m->lp1) * m->cA; m->lp2 += (m->lp1 - m->lp2) * m->cA; m->l3 += (n - m->l3) * m->cB;
  float ex = m->l3 * (0.10f * k + h * 0.9f) + h * (h > 0.3f ? 0.03f : 0), ring = 0; static const float G[6] = {1.5f, 1.4f, 1.1f, 0.9f, 0.55f, 0.35f}; /* pudło i blachownice odpowiadają na każde uderzenie */
  for (int i = 0; i < 6; i++) { float *y = m->y[i], o = ex * m->k[i][2] + m->k[i][0] * y[0] + m->k[i][1] * y[1]; y[1] = y[0]; y[0] = o; ring += o * G[i] * (i < 2 ? 1 : 0.25f + 0.75f * c->steel); }
  float out = m->lp2 * 5.2f * k * (0.75f + 0.25f * c->in) + ring * 5.0f + (n - m->l3) * h * 0.05f + m->l3 * 0.10f * k;
  /* silniki trakcyjne: zębata przekładnia śpiewa coraz wyżej */
  m->gph += v * 31.0f / SR; m->gph -= floorf(m->gph); m->gph2 += v * 46.7f / SR; m->gph2 -= floorf(m->gph2);
  out += (sinf(TAU * m->gph) + 0.45f * sinf(2 * TAU * m->gph) + 0.35f * sinf(TAU * m->gph2)) * (0.012f + 0.050f * c->pull) * cl(v / 4, 0, 1);
  /* obrzeża na łuku i żeliwne klocki */
  float sq = c->curve * cl((v - 1.5f) / 3, 0, 1) * m->sqA; m->sq1 += 1960.0f * (1 + 0.012f * m->sqT) / SR; m->sq1 -= floorf(m->sq1); m->sq2 += 3170.0f * (1 - 0.009f * m->sqT) / SR; m->sq2 -= floorf(m->sq2);
  out += (sinf(TAU * m->sq1) + 0.5f * sinf(TAU * m->sq2)) * sq * 0.045f * (0.8f + 0.2f * n);
  float o = n * m->bA[2] + m->bA[0] * m->b1 + m->bA[1] * m->b2; m->b2 = m->b1; m->b1 = o; out += o * c->brake * cl(v / 1.5f, 0, 1) * cl(1.5f - v / 9, 0.15f, 1) * 0.9f;
  m->o1 += (out - m->o1) * m->cO; m->o2 += (m->o1 - m->o2) * m->cO; out = (m->o1 + (m->o2 - m->o1) * c->in * 0.7f) * c->gain; return out / (1 + fabsf(out) * 0.5f);
}
