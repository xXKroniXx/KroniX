/* KroniX Engine — reżyser kamery (opis w kx_director.h).
 * Liczy w układzie metrycznym: poziome odległości podzielone przez K, dzięki czemu kadry wyglądają tak samo w każdym miejscu. */
#include "kx_director.h"
#include <math.h>
#include <string.h>

#define PI 3.14159265f
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrapf(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static V3 met(const KxDirector *d, V3 w) { return v3(w.x / d->K, w.y, w.z / d->K); }
static V3 wld(const KxDirector *d, V3 m) { return v3(m.x * d->K, m.y, m.z * d->K); }
static V3 polar(V3 c, float ang, float r, float h) { return v3(c.x + sinf(ang) * r, c.y + h, c.z + cosf(ang) * r); }
static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float vis(const KxDirector *d, V3 cam, V3 p) { return d->clear ? d->clear(d->ctx, wld(d, cam), wld(d, p)) : 1; }

void kxd_init(KxDirector *d, KxdClear clear, void *ctx) { memset(d, 0, sizeof *d); d->clear = clear; d->ctx = ctx; d->K = 1; }
void kxd_begin(KxDirector *d, float K) {
  KxdClear f = d->clear; void *c = d->ctx;
  memset(d, 0, sizeof *d);
  d->clear = f; d->ctx = c; d->K = K > 0 ? K : 1; d->subj = d->other = d->prevSubj = -1;
}
int kxd_active(const KxDirector *d) { return d->kind != KXD_NONE; }
void kxd_end(KxDirector *d) { d->kind = KXD_NONE; }

/* opis kadru: kąt od osi (dodatni ku stronie, po której stoi kamera), odległość, wysokość względem oczu, punkt patrzenia, ogniskowa */
typedef struct { float az, dist, h, ty, fov; int two; } Frame;
static Frame frame_of(int kind, float gap) {
  float half = gap * 0.5f + 0.50f;                             /* połowa szerokości planu na dwoje */
  switch (kind) {
    case KXD_WIDE: return (Frame){62, fmaxf(2.3f, half / tanf(0.5f * 1.17f) + 0.7f), 0.30f, -0.24f, 42, 1};
    case KXD_TWO: return (Frame){84, half / tanf(0.5f * 1.03f), -0.03f, -0.19f, 36, 1};
    case KXD_OTS: return (Frame){0, 0, 0.03f, -0.050f, 31, 0};
    case KXD_MED: return (Frame){27, 1.02f, -0.02f, -0.115f, 33, 0};
    case KXD_CLOSE: return (Frame){21, 0.72f, -0.005f, -0.040f, 30, 0};
    case KXD_PROFILE: return (Frame){74, 0.90f, 0.0f, -0.07f, 32, 0};
    case KXD_LOW: return (Frame){34, 1.45f, -0.46f, -0.13f, 37, 0};
    case KXD_HIGH: return (Frame){48, 2.3f, 1.05f, -0.24f, 38, 0};
    case KXD_BACK: return (Frame){154, 1.9f, 0.12f, -0.10f, 40, 0};
  }
  return (Frame){27, 1.0f, 0, -0.15f, 32, 0};
}

/* odległość punktu p od odcinka ab w rzucie; t = położenie na odcinku */
static float seg_dist(V3 a, V3 b, V3 p, float *t) {
  float dx = b.x - a.x, dz = b.z - a.z, l = dx * dx + dz * dz, k = l > 1e-6f ? ((p.x - a.x) * dx + (p.z - a.z) * dz) / l : 0;
  *t = k; k = clampf(k, 0, 1);
  return len2(a.x + dx * k - p.x, a.z + dz * k - p.z);
}

typedef struct { V3 c, t; float fov, score; } Cand;
/* jedno ustawienie kamery: sg = strona osi, da i dm = odchyłki od wzorcowego kadru */
static Cand eval(const KxDirector *d, int kind, const KxdActor *a, int n, int s, int o, float sg, float da, float dm) {
  V3 S = met(d, a[s].p), L = o >= 0 ? met(d, a[o].p) : v3(0, 0, 0);
  V3 es = v3(S.x, S.y + a[s].eye, S.z);
  float gap = o >= 0 ? len2(L.x - S.x, L.z - S.z) : 1.0f, ax = o >= 0 ? atan2f(L.x - S.x, L.z - S.z) : a[s].yaw;
  /* dodatni kąt ma prowadzić na stronę normalnej osi */
  float side = (cosf(ax) * d->nx - sinf(ax) * d->nz) >= 0 ? 1.0f : -1.0f;
  Frame f = frame_of(kind, fminf(gap, 3.2f));
  Cand r; r.fov = f.fov;
  float az = ax + side * sg * (f.az + da) * PI / 180;
  if (kind == KXD_OTS && o >= 0) { /* zza ramienia słuchacza */
    V3 el = v3(L.x, L.y + a[o].eye, L.z);
    float back = 0.46f * dm, off = (0.235f + 0.004f * fabsf(da)) * side * sg;
    float fx = sinf(ax), fz = cosf(ax), rx = cosf(ax), rz = -sinf(ax);
    r.c = v3(el.x + fx * back + rx * off, el.y + f.h, el.z + fz * back + rz * off);
    r.t = v3(es.x + rx * side * sg * 0.035f, es.y + f.ty, es.z + rz * side * sg * 0.035f);
    float D = len2(r.c.x - r.t.x, r.c.z - r.t.z);
    r.fov = clampf(2 * atanf(0.24f / fmaxf(D, 0.3f)) * 180 / PI, 14, 34);
  } else if (f.two) {
    float ya = es.y, yb = o >= 0 ? L.y + a[o].eye : es.y, df = fabsf(ya - yb), hy = df > 0.22f ? (ya + yb) * 0.5f : fminf(ya, yb); /* na stoku kadr obejmuje obie głowy */
    f.dist += df * 1.5f;
    V3 m = o >= 0 ? v3((S.x + L.x) * 0.5f, hy, (S.z + L.z) * 0.5f) : v3(S.x + sinf(ax) * 0.25f, hy, S.z + cosf(ax) * 0.25f);
    r.c = polar(m, az, f.dist * dm, f.h); r.t = v3(m.x, m.y + f.ty, m.z);
  } else {
    r.c = polar(es, az, f.dist * dm, f.h);
    r.t = v3(es.x, es.y + f.ty * (0.55f + 0.45f * dm), es.z);
    /* odrobina miejsca przed twarzą, w stronę rozmówcy */
    float fx = sinf(ax), fz = cosf(ax); r.t.x += fx * 0.03f * f.dist; r.t.z += fz * 0.03f * f.dist;
    if (kind == KXD_BACK) { r.t.x += fx * 1.2f; r.t.z += fz * 1.2f; }
  }
  float v = vis(d, r.c, es), q = 3.0f * v + 0.8f * vis(d, r.c, v3(es.x, es.y - 0.26f, es.z));
  if (v < 0.35f) { r.score = -10 + v; return r; }
  if (f.two && o >= 0) q += 2.2f * vis(d, r.c, v3(L.x, L.y + a[o].eye, L.z));
  else q += 2.2f;
  { /* boki kadru: ściana albo słup tuż przed obiektywem nie może zjeść połowy obrazu */
    float dx = r.t.x - r.c.x, dz = r.t.z - r.c.z, D = len2(dx, dz), hf = atanf(tanf(r.fov * PI / 360) * 1.78f);
    for (int g = -1; g <= 1; g += 2) for (int m = 1; m <= 2; m++) {
      float w = atan2f(dx, dz) + g * hf * 0.42f * m, u = D * (m == 1 ? 0.9f : 0.62f);
      if (vis(d, r.c, v3(r.c.x + sinf(w) * u, r.c.y + (r.t.y - r.c.y) * 0.7f, r.c.z + cosf(w) * u)) < 0.3f) q -= m == 1 ? 2.2f : 1.0f;
    }
  }
  q -= fabsf(da) * 0.012f + fabsf(dm - 1) * 1.3f + (sg < 0 ? 0.9f : 0);
  if ((kind == KXD_MED || kind == KXD_CLOSE) && fabsf(f.az + da) > 58) q -= 0.4f + (fabsf(f.az + da) - 58) * 0.11f; /* zbliżenie ma pokazywać twarz, nie potylicę */
  /* wzdłuż osi obiektywu nie może stać nikt obcy, a sama kamera nie wchodzi nikomu w głowę */
  for (int i = 0; i < n; i++) {
    if (i == s) continue;
    V3 p = met(d, a[i].p); float t, k = seg_dist(r.c, es, p, &t);
    if (len2(r.c.x - p.x, r.c.z - p.z) < 0.34f && fabsf(p.y + a[i].eye - r.c.y) < 0.5f) q -= i == o && kind == KXD_OTS ? 1.5f : 4;
    if (i == o && (kind == KXD_OTS || f.two)) { if (kind == KXD_OTS && t > 0 && t < 0.9f && k < 0.10f) q -= 2.5f; continue; }
    if (t > 0.02f && t < 0.94f && k < 0.24f && p.y + a[i].eye + 0.12f > r.c.y - 0.1f) q -= k < 0.15f ? 3.0f : 1.4f;
  }
  r.score = q;
  return r;
}

static int cut_try(KxDirector *d, int kind, const KxdActor *a, int n, int s, int o, float need) {
  static const float DA[] = {0, 12, -12, 24, -20, 40, 58}, DM[] = {1, 0.86f, 0.74f, 1.18f};
  Cand best = {{0, 0, 0}, {0, 0, 0}, 32, -99};
  for (int g = 0; g < 2; g++) {
    for (int i = 0; i < 7; i++) for (int k = 0; k < 4; k++) {
      Cand c = eval(d, kind, a, n, s, o, g ? -1.0f : 1.0f, DA[i], DM[k]);
      if (c.score > best.score) best = c;
    }
    if (best.score > need + 0.6f) break;                       /* po właściwej stronie osi jest dobrze */
  }
  if (best.score < need) return 0;
  d->prevKind = d->kind; d->prevSubj = d->subj;
  d->kind = kind; d->subj = s; d->other = o; d->t = d->held = d->blockT = 0; d->count++;
  d->ct = d->cam = best.c; d->tt = d->tgt = best.t; d->fov = d->ofov = best.fov;
  d->a0 = d->a = met(d, a[s].p); d->ax0 = o >= 0 ? atan2f(a[o].p.x - a[s].p.x, a[o].p.z - a[s].p.z) : 0; d->o0 = o >= 0 ? met(d, a[o].p) : d->a0; d->follow = kind == KXD_WIDE ? 0.35f : kind == KXD_TWO ? 0.6f : 0.85f;
  float dx = d->ct.x - d->tt.x, dy = d->ct.y - d->tt.y, dz = d->ct.z - d->tt.z; d->d0 = sqrtf(dx * dx + dy * dy + dz * dz);
  d->move = kind == KXD_WIDE || kind == KXD_HIGH || kind == KXD_LOW ? KXD_PUSH : KXD_PUSH; d->amp = kind == KXD_WIDE ? 1.2f : kind == KXD_CLOSE ? 0.75f : 1;
  return 1;
}
static void axis_set(KxDirector *d, const KxdActor *a, int n, int s, int o) { /* strona osi: ta, po której kamera ma więcej miejsca */
  if (d->axis) return;
  float ax = o >= 0 ? atan2f((a[o].p.x - a[s].p.x), (a[o].p.z - a[s].p.z)) : a[s].yaw;
  float best = -99; int bg = 1;
  for (int g = 0; g < 2; g++) {
    d->nx = cosf(ax) * (g ? -1 : 1); d->nz = -sinf(ax) * (g ? -1 : 1);
    float q = 0;
    static const int KD[4] = {KXD_TWO, KXD_WIDE, KXD_MED, KXD_OTS};
    for (int k = 0; k < 4; k++) if (k < 3 || o >= 0) q += clampf(eval(d, KD[k], a, n, s, o, 1, 0, 1).score, -2, 6);
    if (q > best + 0.4f) { best = q; bg = g ? -1 : 1; }
  }
  d->nx = cosf(ax) * bg; d->nz = -sinf(ax) * bg; d->axis = 1;
}
static void axis_keep(KxDirector *d, const KxdActor *a, int s, int o) { /* oś się obróciła (ktoś przeszedł): normalna idzie za nią */
  if (o < 0) return;
  float ax = atan2f(a[o].p.x - a[s].p.x, a[o].p.z - a[s].p.z), nx = cosf(ax), nz = -sinf(ax);
  if (nx * d->nx + nz * d->nz < 0) { nx = -nx; nz = -nz; }
  d->nx = nx; d->nz = nz;
}
int kxd_cut(KxDirector *d, int kind, const KxdActor *a, int n, int s, int o) {
  if (s < 0 || s >= n) return 0;
  if (o >= n || o == s) o = -1;
  if (!d->axis) axis_set(d, a, n, s, o); else axis_keep(d, a, s, o);
  if (o >= 0 && (kind == KXD_TWO || kind == KXD_WIDE) && len2(a[o].p.x - a[s].p.x, a[o].p.z - a[s].p.z) / d->K > 3.3f) kind = KXD_MED; /* za daleko na wspólny plan */
  if (o < 0 && (kind == KXD_OTS || kind == KXD_TWO)) kind = KXD_MED;
  static const int ALT[] = {KXD_MED, KXD_CLOSE, KXD_OTS, KXD_PROFILE, KXD_HIGH, KXD_WIDE};
  if (cut_try(d, kind, a, n, s, o, 4.6f)) return 1;
  for (int need = 0; need < 2; need++)
    for (int i = 0; i < 6; i++) {
      if (ALT[i] == kind && !need) continue;
      if (o < 0 && ALT[i] == KXD_OTS) continue;
      if (cut_try(d, ALT[i], a, n, s, o, need ? 2.2f : 4.4f)) return 1;
    }
  /* ciasno: oczami rozmówcy (albo tuż sprzed twarzy) */
  V3 S = met(d, a[s].p), es = v3(S.x, S.y + a[s].eye, S.z);
  V3 c = o >= 0 ? met(d, a[o].p) : polar(S, a[s].yaw, 0.7f, 0); c.y += o >= 0 ? a[o].eye : a[s].eye;
  d->prevKind = d->kind; d->prevSubj = d->subj; d->kind = KXD_EYES; d->subj = s; d->other = o; d->t = d->held = d->blockT = 0; d->count++;
  d->ct = d->cam = c; d->tt = d->tgt = v3(es.x, es.y - 0.08f, es.z); d->a0 = d->a = S; d->follow = 0; d->move = KXD_HOLD; d->amp = 0;
  d->d0 = len2(c.x - es.x, c.z - es.z); d->fov = d->ofov = clampf(2 * atanf(0.24f / fmaxf(d->d0, 0.3f)) * 180 / PI, 14, 46);
  return 1;
}

int kxd_line(KxDirector *d, const KxdActor *a, int n, int s, int o, int fl) {
  if (n <= 0) return 0;
  if (s < 0) s = 0;
  if (fl & KXD_THOUGHT) { /* myśl: twarz z bliska, za drugim razem profil; długie monologi zmieniają kadr co dwie kwestie */
    if (d->kind != KXD_NONE && d->subj == s && (d->kind == KXD_CLOSE || d->kind == KXD_PROFILE || d->kind == KXD_LOW) && d->held < 7) return 1;
    static const int M[3] = {KXD_PROFILE, KXD_CLOSE, KXD_LOW};
    return kxd_cut(d, d->kind == KXD_NONE && o < 0 ? KXD_LOW : M[d->count % 3], a, n, s, -1);
  }
  if (d->kind == KXD_NONE || d->kind == KXD_FREE || d->kind == KXD_OBJ) return kxd_cut(d, o >= 0 ? ((fl & KXD_FIRST) ? KXD_TWO : KXD_OTS) : KXD_MED, a, n, s, o);
  if (fl & KXD_NARR) { if (d->kind == KXD_WIDE || d->kind == KXD_HIGH) return 1; return kxd_cut(d, d->count % 4 == 3 ? KXD_HIGH : KXD_WIDE, a, n, s, o); }
  if (d->subj == s && d->held < 2.2f && d->kind != KXD_WIDE) return 1; /* za wcześnie na cięcie u tej samej osoby */
  static const int SAME[4] = {KXD_CLOSE, KXD_MED, KXD_OTS, KXD_CLOSE}, OTHER[4] = {KXD_OTS, KXD_MED, KXD_OTS, KXD_CLOSE};
  int k;
  if (d->subj == s) { /* ta sama osoba mówi dalej: wyraźnie inny plan */
    k = d->kind == KXD_CLOSE ? KXD_OTS : d->kind == KXD_MED ? KXD_CLOSE : SAME[d->count & 3];
    if (d->count % 7 == 6 && o >= 0) k = KXD_TWO;
  } else k = OTHER[d->count & 3];
  if (k == d->kind && d->subj == s) k = k == KXD_CLOSE ? KXD_MED : KXD_CLOSE;
  return kxd_cut(d, k, a, n, s, o);
}

/* rzecz: 12 kierunków wokół, najlepszy blisko żądanego (yaw = z której strony stoi kamera) */
int kxd_object(KxDirector *d, V3 c, float radius, float height, float yaw, int level, int move, float dist) {
  V3 C = met(d, c); float R = radius / d->K;
  float h = level == KXD_OBJ_LOW ? 0.34f : level == KXD_OBJ_EYE ? 0.80f : 1.5f + R * 0.55f, fov = 38;
  if (d->ceil > 0) h = fminf(h, fmaxf(d->ceil - 0.22f - C.y, 0.5f));
  float D = fmaxf(0.8f, (R * 1.05f + height * 0.35f) / tanf(0.5f * fov * PI / 180) * 0.86f) * (dist > 0 ? dist : 1);
  V3 mid = v3(C.x, C.y + height * 0.5f, C.z);
  float best = -99, ba = yaw, bd = D, bh = h;
  for (int i = 0; i < 13; i++) for (int k = 0; k < 6; k++) for (int j = 0; j < (d->ceil > 0 ? 1 : 2); j++) {
    float a = yaw + ((i & 1) ? 1 : -1) * ((i + 1) / 2) * PI / 7, dd = D * (k == 0 ? 1 : k == 1 ? 0.8f : k == 2 ? 1.25f : k == 3 ? 0.62f : k == 4 ? 0.46f : 0.34f), hh = h + (j ? 0.9f : 0);
    V3 p = polar(v3(C.x, C.y, C.z), a, dd, hh);
    float v = vis(d, p, mid), q = 3 * v + 1.2f * vis(d, p, v3(mid.x + cosf(a) * R * 0.6f, mid.y, mid.z - sinf(a) * R * 0.6f)) + 1.2f * vis(d, p, v3(mid.x - cosf(a) * R * 0.6f, mid.y, mid.z + sinf(a) * R * 0.6f));
    q -= fabsf(wrapf(a - yaw)) * 0.42f + (k ? 0.35f + 0.1f * k : 0) + j * 0.5f;
    if (q > best) { best = q; ba = a; bd = dd; bh = hh; }
  }
  if (best < 1.4f && !(d->ceil > 0)) { bh = 2.6f + R; bd = D * 0.8f; ba = yaw; }  /* zewsząd ciasno: z góry */
  d->prevKind = d->kind; d->prevSubj = d->subj; d->kind = KXD_OBJ; d->subj = d->other = -1; d->t = d->held = d->blockT = 0; d->count++;
  d->ct = d->cam = polar(v3(C.x, C.y, C.z), ba, bd, bh); d->tt = d->tgt = v3(mid.x, mid.y + 0.02f, mid.z); d->fov = d->ofov = fov;
  d->a0 = d->a = C; d->follow = 0.25f; d->move = move; d->amp = 1; d->d0 = bd;
  return 1;
}
void kxd_free(KxDirector *d, V3 p0, V3 t0, float fov0, V3 p1, V3 t1, float fov1, float dur) {
  d->prevKind = d->kind; d->prevSubj = d->subj; d->kind = KXD_FREE; d->subj = d->other = -1; d->t = d->held = d->blockT = 0; d->count++;
  d->ct = d->cam = met(d, p0); d->tt = d->tgt = met(d, t0); d->fov = d->ofov = fov0; d->c1 = met(d, p1); d->t1 = met(d, t1); d->fov1 = fov1; d->dur = dur > 0.01f ? dur : 0.01f;
  d->move = KXD_HOLD; d->a0 = d->a = v3(0, 0, 0);
}
void kxd_axis(KxDirector *d, float nx, float nz) { float l = len2(nx, nz); if (l > 1e-5f) { d->nx = nx / l; d->nz = nz / l; d->axis = 1; } }
void kxd_move(KxDirector *d, int move, float amp) { d->move = move; d->amp = amp; }
void kxd_follow(KxDirector *d, V3 anchor) { if (d->kind == KXD_OBJ) d->a = met(d, anchor); }

void kxd_update(KxDirector *d, const KxdActor *a, int n, float dt) {
  if (d->kind == KXD_NONE) return;
  d->t += dt; d->held += dt;
  if (d->kind == KXD_FREE) {
    float k = clampf(d->t / d->dur, 0, 1); k = k * k * (3 - 2 * k);
    d->cam = v3add(d->ct, v3mul(v3sub(d->c1, d->ct), k)); d->tgt = v3add(d->tt, v3mul(v3sub(d->t1, d->tt), k)); d->ofov = d->fov + (d->fov1 - d->fov) * k;
  } else {
    if (d->subj >= 0 && d->subj < n) { /* idąca postać: cel nadąża od razu, kamera miękko */
      V3 p = met(d, a[d->subj].p); float k = 1 - expf(-dt * 9);
      d->a = v3add(d->a, v3mul(v3sub(p, d->a), k));
    }
    V3 m = v3sub(d->a, d->a0);
    V3 c = v3add(d->ct, v3mul(m, d->follow)), t = v3add(d->tt, m);
    V3 r = v3sub(c, t); float e = 1 - expf(-d->t * 0.22f);      /* ruch zaczyna się od razu i powoli gaśnie */
    if (d->move == KXD_PUSH) r = v3mul(r, 1 - 0.16f * e * d->amp);
    if (d->move == KXD_PULL) r = v3mul(r, 1 - 0.18f * (1 - e) * d->amp);
    if (d->move == KXD_ORBIT) { float g = d->t * 0.085f * d->amp, cs = cosf(g), sn = sinf(g); r = v3(r.x * cs + r.z * sn, r.y, r.z * cs - r.x * sn); }
    if (d->move == KXD_CRANE) r.y += 0.9f * (1 - e) * d->amp;
    if (d->ceil > 0 && t.y + r.y > d->ceil - 0.14f) r.y = d->ceil - 0.14f - t.y;
    d->cam = v3add(t, r); d->tgt = t;
    /* ktoś albo coś weszło w kadr na dłużej: nowe ujęcie tej samej osoby */
    if (d->subj >= 0 && d->subj < n && d->kind != KXD_EYES && dt > 0) {
      V3 q = met(d, a[d->subj].p); q.y += a[d->subj].eye;
      d->blockT = vis(d, d->cam, q) < 0.35f ? d->blockT + dt : 0;
      if (d->other >= 0 && d->other < n) { /* rozmówca przeszedł gdzie indziej: kadr ustawiony pod stare miejsce traci sens */
        V3 o = met(d, a[d->other].p); float s2 = len2(o.x - d->oP.x, o.z - d->oP.z); d->oP = o;
        int moved = fabsf(wrapf(atan2f(a[d->other].p.x - a[d->subj].p.x, a[d->other].p.z - a[d->subj].p.z) - d->ax0)) > 0.55f || (d->kind == KXD_OTS && len2(o.x - d->o0.x, o.z - d->o0.z) > 0.3f) || (d->kind == KXD_TWO && len2(o.x - d->o0.x, o.z - d->o0.z) > 0.9f);
        if (moved && s2 < 0.002f && d->t > 0.3f) { kxd_cut(d, d->kind == KXD_EYES ? KXD_MED : d->kind, a, n, d->subj, d->other); return; }
      }
      if (d->blockT > 0.35f) kxd_cut(d, d->kind == KXD_MED ? KXD_CLOSE : KXD_MED, a, n, d->subj, d->other);
    }
  }
}
int kxd_camera(const KxDirector *d, RCam *o) {
  if (d->kind == KXD_NONE) return 0;
  float t = d->held + d->count * 7.3f, dx = d->tgt.x - d->cam.x, dy = d->tgt.y - d->cam.y, dz = d->tgt.z - d->cam.z;
  float s = d->ofov / 34; /* kamera z ręki: ledwie wyczuwalna */
  o->pos = wld(d, v3add(d->cam, v3(0.0032f * sinf(t * 0.83f), 0.0026f * sinf(t * 1.31f + 1), 0.0032f * sinf(t * 0.71f + 2))));
  o->yaw = atan2f(dx, dz) + 0.0022f * s * sinf(t * 0.97f + 0.4f); o->pitch = atan2f(dy, len2(dx, dz)) + 0.0018f * s * sinf(t * 1.21f + 1.7f);
  o->fov = d->ofov;
  return 1;
}
float kxd_focus(const KxDirector *d) {
  V3 r = v3sub(d->tgt, d->cam);
  return sqrtf(r.x * r.x + r.y * r.y + r.z * r.z);
}
