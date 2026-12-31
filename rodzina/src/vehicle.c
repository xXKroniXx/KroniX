/* Samochody: realistyczna fizyka (silnik: kx_phys — zawieszenie, opony z poślizgiem, zderzenia),
 * kamera zza auta, zaparkowane auta do „pożyczenia”, ruch uliczny po grafie ulic miasta (światła,
 * pierwszeństwo, autostrada); auta istnieją tylko w okolicy gracza.
 * Jednostki: 1 kafel ≈ 1,9 m, prędkość w kaflach/s, masa w kg. Model auta ma przód w +x. */
#include "kx_nav.h"
#include "kx_weather.h"
extern KxWeather g_wx;
#include "engine.h"
#include "kx_ui.h"
#include "kx_prof.h"
#include "kx_coll.h"
#include "kx_phys.h"
#include <math.h>
int city_tile(int x, int z);

#include "auta_int.h"
#include "lokale.h"
#include "graf.h"
#include "tramwaj.h"
#include "woda.h"
#include "kx_water.h"
#include "law_int.h"

Car cars[MAXCARS];
int ncars, drive = -1;
static int genCars; /* ile razy lista aut zaczynała się od nowa: numery aut sprzed tego są nieważne */
static int enterT;
static GMesh carFar[VT_N][2]; /* na dal: wszystko poza lakierem i szybami, razem z kołami */
static GMesh carPaint[VT_N][3], carRest[VT_N][3], carGlass[VT_N][3], carSign[VT_N][4], wheelMesh[3][3], steerMesh[VT_N][2] /* każda klasa auta ma swoją kierownicę */; /* [..][1] = wersja uproszczona na średnią odległość, [2] = na dal i do cieni */
static int cabLook; static float cabYaw, cabPit; /* oględziny kabiny w testach: debug auto patrz */
void cars_cabin_look(int on, float yaw, float pit) { cabLook = on; cabYaw = yaw; cabPit = pit; }
static float camPit, camYaw, camOff, camDist = 3.6f, camT;
static int camInit;

static const uint32_t COLS[NCOL] = {0xFF1C1E24, 0xFF5A1C22, 0xFF2A4A34, 0xFF2C3A5A, 0xFF8A7A5A, 0xFF3A2E26, 0xFFB8AC90, 0xFF6A6E74};

/* ---------------------------------------------------------------- typy pojazdów */
const int VPRICE[VT_N] = {450, 620, 1400, 2600, 380, 0, 700, 520, 1100, 1250, 1500, 1200, 190, 640, 1900, 3900, 980, 2950, 1650, 900};
const VSpec VS[VT_N] = {
  {"Bolt Model B", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 13.0f, 7.5f, 1.9f, 0, 0, 0.97f},
  {"Falcon Coupé", 0.98f, 0.41f, 0.17f, 0.58f, -0.58f, 14.5f, 8.5f, 2.0f, 0, 0, 0.92f},
  {"Celeste Roadster", 0.95f, 0.40f, 0.18f, 0.57f, -0.57f, 16.5f, 9.5f, 2.2f, 0, 0, 0.90f},
  {"Lassiter V16", 1.36f, 0.45f, 0.18f, 0.88f, -0.82f, 14.0f, 6.5f, 1.6f, 1, 0xFF15161A, 1.27f},
  {"City Cab", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 12.5f, 7.0f, 1.9f, 1, 0xFFE0B020, 0.97f},
  {"Police Interceptor", 1.05f, 0.42f, 0.17f, 0.62f, -0.62f, 15.5f, 9.0f, 2.0f, 1, 0xFF15161A, 0.97f},
  {"Hartman Van", 1.15f, 0.47f, 0.19f, 0.72f, -0.68f, 10.5f, 5.5f, 1.5f, 0, 0, 1.07f},
  {"Hartman Pickup", 1.12f, 0.44f, 0.18f, 0.7f, -0.66f, 12.0f, 6.5f, 1.7f, 0, 0, 1.04f},
  {"Hartman Stake Truck", 1.57f, 0.56f, 0.238f, 1.086f, -0.903f, 9.8f, 4.4f, 1.3f, 0, 0, 1.36f},
  {"Hartman Coal Truck", 1.57f, 0.56f, 0.238f, 1.086f, -0.903f, 8.8f, 3.8f, 1.25f, 0, 0, 1.36f},
  {"Hartman Tanker", 1.57f, 0.56f, 0.238f, 1.086f, -0.903f, 9.0f, 3.9f, 1.25f, 0, 0, 1.36f},
  {"Hartman Moving Van", 1.57f, 0.56f, 0.238f, 1.086f, -0.903f, 9.4f, 4.1f, 1.25f, 0, 0, 1.36f},
  {"Bolt Tudor '26", 0.90f, 0.375f, 0.17f, 0.52f, -0.52f, 9.6f, 4.6f, 1.55f, 0, 0, 0.79f},
  {"Bolt Woodie", 1.08f, 0.42f, 0.17f, 0.62f, -0.62f, 12.4f, 6.9f, 1.75f, 0, 0, 0.97f},
  {"Falcon Aerolite", 1.14f, 0.435f, 0.175f, 0.70f, -0.62f, 17.6f, 8.8f, 2.15f, 0, 0, 1.045f},
  {"Celeste Speedster", 1.12f, 0.415f, 0.18f, 0.72f, -0.62f, 21.0f, 11.0f, 2.45f, 0, 0, 1.07f},
  {"Bolt Special", 0.95f, 0.405f, 0.18f, 0.57f, -0.57f, 18.6f, 11.6f, 2.35f, 0, 0, 0.915f},
  {"Lassiter Phaeton", 1.36f, 0.45f, 0.18f, 0.88f, -0.82f, 15.6f, 7.6f, 1.75f, 0, 0, 1.27f},
  {"Lassiter Hearse", 1.36f, 0.45f, 0.18f, 0.88f, -0.82f, 12.6f, 5.6f, 1.55f, 1, 0xFF15161A, 1.27f},
  {"City Ambulance", 1.36f, 0.45f, 0.18f, 0.88f, -0.82f, 14.4f, 6.8f, 1.65f, 1, 0xFFE6E0D0, 1.27f},
};

static int dbgShow; /* debug carshow: ludzie także w stojących autach */
static int cockpit; /* widok z kabiny (C); poza jazdą = g_carview */
static KxHead eyeH; static KxWheel eyeW;
static void cabin_head(const Car *c, const KxVehicle *v, float dt);
static int lookK, lookPit; static float lookA; /* rozmowa przez okno: głowa sama zwraca się ku policjantowi */
static float modeT = -9; /* kiedy przełączono tryb jazdy */
static int captive, capHold, capEmpty, limMph; /* gracz wieziony na tylnej kanapie radiowozu; konwój stoi */
static int copLvl; /* odznaki 1..5: ilu jedzie, jak blisko się trzymają i czy taranują */
static int copSoft; /* zatrzymanie do kontroli: patrol trzyma się z tyłu, nie taranuje */

/* ---------------------------------------------------------------- pomocnicze */

/* ---------------------------------------------------------------- fizyka (kx_phys) */
#define GRAV 5.16f /* 9,81 m/s² w kaflach (1 kafel ≈ 1,9 m) */
const float VMASS[VT_N] = {1400, 1250, 1100, 2300, 1450, 1550, 1900, 1650, 3300, 4600, 4200, 3800, 1000, 1600, 1500, 1380, 880, 2050, 2450, 2350};
static const CityDef *Gr;
static float phys_ground(void *ctx, float x, float y, float z) { (void)ctx; float g, n; if (Gr && lok_hala(x, y, z, &g)) return g; g = world_ground_at(x, y, z); return y < g - 0.28f && Gr && woda_wall(x, z, &n, &n, &n) ? -99 : g; } /* pod koroną nabrzeża jest mur, nie ulica */
static float phys_water(void *ctx, float x, float z, float *vx, float *vz) { (void)ctx; if (!Gr || kxwa_sd(x, z) < -0.5f) return -1e6f; kxwa_flow(x, z, vx, vz); return kxwa_h(x, z); }
static int phys_level(void *ctx, float x, float y, float z) { (void)ctx; return town_level(x, y, z); }
static int phys_barrier(void *ctx, V3 p, V3 *n, float *depth) {
  (void)ctx;
  n->y = 0;
  return town_barrier(p.x, p.y, p.z, 0, &n->x, &n->z, depth) || (Gr && woda_barrier(p.x, p.y, p.z, &n->x, &n->z, depth));
}
static int phys_inside(void *ctx, int body, V3 p, V3 *n, float *depth) { (void)ctx; const KxBody *b = kxp_body(body); return Gr && b && lok_auto(b->p, p, n, depth); }
static int phys_solid(void *ctx, int ix, int iz) { (void)ctx; int c = city_tile(ix, iz); return c != '~' && tile_move_solid(c); } /* do wody można wpaść */
static void phys_surface(void *ctx, float x, float y, float z, float *mu, float *roll);
static void phys_world_setup(void) {
  KxPhysWorld *w = kxp_world();
  w->gravity = v3(0, -GRAV, 0);
  w->ground = phys_ground; w->solid = phys_solid; w->level = phys_level; w->barrier = phys_barrier; w->inside = phys_inside; w->surface = phys_surface; w->water = phys_water; w->ctx = NULL;
  w->coll = city_coll(); w->collH = 0.7f; w->collMask = KXC_CAR;
  w->substeps = 4; w->iters = 6;
}
static void phys_surface(void *ctx, float x, float y, float z, float *mu, float *roll) { /* przyczepność i opór nawierzchni */
  (void)ctx; *mu = *roll = 1;
  if (S.maps[W.map].interior || town_level(x, y, z)) return;
  switch (city_tile((int)floorf(x), (int)floorf(z))) {
    case ':': *mu = 0.93f; *roll = 1.5f; break;                        /* bruk */
    case '"': case 'T': *mu = 0.64f; *roll = 4.5f; break;              /* trawa */
    case ';': case 'N': case '^': *mu = 0.60f; *roll = 5.5f; break;    /* łąka */
    case 'l': *mu = 0.74f; *roll = 2.6f; break;                        /* ziemia */
    case '/': case 'E': *mu = 0.70f; *roll = 2.4f; break;              /* żwir */
    case 'v': *mu = 0.52f; *roll = 8.0f; break;                        /* piasek */
    default: break;
  }
  if (g_wx.puddle > 0.05f && y < 0.5f) { float p = r_puddle_at(x, z); *mu *= 1 - 0.07f * p; *roll += 1.4f * p; } /* kałuża ciągnie za koło */
}
/* silnik i napęd każdego typu: moment [Nm], obroty, przełożenia; obok głos (cylindry, długość rury, tłumik) */
const CarDrive DRIVE[VT_N] = {
  {{205, 580, 1600, 3700, 3, {2.90f, 1.62f, 1}, 3.5f, 4.11f, 0, 0, 0.48f, 2}, {4, 0, 2.7f, 400, 0.62f, 0.60f, 0.70f}},
  {{250, 600, 1900, 4100, 3, {2.75f, 1.58f, 1}, 3.4f, 3.90f, 0, 0, 0.42f, 2}, {8, 1, 2.4f, 470, 0.60f, 0.40f, 0.55f}},
  {{275, 640, 2100, 4400, 3, {2.55f, 1.52f, 1}, 3.2f, 3.70f, 0, 0, 0.34f, 2}, {8, 0, 2.2f, 620, 0.34f, 0.45f, 0.60f}},
  {{440, 480, 1500, 3700, 3, {2.60f, 1.50f, 1}, 3.2f, 4.30f, 0, 0, 0.50f, 2}, {16, 1, 3.2f, 330, 0.18f, 0.16f, 0.25f}},
  {{205, 560, 1500, 3600, 3, {2.90f, 1.62f, 1}, 3.5f, 4.11f, 0, 0, 0.48f, 2}, {6, 0, 2.7f, 380, 0.50f, 0.50f, 0.65f}},
  {{265, 600, 1900, 4100, 3, {2.75f, 1.58f, 1}, 3.4f, 3.90f, 0, 0, 0.40f, 2}, {8, 1, 2.5f, 450, 0.52f, 0.38f, 0.50f}},
  {{225, 540, 1400, 3400, 3, {3.10f, 1.70f, 1}, 3.7f, 4.60f, 0, 0, 0.55f, 2}, {4, 0, 2.9f, 380, 0.72f, 0.66f, 0.85f}},
  {{230, 560, 1500, 3500, 3, {3.00f, 1.66f, 1}, 3.6f, 4.30f, 0, 0, 0.50f, 2}, {6, 0, 2.9f, 410, 0.58f, 0.55f, 0.80f}},
  {{390, 450, 1200, 2700, 4, {5.20f, 2.90f, 1.65f, 1}, 6.0f, 5.80f, 0, 0, 0.68f, 2}, {6, 0, 3.6f, 300, 0.66f, 0.70f, 1.0f}},
  {{440, 440, 1150, 2600, 4, {5.40f, 2.95f, 1.66f, 1}, 6.2f, 6.20f, 0, 0, 0.74f, 2}, {6, 0, 3.8f, 280, 0.70f, 0.74f, 1.0f}},
  {{430, 450, 1150, 2600, 4, {5.30f, 2.90f, 1.65f, 1}, 6.1f, 6.10f, 0, 0, 0.72f, 2}, {6, 0, 3.7f, 290, 0.64f, 0.70f, 1.0f}},
  {{410, 450, 1200, 2700, 4, {5.20f, 2.90f, 1.65f, 1}, 6.0f, 5.90f, 0, 0, 0.70f, 2}, {6, 0, 3.6f, 300, 0.60f, 0.66f, 0.95f}},
  {{118, 460, 1050, 2500, 3, {3.10f, 1.80f, 1}, 4.0f, 4.30f, 0, 0, 0.62f, 2}, {4, 0, 2.3f, 340, 0.84f, 0.85f, 1.0f}},
  {{215, 570, 1500, 3600, 3, {2.95f, 1.64f, 1}, 3.6f, 4.20f, 0, 0, 0.52f, 2}, {4, 0, 2.8f, 390, 0.64f, 0.62f, 0.75f}},
  {{300, 560, 1900, 4000, 3, {2.60f, 1.52f, 1}, 3.2f, 3.60f, 0, 0, 0.27f, 2}, {8, 0, 2.9f, 430, 0.30f, 0.24f, 0.35f}},
  {{410, 650, 2300, 4700, 3, {2.45f, 1.48f, 1}, 3.1f, 3.45f, 0, 0, 0.32f, 2}, {8, 0, 1.9f, 690, 0.22f, 0.44f, 0.55f}},
  {{300, 720, 2300, 4700, 3, {2.60f, 1.52f, 1}, 3.2f, 3.80f, 0, 0, 0.40f, 2}, {8, 1, 1.3f, 780, 0.12f, 0.70f, 0.80f}},
  {{450, 500, 1700, 3900, 3, {2.55f, 1.50f, 1}, 3.1f, 4.10f, 0, 0, 0.46f, 2}, {12, 1, 2.9f, 390, 0.22f, 0.18f, 0.28f}},
  {{420, 480, 1500, 3600, 3, {2.70f, 1.55f, 1}, 3.3f, 4.40f, 0, 0, 0.55f, 2}, {8, 0, 3.3f, 320, 0.24f, 0.18f, 0.28f}},
  {{430, 520, 1600, 3800, 3, {2.75f, 1.56f, 1}, 3.3f, 4.40f, 0, 0, 0.55f, 2}, {8, 0, 2.9f, 370, 0.34f, 0.26f, 0.40f}},
};
/* klakson według klasy auta: małe auto pika wyżej, limuzyna i sportowe mają dwie trąbki w tercji, ciężarówka jedną niską */
static const KxHornSpec *horn_of(int t) {
  static const KxHornSpec K[5] = {{349, 0, 0.40f, 0.92f}, {311, 1.26f, 0.38f, 1}, {277, 1.26f, 0.30f, 1.05f}, {233, 0, 0.30f, 1.10f}, {330, 1.335f, 0.50f, 1}};
  return &K[t == VT_LIMO || t == VT_AERO || t == VT_HEARSE || t == VT_PHAETON ? 2 : t == VT_TRUCK || t == VT_COAL || t == VT_TANKER || t == VT_BOXTRUCK || t == VT_VAN ? 3 : t == VT_SPEEDSTER || t == VT_SPECIAL || t == VT_ROADSTER ? 4 : t == VT_TUDOR || t == VT_PICKUP || t == VT_COUPE ? 0 : 1];
}
static void horn_at(const Car *c, float k) { float dx = c->x - W.px, dz = c->z - W.pz, d = sqrtf(dx * dx + dz * dz); if (d < 24) sfx_play_pan(SFX_HORN, k / (1 + 0.24f * (d + 2)), CLAMP((dx * -cosf(W.yaw) + dz * sinf(W.yaw)) / fmaxf(d, 0.5f) * 0.6f, -0.6f, 0.6f)); }
/* parametry fizyczne auta z jego specyfikacji (wymiary, osie, osiągi) */
static KxVehicle veh_template(int t, float *rideH) {
  const VSpec *vs = &VS[t];
  KxVehicle v; KxCarSpec cs = DRIVE[t].s;
  memset(&v, 0, sizeof v);
  float m = VMASS[t], my = -0.1f, wz = vs->W - 0.04f;
  v.mount[0] = v3(vs->wfx, my, -wz); v.mount[1] = v3(vs->wfx, my, wz);
  v.mount[2] = v3(vs->wrx, my, -wz); v.mount[3] = v3(vs->wrx, my, wz);
  v.wheelR = vs->wr; v.rest = 0.16f;
  float load = m * GRAV * 0.25f, comp = 0.066f; /* resory piórowe z epoki: miękko, z wyraźnym przechyłem i nurkowaniem */
  v.k = load / comp; v.c = 2.0f * 0.27f * sqrtf(v.k * m * 0.25f); v.antiroll = 0.20f; v.antirollR = 0.05f; v.lift = 0.08f;
  v.maxSteer = 0.80f * CLAMP((vs->wfx - vs->wrx) / 1.24f, 1.0f, 1.22f); v.steerFade = 0.16f; /* ciasne ulice: mały promień przy parkowaniu, spokojnie przy prędkości */
  v.assist = 0.75f; cs.vmax = vs->vmax; cs.mu = 0.85f + (vs->grip - 1.5f) * 0.3f;
  kxv_tune(&v, &cs, m, GRAV, 1.9f);
  /* wysokość środka nadwozia nad ziemią w spoczynku: koło + zawieszenie ugięte pod ciężarem */
  *rideH = -(my - (v.rest - comp)) + vs->wr;
  return v;
}
float rideH[VT_N];
/* obrys zderzeń zmierzony na siatkach (KX_OBRYS=1): połówka długości ze zderzakami i szerokości z błotnikami; kabina: x od, x do, połówka szerokości, góra */
static const float OBRYS[VT_N][6] = {
  {1.115f, 0.432f, -0.80f, 0.30f, 0.33f, 0.83f}, {1.045f, 0.424f, -0.34f, 0.30f, 0.33f, 0.80f}, {1.015f, 0.417f, -0.20f, 0.25f, 0.27f, 0.73f}, {1.425f, 0.460f, -1.10f, 0.42f, 0.36f, 0.88f},
  {1.115f, 0.432f, -0.80f, 0.30f, 0.33f, 0.83f}, {1.115f, 0.432f, -0.80f, 0.30f, 0.33f, 0.83f}, {1.215f, 0.480f, -1.10f, 0.36f, 0.41f, 1.01f}, {1.185f, 0.450f, -0.18f, 0.30f, 0.345f, 0.85f},
  {1.595f, 0.570f, -1.58f, 1.30f, 0.575f, 1.09f}, {1.595f, 0.562f, -1.58f, 1.30f, 0.57f, 1.10f}, {1.590f, 0.562f, -1.55f, 1.30f, 0.52f, 1.24f}, {1.610f, 0.562f, -1.57f, 1.30f, 0.56f, 1.42f},
  {0.965f, 0.385f, -0.58f, 0.25f, 0.31f, 0.84f}, {1.145f, 0.432f, -0.90f, 0.30f, 0.34f, 0.84f}, {1.205f, 0.462f, -0.69f, 0.34f, 0.355f, 0.81f}, {1.185f, 0.426f, -0.10f, 0.20f, 0.24f, 0.70f},
  {0.970f, 0.405f, -0.20f, 0.20f, 0.20f, 0.64f}, {1.425f, 0.460f, -0.90f, 0.30f, 0.36f, 0.80f}, {1.425f, 0.460f, -1.20f, 0.42f, 0.40f, 0.91f}, {1.425f, 0.460f, -1.20f, 0.47f, 0.375f, 0.98f},
};
static int car_spawn_phys(Car *c) {
  KxVehicle t = veh_template(c->type, &rideH[c->type]);
  float g = world_ground_at(c->x, c->y, c->z);
  if (c->y != 0) for (int k = 0; k < 4; k++) { const float l = (k & 1 ? 0.7f : -0.7f) * OBRYS[c->type][0], s = (k & 2 ? 0.86f : -0.86f) * OBRYS[c->type][1]; g = fmaxf(g, world_ground_at(c->x + fwdx(c->ang) * l - fwdz(c->ang) * s, c->y, c->z + fwdz(c->ang) * l + fwdx(c->ang) * s)); } /* najazdy podnośnika: grunt jest tylko pod kołami */
  c->veh = kxv_create(v3(c->x, g + rideH[c->type], c->z), c->ang, v3(OBRYS[c->type][0], 0.25f, OBRYS[c->type][1]), VMASS[c->type], &t);
  if (c->veh >= 0) { const float *o = OBRYS[c->type]; KxBody *b = kxp_body(kxv(c->veh)->body); float y0 = 0.60f; b->topHe = v3((o[3] - o[2]) * 0.5f, (o[5] - y0) * 0.5f, o[4]); b->topC = v3((o[2] + o[3]) * 0.5f, (o[5] + y0) * 0.5f - rideH[c->type], 0); }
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
int crew_fpp(void) { return drive >= 0 ? cockpit : g_carview; }

/* postać w obrysie auta (najechało albo podjechało w korku): wypchnij najkrótszą drogą na zewnątrz */
int cars_push_out(float *x, float *z, float gy, float r) {
  int any = 0;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || i == drive || c->y - gy > 0.62f || gy - c->y > 1.0f) continue; /* pod autem na podnośniku się przechodzi */
    float dx = *x - c->x, dz = *z - c->z, fx = fwdx(c->ang), fz = fwdz(c->ang), a = VS[c->type].L * g_spaceK + r + 0.04f, b = VS[c->type].W * g_spaceK + r + 0.03f;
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
    if (!c->alive || i == drive || c->y - W.gy > 0.62f || W.gy - c->y > 1) continue;
    /* prostokąt auta w jego układzie */
    float dx = x - c->x, dz = z - c->z;
    float lx = dx * fwdx(c->ang) + dz * fwdz(c->ang);
    float lz = -dx * fwdz(c->ang) + dz * fwdx(c->ang);
    if (fabsf(lx) < VS[c->type].L * g_spaceK + 0.03f + r && fabsf(lz) < VS[c->type].W * g_spaceK + 0.02f + r) return 1;
  }
  return 0;
}

/* ---------------------------------------------------------------- graf ulic: pasy, łuki, światła */
/* geometria sieci: graf.c; tu tylko to, co wie konkretne auto */
static float edge_len(int e) { return edgeL[e]; }
static struct { short car, ban; int t, banT; } nodeLock[GR_N]; /* ban: kto przetrzymał skrzyżowanie, ustępuje innym */
static void turn_make(const Car *c, Turn *T) { gr_turn(T, c->e, c->dir, c->lane, c->ne, c->nd, c->nlane); }
/* punkt trasy w odległości d przed autem (odcinek → łuk → następny odcinek) */
static void route_pt(const Car *c, const Turn *T, float d, float *x, float *y, float *z) {
  float r;
  if (!c->turn) {
    if (c->s + d <= T->sT) { lane_pt(c->e, c->dir, c->lane, c->s + d, x, y, z); return; }
    r = c->s + d - T->sT;
  } else r = c->q * T->len + d;
  if (r <= T->len) { gr_turn_at(T, r, x, z); *y = c->y; return; }
  lane_pt(c->ne, c->nd, c->nlane, T->s0 + r - T->len, x, y, z);
}
/* ---- pościg: odległości po ulicach od miejsca, gdzie ostatnio widziano gracza */
static float nodeDist[GR_N], chX, chY, chZ, chS;
static int chE = -1, chT = -9999, copWant;
static void chase_dist(void) {
  if (W.time - chT < 20 && W.time >= chT) return;
  chT = W.time;
  if (!graph_nearest(chX, chY, chZ, &chE, &chS)) return;
  gr_dist(chE, chS, nodeDist);
}
/* cele jazdy: 0 — auto fabularne, 1 — autopilot auta gracza (test); osobne pola odległości po sieci ulic */
static float misDist_[2][GR_N], misS_[2], pilotV;
static int misE_[2] = {-1, -1}, pilotDone;
#define MSLOT(c) ((c) == &cars[0] + drive)
static int mis_route_next(Car *c, int n) { int q = MSLOT(c); return gr_next(n, misE_[q], misS_[q], misDist_[q], c->e, 200); }
static int cop_route_next(Car *c, int n) { return gr_next(n, chE, chS, nodeDist, c->e, 60); } /* najkrótsza droga do celu pościgu */
static int tram_at(float x, float z, float r) { const TBox *b; for (int i = 0, n = trm_box(&b); i < n; i++) { float dx = x - b[i].x, dz = z - b[i].z, c = cosf(b[i].ang), s = -sinf(b[i].ang); if (fabsf(dx * c + dz * s) < TW_L + r - 1 && fabsf(-dx * s + dz * c) < 1.45f) return 1; } return 0; }
static int lane_free(const Car *c, int lane) {
  if (Mi && trm_side(c->e, c->dir, 1, c->s) > 0) return 0; /* przed wysepką przystanku nikt nie zmienia pasa */ /* na sąsiednim pasie nikt nie jedzie obok */
  float x, y, z; lane_pt(c->e, c->dir, lane, c->s, &x, &y, &z);
  for (int j = 0; j < ncars; j++) { const Car *o = &cars[j]; if (o == c || !o->alive) continue; float dx = o->x - x, dz = o->z - z; if (dx * dx + dz * dz < 4.2f * 4.2f) return 0; }
  return !tram_at(x, z, 5.4f);
}
static void route_next(Car *c) { /* wybór dalszej drogi na końcu odcinka */
  int n = edge_end(c->e, c->dir), best = -1, nl = lanes_of(c->e), forced = 0, isl = Mi && Mi->road.isle0 && Mi->road.isle0[n + 1] > Mi->road.isle0[n];
  float x, y, z, ux, uz, vx, vz, bw = -1;
  edge_pt(c->e, c->dir, edge_len(c->e), &x, &y, &z, &ux, &uz);
  for (int k = 0; k < nodeN[n]; k++) {
    int e = nodeE[n][k];
    if (e == c->e && nodeN[n] > 1) continue;
    int d = gr_out(e, n); char ty = gr_typ(e);
    if (nodeN[edge_end(e, d)] < 2 && nodeN[n] > 2) continue; /* nie w ślepe zakończenie ulicy */
    edge_pt(e, d, 0, &x, &y, &z, &vx, &vz);
    float dt = ux * vx + uz * vz, cr = ux * vz - uz * vx, w = (dt > 0.5f ? 1.6f : dt < -0.7f ? 0.1f : 0.8f) * (0.2f + (rand() % 1000) / 1000.0f) * (ty == 'H' ? 1.5f : ty == 'R' ? 0.4f : ty == 'N' ? 0.04f : ty == 'S' && gr_typ(c->e) != 'S' ? 0.6f : 1);
    if (nl > 1 && dt < 0.86f && (cr > 0 ? c->lane == 0 : c->lane == nl - 1)) w *= isl ? 0.0005f : 0.05f; /* skręca się z właściwego pasa: w lewo z lewego, w prawo z prawego */
    if (isl && dt < -0.7f) w *= 0.001f; /* na placu z wysepką nikt nie zawraca przez jej środek */
    if (w > bw) { bw = w; best = e; }
  }
  if (c->cop) { int k = cop_route_next(c, n); if (k >= 0) best = k, forced = 1; }
  else if (c->mis || (pilotV > 0 && MSLOT(c))) { int k = mis_route_next(c, n); if (k >= 0) best = k, forced = 1; }
  if (c == &cars[0] + drive && drive >= 0 && pilotV > 0) /* autopilot w pościgu: na tym samym odcinku skręca tam, gdzie ścigany */
    for (int j = 0; j < ncars; j++) if (cars[j].alive && cars[j].mis && j != drive && cars[j].e == c->e && cars[j].dir == c->dir) for (int k = 0; k < nodeN[n]; k++) if (nodeE[n][k] == cars[j].ne && cars[j].ne != c->e) best = nodeE[n][k];
  c->ne = best >= 0 ? best : c->e;
  c->nd = gr_out(c->ne, n);
  if (c->ne == c->e) c->nd = !c->dir;
  edge_pt(c->ne, c->nd, 0, &x, &y, &z, &vx, &vz);
  float dt = ux * vx + uz * vz, cr = ux * vz - uz * vx; int side = dt > 0.86f ? 0 : cr > 0 ? 1 : -1, nn = lanes_of(c->ne);
  if (nl > 1 && !c->turn) { /* zawczasu na właściwy pas, ale tylko gdy jest wolny */
    int wl = side > 0 ? nl - 1 : side < 0 ? 0 : nn < nl ? 0 : c->lane; (void)forced;
    if (wl != c->lane && edge_len(c->e) - c->s > 12 && lane_free(c, wl)) { c->yield += lane_off(c->e, c->lane) - lane_off(c->e, wl); c->lane = wl; }
  }
  c->nlane = nn > 1 ? (side > 0 ? nn - 1 : side < 0 ? 0 : nl > 1 ? c->lane : rand() % nn) : 0;
}
/* ---- skrzyżowanie: czy tor drugiego auta przetnie mój, zanim z niego zjadę */
static int paths_cross(const Turn *a, const Turn *b) {
  float P[2][7][2]; for (int k = 0; k < 7; k++) { gr_turn_at(a, a->len * k / 6, &P[0][k][0], &P[0][k][1]); gr_turn_at(b, b->len * k / 6, &P[1][k][0], &P[1][k][1]); }
  for (int i = 0; i < 7; i++) for (int j = 0; j < 7; j++) { float dx = P[0][i][0] - P[1][j][0], dz = P[0][i][1] - P[1][j][1]; if (dx * dx + dz * dz < 1.45f * 1.45f) return 1; }
  return 0;
}
/* wolno wjechać: rule jak gr_rule; zwraca 0, gdy trzeba ustąpić */
static int cross_clear(int i, const Car *c, const Turn *T, int n, int rule) {
  float nx, nz; gr_node(n, &nx, &nz);
  const TBox *tb; for (int q = 0, nb = trm_box(&tb); q < nb; q++) { /* tramwaj ma pierwszeństwo na torze, który właśnie zajmuje */
    if (hypotf(tb[q].x - nx, tb[q].z - nz) > 36) continue; float dx = tb[q].x - c->x, dz = tb[q].z - c->z, fx = fwdx(c->ang), fz = fwdz(c->ang), cs = cosf(tb[q].ang), sn = -sinf(tb[q].ang);
    if (cs * fx + sn * fz > 0.7f && dx * fx + dz * fz > 0 && fabsf(-dx * fz + dz * fx) < 0.9f) continue; /* jedzie przede mną po tym samym pasie */
    for (int a = 0; a <= 6; a++) { float px, pz; gr_turn_at(T, T->len * a / 6, &px, &pz); for (int k = 0; k < tb[q].np; k++) { float ex = tb[q].p[k][0] - px, ez = tb[q].p[k][1] - pz; if (ex * ex + ez * ez < 1.28f * 1.28f) return 0; } 
      if (rule != 2 && tb[q].v > 1) { float ex = px - tb[q].x, ez = pz - tb[q].z, f = ex * cs + ez * sn; if (f > 0 && f < 4 + tb[q].v * 5 && fabsf(-ex * sn + ez * cs) < 1.28f) return 0; } } /* z podporządkowanej: czeka, aż nadjeżdżający tramwaj przejedzie */
  }
  for (int j = 0; j < ncars; j++) {
    const Car *o = &cars[j]; if (j == i || !o->alive || fabsf(o->y - c->y) > 1.5f) continue;
    float dx = nx - o->x, dz = nz - o->z, d = sqrtf(dx * dx + dz * dz); if (d > 34) continue;
    if (o->e == c->ne && o->dir == c->nd && !o->turn && o->ai && o->s < T->s0 + VS[o->type].L + 2 * VS[c->type].L + 0.5f && o->speed < 1.0f && gr_rule(c->e, c->dir) != 0) return 0; /* za skrzyżowaniem korek: nie wjeżdża na środek */
    if (j == drive || !o->ai) { /* gracz: nie wiadomo, dokąd skręci, więc liczy się, że nadjeżdża */
      if (fabsf(o->speed) < 0.8f) continue;
      float to = (fwdx(o->ang) * dx + fwdz(o->ang) * dz) / fmaxf(d, 0.1f) * (o->speed < 0 ? -1 : 1), ax = c->x - o->x, az = c->z - o->z;
      if (rule && to > 0.75f && d / fabsf(o->speed) < 3.2f && !((ax * fwdx(o->ang) + az * fwdz(o->ang)) > 0 && fabsf(-ax * fwdz(o->ang) + az * fwdx(o->ang)) < 1.0f && d > sqrtf((nx - c->x) * (nx - c->x) + (nz - c->z) * (nz - c->z)))) return 0;
      continue;
    }
    if (edge_end(o->e, o->dir) != n || (o->e == c->e && o->dir == c->dir)) continue;
    Turn B; turn_make(o, &B);
    if (o->turn) { if (o->q < 0.8f && paths_cross(T, &B)) return 0; continue; }
    { float so = gr_stop(o->e, o->dir) - VS[o->type].L, sc = gr_stop(c->e, c->dir) - VS[c->type].L; /* minął linię, choć jeszcze nie skręca: już jest na skrzyżowaniu (razem minęli: pierwszy ma mniejszy numer) */
      if (o->s > so + 0.1f && (c->s < sc + 0.1f || j < i) && paths_cross(T, &B)) return 0; }
    int ro = gr_rule(o->e, o->dir); float left = B.sT - o->s, sp = fmaxf(o->speed, 0.5f);
    if (rule == 1 ? ro != 1 && left / sp < 3.6f && o->speed > 0.8f : T->left && !B.left && ro == rule && (rule != 2 || gr_light(o->e, o->dir) == 2) && left / sp < 3.0f && (o->speed > 0.8f || left < 6)) { if (paths_cross(T, &B)) return 0; }
  }
  return 1;
}

/* ---------------------------------------------------------------- tworzenie */
/* co jeździ i parkuje w okolicy (na 100): miasto, bogate adresy, przedmieścia i osady robotnicze, tor wyścigów */
static const struct { u8 type, w[4]; } MIX[] = {
  {VT_SEDAN, {20, 11, 16, 12}}, {VT_COUPE, {10, 9, 5, 12}}, {VT_ROADSTER, {4, 9, 2, 12}}, {VT_LIMO, {4, 12, 0, 6}}, {VT_TAXI, {14, 14, 3, 8}}, {VT_POLICE, {4, 4, 4, 4}},
  {VT_VAN, {8, 3, 7, 3}}, {VT_PICKUP, {5, 0, 14, 4}}, {VT_TUDOR, {12, 2, 27, 5}}, {VT_WAGON, {6, 5, 11, 4}}, {VT_AERO, {5, 13, 2, 8}}, {VT_SPEEDSTER, {1, 6, 0, 7}},
  {VT_SPECIAL, {1, 0, 4, 11}}, {VT_PHAETON, {3, 10, 0, 4}}, {VT_HEARSE, {1, 1, 2, 0}}, {VT_AMBUL, {2, 1, 3, 0}}};
static int okolica(float x, float z) { /* wiersz tabeli wyżej: 0 miasto, 1 bogato, 2 robotniczo, 3 rozrywka */
  int d = mi_zone(x, z); if (d < 0) return 2;
  int t = Mi->zone[d].typ, k = Mi->zone[d].kl; return t == DT_LEVEE ? 3 : k >= 3 ? 1 : k <= 1 ? 2 : 0;
}
static int car_pick(float x, float z, unsigned h, int parked) {
  static const struct { const char *id; u8 k; } R[] = {{"villa", 1}, {"michigan", 1}, {"outerdrive", 1}, {"lincolnpark", 1}, {"grantpark", 1}, {"gory", 2}, {"bungalowy", 2}, {"lotnisko", 2}, {"southside", 2}, {"stockyards", 2}, {"huta", 2}, {"polonia", 2}, {"doki", 2}, {"hawthorne", 3}, {"whitecity", 3}};
  int r = Mi ? -1 : region_at(W.map, x, z), k = Mi ? okolica(x, z) : 0, sum = 0;
  for (unsigned i = 0; r >= 0 && i < sizeof R / sizeof R[0]; i++) if (!strcmp(S.regions[r].id, R[i].id)) k = R[i].k;
#define MIXN ((int)(sizeof MIX / sizeof MIX[0]))
#define MIXW(i) (parked && (MIX[i].type == VT_TAXI || MIX[i].type == VT_POLICE || MIX[i].type >= VT_HEARSE) ? 0 : MIX[i].w[k])
  for (int i = 0; i < MIXN; i++) sum += MIXW(i);
  int q = (int)(h % (unsigned)sum);
  for (int i = 0; i < MIXN; i++) if ((q -= MIXW(i)) < 0) return MIX[i].type;
  return VT_SEDAN;
}
#define MAXPARK 1100
static struct { float x, z, ang; u8 type, col, taken, bay; int key; } parks[MAXPARK]; /* key: stały numer miejsca w nowym mieście, gdzie lista obejmuje tylko okolicę */
static int nparks; static int pusteM[64], npusteM; /* stąd auto odjechało albo spłonęło: miejsce zostaje puste */
#define PARK_R 150.0f  /* tak daleko widać zaparkowane auta (dalej niż PARK_F same siatki, bez fizyki) */
#define PARK_F 46.0f
#define CAR_SEE 110.0f
static void puste_miejsce(int key) { if (key) pusteM[npusteM++ % 64] = key; }
#define MAXCAND 2600
static struct { short e; u8 dir; float s; float x, y, z; } cand[MAXCAND]; /* punkty pojawiania się ruchu */
static int ncand, aiTarget = 20;

Car *cars_bay(int k) { for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].bay == k + 1) return &cars[i]; return NULL; }
Car *car_new(void) {
  int i = 0;
  while (i < ncars && cars[i].alive) i++;
  if (i >= MAXCARS) return NULL;
  if (i == ncars) ncars++;
  memset(&cars[i], 0, sizeof(Car));
  cars[i].veh = -1;
  return &cars[i];
}
void car_drop(int i) {
  if (cars[i].park && !Mi) parks[cars[i].park - 1].taken = 0;
  if (cars[i].park && Mi) { if (cars[i].hp < 99) puste_miejsce(cars[i].park); else for (int k = 0; k < nparks; k++) if (parks[k].key == cars[i].park) { parks[k].taken = 0; break; } }
  if (cars[i].veh >= 0) kxv_remove(cars[i].veh);
  cars[i].alive = 0; cars[i].veh = -1;
  while (ncars > 0 && !cars[ncars - 1].alive) ncars--;
}
/* pomiar ruchu: patrz ruch_pomiar */
static struct { int on, frames, wjazdy, czerwone, stopy, stluczki, utkniete, wysepki; double dev, n; float devMax; } Rs;
static int near_car(float x, float z, float r, int skip) {
  for (int j = 0; j < ncars; j++) if (j != skip && cars[j].alive) { float dx = cars[j].x - x, dz = cars[j].z - z; if (dx * dx + dz * dz < r * r) return 1; }
  return 0;
}
int car_start(Car *c, float v) {
  c->alive = 1; c->hp = 100;
  if (!car_spawn_phys(c)) { c->alive = 0; return 0; }
  KxBody *b = kxp_body(kxv(c->veh)->body);
  if (c->ai) b->v = v3(fwdx(c->ang) * v, 0, fwdz(c->ang) * v); else b->sleeping = 1;
  b->noCollide = 5000u + (unsigned)(c - cars); /* własne urwane części nie wypychają auta */
  c->speed = v;
  auto_init(c);
  return 1;
}
/* nowe miasto: punkty ruchu i miejsca postojowe liczone dla okolicy gracza, na nowo co kilkanaście jednostek drogi */
static float nearX = -1e9f, nearZ;
static void park_add(int key, float x, float z, float ang, unsigned h) {
  if (nparks >= MAXPARK) return;
  float dx = x - W.px, dz = z - W.pz; if (dx * dx + dz * dz > PARK_R * PARK_R) return; for (int k = 0; k < 64 && k < npusteM; k++) if (pusteM[k] == key) return;
  parks[nparks].x = x; parks[nparks].z = z; parks[nparks].ang = ang; parks[nparks].key = key; parks[nparks].bay = parks[nparks].taken = 0;
  h ^= h >> 13; h *= 2654435761u; h ^= h >> 16; parks[nparks].type = (u8)car_pick(x, z, h, 1); parks[nparks++].col = (u8)((h >> 9) % NCOL);
}
static void near_lists(void) {
  if (fabsf(W.px - nearX) + fabsf(W.pz - nearZ) < 14) return;
  nearX = W.px; nearZ = W.pz; nparks = ncand = 0; float X = W.px, Z = W.pz;
  static const u8 GE[5] = {18, 30, 42, 40, 30}; /* ile aut stoi przy krawężniku na sto miejsc: klasa dzielnicy */
  for (int e = 0; e < grE; e++) {
    const KxrEdge *E = &Mi->road.edge[e]; const KxrProf *p = &Mi->road.prof[E->prof]; float ax, az, L = E->len; gr_node(E->a, &ax, &az);
    if (hypotf(ax - X, az - Z) > L + PARK_R) continue;
    float x, y, z, dx, dz; edge_pt(e, 0, L * 0.5f, &x, &y, &z, &dx, &dz); if (hypotf(x - X, z - Z) > L * 0.6f + PARK_R) continue;
    if (E->prof && nodeN[E->a] > 1 && nodeN[E->b] > 1) for (int d = 0; d < 2; d++) for (float s = E->ta + 3; s < L - E->tb - 4 && ncand < MAXCAND; s += 7) {
      lane_pt(e, d, 0, s, &x, &y, &z); if (hypotf(x - X, z - Z) > CAR_SEE || trm_side(e, d, 1, s) > 0) continue; /* nie na wysepce przystanku */
      cand[ncand].e = (short)e; cand[ncand].dir = (u8)d; cand[ncand].s = s; cand[ncand].x = x; cand[ncand].y = y; cand[ncand].z = z; ncand++;
    }
    if (p->park < 0.9f || !E->prof) continue;
    float h = kxr_half(p); int zn = mi_zone(x, z), kl = zn < 0 ? 0 : Mi->zone[zn].kl, ge = GE[CLAMP(kl, 0, 4)] + (E->prof == 2 ? 14 : 0), k = 0;
    for (float s = E->ta + 5.5f; s < L - E->tb - 5.5f; s += 3.2f, k++) for (int sd = -1; sd <= 1; sd += 2) {
      unsigned q = H32(e, k * 2 + (sd > 0), 401); if ((int)(q % 100) >= ge || !mi_curb(e, s, sd) || kxr_bridge(&Mi->road, e, s)) continue;
      edge_pt(e, 0, s, &x, &y, &z, &dx, &dz); float o = sd * (h - 0.60f); park_add(1 + e * 128 + k * 2 + (sd > 0), x - dz * o, z + dx * o, sd > 0 ? atan2f(-dz, dx) : atan2f(dz, -dx), q >> 7);
    }
  }
  for (int l = 0; l < Mi->npark; l++) { const MPark *P = &Mi->park[l]; if (hypotf(P->x - X, P->z - Z) > PARK_R + 15) continue; float x, z, a; for (int k = 0; mi_stall(l, k, &x, &z, &a); k++) { unsigned q = H32(l, k, 77); if (q % 100 < 55) park_add(400000 + l * 512 + k, x, z, q >> 9 & 3 ? a : a + PI_F, q >> 11); } }
  for (int l = 0; l < Mi->nplac; l++) { if (hypotf(Mi->plac[l].x - X, Mi->plac[l].z - Z) > PARK_R + 15) continue; float x, z, a; for (int k = 0; k < 30 && pl_truck(l, k, &x, &z, &a); k++) { unsigned q = H32(l, k, 79); if (q % 100 < 70) { int n0 = nparks; park_add(700000 + l * 32 + k, x, z, a, q >> 8); if (nparks > n0) parks[n0].type = (u8)(VT_TRUCK + (q >> 12) % 4); } } }
  for (int j = (int)((Z - PARK_R) / 16); j <= (int)((Z + PARK_R) / 16); j++) for (int i = (int)((X - PARK_R) / 16); i <= (int)((X + PARK_R) / 16); i++) {
    if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue;
    for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0; b = Mi->bnext[b]) { float x, z, a; uint32_t q; if (mi_driveway(b, &x, &z, &a, &q) && q % 100 < 45) park_add(500000 + b, x, z, a, q >> 8); }
  }
  for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].park) for (int k = 0; k < nparks; k++) if (parks[k].key == cars[i].park) parks[k].taken = 1;
}
static void graph_init(const MapDef *m) {
  Gr = m->city; gr_init(Gr);
  nparks = ncand = 0;
  if (!Gr) return;
  memset(nodeLock, 0, sizeof nodeLock);
  for (int i = 0; i < GR_N; i++) nodeLock[i].car = nodeLock[i].ban = -1;
  if (Mi) { nearX = -1e9f; near_lists(); return; }
  for (int e = 0; e < grE; e++)
    for (int d = 0; d < 2; d++) {
      if (nodeN[edge_end(e, d)] < 2 || nodeN[edge_end(e, !d)] < 2) continue;
      for (float s = 5; s < edgeL[e] - 7 && ncand < MAXCAND; s += 7) {
        cand[ncand].e = (short)e; cand[ncand].dir = (u8)d; cand[ncand].s = s;
        lane_pt(e, d, 0, s, &cand[ncand].x, &cand[ncand].y, &cand[ncand].z);
        ncand++;
      }
    }
  memset(parks, 0, sizeof parks);
  for (int i = 0; nparks < MAXPARK && work_bay_truck(i, &parks[nparks].x, &parks[nparks].z, &parks[nparks].ang); i++) { parks[nparks].type = VT_TRUCK; parks[nparks].col = (u8)((i * 5 + 2) % NCOL); parks[nparks++].bay = (u8)(i + 1); }
  for (int i = 0; i < Gr->ndeco && nparks < MAXPARK; i++) if (Gr->deco[i].kind == DK_TRUCKSPOT) { const CDeco *d = &Gr->deco[i]; parks[nparks].x = d->x; parks[nparks].z = d->z; parks[nparks].ang = d->yaw; parks[nparks].type = (u8)(VT_TRUCK + (int)d->s % 4); parks[nparks++].col = (u8)((i * 7 + 1) % NCOL); }
  /* miejsca parkingowe z kafli 'c' */
  for (int z = 1; z < m->h - 1; z++)
    for (int x = 1; x < m->w - 1 && nparks < MAXPARK; x++) {
      if (TL(m, x, z) != 'c' || TL(m, x - 1, z) == 'c' || TL(m, x, z - 1) == 'c') continue;
      int wE = TL(m, x + 1, z), wW = TL(m, x - 1, z), ns = wE == ',' || wW == ',' || wE == 'L' || wW == 'L' || wE == 'T' || wW == 'T';
      int side = ns ? (wE == ',' || wE == 'L' || wE == 'T') : (TL(m, x, z + 1) == ',' || TL(m, x, z + 1) == 'L' || TL(m, x, z + 1) == 'T');
      /* po prawej stronie jezdni, przodem zgodnie z kierunkiem ruchu, tuż przy krawężniku */
      parks[nparks].x = x + 0.5f + (ns ? (side ? 0.02f : -0.02f) : 0); parks[nparks].z = z + 0.5f + (ns ? 0 : (side ? 0.02f : -0.02f));
      parks[nparks].ang = ns ? (side ? PI_F / 2 : -PI_F / 2) : (side ? 0 : PI_F);
      { unsigned h = (unsigned)(x * 73856093) ^ (unsigned)(z * 19349663); h ^= h >> 13; h *= 2654435761u; h ^= h >> 16; parks[nparks].type = (u8)car_pick((float)x, (float)z, h, 1); parks[nparks].col = (u8)((h >> 9) % NCOL); } parks[nparks].taken = 0;
      nparks++;
    }
  for (int k = 0; nparks < MAXPARK && town_park_spot(k, &parks[nparks].x, &parks[nparks].z, &parks[nparks].ang); k++) { /* stanowiska na parkingach: zajęte w dwóch trzecich */
    unsigned h = (unsigned)k * 2654435761u; h ^= h >> 15;
    if (h % 100 >= 66) continue;
    parks[nparks].type = (u8)car_pick(parks[nparks].x, parks[nparks].z, h >> 7, 1); parks[nparks].col = (u8)((h >> 12) % NCOL); parks[nparks].taken = 0;
    nparks++;
  }
}
/* ruch i parkowanie tylko w okolicy gracza: dalekie auta znikają, nowe pojawiają się poza zasięgiem wzroku */
static void cop_reloc(Car *c) { /* najbliższa ulica i kierunek ku celowi */
  float s;
  int e;
  chase_dist();
  if (!graph_nearest(c->x, c->y, c->z, &e, &s)) return;
  float L = edgeL[e], w0 = L - s + nodeDist[gr_b(e)], w1 = s + nodeDist[gr_a(e)];
  int d = e == chE ? chS < s : w1 < w0;
  if (fabsf(c->speed) > 1.2f || e != chE) { float x, y, z, dx, dz; edge_pt(e, d, d ? L - s : s, &x, &y, &z, &dx, &dz); if (dx * fwdx(c->ang) + dz * fwdz(c->ang) < -0.3f && (e == chE ? fabsf(chS - s) < 9 : fabsf(w0 - w1) < 26)) d = !d; } /* zawraca tylko, gdy to się naprawdę opłaca */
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
    if (c->cop == 3) continue; /* blokada: nie liczy się do pościgu */
    if (c->cop && c->hp > 0) {
      { float ax = c->x - c->ankX, az = c->z - c->ankZ; if (c->cop != 1 || ax * ax + az * az > 2.0f * 2.0f) { c->ankX = c->x; c->ankZ = c->z; c->idleT = 0; } else c->idleT++; } /* utknął w korku daleko od gracza: przyjedzie inny */
      if ((c->idleT > 300 || (c->idleT > 200 && d2 < 28 * 28)) && d2 > 17 * 17 && !(g_render && r_visible_sphere(c->x, c->y + 0.5f, c->z, 1.5f)) && !world_los(c->x, c->z, W.px, W.pz)) { car_drop(i); continue; }
      n++; continue;
    }
    if (c->type == VT_POLICE && c->ai && !c->own && c->hp > 0 && !c->pass && !c->out && d2 < bd) { bd = d2; near = i; }
  }
  if (!copWant) { /* koniec pościgu: radiowozy wracają do patrolu */
    for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].cop && !patrol_busy(i)) { cop_reloc(&cars[i]); cars[i].cop = 0; cars[i].ai = 1; cars[i].yield = 0; route_next(&cars[i]); }
    return;
  }
  if (n >= copWant) return;
  if (near >= 0) { cars[near].cop = 1; cars[near].relocT = 1; return; }
  if (W.time % (330 - 45 * CLAMP(copLvl, 1, 5)) > 6 || !ncand) return; /* posiłki co 5 sekund przy jednej odznace, co 2 przy pięciu, spoza kadru */
  int st = rand() % ncand;
  for (int q = 0; q < ncand; q++) {
    int k = (st + q * 37) % ncand;
    float dx = cand[k].x - W.px, dz = cand[k].z - W.pz, d2 = dx * dx + dz * dz;
    if (d2 < 30 * 30 || d2 > 62 * 62 || near_car(cand[k].x, cand[k].z, 5.0f, -1) || tram_at(cand[k].x, cand[k].z, 5)) continue;
    if (d2 < 48 * 48 && g_render && r_visible_sphere(cand[k].x, cand[k].y + 0.5f, cand[k].z, 1.5f)) continue;
    Car *c = car_new();
    if (!c) return;
    float dx2, dz2;
    c->e = cand[k].e; c->dir = cand[k].dir; c->s = cand[k].s; c->ai = 1; c->cop = 1; c->relocT = 1; c->type = VT_POLICE;
    { chase_dist(); float L = edgeL[c->e], sf = c->dir ? L - c->s : c->s; int d = L - sf + nodeDist[gr_b(c->e)] > sf + nodeDist[gr_a(c->e)]; if (c->e != chE && d != c->dir) { c->dir = d; c->s = L - c->s; } } /* posiłki od razu jadą w dobrą stronę */
    edge_pt(c->e, c->dir, c->s, &c->x, &c->y, &c->z, &dx2, &dz2);
    lane_pt(c->e, c->dir, 0, c->s, &c->x, &c->y, &c->z);
    c->ang = atan2f(-dz2, dx2);
    c->ne = c->e; c->nd = !c->dir;
    car_start(c, 5);
    return;
  }
}
/* okolice, w których się pracuje: doki, rzeźnie, huta z gazownią */
int cars_industrial(float x, float z) {
  if (Mi) { int d = mi_zone(x, z), t = d < 0 ? DT_NIC : Mi->zone[d].typ; return t == DT_FABRYKI || t == DT_RZEZNIE || t == DT_HUTA; }
  int r = region_at(W.map, x, z);
  return r >= 0 && (!strcmp(S.regions[r].id, "stockyards") || !strcmp(S.regions[r].id, "huta") || !strcmp(S.regions[r].id, "doki"));
}
static int traffic_type(float x, float z) { /* ciężarówki jeżdżą głównie po strefie przemysłowej, w mieście to rzadkość */
  int r = rand() % 100;
  if (r < (cars_industrial(x, z) ? 58 : 7)) return VT_TRUCK + rand() % 4;
  return car_pick(x, z, (unsigned)rand(), 0);
}
static void cars_skoki(void) { /* pomiar: auto zjawiło się albo zniknęło na oczach (zaparkowane, które zamieniło się w samą siatkę, się nie liczy) */
  static struct { int veh, park; float x, z; } o[MAXCARS]; static int n[2];
  for (int i = 0; i < MAXCARS; i++) { Car *c = &cars[i]; int on = i < ncars && c->alive, ten = on && o[i].veh == c->veh + 1; float d = hypotf(c->x - W.px, c->z - W.pz), od = hypotf(o[i].x - W.px, o[i].z - W.pz);
    if (o[i].veh && !ten && !o[i].park && od < CAR_SEE - 6 && mi_na_oczach(o[i].x, o[i].z, 0)) { n[0]++; fprintf(stderr, "skok auta %d t %d: zniknęło z %.0f,%.0f (%.0f)\n", i, W.time, o[i].x, o[i].z, od); }
    if (on && !ten && !c->park && d < CAR_SEE - 14 && mi_na_oczach(c->x, c->z, 0)) { n[1]++; fprintf(stderr, "skok auta %d t %d: zjawiło się w %.0f,%.0f (%.0f) ai %d\n", i, W.time, c->x, c->z, d, c->ai); }
    o[i].veh = on ? c->veh + 1 : 0; o[i].park = on ? c->park : 0; o[i].x = c->x; o[i].z = c->z; }
  if (W.time % 600 == 0) { int a = 0, p = 0, f = 0; for (int i = 0; i < ncars; i++) if (cars[i].alive) { a += cars[i].ai != 0; p += cars[i].park != 0; } for (int k = 0; k < nparks; k++) f += !parks[k].taken; fprintf(stderr, "skoki aut: zniknęło %d, zjawiło się %d; jedzie %d, stoi %d, samych siatek %d, punktów ruchu %d\n", n[0], n[1], a, p, f, ncand); }
}
static void traffic_stream(int init) {
  if (!Gr) return;
  if (Mi) near_lists();
  if (Mi && !init && KX_ENV("KX_SKOKI")) cars_skoki();
  if (!init) cops_stream();
  int nai = 0;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float dx = c->x - W.px, dz = c->z - W.pz, d2 = dx * dx + dz * dz;
    if (i == drive || c->keep) continue;
    int off = !r_visible_sphere(c->x, c->y + 0.5f, c->z, 1.5f) || !g_render;
    if (Mi) { /* znika tylko to, czego gracz nie ma na oczach; nietknięte auto przy krawężniku zamienia się w samą siatkę w tym samym miejscu */
      if (c->park && !c->ai && c->hp > 99 && d2 > (PARK_F + 8) * (PARK_F + 8) && !c->own && !c->mis) { car_drop(i); continue; }
      off = d2 > 20 * 20 && (W.time + i) % 8 == 0 && !mi_na_oczach(c->x, c->z, 3);
      if (d2 > (CAR_SEE + 4) * (CAR_SEE + 4) || (off && (d2 > 76 * 76 || (c->hp <= 0 && d2 > 40 * 40) || (c->ai && c->stuckT > 900)))) { car_drop(i); continue; }
    } else if (d2 > 92 * 92 || (d2 > 62 * 62 && off) || (c->hp <= 0 && d2 > 40 * 40 && off) || (c->ai && c->stuckT > 900 && d2 > 20 * 20 && off)) { car_drop(i); continue; }
    nai += c->ai != 0 && !c->cop;
  }
  int nlive = 0;
  for (int i = 0; i < ncars; i++) nlive += cars[i].alive;
  if (Mi) for (int q = 0; q < (init ? MAXCARS : 2) && nlive < MAXCARS; q++) { /* najbliższe dostają fizykę; gdy brakuje miejsca, oddaje je najdalsze zaparkowane */
    int b = -1, w = -1; float bd = PARK_F * PARK_F, wd = 0; for (int k = 0; k < nparks; k++) if (!parks[k].taken) { float dx = parks[k].x - W.px, dz = parks[k].z - W.pz, d2 = dx * dx + dz * dz; if (d2 < bd && !near_car(parks[k].x, parks[k].z, 2.4f, -1)) { bd = d2; b = k; } }
    if (b < 0) break;
    if (nlive >= MAXCARS - 28) { for (int i = 0; i < ncars; i++) { Car *c = &cars[i]; float dx = c->x - W.px, dz = c->z - W.pz, d2 = dx * dx + dz * dz; if (c->alive && c->park && !c->ai && c->hp > 99 && !c->own && !c->mis && !c->keep && i != drive && d2 > wd) { wd = d2; w = i; } } if (w < 0 || wd < bd + 200) break; car_drop(w); nlive--; }
    Car *c = car_new(); if (!c) break; c->x = parks[b].x; c->z = parks[b].z; c->ang = parks[b].ang; c->type = parks[b].type; c->col = parks[b].col; c->park = parks[b].key; c->bay = parks[b].bay; parks[b].taken = 1;
    if (!car_start(c, 0)) { car_drop((int)(c - cars)); break; } nlive++;
  }
  else for (int k = 0; k < nparks && nlive < MAXCARS - 28; k++) { /* zapas na ruch, patrole i auta misji */
    if (parks[k].taken) continue;
    float dx = parks[k].x - W.px, dz = parks[k].z - W.pz, d2 = dx * dx + dz * dz;
    if (d2 > 56 * 56 || (!init && d2 < 30 * 30) || near_car(parks[k].x, parks[k].z, 2.4f, -1)) continue;
    Car *c = car_new();
    if (!c) break;
    c->x = parks[k].x; c->z = parks[k].z; c->ang = parks[k].ang; c->type = parks[k].type; c->col = parks[k].col; c->park = k + 1; c->bay = parks[k].bay;
    parks[k].taken = 1;
    if (!car_start(c, 0)) { car_drop((int)(c - cars)); break; }
    nlive++;
    if (!init) break;
  }
  int want = aiTarget * (g_nightK > 0.7f ? 2 : 3) / 3;
  float rmin = init ? 9.0f : 42.0f, rmax = Mi ? init ? 96.0f : CAR_SEE : 66.0f; int prob = 0;
  for (int guard = 0; ncand && nai < want && nlive < MAXCARS - 8 && guard < (init ? 200 : 2); guard++) {
    int st = rand() % ncand, got = 0;
    for (int q = 0; q < ncand && !got; q++) {
      int k = (st + q * 37) % ncand;
      float dx = cand[k].x - W.px, dz = cand[k].z - W.pz, d2 = dx * dx + dz * dz;
      if (d2 < rmin * rmin || d2 > rmax * rmax) continue;
      if (Mi && !init) { if (d2 > 74 * 74 && d2 < 98 * 98) continue; if (++prob > 24) break; if (d2 < 98 * 98 && mi_na_oczach(cand[k].x, cand[k].z, 3)) continue; } /* zza rogu albo z samego końca ulicy, nigdy na oczach */
      else if (!init && d2 < 52 * 52 && g_render && r_visible_sphere(cand[k].x, cand[k].y + 0.5f, cand[k].z, 1.5f)) continue;
      if (near_car(cand[k].x, cand[k].z, 5.0f, -1) || tram_at(cand[k].x, cand[k].z, 5)) continue;
      Car *c = car_new();
      if (!c) return;
      float dx2, dz2;
      c->e = cand[k].e; c->dir = cand[k].dir; c->s = cand[k].s; c->ai = 1;
      c->lane = rand() % lanes_of(c->e);
      edge_pt(c->e, c->dir, c->s, &c->x, &c->y, &c->z, &dx2, &dz2);
      lane_pt(c->e, c->dir, c->lane, c->s, &c->x, &c->y, &c->z);
      c->ang = atan2f(-dz2, dx2);
      c->type = traffic_type(c->x, c->z); c->col = rand() % NCOL;
      route_next(c);
      if (!car_start(c, 3)) return;
      nai++; nlive++; got = 1;
    }
    if (!got) break;
  }
}
static void cars_spawn_all(void);
void cars_init_map(void) {
  audio_engine(0, 0);
  ncars = 0; genCars++;
  drive = -1;
  camInit = 0; captive = capHold = 0; lookK = 0; copSoft = 0;
  copWant = 0; chT = -9999;
  MapDef *m = &S.maps[W.map];
  /* nowa mapa = nowy świat fizyki: rekwizyty ruchome (kosze, skrzynie, beczki) i auta */
  kxp_reset();
  brk_phys_lost(); auto_reset(); akcja_map(); crew_reset(); kompan_reset();
  phys_world_setup();
  city_phys_begin();
  graph_init(m);
  traffic_stream(1);
}
/* auto postawione przez grę (salon, misja, garaż); zwraca indeks. Zawsze ma miejsce: gdy lista jest pełna, znika najdalsze auto z ulicy. */
int cars_place(int type, int col, float x, float z, float ang, int keep) { return cars_place_y(type, col, x, 0, z, ang, keep); }
int cars_stand_at(float x, float z, float r) { for (int i = 0; i < ncars; i++) { const Car *c = &cars[i]; if (!c->alive) continue; float dx = x - c->x, dz = z - c->z, f = fabsf(dx * fwdx(c->ang) + dz * fwdz(c->ang)), b = fabsf(dx * fwdz(c->ang) - dz * fwdx(c->ang)); if (f < 1.2f + r && b < 0.5f + r) return i + 1; } return 0; } /* auto stojące w punkcie (numer + 1) */
int cars_gen(void) { return genCars; }
int cars_place_y(int type, int col, float x, float y, float z, float ang, int keep) { /* y: nad jaką podłogą (0 = na gruncie) */
  Car *c = car_new();
  if (!c) {
    int far_ = -1; float bd = 0;
    for (int i = 0; i < ncars; i++) {
      Car *q = &cars[i]; float d = (q->x - W.px) * (q->x - W.px) + (q->z - W.pz) * (q->z - W.pz);
      if (q->alive && i != drive && !q->keep && !q->cop && !q->own && !q->mis && d > bd) { bd = d; far_ = i; }
    }
    if (far_ >= 0) { car_drop(far_); c = car_new(); }
  }
  if (!c) return -1;
  c->x = x; c->y = y; c->z = z; c->ang = ang; c->type = CLAMP(type, 0, VT_N - 1); c->col = col % NCOL; c->keep = keep;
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
void cars_lid(int i, int dr, float k) { if (i >= 0 && i < ncars && cars[i].alive) cars[i].open[dr] = cars[i].openTo[dr] = k; } /* maska, drzwi albo bagażnik od razu w tym położeniu */
void cars_carry(int i, float dy) { if (i < 0 || i >= ncars || !cars[i].alive || !kxv(cars[i].veh)) return; KxBody *b = kxp_body(kxv(cars[i].veh)->body); b->p.y += dy; cars[i].y += dy; b->v = b->w = v3(0, 0, 0); b->sleeping = 1; } /* podnośnik niesie auto: koła stoją w rynnach, więc jedzie dokładnie z najazdami i nic go nie zepchnie */
void cars_remove(int i) { if (i >= 0 && i < ncars && cars[i].alive && i != drive) car_drop(i); }
void cars_fix(int i, int body) { if (i >= 0 && i < ncars && cars[i].alive) auto_fix(&cars[i], body); }
/* kula trafiła człowieka w fotelu (seat 0 kierowca, 1 obok): ranny ucieka, zabity osuwa się, a auto toczy się dalej bez kierowcy */
void cars_occupant_hit(int i, int seat, float dmg, int byPlayer) {
  if (i < 0 || i >= ncars || i == drive || !cars[i].alive || cars[i].slump[seat] > 0) return;
  Car *c = &cars[i]; float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz)); int cop = c->type == VT_POLICE;
  c->hurt[seat] += dmg * 2.7f; sfx_play_at(SFX_HURT, d);
  if (byPlayer) law_crime(cop ? CR_COPHIT : CR_HIT, c->x, c->z);
  if (c->hurt[seat] < (cop ? 80 : 55)) { if (!seat && !cop && !c->mis && c->ai) { c->panicT = 9; c->aimT = 0; } return; }
  c->slump[seat] = 0.01f; if (byPlayer && cop) law_crime(CR_COPKILL, c->x, c->z);
  if (seat) { c->noPass = 1; return; }
  for (int n = 0; n < grN; n++) if (nodeLock[n].car == i) nodeLock[n].car = -1;
  if (c->mis) c->hp = fminf(c->hp, 12);
  c->ai = 0; c->cop = 0; c->keys = 1; c->locked = 0; c->panicT = c->aimT = 0; c->idleT = 0;
  if (cop && !c->noPass && !c->pass && law_stars()) patrol_exit(i, 1, O_ORDER);
}
void cars_shot_at(int i) { /* kierowca, w którego auto ktoś strzela, dodaje gazu */
  if (i < 0 || i >= ncars || i == drive) return;
  Car *c = &cars[i]; if (c->alive && c->ai && !c->cop && !c->mis && c->type != VT_POLICE) { c->panicT = fmaxf(c->panicT, 7); c->aimT = 0; }
}
void cars_damage(int i, float d) { if (i >= 0 && i < ncars) cars[i].hp = fmaxf(0, cars[i].hp - d); }
void cars_cop_set(int i, int st) { if (i >= 0 && i < ncars && cars[i].alive) { if (st == 1 && cars[i].cop != 1) cars[i].relocT = 1; cars[i].cop = st; } }
void cars_chase(int lvl, float x, float y, float z) { static const char N[6] = {0, 1, 2, 2, 3, 4}; copLvl = CLAMP(lvl, 0, 5); copWant = N[copLvl]; chX = x; chY = y; chZ = z; if (!lvl) copSoft = 0; }
void cars_chase_soft(int on) { copSoft = on; }
/* miejsce przy krawężniku w pobliżu punktu: auto stoi zgodnie z ruchem prawostronnym */
/* którym pasem najbliżej stąd do (faceX, faceZ): kierunek wzdłuż ulicy; 0 = bez znaczenia */
static float faceX, faceZ;
void cars_curb_facing(float x, float z) { faceX = x; faceZ = z; }
static int route_dir(float x, float z, float *dx, float *dz) {
  static float dist[GR_N];
  float s, gs, a, b, c;
  int e, ge;
  if (!Gr || (!faceX && !faceZ) || !graph_nearest(x, world_ground(x, z), z, &e, &s) || !graph_nearest(faceX, world_ground(faceX, faceZ), faceZ, &ge, &gs)) return 0;
  gr_dist(ge, gs, dist);
  int d = gr_via(e, 1, s, ge, gs, dist) < gr_via(e, 0, s, ge, gs, dist);
  edge_pt(e, d, d ? edgeL[e] - s : s, &a, &b, &c, dx, dz);
  return 1;
}
int cars_curb_spot(float x, float z, float *ox, float *oz, float *oang) {
  float best = 1e9f, rdx = 0, rdz = 0;
  route_dir(x, z, &rdx, &rdz);
  if (Mi) { /* wzdłuż krawężnika najbliższej ulicy, z dala od skrzyżowań i podjazdów */
    float s, l; int e = kxr_near_mask(&Mi->road, x, z, 60, 0x17Eu, &s, &l); if (e < 0) e = kxr_near(&Mi->road, x, z, 400, &s, &l);
    if (e < 0) return 0;
    const KxrEdge *E = &Mi->road.edge[e]; const KxrProf *p = &Mi->road.prof[E->prof]; float h = p->park > 0.9f ? kxr_half(p) - 0.60f : kxr_half(p) - 0.45f;
    for (int k = 0; k < 40; k++) for (int sd = -1; sd <= 1; sd += 2) {
      float q = s + (k & 1 ? -1 : 1) * ((k + 1) / 2) * 1.3f, X, Y, Z, dx, dz; if (q < E->ta + 3.5f || q > E->len - E->tb - 3.5f || !mi_curb(e, q, sd)) continue;
      edge_pt(e, 0, q, &X, &Y, &Z, &dx, &dz); X -= dz * h * sd; Z += dx * h * sd; float d = (X - x) * (X - x) + (Z - z) * (Z - z); if ((rdx * dx + rdz * dz) * sd < -0.5f) d += 60;
      if (d < best && !near_car(X, Z, 2.7f, -1)) { best = d; *ox = X; *oz = Z; *oang = sd > 0 ? atan2f(-dz, dx) : atan2f(dz, -dx); }
    }
    return best < 1e8f;
  }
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

static int kolo_(int t) { return car_work(t) || t == VT_AMBUL ? 1 : t == VT_TUDOR ? 2 : 0; }
static void car_far_up(int t) { /* [0] od 45 jednostek, [1] od 70: auto ma wtedy kilkadziesiąt pikseli, więc kratka uproszczenia ma półtora piksela */
  static const char *const K[3] = {"KOLO", "KOLO2", "KOLO3"}; char nm[24]; const VSpec *vs = &VS[t]; float ws = vs->wr / 0.17f, wz = vs->W - 0.04f;
  for (int l = 0; l < 2; l++) {
    MB b, q, o; mb_init(&o); mb_init(&b); mb_init(&q); snprintf(nm, sizeof nm, "%s_L", CARMESH[t]); car_part(nm, 2, 0xFFFFFFFF, t == VT_SPECIAL ? CP_CLOSED | 1u << CP_ENGINE : CP_CLOSED, &b); mb_cluster(&b, l ? 0.13f : 0.075f, &q); mb_append_tf(&o, &q, m4_identity()); mb_free(&b); mb_free(&q);
    mb_init(&b); mb_init(&q); snprintf(nm, sizeof nm, "%s_L", K[kolo_(t)]); car_part(nm, 3, 0xFFFFFFFF, CP_CLOSED, &b); mb_cluster(&b, l ? 0.11f : 0.055f, &q); mb_free(&b);
    for (int w = 0; w < 4; w++) { float z = w & 1 ? wz : -wz; M4 m = m4_mul(m4_translate(w < 2 ? vs->wfx : vs->wrx, vs->wr, z + (z > 0 ? 0.02f : -0.02f)), m4_scale(ws, ws, 1)); mb_append_tf(&o, &q, m); }
    mb_free(&q); carFar[t][l] = gm_upload(&o); if (KX_ENV("KX_STAT")) fprintf(stderr, "auto %s z daleka %d: %d trójkątów\n", CARMESH[t], l, o.n / 3); mb_free(&o);
  }
}
static void car_up(GMesh *g, const char *base, int lod, int part) {
  char nm[24]; snprintf(nm, sizeof nm, "%s%s", base, lod ? "_L" : "");
  MB b; mb_init(&b); car_part(nm, part, 0xFFFFFFFF, !strcmp(base, CARMESH[VT_SPECIAL]) ? CP_CLOSED | 1u << CP_ENGINE : CP_CLOSED, &b); /* wyścigówka: silnik zawsze na widoku */
  if (lod == 2) { MB q; mb_init(&q); mb_cluster(&b, part == 3 ? 0.045f : 0.075f, &q); mb_free(&b); b = q; }
  if (KX_ENV("KX_OBRYS") && !lod && part < 3) { float y0 = 9, y1 = -9, X0[2] = {9, 9}, X1[2] = {-9, -9}, Z[2] = {0, 0}; for (int i = 0; i < b.n; i++) { const float *q = b.v[i].p; int t = q[1] > 0.62f; if (q[1] < y0) y0 = q[1]; if (q[1] > y1) y1 = q[1]; if (q[0] < X0[t]) X0[t] = q[0]; if (q[0] > X1[t]) X1[t] = q[0]; if (fabsf(q[2]) > Z[t]) Z[t] = fabsf(q[2]); } fprintf(stderr, "obrys %s cz%d y %.2f..%.2f dol x %.2f..%.2f z %.3f gora x %.2f..%.2f z %.3f\n", nm, part, y0, y1, X0[0], X1[0], Z[0], X0[1], X1[1], Z[1]); }
  *g = gm_upload(&b); if (KX_ENV("KX_STAT")) fprintf(stderr, "auto %s część %d: %d trójkątów, %d wierzchołków\n", nm, part, b.n / 3, g->n); mb_free(&b);
}
void cars_build(void) {
  auta_build();
  kokpit_build();
  for (int t = 0; t < VT_N; t++) for (int k = 0; k < 4; k++) { MB b; mb_init(&b); car_signs(CARMESH[t], t == VT_VAN ? 1 : t == VT_BOXTRUCK ? 2 : t == VT_TANKER ? 3 : 0, k, &b); carSign[t][k] = gm_upload(&b); mb_free(&b); }
  for (int t = 0; t < VT_N; t++) car_far_up(t);
  for (int l = 0; l < 3; l++) {
    for (int t = 0; t < VT_N; t++) { car_up(&carPaint[t][l], CARMESH[t], l, 1); car_up(&carRest[t][l], CARMESH[t], l, 2); car_up(&carGlass[t][l], CARMESH[t], l, 4); }
    car_up(&wheelMesh[0][l], "KOLO", l, 3); car_up(&wheelMesh[1][l], "KOLO2", l, 3); car_up(&wheelMesh[2][l], "KOLO3", l, 3); for (int t = 0; t < VT_N && l < 2; t++) { uint32_t rim; char nm[24]; snprintf(nm, sizeof nm, "%s%s", kokpit_wheel(t, &rim), l ? "_L" : ""); MB b; mb_init(&b); car_part(nm, 3, rim, CP_ALL, &b); steerMesh[t][l] = gm_upload(&b); mb_free(&b); }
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

void cars_take(int i) { /* za kierownicę, bez animacji */
  Car *c = &cars[i];
  if (!c->own && !c->ai) law_crime(c->type == VT_POLICE ? CR_COPCAR : CR_THEFT, c->x, c->z);
  if (!c->own) c->own = 2;
  if (c->park) { if (!Mi) parks[c->park - 1].taken = 1; else puste_miejsce(c->park); c->park = 0; }
  if (g_autoplay) { c->keys = 1; c->eng = 1; }
  c->ai = 0; c->locked = 0; c->loose &= ~(1u << DR_L);
  drive = i;
  enterT = 20;
  c->speed = 0;
  camYaw = c->ang; camOff = 0; camInit = 1;
  kxhd_reset(&eyeH); eyeW.on = 0;
  static int hint;
  if (!hint++) ui_toast("Shift — tryb Eko albo Sport, C — kamera, LPM — klakson, Spacja — ręczny");
}
int cars_enter(void) {
  int i = cars_near();
  if (i < 0 || cars[i].burnt) return 0;
  Car *c = &cars[i];
  int crime = 0;
  if (c->ai) {
    if (c->cop == 1 && fabsf(c->speed) > 1) return 0;
    /* kierowca wyskakuje i ucieka chodnikiem */
    if (!c->cop) { streetlife_flee(c->x + fwdz(c->ang) * 1.1f, c->z - fwdx(c->ang) * 1.1f, c->ang); ui_toast("Kierowca ucieka w popłochu"); }
    crime = c->type == VT_POLICE ? CR_COPCAR : CR_CARJACK;
    c->ai = 0; c->cop = 0;
  }
  if (crime) { c->own = 2; law_crime(crime, c->x, c->z); }
  c->keys = 1;
  cars_take(i);
  sfx_play(SFX_CARDOOR2);
  return 1;
}

int cars_out_spot(int i, float *ox, float *oz) {
  Car *c = &cars[i];
  /* drzwi kierowcy po lewej, potem prawa strona, tył, przód */
  float fx = fwdx(c->ang), fz = fwdz(c->ang);
  float lx = fz, lz = -fx; /* lewo względem przodu */
  float cand[4][2] = {{lx * 0.95f, lz * 0.95f}, {-lx * 0.95f, -lz * 0.95f}, {-fx * 1.6f, -fz * 1.6f}, {fx * 1.6f, fz * 1.6f}};
  for (int k = 0; k < 4; k++) {
    float x = c->x + cand[k][0], z = c->z + cand[k][1];
    if (Gr && lok_inside(x, c->y, z)) { float qx = x, qz = z; lok_resolve(&qx, &qz, c->y, 0.18f); if (fabsf(qx - x) + fabsf(qz - z) > 0.12f) continue; *ox = qx; *oz = qz; return 1; } /* w hali decydują jej ściany i sprzęty, nie bryła domu */
    if (!town_level(x, c->y, z) && (world_solid_at(x - 0.2f, z - 0.2f) || world_solid_at(x + 0.2f, z + 0.2f) || world_solid_at(x - 0.2f, z + 0.2f) || world_solid_at(x + 0.2f, z - 0.2f))) continue;
    { float bnx, bnz, bd; if (town_barrier(x, c->y, z, 0.25f, &bnx, &bnz, &bd)) continue; }
    *ox = x; *oz = z;
    return 1;
  }
  return 0;
}
static void cars_exit(int anim) {
  Car *c = &cars[drive];
  float x, z;
  if (c->flood > 0.02f && car_afloat(drive)) { plyw_leave_car(drive); drive = -1; audio_engine(0, 0); return; }
  if (fabsf(c->speed) > 2.5f || !cars_out_spot(drive, &x, &z)) return;
  if (anim) { akcja_exit(); return; }
  W.gy = world_ground_at(x, c->y, z);
  W.px = W.ppx = x; W.pz = W.ppz = z;
  W.yaw = c->ang + PI_F / 2;
  W.pitch = 0;
  c->speed = 0;
  drive = -1;
  sfx_play(SFX_CARDOOR2);
  audio_engine(0, 0);
}

void cars_force_out(void) {
  if (drive < 0) return;
  int i = drive;
  cars[i].speed = 0;
  cars_exit(0);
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
    float dv = b->impact / VMASS[c->type]; int o = -1; /* z kim: fizyka wie to dokładnie */
    for (int j = 0; j < ncars && o < 0 && b->impactBy >= 0; j++) if (j != i && cars[j].alive && kxv(cars[j].veh) && kxv(cars[j].veh)->body == b->impactBy) o = j;
    if (i == drive && o >= 0 && cars[o].ai && cars[o].type == VT_POLICE) law_crime(CR_RAM, c->x, c->z);
    else if (i == drive && o >= 0 && cars[o].ai && !captive) law_crime(CR_BUMP, c->x, c->z);
    if (i == drive && dv > 6 && !captive && !g_autoplay) world_hurt_player((int)fminf((dv - 6) * 3, fminf(28, H.hp - 1))); /* bez pasów: mocne uderzenie boli */
    /* kierowca po stłuczce: hamuje, dochodzi do siebie, trąbi na winowajcę */
    if (c->ai && !c->cop && c->mis != 2 && i != drive) { if (Rs.on && c->shockT <= 0) { Rs.stluczki++; if (Rs.on > 1) printf("stłuczka: auto %d (%d) dv%.1f e%d %.1f,%.1f turn%d\n", i, o, dv, c->e, c->x, c->z, c->turn); } c->shockT = fmaxf(c->shockT, CLAMP(dv * 0.55f, 0.8f, 4)); if (o == drive && drive >= 0 && c->hornT <= 0 && pd < 16) { horn_at(c, 1); c->hornT = 500; } }
    auto_hit(i, b->impactP, dv);
    c->crashT = 0.35f;
  }
  if (c->crashT > 0) c->crashT -= 1.0f / 60;
  if (drive < 0 && !akcja_active() && !W.ride && !W.seated && fabsf(c->speed) > 3.0f && fabsf(c->y - W.gy) < 0.7f && !g_autoplay) { /* potrącony gracz */
    float dx = W.px - c->x, dz = W.pz - c->z, lx = dx * fwdx(c->ang) + dz * fwdz(c->ang), lz = -dx * fwdz(c->ang) + dz * fwdx(c->ang);
    if (fabsf(lx) < VS[c->type].L + 0.22f && fabsf(lz) < VS[c->type].W + 0.15f && W.hurtT <= 0) { world_hurt_player((int)(fabsf(c->speed) * 4)); gfx_shake(9); sfx_play(SFX_PUNCH); W.vx += (fwdx(c->ang) * c->speed * 0.7f - fwdz(c->ang) * (lz > 0 ? 1 : -1) * 1.6f); W.vz += (fwdz(c->ang) * c->speed * 0.7f + fwdx(c->ang) * (lz > 0 ? 1 : -1) * 1.6f); }
  }
  /* przechodnie i wrogowie */
  for (int k = 0; k < W.n; k++) {
    Ent *e = &W.ents[k];
    if (!e->vis || e->dead || c->y > world_ground(e->x, e->z) + 1 || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
    if (e->cop && fabsf(c->speed) < 1.5f) continue; /* podchodzi do drzwi: omija auto sam (patrol.c) */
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
/* dla motorniczego (tramwaj_ruch.c): czy punkt toru zasłania auto, a jeśli jedzie w tę samą stronę, to jak szybko */
int cars_at(float x, float y, float z, float r, float dx, float dz, float *v) {
  for (int i = 0; i < ncars; i++) {
    const Car *c = &cars[i]; if (!c->alive || fabsf(c->y - y) > 1) continue; float ox = x - c->x, oz = z - c->z; if (ox * ox + oz * oz > 9) continue;
    float fx = fwdx(c->ang), fz = fwdz(c->ang), l = ox * fx + oz * fz, s = -ox * fz + oz * fx; if (fabsf(l) > OBRYS[c->type][0] + r || fabsf(s) > OBRYS[c->type][1] + r) continue;
    float same = fx * dx + fz * dz; if (fabsf(same) > 0.9f && fabsf(-ox * dz + oz * dx) > OBRYS[c->type][1] + r - 0.02f) continue; *v = same > 0.7f ? c->speed : 0; return 1; }
  return 0;
}
/* czy ktoś zaraz przejedzie przez punkt; (px,pz) i kierunek (fx,fz) pytającego: aut jadących za nim nie liczy */
int cars_across(float x, float z, float t, float px, float pz, float fx, float fz) {
  for (int i = 0; i < ncars; i++) {
    const Car *c = &cars[i]; if (!c->alive || fabsf(c->speed) < 1.0f) continue; float cx = fwdx(c->ang), cz = fwdz(c->ang), dx = x - c->x, dz = z - c->z, f = (dx * cx + dz * cz) * (c->speed > 0 ? 1 : -1), l = fabsf(-dx * cz + dz * cx);
    if (cx * fx + cz * fz > 0.7f && fabsf(-(c->x - px) * fz + (c->z - pz) * fx) < 0.95f) continue; if (f > -0.4f && f < 1.2f + fabsf(c->speed) * t && l < 1.25f) return 1; }
  return 0;
}
int cars_coming(float x, float z, float t) {
  const TBox *tb; for (int i = 0, n = trm_box(&tb); i < n; i++) { if (tb[i].v < 0.6f) continue; float dx = x - tb[i].x, dz = z - tb[i].z, c = cosf(tb[i].ang), s = -sinf(tb[i].ang), f = dx * c + dz * s; if (f > -2.5f && f < 4.2f + tb[i].v * t && fabsf(-dx * s + dz * c) < 1.3f) return 1; }
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive || fabsf(c->speed) < 0.8f || c->y > 1.5f) continue;
    float dx = x - c->x, dz = z - c->z, f = (dx * fwdx(c->ang) + dz * fwdz(c->ang)) * (c->speed > 0 ? 1 : -1), l = fabsf(-dx * fwdz(c->ang) + dz * fwdx(c->ang));
    if (f > -0.5f && f < 1.5f + fabsf(c->speed) * t && l < 1.6f) return 1;
  }
  return 0;
}
/* kierowca AI: „pure pursuit” po pasie ruchu i łukach przez skrzyżowania; światła, pierwszeństwo, przeszkody */
/* słupy, hydranty i filary przed zderzakiem: o ile skręcić (dodatnie = w lewo), żeby je minąć */
static float post_side(const Car *c, float reach) {
  KxcNear s[10]; float fx = fwdx(c->ang), fz = fwdz(c->ang), L = VS[c->type].L, o = 0; if (c->y > 1.2f) return 0;
  int n = kxc_near(city_coll(), c->x + fx * (L + reach * 0.4f), c->z + fz * (L + reach * 0.4f), reach * 0.6f + 0.8f, KXC_CAR, s, 10);
  for (int k = 0; k < n; k++) {
    float dx = s[k].x - c->x, dz = s[k].z - c->z, f = dx * fx + dz * fz, l = -dx * fz + dz * fx, r = fmaxf(s[k].hx, s[k].hz), m = VS[c->type].W + r + 0.20f;
    if (f < L * 0.4f || f - r > L + reach || fabsf(l) > m) continue;
    o += (l > 0 ? 1 : -1) * (m - fabsf(l)) / m * 0.95f / fmaxf(1, f - L);
  }
  return CLAMP(o, -0.8f, 0.8f);
}
/* pomiar ruchu (test „ruch”): czy kierowcy trzymają się przepisów i pasów */
static void ruch_wjazd(const Car *c) {
  if (!Rs.on || c->cop || c->mis || c->panicT > 0) return;
  int n = edge_end(c->e, c->dir), ru = gr_rule(c->e, c->dir); if (nodeN[n] < 3) return;
  Rs.wjazdy++; if (ru == 2 && c->speed > 2.0f && gr_light(c->e, c->dir) == 0) { Rs.czerwone++; if (Rs.on > 1) printf("czerwone: auto %d e%d v%.1f %.1f,%.1f\n", (int)(c - cars), c->e, c->speed, c->x, c->z); }
  if (ru == 1 && c->stopN != n + 1 && c->speed > 2.0f) { Rs.stopy++; if (Rs.on > 1) printf("stop: auto %d e%d v%.1f %.1f,%.1f\n", (int)(c - cars), c->e, c->speed, c->x, c->z); }
}
static void ruch_pomiar(void) {
  if (!Rs.on) return;
  Rs.frames++;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; if (!c->alive || !c->ai || c->cop || c->mis || i == drive) continue;
    if (c->stuckT == 2400 || c->waitN == 1500) { Rs.utkniete++; if (Rs.on > 1) printf("utknął: auto %d e%d s%.1f/%.1f turn%d %.1f,%.1f stuck%d wait%d\n", i, c->e, c->s, edge_len(c->e), c->turn, c->x, c->z, c->stuckT, c->waitN); }
    if (c->turn && Mi) { int w = 0; for (int k = 0; k < 4 && !w; k++) { float a = (k & 1 ? 1 : -1) * 0.42f, b = (k & 2 ? 1 : -1) * 0.8f, co = cosf(c->ang), si = sinf(c->ang); KxrHit h; w = kxr_query(&Mi->road, c->x + co * b - si * a, c->z + si * b + co * a, &h) && h.kind == KXR_MEDIAN && h.node >= 0; } if (w) { Rs.wysepki++; if (Rs.on > 1 && W.time % 20 == 0) printf("wysepka: e%d->e%d pas %d->%d %.1f,%.1f\n", c->e, c->ne, c->lane, c->nlane, c->x, c->z); } }
    if (c->turn || c->s < 4 || fabsf(c->yield) > 0.05f || c->avoidT != 0) continue;
    float x, y, z, dx, dz; edge_pt(c->e, c->dir, c->s, &x, &y, &z, &dx, &dz); float o = (c->x - x) * -dz + (c->z - z) * dx - lane_off(c->e, c->lane); o = fabsf(o); Rs.dev += o; Rs.n++; if (o > Rs.devMax) { Rs.devMax = o; if (Rs.on > 1 && o > 0.6f) printf("poza pasem %.2f: auto %d e%d s%.1f %.1f,%.1f v%.1f\n", o, i, c->e, c->s, c->x, c->z, c->speed); }
  }
}
void cars_ruch(int on) { /* 1 cicho, 2 z opisem zdarzeń; 0 = wynik */
  if (on) { memset(&Rs, 0, sizeof Rs); Rs.on = on; return; }
  int n = 0, p = 0; for (int i = 0; i < ncars; i++) if (cars[i].alive) { if (cars[i].ai) n++; else p++; }
  printf("[ruch] %d s, aut w ruchu %d, stojących %d, wjazdów na skrzyżowania %d, na czerwonym %d, bez zatrzymania na STOP %d, stłuczek %d, zakleszczeń %d, od środka pasa średnio %.0f cm, najwięcej %.0f cm, klatek na wysepkach %d\n", Rs.frames / 60, n, p, Rs.wjazdy, Rs.czerwone, Rs.stopy, Rs.stluczki, Rs.utkniete, Rs.n ? Rs.dev / Rs.n * 190 : 0, Rs.devMax * 190, Rs.wysepki);
  Rs.on = 0;
}
static void ai_drive(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  if (!v || !Gr) return;
  Turn T;
  turn_make(c, &T);
  float x, y, z, dx, dz, sp = fabsf(c->speed), L = VS[c->type].L;
  /* postęp wzdłuż trasy: rzut położenia na odcinek albo na łuk */
  if (!c->turn) {
    float s0 = c->s;
    for (int k = 0; k < 2; k++) { edge_pt(c->e, c->dir, c->s, &x, &y, &z, &dx, &dz); c->s += CLAMP((c->x - x) * dx + (c->z - z) * dz, -1.0f, 1.0f); }
    if (Rs.on) { float ln = gr_stop(c->e, c->dir) - L + 0.35f; if (s0 < ln && c->s >= ln) ruch_wjazd(c); }
    if (c->s >= T.sT) { c->turn = 1; c->q = 0; }
  }
  if (c->turn) {
    float best = 1e9f, bt = c->q;
    for (int k = 0; k <= 10; k++) { float t = fminf(1, c->q + k * 0.05f), qx, qz; gr_turn_at(&T, t * T.len, &qx, &qz); float d = (qx - c->x) * (qx - c->x) + (qz - c->z) * (qz - c->z); if (d < best) { best = d; bt = t; } }
    c->q = bt;
    if (c->q >= 0.97f) {
      int n = edge_end(c->e, c->dir);
      if (nodeLock[n].car == i) nodeLock[n].car = -1;
      c->e = c->ne; c->dir = c->nd; c->lane = c->nlane; c->s = T.s0; c->turn = 0; c->q = 0; c->stopN = 0; c->waitN = 0;
      route_next(c);
      turn_make(c, &T);
    }
  }
  if (i == drive && pilotV > 0 && !c->turn && T.sT - c->s > 1.5f && W.time % 15 == 0) { route_next(c); turn_make(c, &T); } /* cel mógł w międzyczasie skręcić */
  float target = lane_speed(c->e, c->lane) * (0.92f + (i % 5) * 0.04f), yieldTo = 0;
  if (c->shockT > 0) { c->shockT -= 1.0f / 60; v->throttle = 0; v->brakeIn = 0.8f; v->handbrake = 0; c->stuckT = 0; c->stallT = 0; return; } /* tuż po zderzeniu */
  if (c->aimT > 0) { v->throttle = c->speed > 0.15f ? -1 : 0; v->brakeIn = c->speed > 0.15f ? 0.4f : 1; v->steerIn = 0; v->handbrake = 0; return; } /* ma lufę przed nosem */
  int convoy = (i == drive && captive) || c->mis == 3;
  int rush = c->cop || convoy || c->panicT > 0 || (i == drive && !(pilotV > 0 && pilotV <= 1)) || c->mis == 2; /* nie czeka na światłach, wyprzedza */
  if (c->mis == 2) { /* ucieczka: kluczy szybciej z graczem na ogonie, zwalnia, gdy go zgubił — pościg da się dogonić, ale trzeba jechać */
    float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
    target = fminf(VS[c->type].vmax * 0.74f, target * 1.75f + 1.2f) * c->misV * CLAMP(1.1f - (d - 9) * 0.034f, 0.3f, 1.0f);
  }
  else if (convoy) { target = fminf(8.2f, target * 1.25f) * (c->mis == 3 ? c->misV : 1); if (capHold) target = 0; }
  else if (c->mis == 1) target *= c->misV;
  else if (c->panicT > 0) target = fminf(VS[c->type].vmax * 0.85f, target * 1.9f + 2);
  else if (i == drive && !rush) target = fminf(VS[c->type].vmax * 0.8f, target * 1.35f) * pilotV; /* spokojny kierowca */
  else if (c->cop || i == drive) target = fminf(VS[c->type].vmax * (i == drive ? 0.82f : 0.70f + 0.024f * CLAMP(copLvl, 1, 5)), target * 1.9f + 1.5f) * (i == drive && pilotV > 0 ? pilotV : 1);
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
    if (sp > 6) { route_pt(c, &T, 9.0f, &x1, &y, &z1); route_pt(c, &T, 13.0f, &x2, &y, &z2); a1 = atan2f(z1 - z3, x1 - x3); a2 = atan2f(z2 - z1, x2 - x1); da = fabsf(wrap_pi(a2 - a1)); if (da > 0.03f) target = fminf(target, fmaxf(4.0f, sqrtf(3.4f * 3.5f / da))); } /* szybka droga: patrzy dalej */
  }
  float vt = i == drive && pilotV > 0 ? (pilotV > 1 ? 3.9f : 3.1f) : rush ? 3.7f : 2.6f; vt *= sqrtf(CLAMP(v->gripScale, 0.35f, 1)); /* na mokrym wolniej w zakręt */
  if (c->turn && !T.straight) target = fminf(target, vt - (T.right && !rush ? 0.5f : 0));
  else if (!c->turn && !T.straight) target = fminf(target, sqrtf(vt * vt + 2 * (c->cop || c->mis == 2 ? 4.0f : 2.0f) * fmaxf(0, T.sT - c->s)));
  int ms = i == drive && pilotV > 0, misE = misE_[ms];
  if ((c->mis || ms) && c->e == misE && !c->turn) { /* dojeżdża do celu */
    float left = (c->dir ? edge_len(misE) - misS_[ms] : misS_[ms]) - c->s;
    if (ms) { pilotDone = left < 1.2f && left > -5; if (pilotDone) target = 0; else if (left > 0) target = fminf(target, sqrtf(2 * 3.0f * (left - 1)) + 0.2f); }
    else if (left < 1.2f) c->misDone = 1; else target = fminf(target, sqrtf(2 * 3.0f * left) + 0.4f);
  }
  if (c->misDone || c->misHold || (convoy && capHold)) target = 0;
  if (c->cop && c->e == chE && !c->turn) { /* na miejscu: przeszukuje okolicę wolno */
    float ts = c->dir ? edge_len(chE) - chS : chS;
    if (fabsf(ts - c->s) < 7) target = fminf(target, 2.4f);
    else if (c->s > ts + 9) c->relocT = 1;
  }
  /* światła i pierwszeństwo: linia zatrzymania przed przejściem */
  int n = edge_end(c->e, c->dir), hold = 0;
  if (!c->turn && nodeN[n] > 2) {
    int rule = gr_rule(c->e, c->dir);
    float stop = gr_stop(c->e, c->dir) - L, dist = stop - c->s;
    if (stop > T.sT - 0.05f) { dist = T.sT - 0.05f - c->s; }
    if ((dist > -0.4f || (rule != 3 && sp < 1.3f && dist > -2.5f)) && dist < 16) {
      int go, late = c->waitN > 540; /* dziewięć sekund ustępowania wszystkim: w końcu powoli wjeżdża */
      if (rule != 3) {
        go = 1;
        if (rule == 2) { int st = gr_light(c->e, c->dir); go = st == 2 || (st == 1 && dist < sp * sp / 6.0f && dist + 0.4f < sp * gr_green(c->e, c->dir)); } /* na żółtym jedzie tylko ten, kto już nie stanie łagodnie i zdąży przed czerwonym */
        else if (rule == 1 && c->stopN != n + 1) { go = 0; if (dist < 0.7f && sp < 0.25f && ++c->waitN > 40) { c->stopN = n + 1; c->waitN = 0; } } /* STOP: koła muszą stanąć */
        if (go && dist < 5 && !rush && !late && !cross_clear(i, c, &T, n, rule)) go = 0;
        if (!go && dist < 1 && sp < 0.3f && (rule == 2 ? gr_light(c->e, c->dir) == 2 : rule == 1 ? c->stopN == n + 1 : 1)) c->waitN++; /* ile czeka mimo wolnej drogi według znaków */
        if (rule == 1 && dist < 6) target = fminf(target, 3.4f);
      }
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
      if (!go) { hold = 1; target = fminf(target, dist < 0.35f ? 0 : sqrtf(2 * 2.2f * (dist - 0.3f))); }
    }
  }
  float look = c->turn && T.right ? 1.05f + sp * 0.12f : 1.3f + sp * 0.28f, ax, ay, az;
  route_pt(c, &T, look, &ax, &ay, &az);
  if (Mi && !c->turn) { float w = trm_side(c->e, c->dir, c->lane, c->s); if (w > yieldTo) yieldTo = w; }
  c->yield += (yieldTo - c->yield) * (yieldTo > 0.5f ? 0.05f : 0.03f);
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
  if (rush || c->mis == 2 || (c->turn && T.right)) steer = CLAMP(steer + post_side(c, 1.0f + sp * 0.35f), -1, 1); /* w pośpiechu ścina zakręty: omija słupy na rogu */
  if (fabsf(da) > 1.6f) steer = da > 0 ? 1 : -1; /* zawracanie na trzy: pełny skręt */
  if (Ld > 7 && c->cop) c->relocT = 1;
  else if (Ld > 7) { c->stuckT = 1000; } /* wypchnięty daleko z trasy: do usunięcia poza kadrem */
  /* zakleszczenie po zderzeniu: cofnij z odwrotnym skrętem */
  if (c->avoidT < 0) { /* cofa; komu się spieszy, robi porządny nawrót: czas wrzucania wstecznego się nie liczy, a stojąc bokiem do drogi cofa dalej, aż przód obróci się w jej stronę */
    int hur = c->cop || (i == drive && pilotV > 1); c->avoidT = fminf(0, c->avoidT + (hur ? c->speed > -0.4f ? 0.45f : fabsf(da) > 0.7f ? 0.7f : 1 : 1) / 60); v->throttle = hur ? -1 : -0.7f; v->brakeIn = 0; v->steerIn = -steer; v->handbrake = 0; return; }
  if (c->avoidT > 0) c->avoidT = fmaxf(0, c->avoidT - 1.0f / 60); /* dokładnie do zera: poniżej zaczyna się cofanie */
  /* przeszkody na własnym torze jazdy */
  int block = 0, tramN = 0; const TBox *tb; int ntb = trm_box(&tb);
  float fx = fwdx(c->ang), fz = fwdz(c->ang), reach = 1.6f + sp * 0.75f + (rush ? 0 : sp * sp / 7);
  for (int k = 0; k < 14 && !block; k++) {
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
      if (!rush && k > 1 && (same > 0.7f || fabsf(o->speed) < 0.6f)) { float vo = same > 0.7f ? fmaxf(0, o->speed) : 0; target = fminf(target, sqrtf(vo * vo + 2 * 2.4f * fmaxf(0, d - L - 1.35f))); continue; } /* płynnie zwalnia za poprzednikiem */
      if (same > 0.7f && o->speed > 0.6f) { target = fminf(target, fmaxf(0, o->speed + (d - L - 1.6f) * 0.8f)); if (k > 1) continue; }
      block = o->ai || j == drive ? 1 : 3;
      break;
    }
    for (int j = 0; j < ntb && !block; j++) { /* tramwaj: za nim się czeka, a po dwupasmowej można go objechać */
      const TBox *o = &tb[j]; float cs = cosf(o->ang), sn = -sinf(o->ang), ox = x - o->x, oz = z - o->z; if (fabsf(ox * cs + oz * sn) > TW_L + 0.45f || fabsf(-ox * sn + oz * cs) > TW_W + 0.42f || fabsf(o->y - c->y) > 1) continue;
      float same = cs * fx + sn * fz; tramN = 1; if (k > 1 && (same > 0.7f || o->v < 0.6f)) { float vo = same > 0.7f ? o->v : 0; target = fminf(target, sqrtf(vo * vo + 2 * 2.4f * fmaxf(0, d - L - 1.35f))); continue; }
      if (same > 0.7f && o->v > 0.6f) { target = fminf(target, fmaxf(0, o->v + (d - L - 1.6f) * 0.8f)); if (k > 1) continue; }
      block = 1;
    }
    if (drive < 0 && fabsf(W.gy - c->y) < 1) { float ox = W.px - x, oz = W.pz - z; if (ox * ox + oz * oz < 0.75f * 0.75f) block = 2; }
    if (!block && (k < 4 || !rush)) {
      for (int q = 0; q < W.n && !block; q++) {
        Ent *e = &W.ents[q];
        if (!e->vis || (e->dead && !ranny_zyje(&e->an)) || (e->d->type != ENT_NPC && e->d->type != ENT_MOB)) continue;
        if ((e->x - x) * (e->x - x) + (e->z - z) * (e->z - z) < 0.7f * 0.7f) block = 2;
      }
      if (!block && streetlife_ped_near(x, z, 0.62f)) block = 2;
    }
    if (block == 2 && k > 1 && !rush) { block = 0; target = fminf(target, sqrtf(2 * 2.4f * fmaxf(0, d - L - 1.3f))); break; } /* człowiek dalej na pasie: zwalnia zawczasu */
  }
  if (tramN && !c->turn && c->lane == 0 && lanes_of(c->e) > 1 && !T.left && T.sT - c->s > 9 && !rush && lane_free(c, 1)) { c->yield += lane_off(c->e, 0) - lane_off(c->e, 1); c->lane = 1; route_next(c); }
  if (!block && fabsf(c->speed) < 1.6f) for (int q = -1; q <= 1 && !block; q += 2) if (streetlife_ped_near(c->x + fwdx(c->ang) * (L + 0.30f) - fwdz(c->ang) * q * 0.24f, c->z + fwdz(c->ang) * (L + 0.30f) + fwdx(c->ang) * q * 0.24f, 0.42f)) block = 2; /* rusza dopiero, gdy nikt nie stoi tuż przed maską */
  if (c->creepT > 0) { c->creepT -= 1.0f / 60; if (block == 2 && drive >= 0) { block = 0; target = fminf(target, 0.7f); } }
  else if (block == 2 && c->stuckT > 240 && drive >= 0) { c->creepT = 2.5f; c->stuckT = 0; } /* ktoś stoi na pasie: trąbi, a potem powoli go omija */
  if (block == 2 && c->panicT > 0) block = 0; /* w panice nie patrzy, kto stoi na drodze */
  float thr;
  if (block) {
    thr = c->speed > 0.1f ? -1 : 0;
    if ((c->cop || (i == drive && pilotV > 1)) && c->stuckT > 14 && c->avoidT <= 0 && block != 2) { c->avoidT = 1.6f; } /* pośpiech: objeżdża, zamiast czekać */
    if (block == 3 && c->stuckT > 60) { c->lane = 0; if (c->stuckT > 240) { c->avoidT = 2.0f; c->stuckT = 0; } } /* auto porzucone na pasie */
    if (block == 1 && c->stuckT > 260 + i * 13 && c->avoidT <= 0) { c->avoidT = 1.8f; c->stuckT = 0; }
    if (++c->stuckT > 260 && c->hornT <= 0 && !hold) {
      float d = sqrtf((c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz));
      static int ost; int cierp = (i * 7 + c->col * 5) % 5; /* co piąty kierowca nie trąbi wcale, reszta raz na dłuższą chwilę, a w okolicy najwyżej jeden naraz */
      if (cierp && d < 18 && (W.time - ost > 480 || W.time < ost)) { ost = W.time; horn_at(c, 0.8f); }
      c->hornT = 900 + cierp * 300 + rand() % 900;
    }
  } else {
    if (c->stuckT < 900) c->stuckT = 0;
    float e = target - c->speed;
    if (c->avoidT > 0) { target = fminf(target, c->cop || (i == drive && pilotV > 1) ? 3.4f : 1.8f); e = target - c->speed; }
    thr = e > 0 ? fminf(1, e * 0.8f + (target > 0.2f ? 0.25f : 0)) : (e < -0.4f ? fmaxf(-1, e * 0.9f) : 0);
    /* gaz, a auto stoi: zakleszczone */
    if (thr > 0.5f && sp < (c->cop ? 0.45f : 0.25f)) { if ((c->stallT += 1.0f / 60) > (i == drive && pilotV > 1 ? 0.8f : c->cop ? 1.5f : 2.0f)) { /* ruszenie z miejsca trwa, zwłaszcza na mokrym */
      c->avoidT = -1.3f - 0.5f * (c->cop ? CLAMP(c->tryN, 0, 3) : 0); c->stallT = 0;
      if (c->cop) { c->tryN++; c->tryT = 3.5f; if (fabsf(da) > 1.5f && c->tryN > 1) { float el = edge_len(c->e); c->dir = !c->dir; c->s = el - c->s; c->turn = 0; c->q = 0; c->lane = 0; route_next(c); } }
    } }
    else c->stallT = 0;
  }
  if (KX_ENV("KX_CAR") && atoi(KX_ENV("KX_CAR")) == i && W.time % 12 == 0) fprintf(stderr, "SLAD %d %.2f,%.2f a%.2f v%.2f tgt%.2f e%d d%d s%.2f/%.2f turn%d q%.2f prawo%d cel %.2f,%.2f st%.2f thr%.2f lane%d->%d ne%d y%.2f av%.1f\n", W.time, c->x, c->z, c->ang, c->speed, target, c->e, c->dir, c->s, T.sT, c->turn, c->q, T.right, ax, az, steer, thr, c->lane, c->nlane, c->ne, c->yield, c->avoidT);
  if (KX_ENV("KX_COPDBG") && c->stallT > 1.0f && W.time % 40 == 0) {
    fprintf(stderr, "ZATOR %d typ%d %.2f,%.2f y%.2f a%.2f thr%.2f br%.2f st%.2f:", i, c->type, c->x, c->z, c->y, c->ang, thr, v->brakeIn, v->steerIn);
    for (int b = 0; b < 400; b++) { KxBody *o = kxp_body(b); if (o && b != v->body && fabsf(o->p.x - c->x) < 2.6f && fabsf(o->p.z - c->z) < 2.6f) fprintf(stderr, " [%d m%.0f %.2f,%.2f y%.2f he%.2f/%.2f]", b, o->mass, o->p.x, o->p.z, o->p.y, o->he.x, o->he.z); }
    fprintf(stderr, " kol:%d\n", kxc_overlap(city_coll(), c->x + fwdx(c->ang) * 1.05f, c->z + fwdz(c->ang) * 1.05f, 0.45f, KXC_SOLID));
  }
  if (KX_ENV("KX_COPDBG") && ((c->cop && sp < 0.8f) || i == drive || (drive >= 0 && sp < 0.5f && fabsf(c->x - cars[drive].x) + fabsf(c->z - cars[drive].z) < 14)) && W.time % 120 == 0) fprintf(stderr, "COP %.1f,%.1f a%.2f %d e%d s%.1f/%.1f turn%d q%.2f blk%d tgt%.1f yield%.2f avoid%.2f stuck%d stall%.1f Ld%.1f da%.2f thr%.2f hold%d v%.2f misE%d/%.1f wezel%d swiatlo%d zajety%d od%d blokada%d czas%d zakret%d->%d r%d\n", c->x, c->z, c->ang, i, c->e, c->s, edge_len(c->e), c->turn, c->q, block, target, c->yield, c->avoidT, c->stuckT, c->stallT, Ld, da, thr, hold, c->speed, misE, misS_[ms], n, gr_rule(c->e, c->dir), nodeLock[n].car, nodeLock[n].t, nodeLock[n].ban, W.time, c->ne, c->nd, rush);
  if (convoy && capHold) block = 1;
  if (target < 0.15f && sp < 0.6f) block = 1;
  v->throttle = block && sp < 0.2f ? 0 : thr; v->brakeIn = block ? 1.0f : 0.0f; v->steerIn = steer; v->handbrake = 0;
}

/* radiowóz w pościgu: gdy widzi cel — jedzie wprost na niego (zajeżdża drogę, zatrzymuje się przy pieszym),
 * gdy nie widzi — najkrótszą trasą po ulicach do miejsca, gdzie był ostatnio widziany */
static void cop_drive(int i) {
  Car *c = &cars[i];
  KxVehicle *v = kxv(c->veh);
  if (!v || !Gr) return;
  if (c->cop >= 2) { v->throttle = 0; v->steerIn = 0; v->brakeIn = 1; v->handbrake = 1; return; }
  chase_dist();
  int wet = kxwa_sd(chX, chZ) > -0.6f && chY < -0.3f, shore = drive < 0 || wet; float cy = wet ? 0 : chY; /* w wodzie: staje na wysokości, na jezdni, nie wjeżdża za nim */
  float dx = chX - c->x, dz = chZ - c->z, d = sqrtf(dx * dx + dz * dz), sp = fabsf(c->speed);
  int los = fabsf(cy - c->y) < 1.3f && !town_level(c->x, c->y, c->z) && d < 30 && world_los(c->x, c->z, chX, chZ);
  float gx = chX, gz = chZ, dr = d; /* pieszy: wóz zostaje na jezdni, podjeżdża tylko na jej wysokość */
  if (los && shore && chE >= 0) { float y, ex, ez, s = CLAMP(chS, 0.5f, edge_len(chE) - 0.5f); edge_pt(chE, 0, s, &gx, &y, &gz, &ex, &ez); int dd = (gx - c->x) * ex + (gz - c->z) * ez < 0; lane_pt(chE, dd, 0, dd ? edge_len(chE) - s : s, &gx, &y, &gz); dr = sqrtf((gx - c->x) * (gx - c->x) + (gz - c->z) * (gz - c->z)); if (fabsf(y - c->y) > 1.3f) { gx = chX; gz = chZ; dr = d; } }
  if (!shore && !copSoft) { /* ostry skręt gracza: kierowca radiowozu czasem hamuje za późno i przestrzeliwuje zakręt; im wyżej, tym rzadziej */
    static const int MISS[6] = {0, 55, 48, 40, 32, 24}; const Car *p = &cars[drive]; float ha = fabsf(wrap_pi(p->ang - c->ang));
    if (c->missT == 0 && ha > 0.7f && d < 18 && sp > 2 && fabsf(p->speed) > 1.8f) c->missT = rand() % 100 < MISS[CLAMP(copLvl, 1, 5)] ? 1.3f + rand() % 100 / 100.0f : -1; else if (c->missT < 0 && ha < 0.3f) c->missT = 0;
  } else c->missT = 0;
  if (c->missT > 0) { c->missT -= 1.0f / 60; if (c->missT <= 0) c->missT = -1; v->throttle = c->speed > 0.9f ? -1 : 0; v->brakeIn = c->speed > 0.9f ? 0 : 1; v->steerIn = 0; v->handbrake = 0; return; }
  int pass = 0; /* gracz jedzie z naprzeciwka: do trzech odznak nie zajeżdżają mu drogi, przy czterech co drugi, tylko mijają go swoim pasem i zawracają */
  if (los && !shore && !copSoft && (copLvl <= 3 || (copLvl == 4 && (i & 1)))) { const Car *p = &cars[drive]; float to = (fwdx(p->ang) * -dx + fwdz(p->ang) * -dz) / fmaxf(d, 0.1f); pass = d < 20 && p->speed > 0.8f && to > 0.45f && fwdx(p->ang) * fwdx(c->ang) + fwdz(p->ang) * fwdz(c->ang) < 0.3f; }
  if (!los || pass || (shore && dr > 11 && (c->e != chE || c->turn))) {
    if (c->relocT) { if (c->relocT == 1 || --c->relocT == 0) { cop_reloc(c); c->relocT = 0; c->stuckT = 0; } }
    ai_drive(i);
    return;
  }
  c->relocT = 1;
  float tx = gx, tz = gz, target, pv = 0, gr = CLAMP(v->gripScale, 0.35f, 1); /* na mokrym i na śniegu hamuje wcześniej */
  if (!shore) { Car *p = &cars[drive]; pv = fabsf(p->speed); float lead = fminf(0.9f, d * 0.05f); tx += fwdx(p->ang) * p->speed * lead; tz += fwdz(p->ang) * p->speed * lead; }
  if (copSoft) { /* kontrola drogowa: jedzie za autem, staje kawałek za zderzakiem */
    if (drive >= 0) { tx = chX - fwdx(cars[drive].ang) * 0.6f; tz = chZ - fwdz(cars[drive].ang) * 0.6f; }
    target = pv < 1.0f || drive < 0 ? (d > 4.5f ? fminf(6.5f, sqrtf(2 * 2.4f * gr * (d - 4.35f)) + 0.2f) : 0) : fminf(VS[c->type].vmax * 0.9f, fmaxf(0, pv + (d - 6.0f) * 0.6f));
  }
  else if (shore) { float q = fminf(d - 4.1f, dr - 1.0f); target = q > 0.3f ? fminf(9.5f, sqrtf(2 * 3.4f * gr * q) + 0.4f) : 0; }
  else if (pv < 1.0f) { static const float ST[6] = {5, 5.0f, 4.7f, 4.1f, 3.6f, 3.4f}; float q = d - ST[CLAMP(copLvl, 1, 5)]; target = q > 0 ? fminf(8, sqrtf(2 * 3.2f * gr * (q + 0.3f)) + 0.3f) : 0; }
  else { /* przy niskich odznakach trzymają odstęp i nie taranują; im wyżej, tym bliżej zderzaka i szybciej nadrabiają */
    static const float GAP[6] = {5, 6.6f, 6.0f, 5.2f, 4.5f, 3.8f}, UP[6] = {1, 0.5f, 0.9f, 1.3f, 1.7f, 2.2f};
    int k = CLAMP(copLvl, 1, 5); target = fminf(VS[c->type].vmax * (0.80f + 0.04f * k), fmaxf(0, pv + CLAMP((d - GAP[k]) * (d < GAP[k] ? 1.1f : 0.32f), -4, UP[k])));
  }
  if (c->avoidT < 0) { /* cofanie po zakleszczeniu */
    c->avoidT = fminf(0, c->avoidT + 1.0f / 60);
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
  side += post_side(c, 1.2f + sp * 0.5f);
  float da = wrap_pi(atan2f(-(tz - c->z), tx - c->x) - c->ang) + CLAMP(side, -0.9f, 0.9f);
  float wb = VS[c->type].wfx - VS[c->type].wrx, st = CLAMP(atanf(2 * wb * sinf(CLAMP(da, -1.5f, 1.5f)) / fmaxf(1.6f, fminf(d, 6))) / kxv_steer_limit(v, sp), -1, 1);
  if (fabsf(da) > 0.5f) target = fminf(target, 2.5f + 0.22f * CLAMP(copLvl, 1, 5)); /* na ostrych zakrętach da się go zgubić */
  if (fabsf(da) > 2.0f && sp < 3 && d < 12) { c->avoidT = -1.1f; }
  float e = target - c->speed;
  v->throttle = e > 0 ? fminf(1, e * 0.8f + (target > 0.2f ? 0.25f : 0)) : (e < -0.4f ? fmaxf(-1, e * 0.8f) : 0);
  v->brakeIn = target < 0.1f && sp < 0.8f ? 1 : 0; v->steerIn = st; v->handbrake = 0;
  if (target > 1 && sp < 0.3f) { if ((c->stallT += 1.0f / 60) > 1.6f) { c->avoidT = -1.2f; c->stallT = 0; } } else c->stallT = 0;
}

/* auto z misji: rusza z ulicy najbliższej (x,z) i jedzie najkrótszą drogą do (tx,tz); flee = ucieka przed graczem */
int cars_mission(int type, int col, float x, float z, float tx, float tz, int flee, float speed) {
  float s, dx, dz, y = world_ground(x, z), *misDist = misDist_[0], misS;
  int e, misE;
  if (!Gr || !graph_nearest(tx, world_ground(tx, tz), tz, &misE, &misS)) return -1;
  gr_dist(misE, misS, misDist);
  misE_[0] = misE; misS_[0] = misS;
  if (!graph_nearest(x, y, z, &e, &s)) return -1;
  Car *c = car_new();
  if (!c) { for (int i = 0; i < ncars; i++) if (cars[i].alive && cars[i].ai && !cars[i].keep && i != drive) { car_drop(i); break; } c = car_new(); if (!c) return -1; }
  c->alive = 1; /* zajmuje miejsce, zanim car_drop poniżej skróci tablicę */
  float L = edgeL[e];
  c->dir = gr_via(e, 1, s, misE, misS, misDist) < gr_via(e, 0, s, misE, misS, misDist);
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
  for (int k = 0; k < grN; k++) {
    float nx, nz; gr_node(k, &nx, &nz); float d = hypotf(nx - c->x, nz - c->z);
    if (nodeN[k] < 3 || d < 70 || d > 190) continue;
    float w = (float)(rand() % 1000);
    if (w > bw) { bw = w; n = k; }
  }
  if (n < 0) return 0;
  int e = nodeE[n][0];
  misE_[0] = e; misS_[0] = edgeL[e] * 0.5f;
  gr_dist(e, misS_[0], misDist_[0]);
  c->misDone = 0;
  if (!c->turn) route_next(c);
  return 1;
}
void cars_mission_hold(int i, int on) { if (i >= 0 && i < ncars) cars[i].misHold = on; }
int cars_is_mission(int i) { return i >= 0 && i < ncars && cars[i].alive && cars[i].mis; }
int cars_mission_done(int i) { return i >= 0 && i < ncars && cars[i].alive && cars[i].misDone; }
/* trasa po ulicach od (x,z) do (tx,tz) jako łamana — nawigacja na minimapie i planie; zwraca liczbę punktów */
int cars_route(float x, float y, float z, float tx, float tz, float (*pt)[2], int max) {
  static float dist[GR_N];
  float s, gs;
  int e, ge, n = 0;
  if (!Gr || !graph_nearest(x, y, z, &e, &s) || !graph_nearest(tx, world_ground(tx, tz), tz, &ge, &gs)) return 0;
  gr_dist(ge, gs, dist);
  float qx, qy, qz, dx, dz;
  int d = gr_via(e, 1, s, ge, gs, dist) < gr_via(e, 0, s, ge, gs, dist);
  float a = d ? edgeL[e] - s : s;
  for (int guard = 0; guard < 160 && n < max; guard++) {
    float end = e == ge ? (d ? edgeL[e] - gs : gs) : edgeL[e], st = gr_curvy(e) ? 3.0f : 1e9f;
    for (; a < end && n < max - 1; a += st) { edge_pt(e, d, a, &qx, &qy, &qz, &dx, &dz); pt[n][0] = qx; pt[n++][1] = qz; }
    edge_pt(e, d, end, &qx, &qy, &qz, &dx, &dz); pt[n][0] = qx; pt[n++][1] = qz;
    if (e == ge) break;
    int nd = edge_end(e, d), best = gr_next(nd, ge, gs, dist, -1, 0);
    if (best < 0) break;
    e = best; d = gr_out(e, nd); a = 0;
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
    { Car keep = *c; if (!car_start(c, 0)) return 0; int veh = c->veh; *c = keep; c->veh = veh; c->alive = 1; }
    c->hp = hp; c->own = own;
    c->e = e; c->dir = d; c->s = q; c->lane = 0; c->turn = 0; c->q = 0; c->yield = 0; c->avoidT = c->stallT = 0;
    route_next(c);
    return 1;
  }
  return 0;
}

/* test: gracz jako uciekający kierowca (autopilot po ulicach) */
static int pilot;
static void traffic_watch(Car *c);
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
    gr_dist(misE_[1], misS_[1], misDist_[1]);
    if (pilot == 2 && !cars[drive].turn) route_next(&cars[drive]);
  }
  if (!pilot) pilot = 1;
}
int cars_pilot_there(void) { return pilotDone; }
/* silnik: zgaszony, kręci rozrusznik, pracuje */
static void motor_state(Car *c, KxVehicle *v, int mine) {
  int can = c->hp > 0 && !c->burnt && c->fuel > 0.01f, was = v->on;
  v->on = !can ? 0 : c->eng >= 1 ? 2 : c->eng > 0.02f ? 1 : 0;
  v->power = c->mis && !mine ? 1 : c->eng >= 1 ? auto_power(c) : 0;
  if (v->on == 2 && was != 2) v->eng = fmaxf(v->eng, v->rpmIdle * 0.1047f * 1.9f); /* zaskoczył: obroty podskakują i opadają */
  if (mine) kxp_wake(v->body); else v->steerRate = 0;
  v->flat = c->flat;
}
/* dźwięk: slot 0 — auto gracza, pozostałe — najbliższe pracujące silniki; do tego opony i pęd powietrza */
static int sndCar[KX_MOTORS], sndWait[KX_MOTORS], sndStamp;
static void motor_voice(int slot, int i, float gain, float pan, float cut) {
  Car *c = &cars[i]; KxVehicle *v = kxv(c->veh); if (!v) return;
  KxMotorIn in = {v->on, v->on ? v->eng * 9.549f : 0, v->load, v->gear == v->ngears || v->gear == 0 || v->shiftT > 0 ? 0 : v->gear < 0 ? 19 : 14, 0, gain, pan, cut};
  in.miss = v->on == 2 && c->hp < 40 ? (40 - c->hp) / 45 : c->fuel < 3 ? 0.5f : 0;
  audio_motor(slot, &DRIVE[c->type].m, &in);
}
static void cars_sound(void) {
  float yaw = drive >= 0 ? camYaw + PI_F / 2 + (cockpit ? camOff : 0) : W.yaw; int pick[KX_MOTORS] = {drive, -1, -1, -1}; float pd[KX_MOTORS] = {0, 26 * 26, 26 * 26, 26 * 26};
  sndStamp = 0;
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i]; KxVehicle *v = c->alive && i != drive ? kxv(c->veh) : NULL; if (!v || (!v->on && v->eng < 3)) continue;
    float dx = c->x - W.px, dz = c->z - W.pz, d = dx * dx + dz * dz;
    for (int k = 1; k < KX_MOTORS; k++) if (sndCar[k] == i + 1) d *= 0.7f; /* nie przeskakuj między równie bliskimi */
    for (int k = 1; k < KX_MOTORS; k++) if (d < pd[k]) { for (int q = KX_MOTORS - 1; q > k; q--) { pd[q] = pd[q - 1]; pick[q] = pick[q - 1]; } pd[k] = d; pick[k] = i; break; }
  }
  int used = 0;
  for (int k = 0; k < KX_MOTORS; k++) { int keep = 0; if (sndCar[k]) for (int q = 0; q < KX_MOTORS; q++) if (pick[q] == sndCar[k] - 1 && (k == 0) == (q == 0)) { keep = 1; used |= 1 << q; } if (!keep) { if (sndCar[k]) sndWait[k] = 9; sndCar[k] = 0; } }
  for (int k = 0; k < KX_MOTORS; k++) {
    if (!sndCar[k]) { audio_motor(k, NULL, NULL); if (sndWait[k] > 0) { sndWait[k]--; continue; } for (int q = k ? 1 : 0; q < (k ? KX_MOTORS : 1); q++) if (!(used >> q & 1) && pick[q] >= 0) { sndCar[k] = pick[q] + 1; used |= 1 << q; break; } }
    if (!sndCar[k]) continue;
    int i = sndCar[k] - 1; Car *c = &cars[i];
    if (i == drive) { motor_voice(k, i, 0.72f, 0, cockpit ? (car_open(c->type) ? 3200 : 1250) : 5200); continue; }
    float dx = c->x - W.px, dz = c->z - W.pz, d = sqrtf(dx * dx + dz * dz), rx = -cosf(yaw), rz = sinf(yaw), in = cockpit && drive >= 0 ? 0.55f : 1;
    motor_voice(k, i, 0.55f * in / (1 + d * 0.28f + d * d * 0.02f) * CLAMP((26 - d) / 6, 0, 1), d > 0.3f ? CLAMP((dx * rx + dz * rz) / d, -1, 1) * fminf(1, d / 3) : 0, (cockpit && drive >= 0 ? 1100 : 5200) / (1 + d * 0.10f));
  }
  if (drive >= 0) {
    Car *c = &cars[drive]; KxVehicle *v = kxv(c->veh); KxRoadIn r = {0}; float mr = 0; int air = 1;
    if (v) { for (int k = 0; k < 4; k++) { r.skid = fmaxf(r.skid, v->slip[k]); mr = fmaxf(mr, v->surfRoll[k]); if (v->ground[k]) air = 0; } }
    int open = car_open(c->type); r.roll = air ? 0 : fabsf(c->speed) * 1.9f; r.rough = CLAMP((mr - 1) * 0.16f, 0.06f, 0.8f); r.wet = CLAMP(g_wx.wet, 0, 1); r.wind = fminf(1.2f, fabsf(c->speed) / 17) * (open ? 1.0f : 0.7f); r.gain = 0.9f; r.cut = cockpit && !open ? 1900 : 7500;
    if (mr > 1.8f) r.skid *= 0.35f; /* na trawie i żwirze nie piszczy, tylko chrzęści */
    audio_road(&r);
  } else audio_road(NULL);
}
void cars_audio_tick(void) { if (sndStamp++ == 3) { audio_engine(0, 0); memset(sndCar, 0, sizeof sndCar); } } /* menu, sceny bez aut: silniki milkną */
static void oko_step(void);
void cars_update(void) {
  oko_step();
  float dt = 1.0f / 60;
  ruch_pomiar();
  if (Gr && W.time % 6 == 0) traffic_stream(0);
  float grip = S.maps[W.map].interior ? 1.0f : kxw_grip(&g_wx); /* mokro, kałuże, śnieg */
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    KxVehicle *v = kxv(c->veh);
    if (!v) continue;
    v->gripScale = grip; v->limit = v->eco = 0;
    int dead = c->hp <= 0; /* rozbity silnik: auto toczy się, ale nie jedzie */
    motor_state(c, v, i == drive);
    if (i == drive) {
      int ctl = !script_blocking() && !W.trans && !akcja_active() && !captive;
      if (c->eng < 1 && c->keys && c->hp > 0 && !c->burnt) c->eng = fminf(1, c->eng + dt / (0.85f + 0.012f * fmaxf(0, 70 - c->hp) + (c->fuel < 4 ? 0.6f : 0))); /* rozrusznik kręci dłużej, gdy silnik poturbowany */
      float thr = 0, st = 0;
      v->handbrake = 0; v->brakeIn = 0;
      if (ctl) {
        if (in.held[BTN_UP]) { if (kompan_waiting()) { static float last; if (g_time - last > 3 || g_time < last) ui_toast("Chwila, pasażer jeszcze wsiada"); last = g_time; } else thr += 1; }
        if (in.held[BTN_DOWN]) thr -= 1;
        if (in.held[BTN_SL] || in.held[BTN_LEFT]) st += 1;
        if (in.held[BTN_SR] || in.held[BTN_RIGHT]) st -= 1;
        if (in.held[BTN_JUMP]) v->handbrake = 1;
        { static int trab; if (in.pressed[BTN_FIRE]) { trab = 9; if (Mi) lok_klakson(c->x, c->z); } else if (trab > 0) trab--; int cz = !c->burnt && (in.held[BTN_FIRE] || trab); audio_horn(horn_of(c->type), cz, 0.5f, crew_fpp() && !car_roofless(i) ? 2600 : 5200); }
        if (in.pressed[BTN_RUN]) { g_sport ^= 1; modeT = g_time; settings_save(); sfx_play(SFX_BLIP); }
        if (pilot != 2) { v->eco = g_sport ? 0 : 1; v->limit = g_sport ? 0 : limMph / 4.25f; v->assist = g_sport ? 0.5f : 0.85f; }
        { /* auto ani drgnie mimo gazu albo leży na boku: podpowiedź i powrót na jezdnię */
          const KxBody *kb = kxp_body(v->body);
          int bad = Gr && fabsf(c->speed) < 0.5f && (thr != 0 || (kb && 1 - 2 * (kb->q[0] * kb->q[0] + kb->q[2] * kb->q[2]) < 0.5f));
          c->wedgeT = bad ? c->wedgeT + 1 : c->wedgeT > 0 ? c->wedgeT - 1 : 0;
          if (c->wedgeT == 100) ui_toast("R — wróć autem na jezdnię");
          if (c->wedgeT > 60 && in.pressed[BTN_RELOAD] && car_rescue(c)) { c->wedgeT = 0; sfx_play(SFX_CAR); camInit = 1; continue; }
        }
        if (enterT > 0) enterT--;
        else if (in.pressed[BTN_A] && (fabsf(c->speed) < 2.5f || car_afloat(i))) { v->throttle = 0; v->brakeIn = 1; if (law_stay_in()) cars_exit(!g_autoplay); continue; }
      } else { thr = 0; v->brakeIn = 1; }
      v->throttle = thr; v->steerIn = st; v->steerRate = 1.8f;
      if (pilot && Gr) {
        static int still;
        if (pilot == 1) { pilot = 2; pilot_start(c); still = 0; }
        ai_drive(i);
        if (dead) v->throttle = 0;
        still = pilotV > 0 && !pilotDone && fabsf(c->speed) < 0.6f && v->throttle != 0 ? still + 1 : still > 2 ? still - 2 : 0;
        if (still > 60 * 9 && !capHold) { fprintf(stderr, "[bot] AUTO ZAKLINOWANE %.1f,%.1f kąt %.2f — wraca na pas\n", c->x, c->z, c->ang); still = 0; car_rescue(c); }
      }
    } else if (c->slump[0] > 0) { /* za kierownicą siedzi trup: noga na chwilę wciska gaz, potem auto wytraca prędkość i staje, gdzie popadnie */
      if (c->slump[0] < 60) c->slump[0] += dt;
      float u = c->slump[0]; int s = (i * 7 + c->col * 3) & 1 ? 1 : -1; v->handbrake = 0; v->brakeIn = u > 1.6f ? 0.10f : 0;
      v->throttle = u < 0.9f && !dead ? 0.7f : 0; v->steerIn = s * fminf(1, u * 0.9f) * (u < 2.4f ? 0.45f : 0.25f); v->steerRate = 0.8f;
      if (c->slump[1] > 0) c->slump[1] += dt;
      if (u > 0.5f && u - dt <= 0.5f && (i + c->col) % 5 < 2) horn_at(c, 1);
    } else if (c->ai) {
      if (c->slump[1] > 0) c->slump[1] += dt;
      if (c->cop) cop_drive(i); else ai_drive(i);
      if (dead) v->throttle = 0;
    } else {
      v->throttle = 0; v->steerIn = 0; v->brakeIn = 0; v->handbrake = 1; /* zaparkowane: na ręcznym */
    }
  }
  auto_update(); auta_woda(dt);
  akcja_update();
  crew_update(dt); kompan_update(dt);
  brk_update();
  kxp_step(dt);
  if (KX_ENV("KX_PHYSDBG") && drive >= 0) {
    KxVehicle *v = kxv(cars[drive].veh); KxBody *b = kxp_body(v->body); V3 rt = kxp_dir(v->body, v3(0, 0, 1)), fw = kxp_dir(v->body, v3(1, 0, 0));
    fprintf(stderr, "fiz %.2f %.2f,%.2f mph=%.1f on=%d g=%d rpm=%.0f sp=%.2f load=%.2f thr=%.1f hb=%.0f st=%.2f obr=%.2f bok=%.2f przech=%.1f nurek=%.1f slip=%.2f %.2f %.2f %.2f mu=%.2f imp=%.0f\n", W.time / 60.0f, b->p.x, b->p.z, v->speed * 4.25f, v->on, v->gear, v->eng * 9.549f, v->clutch, v->load, v->throttle, v->handbrake, v->steer, b->w.y, v->lateral, asinf(rt.y) * 57.3f, asinf(fw.y) * 57.3f, v->slip[0], v->slip[1], v->slip[2], v->slip[3], v->surfMu[2], b->impact);
  }
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    car_sync(c);
    car_vs_world(i);
    KxVehicle *v = kxv(c->veh);
    if (v) c->wheelT = v->spin[2];
    if (i == drive) {
      traffic_watch(c);
      W.ppx = W.px; W.ppz = W.pz;
      W.px = c->x; W.pz = c->z; W.gy = c->y; W.yaw = wrap_pi(c->ang + PI_F / 2); /* minimapa i wszystko, co pyta o kierunek */
      /* kamera: kierunek auta z opóźnieniem + odchylenie myszą */
      camOff -= in.mdx * 0.004f;
      if (fabsf(in.mdx) < 0.01f) camT += dt; else camT = 0;
      if (camT > 1.2f) camOff *= 0.94f;
      camOff = CLAMP(camOff, -2.6f, 2.6f);
      if (lookK > 0) camOff += (lookA - camOff) * 0.09f;
      camPit = cockpit || captive ? CLAMP((camPit - in.mdy * 0.003f) * (camT > 1.2f ? 0.94f : 1), -0.6f, 0.6f) : 0;
      if (lookK > 0) camPit = 0.17f * CLAMP(camOff / lookA, 0, 1);
      if (cabLook) { camOff = cabYaw; camPit = cabPit; }
      if (in.pressed[BTN_CROUCH] && !captive && !lookK) { g_carview ^= 1; settings_save(); camOff = camPit = 0; sfx_play(SFX_BLIP); }
      if (!captive && !lookK) cockpit = g_carview;
      cabin_head(c, v, dt);
      float target = c->ang + (c->speed < -0.5f ? PI_F : 0);
      if (v && c->speed > 3) target -= CLAMP(atan2f(v->lateral, c->speed), -0.5f, 0.5f) * 0.55f; /* w poślizgu kamera patrzy tam, dokąd auto naprawdę jedzie */
      if (!camInit) { camYaw = target; camInit = 1; }
      camYaw += wrap_pi(target - camYaw) * fminf(1, 3.2f * dt);
    }
  }
  kxp_clear_impacts();
  cars_sound();
}

/* ---- konwój: gracz jedzie jako więzień; potem wraca na nogi obok auta */
void cars_captive(int i) {
  capHold = capEmpty = 0; cockpit = g_carview; camOff = camPit = 0;
  if (i >= 0) { drive = i; captive = 1; Car *c = &cars[i]; c->ai = 0; c->keys = 1; c->eng = 1; c->keep = 1; camYaw = c->ang; camInit = 1; W.px = W.ppx = c->x; W.pz = W.ppz = c->z; return; }
  if (!captive) return;
  captive = 0; pilot = 0; pilotV = 0; if (drive < 0) return;
  Car *c = &cars[drive]; float x, z;
  if (cars_out_spot(drive, &x, &z)) { W.px = W.ppx = x; W.pz = W.ppz = z; W.gy = world_ground_at(x, c->y, z); }
  W.yaw = c->ang + PI_F / 2; W.pitch = 0; drive = -1; audio_engine(0, 0);
}
int cars_is_captive(void) { return captive; }
void cars_convoy_hold(int on) { capHold = on; }
void cars_convoy_empty(int on) { capEmpty = on; }
/* pusta ulica pod zasadzkę: ruch w pobliżu znika, byle nie na oczach gracza */
void cars_clear_road(float x, float z, float r) {
  for (int i = ncars - 1; i >= 0; i--) {
    Car *c = &cars[i];
    if (!c->alive || !c->ai || c->mis || c->cop || c->keep || i == drive || (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) > r * r) continue;
    float d2 = (c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz);
    if (d2 > 34 * 34 || (d2 > 9 * 9 && !(g_render && r_visible_sphere(c->x, c->y + 0.5f, c->z, 1.5f)))) car_drop(i);
  }
}
void cars_convoy_escort(int i) { if (i >= 0 && i < ncars) { cars[i].mis = 3; cars[i].misV = 1.0f; } }
void cars_ready(int i) { if (i >= 0 && i < ncars) { cars[i].keys = 1; cars[i].locked = 0; cars[i].fuel = 100; } } /* kluczyki w stacyjce, pełny bak */
/* rozmowa z policjantem przy oknie kierowcy: widok z kabiny i głowa w lewo; po wszystkim wraca poprzedni widok */
void cars_window_look(int on) { if (on && !lookK) { lookPit = cockpit; cockpit = 1; lookK = 1; lookA = 1.36f; } else if (!on && lookK) { cockpit = lookPit; lookK = 0; camOff = camPit = 0; } }
void cars_route_here(int i) { if (Gr && i >= 0 && i < ncars && cars[i].alive) { cop_reloc(&cars[i]); cars[i].relocT = 0; cars[i].stuckT = 0; cars[i].yield = 0; } }
static int road_tile(int c) { return c == '.' || c == '+' || c == 'c'; }
int cars_ahead(float dist, float *ox, float *oz, float *oang, float *ohw) { /* wzdłuż ulicy, którą jedzie gracz, najprościej jak się da */
  if (!Gr || drive < 0) return 0;
  Car *c = &cars[drive]; int e; float s, x, y, z, dx, dz; if (!graph_nearest(c->x, c->y, c->z, &e, &s)) return 0;
  edge_pt(e, 0, s, &x, &y, &z, &dx, &dz); float sg = c->speed < 0 ? -1 : 1, fx = fwdx(c->ang) * sg, fz = fwdz(c->ang) * sg; int d = dx * fx + dz * fz < 0; float at_ = d ? edgeL[e] - s : s;
  for (int g = 0; g < 14; g++) {
    float Le = edgeL[e], left = Le - at_;
    if (dist < left - 5 && (Mi || !gr_curvy(e)) && Le > 13) {
      float q = fmaxf(at_ + dist, 6); if (q > Le - 6) return 0;
      edge_pt(e, d, q, ox, &y, oz, &dx, &dz); if (town_level(*ox, y, *oz)) return 0;
      *oang = atan2f(-dz, dx); if (Mi) { *ohw = gr_half(e); return !kxr_bridge(&Mi->road, e, q); } float w = 0.5f; while (w < 5 && road_tile(city_tile((int)floorf(*ox - dz * w), (int)floorf(*oz + dx * w)))) w += 0.25f; *ohw = w; return 1;
    }
    dist -= left; at_ = 0; int n = edge_end(e, d), b = -1, bd = 0; float bw = 0.2f, x0, z0; edge_pt(e, d, Le, &x0, &y, &z0, &fx, &fz);
    for (int k = 0; k < nodeN[n]; k++) { int q = nodeE[n][k], dd = gr_out(q, n); if (q == e) continue; edge_pt(q, dd, 0, &x, &y, &z, &dx, &dz); float w = dx * fx + dz * fz; if (w > bw) { bw = w; b = q; bd = dd; } }
    if (b < 0) return 0;
    e = b; d = bd; if (dist < 6) dist = 6;
  }
  return 0;
}
int cars_far_spot(float x, float z, float dmin, float dmax, float *ox, float *oz) { /* skrzyżowanie w podanej odległości */
  if (!Gr) return 0;
  int n = -1; float bw = -1;
  for (int k = 0; k < grN; k++) {
    float nx, nz; gr_node(k, &nx, &nz); float d = hypotf(nx - x, nz - z), w = (float)(rand() % 1000);
    if (nodeN[k] < 3 || d < dmin || d > dmax || w < bw) continue;
    bw = w; n = k;
  }
  if (n < 0) return 0;
  gr_node(n, ox, oz); return 1;
}
/* ---- przepisy: prędkość, czerwone światło, jazda po chodniku; o mandacie decyduje law.c (musi to widzieć patrol) */
int cars_mirror(const RCam *cam, RMirror *m) { return drive >= 0 && cockpit && !captive && !scena_on() ? kokpit_mirror(cam, m) : 0; }
int cars_limit(void) { return limMph; }
/* głowa kierowcy: bezwładność w kabinie i spojrzenie w zakręt */
static void cabin_head(const Car *c, const KxVehicle *v, float dt) {
  KxBody *b = v ? kxp_body(v->body) : NULL; if (!b) { kxhd_reset(&eyeH); eyeW.on = 0; return; }
  V3 f = kxp_dir(v->body, v3(1, 0, 0)), u = kxp_dir(v->body, v3(0, 1, 0)), r = kxp_dir(v->body, v3(0, 0, 1)), vl = b->v; (void)c;
  kxhd_update(&eyeH, v3(v3dot(vl, f), v3dot(vl, u), v3dot(vl, r)), b->w.y, v->steer, 1 / 1.9f, g_headbob == 0 ? 0.45f : g_headbob == 1 ? 0.75f : 1, dt);
  kxb_wheel_follow(&eyeW, kxb_wheel_turn(v->steer, v->maxSteer), dt);
}
static void traffic_watch(Car *c) {
  static float over, walk; static int inNode = -1;
  if (captive || !Gr || g_autoplay || S.maps[W.map].interior || W.trans) { limMph = 0; return; }
  float sp = fabsf(c->speed), mph = sp * 1.9f * 2.237f, s;
  int e;
  if (W.time % 20 == 0 && graph_nearest(c->x, c->y, c->z, &e, &s)) limMph = gr_limit(e);
  if (!limMph) return;
  over = mph > limMph + 9 ? over + 1.0f / 60 : 0;
  if (over > 0.9f) { over = 0.2f; law_crime(CR_SPEED, c->x, c->z); }
  int onw; if (Mi) { KxrHit q; onw = kxr_query(&Mi->road, c->x, c->z, &q) && q.kind == KXR_WALK && q.d > 0.45f; } else onw = city_tile((int)floorf(c->x), (int)floorf(c->z)) == ',' && c->y < 1;
  walk = sp > 2.4f && onw ? walk + 1.0f / 60 : 0;
  if (walk > 0.6f) { walk = 0; law_crime(CR_WALK, c->x, c->z); }
  if (W.time % 3) return;
  static int lastE = -1, lastD; int now = gr_node_at(c->x, c->z);
  if (now >= 0 && now != inNode && sp > 1.6f && lastE >= 0 && edge_end(lastE, lastD) == now && gr_rule(lastE, lastD) == 2 && gr_light(lastE, lastD) == 0) law_crime(CR_RED, c->x, c->z);
  if (now < 0 && graph_nearest(c->x, c->y, c->z, &e, &s)) { float x, y, z, dx, dz; edge_pt(e, 0, s, &x, &y, &z, &dx, &dz); lastE = e; lastD = (dx * fwdx(c->ang) + dz * fwdz(c->ang)) * (c->speed < 0 ? -1 : 1) < 0; }
  inNode = now;
}

/* kamera zza auta; zwraca 1, gdy gracz prowadzi */
static float camY;
int cars_camera(RCam *cam, float alpha) {
  if (drive < 0) return 0;
  Car *c = &cars[drive];
  (void)alpha;
  if (captive) { /* tylna kanapa radiowozu */
    KxVehicle *kv = kxv(c->veh);
    if (kv) {
      const float *q = &CAB[c->type].b; float rh = rideH[c->type], X = q[0] - 0.36f, Y = q[1] + 0.315f - rh, Z = 0.13f;
      V3 e = kxp_to_world(kv->body, v3(X, Y, Z)), f = kxp_to_world(kv->body, v3(X + 1, Y, Z));
      cam->pos = e; cam->yaw = atan2f(f.x - e.x, f.z - e.z) + camOff; cam->pitch = asinf(CLAMP(f.y - e.y, -1, 1)) * cosf(camOff) - 0.07f + camPit;
      cam->fov = (float)g_cfg.fov;
      return 1;
    }
  }
  if (cockpit) { /* oczy kierowcy: kamera sztywno w kabinie, mysz obraca głowę */
    KxVehicle *kv = kxv(c->veh);
    if (kv) {
      const float *q = &CAB[c->type].b; float rh = rideH[c->type]; V3 o = v3(q[0] + EYE_X + eyeH.p.x, q[1] + EYE_Y - rh + eyeH.p.y, CAB[c->type].z + eyeH.p.z);
      { float dk = cars_duck(); o.y -= 0.064f * dk; o.x -= 0.030f * dk; o.z *= 1 - 0.30f * dk; } /* schylony za drzwiami */
      { float sd = CLAMP((fabsf(camOff) - 0.9f) / 1.2f, 0, 1); o.x += 0.05f * sd; o.z += (camOff > 0 ? -0.045f : 0.06f) * sd; } /* patrząc za siebie, kierowca wychyla się */
      V3 e = kxp_to_world(kv->body, o), f = kxp_dir(kv->body, v3(1, 0, 0)), sd = kxp_dir(kv->body, v3(0, 0, 1)); float co = camOff + eyeH.look * (1 - fminf(1, fabsf(camOff) * 2));
      cam->pos = e; cam->yaw = atan2f(f.x, f.z) + co; cam->pitch = asinf(CLAMP(f.y, -1, 1)) * cosf(co) + asinf(CLAMP(sd.y, -1, 1)) * -sinf(co) - 0.19f + camPit + eyeH.pitch;
      cam->roll = -asinf(CLAMP(sd.y * cosf(co) + f.y * sinf(co), -1, 1)) * 0.7f + eyeH.roll;
      cam->fov = (float)g_cfg.fov;
      return 1;
    }
  }
  float yaw = camYaw + camOff;
  float fx = fwdx(yaw), fz = fwdz(yaw);
  float want = (car_heavy(c->type) ? 4.7f : 3.6f) + fminf(1.4f, fabsf(c->speed) * 0.1f);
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
  by = camY + (car_heavy(c->type) ? 0.35f : 0);
  float tx = c->x, ty = by + 0.62f, tz = c->z;
  float px = c->x - fx * camDist, py = by + 1.25f + camDist * 0.08f, pz = c->z - fz * camDist;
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
  auta_lights();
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

/* kabina: kierownica i ludzie (kierowca, w taksówce i limuzynie bywa pasażer) */
int car_mats(const Car *c, M4 *body, M4 *pre) {
  KxVehicle *v = kxv(c->veh); if (!v) { *body = m4_identity(); return 0; }
  *body = m4_mul(kxp_matrix(v->body), m4_translate(0, -rideH[c->type], 0));
  if (g_spaceK == 1) return 0;
  *pre = m4_mul(m4_translate(c->x, c->y, c->z), m4_mul(r_space(), m4_translate(-c->x, -c->y, -c->z))); return 1;
}
int cabin_man(const Car *c, int i) {
  static int who[12], n = -1;
  if (n < 0) {
    static const char *const N[] = {"vincenzo", "gliniarz", "pan", "pan2", "pan3", "robotnik", "robotnik2", "pan2", "marynarz", "agent", "pan", "pani3"}; /* za kierownicą nikt w długim płaszczu: poły zahaczałyby o wieniec */
    for (n = 0; n < 12; n++) who[n] = human_find(N[n]);
  }
  if (i == drive) return who[captive ? 1 : 0];
  if (c->cop || c->type == VT_POLICE) return cop_face(i, 0);
  if (car_work(c->type)) return who[5 + (c->col & 1)];
  int k = 2 + (unsigned)(c->col * 7 + i * 3 + c->type) % 10;
  return who[k == 11 && (c->type == VT_COUPE || c->type == VT_ROADSTER || c->type == VT_SPEEDSTER || c->type == VT_SPECIAL) ? 3 : k];
}
void seat_stance(const Car *c, int type, int seat, float wheel, KxStance *b) { /* spoczynkowa pozycja w fotelu: 0 kierowca, 1 obok, 2 z tyłu */
  KxSeat s; KxFigure f; car_seat_spec(c, seat ? 1 : 0, seat ? 1 : -1, &s); if (seat == 2 && c->type != VT_POLICE) { s.hip.x = car_rear(c->type) + 0.085f; s.toe = car_rear_toe(c->type); s.well = s.rise = 0; } /* tylna kanapa: buty przed oparciem przedniej */
  human_figure(type, &f); kxb_seated(&s, &f, wheel, b);
}
static int dbgWho[2] = {-1, -1};
void cars_who(int seat, int type) { dbgWho[seat & 1] = type; } /* debug auto kto / obok: kto siedzi w aucie gracza */
static float dbgOko[5]; static int dbgOkoOn;
void cars_oko(const float *v) { dbgOkoOn = v != NULL; if (v) memcpy(dbgOko, v, sizeof dbgOko); else world_debug_cam(NULL); } /* debug oko X Y Z YAW PITCH: kamera w układzie auta gracza (yaw 0 = do przodu, + w lewo) */
static void oko_step(void) {
  if (!dbgOkoOn || drive < 0) return;
  const Car *c = &cars[drive]; V3 a = car_to_world(c, v3(dbgOko[0], dbgOko[1], dbgOko[2])), b = car_to_world(c, v3(dbgOko[0] + cosf(dbgOko[3]), dbgOko[1], dbgOko[2] - sinf(dbgOko[3])));
  float v[5] = {a.x, a.y, a.z, atan2f(b.x - a.x, b.z - a.z), dbgOko[4]}; world_debug_cam(v);
}
static void seat_draw(const Car *c, int type, int seat, float wheel, const M4 *body, const M4 *pre, float talk, float head, int lod, int eye) {
  KxSeat s; KxFigure f; KxStance b; if (seat < 2 && dbgWho[seat] >= 0) type = dbgWho[seat];
  car_seat_spec(c, seat ? 1 : 0, seat ? 1 : -1, &s);
  if (seat == 2 && c->type != VT_POLICE) { s.hip.x = car_rear(c->type) + 0.085f; s.toe = car_rear_toe(c->type); s.well = s.rise = 0; } /* tylna kanapa: buty przed oparciem przedniej */
  int k = seat == 1; float sl = seat == 2 ? 0 : c->slump[k] > 0 ? fminf(1, c->slump[k] * 2.2f) : 0, dk = seat == 0 && c == &cars[drive < 0 ? 0 : drive] && drive >= 0 ? cars_duck() : 0; if (sl > 0) s.wheel = 0;
  human_figure(type, &f); kxb_seated(&s, &f, wheel, &b); b.headYaw = head; float in_ = s.hip.z < 0 ? 1.0f : -1.0f; /* do środka auta */
  if (sl > 0) { sl = sl * sl * (3 - 2 * sl); b.roll += in_ * 0.42f * sl; b.lean += 0.10f * sl; b.spine += 0.34f * sl; b.headPitch += 0.55f * sl; b.headYaw = head * (1 - sl); }
  if (dk > 0) { b.roll += in_ * 0.40f * dk; b.lean += 0.16f * dk; b.spine += 0.22f * dk; b.headPitch -= 0.20f * dk; }
   human_body(type, &b, body, pre, NULL, talk, lod, eye, NULL);
}
static void cabin_draw(const Car *c, int i, const M4 *body, const M4 *phys, const M4 *pre, float wheel, float d2) { /* wheel: obrót kierownicy, + w lewo */
  int t = c->type, sc = scena_on(), lod = d2 > 5 * 5, eye = i == drive && cockpit && !captive && !sc, ps = kompan_seated(i);
  M4 wm = m4_mul(*body, m4_mul(m4_translate(CAB[t].wx, CAB[t].wy, CAB[t].z), m4_mul(m4_rotz(-WHEEL_TILT), m4_rotx(-wheel))));
  r_draw(&steerMesh[t][lod], &wm, 0);
  kokpit_draw(c, i, body, d2);
  if (!c->ai && i != drive && !dbgShow && ps < 0 && c->slump[0] <= 0 && c->slump[1] <= 0) return;
  if ((i == drive && captive && capEmpty) || (c->mis == 3 && capEmpty)) return; /* konwojenci wysiedli do walki */
  int l = d2 < 5 * 5 ? 0 : d2 < 13 * 13 ? 1 : 2;
  if (eye && !crew_hides(i, 0)) { M4 w0 = m4_mul(*body, m4_mul(m4_translate(CAB[t].wx, CAB[t].wy, CAB[t].z), m4_rotz(-WHEEL_TILT))), ey = m4_mul(*body, m4_translate(CAB[t].b + EYE_X, CAB[t].y + EYE_Y, CAB[t].z)); wheel_hands_draw(&w0, 0.088f, wheel, &ey, HINGE[t].door[3] - 0.025f - fabsf(CAB[t].z)); g_body_noarms = 1; }
  if (c->type == VT_POLICE && i != drive && (c->ai || c->slump[0] > 0)) { /* radiowóz: we dwóch, chyba że ktoś wysiadł */
    int dv = patrol_out(i, 0) || crew_hides(i, 0) ? -1 : cop_face(i, 0), pt = crew_hides(i, 1) ? -1 : patrol_man(i, 1);
    if (c->noPass && !c->pass && c->slump[1] <= 0) pt = -1;
    if (dv >= 0) seat_draw(c, dv, 0, wheel, phys, pre, 0, 0.12f * sinf(g_time * 0.5f + i), l, 0);
    if (pt >= 0) seat_draw(c, pt, 1, 0, phys, pre, 0, c->pass ? 0.25f : -0.12f + 0.2f * sinf(g_time * 0.37f + i), l, 0);
    return;
  }
  if (!crew_hides(i, 0) && (c->ai || i == drive || dbgShow || c->slump[0] > 0) && !(eye && fabsf(camOff) > 1.25f)) seat_draw(c, cabin_man(c, i), 0, wheel, phys, pre, i == drive ? scena_seat_talk(0) : 0, i == drive && sc && ps >= 0 ? 0.55f : 0.10f * sinf(g_time * 0.43f + i), eye ? 0 : l, eye);
  if (i == drive && dbgWho[1] >= 0) seat_draw(c, 0, 1, 0, phys, pre, 0, 0, l, 0);
  else if (ps >= 0 && !crew_hides(i, 1)) seat_draw(c, ps, 1, 0, phys, pre, sc ? scena_seat_talk(1) : 0, sc ? -0.55f : -0.16f - 0.14f * sinf(g_time * 0.31f), l, 0); /* kto jedzie z nami */
  if ((i == drive && captive) || (i != drive && c->ai && (t == VT_TAXI || t == VT_LIMO || t == VT_POLICE || ((t == VT_PHAETON || t == VT_WAGON || t == VT_AERO || t == VT_TUDOR) && (c->col * 5 + i) % 2)) && (c->col + i) % 3 && !crew_hides(i, 1))) seat_draw(c, t == VT_POLICE ? cabin_man(c, i) : cabin_man(c, i + 5), t == VT_POLICE ? 1 : 2, 0, phys, pre, 0, 0.3f * sinf(g_time * 0.31f + i), l, 0); /* pasażer */
}

/* oczy siedzącego w aucie (układ świata) i kierunek jazdy jako yaw; seat: 0 kierowca, 1 pasażer obok */
int cars_seat(int i, int seat, V3 *h, float *yaw) {
  if (i < 0 || i >= ncars || !cars[i].alive) return 0;
  KxVehicle *v = kxv(cars[i].veh);
  if (!v) return 0;
  int t = cars[i].type; float X = CAB[t].b + EYE_X, Y = CAB[t].y + EYE_Y - rideH[t], Z = seat ? -CAB[t].z : CAB[t].z;
  V3 e = kxp_to_world(v->body, v3(X, Y, Z)), f = kxp_to_world(v->body, v3(X + 1, Y, Z));
  *h = e; *yaw = atan2f(f.x - e.x, f.z - e.z);
  return 1;
}

u32 car_tint(const Car *c) { return c->burnt ? 0xFF1E1A18 : VS[c->type].fixedCol ? VS[c->type].col : COLS[c->col]; }
/* za rogiem: auta, którego nie widać zza domów (z zapasem 3 jednostek na obie strony), karta nie dostaje; sprawdzane co dziesiątą klatkę */
typedef struct { short t; unsigned char ok, hid; } Zaslon;
static int za_domem(Zaslon *q, float x, float z) {
  if (!Mi) return 0; short t = (short)(W.time & 0x3fff); int d = t - q->t; if (!q->ok || d < 0 || d > 9) { if (r_shadow_active()) return q->ok && q->hid; q->t = (short)(t - (q->ok ? 0 : (int)(fabsf(x * 7 + z * 13)) % 9)); q->ok = 1; q->hid = !mi_widzi(x, z, 3.0f); } return q->hid;
}
static Zaslon parkZ[MAXPARK], carZ[MAXCARS];
static void parks_draw(void) { /* zaparkowane dalej niż sięga fizyka: ta sama siatka, to samo miejsce, więc zamiany nie widać */
  int sh = r_shadow_active(); float R = sh ? 60 : g_cfg.detail < 0.7f ? 100 : PARK_R - 14; /* lista odświeża się co 14 jednostek drogi */
  for (int k = 0; k < nparks; k++) { if (parks[k].taken) continue; float x = parks[k].x, z = parks[k].z, dx = x - g_camPos.x, dz = z - g_camPos.z, d2 = dx * dx + dz * dz; if (d2 > R * R) continue;
    int t = parks[k].type; float y = world_ground_at(x, 0, z); if (!r_visible_sphere(x, y + 0.6f, z, car_heavy(t) ? 2.3f : 1.8f)) continue; if (d2 > 24 * 24 && za_domem(&parkZ[k], x, z)) continue; if (d2 < 70 * 70 && near_car(x, z, 2.4f, -1)) continue;
    float f = (R - sqrtf(d2)) / 10; if (!sh) r_fade(f < 1 ? fmaxf(f, 0.02f) : 0); M4 m = m4_mul(m4_translate(x, y, z), m4_roty(parks[k].ang)); r_draw(&carPaint[t][2], &m, VS[t].fixedCol ? VS[t].col : COLS[parks[k].col]); r_draw(&carFar[t][d2 > 70 * 70], &m, 0); if (d2 < 60 * 60) r_draw_glass(&carGlass[t][2], &m, 0x24FFFFFF);
  }
  if (!sh) r_fade(0);
}
void cars_draw(void) {
  auto_debris_draw(); tyres_draw(); if (Mi) parks_draw();
  for (int i = 0; i < ncars; i++) {
    Car *c = &cars[i];
    if (!c->alive) continue;
    float d2 = (c->x - g_camPos.x) * (c->x - g_camPos.x) + (c->z - g_camPos.z) * (c->z - g_camPos.z); /* od kamery, nie od gracza: w scenach to dwa różne miejsca */
    if (d2 > CAR_SEE * CAR_SEE) continue; if (!r_shadow_active()) r_fade(0);
    if (!r_visible_sphere(c->x, c->y + 0.6f, c->z, car_heavy(c->type) ? 2.3f : 1.8f)) continue; if (d2 > 24 * 24 && i != drive && za_domem(&carZ[i], c->x, c->z)) continue;
    const VSpec *vs = &VS[c->type];
    KxVehicle *v = kxv(c->veh);
    if (!v) continue;
    /* nadwozie: pełna orientacja bryły (przechył, nurkowanie, dachowanie wynikają z fizyki) */
    M4 bm = kxp_matrix(v->body), phys, pre; int sp = car_mats(c, &phys, &pre);
    if (sp) bm = m4_mul(pre, bm); /* auto w hali albo salonie */
    M4 body = sp ? m4_mul(pre, phys) : phys;
    float ld = d2 / (g_cfg.detail * g_cfg.detail); /* jakość przesuwa progi szczegółu */
    if (d2 > 90 * 90 && !r_shadow_active()) r_fade(fmaxf(0.02f, fminf(1, (CAR_SEE - sqrtf(d2)) / 12)));
    int lod = r_shadow_active() ? (ld < 8 * 8 ? 1 : 2) : ld > 22 * 22 ? 2 : ld > 13 * 13; float ws = vs->wr / 0.17f;
    if (!lod && auto_split(c)) auto_draw(c, &body, car_tint(c));
    else {
      r_deform(c->dent, c->ndent);
      r_draw(&carPaint[c->type][lod], &body, car_tint(c));
      int dal = d2 > (r_shadow_active() ? 12 * 12 : 45 * 45) && lod == 2; r_draw(dal ? &carFar[c->type][d2 > 70 * 70] : &carRest[c->type][lod], &body, c->burnt ? 0xFF4A4440 : 0);
      if (!c->burnt) { if (!lod) auto_glass(c, &body); r_draw_glass(&carGlass[c->type][lod], &body, 0x24FFFFFF); r_glass_wet(NULL); }
      r_deform(NULL, 0);
    }
    if (c->flood < 1 && c->y < -0.3f && !sp && ld < 40 * 40) auta_woda_draw(c, &body);
    if (c->load > 0 && ld < 60 * 60) crates_bed_draw(&body, c->load, 0);
    if (!r_shadow_active() && !c->burnt && ld < 26 * 26) { r_deform(c->dent, c->ndent); r_draw(&carSign[c->type][(c->col * 3 + c->park * 5 + c->type) & 3], &body, 0); r_deform(NULL, 0); } /* tablice i napisy na burtach */
    if (!r_shadow_active() && ld < 26 * 26) cabin_draw(c, i, &body, &phys, sp ? &pre : NULL, i == drive && eyeW.on ? eyeW.angle : kxb_wheel_turn(v->steer, v->maxSteer), d2);
    /* koła: na ugiętym zawieszeniu, obrót z prędkości, przednie skręcają */
    if (d2 < (r_shadow_active() ? 12 * 12 : 45 * 45))
      for (int w = 0; w < 4; w++) {
        V3 m = v->mount[w];
        float wy = kxp_body(v->body)->sleeping || ld > 24 * 24 || r_shadow_active() ? m.y - (v->ground[w] ? v->rest - v->compress[w] : v->rest) : kxv_wheel_y(v, w); /* z bliska dokładnie, z daleka z ostatniego kroku fizyki */
        float st = w < 2 ? v->steer : 0;
        M4 wm = m4_mul(bm, m4_mul(m4_translate(m.x, wy, m.z + (m.z > 0 ? 0.02f : -0.02f)), m4_mul(m4_roty(st), m4_mul(m4_rotz(-v->spin[w]), m4_scale(ws, ws, 1)))));
        if (KX_ENV("KX_WHEELDBG") && !r_shadow_active()) { V3 lo = m4_point(bm, v3(m.x, wy, m.z)); fprintf(stderr, "kolo auto %d typ %d w%d spod-ziemia %.4f compress %.4f rest %.3f ai %d sp %.1f\n", i, c->type, w, (lo.y - world_ground_at(lo.x, lo.y, lo.z)) * bm.m[5] - vs->wr, v->compress[w], v->rest, c->ai, c->speed); }
        r_draw(&wheelMesh[kolo_(c->type)][lod], &wm, 0);
        if (w > 1 && car_heavy(c->type) && lod < 2) { wm = m4_mul(wm, m4_translate(0, 0, m.z > 0 ? -0.115f : 0.115f)); r_draw(&wheelMesh[1][1], &wm, 0); } /* bliźniacze koła z tyłu */
      }
    auto_fx(i, d2);
    if (c->ai || i == drive) {
      float fx = fwdx(c->ang), fz = fwdz(c->ang), lx = fz, lz = -fx;
      float on = S.maps[W.map].interior ? 1 : fmaxf(CLAMP((g_nightK - 0.3f) * 4, 0, 1), g_rainK > 0.25f ? 0.7f : 0); /* pozycyjne po zmroku i w deszczu */
      float rear = on * 0.45f + (v->brakeIn > 0.1f ? 0.55f : 0);                                                   /* stop przy hamowaniu */
      int hv = car_heavy(c->type); int ty_ = c->type, sp_ = ty_ == VT_SPECIAL; float lz_ = hv ? 0.372f : sp_ ? 0.225f : vs->W - (ty_ == VT_AERO ? 0.150f : 0.135f), tx_ = hv ? 1.56f : sp_ ? 0.88f : 0.38f - vs->wrx, tz_ = hv ? 0.470f : sp_ ? 0.225f : vs->W - 0.08f; /* lampy ciężarówek i wyścigówki siedzą gdzie indziej */
      for (int s = -1; s <= 1; s += 2) {
        if (on > 0.02f && !(i == drive && (cockpit || captive)) && !(c->gone & (s > 0 ? GB_LAMPL : GB_LAMPR))) r_glow(c->x + fx * vs->lx + lx * lz_ * s, c->y + (hv ? 0.598f : sp_ ? 0.420f : ty_ == VT_AERO ? 0.430f : 0.455f), c->z + fz * vs->lx + lz * lz_ * s, 0.2f, 0.75f * on, 0.68f * on, 0.5f * on);
        if (rear > 0.02f) r_glow(c->x - fx * tx_ + lx * tz_ * s, c->y + (hv ? 0.427f : sp_ ? 0.300f : 0.335f), c->z - fz * tx_ + lz * tz_ * s, 0.12f, 1.1f * rear, 0.09f * rear, 0.05f * rear);
      }
      if (c->cop || c->mis == 3 || (i == drive && captive)) { /* koguty: czerwono-niebieskie błyski */
        float ph = fmodf(g_time * 3 + i, 1.0f);
        if (!(i == drive && captive)) r_glow(c->x - fx * 0.1f, c->y + 0.88f, c->z - fz * 0.1f, 0.5f, ph < 0.5f ? 1.6f : 0.1f, 0.1f, ph < 0.5f ? 0.1f : 1.8f);
      }
      if (c->type == VT_TAXI && on > 0.02f) r_glow(c->x - fx * 0.16f, c->y + 0.865f, c->z - fz * 0.16f, 0.3f, 0.8f, 0.6f, 0.2f);
      /* spaliny przy ruszaniu i na zimno */
      if (fabsf(c->speed) > 0.3f && d2 < 30 * 30) {
        float ph = fmodf(g_time * 1.6f + i * 0.3f, 1.0f);
        r_puff(c->x - fx * (vs->L + 0.15f + ph * 0.6f), c->y + 0.18f + ph * 0.25f, c->z - fz * (vs->L + 0.15f + ph * 0.6f), 0.12f + ph * 0.25f, 0.35f, 0.34f, 0.33f, 0.18f * (1 - ph));
      }
    }
  }
  if (!r_shadow_active()) r_fade(0);
}

/* test: wszystkie typy aut w rzędzie przed graczem */
void cars_showcase(int from, float ang) {
  for (int i = 0; i < ncars; i++) kxv_remove(cars[i].veh);
  ncars = 0; genCars++;
  for (int k = 0, t = from; t < VT_N; t++, k++) {
    Car *c = &cars[ncars++];
    memset(c, 0, sizeof *c);
    c->x = W.px + 3.0f + k * (from ? 3.4f : 2.4f); c->z = W.pz + (t & 1 ? 1.3f : -1.3f);
    c->ang = ang < 90 ? ang : (t & 1) ? 2.3f : 0.85f; /* ukośnie, widok 3/4 */ c->type = t; c->col = (t * 3) % NCOL; c->alive = 1;
  }
  cars_spawn_all(); dbgShow = 1;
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
    if (KX_ENV("KX_ALLCARS") && fabsf(c->x - W.px) + fabsf(c->z - W.pz) > 60) continue;
    printf("[auto %d%s%s thr=%.1f br=%.1f st=%.1f hb=%.0f sl=%d odc=%d s=%.1f] %.2f,%.2f,%.2f ang=%.2f v=%.2f bieg=%d obr=%.2f przechył=%.1f° ugięcie=%.3f/%.3f/%.3f/%.3f poślizg=%.2f hp=%.0f\n", i, i == drive ? " GRACZ" : "", c->cop ? " COP" : c->type == VT_POLICE ? " pol" : "", v->throttle, v->brakeIn, v->steerIn, v->handbrake, kxp_body(v->body)->sleeping, c->e, c->s,
           b->p.x, b->p.y, b->p.z, c->ang, c->speed, v->gear, v->rpm, acosf(fminf(1, up.y)) * 57.3f, v->compress[0], v->compress[1], v->compress[2], v->compress[3], v->slip[2], c->hp);
    if (i != drive && !KX_ENV("KX_ALLCARS")) break;
  }
}
/* tryb jazdy: tabliczka po przełączeniu; w pościgu przypomnienie, że eko trzyma limit */
static void mode_hud(void) {
  static int was = -1, hints; static float sinceIn; if (was != drive) { was = drive; sinceIn = g_time; hints++; }
  int chase = !g_sport && law_stars() > 0 && !g_autoplay, first = hints <= 3 && g_time - sinceIn < 6 && !g_autoplay, on = g_time - modeT < 2.6f || chase || first;
  float e = kxu_to(kxu_id("tryb", 0), on ? 1 : 0, 0, 9), cx = UI_W / 2, y = UI_H - 92 + (1 - e) * 10; if (e < 0.02f) return;
  const char *t = g_sport ? "Sport" : "Eko", *d = g_time - modeT < 2.6f ? (g_sport ? "pełna moc, bez limitu" : "przepisowo, trzyma limit ulicy") : g_sport ? "Shift: tryb eko, przepisowo" : "Shift: tryb sport, bez limitu";
  float w = d2_text_w(FONT_COND, 24, t) + d2_text_w(FONT_SANS, 16, d) + 50; uint32_t col = g_sport ? 0xFFE8644E : 0xFF9CC48A;
  d2_shadow(cx - w / 2, y, w, 36, 6, 10, kxu_a(0x90000000, e)); d2_rrect(cx - w / 2, y, w, 36, 6, kxu_a(0xE6140E0B, e)); d2_rrect(cx - w / 2, y, 4, 36, 2, kxu_a(col, e));
  d2_text(FONT_COND, 24, cx - w / 2 + 16, y + 3, t, kxu_a(col, e)); d2_text(FONT_SANS, 16, cx - w / 2 + 32 + d2_text_w(FONT_COND, 24, t), y + 9, d, kxu_a(UI_CREAM, e));
}
/* zegar na desce: prędkość w milach, wskazówka, nazwa auta */
void cars_hud(void) {
  if (drive < 0 || captive) return;
  Car *c = &cars[drive]; mode_hud();
  float mph = fabsf(c->speed) * 1.9f * 2.237f, cx = UI_W - 122, cy = UI_H - 112, R = 78, a0 = -2.25f, sw = 4.5f;
  float v = kxu_to(kxu_id("mph", 0), mph, mph, 14), k = fminf(1, v / 80);
  char b[32]; int show = limMph && Gr && !S.maps[W.map].interior, over = mph > limMph + 4, blink = mph > limMph + 9 && fmodf(g_time, 0.5f) < 0.25f;
  static int limL; static float limT; if (limMph != limL) { limL = limMph; limT = g_time; }
  if (cockpit) { /* z kabiny patrzy się na zegary na desce; na ekranie tylko tabliczka z ograniczeniem: przez chwilę po zmianie ulicy i gdy jedziesz za szybko */
    float e = kxu_to(kxu_id("limit", 0), show && (over || g_time - limT < 4) ? 1 : 0, 0, 7), sx = UI_W - 48, y = UI_H - 40 + (1 - e) * 14; if (e < 0.02f) return;
    d2_shadow(sx - 15, y - 34, 30, 38, 4, 8, kxu_a(0x90000000, e)); d2_rrect(sx - 15, y - 34, 30, 38, 4, kxu_a(over ? (blink ? 0xFFFF8A74 : 0xFFE8644E) : 0xFFF2EADA, e)); d2_rrect_line(sx - 13, y - 32, 26, 34, 3, 1.1f, kxu_a(0xFF1C1512, e));
    snprintf(b, sizeof b, "%d", limMph); kxu_caps_c(FONT_BOLD, 6, sx, y - 29, "limit", 0.1f, kxu_a(0xFF1C1512, e)); d2_text_c(FONT_COND, 21, sx, y - 23, b, kxu_a(0xFF1C1512, e));
    return;
  }
  d2_shadow(cx - R, cy - R, R * 2, R * 2, R, 16, 0xA0000000);
  d2_circle(cx, cy, R, 0xE8140E0B);
  d2_arc(cx, cy, R, 2.4f, 0, 7, UI_GOLD); d2_arc(cx, cy, R - 5, 0.9f, 0, 7, 0x60D8B26A);
  d2_arc(cx, cy, R - 12, 4, a0, sw, 0x503A2E22); if (k > 0.004f) d2_arc(cx, cy, R - 12, 4, a0, sw * k, k > 0.8f ? UI_RED : 0xFFE2A94C);
  for (int i = 0; i <= 16; i++) {
    float a = a0 + sw * i / 16, l = i & 1 ? 5 : 10;
    d2_line(cx + sinf(a) * (R - 16), cy - cosf(a) * (R - 16), cx + sinf(a) * (R - 16 - l), cy - cosf(a) * (R - 16 - l), i & 1 ? 1.1f : 2, 0xFFF0E7D4);
    if (i % 4 == 0) { snprintf(b, sizeof b, "%d", i * 5); d2_text(FONT_COND, 13, cx + sinf(a) * (R - 35) - d2_text_w(FONT_COND, 13, b) / 2, cy - cosf(a) * (R - 35) - 9, b, 0xFFBCAF9A); }
  }
  float an = a0 + sw * k;
  d2_line(cx - sinf(an) * 12, cy + cosf(an) * 12, cx + sinf(an) * (R - 20), cy - cosf(an) * (R - 20), 3, 0xFFD8402E);
  d2_circle(cx, cy, 7, UI_GOLD); d2_circle(cx, cy, 4, 0xFF2A1C12);
  snprintf(b, sizeof b, "%d", (int)(mph + 0.5f));
  d2_text_c(FONT_COND, 24, cx, cy + 24, b, 0xFFFFF4DA);
  kxu_caps_c(FONT_BOLD, 10, cx, cy + 52, g_sport ? "mph · sport" : "mph · eko", 0.12f, g_sport ? 0xFFE8644E : 0xFF9CC48A);
  { /* paliwo: mały zegar po lewej; stan silnika widać i czuć (dym spod maski), a nie na ekranie */
    float gx = cx - R - 34, r = 26, gy = cy + 34, val = c->fuel / 100, vv = kxu_to(kxu_id("autozegar", 0), val, val, 5), b0 = -1.25f, bs = 2.5f, an2 = b0 + bs * vv; int low = val < 0.12f;
    d2_circle(gx, gy, r, 0xE0140E0B); d2_arc(gx, gy, r, 1.6f, 0, 7, low && fmodf(g_time, 0.8f) < 0.4f ? UI_RED : UI_GOLD);
    d2_arc(gx, gy, r - 6, 3, b0, bs, 0x503A2E22); d2_arc(gx, gy, r - 6, 3, b0, bs * 0.12f, 0xFFB03A28);
    for (int i = 0; i <= 4; i++) { float a = b0 + bs * i / 4; d2_line(gx + sinf(a) * (r - 5), gy - cosf(a) * (r - 5), gx + sinf(a) * (r - 10), gy - cosf(a) * (r - 10), 1.2f, 0xFFF0E7D4); }
    d2_line(gx, gy, gx + sinf(an2) * (r - 7), gy - cosf(an2) * (r - 7), 2, 0xFFD8402E); d2_circle(gx, gy, 3, UI_GOLD);
    kxu_caps_c(FONT_BOLD, 8, gx, gy + 9, "bak", 0.12f, low ? UI_RED : UI_GREY);
  }
  if (show) { /* ograniczenie na tej ulicy: tabliczka jak przy drodze */
    float sx = cx + R - 6, sy = cy - R - 4;
    d2_shadow(sx - 17, sy - 21, 34, 42, 4, 8, 0x90000000); d2_rrect(sx - 17, sy - 21, 34, 42, 4, over ? (blink ? 0xFFFF8A74 : 0xFFE8644E) : 0xFFF2EADA); d2_rrect_line(sx - 15, sy - 19, 30, 38, 3, 1.2f, 0xFF1C1512);
    kxu_caps_c(FONT_BOLD, 7, sx, sy - 16, "limit", 0.1f, 0xFF1C1512); snprintf(b, sizeof b, "%d", limMph); d2_text_c(FONT_COND, 24, sx, sy - 9, b, 0xFF1C1512);
  }
  kxu_caps_r(FONT_BOLD, 12, cx - R - 72, UI_H - 50, c->speed < -0.3f ? "wsteczny" : VS[c->type].name, 0.14f, UI_GREY);
}
