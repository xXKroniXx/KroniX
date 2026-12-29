/* Wnętrze w każdym budynku miasta. Zwykłe mapy opisują tylko miejsca fabuły; resztę (klatki schodowe z mieszkaniami, domy,
 * biurowce, hale, hotel, kino, sklepy bez własnej mapy) układamy w chwili wejścia z planów (domy_plan.h) i ziarna budynku,
 * więc każdy adres wygląda inaczej, ale zawsze tak samo. Wolne są dwie mapy: A = wejście z ulicy, B = to, co w środku A
 * (mieszkanie, pokój, sala). Lokatorzy to ci sami ludzie, którzy chodzą po ulicach: śpią, gotują, pracują według planu dnia.
 * Do tego pukanie, włamania z wytrychem, przeszukiwanie, własne mieszkania ze schowkiem, wynajem. */
#include "miasto.h"
#include "engine.h"
#include "lokale.h"
#include "assets.h"
#include "town_int.h"
#include "kx_ui.h"
#include "domy_plan.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
enum { PL_NONE, PL_KLATKA, PL_MIESZK, PL_DOM, PL_WILLA, PL_HOL, PL_BIURO, PL_HALA, PL_FABRYKA, PL_SZOPA, PL_HOTEL, PL_HPIETRO, PL_POKOJ, PL_KINO, PL_SALA, PL_KOSCIOL, PL_BANK, PL_SKLEP };
typedef struct { u8 kind, sign, fl, nfl, per, intr; short flat, bld; unsigned seed; char adr[40]; } Pl; /* fl: piętro; per: mieszkań na piętrze; intr: bez zaproszenia */
enum { FR_DOOR, FR_BELOW, FR_ABOVE, FR_LIFT, FR_FLAT };
static struct { Pl p; int slot, from, on; } pend;
static Pl slotP[2];
static int slotM[2] = {-1, -1};
static struct { int x, y, dir; } backA;     /* gdzie stanąć na mapie A po wyjściu z B */

enum { DA_FLAT, DA_UP, DA_DOWN, DA_LIFT, DA_SALA, DA_BACK }; /* przejścia WARP_DOM: EntDef.toX, numer w toY */
enum { HK_NONE, HK_OSOBA, HK_LUP, HK_LOZKO, HK_SCHOWEK, HK_SZAFA, HK_LADA, HK_RECEPCJA, HK_BILETY, HK_SPIS };
typedef struct { u8 kind, done; short a; } Hak; /* za co odpowiada encja: EntDef.person - 1 */
#define NHAK 90
static Hak hak[2][NHAK]; static int nhak[2];
enum { ST_ZAJETY, ST_SPI, ST_KRZYK, ST_STRACH };
typedef struct { Osoba o; u8 st, given; float t, noise; } Lok; /* ktoś we wnętrzu */
#define NLOK 40
static Lok lok[2][NLOK]; static int nlok[2];

/* własne mieszkania */
#define MAXOWN 12
typedef struct { short bld, flat, nfl, per; u8 rent, lux, let; int price; unsigned style; char adr[40]; float x, z; CarTrunk box; } Own; /* rent: czynsz dzienny (0 = kupione); let: dochód od lokatorów */
static Own own[MAXOWN]; static int nown;
#define NROB 32
static struct { unsigned key; int day; } rob[NROB]; static int irob; /* obrobione mieszkania: przez parę dni nie ma czego szukać */
static struct { unsigned key; int day; u8 r; } mem[24]; static int imem;  /* co odpowiedzieli dziś pod tymi drzwiami */
static struct { int bld, flat, day; } hotel = {-1, -1, -1};             /* wynajęty pokój: do południa dnia day */

/* bieżąca scena */
static struct {
  int crime; float doorX, doorZ; char crimeAdr[40]; /* zgłoszenie czeka, aż wyjdziemy na ulicę */
  LockGame lk; int lock; EntDef *lockE; int lockBld, loud; float sus, kt;       /* zamek: encja drzwi albo budynek od ulicy */
  int srch; float srchT; Ent *srchE;               /* przeszukiwanie */
  int ask, askFlat, day; float robT;
} D;

static unsigned hh(unsigned a, unsigned b) { a ^= b * 0x9e3779b9u; a ^= a >> 15; a *= 0x2c1b3c6du; a ^= a >> 12; a *= 0x297a2d39u; return a ^ a >> 15; }
static const CityDef *city(void) { for (int i = 0; i < S.nmaps; i++) if (S.maps[i].city) return S.maps[i].city; return NULL; }
int domy_slot(int map) { return map < 0 ? -1 : map == slotM[0] ? 0 : map == slotM[1] ? 1 : -1; }
static int here(void) { return domy_slot(W.map); }
static int inv(const char *id) { int i = item_find(id); return i >= 0 ? H.inv[i] : 0; }
static void inv_add(const char *id, int n) { int i = item_find(id); if (i >= 0) H.inv[i] = CLAMP(H.inv[i] + n, 0, 99); }
static int hour(void) { return H.clock / 60; }
static int open_h(int a, int b) { int h = hour(); return a < b ? h >= a && h < b : h >= a || h < b; }
static unsigned flat_key(int bld, int flat) { return hh(0x7a11u + (unsigned)bld * 131u, (unsigned)flat + 3u) | 1; }
static int own_find(int bld, int flat) { for (int i = 0; i < nown; i++) if (own[i].bld == bld && own[i].flat == flat) return i; return -1; }
static int robbed(unsigned key) { for (int i = 0; i < NROB; i++) if (rob[i].key == key && H.day - rob[i].day < 5) return 1; return 0; }

/* ---------------------------------------------------------------- budynki: drzwi od ulicy */
static struct { float x, z, nx, nz; u8 kind; } *dr; static int ndr;
static const struct { u8 kind, o, c; const char *name; } BK[] = { /* styl budynku -> wnętrze, godziny otwarcia */
  [BS_TENEMENT] = {PL_KLATKA, 0, 24, "Kamienica"}, [BS_TWOFLAT] = {PL_KLATKA, 0, 24, "Dom dwurodzinny"}, [BS_BUNGALOW] = {PL_DOM, 0, 24, "Dom"}, [BS_OFFICE] = {PL_HOL, 7, 19, "Biurowiec"}, [BS_DECO] = {PL_HOL, 7, 20, "Wieżowiec"},
  [BS_WAREHOUSE] = {PL_HALA, 6, 18, "Magazyn"}, [BS_FACTORY] = {PL_FABRYKA, 5, 22, "Fabryka"}, [BS_SHED] = {PL_SZOPA, 7, 17, "Szopa"}, [BS_THEATRE] = {PL_KINO, 14, 24, "Majestic Theatre"}, [BS_CHURCH] = {PL_KOSCIOL, 6, 21, "Kościół"},
  [BS_HOUSE] = {PL_WILLA, 0, 24, "Willa"}, [BS_HOTEL] = {PL_HOTEL, 0, 24, "Grand Hotel"}, [BS_BANK] = {PL_BANK, 9, 16, "Lake State Bank"}, [BS_DEPOT] = {0}, [BS_GARAGE] = {0}};
static void doors_scan(void) {
  const CityDef *C = city(); const MapDef *m = &S.maps[W.map];
  if (!C || dr || !m->city || Mi) return; /* nowe miasto ma wnętrza wprost za drzwiami (lokale.c) */
  dr = calloc((size_t)C->nb + 1, sizeof *dr); ndr = C->nb;
  for (int i = 0; i < ndr; i++) {
    int st = C->b[i].style;
    if (st >= (int)(sizeof BK / sizeof *BK) || !BK[st].kind || !bld_door(i, &dr[i].x, &dr[i].z, &dr[i].nx, &dr[i].nz)) continue;
    dr[i].kind = BK[st].kind;
    for (int k = 0; k < m->nents; k++) if (m->ents[k].type == ENT_WARP && fabsf(m->ents[k].x + 0.5f - dr[i].x) < 1.3f && fabsf(m->ents[k].y + 0.5f - dr[i].z) < 1.3f) dr[i].kind = 0; /* ma własną mapę */
  }
}
static int door_ahead(void) { /* budynek, przed którego drzwiami stoi gracz */
  if (!dr || !S.maps[W.map].city) return -1;
  float fx = sinf(W.yaw), fz = cosf(W.yaw), bd = 1.15f; int b = -1;
  for (int i = 0; i < ndr; i++) {
    if (!dr[i].kind) continue;
    float dx = dr[i].x - W.px, dz = dr[i].z - W.pz; if (fabsf(dx) > 1.2f || fabsf(dz) > 1.2f) continue;
    float d = sqrtf(dx * dx + dz * dz); if (d < bd && fx * -dr[i].nx + fz * -dr[i].nz > 0.5f) { bd = d; b = i; }
  }
  return b;
}
static void address(int bld, float x, float z, char *o, int n) { /* „1420 HALSTED ST.” */
  const char *s = NULL; float nx = bld >= 0 && dr ? dr[bld].nx : 0;
  for (int r = 0; r < 9 && !s; r++) { float q = 1.0f + r * 0.9f; s = town_street_name(x + (bld >= 0 ? dr[bld].nx : 0) * q, z + (bld >= 0 ? dr[bld].nz : 1) * q, nx != 0); }
  snprintf(o, (size_t)n, "%s %d", s && *s ? s : "Zaułek", (int)(nx != 0 ? z * 8 + 100 + (nx > 0) : x * 8 + 101 - (bld >= 0 && dr[bld].nz > 0)));
}

/* ---------------------------------------------------------------- lokatorzy */
typedef struct { Osoba o[6]; int n; u8 vacant, rich; int own; unsigned seed; } Flat;
static int adult_job(unsigned h, int sex) { static const u8 F[6] = {J_HOUSEWIFE, J_CLERK, J_SHOP, J_HOUSEWIFE, J_PENSIONER, J_ARTIST}, M_[7] = {J_WORKER, J_CLERK, J_SHOP, J_WORKER, J_PENSIONER, J_WORKER, J_ARTIST}; return sex ? F[h % 6] : M_[h % 7]; }
static void flat_info(const Pl *p, int flat, Flat *f) {
  memset(f, 0, sizeof *f);
  int nf = p->nfl * p->per; if (nf < 1) nf = 1;
  unsigned s = f->seed = flat_key(p->bld, flat); int hot = p->kind == PL_HOTEL || p->kind == PL_HPIETRO || p->kind == PL_POKOJ;
  f->own = own_find(p->bld, flat); f->rich = p->kind == PL_WILLA || (s >> 9) % 7 == 0;
  if (hot) { /* goście hotelowi zmieniają się codziennie */
    s = f->seed ^ (unsigned)(H.day / 2) * 7919u; f->own = -1; f->rich = 1;
    if (hh(s, 1) % 5 < 2 || (hotel.bld == p->bld && hotel.flat == flat)) { f->vacant = 1; return; }
    people_make(s, hh(s, 2) & 1 ? J_BOSS : J_NIGHT, -1, &f->o[f->n++]);
    if (hh(s, 3) % 3 == 0) people_make(s + 9, J_NIGHT, !f->o[0].sex, &f->o[f->n++]);
    return;
  }
  Osoba r[24]; int n = people_home(p->bld, r, 24);
  for (int i = 0; i < n && f->n < 2; i++) if ((i * 5 + (int)(hh((unsigned)p->bld, 4) % (unsigned)nf)) % nf == flat) f->o[f->n++] = r[i];
  if (f->own >= 0 && !own[f->own].let) { f->n = 0; return; }
  if (!f->n && f->own < 0 && s % 6 == 0) { f->vacant = 1; return; }
  if (!f->n) people_make(s, -1, -1, &f->o[f->n++]);
  if (f->o[0].job == J_KID || f->o[0].job == J_BUM) { Osoba k = f->o[0]; int sx = (int)(hh(s, 11) & 1); people_make(s + 1, adult_job(hh(s, 12), sx), sx, &f->o[0]); if (k.job == J_KID) f->o[f->n++] = k; }
  unsigned sur = f->o[0].seed;
  if (f->n < 3 && f->o[0].job != J_THUG && hh(s, 5) % 5 < 3) { int sx = !f->o[0].sex; people_make(s + 31, adult_job(hh(s, 6), sx), sx, &f->o[f->n++]); }
  int kids = (int)(hh(s, 7) % 4) - 1; if (f->n < 2 || f->o[0].job == J_PENSIONER) kids = 0;
  while (kids-- > 0 && f->n < 5) { people_make(s + 57u * (unsigned)f->n, J_KID, -1, &f->o[f->n]); f->n++; }
  for (int i = 0; i < f->n; i++) f->o[i].sur = sur;
}
static void full_name(const Osoba *o, char *b, int n) { const char *a, *c; people_names(o, &a, &c); snprintf(b, (size_t)n, "%s %s", a, c); }
static void flat_label(const Pl *p, int flat, const Flat *f, char *b, int n) {
  const char *sn = ""; if (f->n) people_names(&f->o[0], NULL, &sn);
  int hot = p->kind == PL_HOTEL || p->kind == PL_HPIETRO; char t[48];
  if (hot) snprintf(t, sizeof t, "Pokój %d%02d", p->fl + 1, flat % p->per + 1); else if (p->kind == PL_DOM || p->kind == PL_WILLA) snprintf(t, sizeof t, "%s", p->adr); else snprintf(t, sizeof t, "Mieszkanie %d", flat + 1);
  if (f->own >= 0) snprintf(b, (size_t)n, "%s \xe2\x80\x94 %s", t, own[f->own].let ? "twoi lokatorzy" : "twoje");
  else if (hot) snprintf(b, (size_t)n, "%s%s", t, hotel.bld == p->bld && hotel.flat == flat ? " \xe2\x80\x94 twój" : "");
  else if (f->vacant) snprintf(b, (size_t)n, "%s \xe2\x80\x94 do wynajęcia", t);
  else snprintf(b, (size_t)n, "%s \xe2\x80\x94 %s", t, sn);
}

/* ---------------------------------------------------------------- układanie mapy */
static MapDef *md; static int gs; static u8 occ[64][64];
static const int D4[4][3] = {{0, -1, DIR_UP}, {0, 1, DIR_DOWN}, {-1, 0, DIR_LEFT}, {1, 0, DIR_RIGHT}};
static int gt(int x, int y) { return x < 0 || y < 0 || x >= md->w || y >= md->h ? 'x' : TL(md, x, y); }
static int floor_at(int x, int y) { int c = gt(x, y); return tile_kind(c) == K_FLOOR; }
static int hook(int kind, int a) { if (nhak[gs] >= NHAK) return 0; hak[gs][nhak[gs]] = (Hak){(u8)kind, 0, (short)a}; return ++nhak[gs]; }
static EntDef *ent(int type, int x, int y, int dir) {
  if (md->nents >= MAX_ENTS) return NULL;
  EntDef *d = &md->ents[md->nents++]; memset(d, 0, sizeof *d);
  d->type = type; d->x = x; d->y = y; d->dir = dir; d->script = -1;
  for (int k = 0; k < 3; k++) d->condVar[k] = -1;
  snprintf(d->id, sizeof d->id, "g%d", md->nents); snprintf(d->sprite, sizeof d->sprite, "-");
  return d;
}
static void warp(int x, int y, int act, int n) { EntDef *d = ent(ENT_WARP, x, y, 0); if (d) { d->toMap = act == DA_BACK && gs == 0 ? WARP_BACK : WARP_DOM; d->toX = act; d->toY = n; } }
static int beside(int x, int y, int *fx, int *fy, int *dir, int back) { /* wolna podłoga przy meblu, przodem (back: tyłem) do niego */
  static const int OP[4] = {DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT};
  for (int k = 0; k < 4; k++) { int a = x + D4[k][0], b = y + D4[k][1]; if (!floor_at(a, b) || occ[b][a]) continue; *fx = a; *fy = b; *dir = back ? D4[k][2] : OP[k]; return 1; }
  return 0;
}
/* rzecz do użycia na meblu: niewidoczny uchwyt */
static void grip(int x, int y, int kind, int a) { int fx, fy, dir; if (!beside(x, y, &fx, &fy, &dir, 1)) return; EntDef *d = ent(ENT_OBJ, x, y, dir); if (d) d->person = hook(kind, a); }
static EntDef *man(const Osoba *o, int st, int x, int y, int dir) {
  if (nlok[gs] >= NLOK) return NULL;
  EntDef *d = ent(ENT_NPC, x, y, dir); if (!d) return NULL;
  lok[gs][nlok[gs]] = (Lok){*o, (u8)st, 0, 0, 0};
  d->vk = o->kind + 1; d->vseed = o->seed; d->athome = md->theme == TH_HOME || md->theme == TH_RICH || md->theme == TH_OFFICE || o->job == J_SHOP; d->person = hook(HK_OSOBA, nlok[gs]++);
  if (x >= 0 && y >= 0 && x < 64 && y < 64) occ[y][x] = 1;
  return d;
}
static int clip(const char *n) { return human_clip(n) + 1; }
typedef struct { short tile; u8 sit, sex, prop; const char *clip; } Zaj; /* zajęcie przy meblu: sex 0 każdy, 1 kobieta, 2 mężczyzna, 3 dziecko, 4 dorosły */
static int busy_at(const Osoba *o, const Zaj *z, int nz, unsigned h) { /* znajdź mebel i ustaw przy nim człowieka */
  int kid = o->job == J_KID;
  for (int t = 0; t < 14; t++) {
    const Zaj *q = &z[hh(h, (unsigned)t) % (unsigned)nz];
    if ((q->sex == 1 && (!o->sex || kid)) || (q->sex == 2 && (o->sex || kid)) || (q->sex == 3 && !kid) || (q->sex == 4 && kid)) continue;
    int n = 0, px = 0, py = 0; /* losowy z pasujących kafli */
    for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1; x++) {
      int c = gt(x, y), ok = q->tile == '_' ? tile_kind(c) == K_FLOOR && c != 'y' && !occ[y][x] : c == q->tile; if (!ok) continue;
      if (hh(h ^ (unsigned)(x * 71 + y * 977), 5) % (unsigned)++n == 0) { px = x; py = y; }
    }
    if (!n) continue;
    int fx = px, fy = py, dir = (int)(hh(h, 6) % 4);
    if (q->tile != '_' && !beside(px, py, &fx, &fy, &dir, q->sit)) continue;
    EntDef *d = man(o, ST_ZAJETY, fx, fy, dir); if (!d) return 0;
    d->clip = (short)(q->clip ? clip(q->clip) : 0); d->prop = q->prop; d->seat = q->sit;
    return 1;
  }
  return 0;
}
static const Zaj Z_DOM[] = {{'1', 0, 1, 0, "brew"}, {'1', 0, 0, 0, "soup"}, {'2', 0, 4, 0, "wash"}, {DR_KTABLE, 1, 4, PR_PAPER, "read_paper"}, {DR_KTABLE, 1, 0, 0, NULL}, {'4', 1, 0, 0, NULL}, {'5', 1, 4, PR_PAPER, "read_paper"}, {'4', 1, 2, PR_CIG, "smoke"},
  {DR_SEWING, 0, 1, 0, "sew"}, {'u', 0, 4, 0, "chin_think"}, {'_', 0, 1, PR_BROOM, "broom"}, {'_', 0, 0, 0, "idle_look"}, {'_', 0, 3, 0, "dice"}, {'_', 0, 3, 0, "sit_ground"}, {'_', 0, 2, 0, "pockets"}, {'6', 0, 4, 0, "comb"}, {DR_TABLE, 1, 0, 0, NULL}};
static const Zaj Z_HALA[] = {{'X', 0, 0, 0, "pick_box"}, {'X', 0, 0, 0, "bend_work"}, {'k', 0, 0, 0, "chin_think"}, {'_', 0, 0, PR_BROOM, "broom"}, {'X', 0, 0, 0, "hammer"}, {'_', 0, 0, PR_CIG, "smoke"}};
static const Zaj Z_FAB[] = {{'m', 0, 0, 0, "wrench"}, {'m', 0, 0, 0, "hammer"}, {'m', 0, 0, 0, "bend_work"}, {DR_WORKBENCH, 0, 0, 0, "saw"}, {DR_WORKBENCH, 0, 0, 0, "hammer"}, {'V', 0, 0, 0, "soup"}, {'X', 0, 0, 0, "pick_box"}, {'_', 0, 0, PR_BROOM, "broom"}, {'m', 0, 0, 0, "wrench"}};
static const Zaj Z_KLIENT[] = {{'S', 0, 0, 0, "chin_think"}, {'S', 0, 0, 0, "idle_look"}, {DR_SHOWCASE, 0, 0, 0, "chin_think"}, {'_', 0, 0, 0, "idle_wait"}, {DR_KTABLE, 1, 0, 0, NULL}, {'b', 1, 2, 0, NULL}, {'b', 1, 2, PR_CIG, "smoke"}, {'5', 1, 2, PR_PAPER, "read_paper"}, {DR_SEATS, 1, 4, PR_PAPER, "read_paper"}, {DR_POOL, 0, 2, 0, "idle_hip"}};
static const Zaj Z_HOL[] = {{'_', 0, 4, PR_CASE, "check_watch"}, {'4', 1, 4, PR_PAPER, "read_paper"}, {'5', 1, 4, PR_PAPER, "read_paper"}, {'5', 1, 4, PR_CIG, "smoke"}, {'4', 1, 4, 0, NULL}, {'_', 0, 4, 0, "idle_wait"}, {'P', 0, 0, 0, "chin_think"}};

static const char *const *PLANY[] = {FL0, FL1, FL2, FL3, FL4, FL5, FL6};
static const char *const *plan_flat(const Pl *p, unsigned seed) {
  if (p->per == 1) return hh(seed, 21) & 1 ? FL5 : FL2; /* całe piętro */
  return PLANY[hh(seed, 21) % 7];
}
static void sleep_in(const Osoba *o, unsigned h) { /* do wolnego łóżka; dwoje w jednym się nie zmieści */
  int n = 0, bx = 0, by = 0, fx, fy, dir;
  for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1; x++) if (gt(x, y) == 'B' && !occ[y][x] && hh(h, (unsigned)(x + y * 64)) % (unsigned)++n == 0) { bx = x; by = y; }
  if (!n || !beside(bx, by, &fx, &fy, &dir, 1)) return;
  EntDef *d = man(o, ST_SPI, fx, fy, dir); if (d) { d->lie = 1; occ[by][bx] = 1; occ[fy][fx] = 0; }
}
static void folk_home(const Flat *f, int skip) { /* domownicy według planu dnia */
  for (int i = 0; i < f->n; i++) {
    unsigned h = hh(f->o[i].seed, (unsigned)(H.day * 24 + hour()));
    if (i == skip || people_at(&f->o[i]) != AT_HOME) continue;
    if (people_asleep(&f->o[i])) sleep_in(&f->o[i], h); else busy_at(&f->o[i], Z_DOM, (int)(sizeof Z_DOM / sizeof *Z_DOM), h);
  }
}
static void loot_grips(int own_) { /* co można przeszukać */
  int n = 0;
  for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1 && n < 10; x++) {
    int c = gt(x, y); if (!strchr("63dK", c < 128 ? c : 1) && c != DR_SAFE && c != DR_CABINET && c != DR_ICEBOX && c != DR_SIDEBOARD) continue;
    if (c == 'K' && gt(x - 1, y) == 'K') continue;
    if (own_) { if (c == '6') grip(x, y, HK_SCHOWEK, 0); else if (c == '3') grip(x, y, HK_SZAFA, 0); continue; }
    grip(x, y, HK_LUP, c); n++;
  }
  if (own_) for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1; x++) if (gt(x, y) == 'B') grip(x, y, HK_LOZKO, 0);
}
static void copy_plan(const char *map) { /* kościół i bank: układ jak na mapie fabularnej, bez jej postaci */
  int i = map_find(map); if (i < 0) return;
  const MapDef *m = &S.maps[i];
  md->w = m->w; md->h = m->h; md->ceil = m->ceil; md->lampStyle = m->lampStyle; memcpy(md->tint, m->tint, sizeof md->tint);
  for (int y = 0; y < m->h; y++) memcpy(md->tiles[y], m->tiles[y], (size_t)m->w);
  for (int k = 0; k < m->nents; k++) if (m->ents[k].type == ENT_WARP) { warp(m->ents[k].x, m->ents[k].y, DA_BACK, 0); break; }
  if (!md->nents) for (int x = 0; x < md->w; x++) if (TL(md, x, md->h - 1) == 'D') { warp(x, md->h - 1, DA_BACK, 0); break; }
}

/* sklepy z szyldem, który nie ma własnej mapy */
typedef struct { u8 sign; const char *name, *say; const char *const *plan; u8 th, goods, sex, o, c; const char *it[6]; const char *svc; short price; u8 eff; } Skl;
enum { EF_NONE, EF_HEAL, EF_HIDE, EF_LOCK, EF_QUIET, EF_POOL, EF_FENCE, EF_MUSIC };
static const Skl SK[] = {
  {2, "Fryzjer", "Siadaj pan. Golenie, strzyżenie, a plotki gratis.", S1, TH_SALON, GD_KOSMETYKI, 0, 8, 19, {0}, "Golenie i strzyżenie", 2, EF_HIDE},
  {4, "Artykuły żelazne", "Gwoździe na funty, zamki na sztuki. Czego trzeba?", S0, TH_HARDWARE, GD_NARZEDZIA, 0, 8, 18, {"narzedzia", "kanister", "wytrychy", "lom"}, 0, 0, 0},
  {5, "Pralnia", "Krochmalimy, prasujemy i nie pytamy, skąd te plamy.", S0, TH_SHOP, GD_TKANINY, 1, 7, 19, {0}, "Czysta koszula i wyprasowany garnitur", 3, EF_HIDE},
  {8, "Trattoria Bella Napoli", "Benvenuto! Makaron dziś taki, że mama by płakała.", S2, TH_RESTAURANT, GD_ALKOHOL, 0, 11, 23, {"spaghetti", "zupa", "stek", "kawa", "whisky"}, 0, 0, 0},
  {11, "Krawiec", "Dla pana dwurzędowy, prążek. Na jutro? Na zaraz, jeśli trzeba.", S4, TH_ATELIER, GD_TKANINY, 0, 9, 18, {"kamizelka"}, "Nowy garnitur na miarę", 25, EF_HIDE},
  {20, "Diner", "Kawa, stek, placek z wiśniami. Dolewka za darmo, skarbie.", S2, TH_RESTAURANT, GD_SPOZYWCZE, 1, 5, 1, {"kawa", "kanapka", "stek", "zupa", "paczek"}, 0, 0, 0},
  {21, "Kwiaciarnia", "Róże, goździki, chryzantemy. Na wesele czy na pogrzeb?", S4, TH_SHOP, GD_KWIATY, 1, 8, 18, {"kwiaty"}, 0, 0, 0},
  {22, "Księgarnia", "Proszę szukać do woli. Niektórych tytułów nie trzymam na widoku.", S0, TH_ATELIER, GD_KSIAZKI, 0, 9, 19, {0}, "Podręcznik ślusarza (zamki ustępują łatwiej)", 18, EF_LOCK},
  {23, "Jubiler", "Złoto, srebro, zegarki. Kupuję też od osób prywatnych, bez świadectw.", S0, TH_PAWN, GD_BIZUTERIA, 0, 10, 18, {0}, "Sprzedaj kosztowności", 0, EF_FENCE},
  {24, "Szewc", "Obcasy, zelówki, sznurowadła. Pół godziny i chodzi pan jak nowy.", S4, TH_ATELIER, GD_BUTY, 0, 8, 18, {0}, "Miękkie zelówki (cichszy krok)", 6, EF_QUIET},
  {25, "Sklep muzyczny", "Trąbka, saksofon, płyty prosto z Nowego Orleanu.", S0, TH_SHOP, GD_RADIA, 0, 10, 19, {0}, "Posłuchaj nowej płyty", 1, EF_MUSIC},
  {31, "Sala bilardowa", "Dziesięć centów za partię. O większe stawki pytać przy stole.", S3, TH_BAR, GD_ALKOHOL, 0, 12, 3, {"piwo", "whisky", "cygaro"}, "Partia bilardu o $10", 10, EF_POOL},
  {38, "Kapelusze", "Fedora robi człowieka. A nowa fedora robi nowego człowieka.", S0, TH_SHOP, GD_KAPELUSZE, 0, 9, 18, {0}, "Nowy kapelusz (trudniej cię poznać)", 8, EF_HIDE},
  {39, "Rzeźnik", "Świeże, z samych Stockyards. Kiełbasa jeszcze ciepła.", S0, TH_SHOP, GD_MIESO, 0, 7, 18, {"stek", "kanapka"}, 0, 0, 0},
  {40, "Targ rybny", "Sieja z jeziora, dorsz z lodu. Zupy też gotujemy.", S0, TH_SHOP, GD_MIESO, 1, 6, 16, {"zupa"}, 0, 0, 0},
  {41, "Radio", "Superheterodyna! Łapie Nowy Jork jak lokalną.", S0, TH_SHOP, GD_RADIA, 0, 9, 19, {0}, "Posłuchaj audycji", 1, EF_MUSIC},
  {42, "Atelier fotograficzne", "Portret, ślub, komunia. Do dokumentów też robię, różnych dokumentów.", S4, TH_ATELIER, GD_AKTA, 0, 9, 19, {0}, "Nowe papiery na nowe nazwisko", 60, EF_HIDE},
  {43, "Lodziarnia", "Waniliowe, czekoladowe i pistacjowe. W zimie też kupują!", S2, TH_RESTAURANT, GD_KOSMETYKI, 1, 10, 22, {"ciastka", "paczek", "kawa"}, 0, 0, 0},
  {44, "Zabawki", "Kolejka na sprężynę, lalki z porcelany. Dla syna czy dla siebie?", S0, TH_SHOP, GD_ZABAWKI, 0, 9, 18, {"kwiaty"}, 0, 0, 0},
  {45, "Futra", "Norki, lisy, karakuły. Skup dyskretny, od zaplecza.", S0, TH_SHOP, GD_KAPELUSZE, 1, 10, 18, {0}, "Sprzedaj kosztowności", 0, EF_FENCE},
};
static const Skl *skl(int sign) { for (unsigned i = 0; i < sizeof SK / sizeof *SK; i++) if (SK[i].sign == sign) return &SK[i]; return NULL; }

static void gen(const Pl *p, int from, int *ex, int *ey, int *edir) {
  static const char *const FIRMA[] = {"Prairie Insurance", "Lake Shore Realty", "Dearborn & Sons, adwokaci", "Midwest Grain Co.", "Wabash Shipping", "Continental Ledger", "Illinois Steel, zarząd", "Kancelaria Whitcomb", "Union Freight", "Harper, rachunkowość"};
  gs = domy_slot(slotM[pend.slot]); md = &S.maps[slotM[pend.slot]];
  nhak[gs] = nlok[gs] = 0; memset(occ, 0, sizeof occ);
  memset(md->tiles, 0, sizeof md->tiles[0] * 64);
  md->nents = 0; md->dressed = 0; md->goods = 0; md->lampStyle = 0; md->ceilStyle = 0; md->tint[0] = md->tint[1] = md->tint[2] = 0; md->bg[0] = 0; md->music[0] = 0; md->ambient = 0;
  md->interior = 1; md->night = 120; md->ceil = 1.5f; md->ex = -1; md->city = NULL;
  slotP[gs] = *p;
  Flat f; memset(&f, 0, sizeof f); f.own = -1;
  unsigned sd = p->seed; int dress = 1, mirror = (int)(hh(p->seed, 22) & 1), work = 0; const char *const *pl = NULL; const Skl *sk = NULL;
  const char *base = "_"; char lab[80];
  switch (p->kind) {
    case PL_KLATKA: pl = p->per == 1 ? K1 : K4; md->theme = TH_STAIRS; md->ceilStyle = 2; md->lampStyle = 3; md->ceil = 1.7f; mirror = (int)(hh((unsigned)p->bld, 22) & 1); if (p->fl) snprintf(md->name, sizeof md->name, "%s, %d. piętro", p->adr, p->fl); else snprintf(md->name, sizeof md->name, "%s", p->adr); sd = hh((unsigned)p->bld, 5); break;
    case PL_MIESZK: case PL_DOM: case PL_WILLA:
      flat_info(p, p->flat, &f); md->theme = f.rich ? TH_RICH : TH_HOME; sd = f.seed;
      if (f.own >= 0) { sd ^= own[f.own].style * 7919u; md->theme = own[f.own].lux ? TH_RICH : TH_HOME; }
      pl = p->kind == PL_WILLA ? W0 : p->kind == PL_DOM ? D0 : plan_flat(p, f.seed);
      mirror = (int)(hh(f.seed, 22) & 1); dress = !f.vacant; md->ceil = p->kind == PL_WILLA ? 1.8f : 1.5f; md->ceilStyle = md->theme == TH_RICH ? 0 : 2;
      flat_label(p, p->flat, &f, lab, sizeof lab); snprintf(md->name, sizeof md->name, "%.47s", lab); break;
    case PL_HOL: pl = HOL; md->theme = TH_BANK; md->ceil = 2.2f; snprintf(md->name, sizeof md->name, "%s", p->adr); base = "q"; break;
    case PL_BIURO: pl = BIU; md->theme = TH_OFFICE; md->goods = GD_AKTA + 1; md->ceil = 1.7f; sd = hh(p->seed, 40u + p->fl); snprintf(md->name, sizeof md->name, "%s, %d. piętro", FIRMA[hh(sd, 3) % 10], p->fl); break;
    case PL_HALA: case PL_FABRYKA: case PL_SZOPA: pl = p->kind == PL_HALA ? HAL : p->kind == PL_FABRYKA ? FAB : SZO; md->theme = p->kind == PL_FABRYKA ? TH_FOUNDRY : TH_WAREHOUSE; md->goods = GD_NARZEDZIA + 1; md->ceil = p->kind == PL_SZOPA ? 1.8f : 2.7f; md->ambient = AMB_WAREHOUSE; snprintf(md->bg, sizeof md->bg, "metal"); base = "o";
      snprintf(md->name, sizeof md->name, "%s, %s", BK[p->kind == PL_HALA ? BS_WAREHOUSE : p->kind == PL_FABRYKA ? BS_FACTORY : BS_SHED].name, p->adr); break;
    case PL_HOTEL: pl = HTL; md->theme = TH_HOTEL; md->ceil = 2.2f; snprintf(md->music, sizeof md->music, "bar"); snprintf(md->name, sizeof md->name, "Grand Hotel"); mirror = 0; break;
    case PL_HPIETRO: pl = HPI; md->theme = TH_HOTEL; md->ceil = 1.7f; mirror = 0; snprintf(md->name, sizeof md->name, "Grand Hotel, %d. piętro", p->fl); break;
    case PL_POKOJ: flat_info(p, p->flat, &f); pl = hh(f.seed, 21) & 1 ? P0 : P1; md->theme = TH_RICH; mirror = (int)(hh(f.seed, 22) & 1); sd = f.seed; snprintf(md->name, sizeof md->name, "Grand Hotel, pokój %d%02d", p->fl + 1, p->flat % p->per + 1); break;
    case PL_KINO: pl = KIN; md->theme = TH_CINEMA; md->ceil = 2.2f; md->goods = GD_BAR + 1; mirror = 0; snprintf(md->music, sizeof md->music, "bar"); snprintf(md->name, sizeof md->name, "Majestic Theatre"); break;
    case PL_SALA: pl = SAL; md->theme = TH_CINEMA; md->ceil = 2.8f; mirror = 0; dress = 0; snprintf(md->name, sizeof md->name, "Majestic Theatre, sala"); md->lampStyle = 5; md->ceilStyle = 5; break;
    case PL_KOSCIOL: md->theme = TH_CHURCH; md->ambient = AMB_CHURCH; snprintf(md->music, sizeof md->music, "kosciol"); copy_plan("kosciol"); snprintf(md->name, sizeof md->name, "Kościół, %s", p->adr); base = "_"; break;
    case PL_BANK: md->theme = TH_BANK; md->goods = GD_AKTA + 1; md->ambient = AMB_CHURCH; copy_plan("op_bank"); snprintf(md->name, sizeof md->name, "Lake State Bank"); base = "q"; break;
    case PL_SKLEP: sk = skl(p->sign); if (!sk) sk = &SK[1]; pl = sk->plan; md->theme = sk->th; md->goods = sk->goods + 1; md->ceil = 1.7f; snprintf(md->name, sizeof md->name, "%s", sk->name); break;
  }
  md->seed = (int)(sd ^ (unsigned)p->kind * 7717u); if (!md->seed) md->seed = 1;
  /* plan -> kafle; znaki specjalne na wolną podłogę albo drzwi */
  int px = -1, py = -1, k = 0, nd = 0, lx = -1, ly = -1;
  if (pl) {
    md->h = 0; md->w = (int)strlen(pl[0]);
    static struct { short x, y; char c; } mk[24]; int nm = 0;
    for (; pl[md->h]; md->h++) for (int x = 0; x < md->w; x++) {
      char c = pl[md->h][mirror ? md->w - 1 - x : x]; int t = c;
      if (c == '+' && mirror) c = '*'; else if (c == '*' && mirror) c = '+'; /* stół bilardowy zajmuje dwa kafle od lewej */
      for (unsigned q = 0; q < sizeof LEG / sizeof *LEG; q++) if (LEG[q].c == c) t = LEG[q].t;
      if (c == '^' && p->fl >= p->nfl - 1) t = '_';
      if (c == '%' && p->fl == 0) t = x == (mirror ? md->w - 3 : 2) ? DR_MAILBOX : '_';
      if (c == '@' && (p->kind == PL_KLATKA && p->fl > 0)) t = 'Q';
      if (strchr("@!&^%~", c) && nm < 24) { mk[nm].x = (short)x; mk[nm].y = (short)md->h; mk[nm++].c = c; }
      if (c == '@') t = p->kind == PL_KLATKA && p->fl > 0 ? 'Q' : 'D';
      if (c == '&') t = base[0];
      if (c == '!') t = 'Q';
      TL(md, x, md->h) = (u8)t;
    }
    /* drzwi: przejścia i miejsca, w których staje gracz */
    for (int i = 0; i < nm; i++) {
      int x = mk[i].x, y = mk[i].y; char c = mk[i].c;
      if (c == '@' && TL(md, x, y) == 'D') warp(x, y, DA_BACK, 0);
      if (c == '!') {
        int nth = nd++, act = p->kind == PL_KINO ? DA_SALA : DA_FLAT;
        if (act == DA_FLAT && nth >= p->per) continue;
        TL(md, x, y) = 'D'; warp(x, y, act, act == DA_FLAT ? p->fl * p->per + nth : nth);
      }
      if (c == '^' && TL(md, x, y) == DR_STUP) { warp(x, y, DA_UP, 0); }
      if (c == '%' && TL(md, x, y) == DR_STDN) { warp(x, y, DA_DOWN, 0); }
      if (c == '%' && TL(md, x, y) == DR_MAILBOX) { EntDef *d = ent(ENT_OBJ, x, y, DIR_DOWN); if (d) d->person = hook(HK_SPIS, 0); }
      if (c == '~') { warp(x, y, DA_LIFT, 0); }
      if (c == '&') { lx = x; ly = y; }
    }
    for (int i = 0; i < nm; i++) { /* punkt wejścia */
      char c = mk[i].c, want = from == FR_BELOW ? '%' : from == FR_ABOVE ? '^' : from == FR_LIFT ? '~' : '@';
      if (c != want || px >= 0) continue;
      int x = mk[i].x, y = mk[i].y, st = c == '^' || c == '%';
      for (int q = 0; q < 4 && px < 0; q++) { if (st && !D4[q][0]) continue; int a = x + D4[q][0], b = y + D4[q][1]; if (floor_at(a, b)) { px = a; py = b; k = D4[q][2]; if (st) k = DIR_DOWN; } }
    }
  }
  if (px < 0) for (int i = 0; i < md->nents && px < 0; i++) if (md->ents[i].type == ENT_WARP) for (int q = 0; q < 4 && px < 0; q++) { int a = md->ents[i].x + D4[q][0], b = md->ents[i].y + D4[q][1]; if (floor_at(a, b)) { px = a; py = b; k = D4[q][2]; } }
  *ex = px < 0 ? 1 : px; *ey = py < 0 ? 1 : py; *edir = k;
  occ[*ey][*ex] = 1;
  /* obsługa stoi na swoim miejscu, zanim dekorator zastawi podłogę */
  Osoba o; unsigned dayh = hh(p->seed, (unsigned)(H.day * 24 + hour()));
  if (lx >= 0) {
    EntDef *d = NULL; int hk = HK_LADA;
    if (sk) people_make(hh(p->seed, 61), J_SHOP, sk->sex, &o); else people_make(hh(p->seed, 61), J_CLERK, p->kind == PL_HOTEL ? 0 : 1, &o);
    int on = sk ? !p->intr : p->kind == PL_HOL ? open_h(7, 19) : p->kind == PL_KINO ? !p->intr : 1;
    if (on && (d = man(&o, ST_ZAJETY, lx, ly, DIR_DOWN))) { hk = p->kind == PL_HOTEL ? HK_RECEPCJA : p->kind == PL_KINO ? HK_BILETY : sk ? HK_LADA : HK_OSOBA; if (hk != HK_OSOBA) { hak[gs][d->person - 1].kind = (u8)hk; } d->clip = (short)clip(sk && sk->plan == S2 ? "barkeep" : hh(dayh, 3) % 2 ? "hands_back" : "idle_wait"); }
  }
  if (dress) room_dress(md, -1);
  md->dressed = 1;
  if (f.vacant && p->kind != PL_POKOJ) for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1; x++) if (strchr("675u8P4", gt(x, y) < 128 ? gt(x, y) : 1) || gt(x, y) == DR_KTABLE) TL(md, x, y) = '_'; /* puste mieszkanie: zostaje łóżko, szafa i kuchnia */
  /* ludzie i rzeczy */
  switch (p->kind) {
    case PL_MIESZK: case PL_DOM: case PL_WILLA: folk_home(&f, -1); loot_grips(f.own >= 0 && !own[f.own].let); break;
    case PL_POKOJ: folk_home(&f, -1); loot_grips(0); if (hotel.bld == p->bld && hotel.flat == p->flat) for (int y = 1; y < md->h - 1; y++) for (int x = 1; x < md->w - 1; x++) if (gt(x, y) == 'B') grip(x, y, HK_LOZKO, 1); break;
    case PL_KLATKA: { /* dozorca zamiata, dzieci grają, sąsiedzi gadają */
      int h = hour(); unsigned q = hh(dayh, p->fl + 1u);
      if (h >= 7 && h < 10 && q % 3 == 0) { people_make(hh(p->seed, 71), J_PENSIONER, 0, &o); EntDef *d = NULL; int x = md->w / 2, y = md->h / 2; if (floor_at(x, y) && (d = man(&o, ST_ZAJETY, x, y, DIR_LEFT))) { d->clip = (short)clip("broom"); d->prop = PR_BROOM; } }
      if (h >= 14 && h < 20 && q % 4 == 1) for (int i = 0; i < 2; i++) { static const Zaj K[] = {{'_', 0, 0, 0, "dice"}, {'_', 0, 0, 0, "sit_ground"}, {'_', 0, 0, 0, "idle_look"}}; people_make(hh(p->seed, 73u + (unsigned)i + p->fl * 9u), J_KID, -1, &o); busy_at(&o, K, 3, q + (unsigned)i); }
      if (h >= 9 && h < 22 && q % 4 == 2) { static const Zaj K[] = {{'_', 0, 0, 0, "talk_explain"}, {'_', 0, 0, PR_CIG, "smoke"}, {'_', 0, 0, 0, "arms_cross"}}; people_make(hh(p->seed, 77u + p->fl * 5u), J_HOUSEWIFE, -1, &o); busy_at(&o, K, 3, q); }
      break; }
    case PL_HOL: if (open_h(7, 19)) work = 3; for (int i = 0; i < work; i++) { people_make(hh(dayh, 80u + (unsigned)i), i ? J_CLERK : J_BOSS, -1, &o); busy_at(&o, Z_HOL, 6, hh(dayh, (unsigned)i)); } break;
    case PL_HOTEL: for (int i = 0; i < (open_h(8, 24) ? 6 : 1); i++) { people_make(hh(dayh, 80u + (unsigned)i), i & 1 ? J_BOSS : J_NIGHT, -1, &o); busy_at(&o, Z_HOL, 6, hh(dayh, (unsigned)i)); } break;
    case PL_KINO: for (int i = 0; !p->intr && i < 5; i++) { people_make(hh(dayh, 80u + (unsigned)i), adult_job(dayh >> i, i & 1), i & 1, &o); busy_at(&o, Z_HOL, 6, hh(dayh, (unsigned)i)); } break;
    case PL_SALA: { static const Zaj K[] = {{'h', 1, 0, 0, NULL}}; int n = open_h(19, 23) ? 26 : 13; for (int i = 0; i < n; i++) { people_make(hh(dayh, 90u + (unsigned)i), i % 5 == 4 ? J_KID : adult_job(hh(dayh, (unsigned)i), i & 1), i & 1, &o); busy_at(&o, K, 1, hh(dayh, 200u + (unsigned)i)); } break; }
    case PL_KOSCIOL: {
      EntDef *d; people_make(hh(p->seed, 61), J_CLERK, 0, &o); if (open_h(6, 21) && (d = man(&o, ST_ZAJETY, 7, 2, DIR_DOWN))) { d->vk = 0; snprintf(d->sprite, sizeof d->sprite, "ksiadz"); d->clip = (short)clip("hands_back"); }
      static const Zaj K[] = {{'h', 1, 0, 0, "pray"}, {'h', 1, 0, 0, NULL}, {'_', 0, 0, 0, "kneel"}}; for (int i = 0; open_h(6, 21) && i < 4 + (int)(dayh % 4); i++) { people_make(hh(dayh, 90u + (unsigned)i), i % 3 ? J_PENSIONER : J_HOUSEWIFE, i % 4 != 3, &o); busy_at(&o, K, i ? 2 : 3, hh(dayh, (unsigned)i)); }
      break; }
    case PL_BANK: {
      static const Zaj K[] = {{'b', 0, 0, 0, "idle_wait"}, {'_', 0, 0, PR_CASE, "check_watch"}, {'_', 0, 0, 0, "idle_look"}}, U[] = {{'d', 0, 0, 0, "read_paper"}, {'d', 0, 0, 0, "chin_think"}};
      for (int i = 0; !p->intr && i < 7; i++) { people_make(hh(dayh, 90u + (unsigned)i), i % 3 ? J_CLERK : J_BOSS, -1, &o); if (i < 3) busy_at(&o, U, 2, hh(dayh, (unsigned)i)); else busy_at(&o, K, 3, hh(dayh, (unsigned)i)); }
      break; }
    case PL_BIURO: {
      static const Zaj K[] = {{DR_TYPEDESK, 1, 0, 0, "type"}}, L[] = {{DR_CABINET, 0, 0, 0, "read_paper"}, {'_', 0, 0, 0, "talk_explain"}, {'u', 0, 0, 0, "chin_think"}, {'_', 0, 0, PR_CIG, "smoke"}, {'_', 0, 0, 0, "phone"}}, B[] = {{'d', 0, 0, 0, "phone"}, {'d', 0, 0, 0, "chin_think"}};
      if (!p->intr && open_h(7, 19)) for (int i = 0; i < 11; i++) { people_make(hh(sd, 90u + (unsigned)i), i == 10 ? J_BOSS : J_CLERK, i == 10 ? 0 : -1, &o); if (i == 10) busy_at(&o, B, 2, dayh); else if (i < 7) busy_at(&o, K, 1, hh(sd, (unsigned)i)); else busy_at(&o, L, 5, hh(dayh, (unsigned)i)); }
      break; }
    case PL_HALA: case PL_FABRYKA: case PL_SZOPA: {
      Osoba r[8]; int nr = people_work(p->bld, r, 8), fab = p->kind == PL_FABRYKA, open_ = fab ? open_h(5, 22) : open_h(6, 18), n = p->kind == PL_SZOPA ? 2 : fab ? 8 : 5;
      if (open_) for (int i = 0; i < n; i++) { if (i < nr && r[i].job == J_WORKER && people_at(&r[i]) == AT_WORK) o = r[i]; else people_make(hh(p->seed, 90u + (unsigned)i), J_WORKER, 0, &o); busy_at(&o, fab ? Z_FAB : Z_HALA, fab ? 9 : 6, hh(dayh, (unsigned)i)); }
      break; }
    case PL_SKLEP: for (int i = 0; !p->intr && i < (int)(1 + dayh % 3) + (sk->plan == S2 || sk->plan == S3 ? 3 : 0); i++) { people_make(hh(dayh, 90u + (unsigned)i), -1, -1, &o); if (o.job == J_BUM) continue; busy_at(&o, Z_KLIENT, 10, hh(dayh, (unsigned)i)); } break;
  }
  if (p->intr && p->kind != PL_MIESZK && p->kind != PL_DOM && p->kind != PL_WILLA && p->kind != PL_POKOJ && p->kind != PL_KLATKA && (hh(p->seed, (unsigned)H.day) % 5 < 3)) { /* nocny stróż */
    static const Zaj K[] = {{'_', 0, 0, 0, "arms_cross"}, {'_', 0, 0, PR_CIG, "smoke"}, {'d', 0, 0, PR_PAPER, "read_paper"}}; people_make(hh(p->seed, 62), J_WORKER, 0, &o); busy_at(&o, K, 3, dayh);
  }
  if (p->kind == PL_BIURO || p->kind == PL_HALA || p->kind == PL_FABRYKA || p->kind == PL_SZOPA || p->kind == PL_SKLEP) loot_grips(0);
}

/* ---------------------------------------------------------------- przejścia */
static void go(int slot, const Pl *p, int from) {
  pend.p = *p; pend.slot = slot; pend.from = from; pend.on = 1;
  W.trans = 1; W.tExact = 0; W.tMap = slotM[slot]; W.tX = W.tY = 1; W.tDir = DIR_UP;
}
static void from_street(int b, int sign, float x, float z, float yaw, int intr) {
  Pl p; memset(&p, 0, sizeof p); const CityDef *C = city();
  if (here() < 0 || W.retMap < 0) W.retMap = W.map; /* zawsze ulica, także gdy zmieniamy wnętrze bez wychodzenia */
  W.retX = x; W.retZ = z; W.retYaw = yaw; D.doorX = x; D.doorZ = z;
  p.bld = (short)b; p.intr = (u8)intr; p.per = p.nfl = 1;
  if (b >= 0) {
    p.kind = dr[b].kind; p.seed = flat_key(b, 999); address(b, dr[b].x, dr[b].z, p.adr, sizeof p.adr);
    int st = C->b[b].style, fl = C->b[b].floors; p.nfl = (u8)CLAMP(fl, 1, 40);
    if (st == BS_TENEMENT) p.per = (u8)(2 + C->b[b].seed % 3); else if (st == BS_TWOFLAT) p.nfl = (u8)CLAMP(fl, 1, 3); else if (st == BS_HOTEL) p.per = 8; else p.per = 1;
    if (p.kind == PL_DOM || p.kind == PL_WILLA) p.nfl = 1;
  } else { p.kind = PL_SKLEP; p.sign = (u8)sign; p.seed = hh((unsigned)(int)(x * 2) * 733u + (unsigned)(int)(z * 2), (unsigned)sign) | 1; address(-1, x, z, p.adr, sizeof p.adr); }
  go(0, &p, FR_DOOR);
}
static void to_flat(int flat, int intr) { /* z klatki albo korytarza hotelowego do środka */
  Pl p = slotP[0]; p.kind = p.kind == PL_HPIETRO ? PL_POKOJ : PL_MIESZK; p.flat = (short)flat; p.intr = (u8)intr; p.seed = flat_key(p.bld, flat);
  go(1, &p, FR_DOOR);
}
static void floor_to(int fl, int from) {
  Pl p = slotP[0]; p.fl = (u8)fl;
  if (p.kind == PL_HOL || p.kind == PL_BIURO) p.kind = fl ? PL_BIURO : PL_HOL;
  if (p.kind == PL_HOTEL || p.kind == PL_HPIETRO) p.kind = fl ? PL_HPIETRO : PL_HOTEL;
  go(0, &p, from);
}
static int liftF[6], liftN;
static void lift_cb(int k) { if (k < liftN && liftF[k] != slotP[0].fl) { floor_to(liftF[k], FR_LIFT); sfx_play(SFX_BELL); } }
static void lift_menu(void) {
  const Pl *p = &slotP[0]; static char t[6][40]; const char *o[7]; int n = 0, c[6] = {0, p->fl - 1, p->fl + 1, p->nfl / 3, p->nfl * 2 / 3, p->nfl - 1};
  liftN = 0;
  for (int i = 0; i < 6; i++) {
    int f = c[i], dup = f < 0 || f >= p->nfl || f == p->fl; for (int k = 0; k < liftN; k++) dup |= liftF[k] == f; if (dup) continue;
    if (f) snprintf(t[n], sizeof t[n], "%d. piętro%s", f, f == p->nfl - 1 ? " (najwyższe)" : ""); else snprintf(t[n], sizeof t[n], "Parter");
    o[n] = t[n]; liftF[liftN++] = f; n++;
  }
  o[n++] = "Zostań";
  script_ask("Windziarz", -1, "Które piętro, proszę pana?", o, ~0u, n, lift_cb);
}
void domy_commit(int *tx, int *ty, int *dir) {
  if (!pend.on) { if (W.tMap == slotM[0]) { *tx = backA.x; *ty = backA.y; *dir = backA.dir; } return; }
  pend.on = 0;
  if (pend.slot == 1) { backA.x = (int)floorf(W.px); backA.y = (int)floorf(W.pz); backA.dir = fabsf(sinf(W.yaw)) > fabsf(cosf(W.yaw)) ? (sinf(W.yaw) > 0 ? DIR_LEFT : DIR_RIGHT) : cosf(W.yaw) > 0 ? DIR_UP : DIR_DOWN; }
  gen(&pend.p, pend.from, tx, ty, dir);
}
static Lok *lokator(const Ent *e);
void domy_loaded(void) {
  D.lock = D.srch = 0; D.sus = 0;
  if (D.loud) { D.loud = 0; for (int i = 0; i < W.n; i++) { Lok *l = lokator(&W.ents[i]); if (l) l->noise += 0.9f; } } /* huk wyważonych drzwi obudził domowników */
  if (S.maps[W.map].city) {
    doors_scan();
    if (D.crime) { D.crime = 0; law_report(CR_BURGLARY, 5.0f); ui_toast("Ktoś wezwał policję. Lepiej stąd zniknąć"); }
  }
}

/* ---------------------------------------------------------------- pod drzwiami */
static void remember(unsigned key, int r) { mem[imem].key = key; mem[imem].day = H.day; mem[imem].r = (u8)r; imem = (imem + 1) % 24; }
static int recall(unsigned key) { for (int i = 0; i < 24; i++) if (mem[i].key == key && mem[i].day == H.day) return mem[i].r; return 0; }
static struct { Pl p; int flat; Flat f; int bld; int who; } K_; /* przed kim stoimy: bld >= 0 = dom od ulicy */
static void enter_K(int intr) { if (K_.bld >= 0) from_street(K_.bld, 0, W.px, W.pz, W.yaw + PI_F, intr); else to_flat(K_.flat, intr); }
static int flat_price(const Pl *p, const Flat *f) { int b = p->kind == PL_WILLA ? 6500 : p->kind == PL_DOM ? 1400 : p->per == 1 ? 850 : 260 + (int)(hh(f->seed, 33) % 5) * 45; return f->rich && p->kind != PL_WILLA ? b * 3 / 2 : b; }
static int flat_rent(int price) { return CLAMP(price / 110, 2, 60); }
static int own_add(int rent, int price) {
  if (nown >= MAXOWN) { ui_toast("Masz już dość adresów"); return 0; }
  Own *w = &own[nown++]; memset(w, 0, sizeof *w);
  w->bld = (short)K_.p.bld; w->flat = (short)K_.flat; w->nfl = K_.p.nfl; w->per = K_.p.per; w->rent = (u8)rent; w->price = price; w->lux = K_.f.rich;
  snprintf(w->adr, sizeof w->adr, "%s", K_.p.adr); if (dr) { w->x = dr[w->bld].x; w->z = dr[w->bld].z; }
  sfx_play(SFX_LEVEL); autosave_request(); return 1;
}
static void vacant_cb(int k) {
  int pr = flat_price(&K_.p, &K_.f);
  if (k == 0) enter_K(0);
  if (k == 1 && own_add(flat_rent(pr), pr)) { H.gold -= flat_rent(pr); ui_toast("Mieszkanie wynajęte. Czynsz płacisz co rano"); enter_K(0); }
  if (k == 2 && own_add(0, pr)) { H.gold -= pr; ui_toast("Kupione. Klucze są twoje"); enter_K(0); }
}
static void person_say(const Osoba *o, const char *ln) { char b[64], n[96]; full_name(o, b, sizeof b); snprintf(n, sizeof n, "%s, %s", b, people_job(o)); people_say(n, ln); }
static void door_cb(int k) { /* 0 gość, 1 butelka, 2 kwiaty, 3 odejdź */
  const Osoba *o = &K_.f.o[K_.who]; unsigned h = hh(o->seed, (unsigned)H.day * 3u + 1u); int fame = tycoon_active() ? tycoon_fame() : 0;
  if (k == 0) {
    if ((int)(h % 100) < 22 + fame / 2 && !open_h(22, 6)) { remember(K_.f.seed, 1); person_say(o, fame > 40 ? "Panie Vitale! Proszę, proszę do środka." : "No dobrze, proszę wejść. Tylko buty wytrzeć."); enter_K(0); }
    else { remember(K_.f.seed, 2); person_say(o, open_h(22, 6) ? "O tej porze? Proszę przyjść za dnia." : "Obcych nie wpuszczam. Do widzenia."); sfx_play(SFX_DOOR); }
  } else if (k == 1) {
    const char *it = inv("whisky") ? "whisky" : "gin"; int d = item_find(it), pr = d >= 0 ? S.items[d].price * 3 / 2 + (int)(h % 4) : 0;
    if (o->job != J_PENSIONER && h % 100 < 62) { inv_add(it, -1); H.gold += pr; char b[80]; snprintf(b, sizeof b, "Sprzedałeś butelkę za $%d", pr); ui_toast(b); sfx_play(SFX_OK); person_say(o, "Ciszej! Dawaj pan, i nikt nic nie widział."); }
    else { person_say(o, "Alkohol?! W tym domu? Zaraz zawołam policjanta!"); if (h % 3 == 0) D.crime = 1; }
    remember(K_.f.seed, 3);
  } else if (k == 2) { inv_add("kwiaty", -1); remember(K_.f.seed, 1); person_say(o, "Och, kwiaty? Od lat nikt... Proszę wejść, zaraz nastawię kawę."); enter_K(0); }
}
static void knock(void) { /* pod drzwiami K_ */
  const Flat *f = &K_.f;
  if (f->own >= 0 && !own[f->own].let) { enter_K(0); return; }
  if (K_.p.kind == PL_HPIETRO && hotel.bld == K_.p.bld && hotel.flat == K_.flat && (H.day < hotel.day || (H.day == hotel.day && hour() < 12))) { enter_K(0); return; }
  sfx_play(SFX_BLOCK);
  if (f->vacant) {
    if (K_.p.kind == PL_HPIETRO) { ui_toast("Pokój wolny. Klucze ma recepcja"); return; }
    int pr = flat_price(&K_.p, f), rt = flat_rent(pr); static char a[64], b[64], t[160];
    snprintf(a, sizeof a, "Wynajmij ($%d dziennie)", rt); snprintf(b, sizeof b, "Kup na własność ($%d)", pr);
    snprintf(t, sizeof t, "%s. Wolne od zaraz: łóżko, szafa, kuchnia. Klucz wisi u dozorcy.", K_.p.adr);
    const char *o[4] = {"Obejrzyj", a, b, "Odejdź"};
    script_ask("Dozorca", -1, t, o, 1u | (H.gold >= rt) << 1 | (H.gold >= pr) << 2 | 8u, 4, vacant_cb); return;
  }
  int home = 0, up = -1; for (int i = 0; i < f->n; i++) if (people_at(&f->o[i]) == AT_HOME) { home++; if (up < 0 && !people_asleep(&f->o[i])) up = i; }
  if (!home) { ui_toast("Cisza. Nikogo nie ma w domu"); return; }
  if (f->own >= 0) { person_say(&f->o[MAX(up, 0)], "Dzień dobry, panie gospodarzu. Czynsz zapłacony, wszystko w porządku."); return; }
  int r = recall(f->seed);
  if (up < 0) { person_say(&f->o[0], "Kto tam?! Ludzie śpią! Idź pan, bo zawołam policję."); return; }
  if (r == 2 || r == 3) { person_say(&f->o[up], r == 2 ? "Już mówiłem: nie." : "Dziś już wystarczy. Proszę iść."); if (f->o[up].sex) people_say("Zza drzwi", r == 2 ? "Już mówiłam: nie." : "Dziś już wystarczy. Proszę iść."); return; }
  if (r == 1) { enter_K(0); return; }
  K_.who = up; char nm[64], t[128]; full_name(&f->o[up], nm, sizeof nm);
  static const char *const HI[] = {"Słucham? Pan do kogo?", "Tak? Jeśli z opłatą za węgiel, to jutro.", "Kto tam? Aha. Czego pan szuka?", "Nic nie kupuję, nic nie podpisuję."};
  snprintf(t, sizeof t, "%s", HI[hh(f->seed, (unsigned)H.clock) % 4]);
  const char *o[4] = {"Mogę wejść na chwilę?", "Mam coś mocniejszego na sprzedaż.", "Proszę, to dla pani domu. (kwiaty)", "Pomyłka, przepraszam."};
  script_ask(nm, -1, t, o, 1u | (inv("whisky") || inv("gin")) << 1 | (inv("kwiaty") > 0) << 2 | 8u, 4, door_cb);
}
static int K_from(EntDef *d) { /* drzwi mieszkania na klatce */
  if (!d || d->toMap != WARP_DOM || d->toX != DA_FLAT) return 0;
  K_.p = slotP[0]; K_.flat = d->toY; K_.bld = -1; flat_info(&K_.p, K_.flat, &K_.f); return 1;
}
static void K_house(int b) { /* dom jednorodzinny od ulicy */
  const CityDef *C = city(); (void)C; memset(&K_.p, 0, sizeof K_.p); K_.p.kind = dr[b].kind; K_.p.bld = (short)b; K_.p.nfl = K_.p.per = 1; address(b, dr[b].x, dr[b].z, K_.p.adr, sizeof K_.p.adr); K_.flat = 0; K_.bld = b; flat_info(&K_.p, 0, &K_.f);
}
void domy_warp(EntDef *d) {
  W.trans = 0;
  switch (d->toX) {
    case DA_FLAT: if (K_from(d)) knock(); break;
    case DA_UP: floor_to(slotP[0].fl + 1, FR_BELOW); sfx_play(SFX_STEP); break;
    case DA_DOWN: floor_to(slotP[0].fl - 1, FR_ABOVE); sfx_play(SFX_STEP); break;
    case DA_LIFT: lift_menu(); break;
    case DA_SALA: { static const char *const o[2] = {"Bilet za dolara", "Nie teraz"}; Hak *t = NULL; for (int i = 0; i < nhak[0]; i++) if (hak[0][i].kind == HK_BILETY) t = &hak[0][i]; if (t && !t->done) { (void)o; ui_toast("Najpierw bilet. Kasa jest przy ladzie"); break; } Pl p = slotP[0]; p.kind = PL_SALA; go(1, &p, FR_DOOR); break; }
    case DA_BACK: pend.on = 0; W.trans = 1; W.tExact = 0; W.tMap = slotM[0]; W.tX = backA.x; W.tY = backA.y; W.tDir = backA.dir; break;
  }
}

/* ---------------------------------------------------------------- rozmowy i usługi */
static Hak *hk(const Ent *t) { int s = here(); return s >= 0 && t && t->d->person > 0 && t->d->person <= nhak[s] ? &hak[s][t->d->person - 1] : NULL; }
static Lok *lokator(const Ent *t) { Hak *h = hk(t); return h && (h->kind == HK_OSOBA || h->kind == HK_LADA || h->kind == HK_RECEPCJA || h->kind == HK_BILETY) ? &lok[here()][h->a] : NULL; }
static int private_place(void) { int s = here(); if (s < 0) return 0; int k = slotP[s].kind; return k == PL_MIESZK || k == PL_DOM || k == PL_WILLA || k == PL_POKOJ; }
static void talk(Ent *t, Lok *l) {
  static const char *const GUEST[] = {"Rozgościć się proszę. Kawa zaraz będzie.", "Czynsz znowu w górę, a pensja w dół. I jak tu żyć?", "Sąsiedzi z góry tańczą do północy. Mówię panu, sufit chodzi.", "Dziecko kaszle od tygodnia. W tym mieście nawet powietrze jest brudne.", "Mój szwagier też był taki elegancki. Teraz siedzi w Joliet."};
  static const char *const WORKER[] = {"Uważaj pan pod nogi, tu się pracuje.", "Majster patrzy. Pogadamy po szychcie.", "Skrzynie na lewo, beczki na prawo. I nie pytaj, co w środku.", "Dziesięć godzin dziennie, a w piątek i tak brakuje do pierwszego."};
  static const char *const OFFICE[] = {"Pan umówiony? Prezes przyjmuje po trzeciej.", "Proszę nie dotykać akt.", "Od rana dzwonią wierzyciele. Mamy mówić, że nikogo nie ma.", "Winda staje między piętrami. Radzę schody."};
  static const char *const PRAY[] = {"Cicho, synu. Tu się rozmawia szeptem.", "Módl się za to miasto. I za siebie też.", "Bóg widzi wszystko. Nawet to, czego policja nie chce widzieć."};
  static const char *const FILM[] = {"Ćśś! Zaraz będzie najlepsze.", "Zdejmij pan kapelusz, nic nie widzę!", "Ona się w nim zakocha, mówię panu."};
  int k = slotP[here()].kind; unsigned h = hh(l->o.seed, (unsigned)(H.clock / 5)); const char *ln = people_line(&l->o, (unsigned)(H.clock / 7));
  if (l->st == ST_SPI) { ui_toast("Śpi jak kamień"); return; }
  if (l->st == ST_KRZYK) ln = "Zostaw mnie! Policja! Pomocy!"; else if (l->st == ST_STRACH) ln = "Bierz, co chcesz, tylko nie strzelaj!";
  else if (private_place() && h % 5 < 3) ln = GUEST[h % 5]; else if ((k == PL_HALA || k == PL_FABRYKA || k == PL_SZOPA) && h % 3) ln = WORKER[h % 4]; else if (k == PL_BIURO && h % 3) ln = OFFICE[h % 4]; else if (k == PL_KOSCIOL) ln = PRAY[h % 3]; else if (k == PL_SALA) ln = FILM[h % 3];
  t->talkT = 240; if (!t->atTable) t->ang = atan2f(W.px - t->x, W.pz - t->z);
  person_say(&l->o, ln);
}
static int lup_value(void) { int v = 0; for (int i = 0; i < S.nitems; i++) if (!strncmp(S.items[i].id, "lup_", 4)) v += H.inv[i] * S.items[i].price; return v; }
static void fence(int pct) {
  int v = lup_value() * pct / 100;
  if (!v) { ui_toast("Nie masz nic na sprzedaż"); return; }
  for (int i = 0; i < S.nitems; i++) if (!strncmp(S.items[i].id, "lup_", 4)) H.inv[i] = 0;
  H.gold += v; char b[80]; snprintf(b, sizeof b, "Sprzedałeś kosztowności za $%d", v); ui_toast(b); sfx_play(SFX_OK);
}
static void svc_cb(int k) {
  const Skl *s = skl(slotP[0].sign); if (!s) return;
  int items = s->it[0] != NULL, sv = items; /* kolejność: zakupy, usługa, wyjście */
  if (items && k == 0) { int n = 0; while (n < 6 && s->it[n]) n++; ui_open_shop((const char **)s->it, n); ui_shop_title(s->name); return; }
  if (k != sv || !s->svc) return;
  if (s->eff != EF_FENCE) H.gold -= s->price;
  int v;
  switch (s->eff) {
    case EF_HIDE: if (law_stars() && law_stars() <= (s->price >= 25 ? 4 : 2)) { law_clear(); wyrok_evaded(); ui_toast("W lustrze stoi ktoś inny. Policja straciła trop"); } else ui_toast("Od razu lepiej. Prezencja to połowa sukcesu"); H.hp = MIN(H.mhp, H.hp + 6); clock_sleep_until(hour() + 1); break;
    case EF_LOCK: if ((v = var_find("ZAMKI_NAUKA", 1)) >= 0) H.vars[v] = 1; ui_toast("Rozdział czwarty: zapadki sprężynowe. Zamki będą łatwiejsze"); break;
    case EF_QUIET: if ((v = var_find("CICHE_BUTY", 1)) >= 0) H.vars[v] = 1; ui_toast("Miękka skóra. Twoje kroki słychać mniej"); break;
    case EF_POOL: if (rand() % 100 < 46) { H.gold += 20; ui_toast("Ósemka do łuzy! Wygrałeś $10"); sfx_play(SFX_LEVEL); } else { ui_toast("Bila zatańczyła na krawędzi. Przegrałeś $10"); sfx_play(SFX_CANCEL); } H.clock += 20; break;
    case EF_FENCE: fence(s->sign == 23 ? 100 : 90); break;
    case EF_MUSIC: music_play("bar"); ui_toast("Trzaski, szum, a potem trąbka. Dobra płyta"); break;
    default: break;
  }
}
static int var_of(const char *n) { int v = var_find(n, 0); return v >= 0 ? H.vars[v] : 0; }
static void keeper(Ent *t, Lok *l) {
  const Skl *s = skl(slotP[0].sign); if (!s) { talk(t, l); return; }
  static char a[96]; const char *o[3]; int n = 0; unsigned on = 0; char nm[64]; full_name(&l->o, nm, sizeof nm);
  if (s->it[0]) { o[n] = "Pokaż, co masz"; on |= 1u << n++; }
  if (s->svc) { if (s->price) snprintf(a, sizeof a, "%s ($%d)", s->svc, s->price); else snprintf(a, sizeof a, "%s ($%d)", s->svc, lup_value()); o[n] = a; if (s->eff == EF_FENCE ? lup_value() > 0 : H.gold >= s->price && !(s->eff == EF_LOCK && var_of("ZAMKI_NAUKA")) && !(s->eff == EF_QUIET && var_of("CICHE_BUTY"))) on |= 1u << n; n++; }
  o[n] = "Tylko oglądam"; on |= 1u << n++;
  t->talkT = 200; script_ask(nm, -1, s->say, o, on, n, svc_cb);
}
static void hotel_cb(int k) {
  if (k != 0) return;
  const Pl *p = &slotP[0]; Flat f; int best = -1;
  for (int i = p->per; i < p->nfl * p->per && best < 0; i++) { flat_info(p, i, &f); if (f.vacant) best = i; }
  if (best < 0) { ui_toast("Komplet gości. Proszę spróbować jutro"); return; }
  H.gold -= 4; hotel.bld = p->bld; hotel.flat = best; hotel.day = H.day + 1;
  char b[96]; snprintf(b, sizeof b, "Klucz do pokoju %d%02d. Doba kończy się jutro w południe", best / p->per + 1, best % p->per + 1); ui_toast(b); sfx_play(SFX_LOCKOK);
}
static Hak *bilet;
static void bilet_cb(int k) { if (k < 2) { H.gold -= 1; if (bilet) bilet->done = 1; if (k == 0) { clock_sleep_until(hour() + 2); H.hp = MIN(H.mhp, H.hp + H.mhp / 5); ui_toast("Dwie godziny w innym świecie. Od razu lżej na duszy"); } else ui_toast("Bilet skasowany. Drzwi na salę są u góry"); } }
/* ---- własne mieszkanie */
static int cur_own(void) { int s = here(); return s < 0 || !private_place() ? -1 : own_find(slotP[s].bld, slotP[s].flat); }
static void refresh_flat(void) { int s = here(); Pl p = slotP[s]; go(s, &p, FR_DOOR); if (s == 1) { pend.slot = 1; } }
static void szafa_cb(int k) {
  int i = cur_own(); if (i < 0) return;
  Own *w = &own[i]; int back = w->price * 7 / 10, inc = CLAMP(w->price / 90, 2, 80);
  if (k == 0) { H.gold -= 40; w->style++; refresh_flat(); ui_toast("Nowe tapety i meble"); }
  else if (k == 1) { H.gold -= 350; w->lux = 1; w->style++; refresh_flat(); ui_toast("Parkiet, jedwabne tapety, mahoń. Tak się mieszka"); }
  else if (k == 2) { w->let = (u8)inc; ui_toast("Lokatorzy wprowadzą się dziś. Czynsz przychodzi co rano"); W.trans = 0; if (here() == 1) { EntDef e; memset(&e, 0, sizeof e); e.toMap = WARP_DOM; e.toX = DA_BACK; domy_warp(&e); } else { W.trans = 1; W.tMap = W.retMap; W.tExact = 1; W.tPx = W.retX; W.tPz = W.retZ; W.tYaw = W.retYaw; W.tX = (int)W.retX; W.tY = (int)W.retZ; } }
  else if (k == 3) {
    if (!w->rent) H.gold += back;
    for (int q = 0; q < TRUNK_N; q++) if (w->box.it[q].n > 0 && w->box.it[q].id >= 0) H.inv[w->box.it[q].id] = MIN(99, H.inv[w->box.it[q].id] + w->box.it[q].n);
    H.gold += w->box.cash; for (int q = 1; q < WPN_COUNT; q++) if (w->box.wpn[q]) { H.hasWpn[q] = 1; H.ammo[q] += w->box.ammo[q]; }
    ui_toast(w->rent ? "Umowa rozwiązana" : "Sprzedane. Rzeczy ze schowka masz przy sobie");
    memmove(&own[i], &own[i + 1], sizeof *own * (size_t)(nown - i - 1)); nown--; refresh_flat();
  }
}
static void szafa(void) {
  int i = cur_own(); if (i < 0) return;
  Own *w = &own[i]; static char a[64], b[64], c[64], d[64], t[160];
  snprintf(a, sizeof a, "Zmień wystrój ($40)"); snprintf(b, sizeof b, w->lux ? "Najlepszy standard już jest" : "Urządź na bogato ($350)");
  snprintf(c, sizeof c, "Wpuść lokatorów (+$%d dziennie)", CLAMP(w->price / 90, 2, 80)); snprintf(d, sizeof d, w->rent ? "Wypowiedz umowę" : "Sprzedaj mieszkanie (+$%d)", w->price * 7 / 10);
  snprintf(t, sizeof t, "%s, mieszkanie %d. %s", w->adr, w->flat + 1, w->rent ? "Wynajmowane, czynsz schodzi co rano." : "Twoja własność.");
  const char *o[5] = {a, b, c, d, "Nic nie zmieniaj"};
  script_ask("Gospodarstwo", -1, t, o, (unsigned)(H.gold >= 40) | (unsigned)(H.gold >= 350 && !w->lux) << 1 | (unsigned)!w->rent << 2 | 24u, 5, szafa_cb);
}

/* ---------------------------------------------------------------- włamanie i przeszukiwanie */
static const char *lup_name(int c) { return c == '6' ? "komodę" : c == '3' ? "szafę" : c == 'd' ? "biurko" : c == 'K' ? "kasę" : c == DR_CABINET ? "szafkę na akta" : c == DR_ICEBOX ? "lodówkę" : c == DR_SIDEBOARD ? "kredens" : "mebel"; }
static unsigned place_key(void) { const Pl *p = &slotP[here()]; return private_place() ? flat_key(p->bld, p->flat) : hh(p->seed, 70u + p->fl) | 1; }
static void loot_take(Hak *h) {
  const Pl *p = &slotP[here()]; unsigned r = hh(place_key(), (unsigned)(h - hak[here()]) * 31u + (unsigned)H.day); int rich = p->kind == PL_WILLA ? 4 : p->kind == PL_POKOJ || p->kind == PL_BIURO ? 2 : 1, cash = 0; const char *it = NULL; char b[128];
  h->done = 1; sfx_play(SFX_CHEST);
  if (robbed(place_key())) { ui_toast("Pusto. Ktoś tu był przed tobą"); return; }
  int q = (int)(r % 100);
  switch (h->a) {
    case '6': if (q < 55) cash = 2 + (int)(r >> 8) % 9; else if (q < 80) it = (r >> 12) % 3 == 0 ? "lup_zegarek" : (r >> 12) % 3 == 1 ? "lup_bizuteria" : "lup_srebra"; break;
    case '3': if (q < 25) cash = 3 + (int)(r >> 8) % 12; else if (q < 25 + 8 * rich) it = "lup_futro"; break;
    case 'd': if (q < 65) cash = 4 + (int)(r >> 8) % 16; else if (q < 75) it = "lup_zegarek"; break;
    case 'K': cash = 12 + (int)(r >> 8) % 35; break;
    case DR_CABINET: if (q < 20) cash = 5 + (int)(r >> 8) % 10; break;
    case DR_ICEBOX: it = q < 45 ? "kanapka" : q < 70 ? "piwo" : NULL; break;
    case DR_SIDEBOARD: if (q < 50) it = "lup_srebra"; else if (q < 80) it = "whisky"; break;
    case DR_SAFE: cash = 60 + (int)(r >> 8) % 140; it = q < 50 ? "lup_bizuteria" : NULL; break;
  }
  cash *= rich; if (h->a == DR_SAFE && rich < 2) cash /= 2;
  if (!cash && !it) { ui_toast("Nic wartościowego"); return; }
  H.gold += cash; if (it) inv_add(it, 1);
  int d = it ? item_find(it) : -1;
  if (cash && d >= 0) snprintf(b, sizeof b, "Znalazłeś $%d i: %s", cash, S.items[d].name); else if (cash) snprintf(b, sizeof b, "Znalazłeś $%d", cash); else snprintf(b, sizeof b, "Zabierasz: %s", d >= 0 ? S.items[d].name : "?");
  ui_toast(b);
  if (!D.robT) { rob[irob].key = 0; }
  D.robT = 1;
}
static void mark_robbed(void) { if (D.robT > 0) { D.robT = 0; rob[irob].key = place_key(); rob[irob].day = H.day; irob = (irob + 1) % NROB; } }
static Hak *safeH;
void domy_script(const char *what) {
  if (!strcmp(what, "sprzedaj")) fence(80);
  else if (!strcmp(what, "sejf") && safeH) { if (here() >= 0) loot_take(safeH); safeH = NULL; }
}
static void alarm_(Ent *e, Lok *l, const char *ln) {
  if (l->st == ST_KRZYK || l->st == ST_STRACH) return;
  if (e->d->lie || e->atTable) { e->d->lie = e->d->seat = 0; e->atTable = 0; e->lift = 0; e->x = e->homeX = e->d->x + 0.5f; e->z = e->homeZ = e->d->y + 0.5f; }
  human_gesture(&e->an, -1, 0); l->st = ST_KRZYK; l->t = 7.0f; e->d->clip = (short)clip("cower"); e->d->prop = 0; e->ang = atan2f(W.px - e->x, W.pz - e->z);
  person_say(&l->o, ln); sfx_play(SFX_ENCOUNTER);
}
static void people_react(float dt) { /* domownicy i stróże wobec intruza */
  int s = here(); const Pl *p = &slotP[s]; int intr = p->intr; float sp = sqrtf(W.vx * W.vx + W.vz * W.vz) * 60;
  float loud = (sp < 0.3f ? 0 : in.held[BTN_RUN] ? 1.5f : W.crouch > 0.5f ? 0.10f : 0.55f) * (var_of("CICHE_BUTY") ? 0.55f : 1);
  int gun = H.weapon > 0 && combat_aim() > 0.5f;
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i]; Lok *l = lokator(e); if (!l) continue;
    if (e->talkT > 0) e->talkT--;
    float dx = e->x - W.px, dz = e->z - W.pz, d = sqrtf(dx * dx + dz * dz), dot = d > 0.01f ? (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d : 1;
    int see = d < 8 && world_los(e->x, e->z, W.px, W.pz);
    if (gun && see && dot > 0.93f && d < 6 && l->o.job != J_KID && l->st != ST_STRACH) { /* na muszce: ręce w górę */
      if (l->st == ST_SPI) continue;
      if (e->atTable) { e->d->seat = 0; e->atTable = 0; e->lift = 0; e->x = e->homeX = e->d->x + 0.5f; e->z = e->homeZ = e->d->y + 0.5f; }
      human_gesture(&e->an, -1, 0); l->st = ST_STRACH; l->t = 14; e->talkT = 0; e->d->clip = (short)clip("hands_up"); e->d->prop = 0; e->ang = atan2f(-dx, -dz); person_say(&l->o, "Nie strzelaj! Mam rodzinę!");
      D.crime = 1;
      continue;
    }
    switch (l->st) {
      case ST_SPI: if (!intr) break; if (d < 4.5f) l->noise += dt * loud * (1 - d / 5.5f); else l->noise = fmaxf(0, l->noise - dt * 0.05f); if (l->noise > 1.6f) alarm_(e, l, "Kto tu jest?! Złodziej!"); break;
      case ST_ZAJETY: if (intr && see) { float f = cosf(e->ang) * -dz + sinf(e->ang) * -dx; l->noise += dt * (d < 1.6f || f > 0 ? (W.crouch > 0.5f ? 0.5f : 1.3f) : loud * 0.6f); if (l->noise > 0.7f) alarm_(e, l, l->o.job == J_WORKER && !private_place() ? "Hej! Tu nie wolno! Policja!" : "Złodziej! Policja! Ratunku!"); } else if (intr && loud > 1 && d < 7) l->noise += dt * 0.12f; break;
      case ST_KRZYK: l->t -= dt; if (l->t <= 0) { if (!D.crime) ui_toast("Sąsiedzi usłyszeli krzyk. Policja już jedzie"); D.crime = 1; l->t = 1e9f; } break;
      case ST_STRACH: if (gun && dot > 0.9f) l->t = 10; else if ((l->t -= dt) <= 0) { l->st = ST_ZAJETY; l->noise = 0; e->d->clip = (short)clip("cower"); } break;
    }
  }
}
static int pins_of(int kind) { return kind == PL_WILLA || kind == PL_BANK ? 5 : kind == PL_HOL || kind == PL_BIURO || kind == PL_HALA || kind == PL_SKLEP || kind == PL_KINO ? 4 : kind == PL_KLATKA || kind == PL_SZOPA ? 2 : 3; }
static void lock_start(EntDef *e, int bld, int pins) { lock_begin(&D.lk, pins, inv("wytrychy") > 0 || var_of("ZAMKI_NAUKA"), "Zamek w drzwiach"); if (var_of("ZAMKI_NAUKA")) D.lk.sp *= 0.85f; D.lock = 1; D.lockE = e; D.lockBld = bld; D.sus = 0; W.vx = W.vz = 0; }
static float shopX, shopZ, shopY; static int shopS = -1;
static int kpins;
static void keys_start(EntDef *e, int bld, int pins) { /* krótko R: wytrych, przytrzymane: łom (gdy jest) */
  if (inv("lom") <= 0) { lock_start(e, bld, pins); return; }
  D.lock = 2; D.kt = 0; D.sus = 0; D.lockE = e; D.lockBld = bld; kpins = pins; W.vx = W.vz = 0;
}
static const char *lock_hint(void) { return inv("lom") > 0 ? "   (R: wytrych, przytrzymaj: łom)" : "   (R: wytrych)"; }
static int closed_bld(int b) { int st = city()->b[b].style; return !open_h(BK[st].o, BK[st].c % 24 ? BK[st].c : 24); }
int domy_keys(Ent *door) { /* R: wytrych w drzwi */
  if (Mi) return lok_klawisz_r();
  if (world_enemies_alive() || D.lock || g_autoplay) return 0;
  if (door && here() == 0 && K_from(door->d)) {
    if (K_.f.vacant || (K_.f.own >= 0 && !own[K_.f.own].let) || (hotel.bld == K_.p.bld && hotel.flat == K_.flat)) return 0;
    keys_start(door->d, -1, K_.p.per == 1 ? 3 : 2 + (int)(K_.f.seed % 2)); return 1;
  }
  if (door || !S.maps[W.map].city) return 0;
  int b = door_ahead(), sg, si;
  if (b >= 0) {
    if (dr[b].kind == PL_DOM || dr[b].kind == PL_WILLA) { K_house(b); if (K_.f.vacant || (K_.f.own >= 0 && !own[K_.f.own].let)) return 0; } else if (!closed_bld(b)) return 0;
    keys_start(NULL, b, pins_of(dr[b].kind)); return 1;
  }
  if ((si = city_shop_at(W.px, W.pz, sinf(W.yaw), cosf(W.yaw), &sg)) >= 0 && !shop_interior(sg) && skl(sg) && !open_h(skl(sg)->o, skl(sg)->c % 24 ? skl(sg)->c : 24)) { float nx, nz; city_shop_spot(si, &shopX, &shopZ, &nx, &nz); shopY = atan2f(nx, nz); shopS = sg; keys_start(NULL, -1, 4); return 1; }
  return 0;
}
static void lock_opened(void) {
  D.lock = 0;
  if (D.lockE) to_flat(K_.flat, 1);
  else if (D.lockBld >= 0) from_street(D.lockBld, 0, W.px, W.pz, W.yaw + PI_F, 1);
  else if (shopS >= 0) from_street(-1, shopS, shopX, shopZ, shopY, 1);
}
static int lock_caught(void) {
  if (D.sus < 1) return 0;
  int lom = D.lock == 3; D.lock = 0;
  if (S.maps[W.map].city) { ui_toast(lom ? "Ktoś zobaczył, jak wyważasz drzwi!" : "Ktoś cię zauważył przy zamku!"); law_crime(CR_BURGLARY, W.px, W.pz); }
  else { person_say(&K_.f.o[0], lom ? "Wyważają nam drzwi! Policja! Policja!" : "Kto grzebie w zamku?! Dzwonię po policję!"); D.crime = 1; remember(K_.f.seed, 2); }
  return 1;
}
static int home_ears(void) { int h = 0; for (int i = 0; i < K_.f.n; i++) if (people_at(&K_.f.o[i]) == AT_HOME) h += people_asleep(&K_.f.o[i]) ? 1 : 3; return h; }
static void lom_tick(float dt) { /* szybko i na siłę, ale słychać to w całym domu */
  int r = lom_step(dt, in.held[BTN_RELOAD] && !in.pressed[BTN_B]);
  if (r < 0) { D.lock = 0; return; }
  if (r >= 1) { if (S.maps[W.map].city) D.sus = fminf(1, D.sus + (streetlife_witness(W.px, W.pz, g_nightK > 0.5f ? 9.0f : 14.0f) ? 0.34f : 0)); else D.sus = fminf(1, D.sus + 0.07f * home_ears()); }
  if (lock_caught()) { while (lom_step(1, 0) >= 0) {} return; }
  if (r == 2) { D.loud = 1; lock_opened(); }
}
static void lock_tick(float dt) {
  if (D.lock == 2) { /* jeszcze nie wiadomo: wytrych czy łom */
    if (!in.held[BTN_RELOAD]) lock_start(D.lockE, D.lockBld, kpins);
    else if ((D.kt += dt) > 0.24f) { D.lock = 3; if (!lom_begin(kpins <= 2 ? 2 : kpins <= 4 ? 3 : 4)) { lock_start(D.lockE, D.lockBld, kpins); } }
    return;
  }
  if (D.lock == 3) { lom_tick(dt); return; }
  int street = S.maps[W.map].city != NULL, r = lock_step(&D.lk, dt); static float t; static int seen;
  if (street) { if ((t -= dt) <= 0) { t = 0.4f; seen = streetlife_witness(W.px, W.pz, g_nightK > 0.5f ? 6.0f : 9.0f); } D.sus = CLAMP(D.sus + (seen ? dt * 0.09f : -dt * 0.05f) + (r == LOCK_SLIP ? 0.04f : 0), 0, 1); }
  else if (r == LOCK_SLIP) D.sus = fminf(1, D.sus + 0.05f * home_ears());
  if (lock_caught()) return;
  if (r == LOCK_QUIT) D.lock = 0;
  if (r == LOCK_OPEN) lock_opened();
}
int domy_busy(void) { return Mi ? lok_busy() : D.lock || D.srch; }

/* ---------------------------------------------------------------- E */
int domy_use(Ent *t, Ent *door) {
  if (Mi) return t ? 0 : lok_use();
  Hak *h = hk(t); Lok *l = lokator(t);
  if (world_enemies_alive() || W.trans) return 0;
  if (h) switch (h->kind) {
    case HK_OSOBA:
      if (l->st == ST_STRACH && !l->given) { int c = 2 + (int)(hh(l->o.seed, (unsigned)H.day) % 14); l->given = 1; H.gold += c; char b[64]; snprintf(b, sizeof b, "Oddaje portfel: $%d", c); ui_toast(b); D.crime = 1; return 1; }
      talk(t, l); return 1;
    case HK_LADA: if (l->st) talk(t, l); else keeper(t, l); return 1;
    case HK_RECEPCJA: { static const char *const o[2] = {"Pokój na dobę ($4)", "Rozglądam się"}; script_ask("Recepcjonista", -1, "Witamy w Grand Hotelu. Pokój z łazienką i widokiem?", o, (unsigned)(H.gold >= 4) | 2u, 2, hotel_cb); return 1; }
    case HK_BILETY: { static const char *const o[3] = {"Obejrzyj cały seans ($1, 2 godziny)", "Bilet na salę ($1)", "Innym razem"}; bilet = h; script_ask("Kasjerka", -1, "Dziś „Noc nad jeziorem”. Dźwiękowy, z orkiestrą! Zostało kilka miejsc.", o, (unsigned)(H.gold >= 1) * 3u | 4u, 3, bilet_cb); return 1; }
    case HK_LOZKO: if (!sen_use(1)) script_start(script_find("s_dom_sen"), NULL); return 1;
    case HK_SCHOWEK: { int i = cur_own(); if (i >= 0) stash_open(&own[i].box, "Schowek w komodzie"); return 1; }
    case HK_SZAFA: szafa(); return 1;
    case HK_SPIS: { char b[400] = "Skrzynki na listy: "; int n = (int)strlen(b); const Pl *p = &slotP[0]; for (int i = 0; i < p->nfl * p->per && n < 340; i++) { Flat f; flat_info(p, i, &f); const char *sn = f.own >= 0 && !own[f.own].let ? "Vitale" : f.vacant ? "wolne" : ""; if (f.n) people_names(&f.o[0], NULL, &sn); n += snprintf(b + n, sizeof b - (size_t)n, "%s%d %s", i ? ", " : "", i + 1, sn); } script_ask(NULL, -1, b, NULL, 0, 0, NULL); return 1; }
    case HK_LUP:
      if (h->done) { ui_toast("Już przeszukane"); return 1; }
      if (!slotP[here()].intr && (nlok[here()] || !private_place())) { ui_toast("Nie przy ludziach"); return 1; }
      if (h->a == DR_SAFE) { int s = script_find("s_wlam_sejf"); safeH = h; if (s >= 0) script_start(s, NULL); return 1; }
      D.srch = 1; D.srchT = 0; D.srchE = t; W.vx = W.vz = 0; sfx_play(SFX_SLIDE); return 1;
  }
  if (t || door || car_player() >= 0 || !S.maps[W.map].city) return 0;
  int sg, si;
  if ((si = city_shop_at(W.px, W.pz, sinf(W.yaw), cosf(W.yaw), &sg)) >= 0) {
    const Skl *s = shop_interior(sg) ? NULL : skl(sg); if (!s) return 0;
    if (!open_h(s->o, s->c % 24 ? s->c : 24)) { char b[96]; snprintf(b, sizeof b, "Zamknięte. Otwarte %d:00–%d:00", s->o, s->c % 24); ui_toast(b); sfx_play(SFX_CANCEL); return 1; }
    float x, z, nx, nz; city_shop_spot(si, &x, &z, &nx, &nz); from_street(-1, sg, x, z, atan2f(nx, nz), 0); return 1;
  }
  int b = door_ahead(); if (b < 0) return 0;
  if (dr[b].kind == PL_DOM || dr[b].kind == PL_WILLA) { K_house(b); knock(); return 1; }
  if (closed_bld(b)) { char q[96]; int st = city()->b[b].style; snprintf(q, sizeof q, "Zamknięte. Otwarte %d:00–%d:00", BK[st].o, BK[st].c % 24); ui_toast(q); sfx_play(SFX_CANCEL); return 1; }
  from_street(b, 0, W.px, W.pz, W.yaw + PI_F, 0); return 1;
}
const char *domy_prompt(Ent *t, Ent *door) {
  if (Mi) return t ? NULL : lok_prompt();
  static char b[128]; Hak *h = hk(t); Lok *l = lokator(t);
  if (h) switch (h->kind) {
    case HK_OSOBA: if (l->st == ST_SPI) return ""; if (l->st == ST_STRACH && !l->given) return "Zabierz portfel"; { char n[64]; full_name(&l->o, n, sizeof n); snprintf(b, sizeof b, "Rozmawiaj  \xe2\x80\x94  %s", n); } return b;
    case HK_LADA: return "Rozmawiaj  \xe2\x80\x94  sprzedawca";
    case HK_RECEPCJA: return "Recepcja"; case HK_BILETY: return "Kasa biletowa";
    case HK_LOZKO: return "Idź spać"; case HK_SCHOWEK: return "Schowek"; case HK_SZAFA: return "Szafa  \xe2\x80\x94  wystrój, najem, sprzedaż"; case HK_SPIS: return "Spis lokatorów";
    case HK_LUP: if (h->done) return ""; if (h->a == DR_SAFE) return "Otwórz sejf"; snprintf(b, sizeof b, "Przeszukaj %s", lup_name(h->a)); return b;
  }
  if (t) return NULL;
  if (door) {
    if (door->d->toMap == WARP_BACK && here() == 0) return "Wyjdź na ulicę";
    if (door->d->toMap != WARP_DOM) return NULL;
    switch (door->d->toX) {
      case DA_FLAT: { static EntDef *last; static int lt = -1; static char lab[160]; if (last != door->d || lt != H.clock) { last = door->d; lt = H.clock; if (K_from(door->d)) { char q[80]; flat_label(&K_.p, K_.flat, &K_.f, q, sizeof q); int mine = K_.f.own >= 0 && !own[K_.f.own].let; snprintf(lab, sizeof lab, "%s%s", q, mine || K_.f.vacant ? "" : lock_hint()); } } return lab; }
      case DA_UP: snprintf(b, sizeof b, "Schody w górę  \xe2\x80\x94  %d. piętro", slotP[0].fl + 1); return b;
      case DA_DOWN: if (slotP[0].fl == 1) return "Schody w dół  \xe2\x80\x94  parter"; snprintf(b, sizeof b, "Schody w dół  \xe2\x80\x94  %d. piętro", slotP[0].fl - 1); return b;
      case DA_LIFT: return "Winda"; case DA_SALA: return "Sala kinowa"; default: return slotP[0].kind == PL_KINO ? "Wyjdź do holu" : "Wyjdź na korytarz";
    }
  }
  if (!S.maps[W.map].city) return NULL;
  int sg;
  if (city_shop_at(W.px, W.pz, sinf(W.yaw), cosf(W.yaw), &sg) >= 0) {
    const Skl *s = shop_interior(sg) ? NULL : skl(sg); if (!s) return NULL;
    if (open_h(s->o, s->c % 24 ? s->c : 24)) snprintf(b, sizeof b, "Wejdź  \xe2\x80\x94  %s  (do %d:00)", s->name, s->c % 24); else snprintf(b, sizeof b, "%s  \xe2\x80\x94  zamknięte (%d:00–%d:00)%s", s->name, s->o, s->c % 24, lock_hint());
    return b;
  }
  int i = door_ahead(); if (i < 0) return NULL;
  static int li = -1, lc = -1; static char lab[128];
  if (li != i || lc != H.clock) {
    li = i; lc = H.clock; int st = city()->b[i].style; char a[40]; address(i, dr[i].x, dr[i].z, a, sizeof a);
    if (dr[i].kind == PL_DOM || dr[i].kind == PL_WILLA) { K_house(i); char q[80]; flat_label(&K_.p, 0, &K_.f, q, sizeof q); snprintf(lab, sizeof lab, "%s%s", q, K_.f.vacant || (K_.f.own >= 0 && !own[K_.f.own].let) ? "" : lock_hint()); }
    else if (closed_bld(i)) snprintf(lab, sizeof lab, "%s  \xe2\x80\x94  zamknięte (%d:00–%d:00)%s", BK[st].name, BK[st].o, BK[st].c % 24, lock_hint());
    else snprintf(lab, sizeof lab, "Wejdź  \xe2\x80\x94  %s, %s", BK[st].name, a);
  }
  return lab;
}

/* ---------------------------------------------------------------- co krok i obraz */
static void new_day(void) { /* czynsze i dochody */
  int pay = 0, inc = 0; char b[128];
  for (int i = 0; i < nown; i++) {
    if (own[i].let) inc += own[i].let;
    if (!own[i].rent) continue;
    if (H.gold >= own[i].rent) { H.gold -= own[i].rent; pay += own[i].rent; continue; }
    if (cur_own() == i) continue;
    snprintf(b, sizeof b, "Zaległy czynsz: %s. Dozorca wymienił zamki", own[i].adr); ui_toast(b); memmove(&own[i], &own[i + 1], sizeof *own * (size_t)(nown - i - 1)); nown--; i--;
  }
  H.gold += inc;
  if ((inc || pay) && !wyrok_active()) { if (inc && pay) snprintf(b, sizeof b, "Mieszkania: lokatorzy +$%d, czynsze -$%d", inc, pay); else snprintf(b, sizeof b, inc ? "Lokatorzy zapłacili czynsz: +$%d" : "Zapłacony czynsz za mieszkania: -$%d", inc ? inc : pay); ui_toast(b); }
}
void domy_update(void) {
  float dt = 1 / 60.0f; lok_akcje_update();
  if (D.day != H.day) { if (D.day && H.day > D.day) for (int k = D.day; k < H.day && k < D.day + 3; k++) new_day(); D.day = H.day; }
  if (D.lock) { lock_tick(dt); return; }
  if (here() < 0) return;
  people_react(dt);
  if (W.trans) { mark_robbed(); D.srch = 0; return; }
  if (D.srch) {
    if (in.pressed[BTN_B]) { D.srch = 0; return; }
    if ((D.srchT += dt / 1.7f) >= 1) { D.srch = 0; Hak *h = hk(D.srchE); if (h) loot_take(h); }
  }
}
void domy_hud(void) {
  if (Mi) { lok_akcje_hud(); return; }
  if (D.lock) {
    float x = UI_W / 2 - 110, y = UI_H - 336;
    if (D.sus > 0.02f) { d2_rrect(x, y, 220, 10, 5, 0xB0000000); d2_rrect(x + 2, y + 2, 216 * D.sus, 6, 3, kxu_mix(UI_GOLD, 0xFFD03A2A, D.sus)); kxu_caps_c(FONT_BOLD, 11, UI_W / 2, y - 14, S.maps[W.map].city ? "Podejrzenia" : "Hałas", 0.16f, UI_CREAM); }
    if (D.lock == 1) lock_hud(&D.lk, "E|zablokuj zapadkę|Esc|odejdź");
  }
  if (D.srch) { float w = 240, x = UI_W / 2 - w / 2, y = UI_H - 190; Hak *h = hk(D.srchE); kxu_caps_c(FONT_BOLD, 13, UI_W / 2, y - 24, "Przeszukujesz", 0.16f, UI_CREAM); (void)h; d2_rrect(x, y, w, 12, 6, 0xB0000000); d2_rrect_grad(x + 2, y + 2, (w - 4) * D.srchT, 8, 4, 0xFFF0C868, 0xFFB0802C); }
}
static GMesh koc, film[9]; static int built;
enum { FI_BG, FI_MOON, FI_CITY, FI_WATER, FI_BOAT, FI_TITLE, FI_CAR, FI_MAN, FI_FRAME };
static void fplama(MB *b, float x0, float y0, float x1, float y1, float z, int c0, int c1) { /* płaska plama filmu: szarość u dołu i u góry */
  uint32_t a = 0xFF000000u | (uint32_t)c0 * 0x010101u; int n = b->n;
  mb_paint(a, L_WHITE); P_.emis = 0.85f; mb_quad(b, v3(x0, y0, z), v3(x1, y0, z), v3(x1, y1, z), v3(x0, y1, z), 0, 0, 1, 1);
  for (int i = n; i < b->n; i++) if (b->v[i].p[1] > (y0 + y1) * 0.5f) b->v[i].c[0] = b->v[i].c[1] = b->v[i].c[2] = (u8)c1;
}
static void fd(MB *b, float x, float y, float rx, float ry, float z, int c) { for (int k = 0; k < 7; k++) { float h = cosf(k * 0.2244f + 0.10f), w = sinf(k * 0.2244f + 0.18f); fplama(b, x - rx * w, y - ry * h, x + rx * w, y + ry * h, z + k * 0.0004f, c, c); } } /* koło z prostokątów */
static void film_title(MB *b) { /* napis „NOC NAD JEZIOREM” z kratek 5x7 */
  static const struct { char c; u8 r[7]; } F[] = {{'N', {17, 25, 21, 19, 17, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}}, {'C', {14, 17, 16, 16, 16, 17, 14}}, {'A', {14, 17, 17, 31, 17, 17, 17}}, {'D', {30, 17, 17, 17, 17, 17, 30}}, {'J', {7, 2, 2, 2, 2, 18, 12}}, {'E', {31, 16, 16, 30, 16, 16, 31}}, {'Z', {31, 1, 2, 4, 8, 16, 31}}, {'I', {14, 4, 4, 4, 4, 4, 14}}, {'R', {30, 17, 17, 30, 20, 18, 17}}, {'M', {17, 27, 21, 21, 17, 17, 17}}};
  static const char *const L[2] = {"NOC NAD", "JEZIOREM"};
  for (int l = 0; l < 2; l++) { int n = (int)strlen(L[l]); float s = 0.062f, x0 = -n * 6 * s * 0.5f, y0 = l ? 0.78f : 1.42f; for (int i = 0; i < n; i++) for (unsigned f = 0; f < sizeof F / sizeof *F; f++) if (F[f].c == L[l][i]) for (int r = 0; r < 7; r++) for (int c = 0; c < 5; c++) if (F[f].r[r] >> (4 - c) & 1) { float x = x0 + (i * 6 + c) * s, y = y0 - r * s; fplama(b, x, y, x + s, y + s, 0.034f, 226, 238); } }
  fplama(b, -0.5f, 0.24f, 0.5f, 0.252f, 0.034f, 170, 170);
}
static void build(void) { /* kołdra na śpiącym i kadry filmu */
  MB b; mb_init(&b); built = 1;
  enum { NU = 21, NV = 19 }; V3 p[NU * NV]; float K = 1;
  for (int j = 0; j < NV; j++) for (int i = 0; i < NU; i++) {
    float u = i / (float)(NU - 1), v = j / (float)(NV - 1), x = (u - 0.5f) * 0.74f * K, z = -0.22f + v * 0.80f, legs = CLAMP((z - 0.02f) / 0.25f, 0, 1), feet = expf(-powf((z - 0.47f) / 0.075f, 2)), body = expf(-powf(x / (0.250f - 0.02f * legs + 0.02f * feet), 4)), end = CLAMP((0.575f - z) * 12, 0, 1);
    float y = 0.288f + body * (0.200f - 0.030f * legs + 0.045f * feet) * end + 0.006f * sinf(x * 31 + z * 17) * (1 - body * 0.5f); if (fabsf(u - 0.5f) > 0.45f) y -= (fabsf(u - 0.5f) - 0.45f) * 2.2f; if (v > 0.94f) y -= (v - 0.94f) * 1.4f;
    p[j * NU + i] = v3(x, y, z);
  }
  mb_paint(0xFF7A3434, L_CLOTH); mb_sheet(&b, p, NU, NV, 1.4f, 1.4f, 1);
  mb_paint(0xFFEDE6D8, L_CLOTH); { V3 q[NU * 3]; for (int j = 0; j < 3; j++) for (int i = 0; i < NU; i++) { V3 a = p[i]; q[j * NU + i] = v3(a.x, a.y + 0.012f + (j == 1 ? 0.010f : 0), a.z - 0.012f + j * 0.075f); } mb_sheet(&b, q, NU, 3, 1, 0.3f, 1); } /* wywinięte prześcieradło */
  koc = gm_upload(&b); mb_free(&b);
  /* „Noc nad jeziorem”: czarno-białe plany z ruchomych płaszczyzn; ekran ma 4 x 2 jednostki, środek w (0,1) */
  mb_init(&b); fplama(&b, -2, 0, 2, 2, 0, 96, 22); film[FI_BG] = gm_upload(&b); mb_free(&b);
  mb_init(&b); fd(&b, 0, 0, 0.21f, 0.21f, 0.004f, 235); fd(&b, 0.05f, 0.04f, 0.04f, 0.04f, 0.009f, 205); fd(&b, -0.07f, -0.05f, 0.055f, 0.045f, 0.009f, 210); film[FI_MOON] = gm_upload(&b); mb_free(&b);
  mb_init(&b); for (int k = 0; k < 26; k++) { unsigned r = hh((unsigned)k, 77); float x = -2 + k * 0.155f, h = 0.22f + (r % 100) * 0.0062f; fplama(&b, x, 0.62f, x + 0.15f, 0.62f + h, 0.010f, 18, 10); for (int i = 0; i < 14; i++) { unsigned q = hh(r, (unsigned)i); float wx = x + 0.018f + (i % 3) * 0.045f, wy = 0.68f + (i / 3) * 0.075f; if (q % 3 && wy + 0.03f < 0.60f + h) fplama(&b, wx, wy, wx + 0.022f, wy + 0.034f, 0.012f, 150 + (int)(q >> 4) % 90, 170); } } film[FI_CITY] = gm_upload(&b); mb_free(&b);
  mb_init(&b); fplama(&b, -2, 0, 2, 0.62f, 0.014f, 14, 60); for (int k = 0; k < 46; k++) { unsigned r = hh((unsigned)k, 31); float y = 0.03f + (r % 100) * 0.0056f, w = 0.05f + (r >> 8) % 100 * 0.0022f, x = -1.7f + (r >> 16) % 1000 * 0.0034f; fplama(&b, x, y, x + w, y + 0.008f, 0.016f, 120 + (int)(r % 90), 140); } film[FI_WATER] = gm_upload(&b); mb_free(&b);
  mb_init(&b); for (int k = 0; k < 5; k++) fplama(&b, -0.42f + k * 0.035f, 0.10f - k * 0.025f, 0.42f - k * 0.05f, 0.125f - k * 0.025f, 0.020f, 8, 8); fplama(&b, -0.02f, 0.12f, 0.0f, 0.72f, 0.021f, 6, 6); for (int k = 0; k < 12; k++) fplama(&b, 0.02f, 0.18f + k * 0.043f, 0.34f - k * 0.027f, 0.222f + k * 0.043f, 0.021f, 200 - k * 4, 196 - k * 4); fd(&b, -0.17f, 0.30f, 0.04f, 0.05f, 0.022f, 12); fplama(&b, -0.22f, 0.11f, -0.12f, 0.27f, 0.022f, 12, 12); fplama(&b, -0.235f, 0.325f, -0.105f, 0.338f, 0.023f, 12, 12); film[FI_BOAT] = gm_upload(&b); mb_free(&b);
  mb_init(&b); fplama(&b, -2, 0, 2, 2, 0.030f, 12, 20); for (int s = 0; s < 2; s++) { float e = 0.10f + s * 0.05f, t = s ? 0.006f : 0.016f; fplama(&b, -2 + e, e, 2 - e, e + t, 0.032f, 190, 190); fplama(&b, -2 + e, 2 - e - t, 2 - e, 2 - e, 0.032f, 190, 190); fplama(&b, -2 + e, e, -2 + e + t, 2 - e, 0.032f, 190, 190); fplama(&b, 2 - e - t, e, 2 - e, 2 - e, 0.032f, 190, 190); }
  film_title(&b);
  film[FI_TITLE] = gm_upload(&b); mb_free(&b);
  mb_init(&b); fplama(&b, -0.62f, 0.14f, 0.62f, 0.34f, 0.026f, 6, 14); fplama(&b, -0.28f, 0.34f, 0.30f, 0.52f, 0.026f, 10, 10); fplama(&b, -0.24f, 0.36f, 0.0f, 0.48f, 0.027f, 120, 150); fplama(&b, 0.04f, 0.36f, 0.26f, 0.48f, 0.027f, 120, 150); for (int s = -1; s <= 1; s += 2) { fd(&b, s * 0.40f, 0.13f, 0.12f, 0.12f, 0.028f, 4); fd(&b, s * 0.40f, 0.13f, 0.055f, 0.055f, 0.032f, 90); } fd(&b, 0.64f, 0.29f, 0.05f, 0.05f, 0.028f, 250); film[FI_CAR] = gm_upload(&b); mb_free(&b);
  mb_init(&b); fd(&b, 0, 1.18f, 0.15f, 0.19f, 0.026f, 140); fplama(&b, -0.17f, 1.29f, 0.17f, 1.44f, 0.031f, 18, 30); fplama(&b, -0.29f, 1.27f, 0.29f, 1.30f, 0.032f, 14, 14); fplama(&b, -0.16f, 1.26f, 0.16f, 1.275f, 0.032f, 100, 60); fplama(&b, -0.085f, 1.20f, -0.035f, 1.215f, 0.032f, 20, 20); fplama(&b, 0.035f, 1.20f, 0.085f, 1.215f, 0.032f, 20, 20); fplama(&b, -0.05f, 1.075f, 0.05f, 1.085f, 0.032f, 60, 60); for (int k = 0; k < 6; k++) fplama(&b, -0.18f - k * 0.055f, 0, 0.18f + k * 0.055f, 1.0f - k * 0.045f, 0.024f - k * 0.0006f, 34, 52); fplama(&b, -0.06f, 0.55f, 0.06f, 1.0f, 0.027f, 215, 230); fplama(&b, -0.022f, 0.45f, 0.022f, 0.97f, 0.028f, 20, 20); film[FI_MAN] = gm_upload(&b); mb_free(&b);
  mb_init(&b); mb_paint(0xFF0C0A0A, L_CLOTH); mb_box(&b, v3(-2.10f, -0.09f, -0.03f), v3(2.10f, 2.09f, -0.006f)); mb_paint(0xFF6A1418, L_CLOTH); for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 9; k++) mb_cyl(&b, v3(s * (2.14f + k * 0.085f), -0.35f, 0.02f), 0.055f, 0.048f, 2.75f, 8, 0); for (int k = 0; k < 40; k++) mb_cyl(&b, v3(-2.9f + k * 0.149f, 2.13f - 0.10f * fabsf(sinf(k * 0.31f)), 0.06f), 0.085f, 0.085f, 0.40f, 8, 0); film[FI_FRAME] = gm_upload(&b); mb_free(&b);
}
static float film_t(int *shot) { float t = fmodf(g_time, 42); *shot = t < 5 ? 0 : t < 15 ? 1 : t < 23 ? 2 : t < 30 ? 3 : t < 36 ? 1 : 2; return t; }
static void draw_film(float cx) {
  int k; float t = film_t(&k), j = (hh((unsigned)(g_time * 18), 5) % 100) * 0.00006f; /* taśma lekko drży */
  M4 b = m4_mul(m4_translate(cx, 0.52f + j, 1.04f), m4_scale(1.85f, 0.98f, 1)), m; r_draw(&film[FI_FRAME], &b, 0);
#define FILM(i, x, y, s) (m = m4_mul(b, m4_mul(m4_translate(x, y, 0), m4_scale(s, s, 1))), r_draw(&film[i], &m, 0))
  if (k == 0) { FILM(FI_TITLE, 0, 0, 1); return; }
  FILM(FI_BG, 0, 0, 1); FILM(FI_CITY, 0, k == 3 ? -0.18f : 0, 1);
  if (k == 1) { FILM(FI_MOON, 1.1f, 1.55f, 1); FILM(FI_WATER, 0.05f * sinf(t * 1.1f), 0, 1.03f); FILM(FI_BOAT, -1.4f + fmodf(t, 15) * 0.19f, 0.26f + 0.02f * sinf(t * 1.7f), 1); }
  if (k == 2) { FILM(FI_WATER, 0, -0.30f, 1); FILM(FI_CAR, -1.6f + fmodf(t - 15 + 42, 21) * 0.42f, 0.10f + 0.008f * sinf(t * 21), 0.9f); }
  if (k == 3) { FILM(FI_MOON, -1.2f, 1.6f, 0.8f); FILM(FI_MAN, 0.25f + 0.02f * sinf(t * 0.9f), 0.02f * sinf(t * 1.3f), 1.15f); }
#undef FILM
}
void domy_draw(void) {
  int s = here(); if (Mi) { float x, z, yaw; if (!built) build(); if (sen_under(&x, &z, &yaw)) { M4 m = m4_mul(m4_translate(x, W.gy, z), m4_roty(yaw)); r_rooms_use(1); r_draw(&koc, &m, 0); r_rooms_use(0); } return; } if (s < 0) return;
  if (!built) build();
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (!e->d->lie || !e->atTable) continue; M4 m = m4_mul(m4_translate(e->x, 0, e->z), m4_mul(r_space(), m4_roty(e->ang))); r_draw(&koc, &m, 0); }
  { float x, z, yaw; if (sen_under(&x, &z, &yaw)) { M4 m = m4_mul(m4_translate(x, 0, z), m4_mul(r_space(), m4_roty(yaw))); r_draw(&koc, &m, 0); } }
  if (slotP[s].kind == PL_SALA && !r_shadow_active()) draw_film(S.maps[W.map].w * 0.5f);
}
void domy_lights(void) {
  int s = here(); if (s < 0 || slotP[s].kind != PL_SALA) return;
  int k; film_t(&k); static const float L[4] = {0.5f, 1.15f, 1.0f, 0.8f}; float f = 1.9f * L[k] * (0.88f + 0.12f * sinf(g_time * 23) * sinf(g_time * 7.3f));
  for (int i = -1; i <= 1; i++) r_light(S.maps[W.map].w * 0.5f + i * 3.4f, 1.6f, 2.4f, f, f, f * 1.06f, 10);
}

/* ---------------------------------------------------------------- zapis i start */
void domy_new(void) { lok_dom_new(); nown = 0; memset(own, 0, sizeof own); memset(rob, 0, sizeof rob); memset(mem, 0, sizeof mem); memset(&D, 0, sizeof D); hotel.bld = hotel.flat = hotel.day = -1; pend.on = 0; }
void domy_save(FILE *f) {
  lok_dom_save(f);
  for (int i = 0; i < nown; i++) {
    const Own *w = &own[i];
    fprintf(f, "flat %d %d %d %d %d %d %d %d %u %f %f %d %s\n", w->bld, w->flat, w->nfl, w->per, w->rent, w->lux, w->let, w->price, w->style, w->x, w->z, w->box.cash, w->adr);
    for (int k = 0; k < TRUNK_N; k++) if (w->box.it[k].n > 0) fprintf(f, "flatit %d %s %d\n", i, S.items[w->box.it[k].id].id, w->box.it[k].n);
    for (int k = 1; k < WPN_COUNT; k++) if (w->box.wpn[k]) fprintf(f, "flatwpn %d %d %d\n", i, k, w->box.ammo[k]);
  }
  for (int i = 0; i < NROB; i++) if (rob[i].key && H.day - rob[i].day < 5) fprintf(f, "rob %u %d\n", rob[i].key, rob[i].day);
  if (hotel.bld >= 0 && H.day <= hotel.day) fprintf(f, "hotel %d %d %d\n", hotel.bld, hotel.flat, hotel.day);
}
int domy_load_line(const char *l) {
  if (lok_dom_load(l)) return 1;
  int a, b, c, d, e, f, g, p, cash, off = 0; unsigned s; float x, z; char id[32];
  if (!strncmp(l, "flat ", 5)) {
    if (nown < MAXOWN && sscanf(l + 5, "%d %d %d %d %d %d %d %d %u %f %f %d %n", &a, &b, &c, &d, &e, &f, &g, &p, &s, &x, &z, &cash, &off) >= 12) {
      Own *w = &own[nown++]; memset(w, 0, sizeof *w); w->bld = (short)a; w->flat = (short)b; w->nfl = (short)c; w->per = (short)d; w->rent = (u8)e; w->lux = (u8)f; w->let = (u8)g; w->price = p; w->style = s; w->x = x; w->z = z; w->box.cash = cash;
      if (off) snprintf(w->adr, sizeof w->adr, "%s", l + 5 + off);
    }
    return 1;
  }
  if (!strncmp(l, "flatit ", 7)) { if (sscanf(l + 7, "%d %31s %d", &a, id, &b) == 3 && a >= 0 && a < nown && (c = item_find(id)) >= 0) for (int k = 0; k < TRUNK_N; k++) if (own[a].box.it[k].n <= 0) { own[a].box.it[k].id = (short)c; own[a].box.it[k].n = (short)b; break; } return 1; }
  if (!strncmp(l, "flatwpn ", 8)) { if (sscanf(l + 8, "%d %d %d", &a, &b, &c) == 3 && a >= 0 && a < nown && b > 0 && b < WPN_COUNT) { own[a].box.wpn[b] = 1; own[a].box.ammo[b] = (short)c; } return 1; }
  if (!strncmp(l, "rob ", 4)) { if (sscanf(l + 4, "%u %d", &s, &a) == 2) { rob[irob].key = s; rob[irob].day = a; irob = (irob + 1) % NROB; } return 1; }
  if (!strncmp(l, "hotel ", 6)) { if (sscanf(l + 6, "%d %d %d", &a, &b, &c) == 3) { hotel.bld = a; hotel.flat = b; hotel.day = c; } return 1; }
  return 0;
}
int domy_flats(int i, float *x, float *z, const char **label) { if (Mi) return lok_dom_flats(i, x, z, label); if (i < 0 || i >= nown) return 0; *x = own[i].x; *z = own[i].z; *label = own[i].let ? "Wynajęte lokatorom" : "Twoje mieszkanie"; return 1; }
void domy_init(void) {
  for (int k = 0; k < 2 && S.nmaps < MAX_MAPS; k++) {
    MapDef *m = &S.maps[S.nmaps]; memset(m, 0, sizeof *m); slotM[k] = S.nmaps++;
    snprintf(m->id, sizeof m->id, "dom_%c", 'a' + k); snprintf(m->name, sizeof m->name, "Budynek");
    m->w = m->h = 5; m->interior = 1; m->night = 120; m->ceil = 1.5f; m->dressed = 1; m->theme = TH_HOME; m->ex = -1;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) TL(m, x, y) = x && y && x < 4 && y < 4 ? '_' : 'Q';
    TL(m, 2, 4) = 'D'; md = m; gs = k; warp(2, 4, DA_BACK, 0); nhak[k] = nlok[k] = 0;
  }
}

/* ---------------------------------------------------------------- testy */
void domy_debug(const char *a, const char *b, const char *c) {
  static const char *const N[] = {"", "klatka", "mieszk", "dom", "willa", "hol", "biuro", "hala", "fabryka", "szopa", "hotel", "hpietro", "pokoj", "kino", "sala", "kosciol", "bank", "sklep"};
  if (!dr) { printf("[domy] najpierw mapa miasta\n"); return; }
  if (!strcmp(a, "test")) { /* każdy plan z wieloma ziarnami: czy da się dojść do drzwi i rzeczy */
    int bad = 0, n = 0, map = W.map; Pl p; float px = W.px, pz = W.pz;
    for (int k = PL_KLATKA; k <= PL_SKLEP; k++) for (int s = 0; s < 40; s++) {
      memset(&p, 0, sizeof p); p.kind = (u8)k; p.bld = (short)(s * 7 % ndr); p.nfl = (u8)(k == PL_KLATKA ? 3 : 8); p.per = (u8)(k == PL_KLATKA || k == PL_MIESZK ? 1 + s % 4 : k == PL_HPIETRO || k == PL_POKOJ || k == PL_HOTEL ? 8 : 1); p.fl = (u8)(k == PL_KLATKA ? s % 3 : k == PL_BIURO || k == PL_HPIETRO ? 1 + s % 7 : 0); p.flat = (short)(s % (p.per * p.nfl)); p.seed = hh((unsigned)s, (unsigned)k) | 1; p.sign = SK[s % (int)(sizeof SK / sizeof *SK)].sign; snprintf(p.adr, sizeof p.adr, "Test St. %d", s);
      H.clock = (s * 197) % 1440; pend.slot = 0; int ex, ey, ed; gen(&p, k == PL_KLATKA && p.fl ? FR_BELOW : FR_DOOR, &ex, &ey, &ed); n++;
      static u8 seen[64][64]; static short q[4096][2]; int r = 0, m = 0; memset(seen, 0, sizeof seen); q[m][0] = (short)ex; q[m++][1] = (short)ey; seen[ey][ex] = 1;
      while (r < m) { int x = q[r][0], y = q[r++][1]; for (int j = 0; j < 4; j++) { int u = x + D4[j][0], v = y + D4[j][1]; if (u < 0 || v < 0 || u >= md->w || v >= md->h || seen[v][u] || tile_move_solid(TL(md, u, v))) continue; seen[v][u] = 1; q[m][0] = (short)u; q[m++][1] = (short)v; } }
      for (int i = 0; i < md->nents; i++) { EntDef *d = &md->ents[i]; int ok = 0, rr = d->type == ENT_WARP ? 1 : 2; for (int v = d->y - rr; v <= d->y + rr; v++) for (int u = d->x - rr; u <= d->x + rr; u++) if (u >= 0 && v >= 0 && u < 64 && v < 64 && seen[v][u]) ok = 1; if (!ok) { bad++; printf("[domy] %s ziarno %d: brak dojścia do %d,%d (typ %d)\n", N[k], s, d->x, d->y, d->type); } }
      if (tile_solid(TL(md, ex, ey))) { bad++; printf("[domy] %s ziarno %d: wejście w ścianie\n", N[k], s); }
    }
    printf("[domy] planów %d, problemów %d%s\n", n, bad, bad ? " BŁĄD" : ""); { int vv = var_find("TEST_DOMY", 1); if (vv >= 0) H.vars[vv] = !bad; } W.map = map; W.px = px; W.pz = pz; return;
  }
  if (!strcmp(a, "ludzie") || !strcmp(a, "do")) { /* spis ludzi we wnętrzu; do N: stań przed N-tym */
    int n = 0, want = !strcmp(a, "do") ? atoi(b) : -1; float dst = atof(c) > 0 ? (float)atof(c) : 1.5f;
    for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; Lok *l = lokator(e); if (!l) continue; char nm[64]; full_name(&l->o, nm, sizeof nm); if (want < 0) printf("[domy] %d %s (%s) stan %d poz %.1f,%.1f lezy %d siedzi %d\n", n, nm, people_job(&l->o), l->st, e->x, e->z, e->d->lie, e->d->seat);
      if (n++ == want) { for (int k = 0; k < 16; k++) { float g = e->ang + (k & 1 ? -1 : 1) * (k + 1) / 2 * 0.39f, x = e->x + sinf(g) * dst, z = e->z + cosf(g) * dst; if (tile_move_solid(TL(&S.maps[W.map], (int)floorf(x), (int)floorf(z))) || !world_los(x, z, e->x, e->z)) continue; W.px = x; W.pz = z; W.yaw = atan2f(e->x - x, e->z - z); W.pitch = -0.25f; break; } } }
    return;
  }
  if (!strcmp(a, "drzwi") || !strcmp(a, "mebel")) { /* drzwi N: stań pod N-tym przejściem; mebel N: pod N-tym uchwytem (schowek, łóżko, szuflady) */
    int n = 0; const MapDef *m = &S.maps[W.map]; if (here() < 0) return;
    for (int i = 0; i < m->nents; i++) { const EntDef *d = &m->ents[i]; if ((!strcmp(a, "drzwi") ? d->type == ENT_WARP : d->type == ENT_OBJ && d->person) && n++ == atoi(b)) for (int k = 0; k < 4; k++) { int x = d->x + D4[k][0], y = d->y + D4[k][1]; if (x < 0 || y < 0 || x >= m->w || y >= m->h || tile_move_solid(TL(m, x, y))) continue; W.px = x + 0.5f; W.pz = y + 0.5f; W.yaw = atan2f((float)-D4[k][0], (float)-D4[k][1]); W.pitch = -0.1f; return; } }
    return;
  }
  if (!strcmp(a, "stan")) { int vv = var_find("TEST_DOMY", 1); if (vv >= 0) H.vars[vv] = nown * 100 + here() + 1; printf("[domy] mieszkań %d, wnętrze %d, mapa %s %.1f,%.1f schowek %d\n", nown, here(), S.maps[W.map].id, W.px, W.pz, nown ? own[0].box.cash : 0); return; }
  if (!strcmp(a, "moje")) { /* drzwi mieszkania przed nami stają się nasze */
    Ent *d = NULL; float bd = 4; for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; float q = (e->x - W.px) * (e->x - W.px) + (e->z - W.pz) * (e->z - W.pz); if (e->d->type == ENT_WARP && e->d->toMap == WARP_DOM && e->d->toX == DA_FLAT && q < bd) { bd = q; d = e; } }
    if (d && K_from(d->d)) own_add(4, 300); else printf("[domy] brak drzwi mieszkania\n"); return;
  }
  if (!strcmp(a, "own")) { memset(&K_, 0, sizeof K_); K_.p = slotP[here() < 0 ? 0 : here()]; K_.flat = K_.p.flat; flat_info(&K_.p, K_.flat, &K_.f); if (own_add(atoi(b), 300)) own[nown - 1].box.cash = 77; return; }
  if (!strcmp(a, "lock")) { K_.f.n = 0; lock_start(NULL, -1, atoi(b)); shopS = -1; return; }
  int k = 0; for (int i = 1; i < (int)(sizeof N / sizeof *N); i++) if (!strcmp(a, N[i])) k = i;
  int nth = atoi(b), v = atoi(c), want = k == PL_MIESZK ? PL_KLATKA : k == PL_BIURO ? PL_HOL : k == PL_HPIETRO || k == PL_POKOJ ? PL_HOTEL : k == PL_SALA ? PL_KINO : k, bl = -1;
  if (k == PL_SKLEP) { from_street(-1, nth, W.px, W.pz, W.yaw, v); return; }
  for (int i = 0, n = 0; i < ndr; i++) if (dr[i].kind == want && n++ == nth) { bl = i; break; }
  if (!k || bl < 0) { printf("[domy] nie ma: %s %s\n", a, b); return; }
  if (v < 0 && k == want) { W.trans = 1; W.tExact = 1; W.tMap = W.map; W.tPx = dr[bl].x + dr[bl].nx * 0.3f; W.tPz = dr[bl].z + dr[bl].nz * 0.3f; W.tYaw = atan2f(-dr[bl].nx, -dr[bl].nz); W.tX = (int)W.tPx; W.tY = (int)W.tPz; return; }
  from_street(bl, 0, dr[bl].x + dr[bl].nx * 0.4f, dr[bl].z + dr[bl].nz * 0.4f, atan2f(dr[bl].nx, dr[bl].nz), 0);
  if (strchr(b, '!')) pend.p.intr = 1; /* numer z ! = włamanie */
  Pl *p = &pend.p; if (k != want || k == PL_KLATKA) { slotP[0] = *p; p->kind = (u8)k; if (k == PL_MIESZK || k == PL_POKOJ) { p->flat = (short)v; p->fl = (u8)(v / p->per); p->seed = flat_key(p->bld, v); } else p->fl = (u8)v; if (k == PL_MIESZK || k == PL_POKOJ || k == PL_SALA) { pend.slot = 1; W.tMap = slotM[1]; } }
}
