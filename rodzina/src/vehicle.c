/* Samochody: realistyczna fizyka (silnik: kx_phys — zawieszenie, opony z poślizgiem, zderzenia),
 * kamera zza auta, zaparkowane auta do „pożyczenia”, ruch uliczny na arteriach dużego miasta.
 * Jednostki: 1 kafel ≈ 1,9 m, prędkość w kaflach/s, masa w kg. Model auta ma przód w +x. */
#include "engine.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include <math.h>
int city_tile(int x, int z);

#define MAXCARS 48
#define NCOL 8
typedef struct {
  float x, z, ang, speed, steer, wheelT, lean, pitch, prevSpeed;
  int type, col, alive, ai;
  int route, wp;      /* trasa i następny punkt trasy (AI) */
  int stuckT, hornT;
  float crashT, avoidT, stallT;
  int veh;            /* pojazd w fizyce (kx_phys) */
  float hp, smokeT;   /* stan techniczny 0..100 (zderzenia), dym z silnika */
} Car;

static Car cars[MAXCARS];
static int ncars, drive = -1, enterT;
static GMesh carMesh[8][NCOL], wheelMesh[8];
static float camYaw, camOff, camDist = 3.6f, camT;
static int camInit;

static const uint32_t COLS[NCOL] = {0xFF1C1E24, 0xFF5A1C22, 0xFF2A4A34, 0xFF2C3A5A, 0xFF8A7A5A, 0xFF3A2E26, 0xFFB8AC90, 0xFF6A6E74};

/* ---------------------------------------------------------------- typy pojazdów */
enum { VT_SEDAN, VT_COUPE, VT_ROADSTER, VT_LIMO, VT_TAXI, VT_POLICE, VT_VAN, VT_PICKUP, VT_N };
typedef struct {
  const char *name;
  float L, W;          /* połowa długości i szerokości nadwozia */
  float wr, wfx, wrx;  /* promień koła, oś przednia i tylna (x) */
  float vmax, accel, grip; /* prędkość max (kafle/s), przyspieszenie, przyczepność skrętu */
  int fixedCol;        /* 0 = kolor z palety */
  uint32_t col;
} VSpec;
static const VSpec VS[VT_N] = {
  {"Bolt Model B", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 13.0f, 7.5f, 1.9f, 0, 0},
  {"Falcon Coupé", 0.98f, 0.41f, 0.17f, 0.58f, -0.58f, 14.5f, 8.5f, 2.0f, 0, 0},
  {"Celeste Roadster", 0.95f, 0.40f, 0.18f, 0.57f, -0.57f, 16.5f, 9.5f, 2.2f, 0, 0},
  {"Lassiter V16", 1.36f, 0.45f, 0.18f, 0.88f, -0.82f, 14.0f, 6.5f, 1.6f, 1, 0xFF15161A},
  {"City Cab", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 12.5f, 7.0f, 1.9f, 1, 0xFFE0B020},
  {"Police Interceptor", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 15.5f, 9.0f, 2.0f, 1, 0xFF15161A},
  {"Hartman Van", 1.15f, 0.47f, 0.19f, 0.72f, -0.68f, 10.5f, 5.5f, 1.5f, 0, 0},
  {"Hartman Pickup", 1.12f, 0.44f, 0.18f, 0.7f, -0.66f, 12.0f, 6.5f, 1.7f, 0, 0},
};
#define WHEEL_COL 0xFFB0B0B0

static MB *VB;
static void vbox(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(VB, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void vrbx(float x0, float y0, float z0, float x1, float y1, float z1, float e) { mb_rbox(VB, v3(x0, y0, z0), v3(x1, y1, z1), e); }
static void vwin(float x0, float x1, float y0, float y1, float z, int side) { /* szyba boczna */
  if (side > 0) mb_quad(VB, v3(x1, y0, z), v3(x0, y0, z), v3(x0, y1, z), v3(x1, y1, z), 0, 0, 2, 1);
  else mb_quad(VB, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), 0, 0, 2, 1);
}

/* nadwozie bez kół; przód w +x */
static void build_body(MB *b, int t, uint32_t paint) {
  VB = b;
  const VSpec *s = &VS[t];
  float L = s->L, W = s->W;
  uint32_t trim = 0xFFC8CCD2, dark = 0xFF1E1C1A, glass = 0xFF1A2430;
  int open = t == VT_ROADSTER;
  /* dolna część i maska */
  mb_paint(paint, L_PAINT);
  if (t == VT_VAN) {
    vrbx(-L, 0.16f, -W, L * 0.95f, 0.42f, W, 0.05f);
    vrbx(L * 0.3f, 0.4f, -W * 0.62f, L * 0.95f, 0.55f, W * 0.62f, 0.05f);   /* maska */
    vrbx(-L, 0.4f, -W, L * 0.32f, 1.02f, W, 0.06f);                          /* skrzynia */
    mb_paint(0xFFE8E0C8, L_PAINT);
    vbox(-L * 0.9f, 0.62f, W + 0.002f, L * 0.1f, 0.84f, W + 0.008f);
    vbox(-L * 0.9f, 0.62f, -W - 0.008f, L * 0.1f, 0.84f, -W - 0.002f);
    mb_paint(glass, L_WINDOW);
    mb_quad(VB, v3(L * 0.33f, 0.58f, -W * 0.85f), v3(L * 0.33f, 0.58f, W * 0.85f), v3(L * 0.33f, 0.9f, W * 0.85f), v3(L * 0.33f, 0.9f, -W * 0.85f), 0, 0, 1, 1);
    vwin(L * 0.05f, L * 0.3f, 0.6f, 0.88f, W + 0.003f, 1);
    vwin(L * 0.05f, L * 0.3f, 0.6f, 0.88f, -W - 0.003f, -1);
  } else {
    vrbx(-L, 0.16f, -W, L * 0.92f, 0.46f, W, 0.06f);
    vrbx(L * 0.22f, 0.42f, -W * 0.62f, L * 0.92f, 0.54f, W * 0.62f, 0.05f); /* długa maska */
    if (t == VT_PICKUP) {
      vrbx(-0.15f, 0.44f, -W * 0.95f, L * 0.26f, 0.84f, W * 0.95f, 0.06f); /* kabina */
      mb_paint(0xFF5A3A22, L_WOOD_LIGHT);
      vbox(-L, 0.44f, -W * 0.92f, -0.17f, 0.47f, W * 0.92f);              /* paka */
      mb_paint(paint, L_PAINT);
      for (int sd = -1; sd <= 1; sd += 2) vbox(-L, 0.44f, sd * W * 0.92f - 0.02f, -0.17f, 0.62f, sd * W * 0.92f + 0.02f);
      vbox(-L - 0.01f, 0.44f, -W * 0.92f, -L + 0.03f, 0.62f, W * 0.92f);
      mb_paint(0xFFFFFFFF, L_CRATE);
      vbox(-L * 0.85f, 0.47f, -0.3f, -L * 0.45f, 0.72f, 0.05f);
      vbox(-L * 0.5f, 0.47f, 0.05f, -0.25f, 0.68f, 0.32f);
      mb_paint(glass, L_WINDOW);
      mb_quad(VB, v3(L * 0.27f, 0.52f, -W * 0.82f), v3(L * 0.27f, 0.52f, W * 0.82f), v3(L * 0.27f, 0.78f, W * 0.82f), v3(L * 0.27f, 0.78f, -W * 0.82f), 0, 0, 1, 1);
      vwin(-0.1f, L * 0.22f, 0.52f, 0.78f, W * 0.96f, 1);
      vwin(-0.1f, L * 0.22f, 0.52f, 0.78f, -W * 0.96f, -1);
    } else if (open) {
      /* kabriolet: niska przednia szyba, siedzenia, złożony dach */
      mb_paint(0xFF3A2416, L_LEATHER);
      vbox(-L * 0.55f, 0.44f, -W * 0.85f, L * 0.05f, 0.62f, W * 0.85f);
      vbox(-L * 0.6f, 0.44f, -W * 0.85f, -L * 0.48f, 0.78f, W * 0.85f);
      mb_paint(0xFF2A2420, L_CLOTH);
      vrbx(-L * 0.95f, 0.44f, -W * 0.8f, -L * 0.62f, 0.62f, W * 0.8f, 0.05f);
      mb_paint(trim, L_CHROME);
      vbox(L * 0.18f, 0.46f, -W * 0.8f, L * 0.2f, 0.72f, W * 0.8f);
      mb_paint(0xFF6A8090, L_WINDOW);
      mb_quad(VB, v3(L * 0.2f, 0.5f, -W * 0.78f), v3(L * 0.2f, 0.5f, W * 0.78f), v3(L * 0.2f, 0.7f, W * 0.78f), v3(L * 0.2f, 0.7f, -W * 0.78f), 0, 0, 1, 1);
      mb_paint(paint, L_PAINT);
      vrbx(-L, 0.4f, -W, -L * 0.6f, 0.52f, W, 0.05f); /* tylny bagażnik */
    } else {
      /* kabina: limuzyna dłuższa, coupé krótsza i opadająca */
      float c0 = t == VT_COUPE ? -0.55f : t == VT_LIMO ? -1.05f : -0.75f, c1 = t == VT_LIMO ? 0.42f : 0.28f;
      float top = t == VT_COUPE ? 0.78f : t == VT_LIMO ? 0.86f : 0.82f;
      vrbx(c0, 0.44f, -W * 0.95f, c1, top, W * 0.95f, 0.07f);
      if (t == VT_COUPE) vrbx(-L * 0.98f, 0.42f, -W * 0.8f, c0 + 0.05f, 0.6f, W * 0.8f, 0.08f); /* opadający tył */
      if (t == VT_LIMO) { mb_paint(0xFF2A2C30, L_LEATHER); vrbx(c0 + 0.02f, top - 0.02f, -W * 0.9f, c0 + 0.6f, top + 0.02f, W * 0.9f, 0.02f); }
      mb_paint(glass, L_WINDOW);
      mb_quad(VB, v3(c1 + 0.01f, 0.5f, -W * 0.85f), v3(c1 + 0.01f, 0.5f, W * 0.85f), v3(c1 + 0.01f, top - 0.04f, W * 0.85f), v3(c1 + 0.01f, top - 0.04f, -W * 0.85f), 0, 0, 1, 1);
      if (t == VT_LIMO) {
        vwin(c0 + 0.08f, -0.42f, 0.52f, top - 0.04f, W * 0.96f, 1); vwin(-0.36f, c1 - 0.05f, 0.52f, top - 0.04f, W * 0.96f, 1);
        vwin(c0 + 0.08f, -0.42f, 0.52f, top - 0.04f, -W * 0.96f, -1); vwin(-0.36f, c1 - 0.05f, 0.52f, top - 0.04f, -W * 0.96f, -1);
      } else {
        vwin(c0 + 0.05f, c1 - 0.05f, 0.52f, top - 0.04f, W * 0.96f, 1);
        vwin(c0 + 0.05f, c1 - 0.05f, 0.52f, top - 0.04f, -W * 0.96f, -1);
      }
      mb_quad(VB, v3(c0 - 0.01f, 0.52f, W * 0.8f), v3(c0 - 0.01f, 0.52f, -W * 0.8f), v3(c0 - 0.01f, top - 0.06f, -W * 0.8f), v3(c0 - 0.01f, top - 0.06f, W * 0.8f), 0, 0, 1, 1);
      if (t == VT_TAXI) {
        /* pas szachownicy i lampa na dachu */
        for (int k = 0; k < 14; k++) {
          mb_paint(k & 1 ? 0xFF141414 : 0xFFC8C8C0, L_PAINT);
          float x0 = -L + k * (L * 1.9f / 14), x1 = x0 + L * 1.9f / 14;
          vbox(x0, 0.3f, W + 0.001f, x1, 0.36f, W + 0.008f);
          vbox(x0, 0.3f, -W - 0.008f, x1, 0.36f, -W - 0.001f);
        }
        mb_paint(0xFFFFE8A0, L_WHITE); P_.emis = 0.2f;
        vrbx(-0.3f, top, -0.16f, -0.02f, top + 0.09f, 0.16f, 0.02f);
      }
      if (t == VT_POLICE) {
        mb_paint(0xFFC8C8C8, L_PAINT); /* białe drzwi */
        vbox(c0 + 0.1f, 0.2f, W + 0.002f, c1 - 0.05f, 0.44f, W + 0.008f);
        vbox(c0 + 0.1f, 0.2f, -W - 0.008f, c1 - 0.05f, 0.44f, -W - 0.002f);
        mb_paint(0xFFE8B84A, L_BRASS); /* gwiazda */
        mb_cyl_z(VB, v3((c0 + c1) * 0.5f, 0.33f, W + 0.012f), 0.06f, 0.004f, 5, 3);
        mb_cyl_z(VB, v3((c0 + c1) * 0.5f, 0.33f, -W - 0.016f), 0.06f, 0.004f, 5, 3);
        mb_paint(0xFF2A2C30, L_METAL);
        vbox(-0.15f, top, -0.05f, -0.05f, top + 0.05f, 0.05f);
        mb_paint(0xFFFF3020, L_WHITE); P_.emis = 0.6f;
        mb_sphere(VB, v3(-0.1f, top + 0.09f, 0), 0.05f, 0.05f, 0.05f, 8); /* syrena */
      }
    }
  }
  /* błotniki nad kołami */
  mb_paint(t == VT_POLICE ? 0xFF15161A : paint, L_PAINT);
  for (int i = 0; i < 4; i++) {
    float x = (i & 1) ? s->wfx : s->wrx, z = (i & 2) ? W + 0.02f : -W - 0.02f;
    float hw = (t == VT_VAN || t == VT_PICKUP) ? 0.1f : 0.085f;
    mb_arch_z(VB, v3(x, s->wr, z), s->wr + 0.07f, 0.03f, hw, 0.12f, PI_F - 0.08f, 10);
  }
  mb_paint(dark, L_METAL);
  vbox(s->wrx + 0.17f, 0.12f, -W - 0.12f, s->wfx - 0.17f, 0.15f, W + 0.12f); /* stopnie */
  /* grill, zderzaki, reflektory, światła tylne */
  mb_paint(trim, L_CHROME);
  vrbx(L * 0.9f, 0.2f, -0.2f, L * 0.95f, 0.5f, 0.2f, 0.02f);
  vbox(L * 0.95f, 0.14f, -W - 0.05f, L + 0.04f, 0.19f, W + 0.05f);
  vbox(-L - 0.06f, 0.14f, -W - 0.05f, -L - 0.01f, 0.19f, W + 0.05f);
  for (int sd = -1; sd <= 1; sd += 2) {
    mb_paint(trim, L_CHROME);
    mb_cyl_x(VB, v3(L * 0.95f, 0.5f, sd * 0.3f), 0.07f, 0.06f, 10, 3);
    mb_paint(0xFFE8E0C0, L_WHITE); P_.emis = 0.08f;
    mb_cyl_x(VB, v3(L * 0.985f, 0.5f, sd * 0.3f), 0.055f, 0.01f, 10, 3);
    mb_paint(0xFF8A1A1A, L_WHITE); P_.emis = 0.1f;
    vbox(-L - 0.02f, 0.4f, sd * 0.32f - 0.03f, -L, 0.45f, sd * 0.32f + 0.03f);
  }
  /* zapasowe koło na tyle (sedan, limuzyna, taxi) */
  if (t == VT_SEDAN || t == VT_LIMO || t == VT_TAXI || t == VT_POLICE) {
    mb_paint(WHEEL_COL, L_TIRE);
    mb_cyl_x(VB, v3(-L - 0.1f, 0.42f, 0), 0.16f, 0.09f, 14, 3);
  }
}

/* koło: oś w z, środek w (0,0,0) */
static void build_wheel(MB *b, float r) {
  mb_paint(WHEEL_COL, L_TIRE);
  mb_cyl_z(b, v3(0, 0, 0), r, 0.11f, 14, 3);
  mb_paint(0xFFE8E4DA, L_WHITE);
  mb_cyl_z(b, v3(0, 0, 0.056f), r * 0.6f, 0.004f, 14, 3);
  mb_cyl_z(b, v3(0, 0, -0.056f), r * 0.6f, 0.004f, 14, 3);
  mb_paint(0xFFB8BCC2, L_CHROME);
  mb_cyl_z(b, v3(0, 0, 0.06f), r * 0.3f, 0.008f, 8, 3);
  mb_cyl_z(b, v3(0, 0, -0.06f), r * 0.3f, 0.008f, 8, 3);
  /* szprychy — widać obrót */
  mb_paint(0xFF8A8E94, L_CHROME);
  for (int k = 0; k < 3; k++) {
    float a = k * 1.0472f, c = cosf(a), s = sinf(a);
    for (int sd = -1; sd <= 1; sd += 2) {
      V3 p0 = v3(-c * r * 0.55f, -s * r * 0.55f, sd * 0.059f), p1 = v3(c * r * 0.55f, s * r * 0.55f, sd * 0.059f);
      V3 n = v3(-s * 0.02f, c * 0.02f, 0);
      if (sd > 0) mb_quad(b, v3add(p0, n), v3sub(p0, n), v3sub(p1, n), v3add(p1, n), 0, 0, 1, 1);
      else mb_quad(b, v3sub(p0, n), v3add(p0, n), v3add(p1, n), v3sub(p1, n), 0, 0, 1, 1);
    }
  }
}

/* ---------------------------------------------------------------- trasy ruchu (pasy prawostronne) */
typedef struct { int n; float p[8][2]; } Route;
static const Route ROUTES[] = {
  /* duży pierścień zgodnie ze wskazówkami zegara: Grand → Halsted → Cermak → Ashland */
  {4, {{7.5f, 16.5f}, {84.5f, 16.5f}, {84.5f, 88.5f}, {7.5f, 88.5f}}},
  /* przeciwnie: Ashland w dół → Cermak → Halsted w górę → Grand */
  {4, {{5.5f, 14.5f}, {5.5f, 90.5f}, {86.5f, 90.5f}, {86.5f, 14.5f}}},
  /* ulica główna (Polonia–Italia–Loop) → Michigan → Chinatown/Cermak → Ashland */
  {4, {{7.5f, 52.5f}, {131.5f, 52.5f}, {131.5f, 88.5f}, {7.5f, 88.5f}}},
  /* odwrotnie */
  {4, {{5.5f, 90.5f}, {133.5f, 90.5f}, {133.5f, 50.5f}, {5.5f, 50.5f}}},
};
#define NROUTES ((int)(sizeof(ROUTES) / sizeof(ROUTES[0])))

/* ---------------------------------------------------------------- pomocnicze */
static float fwdx(float a) { return cosf(a); }
static float fwdz(float a) { return -sinf(a); }
static float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }

/* czy punkt leży na trasie ruchu ulicznego (pas jezdni) */
static int route_near(float x, float z, float r) {
  if (!S.nregions) return 0;
  for (int k = 0; k < NROUTES; k++)
    for (int i = 0; i < ROUTES[k].n; i++) {
      const float *a = ROUTES[k].p[i], *b = ROUTES[k].p[(i + 1) % ROUTES[k].n];
      float dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz;
      float t = l2 > 0 ? ((x - a[0]) * dx + (z - a[1]) * dz) / l2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      float ex = a[0] + dx * t - x, ez = a[1] + dz * t - z;
      if (ex * ex + ez * ez < r * r) return 1;
    }
  return 0;
}

/* ---------------------------------------------------------------- fizyka (kx_phys) */
#define GRAV 5.16f /* 9,81 m/s² w kaflach (1 kafel ≈ 1,9 m) */
static const float VMASS[VT_N] = {1400, 1250, 1100, 2300, 1450, 1550, 1900, 1650};
static float phys_ground(void *ctx, float x, float z) { (void)ctx; return world_ground(x, z); }
static int phys_solid(void *ctx, int ix, int iz) { (void)ctx; return tile_move_solid(city_tile(ix, iz)); }
static void phys_world_setup(void) {
  KxPhysWorld *w = kxp_world();
  w->gravity = v3(0, -GRAV, 0);
  w->ground = phys_ground; w->solid = phys_solid; w->ctx = NULL;
  w->coll = city_coll(); w->collH = 0.7f; w->collMask = KXC_CAR;
  w->substeps = 4; w->iters = 6;
}
/* parametry fizyczne auta z jego specyfikacji (wymiary, osie, osiągi) */
static KxVehicle veh_template(int t, float *rideH) {
  const VSpec *vs = &VS[t];
  KxVehicle v;
  memset(&v, 0, sizeof v);
  float m = VMASS[t], my = -0.1f, wz = vs->W - 0.04f;
  v.mount[0] = v3(vs->wfx, my, -wz); v.mount[1] = v3(vs->wfx, my, wz);
  v.mount[2] = v3(vs->wrx, my, -wz); v.mount[3] = v3(vs->wrx, my, wz);
  v.wheelR = vs->wr; v.rest = 0.16f;
  float load = m * GRAV * 0.25f, comp = 0.045f;
  v.k = load / comp; v.c = 2.0f * 0.38f * sqrtf(v.k * m * 0.25f);
  v.engine = m * vs->accel * 0.36f;
  v.gearTop[0] = vs->vmax * 0.36f; v.gearTop[1] = vs->vmax * 0.68f; v.gearTop[2] = vs->vmax * 1.02f; v.ngears = 3;
  v.drag = v.engine / (vs->vmax * vs->vmax) * 0.95f;
  v.brake = m * 6.5f;
  v.mu = 0.85f + (vs->grip - 1.5f) * 0.3f;
  v.maxSteer = 0.62f; v.rollRes = m * 0.012f;
  /* wysokość środka nadwozia nad ziemią w spoczynku: koło + zawieszenie ugięte pod ciężarem */
  *rideH = -(my - (v.rest - comp)) + vs->wr;
  return v;
}
static float rideH[VT_N];
static int car_spawn_phys(Car *c) {
  KxVehicle t = veh_template(c->type, &rideH[c->type]);
  float g = world_ground(c->x, c->z);
  c->veh = kxv_create(v3(c->x, g + rideH[c->type], c->z), c->ang, v3(VS[c->type].L, 0.25f, VS[c->type].W), VMASS[c->type], &t);
  c->hp = 100;
  return c->veh >= 0;
}
static void car_sync(Car *c) {
  KxVehicle *v = kxv(c->veh);
  if (!v) return;
  KxBody *b = kxp_body(v->body);
  c->prevSpeed = c->speed;
  c->x = b->p.x; c->z = b->p.z;
  c->ang = kxp_yaw(v->body);
  c->speed = v->speed;
  c->steer = v->steer;
}

int car_player(void) { return drive; }

int cars_block(float x, float z, float r) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || i == drive) continue;
    /* prostokąt auta w jego układzie */
    float dx = x - c->x, dz = z - c->z;
    float lx = dx * fwdx(c->ang) + dz * fwdz(c->ang);
    float lz = -dx * fwdz(c->ang) + dz * fwdx(c->ang);
    if (fabsf(lx) < VS[c->type].L + 0.03f + r && fabsf(lz) < VS[c->type].W + 0.02f + r) return 1;
  }
  return 0;
}

static int tile_at(int x, int z) {
  MapDef *m = &S.maps[W.map];
  return (x < 0 || z < 0 || x >= m->w || z >= m->h) ? '#' : m->tiles[z][x];
}

/* ---------------------------------------------------------------- tworzenie */
static void cars_spawn_all(void);
void cars_init_map(void) {
  audio_engine(0, 0);
  ncars = 0;
  drive = -1;
  camInit = 0;
  MapDef *m = &S.maps[W.map];
  /* nowa mapa = nowy świat fizyki: rekwizyty ruchome (kosze, skrzynie, beczki) i auta */
  kxp_reset();
  phys_world_setup();
  city_phys_props();
  if (m->interior) return;
  /* zaparkowane auta z kafli 'c' */
  for (int z = 0; z < m->h; z++)
    for (int x = 0; x < m->w && ncars < MAXCARS; x++) {
      if (m->tiles[z][x] != 'c') continue;
      int near = route_near(x + 0.5f, z + 0.5f, 1.05f); /* nie parkujemy na pasie ruchu */
      for (int j = 0; j < ncars; j++) if (fabsf(cars[j].x - (x + 0.5f)) + fabsf(cars[j].z - (z + 0.5f)) < 2.5f) near = 1;
      if (near) continue;
      Car *c = &cars[ncars++];
      memset(c, 0, sizeof *c);
      c->x = x + 0.5f; c->z = z + 0.5f;
      int alongX = !tile_solid(tile_at(x - 1, z)) && !tile_solid(tile_at(x + 1, z)) && (tile_solid(tile_at(x, z - 1)) || tile_solid(tile_at(x, z + 1)) || tile_at(x, z - 1) == ',' || tile_at(x, z + 1) == ',');
      c->ang = alongX ? ((x * 7 + z) % 2 ? 0 : PI_F) : ((x + z * 3) % 2 ? PI_F / 2 : -PI_F / 2);
      /* zaparkowane: zwykłe auta; na Racine przy trattorii — limuzyna i kabriolet Rodziny */
      static const int PT[6] = {VT_SEDAN, VT_COUPE, VT_SEDAN, VT_PICKUP, VT_VAN, VT_ROADSTER};
      c->type = PT[(x * 7 + z * 13) % 6];
      c->col = (x * 13 + z * 7) % NCOL;
      if (S.nregions && x == 61 && z == 58) { c->type = VT_LIMO; c->col = 0; }
      if (S.nregions && x == 63 && z == 61) { c->type = VT_ROADSTER; c->col = 1; }
      c->alive = 1;
    }
  /* ruch uliczny tylko na dużej mapie miasta */
  if (m->w * m->h < 4000 || !S.nregions) { cars_spawn_all(); return; }
  for (int k = 0; k < 14 && ncars < MAXCARS; k++) {
    int r = k % NROUTES;
    const Route *rt = &ROUTES[r];
    int seg = (k / NROUTES) % rt->n;
    float t = 0.15f + 0.23f * ((k * 7) % 4);
    const float *a = rt->p[seg], *b = rt->p[(seg + 1) % rt->n];
    Car *c = &cars[ncars++];
    memset(c, 0, sizeof *c);
    c->x = a[0] + (b[0] - a[0]) * t; c->z = a[1] + (b[1] - a[1]) * t;
    c->ang = atan2f(-(b[1] - a[1]), b[0] - a[0]);
    c->ai = 1; c->route = r; c->wp = (seg + 1) % rt->n;
    c->col = (k * 5 + 3) % NCOL;
    static const int TT[14] = {VT_SEDAN, VT_TAXI, VT_VAN, VT_COUPE, VT_SEDAN, VT_PICKUP, VT_TAXI, VT_POLICE,
                               VT_SEDAN, VT_LIMO, VT_ROADSTER, VT_VAN, VT_TAXI, VT_COUPE};
    c->type = TT[k];
    c->alive = 1;
    c->speed = 3;
  }
  cars_spawn_all();
}
/* fizyczne pojazdy dla aut z listy (zaparkowane śpią, dopóki ktoś ich nie potrąci) */
static void cars_spawn_all(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!car_spawn_phys(c)) { c->alive = 0; continue; }
    KxVehicle *v = kxv(c->veh);
    if (c->ai) { KxBody *b = kxp_body(v->body); b->v = v3(fwdx(c->ang) * 3, 0, fwdz(c->ang) * 3); }
    else kxp_body(v->body)->sleeping = 1;
  }
}

void cars_build(void) {
  for (int t = 0; t < VT_N; t++) {
    for (int i = 0; i < NCOL; i++) {
      if (VS[t].fixedCol && i > 0) { carMesh[t][i] = carMesh[t][0]; continue; }
      MB b;
      mb_init(&b);
      build_body(&b, t, VS[t].fixedCol ? VS[t].col : COLS[i]);
      carMesh[t][i] = gm_upload(&b);
      mb_free(&b);
    }
    MB w;
    mb_init(&w);
    build_wheel(&w, VS[t].wr);
    wheelMesh[t] = gm_upload(&w);
    mb_free(&w);
  }
}

/* ---------------------------------------------------------------- wsiadanie / wysiadanie */
int cars_near(void) {
  int best = -1;
  float bd = 1.9f;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

int cars_enter(void) {
  int i = cars_near();
  if (i < 0) return 0;
  Car *c = &cars[i];
  if (c->ai) {
    /* kierowca ucieka z auta */
    c->ai = 0;
    ui_toast("Kierowca ucieka w popłochu");
  }
  drive = i;
  enterT = 20;
  c->speed = 0;
  camYaw = c->ang; camOff = 0; camInit = 1;
  sfx_play(SFX_DOOR);
  static int hint;
  if (!hint++) ui_toast("W/S — gaz/hamulec, A/D — skręt, Spacja — ręczny, LPM — klakson, E — wysiądź");
  return 1;
}

static void cars_exit(void) {
  Car *c = &cars[drive];
  if (fabsf(c->speed) > 2.5f) return;
  /* drzwi kierowcy po lewej, potem prawa strona, tył, przód */
  float fx = fwdx(c->ang), fz = fwdz(c->ang);
  float lx = fz, lz = -fx; /* lewo względem przodu */
  float cand[4][2] = {{lx * 0.95f, lz * 0.95f}, {-lx * 0.95f, -lz * 0.95f}, {-fx * 1.6f, -fz * 1.6f}, {fx * 1.6f, fz * 1.6f}};
  for (int k = 0; k < 4; k++) {
    float x = c->x + cand[k][0], z = c->z + cand[k][1];
    if (world_solid_at(x - 0.2f, z - 0.2f) || world_solid_at(x + 0.2f, z + 0.2f) || world_solid_at(x - 0.2f, z + 0.2f) || world_solid_at(x + 0.2f, z - 0.2f)) continue;
    W.px = W.ppx = x; W.pz = W.ppz = z;
    W.yaw = c->ang + PI_F / 2;
    W.pitch = 0;
    c->speed = 0;
    drive = -1;
    sfx_play(SFX_DOOR);
    audio_engine(0, 0);
    return;
  }
}

/* skutki zderzeń z fizyki: dźwięk, wstrząs, uszkodzenia; potrącenia postaci */
static void car_vs_world(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  KxBody *b = v ? kxp_body(v->body) : NULL;
  if (b && b->impact > VMASS[c->type] * 2.2f && c->crashT <= 0) {
    float pd = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    sfx_play_at(SFX_CRIT, pd);
    if (b->impact > VMASS[c->type] * 5.0f) sfx_play_at(SFX_GLASS, pd + 2);
    if (i == drive) gfx_shake((int)fminf(14, b->impact / VMASS[c->type] * 1.4f));
    c->hp -= b->impact / VMASS[c->type] * 2.2f;
    if (c->hp < 0) c->hp = 0;
    c->crashT = 0.35f;
  }
  if (c->crashT > 0) c->crashT -= 1.0f / 60;
  /* przechodnie i wrogowie */
  for (int k = 0; k < W.n; k++) {
    Ent *e = &W.ents[k];
    if (!e->vis || e->dead || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
    float dx = e->x - c->x, dz = e->z - c->z;
    float lx = dx * fwdx(c->ang) + dz * fwdz(c->ang);
    float lz = -dx * fwdz(c->ang) + dz * fwdx(c->ang);
    if (fabsf(lx) > VS[c->type].L + 0.2f || fabsf(lz) > VS[c->type].W + 0.2f) continue;
    if (e->hostile && fabsf(c->speed) > 4.0f && i == drive) {
      combat_damage_ent(e, (int)(fabsf(c->speed) * 25));
      gfx_shake(6);
      if (b) kxp_impulse(v->body, b->p, v3(-fwdx(c->ang) * c->speed * 60, 0, -fwdz(c->ang) * c->speed * 60));
      continue;
    }
    /* odskakuje na bok */
    float side = lz >= 0 ? 1 : -1;
    float px = -fwdz(c->ang) * side, pz = fwdx(c->ang) * side;
    move_circle(&e->x, &e->z, px * 0.12f, pz * 0.12f, 0.2f, e);
  }
  /* przechodnie z życia ulicy: potrącenie przewraca */
  if (fabsf(c->speed) > 1.2f) streetlife_car_hit(c->x, c->z, c->ang, VS[c->type].L, VS[c->type].W, c->speed);
  if (c->hornT > 0) c->hornT--;
}

/* kierowca AI: „pure pursuit” po trasie, w której narożniki zastąpiono łukami o promieniu RC
 * (auto z prawdziwym promieniem skrętu mieści się w skrzyżowaniu); zwalnia przed łukiem */
static void ai_drive(int i) {
  Car *c = &cars[i];
  const Route *rt = &ROUTES[c->route];
  const float *t = rt->p[c->wp], *pv = rt->p[(c->wp + rt->n - 1) % rt->n], *n2 = rt->p[(c->wp + 1) % rt->n];
  float sx = t[0] - pv[0], sz = t[1] - pv[1], sl = sqrtf(sx * sx + sz * sz) + 1e-4f;
  float ux = sx / sl, uz = sz / sl;
  float nx = n2[0] - t[0], nz = n2[1] - t[1], nl = sqrtf(nx * nx + nz * nz) + 1e-4f;
  float wx = nx / nl, wz = nz / nl;
  float along = (c->x - pv[0]) * ux + (c->z - pv[1]) * uz;
  /* łuk: od T1 (RC przed narożnikiem) do T2 (RC za nim), środek C po wewnętrznej stronie */
  float turn = ux * wz - uz * wx; /* znak skrętu: > 0 w prawo (oś z w dół mapy) */
  float RC = turn > 0 ? 3.6f : 3.0f; /* w prawo szerzej — wewnętrzny narożnik chodnika jest tuż przy pasie */
  float th = acosf(CLAMP(ux * wx + uz * wz, -1, 1));
  float t1x = t[0] - ux * RC, t1z = t[1] - uz * RC;
  float px_ = turn > 0 ? -uz : uz, pz_ = turn > 0 ? ux : -ux; /* w stronę środka łuku */
  float cx = t1x + px_ * RC, cz = t1z + pz_ * RC;
  float look = 1.4f + fabsf(c->speed) * 0.25f, s0, ax, az;
  int onArc = along > sl - RC;
  if (onArc) {
    float ax0 = t1x - cx, az0 = t1z - cz, bx = c->x - cx, bz = c->z - cz;
    float phi = atan2f(ax0 * bz - az0 * bx, ax0 * bx + az0 * bz);
    phi = fabsf(phi);
    if (phi >= th * 0.97f) { c->wp = (c->wp + 1) % rt->n; return; }
    s0 = phi * RC;
  } else s0 = along - (sl - RC); /* ujemne: przed łukiem */
  float s1 = s0 + look, arcL = th * RC;
  if (s1 < 0) { ax = t1x + ux * s1; az = t1z + uz * s1; }
  else if (s1 < arcL) {
    float a = s1 / RC, ca = cosf(a), sa = sinf(turn > 0 ? a : -a);
    float rx = t1x - cx, rz = t1z - cz;
    ax = cx + rx * ca - rz * sa; az = cz + rx * sa + rz * ca;
  } else { float r = s1 - arcL; ax = t[0] + wx * (RC + r); az = t[1] + wz * (RC + r); }
  float want = atan2f(-(az - c->z), ax - c->x);
  float da = wrap_pi(want - c->ang);
  float Ld = sqrtf((ax - c->x) * (ax - c->x) + (az - c->z) * (az - c->z)) + 0.1f;
  float wb = VS[c->type].wfx - VS[c->type].wrx;
  float delta = atanf(2 * wb * sinf(da) / Ld);
  KxVehicle *vv = kxv(c->veh);
  float maxS = (vv ? vv->maxSteer : 0.6f) / (1.0f + fabsf(c->speed) * 0.09f);
  float steer = CLAMP(delta / maxS, -1, 1);
  /* prędkość: na łuku i tuż przed nim wolno */
  float target = 5.5f;
  if (onArc) target = 2.6f;
  else if (-s0 < 8.0f) target = fminf(target, 2.6f + -s0 * 0.45f);
  if (fabsf(da) > 0.7f) target = fminf(target, 2.0f);
  /* zakleszczenie (np. o krawężnik po zderzeniu): cofnij z odwrotnym skrętem */
  if (c->avoidT < 0) {
    c->avoidT += 1.0f / 60;
    KxVehicle *v = kxv(c->veh);
    if (v) { v->throttle = -0.7f; v->brakeIn = 0; v->steerIn = -steer; v->handbrake = 0; }
    return;
  }
  /* przeszkoda z przodu: auto, gracz, przechodzień */
  float fx = fwdx(c->ang), fz = fwdz(c->ang);
  int block = 0;
  if (c->avoidT > 0) { c->avoidT -= 1.0f / 60; steer = CLAMP(steer + (c->avoidT > 1.2f ? 0.55f : -0.45f), -1, 1); target = 2.2f; }
  for (int j = 0; j < ncars && !block; j++) {
    if (j == i || !cars[j].alive) continue;
    if (c->avoidT > 0 && !cars[j].ai) continue;
    float ox = cars[j].x - c->x, oz = cars[j].z - c->z;
    float ahead = ox * fx + oz * fz, side = fabsf(-ox * fz + oz * fx);
    if (ahead <= 0 || ahead > 3.6f || side > 1.0f) continue;
    /* jadący poprzecznie (skrzyżowanie): pierwszeństwo wg kolejności, żeby nie było zakleszczeń;
     * z naprzeciwka: tylko gdy naprawdę na kursie kolizyjnym */
    float hd = fabsf(wrap_pi(cars[j].ang - c->ang));
    int moving = fabsf(cars[j].speed) > 0.4f;
    if (cars[j].ai && moving && hd > 0.6f && hd < 2.5f && j > i && ahead > 1.2f) continue;
    if (cars[j].ai && moving && hd >= 2.5f && (side > 0.55f || ahead > 2.2f)) continue;
    block = 1;
  }
  if (drive < 0) {
    float ox = W.px - c->x, oz = W.pz - c->z;
    float ahead = ox * fx + oz * fz, side = fabsf(-ox * fz + oz * fx);
    if (ahead > 0 && ahead < 3.0f && side < 0.9f) block = 2;
  }
  for (int k = 0; k < W.n && !block; k++) {
    Ent *e = &W.ents[k];
    if (!e->vis || e->dead || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
    float ox = e->x - c->x, oz = e->z - c->z;
    float ahead = ox * fx + oz * fz, side = fabsf(-ox * fz + oz * fx);
    if (ahead > 0 && ahead < 2.6f && side < 0.8f) block = 1;
  }
  float thr;
  if (block) {
    thr = c->speed > 0.1f ? -1 : 0;
    if (block == 1 && c->stuckT > 200 && c->avoidT <= 0) { c->avoidT = 2.4f; c->stuckT = 0; }
    if (++c->stuckT > 150 && c->hornT <= 0) {
      float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
      if (d < 14) sfx_play_at(SFX_HORN, d + 4);
      c->hornT = 240;
    }
  } else {
    c->stuckT = 0;
    float e = target - c->speed;
    thr = e > 0 ? fminf(1, e * 0.8f + 0.25f) : (e < -0.4f ? fmaxf(-1, e * 0.9f) : 0);
    /* gaz, a auto stoi: zakleszczone */
    if (thr > 0.5f && fabsf(c->speed) < 0.25f) { if ((c->stallT += 1.0f / 60) > 1.6f) { c->avoidT = -1.3f; c->stallT = 0; } }
    else c->stallT = 0;
  }
  KxVehicle *v = kxv(c->veh);
  if (v) { v->throttle = thr; v->brakeIn = block ? 1.0f : 0.0f; v->steerIn = steer; v->handbrake = 0; }
}

void cars_update(void) {
  float dt = 1.0f / 60;
  float grip = S.maps[W.map].interior ? 1.0f : 1.0f - 0.28f * g_rainK; /* mokra jezdnia: mniej przyczepności */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    KxVehicle *v = kxv(c->veh);
    if (!v) continue;
    v->gripScale = grip;
    int dead = c->hp <= 0; /* rozbity silnik: auto toczy się, ale nie jedzie */
    if (i == drive) {
      int ctl = !script_blocking() && !W.trans;
      float thr = 0, st = 0;
      v->handbrake = 0; v->brakeIn = 0;
      if (ctl) {
        if (in.held[BTN_UP]) thr += 1;
        if (in.held[BTN_DOWN]) thr -= 1;
        if (in.held[BTN_SL] || in.held[BTN_LEFT]) st += 1;
        if (in.held[BTN_SR] || in.held[BTN_RIGHT]) st -= 1;
        if (in.held[BTN_JUMP]) v->handbrake = 1;
        if (in.pressed[BTN_FIRE]) sfx_play(SFX_HORN);
        if (enterT > 0) enterT--;
        else if (in.pressed[BTN_A] && fabsf(c->speed) < 2.5f) { v->throttle = 0; v->brakeIn = 1; cars_exit(); continue; }
      } else { thr = 0; v->brakeIn = 1; }
      v->throttle = dead ? 0 : thr; v->steerIn = st;
    } else if (c->ai) {
      ai_drive(i);
      if (dead) v->throttle = 0;
    } else {
      v->throttle = 0; v->steerIn = 0; v->brakeIn = 0.4f; v->handbrake = 1; /* zaparkowane: na ręcznym */
    }
  }
  kxp_step(dt);
  if (getenv("KX_PHYSDBG") && drive >= 0) {
    KxVehicle *v = kxv(cars[drive].veh); KxBody *b = kxp_body(v->body);
    fprintf(stderr, "fiz z=%.2f y=%.3f v=%.2f thr=%.1f imp=%.0f stat=%d g=%d%d%d%d comp=%.3f %.3f slip=%.2f ground=%.2f\n", b->p.z, b->p.y, v->speed, v->throttle, b->impact, b->hitStatic, v->ground[0], v->ground[1], v->ground[2], v->ground[3], v->compress[0], v->compress[2], v->slip[2], world_ground(b->p.x, b->p.z));
  }
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    car_sync(c);
    car_vs_world(i);
    KxVehicle *v = kxv(c->veh);
    if (v) c->wheelT = v->spin[2];
    if (i == drive) {
      W.ppx = W.px; W.ppz = W.pz;
      W.px = c->x; W.pz = c->z;
      audio_engine(v ? v->rpm * (c->hp > 0 ? 1.0f : 0.0f) : 0, 1);
      /* kamera: kierunek auta z opóźnieniem + odchylenie myszą */
      camOff -= in.mdx * 0.004f;
      if (fabsf(in.mdx) < 0.01f) camT += dt; else camT = 0;
      if (camT > 1.2f) camOff *= 0.94f;
      camOff = CLAMP(camOff, -2.6f, 2.6f);
      float target = c->ang + (c->speed < -0.5f ? PI_F : 0);
      if (!camInit) { camYaw = target; camInit = 1; }
      camYaw += wrap_pi(target - camYaw) * fminf(1, 3.2f * dt);
    }
  }
  kxp_clear_impacts();
}

/* kamera zza auta; zwraca 1, gdy gracz prowadzi */
static float camY;
int cars_camera(RCam *cam, float alpha) {
  if (drive < 0) return 0;
  Car *c = &cars[drive];
  (void)alpha;
  float yaw = camYaw + camOff;
  float fx = fwdx(yaw), fz = fwdz(yaw);
  float want = 3.6f + fminf(1.4f, fabsf(c->speed) * 0.1f);
  /* kamera nie wchodzi w ściany */
  float d = 1.0f;
  for (; d < want; d += 0.2f)
    if (world_solid_at(c->x - fx * d, c->z - fz * d)) { d -= 0.3f; break; }
  camDist += (d - camDist) * 0.2f;
  if (camDist > d) camDist = d;
  /* wysokość z nadwozia (krawężniki, podskoki) — wygładzona, żeby kamera nie trzęsła się z zawieszeniem */
  KxVehicle *v = kxv(c->veh);
  float by = v ? kxp_body(v->body)->p.y - rideH[c->type] : 0;
  camY += (by - camY) * 0.12f;
  if (fabsf(by - camY) > 1.5f) camY = by;
  float tx = c->x, ty = camY + 0.62f, tz = c->z;
  float px = c->x - fx * camDist, py = camY + 1.25f + camDist * 0.08f, pz = c->z - fz * camDist;
  cam->pos = v3(px, py, pz);
  cam->yaw = atan2f(tx - px, tz - pz);
  float hd = sqrtf((tx - px) * (tx - px) + (tz - pz) * (tz - pz));
  cam->pitch = atan2f(ty - py, hd);
  cam->fov = (float)g_cfg.fov + fminf(10, fabsf(c->speed) * 0.7f);
  if (getenv("KX_CAR")) fprintf(stderr, "auto %.2f %.2f ang %.2f v %.2f | kam %.2f %.2f yaw %.2f\n", c->x, c->z, c->ang, c->speed, px, pz, cam->yaw);
  return 1;
}

void cars_lights(int night) {
  /* reflektory: auto gracza i najbliższe auta AI */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || (!c->ai && i != drive)) continue;
    float d = fabsf(c->x - W.px) + fabsf(c->z - W.pz);
    if (i != drive && d > 30) continue;
    float fx = fwdx(c->ang), fz = fwdz(c->ang);
    float k = night ? 1.0f : 0.25f, L = VS[c->type].L;
    /* reflektory jako światło stożkowe skierowane w jezdnię przed autem */
    if (i == drive || d < 16) r_spot(c->x + fx * (L + 0.1f), 0.62f, c->z + fz * (L + 0.1f), fx, -0.16f, fz, 0.8f, 1.7f * k, 1.55f * k, 1.2f * k, 9.0f);
  }
}

void cars_draw(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float d2 = (c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz);
    if (d2 > 90 * 90) continue;
    if (!r_visible_sphere(c->x, 0.6f, c->z, 1.8f)) continue;
    const VSpec *vs = &VS[c->type];
    KxVehicle *v = kxv(c->veh);
    if (!v) continue;
    /* nadwozie: pełna orientacja bryły (przechył, nurkowanie, dachowanie wynikają z fizyki) */
    M4 bm = kxp_matrix(v->body);
    M4 body = m4_mul(bm, m4_translate(0, -rideH[c->type], 0));
    r_draw(&carMesh[c->type][c->col], &body, 0);
    /* koła: na ugiętym zawieszeniu, obrót z prędkości, przednie skręcają */
    if (d2 < 45 * 45)
      for (int w = 0; w < 4; w++) {
        V3 m = v->mount[w];
        float wy = m.y - (v->rest - v->compress[w]);
        if (!v->ground[w]) wy = m.y - v->rest;
        float st = w < 2 ? v->steer : 0;
        M4 wm = m4_mul(bm, m4_mul(m4_translate(m.x, wy, m.z + (m.z > 0 ? 0.02f : -0.02f)), m4_mul(m4_roty(st), m4_rotz(-v->spin[w]))));
        r_draw(&wheelMesh[c->type], &wm, 0);
      }
    /* uszkodzony silnik dymi */
    if (c->hp < 45 && d2 < 40 * 40) {
      float ph = fmodf(g_time * 0.9f + i * 0.37f, 1.0f), k = c->hp <= 0 ? 0.12f : 0.4f;
      V3 hp = kxp_to_world(v->body, v3(vs->L * 0.7f, 0.25f + ph * 0.6f, 0));
      r_puff(hp.x, hp.y, hp.z, 0.15f + ph * 0.45f, k, k, k * 0.95f, 0.35f * (1 - ph));
    }
    if (c->ai || i == drive) {
      float fx = fwdx(c->ang), fz = fwdz(c->ang), lx = fz, lz = -fx;
      for (int s = -1; s <= 1; s += 2) {
        r_glow(c->x + fx * (vs->L + 0.12f) + lx * 0.3f * s, 0.5f, c->z + fz * (vs->L + 0.12f) + lz * 0.3f * s, 0.2f, 0.75f, 0.68f, 0.5f);
        r_glow(c->x - fx * (vs->L + 0.1f) + lx * 0.32f * s, 0.42f, c->z - fz * (vs->L + 0.1f) + lz * 0.32f * s, 0.12f, 0.8f, 0.07f, 0.04f);
      }
      if (c->type == VT_POLICE) { /* koguty: czerwono-niebieskie błyski */
        float ph = fmodf(g_time * 3 + i, 1.0f);
        r_glow(c->x - fx * 0.1f, 0.96f, c->z - fz * 0.1f, 0.5f, ph < 0.5f ? 1.6f : 0.1f, 0.1f, ph < 0.5f ? 0.1f : 1.8f);
      }
      if (c->type == VT_TAXI) r_glow(c->x - fx * 0.16f, 0.92f, c->z - fz * 0.16f, 0.3f, 0.8f, 0.6f, 0.2f);
      /* spaliny przy ruszaniu i na zimno */
      if (fabsf(c->speed) > 0.3f && d2 < 30 * 30) {
        float ph = fmodf(g_time * 1.6f + i * 0.3f, 1.0f);
        r_puff(c->x - fx * (vs->L + 0.15f + ph * 0.6f), 0.18f + ph * 0.25f, c->z - fz * (vs->L + 0.15f + ph * 0.6f), 0.12f + ph * 0.25f, 0.35f, 0.34f, 0.33f, 0.18f * (1 - ph));
      }
    }
  }
}

/* test: wszystkie typy aut w rzędzie przed graczem */
void cars_showcase(void) {
  for (int i = 0; i < ncars; i++) kxv_remove(cars[i].veh);
  ncars = 0;
  for (int t = 0; t < VT_N; t++) {
    Car *c = &cars[ncars++];
    memset(c, 0, sizeof *c);
    c->x = W.px + 3.0f + t * 2.4f; c->z = W.pz + (t & 1 ? 1.1f : -1.1f);
    c->ang = (t & 1) ? 2.3f : 0.85f; /* ukośnie, widok 3/4 */ c->type = t; c->col = (t * 3) % NCOL; c->alive = 1;
  }
  cars_spawn_all();
}

/* prędkościomierz (mph) */
void cars_debug(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    KxVehicle *v = kxv(c->veh);
    if (!c->alive || !v || (i != drive && !c->ai)) continue;
    KxBody *b = kxp_body(v->body);
    V3 up = kxp_dir(v->body, v3(0, 1, 0));
    printf("[auto %d%s thr=%.1f br=%.1f st=%.1f hb=%.0f sl=%d wp=%d] %.2f,%.2f,%.2f ang=%.2f v=%.2f bieg=%d obr=%.2f przechył=%.1f° ugięcie=%.3f/%.3f/%.3f/%.3f poślizg=%.2f hp=%.0f\n", i, i == drive ? " GRACZ" : "", v->throttle, v->brakeIn, v->steerIn, v->handbrake, kxp_body(v->body)->sleeping, c->wp,
           b->p.x, b->p.y, b->p.z, c->ang, c->speed, v->gear, v->rpm, acosf(fminf(1, up.y)) * 57.3f, v->compress[0], v->compress[1], v->compress[2], v->compress[3], v->slip[2], c->hp);
    if (i != drive && !getenv("KX_ALLCARS")) break;
  }
}
void cars_hud(void) {
  if (drive < 0) return;
  Car *c = &cars[drive];
  float mph = fabsf(c->speed) * 1.9f * 2.237f;
  float x = UI_W - 270, y = UI_H - 110, w = 240, h = 80;
  d2_shadow(x, y, w, h, 12, 12, 0x80000000);
  d2_rrect(x, y, w, h, 12, 0xD0121016);
  d2_rrect_line(x, y, w, h, 12, 1.5f, 0xA0E8B84A);
  char b[32];
  snprintf(b, sizeof b, "%d", (int)(mph + 0.5f));
  d2_text_sh(FONT_SERIF, 46, x + 22, y + 12, b, UI_CREAM);
  d2_text(FONT_BOLD, 16, x + 120, y + 22, "MPH", UI_GOLD);
  d2_text(FONT_SANS, 14, x + 120, y + 46, c->speed < -0.3f ? "wsteczny" : VS[c->type].name, UI_GREY);
  /* pasek */
  d2_rrect(x + 16, y + h - 12, w - 32, 4, 2, 0x50FFFFFF);
  d2_rrect(x + 16, y + h - 12, (w - 32) * fminf(1, mph / 60), 4, 2, UI_GOLD);
}
