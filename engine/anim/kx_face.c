/* KroniX Engine: żywa twarz (opis w kx_face.h) */
#include "kx_face.h"
#include <math.h>
#include <string.h>

typedef struct { signed char ch; float w; } W;
typedef struct { W w[9]; float asym, lid, jaw, flush, blink /* odstęp mrugnięć względem zwykłego */, roam /* zasięg błądzenia wzroku */; } Mood;
#define _ {-1, 0}
static const Mood M[KXF_MOODS] = {
  [KXF_NEUTRAL]  = {{{KXF_SMILE, 0.05f}, _}, 0.2f, 0, 0, 0, 1, 1},
  [KXF_HAPPY]    = {{{KXF_SMILE, 0.62f}, {KXF_SQUINT, 0.22f}, {KXF_BROW_OUT, 0.18f}, {KXF_PART, 0.15f}, _}, 0.10f, 0.02f, 0, 0.12f, 1.1f, 0.9f},
  [KXF_LAUGHING] = {{{KXF_LAUGH, 0.85f}, {KXF_SMILE, 0.45f}, {KXF_SQUINT, 0.70f}, {KXF_NOSE, 0.20f}, {KXF_BROW_UP, 0.18f}, _}, 0.05f, 0.18f, 0.42f, 0.45f, 1.6f, 0.4f},
  [KXF_ANGRY]    = {{{KXF_BROW_DOWN, 1.0f}, {KXF_SQUINT, 0.30f}, {KXF_PRESS, 0.42f}, {KXF_FLARE, 0.9f}, {KXF_FROWN, 0.28f}, {KXF_NOSE, 0.35f}, _}, 0.06f, 0, 0, 0.55f, 1.8f, 0.25f},
  [KXF_SAD]      = {{{KXF_BROW_IN, 0.95f}, {KXF_FROWN, 0.62f}, {KXF_SQUINT, 0.10f}, _}, 0.08f, 0.16f, 0, -0.10f, 0.9f, 0.8f},
  [KXF_FEAR]     = {{{KXF_WIDE, 1.5f}, {KXF_BROW_IN, 0.85f}, {KXF_BROW_UP, 0.45f}, {KXF_STRETCH, 0.45f}, {KXF_PART, 0.55f}, {KXF_NECK, 0.35f}, {KXF_FLARE, 0.6f}, _}, 0.05f, -0.05f, 0.16f, -0.60f, 0.7f, 1.8f},
  [KXF_PAIN]     = {{{KXF_BROW_DOWN, 0.80f}, {KXF_BROW_IN, 0.35f}, {KXF_SQUINT, 0.95f}, {KXF_GRIMACE, 0.55f}, {KXF_SNARL, 0.30f}, {KXF_NOSE, 0.75f}, {KXF_NECK, 0.45f}, {KXF_STRETCH, 0.30f}, _}, 0.18f, 0.20f, 0.12f, 0.20f, 0.8f, 0.6f},
  [KXF_SURPRISE] = {{{KXF_WIDE, 1.3f}, {KXF_BROW_UP, 1.0f}, {KXF_BROW_OUT, 0.35f}, {KXF_ROUND, 0.28f}, _}, 0, -0.04f, 0.34f, 0, 1.6f, 0.3f},
  [KXF_DISGUST]  = {{{KXF_SNARL, 0.62f}, {KXF_NOSE, 1.0f}, {KXF_BROW_DOWN, 0.50f}, {KXF_SQUINT, 0.35f}, {KXF_FROWN, 0.35f}, _}, 0.35f, 0.04f, 0, 0, 1, 0.7f},
  [KXF_DOUBT]    = {{{KXF_BROW_UP, 0.75f}, {KXF_SQUINT, 0.38f}, {KXF_PRESS, 0.30f}, {KXF_FROWN, 0.18f}, _}, 0.85f, 0.06f, 0, 0, 1.3f, 0.5f},
  [KXF_SMUG]     = {{{KXF_SMILE, 0.62f}, {KXF_BROW_OUT, 0.40f}, {KXF_SQUINT, 0.18f}, _}, 0.65f, 0.12f, 0, 0.05f, 1.3f, 0.7f},
  [KXF_TIRED]    = {{{KXF_BROW_IN, 0.30f}, {KXF_FROWN, 0.22f}, {KXF_PART, 0.15f}, _}, 0.05f, 0.30f, 0.04f, -0.12f, 0.6f, 0.6f},
  [KXF_EFFORT]   = {{{KXF_BROW_DOWN, 0.55f}, {KXF_SQUINT, 0.40f}, {KXF_GRIMACE, 0.38f}, {KXF_FLARE, 1.0f}, {KXF_NECK, 0.30f}, {KXF_STRETCH, 0.25f}, _}, 0.05f, 0, 0.10f, 0.50f, 1.2f, 0.4f},
  [KXF_DRUNK]    = {{{KXF_WINK, 0.24f}, {KXF_SMILE, 0.32f}, {KXF_BROW_UP, 0.30f}, {KXF_PART, 0.35f}, _}, 0.60f, 0.26f, 0.10f, 0.75f, 0.5f, 1.6f},
  [KXF_ASLEEP]   = {{{KXF_PART, 0.25f}, _}, 0, 1.0f, 0.07f, 0, 0, 0},
  [KXF_DEAD]     = {{{KXF_PART, 0.50f}, _}, 0.2f, 0.45f, 0.16f, -0.9f, 0, 0},
};
#undef _

/* wizemy: usta przy danej głosce {żuchwa, rozchylenie, dzióbek, okrągłe, na boki, zwarcie, górna warga} */
typedef struct { float jaw, part, pucker, round, stretch, press, snarl; } Vis;
enum { V_REST, V_A, V_E, V_I, V_O, V_U, V_M, V_F, V_L, V_S, V_K, V_N };
static const Vis VI[V_N] = {
  {0, 0, 0, 0, 0, 0, 0}, {0.62f, 0.35f, 0, 0, 0.10f, 0, 0.05f}, {0.36f, 0.35f, 0, 0, 0.45f, 0, 0.05f}, {0.14f, 0.40f, 0, 0, 0.65f, 0, 0.05f},
  {0.40f, 0.10f, 0.10f, 0.55f, 0, 0, 0}, {0.14f, 0, 0.75f, 0.15f, 0, 0, 0}, {0, 0, 0, 0, 0, 0.62f, 0}, {0.05f, 0.25f, 0, 0, 0.10f, 0.12f, 0.22f},
  {0.22f, 0.40f, 0, 0, 0.12f, 0, 0}, {0.07f, 0.50f, 0.05f, 0, 0.30f, 0, 0.05f}, {0.27f, 0.35f, 0, 0.05f, 0.10f, 0, 0}};
static int vis_of(const unsigned char *s) { /* litera UTF-8 (polskie i angielskie) → układ ust */
  unsigned c = s[0]; if (c >= 'A' && c <= 'Z') c += 32;
  if (c == 0xC4) return s[1] == 0x84 || s[1] == 0x85 ? V_O : s[1] == 0x98 || s[1] == 0x99 ? V_E : V_S; /* ą ę ć */
  if (c == 0xC5) return s[1] == 0x81 || s[1] == 0x82 ? V_U : s[1] == 0x83 || s[1] == 0x84 ? V_L : V_S; /* ł ń ś ź ż */
  if (c == 0xC3) return s[1] == 0x93 || s[1] == 0xB3 ? V_U : V_E;                                     /* ó */
  switch (c) { case 'a': return V_A; case 'e': return V_E; case 'i': case 'y': case 'j': return V_I; case 'o': return V_O; case 'u': case 'q': return V_U; case 'm': case 'b': case 'p': return V_M;
    case 'f': case 'v': case 'w': return V_F; case 'l': case 'n': case 't': case 'd': case 'r': return V_L; case 's': case 'z': case 'c': case 'x': return V_S; case 'k': case 'g': case 'h': return V_K; }
  return c >= '0' && c <= '9' ? V_E : V_REST;
}
static float rnd(KxFace *f) { f->rng = f->rng * 1664525u + 1013904223u; unsigned x = f->rng; x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; return (float)(x & 0xFFFFFF) / 16777216.0f; }
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float ease(float cur, float to, float rate, float dt) { return cur + (to - cur) * (1 - expf(-rate * dt)); }

void kxf_flinch(KxFace *f, int mood, float k) { if (mood > 0 && mood < KXF_MOODS && k > f->kick) { f->kick = cl(k, 0, 1); f->kickMood = (short)mood; } }

static void add_mood(int m, float k, float *w, float *asym, float *lid, float *jaw, float *flush) {
  const Mood *q = &M[m]; for (int i = 0; i < 9 && q->w[i].ch >= 0 && (q->w[i].w != 0); i++) w[(int)q->w[i].ch] += q->w[i].w * k;
  *asym += q->asym * k; *lid += q->lid * k; *jaw += q->jaw * k; *flush += q->flush * k;
}

void kxf_step(KxFace *f, const KxFaceIn *in, KxFaceOut *o) {
  float dt = cl(in->dt, 0, 0.25f), t = in->now, first = 0;
  int m = in->mood > 0 && in->mood < KXF_MOODS ? in->mood : 0; float k = in->amount > 0 ? cl(in->amount, 0, 1.3f) : 1;
  if (!f->live) { f->live = 1; f->rng = in->seed * 2654435761u + 12345u; f->tBlink = rnd(f) * 4; f->tGaze = rnd(f) * 2; first = 1; }
  /* nastrój docelowy; przy słabszym nastroju zostaje reszta spokojnej twarzy */
  float w[KXF_CH] = {0}, asym = 0, lid = 0, jaw = 0, flush = 0, side = (in->seed >> 7 & 1) ? 1.0f : -1.0f;
  add_mood(m, k, w, &asym, &lid, &jaw, &flush); if (k < 1) add_mood(0, 1 - k, w, &asym, &lid, &jaw, &flush);
  if (m == KXF_LAUGHING) { float h = sinf(t * 27.0f + (float)(in->seed & 63)), e = 0.55f + 0.45f * sinf(t * 1.9f + (float)(in->seed & 31)); jaw *= 0.55f + 0.45f * h * e + 0.2f * e; w[KXF_LAUGH] *= 0.80f + 0.20f * e; } /* salwami */
  if (m == KXF_FEAR) { w[KXF_STRETCH] += 0.10f * sinf(t * 21.0f) * k; jaw += 0.05f * k * sinf(t * 24.0f); }                  /* drżąca szczęka */
  if (m == KXF_EFFORT || m == KXF_TIRED) jaw += 0.06f * k * (0.5f + 0.5f * sinf(t * (m == KXF_EFFORT ? 7.5f : 3.2f)));       /* oddech ustami */
  if (m == KXF_DRUNK) { lid += 0.10f * sinf(t * 0.7f); asym += 0.3f * sinf(t * 0.43f); }
  if (m < KXF_ASLEEP) { /* twarz nigdy nie stoi: drobne ruchy brwi i kącików */
    float s = (float)(in->seed & 255); w[KXF_BROW_UP] += 0.05f + 0.07f * sinf(t * 0.61f + s); w[KXF_SMILE] += 0.05f * sinf(t * 0.37f + s * 1.7f); w[KXF_PRESS] += 0.09f * fmaxf(0, sinf(t * 0.29f + s * 0.6f) - 0.5f); }
  if (f->kick > 0) { float q = f->kick, a2 = 0; for (int i = 0; i < KXF_CH; i++) w[i] *= 1 - 0.7f * q; add_mood(f->kickMood, q, w, &a2, &lid, &jaw, &flush); f->kick = fmaxf(0, f->kick - dt * 1.7f); }

  /* mowa: układ ust bierze się z liter, które właśnie padają, i wyprzedza je o ułamek głoski */
  float rate = 9; Vis v = VI[0];
  if (in->talk > 0.02f && m < KXF_ASLEEP) {
    int a = 0, b = 0; float fr = 0;
    if (in->say) {
      const unsigned char *s = (const unsigned char *)in->say; float at = in->at + 0.6f; int i = 0; for (; *s && i < (int)at; i++) { s++; while ((*s & 0xC0) == 0x80) s++; }
      if (*s) { const unsigned char *n = s + 1; while ((*n & 0xC0) == 0x80) n++; a = vis_of(s); b = *n ? vis_of(n) : 0; fr = cl(at - (float)i, 0, 1); if (*s == '!' || *s == '?') f->stress = 1; }
    } else { float u = t * 8.3f + (float)(in->seed & 127); unsigned h = (unsigned)(int)u * 2654435761u ^ in->seed, g = ((unsigned)(int)u + 1u) * 2654435761u ^ in->seed; static const unsigned char P[16] = {V_A, V_L, V_E, V_S, V_O, V_M, V_I, V_K, V_A, V_REST, V_E, V_F, V_U, V_L, V_I, V_M};
      a = P[h >> 28]; b = P[g >> 28]; fr = u - floorf(u); if (sinf(t * 1.3f + (float)(in->seed & 63)) < -0.72f) a = b = V_REST; } /* przerwa na oddech */
    fr = fr * fr * (3 - 2 * fr); const float *p = &VI[a].jaw, *q = &VI[b].jaw; float *d = &v.jaw, am = 0.45f + 0.55f * cl(in->talk, 0, 1); for (int i = 0; i < 7; i++) d[i] = (p[i] * (1 - fr) + q[i] * fr) * am;
    if (m == KXF_ANGRY || m == KXF_FEAR) v.jaw *= 1.35f;
    float open = cl(v.jaw + v.part + v.round, 0, 1); w[KXF_PRESS] *= 1 - 0.9f * open; w[KXF_FROWN] *= 1 - 0.45f * open; w[KXF_LAUGH] *= 0.75f; w[KXF_SMILE] *= 0.85f; w[KXF_ROUND] *= 0.4f;
    if (rnd(f) < dt * 1.1f) f->stress = 0.6f + 0.4f * rnd(f); /* akcent na słowie: brwi idą w górę */
    w[m == KXF_ANGRY ? KXF_NOSE : KXF_BROW_UP] += 0.42f * f->stress * (m == KXF_ANGRY ? 0.6f : 1); rate = 16;
  }
  f->stress = fmaxf(0, f->stress - dt * 2.4f);

  /* mruganie: krótkie, czasem podwójne */
  float per = M[m].blink, bl = 0;
  if (per > 0) {
    if (f->blink > 0) { f->blink -= dt / (m == KXF_TIRED || m == KXF_DRUNK ? 0.42f : 0.21f); if (f->blink <= 0) { f->blink = 0; f->tBlink = rnd(f) < 0.14f ? 0.10f : per * (1.4f + 4.4f * rnd(f)); } }
    else if ((f->tBlink -= dt) <= 0) f->blink = 1;
    float p = 1 - f->blink; bl = f->blink > 0 ? (p < 0.34f ? p / 0.34f : 1 - (p - 0.34f) / 0.66f) : 0; bl = bl * bl * (3 - 2 * bl);
  }

  /* wzrok: skacze, a nie płynie; patrząc na kogoś, przenosi się z oka na oko i na usta */
  if (per > 0 && (f->tGaze -= dt) <= 0) {
    float r = M[m].roam; float a = rnd(f) * 2 - 1, b = rnd(f) * 2 - 1;
    if (in->look) { f->ty = a * 0.045f * r; f->tp = b * 0.030f * r - 0.012f; f->tGaze = 0.35f + 1.5f * rnd(f); if (rnd(f) < 0.10f * r) { f->ty = (a > 0 ? 0.30f : -0.30f); f->tp = -0.10f + 0.12f * b; f->tGaze = 0.25f + 0.35f * rnd(f); } } /* ucieczka wzrokiem */
    else { f->ty = a * 0.24f * r; f->tp = (b * 0.09f - 0.02f) * r; f->tGaze = 0.5f + 2.6f * rnd(f) / fmaxf(0.4f, r); }
    if (fabsf(f->ty - f->gy) > 0.22f && f->blink <= 0 && rnd(f) < 0.5f) f->blink = 1; /* przy dużym skoku mruga */
  }
  float wy = f->ty + (in->look ? cl(in->yaw, -0.62f, 0.62f) : 0), wp = f->tp + (in->look ? cl(in->pitch, -0.42f, 0.34f) : 0);
  if (m >= KXF_ASLEEP) { wy = side * 0.10f; wp = m == KXF_DEAD ? 0.16f : 0; }
  f->gy = ease(f->gy, cl(wy, -0.62f, 0.62f), 38, dt); f->gp = ease(f->gp, cl(wp, -0.42f, 0.34f), 38, dt);

  if (first) { memcpy(f->w, w, sizeof w); f->asym = asym * side; f->lid = lid; f->jaw = jaw; f->flush = flush; f->gy = wy; f->gp = wp; }
  float sp[KXF_CH] = {0}; sp[KXF_PART] = v.part; sp[KXF_PUCKER] = v.pucker; sp[KXF_ROUND] = v.round; sp[KXF_STRETCH] = v.stretch; sp[KXF_PRESS] = v.press; sp[KXF_SNARL] = v.snarl;
  for (int i = 0; i < KXF_CH; i++) f->w[i] = ease(f->w[i], w[i], i >= KXF_BROW_DOWN && i <= KXF_BROW_UP ? 7 : i == KXF_WIDE ? 14 : rate, dt);
  f->asym = ease(f->asym, asym * side, 5, dt); f->lid = ease(f->lid, lid, 10, dt); f->jaw = ease(f->jaw, jaw + v.jaw, 24, dt); f->flush = ease(f->flush, flush, 0.8f, dt);

  o->n = 0; float as = cl(f->asym, -1, 1), kl = 1 - fmaxf(0, -as), kr = 1 - fmaxf(0, as);
  for (int i = 0; i < KXF_CH; i++) {
    float q = f->w[i] + sp[i]; if (i == KXF_BROW_DOWN || i == KXF_BROW_IN) { if (fabsf(q) < 0.01f) continue; o->w[o->n].l = o->w[o->n].r = q; } else { if (fabsf(q) < 0.01f) continue; int lo = i >= KXF_PRESS && i != KXF_SMILE && i != KXF_SNARL && i != KXF_FROWN; o->w[o->n].l = q * (lo ? 0.7f + 0.3f * kl : kl); o->w[o->n].r = q * (lo ? 0.7f + 0.3f * kr : kr); }
    o->w[o->n].ch = (float)i; o->w[o->n].pad = 0; o->n++;
  }
  float down = f->gp < 0 ? -f->gp * 0.85f : -f->gp * 0.35f; /* górna powieka idzie za okiem */
  for (int e = 0; e < 2; e++) { float x = f->lid + down; if (m == KXF_ASLEEP) x = 1; o->lid[e] = cl(x + (1 - x) * bl, -0.25f, 1); }
  o->jaw = cl(f->jaw, 0, 1.2f); o->yaw[0] = o->yaw[1] = f->gy; o->pitch = f->gp; o->flush = cl(f->flush, -1, 1);
  if (m == KXF_DRUNK) { o->yaw[0] += 0.05f; o->yaw[1] -= 0.05f; } /* zeza po kieliszku */
  o->wrinkle[0] = cl(f->w[KXF_BROW_UP] * 0.9f + f->w[KXF_BROW_IN] * 0.75f + f->w[KXF_BROW_OUT] * 0.5f - 0.12f, 0, 1.2f);
  o->wrinkle[1] = cl(f->w[KXF_BROW_DOWN] * 1.1f + f->w[KXF_BROW_IN] * 0.35f + f->w[KXF_NOSE] * 0.4f, 0, 1.2f);
  o->wrinkle[2] = cl(f->w[KXF_SQUINT] * 0.8f + f->w[KXF_LAUGH] * 0.5f + f->w[KXF_SMILE] * 0.25f, 0, 1.2f);
  o->wrinkle[3] = cl(f->w[KXF_SMILE] * 0.7f + f->w[KXF_LAUGH] * 0.8f + f->w[KXF_SNARL] * 0.8f + f->w[KXF_NOSE] * 0.4f + f->w[KXF_GRIMACE] * 0.6f - 0.08f, 0, 1.2f);
}

int kxf_mood(const char *s) {
  static const char *const N[KXF_MOODS][3] = {{"neutral", "spokoj", "-"}, {"happy", "radosc", "wesoly"}, {"laugh", "smiech", "smieje"}, {"angry", "zlosc", "zly"}, {"sad", "smutek", "smutny"}, {"fear", "strach", "boi"}, {"pain", "bol", "boli"},
    {"surprise", "zdziwienie", "szok"}, {"disgust", "wstret", "fuj"}, {"doubt", "watpi", "podejrzliwy"}, {"smug", "cwany", "drwi"}, {"tired", "zmeczony", "spiacy"}, {"effort", "wysilek", "bieg"}, {"drunk", "pijany", "pod_gazem"}, {"asleep", "spi", "sen"}, {"dead", "martwy", "trup"}};
  if (s) for (int i = 0; i < KXF_MOODS; i++) for (int k = 0; k < 3; k++) if (!strcmp(s, N[i][k])) return i;
  return -1;
}

static int has(const char *t, const char *w) { /* szuka słowa bez względu na wielkość liter ASCII */
  size_t n = strlen(w); for (; *t; t++) { size_t i = 0; while (i < n && t[i] && (t[i] >= 'A' && t[i] <= 'Z' ? t[i] + 32 : t[i]) == w[i]) i++; if (i == n) return 1; } return 0;
}
int kxf_mood_of_text(const char *t, float *k) {
  int bang = 0, ask = 0, dots = 0, len = 0; float a = 0; int m = 0; if (!t) { if (k) *k = 0; return 0; }
  for (const char *p = t; *p; p++, len++) { if (*p == '!') bang++; else if (*p == '?') ask++; else if (*p == '.' && p[1] == '.') dots++; else if ((unsigned char)*p == 0xE2 && (unsigned char)p[1] == 0x80 && (unsigned char)p[2] == 0xA6) dots++; }
  static const struct { const char *w; int m; float a; } K[] = {
    {"ha, ha", KXF_LAUGHING, 0.9f}, {"ha ha", KXF_LAUGHING, 0.9f}, {"haha", KXF_LAUGHING, 0.9f}, {"hehe", KXF_LAUGHING, 0.6f}, {"che, che", KXF_LAUGHING, 0.6f}, {"nie strzelaj", KXF_FEAR, 1}, {"nie zabijaj", KXF_FEAR, 1}, {"ratunku", KXF_FEAR, 1}, {"pomocy", KXF_FEAR, 1}, {"lito", KXF_FEAR, 0.9f},
    {"aaa", KXF_PAIN, 1}, {"boli", KXF_PAIN, 0.8f}, {"zabij", KXF_ANGRY, 0.9f}, {"dra\xC5\x84", KXF_ANGRY, 0.9f}, {"skurw", KXF_ANGRY, 1}, {"kanali", KXF_ANGRY, 0.9f}, {"idiot", KXF_ANGRY, 0.7f}, {"wyno\xC5\x9B", KXF_ANGRY, 0.9f}, {"zdraj", KXF_ANGRY, 0.9f},
    {"dzi\xC4\x99kuj", KXF_HAPPY, 0.7f}, {"\xC5\x9Bwietnie", KXF_HAPPY, 0.8f}, {"wspania", KXF_HAPPY, 0.8f}, {"witaj", KXF_HAPPY, 0.6f}, {"dzie\xC5\x84 dobry", KXF_HAPPY, 0.5f}, {"kocha", KXF_HAPPY, 0.7f}, {"na zdrowie", KXF_HAPPY, 0.8f}, {"gratul", KXF_HAPPY, 0.9f},
    {"przykro", KXF_SAD, 0.8f}, {"nie \xC5\xBCyje", KXF_SAD, 0.9f}, {"umar", KXF_SAD, 0.8f}, {"pogrzeb", KXF_SAD, 0.8f}, {"zgin\xC4\x85\xC5\x82", KXF_SAD, 0.8f}, {"wybacz", KXF_SAD, 0.6f}, {"przepraszam", KXF_SAD, 0.5f}, {"zm\xC4\x99""czon", KXF_TIRED, 0.7f},
    {"fuj", KXF_DISGUST, 0.9f}, {"\xC5\x9Bmierdzi", KXF_DISGUST, 0.8f}, {"niemo\xC5\xBCliw", KXF_SURPRISE, 0.9f}, {"naprawd\xC4\x99?", KXF_SURPRISE, 0.7f}, {"m\xC3\xB3j bo\xC5\xBC", KXF_SURPRISE, 0.9f}, {"matko bosk", KXF_SURPRISE, 0.9f}};
  for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) if (K[i].a > a && has(t, K[i].w)) { m = K[i].m; a = K[i].a; }
  if (!m) { if (ask && bang) { m = KXF_SURPRISE; a = 0.8f; } else if (bang > 1) { m = KXF_ANGRY; a = 0.8f; } else if (bang) { m = len < 24 ? KXF_ANGRY : KXF_NEUTRAL; a = 0.45f; } else if (ask) { m = KXF_DOUBT; a = 0.45f; } else if (dots) { m = KXF_SAD; a = 0.35f; } }
  else if (bang) a = cl(a + 0.15f, 0, 1);
  if (k) *k = a;
  return m;
}
