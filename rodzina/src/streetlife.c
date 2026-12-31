/* Kolejka nadziemna („the L”): trzy linie po łamanych torach, przystanki, skrzyżowania torów i przejazd w roli pasażera.
 * Przechodnie są w ludzie.c. */
#include "engine.h"
#include "assets.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include "town_int.h"
#include "kolej.h"
#include "tramwaj.h"
#include "statek.h"
#include "lokale.h"

int city_tile(int x, int z);

static int active;

/* ---------------------------------------------------------------- kolejka nadziemna */
#define TRAIN_CARS 2
#define CAR_HL 1.9f   /* połowa długości wagonu */
#define CAR_HW 0.55f
#define MAXTRAIN 6
#define SPAN (CAR_HL * 2 + 0.12f)
#define T_Y 3.62f
typedef struct { int rail, dir, track; float s, ps, v, wait, clackT; } Train; /* s: środek składu na trasie; track: strona torowiska */
static Train trains[MAXTRAIN];
static int ntrain;
static GMesh trainMesh, trainInMesh;
static int trainBuilt;
static struct { int a, b; float sa, sb; } xings[8]; /* skrzyżowania torów */
static int nxing;
static struct { int train, to; float walkS; } Ride;

static void build_train_car(MB *b) {
  float L = CAR_HL, Wd = CAR_HW, y0 = 0.0f, y1 = 1.35f;
  /* pudło wagonu: ciemna zieleń z kremowym pasem pod oknami */
  mb_paint(0xFF2E4A36, L_PAINT);
  mb_rbox(b, v3(-L, y0 + 0.15f, -Wd), v3(L, y0 + 0.62f, Wd), 0.03f);
  mb_rbox(b, v3(-L, y0 + 1.02f, -Wd), v3(L, y1, Wd), 0.03f);
  /* filary między oknami */
  for (float x = -L; x <= L - 0.3f; x += 0.55f) mb_box(b, v3(x, y0 + 0.62f, -Wd), v3(x + 0.12f, y0 + 1.02f, Wd));
  mb_box(b, v3(L - 0.12f, y0 + 0.62f, -Wd), v3(L, y0 + 1.02f, Wd));
  mb_paint(0xFFD8C8A0, L_PAINT);
  mb_box(b, v3(-L - 0.005f, y0 + 0.55f, -Wd - 0.005f), v3(L + 0.005f, y0 + 0.6f, Wd + 0.005f));
  /* okna (podświetlone wnętrze) */
  mb_paint(0xFFFFE0A8, L_WINDOW); P_.emis = 0.45f;
  mb_box(b, v3(-L + 0.02f, y0 + 0.62f, -Wd + 0.03f), v3(L - 0.02f, y0 + 1.02f, Wd - 0.03f));
  /* dach z wywietrznikiem (clerestory) */
  mb_paint(0xFF2A2A2C, L_METAL);
  mb_rbox(b, v3(-L + 0.05f, y1, -Wd + 0.02f), v3(L - 0.05f, y1 + 0.1f, Wd - 0.02f), 0.04f);
  mb_box(b, v3(-L + 0.4f, y1 + 0.1f, -0.25f), v3(L - 0.4f, y1 + 0.22f, 0.25f));
  /* czoła: drzwi przejściowe i reflektory */
  mb_paint(0xFF22382A, L_PAINT);
  for (int s = -1; s <= 1; s += 2) mb_box(b, v3(s > 0 ? L : -L - 0.02f, y0 + 0.15f, -0.2f), v3(s > 0 ? L + 0.02f : -L, y0 + 1.1f, 0.2f));
  /* wózki (bogies) */
  mb_paint(0xFF1A1A1C, L_METAL);
  for (int s = -1; s <= 1; s += 2) {
    mb_box(b, v3(s * (L - 0.55f) - 0.38f, y0 - 0.02f, -0.36f), v3(s * (L - 0.55f) + 0.38f, y0 + 0.16f, 0.36f));
    for (int w = -1; w <= 1; w += 2) mb_cyl_z(b, v3(s * (L - 0.55f) + w * 0.24f, y0 + 0.02f, 0), 0.11f, 0.62f, 10, 3);
  }
}

/* wnętrze wagonu widziane przez pasażera */
static void build_train_inside(MB *b) {
  float L = CAR_HL, Wd = CAR_HW - 0.03f, y0 = 0.16f, y1 = 1.36f;
  mb_paint(0xFF6A5A48, L_WOODFLOOR);
  mb_box_faces(b, v3(-L, y0 - 0.02f, -Wd), v3(L, y0, Wd), 8);
  mb_paint(0xFFE8DEC8, L_PAINT);
  mb_box_faces(b, v3(-L, y1, -Wd), v3(L, y1 + 0.02f, Wd), 4); /* sufit */
  for (int s = -1; s <= 1; s += 2) {
    float z = s * Wd;
    mb_paint(0xFF3E5A44, L_PAINT); /* boazeria pod oknami i pas nad oknami */
    mb_box_faces(b, v3(-L, y0, fminf(z, z + s * 0.03f)), v3(L, 0.6f, fmaxf(z, z + s * 0.03f)), s > 0 ? 16 | 8 : 32 | 8);
    mb_box_faces(b, v3(-L, 1.06f, fminf(z, z + s * 0.03f)), v3(L, y1, fmaxf(z, z + s * 0.03f)), s > 0 ? 16 | 4 : 32 | 4);
    mb_paint(0xFF7A5634, L_WOOD);
    for (float x = -L; x <= L - 0.3f; x += 0.55f) mb_box(b, v3(x, 0.6f, fminf(z, z + s * 0.03f)), v3(x + 0.07f, 1.06f, fmaxf(z, z + s * 0.03f)));
    mb_box(b, v3(-L, 0.59f, z - 0.02f - (s > 0 ? 0.02f : 0)), v3(L, 0.615f, z + 0.02f + (s < 0 ? 0.02f : 0)));
    /* siedzenia wzdłuż ścian, oparcia */
    mb_paint(0xFF7A3A2A, L_LEATHER);
    mb_rbox(b, v3(-L + 0.25f, y0 + 0.2f, s > 0 ? Wd - 0.26f : -Wd), v3(L - 0.25f, y0 + 0.27f, s > 0 ? Wd : -Wd + 0.26f), 0.02f);
    mb_rbox(b, v3(-L + 0.25f, y0 + 0.27f, s > 0 ? Wd - 0.05f : -Wd), v3(L - 0.25f, 0.58f, s > 0 ? Wd : -Wd + 0.05f), 0.015f);
    mb_paint(0xFF4A3420, L_WOOD);
    mb_box_faces(b, v3(-L + 0.25f, y0, s > 0 ? Wd - 0.22f : -Wd), v3(L - 0.25f, y0 + 0.2f, s > 0 ? Wd : -Wd + 0.22f), 16 | 32 | 1 | 2);
    /* drążek z uchwytami */
    mb_paint(0xFFC8A860, L_METAL);
    mb_cyl_x(b, v3(0, 1.24f, s * 0.2f), 0.012f, L * 2 - 0.3f, 6, 0);
    for (float x = -L + 0.4f; x < L - 0.3f; x += 0.4f) { mb_box(b, v3(x - 0.006f, 1.12f, s * 0.2f - 0.006f), v3(x + 0.006f, 1.24f, s * 0.2f + 0.006f)); mb_box(b, v3(x - 0.03f, 1.1f, s * 0.2f - 0.008f), v3(x + 0.03f, 1.12f, s * 0.2f + 0.008f)); }
    /* czoło wagonu z drzwiami i oknem */
    mb_paint(0xFF3E5A44, L_PAINT);
    float x = s * L;
    float xa = fminf(x, x - s * 0.03f), xb = fmaxf(x, x - s * 0.03f);
    mb_box(b, v3(xa, y0, -Wd), v3(xb, y1, -0.2f)); mb_box(b, v3(xa, y0, 0.2f), v3(xb, y1, Wd));
    mb_box(b, v3(xa, y0, -0.2f), v3(xb, 0.6f, 0.2f)); mb_box(b, v3(xa, 1.1f, -0.2f), v3(xb, y1, 0.2f));
  }
  for (float x = -L * 0.66f; x < L; x += L * 0.66f) { /* kloszowe lampy */
    mb_paint(0xFFFFE8B8, L_PLASTER); P_.emis = 1.6f;
    mb_sphere(b, v3(x, y1 - 0.035f, 0), 0.05f, 0.05f, 0.05f, 8);
    P_.emis = 0;
  }
}

void streetlife_build(void) {
  if (trainBuilt) return;
  MB b;
  mb_init(&b);
  build_train_car(&b);
  trainMesh = gm_upload(&b);
  b.n = 0;
  build_train_inside(&b);
  trainInMesh = gm_upload(&b);
  mb_free(&b);
  trainBuilt = 1;
}

static float t_half(void) { return TRAIN_CARS * SPAN * 0.5f; }
static void trains_init(void) {
  ntrain = nxing = 0;
  Ride.train = -1; W.ride = 0;
  if (!active) return;
  for (int r = 0; r < rail_count(); r++) {
    float L = rail_len(r);
    int two = L > 120;
    for (int k = 0; k < (two ? 2 : 1) && ntrain < MAXTRAIN; k++) {
      float s = L * (k ? 0.72f : 0.22f) + r * 6;
      trains[ntrain++] = (Train){r, k ? -1 : 1, k ? -1 : 1, s, s, 0, 1.0f + k * 3, 0};
    }
    for (int q = 0; q < r && nxing < 8; q++) { /* przecięcia z wcześniejszymi liniami */
      float best = 1e9f, bs = 0, bq = 0;
      for (float s = 6; s < L - 6; s += 1.0f) {
        V3 p, d, p2, d2;
        rail_pt(r, s, &p, &d);
        for (float t = 0; t < rail_len(q); t += 1.0f) { rail_pt(q, t, &p2, &d2); float D = (p.x - p2.x) * (p.x - p2.x) + (p.z - p2.z) * (p.z - p2.z); if (D < best) { best = D; bs = s; bq = t; } }
      }
      if (best < 1.5f) { xings[nxing].a = r; xings[nxing].b = q; xings[nxing].sa = bs; xings[nxing++].sb = bq; }
    }
  }
}
static float rail_margin(int r) { return t_half() + (rail_len(r) > 120 ? 0.5f : 4.5f); } /* krótka linia nie wjeżdża na tory głównych */
/* postój składu na stacji: stacje przy końcu toru przesunięte tak, by cały skład się zmieścił */
static float sta_s(int i, int *r) {
  float s = town_station_s(i, r), m = rail_margin(*r);
  return CLAMP(s, m, rail_len(*r) - m);
}
/* następny postój na trasie: stacja albo koniec toru */
static float next_stop(const Train *t, int *sta) {
  float m = rail_margin(t->rail), end = t->dir > 0 ? rail_len(t->rail) - m : m, best = end;
  *sta = -1;
  for (int i = 0; i < town_station_count(); i++) {
    int r; float s = sta_s(i, &r);
    if (r != t->rail || (s - t->s) * t->dir < 0.01f || (best - s) * t->dir < 0) continue;
    best = s; *sta = i;
  }
  return best;
}
static void train_update(Train *t, int id, float dt) {
  float a = 1.7f, vmax = 7.5f;
  int sta;
  t->ps = t->s;
  if (t->wait > 0) {
    t->wait -= dt;
    float m = rail_margin(t->rail);
    if (t->wait <= 0 && ((t->dir > 0 && t->s >= rail_len(t->rail) - m - 0.05f) || (t->dir < 0 && t->s <= m + 0.05f))) t->dir = -t->dir;
    return;
  }
  float stop = next_stop(t, &sta), dist = (stop - t->s) * t->dir;
  if (dist <= 0.02f) { t->s = stop; t->v = 0; t->wait = sta >= 0 ? 6.0f : 3.0f; return; }
  /* skrzyżowanie torów zajęte przez inną linię: czekaj przed nim */
  for (int k = 0; k < nxing; k++) {
    int me = xings[k].a == t->rail ? 0 : xings[k].b == t->rail ? 1 : -1;
    if (me < 0) continue;
    float sx = me ? xings[k].sb : xings[k].sa, so = me ? xings[k].sa : xings[k].sb, D = (sx - t->s) * t->dir - t_half() - 2.2f;
    int other = me ? xings[k].a : xings[k].b;
    if (D < -0.3f || D > 18) continue;
    for (int j = 0; j < ntrain; j++) {
      if (trains[j].rail != other) continue;
      float od = (so - trains[j].s) * trains[j].dir;
      if (od < -t_half() - 2.2f) continue;
      if (od < t_half() + 2.0f || (od < 20 && trains[j].wait <= 0 && (od < D + t_half() || j < id))) dist = fminf(dist, fmaxf(0, D));
    }
  }
  float target = fminf(vmax, sqrtf(2 * a * dist));
  t->v = t->v < target ? fminf(target, t->v + a * dt) : target;
  t->s += t->dir * t->v * dt;
  /* dźwięk przejazdu przy graczu */
  t->clackT -= dt * t->v;
  if (t->clackT <= 0 && t->v > 1.0f) {
    t->clackT = 6.0f;
    V3 p, d;
    rail_pt(t->rail, t->s, &p, &d);
    float dx = p.x - W.px, dz = p.z - W.pz, D = sqrtf(dx * dx + dz * dz);
    if (D < 34) {
      float g = fminf(1, 0.25f + t->v / vmax) * (1 - D / 34) * (1 - D / 34) * (W.ride ? 0.55f : 1), pan = 0;
      if (D > 0.5f) pan = (dx * cosf(W.yaw) - dz * sinf(W.yaw)) / D;
      sfx_play_pan(SFX_TRAIN, g, -pan * 0.5f);
    }
  }
}
/* położenie k-tego wagonu (środek, kąt) */
static void car_pose(const Train *t, float s0, int k, V3 *p, float *yaw) {
  V3 d;
  rail_pt(t->rail, s0 + (k - (TRAIN_CARS - 1) * 0.5f) * SPAN, p, &d);
  p->x += -d.z * 0.8f * t->track; p->z += d.x * 0.8f * t->track; p->y = T_Y;
  *yaw = atan2f(-d.z, d.x);
}

/* ---------------------------------------------------------------- pasażer */
int streetlife_station(void) {
  if (!active || W.ride) return -1;
  for (int i = 0; i < town_station_count(); i++)
    for (int sd = 0; sd < 2; sd++) {
      float x, z, y;
      if (!town_station_spot(i, sd, &x, &z, &y)) continue;
      if ((x - W.px) * (x - W.px) + (z - W.pz) * (z - W.pz) < 1.6f * 1.6f) return i;
    }
  return -1;
}
int streetlife_board(int from, int to) {
  int ra, rb;
  float sa = sta_s(from, &ra), sb = sta_s(to, &rb);
  if (ra != rb || from == to) return 0;
  int dir = sb > sa ? 1 : -1, best = -1;
  /* pociąg tej linii podstawia się na stację (poza kadrem: ekran jest wygaszony) */
  for (int i = 0; i < ntrain; i++) if (trains[i].rail == ra && (best < 0 || trains[i].dir == dir)) best = i;
  if (best < 0) return 0;
  Train *t = &trains[best];
  t->s = t->ps = sa; t->dir = dir; t->v = 0; t->wait = 2.5f;
  Ride.train = best; Ride.to = to;
  W.ride = best + 1;
  V3 p; float yaw;
  car_pose(t, t->s, 0, &p, &yaw);
  W.px = W.ppx = p.x; W.pz = W.ppz = p.z;
  W.yaw = atan2f(cosf(yaw) * dir, -sinf(yaw) * dir) + 0.7f; W.pitch = -0.05f;
  return 1;
}
static void ride_end(int fast) {
  float x, z, y;
  int to = Ride.to;
  if (fast) { int r; Train *t = &trains[Ride.train]; t->s = t->ps = sta_s(to, &r); t->v = 0; t->wait = 5; }
  W.ride = 0; Ride.train = -1;
  if (!town_station_spot(to, 0, &x, &z, &y)) return;
  W.trans = 1; W.tExact = 1; W.tMap = W.map; W.tX = (int)floorf(x); W.tY = (int)floorf(z); W.tDir = DIR_DOWN;
  W.tPx = x; W.tPz = z; W.tYaw = y;
}
void streetlife_ride_skip(void) { if (W.ride) ride_end(1); }
static void ride_update(void) {
  Train *t = &trains[Ride.train];
  V3 p; float yaw;
  int r;
  car_pose(t, t->s, 0, &p, &yaw);
  W.ppx = W.px; W.ppz = W.pz;
  W.px = p.x; W.pz = p.z; W.gy = 0;
  if (!W.trans && t->wait > 0 && t->wait < 4.5f && fabsf(t->s - sta_s(Ride.to, &r)) < 0.3f) ride_end(0);
}
int streetlife_ride_cam(RCam *cam, float a) {
  if (!W.ride || Ride.train < 0) return 0;
  Train *t = &trains[Ride.train];
  V3 p; float yaw;
  car_pose(t, t->ps + (t->s - t->ps) * a, 0, &p, &yaw);
  cam->pos = v3(p.x, p.y + 0.94f + sinf(g_time * 9.1f) * 0.003f * fminf(1, t->v), p.z);
  return 1;
}

/* ---------------------------------------------------------------- API */
void streetlife_map(void) {
  MapDef *m = &S.maps[W.map];
  active = !m->interior && m->city != NULL;
  trains_init();
  people_map(); stk_reset();
}

void streetlife_update(void) {
  float dt = 1.0f / 60;
  people_update(dt); scenki_update(dt);
  kol_update(); trm_update(); stk_update(); lok_update(); liscie_update(dt);
  if (!active) return;
  for (int i = 0; i < ntrain; i++) train_update(&trains[i], i, dt);
  if (W.ride) ride_update();
}

void streetlife_lights(int night) {
  if (!active) return;
  for (int i = 0; i < ntrain; i++) {
    V3 p; float y;
    car_pose(&trains[i], trains[i].s, 0, &p, &y);
    float dx = p.x - g_camPos.x, dz = p.z - g_camPos.z;
    if (dx * dx + dz * dz > 34 * 34) continue;
    float k = night ? 1.0f : 0.4f;
    r_light(p.x, 4.55f, p.z, 1.6f * k, 1.3f * k, 0.8f * k, 4.5f);
  }
}

void streetlife_draw(void) {
  kol_draw(); trm_draw(); stk_draw();
  if (!active) return;
  V3 c = g_camPos;
  r_tag("przechodnie"); people_draw(); scenki_draw(); r_tag("ulica");
  if (!trainBuilt) return;
  float al = g_alpha < 0 ? 0 : g_alpha > 1 ? 1 : g_alpha;
  for (int i = 0; i < ntrain; i++) {
    Train *t = &trains[i];
    float s0 = t->ps + (t->s - t->ps) * al, sway = sinf(g_time * 5.3f + i) * 0.006f * fminf(1, t->v), yaw;
    V3 p, mid;
    car_pose(t, s0, 0, &mid, &yaw);
    if ((mid.x - c.x) * (mid.x - c.x) + (mid.z - c.z) * (mid.z - c.z) > 150 * 150) continue;
    for (int k = 0; k < TRAIN_CARS; k++) {
      car_pose(t, s0, k, &p, &yaw);
      if (!r_visible_sphere(p.x, 4.3f, p.z, CAR_HL + 0.6f)) continue;
      M4 m = m4_mul(m4_mul(m4_translate(p.x, p.y, p.z), m4_roty(yaw)), m4_rotx(sway));
      r_draw(W.ride == i + 1 && k == 0 ? &trainInMesh : &trainMesh, &m, 0);
    }
    if (W.ride == i + 1) continue;
    /* reflektor czołowy i czerwone światła końcowe */
    float cs = cosf(yaw), sn = -sinf(yaw), hl = CAR_HL + 0.04f;
    V3 h, e; float yh, ye;
    car_pose(t, s0, t->dir > 0 ? TRAIN_CARS - 1 : 0, &h, &yh); car_pose(t, s0, t->dir > 0 ? 0 : TRAIN_CARS - 1, &e, &ye);
    r_glow(h.x + cosf(yh) * hl * t->dir, 4.05f, h.z - sinf(yh) * hl * t->dir, 0.45f, 1.2f, 1.05f, 0.75f);
    for (int q = -1; q <= 1; q += 2) r_glow(e.x - cosf(ye) * hl * t->dir + sinf(ye) * 0.3f * q, 4.05f, e.z + sinf(ye) * hl * t->dir + cosf(ye) * 0.3f * q, 0.18f, 1.0f, 0.1f, 0.05f);
    if (t->v > 0.5f && t->v < 3.0f && fmodf(g_time * 13 + i, 1.0f) < 0.3f) /* iskry z szyny przy hamowaniu */
      r_glow(mid.x - cs * 0.6f * t->dir - sn * 0.25f, 3.62f, mid.z - sn * 0.6f * t->dir + cs * 0.25f, 0.12f, 1.6f, 1.1f, 0.5f);
  }
}
