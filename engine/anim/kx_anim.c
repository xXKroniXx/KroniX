#include "kx_anim.h"
#include "kx_img.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- kwaterniony */
void kxq_euler(float rx, float ry, float rz, float *q) {
  float cx = cosf(rx * 0.5f), sx = sinf(rx * 0.5f), cy = cosf(ry * 0.5f), sy = sinf(ry * 0.5f), cz = cosf(rz * 0.5f), sz = sinf(rz * 0.5f);
  q[0] = cy * sx * cz + sy * cx * sz;
  q[1] = sy * cx * cz - cy * sx * sz;
  q[2] = cy * cx * sz - sy * sx * cz;
  q[3] = cy * cx * cz + sy * sx * sz;
}
void kxq_mul(const float *a, const float *b, float *o) {
  float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
  float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
  o[0] = x; o[1] = y; o[2] = z; o[3] = w;
}
void kxq_nlerp(const float *a, const float *b, float t, float *o) {
  float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3], u = 1 - t, v = d < 0 ? -t : t;
  float x = a[0] * u + b[0] * v, y = a[1] * u + b[1] * v, z = a[2] * u + b[2] * v, w = a[3] * u + b[3] * v, n = x * x + y * y + z * z + w * w;
  if (n < 1e-12f) { memcpy(o, t < 0.5f ? a : b, 16); return; }
  n = 1.0f / sqrtf(n);
  o[0] = x * n; o[1] = y * n; o[2] = z * n; o[3] = w * n;
}
V3 kxq_rot(const float *q, V3 v) {
  V3 u = v3(q[0], q[1], q[2]), t = v3mul(v3cross(u, v), 2);
  return v3add(v3add(v, v3mul(t, q[3])), v3cross(u, t));
}
void kxq_level_head(float (*q)[4], const int *chain, int n, int head, float keep, float bias) {
  float w[4] = {0, 0, 0, 1};
  for (int i = 0; i < n; i++) kxq_mul(w, q[chain[i]], w);
  kxq_mul(w, q[head], w);
  V3 f = kxq_rot(w, v3(0, 0, 1)), r = kxq_rot(w, v3(1, 0, 0));
  float h = sqrtf(f.x * f.x + f.z * f.z), pt = asinf(fmaxf(-1, fminf(1, f.y))), rl = asinf(fmaxf(-1, fminf(1, r.y)));
  if (h < 0.2f) return; /* leży albo patrzy w pion: nic do poziomowania */
  float ep = (pt + bias) * (1 - keep), er = -rl * (1 - keep) * 0.8f, c[4], cp[4], cr[4];
  V3 ax = v3(f.z / h, 0, -f.x / h); /* oś pozioma w poprzek spojrzenia: dodatni obrót pochyla głowę w dół */
  float a = ep * 0.25f, b = er * 0.25f;
  cp[0] = ax.x * sinf(a); cp[1] = 0; cp[2] = ax.z * sinf(a); cp[3] = cosf(a);
  cr[0] = f.x / h * sinf(b); cr[1] = 0; cr[2] = f.z / h * sinf(b); cr[3] = cosf(b);
  kxq_mul(cp, cr, c);
  float pq[4] = {0, 0, 0, 1};
  for (int i = 0; i <= n; i++) {
    int j = i < n ? chain[i] : head;
    if (i >= n - 1) { /* q' = P^-1 * C * P * q */
      float ip[4] = {-pq[0], -pq[1], -pq[2], pq[3]}, t[4];
      kxq_mul(c, pq, t); kxq_mul(ip, t, t); kxq_mul(t, q[j], q[j]);
    }
    kxq_mul(pq, q[j], pq);
  }
}
M4 kxq_mat(const float *q, V3 p) {
  float x = q[0], y = q[1], z = q[2], w = q[3];
  M4 r;
  r.m[0] = 1 - 2 * (y * y + z * z); r.m[4] = 2 * (x * y - z * w);     r.m[8] = 2 * (x * z + y * w);
  r.m[1] = 2 * (x * y + z * w);     r.m[5] = 1 - 2 * (x * x + z * z); r.m[9] = 2 * (y * z - x * w);
  r.m[2] = 2 * (x * z - y * w);     r.m[6] = 2 * (y * z + x * w);     r.m[10] = 1 - 2 * (x * x + y * y);
  r.m[3] = r.m[7] = r.m[11] = 0; r.m[15] = 1;
  r.m[12] = p.x - (r.m[0] * p.x + r.m[4] * p.y + r.m[8] * p.z);
  r.m[13] = p.y - (r.m[1] * p.x + r.m[5] * p.y + r.m[9] * p.z);
  r.m[14] = p.z - (r.m[2] * p.x + r.m[6] * p.y + r.m[10] * p.z);
  return r;
}

/* ---------------------------------------------------------------- biblioteka */
static uint32_t u32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static float f32(const unsigned char *p) { uint32_t u = u32(p); float f; memcpy(&f, &u, 4); return f; }
int kxa_load(KxClipLib *l, const unsigned char *d, int len) {
  memset(l, 0, sizeof *l);
  if (!d || len < 24) return 0;
  int want = (int)u32(d), raw = 0;
  unsigned char *b = kx_inflate(d + 4, len - 4, want + 64, &raw);
  if (!b || raw != want || memcmp(b, "KXA1", 4)) { kx_jpg_free(b); return 0; }
  const unsigned char *p = b + 4, *end = b + raw;
  l->nclip = (int)u32(p); l->nbone = (int)u32(p + 4); l->ref = f32(p + 8); p += 12;
  if (l->nclip < 1 || l->nclip > 4096 || l->nbone < 1 || l->nbone > KXA_MAXB) { kx_jpg_free(b); memset(l, 0, sizeof *l); return 0; }
  for (int i = 0; i < l->nbone; i++) l->bone[i] = p[i] % KXA_MAXB;
  p += l->nbone;
  /* odbicie zapisane numerami kości gry -> numer kolumny */
  for (int i = 0; i < l->nbone; i++) { l->mirror[i] = (uint8_t)i; for (int k = 0; k < l->nbone; k++) if (l->bone[k] == p[i]) l->mirror[i] = (uint8_t)k; }
  p += l->nbone;
  l->clip = (KxClip *)calloc((size_t)l->nclip, sizeof(KxClip));
  size_t tot = 0;
  int col = l->nbone * 3 + 3;
  for (int i = 0; i < l->nclip; i++, p += 40) {
    KxClip *c = &l->clip[i];
    memcpy(c->name, p, 23);
    c->frames = (int)u32(p + 24); c->fps = f32(p + 28); c->flags = (int)(u32(p + 32) & 255); c->cycles = (int)(u32(p + 32) >> 8 & 255); c->stride = f32(p + 36);
    c->dur = c->frames / c->fps;
    tot += (size_t)c->frames * (size_t)col;
  }
  if ((size_t)(end - p) != tot * 2) { free(l->clip); kx_jpg_free(b); memset(l, 0, sizeof *l); return 0; }
  int16_t *m = l->mem = (int16_t *)malloc(tot * sizeof(int16_t));
  for (int i = 0; i < l->nclip; i++) {
    KxClip *c = &l->clip[i];
    size_t n = (size_t)c->frames * (size_t)col, k = 0;
    c->data = m;
    for (int q = 0; q < col; q++) {
      int v = 0;
      for (int f = 0; f < c->frames; f++, k++) { v += (int16_t)(p[k] | p[n + k] << 8); m[(size_t)f * (size_t)col + (size_t)q] = (int16_t)v; }
    }
    m += n; p += n * 2;
  }
  kx_jpg_free(b);
  return 1;
}
int kxa_find(const KxClipLib *l, const char *name) {
  for (int i = 0; i < l->nclip; i++) if (!strcmp(l->clip[i].name, name)) return i;
  return -1;
}
void kxa_identity(KxPose *p) { memset(p, 0, sizeof *p); for (int i = 0; i < KXA_MAXB; i++) p->q[i][3] = 1; }

void kxa_sample(const KxClipLib *l, int ci, float t, int mir, KxPose *o) {
  if (ci < 0 || ci >= l->nclip) return;
  const KxClip *c = &l->clip[ci];
  int n = c->frames, col = l->nbone * 3 + 3;
  float x = c->flags & KXA_STRIDE ? t / c->cycles * n : t * c->fps;
  int i, j;
  if (c->flags & KXA_LOOP) { x = fmodf(x, (float)n); if (x < 0) x += n; i = (int)x; if (i >= n) i = 0; j = i + 1 < n ? i + 1 : 0; }
  else { if (x < 0) x = 0; if (x > n - 1) x = (float)(n - 1); i = (int)x; j = i + 1 < n ? i + 1 : i; }
  float f = x - (int)x;
  const int16_t *a = c->data + (size_t)i * (size_t)col, *b = c->data + (size_t)j * (size_t)col;
  const float K = 1.0f / 32000;
  float sy = mir ? -1.0f : 1.0f;
  for (int k = 0; k < l->nbone; k++, a += 3, b += 3) {
    float ax = a[0] * K, ay = a[1] * K, az = a[2] * K, aw = 1 - ax * ax - ay * ay - az * az;
    float bx = b[0] * K, by = b[1] * K, bz = b[2] * K, bw = 1 - bx * bx - by * by - bz * bz;
    float p[4] = {ax, ay * sy, az * sy, aw > 0 ? sqrtf(aw) : 0}, q[4] = {bx, by * sy, bz * sy, bw > 0 ? sqrtf(bw) : 0};
    kxq_nlerp(p, q, f, o->q[l->bone[mir ? l->mirror[k] : k]]);
  }
  for (int k = 0; k < 3; k++) o->root[k] = (a[k] + (b[k] - a[k]) * f) / 16000.0f;
  o->root[0] *= sy;
}
void kxa_blend(KxPose *a, const KxPose *b, float w, uint32_t mask, int root) {
  if (w <= 0) return;
  for (int i = 0; i < KXA_MAXB; i++) if (mask >> i & 1) { if (w >= 1) memcpy(a->q[i], b->q[i], 16); else kxq_nlerp(a->q[i], b->q[i], w, a->q[i]); }
  if (root) for (int k = 0; k < 3; k++) a->root[k] += (b->root[k] - a->root[k]) * (w > 1 ? 1 : w);
}

/* ---------------------------------------------------------------- stan postaci */
static void put16(int16_t (*d)[4], const KxPose *p) { for (int i = 0; i < KXA_MAXB; i++) for (int k = 0; k < 4; k++) { float v = p->q[i][k] * 32000; d[i][k] = (int16_t)(v + (v < 0 ? -0.5f : 0.5f)); } }
static void get16(int16_t (*d)[4], KxPose *p) { for (int i = 0; i < KXA_MAXB; i++) for (int k = 0; k < 4; k++) p->q[i][k] = d[i][k] * (1.0f / 32000); }

float kxa_begin(KxAnimator *a, float now, float x, float z, float yaw) {
  float dt = now - a->now;
  a->yaw = yaw;
  if (!a->valid) { a->now = now; a->x = x; a->z = z; a->spd = a->dist = a->vx = a->vz = 0; a->fy = yaw; return 0; }
  if (dt <= 0) { if (dt < 0) a->now = now; a->dist = 0; return 0; }
  if (dt > 0.25f) { a->x = x; a->z = z; if (dt > 30) dt = 30; } /* długo poza kadrem: czas biegnie, ale faza kroku nie skacze */
  float dx = x - a->x, dz = z - a->z, d = sqrtf(dx * dx + dz * dz), k = dt * 9;
  if (d > 1.5f) dx = dz = 0; /* przeniesienie w inne miejsce */
  { float q = 1 - expf(-dt * 16); a->vx += (dx / dt - a->vx) * q; a->vz += (dz / dt - a->vz) * q; dx = a->vx * dt; dz = a->vz * dt; d = sqrtf(dx * dx + dz * dz); }
  { /* kierunek ruchu względem przodu postaci; histereza, żeby krok wstecz nie migotał */
    float fw = dx * sinf(yaw) + dz * cosf(yaw), sd = dx * cosf(yaw) - dz * sinf(yaw);
    if (d > 0.0004f) {
      a->back = a->back ? fw < 0.05f * d : fw < -0.35f * d;
      float want = a->back ? atan2f(-sd, -fw) : atan2f(sd, fw), kd = dt * 8;
      a->dir += (want - a->dir) * (kd > 1 ? 1 : kd);
    }
    a->dist = a->back ? -d : d;
  }
  a->spd += (d / dt - a->spd) * (k > 1 ? 1 : k);
  a->now = now; a->x = x; a->z = z;
  if (a->fade > 0) a->fade -= dt;
  return dt;
}
int kxa_play(KxAnimator *a, int key, float fade) {
  a->fresh = 0;
  if (a->key == key + 1) return 0;
  int had = a->key;
  a->key = key + 1; a->t = 0; a->fresh = 1;
  if (had && a->valid && fade > 0) { memcpy(a->snap, a->last, sizeof a->snap); memcpy(a->sroot, a->lroot, sizeof a->sroot); a->syaw = a->lyaw; a->fmask = 0xffffffffu; a->fade = a->fadeDur = fade; }
  else a->fade = 0;
  return 1;
}
int kxa_cached(const KxAnimator *a, KxPose *p) {
  if (!a->valid) return 0;
  get16((int16_t (*)[4])a->last, p); memcpy(p->root, a->lroot, sizeof p->root);
  return 1;
}
static float awrap(float v) { while (v > 3.14159265f) v -= 6.2831853f; while (v < -3.14159265f) v += 6.2831853f; return v; }
static float hyaw(const float *q) { return atan2f(2 * (q[3] * q[1] + q[0] * q[2]), 1 - 2 * (q[0] * q[0] + q[1] * q[1])); } /* skręt wokół pionu */
static float hup(const float *q) { return 1 - 2 * (q[0] * q[0] + q[2] * q[2]); }
void kxa_end(KxAnimator *a, KxPose *p, int hip) {
  if (a->fade > 0) {
    float w = a->fade / a->fadeDur; w = w * w * (3 - 2 * w); /* udział starej pozy */
    KxPose s; get16(a->snap, &s); memcpy(s.root, a->sroot, sizeof s.root);
    if (hip >= 0 && a->fmask >> hip & 1) {
      /* skręt miednicy miesza się osobno i pamięta stronę: przy dużym obrocie ciało nie przeskakuje na krótszą drogę w połowie przejścia */
      float dy = a->syaw - a->yaw, c = cosf(dy), n = sinf(dy), rx = s.root[0], rz = s.root[2], rel = 0;
      if (a->fresh) a->flie = hup(s.q[hip]) < 0.5f || hup(p->q[hip]) < 0.5f; /* leżący nie ma skrętu wokół pionu: zwykłe mieszanie */
      if (a->flie) dy = awrap(dy);
      else { rel = dy + hyaw(s.q[hip]) - hyaw(p->q[hip]); rel = a->fresh ? awrap(rel) : a->frel + awrap(rel - a->frel); a->frel = rel; }
      float y[4] = {0, sinf((dy - rel) * 0.5f), 0, cosf((dy - rel) * 0.5f)}, q[4], m[4], t[4] = {0, sinf(rel * w * 0.5f), 0, cosf(rel * w * 0.5f)};
      kxq_mul(y, s.q[hip], q); kxq_nlerp(p->q[hip], q, w, m); kxq_mul(t, m, q); memcpy(p->q[hip], q, 16); memcpy(s.q[hip], q, 16);
      s.root[0] = rx * c + rz * n; s.root[2] = -rx * n + rz * c;
    }
    kxa_blend(p, &s, w, a->fmask, a->fmask == 0xffffffffu);
  }
  put16(a->last, p); memcpy(a->lroot, p->root, sizeof a->lroot); a->lyaw = a->yaw;
  a->valid = 1;
}
float kxa_feet(KxAnimator *a, float yaw, int moving, float dt, float *lift, float *swing) {
  lift[0] = lift[1] = swing[0] = swing[1] = 0;
  float want = yaw + (moving ? a->dir * 0.85f : 0), df = awrap(want - a->fy), ad = fabsf(df);
  if (moving) { float k = dt * 9; a->fy = awrap(a->fy + df * (k > 1 ? 1 : k)); a->turning = 0; a->trate *= 0.8f; return awrap(a->fy - yaw); }
  if (!a->turning && ad > 0.55f) { a->turning = 1; a->tph = df > 0 ? 0 : 0.5f; a->trate = 0; } /* pierwszy krok nogą po stronie skrętu */
  if (!a->turning && ad > 0.10f) { if ((a->trate += dt) > 0.9f) { a->turning = 1; a->tph = df > 0 ? 0 : 0.5f; a->trate = 0; } } /* po chwili dostawia stopy */
  else if (!a->turning) a->trate = 0;
  if (a->turning) {
    float v = ad * 3.6f; v = v < 1.5f ? 1.5f : v > 4.6f ? 4.6f : v; /* 180 stopni w około 0,9 s */
    float st = v * dt; if (st > ad) st = ad;
    a->fy = awrap(a->fy + (df > 0 ? st : -st));
    a->tph += v * dt / 1.75f + dt * 0.35f; a->tph -= floorf(a->tph);
    float amp = ad / 0.5f; amp = amp > 1 ? 1 : amp;
    for (int k = 0; k < 2; k++) { /* pół cyklu w powietrzu, pół na ziemi: stopa podporowa zostaje w miejscu, gdy ciało się obraca */
      float f = a->tph + k * 0.5f; f -= floorf(f);
      float up = f < 0.5f ? sinf(f * 6.2831853f) : 0, sw = f < 0.5f ? -1 + 4 * f : 3 - 4 * f;
      lift[k] = up * amp; swing[k] = sw * 0.40f * amp * (df > 0 ? 1 : -1);
    }
    if (ad < 0.02f) { a->turning = 0; a->trate = 0; }
  }
  return awrap(a->fy - yaw);
}
void kxa_set(KxAnimator *a, const KxPose *p, float now, float x, float z, float yaw) {
  put16(a->last, p); memcpy(a->lroot, p->root, sizeof a->lroot); a->yaw = a->lyaw = yaw;
  a->valid = 1; a->key = -1; a->fade = 0; a->over = 0; a->ow = 0; a->now = now; a->x = x; a->z = z; a->spd = a->dist = 0;
}
void kxa_overlay(KxAnimator *a, const KxClipLib *l, int clip, uint32_t mask, float speed, int mirror) {
  if (clip < 0 || clip >= l->nclip || a->over == clip + 1) { if (a->over == clip + 1) a->oend = 0; return; }
  if (a->over && a->ow > 0 && a->valid && a->fade <= 0) { /* gest zastępuje gest: stary przenika w nowy */
    memcpy(a->snap, a->last, sizeof a->snap); memcpy(a->sroot, a->lroot, sizeof a->sroot); a->syaw = a->lyaw; a->fmask = a->omask | mask; a->fade = a->fadeDur = 0.25f;
  }
  a->over = clip + 1; a->ot = 0; a->omask = mask; a->ospd = speed; a->omir = mirror; a->oloop = l->clip[clip].flags & KXA_LOOP; a->oend = 0;
}
void kxa_overlay_stop(KxAnimator *a) { a->oend = 1; }
void kxa_overlay_apply(KxAnimator *a, const KxClipLib *l, float dt, KxPose *p) {
  if (!a->over) return;
  const KxClip *c = &l->clip[a->over - 1];
  a->ot += dt * a->ospd;
  float left = a->oloop ? 1e9f : (c->dur - a->ot) / (a->ospd > 0.01f ? a->ospd : 0.01f), in = 0.22f, out = 0.28f;
  if (a->oend || left < out) a->ow -= dt / out; else a->ow += dt / in;
  if (a->ow > 1) a->ow = 1;
  if (a->ow <= 0 && (a->oend || left < out)) { a->over = 0; a->ow = 0; return; }
  if (a->ow < 0) a->ow = 0;
  KxPose o = *p; kxa_sample(l, a->over - 1, a->ot, a->omir, &o);
  float w = a->ow * a->ow * (3 - 2 * a->ow);
  kxa_blend(p, &o, w, a->omask, 0);
}
