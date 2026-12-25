/* Kafle map, wnętrza (boazeria, sufity z blachy tłoczonej, meble, lampy) oraz rejestry bieżącej mapy:
 * światła, sklepy, miejsca do siedzenia, ruchome rekwizyty, kolizje. Wnętrze = jedna siatka statyczna;
 * duże miasto rysuje town.c (strumieniowanie kwartałów) i trzyma własny zestaw rejestrów. */
#include "town_int.h"
#include "kx_prof.h"

/* ---------------------------------------------------------------- kafelki */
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
  /* meble mieszkań: kuchnia, zlew, szafa, sofa, fotel, komoda z lustrem, lampa podłogowa, wieszak */
  {'1', K_PROP, L_WOODFLOOR, 0, 0.47f}, {'2', K_PROP, L_WOODFLOOR, 0, 0.45f}, {'3', K_PROP, L_WOODFLOOR, 0, 1.1f}, {'4', K_PROP, L_WOODFLOOR, 0, 0.24f},
  {'5', K_PROP, L_WOODFLOOR, 0, 0.24f}, {'6', K_PROP, L_WOODFLOOR, 0, 0.44f}, {'7', K_BB, L_WOODFLOOR}, {'8', K_BB, L_WOODFLOOR},
  {'K', K_PROP, L_WOODFLOOR, 0, 0.56f}, /* lada sklepowa z gablotą */
  /* duże miasto: jezdnia i chodnik mostu, żwir, plaża, łąka, ziemia, tor, trybuna, budynek, świerk, głaz */
  {'+', K_FLOOR, L_ASPHALT}, {'*', K_FLOOR, L_SIDEWALK}, {'/', K_FLOOR, L_GRAVEL}, {'v', K_FLOOR, L_SAND}, {';', K_FLOOR, L_WILDGRASS},
  {'l', K_FLOOR, L_DIRT}, {'E', K_FLOOR, L_GRAVEL}, {'O', K_BLOCK, L_CONCRETE, L_BRICK}, {'U', K_BLOCK, L_CONCRETE, L_BRICK},
  {'N', K_BB, L_WILDGRASS}, {'^', K_BB, L_WILDGRASS},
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
int tile_kind(int c) { tdef_init(); return c > 0 && c < 128 && tdef[c] ? tdef[c]->kind : K_BLOCK; }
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
uint32_t H32(int a, int b, int c) {
  uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
  return h;
}

/* ---------------------------------------------------------------- rejestry: osobne dla miasta (zostaje w pamięci) i dla wnętrz */
typedef struct { float x, y, z, r, g, b, rad; int kind, tag; float phase; } CLight;
typedef struct { float x, z, nx, nz; int sign; } ShopSpot;
typedef struct { int md; float x, y, z, yaw, scale, mass; V3 he; int body, tag; } DynProp; /* ruchome: przesuwa je fizyka (kx_phys) */
typedef struct { float x, z, yaw, h; } Seat;
#define MAXCL 2400
#define MAXVENT 64
#define MAXSHOP 1200
#define MAXDYN 400
#define MAXSEAT 1200
typedef struct {
  CLight l[MAXCL]; int nl;
  ShopSpot sh[MAXSHOP]; int nsh;
  Seat se[MAXSEAT]; int nse;
  DynProp dy[MAXDYN]; int ndy;
  float ve[MAXVENT][3]; int nve;
  KxColl *co;
} CityReg;
static CityReg regTown, regRoom, *R = &regRoom;
#define clights R->l
#define nclights R->nl
#define shops R->sh
#define nshops R->nsh
#define seats R->se
#define nseats R->nse
#define dyn R->dy
#define ndyn R->ndy
#define coll R->co
static int curTag = -1, physReady;
static GMesh cityMesh;
static MB mb;
static int interior;
KxColl *city_coll(void) { return coll; }
int city_tile(int x, int z) { return Mp ? tile(x, z) : 'x'; }
void city_tag(int tag) { curTag = tag; }

void addlight(float x, float y, float z, float r, float g, float b, float rad, int kind) {
  if (nclights >= MAXCL) return;
  clights[nclights++] = (CLight){x, y, z, r, g, b, rad, kind, curTag, (x * 3.7f + z * 1.3f)};
}
void add_vent(float x, float z) {
  if (R->nve >= MAXVENT) return;
  R->ve[R->nve][0] = x; R->ve[R->nve][1] = z; R->ve[R->nve][2] = (float)curTag; R->nve++;
}
/* kwartał zwolniony: znikają jego światła, studzienki i rekwizyty (razem z bryłami) */
void city_drop_tag(int tag) {
  for (int i = 0; i < nclights;) if (clights[i].tag == tag) clights[i] = clights[--nclights]; else i++;
  for (int i = 0; i < R->nve;) if ((int)R->ve[i][2] == tag) { R->nve--; memcpy(R->ve[i], R->ve[R->nve], sizeof R->ve[0]); } else i++;
  for (int i = 0; i < ndyn;) if (dyn[i].tag == tag) { if (physReady && dyn[i].body >= 0) kxp_remove(dyn[i].body); dyn[i] = dyn[--ndyn]; } else i++;
}

/* ---------------------------------------------------------------- ściany */
/* czworokąt na ścianie: od s0 do s1 wzdłuż, y0..y1, wysunięty o d */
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

void add_dyn(int md, float x, float y, float z, float yaw, float scale, V3 he, float mass) {
  if (ndyn >= MAXDYN) return;
  dyn[ndyn++] = (DynProp){md, x, y, z, yaw, scale, mass, v3(he.x * scale, he.y * scale, he.z * scale), -1, curTag};
}
/* po wczytaniu mapy (nowy świat fizyki): wszystkie bryły od nowa */
void city_phys_begin(void) {
  physReady = 1;
  for (int i = 0; i < ndyn; i++) dyn[i].body = -1;
  city_phys_props();
}
/* bryły dla rekwizytów, które ich jeszcze nie mają (uśpione, budzą się przy uderzeniu) */
void city_phys_props(void) {
  if (!physReady) return;
  for (int i = 0; i < ndyn; i++) {
    DynProp *d = &dyn[i];
    if (d->body >= 0) continue;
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
/* miejsca do siedzenia: krzesła, stołki barowe, ławki, ławy kościelne */
void add_seat(float x, float z, float yaw, float h) { if (nseats < MAXSEAT) seats[nseats++] = (Seat){x, z, yaw, h}; }
int city_seat_at(float px, float pz, float fx, float fz) {
  int best = -1;
  float bd = 1.15f;
  for (int i = 0; i < nseats; i++) {
    float dx = seats[i].x - px, dz = seats[i].z - pz, d = sqrtf(dx * dx + dz * dz);
    int busy = 0; /* ktoś tu już siedzi */
    for (int k = 0; k < W.n && !busy; k++) busy = W.ents[k].atTable && W.ents[k].vis && fabsf(W.ents[k].x - seats[i].x) < 0.3f && fabsf(W.ents[k].z - seats[i].z) < 0.3f;
    if (busy) continue;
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
void add_shop(float x, float z, float nx, float nz, int sign) { if (nshops < MAXSHOP) shops[nshops++] = (ShopSpot){x, z, nx, nz, sign}; }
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
static void door_unit(const Face *f, int wallL, uint32_t wcol) {
  const float s0 = 0.25f, s1 = 0.75f, y1 = 1.05f, dep = 0.1f, ch = Mp->ceil;
  mb_paint(wcol, wallL);
  fquad(f, 0, s0, 0, ch, 0);
  fquad(f, s1, 1, 0, ch, 0);
  fquad(f, s0, s1, y1, ch, 0);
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
}

/* ---------------------------------------------------------------- wnętrza */
static int goodsKind;   /* branża wnętrza: co stoi na regałach */
static int roomWindows; /* wnętrze ma okna na ulicę (nie: piwnice, magazyny, spelunki) */
/* okno w ścianie wnętrza: widok na kamienice naprzeciwko, rama, zasłony albo krata; jasność według pory dnia przy wejściu */
static void room_window(const Face *f, uint32_t h, int barred) {
  float day = 1 - clock_night(H.clock), wet = g_rainK;
  float x0 = barred ? 0.28f : 0.20f, x1 = 1 - x0, y0 = barred ? 0.75f : 0.52f, y1 = barred ? 1.15f : 1.22f;
  /* ulica za szybą: kadr z gry z głębią (MK_DISPLAY), więc przesuwa się, gdy chodzimy po pokoju */
  float k0 = day > 0.35f ? 0.55f + 0.45f * day - 0.25f * wet : 0.75f; int c0 = (int)(255 * k0);
  mb_paint(0xFF000000u | (uint32_t)c0 << 16 | (uint32_t)c0 << 8 | (uint32_t)c0, day > 0.35f ? L_VIEW_DAY : L_VIEW_NIGHT); P_.emis = day > 0.35f ? 0.80f : 0.30f;
  fquad_uv(f, x0, x1, y0, y1, 0.004f, h & 16 ? 1 : 0, 0, h & 16 ? 0 : 1, 1);
  mb_paint(barred ? 0xFF6A6E70 : 0xFFE8E0CE, L_PAINT);
  fbox(f, x0 - 0.045f, x0, y0 - 0.03f, y1 + 0.04f, 0, 0.035f); fbox(f, x1, x1 + 0.045f, y0 - 0.03f, y1 + 0.04f, 0, 0.035f); fbox(f, x0, x1, y1, y1 + 0.04f, 0, 0.035f);
  fbox(f, x0 - 0.07f, x1 + 0.07f, y0 - 0.045f, y0, 0, 0.075f);                                          /* parapet */
  fbox(f, x0, x1, (y0 + y1) * 0.5f - 0.012f, (y0 + y1) * 0.5f + 0.012f, 0, 0.026f); fbox(f, 0.492f, 0.508f, y0, y1, 0, 0.020f); /* okno gilotynowe */
  if (barred) { mb_paint(0xFF24282A, L_METAL); for (int k = 1; k < 6; k++) { float s = x0 + (x1 - x0) * k / 6; fbox(f, s - 0.008f, s + 0.008f, y0, y1, 0.030f, 0.046f); } }
  else {
    static const uint32_t C[4] = {0xFF9A3A34, 0xFF5C7A54, 0xFFC0A060, 0xFF5E7090};
    enum { NU = 19, NV = 9 };
    V3 pt[NU * NV];
    mb_paint(C[(goodsKind * 7 + Mw) & 3], L_CLOTH);
    for (int s = 0; s < 2; s++) { /* zasłony: ciężki materiał w fałdach, zebrany taśmą */
      for (int j = 0; j < NV; j++) {
        float t = (float)j / (NV - 1), y = (y1 + 0.075f) * (1 - t) + 0.05f * t, tie = expf(-(t - 0.60f) * (t - 0.60f) * 26), w = 0.215f * (1 - 0.52f * tie), out = 0.115f;
        for (int i = 0; i < NU; i++) {
          float q = (float)i / (NU - 1), a = q * 6.2832f * 3.5f + (s ? 0.9f : 0) + 0.35f * sinf(t * 5 + q * 7), e = s ? x1 + out - w * (1 - q) : x0 - out + w * q;
          pt[j * NU + i] = fp(f, e, y, 0.047f + (0.013f + 0.007f * t) * sinf(a) * (1 - 0.35f * tie) + 0.010f * tie);
        }
      }
      mb_sheet(&mb, pt, NU, NV, 1.1f, 2.2f, 0);
    }
    for (int j = 0; j < 3; j++) for (int i = 0; i < NU; i++) { /* lambrekin: krótka falbana */
      float q = (float)i / (NU - 1), t = j * 0.5f, sc = 0.5f + 0.5f * cosf(q * 6.2832f * 3);
      pt[j * NU + i] = fp(f, x0 - 0.12f + q * (x1 - x0 + 0.24f), y1 + 0.09f - t * (0.085f + 0.045f * sc), 0.072f + 0.009f * sinf(q * 60) * (0.4f + t));
    }
    mb_sheet(&mb, pt, NU, 3, 2.2f, 0.4f, 0);
    mb_paint(0xFFB08A3A, L_BRASS); for (int s = 0; s < 2; s++) { float e = s ? x1 + 0.115f : x0 - 0.115f, g = s ? -0.105f : 0.105f; fbox(f, e < e + g ? e : e + g, e < e + g ? e + g : e, 0.49f, 0.505f, 0.030f, 0.080f); } /* taśma */
    mb_paint(0xFFB08A3A, L_BRASS); fbox(f, x0 - 0.14f, x1 + 0.14f, y1 + 0.085f, y1 + 0.105f, 0.030f, 0.062f);
  }
  if (day > 0.2f) { V3 p = fp(f, 0.5f, (y0 + y1) * 0.5f, 0.35f); float k = day * (barred ? 0.5f : 1.0f) * (1 - 0.35f * wet); addlight(p.x, p.y, p.z, 1.0f * k, 1.08f * k, 1.15f * k, 3.4f, 0); }
}
static void interior_face(const Face *f, int c, int tx, int tz) {
  float ch = Mp->ceil;
  const TDef *t = td_c(c);
  int wl = t->wallL;
  if (c == 'D') { /* ściana z drzwiami: ten sam materiał i boazeria co ściany obok */
    int wx = (int)f->ux, wz = (int)f->uz, n = 0;
    for (int k = 1; k < 4 && (!n || n == 'D'); k++) { n = isblock(tx - wx * k, tz - wz * k) ? tile_at(tx - wx * k, tz - wz * k) : 0; if (!n || n == 'D') n = isblock(tx + wx * k, tz + wz * k) ? tile_at(tx + wx * k, tz + wz * k) : n; }
    if (!n || n == 'D' || n == 'g' || n == 'z') n = 'Q';
    int nl = td_c(n)->wallL, plain = n == 'M' || n == '#' || n == 'x' || n == 'R' || n == 'w' || n == 'W';
    P_.uvs = 1;
    door_unit(f, plain && nl == L_ROOF ? L_CONCRETE : nl, 0xFFFFFFFF);
    if (plain) return;
    for (int k = 0; k < 2; k++) {
      float a = k ? 0.79f : 0, b = k ? 1 : 0.21f;
      mb_paint(0xFFFFFFFF, L_WAINSCOT); fquad_uv(f, a, b, 0, 0.42f, 0.012f, a, 0, b, 0.5f);
      mb_paint(0xFF3A2414, L_WOOD); fbox(f, a, b, 0.42f, 0.46f, 0, 0.04f); fbox(f, a, b, 0, 0.06f, 0, 0.03f);
    }
    mb_paint(0xFFD8CCB0, L_PLASTER); fbox(f, 0, 1, ch - 0.06f, ch, 0, 0.06f);
    return;
  }
  if (c == 'g') { /* witraż */
    mb_paint(0xFFFFFFFF, L_STONE); fquad(f, 0, 1, 0, ch, 0);
    if (goodsKind == GD_AKTA) { room_window(f, H32(tx, tz, 5), 1); return; } /* komenda: małe okno z kratą */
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
  fquad_uv(f, -0.012f * e0, 1 + 0.012f * e1, 0, 0.42f, 0.012f, 0, 0, 1, 0.5f);
  mb_paint(0xFF3A2414, L_WOOD);
  fbox(f, -0.04f * e0, 1 + 0.04f * e1, 0.42f, 0.46f, 0, 0.04f);
  fbox(f, -0.03f * e0, 1 + 0.03f * e1, 0, 0.06f, 0, 0.03f);
  mb_paint(0xFFFFFFFF, wl); P_.uvs = wl == L_BRICK || wl == L_BRICK_DARK || wl == L_STONE ? 0.62f : 1.5f; /* cegła ma mieć rozmiar cegły */
  fquad(f, 0, 1, 0.46f, ch, 0);
  mb_paint(0xFFD8CCB0, L_PLASTER);
  fbox(f, -0.06f * e0, 1 + 0.06f * e1, ch - 0.06f, ch, 0, 0.06f);
  uint32_t h = H32(tx, tz, (int)(f->nx * 3 + f->nz * 7));
  int ix = tx + (int)f->nx, iz = tz + (int)f->nz, tall = tile_prop_height(tile(ix, iz)) > 0.9f; /* przed ścianą stoi szafa albo regał */
  int outer = tx == 0 || tz == 0 || tx == Mw - 1 || tz == Mh - 1;
  if (roomWindows && outer && !tall && ((tx + tz) & 1) && h % 5 != 1) { room_window(f, h, 0); return; }
  if (!tall && h % 9 < 2 && c != 'Q') { /* obrazy: cztery motywy, każdy w ramie */
    int q = (h >> 5) % 4;
    float u = (q & 1) * 0.5f, v = (q >> 1) * 0.5f, w = q & 1 ? 0.235f : 0.33f, hh = q & 1 ? w / 0.857f : w / 1.299f, yc = 0.93f;
    mb_paint(0xFF3A2818, L_WOOD); fbox(f, 0.5f - w + 0.012f, 0.5f + w - 0.012f, yc - hh + 0.012f, yc + hh - 0.012f, 0, 0.024f);
    mb_paint(0xFFFFFFFF, L_PAINTING); fquad_uv(f, 0.5f - w, 0.5f + w, yc - hh, yc + hh, 0.026f, u + 0.003f, v + 0.003f, u + 0.497f, v + 0.497f);
  } else if (h % 9 == 3) {
    V3 p = fp(f, 0.5f, 0.95f, 0);
    model_add(&mb, MD_SCONCE, p.x, p.y, p.z, atan2f(f->nx, f->nz), 1.0f, 0);
    V3 lp = fp(f, 0.5f, 0.95f, 0.25f);
    addlight(lp.x, lp.y, lp.z, 1.3f, 1.0f, 0.6f, 2.6f, 0);
  }
}

/* ---------------------------------------------------------------- podłoga, rekwizyty */
float world_ground_at(float x, float y, float z) { return Mp && Mp->city ? town_ground(x, y, z) : 0; }
float world_ground(float x, float z) { return world_ground_at(x, -100, z); }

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
  float y = 0;
  mb_paint(0xFFFFFFFF, fl);
  P_.uvs = (fl == L_CHECKER || fl == L_SIDEWALK) ? 0.5f : (fl == L_CARPET) ? 0.75f : 1.0f;
  if (c == 'y') { mb_paint(0xFFE8E0D0, L_CLOTH); y = 0.2f; }
  mb_quad_world(&mb, v3(X, y, Z), v3(X, y, Z + 1), v3(X + 1, y, Z + 1), v3(X + 1, y, Z));
  if (c == 'y') {
    mb_paint(0xFF2A1A14, L_WOOD);
    mb_box(&mb, v3(X, 0, Z), v3(X + 1, 0.2f, Z + 1));
  }
  /* sufit */
  {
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

#define SHELF_TURN 3.14159265f /* modele mebli przyściennych mają front w stronę -z, a yaw pokazuje w głąb pokoju */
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
        model_add(&mb, MD_CHAIR, X + D[k][0] * 0.38f, 0, Z + D[k][1] * 0.38f, cyaw + 3.14159f, 1.0f, 0); /* oparcie modelu jest po stronie +z: na zewnątrz stołu */
        add_seat(X + D[k][0] * 0.4f, Z + D[k][1] * 0.4f, cyaw, 0.26f);
      }
      break;
    }
    case 'h': face_dir_open(x, z, &yaw); model_add(&mb, MD_PEW, X, 0, Z, interior ? 3.14159f : yaw, 1.0f, 0); add_seat(X, Z, interior ? 0.0f : yaw + 3.14159f, 0.25f); break;
    case 'e': face_dir_open(x, z, &yaw); model_add(&mb, MD_BENCH, X, 0.0f, Z, yaw + 3.14159f, 1.0f, 0); kxc_box(coll, X, Z, 0.5f, 0.14f, yaw + 3.14159f, KXC_SOLID); add_seat(X + sinf(yaw) * 0.02f, Z + cosf(yaw) * 0.02f, yaw, 0.25f); break;
    case 'b': {
      face_dir_open(x, z, &yaw);
      model_add(&mb, MD_BAR, X, 0, Z, yaw, 1.0f, 0);
      goods_bar(&mb, goodsKind, h, m4_mul(m4_translate(X, 0.6f, Z), m4_roty(yaw)));
      float fx = sinf(yaw), fz = cosf(yaw);
      if (isfloor((int)floorf(X + fx), (int)floorf(Z + fz)) && h % 2) {
        model_add(&mb, MD_STOOL, X + fx * 0.55f, 0, Z + fz * 0.55f, 0, 1.0f, 0);
        add_seat(X + fx * 0.55f, Z + fz * 0.55f, yaw + 3.14159f, 0.36f);
      }
      break;
    }
    case 'S': face_dir_open(x, z, &yaw); model_add(&mb, MD_SHELF, X - sinf(yaw) * 0.3f, 0, Z - cosf(yaw) * 0.3f, yaw + SHELF_TURN, 1.0f, 0);
      goods_shelf(&mb, goodsKind, h, m4_mul(m4_translate(X - sinf(yaw) * 0.3f, 0, Z - cosf(yaw) * 0.3f), m4_roty(yaw + SHELF_TURN))); break;
    case 'u': face_dir_open(x, z, &yaw); model_add(&mb, MD_BOOKCASE, X - sinf(yaw) * 0.32f, 0, Z - cosf(yaw) * 0.32f, yaw + SHELF_TURN, 1.0f, 0);
      goods_shelf(&mb, goods_bookcase(Mp->id, goodsKind), h + 9, m4_mul(m4_translate(X - sinf(yaw) * 0.32f, 0, Z - cosf(yaw) * 0.32f), m4_roty(yaw + SHELF_TURN))); break;
    case 'P': face_dir_open(x, z, &yaw); model_add(&mb, MD_PIANO, X - sinf(yaw) * 0.2f, 0, Z - cosf(yaw) * 0.2f, yaw + SHELF_TURN, 1.0f, 0); break;
    case 'd': face_dir_open(x, z, &yaw); model_add(&mb, MD_DESK, X, 0, Z, yaw + 3.14159f, 1.0f, 0); break;
    case 'f':
      face_dir_open(x, z, &yaw);
      model_add(&mb, MD_FIREPLACE, X - sinf(yaw) * 0.3f, 0, Z - cosf(yaw) * 0.3f, yaw + SHELF_TURN, 1.0f, 0);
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
      float cyaw = along ? SHELF_TURN : 1.5708f;
      mb_paint(0xFFA87850, L_WOOD_LIGHT);
      mb_rbox(&mb, v3(X - (along ? 0.5f : 0.3f), 0, Z - (along ? 0.3f : 0.5f)), v3(X + (along ? 0.5f : 0.3f), 0.5f, Z + (along ? 0.3f : 0.5f)), 0.01f);
      mb_paint(0xFF2A1A10, L_WOOD);
      mb_box(&mb, v3(X - (along ? 0.5f : 0.32f), 0.5f, Z - (along ? 0.32f : 0.5f)), v3(X + (along ? 0.5f : 0.32f), 0.53f, Z + (along ? 0.32f : 0.5f)));
      /* towar w gablocie: kolorowe pudełka i słoiki */
      goods_counter(&mb, goodsKind, h, m4_mul(m4_translate(X, 0.53f, Z), m4_roty(cyaw)));
      mb_paint(0xFFBFD8E0, L_WINDOW); P_.flags = VF_WATER; /* szkło gabloty: lustrzane */
      if (along) mb_quad_world(&mb, v3(X - 0.5f, 0.68f, Z - 0.3f), v3(X - 0.5f, 0.68f, Z + 0.3f), v3(X + 0.5f, 0.68f, Z + 0.3f), v3(X + 0.5f, 0.68f, Z - 0.3f));
      else mb_quad_world(&mb, v3(X - 0.3f, 0.68f, Z - 0.5f), v3(X - 0.3f, 0.68f, Z + 0.5f), v3(X + 0.3f, 0.68f, Z + 0.5f), v3(X + 0.3f, 0.68f, Z - 0.5f));
      (void)cyaw;
      if (h % 4 == 0) model_add(&mb, MD_PHONE, X + 0.2f, 0.53f, Z, yaw, 0.5f, 0); /* kasa/telefon */
      break;
    }
    case '1': case '2': case '3': case '4': case '5': case '6': { /* meble mieszkań: plecami do ściany */
      static const struct { int md; float back, h; } FM[6] = {{MD_STOVE, 0.31f, 0}, {MD_SINK, 0.32f, 0}, {MD_WARDROBE, 0.33f, 0}, {MD_COUCH, 0.24f, 0.21f}, {MD_ARMCHAIR, 0.20f, 0.21f}, {MD_DRESSER, 0.33f, 0}};
      int q = c - '1';
      face_dir_open(x, z, &yaw);
      float fx = sinf(yaw), fz = cosf(yaw), px = X - fx * FM[q].back, pz = Z - fz * FM[q].back;
      if (c == '5' && h % 2) yaw += ((h >> 4) % 2 ? 0.35f : -0.35f);
      model_add(&mb, FM[q].md, px, 0, pz, yaw + SHELF_TURN, 1.0f, 0);
      if (c == '4') { add_seat(px + fz * 0.19f + fx * 0.05f, pz - fx * 0.19f + fz * 0.05f, yaw, FM[q].h); add_seat(px - fz * 0.19f + fx * 0.05f, pz + fx * 0.19f + fz * 0.05f, yaw, FM[q].h); }
      if (c == '5') add_seat(px + fx * 0.05f, pz + fz * 0.05f, yaw, FM[q].h);
      if (c == '1') addlight(px + fx * 0.3f, 0.62f, pz + fz * 0.3f, 0.5f, 0.35f, 0.2f, 1.6f, 2);
      break;
    }
    case 'm':
      if (goodsKind == GD_AKTA) { face_dir_open(x, z, &yaw); model_add(&mb, MD_CABINET, X - sinf(yaw) * 0.28f, 0, Z - cosf(yaw) * 0.28f, yaw + SHELF_TURN, 1.0f, 0); break; }
      model_add(&mb, MD_MACHINE, X, 0, Z, (h % 4) * 1.57f, 1.0f, 0); break;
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
  else if (c == '7') { /* lampa podłogowa */
    kxc_circle(coll, X, Z, 0.12f, KXC_SOLID);
    model_add(&mb, MD_FLOORLAMP, X, 0, Z, 0, 1.0f, 0);
    addlight(X, 0.95f, Z, 1.7f, 1.15f, 0.62f, 3.4f, 0);
  } else if (c == '8') { kxc_circle(coll, X, Z, 0.15f, KXC_SOLID); model_add(&mb, MD_COATRACK, X, 0, Z, (x * 5 + z) * 0.7f, 1.0f, 0); }
  else if (c == 'L') { /* lampa stojąca */
    kxc_circle(coll, X, Z, 0.22f, KXC_SOLID);
    model_add(&mb, MD_PLANT, X, 0, Z, 0, 1.0f, 0);
    addlight(X, 1.2f, Z, 1.8f, 1.4f, 0.9f, 4, 0);
  }
}

/* ---------------------------------------------------------------- budowa */
/* minęło kilka godzin (sen): widok i światło w oknach wnętrza od nowa; tylko gdy nie ma w nim ruchomych brył */
void city_relight(void) { if (Mp && !Mp->city && ndyn == 0 && roomWindows) city_build(Mp); }
void city_build(MapDef *m) {
  Mp = m; Mw = m->w; Mh = m->h;
  interior = m->interior;
  goodsKind = goods_kind(m->id);
  {
    static const char *NOWIN[] = {"melina", "kasyno", "klub", "archiwum", "browar", "hala", "huta", "op_magazyn", "op_ulica", "kosciol", "bukmacher", "warsztat"};
    roomWindows = 1;
    for (unsigned i = 0; i < sizeof NOWIN / sizeof *NOWIN; i++) if (!strcmp(NOWIN[i], m->id)) roomWindows = 0;
  }
  physReady = 0;
  tdef_init();
  if (m->city) { /* miasto: budowane raz, potem tylko strumieniowane */
    R = &regTown;
    if (!coll) coll = kxc_create(Mw, Mh);
    town_build(m, coll);
    return;
  }
  R = &regRoom;
  nclights = nshops = nseats = ndyn = 0;
  R->nve = 0;
  curTag = -1;
  if (coll) kxc_free(coll);
  coll = kxc_create(Mw, Mh);
  if (!mb.v) mb_init(&mb);
  mb_reset(&mb);
  for (int z = 0; z < Mh; z++)
    for (int x = 0; x < Mw; x++) {
      int c = tile(x, z);
      const TDef *t = td_c(c);
      float X = (float)x, Z = (float)z;
      if (t->kind != K_BLOCK) {
        floor_tile(x, z, c);
        if (t->kind == K_PROP) prop_tile(x, z, c);
        if (t->kind == K_BB) bb_tile(x, z, c);
        continue;
      }
      for (int k = 0; k < 4; k++) {
        int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
        if (nx < 0 || nz < 0 || nx >= Mw || nz >= Mh || td(nx, nz)->kind == K_BLOCK) continue;
        Face f; /* krawędź z normalną na zewnątrz bloku; „wzdłuż” tak, by patrząc na ścianę iść w prawo */
        if (k == 0) f = (Face){X + 1, Z + 1, 0, -1, 1, 0};
        else if (k == 1) f = (Face){X, Z, 0, 1, -1, 0};
        else if (k == 2) f = (Face){X, Z + 1, 1, 0, 0, 1};
        else f = (Face){X + 1, Z, -1, 0, 0, -1};
        interior_face(&f, c, x, z);
      }
    }
  /* światła wnętrz: żyrandole w siatce */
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
    for (int z = 1; z < Mh - 1; z++)
      for (int x = 1; x < Mw - 1; x++) {
        if (tile(x, z) != 'y' || !isblock(x, z - 1) || x % 5 != 2) continue;
        int k = (x / 5) % 3;
        float r = k == 1 ? 0.9f : 2.4f, g = k == 1 ? 1.1f : 1.5f, b = k == 1 ? 2.6f : 0.7f;
        addlight(x + 0.5f, Mp->ceil - 0.25f, z + 1.6f, r, g, b, 4.5f, 0);
      }
  if (g_render) {
    if (cityMesh.vao) gm_free(&cityMesh);
    double t0 = kx_time_now();
    cityMesh = gm_upload(&mb);
    if (KX_ENV("KX_MESHSTAT")) printf("[siatka] %-14s trójkąty %6d, wierzchołki %6d, światła %d, wysłanie %.1f ms\n", Mp->id, mb.n / 3, cityMesh.n, nclights, (kx_time_now() - t0) * 1000);
  }
  mb_paint(0xFFFFFFFF, L_WHITE);
}
void city_stream(float x, float z, int sync) { if (Mp && Mp->city) town_stream(x, z, sync); }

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
  for (int i = 0; i < R->nve; i++) {
    float dx = R->ve[i][0] - g_camPos.x, dz = R->ve[i][1] - g_camPos.z;
    if (dx * dx + dz * dz > 45 * 45) continue;
    for (int k = 0; k < 7; k++) {
      float ph = fmodf(time * 0.22f + k / 7.0f + i * 0.37f, 1.0f);
      float y = 0.05f + ph * 2.4f;
      float s = 0.25f + ph * 0.95f;
      float a = 0.32f * (1 - ph) * fminf(1, ph * 6);
      float wx = sinf(time * 0.3f + i) * 0.4f * ph + ph * 0.6f, wz = cosf(time * 0.23f + k) * 0.25f * ph;
      float c = 0.75f - 0.33f * g_nightK;
      r_puff(R->ve[i][0] + wx, y, R->ve[i][1] + wz, s, c, c * 0.97f, c * 0.95f, a);
    }
  }
}

void city_draw(void) {
  if (Mp && Mp->city) town_draw(fminf(400.0f, r_fog_far())); /* za gęstą mgłą i tak nic nie widać */
  else r_draw(&cityMesh, NULL, 0);
}
