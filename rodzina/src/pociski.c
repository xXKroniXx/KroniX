/* Pociski w grze (silnik: phys/kx_bullet, gfx/kx_ray). Nabój trafia dokładnie w to, co widać: mur, latarnię, blachę, szybę, fotel, człowieka.
 * Szyba prawie nie hamuje, drzwi auta zabierają około jednej trzeciej siły, deska niemal połowę, a mur, słup i blok silnika zatrzymują kulę
 * na dobre. Kto strzela do jadącego auta, musi trafić w człowieka schowanego za blachą: da się, ale rzadko. */
#include "auta_int.h"
#include "law_int.h"
#include "town_int.h"
#include "kx_ray.h"
#include "kx_phys.h"
#include "kx_bullet.h"
#include "kx_water.h"
#include "kx_prof.h"

enum { M_STONE, M_PLASTER, M_ROAD, M_EARTH, M_SAND, M_WOOD, M_SHEET, M_IRON, M_GLASS, M_PANE, M_SOFT, M_RUBBER, M_FLESH, M_WATER, M_ENGINE, M_COUNT };
static const KxblMat MAT[M_COUNT] = {
  [M_STONE] = {9, 0.26f, 0.35f, 0}, [M_PLASTER] = {9, 0.10f, 0.25f, 0}, [M_ROAD] = {9, 0.30f, 0.40f, 0}, [M_EARTH] = {9, 0.12f, 0.20f, 0}, [M_SAND] = {9, 0.06f, 0.15f, 0},
  [M_WOOD] = {0.25f, 0.10f, 0.30f, 0.05f}, [M_SHEET] = {0.32f, 0.24f, 0.45f, 0.045f}, [M_IRON] = {9, 0.45f, 0.45f, 0}, [M_GLASS] = {0.05f, 0.06f, 0.5f, 0.015f}, [M_PANE] = {9, 0.05f, 0.4f, 0},
  [M_SOFT] = {0.10f, 0, 0, 0.03f}, [M_RUBBER] = {0.50f, 0.05f, 0.3f, 0.05f}, [M_FLESH] = {0.88f, 0, 0, 0.10f}, [M_WATER] = {9, 0.14f, 0.35f, 0}, [M_ENGINE] = {9, 0.30f, 0.30f, 0},
};
enum { H_WORLD, H_BODY, H_CAR, H_SEAT, H_ENT, H_PED, H_HERO, H_WATER };
/* broń: prędkość [jedn./s], przebijalność, opór powietrza na jednostkę drogi, zasięg */
static const struct { float v, pen, drag, range; } BAL[WPN_COUNT] = {{0}, {133, 1.00f, 0.0040f, 90}, {205, 0.48f, 0.0190f, 45}, {147, 1.06f, 0.0040f, 90}};

typedef struct { V3 p, n; float size, seed, t; uint8_t kind, mat; int car; } Hole; /* car: numer + 1, wtedy p i n w jego układzie */
#define NHOLE 220
static Hole hole[NHOLE]; static int holeN;
typedef struct { V3 p, v; float t, life, size; float c[3]; } Dust;
#define NDUST 60
static Dust dust[NDUST]; static int dustN;
typedef struct { V3 a, b; int t; } Streak;
#define NSTREAK 32
static Streak stk[NSTREAK]; static int stkN;
static GMesh streakM;
static float duck; /* 0..1: gracz schylony za drzwiami auta */
static struct { float x, z, t; } from; /* skąd ostatnio strzelano do gracza */
static struct { int on, hit, head, car[8]; float dmg; } dry; /* pomiar celności bez skutków */
static float rn(void) { return (rand() % 2001) / 1000.0f - 1.0f; }

void pociski_reset(void) { kxbl_clear(); memset(hole, 0, sizeof hole); memset(dust, 0, sizeof dust); memset(stk, 0, sizeof stk); }
void pociski_car_gone(int car) { for (int i = 0; i < NHOLE; i++) if (hole[i].car == car + 1) hole[i].t = 0; }

static int layer_mat(int l) {
  if (l >= L_OKNO && l <= L_OKNO_LAST) return M_PANE;
  if (l >= L_SHOPWIN && l <= L_SHOPWIN_LAST) return M_PANE;
  switch (l) {
    case L_WINDOW: case L_VIEW_DAY: case L_VIEW_NIGHT: case L_STAINED: case L_PRISM: return M_PANE;
    case L_BOTTLES: return M_GLASS;
    case L_WOOD: case L_WOOD_LIGHT: case L_DOOR: case L_CRATE: case L_BARREL: case L_BARK: case L_SIDING: case L_WAINSCOT: case L_BOOKS: case L_SHINGLE: case L_GARAGE: case L_RAMA: case L_RAMA + 1: case L_RAMA_LAST: return M_WOOD;
    case L_WOODFLOOR: case L_PARQUET: return M_PLASTER + 100; /* podłoga: nie na wylot, ale z drzazgami */
    case L_METAL: case L_BRASS: case L_CHROME: case L_RIVET: case L_MULLION: return M_IRON;
    case L_CORRUGATED: case L_TIN_CEILING: case L_SIGNS: case L_SIGNS2: case L_SIGNS3: case L_CARPAINT: case L_NEON: return M_SHEET;
    case L_AWNING: case L_CLOTH: case L_TABLECLOTH: case L_VELVET: case L_LEATHER: case L_LEATHER_PALE: case L_TWEED: case L_LINEN: case L_NEWSPAPER: case L_PAINTING: return M_SOFT;
    case L_TIRE: return M_RUBBER;
    case L_GRASS: case L_WILDGRASS: case L_DIRT: return M_EARTH;
    case L_SAND: case L_GRAVEL: return M_SAND;
    case L_ASPHALT: case L_SIDEWALK: case L_COBBLE: return M_ROAD;
    case L_PLASTER: case L_WALLPAPER_RED: case L_WALLPAPER_GREEN: case L_WP_FLORAL: case L_WP_DAMASK: case L_WP_STRIPE: case L_CARPET: return M_PLASTER;
  }
  if ((l >= L_PROP0 && l <= L_PROP_LAST) || (l >= L_MEB0 && l <= L_MEB_LAST)) return M_WOOD;
  return M_STONE;
}

/* ---------------------------------------------------------------- co jest na drodze */
/* testy bez grafiki nie mają siatek: kafle i wysokości rekwizytów */
static int tiles_ray(V3 a, V3 c, KxblHit *h) {
  V3 d = v3sub(c, a); float len = v3len(d), g = 0; int n = (int)(len / 0.04f) + 1;
  for (int k = 0; k <= n; k++) {
    float t = (float)k / n; if (t >= h->t) return 0;
    V3 p = v3add(a, v3mul(d, t)); if (k % 6 == 0) g = world_ground_at(p.x, p.y, p.z);
    if (p.y < g) { h->t = t; h->n = v3(0, 1, 0); h->mat = M_ROAD; h->what = H_WORLD; return 1; }
    if (!world_solid_at(p.x, p.z)) continue;
    int c1 = tile_at((int)floorf(p.x), (int)floorf(p.z)); float hh = strchr("XktbhPdeBAm", c1) ? 0.6f : c1 == 'T' ? 0 : tile_prop_height(c1);
    if (p.y - g < hh) { h->t = t; h->n = v3mul(d, -1 / len); h->mat = hh > 5 ? M_STONE : M_WOOD; h->what = H_WORLD; if (hh < 5) h->thick = 30; return 1; }
  }
  return 0;
}
static uint8_t isCar[KXP_MAXBODY]; static int isCarT = -1;
static int loose(int id) { return !isCar[id]; }
static int cap_near(V3 a, V3 c, float x, float z, float r) { /* odcinek mija punkt w poziomie bliżej niż r */
  float dx = c.x - a.x, dz = c.z - a.z, l = dx * dx + dz * dz, t = l > 1e-9f ? CLAMP(((x - a.x) * dx + (z - a.z) * dz) / l, 0, 1) : 0, ex = a.x + dx * t - x, ez = a.z + dz * t - z; return ex * ex + ez * ez < r * r;
}
/* człowiek z animacją: kapsuły z pozy; grow: o ile pogrubić; zwraca część ciała + 1 */
int pocisk_human(const HumanAnim *an, int type, float x, float y, float z, float yaw, float grow, V3 a, V3 c, float *t, V3 *n) {
  float K = g_spaceK; if (!cap_near(a, c, x, z, 0.62f * K)) return 0;
  a = v3((a.x - x) / K, a.y - y, (a.z - z) / K); c = v3((c.x - x) / K, c.y - y, (c.z - z) / K);
  HumCap q[HUMCAPS]; int k = an ? human_caps(an, type, yaw, q) : 0, part = 0;
  if (!k) { q[0] = (HumCap){v3(0, 0.70f, 0), v3(0, 0.80f, 0), 0.10f, HC_HEAD}; q[1] = (HumCap){v3(0, 0.40f, 0), v3(0, 0.60f, 0), 0.17f, HC_BODY}; q[2] = (HumCap){v3(0, 0.10f, 0), v3(0, 0.36f, 0), 0.11f, HC_LEG}; k = 3; }
  for (int i = 0; i < k; i++) if (kxray_capsule(a, c, q[i].a, q[i].b, q[i].r + grow, t, n)) part = q[i].part + 1;
  return part;
}
static int seat_of(int i, int seat, V3 *hip, V3 *eye) { /* kto tam siedzi: 1 + postać, układ auta */
  const Car *c = &cars[i]; const CabSpec *q = &CAB[c->type]; float z = seat ? -q->z : q->z, dk = i == drive && !seat ? duck : 0;
  if (c->slump[seat] <= 0 && (seat ? !(i == drive ? kompan_seated(i) >= 0 : c->type == VT_POLICE && c->ai && !c->noPass && !(c->out & 2)) : !(i == drive || (c->ai && !(c->out & 1))))) return 0;
  *hip = v3(q->b + 0.07f, q->y + 0.03f, z); *eye = v3(q->b + EYE_X + 0.10f * dk, q->y + EYE_Y - 0.15f * dk, z * (1 - 0.35f * dk)); return 1;
}
static int srcCar = -1;
void pocisk_from_car(int car) { srcCar = car; }
static void car_ray(int i, const KxBullet *b, V3 a, V3 c, KxblHit *h) {
  Car *q = &cars[i]; KxVehicle *v = kxv(q->veh); if (!v) return;
  V3 la = car_to_local(q, a), lc = car_to_local(q, c), n; float t = h->t; int got = 0; const KxTris *T = auto_tris(q->type); float L = VS[q->type].L, Wd = VS[q->type].W;
  if (T) {
    unsigned char skip[256]; memset(skip, 0, sizeof skip); int split = auto_split(q);
    if (split) for (int p = 0; p < CP_N; p++) {
      int op = v3len(v3sub(m4_point(auto_part_tf(q, p), v3(0.3f, 0.2f, 0.1f)), v3(0.3f, 0.2f, 0.1f))) > 0.002f;
      if (q->gone >> p & 1 || op) memset(skip + p * 8, 1, 8);
      if ((p == CP_DOORL && q->gone & GB_WINL) || (p == CP_DOORR && q->gone & GB_WINR)) skip[p * 8 + CM_GLASS] = 1;
      if (op && !(q->gone >> p & 1)) { /* otwarte drzwi, maska albo klapa: trafiane tam, gdzie teraz są */
        unsigned char only[256]; memset(only, 1, sizeof only); memset(only + p * 8, 0, 8); if (skip[p * 8 + CM_GLASS] && (p == CP_DOORL ? q->gone & GB_WINL : p == CP_DOORR ? q->gone & GB_WINR : 0)) only[p * 8 + CM_GLASS] = 1;
        M4 m = auto_part_tf(q, p); V3 o = v3(m.m[12], m.m[13], m.m[14]), X = v3(m.m[0], m.m[1], m.m[2]), Y = v3(m.m[4], m.m[5], m.m[6]), Z = v3(m.m[8], m.m[9], m.m[10]), pa = v3sub(la, o), pc = v3sub(lc, o);
        pa = v3(v3dot(pa, X), v3dot(pa, Y), v3dot(pa, Z)); pc = v3(v3dot(pc, X), v3dot(pc, Y), v3dot(pc, Z)); KxRayHit r = {.t = t, .skip = only};
        if (kxtris_ray(T, pa, pc, &r)) { t = r.t; n = v3add(v3mul(X, r.n.x), v3add(v3mul(Y, r.n.y), v3mul(Z, r.n.z))); got = 1 + r.layer; }
      }
    }
    KxRayHit r = {.t = t, .skip = split ? skip : NULL}; if (kxtris_ray(T, la, lc, &r)) { t = r.t; n = r.n; got = 1 + r.layer; }
  } else { /* bez siatek: dwa pudła */
    const HingeSpec *g = &HINGE[q->type];
    if (kxray_box(la, lc, v3(-L, 0.10f, -Wd), v3(L, g->hood[1], Wd), &t, &n)) got = 1 + CP_BODY * 8 + CM_SHEET;
    if (kxray_box(la, lc, v3(-L * 0.75f, g->hood[1], -Wd * 0.85f), v3(g->hood[0], 0.92f, Wd * 0.85f), &t, &n)) got = 1 + CP_GLL * 8 + CM_GLASS;
    float bt = h->t; V3 bn; if (kxray_box(la, lc, v3(g->hood[0] + 0.15f, 0.18f, -0.15f), v3(L - 0.15f, g->hood[1] - 0.05f, 0.15f), &bt, &bn) && bt < t) { t = bt; n = bn; got = 1 + CP_ENGINE * 8 + CM_IRON; }
  }
  for (int w = 0; w < 4; w++) { /* koła */
    V3 m = v3(w < 2 ? VS[q->type].wfx : VS[q->type].wrx, VS[q->type].wr, v->mount[w].z + (w & 1 ? 0.02f : -0.02f)), nn; float r = VS[q->type].wr, tt = t; if (!kxray_box(la, lc, v3(m.x - r, 0, m.z - 0.045f), v3(m.x + r, r * 2, m.z + 0.045f), &tt, &nn)) continue;
    V3 p = v3add(la, v3mul(v3sub(lc, la), tt)); float rr = (p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y); if (rr > r * r) continue;
    t = tt; n = nn; got = 1 + CP_BODY * 8 + (rr > r * r * 0.42f ? CM_RUBBER : CM_METAL);
  }
  for (int s = 0; s < 2; s++) { /* ludzie w środku */
    V3 hip, eye, nn; if (!seat_of(i, s, &hip, &eye) || (b->skipWhat == H_SEAT && b->skipId == i * 2 + s)) continue;
    float tt = t; int head = 0; if (kxray_capsule(la, lc, hip, v3(eye.x - 0.04f, eye.y - 0.10f, eye.z), 0.085f, &tt, &nn)) head = 1;
    if (kxray_capsule(la, lc, v3(eye.x - 0.045f, eye.y - 0.01f, eye.z), v3(eye.x - 0.045f, eye.y + 0.02f, eye.z), 0.060f, &tt, &nn)) head = 2;
    if (head) { t = tt; h->t = t; h->n = nn; h->what = H_SEAT; h->id = i * 2 + s; h->part = head == 2 ? HC_HEAD : HC_BODY; h->mat = M_FLESH; h->thick = 0; got = 0; }
  }
  if (!got) goto world_n;
  static const uint8_t CMM[7] = {M_SHEET, M_SHEET, M_ENGINE, M_GLASS, M_RUBBER, M_SOFT, M_WOOD};
  h->t = t; h->n = n; h->what = H_CAR; h->id = i; h->part = got - 1; h->mat = CMM[(got - 1) & 7]; h->thick = ((got - 1) & 7) == CM_METAL ? 0.7f : q->type == VT_LIMO ? 1.35f : car_heavy(q->type) ? 1.2f : 1;
world_n:
  if ((h->what == H_CAR && h->id == i) || (h->what == H_SEAT && h->id >> 1 == i)) { V3 o = car_to_world(q, v3(0, 0, 0)), e = car_to_world(q, h->n); h->n = v3norm(v3sub(e, o)); }
}
static int trace(void *ctx, const KxBullet *b, V3 a, V3 c, KxblHit *h) {
  (void)ctx; h->t = 1.0001f; h->what = -1;
  KxRayHit r = {.t = 1}; int w = city_ray(a, c, &r);
  if (w > 0) { h->t = r.t; h->n = r.n; h->mat = w == 2 ? M_GLASS : layer_mat(r.layer); h->what = H_WORLD; h->part = r.layer; h->thick = 1; if (h->mat >= 100) { h->mat -= 100; h->part = -2; } }
  else if (w < 0) tiles_ray(a, c, h);
  if (S.maps[W.map].city) {
    float g = world_ground_at(c.x, a.y + 0.5f, c.z); /* pod ziemię nie wlatuje, nawet gdy kwartał jeszcze się buduje */
    if (w <= 0 && c.y < g - 0.01f) { float ga = world_ground_at(a.x, a.y + 0.5f, a.z), t = CLAMP((a.y - ga) / fmaxf(1e-4f, (a.y - ga) - (c.y - g)), 0, 1); if (t < h->t) { h->t = t; h->n = v3(0, 1, 0); h->mat = M_EARTH; h->what = H_WORLD; h->part = -1; } }
    float la = kxwa_level(a.x, a.z), lc = kxwa_level(c.x, c.z); if (lc > -50 && la > -50 && a.y > la && c.y < lc) { float t = (a.y - la) / fmaxf(1e-4f, (a.y - la) - (c.y - lc)); if (t < h->t) { h->t = t; h->n = v3(0, 1, 0); h->mat = M_WATER; h->what = H_WATER; } }
  }
  if (isCarT != W.time) { isCarT = W.time; memset(isCar, 0, sizeof isCar); for (int i = 0; i < ncars; i++) { KxVehicle *v = cars[i].alive ? kxv(cars[i].veh) : NULL; if (v && v->body >= 0 && v->body < KXP_MAXBODY) isCar[v->body] = 1; } }
  { float t = h->t; V3 n; int id = kxp_ray(a, c, loose, g_spaceK, &t, &n); if (id >= 0 && !(b->skipWhat == H_BODY && b->skipId == id)) { h->t = t; h->n = n; h->what = H_BODY; h->id = id; h->mat = kxp_body(id)->mass > 60 ? M_IRON : M_WOOD; h->thick = 1.4f; } }
  float ml = v3len(v3sub(c, a)) * 0.5f, mx = (a.x + c.x) * 0.5f, mz = (a.z + c.z) * 0.5f;
  for (int i = 0; i < ncars; i++) {
    Car *q = &cars[i]; if (!q->alive || (b->owner == 0 && i == drive) || (b->tag >> 24 & 0x7F) == i + 1) continue;
    float dx = q->x - mx, dz = q->z - mz, R = VS[q->type].L + 0.5f + ml; if (dx * dx + dz * dz > R * R || !cap_near(a, c, q->x, q->z, VS[q->type].L + 0.35f)) continue;
    car_ray(i, b, a, c, h);
  }
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i]; if (!e->vis || (e->dead && !ranny_zyje(&e->an)) || e->spawnT > 0 || (e->d->type != ENT_NPC && e->d->type != ENT_MOB) || (b->tag & 0xFFFF) == i + 1 || (b->skipWhat == H_ENT && b->skipId == i)) continue;
    if (e->d->type == ENT_NPC && !e->hostile && !e->ally && b->owner) continue; /* postacie z rozmów nie wchodzą NPC-om w linię strzału */
    float t = h->t; V3 n; int p = pocisk_human(&e->an, e->htype, e->x, world_ground_at(e->x, a.y, e->z), e->z, e->ang, b->owner == 0 ? 0.018f : 0, a, c, &t, &n);
    if (p) { h->t = t; h->n = n; h->what = H_ENT; h->id = i; h->part = p - 1; h->mat = M_FLESH; h->thick = p - 1 >= HC_ARM ? 0.45f : 1; }
  }
  { float t = h->t; V3 n; int part, k = streetlife_ray(a, c, b->skipWhat == H_PED ? b->skipId : -1, &t, &n, &part); if (k >= 0) { h->t = t; h->n = n; h->what = H_PED; h->id = k; h->part = part; h->mat = M_FLESH; h->thick = part >= HC_ARM ? 0.45f : 1; } }
  if (b->owner != 0 && drive < 0 && b->skipWhat != H_HERO && !W.ride) { /* bohater: gdy kuca, chowa się cały */
    float t = h->t, k = 1 - 0.42f * W.crouch, y = W.gy + W.jumpY; V3 n; int p = 0; float K = g_spaceK; V3 la = v3((a.x - W.px) / K, a.y - y, (a.z - W.pz) / K), lc = v3((c.x - W.px) / K, c.y - y, (c.z - W.pz) / K);
    if (cap_near(a, c, W.px, W.pz, 0.4f * K)) { if (kxray_capsule(la, lc, v3(0, 0.08f, 0), v3(0, 0.38f * k, 0), 0.075f, &t, &n)) p = 1 + HC_LEG; if (kxray_capsule(la, lc, v3(0, 0.42f * k, 0), v3(0, 0.66f * k, 0), 0.105f, &t, &n)) p = 1 + HC_BODY; if (kxray_capsule(la, lc, v3(0, 0.77f * k, 0), v3(0, 0.82f * k, 0), 0.062f, &t, &n)) p = 1 + HC_HEAD; }
    if (p) { h->t = t; h->n = n; h->what = H_HERO; h->id = 0; h->part = p - 1; h->mat = M_FLESH; h->thick = 1; }
  }
  return h->what >= 0;
}

/* ---------------------------------------------------------------- skutki */
static void puff(V3 p, V3 n, float size, float r, float g, float b, float life) {
  float dry_ = 1 - 0.75f * g_rainK; /* mokry mur prawie nie pyli */
  for (int k = 0; k < (dry_ > 0.5f ? 2 : 1); k++) { /* szybka smużka prosto od ściany i wolniejszy obłoczek */
    Dust *d = &dust[dustN]; dustN = (dustN + 1) % NDUST; float s = (k ? 0.45f : 1.5f) * (0.8f + 0.3f * rn()), w = k ? 0.10f : 0.22f;
    *d = (Dust){v3add(p, v3mul(n, 0.015f)), v3(n.x * s + rn() * w, n.y * s + 0.06f + rn() * w * 0.5f, n.z * s + rn() * w), 0.001f, life * (k ? 1.2f : 0.7f), size * (k ? 1 : 0.7f) * (0.45f + 0.55f * dry_), {r, g, b}};
  }
}
static void mark(V3 p, V3 n, int mat, int kind, float size, int car) { if (g_render) { hole[holeN] = (Hole){p, n, size * (0.85f + 0.3f * (rn() * 0.5f + 0.5f)), rn() * 0.5f + 0.5f, 90, (uint8_t)kind, (uint8_t)mat, car}; holeN = (holeN + 1) % NHOLE; } }
static float dist_p(V3 p) { return sqrtf((p.x - W.px) * (p.x - W.px) + (p.z - W.pz) * (p.z - W.pz)) + 0.1f; }
static float part_k(int part) { return part == HC_HEAD ? 2.2f : part == HC_ARM ? 0.55f : part == HC_LEG ? 0.65f : 1; }
static void on_hit(void *ctx, KxBullet *b, V3 at, const KxblHit *h, int res, float used) {
  (void)ctx; V3 dir = v3norm(res == KXBL_RICO ? v3sub(at, b->prev) : b->v); if (res == KXBL_STOP) dir = v3norm(v3sub(at, b->prev)); float d = dist_p(at), sz = b->kind == WPN_SHOTGUN ? 0.020f : 0.027f; int near_ = d < 45;
  if (g_render) { stk[stkN] = (Streak){b->nhit > 1 ? b->prev : v3add(b->prev, v3mul(b->vis, expf(-b->flown * 0.25f))), at, 2}; stkN = (stkN + 1) % NSTREAK; }
  float dealt = b->dmg * fminf(1, (res == KXBL_STOP ? used : used + 0.15f));
  if (dry.on) { if (h->what == H_HERO || (h->what == H_SEAT && h->id == drive * 2)) { dry.hit++; dry.dmg += h->what == H_HERO ? b->dmg * (b->e + used) * part_k(h->part) : dealt * (h->part == HC_HEAD ? 1.6f : 1); dry.head += h->part == HC_HEAD; } else if (h->what == H_CAR) dry.car[h->part & 7]++; return; }
  switch (h->what) {
    case H_HERO: from.x = at.x - dir.x * 6; from.z = at.z - dir.z * 6; from.t = 2; if (!g_autoplay || g_testdrv) world_hurt_player((int)(b->dmg * (b->e > 0 ? b->e + used : used) * part_k(h->part) + 0.5f)); else world_hurt_player((int)(b->dmg * part_k(h->part))); return;
    case H_ENT: combat_bullet(&W.ents[h->id], b->kind, dealt * part_k(h->part), b->owner, at, dir, h->part); return;
    case H_PED: streetlife_bullet(h->id, at, dir, dealt * part_k(h->part), b->owner == 0, h->part); return;
    case H_SEAT: {
      int i = h->id >> 1, s = h->id & 1; combat_blood(at, dir);
      if (i == drive && !s) { world_hurt_player((int)(dealt * (h->part == HC_HEAD ? 1.6f : 1) + 0.5f)); gfx_shake(4); }
      else if (i != drive) cars_occupant_hit(i, s, dealt * part_k(h->part), b->owner == 0);
      return;
    }
    case H_CAR: {
      Car *c = &cars[h->id]; V3 p = car_to_local(c, at), o = car_to_local(c, v3add(at, dir)), n = car_to_local(c, v3add(at, h->n)); o = v3sub(o, p); n = v3norm(v3sub(n, p)); int part = h->part >> 3, cm = h->part & 7;
      int broke = auto_shot(h->id, p, o, part, cm, used, b->dmg); if (b->owner == 0 && h->id != drive) cars_shot_at(h->id);
      if (h->id == drive && cm != CM_SOFT) { gfx_shake(2); if (from.t <= 0) from.t = 2; }
      if (part < CP_BUMPF || part > CP_BUMPR) if (!broke && cm != CM_SOFT && cm != CM_RUBBER && !(auto_split(c) && (part == CP_DOORL || part == CP_DOORR || part == CP_LID || part == CP_HOODL || part == CP_HOODR))) mark(p, n, h->mat, cm == CM_GLASS ? RD_GLASS : RD_METAL, cm == CM_GLASS ? 0.085f : sz * 0.95f, h->id + 1);
      if (near_) { if (cm == CM_GLASS) { combat_burst(at, dir, broke ? 14 : 5, 1); if (!broke) sfx_play_at(SFX_CHIP, d); } else if (cm != CM_SOFT && cm != CM_RUBBER) { combat_burst(at, v3mul(h->n, 1.2f), res == KXBL_RICO ? 9 : 5, 0); sfx_play_at(res == KXBL_RICO ? SFX_RICO : SFX_PLINK, d); } }
      return;
    }
    case H_BODY: {
      KxBody *q = kxp_body(h->id); if (q) { kxp_wake(h->id); kxp_impulse(h->id, at, v3mul(dir, fminf(q->mass * 1.1f, 9) * used)); }
      if (near_) { if (h->mat == M_IRON) { combat_burst(at, h->n, 6, 0); sfx_play_at(SFX_PLINK, d); } else { puff(at, h->n, 0.10f, 0.42f, 0.32f, 0.20f, 0.5f); combat_burst(at, h->n, 4, 2); sfx_play_at(SFX_CHIP, d); } }
      return;
    }
    case H_WATER: splash_at(at.x, at.y, at.z, 0, 0, 0.35f); kxwa_ring(at.x, at.z, 0.5f); return;
  }
  if (!near_) return;
  int m = h->mat; static const uint8_t KIND[M_COUNT] = {[M_STONE] = RD_STONE, [M_PLASTER] = RD_STONE, [M_ROAD] = RD_STONE, [M_EARTH] = RD_SOFT, [M_SAND] = RD_SOFT, [M_WOOD] = RD_WOOD, [M_SHEET] = RD_METAL, [M_IRON] = RD_METAL, [M_GLASS] = RD_GLASS, [M_PANE] = RD_GLASS, [M_SOFT] = RD_SOFT, [M_RUBBER] = RD_SOFT};
  static const float SZ[M_COUNT] = {[M_STONE] = 1.9f, [M_PLASTER] = 1.7f, [M_ROAD] = 1.6f, [M_EARTH] = 1.8f, [M_SAND] = 2.2f, [M_WOOD] = 1.5f, [M_SHEET] = 0.95f, [M_IRON] = 0.9f, [M_GLASS] = 3, [M_PANE] = 5.2f, [M_SOFT] = 0.7f, [M_RUBBER] = 0.7f};
  mark(at, h->n, m, h->part == -2 ? RD_WOOD : KIND[m], sz * SZ[m] * (res == KXBL_RICO ? 0.8f : 1), 0);
  int brick = h->part == L_BRICK || h->part == L_BRICK_DARK; combat_chips(m == M_WOOD || h->part == -2 ? 0xFF9A7446 : m == M_EARTH ? 0xFF3A2C1C : m == M_SAND ? 0xFF8C7C60 : m == M_PLASTER ? 0xFFC8C0B0 : brick ? 0xFF7A4434 : m == M_ROAD ? 0xFF56524C : 0xFF9A9080);
  switch (m) {
    case M_STONE: case M_ROAD: { float g = m == M_ROAD ? 0.34f : 0.46f; puff(at, h->n, 0.15f, brick ? 0.50f : g + 0.02f, brick ? 0.36f : g, brick ? 0.30f : g - 0.03f, 0.8f); combat_burst(at, h->n, 5, 2); if (res == KXBL_RICO) combat_burst(at, h->n, 4, 0); break; }
    case M_PLASTER: puff(at, h->n, 0.15f, 0.62f, 0.58f, 0.52f, 0.8f); combat_burst(at, h->n, 4, 2); break;
    case M_EARTH: puff(at, h->n, 0.12f, 0.20f, 0.15f, 0.10f, 0.6f); combat_burst(at, h->n, 6, 2); break;
    case M_SAND: puff(at, h->n, 0.18f, 0.50f, 0.44f, 0.34f, 0.8f); combat_burst(at, h->n, 7, 2); break;
    case M_WOOD: puff(at, h->n, 0.08f, 0.45f, 0.36f, 0.26f, 0.45f); combat_burst(at, h->n, 6, 2); break;
    case M_SHEET: case M_IRON: combat_burst(at, h->n, res == KXBL_RICO ? 9 : 5, 0); break;
    case M_GLASS: case M_PANE: combat_burst(at, h->n, 7, 1); break;
  }
  sfx_play_at(res == KXBL_RICO ? SFX_RICO : m == M_SHEET || m == M_IRON ? SFX_PLINK : m == M_PANE ? SFX_GLASS : SFX_CHIP, d);
}
static void on_start(void *ctx, KxBullet *b) { /* opóźniony strzał z serii: huk */
  (void)ctx; if (b->owner == 0 || !(b->tag >> 16 & 1)) return;
  sfx_play_at(b->kind == WPN_TOMMY ? SFX_TOMMY : b->kind == WPN_SHOTGUN ? SFX_SHOTGUN : SFX_PISTOL, dist_p(b->p)); int k = (b->tag & 0xFFFF) - 1; if (k >= 0 && k < W.n) W.ents[k].shootT = 6; b->tag &= ~(1 << 16);
}
static const KxblWorld WLD = {NULL, trace, on_hit, MAT, 5.16f, on_start};

/* ---------------------------------------------------------------- strzały */
static V3 aim_dir(float yaw, float pitch) { return v3(sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)); }
static V3 in_room(V3 d) { return v3(d.x * g_spaceK, d.y, d.z * g_spaceK); } /* wnętrza są szersze w poziomie */
void pocisk_player(int w, float yaw, float pitch, float dmg) {
  V3 eye = v3(W.px, W.gy + W.jumpY + 0.78f - 0.33f * W.crouch, W.pz), vis = v3(0, 0, 0);
  if (g_render) { M4 m = r_cam_to_world(); vis = v3sub(m4_point(m, v3(0.10f - 0.09f * combat_aim(), -0.055f + 0.03f * combat_aim(), -0.62f)), v3(m.m[12], m.m[13], m.m[14])); }
  kxbl_fire(&(KxblShot){.p = eye, .v = v3mul(in_room(aim_dir(yaw, pitch)), BAL[w].v), .vis = vis, .pen = BAL[w].pen, .drag = BAL[w].drag / g_spaceK, .dmg = dmg, .range = BAL[w].range * g_spaceK, .kind = w, .owner = 0});
}
/* strzał NPC-a: chance 0..1 = jak często celuje dobrze; pudło idzie obok celu, a i dobry strzał może trafić w osłonę albo nie zdążyć za biegnącym */
void pocisk_npc(V3 muz, V3 to, float r, V3 tv, float chance, int w, float dmg, int owner, int ent, int delay) {
  float K = g_spaceK; V3 d = v3sub(to, muz); float len = sqrtf(d.x * d.x + d.z * d.z) + 1e-3f, sx = -d.z / len, sz = d.x / len, u, v; if (len < 0.05f) return;
  if ((rand() % 1000) / 1000.0f < chance) { float a = rn() * PI_F, q = sqrtf(rn() * 0.5f + 0.5f) * 0.72f * r; u = cosf(a) * q * K; v = sinf(a) * q * 1.5f; }
  else { float s = rand() & 1 ? 1 : -1; u = s * r * (1.6f + (rn() * 0.5f + 0.5f) * (1.8f + len * 0.12f)) * K; v = rn() * r * 2.2f + r * 0.5f; }
  to = v3(to.x + sx * u, to.y + v, to.z + sz * u); int n = w == WPN_SHOTGUN ? 6 : 1; if (w == WPN_SHOTGUN) dmg *= 0.34f;
  V3 a = v3((to.x - muz.x) / K, to.y - muz.y, (to.z - muz.z) / K), dir = kxbl_lead(v3(0, 0, 0), a, v3mul(tv, 0.65f), BAL[w].v, 5.16f);
  for (int k = 0; k < n; k++) { V3 q = n > 1 ? v3norm(v3(dir.x + rn() * 0.035f, dir.y + rn() * 0.022f, dir.z + rn() * 0.035f)) : dir;
    kxbl_fire(&(KxblShot){.p = muz, .v = v3mul(in_room(q), BAL[w].v), .pen = BAL[w].pen, .drag = BAL[w].drag / K, .dmg = dmg, .range = BAL[w].range * K, .delay = delay, .kind = w, .owner = owner, .tag = ent + 1 + (delay && !k ? 1 << 16 : 0) + ((srcCar + 1) << 24)}); }
}
/* gdzie jest gracz dla strzelca: tułów, a w aucie człowiek za kierownicą (r = promień celu, ck = o ile trudniej) */
V3 pocisk_hero(float *r, V3 *vel, float *ck) {
  *ck = 1; *r = 0.10f; *vel = v3(W.vx, 0, W.vz);
  if (drive < 0) return v3(W.px, W.gy + W.jumpY + 0.52f * (1 - 0.42f * W.crouch), W.pz);
  Car *c = &cars[drive]; KxVehicle *v = kxv(c->veh); V3 hip, eye; if (v) *vel = kxp_body(v->body)->v; *r = 0.085f; *ck = 0.46f / (1 + v3len(*vel) * 0.13f) * (1 - 0.35f * duck);
  if (!seat_of(drive, 0, &hip, &eye)) return v3(c->x, c->y + 0.5f, c->z);
  return car_to_world(c, v3((hip.x + eye.x) * 0.5f, hip.y * 0.35f + eye.y * 0.65f, eye.z));
}
/* strzał w auto: 0 karoseria, 1 opona, 2 kierowca */
void pocisk_at_car(V3 muz, int car, int what, float chance, int w, float dmg, int owner, int ent) {
  if (car < 0 || car >= ncars || !cars[car].alive) return;
  Car *c = &cars[car]; KxVehicle *v = kxv(c->veh); V3 to, tv = v ? kxp_body(v->body)->v : v3(0, 0, 0), l = car_to_local(c, muz); float r = 0.14f;
  if (what == 1) { int k = (l.x > 0 ? 0 : 1); to = car_to_world(c, v3(k ? VS[c->type].wrx : VS[c->type].wfx, VS[c->type].wr, l.z > 0 ? VS[c->type].W * 0.85f : -VS[c->type].W * 0.85f)); r = 0.10f; }
  else if (what == 2 && car == drive) { float ck; to = pocisk_hero(&r, &tv, &ck); chance *= ck; }
  else to = car_to_world(c, v3(rn() * VS[c->type].L * 0.7f, 0.34f + rn() * 0.12f, 0)), r = 0.20f;
  pocisk_npc(muz, to, r, tv, chance, w, dmg, owner, ent, 0);
}
void pocisk_kompan(int car, int what) {
  if (drive < 0 || car < 0 || car >= ncars) return;
  Car *k = &cars[drive]; V3 l = car_to_local(k, v3(cars[car].x, cars[car].y, cars[car].z)), m = car_to_world(k, v3(CAB[k->type].b + 0.34f, CAB[k->type].y + EYE_Y, (l.z > 0 ? 1 : -1) * (VS[k->type].W + 0.10f)));
  srcCar = drive; pocisk_at_car(m, car, what, 0.80f, WPN_PISTOL, 16, 2, -1); srcCar = -1;
}
/* czy na linii strzału stoi swój: 1 = lepiej nie strzelać */
int pocisk_friend(const Ent *me, V3 muz, V3 to) {
  for (int i = 0; i < W.n; i++) { const Ent *e = &W.ents[i]; if (e == me || !e->vis || e->dead || e->spawnT > 0 || e->ally != me->ally || e->hostile != me->hostile) continue; if (cap_near(muz, to, e->x, e->z, 0.17f * g_spaceK)) return 1; }
  return 0;
}
float cars_duck(void) { return drive >= 0 ? duck : 0; }
int pocisk_threat(float *x, float *z) { if (from.t <= 0) return 0; *x = from.x; *z = from.z; return 1; }

/* debug kule: "strzel n yaw pitch" = strzały gracza, "pomiar bron szansa" = celność NPC-ów w gracza */
void pociski_debug(int n, char **t) {
  if (n > 1 && !strcmp(t[1], "strzel")) { int k = n > 2 ? atoi(t[2]) : 1; float sp = n > 5 ? (float)atof(t[5]) : 0.02f; for (int i = 0; i < k; i++) pocisk_player(H.weapon == WPN_FISTS ? WPN_PISTOL : H.weapon, W.yaw + (n > 3 ? (float)atof(t[3]) : 0) + rn() * sp, W.pitch + (n > 4 ? (float)atof(t[4]) : 0) + rn() * sp, 16); return; }
  if (n > 2 && !strcmp(t[1], "ranny")) { /* kule ranny FOTEL [siła]: najbliższe auto w ruchu; "kule przy" staje obok niego */
    static int last = -1; int b = -1; float bd = 1e9f; for (int i = 0; i < ncars; i++) { Car *c = &cars[i]; float d = (c->x - W.px) * (c->x - W.px) + (c->z - W.pz) * (c->z - W.pz); if (c->alive && c->ai && i != drive && d < bd) { bd = d; b = i; } }
    if (!strcmp(t[2], "przy")) b = last; else if (b >= 0) { cars_occupant_hit(b, atoi(t[2]), n > 3 ? (float)atof(t[3]) : 100, 0); last = b; }
    if (b >= 0) { Car *c = &cars[b]; float a = c->ang + PI_F / 2 + (n > 3 && !strcmp(t[2], "przy") ? (float)atof(t[3]) : 0); W.px = W.ppx = c->x + sinf(a + PI_F / 2) * 1.05f; W.pz = W.ppz = c->z + cosf(a + PI_F / 2) * 1.05f; W.yaw = a - PI_F / 2; W.pitch = -0.1f; printf("ranny: auto %d typ %d v %.1f ai %d osuwa %.2f\n", b, c->type, c->speed, c->ai, c->slump[0]); }
    return;
  }
  if (n > 3 && !strcmp(t[1], "pomiar")) {
    int w = atoi(t[2]); float ch = (float)atof(t[3]), D[4] = {4, 8, 14, 22};
    for (int di = 0; di < 4; di++) for (int a = 0; a < 4; a++) {
      memset(&dry, 0, sizeof dry); dry.on = 1; int N = 400; float r, ck; V3 tv, to = pocisk_hero(&r, &tv, &ck); float base = drive >= 0 ? cars[drive].ang : 0, an = base + a * PI_F / 4; V3 m = v3(to.x + cosf(an) * D[di], world_ground_at(to.x, W.gy, to.z) + 0.66f, to.z - sinf(an) * D[di]);
      for (int i = 0; i < N; i++) { kxbl_clear(); pocisk_npc(m, to, r, tv, ch * ck, w, 10, 1, -1, 0); for (int k = 0; k < 40 && kxbl_count(); k++) kxbl_step(&WLD, 1.0f / 60); }
      if (dry.hit + dry.car[0] + dry.car[1] + dry.car[2] + dry.car[3] + dry.car[5]) printf("kule %d d%2.0f k%3d%s: %.1f%% głowa %.1f%% siła %.2f | bl %d cz %d sil %d szy %d gum %d fot %d\n", w, D[di], a * 45, drive >= 0 ? " auto" : "", 100.0f * dry.hit / N, 100.0f * dry.head / N, dry.hit ? dry.dmg / dry.hit / 10 : 0, dry.car[0], dry.car[1], dry.car[2], dry.car[3], dry.car[4], dry.car[5]);
    }
    dry.on = 0;
  }
}
void pociski_update(void) {
  const float dt = 1.0f / 60; if (from.t > 0) from.t -= dt;
  int want = drive >= 0 && !g_autoplay && in.held[BTN_AIM] && !cars_is_captive() && !script_blocking(); duck += ((want ? 1.0f : 0.0f) - duck) * 0.16f; if (duck < 0.003f) duck = 0;

  static int told; if (drive >= 0 && from.t > 1.9f && !told && !g_autoplay) { told = 1; ui_toast("Strzelają! Przytrzymaj prawy przycisk myszy, żeby się schylić"); }
  for (int i = 0; i < NSTREAK; i++) if (stk[i].t > 0) stk[i].t--;
  for (int i = 0; i < NDUST; i++) if (dust[i].t > 0) { Dust *d = &dust[i]; d->t += dt; if (d->t > d->life) { d->t = 0; continue; } d->p = v3add(d->p, v3mul(d->v, dt)); d->v = v3mul(d->v, 0.90f); }
  if (kxbl_count()) {
    if (!g_autoplay && g_render) { /* świst kuli tuż obok głowy */
      V3 ear = g_camPos; for (int i = 0; i < KXBL_MAX; i++) { KxBullet *b = kxbl_at(i); if (!b || b->owner == 0 || b->tag >> 20 & 1) continue; V3 s = v3mul(b->v, dt), m = v3sub(ear, b->p); float l2 = v3dot(s, s), t = v3dot(m, s) / fmaxf(l2, 1e-6f); if (t < 0 || t > 1) continue; V3 q = v3sub(m, v3mul(s, t)); if (v3dot(q, q) < 1.1f) { b->tag |= 1 << 20; sfx_play_at(SFX_WHIZ, 1 + 2 * v3len(q)); if (from.t <= 0) from.t = 2; from.x = b->p.x; from.z = b->p.z; } }
    }
    kxbl_step(&WLD, dt);
  }
}

/* ---------------------------------------------------------------- rysowanie */
static void streak_mesh(void) { if (streakM.vao) return; MB b; mb_init(&b); mb_paint(0xFFFFE0A0, L_WHITE); P_.emis = 0.85f; P_.flags = VF_UNLIT; mb_box(&b, v3(-1, -1, 0), v3(1, 1, 1)); streakM = gm_upload(&b); mb_free(&b); }
void pocisk_streak(V3 a, V3 b, float w) {
  streak_mesh();
  V3 d = v3sub(b, a); float l = v3len(d); if (l < 0.004f) return; V3 z = v3mul(d, 1 / l), x = v3norm(v3cross(fabsf(z.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0), z)), y = v3cross(z, x);
  M4 m = m4_identity(); m.m[0] = x.x * w; m.m[1] = x.y * w; m.m[2] = x.z * w; m.m[4] = y.x * w; m.m[5] = y.y * w; m.m[6] = y.z * w; m.m[8] = d.x; m.m[9] = d.y; m.m[10] = d.z; m.m[12] = a.x; m.m[13] = a.y; m.m[14] = a.z; r_draw(&streakM, &m, 0);
}
static void streak_tail(V3 a, V3 b, float maxL) { V3 d = v3sub(b, a); float l = v3len(d); if (l > maxL) a = v3sub(b, v3mul(d, maxL / l)); V3 m = v3sub(g_camPos, b); if (v3dot(m, m) < 0.25f) return; pocisk_streak(a, b, 0.0028f + 0.0005f * v3len(m)); }
void pociski_draw(void) {
  if (r_shadow_active()) return;
  for (int i = 0; i < KXBL_MAX; i++) { KxBullet *b = kxbl_at(i); if (!b) continue; V3 o = v3mul(b->vis, expf(-b->flown * 0.25f)), h = v3add(b->prev, v3mul(v3sub(b->p, b->prev), CLAMP(g_alpha, 0.05f, 1))); streak_tail(v3add(b->prev, v3mul(b->vis, expf(-fmaxf(0, b->flown - 2) * 0.25f))), v3add(h, o), 1.5f); }
  for (int i = 0; i < NSTREAK; i++) if (stk[i].t > 0) streak_tail(stk[i].a, stk[i].b, 1.5f);
  float lum = S.maps[W.map].interior ? 0.55f : 1 - 0.84f * g_nightK;
  for (int i = 0; i < NDUST; i++) if (dust[i].t > 0) { const Dust *d = &dust[i]; float k = d->t / d->life; r_puff_seed(d->p.x, d->p.y, d->p.z, d->size * (0.40f + 1.00f * powf(k, 0.5f)), d->c[0] * lum, d->c[1] * lum, d->c[2] * lum, 0.34f * (1 - k) * (1 - k) * fminf(1, d->t * 14), i * 0.381f); }
  static const float COL[M_COUNT][3] = {[M_STONE] = {0.40f, 0.35f, 0.29f}, [M_PLASTER] = {0.66f, 0.62f, 0.56f}, [M_ROAD] = {0.15f, 0.145f, 0.14f}, [M_EARTH] = {0.10f, 0.07f, 0.045f}, [M_SAND] = {0.30f, 0.26f, 0.20f}, [M_WOOD] = {0.52f, 0.38f, 0.22f}, [M_SHEET] = {0.52f, 0.52f, 0.54f}, [M_IRON] = {0.50f, 0.50f, 0.52f},
    [M_GLASS] = {0.78f, 0.84f, 0.86f}, [M_PANE] = {0.78f, 0.84f, 0.86f}, [M_SOFT] = {0.03f, 0.025f, 0.02f}, [M_RUBBER] = {0.02f, 0.02f, 0.02f}};
  int cc = -1; M4 body = m4_identity(), pre; int sp = 0;
  for (int i = 0; i < NHOLE; i++) {
    const Hole *q = &hole[i]; if (q->t <= 0) continue; V3 p = q->p, n = q->n;
    if (q->car) { Car *c = &cars[q->car - 1]; if (!c->alive || (q->kind == RD_GLASS && c->burnt)) continue; if (cc != q->car) { cc = q->car; sp = car_mats(c, &body, &pre); if (sp) body = m4_mul(pre, body); } p = m4_point(body, p); n = v3norm(m4_dir(body, n)); }
    V3 d = v3sub(p, g_camPos); float l = v3dot(d, d); if (l > 40 * 40 || v3dot(d, n) > 0) continue;
    float rgb[3] = {COL[q->mat][0] * lum, COL[q->mat][1] * lum, COL[q->mat][2] * lum}; r_decal(p, n, q->size, rgb, l > 26 * 26 ? (40 - sqrtf(l)) / 14 : 1, q->kind, q->seed);
  }
}
