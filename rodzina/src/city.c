/* Kafle map, wnętrza (boazeria, sufity z blachy tłoczonej, meble, lampy) oraz rejestry bieżącej mapy:
 * światła, sklepy, miejsca do siedzenia, ruchome rekwizyty, kolizje. Wnętrze = jedna siatka statyczna;
 * duże miasto rysuje town.c (strumieniowanie kwartałów) i trzyma własny zestaw rejestrów. */
#include "town_int.h"
#include "miasto.h"
#include "statek.h"
#include "kx_prof.h"

/* ---------------------------------------------------------------- kafelki */
typedef struct { int c; int kind; int floorL; int wallL; float h; } TDef;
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
  {'{', K_FLOOR, L_WILDGRASS}, {'}', K_FLOOR, L_DIRT}, {'(', K_FLOOR, L_WILDGRASS}, /* ściółka, orne pole, zboże (nowe miasto) */
};
#define NTD ((int)(sizeof(TD) / sizeof(TD[0])))
static const TDef *tdef[256];
static TDef drdef[DR_COUNT - DR_FIRST]; /* meble dekoratora (wnetrze.c) */
static void tdef_init(void) {
  static int done;
  if (done) return;
  done = 1;
  for (int i = 0; i < NTD; i++) tdef[TD[i].c] = &TD[i];
  for (int i = 0; i < DR_COUNT - DR_FIRST; i++) { drdef[i] = (TDef){DR_FIRST + i, K_PROP, L_WOODFLOOR, 0, dress_def(DR_FIRST + i)->h}; tdef[DR_FIRST + i] = &drdef[i]; }
  drdef[DR_LIFT - DR_FIRST].kind = K_BLOCK; drdef[DR_LIFT - DR_FIRST].wallL = L_PLASTER;
}
int tile_valid(int c) { tdef_init(); return c > 0 && c < 256 && tdef[c] != NULL; }
int tile_solid(int c) { tdef_init(); if (c <= 0 || c >= 256 || !tdef[c]) return 1; return tdef[c]->kind != K_FLOOR; }
/* meble pod ścianą blokują dokładnie swoim obrysem (solid_model), a nie całym kaflem: można do nich podejść */
static int tile_exact(int c) { return (c > DR_FILL && c != DR_LIFT) || (c >= '1' && c <= '6') || c == 'S' || c == 'u' || c == 'f' || c == 'P' || c == 'e'; }
/* dla ruchu postaci: latarnie, drzewa, filary, rośliny i ławki mają dokładne kształty w siatce kolizji */
int tile_move_solid(int c) {
  tdef_init();
  if (c <= 0 || c >= 256 || !tdef[c]) return 1;
  if (c == 'U' && town_wide()) return 0; /* nowe miasto: domy stoją dowolnie obrócone, ich ściany są w siatce kolizji */
  int k = tdef[c]->kind;
  return k != K_FLOOR && k != K_BB && c != 'X' && c != 'k' && !tile_exact(c); /* skrzynie i beczki są ruchome (fizyka) */
}
int tile_kind(int c) { tdef_init(); return c > 0 && c < 256 && tdef[c] ? tdef[c]->kind : K_BLOCK; }
static const TDef *td_c(int c) { tdef_init(); return (c > 0 && c < 256 && tdef[c]) ? tdef[c] : tdef['x']; }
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
static int tile(int x, int z) { return (x < 0 || z < 0 || x >= Mw || z >= Mh) ? 'x' : TL(Mp, x, z); }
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
#define MAXCL 6000
#define MAXVENT 64
#define MAXSHOP 1200
#define MAXDYN 400
#define MAXSEAT 1200
#define MAXDOOR 900
typedef struct {
  CLight l[MAXCL]; int nl;
  ShopSpot sh[MAXSHOP]; int nsh;
  Seat se[MAXSEAT]; int nse;
  DynProp dy[MAXDYN]; int ndy;
  float ve[MAXVENT][3]; int nve;
  DoorSpot dr[MAXDOOR]; int ndr;
  KxColl *co;
} CityReg;
/* pomieszczenie zbudowane w pamięci: jedno bieżące, drugie po drugiej stronie otwartych drzwi (przejscie.c) */
typedef struct {
  MapDef *m; GMesh mesh, glass; /* glass: szyby gablot (przezroczyste) */ KxTris *tri, *triG;
  CityReg reg;
  struct { float x, z, yaw; } bed[12]; int nbed;
  int goods;   /* branża wnętrza: co stoi na regałach */
  int windows; /* wnętrze ma okna na ulicę (nie: piwnice, magazyny, spelunki) */
  M4 pose[MAXDYN]; int posed; /* city_freeze: gdzie stały ruchome rzeczy, gdy gracz wychodził */
} Room;
static Room rooms[2], *RM = &rooms[0];
static CityReg regTown, *R = &rooms[0].reg;
#define clights R->l
#define nclights R->nl
#define shops R->sh
#define nshops R->nsh
#define seats R->se
#define nseats R->nse
#define dyn R->dy
#define ndyn R->ndy
#define coll R->co
static int curTag = -1, physReady; static unsigned lampGen = 1; /* zmienia się z każdą zmianą spisu świateł */
void city_lamps_dirty(void) { lampGen++; }
static MB mb, mbg;
static int interior;
#define ROOM_K 1.5f /* ile razy kafel pomieszczenia jest większy niż metry świata */
#define DOOR_S0 0.15f /* otwór drzwi w kaflu 'D': 0,89 m szerokości */
#define DOOR_S1 0.85f
#define DOOR_H 1.05f
#define DOOR_REC 0.1f
KxColl *city_coll(void) { return coll; }
int city_tile(int x, int z) { return Mp ? tile(x, z) : 'x'; }
void city_tag(int tag) { curTag = tag; }
int city_tag_now(void) { return curTag; }

/* Układ, w którym budowniczy podaje położenia (dom stojący pod kątem): wszystkie wpisy przechodzą przez niego. */
static struct { int on; float x, y, z, c, s, yaw, kx, kz, ox, oz; } Fr;
void city_frame(float x, float y, float z, float yaw, float kx, float kz, float ox, float oz) { Fr.on = kx > 0; Fr.x = x; Fr.y = y; Fr.z = z; Fr.yaw = yaw; Fr.c = cosf(yaw); Fr.s = sinf(yaw); Fr.kx = kx; Fr.kz = kz; Fr.ox = ox; Fr.oz = oz; }
static void fr_pt(float *x, float *y, float *z) { if (!Fr.on) return; float a = (*x - Fr.ox) * Fr.kx, b = (*z - Fr.oz) * Fr.kz; *x = Fr.x + a * Fr.c + b * Fr.s; *z = Fr.z - a * Fr.s + b * Fr.c; if (y) *y += Fr.y; }
static void fr_dir(float *x, float *z) { if (!Fr.on) return; float a = *x, b = *z; *x = a * Fr.c + b * Fr.s; *z = -a * Fr.s + b * Fr.c; }
void addlight(float x, float y, float z, float r, float g, float b, float rad, int kind) {
  if (nclights >= MAXCL || curTag == TAG_MESHONLY) return;
  int far = curTag >= 0 && curTag >> 24; if (far && kind == 2) return; /* komórki poziomu 1 trzymają latarnie, neony i witryny, pełny szczegół ogień */
  if (curTag >= 0 && !far && kind != 2 && Mp && Mp->city && Mi) return;
  fr_pt(&x, &y, &z); lampGen++;
  clights[nclights++] = (CLight){x, y, z, r, g, b, rad, kind, curTag, kind == 1 ? 0 : (x * 3.7f + z * 1.3f)};
}
void addneon(float x, float y, float z, float r, float g, float b, float rad, float phase) { int n = nclights; addlight(x, y, z, r, g, b, rad, 1); if (nclights > n) clights[n].phase = phase; } /* phase > 0: rurka przygasa seriami, tak samo jak trójkąty z VF_BLINK */
void add_vent(float x, float z) {
  if (R->nve >= MAXVENT || curTag == TAG_MESHONLY || (curTag >= 0 && curTag >> 24)) return;
  fr_pt(&x, NULL, &z);
  R->ve[R->nve][0] = x; R->ve[R->nve][1] = z; R->ve[R->nve][2] = (float)curTag; R->nve++;
}
void city_light_off(float x, float z) { lampGen++; for (int i = 0; i < nclights;) if (fabsf(clights[i].x - x) + fabsf(clights[i].z - z) < 0.05f) clights[i] = clights[--nclights]; else i++; }
/* kwartał zwolniony: znikają jego światła, studzienki i rekwizyty (razem z bryłami) */
void city_drop_tag(int tag) {
  lampGen++;
  for (int i = 0; i < nclights;) if (clights[i].tag == tag) clights[i] = clights[--nclights]; else i++;
  for (int i = 0; i < R->nve;) if ((int)R->ve[i][2] == tag) { R->nve--; memcpy(R->ve[i], R->ve[R->nve], sizeof R->ve[0]); } else i++;
  for (int i = 0; i < R->ndr;) if (R->dr[i].tag == tag) R->dr[i] = R->dr[--R->ndr]; else i++;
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
  if (ndyn >= MAXDYN || curTag == TAG_MESHONLY || (curTag >= 0 && curTag >> 24)) return;
  fr_pt(&x, &y, &z); if (Fr.on) yaw += Fr.yaw;
  dyn[ndyn++] = (DynProp){md, x, y, z, yaw, scale, mass, v3(he.x * scale * g_spaceK, he.y * scale, he.z * scale * g_spaceK), -1, curTag};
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
    if (g_spaceK != 1) m = m4_mul(m4_translate(b->p.x, b->p.y, b->p.z), m4_mul(r_space(), m4_mul(m4_translate(-b->p.x, -b->p.y, -b->p.z), m)));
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
void add_seat(float x, float z, float yaw, float h) { fr_pt(&x, NULL, &z); if (Fr.on) yaw += Fr.yaw; if (nseats < MAXSEAT) seats[nseats++] = (Seat){x, z, yaw, h}; }
int city_seat_at(float px, float pz, float fx, float fz) {
  int best = -1;
  float bd = 1.15f;
  for (int i = 0; i < nseats; i++) {
    float dx = seats[i].x - px, dz = seats[i].z - pz, d = sqrtf(dx * dx + dz * dz);
    int busy = 0; /* ktoś tu już siedzi */
    for (int k = 0; k < W.n && !busy; k++) busy = W.ents[k].atTable && W.ents[k].vis && fabsf(W.ents[k].x - seats[i].x) < 0.3f && fabsf(W.ents[k].z - seats[i].z) < 0.3f;
    if (busy || (!interior && brk_gone(seats[i].x, seats[i].z))) continue;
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
int city_bed_near(float x, float z, float *bx, float *bz, float *yaw, float *h) { /* środek materaca i kierunek od wezgłowia */
  for (int i = 0; i < RM->nbed; i++) if (fabsf(RM->bed[i].x - x) < 1.1f && fabsf(RM->bed[i].z - z) < 1.1f) { *bx = RM->bed[i].x; *bz = RM->bed[i].z; *yaw = RM->bed[i].yaw; *h = 0.262f; return 1; }
  return 0;
}
int city_seat_near(float x, float z, float r) { /* najbliższe wolne siedzenie */
  int best = -1; float bd = r * r;
  for (int i = 0; i < nseats; i++) {
    float dx = seats[i].x - x, dz = seats[i].z - z, d = dx * dx + dz * dz; int busy = 0;
    for (int k = 0; k < W.n && !busy; k++) busy = W.ents[k].atTable && fabsf(W.ents[k].x - seats[i].x) < 0.3f && fabsf(W.ents[k].z - seats[i].z) < 0.3f;
    if (!busy && d < bd && (interior || !brk_gone(seats[i].x, seats[i].z))) { bd = d; best = i; }
  }
  return best;
}
/* drzwi na fasadach (tylko w kwartałach wczytanych szczegółowo): skrzydło, które można naprawdę otworzyć */
void add_door(const Face *f, float s0, float s1, float y0, float y1, float d, uint32_t col, int flip) {
  if (curTag < 0 || curTag >> 24 || R->ndr >= MAXDOOR) return;
  V3 c = fp(f, (s0 + s1) * 0.5f, y0, d); float nx = f->nx, nz = f->nz; fr_pt(&c.x, &c.y, &c.z); fr_dir(&nx, &nz);
  R->dr[R->ndr++] = (DoorSpot){c.x, c.y, c.z, nx, nz, (s1 - s0) * 0.5f, y1 - y0, fmaxf(0, -d), col, flip, curTag};
}
int city_door_near(float x, float z, float r, DoorSpot *o) { /* najbliższe drzwi od ulicy, przed którymi leży punkt */
  int best = -1; float bd = r * r;
  for (int i = 0; i < regTown.ndr; i++) {
    const DoorSpot *q = &regTown.dr[i]; float dx = x - q->x, dz = z - q->z, d = dx * dx + dz * dz;
    if (d < bd && dx * q->nx + dz * q->nz > 0.05f) { bd = d; best = i; }
  }
  if (best >= 0) *o = regTown.dr[best];
  return best >= 0;
}
int city_room_door(const MapDef *m, int tx, int tz, int dx, int dz, DoorSpot *o) { /* drzwi pokoju w kaflu 'D', od strony kafla (tx+dx, tz+dz) */
  if (tx < 0 || tz < 0 || tx >= m->w || tz >= m->h || TL(m, tx, tz) != 'D') return 0;
  float d = 0.5f - DOOR_REC * ROOM_K;
  *o = (DoorSpot){tx + 0.5f + dx * d, 0, tz + 0.5f + dz * d, (float)dx, (float)dz, (DOOR_S1 - DOOR_S0) * 0.5f / ROOM_K, DOOR_H, DOOR_REC, 0xFFFFFFFF, 0, 0};
  return 1;
}
/* witryny z szyldem = sklepy, do których można podejść i coś kupić */
void add_shop(float x, float z, float nx, float nz, int sign) { fr_pt(&x, NULL, &z); fr_dir(&nx, &nz); if (nshops < MAXSHOP) shops[nshops++] = (ShopSpot){x, z, nx, nz, sign}; }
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
  const float s0 = DOOR_S0, s1 = DOOR_S1, y1 = DOOR_H, dep = DOOR_REC, ch = Mp->ceil;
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
static void furn(int md, float x, float y, float z, float yaw); /* mebel w skali pomieszczenia */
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
  else if (room_theme(Mp) != TH_STAIRS) {
    static const uint32_t C[4] = {0xFF9A3A34, 0xFF5C7A54, 0xFFC0A060, 0xFF5E7090};
    enum { NU = 19, NV = 9 };
    V3 pt[NU * NV];
    mb_paint(C[room_style(Mp)->curtain & 3], L_CLOTH);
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
/* dolna część ściany: boazeria, kafelki, olejna albo marmur */
static void wainscot(const Face *f, const RoomStyle *rs, float a, float b) {
  static const int WL[4] = {L_WAINSCOT, L_TILE_WHITE, L_PAINT, L_MARBLE};
  mb_paint(rs->wainC, WL[rs->wain & 3]);
  if (rs->wain == 0) { fquad_uv(f, a, b, 0, 0.42f, 0.012f, a, 0, b, 0.5f); return; }
  P_.uvs = rs->wain == 1 ? 1.4f : 1.0f; fquad(f, a, b, 0, 0.42f, 0.012f);
  if (rs->wain == 2) { mb_paint(rs->railC, L_PAINT); fbox(f, 0.485f, 0.515f, 0.06f, 0.42f, 0.012f, 0.020f); }
}
/* winda: marmurowe odrzwia, mosiężna krata harmonijkowa, za nią kabina, nad drzwiami półkole ze wskazówką piętra */
static void lift_face(const Face *f, const RoomStyle *rs, float ch) {
  mb_paint(rs->wall ? rs->wallC : 0xFFFFFFFF, rs->wall ? rs->wall : L_PLASTER); P_.uvs = 1.5f; fquad(f, 0, 0.10f, 0, ch, 0); fquad(f, 0.90f, 1, 0, ch, 0); fquad(f, 0.10f, 0.90f, 1.30f, ch, 0);
  mb_paint(0xFF6A5A48, L_WOOD); fquad(f, 0.18f, 0.82f, 0, 1.10f, -0.42f); mb_paint(0xFFE8C98A, L_WOOD_LIGHT); P_.emis = 0.25f; fquad(f, 0.24f, 0.76f, 0.50f, 1.02f, -0.415f);
  mb_paint(0xFF3A2A1C, L_WOOD); mb_quad_world(&mb, fp(f, 0.18f, 0, 0), fp(f, 0.18f, 0, -0.42f), fp(f, 0.18f, 1.1f, -0.42f), fp(f, 0.18f, 1.1f, 0)); mb_quad_world(&mb, fp(f, 0.82f, 0, -0.42f), fp(f, 0.82f, 0, 0), fp(f, 0.82f, 1.1f, 0), fp(f, 0.82f, 1.1f, -0.42f));
  mb_quad_world(&mb, fp(f, 0.18f, 0, 0), fp(f, 0.82f, 0, 0), fp(f, 0.82f, 0, -0.42f), fp(f, 0.18f, 0, -0.42f));
  mb_paint(0xFFD8CCB8, L_MARBLE); fbox(f, 0.10f, 0.18f, 0, 1.20f, 0, 0.035f); fbox(f, 0.82f, 0.90f, 0, 1.20f, 0, 0.035f); fbox(f, 0.10f, 0.90f, 1.10f, 1.20f, 0, 0.045f);
  mb_paint(0xFFC09A48, L_BRASS);
  for (int k = 0; k <= 8; k++) fbox(f, 0.18f + k * 0.08f - 0.004f, 0.18f + k * 0.08f + 0.004f, 0.01f, 1.10f, -0.022f, -0.010f);
  for (int k = 0; k < 8; k++) for (int j = 0; j < 7; j++) { float a = 0.18f + k * 0.08f, y = 0.05f + j * 0.15f; int up = (k + j) & 1; mb_beam(&mb, fp(f, a, up ? y : y + 0.15f, -0.016f), fp(f, a + 0.08f, up ? y + 0.15f : y, -0.016f), 0.0032f); }
  mb_beam(&mb, fp(f, 0.5f, 1.215f, 0.03f), fp(f, 0.62f, 1.275f, 0.03f), 0.005f);
  for (int k = 0; k <= 10; k++) { float a = PI_F * k / 10; V3 p = fp(f, 0.5f + cosf(a) * 0.17f, 1.21f + sinf(a) * 0.075f, 0.02f); mb_sphere(&mb, p, 0.008f, 0.008f, 0.008f, 6); }
  { V3 p = fp(f, 0.5f, 0.95f, -0.2f); addlight(p.x, p.y, p.z, 1.1f, 0.85f, 0.5f, 1.8f, 0); }
}
static void interior_face(const Face *f, int c, int tx, int tz) {
  float ch = Mp->ceil;
  const TDef *t = td_c(c);
  int wl = t->wallL;
  const RoomStyle *rs = room_style(Mp);
  int styled = c == 'i' || c == 'j' || c == 'Q'; /* tapeta z mapy ustępuje stylowi lokalu */
  if (c == 'D') { /* ściana z drzwiami: ten sam materiał i boazeria co ściany obok */
    int wx = (int)f->ux, wz = (int)f->uz, n = 0;
    for (int k = 1; k < 4 && (!n || n == 'D'); k++) { n = isblock(tx - wx * k, tz - wz * k) ? tile_at(tx - wx * k, tz - wz * k) : 0; if (!n || n == 'D') n = isblock(tx + wx * k, tz + wz * k) ? tile_at(tx + wx * k, tz + wz * k) : n; }
    if (!n || n == 'D' || n == 'g' || n == 'z') n = 'Q';
    int nl = td_c(n)->wallL, plain = n == 'M' || n == '#' || n == 'x' || ((n == 'R' || n == 'w' || n == 'W') && !room_brick(Mp, n));
    P_.uvs = 1;
    int ns = (n == 'i' || n == 'j' || n == 'Q' || (room_theme(Mp) == TH_BAKERY && !plain)) && rs->wall;
    door_unit(f, plain && nl == L_ROOF ? L_CONCRETE : ns ? rs->wall : nl, ns ? rs->wallC : 0xFFFFFFFF);
    if (plain) return;
    for (int k = 0; k < 2; k++) {
      float a = k ? DOOR_S1 + 0.04f : 0, b = k ? 1 : DOOR_S0 - 0.04f;
      wainscot(f, rs, a, b);
      mb_paint(rs->railC, rs->wain ? L_PAINT : L_WOOD); fbox(f, a, b, 0.42f, 0.46f, 0, 0.04f); fbox(f, a, b, 0, 0.06f, 0, 0.03f);
    }
    mb_paint(rs->cornC, L_PLASTER); fbox(f, 0, 1, ch - 0.06f, ch, 0, 0.06f);
    return;
  }
  if (c == DR_LIFT) { lift_face(f, rs, ch); return; }
  if (c == 'g') { /* witraż */
    mb_paint(0xFFFFFFFF, L_STONE); fquad(f, 0, 1, 0, ch, 0);
    if (RM->goods == GD_AKTA || room_theme(Mp) == TH_JAIL) { room_window(f, H32(tx, tz, 5), 1); return; } /* komenda: małe okno z kratą */
    mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.45f;
    fquad_uv(f, 0.2f, 0.8f, 0.6f, ch - 0.3f, 0.01f, 0, 0, 1, 1);
    return;
  }
  int brick = room_brick(Mp, c);
  if (brick && room_theme(Mp) == TH_BAKERY) styled = 1;
  if (!brick && (c == 'M' || c == '#' || c == 'x' || c == 'R' || c == 'w' || c == 'W')) { mb_paint(0xFFFFFFFF, wl == L_ROOF ? L_CONCRETE : wl); fquad(f, 0, 1, 0, ch, 0); if (c != 'x') room_face_decor(&mb, f, tx, tz); return; }
  if (c == 'z') { mb_paint(0xFFFFFFFF, L_VELVET); fquad_uv(f, 0, 1, 0, ch, 0.02f, 0, 0, 1, ch); return; }
  /* boazeria + tapeta + listwy; na zewnętrznych narożnikach (koniec ściany) listwy
   * wydłużamy o ich głębokość, żeby zeszły się z listwami ściany prostopadłej */
  int ux = (int)f->ux, uz = (int)f->uz;
  float e0 = isblock(tx - ux, tz - uz) ? 0.0f : 1.0f, e1 = isblock(tx + ux, tz + uz) ? 0.0f : 1.0f;
  wainscot(f, rs, -0.012f * e0, 1 + 0.012f * e1);
  mb_paint(rs->railC, rs->wain ? L_PAINT : L_WOOD);
  fbox(f, -0.04f * e0, 1 + 0.04f * e1, 0.42f, 0.46f, 0, 0.04f);
  fbox(f, -0.03f * e0, 1 + 0.03f * e1, 0, 0.06f, 0, 0.03f);
  if (styled && rs->wall) wl = rs->wall;
  mb_paint(styled && rs->wall ? rs->wallC : 0xFFFFFFFF, wl); P_.uvs = wl == L_BRICK || wl == L_BRICK_DARK || wl == L_STONE ? 0.62f : 1.5f; /* cegła ma mieć rozmiar cegły */
  fquad(f, 0, 1, 0.46f, ch, 0);
  mb_paint(rs->cornC, L_PLASTER);
  fbox(f, -0.06f * e0, 1 + 0.06f * e1, ch - 0.06f, ch, 0, 0.06f);
  uint32_t h = H32(tx, tz, (int)(f->nx * 3 + f->nz * 7));
  int ix = tx + (int)f->nx, iz = tz + (int)f->nz, tall = tile_prop_height(tile(ix, iz)) > 0.9f; /* przed ścianą stoi szafa albo regał */
  if (room_theme(Mp) == TH_JAIL) return; /* gołe ściany; okna z kratą mają własny kafel */
  if (RM->windows && !tall && room_wall_window(Mp, tx, tz, (int)f->nx, (int)f->nz)) {
    room_window(f, h, 0);
    if (td(ix, iz)->kind == K_FLOOR) { V3 p = fp(f, 0.5f, 0, 0.075f); furn(MD_RADIATOR, p.x, 0, p.z, atan2f(-f->nx, -f->nz)); } /* kaloryfer pod oknem */
    return;
  }
  if (!tall && h % 9 < 2 && c != 'Q') { /* obrazy: cztery motywy, każdy w ramie */
    int q = (h >> 5) % 4;
    float u = (q & 1) * 0.5f, v = (q >> 1) * 0.5f, w = fminf((q & 1 ? 0.235f : 0.33f) * g_spaceK, 0.45f), hh = w / g_spaceK / (q & 1 ? 0.857f : 1.299f), yc = 0.93f;
    mb_paint(0xFF3A2818, L_WOOD); fbox(f, 0.5f - w + 0.012f, 0.5f + w - 0.012f, yc - hh + 0.012f, yc + hh - 0.012f, 0, 0.024f);
    mb_paint(0xFFFFFFFF, L_PAINTING); fquad_uv(f, 0.5f - w, 0.5f + w, yc - hh, yc + hh, 0.026f, u + 0.003f, v + 0.003f, u + 0.497f, v + 0.497f);
  } else if (h % 9 == 3) {
    V3 p = fp(f, 0.5f, 0.95f, 0);
    furn(MD_SCONCE, p.x, p.y, p.z, atan2f(f->nx, f->nz));
    V3 lp = fp(f, 0.5f, 0.95f, 0.25f);
    addlight(lp.x, lp.y, lp.z, 1.3f, 1.0f, 0.6f, 2.6f, 0);
  } else if (!tall) room_face_decor(&mb, f, tx, tz);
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
  const RoomStyle *rs = room_style(Mp); uint32_t fc = 0xFFFFFFFF;
  if (fl == L_WOODFLOOR) { fl = rs->fl; fc = rs->floorC; }
  if (fl == L_CHECKER && rs->tile) fl = rs->tile;
  mb_paint(fc, fl);
  P_.uvs = (fl == L_CHECKER || fl == L_SIDEWALK) ? 0.5f : (fl == L_CARPET) ? 0.75f : 1.0f;
  if (c == 'r') for (int k = 0; k < 4; k++) { /* dywan z mapy: lamówka tam, gdzie się kończy */
    int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
    if (tile(nx, nz) == 'r' || !isfloor(nx, nz)) continue;
    static const float W[3][2] = {{0, 0.030f}, {0.030f, 0.075f}, {0.095f, 0.110f}}; static const uint32_t C[3] = {0xFF3A1A16, 0xFFC8A050, 0xFFC8A050};
    for (int q = 0; q < 3; q++) { float a = W[q][0], b = W[q][1], yy = 0.003f + 0.001f * (k > 1); mb_paint(C[q], L_CARPET); P_.uvs = 1.5f;
      if (k == 0) mb_quad_world(&mb, v3(X + 1 - b, yy, Z), v3(X + 1 - b, yy, Z + 1), v3(X + 1 - a, yy, Z + 1), v3(X + 1 - a, yy, Z)); if (k == 1) mb_quad_world(&mb, v3(X + a, yy, Z), v3(X + a, yy, Z + 1), v3(X + b, yy, Z + 1), v3(X + b, yy, Z));
      if (k == 2) mb_quad_world(&mb, v3(X, yy, Z + 1 - b), v3(X, yy, Z + 1 - a), v3(X + 1, yy, Z + 1 - a), v3(X + 1, yy, Z + 1 - b)); if (k == 3) mb_quad_world(&mb, v3(X, yy, Z + a), v3(X, yy, Z + b), v3(X + 1, yy, Z + b), v3(X + 1, yy, Z + a)); }
    mb_paint(fc, fl); P_.uvs = 0.75f;
  }
  if (c == 'y') { mb_paint(0xFFE8E0D0, L_CLOTH); y = 0.2f; }
  if (c != DR_STDN) mb_quad_world(&mb, v3(X, y, Z), v3(X, y, Z + 1), v3(X + 1, y, Z + 1), v3(X + 1, y, Z));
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
    else if (cs == 5) mb_paint(0xFF3A2A2C, L_PLASTER);
    else mb_paint(cs == 2 ? 0xFFF4EEE4 : 0xFFFFFFFF, L_PLASTER);
    mb_quad_world(&mb, v3(X, ch, Z), v3(X + 1, ch, Z), v3(X + 1, ch, Z + 1), v3(X, ch, Z + 1));
    if (cs == 3) {
      mb_paint(0xFF3A2414, L_WOOD);
      if (x % 2 == 0) mb_box(&mb, v3(X - 0.05f * g_spaceK, ch - 0.1f, Z), v3(X + 0.05f * g_spaceK, ch, Z + 1));
    }
    if (cs == 4 && z % 2 == 0) { mb_paint(0xFF2A1A10, L_WOOD); mb_box(&mb, v3(X, ch - 0.06f, Z - 0.04f * g_spaceK), v3(X + 1, ch, Z + 0.04f * g_spaceK)); }
  }
}

/* obrys modelu (x0, z0, x1, z1) liczony raz z siatki: tylko to, co niżej niż 1 */
const float *model_bb(int md) {
  static float bb[MD_COUNT][4]; static u8 have[MD_COUNT];
  float *b = bb[md];
  if (!have[md]) {
    have[md] = 1; b[0] = b[1] = 1e9f; b[2] = b[3] = -1e9f;
    const MB *m = &MODEL_MB[md];
    for (int i = 0; i < m->n; i++) { const float *p = m->v[i].p; if (p[1] > 1.0f) continue; if (p[0] < b[0]) b[0] = p[0]; if (p[2] < b[1]) b[1] = p[2]; if (p[0] > b[2]) b[2] = p[0]; if (p[2] > b[3]) b[3] = p[2]; }
    if (b[2] < b[0]) { b[0] = b[1] = -0.3f; b[2] = b[3] = 0.3f; }
  }
  return b;
}
#define SHELF_TURN 3.14159265f /* modele mebli przyściennych mają front w stronę -z, a yaw pokazuje w głąb pokoju */
/* Kafle pomieszczeń są większe niż metry świata (g_spaceK): mebel rozciąga się w poziomie razem z nimi, więc na ekranie ma swoje
 * prawdziwe wymiary, a pokój nie wygląda jak hala. Put: miejsce modelu, sx = skala szerokości (głębokość zawsze g_spaceK). */
typedef struct { float x, z, yaw, sx; } Put;
static M4 put_tf(const Put *p, float y) { return m4_mul(m4_translate(p->x, y, p->z), m4_mul(m4_roty(p->yaw), m4_scale(p->sx, 1, g_spaceK))); }
static void put_model(int md, const Put *p, float y) { mb_append_tf(&mb, &MODEL_MB[md], put_tf(p, y)); }
static void put_solid(int md, const Put *p) {
  const float *b = model_bb(md); float K = g_spaceK, cx = (b[0] + b[2]) * 0.5f * p->sx, cz = (b[1] + b[3]) * 0.5f * K, cs = cosf(p->yaw), sn = sinf(p->yaw);
  kxc_box(coll, p->x + cx * cs + cz * sn, p->z - cx * sn + cz * cs, (b[2] - b[0]) * 0.5f * p->sx, (b[3] - b[1]) * 0.5f * K, p->yaw, KXC_SOLID);
}
static void furn(int md, float x, float y, float z, float yaw) { Put p = {x, z, yaw, g_spaceK}; put_model(md, &p, y); }
static int door_near(int x, int z) { return tile(x + 1, z) == 'D' || tile(x - 1, z) == 'D' || tile(x, z + 1) == 'D' || tile(x, z - 1) == 'D'; }
/* kafel obok mebla musi zostać wolny: ściana, inny mebel, przejście przy drzwiach albo czyjeś miejsce */
static int side_busy(int x, int z) {
  if (!isfloor(x, z) || door_near(x, z)) return 1;
  for (int i = 0; i < Mp->nents; i++) if (Mp->ents[i].x == x && Mp->ents[i].y == z) return 1;
  return 0;
}
/* mebel plecami do ściany (yaw: w głąb pokoju); szerszy niż kafel odsuwa się od zajętego sąsiada albo zwęża */
static Put wall_put(int md, int x, int z, float yaw, int wall) {
  const float *b = model_bb(md); float K = g_spaceK, fx = sinf(yaw), fz = cosf(yaw), my = yaw + SHELF_TURN, rx = cosf(my), rz = -sinf(my), sx = K, sh = 0;
  int dx = (int)lroundf(rx), dz = (int)lroundf(rz), bR = side_busy(x + dx, z + dz), bL = side_busy(x - dx, z - dz);
  float oR = b[2] * K - 0.49f, oL = -b[0] * K - 0.49f;
  if (oR > 0 || oL > 0) {
    if (bR && bL) { sx = fminf(K, 0.98f / (b[2] - b[0])); sh = -(b[0] + b[2]) * 0.5f * sx; }
    else if (bR && oR > 0) sh = -oR;
    else if (bL && oL > 0) sh = oL;
  }
  float back = wall ? 0.495f - b[3] * K : 0;
  return (Put){x + 0.5f - fx * back + rx * sh, z + 0.5f - fz * back + rz * sh, my, sx};
}
static int face_dir_open(int x, int z, float *yaw);
/* ciąg takich samych mebli (regały, lada, bar): na n kaflach stoi tyle sztuk, ile się mieści przy prawdziwej szerokości.
 * Zwraca liczbę sztuk tylko dla pierwszego kafla ciągu; join: bez przerw między sztukami. */
static int run_put(int md, int x, int z, float yaw, int wall, int join, Put *out, int max) {
  int c = tile(x, z), ax = (int)lroundf(fabsf(cosf(yaw))), az = (int)lroundf(fabsf(sinf(yaw))), n = 1; float y2;
  #define SAME(a, b) (tile(a, b) == c && (face_dir_open(a, b, &y2), fabsf(y2 - yaw) < 0.1f))
  if (SAME(x - ax, z - az)) return 0;
  while (SAME(x + ax * n, z + az * n)) n++;
  #undef SAME
  if (n == 1) { out[0] = wall_put(md, x, z, yaw, wall); return 1; }
  int m = (int)lroundf(n / g_spaceK); if (m < 1) m = 1; if (m > max) m = max;
  const float *b = model_bb(md); float w = (float)n / m, back = wall ? 0.495f - b[3] * g_spaceK : 0, sx = join ? w : fminf(g_spaceK, w);
  for (int i = 0; i < m; i++) { float s = (i + 0.5f) * w - 0.5f; out[i] = (Put){x + 0.5f + ax * s - sinf(yaw) * back, z + 0.5f + az * s - cosf(yaw) * back, yaw + SHELF_TURN, sx}; }
  return m;
}
/* towar na meblu: bez rozciągania na boki ponad skalę pomieszczenia */
static M4 goods_tf(const Put *p, float y, float turn) { Put q = *p; q.yaw += turn; if (q.sx > g_spaceK) q.sx = g_spaceK; return put_tf(&q, y); }
#define GOODS(call) do { float u_ = mb_uvXZ; mb_uvXZ = 1; call; mb_uvXZ = u_; } while (0)
static void chairs_round(int x, int z, float r) {
  static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  float X = x + 0.5f, Z = z + 0.5f; r *= g_spaceK;
  for (int k = 0; k < 4; k++) {
    if (!isfloor(x + D[k][0], z + D[k][1]) || door_near(x + D[k][0], z + D[k][1])) continue;
    float cyaw = atan2f((float)-D[k][0], (float)-D[k][1]), j = ((H32(x, z, k) >> 5) % 7 - 3.0f) * 0.05f;
    furn(MD_CHAIR, X + D[k][0] * r, 0, Z + D[k][1] * r, cyaw + 3.14159f + j); /* oparcie modelu jest po stronie +z: na zewnątrz stołu */
    add_seat(X + D[k][0] * (r + 0.02f), Z + D[k][1] * (r + 0.02f), cyaw, 0.26f);
  }
}
/* mebel dostawiony przez dekoratora */
/* bieg schodów na ciągu kafli: w górę do otworu w suficie albo w dół do otworu w podłodze; wejście od strony wolnej podłogi */
static void stairs_tile(int x, int z, int c) {
  int ax = tile(x + 1, z) == c || tile(x - 1, z) == c, n = 1; /* wzdłuż x czy z */
  if (tile(x - ax, z - !ax) == c) return;
  while (tile(x + ax * n, z + !ax * n) == c) n++;
  int low = isfloor(x - ax, z - !ax); float L = (float)n, ch = Mp->ceil, hw = 0.46f; const float K = g_spaceK;
  V3 o = v3(ax ? (low ? x : x + L) : x + 0.5f, 0, ax ? z + 0.5f : (low ? z : z + L)); float d = low ? 1.0f : -1.0f;
  #define SP(s, y, w) (ax ? v3(o.x + d * (s), (y), o.z + (w)) : v3(o.x + (w), (y), o.z + d * (s)))
  #define SBOX(s0, s1, y0, y1, w0, w1) do { V3 a_ = SP(s0, y0, w0), b_ = SP(s1, y1, w1); mb_box(&mb, v3(fminf(a_.x, b_.x), y0, fminf(a_.z, b_.z)), v3(fmaxf(a_.x, b_.x), y1, fmaxf(a_.z, b_.z))); } while (0)
  int up = c == DR_STUP, st = up ? 13 : 9; float run = (L - 0.12f) / st, H = up ? ch : 1.25f, rise = H / st;
  V3 cc = SP(L * 0.5f, 0, 0); kxc_box(coll, cc.x, cc.z, ax ? L * 0.5f : hw, ax ? hw : L * 0.5f, 0, KXC_SOLID);
  int wallN = isblock(x - !ax, z - ax), wallP = isblock(x + !ax, z + ax); /* ściana po stronie w = -hw i +hw */
  for (int k = 0; k < st; k++) {
    float s0 = 0.06f + k * run, s1 = s0 + run, y = up ? (k + 1) * rise : -(k + 1) * rise;
    mb_paint(0xFFB08A60, L_WOOD); SBOX(s0 - 0.02f, s1, y - 0.03f, y, -hw, hw); /* stopień z noskiem */
    mb_paint(0xFF7A2A26, L_CARPET); P_.uvs = 1.5f; SBOX(s0 - 0.022f, s1, y, y + 0.006f, -hw * 0.58f, hw * 0.58f); SBOX(s0 - 0.004f, s0 + 0.002f, y - rise, y, -hw * 0.58f, hw * 0.58f); /* chodnik */
    mb_paint(0xFFE4D8C0, L_PAINT); SBOX(s0, s1, up ? 0 : y - 0.30f, y - 0.03f, -hw + 0.015f, hw - 0.015f); /* podstopnica i policzek */
  }
  mb_paint(0xFF4A2E1A, L_WOOD);
  for (int sd = -1; sd <= 1; sd += 2) { /* poręcz z tralkami po otwartych stronach */
    float w = sd * (hw - 0.02f), y0 = up ? 0 : 0, top = up ? 0.46f : 0.52f; int wall = sd < 0 ? wallN : wallP;
    if (up) {
      float se = 0.06f + (st - 1) * run; if (wall) { mb_beam(&mb, SP(0.10f, rise + top, w), SP(se, H + top - rise, w), 0.018f); continue; }
      for (int k = 0; k < st - 4; k++) { float s = 0.06f + (k + 0.5f) * run, y = (k + 1) * rise; mb_paint(0xFFE4D8C0, L_PAINT); V3 q = SP(s, y, w); mb_cyl(&mb, q, 0.011f * K, 0.011f * K, top, 6, 0); }
      mb_paint(0xFF4A2E1A, L_WOOD); { float e = 0.06f + (st - 4) * run; mb_beam(&mb, SP(0.06f, rise + top, w), SP(e, (st - 3) * rise + top, w), 0.024f); }
    } else { if (wall) continue; for (int k = 0; k <= st; k++) { mb_paint(0xFFE4D8C0, L_PAINT); V3 q = SP(0.04f + (L - 0.10f) * k / st, y0, w); mb_cyl(&mb, q, 0.011f * K, 0.011f * K, top, 6, 0); } mb_paint(0xFF4A2E1A, L_WOOD); mb_beam(&mb, SP(0.02f, top, w), SP(L - 0.04f, top, w), 0.024f); }
    mb_paint(0xFF4A2E1A, L_WOOD); { V3 q = SP(0.04f, 0, w); mb_box(&mb, v3(q.x - 0.035f * K, 0, q.z - 0.035f * K), v3(q.x + 0.035f * K, top + 0.10f, q.z + 0.035f * K)); mb_sphere(&mb, v3(q.x, top + 0.13f, q.z), 0.036f * K, 0.036f, 0.036f * K, 10); }
  }
  if (up) { /* ciemny otwór w suficie z obramowaniem */
    float a = L * 0.42f; V3 p = SP(a, ch - 0.004f, -0.5f), q = SP(L, ch - 0.004f, 0.5f);
    mb_paint(0xFF0E0A08, L_CLOTH); mb_quad_world(&mb, v3(fminf(p.x, q.x), ch - 0.004f, fminf(p.z, q.z)), v3(fmaxf(p.x, q.x), ch - 0.004f, fminf(p.z, q.z)), v3(fmaxf(p.x, q.x), ch - 0.004f, fmaxf(p.z, q.z)), v3(fminf(p.x, q.x), ch - 0.004f, fmaxf(p.z, q.z)));
    mb_paint(0xFF4A2E1A, L_WOOD); SBOX(a - 0.05f, a, ch - 0.07f, ch, -0.5f, 0.5f); if (!wallN) SBOX(a, L, ch - 0.07f, ch, -0.5f, -0.46f); if (!wallP) SBOX(a, L, ch - 0.07f, ch, 0.46f, 0.5f);
  } else { /* szyb: ściany w dół i mrok na dnie */
    float D = -1.7f; mb_paint(0xFF8A7A64, L_PLASTER);
    for (int sd = -1; sd <= 1; sd += 2) { V3 a = SP(0, 0, sd * 0.5f), b = SP(L, 0, sd * 0.5f); if (((sd < 0) == ax) == low) { V3 t = a; a = b; b = t; } mb_quad_world(&mb, v3(a.x, D, a.z), v3(b.x, D, b.z), v3(b.x, 0, b.z), v3(a.x, 0, a.z)); mb_quad_world(&mb, v3(b.x, D, b.z), v3(a.x, D, a.z), v3(a.x, 0, a.z), v3(b.x, 0, b.z)); }
    { V3 a = SP(L, 0, -0.5f), b = SP(L, 0, 0.5f); mb_paint(0xFF14100C, L_CLOTH); mb_quad_world(&mb, v3(a.x, D, a.z), v3(b.x, D, b.z), v3(b.x, 0, b.z), v3(a.x, 0, a.z)); mb_quad_world(&mb, v3(b.x, D, b.z), v3(a.x, D, a.z), v3(a.x, 0, a.z), v3(b.x, 0, b.z)); }
    mb_paint(0xFFD8CCB0, L_PAINT); if (!wallN) SBOX(0, L, -0.10f, 0.012f, -0.5f, -0.47f); if (!wallP) SBOX(0, L, -0.10f, 0.012f, 0.47f, 0.5f);
  }
  { V3 q = SP(L * 0.45f, up ? ch - 0.35f : 0.35f, 0); addlight(q.x, q.y, q.z, 0.8f, 0.6f, 0.36f, 2.2f, 0); }
  #undef SBOX
  #undef SP
}

static void dress_tile(int x, int z, int c) {
  const DressDef *d = dress_def(c); const float K = g_spaceK;
  float X = x + 0.5f, Z = z + 0.5f, yaw = 0; uint32_t h = H32(x, z, 43);
  if (c == DR_FILL) return;
  if (c == DR_STUP || c == DR_STDN) { stairs_tile(x, z, c); return; }
  if (c == DR_POOL) { Put p = {X + 0.5f, Z, 0, fminf(K, 1.3f)}; put_model(MD_POOL, &p, 0); put_solid(MD_POOL, &p); addlight(X + 0.5f, 1.05f, Z, 1.5f, 1.35f, 0.9f, 2.6f, 0); return; }
  if (c == DR_BARS || c == DR_GATE) { /* krata przez cały kafel, od podłogi do sufitu */
    int ns = !isfloor(x - 1, z) || !isfloor(x + 1, z); Put p = {X, Z, ns ? 0 : 1.5708f, 1.0f / 0.79f}; put_model(d->md, &p, 0); kxc_box(coll, X, Z, 0.5f, 0.10f, p.yaw, KXC_SOLID); return;
  }
  if (c == DR_BUNK) { int up = isblock(x, z - 1); Put p = {X + 0.5f, Z + (up ? -0.22f : 0.22f), up ? 3.14159f : 0, K}; put_model(MD_BUNK, &p, 0); put_solid(MD_BUNK, &p); return; }
  int seats4 = c == DR_CARD || c == DR_KTABLE || c == DR_PUB || c == DR_TEA || c == DR_TABLE, atWall = 0;
  if (!seats4) for (int k = 0; k < 4; k++) atWall |= isblock(x + (k == 0) - (k == 1), z + (k == 2) - (k == 3));
  if (atWall) face_dir_open(x, z, &yaw);
  else if (!seats4) { /* wolno stojące: przodem do najbliższych drzwi */
    int bx = Mw / 2, bz = Mh, bd = 1 << 30;
    for (int i = 0; i < Mp->nents; i++) if (Mp->ents[i].type == ENT_WARP) { int a = Mp->ents[i].x - x, b = Mp->ents[i].y - z; if (a * a + b * b < bd) { bd = a * a + b * b; bx = Mp->ents[i].x; bz = Mp->ents[i].y; } }
    yaw = (abs(bx - x) > abs(bz - z) ? (bx > x ? 1.5708f : -1.5708f) : bz > z ? 0 : 3.14159f) + ((h >> 6) % 7 - 3.0f) * 0.04f;
  }
  if (d->rug) room_rug(&mb, X, Z, 0.92f * K, 0.70f * K, H32(x, z, 47));
  int turned = c == DR_LOCKERS || c == DR_RADIO; /* starsze modele mają front w stronę +z */
  Put p = {X, Z, yaw + SHELF_TURN, K};
  if (atWall && d->back > 0) p = wall_put(d->md, x, z, yaw, 1);
  if (turned) { p.yaw = yaw; if (atWall) { float bk = 0.495f + model_bb(d->md)[1] * K; p.x = X - sinf(yaw) * bk; p.z = Z - cosf(yaw) * bk; } }
  put_model(d->md, &p, 0); put_solid(d->md, &p);
  float fx = sinf(yaw), fz = cosf(yaw), px = p.x, pz = p.z;
  if (seats4) chairs_round(x, z, c == DR_CARD ? 0.46f : 0.40f);
  if (c == DR_TYPEDESK) { furn(MD_CHAIR, px - fx * 0.36f * K, 0, pz - fz * 0.36f * K, yaw + 3.14159f); add_seat(px - fx * 0.38f * K, pz - fz * 0.38f * K, yaw, 0.26f); }
  if (c == DR_SEATS) { float q = 0.21f * p.sx; add_seat(px + fz * q, pz - fx * q, yaw, 0.24f); add_seat(px - fz * q, pz + fx * q, yaw, 0.24f); }
  if (c == DR_CARD) addlight(X, 1.05f, Z, 1.2f, 1.0f, 0.65f, 2.2f, 0);
  if (c == DR_NIGHT) addlight(px, 0.62f, pz, 1.2f, 0.85f, 0.5f, 1.8f, 0);
  if (c == DR_TYPEDESK) addlight(px, 0.75f, pz, 0.9f, 0.85f, 0.55f, 1.6f, 0);
  if (c == DR_CANDLES) addlight(px, 0.7f, pz, 1.5f, 0.95f, 0.45f, 2.6f, 2);
  if (c == DR_PHONO) addlight(px + fx * 0.35f, 0.5f, pz + fz * 0.35f, 0.5f, 0.35f, 0.15f, 1.2f, 0);
  if (c == DR_IRONSTOVE) { addlight(px + fx * 0.4f, 0.28f, pz + fz * 0.4f, 1.5f, 0.7f, 0.25f, 2.4f, 2); if (Mp->ceil > 1.5f) { mb_paint(0xFF22201E, L_METAL); mb_cyl(&mb, v3(px - fx * 0.03f, 1.5f, pz - fz * 0.03f), 0.052f * K, 0.052f * K, Mp->ceil - 1.5f, 12, 0); } }
}
static void prop_tile(int x, int z, int c) {
  float X = x + 0.5f, Z = z + 0.5f;
  float yaw = 0;
  uint32_t h = H32(x, z, 41);
  if (c >= DR_FIRST) { dress_tile(x, z, c); return; }
  const float K = g_spaceK; Put pt[32]; int n;
  switch (c) {
    case 'X': { /* skrzynie: pojedyncza albo stos trzech (każda osobną bryłą) */
      float y0 = (h % 7) * 0.2f - 0.6f, cy = cosf(y0), sy = sinf(y0);
      V3 he = v3(0.27f, 0.27f, 0.27f);
      if (h % 3) add_dyn(MD_CRATE, X, 0, Z, y0, 1.0f, he, 30);
      else {
        float o[3][3] = {{-0.14f, 0, 0.02f}, {0.2f, 0, -0.05f}, {0, 0.54f, 0}};
        for (int k = 0; k < 3; k++) {
          float ox = (o[k][0] * cy + o[k][2] * sy) * K, oz = (-o[k][0] * sy + o[k][2] * cy) * K;
          add_dyn(MD_CRATE, X + ox, o[k][1], Z + oz, y0 + (k == 1 ? 0.3f : k == 2 ? -0.2f : 0), k == 2 ? 0.85f : 1.0f, he, 30);
        }
      }
      break;
    }
    case 'k': add_dyn(MD_BARREL, X, 0, Z, (h % 9) * 0.7f, 1.0f, v3(0.2f, 0.27f, 0.2f), 55); if (h % 2) add_dyn(MD_BARREL, X + 0.22f * K, 0, Z - 0.18f * K, 1.0f, 0.9f, v3(0.2f, 0.27f, 0.2f), 55); break;
    case 't': {
      int tm = room_table(Mp, h);
      furn(tm, X, 0, Z, tm == MD_TABLE ? 0 : (h % 4) * 1.5708f * (tm != MD_KTABLE));
      chairs_round(x, z, tm == MD_CARDTABLE ? 0.46f : 0.38f);
      if (tm == MD_CARDTABLE) addlight(X, 1.05f, Z, 1.2f, 1.0f, 0.65f, 2.2f, 0);
      break;
    }
    case 'h': { /* ławy kościelne: zawsze przodem do ołtarza, każda na dwie–trzy osoby */
      int ax = interior ? 1 : 0, w = 1;
      if (!interior) { face_dir_open(x, z, &yaw); furn(MD_PEW, X, 0, Z, yaw); add_seat(X, Z, yaw + 3.14159f, 0.25f); break; }
      if (room_theme(Mp) == TH_CINEMA) { Put p = {X, Z, 0, 1}; put_model(MD_SEATSROW, &p, 0); add_seat(X - 0.21f * K, Z, 3.14159f, 0.25f); break; }
      if (ax && tile(x - 1, z) == 'h') break;
      while (tile(x + w, z) == 'h') w++;
      int m = (int)lroundf(w / K); if (m < 1) m = 1;
      for (int i = 0; i < m; i++) { Put p = {x + (i + 0.5f) * w / m, Z, 0, (float)w / m}; put_model(MD_PEW, &p, 0); }
      for (int i = 0; i < w; i++) add_seat(X + i, Z, 3.14159f, 0.25f);
      break;
    }
    case 'e': {
      int wall = isblock(x + 1, z) || isblock(x - 1, z) || isblock(x, z + 1) || isblock(x, z - 1); face_dir_open(x, z, &yaw);
      n = run_put(MD_BENCH, x, z, yaw, wall, 0, pt, 32);
      for (int i = 0; i < n; i++) { put_model(MD_BENCH, &pt[i], 0); put_solid(MD_BENCH, &pt[i]); add_seat(pt[i].x + sinf(yaw) * 0.02f, pt[i].z + cosf(yaw) * 0.02f, yaw, 0.25f); }
      break;
    }
    case 'b': {
      face_dir_open(x, z, &yaw);
      n = run_put(MD_BAR, x, z, yaw, 0, 1, pt, 32);
      float fx = sinf(yaw), fz = cosf(yaw);
      for (int i = 0; i < n; i++) {
        pt[i].yaw = yaw; if (n == 1) { pt[i].x = X; pt[i].z = Z; pt[i].sx = 1; } /* lada łączy się z sąsiadami, więc trzyma się swoich kafli */
        uint32_t q = H32(x + i, z, 41); float sx = pt[i].x + fx * 0.55f * K, sz = pt[i].z + fz * 0.55f * K;
        put_model(MD_BAR, &pt[i], 0); GOODS(goods_bar(&mb, RM->goods, q, goods_tf(&pt[i], 0.6f, 0)));
        if (isfloor((int)floorf(sx), (int)floorf(sz)) && !door_near((int)floorf(sx), (int)floorf(sz)) && q % 4) { furn(MD_STOOL, sx, 0, sz, 0); add_seat(sx, sz, yaw + 3.14159f, 0.36f); }
      }
      break;
    }
    case 'S': face_dir_open(x, z, &yaw); n = run_put(MD_SHELF, x, z, yaw, 1, 0, pt, 32);
      for (int i = 0; i < n; i++) { put_model(MD_SHELF, &pt[i], 0); GOODS(goods_shelf(&mb, RM->goods, H32(x + i, z + i, 41), goods_tf(&pt[i], 0, 0))); put_solid(MD_SHELF, &pt[i]); }
      break;
    case 'u': face_dir_open(x, z, &yaw); n = run_put(MD_BOOKCASE, x, z, yaw, 1, 0, pt, 32);
      for (int i = 0; i < n; i++) { put_model(MD_BOOKCASE, &pt[i], 0); GOODS(goods_shelf(&mb, goods_bookcase(Mp->id, RM->goods), H32(x + i, z + i, 41) + 9, goods_tf(&pt[i], 0, 0))); put_solid(MD_BOOKCASE, &pt[i]); }
      break;
    case 'd': face_dir_open(x, z, &yaw); n = run_put(MD_DESK, x, z, yaw, 0, 1, pt, 32); for (int i = 0; i < n; i++) put_model(MD_DESK, &pt[i], 0); break;
    case 'f': case 'P': case 'B': case '1': case '2': case '3': case '4': case '5': case '6': { /* pojedyncze meble plecami do ściany */
      static const struct { char c; int md; } FM[9] = {{'f', MD_FIREPLACE}, {'P', MD_PIANO}, {'B', MD_BED}, {'1', MD_STOVE}, {'2', MD_SINK}, {'3', MD_WARDROBE}, {'4', MD_COUCH}, {'5', MD_ARMCHAIR}, {'6', MD_DRESSER}};
      int q = 0; while (FM[q].c != c) q++;
      face_dir_open(x, z, &yaw);
      float fx = sinf(yaw), fz = cosf(yaw);
      Put p = wall_put(FM[q].md, x, z, yaw, isblock(x - (int)lroundf(fx), z - (int)lroundf(fz)));
      if (c == 'B') { /* łóżko: model ma wezgłowie po stronie -z */ float bk = 0.495f + model_bb(MD_BED)[1] * K; p.yaw = yaw; p.x += -fx * bk + (X - p.x) * fabsf(fx); p.z += -fz * bk + (Z - p.z) * fabsf(fz); if (RM->nbed < 12) { RM->bed[RM->nbed].x = p.x; RM->bed[RM->nbed].z = p.z; RM->bed[RM->nbed++].yaw = yaw; } }
      if (c == '5' && h % 2) p.yaw += (h >> 4) % 2 ? 0.35f : -0.35f;
      put_model(FM[q].md, &p, 0); if (c != 'B') put_solid(FM[q].md, &p);
      if (c == '4') for (int s = -1; s <= 1; s += 2) add_seat(p.x + s * fz * 0.19f * p.sx + fx * 0.07f, p.z - s * fx * 0.19f * p.sx + fz * 0.07f, yaw, 0.21f);
      if (c == '5') add_seat(p.x + fx * 0.07f, p.z + fz * 0.07f, yaw, 0.21f);
      if (c == '1') addlight(p.x + fx * 0.45f, 0.62f, p.z + fz * 0.45f, 0.5f, 0.35f, 0.2f, 1.6f, 2);
      if (c == 'f') addlight(X + fx * 0.3f, 0.35f, Z + fz * 0.3f, 3.0f, 1.4f, 0.5f, 4.5f, 2);
      break;
    }
    case 'A':
      furn(MD_ALTAR, X, 0, Z, 0);
      addlight(X, 0.8f, Z + 0.3f, 1.4f, 1.0f, 0.55f, 2.5f, 2);
      break;
    case 'V': furn(MD_VAT, X, 0, Z, (h % 4) * 1.57f); break;
    case 'K': { /* lada: drewniana podstawa, szklana gablota z towarem; ciągnie się wzdłuż sąsiadów 'K' */
      face_dir_open(x, z, &yaw);
      int along = tile(x + 1, z) == 'K' || tile(x - 1, z) == 'K' || !(tile(x, z + 1) == 'K' || tile(x, z - 1) == 'K'); float a = 0.5f, b = 0.30f * K, bt = 0.315f * K; if (bt > 0.5f) bt = 0.5f;
      mb_paint(0xFFA87850, L_WOOD_LIGHT);
      mb_rbox(&mb, v3(X - (along ? a : b), 0, Z - (along ? b : a)), v3(X + (along ? a : b), 0.5f, Z + (along ? b : a)), 0.01f);
      mb_paint(0xFF2A1A10, L_WOOD);
      mb_box(&mb, v3(X - (along ? a : bt), 0.5f, Z - (along ? bt : a)), v3(X + (along ? a : bt), 0.53f, Z + (along ? bt : a)));
      { /* gablota: przezroczyste szyby w mosiężnej ramce, zamknięta na końcach ciągu */
        int e0 = along ? tile(x - 1, z) != 'K' : tile(x, z - 1) != 'K', e1 = along ? tile(x + 1, z) != 'K' : tile(x, z + 1) != 'K';
        float q = b * 0.94f, s0 = -a + (e0 ? 0.03f : 0), s1 = a - (e1 ? 0.03f : 0), y0 = 0.53f, y1 = 0.69f, r = 0.007f;
        #define GP(s, y, d) (along ? v3(X + (s), (y), Z + (d)) : v3(X + (d), (y), Z + (s)))
        #define BAR3(sa, sb, ya, yb, da, db) do { V3 u_ = GP(sa, ya, da), w_ = GP(sb, yb, db); mb_box(&mb, v3(fminf(u_.x, w_.x), ya, fminf(u_.z, w_.z)), v3(fmaxf(u_.x, w_.x), yb, fmaxf(u_.z, w_.z))); } while (0)
        mb_paint(0xFFB08A3A, L_BRASS);
        for (int k = -1; k <= 1; k += 2) { BAR3(s0, s1, y1 - r, y1 + r, k * q - r * K, k * q + r * K); if (e0) BAR3(s0 - r, s0 + r, y0, y1, k * q - r * K, k * q + r * K); if (e1) BAR3(s1 - r, s1 + r, y0, y1, k * q - r * K, k * q + r * K); }
        if (e0) BAR3(s0 - r, s0 + r, y1 - r, y1 + r, -q, q);
        if (e1) BAR3(s1 - r, s1 + r, y1 - r, y1 + r, -q, q);
        mb_paint(0xFFFFFFFF, L_WINDOW);
        mb_quad_world(&mbg, GP(s0, y1, -q), GP(along ? s0 : s1, y1, along ? q : -q), GP(s1, y1, q), GP(along ? s1 : s0, y1, along ? -q : q));
        for (int k = -1; k <= 1; k += 2) { int f = (k > 0) == along; mb_quad_world(&mbg, GP(f ? s0 : s1, y0, k * q), GP(f ? s1 : s0, y0, k * q), GP(f ? s1 : s0, y1, k * q), GP(f ? s0 : s1, y1, k * q)); }
        #undef BAR3
        #undef GP
      }
      if (RM->goods != GD_AKTA && h % 6 == 0) { float u_ = mb_uvXZ; mb_uvXZ = 1; cash_register(&mb, m4_mul(m4_translate(X, 0.697f, Z), m4_mul(m4_roty(yaw + SHELF_TURN), r_space()))); mb_uvXZ = u_; } /* kasa na ladzie */
      /* towar w gablocie: kolorowe pudełka i słoiki, rozłożone wzdłuż całego ciągu */
      int dx = along, dz = !along, w = 1;
      if (tile(x - dx, z - dz) == 'K') break;
      while (tile(x + dx * w, z + dz * w) == 'K') w++;
      int m = (int)lroundf(w / K); if (m < 1) m = 1;
      for (int i = 0; i < m; i++) { float s = (i + 0.5f) * w / m - 0.5f; Put p = {X + dx * s, Z + dz * s, along ? SHELF_TURN : 1.5708f, fminf(K, (float)w / m)}; GOODS(goods_counter(&mb, RM->goods, H32(x + i, z + i, 41), put_tf(&p, 0.53f))); }
      break;
    }
    case 'm':
      if (RM->goods == GD_AKTA) { face_dir_open(x, z, &yaw); n = run_put(MD_CABINET, x, z, yaw, 1, 0, pt, 32); for (int i = 0; i < n; i++) put_model(MD_CABINET, &pt[i], 0); break; }
      furn(MD_MACHINE, X, 0, Z, (h % 4) * 1.57f); break;
    case 'Y': model_add(&mb, MD_RING, X, 0, Z, 0, 1.0f, 0); break;
    case 'F': case 'I': {
      int horiz = isfloor(x, z - 1) || isfloor(x, z + 1); Put p = {X, Z, horiz ? 0 : 1.5708f, 1};
      put_model(c == 'F' ? MD_FENCE : MD_BARS, &p, 0);
      break;
    }
  }
}

static void bb_tile(int x, int z, int c) {
  float X = x + 0.5f, Z = z + 0.5f;
  if (c == 'T') { model_add(&mb, MD_TREE, X, 0.06f, Z, (x * 7 + z) * 0.4f, 1.0f, 0); kxc_circle(coll, X, Z, 0.16f, KXC_SOLID | KXC_CAR); }
  else if (c == 'p') { furn(MD_PLANT, X, 0, Z, 0); kxc_circle(coll, X, Z, 0.22f, KXC_SOLID); }
  else if (c == '7') { /* lampa podłogowa */
    kxc_circle(coll, X, Z, 0.12f, KXC_SOLID);
    furn(MD_FLOORLAMP, X, 0, Z, 0);
    addlight(X, 0.95f, Z, 1.7f, 1.15f, 0.62f, 3.4f, 0);
  } else if (c == '8') { kxc_circle(coll, X, Z, 0.15f, KXC_SOLID); furn(MD_COATRACK, X, 0, Z, (x * 5 + z) * 0.7f); }
  else if (c == 'L') { /* lampa stojąca */
    kxc_circle(coll, X, Z, 0.22f, KXC_SOLID);
    furn(MD_PLANT, X, 0, Z, 0);
    addlight(X, 1.2f, Z, 1.8f, 1.4f, 0.9f, 4, 0);
  }
}

/* ---------------------------------------------------------------- budowa */
/* minęło kilka godzin (sen): widok i światło w oknach wnętrza od nowa; tylko gdy nie ma w nim ruchomych brył */
void city_relight(void) { if (Mp && !Mp->city && ndyn == 0 && RM->windows) city_build(Mp); }
static void look_at(MapDef *m, Room *r) { /* na co wskazują liczniki tego pliku: miasto albo jeden z dwóch pokoi */
  Mp = m; Mw = m->w; Mh = m->h; interior = m->interior;
  g_spaceK = interior && !m->city ? ROOM_K : 1; mb_uvXZ = 1; /* wnętrza: kafel to 1,27 m, a nie 1,9 m */
  RM = r; R = m->city ? &regTown : &r->reg;
}
static struct { MapDef *m; Room *r; } sideOld; static Room *ready;
int city_slot(void) { return (int)(RM - rooms); }
void city_side(MapDef *m, int slot) { sideOld.m = Mp; sideOld.r = RM; look_at(m, &rooms[slot]); } /* na chwilę: rysowanie albo budowa drugiej strony drzwi */
void city_side_back(void) { look_at(sideOld.m, sideOld.r); }
static void room_build(void);
int city_prepare(MapDef *m) { /* buduje pokój w wolnym miejscu; najbliższe city_build(m) tylko go podstawi */
  Room *r = RM == &rooms[0] ? &rooms[1] : &rooms[0];
  city_side(m, (int)(r - rooms)); room_build(); city_side_back(); ready = r;
  return (int)(r - rooms);
}
static M4 rest_pose(const DynProp *d) { return m4_mul(m4_translate(d->x, d->y + d->he.y + 0.002f, d->z), m4_roty(d->yaw)); }
void city_freeze(void) { /* gracz wychodzi: rzeczy zostają tam, gdzie je przesunął (fizyka zaraz zniknie) */
  for (int i = 0; i < ndyn; i++) RM->pose[i] = physReady && kxp_body(dyn[i].body) ? kxp_matrix(dyn[i].body) : rest_pose(&dyn[i]);
  RM->posed = 1;
}
static MapDef *regMap; /* czyje kolizje i sklepy leżą w rejestrze miasta */
void city_build(MapDef *m) {
  Room *r = RM; tdef_init();
  physReady = 0;
  if (m->city) { /* miasto: budowane raz, potem tylko strumieniowane */
    look_at(m, RM);
    if (regMap != m) { if (coll) kxc_free(coll); coll = kxc_create(Mw, Mh); nshops = nseats = 0; regMap = m; }
    town_build(m, coll);
    return;
  }
  if (ready && ready->m == m) { look_at(m, ready); ready = NULL; return; }
  if (r->m != m || Mp != m) r = r == &rooms[0] ? &rooms[1] : &rooms[0]; /* poprzedni pokój zostaje: może być jeszcze widoczny za progiem */
  ready = NULL; look_at(m, r); room_build();
}
static void room_build(void) {
  MapDef *m = Mp;
  tdef_init(); RM->m = m; RM->posed = 0;
  RM->goods = m->goods ? m->goods - 1 : goods_kind(m->id);
  RM->windows = room_windows(m);
  nclights = nshops = nseats = ndyn = RM->nbed = 0;
  R->nve = 0;
  curTag = -1;
  if (coll) kxc_free(coll);
  coll = kxc_create(Mw, Mh);
  if (!mb.v) { mb_init(&mb); mb_init(&mbg); }
  mb_reset(&mb); mb_reset(&mbg);
  room_decor_begin(m); mb_uvXZ = 1 / g_spaceK;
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
  room_clutter(&mb, coll);
  /* światła wnętrz: żyrandole w siatce */
    for (int z = 1; z < Mh - 1; z++)
      for (int x = 1; x < Mw - 1; x++) {
        if (!isfloor(x, z) || x % 4 != 2 || z % 4 != 2) continue;
        float ch = Mp->ceil;
        int warehouse = Mp->bg[0] == 'm' || td_c(tile(0, 0))->wallL == L_CORRUGATED;
        int ls = Mp->lampStyle ? Mp->lampStyle : warehouse ? 1 : 0;
        float tr = Mp->tint[0] > 0 ? Mp->tint[0] : 1, tg = Mp->tint[1] > 0 ? Mp->tint[1] : 1, tb = Mp->tint[2] > 0 ? Mp->tint[2] : 1;
        float X = x + 0.5f, Z = z + 0.5f;
        if (ls == 5) { addlight(X, ch - 0.4f, Z, 0.16f, 0.11f, 0.09f, 6.0f, 0); continue; } /* zgaszone na seans */
        if (ls == 0 || ls == 1) furn(ls ? MD_CEILLAMP : MD_CHANDELIER, X, ch, Z, 0);
        if (ls == 2) { /* chińskie lampiony: czerwone kule z frędzlami */
          for (int k = -1; k <= 1; k += 2) {
            float lx = X + k * 0.5f;
            mb_paint(0xFF2A1A10, L_METAL); mb_box(&mb, v3(lx - 0.005f, ch - 0.35f, Z - 0.005f), v3(lx + 0.005f, ch, Z + 0.005f));
            mb_paint(0xFFE83A28, L_WHITE); P_.emis = 0.7f; mb_sphere(&mb, v3(lx, ch - 0.45f, Z), 0.11f * g_spaceK, 0.13f, 0.11f * g_spaceK, 14);
            mb_paint(0xFFE8C048, L_BRASS); mb_box(&mb, v3(lx - 0.03f, ch - 0.6f, Z - 0.03f), v3(lx + 0.03f, ch - 0.57f, Z + 0.03f));
          }
        }
        if (ls == 3) { /* mleczne kule na łańcuszku */
          mb_paint(0xFF2A2C30, L_METAL); mb_box(&mb, v3(X - 0.006f, ch - 0.4f, Z - 0.006f), v3(X + 0.006f, ch, Z + 0.006f));
          mb_paint(0xFFFFF4E0, L_WHITE); P_.emis = 0.9f; mb_sphere(&mb, v3(X, ch - 0.48f, Z), 0.1f * g_spaceK, 0.1f, 0.1f * g_spaceK, 16);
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
    if (RM->mesh.vao) gm_free(&RM->mesh);
    r_shadow_dirty(1 + city_slot());
    double t0 = kx_time_now();
    RM->mesh = gm_upload(&mb); kxtris_free(RM->tri); kxtris_free(RM->triG); RM->tri = kxtris_build(&mb, 1.0f, town_ray_skip()); RM->triG = kxtris_build(&mbg, 1.0f, NULL);
    if (RM->glass.vao) { gm_free(&RM->glass); memset(&RM->glass, 0, sizeof RM->glass); }
    if (mbg.n) RM->glass = gm_upload(&mbg);
    if (KX_ENV("KX_MESHSTAT")) printf("[siatka] %-14s trójkąty %6d, wierzchołki %6d, światła %d, wysłanie %.1f ms\n", Mp->id, mb.n / 3, RM->mesh.n, nclights, (kx_time_now() - t0) * 1000);
  }
  mb_paint(0xFFFFFFFF, L_WHITE); mb_uvXZ = 1;
}
void city_stream(float x, float z, int sync) { if (Mp && Mp->city) town_stream(x, z, sync); }

/* ---------------------------------------------------------------- rysowanie */
/* na dworze: latarnie, neony i witryny idą do siatki świateł silnika (r_lamps), wnętrza i ogień do zwykłych świateł */
enum { MAXUL = 14000 }; /* latarnie całego miasta (dziś około 10,5 tys.) */
static RLamp lampL[MAXCL + MAXUL]; static short lampCl[MAXCL + MAXUL]; static float lampF[MAXCL + MAXUL]; static int nlampL;
static float neon_flick(float t, float p) { /* tak samo liczy shader (VF_BLINK): zepsuta rurka przygasa seriami, reszta świeci równo */
  if (p <= 0) return 1; float q = t * 0.13f + p * 37.0f, f = q - floorf(q); if (f > 0.22f) return 1; float h = sinf(floorf(t * 11.0f + p * 91.0f) * 12.9898f) * 43758.547f; return h - floorf(h) > 0.45f ? 1.0f : 0.12f;
}
static void lamps_out(void) {
  static unsigned gen; static const void *who; static int last;
  if (gen != lampGen || who != (void *)R) {
    gen = lampGen; who = R; nlampL = 0; last++;
    for (int i = 0; i < nclights && nlampL < MAXCL; i++) {
      const CLight *l = &clights[i]; if (l->kind == 2 || l->kind == 4) continue;
      float k = l->kind == 3 ? 3.6f : l->kind == 1 ? 1.25f : 0.90f, r = l->kind == 3 ? 14.0f : fminf(l->rad * 1.9f, 9.0f);
      lampCl[nlampL] = (short)i; lampF[nlampL] = 1; lampL[nlampL++] = (RLamp){v3(l->x, l->y, l->z), r, l->r * k, l->g * k, l->b * k, v3(0, -1, 0), l->kind == 3 ? -0.80f : -1, l->kind == 3 ? 175.0f : 112.0f};
    }
    if (Mi) { nlampL += ul_lamps(lampL + nlampL, MAXUL); nlampL += stk_lamps(lampL + nlampL, MAXCL + MAXUL - nlampL); }
  }
  r_lamps(lampL, nlampL, lampGen + (unsigned)last * 4096u, g_nightK * g_nightK * (3 - 2 * g_nightK));
  if (g_nightK > 0.05f) for (int i = 0; i < nlampL && lampL[i].far < 170; i++) { const CLight *l = &clights[lampCl[i]]; if (l->kind != 1 || l->phase <= 0) continue; float k = neon_flick(g_time, l->phase); if (k != lampF[i]) { lampF[i] = k; r_lamp_dim(&lampL[i], i, k); } }
}
void city_lights(float time) {
  if (!interior) lamps_out(); else r_lamps(NULL, 0, 0, 0);
  for (int i = 0; i < nclights; i++) {
    CLight *l = &clights[i];
    if (l->kind == 4 || (!interior && l->kind != 2)) continue; /* lampy ostrzegawcze: tylko poświata; reszta na dworze: siatka */
    float dx = l->x - g_camPos.x, dz = l->z - g_camPos.z;
    if (dx * dx + dz * dz > 48.0f * 48.0f) continue;
    float k = 1;
    if (l->kind == 2) k = 0.8f + 0.2f * sinf(time * 11 + l->phase) * sinf(time * 7.3f + l->phase * 2);
    if (l->kind == 1) k = (fmodf(time * 0.37f + l->x * 3.7f, 9.0f) < 0.12f) ? 0.2f : 1.0f; /* mrugający neon */
    r_light(l->x, l->y, l->z, l->r * k, l->g * k, l->b * k, l->rad);
  }
}
void city_glows(void) {
  if (!interior && g_nightK > 0.02f) { /* światło rozproszone w powietrzu: im wilgotniej i mgliściej, tym większa aureola */
    float mg = CLAMP((60.0f / fmaxf(r_fog_far(), 20) - 0.10f) * 1.6f, 0, 1.2f), dens = g_nightK * (0.20f + 0.55f * mg + 0.30f * g_rainK), F = 78;
    for (int i = 0; i < nlampL; i++) {
      const RLamp *l = &lampL[i]; if (l->far < 170) continue; float dx = l->p.x - g_camPos.x, dz = l->p.z - g_camPos.z, d2 = dx * dx + dz * dz; if (d2 > F * F) continue; if (!r_visible_sphere(l->p.x, l->p.y, l->p.z, 1.6f)) continue;
      float k = dens * CLAMP((F - sqrtf(d2)) * 0.05f, 0, 1) * 0.16f; r_halo(l->p.x, l->p.y, l->p.z, 1.7f, l->cr * k, l->cg * k, l->cb * k);
    }
  }
  for (int i = 0; i < nclights; i++) {
    CLight *l = &clights[i];
    if (l->kind == 3 && interior) r_glow(l->x, l->y, l->z, 0.5f, l->r * 0.35f, l->g * 0.35f, l->b * 0.35f);
    if (l->kind == 1 && interior) r_glow(l->x, l->y, l->z, 0.9f, l->r * 0.2f, l->g * 0.2f, l->b * 0.2f);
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

/* najbliższa widoczna powierzchnia na odcinku a..b: 1 świat, 2 szyba gabloty, 0 nic, -1 = nie ma siatek (testy bez grafiki) */
int city_ray(V3 a, V3 b, KxRayHit *h) {
  if (!g_render || !Mp) return -1;
  if (Mp->city) return town_ray(a, b, h);
  if (!RM->tri) return -1;
  int r = kxtris_ray(RM->tri, a, b, h); return kxtris_ray(RM->triG, a, b, h) ? 2 : r;
}
void city_draw(void) {
  if (Mp && Mp->city) town_draw(fminf(g_viewFar, r_fog_far())), mi_grass(0), r_water(CLAMP(g_alpha, 0, 1) / 60); /* za gęstą mgłą i tak nic nie widać */
  else { r_draw(&RM->mesh, NULL, 0); if (RM->glass.vao) r_draw_glass(&RM->glass, NULL, 0x22FFFFFF); }
}
void city_draw_frozen(void) { /* ruchome rzeczy pokoju, który nie ma teraz fizyki */
  if (Mp->city) return;
  for (int i = 0; i < ndyn; i++) {
    const DynProp *d = &dyn[i]; M4 p = RM->posed ? RM->pose[i] : rest_pose(d); V3 b = v3(p.m[12], p.m[13], p.m[14]);
    M4 m = m4_mul(p, m4_mul(m4_translate(0, -d->he.y, 0), m4_scale(d->scale, d->scale, d->scale)));
    if (g_spaceK != 1) m = m4_mul(m4_translate(b.x, b.y, b.z), m4_mul(r_space(), m4_mul(m4_translate(-b.x, -b.y, -b.z), m)));
    r_draw(&MODELS[d->md], &m, 0);
  }
}
