/* Samochody: realistyczna fizyka (silnik: kx_phys — zawieszenie, opony z poślizgiem, zderzenia),
 * kamera zza auta, zaparkowane auta do „pożyczenia”, ruch uliczny po grafie ulic miasta (światła,
 * pierwszeństwo, autostrada); auta istnieją tylko w okolicy gracza.
 * Jednostki: 1 kafel ≈ 1,9 m, prędkość w kaflach/s, masa w kg. Model auta ma przód w +x. */
#include "kx_nav.h"
#include "kx_weather.h"
extern KxWeather g_wx;
#include "engine.h"
#include "kx_prof.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include <math.h>
int city_tile(int x, int z);

#define MAXCARS 56
#define NCOL 8
typedef struct {
  float x, y, z, ang, speed, steer, /* y: wysokość kół (wiadukt, wzgórza) */
        wheelT, lean, pitch, prevSpeed;
  int type, col, alive, ai;
  /* ruch uliczny (AI): odcinek grafu ulic i kierunek, następny odcinek, pas, droga wzdłuż odcinka, postęp łuku */
  int e, dir, ne, nd, lane, nlane, turn;
  float s, q;
  int park, keep;     /* zaparkowane: indeks miejsca + 1; keep = nie usuwaj (auto gracza) */
  int stuckT, hornT;
  float crashT, avoidT, stallT; float creepT;
  int misHold;                   /* auto fabularne czeka, aż gracz ruszy */
  int wedgeT;                    /* klatki bez ruchu mimo gazu */
  int veh;            /* pojazd w fizyce (kx_phys) */
  float hp, smokeT;   /* stan techniczny 0..100 (zderzenia), dym z silnika */
  int own, show;      /* 0 cudze, 1 własne, 2 kradzione; show = eksponat w salonie (nie wsiadasz) */
  int cop, relocT, idleT, tryN; float tryT;    /* radiowóz: 1 pościg, 2 stoi (policjanci na zewnątrz); po zgubieniu trasy szuka ulicy */
  float yield;        /* zjazd na bok przed syreną / wyprzedzanie: przesunięcie toru w prawo */
  int mis, misDone;   /* auto z misji: 1 jedzie spokojnie do celu, 2 ucieka; misDone = dojechało */
  float misV;         /* mnożnik prędkości */
} Car;

static Car cars[MAXCARS];
static int ncars, drive = -1, enterT;
static GMesh carMesh[8][NCOL], wheelMesh[8];
static float camYaw, camOff, camDist = 3.6f, camT;
static int camInit;

static const uint32_t COLS[NCOL] = {0xFF1C1E24, 0xFF5A1C22, 0xFF2A4A34, 0xFF2C3A5A, 0xFF8A7A5A, 0xFF3A2E26, 0xFFB8AC90, 0xFF6A6E74};

/* ---------------------------------------------------------------- typy pojazdów */
typedef struct {
  const char *name;
  float L, W;          /* połowa długości i szerokości nadwozia */
  float wr, wfx, wrx;  /* promień koła, oś przednia i tylna (x) */
  float vmax, accel, grip; /* prędkość max (kafle/s), przyspieszenie, przyczepność skrętu */
  int fixedCol;        /* 0 = kolor z palety */
  uint32_t col;
} VSpec;
const int VPRICE[VT_N] = {450, 620, 1400, 2600, 380, 0, 700, 520};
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

/* ---------------------------------------------------------------- pomocnicze */
static float fwdx(float a) { return cosf(a); }
static float fwdz(float a) { return -sinf(a); }
static float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }

/* ---------------------------------------------------------------- fizyka (kx_phys) */
#define GRAV 5.16f /* 9,81 m/s² w kaflach (1 kafel ≈ 1,9 m) */
static const float VMASS[VT_N] = {1400, 1250, 1100, 2300, 1450, 1550, 1900, 1650};
static float phys_ground(void *ctx, float x, float y, float z) { (void)ctx; return world_ground_at(x, y, z); }
static int phys_level(void *ctx, float x, float y, float z) { (void)ctx; return town_level(x, y, z); }
static int phys_barrier(void *ctx, V3 p, V3 *n, float *depth) {
  (void)ctx;
  n->y = 0;
  return town_barrier(p.x, p.y, p.z, 0, &n->x, &n->z, depth);
}
static int phys_solid(void *ctx, int ix, int iz) { (void)ctx; return tile_move_solid(city_tile(ix, iz)); }
static void phys_world_setup(void) {
  KxPhysWorld *w = kxp_world();
  w->gravity = v3(0, -GRAV, 0);
  w->ground = phys_ground; w->solid = phys_solid; w->level = phys_level; w->barrier = phys_barrier; w->ctx = NULL;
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
  v.maxSteer = 0.80f * CLAMP((vs->wfx - vs->wrx) / 1.24f, 1.0f, 1.22f); v.steerFade = 0.16f; /* ciasne ulice: mały promień przy parkowaniu, spokojnie przy prędkości */ v.rollRes = m * 0.012f; v.assist = 0.75f;
  /* wysokość środka nadwozia nad ziemią w spoczynku: koło + zawieszenie ugięte pod ciężarem */
  *rideH = -(my - (v.rest - comp)) + vs->wr;
  return v;
}
static float rideH[VT_N];
static int car_spawn_phys(Car *c) {
  KxVehicle t = veh_template(c->type, &rideH[c->type]);
  float g = world_ground_at(c->x, c->y, c->z);
  c->veh = kxv_create(v3(c->x, g + rideH[c->type], c->z), c->ang, v3(VS[c->type].L, 0.25f, VS[c->type].W), VMASS[c->type], &t);
  c->hp = 100;
  return c->veh >= 0;
}
static void car_sync(Car *c) {
  KxVehicle *v = kxv(c->veh);
  if (!v) return;
  KxBody *b = kxp_body(v->body);
  c->prevSpeed = c->speed;
  c->x = b->p.x; c->z = b->p.z; c->y = b->p.y - rideH[c->type];
  c->ang = kxp_yaw(v->body);
  c->speed = v->speed;
  c->steer = v->steer;
}

int car_player(void) { return drive; }

/* postać w obrysie auta (najechało albo podjechało w korku): wypchnij najkrótszą drogą na zewnątrz */
int cars_push_out(float *x, float *z, float gy, float r) {
  int any = 0;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || i == drive || fabsf(c->y - gy) > 1.0f) continue;
    float dx = *x - c->x, dz = *z - c->z, fx = fwdx(c->ang), fz = fwdz(c->ang), a = VS[c->type].L + r + 0.04f, b = VS[c->type].W + r + 0.03f;
    if (dx * dx + dz * dz > (a + b) * (a + b)) continue;
    float l = dx * fx + dz * fz, s = -dx * fz + dz * fx;
    if (fabsf(l) >= a || fabsf(s) >= b) continue;
    float pl = a - fabsf(l), ps = b - fabsf(s), step = 0.06f; /* płynnie, bez teleportu */
    if (ps < pl) { float k = (s >= 0 ? 1 : -1) * fminf(step, ps + 0.005f); *x += -fz * k; *z += fx * k; }
    else { float k = (l >= 0 ? 1 : -1) * fminf(step, pl + 0.005f); *x += fx * k; *z += fz * k; }
    any = 1;
  }
  return any;
}
int cars_block(float x, float z, float r) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || i == drive || fabsf(c->y - W.gy) > 1) continue;
    /* prostokąt auta w jego układzie */
    float dx = x - c->x, dz = z - c->z;
    float lx = dx * fwdx(c->ang) + dz * fwdz(c->ang);
    float lz = -dx * fwdz(c->ang) + dz * fwdx(c->ang);
    if (fabsf(lx) < VS[c->type].L + 0.03f + r && fabsf(lz) < VS[c->type].W + 0.02f + r) return 1;
  }
  return 0;
}

/* ---------------------------------------------------------------- graf ulic: pasy, łuki, światła */
static const CityDef *Gr;
static float edgeL[CM_EDGE];
static float edge_len(int e) { return edgeL[e]; }
static int lanes_of(char t) { return t == 'B' || t == 'H' ? 2 : 1; }
static float lane_off(char t, int l) {
  switch (t) { case 'B': return l ? 2.5f : 0.9f; case 'H': return l ? 2.6f : 0.95f; case 'M': return 0.8f; case 'R': return 0.8f; default: return 0.75f; }
}
static float lane_speed(char t, int l) { switch (t) { case 'H': return l ? 9.0f : 11.0f; case 'B': return 7.2f; case 'M': return 6.2f; case 'R': return 6.0f; default: return 4.8f; } }
/* punkt osi odcinka w odległości s od początku jazdy (dir 0: a→b, 1: b→a) z kierunkiem */
static void edge_pt(int e, int dir, float s, float *x, float *y, float *z, float *dx, float *dz) {
  const CEdge *E = &Gr->edge[e];
  if (E->path >= 0) {
    float L = edgeL[e];
    town_path_pt(E->path, dir ? L - s : s, x, y, z, dx, dz);
    if (dir) { *dx = -*dx; *dz = -*dz; }
    if (s < 0 || s > L) { float o = s < 0 ? s : s - L; *x += *dx * o; *z += *dz * o; }
    return;
  }
  const CNode *A = &Gr->node[dir ? E->b : E->a], *B = &Gr->node[dir ? E->a : E->b];
  float L = edgeL[e];
  *dx = (B->x - A->x) / L; *dz = (B->z - A->z) / L;
  *x = A->x + *dx * s; *z = A->z + *dz * s; *y = 0;
}
static void lane_pt(int e, int dir, int lane, float s, float *x, float *y, float *z) {
  float dx, dz, o = lane_off(Gr->edge[e].typ, lane);
  edge_pt(e, dir, s, x, y, z, &dx, &dz);
  *x += -dz * o; *z += dx * o;
}
static int edge_end(int e, int dir) { return dir ? Gr->edge[e].a : Gr->edge[e].b; }
static short nodeE[CM_NODE][6]; static u8 nodeN[CM_NODE];
static struct { short car, ban; int t, banT; } nodeLock[CM_NODE]; /* ban: kto przetrzymał skrzyżowanie, ustępuje innym */
typedef struct { float p0[2], p1[2], p2[2], sT, s0, len; int straight, right; } Turn; /* łuk przez skrzyżowanie (krzywa Béziera) */
static void turn_make(const Car *c, Turn *T) {
  float x, y, z, ux, uz, vx, vz, L = edge_len(c->e);
  edge_pt(c->e, c->dir, L, &x, &y, &z, &ux, &uz);
  float X = x, Z = z;
  edge_pt(c->ne, c->nd, 0, &x, &y, &z, &vx, &vz);
  float o1 = lane_off(Gr->edge[c->e].typ, c->lane), o2 = lane_off(Gr->edge[c->ne].typ, c->nlane);
  float cr = ux * vz - uz * vx, dt = ux * vx + uz * vz;
  T->straight = dt > 0 && fabsf(cr) < 0.35f;
  T->right = !T->straight && cr > 0.2f;
  if (T->straight || fabsf(cr) < 0.2f) {
    float R = dt > 0 ? 3.0f : 2.5f;
    T->p0[0] = X - ux * R - uz * o1; T->p0[1] = Z - uz * R + ux * o1;
    T->p2[0] = X + vx * R - vz * o2; T->p2[1] = Z + vz * R + vx * o2;
    T->p1[0] = dt > 0 ? (T->p0[0] + T->p2[0]) * 0.5f : X + ux * 2.5f; T->p1[1] = dt > 0 ? (T->p0[1] + T->p2[1]) * 0.5f : Z + uz * 2.5f;
    T->sT = L - R; T->s0 = R;
  } else {
    /* przecięcie osi pasów: A + u*t1 = B + v*t2 */
    float ax = X - uz * o1, az = Z + ux * o1, bx = X - vz * o2, bz = Z + vx * o2, wx = bx - ax, wz = bz - az;
    float t1 = (wx * vz - wz * vx) / cr, t2 = (wx * uz - wz * ux) / cr, R = cr > 0 ? 2.35f : 3.0f; /* w prawo ciaśniej, żeby nie ścinać rogu chodnika */
    T->p1[0] = ax + ux * t1; T->p1[1] = az + uz * t1;
    T->p0[0] = T->p1[0] - ux * R; T->p0[1] = T->p1[1] - uz * R;
    T->p2[0] = T->p1[0] + vx * R; T->p2[1] = T->p1[1] + vz * R;
    T->sT = L + t1 - R; T->s0 = t2 + R;
  }
  float px = T->p0[0], pz = T->p0[1];
  T->len = 0;
  for (int k = 1; k <= 8; k++) { float t = k / 8.0f, u = 1 - t, qx = u * u * T->p0[0] + 2 * u * t * T->p1[0] + t * t * T->p2[0], qz = u * u * T->p0[1] + 2 * u * t * T->p1[1] + t * t * T->p2[1]; T->len += sqrtf((qx - px) * (qx - px) + (qz - pz) * (qz - pz)); px = qx; pz = qz; }
}
/* punkt trasy w odległości d przed autem (odcinek → łuk → następny odcinek) */
static void route_pt(const Car *c, const Turn *T, float d, float *x, float *y, float *z) {
  float r;
  if (!c->turn) {
    if (c->s + d <= T->sT) { lane_pt(c->e, c->dir, c->lane, c->s + d, x, y, z); return; }
    r = c->s + d - T->sT;
  } else r = c->q * T->len + d;
  if (r <= T->len) {
    float t = r / T->len, u = 1 - t;
    *x = u * u * T->p0[0] + 2 * u * t * T->p1[0] + t * t * T->p2[0]; *z = u * u * T->p0[1] + 2 * u * t * T->p1[1] + t * t * T->p2[1]; *y = c->y;
    return;
  }
  lane_pt(c->ne, c->nd, c->nlane, T->s0 + r - T->len, x, y, z);
}
/* ---- pościg: odległości po ulicach od miejsca, gdzie ostatnio widziano gracza */
static float nodeDist[CM_NODE], chX, chY, chZ, chS;
static int chE = -1, chT = -9999, copWant;
static int graph_nearest(float x, float y, float z, int *E, float *S) {
  float best = 1e9f;
  *E = -1;
  for (int e = 0; e < Gr->nedge; e++) {
    float L = edgeL[e], step = Gr->edge[e].path >= 0 ? 2.0f : fmaxf(L, 0.1f), qx, qy, qz, dx, dz;
    for (float s0 = 0; s0 < L; s0 += step) {
      edge_pt(e, 0, s0, &qx, &qy, &qz, &dx, &dz);
      float t = CLAMP((x - qx) * dx + (z - qz) * dz, 0, fminf(step, L - s0)), ex = qx + dx * t - x, ez = qz + dz * t - z;
      float d = ex * ex + ez * ez + (fabsf(qy - y) > 1.5f ? 900 : 0); /* droga na innym poziomie (estakada) tylko w ostateczności */
      if (d < best) { best = d; *E = e; *S = s0 + t; }
    }
  }
  return *E >= 0;
}
static void chase_dist(void) {
  if (W.time - chT < 20 && W.time >= chT) return;
  chT = W.time;
  if (!graph_nearest(chX, chY, chZ, &chE, &chS)) return;
  kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, chE, chS, nodeDist);
}
/* cele jazdy: 0 — auto fabularne, 1 — autopilot auta gracza (test); osobne pola odległości po sieci ulic */
static float misDist_[2][CM_NODE], misS_[2], pilotV;
static int misE_[2] = {-1, -1}, pilotDone;
#define MSLOT(c) ((c) == &cars[0] + drive)
static int mis_route_next(Car *c, int n) {
  int q = MSLOT(c), misE = misE_[q];
  float misS = misS_[q], *misDist = misDist_[q];
  float bw = 1e9f;
  int best = -1;
  for (int k = 0; k < nodeN[n]; k++) {
    int e = nodeE[n][k], d = Gr->edge[e].a == n ? 0 : 1;
    float w = e == misE ? (d ? edgeL[e] - misS : misS) : edgeL[e] + misDist[edge_end(e, d)];
    if (e == c->e) w += 200;
    if (w < bw) { bw = w; best = k; }
  }
  return best;
}
static int cop_route_next(Car *c, int n) { /* najkrótsza droga do celu pościgu */
  float bw = 1e9f;
  int best = -1;
  for (int k = 0; k < nodeN[n]; k++) {
    int e = nodeE[n][k], d = Gr->edge[e].a == n ? 0 : 1;
    float w = e == chE ? (d ? edgeL[e] - chS : chS) : edgeL[e] + nodeDist[edge_end(e, d)];
    if (e == c->e) w += 60;
    if (w < bw) { bw = w; best = k; }
  }
  return best;
}
static void route_next(Car *c) { /* wybór dalszej drogi na końcu odcinka */
  int n = edge_end(c->e, c->dir), best = -1;
  float x, y, z, ux, uz, vx, vz, bw = -1;
  edge_pt(c->e, c->dir, edge_len(c->e), &x, &y, &z, &ux, &uz);
  for (int k = 0; k < nodeN[n]; k++) {
    int e = nodeE[n][k];
    if (e == c->e && nodeN[n] > 1) continue;
    int d = Gr->edge[e].a == n ? 0 : 1;
    if (nodeN[edge_end(e, d)] < 2 && nodeN[n] > 2) continue; /* nie w ślepe zakończenie ulicy */
    edge_pt(e, d, 0, &x, &y, &z, &vx, &vz);
    float dt = ux * vx + uz * vz, w = (dt > 0.5f ? 1.6f : dt < -0.7f ? 0.1f : 0.8f) * (0.2f + (rand() % 1000) / 1000.0f) * (Gr->edge[e].typ == 'H' ? 1.5f : Gr->edge[e].typ == 'R' ? 0.4f : 1);
    if (w > bw) { bw = w; best = k; }
  }
  if (c->cop) { int k = cop_route_next(c, n); if (k >= 0) best = k; }
  else if (c->mis || (pilotV > 0 && MSLOT(c))) { int k = mis_route_next(c, n); if (k >= 0) best = k; }
  if (c == &cars[drive >= 0 ? drive : 0] && drive >= 0 && pilotV > 0) /* autopilot w pościgu: na tym samym odcinku skręca tam, gdzie ścigany */
    for (int j = 0; j < ncars; j++) if (cars[j].alive && cars[j].mis && j != drive && cars[j].e == c->e && cars[j].dir == c->dir) for (int k = 0; k < nodeN[n]; k++) if (nodeE[n][k] == cars[j].ne && cars[j].ne != c->e) best = k;
  c->ne = best >= 0 ? nodeE[n][best] : c->e;
  c->nd = Gr->edge[c->ne].a == n ? 0 : 1;
  if (c->ne == c->e) c->nd = !c->dir;
  int nl = lanes_of(Gr->edge[c->ne].typ);
  c->nlane = nl > 1 ? (lanes_of(Gr->edge[c->e].typ) > 1 ? c->lane : rand() % nl) : 0;
}

/* ---------------------------------------------------------------- tworzenie */
static const int PARKT[8] = {VT_SEDAN, VT_COUPE, VT_SEDAN, VT_PICKUP, VT_VAN, VT_ROADSTER, VT_SEDAN, VT_COUPE};
static const int TRAFT[16] = {VT_SEDAN, VT_TAXI, VT_VAN, VT_COUPE, VT_SEDAN, VT_PICKUP, VT_TAXI, VT_POLICE, VT_SEDAN, VT_LIMO, VT_ROADSTER, VT_VAN, VT_TAXI, VT_COUPE, VT_SEDAN, VT_PICKUP};
#define MAXPARK 260
static struct { float x, z, ang; u8 type, col, taken; } parks[MAXPARK];
static int nparks;
#define MAXCAND 2600
static struct { short e; u8 dir; float s; float x, y, z; } cand[MAXCAND]; /* punkty pojawiania się ruchu */
static int ncand, aiTarget = 20;

static Car *car_new(void) {
  int i = 0;
  while (i < ncars && cars[i].alive) i++;
  if (i >= MAXCARS) return NULL;
  if (i == ncars) ncars++;
  memset(&cars[i], 0, sizeof(Car));
  cars[i].veh = -1;
  return &cars[i];
}
static void car_drop(int i) {
  if (cars[i].park) parks[cars[i].park - 1].taken = 0;
  if (cars[i].veh >= 0) kxv_remove(cars[i].veh);
  cars[i].alive = 0; cars[i].veh = -1;
  while (ncars > 0 && !cars[ncars - 1].alive) ncars--;
}
static int near_car(float x, float z, float r, int skip) {
  for (int j = 0; j < ncars; j++) if (j != skip && cars[j].alive) { float dx = cars[j].x - x, dz = cars[j].z - z; if (dx * dx + dz * dz < r * r) return 1; }
  return 0;
}
static int car_start(Car *c, float v) {
  c->alive = 1; c->hp = 100;
  if (!car_spawn_phys(c)) { c->alive = 0; return 0; }
  KxBody *b = kxp_body(kxv(c->veh)->body);
  if (c->ai) b->v = v3(fwdx(c->ang) * v, 0, fwdz(c->ang) * v); else b->sleeping = 1;
  c->speed = v;
  return 1;
}
static void graph_init(const MapDef *m) {
  Gr = m->city;
  nparks = ncand = 0;
  if (!Gr) return;
  memset(nodeN, 0, sizeof nodeN); memset(nodeLock, 0, sizeof nodeLock);
  for (int i = 0; i < CM_NODE; i++) nodeLock[i].car = nodeLock[i].ban = -1;
  for (int e = 0; e < Gr->nedge; e++) {
    const CEdge *E = &Gr->edge[e];
    const CNode *A = &Gr->node[E->a], *B = &Gr->node[E->b];
    edgeL[e] = E->path >= 0 ? town_path_len(E->path) : sqrtf((A->x - B->x) * (A->x - B->x) + (A->z - B->z) * (A->z - B->z));
    if (nodeN[E->a] < 6) nodeE[E->a][nodeN[E->a]++] = (short)e;
    if (nodeN[E->b] < 6) nodeE[E->b][nodeN[E->b]++] = (short)e;
  }
  for (int e = 0; e < Gr->nedge; e++)
    for (int d = 0; d < 2; d++) {
      if (nodeN[edge_end(e, d)] < 2 || nodeN[edge_end(e, !d)] < 2) continue;
      for (float s = 5; s < edgeL[e] - 7 && ncand < MAXCAND; s += 7) {
        cand[ncand].e = (short)e; cand[ncand].dir = (u8)d; cand[ncand].s = s;
        lane_pt(e, d, 0, s, &cand[ncand].x, &cand[ncand].y, &cand[ncand].z);
        ncand++;
      }
    }
  /* miejsca parkingowe z kafli 'c' */
  for (int z = 1; z < m->h - 1; z++)
    for (int x = 1; x < m->w - 1 && nparks < MAXPARK; x++) {
      if (m->tiles[z][x] != 'c' || m->tiles[z][x - 1] == 'c' || m->tiles[z - 1][x] == 'c') continue;
      int wE = m->tiles[z][x + 1], wW = m->tiles[z][x - 1], ns = wE == ',' || wW == ',' || wE == 'L' || wW == 'L' || wE == 'T' || wW == 'T';
      int side = ns ? (wE == ',' || wE == 'L' || wE == 'T') : (m->tiles[z + 1][x] == ',' || m->tiles[z + 1][x] == 'L' || m->tiles[z + 1][x] == 'T');
      /* po prawej stronie jezdni, przodem zgodnie z kierunkiem ruchu, tuż przy krawężniku */
      parks[nparks].x = x + 0.5f + (ns ? (side ? 0.02f : -0.02f) : 0); parks[nparks].z = z + 0.5f + (ns ? 0 : (side ? 0.02f : -0.02f));
      parks[nparks].ang = ns ? (side ? PI_F / 2 : -PI_F / 2) : (side ? 0 : PI_F);
      parks[nparks].type = (u8)PARKT[(x * 7 + z * 13) % 8]; parks[nparks].col = (u8)((x * 13 + z * 7) % NCOL); parks[nparks].taken = 0;
      nparks++;
    }
}
/* ruch i parkowanie tylko w okolicy gracza: dalekie auta znikają, nowe pojawiają się poza zasięgiem wzroku */
static void cop_reloc(Car *c) { /* najbliższa ulica i kierunek ku celowi */
  float s;
  int e;
  chase_dist();
  if (!graph_nearest(c->x, c->y, c->z, &e, &s)) return;
  float L = edgeL[e], w0 = L - s + nodeDist[Gr->edge[e].b], w1 = s + nodeDist[Gr->edge[e].a];
  int d = e == chE ? chS < s : w1 < w0;
  if (fabsf(c->speed) > 1.2f || e != chE) { float x, y, z, dx, dz; edge_pt(e, d, d ? L - s : s, &x, &y, &z, &dx, &dz); if (dx * fwdx(c->ang) + dz * fwdz(c->ang) < -0.3f && (e == chE ? fabsf(chS - s) < 14 : fabsf(w0 - w1) < 70)) d = !d; } /* zawraca tylko, gdy to się naprawdę opłaca */
  c->e = e; c->dir = d; c->s = d ? L - s : s; c->lane = 0; c->turn = 0; c->q = 0;
  route_next(c);
}
static void cops_stream(void) {
  int n = 0;
  float bd = 70 * 70;
  int near = -1;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || i == drive) continue;
    float d2 = (c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz);
    if (c->cop && c->hp > 0) {
      c->idleT = fabsf(c->speed) < 0.6f && c->cop == 1 ? c->idleT + 1 : 0; /* utknął w korku daleko od gracza: przyjedzie inny */
      if (c->idleT > 300 && d2 > 28 * 28 && !(g_render && r_visible_sphere(c->x, c->y + 0.5f, c->z, 1.5f))) { car_drop(i); continue; }
      n++; continue;
    }
    if (c->type == VT_POLICE && c->ai && !c->own && c->hp > 0 && d2 < bd) { bd = d2; near = i; }
  }
  if (!copWant) { /* koniec pościgu: radiowozy wracają do patrolu */
    for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].cop) { cop_reloc(&cars[i]); cars[i].cop = 0; cars[i].ai = 1; cars[i].yield = 0; route_next(&cars[i]); }
    return;
  }
  if (n >= copWant) return;
  if (near >= 0) { cars[near].cop = 1; cars[near].relocT = 1; return; }
  if (W.time % 90 > 6 || !ncand) return; /* posiłki co półtorej sekundy, spoza kadru */
  int st = rand() % ncand;
  for (int q = 0; q < ncand; q++) {
    int k = (st + q * 37) % ncand;
    float dx = cand[k].x - W.px, dz = cand[k].z - W.pz, d2 = dx * dx + dz * dz;
    if (d2 < 30 * 30 || d2 > 62 * 62 || near_car(cand[k].x, cand[k].z, 5.0f, -1)) continue;
    if (d2 < 48 * 48 && g_render && r_visible_sphere(cand[k].x, cand[k].y + 0.5f, cand[k].z, 1.5f)) continue;
    Car *c = car_new();
    if (!c) return;
    float dx2, dz2;
    c->e = cand[k].e; c->dir = cand[k].dir; c->s = cand[k].s; c->ai = 1; c->cop = 1; c->relocT = 1; c->type = VT_POLICE;
    edge_pt(c->e, c->dir, c->s, &c->x, &c->y, &c->z, &dx2, &dz2);
    lane_pt(c->e, c->dir, 0, c->s, &c->x, &c->y, &c->z);
    c->ang = atan2f(-dz2, dx2);
    c->ne = c->e; c->nd = !c->dir;
    car_start(c, 5);
    return;
  }
}
static void traffic_stream(int init) {
  if (!Gr) return;
  if (!init) cops_stream();
  int nai = 0;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float dx = c->x - W.px, dz = c->z - W.pz, d2 = dx * dx + dz * dz;
    if (i == drive || c->keep) continue;
    int off = !r_visible_sphere(c->x, c->y + 0.5f, c->z, 1.5f) || !g_render;
    if (d2 > 92 * 92 || (d2 > 62 * 62 && off) || (c->hp <= 0 && d2 > 40 * 40 && off) || (c->ai && c->stuckT > 900 && d2 > 20 * 20 && off)) { car_drop(i); continue; }
    nai += c->ai != 0 && !c->cop;
  }
  for (int k = 0; k < nparks; k++) {
    if (parks[k].taken) continue;
    float dx = parks[k].x - W.px, dz = parks[k].z - W.pz, d2 = dx * dx + dz * dz;
    if (d2 > 56 * 56 || (!init && d2 < 30 * 30) || near_car(parks[k].x, parks[k].z, 2.4f, -1)) continue;
    Car *c = car_new();
    if (!c) break;
    c->x = parks[k].x; c->z = parks[k].z; c->ang = parks[k].ang; c->type = parks[k].type; c->col = parks[k].col; c->park = k + 1;
    parks[k].taken = 1;
    if (!car_start(c, 0)) { car_drop((int)(c - cars)); break; }
    if (!init) break;
  }
  int want = aiTarget * (g_nightK > 0.7f ? 2 : 3) / 3;
  float rmin = init ? 9.0f : 42.0f, rmax = 66.0f;
  for (int guard = 0; ncand && nai < want && guard < (init ? 200 : 2); guard++) {
    int st = rand() % ncand, got = 0;
    for (int q = 0; q < ncand && !got; q++) {
      int k = (st + q * 37) % ncand;
      float dx = cand[k].x - W.px, dz = cand[k].z - W.pz, d2 = dx * dx + dz * dz;
      if (d2 < rmin * rmin || d2 > rmax * rmax) continue;
      if (!init && d2 < 52 * 52 && g_render && r_visible_sphere(cand[k].x, cand[k].y + 0.5f, cand[k].z, 1.5f)) continue;
      if (near_car(cand[k].x, cand[k].z, 5.0f, -1)) continue;
      Car *c = car_new();
      if (!c) return;
      float dx2, dz2;
      c->e = cand[k].e; c->dir = cand[k].dir; c->s = cand[k].s; c->ai = 1;
      c->lane = rand() % lanes_of(Gr->edge[c->e].typ);
      edge_pt(c->e, c->dir, c->s, &c->x, &c->y, &c->z, &dx2, &dz2);
      lane_pt(c->e, c->dir, c->lane, c->s, &c->x, &c->y, &c->z);
      c->ang = atan2f(-dz2, dx2);
      c->type = TRAFT[rand() % 16]; c->col = rand() % NCOL;
      route_next(c);
      if (!car_start(c, 3)) return;
      nai++; got = 1;
    }
    if (!got) break;
  }
}
static void cars_spawn_all(void);
void cars_init_map(void) {
  audio_engine(0, 0);
  ncars = 0;
  drive = -1;
  camInit = 0;
  copWant = 0; chT = -9999;
  MapDef *m = &S.maps[W.map];
  /* nowa mapa = nowy świat fizyki: rekwizyty ruchome (kosze, skrzynie, beczki) i auta */
  kxp_reset();
  phys_world_setup();
  city_phys_begin();
  graph_init(m);
  traffic_stream(1);
}
/* auto postawione przez grę (salon, misja, garaż); zwraca indeks */
int cars_place(int type, int col, float x, float z, float ang, int keep) {
  Car *c = car_new();
  if (!c) return -1;
  c->x = x; c->z = z; c->ang = ang; c->type = CLAMP(type, 0, VT_N - 1); c->col = col % NCOL; c->keep = keep;
  return car_start(c, 0) ? (int)(c - cars) : -1;
}
/* ---- dostęp dla policji i garażu (law.c, garage.c) */
int cars_count(void) { return ncars; }
int cars_info(int i, CarInfo *o) {
  if (i < 0 || i >= ncars || !cars[i].alive) return 0;
  Car *c = &cars[i];
  *o = (CarInfo){c->x, c->y, c->z, c->ang, c->speed, c->hp, c->type, c->col, c->own, c->cop, c->ai, c->type == VT_POLICE};
  return 1;
}
int cars_spec(int t, VehInfo *o) {
  if (t < 0 || t >= VT_N) return 0;
  *o = (VehInfo){VS[t].name, VS[t].vmax, VS[t].accel, VS[t].grip, VMASS[t], VPRICE[t], VS[t].fixedCol, VS[t].L};
  return 1;
}
u32 cars_color(int k) { return COLS[((k % NCOL) + NCOL) % NCOL]; }
void cars_set(int i, int own, float hp, int show) { if (i >= 0 && i < ncars) { cars[i].own = own; cars[i].hp = hp; cars[i].show = show; } }
void cars_paint(int i, int col) { if (i >= 0 && i < ncars) cars[i].col = ((col % NCOL) + NCOL) % NCOL; }
void cars_remove(int i) { if (i >= 0 && i < ncars && cars[i].alive && i != drive) car_drop(i); }
void cars_damage(int i, float d) { if (i >= 0 && i < ncars) cars[i].hp = fmaxf(0, cars[i].hp - d); }
void cars_cop_set(int i, int st) { if (i >= 0 && i < ncars && cars[i].alive) { if (st == 1 && cars[i].cop != 1) cars[i].relocT = 1; cars[i].cop = st; } }
void cars_chase(int want, float x, float y, float z) { copWant = want; chX = x; chY = y; chZ = z; }
/* miejsce przy krawężniku w pobliżu punktu: auto stoi zgodnie z ruchem prawostronnym */
/* którym pasem najbliżej stąd do (faceX, faceZ): kierunek wzdłuż ulicy; 0 = bez znaczenia */
static float faceX, faceZ;
void cars_curb_facing(float x, float z) { faceX = x; faceZ = z; }
static int route_dir(float x, float z, float *dx, float *dz) {
  static float dist[CM_NODE];
  float s, gs, a, b, c;
  int e, ge;
  if (!Gr || (!faceX && !faceZ) || !graph_nearest(x, world_ground(x, z), z, &e, &s) || !graph_nearest(faceX, world_ground(faceX, faceZ), faceZ, &ge, &gs)) return 0;
  kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, ge, gs, dist);
  int d = e == ge ? gs < s : s + dist[Gr->edge[e].a] < edgeL[e] - s + dist[Gr->edge[e].b];
  edge_pt(e, d, d ? edgeL[e] - s : s, &a, &b, &c, dx, dz);
  return 1;
}
int cars_curb_spot(float x, float z, float *ox, float *oz, float *oang) {
  float best = 1e9f, rdx = 0, rdz = 0;
  route_dir(x, z, &rdx, &rdz);
  static const int D[4][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};
  static const float A[4] = {-PI_F / 2, PI_F / 2, 0, PI_F};
  for (int tz = (int)z - 9; tz <= (int)z + 9; tz++)
    for (int tx = (int)x - 9; tx <= (int)x + 9; tx++) {
      if (city_tile(tx, tz) != '.' && city_tile(tx, tz) != 'c') continue;
      for (int k = 0; k < 4; k++) {
        int ok = 1, ax = D[k][1] != 0, az = D[k][0] != 0;
        for (int q = -2; q <= 2 && ok; q++) {
          int r = city_tile(tx + ax * q, tz + az * q), w = city_tile(tx + ax * q + D[k][0], tz + az * q + D[k][1]);
          ok = (r == '.' || r == 'c') && (w == ',' || w == 'L' || w == 'T' || w == 'J');
        }
        if (!ok) continue;
        float px = tx + 0.5f + D[k][0] * 0.02f, pz = tz + 0.5f + D[k][1] * 0.02f, d = (px - x) * (px - x) + (pz - z) * (pz - z);
        if (rdx * fwdx(A[k]) + rdz * fwdz(A[k]) < -0.5f) d += 90;
        if (d < best && !near_car(px, pz, 2.7f, -1)) { best = d; *ox = px; *oz = pz; *oang = A[k]; }
      }
    }
  return best < 1e8f;
}

/* fizyczne pojazdy dla aut z listy (zaparkowane śpią, dopóki ktoś ich nie potrąci) */
static void cars_spawn_all(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    c->keep = 1;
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
    if (!c->alive || c->show) continue;
    float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    if (d < bd && fabsf(c->y - W.gy) < 1) { bd = d; best = i; }
  }
  return best;
}

int cars_enter(void) {
  int i = cars_near();
  if (i < 0) return 0;
  Car *c = &cars[i];
  int crime = 0;
  if (c->ai) {
    if (c->cop == 1 && fabsf(c->speed) > 1) return 0;
    /* kierowca wyskakuje i ucieka chodnikiem */
    if (!c->cop) { streetlife_flee(c->x + fwdz(c->ang) * 1.1f, c->z - fwdx(c->ang) * 1.1f, c->ang); ui_toast("Kierowca ucieka w popłochu"); }
    crime = c->type == VT_POLICE ? CR_COPCAR : CR_CARJACK;
    c->ai = 0; c->cop = 0;
  } else if (!c->own) crime = c->type == VT_POLICE ? CR_COPCAR : CR_THEFT;
  if (!c->own) c->own = 2;
  if (c->park) { parks[c->park - 1].taken = 1; c->park = 0; }
  drive = i;
  enterT = 20;
  if (crime) law_crime(crime, c->x, c->z);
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
    if (!town_level(x, c->y, z) && (world_solid_at(x - 0.2f, z - 0.2f) || world_solid_at(x + 0.2f, z + 0.2f) || world_solid_at(x - 0.2f, z + 0.2f) || world_solid_at(x + 0.2f, z - 0.2f))) continue;
    { float bnx, bnz, bd; if (town_barrier(x, c->y, z, 0.25f, &bnx, &bnz, &bd)) continue; }
    W.gy = world_ground_at(x, c->y, z);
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

void cars_force_out(void) {
  if (drive < 0) return;
  int i = drive;
  cars[i].speed = 0;
  cars_exit();
  if (drive >= 0) { drive = -1; W.gy = world_ground_at(W.px, W.gy, W.pz); audio_engine(0, 0); }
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
    if (i == drive) /* stłuczka z radiowozem */
      for (int j = 0; j < ncars; j++) if (j != i && cars[j].alive && cars[j].type == VT_POLICE && cars[j].ai && (cars[j].x - c->x) * (cars[j].x - c->x) + (cars[j].z - c->z) * (cars[j].z - c->z) < 2.7f * 2.7f) { law_crime(CR_RAM, c->x, c->z); break; }
    c->hp -= b->impact / VMASS[c->type] * 2.2f;
    if (c->hp < 0) c->hp = 0;
    c->crashT = 0.35f;
  }
  if (c->crashT > 0) c->crashT -= 1.0f / 60;
  /* przechodnie i wrogowie */
  for (int k = 0; k < W.n; k++) {
    Ent *e = &W.ents[k];
    if (!e->vis || e->dead || c->y > world_ground(e->x, e->z) + 1 || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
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
  if (fabsf(c->speed) > 1.2f && c->y < 1.2f && streetlife_car_hit(c->x, c->z, c->ang, VS[c->type].L, VS[c->type].W, c->speed) && i == drive && fabsf(c->speed) > 2.5f) law_crime(CR_HIT, c->x, c->z);
  if (c->hornT > 0) c->hornT--;
}

/* jadące auto, które za chwilę będzie w tym miejscu (przechodnie wchodzący na jezdnię) */
int cars_coming(float x, float z, float t) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || fabsf(c->speed) < 0.8f || c->y > 1.5f) continue;
    float dx = x - c->x, dz = z - c->z, f = (dx * fwdx(c->ang) + dz * fwdz(c->ang)) * (c->speed > 0 ? 1 : -1), l = fabsf(-dx * fwdz(c->ang) + dz * fwdx(c->ang));
    if (f > -0.5f && f < 1.5f + fabsf(c->speed) * t && l < 1.6f) return 1;
  }
  return 0;
}
/* kierowca AI: „pure pursuit” po pasie ruchu i łukach przez skrzyżowania; światła, pierwszeństwo, przeszkody */
static void ai_drive(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  if (!v || !Gr) return;
  Turn T;
  turn_make(c, &T);
  float x, y, z, dx, dz, sp = fabsf(c->speed), L = VS[c->type].L;
  /* postęp wzdłuż trasy: rzut położenia na odcinek albo na łuk */
  if (!c->turn) {
    for (int k = 0; k < 2; k++) { edge_pt(c->e, c->dir, c->s, &x, &y, &z, &dx, &dz); c->s += CLAMP((c->x - x) * dx + (c->z - z) * dz, -1.0f, 1.0f); }
    if (c->s >= T.sT) { c->turn = 1; c->q = 0; }
  }
  if (c->turn) {
    float best = 1e9f, bt = c->q;
    for (int k = 0; k <= 10; k++) { float t = fminf(1, c->q + k * 0.05f), u = 1 - t, qx = u * u * T.p0[0] + 2 * u * t * T.p1[0] + t * t * T.p2[0], qz = u * u * T.p0[1] + 2 * u * t * T.p1[1] + t * t * T.p2[1], d = (qx - c->x) * (qx - c->x) + (qz - c->z) * (qz - c->z); if (d < best) { best = d; bt = t; } }
    c->q = bt;
    if (c->q >= 0.97f) {
      int n = edge_end(c->e, c->dir);
      if (nodeLock[n].car == i) nodeLock[n].car = -1;
      c->e = c->ne; c->dir = c->nd; c->lane = c->nlane; c->s = T.s0; c->turn = 0; c->q = 0;
      route_next(c);
      turn_make(c, &T);
    }
  }
  if (i == drive && pilotV > 0 && !c->turn && T.sT - c->s > 1.5f && W.time % 15 == 0) { route_next(c); turn_make(c, &T); } /* cel mógł w międzyczasie skręcić */
  char typ = Gr->edge[c->e].typ;
  float target = lane_speed(typ, c->lane) * (0.92f + (i % 5) * 0.04f), yieldTo = 0;
  int rush = c->cop || (i == drive && !(pilotV > 0 && pilotV <= 1)) || c->mis == 2; /* nie czeka na światłach, wyprzedza */
  if (c->mis == 2) { /* ucieczka: kluczy szybciej z graczem na ogonie, zwalnia, gdy go zgubił — pościg da się dogonić, ale trzeba jechać */
    float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    target = fminf(VS[c->type].vmax * 0.74f, target * 1.75f + 1.2f) * c->misV * CLAMP(1.1f - (d - 9) * 0.034f, 0.3f, 1.0f);
  }
  else if (c->mis == 1) target *= c->misV;
  else if (i == drive && !rush) target = fminf(VS[c->type].vmax * 0.8f, target * 1.35f) * pilotV; /* spokojny kierowca */
  else if (c->cop || i == drive) target = fminf(VS[c->type].vmax * 0.82f, target * 1.9f + 1.5f) * (i == drive && pilotV > 0 ? pilotV : 1);
  else if (copWant) /* syrena w pobliżu: zjedź do krawężnika i zwolnij */
    for (int j = 0; j < ncars; j++) {
      Car *o = &cars[j];
      if (!o->alive || o->cop != 1) continue;
      float ox = o->x - c->x, oz = o->z - c->z;
      if (ox * ox + oz * oz < 11 * 11) { yieldTo = 0.42f; target = fminf(target, 1.8f); break; }
    }
  /* zakręty drogi i zbliżanie się do skrętu */
  {
    float x1, z1, x2, z2, x3, z3;
    route_pt(c, &T, 1.0f, &x1, &y, &z1); route_pt(c, &T, 3.5f, &x2, &y, &z2); route_pt(c, &T, 6.0f, &x3, &y, &z3);
    float a1 = atan2f(z2 - z1, x2 - x1), a2 = atan2f(z3 - z2, x3 - x2), da = fabsf(wrap_pi(a2 - a1));
    if (da > 0.03f) target = fminf(target, fmaxf(2.7f, sqrtf(3.4f * 2.5f / da)));
  }
  float vt = i == drive && pilotV > 0 ? 3.1f : rush ? 3.7f : 2.6f;
  if (c->turn && !T.straight) target = fminf(target, vt - (T.right && !rush ? 0.5f : 0));
  else if (!c->turn && !T.straight) target = fminf(target, sqrtf(vt * vt + 2 * (c->cop || c->mis == 2 ? 4.0f : 2.0f) * fmaxf(0, T.sT - c->s)));
  int ms = i == drive && pilotV > 0, misE = misE_[ms];
  if ((c->mis || ms) && c->e == misE && !c->turn) { /* dojeżdża do celu */
    float left = (c->dir ? edge_len(misE) - misS_[ms] : misS_[ms]) - c->s;
    if (ms) { pilotDone = left < 1.2f && left > -5; if (pilotDone) target = 0; else if (left > 0) target = fminf(target, sqrtf(2 * 3.0f * (left - 1)) + 0.2f); }
    else if (left < 1.2f) c->misDone = 1; else target = fminf(target, sqrtf(2 * 3.0f * left) + 0.4f);
  }
  if (c->misDone || c->misHold) target = 0;
  if (c->cop && c->e == chE && !c->turn) { /* na miejscu: przeszukuje okolicę wolno */
    float ts = c->dir ? edge_len(chE) - chS : chS;
    if (fabsf(ts - c->s) < 7) target = fminf(target, 2.4f);
    else if (c->s > ts + 9) c->relocT = 1;
  }
  /* światła i pierwszeństwo: linia zatrzymania przed przejściem */
  int n = edge_end(c->e, c->dir), hold = 0;
  if (!c->turn && nodeN[n] > 2) {
    edge_pt(c->e, c->dir, edge_len(c->e), &x, &y, &z, &dx, &dz);
    int ns = fabsf(dz) > fabsf(dx);
    float stop = edge_len(c->e) - (ns ? Gr->node[n].hz : Gr->node[n].hx) - 1.35f - L, dist = stop - c->s;
    if (stop > T.sT - 0.05f) { dist = T.sT - 0.05f - c->s; }
    if (dist > -0.4f && dist < 16) {
      int go;
      if (Gr->node[n].light) { int st = town_light_state(n, ns); go = st == 2 || (st == 1 && dist < sp * sp / 9.0f); }
      else { /* bez świateł: skrzyżowanie zajmuje jedno auto naraz */
        int lk = nodeLock[n].car;
        if (lk >= 0 && (lk >= ncars || !cars[lk].alive || !cars[lk].ai || W.time - nodeLock[n].t > 420)) lk = -1;
        if (nodeLock[n].car == i && W.time - nodeLock[n].t > 420) { nodeLock[n].ban = (short)i; nodeLock[n].banT = W.time + 240; nodeLock[n].car = -1; }
        int first = 1; /* pierwszeństwo bierze tylko auto na czele kolejki: stojące dalej blokowałoby wszystkich */
        for (int j = 0; j < ncars && first; j++) { Car *o = &cars[j]; if (j != i && o->alive && (o->ai || j == drive) && o->e == c->e && o->dir == c->dir && o->lane == c->lane && !o->turn && o->s > c->s && o->s < stop + 1.2f) first = 0; }
        if (!first && nodeLock[n].car == i) nodeLock[n].car = -1;
        if (dist > 5 || !first) go = 1;
        else if ((lk < 0 || lk == i) && !(nodeLock[n].ban == i && W.time < nodeLock[n].banT)) { nodeLock[n].car = (short)i; nodeLock[n].t = lk == i ? nodeLock[n].t : W.time; go = 1; }
        else go = 0;
        if (dist < 5) target = fminf(target, 3.6f);
      }
      if (rush) { go = 1; if (dist < 6) target = fminf(target, 7.5f); } /* na sygnale: przez skrzyżowanie bez czekania */
      if (!go) { hold = 1; target = fminf(target, dist < 0.25f ? 0 : sqrtf(2 * 2.6f * (dist - 0.15f))); }
    }
  }
  float look = c->turn && T.right ? 1.05f + sp * 0.12f : 1.3f + sp * 0.28f, ax, ay, az;
  route_pt(c, &T, look, &ax, &ay, &az);
  c->yield += (yieldTo - c->yield) * 0.03f;
  if (rush) { /* na sygnale: wyprzedza wolniejszych lewą stroną, chowa się przed nadjeżdżającymi */
    int pass = c->avoidT > 0, onc = 0;
    if (!c->turn) for (int j = 0; j < ncars; j++) {
      Car *o = &cars[j];
      if (j == i || !o->alive || fabsf(o->y - c->y) > 1) continue;
      float ox = o->x - c->x, oz = o->z - c->z, f = ox * fwdx(c->ang) + oz * fwdz(c->ang), px, py, pz;
      if (f < -1.5f || f > 6 + sp * 1.3f || ox * ox + oz * oz > 22 * 22) continue;
      route_pt(c, &T, fmaxf(0, f), &px, &py, &pz);
      float rx = -fwdz(c->ang), rz = fwdx(c->ang), l = (o->x - px) * rx + (o->z - pz) * rz, os = o->speed * (fwdx(o->ang) * fwdx(c->ang) + fwdz(o->ang) * fwdz(c->ang));
      if (fabsf(l) < 1.05f && os < target * 0.75f) pass = 1;
      else if (l < -0.7f && l > -2.6f && f > 1.5f && os < 1.0f && !(o->cop == 1 && os > 0)) onc = 1;
    }
    float w = pass && !onc ? -1.55f : 0;
    if (c->tryT > 0) { c->tryT -= 1.0f / 60; w = c->tryN & 1 ? -1.55f : 0.5f; } else if (sp > 3) c->tryN = 0; /* po zakleszczeniu próbuje raz z lewej, raz z prawej */
    c->yield += (w - c->yield) * (w < 0 ? 0.09f : 0.05f);
  }
  if (fabsf(c->yield) > 0.01f && !c->turn) { ax += -fwdz(c->ang) * c->yield; az += fwdx(c->ang) * c->yield; }
  float want = atan2f(-(az - c->z), ax - c->x), da = wrap_pi(want - c->ang);
  float Ld = sqrtf((ax - c->x) * (ax - c->x) + (az - c->z) * (az - c->z)) + 0.1f, wb = VS[c->type].wfx - VS[c->type].wrx;
  float steer = CLAMP(atanf(2 * wb * sinf(da) / Ld) / kxv_steer_limit(v, sp), -1, 1);
  if (fabsf(da) > 0.7f) target = fminf(target, c->cop ? 2.8f : 2.2f);
  if (fabsf(da) > 1.6f) steer = da > 0 ? 1 : -1; /* zawracanie na trzy: pełny skręt */
  if (Ld > 7 && c->cop) c->relocT = 1;
  else if (Ld > 7) { c->stuckT = 1000; } /* wypchnięty daleko z trasy: do usunięcia poza kadrem */
  /* zakleszczenie po zderzeniu: cofnij z odwrotnym skrętem */
  if (c->avoidT < 0) { c->avoidT += 1.0f / 60; v->throttle = -0.7f; v->brakeIn = 0; v->steerIn = -steer; v->handbrake = 0; return; }
  if (c->avoidT > 0) c->avoidT -= 1.0f / 60;
  /* przeszkody na własnym torze jazdy */
  int block = 0;
  float fx = fwdx(c->ang), fz = fwdz(c->ang), reach = 1.6f + sp * 0.75f;
  for (int k = 0; k < 6 && !block; k++) {
    float d = L + 0.75f + k * 0.85f;
    if (d > L + reach) break;
    route_pt(c, &T, d, &x, &y, &z);
    if (!c->turn) { x += -fz * c->yield; z += fx * c->yield; }
    for (int j = 0; j < ncars; j++) {
      Car *o = &cars[j];
      if (j == i || !o->alive || fabsf(o->y - c->y) > 1) continue;
      float ox = o->x - x, oz = o->z - z;
      if (ox * ox + oz * oz > 2.2f * 2.2f) continue;
      float lx = ox * fwdx(o->ang) + oz * fwdz(o->ang), lz = -ox * fwdz(o->ang) + oz * fwdx(o->ang);
      if (fabsf(lx) > VS[o->type].L + 0.4f || fabsf(lz) > VS[o->type].W + 0.4f) continue;
      if (c->avoidT > 0 && o->ai) continue;
      float same = fwdx(o->ang) * fx + fwdz(o->ang) * fz;
      if (same > 0.7f && o->speed > 0.6f) { target = fminf(target, fmaxf(0, o->speed + (d - L - 1.6f) * 0.8f)); if (k > 1) continue; }
      block = o->ai || j == drive ? 1 : 3;
      break;
    }
    if (drive < 0 && fabsf(W.gy - c->y) < 1) { float ox = W.px - x, oz = W.pz - z; if (ox * ox + oz * oz < 0.75f * 0.75f) block = 2; }
    if (!block && k < 4) {
      for (int q = 0; q < W.n && !block; q++) {
        Ent *e = &W.ents[q];
        if (!e->vis || e->dead || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
        if ((e->x - x) * (e->x - x) + (e->z - z) * (e->z - z) < 0.7f * 0.7f) block = 2;
      }
      if (!block && c->y < 1 && streetlife_ped_near(x, z, 0.62f)) block = 2;
    }
  }
  if (c->creepT > 0) { c->creepT -= 1.0f / 60; if (block == 2 && drive >= 0) { block = 0; target = fminf(target, 0.7f); } }
  else if (block == 2 && c->stuckT > 240 && drive >= 0) { c->creepT = 2.5f; c->stuckT = 0; } /* ktoś stoi na pasie: trąbi, a potem powoli go omija */
  float thr;
  if (block) {
    thr = c->speed > 0.1f ? -1 : 0;
    if (c->cop && c->stuckT > 14 && c->avoidT <= 0 && block != 2) { c->avoidT = 1.6f; }
    if (block == 3 && c->stuckT > 60) { c->lane = 0; if (c->stuckT > 240) { c->avoidT = 2.0f; c->stuckT = 0; } } /* auto porzucone na pasie */
    if (block == 1 && c->stuckT > 260 + i * 13 && c->avoidT <= 0) { c->avoidT = 1.8f; c->stuckT = 0; }
    if (++c->stuckT > 150 && c->hornT <= 0 && !hold) {
      float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
      if (d < 14) sfx_play_at(SFX_HORN, d + 4);
      c->hornT = 240 + rand() % 200;
    }
  } else {
    if (c->stuckT < 900) c->stuckT = 0;
    float e = target - c->speed;
    if (c->avoidT > 0) { target = fminf(target, c->cop ? 3.4f : 1.8f); e = target - c->speed; }
    thr = e > 0 ? fminf(1, e * 0.8f + (target > 0.2f ? 0.25f : 0)) : (e < -0.4f ? fmaxf(-1, e * 0.9f) : 0);
    /* gaz, a auto stoi: zakleszczone */
    if (thr > 0.5f && sp < (c->cop ? 0.7f : 0.25f)) { if ((c->stallT += 1.0f / 60) > (c->cop ? 0.9f : 1.8f)) {
      c->avoidT = -1.3f; c->stallT = 0;
      if (c->cop) { c->tryN++; c->tryT = 3.5f; if (fabsf(da) > 1.5f && c->tryN > 1) { float el = edge_len(c->e); c->dir = !c->dir; c->s = el - c->s; c->turn = 0; c->q = 0; c->lane = 0; route_next(c); } }
    } }
    else c->stallT = 0;
  }
  if (KX_ENV("KX_CAR") && atoi(KX_ENV("KX_CAR")) == i && W.time % 12 == 0) fprintf(stderr, "SLAD %d %.2f,%.2f a%.2f v%.2f tgt%.2f e%d d%d s%.2f/%.2f turn%d q%.2f prawo%d cel %.2f,%.2f st%.2f thr%.2f lane%d->%d ne%d p0 %.1f,%.1f p1 %.1f,%.1f p2 %.1f,%.1f y%.2f av%.1f\n", W.time, c->x, c->z, c->ang, c->speed, target, c->e, c->dir, c->s, T.sT, c->turn, c->q, T.right, ax, az, steer, thr, c->lane, c->nlane, c->ne, T.p0[0], T.p0[1], T.p1[0], T.p1[1], T.p2[0], T.p2[1], c->yield, c->avoidT);
  if (KX_ENV("KX_COPDBG") && c->stallT > 1.0f && W.time % 40 == 0) {
    fprintf(stderr, "ZATOR %d typ%d %.2f,%.2f y%.2f a%.2f thr%.2f br%.2f st%.2f:", i, c->type, c->x, c->z, c->y, c->ang, thr, v->brakeIn, v->steerIn);
    for (int b = 0; b < 400; b++) { KxBody *o = kxp_body(b); if (o && b != v->body && fabsf(o->p.x - c->x) < 2.6f && fabsf(o->p.z - c->z) < 2.6f) fprintf(stderr, " [%d m%.0f %.2f,%.2f y%.2f he%.2f/%.2f]", b, o->mass, o->p.x, o->p.z, o->p.y, o->he.x, o->he.z); }
    fprintf(stderr, " kol:%d\n", kxc_overlap(city_coll(), c->x + fwdx(c->ang) * 1.05f, c->z + fwdz(c->ang) * 1.05f, 0.45f, KXC_SOLID));
  }
  if (KX_ENV("KX_COPDBG") && ((c->cop && sp < 0.8f) || i == drive || (drive >= 0 && sp < 0.5f && fabsf(c->x - cars[drive].x) + fabsf(c->z - cars[drive].z) < 14)) && W.time % 120 == 0) fprintf(stderr, "COP %.1f,%.1f a%.2f %d e%d s%.1f/%.1f turn%d q%.2f blk%d tgt%.1f yield%.2f avoid%.2f stuck%d stall%.1f Ld%.1f da%.2f thr%.2f hold%d v%.2f misE%d/%.1f wezel%d swiatlo%d zajety%d od%d blokada%d czas%d zakret%d->%d r%d\n", c->x, c->z, c->ang, i, c->e, c->s, edge_len(c->e), c->turn, c->q, block, target, c->yield, c->avoidT, c->stuckT, c->stallT, Ld, da, thr, hold, c->speed, misE, misS_[ms], n, Gr->node[n].light, nodeLock[n].car, nodeLock[n].t, nodeLock[n].ban, W.time, c->ne, c->nd, rush);
  if (target < 0.15f && sp < 0.6f) block = 1;
  v->throttle = block && sp < 0.2f ? 0 : thr; v->brakeIn = block ? 1.0f : 0.0f; v->steerIn = steer; v->handbrake = 0;
}

/* radiowóz w pościgu: gdy widzi cel — jedzie wprost na niego (zajeżdża drogę, zatrzymuje się przy pieszym),
 * gdy nie widzi — najkrótszą trasą po ulicach do miejsca, gdzie był ostatnio widziany */
static void cop_drive(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  if (!v || !Gr) return;
  if (c->cop == 2) { v->throttle = 0; v->steerIn = 0; v->brakeIn = 1; v->handbrake = 1; return; }
  chase_dist();
  float dx = chX - c->x, dz = chZ - c->z, d = sqrtf(dx * dx + dz * dz), sp = fabsf(c->speed);
  int los = fabsf(chY - c->y) < 1.3f && !town_level(c->x, c->y, c->z) && d < 30 && world_los(c->x, c->z, chX, chZ);
  if (!los) {
    if (c->relocT) { if (c->relocT == 1 || --c->relocT == 0) { cop_reloc(c); c->relocT = 0; c->stuckT = 0; } }
    ai_drive(i);
    return;
  }
  c->relocT = 1;
  float tx = chX, tz = chZ, target, pv = 0;
  if (drive >= 0) { Car *p = &cars[drive]; pv = fabsf(p->speed); float lead = fminf(0.9f, d * 0.05f); tx += fwdx(p->ang) * p->speed * lead; tz += fwdz(p->ang) * p->speed * lead; }
  if (drive < 0) target = d > 4.2f ? fminf(9.5f, sqrtf(2 * 4.0f * (d - 3.9f)) + 0.4f) : 0;
  else if (pv < 1.0f) target = d > 3.0f ? fminf(8, sqrtf(2 * 3.5f * (d - 2.7f)) + 0.3f) : 0;
  else target = fminf(VS[c->type].vmax, pv + 1.6f + fmaxf(0, d - 4) * 0.6f);
  if (c->avoidT < 0) { /* cofanie po zakleszczeniu */
    c->avoidT += 1.0f / 60;
    float da = wrap_pi(atan2f(-(tz - c->z), tx - c->x) - c->ang);
    v->throttle = -0.8f; v->brakeIn = 0; v->handbrake = 0; v->steerIn = da > 0 ? -1 : 1;
    return;
  }
  /* przeszkody: skręć w wolniejszą stronę */
  float fx = fwdx(c->ang), fz = fwdz(c->ang), side = 0;
  for (int j = 0; j < ncars; j++) {
    Car *o = &cars[j];
    if (j == i || j == drive || !o->alive) continue;
    float ox = o->x - c->x, oz = o->z - c->z, f = ox * fx + oz * fz, l = -ox * fz + oz * fx; /* l > 0: po prawej */
    if (f < 0.5f || f > 3.0f + sp * 0.7f || f > d || fabsf(l) > 1.25f) continue;
    side += (l > 0 ? 1 : -1) * (1.25f - fabsf(l)) * 1.3f / fmaxf(1.5f, f * 0.4f);
  }
  float da = wrap_pi(atan2f(-(tz - c->z), tx - c->x) - c->ang) + CLAMP(side, -0.9f, 0.9f);
  float wb = VS[c->type].wfx - VS[c->type].wrx, st = CLAMP(atanf(2 * wb * sinf(CLAMP(da, -1.5f, 1.5f)) / fmaxf(1.6f, fminf(d, 6))) / kxv_steer_limit(v, sp), -1, 1);
  if (fabsf(da) > 0.5f) target = fminf(target, 4.2f);
  if (fabsf(da) > 2.0f && sp < 3 && d < 12) { c->avoidT = -1.1f; }
  float e = target - c->speed;
  v->throttle = e > 0 ? fminf(1, e * 0.8f + (target > 0.2f ? 0.25f : 0)) : (e < -0.4f ? fmaxf(-1, e * 0.8f) : 0);
  v->brakeIn = target < 0.1f && sp < 0.8f ? 1 : 0; v->steerIn = st; v->handbrake = 0;
  if (target > 1 && sp < 0.3f) { if ((c->stallT += 1.0f / 60) > 1.1f) { c->avoidT = -1.2f; c->stallT = 0; } } else c->stallT = 0;
}

/* auto z misji: rusza z ulicy najbliższej (x,z) i jedzie najkrótszą drogą do (tx,tz); flee = ucieka przed graczem */
int cars_mission(int type, int col, float x, float z, float tx, float tz, int flee, float speed) {
  float s, dx, dz, y = world_ground(x, z), *misDist = misDist_[0], misS;
  int e, misE;
  if (!Gr || !graph_nearest(tx, world_ground(tx, tz), tz, &misE, &misS)) return -1;
  kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, misE, misS, misDist);
  misE_[0] = misE; misS_[0] = misS;
  if (!graph_nearest(x, y, z, &e, &s)) return -1;
  Car *c = car_new();
  if (!c) { for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].ai && !cars[i].keep && i != drive) { car_drop(i); break; } c = car_new(); if (!c) return -1; }
  c->alive = 1; /* zajmuje miejsce, zanim car_drop poniżej skróci tablicę */
  float L = edgeL[e], w0 = L - s + misDist[Gr->edge[e].b], w1 = s + misDist[Gr->edge[e].a];
  c->dir = e == misE ? misS < s : w1 < w0;
  c->e = e; c->s = c->dir ? L - s : s; c->ai = 1; c->keep = 1; c->mis = flee ? 2 : 1; c->misV = speed;
  for (int j = 0; j < ncars; j++) if (cars + j != c && cars[j].alive && j != drive && !cars[j].keep && (cars[j].x - x) * (cars[j].x - x) + (cars[j].z - z) * (cars[j].z - z) < 4.0f * 4.0f) car_drop(j);
  edge_pt(c->e, c->dir, c->s, &c->x, &c->y, &c->z, &dx, &dz);
  lane_pt(c->e, c->dir, 0, c->s, &c->x, &c->y, &c->z);
  c->ang = atan2f(-dz, dx); c->type = CLAMP(type, 0, VT_N - 1); c->col = col % NCOL;
  route_next(c);
  return car_start(c, 0) ? (int)(c - cars) : -1;
}
/* uciekające auto dojechało: nowy odległy cel, żeby pościg trwał */
int cars_mission_roam(int i) {
  if (i < 0 || i >= ncars || !cars[i].alive || !Gr) return 0;
  Car *c = &cars[i];
  int n = -1;
  float bw = -1;
  for (int k = 0; k < Gr->nnode; k++) {
    float d = sqrtf((Gr->node[k].x - c->x) * (Gr->node[k].x - c->x) + (Gr->node[k].z - c->z) * (Gr->node[k].z - c->z));
    if (nodeN[k] < 3 || d < 70 || d > 190) continue;
    float w = (float)(rand() % 1000);
    if (w > bw) { bw = w; n = k; }
  }
  if (n < 0) return 0;
  int e = nodeE[n][0];
  misE_[0] = e; misS_[0] = edgeL[e] * 0.5f;
  kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, e, misS_[0], misDist_[0]);
  c->misDone = 0;
  if (!c->turn) route_next(c);
  return 1;
}
void cars_mission_hold(int i, int on) { if (i >= 0 && i < ncars) cars[i].misHold = on; }
int cars_is_mission(int i) { return i >= 0 && i < ncars && cars[i].alive && cars[i].mis; }
int cars_mission_done(int i) { return i >= 0 && i < ncars && cars[i].alive && cars[i].misDone; }
/* trasa po ulicach od (x,z) do (tx,tz) jako łamana — nawigacja na minimapie i planie; zwraca liczbę punktów */
int cars_route(float x, float y, float z, float tx, float tz, float (*pt)[2], int max) {
  static float dist[CM_NODE];
  float s, gs;
  int e, ge, n = 0;
  if (!Gr || !graph_nearest(x, y, z, &e, &s) || !graph_nearest(tx, world_ground(tx, tz), tz, &ge, &gs)) return 0;
  kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, ge, gs, dist);
  float qx, qy, qz, dx, dz;
  int d = e == ge ? gs < s : s + dist[Gr->edge[e].a] < edgeL[e] - s + dist[Gr->edge[e].b];
  float a = d ? edgeL[e] - s : s;
  for (int guard = 0; guard < 80 && n < max; guard++) {
    float end = e == ge ? (d ? edgeL[e] - gs : gs) : edgeL[e], st = Gr->edge[e].path >= 0 ? 3.0f : 1e9f;
    for (; a < end && n < max - 1; a += st) { edge_pt(e, d, a, &qx, &qy, &qz, &dx, &dz); pt[n][0] = qx; pt[n++][1] = qz; }
    edge_pt(e, d, end, &qx, &qy, &qz, &dx, &dz); pt[n][0] = qx; pt[n++][1] = qz;
    if (e == ge) break;
    int nd = edge_end(e, d), best = -1;
    float bw = 1e8f;
    for (int k = 0; k < nodeN[nd]; k++) {
      int e2 = nodeE[nd][k], d2 = Gr->edge[e2].a == nd ? 0 : 1;
      float w = e2 == ge ? (d2 ? edgeL[e2] - gs : gs) : edgeL[e2] + dist[edge_end(e2, d2)];
      if (w < bw) { bw = w; best = k; }
    }
    if (best < 0) break;
    e = nodeE[nd][best]; d = Gr->edge[e].a == nd ? 0 : 1; a = 0;
  }
  return n;
}

/* zaklinowane albo przewrócone auto: z powrotem na najbliższy wolny kawałek jezdni (gracz: R, gdy auto stoi) */
static int car_rescue(Car *c) {
  float s, x, y, z, dx, dz;
  int e;
  if (!graph_nearest(c->x, c->y, c->z, &e, &s)) return 0;
  edge_pt(e, 0, s, &x, &y, &z, &dx, &dz);
  int d = dx * fwdx(c->ang) + dz * fwdz(c->ang) < 0;
  float L = edge_len(e), s0 = d ? L - s : s;
  for (int k = 0; k < 12; k++) {
    float q = s0 + (k & 1 ? -1 : 1) * ((k + 1) / 2) * 3.0f, bx, by, bz;
    if (q < 3 || q > L - 3) continue;
    lane_pt(e, d, 0, q, &bx, &by, &bz);
    if (near_car(bx, bz, 3.2f, (int)(c - cars))) continue;
    edge_pt(e, d, q, &x, &y, &z, &dx, &dz);
    float hp = c->hp;
    int own = c->own;
    kxv_remove(c->veh); /* nowa bryła w nowym miejscu, ten sam wóz */
    c->x = bx; c->y = by; c->z = bz; c->ang = atan2f(-dz, dx); c->speed = 0;
    if (!car_start(c, 0)) return 0;
    c->hp = hp; c->own = own;
    c->e = e; c->dir = d; c->s = q; c->lane = 0; c->turn = 0; c->q = 0; c->yield = 0; c->avoidT = c->stallT = 0;
    route_next(c);
    return 1;
  }
  return 0;
}

/* test: gracz jako uciekający kierowca (autopilot po ulicach) */
static int pilot;
void cars_autopilot(int on) { pilot = on ? 1 : 0; }
static void pilot_start(Car *c) {
  float s, x, y, z, dx, dz;
  int e;
  if (!graph_nearest(c->x, c->y, c->z, &e, &s)) return;
  edge_pt(e, 0, s, &x, &y, &z, &dx, &dz);
  int d = dx * fwdx(c->ang) + dz * fwdz(c->ang) < 0;
  c->e = e; c->dir = d; c->s = d ? edgeL[e] - s : s; c->lane = 0; c->turn = 0; c->q = 0;
  route_next(c);
}
void cars_pilot(float x, float z, float v) {
  static float gx, gz;
  if (v <= 0) { if (pilotV > 0) pilot = 0; pilotV = 0; pilotDone = 0; gx = gz = 0; return; }
  if (!Gr || drive < 0) return;
  pilotV = v;
  if (fabsf(x - gx) + fabsf(z - gz) > 4) {
    gx = x; gz = z; pilotDone = 0;
    if (!graph_nearest(x, world_ground(x, z), z, &misE_[1], &misS_[1])) return;
    kxn_graph_dist(Gr->nnode, Gr->nedge, &Gr->edge[0].a, &Gr->edge[0].b, (int)(sizeof(CEdge) / sizeof(short)), edgeL, misE_[1], misS_[1], misDist_[1]);
    if (pilot == 2 && !cars[drive].turn) route_next(&cars[drive]);
  }
  if (!pilot) pilot = 1;
}
int cars_pilot_there(void) { return pilotDone; }
void cars_update(void) {
  float dt = 1.0f / 60;
  if (Gr && W.time % 6 == 0) traffic_stream(0);
  float grip = S.maps[W.map].interior ? 1.0f : kxw_grip(&g_wx); /* mokro, kałuże, śnieg */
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
        { /* auto ani drgnie mimo gazu albo leży na boku: podpowiedź i powrót na jezdnię */
          const KxBody *kb = kxp_body(v->body);
          int bad = Gr && fabsf(c->speed) < 0.5f && (thr != 0 || (kb && 1 - 2 * (kb->q[0] * kb->q[0] + kb->q[2] * kb->q[2]) < 0.5f));
          c->wedgeT = bad ? c->wedgeT + 1 : c->wedgeT > 0 ? c->wedgeT - 1 : 0;
          if (c->wedgeT == 100) ui_toast("R — wróć autem na jezdnię");
          if (c->wedgeT > 60 && in.pressed[BTN_RELOAD] && car_rescue(c)) { c->wedgeT = 0; sfx_play(SFX_CAR); camInit = 1; continue; }
        }
        if (enterT > 0) enterT--;
        else if (in.pressed[BTN_A] && fabsf(c->speed) < 2.5f) { v->throttle = 0; v->brakeIn = 1; cars_exit(); continue; }
      } else { thr = 0; v->brakeIn = 1; }
      v->throttle = dead ? 0 : thr; v->steerIn = st;
      if (pilot && Gr) {
        static int still;
        if (pilot == 1) { pilot = 2; pilot_start(c); still = 0; }
        ai_drive(i);
        if (dead) v->throttle = 0;
        still = pilotV > 0 && !pilotDone && fabsf(c->speed) < 0.6f && v->throttle != 0 ? still + 1 : still > 2 ? still - 2 : 0;
        if (still > 60 * 9) { fprintf(stderr, "[bot] AUTO ZAKLINOWANE %.1f,%.1f kąt %.2f — wraca na pas\n", c->x, c->z, c->ang); still = 0; car_rescue(c); }
      }
    } else if (c->ai) {
      if (c->cop) cop_drive(i); else ai_drive(i);
      if (dead) v->throttle = 0;
    } else {
      v->throttle = 0; v->steerIn = 0; v->brakeIn = 0.4f; v->handbrake = 1; /* zaparkowane: na ręcznym */
    }
  }
  kxp_step(dt);
  if (KX_ENV("KX_PHYSDBG") && drive >= 0) {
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
      W.px = c->x; W.pz = c->z; W.gy = c->y;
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
  int up = town_level(c->x, c->y, c->z);
  for (; d < want && !up; d += 0.2f)
    if (world_solid_at(c->x - fx * d, c->z - fz * d)) { d -= 0.3f; break; }
  camDist += (d - camDist) * 0.2f;
  if (camDist > d) camDist = d;
  /* wysokość z nadwozia (krawężniki, podskoki) — wygładzona, żeby kamera nie trzęsła się z zawieszeniem */
  KxVehicle *v = kxv(c->veh);
  float by = v ? kxp_body(v->body)->p.y - rideH[c->type] : 0;
  camY += (by - camY) * fminf(0.35f, 0.12f + fabsf(c->speed) * 0.02f);
  if (fabsf(by - camY) > 1.5f) camY = by;
  float tx = c->x, ty = camY + 0.62f, tz = c->z;
  float px = c->x - fx * camDist, py = camY + 1.25f + camDist * 0.08f, pz = c->z - fz * camDist;
  float cg = world_ground_at(px, py, pz) + 0.35f; /* wzgórza: kamera nie wchodzi pod ziemię */
  if (py < cg) py = cg;
  cam->pos = v3(px, py, pz);
  cam->yaw = atan2f(tx - px, tz - pz);
  float hd = sqrtf((tx - px) * (tx - px) + (tz - pz) * (tz - pz));
  cam->pitch = atan2f(ty - py, hd);
  cam->fov = (float)g_cfg.fov + fminf(10, fabsf(c->speed) * 0.7f);
  if (KX_ENV("KX_CAR")) fprintf(stderr, "auto %.2f %.2f ang %.2f v %.2f | kam %.2f %.2f yaw %.2f\n", c->x, c->z, c->ang, c->speed, px, pz, cam->yaw);
  return 1;
}

void cars_lights(int night) {
  /* reflektory: auto gracza i najbliższe auta AI */
  if (!night && g_rainK < 0.25f && !S.maps[W.map].interior) return; /* w pogodny dzień jeżdżą bez świateł */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || (!c->ai && i != drive)) continue;
    float d = fabsf(c->x - W.px) + fabsf(c->z - W.pz);
    if (i != drive && d > 30) continue;
    float fx = fwdx(c->ang), fz = fwdz(c->ang);
    float k = night ? 1.0f : 0.25f, L = VS[c->type].L;
    /* reflektory jako światło stożkowe skierowane w jezdnię przed autem */
    if (i == drive || d < 16) r_spot(c->x + fx * (L + 0.1f), c->y + 0.62f, c->z + fz * (L + 0.1f), fx, -0.16f, fz, 0.8f, 1.7f * k, 1.55f * k, 1.2f * k, 9.0f);
  }
}

void cars_draw(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float d2 = (c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz);
    if (d2 > 90 * 90) continue;
    if (!r_visible_sphere(c->x, c->y + 0.6f, c->z, 1.8f)) continue;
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
      float on = S.maps[W.map].interior ? 1 : fmaxf(CLAMP((g_nightK - 0.3f) * 4, 0, 1), g_rainK > 0.25f ? 0.7f : 0); /* pozycyjne po zmroku i w deszczu */
      float rear = on * 0.45f + (v->brakeIn > 0.1f ? 0.55f : 0);                                                   /* stop przy hamowaniu */
      for (int s = -1; s <= 1; s += 2) {
        if (on > 0.02f) r_glow(c->x + fx * (vs->L + 0.12f) + lx * 0.3f * s, c->y + 0.5f, c->z + fz * (vs->L + 0.12f) + lz * 0.3f * s, 0.2f, 0.75f * on, 0.68f * on, 0.5f * on);
        if (rear > 0.02f) r_glow(c->x - fx * (vs->L + 0.1f) + lx * 0.32f * s, c->y + 0.42f, c->z - fz * (vs->L + 0.1f) + lz * 0.32f * s, 0.12f, 1.1f * rear, 0.09f * rear, 0.05f * rear);
      }
      if (c->cop) { /* koguty: czerwono-niebieskie błyski */
        float ph = fmodf(g_time * 3 + i, 1.0f);
        r_glow(c->x - fx * 0.1f, c->y + 0.96f, c->z - fz * 0.1f, 0.5f, ph < 0.5f ? 1.6f : 0.1f, 0.1f, ph < 0.5f ? 0.1f : 1.8f);
      }
      if (c->type == VT_TAXI && on > 0.02f) r_glow(c->x - fx * 0.16f, c->y + 0.92f, c->z - fz * 0.16f, 0.3f, 0.8f, 0.6f, 0.2f);
      /* spaliny przy ruszaniu i na zimno */
      if (fabsf(c->speed) > 0.3f && d2 < 30 * 30) {
        float ph = fmodf(g_time * 1.6f + i * 0.3f, 1.0f);
        r_puff(c->x - fx * (vs->L + 0.15f + ph * 0.6f), c->y + 0.18f + ph * 0.25f, c->z - fz * (vs->L + 0.15f + ph * 0.6f), 0.12f + ph * 0.25f, 0.35f, 0.34f, 0.33f, 0.18f * (1 - ph));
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
  aiTarget = 0;
}

/* prędkościomierz (mph) */
void cars_debug(void) {
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    KxVehicle *v = kxv(c->veh);
    if (!c->alive || !v || (i != drive && !c->ai)) continue;
    KxBody *b = kxp_body(v->body);
    V3 up = kxp_dir(v->body, v3(0, 1, 0));
    printf("[auto %d%s thr=%.1f br=%.1f st=%.1f hb=%.0f sl=%d odc=%d s=%.1f] %.2f,%.2f,%.2f ang=%.2f v=%.2f bieg=%d obr=%.2f przechył=%.1f° ugięcie=%.3f/%.3f/%.3f/%.3f poślizg=%.2f hp=%.0f\n", i, i == drive ? " GRACZ" : "", v->throttle, v->brakeIn, v->steerIn, v->handbrake, kxp_body(v->body)->sleeping, c->e, c->s,
           b->p.x, b->p.y, b->p.z, c->ang, c->speed, v->gear, v->rpm, acosf(fminf(1, up.y)) * 57.3f, v->compress[0], v->compress[1], v->compress[2], v->compress[3], v->slip[2], c->hp);
    if (i != drive && !KX_ENV("KX_ALLCARS")) break;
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
