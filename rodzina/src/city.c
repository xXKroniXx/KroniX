/* Budowanie świata 3D z mapy ASCII: ulice z krawężnikami, kamienice z oknami we wnękach,
 * gzymsy, schody przeciwpożarowe, witryny, markizy, szyldy i neony, wnętrza z boazerią,
 * sufity z blachy tłoczonej, meble i oświetlenie. Cała mapa = jedna siatka statyczna. */
#include "engine.h"
#include "assets.h"
#include "kx_coll.h"
#include "kx_phys.h"

/* ---------------------------------------------------------------- kafelki */
enum { K_FLOOR, K_BLOCK, K_PROP, K_WATER, K_BB, K_CAR };
typedef struct { char c; int kind; int floorL; int wallL; float h; } TDef;
static const TDef TD[] = {
  {'.', K_FLOOR, L_ASPHALT}, {'-', K_FLOOR, L_ASPHALT}, {'|', K_FLOOR, L_ASPHALT}, {',', K_FLOOR, L_SIDEWALK},
  {':', K_FLOOR, L_COBBLE}, {'"', K_FLOOR, L_GRASS}, {'_', K_FLOOR, L_WOODFLOOR}, {'q', K_FLOOR, L_CHECKER},
  {'r', K_FLOOR, L_CARPET}, {'o', K_FLOOR, L_CONCRETE}, {'=', K_FLOOR, L_WOODFLOOR}, {'y', K_FLOOR, L_CLOTH}, {'s', K_FLOOR, L_STONE},
  {'R', K_BLOCK, L_SIDEWALK, L_BRICK}, {'W', K_BLOCK, L_SIDEWALK, L_BRICK}, {'w', K_BLOCK, L_SIDEWALK, L_BRICK},
  {'G', K_BLOCK, L_SIDEWALK, L_BRICK}, {'a', K_BLOCK, L_SIDEWALK, L_BRICK}, {'D', K_BLOCK, L_SIDEWALK, L_BRICK},
  {'#', K_BLOCK, L_CONCRETE, L_STONE}, {'g', K_BLOCK, L_CONCRETE, L_STONE}, {'i', K_BLOCK, L_WOODFLOOR, L_WALLPAPER_GREEN},
  {'j', K_BLOCK, L_WOODFLOOR, L_WALLPAPER_RED}, {'M', K_BLOCK, L_CONCRETE, L_CORRUGATED}, {'Q', K_BLOCK, L_CONCRETE, L_PLASTER},
  {'x', K_BLOCK, L_CONCRETE, L_ROOF}, {'H', K_BLOCK, L_SIDEWALK, L_STONE}, {'z', K_BLOCK, L_WOODFLOOR, L_VELVET}, {'n', K_BLOCK, L_SIDEWALK, L_BRICK},
  {'X', K_PROP, L_CONCRETE, 0, 0.55f}, {'k', K_PROP, L_CONCRETE, 0, 0.55f}, {'t', K_PROP, L_WOODFLOOR, 0, 0.42f},
  {'h', K_PROP, L_WOODFLOOR, 0, 0.28f}, {'b', K_PROP, L_WOODFLOOR, 0, 0.6f}, {'S', K_PROP, L_WOODFLOOR, 0, 1.4f},
  {'P', K_PROP, L_WOODFLOOR, 0, 0.6f}, {'V', K_PROP, L_CONCRETE, 0, 1.3f}, {'d', K_PROP, L_WOODFLOOR, 0, 0.45f},
  {'e', K_PROP, L_WOODFLOOR, 0, 0.35f}, {'B', K_PROP, L_WOODFLOOR, 0, 0.3f}, {'u', K_PROP, L_WOODFLOOR, 0, 1.4f},
  {'f', K_PROP, L_WOODFLOOR, 0, 1.0f}, {'A', K_PROP, L_STONE, 0, 0.55f}, {'Y', K_PROP, L_CLOTH, 0, 0.8f},
  {'F', K_PROP, L_SIDEWALK, 0, 0.6f}, {'I', K_PROP, L_CONCRETE, 0, 1.6f}, {'m', K_PROP, L_CONCRETE, 0, 0.9f},
  {'~', K_WATER, L_WATER}, {'T', K_BB, L_GRASS}, {'p', K_BB, L_WOODFLOOR}, {'L', K_BB, L_SIDEWALK},
  {'c', K_FLOOR, L_ASPHALT}, {'C', K_CAR, L_ASPHALT}, {'J', K_BB, L_SIDEWALK},
  {'K', K_PROP, L_WOODFLOOR, 0, 0.56f}, /* lada sklepowa z gablotą */
};
#define NTD ((int)(sizeof(TD) / sizeof(TD[0])))
static const TDef *tdef[128];
static void tdef_init(void) {
  static int done;
  if (done) return;
  done = 1;
  for (int i = 0; i < NTD; i++) tdef[(int)TD[i].c] = &TD[i];
}
int tile_valid(int c) { tdef_init(); return c > 0 && c < 128 && tdef[c] != NULL; }
int tile_solid(int c) { tdef_init(); if (c <= 0 || c >= 128 || !tdef[c]) return 1; return tdef[c]->kind != K_FLOOR; }
/* dla ruchu postaci: latarnie, drzewa, filary, rośliny i ławki mają dokładne kształty w siatce kolizji */
int tile_move_solid(int c) {
  tdef_init();
  if (c <= 0 || c >= 128 || !tdef[c]) return 1;
  int k = tdef[c]->kind;
  return k != K_FLOOR && k != K_BB && c != 'e' && c != 'X' && c != 'k'; /* skrzynie i beczki są ruchome (fizyka) */
}
static const TDef *td_c(int c) { tdef_init(); return (c > 0 && c < 128 && tdef[c]) ? tdef[c] : tdef['x']; }
int tile_blocks_sight(int c) {
  const TDef *t = td_c(c);
  if (t->kind == K_BLOCK) return 1;
  if (t->kind == K_PROP && t->h > 1.0f && c != 'F' && c != 'I') return 1;
  return 0;
}
float tile_prop_height(int c) {
  const TDef *t = td_c(c);
  if (t->kind == K_BLOCK) return 9;
  if (t->kind == K_PROP) return t->h;
  if (t->kind == K_CAR) return 0.8f;
  if (c == 'T') return 2.4f;
  if (c == 'L') return 0.0f;
  return 0;
}

/* ---------------------------------------------------------------- stan mapy */
static MapDef *Mp;
static int Mw, Mh;
static int tile(int x, int z) { return (x < 0 || z < 0 || x >= Mw || z >= Mh) ? 'x' : Mp->tiles[z][x]; }
static const TDef *td(int x, int z) { return td_c(tile(x, z)); }
static int isfloor(int x, int z) { return td(x, z)->kind == K_FLOOR; }
static int isblock(int x, int z) { return td(x, z)->kind == K_BLOCK; }
static int open_t(int x, int z) { int k = td(x, z)->kind; return k != K_BLOCK && !(x < 0 || z < 0 || x >= Mw || z >= Mh); }
static uint32_t H32(int a, int b, int c) {
  uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
  return h;
}

typedef struct { float x, y, z, r, g, b, rad; int kind; float phase; } CLight;
#define MAXCL 1400
static CLight clights[MAXCL];
static int nclights;
static GMesh cityMesh;
static MB mb, mbFar;
#define CHS 16
#define MAXCH 96
typedef struct { GMesh m; float x0, z0, x1, z1, y0, y1; } Chunk;
static Chunk chunks[MAXCH];
static int nchunks;
static void split_chunks(void);
/* duże miasto budujemy raz: po wyjściu z wnętrza wraca gotowa geometria */
#define MAXVENT 64
static float vents[MAXVENT][2];
static int nvents;
#define MAXSHOP 600
typedef struct { float x, z, nx, nz; int sign; } ShopSpot;
/* rekwizyty ruchome: nie trafiają do statycznej siatki, fizyka (kx_phys) przesuwa je i przewraca */
#define MAXDYN 700
typedef struct { int md; float x, y, z, yaw, scale, mass; V3 he; int body; } DynProp;
#define MAXSEAT 900
typedef struct { float x, z, yaw, h; } Seat;
static DynProp dyn[MAXDYN];
static int ndyn;
typedef struct { MapDef *m; GMesh far; Chunk ch[MAXCH]; int nch; CLight l[MAXCL]; int nl; float v[MAXVENT][2]; int nv; int rail; float rail3[3]; KxColl *coll; ShopSpot sh[MAXSHOP]; int nsh; Seat se[MAXSEAT]; int nse; DynProp dy[MAXDYN]; int ndy; } CitySlot;
static CitySlot bigSlot;
static int curIsBig;
static int interior;
static unsigned char hdist[MAX_MAP_H][MAX_MAP_W]; /* odległość kafla wieżowca od ulicy (uskoki) */
static int hasRail;
static KxColl *coll, *smallColl;       /* kolizje rekwizytów bieżącej mapy */
KxColl *city_coll(void) { return coll; }
static float railX0, railX1, railZc;
int city_tile(int x, int z) { return Mp ? tile(x, z) : 'x'; }
int city_rail(float *x0, float *x1, float *zc) { if (!hasRail || interior) return 0; *x0 = railX0; *x1 = railX1; *zc = railZc; return 1; }


static void addlight(float x, float y, float z, float r, float g, float b, float rad, int kind) {
  if (nclights >= MAXCL) return;
  clights[nclights++] = (CLight){x, y, z, r, g, b, rad, kind, (x * 3.7f + z * 1.3f)};
}

/* ---------------------------------------------------------------- budynki */
static float bheight(int x, int z) {
  if (interior) return Mp->ceil;
  uint32_t h = H32(x / 5, z / 6, 7);
  if (tile(x, z) == 'H') { /* wieżowce Loopu: uskoki w głąb kwartału (art déco, „tort weselny”) */
    uint32_t g = H32(x / 5, z / 4, 8);
    int d = hdist[z][x], fl = Mp->floors + 4 + (int)(g % 4);
    if (d >= 2) fl += 3 + (int)((g >> 4) % 3);
    if (d >= 3) fl += 4 + (int)((g >> 8) % 8);
    if (d >= 5) fl += 2 + (int)((g >> 12) % 4);
    return fl * 1.5f;
  }
  return (Mp->floors + (int)(h % 3)) * 1.5f;
}
static int bmaterial(int x, int z, int c) {
  if (c == '#' || c == 'g') return L_STONE;
  if (c == 'M') return L_CORRUGATED;
  if (c == 'H') return H32(x / 4, z / 3, 9) % 3 ? L_STONE : L_PLASTER;
  uint32_t h = H32(x / 5, z / 6, 11);
  int k = h % 6;
  return k < 3 ? L_BRICK : k < 5 ? L_BRICK_DARK : L_STONE;
}
static uint32_t bcolor(int x, int z) {
  uint32_t h = H32(x / 5, z / 6, 13);
  static const uint32_t C[6] = {0xFFFFFFFF, 0xFFF2E6E0, 0xFFE8E0D8, 0xFFFFF0E6, 0xFFE0D8D0, 0xFFF8F0E8};
  return C[h % 6];
}

/* ściana z otworem okiennym: pas wzdłuż wektora (ux,uz), normalna (nx,nz) */
typedef struct { float ox, oz, ux, uz, nx, nz; } Face; /* początek krawędzi, kierunek wzdłuż (długość 1), normalna */

static V3 fp(const Face *f, float s, float y, float d) { return v3(f->ox + f->ux * s + f->nx * d, y, f->oz + f->uz * s + f->nz * d); }
/* czworokąt na fasadzie: od s0 do s1 wzdłuż, y0..y1, wysunięty o d */
static void fquad(const Face *f, float s0, float s1, float y0, float y1, float d) {
  mb_quad_world(&mb, fp(f, s0, y0, d), fp(f, s1, y0, d), fp(f, s1, y1, d), fp(f, s0, y1, d));
}
static void fquad_uv(const Face *f, float s0, float s1, float y0, float y1, float d, float u0, float v0, float u1, float v1) {
  mb_quad(&mb, fp(f, s0, y0, d), fp(f, s1, y0, d), fp(f, s1, y1, d), fp(f, s0, y1, d), u0, v0, u1, v1);
}
/* prostopadłościan przyklejony do fasady */
static void fbox(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1) {
  V3 a = fp(f, s0, y0, d0), b = fp(f, s1, y1, d1);
  mb_box(&mb, v3(fminf(a.x, b.x), y0, fminf(a.z, b.z)), v3(fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z)));
}

/* okno we wnęce: ściana wokół, ościeża, parapet, szyba (opcjonalnie zapalona) */
static void window_unit(const Face *f, float y, float wallL, uint32_t wcol, float ww, float wh, float wy, int lit, int shop) {
  float s0 = 0.5f - ww / 2, s1 = 0.5f + ww / 2, y0 = y + wy, y1 = y0 + wh;
  float dep = 0.07f;
  mb_paint(wcol, (int)wallL);
  fquad(f, 0, s0, y, y + 1.5f, 0);
  fquad(f, s1, 1, y, y + 1.5f, 0);
  fquad(f, s0, s1, y, y0, 0);
  fquad(f, s0, s1, y1, y + 1.5f, 0);
  /* ościeża */
  mb_paint(0xFFB8B0A0, L_PLASTER);
  mb_quad_world(&mb, fp(f, s0, y0, 0), fp(f, s0, y0, -dep), fp(f, s0, y1, -dep), fp(f, s0, y1, 0));
  mb_quad_world(&mb, fp(f, s1, y0, -dep), fp(f, s1, y0, 0), fp(f, s1, y1, 0), fp(f, s1, y1, -dep));
  mb_quad_world(&mb, fp(f, s0, y1, 0), fp(f, s0, y1, -dep), fp(f, s1, y1, -dep), fp(f, s1, y1, 0));
  /* parapet i nadproże */
  mb_paint(0xFFCFC6B4, L_STONE);
  fbox(f, s0 - 0.04f, s1 + 0.04f, y0 - 0.045f, y0, -dep, 0.045f);
  if (!shop) fbox(f, s0 - 0.03f, s1 + 0.03f, y1, y1 + 0.06f, 0, 0.02f);
  /* szyba */
  if (shop) {
    mb_paint(lit ? 0xFFFFE6B8 : 0xFF8A8A8A, L_SHOPWIN);
    P_.emis = lit ? 0.55f : 0.0f;
  } else {
    uint32_t h = H32((int)(f->ox * 7), (int)(f->oz * 7), (int)(y * 10));
    if (lit) {
      static const uint32_t W[4] = {0xFFFFD49A, 0xFFFFC27A, 0xFFF0E0B0, 0xFFFFB070};
      mb_paint(W[h % 4], L_WINDOW);
      P_.emis = 0.35f + (h % 5) * 0.06f; P_.flags = VF_NIGHT;
    } else mb_paint(0xFF4A5868, L_WINDOW);
  }
  fquad_uv(f, s0, s1, y0, y1, -dep, 0, 0, 1, 1);
}

static void cornice(const Face *f, float h) {
  mb_paint(0xFFC8BEA8, L_STONE);
  fbox(f, -0.0f, 1.0f, h - 0.22f, h - 0.12f, 0, 0.08f);
  fbox(f, -0.0f, 1.0f, h - 0.12f, h, 0, 0.14f);
  mb_paint(0xFF9A9080, L_STONE);
  fbox(f, 0, 1, 1.42f, 1.5f, 0, 0.05f);
}

static void fire_escape(const Face *f, float h) {
  for (float y = 1.5f; y < h - 0.3f; y += 1.5f) {
    mb_paint(0xFFFFFFFF, L_GRATE); P_.flags = VF_ALPHATEST;
    V3 a = fp(f, -0.2f, y, 0.02f), b = fp(f, 1.2f, y, 0.02f), c = fp(f, 1.2f, y, 0.5f), d = fp(f, -0.2f, y, 0.5f);
    mb_quad(&mb, a, d, c, b, 0, 0, 2, 0.7f);
    mb_quad(&mb, a, b, c, d, 0, 0, 2, 0.7f);
    mb_paint(0xFF2A2C30, L_METAL);
    fbox(f, -0.2f, 1.2f, y + 0.42f, y + 0.45f, 0.47f, 0.5f);
    for (int k = 0; k < 5; k++) fbox(f, -0.2f + k * 0.35f, -0.18f + k * 0.35f, y, y + 0.45f, 0.48f, 0.5f);
    fbox(f, -0.2f, 1.2f, y - 0.03f, y, 0.47f, 0.5f);
    /* drabina */
    if (y + 1.5f < h - 0.3f) {
      for (int s = 0; s < 2; s++) fbox(f, 0.8f + s * 0.25f, 0.82f + s * 0.25f, y, y + 1.5f, 0.3f, 0.32f);
      for (int r = 1; r < 8; r++) fbox(f, 0.8f, 1.07f, y + r * 0.19f, y + r * 0.19f + 0.02f, 0.3f, 0.32f);
    }
  }
}

static int neonIdx;
/* miejsca do siedzenia: krzesła, stołki barowe, ławki, ławy kościelne */
static Seat seats[MAXSEAT];
static int nseats;
static void add_dyn(int md, float x, float y, float z, float yaw, float scale, V3 he, float mass) {
  if (ndyn >= MAXDYN) return;
  dyn[ndyn++] = (DynProp){md, x, y, z, yaw, scale, mass, v3(he.x * scale, he.y * scale, he.z * scale), -1};
}
/* po wczytaniu mapy: bryły dla ruchomych rekwizytów (uśpione, budzą się przy uderzeniu) */
void city_phys_props(void) {
  for (int i = 0; i < ndyn; i++) {
    DynProp *d = &dyn[i];
    d->body = kxp_box(v3(d->x, d->y + d->he.y + 0.002f, d->z), d->he, d->mass, d->yaw);
    KxBody *b = kxp_body(d->body);
    if (!b) continue;
    b->sleeping = 1;
    b->fric = d->md == MD_BARREL ? 0.5f : 0.65f;
    b->rest = d->md == MD_TRASH ? 0.25f : 0.12f;
  }
}
/* rysowanie ruchomych rekwizytów i dźwięki ich zderzeń */
void city_draw_props(void) {
  V3 c = g_camPos;
  for (int i = 0; i < ndyn; i++) {
    DynProp *d = &dyn[i];
    KxBody *b = kxp_body(d->body);
    if (!b) continue;
    float dx = b->p.x - c.x, dz = b->p.z - c.z;
    if (dx * dx + dz * dz > 45 * 45 || !r_visible_sphere(b->p.x, b->p.y, b->p.z, 0.6f)) continue;
    M4 m = m4_mul(kxp_matrix(d->body), m4_mul(m4_translate(0, -d->he.y, 0), m4_scale(d->scale, d->scale, d->scale)));
    r_draw(&MODELS[d->md], &m, 0);
  }
}
void city_props_sounds(void) {
  for (int i = 0; i < ndyn; i++) {
    KxBody *b = kxp_body(dyn[i].body);
    if (!b || b->impact < dyn[i].mass * 1.2f) continue;
    float dx = b->p.x - W.px, dz = b->p.z - W.pz;
    sfx_play_at(dyn[i].md == MD_TRASH ? SFX_HIT : SFX_PUNCH, sqrtf(dx * dx + dz * dz) + 2);
  }
}
static void add_seat(float x, float z, float yaw, float h) { if (nseats < MAXSEAT) seats[nseats++] = (Seat){x, z, yaw, h}; }
int city_seat_at(float px, float pz, float fx, float fz) {
  int best = -1;
  float bd = 1.15f;
  for (int i = 0; i < nseats; i++) {
    float dx = seats[i].x - px, dz = seats[i].z - pz, d = sqrtf(dx * dx + dz * dz);
    if (d > bd || d < 0.05f || (dx * fx + dz * fz) / d < 0.55f) continue;
    best = i; bd = d;
  }
  return best;
}
int city_seat(int i, float *x, float *z, float *yaw, float *h) {
  if (i < 0 || i >= nseats) return 0;
  *x = seats[i].x; *z = seats[i].z; *yaw = seats[i].yaw; *h = seats[i].h;
  return 1;
}
/* witryny z szyldem = sklepy, do których można podejść i coś kupić */
static ShopSpot shops[MAXSHOP];
static int nshops;
int city_shop_spot(int i, float *x, float *z, float *nx, float *nz) {
  if (i < 0 || i >= nshops) return 0;
  *x = shops[i].x; *z = shops[i].z; *nx = shops[i].nx; *nz = shops[i].nz;
  return 1;
}
int city_shop_at(float px, float pz, float fx, float fz, int *sign) {
  int best = -1;
  float bd = 1.4f;
  for (int i = 0; i < nshops; i++) {
    ShopSpot *s = &shops[i];
    float dx = s->x - px, dz = s->z - pz, d = sqrtf(dx * dx + dz * dz);
    if (d > bd || fx * -s->nx + fz * -s->nz < 0.45f) continue; /* patrzy na witrynę */
    best = i; bd = d;
  }
  if (best >= 0 && sign) *sign = shops[best].sign;
  return best;
}
int city_shop_find(int sign, float *x, float *z, float *yaw) {
  for (int i = 0; i < nshops; i++)
    if (shops[i].sign == sign) { *x = shops[i].x; *z = shops[i].z; *yaw = atan2f(-shops[i].nx, -shops[i].nz); return 1; }
  return 0;
}
/* ościeża otworu w fasadzie (lewe, prawe, górne) */
static void jambs(const Face *f, float s0, float s1, float y0, float y1, float dep) {
  mb_quad_world(&mb, fp(f, s0, y0, 0), fp(f, s0, y0, -dep), fp(f, s0, y1, -dep), fp(f, s0, y1, 0));
  mb_quad_world(&mb, fp(f, s1, y0, -dep), fp(f, s1, y0, 0), fp(f, s1, y1, 0), fp(f, s1, y1, -dep));
  mb_quad_world(&mb, fp(f, s0, y1, 0), fp(f, s0, y1, -dep), fp(f, s1, y1, -dep), fp(f, s1, y1, 0));
}
/* parter sklepu z wejściem: witryna po lewej, przeszklone drzwi po prawej */
#define SD0 0.64f
#define SD1 0.93f
static void storefront_door(const Face *f, int wallL, uint32_t wcol) {
  const float w0 = 0.05f, w1 = 0.58f, wy0 = 0.18f, wy1 = 1.03f, dy1 = 1.05f, dep = 0.07f, ddep = 0.1f;
  mb_paint(wcol, wallL);
  fquad(f, 0, w0, 0, 1.5f, 0);
  fquad(f, w1, SD0, 0, 1.5f, 0);
  fquad(f, SD1, 1, 0, 1.5f, 0);
  fquad(f, w0, w1, 0, wy0, 0);
  fquad(f, w0, w1, wy1, 1.5f, 0);
  fquad(f, SD0, SD1, dy1, 1.5f, 0);
  mb_paint(0xFFB8B0A0, L_PLASTER);
  jambs(f, w0, w1, wy0, wy1, dep);
  mb_paint(0xFFCFC6B4, L_STONE);
  fbox(f, w0 - 0.03f, w1 + 0.03f, wy0 - 0.045f, wy0, -dep, 0.045f);
  mb_paint(0xFFFFE6B8, L_SHOPWIN); P_.emis = 0.55f;
  fquad_uv(f, w0, w1, wy0, wy1, -dep, 0, 0, 1, 1);
  /* drzwi */
  mb_paint(0xFF6A5A48, L_WOOD);
  jambs(f, SD0, SD1, 0, dy1, ddep);
  mb_paint(0xFFE8E0D0, L_DOOR);
  fquad_uv(f, SD0, SD1, 0, dy1, -ddep, 0, 0, 1, 1);
  mb_paint(0xFF3A2414, L_WOOD);
  fbox(f, SD0 - 0.03f, SD0, 0, dy1 + 0.03f, 0, 0.025f);
  fbox(f, SD1, SD1 + 0.03f, 0, dy1 + 0.03f, 0, 0.025f);
  mb_paint(0xFFC8A040, L_BRASS); /* klamka */
  fbox(f, SD1 - 0.06f, SD1 - 0.035f, 0.5f, 0.53f, -ddep, -ddep + 0.03f);
  mb_paint(0xFF8A847A, L_STONE); /* próg */
  fbox(f, SD0 - 0.04f, SD1 + 0.04f, 0, 0.05f, -ddep, 0.1f);
}
static void shop_front(const Face *f, int c, uint32_t wcol, int wallL, int tx, int tz) {
  int lit = Mp->night || 1;
  uint32_t h = H32(tx, tz, 21);
  int sign = Mp->district == 1 && h % 4 == 0 ? 8 : (int)(h % 16);
  if (sign == 8 || sign == 9 || sign == 15 || sign == 10) sign = (int)(h % 8);
  /* co piąta witryna w Loopie to restauracja hotelowa albo pub */
  if (tile(tx, tz) == 'H' && h % 5 == 1) sign = (h >> 9) % 2 ? 10 : 9;
  int enter = !interior && shop_interior(sign) != NULL;
  if (enter) storefront_door(f, wallL, wcol);
  else window_unit(f, 0, wallL, wcol, 0.78f, 0.85f, 0.18f, lit, 1);
  /* szyld nad witryną */
  float row = (sign / 2) / 8.0f, col = (sign % 2) * 0.5f;
  if (enter && nshops < MAXSHOP) { V3 sp = fp(f, (SD0 + SD1) * 0.5f, 0, 0.55f); shops[nshops++] = (ShopSpot){sp.x, sp.z, f->nx, f->nz, sign}; }
  mb_paint(0xFFFFFFFF, L_SIGNS);
  P_.emis = 0.25f; P_.flags = VF_NIGHT;
  fquad_uv(f, 0.06f, 0.94f, 1.1f, 1.32f, 0.03f, col, row, col + 0.5f, row + 0.125f);
  mb_paint(0xFF2A2420, L_WOOD);
  fbox(f, 0.04f, 0.96f, 1.08f, 1.34f, 0, 0.028f);
  if (lit) addlight(fp(f, 0.5f, 0, 0.6f).x, 0.75f, fp(f, 0.5f, 0, 0.6f).z, 1.6f, 1.2f, 0.7f, 2.6f, 0);
  if (c == 'a') {
    /* markiza */
    mb_paint(H32(tx, tz, 22) % 2 ? 0xFFFFFFFF : 0xFFB8D8B8, L_AWNING); P_.flags = VF_ALPHATEST;
    V3 a = fp(f, -0.02f, 1.05f, 0.62f), b = fp(f, 1.02f, 1.05f, 0.62f), cc = fp(f, 1.02f, 1.4f, 0.0f), d = fp(f, -0.02f, 1.4f, 0.0f);
    mb_quad(&mb, a, b, cc, d, 0, 1, 2, 0);
    mb_quad(&mb, b, a, d, cc, 0, 1, 2, 0);
    mb_paint(0xFF22252A, L_METAL);
    fbox(f, -0.02f, 0.0f, 1.0f, 1.05f, 0.0f, 0.62f);
    fbox(f, 1.0f, 1.02f, 1.0f, 1.05f, 0.0f, 0.62f);
  }
  /* neon prostopadły do ściany */
  if (!interior && H32(tx, tz, 23) % 3 == 0) {
    int w = neonIdx++ % 8;
    static const float NC[8][3] = {{0.3f, 0.8f, 1.0f}, {1.0f, 0.25f, 0.35f}, {1.0f, 0.75f, 0.25f}, {0.4f, 1.0f, 0.55f}, {1.0f, 0.4f, 0.8f}, {1.0f, 0.3f, 0.2f}, {0.4f, 0.6f, 1.0f}, {1.0f, 0.8f, 0.35f}};
    mb_paint(0xFFFFFFFF, L_NEON); P_.emis = 1.0f; P_.flags = VF_NIGHT;
    V3 a = fp(f, 0.88f, 1.55f, 0.08f), b = fp(f, 0.88f, 1.55f, 0.72f), cc = fp(f, 0.88f, 1.85f, 0.72f), d = fp(f, 0.88f, 1.85f, 0.08f);
    mb_quad(&mb, a, b, cc, d, 0, w / 8.0f, 1, (w + 1) / 8.0f);
    mb_quad(&mb, b, a, d, cc, 0, w / 8.0f, 1, (w + 1) / 8.0f);
    mb_paint(0xFF1A1A1E, L_METAL);
    fbox(f, 0.86f, 0.9f, 1.52f, 1.55f, 0.05f, 0.75f);
    fbox(f, 0.86f, 0.9f, 1.85f, 1.88f, 0.05f, 0.75f);
    fbox(f, 0.86f, 0.9f, 1.52f, 1.88f, 0.72f, 0.75f);
    V3 lp = fp(f, 0.88f, 1.7f, 0.5f);
    addlight(lp.x, lp.y, lp.z, NC[w][0] * 2.2f, NC[w][1] * 2.2f, NC[w][2] * 2.2f, 3.5f, 1);
  }
}

static void door_unit(const Face *f, int wallL, uint32_t wcol, int interiorDoor) {
  float s0 = 0.25f, s1 = 0.75f, y1 = interiorDoor ? 1.05f : 1.1f, dep = 0.1f;
  mb_paint(wcol, wallL);
  fquad(f, 0, s0, 0, interiorDoor ? Mp->ceil : 1.5f, 0);
  fquad(f, s1, 1, 0, interiorDoor ? Mp->ceil : 1.5f, 0);
  fquad(f, s0, s1, y1, interiorDoor ? Mp->ceil : 1.5f, 0);
  mb_paint(0xFF6A5A48, L_WOOD);
  mb_quad_world(&mb, fp(f, s0, 0, 0), fp(f, s0, 0, -dep), fp(f, s0, y1, -dep), fp(f, s0, y1, 0));
  mb_quad_world(&mb, fp(f, s1, 0, -dep), fp(f, s1, 0, 0), fp(f, s1, y1, 0), fp(f, s1, y1, -dep));
  mb_quad_world(&mb, fp(f, s0, y1, 0), fp(f, s0, y1, -dep), fp(f, s1, y1, -dep), fp(f, s1, y1, 0));
  mb_paint(0xFFFFFFFF, L_DOOR);
  fquad_uv(f, s0, s1, 0, y1, -dep, 0, 0, 1, 1);
  mb_paint(0xFF3A2414, L_WOOD);
  fbox(f, s0 - 0.04f, s0, 0, y1 + 0.04f, 0, 0.03f);
  fbox(f, s1, s1 + 0.04f, 0, y1 + 0.04f, 0, 0.03f);
  fbox(f, s0 - 0.04f, s1 + 0.04f, y1, y1 + 0.05f, 0, 0.03f);
  if (!interiorDoor) {
    mb_paint(0xFF8A847A, L_STONE);
    fbox(f, s0 - 0.06f, s1 + 0.06f, 0, 0.05f, -dep, 0.12f);
    /* kinkiet nad drzwiami */
    V3 p = fp(f, 0.5f, y1 + 0.22f, 0.0f);
    float yaw = atan2f(f->nx, f->nz);
    model_add(&mb, MD_SCONCE, p.x, p.y, p.z, yaw, 1.0f, 0);
    V3 lp = fp(f, 0.5f, y1 + 0.2f, 0.25f);
    addlight(lp.x, lp.y, lp.z, 1.8f, 1.35f, 0.8f, 2.8f, 0);
  }
}

static void exterior_face(const Face *f, int c, int tx, int tz, float h, float yb) {
  int wl = bmaterial(tx, tz, c);
  uint32_t wc = bcolor(tx, tz);
  for (float y = yb; y < h - 0.01f; y += 1.5f) {
    int ground = y < 0.1f;
    if (ground) {
      if (c == 'D') { door_unit(f, wl, wc, 0); continue; }
      if (c == 'G' || c == 'a') { shop_front(f, c, wc, wl, tx, tz); continue; }
      if (c == 'n') {
        mb_paint(wc, wl); fquad(f, 0, 1, y, y + 1.5f, 0);
        int pl = L_POSTER1 + (int)(H32(tx, tz, 31) % 3);
        mb_paint(0xFFFFFFFF, pl);
        fquad_uv(f, 0.15f, 0.85f, 0.25f, 1.15f, 0.01f, 0, 0, 1, 1);
        continue;
      }
      if (c == 'W' || c == 'M' || c == '#' || c == 'x') { mb_paint(wc, wl); fquad(f, 0, 1, y, y + 1.5f, 0); continue; }
      /* parter od strony chodnika: sklepy, bary, zakłady (losowo, w Loopie gęściej) */
      if ((c == 'R' || c == 'w' || c == 'H') && yb < 0.01f && tile(tx + (int)f->nx, tz + (int)f->nz) == ',') {
        uint32_t sh = H32(tx * 2 + (int)f->nx, tz * 2 + (int)f->nz, 41);
        if ((int)(sh % 100) < (c == 'H' ? 65 : 28)) { shop_front(f, (sh >> 8) % 3 ? 'G' : 'a', wc, wl, tx, tz); continue; }
      }
    }
    if (c == 'M' || c == 'x' || c == 'W') { mb_paint(wc, wl); fquad(f, 0, 1, y, y + 1.5f, 0); continue; }
    uint32_t hh = H32(tx * 3 + (int)(f->nx * 2), tz * 3 + (int)(f->nz * 2), (int)(y * 2));
    int lit = !interior && hh % 100 < 38; /* zapalone nocą (VF_NIGHT) */
    if (y >= 4.4f) {
      /* wyższe piętra: płaska ściana + szyba (mniej geometrii, z ulicy różnica niewidoczna) */
      mb_paint(wc, wl); fquad(f, 0, 1, y, y + 1.5f, 0);
      if (lit) {
        static const uint32_t WC[4] = {0xFFFFD49A, 0xFFFFC27A, 0xFFF0E0B0, 0xFFFFB070};
        mb_paint(WC[hh % 4], L_WINDOW); P_.emis = 0.35f + (hh % 5) * 0.06f; P_.flags = VF_NIGHT;
      } else mb_paint(0xFF4A5868, L_WINDOW);
      fquad_uv(f, 0.29f, 0.71f, y + 0.38f, y + 1.16f, 0.006f, 0, 0, 1, 1);
      continue;
    }
    window_unit(f, y, wl, wc, 0.42f, 0.78f, 0.38f, lit, 0);
  }
  cornice(f, h);
  /* zacieniony pas przy ziemi (fałszywe AO) */
  if (yb < 0.01f) {
    mb_paint(0xFF5A5650, L_CONCRETE);
    fbox(f, 0, 1, 0, 0.12f, 0, 0.025f);
  }
}

/* ---------------------------------------------------------------- wnętrza */
static void interior_face(const Face *f, int c, int tx, int tz) {
  float ch = Mp->ceil;
  const TDef *t = td_c(c);
  int wl = t->wallL;
  if (c == 'D') { door_unit(f, L_WALLPAPER_RED, 0xFFFFFFFF, 1); return; }
  if (c == 'g') { /* witraż */
    mb_paint(0xFFFFFFFF, L_STONE); fquad(f, 0, 1, 0, ch, 0);
    mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.45f;
    fquad_uv(f, 0.2f, 0.8f, 0.6f, ch - 0.3f, 0.01f, 0, 0, 1, 1);
    return;
  }
  if (c == 'M' || c == '#' || c == 'x' || c == 'R' || c == 'w' || c == 'W') { mb_paint(0xFFFFFFFF, wl == L_ROOF ? L_CONCRETE : wl); fquad(f, 0, 1, 0, ch, 0); return; }
  if (c == 'z') { mb_paint(0xFFFFFFFF, L_VELVET); fquad_uv(f, 0, 1, 0, ch, 0.02f, 0, 0, 1, ch); return; }
  /* boazeria + tapeta + listwy; na zewnętrznych narożnikach (koniec ściany) listwy
   * wydłużamy o ich głębokość, żeby zeszły się z listwami ściany prostopadłej */
  int ux = (int)f->ux, uz = (int)f->uz;
  float e0 = isblock(tx - ux, tz - uz) ? 0.0f : 1.0f, e1 = isblock(tx + ux, tz + uz) ? 0.0f : 1.0f;
  mb_paint(0xFFFFFFFF, L_WAINSCOT);
  fquad_uv(f, -0.012f * e0, 1 + 0.012f * e1, 0, 0.42f, 0.012f, 0, 0.6f, 0.5f, 1.0f);
  mb_paint(0xFF3A2414, L_WOOD);
  fbox(f, -0.04f * e0, 1 + 0.04f * e1, 0.42f, 0.46f, 0, 0.04f);
  fbox(f, -0.03f * e0, 1 + 0.03f * e1, 0, 0.06f, 0, 0.03f);
  mb_paint(0xFFFFFFFF, wl); P_.uvs = 1.8f;
  fquad(f, 0, 1, 0.46f, ch, 0);
  mb_paint(0xFFD8CCB0, L_PLASTER);
  fbox(f, -0.06f * e0, 1 + 0.06f * e1, ch - 0.06f, ch, 0, 0.06f);
  uint32_t h = H32(tx, tz, (int)(f->nx * 3 + f->nz * 7));
  if (h % 9 == 0 && c != 'Q') {
    mb_paint(0xFFFFFFFF, L_PAINTING);
    fquad_uv(f, 0.22f, 0.78f, 0.65f, 1.15f, 0.015f, 0, 0, 1, 1);
  } else if (h % 9 == 3) {
    V3 p = fp(f, 0.5f, 0.95f, 0);
    model_add(&mb, MD_SCONCE, p.x, p.y, p.z, atan2f(f->nx, f->nz), 1.0f, 0);
    V3 lp = fp(f, 0.5f, 0.95f, 0.25f);
    addlight(lp.x, lp.y, lp.z, 1.3f, 1.0f, 0.6f, 2.6f, 0);
  }
}

/* ---------------------------------------------------------------- podłoga, rekwizyty */
static float ground_h(int x, int z) { return tile(x, z) == ',' && !interior ? 0.06f : 0.0f; }
float world_ground(float x, float z) { return Mp ? ground_h((int)floorf(x), (int)floorf(z)) : 0; }

static int face_dir_open(int x, int z, float *yaw) {
  /* zwraca kierunek do najbliższego otwartego kafla (dla mebli przy ścianie) */
  static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  int best = -1, bs = -1;
  for (int k = 0; k < 4; k++) {
    int nx = x + D[k][0], nz = z + D[k][1];
    if (!isfloor(nx, nz)) continue;
    int score = 1 + (isblock(x - D[k][0], z - D[k][1]) ? 4 : 0) + (isfloor(nx + D[k][0], nz + D[k][1]) ? 1 : 0);
    if (score > bs) { bs = score; best = k; }
  }
  if (best < 0) { *yaw = 0; return 0; }
  *yaw = atan2f((float)D[best][0], (float)D[best][1]);
  return 1;
}

static void floor_tile(int x, int z, int c) {
  const TDef *t = td_c(c);
  float X = (float)x, Z = (float)z;
  int fl = t->floorL;
  if (t->kind == K_CAR) fl = L_ASPHALT;
  if (t->kind == K_PROP || t->kind == K_BB) {
    /* podłoga pod rekwizytem jak sąsiedzi */
    fl = t->floorL;
    for (int k = 0; k < 4; k++) {
      int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
      if (isfloor(nx, nz)) { fl = td(nx, nz)->floorL; break; }
    }
  }
  float y = (fl == L_SIDEWALK && !interior) ? 0.06f : 0;
  mb_paint(0xFFFFFFFF, fl);
  P_.uvs = (fl == L_ASPHALT) ? 0.5f : (fl == L_SIDEWALK) ? 0.5f : (fl == L_CHECKER) ? 0.5f : (fl == L_CARPET) ? 0.7f : 1.0f;
  if (c == 'y') { mb_paint(0xFFE8E0D0, L_CLOTH); y = 0.2f; }
  mb_quad_world(&mb, v3(X, y, Z), v3(X, y, Z + 1), v3(X + 1, y, Z + 1), v3(X + 1, y, Z));
  /* krawężnik */
  if (y > 0.01f && c != 'y') {
    for (int k = 0; k < 4; k++) {
      int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
      int nc = tile(nx, nz);
      const TDef *n = td_c(nc);
      int lower = (n->kind == K_FLOOR && nc != ',') || n->kind == K_CAR;
      if (!lower) continue;
      mb_paint(0xFFB0ACA4, L_CONCRETE);
      if (k == 0) mb_quad_world(&mb, v3(X + 1, 0, Z + 1), v3(X + 1, 0, Z), v3(X + 1, y, Z), v3(X + 1, y, Z + 1));
      if (k == 1) mb_quad_world(&mb, v3(X, 0, Z), v3(X, 0, Z + 1), v3(X, y, Z + 1), v3(X, y, Z));
      if (k == 2) mb_quad_world(&mb, v3(X, 0, Z + 1), v3(X + 1, 0, Z + 1), v3(X + 1, y, Z + 1), v3(X, y, Z + 1));
      if (k == 3) mb_quad_world(&mb, v3(X + 1, 0, Z), v3(X, 0, Z), v3(X, y, Z), v3(X + 1, y, Z));
    }
  }
  if (c == 'y') {
    mb_paint(0xFF2A1A14, L_WOOD);
    mb_box(&mb, v3(X, 0, Z), v3(X + 1, 0.2f, Z + 1));
  }
  /* oznakowanie poziome */
  if (c == '-' || c == '|') {
    mb_paint(0xFFE8C860, L_WHITE);
    for (int s = 0; s < 2; s++) {
      if (c == '-') mb_quad_world(&mb, v3(X + 0.1f + s * 0.5f, 0.004f, Z + 0.47f), v3(X + 0.1f + s * 0.5f, 0.004f, Z + 0.53f), v3(X + 0.35f + s * 0.5f, 0.004f, Z + 0.53f), v3(X + 0.35f + s * 0.5f, 0.004f, Z + 0.47f));
      else mb_quad_world(&mb, v3(X + 0.47f, 0.004f, Z + 0.1f + s * 0.5f), v3(X + 0.47f, 0.004f, Z + 0.35f + s * 0.5f), v3(X + 0.53f, 0.004f, Z + 0.35f + s * 0.5f), v3(X + 0.53f, 0.004f, Z + 0.1f + s * 0.5f));
    }
  }
  /* sufit */
  if (interior) {
    int cs = Mp->ceilStyle ? Mp->ceilStyle : Mp->bg[0] == 'w' ? 3 : 1;
    float ch = Mp->ceil;
    if (cs == 1) mb_paint(0xFFA89880, L_TIN_CEILING);
    else if (cs == 4) mb_paint(0xFF6A4A30, L_WOOD);
    else mb_paint(cs == 2 ? 0xFFF4EEE4 : 0xFFFFFFFF, L_PLASTER);
    mb_quad_world(&mb, v3(X, ch, Z), v3(X + 1, ch, Z), v3(X + 1, ch, Z + 1), v3(X, ch, Z + 1));
    if (cs == 3) {
      mb_paint(0xFF3A2414, L_WOOD);
      if (x % 2 == 0) mb_box(&mb, v3(X - 0.05f, ch - 0.1f, Z), v3(X + 0.05f, ch, Z + 1));
    }
    if (cs == 4 && z % 2 == 0) { mb_paint(0xFF2A1A10, L_WOOD); mb_box(&mb, v3(X, ch - 0.06f, Z - 0.04f), v3(X + 1, ch, Z + 0.04f)); }
  }
}

static void prop_tile(int x, int z, int c) {
  float X = x + 0.5f, Z = z + 0.5f;
  float yaw = 0;
  uint32_t h = H32(x, z, 41);
  switch (c) {
    case 'X': { /* skrzynie: pojedyncza albo stos trzech (każda osobną bryłą) */
      float y0 = (h % 7) * 0.2f - 0.6f, cy = cosf(y0), sy = sinf(y0);
      V3 he = v3(0.27f, 0.27f, 0.27f);
      if (h % 3) add_dyn(MD_CRATE, X, 0, Z, y0, 1.0f, he, 30);
      else {
        float o[3][3] = {{-0.14f, 0, 0.02f}, {0.2f, 0, -0.05f}, {0, 0.54f, 0}};
        for (int k = 0; k < 3; k++) {
          float ox = o[k][0] * cy + o[k][2] * sy, oz = -o[k][0] * sy + o[k][2] * cy;
          add_dyn(MD_CRATE, X + ox, o[k][1], Z + oz, y0 + (k == 1 ? 0.3f : k == 2 ? -0.2f : 0), k == 2 ? 0.85f : 1.0f, he, 30);
        }
      }
      break;
    }
    case 'k': add_dyn(MD_BARREL, X, 0, Z, (h % 9) * 0.7f, 1.0f, v3(0.2f, 0.27f, 0.2f), 55); if (h % 2) add_dyn(MD_BARREL, X + 0.22f, 0, Z - 0.18f, 1.0f, 0.9f, v3(0.2f, 0.27f, 0.2f), 55); break;
    case 't': {
      model_add(&mb, MD_TABLE, X, 0, Z, 0, 1.0f, 0);
      static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (int k = 0; k < 4; k++) {
        if (!isfloor(x + D[k][0], z + D[k][1])) continue;
        float cyaw = atan2f((float)-D[k][0], (float)-D[k][1]);
        model_add(&mb, MD_CHAIR, X + D[k][0] * 0.38f, 0, Z + D[k][1] * 0.38f, cyaw, 1.0f, 0);
        add_seat(X + D[k][0] * 0.4f, Z + D[k][1] * 0.4f, cyaw, 0.26f);
      }
      break;
    }
    case 'h': face_dir_open(x, z, &yaw); model_add(&mb, MD_PEW, X, 0, Z, interior ? 3.14159f : yaw, 1.0f, 0); add_seat(X, Z, interior ? 0.0f : yaw + 3.14159f, 0.25f); break;
    case 'e': face_dir_open(x, z, &yaw); model_add(&mb, MD_BENCH, X, 0.0f, Z, yaw + 3.14159f, 1.0f, 0); kxc_box(coll, X, Z, 0.5f, 0.14f, yaw + 3.14159f, KXC_SOLID); add_seat(X + sinf(yaw) * 0.02f, Z + cosf(yaw) * 0.02f, yaw, 0.25f); break;
    case 'b': {
      face_dir_open(x, z, &yaw);
      model_add(&mb, MD_BAR, X, 0, Z, yaw, 1.0f, 0);
      float fx = sinf(yaw), fz = cosf(yaw);
      if (isfloor((int)floorf(X + fx), (int)floorf(Z + fz)) && h % 2) {
        model_add(&mb, MD_STOOL, X + fx * 0.55f, 0, Z + fz * 0.55f, 0, 1.0f, 0);
        add_seat(X + fx * 0.55f, Z + fz * 0.55f, yaw + 3.14159f, 0.36f);
      }
      break;
    }
    case 'S': face_dir_open(x, z, &yaw); model_add(&mb, MD_SHELF, X - sinf(yaw) * 0.3f, 0, Z - cosf(yaw) * 0.3f, yaw, 1.0f, 0); break;
    case 'u': face_dir_open(x, z, &yaw); model_add(&mb, MD_BOOKCASE, X - sinf(yaw) * 0.32f, 0, Z - cosf(yaw) * 0.32f, yaw, 1.0f, 0); break;
    case 'P': face_dir_open(x, z, &yaw); model_add(&mb, MD_PIANO, X - sinf(yaw) * 0.2f, 0, Z - cosf(yaw) * 0.2f, yaw, 1.0f, 0); break;
    case 'd': face_dir_open(x, z, &yaw); model_add(&mb, MD_DESK, X, 0, Z, yaw + 3.14159f, 1.0f, 0); break;
    case 'f':
      face_dir_open(x, z, &yaw);
      model_add(&mb, MD_FIREPLACE, X - sinf(yaw) * 0.3f, 0, Z - cosf(yaw) * 0.3f, yaw, 1.0f, 0);
      addlight(X + sinf(yaw) * 0.2f, 0.35f, Z + cosf(yaw) * 0.2f, 3.0f, 1.4f, 0.5f, 4.5f, 2);
      break;
    case 'B': face_dir_open(x, z, &yaw); model_add(&mb, MD_BED, X, 0, Z, yaw, 1.0f, 0); break;
    case 'A':
      model_add(&mb, MD_ALTAR, X, 0, Z, 0, 1.0f, 0);
      addlight(X, 0.8f, Z + 0.3f, 1.4f, 1.0f, 0.55f, 2.5f, 2);
      break;
    case 'V': model_add(&mb, MD_VAT, X, 0, Z, (h % 4) * 1.57f, 1.0f, 0); break;
    case 'K': { /* lada: drewniana podstawa, szklana gablota z towarem */
      face_dir_open(x, z, &yaw);
      int ax = isfloor(x + 1, z) || isfloor(x - 1, z) ? 0 : 1; /* lada ciągnie się wzdłuż sąsiadów 'K' */
      int along = tile(x + 1, z) == 'K' || tile(x - 1, z) == 'K';
      (void)ax;
      float cyaw = along ? 0 : 1.5708f;
      mb_paint(0xFF5A3A22, L_WOOD_LIGHT);
      mb_rbox(&mb, v3(X - (along ? 0.5f : 0.3f), 0, Z - (along ? 0.3f : 0.5f)), v3(X + (along ? 0.5f : 0.3f), 0.5f, Z + (along ? 0.3f : 0.5f)), 0.01f);
      mb_paint(0xFF2A1A10, L_WOOD);
      mb_box(&mb, v3(X - (along ? 0.5f : 0.32f), 0.5f, Z - (along ? 0.32f : 0.5f)), v3(X + (along ? 0.5f : 0.32f), 0.53f, Z + (along ? 0.32f : 0.5f)));
      /* towar w gablocie: kolorowe pudełka i słoiki */
      static const uint32_t G[6] = {0xFFC83A2A, 0xFF3A7AC8, 0xFFE8C860, 0xFF5AA85A, 0xFFE8E0D0, 0xFFB86AC8};
      for (int k = 0; k < 4; k++) {
        float o = -0.36f + k * 0.24f, q = ((h >> (k * 3)) % 3) * 0.04f;
        mb_paint(G[(h + k) % 6], L_WHITE);
        if (along) mb_box(&mb, v3(X + o - 0.07f, 0.53f, Z - 0.12f), v3(X + o + 0.07f, 0.6f + q, Z + 0.05f));
        else mb_box(&mb, v3(X - 0.12f, 0.53f, Z + o - 0.07f), v3(X + 0.05f, 0.6f + q, Z + o + 0.07f));
      }
      mb_paint(0xFFBFD8E0, L_WINDOW); P_.flags = VF_WATER; /* szkło gabloty: lustrzane */
      if (along) mb_quad_world(&mb, v3(X - 0.5f, 0.68f, Z - 0.3f), v3(X - 0.5f, 0.68f, Z + 0.3f), v3(X + 0.5f, 0.68f, Z + 0.3f), v3(X + 0.5f, 0.68f, Z - 0.3f));
      else mb_quad_world(&mb, v3(X - 0.3f, 0.68f, Z - 0.5f), v3(X - 0.3f, 0.68f, Z + 0.5f), v3(X + 0.3f, 0.68f, Z + 0.5f), v3(X + 0.3f, 0.68f, Z - 0.5f));
      (void)cyaw;
      if (h % 4 == 0) model_add(&mb, MD_PHONE, X + 0.2f, 0.53f, Z, yaw, 0.5f, 0); /* kasa/telefon */
      break;
    }
    case 'm': model_add(&mb, MD_MACHINE, X, 0, Z, (h % 4) * 1.57f, 1.0f, 0); break;
    case 'Y': model_add(&mb, MD_RING, X, 0, Z, 0, 1.0f, 0); break;
    case 'F': case 'I': {
      int horiz = isfloor(x, z - 1) || isfloor(x, z + 1);
      model_add(&mb, c == 'F' ? MD_FENCE : MD_BARS, X, 0, Z, horiz ? 0 : 1.5708f, 1.0f, 0);
      break;
    }
  }
}

static void bb_tile(int x, int z, int c) {
  float X = x + 0.5f, Z = z + 0.5f;
  if (c == 'T') { model_add(&mb, MD_TREE, X, 0.06f, Z, (x * 7 + z) * 0.4f, 1.0f, 0); kxc_circle(coll, X, Z, 0.16f, KXC_SOLID | KXC_CAR); }
  else if (c == 'p') { model_add(&mb, MD_PLANT, X, 0, Z, 0, 1.0f, 0); kxc_circle(coll, X, Z, 0.22f, KXC_SOLID); }
  else if (c == 'L') {
    float y = interior ? 0 : 0.06f;
    y = ground_h(x, z);
    kxc_circle(coll, X, Z, interior ? 0.22f : 0.1f, KXC_SOLID | KXC_CAR);
    if (interior) { /* lampa stojąca */
      model_add(&mb, MD_PLANT, X, 0, Z, 0, 1.0f, 0);
      addlight(X, 1.2f, Z, 1.8f, 1.4f, 0.9f, 4, 0);
    } else {
      model_add(&mb, MD_LAMP, X, y, Z, 0, 1.0f, 0);
      addlight(X, y + 2.05f, Z, 3.4f, 2.5f, 1.45f, 7.5f, 3);
    }
  }
}

static uint32_t carColor(uint32_t h) {
  static const uint32_t C[8] = {0xFF22252C, 0xFF5A1C22, 0xFF2A4A34, 0xFF2C3A5A, 0xFF8A7A5A, 0xFF3A2E26, 0xFFB8AC90, 0xFF1A1C20};
  return C[h % 8];
}
static void cars(void) {
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      int c = tile(x, z);
      if (c == 'c') {
        continue; /* auta 'c' są dynamiczne (vehicle.c) */
        int alongX = isfloor(x - 1, z) || isfloor(x + 1, z) || tile(x - 1, z) == 'c' || tile(x + 1, z) == 'c';
        float yaw = alongX ? ((H32(x, z, 51) % 2) ? 0 : 3.14159f) : 1.5708f;
        model_add(&mb, MD_CAR, x + 0.5f, 0, z + 0.5f, yaw, 1.0f, carColor(H32(x, z, 52)));
      } else if (c == 'C' && tile(x - 1, z) != 'C') {
        int len = 0;
        while (tile(x + len, z) == 'C') len++;
        if (len >= 2) model_add(&mb, MD_TRUCK, x + len * 0.5f, 0, z + 0.5f, 0, 1.0f, 0xFF2A3A2A);
        else model_add(&mb, MD_CAR, x + 0.5f, 0, z + 0.5f, 0, 1.0f, carColor(H32(x, z, 53)));
      } else if (c == 'C' && tile(x, z - 1) == 'C') {
        /* pionowa ciężarówka obsłużona wyżej tylko w poziomie */
      }
    }
}

/* drobne elementy uliczne na chodnikach */
static void street_furniture(void) {
  if (interior) return;
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      if (tile(x, z) != ',') continue;
      uint32_t h = H32(x, z, 61);
      if (h % 100 > 9) continue;
      /* przy krawężniku (sąsiad to jezdnia) i nie przy drzwiach */
      int roadDir = -1;
      static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
      for (int k = 0; k < 4; k++) { int n = tile(x + D[k][0], z + D[k][1]); if (n == '.' || n == '-' || n == '|' || n == 'c') roadDir = k; }
      int nearDoor = 0;
      for (int k = 0; k < 4; k++) { int n = tile(x + D[k][0], z + D[k][1]); if (n == 'D' || n == 'G' || n == 'a') nearDoor = 1; }
      float X = x + 0.5f, Z = z + 0.5f;
      if (roadDir >= 0) {
        float ox = D[roadDir][0] * 0.32f, oz = D[roadDir][1] * 0.32f;
        int pick = h % 4;
        int md = pick == 0 ? MD_HYDRANT : pick == 1 ? MD_TRASH : pick == 2 ? MD_MAILBOX : MD_HYDRANT;
        float fy = atan2f((float)D[roadDir][0], (float)D[roadDir][1]);
        if (md == MD_TRASH) add_dyn(MD_TRASH, X + ox, 0.06f, Z + oz, fy, 1.0f, v3(0.14f, 0.18f, 0.14f), 12);
        else model_add(&mb, md, X + ox, 0.06f, Z + oz, fy, 1.0f, 0);
        if (md == MD_MAILBOX) kxc_box(coll, X + ox, Z + oz, 0.15f, 0.14f, fy, KXC_SOLID | KXC_CAR);
        else if (md != MD_TRASH) kxc_circle(coll, X + ox, Z + oz, 0.1f, KXC_SOLID | KXC_CAR);
      } else if (!nearDoor) {
        int pick = h % 3;
        float yaw;
        face_dir_open(x, z, &yaw);
        if (pick == 1) add_dyn(MD_TRASH, X, 0.06f, Z, yaw, 1.0f, v3(0.14f, 0.18f, 0.14f), 12);
        else model_add(&mb, pick == 0 ? MD_NEWSSTAND : MD_BENCH, X, 0.06f, Z, yaw, 1.0f, 0);
        if (pick == 0) kxc_box(coll, X, Z, 0.33f, 0.24f, yaw, KXC_SOLID | KXC_CAR);
        else { kxc_box(coll, X, Z, 0.5f, 0.14f, yaw, KXC_SOLID | KXC_CAR); add_seat(X, Z + 0.0f, yaw + 3.14159f, 0.31f); }
      }
    }
}

/* studzienki z parą: kratka w jezdni, para animowana w city_steam */
static void steam_vents(void) {
  nvents = 0;
  if (interior) return;
  for (int z = 1; z < Mh - 1 && nvents < MAXVENT; z++)
    for (int x = 1; x < Mw - 1 && nvents < MAXVENT; x++) {
      int c = tile(x, z);
      if (c != '.' && c != '-' && c != '|') continue;
      if (H32(x, z, 71) % 53) continue;
      float X = x + 0.5f, Z = z + 0.5f;
      vents[nvents][0] = X; vents[nvents][1] = Z; nvents++;
      mb_paint(0xFF2A2A2E, L_GRATE);
      mb_cyl(&mb, v3(X, 0.0f, Z), 0.24f, 0.24f, 0.012f, 14, 3);
      mb_paint(0xFF3A3A40, L_METAL);
      mb_cyl(&mb, v3(X, 0.0f, Z), 0.27f, 0.27f, 0.008f, 14, 0);
    }
}

/* panorama: pierścień budynków w oddali */
static void skyline(void) {
  if (interior) return;
  float cx = Mw * 0.5f, cz = Mh * 0.5f;
  float R = (Mw > Mh ? Mw : Mh) * 0.5f + 22;
  int n = 46;
  for (int i = 0; i < n; i++) {
    float a0 = i * 6.2831853f / n, a1 = (i + 1) * 6.2831853f / n;
    uint32_t h = H32(i, 0, 71);
    float rr = R + (h % 12);
    float ht = 6 + (h % 23) + ((h >> 8) % 3 == 0 ? 14 : 0);
    V3 p0 = v3(cx + cosf(a0) * rr, 0, cz + sinf(a0) * rr), p1 = v3(cx + cosf(a1) * rr, 0, cz + sinf(a1) * rr);
    mb_paint(0xFF9AA0B0, L_SKYLINE); P_.emis = 0.35f; P_.flags = VF_NOFOG | VF_NIGHT;
    float w = sqrtf((p1.x - p0.x) * (p1.x - p0.x) + (p1.z - p0.z) * (p1.z - p0.z));
    /* ściana zwrócona do środka */
    mb_quad(&mb, v3(p1.x, -1, p1.z), v3(p0.x, -1, p0.z), v3(p0.x, ht, p0.z), v3(p1.x, ht, p1.z), 0, 0, w / 8.0f, (ht + 1) / 12.0f);
    if ((h >> 12) % 4 == 0) { /* iglica */
      float mx = (p0.x + p1.x) * 0.5f, mz = (p0.z + p1.z) * 0.5f;
      mb_paint(0xFF2A2C34, L_METAL); P_.flags = VF_NOFOG;
      mb_cyl(&mb, v3(mx, ht, mz), 0.8f, 0.05f, 6 + (h % 6), 6, 0);
      mb_paint(0xFFFF3020, L_WHITE); P_.emis = 1; P_.flags = VF_NOFOG;
      mb_sphere(&mb, v3(mx, ht + 6 + (h % 6), mz), 0.2f, 0.2f, 0.2f, 6);
    }
  }
}

/* odległość (w kaflach) każdego kafla wieżowca od najbliższego otwartego kafla */
static void compute_hdist(void) {
  static short q[MAX_MAP_W * MAX_MAP_H];
  int qh = 0, qt = 0;
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      if (!isblock(x, z)) { hdist[z][x] = 0; continue; }
      hdist[z][x] = 255;
      int edge = 0;
      for (int k = 0; k < 4; k++) {
        int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
        if (nx >= 0 && nz >= 0 && nx < Mw && nz < Mh && !isblock(nx, nz)) edge = 1;
      }
      if (edge) { hdist[z][x] = 0; q[qt++] = (short)(z * Mw + x); }
    }
  while (qh < qt) {
    int i = q[qh++], x = i % Mw, z = i / Mw, d = hdist[z][x];
    if (d >= 8) continue;
    for (int k = 0; k < 4; k++) {
      int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
      if (nx < 0 || nz < 0 || nx >= Mw || nz >= Mh || hdist[nz][nx] <= d + 1) continue;
      hdist[nz][nx] = (unsigned char)(d + 1);
      q[qt++] = (short)(nz * Mw + nx);
    }
  }
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) if (hdist[z][x] == 255) hdist[z][x] = 8;
}

/* dachy: billboardy i neony nad ulicami, iglice wieżowców z lampą ostrzegawczą */
static void roof_extras(void) {
  if (interior) return;
  for (int z = 1; z < Mh - 1; z++)
    for (int x = 1; x < Mw - 1; x++) {
      int c = tile(x, z);
      if (!isblock(x, z)) continue;
      float h = bheight(x, z), X = (float)x, Z = (float)z;
      if (c == 'H') {
        /* iglica na najwyższym kaflu wieży */
        if (hdist[z][x] < 3 || H32(x, z, 97) % 6) continue;
        int top = 1;
        for (int k = 0; k < 4; k++) { int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3); if (bheight(nx, nz) > h) top = 0; }
        if (!top) continue;
        float cx = X + 0.5f, cz = Z + 0.5f;
        mb_paint(0xFFD8CCB4, L_STONE);
        mb_box(&mb, v3(cx - 0.42f, h, cz - 0.42f), v3(cx + 0.42f, h + 0.7f, cz + 0.42f));
        mb_box(&mb, v3(cx - 0.3f, h + 0.7f, cz - 0.3f), v3(cx + 0.3f, h + 1.3f, cz + 0.3f));
        mb_paint(0xFFB8BCC2, L_CHROME);
        mb_cyl(&mb, v3(cx, h + 1.3f, cz), 0.18f, 0.02f, 2.6f, 8, 0);
        addlight(cx, h + 4.0f, cz, 3.0f, 0.15f, 0.08f, 1.0f, 4);
        continue;
      }
      if (c != 'R' && c != 'w' && c != 'W' && c != 'n' && c != 'g') continue;
      if (H32(x, z, 98) % 19) continue;
      /* fasada nad chodnikiem, sąsiad wzdłuż fasady tej samej wysokości (billboard na 2 kafle) */
      for (int k = 0; k < 4; k++) {
        int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
        if (tile(nx, nz) != ',') continue;
        Face f;
        if (k == 0) f = (Face){X + 1, Z + 1, 0, -1, 1, 0};
        else if (k == 1) f = (Face){X, Z, 0, 1, -1, 0};
        else if (k == 2) f = (Face){X, Z + 1, 1, 0, 0, 1};
        else f = (Face){X + 1, Z, -1, 0, 0, -1};
        int ax = x + (int)f.ux, az = z + (int)f.uz;
        if (!isblock(ax, az) || fabsf(bheight(ax, az) - h) > 0.01f || isblock(ax + (int)f.nx, az + (int)f.nz)) continue;
        int neon = H32(x, z, 99) % 2;
        float d0 = -0.55f;
        /* rusztowanie */
        mb_paint(0xFF2A2C30, L_METAL);
        for (float sp = 0.15f; sp < 2.0f; sp += 0.85f) {
          fbox(&f, sp, sp + 0.05f, h, h + 1.75f, d0 - 0.05f, d0);
          fbox(&f, sp, sp + 0.05f, h, h + 0.05f, d0 - 0.6f, d0); /* zastrzał */
        }
        fbox(&f, 0.1f, 1.9f, h + 0.4f, h + 0.45f, d0 - 0.05f, d0);
        if (neon) {
          /* neon: litery na tle tablicy, kolorowe światło */
          static const float NC[8][3] = {{0.3f, 0.8f, 1.0f}, {1.0f, 0.25f, 0.35f}, {1.0f, 0.75f, 0.25f}, {0.4f, 1.0f, 0.55f}, {1.0f, 0.4f, 0.8f}, {1.0f, 0.3f, 0.2f}, {0.4f, 0.6f, 1.0f}, {1.0f, 0.8f, 0.35f}};
          int w = (int)(H32(x, z, 100) % 8);
          mb_paint(0xFF1A1A1E, L_METAL);
          fquad(&f, 0.05f, 1.95f, h + 0.5f, h + 1.7f, d0 + 0.01f);
          mb_paint(0xFFFFFFFF, L_NEON); P_.emis = 1.0f; P_.flags = VF_NIGHT;
          fquad_uv(&f, 0.12f, 1.88f, h + 0.75f, h + 1.45f, d0 + 0.03f, 0, w / 8.0f, 1, (w + 1) / 8.0f);
          V3 lp = fp(&f, 1.0f, h + 1.1f, 0.6f);
          addlight(lp.x, lp.y, lp.z, NC[w][0] * 3.0f, NC[w][1] * 3.0f, NC[w][2] * 3.0f, 5.0f, 1);
        } else {
          /* plakat reklamowy z dwiema lampami */
          mb_paint(0xFF3A2A1E, L_WOOD);
          fbox(&f, 0.02f, 1.98f, h + 0.48f, h + 1.72f, d0 + 0.0f, d0 + 0.04f);
          mb_paint(0xFFFFFFFF, L_POSTER1 + (int)(H32(x, z, 101) % 3));
          fquad_uv(&f, 0.08f, 1.92f, h + 0.55f, h + 1.65f, d0 + 0.05f, 0, 0, 1, 1);
          mb_paint(0xFF2A2C30, L_METAL);
          for (int l = 0; l < 2; l++) {
            float sp = 0.5f + l;
            fbox(&f, sp - 0.02f, sp + 0.02f, h + 1.72f, h + 1.75f, d0, d0 + 0.35f);
            mb_paint(0xFFFFE8B0, L_WHITE); P_.emis = 1.0f; P_.flags = VF_NIGHT;
            fbox(&f, sp - 0.07f, sp + 0.07f, h + 1.66f, h + 1.72f, d0 + 0.3f, d0 + 0.38f);
            mb_paint(0xFF2A2C30, L_METAL);
          }
          V3 lp = fp(&f, 1.0f, h + 1.4f, 0.4f);
          addlight(lp.x, lp.y, lp.z, 2.4f, 2.0f, 1.4f, 3.0f, 5);
        }
        break;
      }
    }
}

/* kolejka nadziemna („the L”) nad ulicą: filary na kaflach 'J', stalowe dźwigary, podkłady, szyny, peron */
static void elevated_rail(void) {
  hasRail = 0;
  if (interior) return;
  int minx = 9999, maxx = -1, za = -1, zb = -1;
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++)
      if (tile(x, z) == 'J') {
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (za < 0 || z < za) za = z;
        if (z > zb) zb = z;
      }
  if (maxx < 0 || zb <= za) return;
  hasRail = 1;
  float x0 = minx - 2.0f, x1 = maxx + 2.0f, zc = (za + zb) * 0.5f + 0.5f;
  railX0 = x0; railX1 = x1; railZc = zc;
  const float yb = 2.85f, yd = 3.0f, yt = 3.5f;
  uint32_t steel = 0xFFC8D0C8;
  /* filary z głowicami i cokołami */
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      if (tile(x, z) != 'J') continue;
      float cx = x + 0.5f, cz = z + 0.5f;
      kxc_box(coll, cx, cz, 0.2f, 0.2f, 0, KXC_SOLID | KXC_CAR | KXC_BULLET);
      mb_paint(0xFF8A847A, L_STONE);
      mb_box(&mb, v3(cx - 0.2f, 0.06f, cz - 0.2f), v3(cx + 0.2f, 0.32f, cz + 0.2f));
      mb_paint(steel, L_METAL);
      mb_box(&mb, v3(cx - 0.11f, 0.32f, cz - 0.11f), v3(cx + 0.11f, yb - 0.15f, cz + 0.11f));
      mb_box(&mb, v3(cx - 0.17f, yb - 0.15f, cz - 0.17f), v3(cx + 0.17f, yb, cz + 0.17f));
      /* zastrzały pod belką poprzeczną */
      float dz = cz < zc ? 1 : -1;
      mb_beam(&mb, v3(cx, yb - 0.75f, cz + dz * 0.1f), v3(cx, yb - 0.02f, cz + dz * 0.75f), 0.045f);
      mb_beam(&mb, v3(cx - 0.1f, yb - 0.75f, cz), v3(cx - 0.75f, yb - 0.02f, cz), 0.04f);
      mb_beam(&mb, v3(cx + 0.1f, yb - 0.75f, cz), v3(cx + 0.75f, yb - 0.02f, cz), 0.04f);
      /* belka poprzeczna nad jezdnią */
      if (z == za) mb_box(&mb, v3(cx - 0.12f, yb, zc - 2.2f), v3(cx + 0.12f, yd, zc + 2.2f));
    }
  /* podłużne dźwigary blachownicowe z żebrami */
  for (int s = -1; s <= 1; s += 2) {
    float gz = zc + s * 1.95f;
    mb_paint(steel, L_METAL);
    mb_box(&mb, v3(x0, yd - 0.05f, gz - 0.05f), v3(x1, yt + 0.05f, gz + 0.05f));
    mb_box(&mb, v3(x0, yt + 0.05f, gz - 0.1f), v3(x1, yt + 0.1f, gz + 0.1f));
    mb_box(&mb, v3(x0, yd - 0.1f, gz - 0.1f), v3(x1, yd - 0.05f, gz + 0.1f));
    for (float x = x0 + 0.5f; x < x1; x += 0.8f) mb_box(&mb, v3(x, yd, gz - 0.08f), v3(x + 0.04f, yt + 0.05f, gz + 0.08f));
    /* barierka */
    mb_paint(0xFF3A3C40, L_METAL);
    for (float x = x0 + 0.2f; x < x1; x += 1.0f) mb_box(&mb, v3(x, yt + 0.1f, gz + s * 0.12f - 0.015f), v3(x + 0.03f, yt + 0.6f, gz + s * 0.12f + 0.015f));
    mb_box(&mb, v3(x0, yt + 0.57f, gz + s * 0.12f - 0.02f), v3(x1, yt + 0.6f, gz + s * 0.12f + 0.02f));
  }
  /* pomost: spód i nawierzchnia */
  mb_paint(0xFF6A6E70, L_METAL);
  mb_quad_world(&mb, v3(x0, yd, zc - 1.9f), v3(x1, yd, zc - 1.9f), v3(x1, yd, zc + 1.9f), v3(x0, yd, zc + 1.9f));
  mb_paint(0xFF8A8478, L_GRAVEL);
  mb_quad_world(&mb, v3(x0, yt - 0.02f, zc - 1.9f), v3(x0, yt - 0.02f, zc + 1.9f), v3(x1, yt - 0.02f, zc + 1.9f), v3(x1, yt - 0.02f, zc - 1.9f));
  /* dwa tory: podkłady i szyny */
  for (int tr = -1; tr <= 1; tr += 2) {
    float tz = zc + tr * 0.8f;
    mb_paint(0xFF5A4636, L_WOOD);
    for (float x = x0 + 0.1f; x < x1 - 0.1f; x += 0.32f) mb_box(&mb, v3(x, yt - 0.02f, tz - 0.42f), v3(x + 0.13f, yt + 0.04f, tz + 0.42f));
    mb_paint(0xFF9A9A9A, L_CHROME);
    for (int r = -1; r <= 1; r += 2) mb_box(&mb, v3(x0, yt + 0.04f, tz + r * 0.25f - 0.02f), v3(x1, yt + 0.1f, tz + r * 0.25f + 0.02f));
    /* odbojnice na końcach */
    mb_paint(0xFFB02A20, L_PAINT);
    mb_box(&mb, v3(x0 + 0.05f, yt, tz - 0.35f), v3(x0 + 0.2f, yt + 0.4f, tz + 0.35f));
    mb_box(&mb, v3(x1 - 0.2f, yt, tz - 0.35f), v3(x1 - 0.05f, yt + 0.4f, tz + 0.35f));
  }
  /* lampy pod pomostem */
  for (float x = x0 + 3.0f; x < x1 - 1; x += 6.0f) {
    mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1.0f;
    mb_sphere(&mb, v3(x, yd - 0.12f, zc), 0.07f, 0.07f, 0.07f, 6);
    addlight(x, yd - 0.25f, zc, 1.6f, 1.2f, 0.75f, 4.0f, 0);
  }
  /* stacja: perony boczne z wiatami między przecznicami */
  float sx0 = (x0 + x1) * 0.5f - 3.5f, sx1 = sx0 + 7.0f;
  for (int s = -1; s <= 1; s += 2) {
    float zi = zc + s * 1.38f, zo = zc + s * 2.05f;
    float zmin = fminf(zi, zo), zmax = fmaxf(zi, zo);
    mb_paint(0xFFFFFFFF, L_WOODFLOOR);
    mb_box(&mb, v3(sx0, yt, zmin), v3(sx1, yt + 0.16f, zmax));
    mb_paint(0xFFE8D8A0, L_PAINT);
    mb_box(&mb, v3(sx0, yt + 0.16f, s < 0 ? zmax - 0.06f : zmin), v3(sx1, yt + 0.165f, s < 0 ? zmax : zmin + 0.06f)); /* żółta linia */
    mb_paint(0xFF4A5A4A, L_PAINT);
    for (float x = sx0 + 0.3f; x < sx1; x += 1.6f) mb_box(&mb, v3(x, yt + 0.16f, zo - s * 0.12f - 0.04f), v3(x + 0.08f, yt + 1.35f, zo - s * 0.12f + 0.04f));
    /* dach wiaty */
    mb_paint(0xFF5A3A2A, L_ROOF);
    mb_quad_world(&mb, v3(sx0, yt + 1.45f, zo + s * 0.1f), v3(sx1, yt + 1.45f, zo + s * 0.1f), v3(sx1, yt + 1.3f, zi - s * 0.05f), v3(sx0, yt + 1.3f, zi - s * 0.05f));
    mb_quad_world(&mb, v3(sx1, yt + 1.43f, zo + s * 0.1f), v3(sx0, yt + 1.43f, zo + s * 0.1f), v3(sx0, yt + 1.28f, zi - s * 0.05f), v3(sx1, yt + 1.28f, zi - s * 0.05f));
    mb_paint(0xFF4A5A4A, L_PAINT);
    mb_box(&mb, v3(sx0, yt + 1.28f, fminf(zi, zi - s * 0.05f) - 0.03f), v3(sx1, yt + 1.36f, fmaxf(zi, zi - s * 0.05f) + 0.03f));
    /* tablica z nazwą stacji i lampy */
    mb_paint(0xFFFFFFFF, L_SIGNS); P_.emis = 0.3f; P_.flags = VF_NIGHT;
    {
      float zz = zo - s * 0.07f;
      if (s < 0) mb_quad(&mb, v3(sx0 + 2.5f, yt + 0.85f, zz), v3(sx0 + 4.5f, yt + 0.85f, zz), v3(sx0 + 4.5f, yt + 1.15f, zz), v3(sx0 + 2.5f, yt + 1.15f, zz), 0, 0.875f, 0.5f, 1.0f);
      else mb_quad(&mb, v3(sx0 + 4.5f, yt + 0.85f, zz), v3(sx0 + 2.5f, yt + 0.85f, zz), v3(sx0 + 2.5f, yt + 1.15f, zz), v3(sx0 + 4.5f, yt + 1.15f, zz), 0, 0.875f, 0.5f, 1.0f);
    }
    for (float x = sx0 + 1.0f; x < sx1; x += 2.5f) {
      mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1.0f;
      mb_sphere(&mb, v3(x, yt + 1.22f, (zi + zo) * 0.5f), 0.06f, 0.06f, 0.06f, 6);
      addlight(x, yt + 1.1f, (zi + zo) * 0.5f, 1.8f, 1.4f, 0.85f, 3.2f, 0);
    }
  }
}

/* ---------------------------------------------------------------- budowa */
void city_build(MapDef *m) {
  Mp = m; Mw = m->w; Mh = m->h;
  interior = m->interior;
  tdef_init();
  if (g_render && bigSlot.m == m) {
    cityMesh = bigSlot.far;
    memcpy(chunks, bigSlot.ch, sizeof(Chunk) * bigSlot.nch); nchunks = bigSlot.nch;
    memcpy(clights, bigSlot.l, sizeof(CLight) * bigSlot.nl); nclights = bigSlot.nl;
    memcpy(vents, bigSlot.v, sizeof vents); nvents = bigSlot.nv;
    hasRail = bigSlot.rail; railX0 = bigSlot.rail3[0]; railX1 = bigSlot.rail3[1]; railZc = bigSlot.rail3[2];
    coll = bigSlot.coll;
    memcpy(shops, bigSlot.sh, sizeof(ShopSpot) * bigSlot.nsh); nshops = bigSlot.nsh;
    memcpy(seats, bigSlot.se, sizeof(Seat) * bigSlot.nse); nseats = bigSlot.nse;
    memcpy(dyn, bigSlot.dy, sizeof(DynProp) * bigSlot.ndy); ndyn = bigSlot.ndy;
    curIsBig = 1;
    return;
  }
  nclights = 0;
  neonIdx = 0;
  nshops = 0;
  nseats = 0;
  ndyn = 0;
  coll = kxc_create(Mw, Mh);
  if (!mb.v) mb_init(&mb);
  mb_reset(&mb);
  compute_hdist();
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      int c = tile(x, z);
      const TDef *t = td_c(c);
      float X = (float)x, Z = (float)z;
      switch (t->kind) {
        case K_FLOOR: case K_BB: case K_CAR: case K_PROP:
          floor_tile(x, z, c);
          if (t->kind == K_PROP) prop_tile(x, z, c);
          if (t->kind == K_BB) bb_tile(x, z, c);
          break;
        case K_WATER: {
          mb_paint(0xFF6A8A98, L_WATER); P_.flags = VF_WATER; P_.uvs = 0.35f;
          mb_quad_world(&mb, v3(X, -0.3f, Z), v3(X, -0.3f, Z + 1), v3(X + 1, -0.3f, Z + 1), v3(X + 1, -0.3f, Z));
          for (int k = 0; k < 4; k++) {
            int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
            if (td(nx, nz)->kind == K_WATER || nx < 0 || nz < 0 || nx >= Mw || nz >= Mh) continue;
            mb_paint(0xFF8A847A, L_STONE);
            if (k == 0) mb_quad_world(&mb, v3(X + 1, -0.6f, Z), v3(X + 1, -0.6f, Z + 1), v3(X + 1, 0, Z + 1), v3(X + 1, 0, Z));
            if (k == 1) mb_quad_world(&mb, v3(X, -0.6f, Z + 1), v3(X, -0.6f, Z), v3(X, 0, Z), v3(X, 0, Z + 1));
            if (k == 2) mb_quad_world(&mb, v3(X + 1, -0.6f, Z + 1), v3(X, -0.6f, Z + 1), v3(X, 0, Z + 1), v3(X + 1, 0, Z + 1));
            if (k == 3) mb_quad_world(&mb, v3(X, -0.6f, Z), v3(X + 1, -0.6f, Z), v3(X + 1, 0, Z), v3(X, 0, Z));
          }
          break;
        }
        case K_BLOCK: {
          float h = bheight(x, z);
          for (int k = 0; k < 4; k++) {
            int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
            if (nx < 0 || nz < 0 || nx >= Mw || nz >= Mh) continue;
            const TDef *n = td(nx, nz);
            float nh = n->kind == K_BLOCK ? bheight(nx, nz) : 0;
            if (n->kind == K_BLOCK && (interior || nh >= h)) continue;
            Face f;
            /* krawędź z normalną na zewnątrz bloku; „wzdłuż” tak, by patrząc na ścianę iść w prawo */
            if (k == 0) f = (Face){X + 1, Z + 1, 0, -1, 1, 0};
            else if (k == 1) f = (Face){X, Z, 0, 1, -1, 0};
            else if (k == 2) f = (Face){X, Z + 1, 1, 0, 0, 1};
            else f = (Face){X + 1, Z, -1, 0, 0, -1};
            if (interior) interior_face(&f, c, x, z);
            else exterior_face(&f, c, x, z, h, n->kind == K_BLOCK ? nh : 0);
          }
          if (!interior) {
            /* dach */
            mb_paint(0xFFFFFFFF, L_ROOF);
            mb_quad_world(&mb, v3(X, h, Z), v3(X, h, Z + 1), v3(X + 1, h, Z + 1), v3(X + 1, h, Z));
            uint32_t hh = H32(x, z, 81);
            if (hh % 37 == 0 && isblock(x + 1, z) && isblock(x, z + 1)) model_add(&mb, MD_TANK, X + 1, h, Z + 1, 0, 1.0f, 0);
          }
          break;
        }
      }
    }
  /* schody przeciwpożarowe na wybranych fasadach */
  if (!interior)
    for (int z = 0; z < Mh; z++)
      for (int x = 0; x < Mw; x++) {
        int c = tile(x, z);
        if (c != 'R' && c != 'w') continue;
        uint32_t hh = H32(x, z, 91);
        if (hh % 9) continue;
        for (int k = 2; k < 4; k++) {
          int nx = x, nz = z + (k == 2 ? 1 : -1);
          if (!open_t(nx, nz) || !open_t(nx - 1, nz) || !open_t(nx + 1, nz)) continue;
          if (!isblock(x - 1, z) || !isblock(x + 1, z)) continue;
          Face f = k == 2 ? (Face){(float)x, (float)z + 1, 1, 0, 0, 1} : (Face){(float)x + 1, (float)z, -1, 0, 0, -1};
          fire_escape(&f, bheight(x, z));
        }
      }
  /* światła wnętrz: żyrandole w siatce */
  if (interior)
    for (int z = 1; z < Mh - 1; z++)
      for (int x = 1; x < Mw - 1; x++) {
        if (!isfloor(x, z) || x % 4 != 2 || z % 4 != 2) continue;
        float ch = Mp->ceil;
        int warehouse = Mp->bg[0] == 'm' || td_c(tile(0, 0))->wallL == L_CORRUGATED;
        int ls = Mp->lampStyle ? Mp->lampStyle : warehouse ? 1 : 0;
        float tr = Mp->tint[0] > 0 ? Mp->tint[0] : 1, tg = Mp->tint[1] > 0 ? Mp->tint[1] : 1, tb = Mp->tint[2] > 0 ? Mp->tint[2] : 1;
        float X = x + 0.5f, Z = z + 0.5f;
        if (ls == 0 || ls == 1) model_add(&mb, ls ? MD_CEILLAMP : MD_CHANDELIER, X, ch, Z, 0, 1.0f, 0);
        if (ls == 2) { /* chińskie lampiony: czerwone kule z frędzlami */
          for (int k = -1; k <= 1; k += 2) {
            float lx = X + k * 0.5f;
            mb_paint(0xFF2A1A10, L_METAL); mb_box(&mb, v3(lx - 0.005f, ch - 0.35f, Z - 0.005f), v3(lx + 0.005f, ch, Z + 0.005f));
            mb_paint(0xFFE83A28, L_WHITE); P_.emis = 0.7f; mb_sphere(&mb, v3(lx, ch - 0.45f, Z), 0.11f, 0.13f, 0.11f, 10);
            mb_paint(0xFFE8C048, L_BRASS); mb_box(&mb, v3(lx - 0.03f, ch - 0.6f, Z - 0.03f), v3(lx + 0.03f, ch - 0.57f, Z + 0.03f));
          }
        }
        if (ls == 3) { /* mleczne kule na łańcuszku */
          mb_paint(0xFF2A2C30, L_METAL); mb_box(&mb, v3(X - 0.006f, ch - 0.4f, Z - 0.006f), v3(X + 0.006f, ch, Z + 0.006f));
          mb_paint(0xFFFFF4E0, L_WHITE); P_.emis = 0.9f; mb_sphere(&mb, v3(X, ch - 0.48f, Z), 0.1f, 0.1f, 0.1f, 10);
        }
        float lr = ls == 2 ? 2.4f : 2.0f, lg = ls == 2 ? 0.9f : 1.55f, lb = ls == 2 ? 0.6f : 0.95f;
        addlight(X, ch - 0.6f, Z, lr * tr, lg * tg, lb * tb, 6.5f, 0);
      }
  /* reflektory nad sceną (podłoga 'y' przy ścianie) */
  if (interior)
    for (int z = 1; z < Mh - 1; z++)
      for (int x = 1; x < Mw - 1; x++) {
        if (tile(x, z) != 'y' || !isblock(x, z - 1) || x % 5 != 2) continue;
        int k = (x / 5) % 3;
        float r = k == 1 ? 0.9f : 2.4f, g = k == 1 ? 1.1f : 1.5f, b = k == 1 ? 2.6f : 0.7f;
        addlight(x + 0.5f, Mp->ceil - 0.25f, z + 1.6f, r, g, b, 4.5f, 0);
      }
  cars();
  roof_extras();
  elevated_rail();
  street_furniture();
  steam_vents();
  skyline();
  if (g_render) {
    if (cityMesh.vao && !curIsBig) gm_free(&cityMesh);
    split_chunks();
    cityMesh = gm_upload(&mbFar);
    curIsBig = 0;
    if (Mw * Mh > 4000) {
      if (bigSlot.m && bigSlot.m != m) { gm_free(&bigSlot.far); for (int i = 0; i < bigSlot.nch; i++) gm_free(&bigSlot.ch[i].m); }
      bigSlot.m = m; bigSlot.far = cityMesh;
      memcpy(bigSlot.ch, chunks, sizeof(Chunk) * nchunks); bigSlot.nch = nchunks;
      memcpy(bigSlot.l, clights, sizeof(CLight) * nclights); bigSlot.nl = nclights;
      memcpy(bigSlot.v, vents, sizeof vents); bigSlot.nv = nvents;
      bigSlot.rail = hasRail; bigSlot.rail3[0] = railX0; bigSlot.rail3[1] = railX1; bigSlot.rail3[2] = railZc;
      if (bigSlot.coll && bigSlot.coll != coll) kxc_free(bigSlot.coll);
      bigSlot.coll = coll;
      memcpy(bigSlot.sh, shops, sizeof(ShopSpot) * nshops); bigSlot.nsh = nshops;
      memcpy(bigSlot.se, seats, sizeof(Seat) * nseats); bigSlot.nse = nseats;
      memcpy(bigSlot.dy, dyn, sizeof(DynProp) * ndyn); bigSlot.ndy = ndyn;
      curIsBig = 1;
    }
    if (getenv("KX_STAT")) fprintf(stderr, "miasto: %d wierzchołków, %d kwartałów, %d świateł, %d kolizji\n", mb.n, nchunks, nclights, kxc_count(coll));
  }
  if (coll != bigSlot.coll) { /* mapy małe: poprzedni zestaw kolizji niepotrzebny */
    if (smallColl && smallColl != coll) kxc_free(smallColl);
    smallColl = coll;
  }
  mb_paint(0xFFFFFFFF, L_WHITE);
}

/* ---------------------------------------------------------------- kwartały (rysowanie tylko w zasięgu wzroku) */
static void split_chunks(void) {
  if (!curIsBig) for (int i = 0; i < nchunks; i++) gm_free(&chunks[i].m);
  nchunks = 0;
  if (!mbFar.v) mb_init(&mbFar);
  mb_reset(&mbFar);
  int cw = (Mw + CHS - 1) / CHS, chh = (Mh + CHS - 1) / CHS;
  if (interior || cw * chh > MAXCH || cw * chh <= 1) { mb_append_tf(&mbFar, &mb, m4_identity()); return; }
  static MB parts[MAXCH];
  for (int i = 0; i < cw * chh; i++) { if (!parts[i].v) mb_init(&parts[i]); mb_reset(&parts[i]); }
  for (int t = 0; t + 2 < mb.n; t += 3) {
    Vert *v = &mb.v[t];
    float cx = (v[0].p[0] + v[1].p[0] + v[2].p[0]) / 3, cz = (v[0].p[2] + v[1].p[2] + v[2].p[2]) / 3;
    int ix = (int)floorf(cx / CHS), iz = (int)floorf(cz / CHS);
    MB *dst = (ix < 0 || iz < 0 || ix >= cw || iz >= chh) ? &mbFar : &parts[iz * cw + ix];
    Vert *o = mb_push(dst, 3);
    memcpy(o, v, sizeof(Vert) * 3);
  }
  for (int iz = 0; iz < chh; iz++)
    for (int ix = 0; ix < cw; ix++) {
      MB *p = &parts[iz * cw + ix];
      if (!p->n) continue;
      Chunk *c = &chunks[nchunks++];
      c->m = gm_upload(p);
      /* rzeczywiste granice geometrii kwartału (do odrzucania spoza kadru) */
      float b0[3] = {1e9f, 1e9f, 1e9f}, b1[3] = {-1e9f, -1e9f, -1e9f};
      for (int v = 0; v < p->n; v++)
        for (int a = 0; a < 3; a++) { float q = p->v[v].p[a]; if (q < b0[a]) b0[a] = q; if (q > b1[a]) b1[a] = q; }
      c->x0 = b0[0]; c->y0 = b0[1]; c->z0 = b0[2]; c->x1 = b1[0]; c->y1 = b1[1]; c->z1 = b1[2];
    }
}

/* ---------------------------------------------------------------- rysowanie */
void city_lights(float time) {
  for (int i = 0; i < nclights; i++) {
    CLight *l = &clights[i];
    if (l->kind == 4) continue; /* lampy ostrzegawcze: tylko poświata */
    float dx = l->x - g_camPos.x, dz = l->z - g_camPos.z;
    if (dx * dx + dz * dz > 48.0f * 48.0f) continue;
    float k = 1;
    if (!interior && (l->kind == 1 || l->kind == 3 || l->kind == 5)) { /* latarnie, neony, iluminacje: tylko po zmroku */
      k = g_nightK;
      if (k < 0.02f) continue;
    }
    if (l->kind == 2) k = 0.8f + 0.2f * sinf(time * 11 + l->phase) * sinf(time * 7.3f + l->phase * 2);
    if (l->kind == 1) k = (fmodf(time * 0.37f + l->phase, 9.0f) < 0.12f) ? 0.2f : 1.0f; /* mrugający neon */
    r_light(l->x, l->y, l->z, l->r * k, l->g * k, l->b * k, l->rad);
  }
}
void city_glows(void) {
  for (int i = 0; i < nclights; i++) {
    CLight *l = &clights[i];
    if (l->kind == 3) {
      float nk = interior ? 1.0f : g_nightK;
      if (nk > 0.02f) r_glow(l->x, l->y, l->z, 0.5f, l->r * 0.35f * nk, l->g * 0.35f * nk, l->b * 0.35f * nk);
      if (nk > 0.05f) r_cone(l->x, l->y - 0.08f, l->z, 0.07f, 1.05f, l->y - 0.08f, l->r * 0.75f * nk, l->g * 0.75f * nk, l->b * 0.75f * nk);
    }
    if (l->kind == 1 && (interior || g_nightK > 0.05f)) { float nk = interior ? 1.0f : g_nightK; r_glow(l->x, l->y, l->z, 0.9f, l->r * 0.2f * nk, l->g * 0.2f * nk, l->b * 0.2f * nk); }
    if (l->kind == 4 && fmodf((float)g_time * 0.8f + l->phase, 1.0f) < 0.5f) r_glow(l->x, l->y, l->z, 1.0f + 1.2f * g_nightK, l->r * 0.5f, l->g * 0.5f, l->b * 0.5f);
  }
}
/* para z kanałów: kłęby wznoszące się i znoszone wiatrem */
void city_steam(float time) {
  for (int i = 0; i < nvents; i++) {
    float dx = vents[i][0] - g_camPos.x, dz = vents[i][1] - g_camPos.z;
    if (dx * dx + dz * dz > 45 * 45) continue;
    for (int k = 0; k < 7; k++) {
      float ph = fmodf(time * 0.22f + k / 7.0f + i * 0.37f, 1.0f);
      float y = 0.05f + ph * 2.4f;
      float s = 0.25f + ph * 0.95f;
      float a = 0.32f * (1 - ph) * fminf(1, ph * 6);
      float wx = sinf(time * 0.3f + i) * 0.4f * ph + ph * 0.6f, wz = cosf(time * 0.23f + k) * 0.25f * ph;
      float c = 0.75f - 0.33f * g_nightK;
      r_puff(vents[i][0] + wx, y, vents[i][1] + wz, s, c, c * 0.97f, c * 0.95f, a);
    }
  }
}

void city_draw(void) {
  V3 c = g_camPos;
  float maxD = fminf(85.0f, r_fog_far()); /* za gęstą mgłą i tak nic nie widać */
  /* widoczne kwartały od najbliższego: bliskie ściany zasłaniają dalsze i GPU odrzuca je
   * testem głębi przed kosztownym cieniowaniem (early-Z) */
  static int vis[MAXCH];
  static float vd[MAXCH];
  int nv = 0;
  for (int i = 0; i < nchunks; i++) {
    Chunk *k = &chunks[i];
    float nx = c.x < k->x0 ? k->x0 : c.x > k->x1 ? k->x1 : c.x;
    float nz = c.z < k->z0 ? k->z0 : c.z > k->z1 ? k->z1 : c.z;
    float dx = nx - c.x, dz = nz - c.z, d2 = dx * dx + dz * dz;
    if (d2 > maxD * maxD) continue;
    if (!r_visible_box(k->x0, k->y0, k->z0, k->x1, k->y1, k->z1)) continue; /* poza kadrem */
    int j = nv++;
    while (j > 0 && vd[j - 1] > d2) { vis[j] = vis[j - 1]; vd[j] = vd[j - 1]; j--; }
    vis[j] = i; vd[j] = d2;
  }
  for (int i = 0; i < nv; i++) r_draw(&chunks[vis[i]].m, NULL, 0);
  r_draw(&cityMesh, NULL, 0); /* panorama i reszta: na końcu, zasłonięte piksele odpadają tanio */
}
int city_verts(void) { return cityMesh.n; }
