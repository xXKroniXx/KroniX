/* Mieszkańcy miasta. Każdy ma imię, wygląd, dom, zajęcie i plan dnia liczony z ziarna: rano wychodzi z domu, idzie
 * do pracy, w południe je, wieczorem wraca albo rusza do lokalu. Daleko od gracza istnieje tylko jako plan (nic nie kosztuje);
 * w pobliżu dostaje ciało, idzie chodnikiem po wyznaczonej drodze, przechodzi na światłach i wchodzi do drzwi. Osobno stoją
 * ludzie z ulicy: gazeciarze, pucybuci, grajkowie, zamiatacze, kościarze, rozmowy przy ścianie, ławki, przystanki. */
#include "engine.h"
#include "law_int.h"
#include "assets.h"
#include "kx_coll.h"
#include "kx_nav.h"
#include "kx_weather.h"
#include "kx_phys.h"
#include "kx_prof.h"
#include "miasto.h"
#include "lokale.h"
#include "kolej.h"
#include "chodnik.h"
#include "ruch.h"

int city_tile(int x, int z);
extern KxWeather g_wx;
#define SGN(a) ((a) > 0 ? 1 : (a) < 0 ? -1 : 0)
#define NRES 2400
#define MAXP 180 /* z tego 44 miejsca czekają na ludzi we wnętrzach */
#define NSPOT 420
#define PATHN 72
#define FAR_R 44.0f
#define SEE_R 104.0f /* tak daleko widać ludzi w głębi ulicy (nowe miasto) */

/* ---------------------------------------------------------------- mieszkaniec i jego plan */
typedef struct { unsigned seed; uint8_t kind, job, sex, dead, met; short home, work, fun; } Res;
static Res *res;
static int nres;
enum { G_HOME, G_WORK, G_SHOP, G_FUN, G_PARK, G_STROLL, G_STATION };
typedef struct { short t; uint8_t what; short b; } Item; /* od minuty t: idzie do miejsca what (budynek b) i tam zostaje */

static float (*door)[4];  /* x, z, nx, nz drzwi budynków */
static short parkX[64], parkZ[64]; static int nPark;
static short cls[BC_OTHER + 1][CM_BLD]; static int ncls[BC_OTHER + 1];

enum { S_NEWSBOY, S_SHINE, S_BUSK, S_SWEEP, S_LEAN, S_BEG, S_DICE, S_TALK, S_WAIT, S_WINDOW, S_BENCH, S_BREAK, S_TRAFFIC, S_PHOTO, S_DRUNK, S_WORK /* praca.c; h = numer stanowiska */, S_BEAT /* dzielnicowy */, S_PLAC /* działki (place.c); slot = PS_* + 16 * rola */, S_N };
typedef struct { float x, z, yaw, h; uint8_t kind, slot, n, h0, h1; int16_t who; uint8_t dead; int omin; } Spot; /* who: indeks w peds albo -1 */
static Spot spots[NSPOT];
static int nspot;

enum { P_WALK, P_WAIT, P_DOOR, P_SPOT, P_STAND, P_DOWN, P_RISE, P_COWER, P_HANDS, P_TALK, P_RAIL /* prowadzi go kolej.c: peron, schody, wagon */, P_ACT /* gra w scence ulicznej (scenki.c) */ };
typedef struct {
  int alive, type, res, spot;
  unsigned seed;
  float x, z, ox, oz, ang, speed, laneW; float yy, oyy; /* wysokość, gdy stoi na pace */ WorkPose wp;
  int st; float stT, animT;
  float gx, gz; int goal, bld, src, doorOut; /* cel; budynek, do którego wchodzi i z którego wyszedł */
  KxwkPt path[PATHN]; int np, ip, plan, more, cross; float planT, px, pz, shift; /* more: to dopiero początek drogi; cross: na przejściu; px, pz: skąd ruszył; shift: krok w bok, gdy ktoś go zablokował */
  float stuckT, lastD, waitP, panicT, fromX, fromZ, handsT;
  int prop, clip, clipTo, gest, hp; float gestT, lookT;
  uint8_t hid; /* zasłonięty domami: nie rysuje się */ float jest; int widT; /* 0..1: ile go widać (pojawia się i odchodzi płynnie); kiedy gracz ostatnio miał go na oczach */ uint8_t precz; /* odchodzi: znika płynnie */ int far, skip; float slack; /* daleko w głębi ulicy: prosty krok co kilka klatek, bez rozsuwania się i odruchów */
  int side, jam; float ghost; /* strona omijania; zakleszczony: przez chwilę przeciska się na wprost */
  HairState hair; float prevAng; HumanAnim an; HumanStyle style; const char *rola; /* zajęcie we wnętrzu zamiast zawodu: kelner, barman */
  uint8_t act, actMv, once, lookAt; float runV, clipT, sayT, sayT0, sayK, lookX, lookZ, ax, az; const char *say; int8_t sayMood; /* scenka: act 1 gra, 2 spłoszony, 3 na muszce; runV: własne tempo biegu; ax, az: dokąd liczona była droga */
  uint8_t alej; KxpaGo go; float aLane; unsigned aLos; /* spaceruje alejką albo promenadą (pk_spacer) */
  uint8_t kind, job, sex, umbr, lie /* leży na wznak */, in /* we wnętrzu domu */, rail /* 1 stoi, 2 idzie, 3 siedzi */, high; /* high: nad ulicą, wysokość w yy */
} Ped;
static Ped peds[MAXP];
static void ped_update(Ped *p, float dt);
static int active, planUsed, scan;
static float spawnT;
static unsigned rs = 12345;
int g_pedBudget = 52; /* ilu ludzi naraz (ustawia system wydajności) */

static int rnd(int n) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 16) % (unsigned)n); }
static unsigned hsh(unsigned a, unsigned b) { a ^= b * 0x9e3779b9u; a ^= a >> 15; a *= 0x2c1b3c6du; a ^= a >> 12; a *= 0x297a2d39u; return a ^ a >> 15; }
static float wrapa(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
/* obrót na nogach: łagodny, ale nigdy szybszy, niż człowiek zdąży się odwrócić */
static void turn_to(Ped *p, float yaw, float k, float dt) { p->ang = wrapa(p->ang + CLAMP(wrapa(yaw - p->ang) * fminf(1, dt * k), -5.5f * dt, 5.5f * dt)); }
static int cold(void) { return kxw_temperature(game_doy(), 14) < 13; }

static short *okol; static int nnear, nnear0; /* nowe miasto: domy w okolicy (najpierw te najbliższe) */
static int near_mi(int c, unsigned h, float x, float z, float rmin, float rmax) { /* budynek danej klasy w zasięgu marszu: zawsze ten sam dla tego samego człowieka */
  for (int t = 0; t < 18; t++) {
    unsigned q = hsh(h, (unsigned)t); float a = (q % 628) / 100.0f, r = rmin + (rmax - rmin) * ((q >> 10) % 100) / 140.0f; int cx = (int)((x + cosf(a) * r) / 16), cz = (int)((z + sinf(a) * r) / 16);
    if (cx < 0 || cz < 0 || cx >= Mi->bcw || cz >= Mi->bcw) continue;
    for (int b = Mi->bcell[cz * Mi->bcw + cx]; b >= 0; b = Mi->bnext[b]) { int k = bld_class(b); float d = fabsf(door[b][0] - x) + fabsf(door[b][1] - z); if ((k == c || (c == BC_HOME && k == BC_RICHHOME)) && d >= rmin && d <= rmax && door[b][0] > 0 && wk_reach(b, door[b])) return b; }
  }
  return -1;
}
static int near_bld(int c, unsigned h, float x, float z, float rmin, float rmax) { /* budynek danej klasy w zasięgu pieszego */
  if (Mi) return near_mi(c, h, x, z, rmin, rmax);
  if (!ncls[c]) return -1;
  int best = -1; float bd = 1e9f;
  for (int t = 0; t < 24; t++) {
    int b = cls[c][hsh(h, (unsigned)t) % (unsigned)ncls[c]];
    float d = fabsf(door[b][0] - x) + fabsf(door[b][1] - z);
    if (d >= rmin && d <= rmax) return b;
    float e = d < rmin ? rmin - d + 200 : d - rmax;
    if (e < bd) { bd = e; best = b; }
  }
  return best;
}

static const uint8_t JOBS[100] = { /* rozkład zajęć w mieście */
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1, 2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2, 3,3,3,3,3,3,3,3,
    4,4,4,4,4,4,4,4,4,4,4,4,4, 5,5,5,5,5,5,5,5, 6,6,6,6,6,6,6,6,6, 7,7,7,7,7, 8,8,8, 9,9,9,9,9,9, 10,10};
static void res_look(Res *r, unsigned h, int rich) { /* wygląd i płeć z zajęcia */
  switch (r->job) {
    case J_CLERK: r->kind = r->sex ? VK_LADY : hsh(h, 9) & 1 ? VK_CLERK : VK_GENT; break;
    case J_BOSS: r->kind = r->sex ? VK_LADYRICH : VK_RICH; break;
    case J_WORKER: r->kind = VK_WORKER; r->sex = 0; break;
    case J_SHOP: r->kind = r->sex ? VK_LADY : VK_CLERK; break;
    case J_HOUSEWIFE: r->sex = 1; r->kind = hsh(h, 9) % 3 ? VK_LADY : VK_MATRON; break;
    case J_PENSIONER: r->kind = r->sex ? VK_MATRON : VK_GENT; break;
    case J_KID: r->kind = r->sex ? VK_GIRL : VK_BOY; break;
    case J_THUG: r->kind = VK_THUG; r->sex = 0; break;
    case J_BUM: r->kind = VK_BUM; r->sex = 0; break;
    case J_NIGHT: r->kind = r->sex ? VK_LADYRICH : rich ? VK_RICH : VK_GENT; break;
    default: r->kind = r->sex ? VK_LADY : VK_GENT; break;
  }
}
static void make_residents(void) {
  nres = 0;
  if (!ncls[BC_HOME]) return;
  for (int i = 0; i < NRES; i++) {
    Res *r = &res[nres];
    unsigned h = hsh(0x1933, (unsigned)i);
    memset(r, 0, sizeof *r);
    r->seed = h | 1; r->job = JOBS[hsh(h, 1) % 100]; r->sex = hsh(h, 2) & 1;
    int rich = r->job == J_BOSS || (r->job == J_NIGHT && hsh(h, 3) % 3 == 0), hc = rich && ncls[BC_RICHHOME] ? BC_RICHHOME : BC_HOME;
    if (hsh(h, 4) % 5 == 0 && ncls[BC_SHOP]) hc = BC_SHOP; /* mieszkanie nad sklepem */
    r->home = cls[hc][hsh(h, 5) % (unsigned)ncls[hc]];
    float x = door[r->home][0], z = door[r->home][1];
    int wc = r->job == J_CLERK || r->job == J_BOSS ? BC_OFFICE : r->job == J_WORKER ? BC_PLANT : r->job == J_SHOP ? BC_SHOP : r->job == J_KID ? BC_CIVIC : r->job == J_THUG || r->job == J_NIGHT ? BC_FUN : BC_SHOP;
    r->work = (short)near_bld(wc, hsh(h, 6), x, z, 12, 75);
    r->fun = (short)near_bld(hsh(h, 7) % 3 ? BC_SHOP : BC_FUN, hsh(h, 8), x, z, 10, 70);
    if (r->work < 0 || r->fun < 0) { r->work = r->fun = r->home; }
    res_look(r, h, rich);
    nres++;
  }
}

/* nowe miasto: ludzie wynikają z domów w okolicy gracza, więc ta sama ulica ma zawsze tych samych mieszkańców. Klasa dzielnicy (0 bieda .. 4 bogaci)
 * decyduje, kim są i jak wyglądają. */
static const uint8_t KL[5][11] = { /* procenty: urzędnik, szef, robotnik, sklep, gospodyni, emeryt, dziecko, zbir, włóczęga, nocny, artysta */
  {2, 0, 36, 6, 17, 8, 14, 7, 8, 1, 1}, {8, 0, 31, 9, 18, 8, 14, 5, 4, 2, 1}, {24, 3, 14, 13, 17, 9, 12, 2, 1, 3, 2}, {26, 14, 3, 9, 20, 10, 9, 0, 0, 7, 2}, {8, 34, 0, 2, 25, 13, 8, 0, 0, 9, 1}};
static int job_of(int kl, unsigned h) { int q = (int)(h % 100), k = 0; const uint8_t *p = KL[CLAMP(kl, 0, 4)]; while (k < 10 && q >= p[k]) q -= p[k++]; return k; }
static void add_res(int b, int k) { /* k-ty człowiek związany z budynkiem: domownik albo pracownik, który mieszka gdzie indziej */
  if (nres >= NRES) return;
  Res *r = &res[nres]; memset(r, 0, sizeof *r);
  const CBld *B = &G->b[b]; int c = bld_class(b), kl = B->kl, dom = c == BC_HOME || c == BC_RICHHOME; unsigned h = hsh(hsh(0x1933, (unsigned)b + 1), (unsigned)k * 7u + 3u); float x = door[b][0], z = door[b][1];
  r->seed = h | 1; r->sex = hsh(h, 2) & 1; int s;
  if (dom) { r->job = (uint8_t)job_of(kl, hsh(h, 1)); r->home = (short)b; int j = r->job;
    s = near_mi(j == J_CLERK || j == J_BOSS ? BC_OFFICE : j == J_WORKER ? BC_PLANT : j == J_KID ? BC_CIVIC : j == J_THUG || j == J_NIGHT ? BC_FUN : BC_SHOP, hsh(h, 6), x, z, 12, 90); r->work = (short)(s < 0 ? near_mi(BC_SHOP, hsh(h, 16), x, z, 10, 100) : s);
  } else {
    unsigned q = hsh(h, 1) % 100; r->job = c == BC_OFFICE ? q < 14 ? J_BOSS : J_CLERK : c == BC_PLANT ? J_WORKER : c == BC_SHOP ? q < 60 ? J_SHOP : J_CLERK : c == BC_FUN ? J_NIGHT : q < 30 ? J_BOSS : J_CLERK;
    r->work = (short)b; s = near_mi(BC_HOME, hsh(h, 5), x, z, 20, 110); if (s < 0) s = near_mi(BC_SHOP, hsh(h, 15), x, z, 20, 110); if (s < 0) s = near_mi(BC_OFFICE, hsh(h, 25), x, z, 20, 110); r->home = (short)(s < 0 ? b : s);
  }
  s = near_mi(hsh(h, 7) % 3 ? BC_SHOP : BC_FUN, hsh(h, 8), x, z, 10, 90); r->fun = (short)(s < 0 ? r->home : s); if (r->work < 0) r->work = r->fun;
  res_look(r, h, kl >= 3); if (kl >= 3 && r->sex && r->kind == VK_LADY) r->kind = VK_LADYRICH; if (kl >= 4 && !r->sex && (r->kind == VK_GENT || r->kind == VK_CLERK)) r->kind = VK_RICH;
  nres++;
}
static int people_in(int b) { /* ilu ludzi zna gra w tym budynku */
  const CBld *B = &G->b[b]; int f = B->floors ? B->floors : 1;
  switch (bld_class(b)) { case BC_HOME: return CLAMP(f * (B->fw > 9 ? 3 : 2), 2, 10); case BC_RICHHOME: return 3; case BC_SHOP: return 2 + (f > 1); case BC_OFFICE: return CLAMP(2 + f / 2, 3, 12); case BC_PLANT: return 5; case BC_FUN: case BC_CIVIC: return 3; default: return 0; }
}

/* plan dnia: rosnące godziny; przed pierwszą pozycją obowiązuje ostatnia (z wczoraj) */
static int agenda(const Res *r, int day, Item *o) {
  unsigned h = hsh(r->seed, (unsigned)day * 31u + 7u);
  int j = (int)(hsh(r->seed, 77) % 50), v = (int)(h % 25), n = 0;
#define IT(tt, ww, bb) (o[n++] = (Item){(short)(tt), ww, (short)(bb)})
  switch (r->job) {
    case J_CLERK: IT(430 + j + v / 3, G_WORK, r->work); if (h % 3 == 0) { IT(725 + v, G_SHOP, r->fun); IT(765 + v, G_WORK, r->work); } IT(990 + j + v, h % 5 == 1 ? G_SHOP : G_HOME, h % 5 == 1 ? r->fun : r->home); if (h % 5 == 1) IT(1090 + j, G_HOME, r->home); else if (h % 5 == 2) { IT(1150 + v, G_FUN, r->fun); IT(1330 + v, G_HOME, r->home); } break;
    case J_BOSS: IT(520 + j, G_WORK, r->work); IT(730 + v, G_FUN, r->fun); IT(800 + v, G_WORK, r->work); IT(960 + j + v, G_HOME, r->home); if (h & 1) { IT(1140 + v, G_FUN, r->fun); IT(1380 + v / 2, G_HOME, r->home); } break;
    case J_WORKER: {
      int s = (int)(hsh(r->seed, 78) % 5); /* zmiany: ranna, popołudniowa, nocna */
      if (s < 3) { IT(310 + j + v / 4, G_WORK, r->work); IT(850 + j / 2 + v, h % 3 ? G_HOME : G_FUN, h % 3 ? r->home : r->fun); if (h % 3 == 0) IT(1060 + v, G_HOME, r->home); }
      else if (s == 3) { IT(600 + v, G_SHOP, r->fun); IT(650 + v, G_HOME, r->home); IT(790 + j / 2, G_WORK, r->work); IT(1330 + v, G_HOME, r->home); }
      else { IT(370 + v, G_HOME, r->home); IT(960 + v, G_PARK, 0); IT(1080 + v, G_HOME, r->home); IT(1270 + j / 2, G_WORK, r->work); }
      break; }
    case J_SHOP: IT(440 + j, G_WORK, r->work); IT(1130 + j + v, G_HOME, r->home); break;
    case J_HOUSEWIFE: IT(520 + j * 2, G_SHOP, r->fun); IT(590 + j * 2 + v, G_HOME, r->home); if (h & 1) { IT(850 + j, G_PARK, 0); IT(950 + j + v, G_HOME, r->home); } else { IT(890 + j, G_SHOP, r->work); IT(950 + j + v, G_HOME, r->home); } break;
    case J_PENSIONER: IT(560 + j, G_PARK, 0); IT(690 + j, G_HOME, r->home); IT(870 + v, G_STROLL, 0); IT(1000 + j, G_HOME, r->home); break;
    case J_KID: IT(440 + j / 2, G_WORK, r->work); IT(850 + v, G_PARK, 0); IT(970 + j, G_STROLL, 0); IT(1110 + v, G_HOME, r->home); break;
    case J_THUG: IT(170 + v, G_HOME, r->home); IT(760 + j, G_STROLL, 0); IT(1010 + v, G_FUN, r->fun); IT(1230 + j, G_FUN, r->work); break;
    case J_BUM: IT(330 + j, G_STROLL, 0); IT(700, G_PARK, 0); IT(1000 + j, G_STROLL, 0); IT(1420, G_HOME, r->home); break;
    case J_NIGHT: IT(150 + v, G_HOME, r->home); IT(780 + j, G_SHOP, r->fun); IT(880 + j, G_HOME, r->home); IT(1170 + j + v, G_FUN, r->work); if (h & 1) IT(1390, G_FUN, r->fun); break;
    default: IT(600 + j, G_STROLL, 0); IT(760 + j, G_SHOP, r->fun); IT(840 + j, G_WORK, r->work); IT(1260 + v, G_HOME, r->home); break;
  }
#undef IT
  return n;
}
static void place_of(const Res *r, const Item *it, float *x, float *z) {
  if (it->what == G_PARK || it->what == G_STROLL) {
    int b = r->home, k = nPark ? (int)(hsh(r->seed, it->t) % (unsigned)nPark) : -1;
    if (it->what == G_PARK && k >= 0) { /* park w okolicy domu */
      float bd = 1e9f;
      for (int t = 0; t < 8; t++) { int q = (int)(hsh(r->seed, (unsigned)t + 90) % (unsigned)nPark); float d = fabsf(parkX[q] - door[b][0]) + fabsf(parkZ[q] - door[b][1]); if (d < bd) { bd = d; k = q; } }
      if (bd < 90) { *x = parkX[k] + 0.5f; *z = parkZ[k] + 0.5f; return; }
    }
    unsigned h = hsh(r->seed, (unsigned)it->t + 5);
    *x = door[b][0] + (float)(h % 71) - 35; *z = door[b][1] + (float)((h >> 8) % 71) - 35; if (Mi) wk_place(*x, *z, 30, x, z);
    return;
  }
  *x = door[it->b][0]; *z = door[it->b][1];
}
/* gdzie mieszkaniec jest o minucie t: pozycja przybliżona, cel, w środku czy w drodze (ułamek drogi) */
static int locate(const Res *r, int day, float t, float *x, float *z, Item *cur, Item *from, float *frac) {
  Item a[8]; int n = agenda(r, day, a), k = -1;
  for (int i = 0; i < n; i++) if (a[i].t <= t) k = i;
  *cur = a[k < 0 ? n - 1 : k]; *from = a[k < 0 ? (n > 1 ? n - 2 : 0) : k == 0 ? n - 1 : k - 1];
  float x0, z0, x1, z1;
  place_of(r, from, &x0, &z0); place_of(r, cur, &x1, &z1);
  float L = fabsf(x1 - x0) + fabsf(z1 - z0), el = t - cur->t; if (el < 0) el += 1440;
  float s = el * 0.72f;
  if (s >= L) { *x = x1; *z = z1; *frac = 1; return cur->what == G_PARK || cur->what == G_STROLL ? 2 : 0; }
  *frac = L > 0 ? s / L : 1;
  int fx = r->seed & 4 ? 1 : 0; /* najpierw wzdłuż jednej, potem drugiej ulicy */
  float ax = fabsf(x1 - x0), az = fabsf(z1 - z0), f = fx ? ax : az;
  if (s < f) { if (fx) { *x = x0 + SGN(x1 - x0) * s; *z = z0; } else { *x = x0; *z = z0 + SGN(z1 - z0) * s; } }
  else { s -= f; if (fx) { *x = x1; *z = z0 + SGN(z1 - z0) * s; } else { *z = z1; *x = x0 + SGN(x1 - x0) * s; } }
  return 1;
}

/* ---------------------------------------------------------------- miejsca na ulicy */
static int free_at(float x, float z) {
  int k = wk_kind(x, z), c = city_tile((int)floorf(x), (int)floorf(z));
  return k != WK_ROAD && k != WK_ZEBRA && (Mi || k == WK_WALK || tile_kind(c) == K_FLOOR) && !kxc_overlap(city_coll(), x, z, 0.16f, KXC_SOLID);
}
static void add_spot(int kind, float x, float z, float yaw, int slot, int n, int h0, int h1, float h) {
  if (nspot >= NSPOT || (kind != S_BENCH && !(kind == S_PLAC && (slot & 15) == PS_HANDEL) && !free_at(x, z))) return; /* sprzedawca stoi w budce, kasie albo za ladą */
  if (Mi) for (int i = 0; i < nspot; i++) if (spots[i].kind == kind && spots[i].slot == slot && fabsf(spots[i].x - x) + fabsf(spots[i].z - z) < 0.3f) return; /* ktoś tu już stoi od poprzedniej okolicy */
  for (int i = 0; i < nspot; i++) if (spots[i].kind != S_BENCH && (spots[i].slot != slot || spots[i].kind != kind) && fabsf(spots[i].x - x) + fabsf(spots[i].z - z) < 0.5f) return;
  spots[nspot++] = (Spot){x, z, yaw, h, (uint8_t)kind, (uint8_t)slot, (uint8_t)n, (uint8_t)h0, (uint8_t)h1, -1, 0};
}
static void wall_spot(float x, float z, float nx, float nz, unsigned h) { /* co dzieje się przy tych drzwiach */
  float tx = nz, tz = -nx, out = atan2f(nx, nz);
  float sd = h & 1 ? 1.25f : -1.25f, wx = x + tx * sd, wz = z + tz * sd;
  /* punkt sklepu leży na chodniku pół kroku od drzwi: cofnij pod ścianę */
  for (int q = 0; q < 8 && free_at(wx - nx * 0.06f, wz - nz * 0.06f); q++) { wx -= nx * 0.06f; wz -= nz * 0.06f; }
  switch ((h >> 4) % 13) {
    case 0: case 1: add_spot(S_LEAN, wx - nx * 0.03f, wz - nz * 0.03f, out, 0, 1, 10, 2, 0); break;
    case 2: add_spot(S_WINDOW, wx + nx * 0.10f, wz + nz * 0.10f, out + PI_F, 0, 1, 7, 11, 0); break;
    case 3: add_spot(S_BEG, wx, wz, out, 0, 1, 8, 22, 0); break;
    case 4: case 5: case 6: { int n = 2 + ((h >> 9) % 4 == 0); float cx = wx + nx * 0.45f, cz = wz + nz * 0.45f, a0 = (float)((h >> 12) % 628) / 100;
      for (int k = 0; k < n; k++) { float a = a0 + k * 2 * PI_F / n, r = n == 2 ? 0.26f : 0.32f; add_spot(S_TALK, cx + sinf(a) * r, cz + cosf(a) * r, a + PI_F, k, n, 9, 22, 0); } break; }
    case 7: { float cx = wx + nx * 0.30f, cz = wz + nz * 0.30f; for (int k = 0; k < 3; k++) { float a = out + (k - 1) * 1.7f; add_spot(S_DICE, cx + sinf(a) * 0.32f, cz + cosf(a) * 0.32f, a + PI_F, k, 3, 12, 1, 0); } break; }
    case 8: { add_spot(S_SHINE, wx + nx * 0.02f, wz + nz * 0.02f, out, 0, 2, 8, 19, 0); add_spot(S_SHINE, wx + nx * 0.40f, wz + nz * 0.40f, out + PI_F, 1, 2, 8, 19, 0); break; }
    case 9: add_spot(S_SWEEP, x + tx * sd * 1.4f + nx * 0.2f, z + tz * sd * 1.4f + nz * 0.2f, out + (h & 2 ? 0.8f : -0.8f), 0, 1, 5, 10, 0); break;
    case 10: add_spot(S_DRUNK, wx, wz, out, 0, 1, 22, 4, 0); break;
    default: break;
  }
}
static void make_spots(const CityDef *C) {
  nspot = 0;
  /* przy sklepach i pod ścianami */
  float x, z, nx, nz;
  for (int i = 0; city_shop_spot(i, &x, &z, &nx, &nz) && nspot < NSPOT - 120; i++) wall_spot(x, z, nx, nz, hsh(4242, (unsigned)i));
  /* skrzyżowania ze światłami: gazeciarz; na największych także policjant kierujący ruchem */
  for (int i = 0; i < C->nnode; i++) {
    const CNode *n = &C->node[i];
    unsigned h = hsh(977, (unsigned)i);
    float bx, bz; /* dzielnicowy na rogu: jeden dniem, drugi nocą */
    if (n->light && h % 11 == 4 && wk_place(n->x + (n->hx + 1.7f) * (h & 32 ? 1 : -1), n->z + (n->hz + 0.8f) * (h & 64 ? 1 : -1), 2, &bx, &bz))
      add_spot(S_BEAT, bx, bz, atan2f(n->x - bx, n->z - bz), 0, 1, h & 128 ? 8 : 18, h & 128 ? 20 : 4, 0);
    if (!n->light || h % 5 > 2) continue;
    float sx = h & 8 ? 1 : -1, sz = h & 16 ? 1 : -1;
    float cx, cz;
    if (!wk_place(n->x + sx * (n->hx + 0.8f), n->z + sz * (n->hz + 0.8f), 2, &cx, &cz)) continue;
    if (h % 5 == 2) add_spot(S_TRAFFIC, cx, cz, atan2f(n->x - cx, n->z - cz), 0, 1, 7, 19, 0);
    else add_spot(S_NEWSBOY, cx, cz, atan2f(n->x - cx, n->z - cz) + PI_F * 0.75f, 0, 1, 6, 20, 0);
  }
  for (int i = 0; i < town_station_count(); i++) for (int sd = 0; sd < 2; sd++) {
    float yaw;
    if (!town_station_spot(i, sd, &x, &z, &yaw)) continue;
    float tx, tz;
    for (int k = 0; k < 3; k++) if (wk_place(x + sinf(yaw + k * 1.4f - 1.4f) * 1.5f, z + cosf(yaw + k * 1.4f - 1.4f) * 1.5f, 2, &tx, &tz)) {
      float cx = tx - 0.15f + k * 0.12f, cz = tz - 0.1f + k * 0.1f;
      if (k == 0 && sd == 0) add_spot(S_BUSK, cx, cz, atan2f(x - cx, z - cz), 0, 1, 11, 23, 0);
      else add_spot(S_WAIT, cx, cz, atan2f(x - cx, z - cz) + (k - 1) * 0.6f, k, 3, 6, 23, 0);
    }
  }
  /* przerwa na papierosa przed zakładami */
  for (int i = 0; i < C->nb; i++) {
    unsigned h = hsh(311, (unsigned)i);
    if (bld_class(i) != BC_PLANT || h % 3) continue;
    float *d = door[i]; float sd = h & 8 ? 0.8f : -0.8f;
    for (int k = 0; k < 2; k++) add_spot(S_BREAK, d[0] + d[3] * (sd + k * 0.42f) + d[2] * 0.1f, d[1] - d[2] * (sd + k * 0.42f) + d[3] * 0.1f, atan2f(d[2], d[3]) + (k ? -0.7f : 0.7f), k, 2, 6, 21, 0);
  }
  for (int i = 0; i < work_slots() && nspot < NSPOT; i++) { float yw; int role; if (work_spot(i, &x, &z, &yw, &role)) spots[nspot++] = (Spot){x, z, yw, (float)i, S_WORK, (uint8_t)role, 1, 5, 23, -1, 0}; }
  float yw, sh;
  for (int i = 0; city_seat(i, &x, &z, &yw, &sh) && nspot < NSPOT; i++) if (hsh(88, (unsigned)i) % 5 < 2) add_spot(S_BENCH, x, z, yw, 0, 1, 9, 21, sh);
  for (int i = 0; i < C->ndeco && nspot < NSPOT; i++) if (C->deco[i].kind == DK_STATUE || C->deco[i].kind == DK_FOUNTAIN) add_spot(S_PHOTO, C->deco[i].x + 2.6f, C->deco[i].z + 1.2f, atan2f(-2.6f, -1.2f), 0, 1, 10, 18, 0);
}
/* nowe miasto: te same rodzaje miejsc, ale tylko w okolicy gracza */
static void bench_cb(void *ctx, float x, float z, float yaw) { (void)ctx; unsigned q = hsh((unsigned)(int)(x * 8), (unsigned)(int)(z * 8)); if (q % 5 < 2) add_spot(S_BENCH, x, z, yaw, 0, 1, 9, 21, 0.29f); }
static void plac_cb(void *ctx, int k, float x, float z, float yaw) { (void)ctx; unsigned q = hsh((unsigned)(int)(x * 8), (unsigned)(int)(z * 8)); if (nspot >= NSPOT - 60) return;
  switch (k & 15) {
    case PS_LAWKA: if (q % 5 < 2) add_spot(S_BENCH, x, z, yaw, 0, 1, 9, 21, 0.29f); break;
    case PS_GRZEJE: add_spot(S_PLAC, x, z, yaw, k, 1, 15, 11, 0); break; /* przy beczce: od popołudnia do rana */
    case PS_PRACA: add_spot(S_PLAC, x, z, yaw, k, 1, 7, 17, 0); break;
    case PS_OGROD: add_spot(S_PLAC, x, z, yaw, k, 1, 8, 18, 0); break;
    case PS_MECZ: add_spot(S_PLAC, x, z, yaw, k, 1, 14, 19, 0); break; /* po szkole */
    case PS_PRANIE: if (q % 2) add_spot(S_PLAC, x, z, yaw, k, 1, 8, 15, 0); break;
    case PS_ZABAWA: add_spot(S_PLAC, x, z, yaw, k, 1, 10, k >> 4 ? 23 : 19, 0); break;
    case PS_HANDEL: { static const uint8_t G_[5][2] = {{7, 18}, {5, 17}, {7, 20}, {8, 20}, {12, 23}}; int r = k >> 4 > 4 ? 0 : k >> 4; add_spot(S_PLAC, x, z, yaw, k, 1, G_[r][0], G_[r][1], 0); break; } /* rola: 0 stragan, 1 ryby, 2 kasa i kiosk, 3 kwiaty, 4 wesołe miasteczko */
    case PS_KLIENT: { int r = k >> 4, wes = r == 5 || r == 6; add_spot(S_PLAC, x, z, yaw, k, 1, wes ? 13 : 8, wes ? 23 : 18, 0); break; } /* 5, 6: wesołe miasteczko; 7: cmentarz; 8: golf */
    case PS_WEDKARZ: if (q % 4) add_spot(S_PLAC, x, z, yaw, k, 1, 5, 20, 0); break;
    case PS_KELNER: add_spot(S_PLAC, x, z, yaw, k, 1, 10, 23, 0); break;
    case PS_GOSC: if (k >> 4) add_spot(S_PLAC, x, z, yaw, k, 1, 12, 21, 0); else add_spot(S_BENCH, x, z, yaw, 1, 1, 10, 23, 0.29f); break; /* przy stoliku */
    case PS_TRAGARZ: add_spot(S_PLAC, x, z, yaw, k, 1, 6, 20, 0); break;
    case PS_FOTOGRAF: add_spot(S_PLAC, x, z, yaw, k, 1, 12, 21, 0); break;
    default: break;
  }
}
static void make_spots_mi(float X, float Z, float rad) {
  int keep = 0; for (int i = 0; i < nspot; i++) if (spots[i].who >= 0) { peds[spots[i].who].spot = keep; spots[keep++] = spots[i]; } /* kto stoi, ten zostaje */
  nspot = keep;
  const KxRoads *R = &Mi->road; float x, z;
  for (int i = 0; i < R->nnode; i++) {
    const KxrNode *n = &R->node[i]; if (fabsf(n->x - X) > rad || fabsf(n->z - Z) > rad || n->deg < 3) continue; unsigned h = hsh(977, (unsigned)i);
    if (n->sig && h % 9 == 4 && wk_corner(i, h >> 5, &x, &z)) add_spot(S_BEAT, x, z, atan2f(n->x - x, n->z - z), 0, 1, h & 128 ? 8 : 18, h & 128 ? 20 : 4, 0);
    if (n->sig && h % 5 <= 2 && wk_corner(i, h >> 9, &x, &z)) { if (h % 5 == 2) add_spot(S_TRAFFIC, x, z, atan2f(n->x - x, n->z - z), 0, 1, 7, 19, 0); else add_spot(S_NEWSBOY, x, z, atan2f(n->x - x, n->z - z) + PI_F * 0.75f, 0, 1, 6, 20, 0); }
  }
  for (int q = 0; q < nnear0 && nspot < NSPOT - 90; q++) {
    int i = okol[q], c = bld_class(i); float *d = door[i]; if (fabsf(d[0] - X) > rad || fabsf(d[1] - Z) > rad) continue; unsigned h = hsh(4242, (unsigned)i);
    if (c == BC_PLANT) { if (h % 3) continue; float sd = h & 8 ? 0.8f : -0.8f; for (int k = 0; k < 2; k++) add_spot(S_BREAK, d[0] + d[3] * (sd + k * 0.42f) + d[2] * 0.2f, d[1] - d[2] * (sd + k * 0.42f) + d[3] * 0.2f, atan2f(d[2], d[3]) + (k ? -0.7f : 0.7f), k, 2, 6, 21, 0); continue; }
    int kl = G->b[i].kl; if (c == BC_RICHHOME || kl >= 4 || (c == BC_HOME && kl >= 3)) continue;
    if (c == BC_HOME && h % 3) continue; /* pod kamienicami spokojniej niż przy sklepach */
    wall_spot(d[0] + d[2] * 0.45f, d[1] + d[3] * 0.45f, d[2], d[3], h);
  }
  ul_near(U_BENCH, X, Z, rad, bench_cb, NULL); pl_spots(X, Z, rad * 0.75f, plac_cb, NULL);
  for (int i = 0; i < G->ndeco && nspot < NSPOT; i++) if ((G->deco[i].kind == DK_STATUE || G->deco[i].kind == DK_FOUNTAIN) && fabsf(G->deco[i].x - X) < rad && fabsf(G->deco[i].z - Z) < rad) add_spot(S_PHOTO, G->deco[i].x + 2.6f, G->deco[i].z + 1.2f, atan2f(-2.6f, -1.2f), 0, 1, 10, 18, 0);
}
static unsigned deadS[256]; static int ndeadS; static float ancX = -1e6f, ancZ;
static void aleje_okolica(float X, float Z, float rad);
static void region(float X, float Z) { /* gracz odszedł kawałek: mieszkańcy i miejsca nowej okolicy */
  const float RAD = 150, NEAR_R = 92; double t0 = kx_time_now();
  ancX = X; ancZ = Z; nnear = nnear0 = 0; int sum = 0;
  int c0 = (int)((X - RAD) / 16), c1 = (int)((X + RAD) / 16), r0 = (int)((Z - RAD) / 16), r1 = (int)((Z + RAD) / 16);
  for (int pass = 0; pass < 2; pass++) { /* najpierw bliskie */
    for (int j = r0; j <= r1; j++) for (int i = c0; i <= c1; i++) {
      if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue;
      for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0 && nnear < 3000; b = Mi->bnext[b]) { float q = fmaxf(fabsf(door[b][0] - X), fabsf(door[b][1] - Z)); if ((q < NEAR_R) == pass || q > RAD || door[b][0] <= 0 || !wk_reach(b, door[b])) continue; okol[nnear++] = (short)b; sum += people_in(b); }
    }
    if (!pass) nnear0 = nnear;
  }
  nres = 0; float k = sum > NRES ? (float)NRES / sum : 1, acc = 0;
  for (int i = 0; i < nnear; i++) { int b = okol[i], n = people_in(b); for (int q = 0; q < n; q++) { acc += k; if (acc < 1) continue; acc -= 1; add_res(b, q); } }
  for (int i = 0; i < nres; i++) for (int q = 0; q < ndeadS && q < 256; q++) if (deadS[q] == res[i].seed) res[i].dead = 1;
  for (int i = 0; i < MAXP; i++) if (peds[i].alive && peds[i].job != 255) { int f = -1; if (peds[i].res >= 0) for (int q = 0; q < nres && f < 0; q++) if (res[q].seed == peds[i].seed) f = q; peds[i].res = f; }
  nPark = 0; /* alejki w okolicy */
  for (int q = 0; q < 4000 && nPark < 64; q++) { int x = (int)(X - 120 + hsh(5, (unsigned)q) % 240), z = (int)(Z - 120 + hsh(6, (unsigned)q) % 240); if (city_tile(x, z) == '/' && wk_kind(x + 0.5f, z + 0.5f) == WK_OFF && !pl_at(x + 0.5f, z + 0.5f)) { parkX[nPark] = (short)x; parkZ[nPark++] = (short)z; } }
  make_spots_mi(X, Z, NEAR_R); aleje_okolica(X, Z, SEE_R + 50);
  if (KX_ENV("KX_STAT")) fprintf(stderr, "okolica %.0f,%.0f: domów %d, mieszkańców %d, miejsc %d, alejek %d, %.2f ms\n", X, Z, nnear, nres, nspot, nPark, (kx_time_now() - t0) * 1000);
}
/* spacerowicze: próbki alejek i promenad w okolicy, z których wychodzą w parkach i na molo */
static KxpaGo alS[400]; static float alX[400][2]; static int nAl; static float alL;
static void aleje_okolica(float X, float Z, float rad) {
  const KxPaths *w = pk_spacer(); nAl = 0; alL = 0; if (!w || !w->head) return; int widz = 0; const float co = 2.5f;
  for (int q = 0; q < w->npath; q++) { const KxpaPath *p = &w->path[q]; float t = 0; for (int i = 0; i + 1 < p->n; i++) {
      float ax = p->p[i][0], az = p->p[i][1], dx = p->p[i + 1][0] - ax, dz = p->p[i + 1][1] - az, L = hypotf(dx, dz); if (L < 1e-3f || fminf(fabsf(ax - X), fabsf(ax + dx - X)) > rad + L || fminf(fabsf(az - Z), fabsf(az + dz - Z)) > rad + L) continue;
      for (; t < L; t += co) { float x = ax + dx * t / L, z = az + dz * t / L; if (fabsf(x - X) > rad || fabsf(z - Z) > rad) continue; alL += co; int k = nAl < 400 ? nAl++ : (int)(hsh(71, (unsigned)widz) % (unsigned)(widz + 1)); widz++; if (k < 400) { alS[k] = (KxpaGo){(short)q, (short)i, t, 0, 1}; alX[k][0] = x; alX[k][1] = z; } } t -= L; } }
}
static int obsluga(const Spot *s) { int k = s->slot & 15; return s->kind == S_WORK || (s->kind == S_PLAC && (k == PS_HANDEL || k == PS_KELNER || k == PS_FOTOGRAF)); } /* bez nich stoisko i załadunek wyglądają na porzucone */
static int in_hours(int h, int a, int b) { return a < b ? h >= a && h < b : h >= a || h < b; }

/* ---------------------------------------------------------------- ciało w pobliżu gracza */
static int npeds(void) { int n = 0; for (int i = 0; i < MAXP; i++) n += peds[i].alive && !peds[i].far && !peds[i].rail; return n; } /* ci w głębi ulicy mają osobny limit */
static int ngleb(void) { int n = 0; for (int i = 0; i < MAXP; i++) n += peds[i].alive && peds[i].far; return n; }
static void ped_free(Ped *p) {
  if (p->spot >= 0 && spots[p->spot].kind == S_WORK) work_leave((int)spots[p->spot].h, 0);
  if (p->spot >= 0 && spots[p->spot].who == (int)(p - peds)) spots[p->spot].who = -1;
  human_variant_free(p->type); ranni_forget(&p->an);
  p->alive = 0;
}
static int farNew; /* 1 = nowy człowiek pojawi się daleko: wygląd pożyczony */
static int inNew, inType; /* postać do wnętrza: 1 bez kapelusza i płaszcza, 2 jak z ulicy; gotowy typ (mundur, fartuch) */
static void wyglad_miejsce(void) { /* ktoś z bliska albo z wnętrza potrzebuje własnego wyglądu, a komplet w pamięci jest zajęty: oddaje go najdalszy przechodzień (z tamtej odległości tego nie widać) */
  if (human_variant_room() > 0) return; float mx = 1e9f;
  for (int k = 0; k < 24; k++) { /* od najdalszego w głąb, aż trafi na kogoś, kto nosi wygląd sam */
    Ped *b = NULL; float m = 45; for (int i = 0; i < MAXP; i++) { Ped *p = &peds[i]; if (!p->alive || !p->far || !human_is_variant(p->type)) continue; const float d = hypotf(p->x - W.px, p->z - W.pz); if (d > m && d < mx) { m = d; b = p; } }
    if (!b) return; mx = m; const int t = human_variant_share(b->type); if (t != b->type) { b->type = t; human_style(t, b->seed, &b->style); return; }
  }
}
static Ped *ped_new(int kind, int job, int sex, unsigned seed) {
  for (int i = 0; i < MAXP; i++) if (!peds[i].alive) {
    Ped *p = &peds[i];
    memset(p, 0, sizeof *p);
    p->alive = 1; p->jest = 1; p->widT = -100000; p->res = p->spot = -1; p->bld = p->src = -1; p->kind = (uint8_t)kind; p->job = (uint8_t)job; p->sex = (uint8_t)sex; p->seed = seed; p->hp = 60;
    p->far = farNew && !inNew; if (!p->far && inType <= 0) wyglad_miejsce(); p->type = inType > 0 ? inType : p->far ? human_variant_far(kind, seed, cold()) : human_variant(kind, seed, inNew == 1 ? -1 : cold());
    human_style(p->type, seed, &p->style);
    p->speed = human_walk_speed(p->type, &p->style, 0) * (0.95f + (seed >> 5) % 21 / 200.0f);
    p->animT = (float)(seed % 1000) / 50; p->clip = p->clipTo = -1; p->laneW = 0.10f + (seed >> 9) % 16 / 100.0f; p->lastD = 1e9f;
    p->umbr = hsh(seed, 60) % 100 < (unsigned)(kind == VK_WORKER || kind == VK_BUM || kind == VK_BOY ? 8 : 58);
    unsigned q = hsh(seed, 61) % 100;
    if (kind == VK_CLERK || kind == VK_RICH) p->prop = q < 45 ? PR_CASE : PR_NONE;
    else if (kind == VK_GENT) p->prop = q < 18 ? PR_CASE : q < 30 ? PR_CIG : q < 42 && p->style.group == HG_OLD ? PR_CANE : PR_NONE;
    else if (kind == VK_LADY || kind == VK_LADYRICH || kind == VK_MATRON) p->prop = q < 62 ? PR_HANDBAG : PR_NONE;
    else if (kind == VK_THUG) p->prop = q < 35 ? PR_CIG : PR_NONE;
    return p;
  }
  return NULL;
}
static int hidden(float x, float z, float r) { /* poza wzrokiem gracza: za budynkiem, daleko albo głęboko za plecami. Obrót głowy to chwila, więc tuż za plecami też nikt się nie zjawia ani nie znika */
  float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz);
  if (d > (Mi ? SEE_R : r)) return 1;
  if (d < 9) return 0;
  if (Mi) return !mi_widzi(x, z, 1.6f) || (d > 48 && !mi_na_oczach(x, z, 1.6f));
  if ((dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d < 0.25f) return 1;
  return !world_los(W.px, W.pz, x, z);
}
static int do_oddania(const Ped *p, float r) { /* wolno go zabrać: nikt go nie widzi i przed chwilą też nie widział (skręcił za róg, a gracz idzie za nim) */
  return hidden(p->x, p->z, r) && (!Mi || W.time - p->widT > 60 * 14 || hypotf(p->x - W.px, p->z - W.pz) > 60);
}
static void ped_odejdz(Ped *p) { if (Mi && !p->hid && mi_na_oczach(p->x, p->z, 1)) p->precz = 1; else ped_free(p); } /* trzeba go zabrać, choć ktoś patrzy: niech się rozpłynie, a nie zgaśnie */
static void set_goal(Ped *p, const Item *it) {
  float x, z, tx, tz;
  const Res *r = p->res >= 0 ? &res[p->res] : NULL;
  p->goal = it->what; p->bld = -1; p->np = p->ip = 0; p->plan = 1; p->cross = 0;
  if (r) place_of(r, it, &x, &z); else { x = p->x + rnd(61) - 30; z = p->z + rnd(61) - 30; }
  if (it->what < G_PARK) p->bld = it->b;
  if (!(Mi && it->what == G_PARK) && wk_place(x, z, p->bld >= 0 ? 4 : 14, &tx, &tz)) { x = tx; z = tz; }
  if (Mi && it->what == G_STROLL && rnd(100) < 78) { /* spacer wokół kwartału: bez stania na światłach, więc chodniki są pełne, a rogi nie zapchane */
    float d = 30 + rnd(700) / 10.0f, bx, bz; int dir = rnd(2) ? 1 : -1;
    if (wk_round(p->x, p->z, d, dir, &x, &z)) { if (p->far && rnd(4) && wk_round(p->x, p->z, d, -dir, &bx, &bz) && hypotf(bx - W.px, bz - W.pz) < hypotf(x - W.px, z - W.pz)) { x = bx; z = bz; } }
  }
  p->gx = x; p->gz = z;
}
static int spawn_resident(int ri, int extra) {
  Res *r = &res[ri];
  if (r->dead) return 0;
  for (int i = 0; i < MAXP; i++) if (peds[i].alive && peds[i].res == ri) return 0;
  float x, z, fr; Item cur, from;
  float t = H.clock;
  int out = locate(r, H.day, t, &x, &z, &cur, &from, &fr);
  float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz);
  if (d > FAR_R) return 0;
  int leaving = out == 1 && fr < 0.06f && from.what < G_PARK, exitDoor = -1;
  if (!out) { /* siedzi w środku: na ulicę tylko z jakiegoś powodu */
    int h = clock_hour(), sleeps = cur.what == G_HOME && (h < 6 || h >= 22) && r->job != J_THUG && r->job != J_NIGHT;
    if (!extra || sleeps) return 0;
    exitDoor = cur.b;
  } else if (leaving) exitDoor = from.b;
  if (exitDoor >= 0) { x = door[exitDoor][0]; z = door[exitDoor][1]; dx = x - W.px; dz = z - W.pz; d = sqrtf(dx * dx + dz * dz); if (d < 5) return 0; }
  if (exitDoor < 0) {
    if (!wk_place(x, z, 6, &x, &z)) return 0;
    if (!hidden(x, z, 34)) return 0;
  }
  Ped *p = ped_new(r->kind, r->job, r->sex, r->seed);
  if (!p) return 0;
  p->res = ri; p->x = p->ox = x; p->z = p->oz = z;
  if (exitDoor >= 0) {
    float *q = door[exitDoor];
    p->st = P_DOOR; p->doorOut = 1; p->stT = 0; p->ang = p->prevAng = atan2f(q[2], q[3]);
    p->x = p->ox = q[0] - q[2] * 0.42f; p->z = p->oz = q[1] - q[3] * 0.42f; p->fromX = q[2]; p->fromZ = q[3]; p->src = exitDoor;
    if (d < 14) sfx_play_at(SFX_DOOR, d + 2);
  }
  if (!out) { /* wyskakuje po sprawunki i wróci według planu */
    Item e = {0, rnd(3) ? G_SHOP : G_STROLL, 0};
    e.b = (short)near_bld(rnd(4) ? BC_SHOP : BC_HOME, hsh(r->seed, (unsigned)H.clock), x, z, 8, 55);
    if (e.b < 0) e.what = G_STROLL;
    set_goal(p, &e);
  } else if (out == 2) { Item e = {0, G_STROLL, 0}; set_goal(p, &e); }
  else set_goal(p, &cur);
  if (p->goal == G_HOME && r->job == J_HOUSEWIFE) p->prop = PR_BAG;
  if (exitDoor < 0) p->ang = p->prevAng = atan2f(p->gx - x, p->gz - z);
  return 1;
}
/* przed graczem pusto: ktoś wychodzi z bramy na widocznej ulicy */
static int in_sight(void) {
  int n = 0;
  for (int i = 0; i < MAXP; i++) {
    float dx = peds[i].x - W.px, dz = peds[i].z - W.pz, d2 = dx * dx + dz * dz;
    if (peds[i].alive && d2 < 40 * 40 && (Mi ? !peds[i].hid && mi_widzi(peds[i].x, peds[i].z, 0) : world_los(W.px, W.pz, peds[i].x, peds[i].z))) n++;
  }
  return n;
}
static int spawn_ahead(int first) {
  const CityDef *C = S.maps[W.map].city;
  if (rnd(3)) for (int t = 0; t < 30; t++) { /* ktoś nadchodzi z końca ulicy */
    float a = rnd(6283) / 1000.0f, r = first ? 5 + rnd(3500) / 100.0f : 16 + rnd(2400) / 100.0f, x = W.px + sinf(a) * r, z = W.pz + cosf(a) * r;
    if (!wk_place(x, z, Mi ? 7 : 0, &x, &z) || (first ? !(Mi ? mi_widzi(x, z, 0) : world_los(W.px, W.pz, x, z)) : !hidden(x, z, 44))) continue; /* później: tylko zza rogu albo zza pleców, nigdy na oczach */
    int ri = -1, k0 = rnd(nres);
    for (int k = 0; k < 160 && ri < 0; k++) { int q = (k0 + k) % nres; const float *d = door[res[q].home]; if (!res[q].dead && fabsf(d[0] - W.px) + fabsf(d[1] - W.pz) < 110) ri = q; }
    if (ri < 0) break;
    for (int i = 0; i < MAXP; i++) if (peds[i].alive && peds[i].res == ri) return 0;
    Ped *p = ped_new(res[ri].kind, res[ri].job, res[ri].sex, res[ri].seed);
    if (!p) return 0;
    p->res = ri; p->x = p->ox = x; p->z = p->oz = z;
    Item e = {0, G_SHOP, 0}; float s = rnd(2) ? 0.6f : -0.6f; /* cel po drugiej stronie gracza */
    e.b = Mi && rnd(100) < 65 ? -1 : (short)near_bld(rnd(3) ? BC_SHOP : BC_OFFICE, (unsigned)rnd(30000), W.px + (W.px - x) * s, W.pz + (W.pz - z) * s, 0, 34); if (e.b < 0) e.what = G_STROLL;
    set_goal(p, &e); p->ang = p->prevAng = atan2f(p->gx - x, p->gz - z);
    return 1;
  }
  for (int t = 0; t < 40; t++) {
    if (Mi && !nnear0) break;
    int b = Mi ? okol[rnd(nnear0)] : rnd(C->nb), c = bld_class(b);
    float dx = door[b][0] - W.px, dz = door[b][1] - W.pz, d = sqrtf(dx * dx + dz * dz);
    float wx = door[b][0] + door[b][2] * 0.3f, wz = door[b][1] + door[b][3] * 0.3f; if (d < 9 || d > 40 || c == BC_OTHER || !(Mi ? mi_widzi(wx, wz, 0) : world_los(W.px, W.pz, wx, wz))) continue;
    int k0 = rnd(nres);
    for (int k = 0; k < nres; k++) { /* domownik albo pracownik tego budynku */
      int ri = (k0 + k) % nres; const Res *r = &res[ri];
      if (r->dead || (r->home != b && r->work != b)) continue;
      int busy = 0; for (int i = 0; i < MAXP && !busy; i++) busy = peds[i].alive && peds[i].res == ri;
      if (busy) continue;
      Ped *p = ped_new(r->kind, r->job, r->sex, r->seed);
      if (!p) return 0;
      float *q = door[b];
      p->res = ri; p->st = P_DOOR; p->doorOut = 1; p->ang = p->prevAng = atan2f(q[2], q[3]);
      p->x = p->ox = q[0] - q[2] * 0.42f; p->z = p->oz = q[1] - q[3] * 0.42f; p->fromX = q[2]; p->fromZ = q[3]; p->src = b;
      Item e = {0, G_SHOP, (short)near_bld(rnd(3) ? BC_SHOP : BC_OFFICE, (unsigned)rnd(30000), W.px, W.pz, 12, 60)}; if (e.b < 0) e.what = G_STROLL;
      set_goal(p, &e);
      return 1;
    }
  }
  return 0;
}
/* ktoś w głębi widocznej ulicy: idzie w stronę gracza albo w swoją; z daleka nie widać, że dopiero się pojawił */
static float jedX, jedZ, jedV; /* dokąd i jak szybko porusza się gracz: szybko jadącemu ulica zaludnia się przed maską, a nie dookoła */
static int spawn_far(int first) {
  for (int t = 0; t < 14; t++) {
    float a = t & 1 ? (jedV > 3 ? atan2f(jedX, jedZ) : W.yaw) + (rnd(501) - 250) / 1000.0f : rnd(6283) / 1000.0f, r = first ? 42 + rnd(5800) / 100.0f : SEE_R - 5 + rnd(700) / 100.0f, x = W.px + sinf(a) * r, z = W.pz + cosf(a) * r, d;
    if (!wk_place(x, z, 9, &x, &z)) continue;
    d = hypotf(x - W.px, z - W.pz); if (d < (first ? 40 : SEE_R - 8) || d > SEE_R + 3 || !(Mi ? mi_widzi(x, z, 0) : world_los(W.px, W.pz, x, z))) continue; /* na samej granicy zasięgu, gdzie i tak dopiero wyłania się z powietrza */
    int ri = -1; for (int k = 0; k < 6 && ri < 0; k++) { int q = rnd(nres), busy = res[q].dead; for (int i = 0; i < MAXP && !busy; i++) busy = peds[i].alive && peds[i].res == q; if (!busy) ri = q; }
    if (ri < 0) return 0;
    farNew = 1; Ped *p = ped_new(res[ri].kind, res[ri].job, res[ri].sex, res[ri].seed); farNew = 0; if (!p) return 0;
    p->res = ri; if (!first) p->jest = 0; p->x = p->ox = x; p->z = p->oz = z;
    Item e = {0, G_SHOP, 0}; float k = rnd(3) ? 0.2f : 1.0f; /* najczęściej w stronę gracza */
    e.b = rnd(100) < 75 ? -1 : (short)near_bld(rnd(3) ? BC_SHOP : BC_OFFICE, (unsigned)rnd(30000), W.px + (x - W.px) * k, W.pz + (z - W.pz) * k, 0, 50); if (e.b < 0) e.what = G_STROLL;
    set_goal(p, &e); p->ang = p->prevAng = atan2f(p->gx - x, p->gz - z);
    return 1;
  }
  return 0;
}
static const uint8_t VKJ[VK_N] = {J_CLERK, J_CLERK, J_BOSS, J_WORKER, J_THUG, J_BUM, J_HOUSEWIFE, J_NIGHT, J_HOUSEWIFE, J_KID, J_KID};
static int kobieta(int k) { return k == VK_LADY || k == VK_LADYRICH || k == VK_MATRON || k == VK_GIRL; }
/* spacer alejką: para idzie obok siebie, bo oboje losują skręty tak samo */
static void ped_go(Ped *p, float vx, float vz, float sp, float dt);
static int spawn_aleja(int first) {
  const KxPaths *w = pk_spacer(); if (!w || !nAl) return 0; int h = clock_hour(), noc = h >= 22 || h < 6;
  for (int t = 0; t < (first ? 24 : 10); t++) {
    int k = rnd(nAl), k2 = rnd(nAl); if (hypotf(alX[k2][0] - W.px, alX[k2][1] - W.pz) < hypotf(alX[k][0] - W.px, alX[k][1] - W.pz)) k = k2; float x = alX[k][0], z = alX[k][1], d = hypotf(x - W.px, z - W.pz); int dal = d > 58 && mi_widzi(x, z, 0); if (d > SEE_R - 4 || d < (first ? 5 : 14) || !free_at(x, z)) continue; if (!first && !dal && !hidden(x, z, 34)) continue;
    static const uint8_t DZ[12] = {VK_GENT, VK_LADY, VK_LADY, VK_GENT, VK_CLERK, VK_MATRON, VK_LADYRICH, VK_RICH, VK_WORKER, VK_BOY, VK_GIRL, VK_GENT}, NO[6] = {VK_THUG, VK_GENT, VK_WORKER, VK_BUM, VK_GENT, VK_LADY}; int kind = noc ? NO[rnd(6)] : DZ[rnd(12)], para = rnd(100) < 38 && kind != VK_BUM && kind != VK_THUG; unsigned los = (unsigned)rnd(30000) * 7919u + 5u; int dir = rnd(2) ? 1 : -1; Ped *p0 = NULL;
    for (int e = 0; e <= para; e++) { int kd = !e ? kind : kobieta(kind) ? kind == VK_LADYRICH ? VK_RICH : kind == VK_GIRL ? VK_MATRON : rnd(3) ? VK_GENT : VK_LADY : kind == VK_BOY ? VK_LADY : kind == VK_RICH ? VK_LADYRICH : VK_LADY; Ped *p = ped_new(kd, VKJ[kd], kobieta(kd), (unsigned)rnd(30000) * 7919u + 17u); if (!p) return 0;
      float hw = fmaxf(w->path[alS[k].path].hw, 0.6f); p->alej = 1; p->go = alS[k]; p->go.dir = (signed char)dir; p->aLos = los; p->aLane = CLAMP(0.12f / hw + (e ? 0.50f / hw : 0), 0, 0.92f); if (!para) p->aLane = rnd(80) / 100.0f; if (p0) p->speed = p0->speed; else p->speed *= 0.86f; p0 = p; kxpa_go_pos(w, &p->go, p->aLane, &p->x, &p->z); p->ox = p->x; p->oz = p->z; float tx, tz; KxpaGo g = p->go; kxpa_go(w, &g, 1, los); kxpa_go_pos(w, &g, p->aLane, &tx, &tz); p->ang = p->prevAng = atan2f(tx - p->x, tz - p->z); p->goal = G_STROLL; if (!first) p->jest = 0; }
    return 1;
  }
  return 0;
}
static void ped_aleja(Ped *p, float dt) { /* idzie za punktem sunącym po alejce o krok przed nim */
  const KxPaths *w = pk_spacer(); float x, z; if (!w) { p->alej = 0; return; } kxpa_go_pos(w, &p->go, p->aLane, &x, &z); float vx = x - p->x, vz = z - p->z, d = hypotf(vx, vz);
  float ddx = p->x - W.px, ddz = p->z - W.pz, fx = sinf(p->ang), fz = cosf(p->ang), bok = ddx * fz - ddz * fx; if (ddx * ddx + ddz * ddz < 0.8f && -(ddx * fx + ddz * fz) > 0 && fabsf(bok) < 0.40f && car_player() < 0) { p->waitP += dt; p->lookT = 1.2f; if (p->waitP < 0.8f) return; float sg = bok >= 0 ? 1 : -1; move_circle(&p->x, &p->z, fz * sg * p->speed * dt * 0.9f, -fx * sg * p->speed * dt * 0.9f, 0.16f, NULL); return; } if (p->waitP > 0) p->waitP -= dt * 0.4f;
  if (d < 0.95f) { p->aLos = p->aLos * 1103515245u + 12345u; if (kxpa_go(w, &p->go, fmaxf(p->speed * dt, 0.95f - d > 0.3f ? 0.3f : 0), p->aLos)) { float tx, tz; if (wk_place(x, z, 3, &tx, &tz)) { p->alej = 0; Item e = {0, G_STROLL, 0}; set_goal(p, &e); return; } } p->stuckT = 0; }
  else if (d > p->lastD - p->speed * dt * 0.2f) { p->stuckT += dt; if (p->stuckT > 1.6f) { p->stuckT = 0; p->side = -p->side; if (++p->jam > 2) { p->jam = 0; p->ghost = 1.0f; } } } else if (p->stuckT > 0) p->stuckT -= dt * 0.5f; p->lastD = d; if (d > 9) { KxpaGo g; if (kxpa_go_at(w, p->x, p->z, 9, &g)) p->go = g; else { p->alej = 0; Item e = {0, G_STROLL, 0}; set_goal(p, &e); } return; }
  if (d > 0.05f) ped_go(p, vx, vz, p->speed * (d > 1.6f ? 1.15f : 1), dt);
}
/* przyjezdny: spacerowicz tam, gdzie nikt nie mieszka (parki, śródmieście, doki) */
static int spawn_visitor(void) {
  for (int k = 0; k < 10; k++) {
    float a = rnd(6283) / 1000.0f, r = 20 + rnd(2200) / 100.0f, x = W.px + cosf(a) * r, z = W.pz + sinf(a) * r;
    if (!wk_place(x, z, Mi ? 8 : 0, &x, &z) || !hidden(x, z, 34)) continue;
    int h = clock_hour(), night = h >= 21 || h < 5;
    static const uint8_t DAY[16] = {VK_GENT, VK_GENT, VK_CLERK, VK_LADY, VK_LADY, VK_LADY, VK_WORKER, VK_WORKER, VK_WORKER, VK_MATRON, VK_RICH, VK_LADYRICH, VK_BOY, VK_GIRL, VK_CLERK, VK_BUM};
    static const uint8_t NGT[8] = {VK_THUG, VK_THUG, VK_GENT, VK_RICH, VK_LADYRICH, VK_LADY, VK_WORKER, VK_BUM};
    int kind = night ? NGT[rnd(8)] : DAY[rnd(16)];
    static const uint8_t KJ[VK_N] = {J_CLERK, J_CLERK, J_BOSS, J_WORKER, J_THUG, J_BUM, J_HOUSEWIFE, J_NIGHT, J_HOUSEWIFE, J_KID, J_KID};
    Ped *p = ped_new(kind, KJ[kind], kind == VK_LADY || kind == VK_LADYRICH || kind == VK_MATRON || kind == VK_GIRL, (unsigned)rnd(30000) * 7919u + 13u);
    if (!p) return 0;
    p->x = p->ox = x; p->z = p->oz = z;
    Item e = {0, G_STROLL, 0}; set_goal(p, &e);
    p->ang = p->prevAng = atan2f(p->gx - x, p->gz - z);
    return 1;
  }
  return 0;
}
static int clipn(const char *n) { return human_clip(n); }
static int pick_clip(const char *const *n, int k, unsigned h) { return clipn(n[h % (unsigned)k]); }
static void spot_pose(Ped *p, const Spot *s) { /* wygląd i zajęcie człowieka z miejsca */
  unsigned h = p->seed;
  p->st = P_SPOT; p->prop = PR_NONE; p->clip = -1;
  switch (s->kind) {
    case S_NEWSBOY: p->clip = clipn("sell_paper"); p->prop = PR_PAPERS; break;
    case S_SHINE: if (s->slot) p->clip = clipn("shine_shoes"); else { p->clip = clipn("read_paper"); p->prop = PR_PAPER; } break;
    case S_BUSK: p->clip = clipn("violin"); p->prop = PR_VIOLIN; break;
    case S_SWEEP: p->clip = clipn(h & 1 ? "sweep" : "broom"); p->prop = PR_BROOM; break;
    case S_LEAN: p->clip = clipn(h % 3 ? "lean_wall" : "arms_cross"); if (h % 3 == 1) { p->clip = clipn("lean_wall"); p->prop = PR_NONE; } break;
    case S_BEG: p->clip = clipn("sit_ground"); break;
    case S_DICE: p->clip = clipn(s->slot == 1 ? "dice" : h & 1 ? "cheer" : "talk_explain"); break;
    case S_TALK: { static const char *const T[] = {"talk_calm", "talk_explain", "idle_wait", "laugh", "talk_teach", "arms_cross", "talk_calm"}; p->clip = pick_clip(T, 7, h); if (h % 7 == 2) { p->clip = clipn("smoke"); p->prop = PR_CIG; } break; }
    case S_WAIT: { static const char *const T[] = {"idle_bus", "read_paper", "idle_look", "pockets", "idle_hip", "read_paper"}; p->clip = pick_clip(T, 6, h); if (p->clip == clipn("read_paper")) p->prop = PR_PAPER; else if (h % 5 == 0) p->prop = PR_CASE; break; }
    case S_WINDOW: p->clip = clipn("window"); p->prop = PR_SPONGE; break;
    case S_BENCH: p->clip = -1; if (s->slot) { static const char *const T[] = {"sit_drink", "sit_talk", "sit_look", "sit_idle", "sit_relax"}; p->clip = pick_clip(T, 5, h); } break;
    case S_BREAK: p->clip = clipn(h & 1 ? "smoke" : "coffee"); p->prop = h & 1 ? PR_CIG : PR_CUP; break;
    case S_TRAFFIC: p->clip = clipn(h & 1 ? "traffic" : "traffic2"); break;
    case S_PHOTO: p->clip = clipn("photo"); break;
    case S_WORK: break;
    case S_PLAC: { int r = s->slot >> 4; switch (s->slot & 15) {
      case PS_GRZEJE: { static const char *const T[] = {"idle_cold", "idle_shiver", "talk_calm", "idle_cold", "talk_explain", "pockets"}; p->clip = pick_clip(T, 6, h); if (h % 6 == 5) { p->clip = clipn("drink"); p->prop = PR_BOTTLE; } break; }
      case PS_PRACA: { static const char *const T[] = {"hammer", "bend_work", "wrench", "smoke", "coffee", "stretch"}; int q = (int)(h % 6); p->clip = clipn(T[q]); p->prop = q == 3 ? PR_CIG : q == 4 ? PR_CUP : PR_NONE; break; }
      case PS_OGROD: p->clip = clipn(h % 3 == 0 ? "bend_work" : h % 3 == 1 ? "rake" : "pick_low"); if (h % 3 == 1) p->prop = PR_BROOM; break;
      case PS_MECZ: { static const char *const T[] = {"batter", "throw", "idle_teen", "cheer", "idle_hip"}; p->clip = clipn(T[r % 5]); if (r % 5 == 0) p->prop = PR_PALKA; break; }
      case PS_PRANIE: p->clip = clipn(h & 1 ? "window" : "window2"); break;
      case PS_HANDEL: { static const char *const T[] = {"arms_cross", "talk_explain", "idle_wait", "hands_back", "talk_calm", "idle_look"}; p->clip = pick_clip(T, 6, h); break; }
      case PS_KLIENT: if (r == 7) { static const char *const T[] = {"pray", "hands_back", "idle_wait", "pray"}; p->clip = pick_clip(T, 4, h); if (h % 3 == 0) { p->clip = clipn("hands_back"); p->prop = PR_NONE; } break; } /* nad grobem */
        { static const char *const T[] = {"chin_think", "idle_look", "talk_calm", "idle_wait2", "pockets", "idle_hip"}; p->clip = pick_clip(T, 6, h); if (h % 5 == 1) p->prop = kobieta(p->kind) ? PR_HANDBAG : PR_CIG; if (p->prop == PR_CIG) p->clip = clipn("smoke"); break; }
      case PS_WEDKARZ: p->clip = clipn("torch"); p->prop = PR_WEDKA; break;
      case PS_KELNER: p->clip = clipn("tray"); break;
      case PS_TRAGARZ: p->clip = clipn(h % 3 == 0 ? "crate_hold" : h % 3 == 1 ? "bend_work" : "idle_strong"); if (h % 3 == 0) p->prop = PR_CRATE; break;
      case PS_FOTOGRAF: p->clip = clipn("photo"); break;
      case PS_GOSC: { static const char *const T[] = {"idle_hip", "hands_back", "idle_wait"}; p->clip = pick_clip(T, 3, h); break; } /* pozuje do zdjęcia */
      case PS_ZABAWA: if (r == 2) { p->clip = clipn("batter"); p->prop = PR_KIJ; break; } /* fallthrough: golfista z kijem, reszta się bawi */
      default: { static const char *const T[] = {"cheer", "idle_teen", "wave", "laugh", "happy"}; p->clip = pick_clip(T, 5, h); break; }
    } break; }
    case S_BEAT: p->clip = clipn(h % 3 == 0 ? "idle_look" : h % 3 == 1 ? "idle_hip" : "arms_cross"); break;
    case S_DRUNK: p->clip = clipn(h & 1 ? "idle_drunk" : "sit_ground"); p->prop = h & 1 ? PR_BOTTLE : PR_NONE; break;
  }
}
static void spawn_spot(int si) {
  Spot *s = &spots[si];
  static const int8_t K[S_N][3] = {{VK_BOY, VK_BOY, VK_BOY}, {VK_GENT, VK_RICH, VK_CLERK}, {VK_GENT, VK_BUM, VK_CLERK}, {VK_WORKER, VK_WORKER, VK_CLERK}, {VK_THUG, VK_WORKER, VK_GENT}, {VK_BUM, VK_BUM, VK_BUM}, {VK_WORKER, VK_THUG, VK_WORKER},
    {VK_GENT, VK_LADY, VK_WORKER}, {VK_CLERK, VK_LADY, VK_GENT}, {VK_WORKER, VK_WORKER, VK_WORKER}, {VK_GENT, VK_LADY, VK_MATRON}, {VK_WORKER, VK_WORKER, VK_WORKER}, {0, 0, 0}, {VK_LADYRICH, VK_GENT, VK_LADY}, {VK_BUM, VK_THUG, VK_WORKER}, {VK_WORKER, VK_WORKER, VK_WORKER}, {0, 0, 0}, {0, 0, 0}};
  static const uint8_t KJ[VK_N] = {J_CLERK, J_CLERK, J_BOSS, J_WORKER, J_THUG, J_BUM, J_HOUSEWIFE, J_NIGHT, J_HOUSEWIFE, J_KID, J_KID};
  /* rano, po południu i wieczorem przychodzą inni ludzie; gazeciarz i żebrak mają stałe miejsca */
  int shift = s->kind == S_NEWSBOY || s->kind == S_BEG || s->kind == S_BUSK || s->kind == S_TRAFFIC || s->kind == S_BEAT ? 0 : H.day * 8 + H.clock / 180;
  unsigned h = hsh(hsh((unsigned)si, 515), (unsigned)shift);
  if (s->kind == S_BENCH && !s->slot && h % 3 == 0) return;
  if (s->n > 1 && s->kind == S_TALK && hsh(hsh((unsigned)(si - s->slot), 9), (unsigned)shift) % 3 == 0) return; /* nie zawsze ktoś tu gada */
  if (s->kind == S_WORK && !work_ready((int)s->h)) return;
  int kind = s->kind == S_SHINE && s->slot ? VK_BOY : s->kind == S_WORK && s->slot == 2 ? VK_CLERK : K[s->kind][h % 3];
  if (s->kind == S_PLAC) { int q = s->slot & 15; if (hsh(h, 77) % 5 == 0 && !obsluga(s)) return; /* nie zawsze ktoś jest */
    kind = q == PS_GRZEJE ? VK_BUM : q == PS_PRACA ? VK_WORKER : q == PS_OGROD ? (h % 3 ? VK_WORKER : VK_MATRON) : q == PS_MECZ ? VK_BOY : q == PS_PRANIE ? (h & 4 ? VK_MATRON : VK_LADY) : q == PS_ZABAWA ? s->slot >> 4 == 2 ? VK_GENT : h & 2 ? VK_BOY : VK_GIRL : -1;
    if (kind < 0) { static const uint8_t KU[8] = {VK_LADY, VK_MATRON, VK_GENT, VK_CLERK, VK_LADY, VK_WORKER, VK_GENT, VK_LADYRICH}, SP[4] = {VK_WORKER, VK_MATRON, VK_CLERK, VK_WORKER}; int r = s->slot >> 4; kind = q == PS_KLIENT && r == 7 ? h & 4 ? VK_MATRON : VK_GENT : q == PS_KLIENT && r == 8 ? h & 4 ? VK_LADYRICH : VK_GENT : q == PS_HANDEL ? r == 2 || r == 4 ? VK_CLERK : SP[h >> 4 & 3] : q == PS_TRAGARZ ? VK_WORKER : q == PS_WEDKARZ ? h & 8 ? VK_WORKER : VK_GENT : q == PS_KELNER || q == PS_FOTOGRAF ? VK_CLERK : KU[h >> 4 & 7]; } }
  Ped *p = ped_new(kind, KJ[kind], kind == VK_LADY || kind == VK_LADYRICH || kind == VK_MATRON || kind == VK_GIRL, h | 1);
  if (!p) return;
  if (s->kind == S_TRAFFIC || s->kind == S_BEAT) { human_variant_free(p->type); p->type = cop_face(-1, (int)(h % 4)); human_style(p->type, h, &p->style); }
  p->x = p->ox = s->x; p->z = p->oz = s->z; p->ang = p->prevAng = s->yaw; p->spot = si; p->job = p->job;
  s->who = (int16_t)(p - peds);
  if (s->kind == S_WORK) { work_join((int)s->h); if (work_pose((int)s->h, &p->wp)) { p->x = p->ox = p->wp.x; p->z = p->oz = p->wp.z; p->ang = p->prevAng = p->wp.ang; p->yy = p->oyy = p->wp.y; } }
  spot_pose(p, s);
}
/* zejście ze stanowiska: miejsce wolne; dead = dziś już nikt tu nie przyjdzie */
static void spot_quit(Ped *p) {
  if (p->spot < 0) return;
  Spot *s = &spots[p->spot]; s->who = -1; s->dead = 1; p->spot = -1;
  if (s->kind == S_WORK) work_leave((int)s->h, 1);
}

/* ---------------------------------------------------------------- budowa miasta */
int g_people_warm = 900;
void people_map(void) {
  MapDef *m = &S.maps[W.map];
  for (int i = 0; i < MAXP; i++) if (peds[i].alive) human_variant_free(peds[i].type);
  memset(peds, 0, sizeof peds);
  active = !m->interior && m->city != NULL;
  if (!active) return;
  work_map();
  static int made = -1;
  const CityDef *C = m->city;
  rs = (unsigned)(H.clock * 977 + 31 + H.day);
  if (made != W.map) {
    made = W.map;
    free(door); free(res);
    door = calloc((size_t)C->nb + 1, sizeof *door); res = calloc(NRES, sizeof *res);
    memset(ncls, 0, sizeof ncls);
    wk_map(); if (!okol) okol = malloc(sizeof(short) * 3000);
    for (int i = 0; i < C->nb; i++) {
      if (!bld_door(i, &door[i][0], &door[i][1], &door[i][2], &door[i][3])) { door[i][0] = -1; continue; }
      if (Mi || !wk_reach(i, door[i])) continue; /* bez dojścia chodnikiem nikt tu nie mieszka; nowe miasto: patrz region() */
      int c = bld_class(i);
      cls[c][ncls[c]++] = (short)i;
    }
    nPark = 0; nspot = 0;
    if (!Mi) for (int k = 0; k < 6000 && nPark < 64; k++) { /* alejki parkowe */
      int x = (int)(hsh(5, (unsigned)k) % (unsigned)m->w), z = (int)(hsh(6, (unsigned)k) % (unsigned)m->h);
      if (city_tile(x, z) == '/') { parkX[nPark] = (short)x; parkZ[nPark++] = (short)z; }
    }
    if (!Mi) { make_residents(); make_spots(C); }
  }
  for (int i = 0; i < nspot; i++) { spots[i].who = -1; spots[i].dead = 0; spots[i].omin = 0; }
  if (Mi) region(W.px, W.pz);
  spawnT = 0; scan = 0;
  for (int i = 0; i < 90; i++) people_spawn_step(1);
  for (int i = 0; i < g_people_warm; i++) for (int k = 0; k < MAXP; k++) { /* ulica od razu w ruchu: pierwsze sekundy odegrane przed wejściem gracza */
    if (!k) planUsed = 0;
    Ped *p = &peds[(k + i) % MAXP]; if (p->alive && p->spot < 0) ped_update(p, 1.0f / 30);
  }
}

/* ilu ludzi powinno być teraz na ulicy (0..1): pora dnia i pogoda */
static float crowd(void);
float people_crowd(void) { return crowd(); }
static float crowd(void) {
  static const float D[24] = {.22f, .16f, .10f, .08f, .10f, .24f, .55f, .90f, 1.0f, .85f, .85f, .95f, 1.0f, .95f, .85f, .90f, 1.0f, 1.0f, .90f, .75f, .62f, .52f, .42f, .30f};
  int h = clock_hour(); float f = (H.clock % 60) / 60.0f, k = D[h] * (1 - f) + D[(h + 1) % 24] * f;
  if (Mi) { /* śródmieście i targ pełne, wille i las prawie puste */
    static const float T[DT_COUNT] = {[DT_LOOP] = 1.25f, [DT_OBRZEZE] = 0.9f, [DT_GOLD] = 0.8f, [DT_RIVERNORTH] = 0.95f, [DT_OLDTOWN] = 0.85f, [DT_WILLE] = 0.3f, [DT_POLONIA] = 0.95f, [DT_ITALIA] = 1.05f, [DT_ZACHOD] = 0.75f, [DT_ZACHODB] = 0.6f, [DT_FABRYKI] = 0.55f,
      [DT_LEVEE] = 1.0f, [DT_CHINATOWN] = 1.1f, [DT_MOTORY] = 0.85f, [DT_POLUDNIE] = 0.85f, [DT_KENWOOD] = 0.5f, [DT_RZEZNIE] = 0.7f, [DT_BARAKOWA] = 0.65f, [DT_BEVERLY] = 0.4f, [DT_MIASTECZKO] = 0.55f, [DT_RYNEK] = 1.2f, [DT_HUTA] = 0.45f, [DT_NIC] = 0.07f};
    int d = mi_zone(W.px, W.pz); k *= T[d < 0 ? DT_NIC : Mi->zone[d].typ];
  }
  return k * (1 - 0.45f * g_wx.now.rain) * (1 - 0.35f * g_wx.now.storm) * (1 - 0.30f * CLAMP(g_wx.now.snow, 0, 1));
}
void people_spawn_step(int first) {
  if (Mi && fmaxf(fabsf(W.px - ancX), fabsf(W.pz - ancZ)) > 45) region(W.px, W.pz);
  int lim = (int)(g_pedBudget * crowd() * (Mi && lok_inside(W.px, W.gy + 0.5f, W.pz) ? 0.6f : 1) + 0.5f), n = npeds(), h = clock_hour(); /* gracz w środku: mniej ludzi na ulicy, więcej na sali */
  { int na = 0; for (int i = 0; i < MAXP; i++) na += peds[i].alive && !(peds[i].in && peds[i].rail); if (na > MAXP - 44) return; }
  if (lim > MAXP - 4) lim = MAXP - 4;
  /* ludzie z ulicy: stałe miejsca w zasięgu, najwyżej połowa limitu */
  int ns = 0, cap = Mi && nres < 260 ? lim * 3 / 4 : lim / 2 + 2; for (int i = 0; i < MAXP; i++) ns += peds[i].alive && peds[i].spot >= 0; /* gdzie mało kto mieszka (molo, park), tam więcej ludzi ma stałe zajęcie */
  if (first && nspot) { /* nowa okolica: najpierw obsługa i najbliżsi */
    int b = -1; float bs = 1e9f; for (int i = 0; i < nspot; i++) { Spot *s = &spots[i]; if (s->who >= 0 || s->dead || s->omin == W.time + 1) continue; float q = hypotf(s->x - W.px, s->z - W.pz) - (obsluga(s) ? 30 : 0) + (s->kind == S_BENCH && s->slot ? hsh((unsigned)i, 9) % 24 : 0); if (q < bs) { bs = q; b = i; } }
    if (b >= 0) { spots[b].omin = W.time + 1; scan = (b + nspot - 1) % nspot; }
  }
  for (int k = 0; k < (first ? 1 : 24) && nspot; k++) {
    scan = (scan + 1) % nspot;
    Spot *s = &spots[scan];
    float dx = s->x - W.px, dz = s->z - W.pz, d2 = dx * dx + dz * dz;
    int dal = Mi && d2 > 62 * 62 && d2 < 92 * 92; if (s->who >= 0 || s->dead || (d2 > 40 * 40 && !dal) || !in_hours(h, s->h0, s->h1)) continue;
    if (ns >= (obsluga(s) ? cap + 10 : dal ? cap * 6 / 10 : d2 < 24 * 24 ? cap + 6 : cap)) {
      if (first || dal || d2 > 26 * 26) continue; int o = -1; float od = 44 * 44; /* odległe miejsce, którego nikt nie widzi, oddaje człowieka temu tutaj */
      for (int i = 0; i < MAXP; i++) { Ped *p = &peds[i]; if (!p->alive || p->spot < 0 || p->act || spots[p->spot].kind == S_WORK) continue; float x = p->x - W.px, z = p->z - W.pz, q = x * x + z * z; if (q > od && do_oddania(p, 38)) { od = q; o = i; } } if (o < 0) continue; ped_free(&peds[o]); ns--; }
    if ((s->kind == S_DICE || s->kind == S_BENCH || s->kind == S_PHOTO || s->kind == S_TALK || s->kind == S_BUSK || (s->kind == S_PLAC && (s->slot & 15) != PS_GRZEJE)) && g_rainK > 0.15f) continue;
    if (dal ? !mi_widzi(s->x, s->z, 0) : !first && !hidden(s->x, s->z, 30)) continue; /* z daleka od razu widać, że ktoś tam siedzi */
    if (first && d2 < 1.5f * 1.5f) continue;
    spawn_spot(scan); ns++; if (dal && !first && spots[scan].who >= 0) peds[spots[scan].who].jest = 0;
    if (!first) return; /* najwyżej jedno nowe ciało na raz */
  }
  int want = (int)((Mi ? g_pedBudget * 0.60f : fminf(18, g_pedBudget * 0.42f)) * crowd() + 0.5f), see = in_sight();
  if (n > lim + 3 || (n >= lim && see < want)) for (int k = 0; k < MAXP; k++) { /* zbyt wielu za rogiem: ustępują miejsca tym na widocznej ulicy; nocą miasto pustoszeje */
    Ped *p = &peds[(k + scan) % MAXP]; float dx = p->x - W.px, dz = p->z - W.pz;
    if (p->alive && !p->act && p->spot < 0 && p->st == P_WALK && dx * dx + dz * dz > 16 * 16 && do_oddania(p, 38)) { ped_free(p); n--; break; }
  }
  if (Mi && nres) { /* w głębi ulicy osobny limit */
    int nf = 0, lf = (int)(g_pedBudget * crowd() * 1.15f); for (int i = 0; i < MAXP; i++) nf += peds[i].alive && peds[i].far;
    for (int k = 0; k < (first ? 1 : jedV > 6 ? 4 : 2) && nf < lf && n < lim + 14; k++) nf += spawn_far(first);
  }
  if (Mi && nAl && n < lim + 10) { /* spacer po parku i molo: tym tłumniej, im więcej alejek w okolicy */
    int na = 0, w = (int)(fminf(alL / 13.0f, g_pedBudget * (nres < 260 ? 0.62f : 0.42f)) * crowd() * (g_rainK > 0.2f ? 0.35f : 1)); for (int i = 0; i < MAXP; i++) na += peds[i].alive && peds[i].alej; if (na < w && spawn_aleja(first)) return;
  }
  if (n >= lim || !nres) return;
  if (see < want && spawn_ahead(first)) return;
  int tries = first ? 40 : 60;
  for (int k = 0; k < tries; k++) {
    static int cur; cur = (cur + 1) % nres;
    int b = res[cur].home, w = res[cur].work;
    if (fabsf(door[b][0] - W.px) + fabsf(door[b][1] - W.pz) > 130 && fabsf(door[w][0] - W.px) + fabsf(door[w][1] - W.pz) > 130) continue;
    if (spawn_resident(cur, n < lim * 0.8f && rnd(12) == 0)) return;
  }
  if (n < lim * 0.75f) spawn_visitor();
}

/* ---------------------------------------------------------------- ruch */
static void ped_step(Ped *p, float x, float z) { /* przesunięcie, które nie wchodzi w mur: ślizga się wzdłuż niego */
  float r = 0.13f, ax = x + (x > p->x ? r : -r), az = z + (z > p->z ? r : -r);
  if (wk_wall(p->x, p->z)) { p->x = x; p->z = z; return; } /* już w środku (próg bramy): niech wyjdzie */
  if (x != p->x && wk_wall(ax, p->z)) x = p->x;
  if (z != p->z && wk_wall(x, az)) z = p->z;
  p->x = x; p->z = z;
}
static void ped_go(Ped *p, float vx, float vz, float sp, float dt) { /* krok w stronę (vx,vz) z płynnym obrotem i omijaniem */
  float l = sqrtf(vx * vx + vz * vz);
  if (l < 1e-4f) return;
  vx /= l; vz /= l;
  if (p->far) { turn_to(p, atan2f(vx, vz), 8, dt); ped_step(p, p->x + vx * sp * dt, p->z + vz * sp * dt); return; }
  if (p->ghost > 0) { p->ghost -= dt; turn_to(p, atan2f(vx, vz), 8, dt); ped_step(p, p->x + vx * sp * dt, p->z + vz * sp * dt); return; }
  /* rozsuwanie się: ustępuje w prawo */
  for (int i = 0; i < MAXP; i++) {
    Ped *q = &peds[i];
    if (q == p || !q->alive || q->st == P_DOWN) continue;
    float dx = q->x - p->x, dz = q->z - p->z, d2 = dx * dx + dz * dz;
    if (d2 > 0.75f * 0.75f || d2 < 1e-5f) continue;
    float d = sqrtf(d2), f = (dx * vx + dz * vz) / d;
    if (f < 0.2f) { if (d < 0.30f) { p->x -= dx / d * dt * 0.4f; p->z -= dz / d * dt * 0.4f; } continue; }
    float k = (0.75f - d) / 0.75f * 1.1f, side = (dx * vz - dz * vx) > 0.03f ? -1.0f : 1.0f;
    vx += vz * k * side; vz += -vx * k * side * 0.9f;
  }
  l = sqrtf(vx * vx + vz * vz); vx /= l; vz /= l;
  kxc_steer(city_coll(), p->x, p->z, &vx, &vz, 0.165f, 0.34f, &p->side, KXC_SOLID); /* latarnie, hydranty, kosze */
  float want = atan2f(vx, vz), da = wrapa(want - p->ang), w = 1 - expf(-dt * (p->panicT > 0 ? 11 : 6));
  p->ang = wrapa(p->ang + CLAMP(da * w, -dt * 5.2f, dt * 5.2f));
  float c = cosf(da), k = c > 0.55f ? 1 : c > 0 ? c * 0.8f : 0; /* zawraca: najpierw obrót, potem krok */
  float s = sp * k * dt;
  ped_step(p, p->x + sinf(p->ang) * s, p->z + cosf(p->ang) * s);
  kxc_resolve(city_coll(), &p->x, &p->z, 0.16f, KXC_SOLID);
  float ddx = p->x - W.px, ddz = p->z - W.pz;
  if (ddx * ddx + ddz * ddz < 24 * 24) { V3 pu = kxp_push_sphere(v3(p->x, world_ground(p->x, p->z) + 0.45f, p->z), 0.16f, v3(sinf(p->ang) * sp * k, 0, cosf(p->ang) * sp * k), 70); p->x += pu.x; p->z += pu.z; }
}
static int make_path(Ped *p) {
  if (planUsed >= (Mi ? 3 : 1)) return 0;
  planUsed++;
  WkAsk q = {p->x, p->z, p->gx, p->gz, fabsf(p->laneW), p->panicT > 0 ? -1 : p->bld, p->src, p->panicT > 0, p->bld >= 0 ? door[p->bld] : NULL};
  p->np = wk_path(&q, p->path, PATHN, &p->more);
  p->ip = 0; p->plan = 0; p->lastD = 1e9f; p->stuckT = 0; p->src = -1; p->cross = 0; p->px = p->x; p->pz = p->z; p->shift = 0;
  if (!p->np) { p->planT = 1.5f; return 0; }
  return 1;
}
static void arrive(Ped *p) {
  if (p->bld >= 0) {
    float *d = door[p->bld], dx = d[0] - p->x, dz = d[1] - p->z;
    if (dx * dx + dz * dz < 6 * 6) { p->st = P_DOOR; p->doorOut = 0; p->stT = 0; return; }
  }
  /* spacer: postój, rozejrzenie, potem dalej */
  static const char *const ST[] = {"idle_look", "check_watch", "pockets", "hands_back", "stretch2", "chin_think", "light_cig"};
  p->st = P_STAND; p->stT = 2.5f + rnd(60) / 10.0f; p->clip = p->prop || rnd(3) == 0 ? -1 : pick_clip(ST, 7, (unsigned)rnd(1000));
}
static void ped_walk(Ped *p, float dt) {
  float ddx = p->x - W.px, ddz = p->z - W.pz, d2p = ddx * ddx + ddz * ddz;
  if (p->plan && p->planT <= 0) make_path(p);
  if (p->planT > 0) p->planT -= dt;
  if (p->ip >= p->np) {
    if (p->plan) return;
    if (!p->more || p->np == 0) { if (p->panicT > 0) { p->gx = p->x + rnd(41) - 20; p->gz = p->z + rnd(41) - 20; p->plan = 1; } else arrive(p); }
    else p->plan = 1; /* dalszy odcinek długiej drogi */
    return;
  }
  /* uprzejmość: przystaje przed graczem, potem go obchodzi */
  float fx = sinf(p->ang), fz = cosf(p->ang), side = ddx * fz - ddz * fx;
  if (p->panicT <= 0 && d2p < 0.8f && -(ddx * fx + ddz * fz) > 0 && fabsf(side) < 0.40f && car_player() < 0) {
    p->waitP += dt; p->lookT = 1.2f;
    if (p->waitP < 0.8f) return;
    float sg = side >= 0 ? 1 : -1;
    move_circle(&p->x, &p->z, fz * sg * p->speed * dt * 0.9f, -fx * sg * p->speed * dt * 0.9f, 0.16f, NULL);
    return;
  }
  if (p->waitP > 0) p->waitP -= dt * 0.4f;
  const KxwkPt *t = &p->path[p->ip]; float ax = p->ip ? t[-1].x : p->px, az = p->ip ? t[-1].z : p->pz, sx = t->x - ax, sz = t->z - az, sl = sqrtf(sx * sx + sz * sz) + 1e-4f; sx /= sl; sz /= sl;
  /* wejście na pasy: tylko gdy starczy zielonego na całą jezdnię, a bez świateł w luce między autami */
  if (t->kind != KXWK_CROSS) p->cross = 0;
  else if (p->panicT <= 0 && !p->cross) {
    float w = sl; for (int k = p->ip + 1; k < p->np && p->path[k].kind == KXWK_CROSS; k++) w += hypotf(p->path[k].x - p->path[k - 1].x, p->path[k].z - p->path[k - 1].z);
    float need = (w + 0.4f) / (p->speed * 1.25f), left = wk_green(t, p->x, p->z, fabsf(sz) > fabsf(sx)), ex = ax - p->x, ez = az - p->z; if (!Mi) { ex += sx * 0.25f; ez += sz * 0.25f; }
    int lit = left < 99, go = !lit || left > need * 0.85f;
    for (float q = w * 0.5f - floorf(w / 5) * 1.25f; go && q <= w; q += 2.5f) go = !cars_coming(ax + sx * q, az + sz * q, lit ? 1.0f : fminf(need, 4));
    if (!go && p->stT < (lit ? 45 : 14)) {
      if (ex * ex + ez * ez > 0.09f && ex * sx + ez * sz > -0.3f) { ped_go(p, ex, ez, p->speed, dt); return; }
      p->st = P_WAIT; p->stT += dt; turn_to(p, atan2f(sx, sz), 5, dt);
      return;
    }
    p->stT = 0; p->st = P_WALK; p->cross = 1; p->stuckT = 0;
  }
  p->st = P_WALK;
  float vx = t->x - sz * p->shift - p->x, vz = t->z + sx * p->shift - p->z, d = sqrtf(vx * vx + vz * vz);
  if (d < 0.36f || (vx * sx + vz * sz) < 0.05f) { p->ip++; p->lastD = 1e9f; if (p->shift && p->ip < p->np && !p->cross) p->shift *= 0.5f; return; }
  float sp = p->speed;
  if (p->panicT > 0) sp = p->runV > 0 ? p->runV : human_walk_speed(p->type, &p->style, 1);
  else if (p->cross) sp *= wk_green(t, p->x, p->z, fabsf(sz) > fabsf(sx)) < 0.5f ? 1.75f : 1.25f; /* światło się zmienia: podbiega */
  if (d > p->lastD - sp * dt * 0.2f) { p->stuckT += dt; if (p->stuckT > 1.4f) { p->stuckT = 0; p->shift = p->shift > 0 ? -0.3f : 0.3f; p->side = -p->side; if (++p->jam > 2) { p->jam = 0; p->ghost = 1.0f; } } } else if (p->stuckT > 0) p->stuckT -= dt * 0.5f;
  p->lastD = d;
  { /* celuje w punkt kilka kroków dalej na swojej linii, nie od razu w jej koniec: zepchnięty na trawnik wraca na chodnik, zamiast iść prosto w róg domu */
    float wzd = (p->x - ax) * sx + (p->z - az) * sz, bok = (p->x - ax) * -sz + (p->z - az) * sx - p->shift; if (fabsf(bok) > 0.35f && wzd + 1.8f < sl) { vx = sx * 1.8f + sz * bok; vz = sz * 1.8f - sx * bok; } }
  ped_go(p, vx, vz, sp, dt);
  if (!p->far && p->panicT <= 0 && wk_kind(p->x, p->z) == WK_ROAD) { /* tłum zepchnął go z pasów albo z krawężnika: wraca bokiem na swoją linię */
    float e = (p->z - az) * sx - (p->x - ax) * sz, k = CLAMP(e, -2.0f * dt, 2.0f * dt); p->x += sz * k; p->z -= sx * k;
  }
  /* drobne odruchy w marszu */
  if (!p->far && p->panicT <= 0 && (p->gestT -= dt) < 0) {
    p->gestT = 14 + rnd(300) / 10.0f;
    if (!p->prop && p->sex == 0 && rnd(3) == 0 && d2p < 400) human_gesture(&p->an, clipn(rnd(2) ? "check_watch" : "hat_fix"), 1);
    if (d2p < 9 && W.time > 600 && rnd(2) == 0 && p->kind != VK_BOY && p->sex == 0 && !p->prop) { human_gesture(&p->an, clipn("tip_hat"), 1); p->lookT = 2.5f; }
  }
  if (d2p < 6.5f && p->lookT <= 0 && rnd(240) == 0) p->lookT = 1.5f + rnd(20) / 10.0f;
}
static void run_from(Ped *p, float x, float z) {
  float dx = p->x - x, dz = p->z - z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
  spot_quit(p);
  p->prop = PR_NONE; p->clip = -1; p->bld = -1; p->goal = G_STROLL;
  if (p->gest) { human_gesture(&p->an, -1, 0); p->gest = 0; }
  p->gx = p->x + dx / d * 30 + rnd(15) - 7; p->gz = p->z + dz / d * 30 + rnd(15) - 7; p->cross = 0;
  p->plan = 1; p->planT = 0; p->np = p->ip = 0; p->st = P_WALK; p->stT = 0;
}
static float ped_floor(const Ped *p) { float g; return p->high && kol_ground(p->x, p->yy + 0.05f, p->z, &g) ? g : world_ground(p->x, p->z); }
static int knockPart = HC_BODY;
void people_healed(int k) { /* opatrzony: wraca do domu, kulejąc */
  Ped *p = &peds[k]; if (!p->alive) return; p->hp = 20; p->st = P_WALK; p->clip = -1; p->panicT = 0; p->stT = 0; int w = human_clip(p->seed & 1 ? "walk_belly" : "walk_drag"); if (w >= 0) p->style.walk = (short)w; p->speed *= 0.6f;
  if (p->res >= 0) { res[p->res].dead = 0; if (Mi) for (int i = 0; i < 256; i++) if (deadS[i] == res[p->res].seed) deadS[i] = 0; }
  Item e = {0, G_HOME, 0}; set_goal(p, &e);
}
static void knock(Ped *p, V3 hit, V3 push, int hurt) {
  float sp = p->st == P_WALK ? (p->panicT > 0 ? 2.0f : p->speed) : 0;
  if (p->st == P_DOWN) return;
  if (p->gest) { human_gesture(&p->an, -1, 0); p->gest = 0; }
  int bed = p->spot >= 0 && spots[p->spot].kind == S_WORK && p->yy > world_ground(p->x, p->z) + 0.2f;
  p->rail = 0; human_drop(&p->an, p->type, p->x, bed || p->high ? p->yy : world_ground(p->x, p->z), p->z, p->ang, v3(sinf(p->ang) * sp, 0, cosf(p->ang) * sp), hit, push);
  p->hp -= hurt; p->st = P_DOWN; p->stT = 0; if (!p->act) p->prop = PR_NONE; /* aktor upuści rzecz sam: scenki.c */ p->umbr = 0;
  spot_quit(p);
  if (p->hp <= 0) ranni_fall(&p->an, p->type, &p->x, &p->z, &p->ang, NULL, (int)(p - peds), knockPart, WPN_PISTOL);
  if (p->hp <= 0 && p->res >= 0) { res[p->res].dead = 1; if (Mi) deadS[ndeadS++ % 256] = res[p->res].seed; }
}
static void ped_update(Ped *p, float dt) {
  p->ox = p->x; p->oz = p->z;
  p->animT += dt; if (p->lookT > 0) { p->lookT -= dt; if (p->lookT <= 0) p->lookAt = 0; }
  p->actMv = 0; if (p->sayT > 0) p->sayT -= dt;
  if (p->precz) { p->jest -= dt * 1.7f; if (p->jest <= 0) { ped_free(p); return; } } else if (p->jest < 1) p->jest = fminf(1, p->jest + dt * 1.4f);
  if (p->st == P_RAIL) return;
  float dx = p->x - W.px, dz = p->z - W.pz, d2 = dx * dx + dz * dz;
    float lim = Mi ? SEE_R + 6 : p->act ? 70 : p->spot >= 0 ? 46 : 50;
  if (Mi && p->spot >= 0 && d2 > 48 * 48 && (W.time + (int)(p - peds)) % 30 == 0 && !mi_widzi(p->x, p->z, 1.6f)) { ped_free(p); return; }
  if (Mi && p->spot < 0 && !p->act) {
    if (p->far ? d2 < FAR_R * FAR_R : d2 > (FAR_R + 4) * (FAR_R + 4)) { p->far = !p->far; } /* ten sam człowiek, tylko dokładniej liczony */
    if (p->far && p->st != P_DOWN && --p->skip < 0) { /* poza widoczną ulicą nikogo daleko nie trzeba */ p->skip = 40 + rnd(40); if (do_oddania(p, 0)) { ped_free(p); return; } }
  }
  if (d2 > lim * lim && !(p->st == P_DOWN && d2 < 70 * 70)) { ped_free(p); return; }
  if (p->panicT > 0) { p->panicT -= dt; if (p->panicT <= 0 && p->st == P_WALK) { Item e = {0, G_STROLL, 0}; set_goal(p, &e); } }
  switch (p->st) {
    case P_ACT: p->clipT += dt; break;
    case P_WALK: case P_WAIT: if (p->alej && p->panicT <= 0 && !p->act) ped_aleja(p, dt); else ped_walk(p, dt); break;
    case P_DOOR: {
      if (p->doorOut) { /* wychodzi na próg i na chodnik */
        p->stT += dt; float s = p->speed * dt; p->x += p->fromX * s; p->z += p->fromZ * s;
        if (p->stT * p->speed > 0.85f) { p->st = p->act ? P_ACT : P_WALK; p->stT = 0; p->plan = 1; }
        break;
      }
      float *d = door[p->bld], tx = d[0] - d[2] * 0.02f, tz = d[1] - d[3] * 0.02f, vx = tx - p->x, vz = tz - p->z;
      if (p->stT <= 0) {
        if (vx * vx + vz * vz > 0.10f) { ped_go(p, vx, vz, p->speed, dt); p->stuckT += dt; if (p->stuckT > 9) { p->st = P_WALK; p->stuckT = 0; Item e = {0, G_STROLL, 0}; set_goal(p, &e); } break; }
        p->stT = 0.01f; human_gesture(&p->an, clipn("door_push"), 1); if (d2 < 14 * 14) sfx_play_at(SFX_DOOR, sqrtf(d2) + 2);
      }
      p->stT += dt; turn_to(p, atan2f(-d[2], -d[3]), 8, dt);
      if (p->stT > 0.5f) { p->x -= d[2] * p->speed * 0.6f * dt; p->z -= d[3] * p->speed * 0.6f * dt; }
      if (p->stT > 1.15f) ped_free(p);
      break;
    }
    case P_STAND:
      p->stT -= dt; if (p->lookAt && p->lookT > 0) turn_to(p, atan2f(p->lookX - p->x, p->lookZ - p->z), 3, dt);
      if (p->stT <= 0) { Item e = {0, G_STROLL, 0}; p->clip = -1; p->st = P_WALK; p->stT = 0; if (p->res >= 0) { float x, z, f; Item c, fr; int o = locate(&res[p->res], H.day, H.clock, &x, &z, &c, &fr, &f); if (o == 1 || (!o && rnd(2))) e = c; } set_goal(p, &e); }
      break;
    case P_TALK: p->stT -= dt; p->lookT = 0.5f; turn_to(p, atan2f(-dx, -dz), 5, dt); if (p->stT <= 0) { if (p->spot >= 0) spot_pose(p, &spots[p->spot]); else { p->st = P_WALK; p->clip = -1; } p->stT = 0; } break;
    case P_SPOT: {
      Spot *s = &spots[p->spot];
      if (s->kind == S_WORK) { /* prowadzi praca.c; po godzinach rozchodzą się, gdy nikt nie patrzy */
        p->oyy = p->yy;
        if (!work_pose((int)s->h, &p->wp)) { ped_odejdz(p); break; }
        p->x = p->wp.x; p->z = p->wp.z; p->yy = p->wp.y; p->ang = p->wp.ang; p->clip = p->wp.clip; p->prop = p->wp.prop;
        if (!in_hours(clock_hour(), s->h0, s->h1) && hidden(p->x, p->z, 30)) ped_free(p);
        else if (s->slot == 2 && d2 < 6 && p->lookT <= 0 && rnd(200) == 0) p->lookT = 1.5f;
        break;
      }
      if (s->kind == S_PLAC && !in_hours(clock_hour(), s->h0, s->h1)) { if (hidden(p->x, p->z, 30)) ped_free(p); break; } /* za płotem: znika dopiero, gdy nikt nie patrzy */
      turn_to(p, s->yaw, 4, dt);
      if ((!in_hours(clock_hour(), s->h0, s->h1) || (g_rainK > 0.3f && (s->kind == S_DICE || s->kind == S_BENCH || s->kind == S_BUSK || s->kind == S_PHOTO))) && rnd(600) == 0) { /* koniec na dziś: idzie do domu */
        s->who = -1; p->spot = -1; p->clip = -1; p->prop = PR_NONE; p->st = P_WALK;
        Item e = {0, G_STROLL, 0}; set_goal(p, &e); int b = near_bld(BC_HOME, p->seed, p->x, p->z, 5, 60); if (b >= 0) { p->bld = b; p->goal = G_HOME; p->gx = door[b][0]; p->gz = door[b][1]; }
        break;
      }
      if (d2 < 5 && s->kind != S_WINDOW && s->kind != S_TRAFFIC && p->lookT <= 0 && rnd(150) == 0) p->lookT = 2 + rnd(30) / 10.0f;
      break;
    }
    case P_DOWN: {
      int k = human_dropped(&p->an, &p->x, NULL, &p->z, NULL, NULL);
      p->ox = p->x; p->oz = p->z; p->stT += dt;
      if (p->hp <= 0) { if (p->stT > 60 && !ranny_zyje(&p->an) && hidden(p->x, p->z, 40)) ped_free(p); break; }
      if (k != 1 && p->stT > 2.4f) {
        float yaw = p->ang; int c = human_rise(&p->an, p->type, &p->x, &p->z, &yaw);
        p->ang = p->prevAng = yaw; p->ox = p->x; p->oz = p->z;
        if (c < 0) { if (p->act) { p->st = P_ACT; break; } p->st = P_WALK; run_from(p, W.px, W.pz); break; }
        p->clip = c; p->st = P_RISE; p->stT = human_clip_dur(c); p->animT = 0;
      }
      break;
    }
    case P_RISE: p->stT -= dt; if (p->stT <= 0.1f && p->act) { p->st = P_ACT; p->clip = -1; break; } if (p->stT <= 0.1f && p->in && lok_inside(p->x, p->yy, p->z)) { p->st = P_COWER; p->clip = clipn("cower"); p->stT = 12; break; } if (p->stT <= 0.1f) { p->panicT = 8; run_from(p, p->fromX, p->fromZ); } break;
    case P_COWER: p->stT -= dt; if (p->stT <= 0 && p->in && lok_inside(p->x, p->yy, p->z)) { p->stT = 6; break; } if (p->stT <= 0) { p->panicT = 6; run_from(p, p->fromX, p->fromZ); } break;
    case P_HANDS: /* ręce w górze, dopóki gracz trzyma go na muszce */
      turn_to(p, atan2f(-dx, -dz), 5, dt); p->lookT = 0.5f;
      p->stT -= dt; if (p->stT <= 0) { p->panicT = 9; run_from(p, W.px, W.pz); }
      break;
  }
}

/* ---------------------------------------------------------------- rozmowa z przechodniem */
static const char *const FN_M[] = {"Stanley", "Joe", "Frank", "Walter", "Eddie", "Mike", "Tony", "George", "Harry", "Pat", "Sam", "Otto", "Carl", "Leo", "Clarence", "Louis", "Earl", "Nick", "Ben", "Ray", "Vito", "Hans", "Gus", "Willie"};
static const char *const FN_F[] = {"Mary", "Rose", "Helen", "Dorothy", "Ruth", "Betty", "Anna", "Stella", "Grace", "Ethel", "Pearl", "Sophie", "Clara", "Edna", "Irene", "Lena", "Josephine", "Alice", "Bessie", "Mildred", "Carmela", "Greta", "Ella", "Norma"};
static const char *const SN[] = {"Kowalski", "O'Brien", "Schmidt", "Johnson", "Murphy", "Romano", "Larsen", "Nowak", "Goldberg", "Washington", "Novak", "Papadakis", "Miller", "Kelly", "Esposito", "Swanson", "Brown", "Weber", "Doyle", "Jackson", "Ricci", "Harris", "Cohen", "Svoboda", "Sullivan", "Greene", "Moretti", "Olson", "Walker", "Fischer"};
static struct { char who[64]; const char *line; float t; } Say;
static const char *JN[J_N][2] = {{"urzędnik", "maszynistka"}, {"przedsiębiorca", "żona prezesa"}, {"robotnik", "robotnica"}, {"sprzedawca", "ekspedientka"}, {"gospodyni", "gospodyni"}, {"emeryt", "emerytka"}, {"uczeń", "uczennica"}, {"typ spod ciemnej gwiazdy", ""}, {"bezdomny", ""}, {"nocny marek", "bywalczyni lokali"}, {"malarz", "modystka"}};
static const char *pickl(const char *const *l, int n, unsigned h) { return l[h % (unsigned)n]; }
#define PL(a) pickl(a, (int)(sizeof a / sizeof a[0]), h)
static const char *line_for(Ped *p, unsigned h) {
  static const char *const RAIN[] = {"Leje jak z cebra, a ja bez kaloszy.", "Na taki deszcz to tylko pod dach i coś ciepłego.", "Rynsztoki znowu nie wyrabiają."};
  static const char *const SNOW[] = {"Zima w Chicago. Kto tu normalny mieszka?", "Uważaj, ślisko jak na lodowisku.", "Ten wiatr od jeziora przewierca człowieka na wylot."};
  static const char *const NIGHT[] = {"O tej porze porządni ludzie śpią.", "Lepiej nie chodzić samemu po zmroku.", "Szukasz czegoś mocniejszego? Zapytaj w piwnicy, nie na ulicy."};
  static const char *const WORK_[] = {"Nie zatrzymuj mnie, spóźnię się na zmianę.", "Obcięli stawkę do trzydziestu centów. Za godzinę!", "Dobrze, że w ogóle jest robota. Pod fabryką stoi setka chętnych.", "Majster liczy minuty, więc krótko."};
  static const char *const CLERK[] = {"Szef patrzy na zegar, ja patrzę na szefa.", "Bank naprzeciwko padł we wtorek. Ludzie stali do nocy.", "Papier, papier i jeszcze raz papier.", "Obiad mam o pierwszej, i tylko pół godziny."};
  static const char *const BOSS[] = {"Mój czas kosztuje dwa dolary za minutę.", "Proszę się umówić z moją sekretarką.", "Interesy? W tych czasach? Trzeba mieć nerwy."};
  static const char *const WIFE[] = {"Jajka znowu podrożały. Piętnaście centów za tuzin!", "Muszę zdążyć przed zamknięciem sklepu.", "U rzeźnika kolejka na pół ulicy.", "Dzieci zaraz wrócą ze szkoły, nie mam czasu."};
  static const char *const OLD[] = {"Pamiętam, jak tu były same drewniane domy.", "Kolana mi mówią, że zmieni się pogoda.", "Za moich czasów młodzi kłaniali się pierwsi.", "Siadam na ławce i patrzę, jak miasto się spieszy."};
  static const char *const KID[] = {"Proszę pana, a to prawdziwy pistolet?", "Jak dorosnę, będę grał dla Cubs!", "Mama mówi, żebym nie gadał z obcymi.", "Widziałem dziś zeppelin! No, może to była chmura."};
  static const char *const THUG[] = {"Czego?", "Nie znam cię, więc idź dalej.", "Ładny płaszcz. Szkoda by było go zabrudzić.", "Masz sprawę, gadaj z tym, kto mnie przysłał."};
  static const char *const BUM[] = {"Masz parę centów na kawę?", "Miałem warsztat, dom i auto. Potem przyszedł dwudziesty dziewiąty.", "W kuchni na State Street dają zupę do dwunastej.", "Śpię pod wiaduktem. Pociąg budzi co kwadrans."};
  static const char *const NITE[] = {"Szukam dobrego jazzu i jeszcze lepszego towarzystwa.", "Hasło na dzisiaj? Nie powiem, skoro musisz pytać.", "Noc jest młoda, a ja jeszcze młodszy duchem."};
  static const char *const NITF[] = {"Szukam dobrego jazzu i jeszcze lepszego towarzystwa.", "Hasło na dzisiaj? Nie powiem, skoro musisz pytać.", "Te buty nie były szyte na bruk."};
  static const char *const PAPER[] = {"Gazeta! Świeża gazeta! Strzelanina na South Side!", "Daily Tribune, trzy centy! Policja szuka świadków!", "Wydanie specjalne! Kolejny bank zamyka drzwi!"};
  static const char *const BUSK_[] = {"Zagrać coś z dawnych stron?", "Grałem w operze. Teraz gram pod koleją."};
  static const char *const SHINE_[] = {"Buty jak lustro za pięć centów, szefie!", "Siadaj pan, za minutę będzie się pan w nich przeglądał."};
  static const char *const DICE_[] = {"Stawiasz czy tylko patrzysz?", "Siódemka! Mówiłem, że siódemka!"};
  static const char *const COP[] = {"Przechodzić, nie zatrzymywać się.", "Proszę nie rozpraszać. Kieruję ruchem.", "Widziałem dziś trzy stłuczki, nie chcę czwartej."};
  static const char *const BEAT[] = {"Spokojna noc. Oby taka została.", "Znam tu każdego. Pana jeszcze nie.", "Dłonie z kieszeni, proszę pana. Lubię je widzieć.", "Gwizdek mam głośny, a nogi szybkie. Tak tylko mówię."};
  static const char *const LOADM[] = {"Osiemnaście skrzyń, plecy jak z drewna. I tak do wieczora.", "Trzydzieści pięć centów za godzinę. Dobrze, że w ogóle.", "Nie stój pan pod burtą, bo spadnie na nogę.", "Podobno w skrzyniach mięso. Lekkie to mięso i brzęczy."};
  static const char *const LOADB[] = {"Wszystko ma się zgadzać co do sztuki. Szef liczy.", "Kierowca czeka, a oni noszą jak na pogrzebie.", "Jak trafi się panu ładunek bez papierów, mogę rzucić okiem.", "Ciężarówka ma wyjechać przed gwizdkiem."};
  static const char *const FAME[] = {"Pan Vitale... Nic nie widziałem, nic nie mówiłem.", "Moje uszanowanie, panie Vitale.", "Niech rodzina panu zdrowa będzie, panie Vitale."};
  if (p->spot >= 0) switch (spots[p->spot].kind) { case S_NEWSBOY: return PL(PAPER); case S_BUSK: return PL(BUSK_); case S_SHINE: if (spots[p->spot].slot) return PL(SHINE_); break; case S_DICE: return PL(DICE_); case S_TRAFFIC: return PL(COP); case S_BEAT: return PL(BEAT); case S_WORK: if (spots[p->spot].slot == 2) return PL(LOADB); return PL(LOADM); default: break; }
  if (tycoon_active() && tycoon_day() > 12 && h % 3 == 0 && p->kind != VK_THUG) return pickl(FAME, 3, h >> 3);
  if (h % 4 == 0 && g_wx.now.rain > 0.3f) return pickl(RAIN, 3, h >> 3);
  if (h % 4 == 0 && g_wx.snow > 0.3f) return pickl(SNOW, 3, h >> 3);
  int hr = clock_hour();
  if (h % 3 == 1 && (hr >= 22 || hr < 5) && p->job != J_NIGHT && p->job != J_BUM && p->job != J_THUG) return pickl(NIGHT, 3, h >> 3);
  h >>= 3;
  switch (p->job) {
    case J_WORKER: return PL(WORK_); case J_CLERK: case J_SHOP: return PL(CLERK); case J_BOSS: return PL(BOSS); case J_HOUSEWIFE: return PL(WIFE); case J_PENSIONER: return PL(OLD);
    case J_KID: return PL(KID); case J_THUG: return PL(THUG); case J_BUM: return PL(BUM); case J_NIGHT: return p->sex ? PL(NITF) : PL(NITE); default: return PL(OLD);
  }
}
static Ped *ped_front(float r) {
  Ped *b = NULL; float bd = r;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    if (!p->alive || p->act || p->st == P_DOWN || p->st == P_RISE || p->st == P_DOOR || p->st == P_COWER || p->panicT > 0) continue;
    float dx = p->x - W.px, dz = p->z - W.pz, d = sqrtf(dx * dx + dz * dz);
    if (d < bd && (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / (d + 1e-4f) > 0.86f) { b = p; bd = d; }
  }
  return b;
}
static void ped_name(const Ped *p, char *o, int n) {
  unsigned h = hsh(p->seed, 40);
  int cop = p->spot >= 0 && (spots[p->spot].kind == S_TRAFFIC || spots[p->spot].kind == S_BEAT);
  { const char *z = cop ? "policjant" : p->rola ? p->rola : JN[p->job][p->sex]; snprintf(o, (size_t)n, "%s %s%s%s", (p->sex ? FN_F : FN_M)[h % 24], SN[(h >> 8) % 30], z[0] ? ", " : "", z); }
}
int people_talk_near(void) { return active && Say.t <= 0 && ped_front(1.25f) != NULL; }
int people_talk(void) {
  Ped *p = active ? ped_front(1.25f) : NULL;
  if (!p) return 0;
  ped_name(p, Say.who, sizeof Say.who);
  static char deal[128];
  Say.line = p->spot >= 0 && spots[p->spot].kind == S_WORK && work_deal((int)spots[p->spot].h, deal, sizeof deal) ? deal : line_for(p, hsh(p->seed, (unsigned)(H.clock / 7)));
  Say.t = 4.2f; p->lookT = 5;
  if (p->res >= 0) res[p->res].met = 1;
  int k = p->spot >= 0 ? spots[p->spot].kind : -1;
  if (p->rail) return 1;
  if (k < 0 || k == S_TALK || k == S_WAIT || k == S_LEAN) { p->stT = 4.4f; p->st = P_TALK; p->clip = -1; }
  return 1;
}
int people_subtitle(const char **who, const char **line, float *alpha) {
  if (Say.t <= 0 || scena_on()) return 0;
  *who = Say.who; *line = Say.line; *alpha = CLAMP(fminf(Say.t * 3, (4.2f - Say.t) * 6), 0, 1);
  return 1;
}

/* ---------------------------------------------------------------- mieszkańcy we wnętrzach (domy.c) */
static void osoba_of(int i, Osoba *o) { const Res *r = &res[i]; *o = (Osoba){r->seed, 0, r->kind, r->job, r->sex, (short)i}; }
int people_home(int bld, Osoba *o, int max) { int n = 0; for (int i = 0; res && i < nres && n < max; i++) if (!res[i].dead && res[i].home == bld) osoba_of(i, &o[n++]); return n; }
int people_work(int bld, Osoba *o, int max) { int n = 0; for (int i = 0; res && i < nres && n < max; i++) if (!res[i].dead && res[i].work == bld && res[i].home != bld) osoba_of(i, &o[n++]); return n; }
void people_make(unsigned seed, int job, int sex, Osoba *o) {
  Res r; memset(&r, 0, sizeof r); unsigned h = hsh(seed, 0x51);
  r.seed = h | 1; r.job = (uint8_t)(job >= 0 ? job : JOBS[hsh(h, 1) % 100]); r.sex = (uint8_t)(sex >= 0 ? sex : (int)(hsh(h, 2) & 1));
  res_look(&r, h, r.job == J_BOSS);
  if (sex >= 0 && r.sex != sex) r.sex = (uint8_t)sex, r.kind = sex ? VK_LADY : VK_GENT;
  *o = (Osoba){r.seed, 0, r.kind, r.job, r.sex, -1};
}
int people_at(const Osoba *o) {
  Res r; Item c, f; float x, z, fr;
  if (o->res >= 0 && res && o->res < nres) { int in_ = locate(&res[o->res], H.day, (float)H.clock, &x, &z, &c, &f, &fr); return in_ ? AT_OUT : c.what == G_HOME ? AT_HOME : c.what == G_WORK ? AT_WORK : AT_OUT; }
  memset(&r, 0, sizeof r); r.seed = o->seed; r.job = o->job; r.sex = o->sex;
  Item a[8]; int n = agenda(&r, H.day, a), k = n - 1;
  for (int i = 0; i < n; i++) if (a[i].t <= H.clock) k = i;
  return a[k].what == G_HOME ? AT_HOME : a[k].what == G_WORK ? AT_WORK : AT_OUT;
}
int people_asleep(const Osoba *o) { /* kto śpi o tej porze */
  int j = (int)(hsh(o->seed, 88) % 70), from = 1340 + j, to = 350 + j, t = H.clock;
  if (o->job == J_KID) from = 1240 + j / 2, to = 410;
  else if (o->job == J_PENSIONER) from = 1280 + j, to = 320 + j;
  else if (o->job == J_NIGHT || o->job == J_THUG) from = 200 + j, to = 690 + j;
  else if (o->job == J_WORKER && hsh(o->seed, 78) % 5 == 4) from = 420 + j, to = 850 + j; /* po nocnej zmianie */
  if (from >= 1440) from -= 1440;
  return from < to ? t >= from && t < to : t >= from || t < to;
}
void people_names(const Osoba *o, const char **first, const char **last) {
  unsigned h = hsh(o->seed, 40), s = o->sur ? hsh(o->sur, 40) : h;
  if (first) *first = (o->sex ? FN_F : FN_M)[h % 24];
  if (last) *last = SN[(s >> 8) % 30];
}
const char *people_job(const Osoba *o) { return JN[o->job][o->sex]; }
const char *people_line(const Osoba *o, unsigned h) {
  Ped p; memset(&p, 0, sizeof p); p.spot = -1; p.res = o->res; p.seed = o->seed; p.job = o->job; p.sex = o->sex; p.kind = o->kind;
  return line_for(&p, hsh(o->seed, h));
}
void people_say(const char *who, const char *line) { snprintf(Say.who, sizeof Say.who, "%s", who); Say.line = line; Say.t = 4.2f; }

/* ---------------------------------------------------------------- reszta gry pyta o przechodniów */
int people_on_track(float x, float z, float r) { /* przechodzień przed tramwajem (bez pasażerów, których prowadzi sam tramwaj) */
  if (!active) return 0; for (int i = 0; i < MAXP; i++) { const Ped *p = &peds[i]; if (!p->alive || p->st == P_WAIT || p->rail || p->in) continue; float dx = p->x - x, dz = p->z - z; if (dx * dx + dz * dz < r * r && (p->st == P_DOWN || p->cross || wk_kind(p->x, p->z) >= WK_ZEBRA)) return 1; } return 0;
}
int streetlife_ped_near(float x, float z, float r) {
  if (!active) return 0;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    if (!p->alive || p->st == P_WAIT) continue;
    float dx = p->x - x, dz = p->z - z;
    if (dx * dx + dz * dz < r * r && (p->st == P_DOWN || p->cross || wk_kind(p->x, p->z) >= WK_ZEBRA)) return 1;
  }
  return 0;
}
/* auto potrąca przechodniów w swoim obrysie: ciało przejmuje fizyka; po lekkim uderzeniu wstają i uciekają */
int streetlife_car_hit(float x, float z, float ang, float hl, float hw, float speed) {
  int n = 0;
  if (!active) return 0;
  float fx = cosf(ang), fz = -sinf(ang), as = fabsf(speed);
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    if (!p->alive || p->st == P_DOWN) continue;
    float dx = p->x - x, dz = p->z - z, lx = dx * fx + dz * fz, lz = -dx * fz + dz * fx;
    if (fabsf(lx) > hl + 0.20f || fabsf(lz) > hw + 0.20f) continue;
    float side = lz >= 0 ? 1 : -1, gy = world_ground(p->x, p->z);
    V3 v = v3(fx * speed * 0.95f - fz * side * as * 0.22f, 0.5f + as * 0.20f, fz * speed * 0.95f + fx * side * as * 0.22f);
    p->fromX = x; p->fromZ = z;
    knock(p, v3(p->x, gy + 0.34f, p->z), v, as > 7 ? 80 : (int)(as * 7));
    float pd = sqrtf((p->x - W.px) * (p->x - W.px) + (p->z - W.pz) * (p->z - W.pz));
    sfx_play_at(SFX_HURT, pd); sfx_play_at(SFX_PUNCH, pd + 1);
    n++;
  }
  if (n) streetlife_scare(x, z, 9);
  return n;
}
/* wyrzucony z auta: pojawia się obok i ucieka */
void streetlife_flee(float x, float z, float ang) {
  if (!active) return;
  int full = 1, k = 0; float bd = 0;
  for (int i = 0; i < MAXP; i++) { if (!peds[i].alive) { full = 0; break; } float d = (peds[i].x - W.px) * (peds[i].x - W.px) + (peds[i].z - W.pz) * (peds[i].z - W.pz); if (d > bd) { bd = d; k = i; } }
  if (full) ped_free(&peds[k]);
  static const uint8_t K[4] = {VK_GENT, VK_CLERK, VK_WORKER, VK_LADY};
  int kind = K[rnd(4)];
  Ped *p = ped_new(kind, J_CLERK, kind == VK_LADY, (unsigned)rnd(30000) * 7919u + 3u);
  if (!p) return;
  p->x = p->ox = x; p->z = p->oz = z; p->ang = p->prevAng = ang; p->panicT = 10;
  run_from(p, W.px, W.pz);
}
/* kierowca wysiadł pod lufą (stoi z rękami w górze, ucieka po chwili) albo został wyrzucony na bruk */
void *streetlife_surrender(float x, float z, float ang, int type, int thrown) {
  if (!active) return NULL;
  int k = -1; float bd = 0;
  for (int i = 0; i < MAXP; i++) { if (!peds[i].alive) { k = -1; break; } float d = (peds[i].x - W.px) * (peds[i].x - W.px) + (peds[i].z - W.pz) * (peds[i].z - W.pz); if (d > bd) { bd = d; k = i; } }
  if (k >= 0) ped_free(&peds[k]);
  Ped *p = ped_new(VK_GENT, J_CLERK, 0, (unsigned)rnd(30000) * 7919u + 3u);
  if (!p) return NULL;
  human_variant_free(p->type); p->type = type; human_style(type, p->seed, &p->style); p->speed = human_walk_speed(type, &p->style, 0);
  p->x = p->ox = x; p->z = p->oz = z; p->ang = p->prevAng = ang; p->prop = PR_NONE; p->umbr = 0;
  if (thrown) { p->fromX = W.px; p->fromZ = W.pz; p->panicT = 12; p->st = P_DOWN; p->stT = 0; p->hp -= 4; sfx_play_at(SFX_HURT, 1); }
  else { p->st = P_HANDS; p->clip = clipn("hands_up"); p->stT = 4.5f; }
  return &p->an;
}
void streetlife_blast(float x, float z, float r) {
  if (!active) return;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; float dx = p->x - x, dz = p->z - z, d = sqrtf(dx * dx + dz * dz) + 0.01f;
    if (!p->alive || d > r) continue;
    float f = 1 - d / r; p->fromX = x; p->fromZ = z;
    knock(p, v3(p->x, world_ground(p->x, p->z) + 0.35f, p->z), v3(dx / d * (1.5f + 4 * f), 1.2f + 2.4f * f, dz / d * (1.5f + 4 * f)), (int)(90 * f));
  }
  streetlife_scare(x, z, 22);
}
void streetlife_scare(float x, float z, float r) {
  if (!active) return;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    float dx = p->x - x, dz = p->z - z, d2 = dx * dx + dz * dz;
    if (!p->alive || p->st == P_DOWN || p->st == P_RISE || p->st == P_COWER || p->rail || d2 > r * r) continue;
    if (p->act) { if (p->st == P_WALK && p->panicT > 0) continue; /* i tak już ucieka */ p->act = 0; p->st = P_WALK; }
    p->fromX = x; p->fromZ = z;
    if (p->panicT <= 0 && p->seed % 7 == 0 && p->kind != VK_THUG) { /* kuli się ze strachu */
      spot_quit(p);
      if (!p->act) p->prop = PR_NONE; p->st = P_COWER; p->clip = clipn("cower"); p->stT = 4 + rnd(30) / 10.0f;
      continue;
    }
    if (p->panicT <= 0) run_from(p, x, z);
    p->panicT = 8 + rnd(40) / 10.0f;
  }
}
static Ped *cop_ped(float x, float z, float r) {
  Ped *b = NULL; float bd = r * r; if (!active) return NULL;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; if (!p->alive || p->spot < 0 || (spots[p->spot].kind != S_TRAFFIC && spots[p->spot].kind != S_BEAT) || p->st == P_DOWN || p->st == P_RISE) continue;
    float dx = p->x - x, dz = p->z - z, d = dx * dx + dz * dz; if (d < bd && world_los(p->x, p->z, x, z)) { bd = d; b = p; }
  }
  return b;
}
int people_cop_sees(float x, float z, float r) { return cop_ped(x, z, r) != NULL; }
int people_cop_take(float x, float z, float r) {
  Ped *p = cop_ped(x, z, r); if (!p) return 0;
  float px = p->x, pz = p->z; int ty = p->type; if (patrol_spawn_type(ty, px, pz) < 0) return 0;
  spot_quit(p); ped_free(p); sfx_play_at(SFX_WHISTLE, sqrtf((px - W.px) * (px - W.px) + (pz - W.pz) * (pz - W.pz)) * 0.6f); return 1;
}
int streetlife_witness(float x, float z, float r) { /* ktoś na ulicy widział zajście */
  if (!active) return 0;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    float dx = p->x - x, dz = p->z - z;
    if (p->alive && p->st != P_DOWN && dx * dx + dz * dz < r * r && world_los(p->x, p->z, x, z)) return 1;
  }
  return 0;
}
static Ped *on_line(float ox, float oz, float dx, float dz, float maxT, float w, float *t0) {
  Ped *best = NULL;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i];
    if (!p->alive || p->st == P_DOWN) continue;
    float fx = p->x - ox, fz = p->z - oz, t = fx * dx + fz * dz, l = fabsf(-fx * dz + fz * dx);
    if (t < 0.2f || t > maxT || l > w) continue;
    maxT = t; best = p;
  }
  *t0 = maxT;
  return best;
}
int streetlife_shot(float ox, float oz, float dx, float dz, float maxT, float *hitT) { /* cios pięścią: 1 = zwykły człowiek, 2 = ktoś, kogo gracz goni słusznie */
  if (!active) return 0;
  float t; Ped *p = on_line(ox, oz, dx, dz, maxT, 0.22f, &t);
  if (!p) return 0;
  p->fromX = ox; p->fromZ = oz;
  knock(p, v3(p->x - dx * 0.08f, world_ground(p->x, p->z) + 0.60f, p->z - dz * 0.08f), v3(dx * 2.2f, 0.3f, dz * 2.2f), 24);
  sfx_play_at(SFX_HURT, t);
  *hitT = t;
  return scenki_winny((int)(p - peds)) ? 2 : 1;
}
/* najbliższy przechodzień na odcinku a..c: numer albo -1 */
int streetlife_ray(V3 a, V3 c, int skip, float *t, V3 *n, int *part) {
  int best = -1; if (!active) return -1;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; if (!p->alive || (p->st == P_DOWN && !ranny_zyje(&p->an)) || i == skip) continue;
    float g = world_ground(p->x, p->z), y = p->yy > g + 0.05f ? p->yy : g; int q = pocisk_human(&p->an, p->type, p->x, y, p->z, p->ang, 0.010f, a, c, t, n); if (q) { best = i; *part = q - 1; }
  }
  return best;
}
void streetlife_dead(const HumanAnim *an) { for (int i = 0; i < MAXP; i++) if (peds[i].alive && &peds[i].an == an) { peds[i].hp = 0; if (peds[i].st != P_DOWN) knock(&peds[i], v3(peds[i].x, W.gy + 0.6f, peds[i].z), v3(0.3f, 0, 0), 1); } }
void streetlife_bullet(int k, V3 at, V3 dir, float dmg, int byPlayer, int part) {
  if (k < 0 || k >= MAXP || !peds[k].alive) return;
  Ped *p = &peds[k]; p->fromX = at.x - dir.x * 5; p->fromZ = at.z - dir.z * 5; combat_blood(at, dir); sfx_play_at(SFX_HURT, sqrtf((p->x - W.px) * (p->x - W.px) + (p->z - W.pz) * (p->z - W.pz)));
  if (p->st == P_DOWN) { ranny_bullet(&p->an, at, dir, part); if (byPlayer) law_crime(CR_HIT, W.px, W.pz); return; }
  knockPart = part; knock(p, at, v3(dir.x * 2.0f, 0.3f, dir.z * 2.0f), (int)(dmg * 2.7f)); knockPart = HC_BODY; if (byPlayer) law_crime(CR_HIT, W.px, W.pz);
}
/* gracz mierzy: człowiek na muszce podnosi ręce */
void people_aimed(void) {
  if (!active || combat_aim() < 0.6f) return;
  float t; Ped *p = on_line(W.px, W.pz, sinf(W.yaw), cosf(W.yaw), 5.5f, 0.26f, &t);
  if (p && p->act) { p->act = 3; return; }
  if (!p || p->rail || p->st == P_RISE || p->st == P_COWER || p->st == P_DOOR || p->panicT > 0) return;
  if (p->st != P_HANDS) { spot_quit(p); if (!p->act) p->prop = PR_NONE; p->st = P_HANDS; p->clip = clipn("hands_up"); if (p->gest) { human_gesture(&p->an, -1, 0); p->gest = 0; } }
  p->stT = 1.4f;
}
/* ludzie kolei (kolej.c): te same postacie co na ulicy, tylko położenie i wysokość podaje peron, schody albo wagon */
int people_rail_new(unsigned seed) {
  static const uint8_t K[16] = {VK_GENT, VK_GENT, VK_CLERK, VK_CLERK, VK_CLERK, VK_WORKER, VK_WORKER, VK_WORKER, VK_WORKER, VK_LADY, VK_LADY, VK_LADY, VK_LADY, VK_MATRON, VK_LADYRICH, VK_BOY}; if (!active) return -1;
  int k = K[seed >> 7 & 15]; Ped *p = ped_new(k, 0, k == VK_LADY || k == VK_MATRON || k == VK_LADYRICH, seed); if (!p) return -1; p->st = P_RAIL; p->rail = p->high = 1; if (Mi) p->jest = 0; return (int)(p - peds);
}
float people_rail_speed(int i) { return peds[i].speed; }
int people_rail_ok(int i) { return peds[i].alive && peds[i].rail; }
void people_rail_set(int i, V3 at, float yaw, int pose, int jump) { /* pose: 0 stoi, 1 idzie, 2 siedzi */
  Ped *p = &peds[i]; p->ox = p->x; p->oz = p->z; p->oyy = p->yy; p->x = at.x; p->z = at.z; p->yy = at.y; p->ang = yaw; p->rail = (uint8_t)(pose == 1 ? 2 : pose == 2 ? 3 : 1); if (pose == 2) p->yy += 0.24f - 0.25f; if (jump) { p->ox = p->x; p->oz = p->z; p->oyy = p->yy; p->prevAng = yaw; }
}
int people_rail_at(int i, V3 *at, float *yaw) { const Ped *p = &peds[i]; if (!p->alive || !p->rail) return 0; *at = v3(p->x, p->yy, p->z); *yaw = p->ang; return 1; }
void people_rail_free(int i, int toStreet) { /* zszedł na chodnik: dalej jest zwykłym przechodniem */
  Ped *p = &peds[i]; if (!toStreet) { ped_odejdz(p); return; } p->rail = p->high = 0; p->st = P_WALK; p->goal = G_STROLL; p->plan = 1; Item it; memset(&it, 0, sizeof it); it.what = G_STROLL; set_goal(p, &it);
}
/* ludzie we wnętrzach (lokale_ludzie.c): jak w kolei, tylko z zajęciem, które podaje mebel */
int people_in_new(const Osoba *o, int hat, const char *typ) {
  if (!active) return -1; int nn = 0; for (int i = 0; i < MAXP; i++) nn += peds[i].alive; if (nn > MAXP - 12) return -1;
  inNew = hat ? 2 : 1; inType = typ ? human_find(typ) : 0; Ped *p = ped_new(o->kind, o->job, o->sex, o->seed); inNew = inType = 0; if (!p) return -1;
  p->st = P_RAIL; p->rail = p->high = 1; p->res = o->res; p->prop = PR_NONE; p->in = 1; return (int)(p - peds);
}
void people_in_act(int i, int clip, int prop, int how) { /* how: 0 stoi (klip całego ciała), 1 leży, 2 siedzi (klip rąk) */
  Ped *p = &peds[i]; p->clip = how == 2 ? -1 : clip; p->prop = prop; p->lie = how == 1; int g = how == 2 ? clip : -1; if (g >= 0 || p->gest) { human_gesture(&p->an, g, 1); p->gest = g >= 0; }
}
int people_in_front(float r) { Ped *p = ped_front(r); return p && p->rail ? (int)(p - peds) : -1; }
void people_in_hid(int i, int hid) { peds[i].hid = (u8)(hid != 0); }
void people_in_role(int i, const char *r) { peds[i].rola = r; }
int people_in_sex(int i) { return peds[i].sex; }
void people_in_name(int i, char *b, int n) { ped_name(&peds[i], b, n); }
void people_in_say(int i, const char *line) { Ped *p = &peds[i]; ped_name(p, Say.who, sizeof Say.who); Say.line = line; Say.t = 4.2f; p->lookT = 5; }
void people_in_look(int i, float t) { peds[i].lookT = t; }
void people_in_flee(int i) { /* wybiegł na ulicę: dalej ucieka jak zwykły przechodzień */
  Ped *p = &peds[i]; people_rail_free(i, 1); p->fromX = W.px; p->fromZ = W.pz; p->panicT = 9;
}
/* aktorzy scenek ulicznych (scenki.c): zwykli przechodnie, którymi na chwilę kieruje sztuka */
int people_act_find(unsigned kinds, float x, float z, float r0, float r1, int seen) { /* kinds: bity VK_*, bit 31 = dzielnicowy; seen: gracz ma go widzieć */
  int best = -1; float bs = 1e9f; if (!active) return -1;
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; if (!p->alive || p->far || p->rail || p->act || p->panicT > 0 || p->hp <= 0 || p->rola) continue;
    int cop = p->spot >= 0 && spots[p->spot].kind == S_BEAT;
    if (cop ? !(kinds >> 31) : p->spot >= 0 || !(kinds >> p->kind & 1) || (p->st != P_WALK && p->st != P_STAND)) continue;
    if (kinds >> 30 & 1 && !human_hat_color(p->type, NULL)) continue; /* bit 30: musi mieć kapelusz */
    float d = hypotf(p->x - x, p->z - z), dx = p->x - W.px, dz = p->z - W.pz, l = hypotf(dx, dz) + 0.01f; if (d < r0 || d > r1 || wk_kind(p->x, p->z) != WK_WALK || p->cross) continue;
    float ahead = (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / l; if (seen && (ahead < 0.55f || !world_los(W.px, W.pz, p->x, p->z))) continue;
    float s = fabsf(d - (r0 + r1) * 0.4f) + (seen ? (1 - ahead) * 14 : 0) + (p->umbr && g_rainK > 0.12f ? 6 : 0); if (s < bs) { bs = s; best = i; }
  }
  return best;
}
int people_unseen(float x, float z) { /* tu może się ktoś pojawić albo zniknąć tak, żeby gracz tego nie widział */ float d = hypotf(x - W.px, z - W.pz); return d > 7 && !(g_render && scena_seen(x, z)) && (d > 46 || (x - W.px) * sinf(W.yaw) + (z - W.pz) * cosf(W.yaw) < 0.2f * d || !world_los(W.px, W.pz, x, z)); }
int people_act_new(int kind, float x, float z, float r0, float r1, int cls_) { /* nowy aktor: wychodzi z drzwi (cls_ >= 0: klasa budynku) albo zza rogu, nigdy nie pojawia się na oczach gracza */
  static const uint8_t KJ[VK_N] = {J_CLERK, J_CLERK, J_BOSS, J_WORKER, J_THUG, J_BUM, J_HOUSEWIFE, J_NIGHT, J_HOUSEWIFE, J_KID, J_KID}; if (!active) return -1;
  int b = -1; float bd = 1e9f, px = 0, pz = 0;
  if (cls_ >= 0) for (int q = 0; q < (Mi ? nnear0 : S.maps[W.map].city->nb); q++) { int k = Mi ? okol[q] : q; if (bld_class(k) != cls_ || door[k][0] < 0) continue; float d = hypotf(door[k][0] - x, door[k][1] - z), e = hypotf(door[k][0] - W.px, door[k][1] - W.pz); if (d < r0 || d > r1 || e < 2.5f) continue; if (d < bd) { bd = d; b = k; } }
  if (cls_ >= 0 && b < 0) return -1;
  for (int t = 0; t < 70 && b < 0; t++) { float a = rnd(6283) / 1000.0f, r = r0 + (r1 - r0) * rnd(1000) / 1000.0f; px = x + sinf(a) * r; pz = z + cosf(a) * r; if (wk_place(px, pz, 5, &px, &pz) && people_unseen(px, pz)) { b = -2; break; } }
  if (b == -1) return -1;
  Ped *p = ped_new(kind, KJ[kind], kind == VK_LADY || kind == VK_LADYRICH || kind == VK_MATRON || kind == VK_GIRL, (unsigned)rnd(30000) * 7919u + 5u); if (!p) return -1;
  p->act = 1; p->umbr = 0; p->prop = PR_NONE;
  if (b >= 0) { const float *q = door[b]; p->st = P_DOOR; p->doorOut = 1; p->ang = p->prevAng = atan2f(q[2], q[3]); p->x = p->ox = q[0] - q[2] * 0.42f; p->z = p->oz = q[1] - q[3] * 0.42f; p->fromX = q[2]; p->fromZ = q[3]; p->src = b; float d = hypotf(p->x - W.px, p->z - W.pz); if (d < 16) sfx_play_at(SFX_DOOR, d + 2); }
  else { p->st = P_ACT; p->x = p->ox = px; p->z = p->oz = pz; p->ang = p->prevAng = atan2f(x - px, z - pz); }
  return (int)(p - peds);
}
void people_act_take(int i) { peds[i].act = 1; peds[i].ax = 1e6f; } /* idzie dalej swoją drogą, dopóki sztuka czegoś od niego nie chce */
int people_act_state(int i) { /* 0 nie ma go, 1 gotowy, 2 zajęty (drzwi, wstaje), 3 leży, 4 ranny albo martwy, 5 ucieka, 6 spłoszony (sztuka go traci), 7 gracz trzyma go na muszce */
  Ped *p = &peds[i]; if (!p->alive) return 0; if (p->st == P_DOWN) return p->hp <= 0 ? 4 : 3; if (!p->act) return 6; if (p->act == 3) { p->act = 1; return 7; }
  return p->st == P_DOOR || p->st == P_RISE || p->st == P_COWER ? 2 : p->st == P_WALK && p->panicT > 0 ? 5 : 1;
}
void people_act_drop(int i) { Ped *p = &peds[i]; if (!p->alive || !p->act) return; p->act = 0; p->lookAt = 0; p->lookT = 0; if (p->st == P_ACT) { p->st = P_WALK; p->clip = -1; Item e = {0, G_STROLL, 0}; set_goal(p, &e); } }
int people_act_at(int i, float *x, float *z, float *ang) { const Ped *p = &peds[i]; if (i < 0 || !p->alive) return 0; *x = p->x; *z = p->z; if (p->st == P_DOWN) { float hx = p->x, hz = p->z, hy = 0; if (human_dropped((HumanAnim *)&p->an, &hx, &hy, &hz, NULL, NULL) && hypotf(hx - p->x, hz - p->z) < 6) { *x = hx; *z = hz; } } if (ang) *ang = p->ang; return 1; }
float people_act_go(int i, float x, float z, float stop, int run, float v, float dt) { /* krok do celu; zwraca, ile zostało. Blisko idzie wprost, dalej chodnikami */
  Ped *p = &peds[i]; float dx = x - p->x, dz = z - p->z, d = hypotf(dx, dz); if (p->st != P_ACT) return d; if (d <= stop) return 0;
  float sp = v > 0 ? v : run ? p->runV > 0 ? p->runV : human_walk_speed(p->type, &p->style, 1) : p->speed; if (!run && d < 0.5f) sp *= 0.7f;
  p->actMv = run ? 2 : 1; p->clip = -1;
  int wprost = d < 14; for (float q = 0.3f; wprost && q < d; q += 0.3f) if (wk_wall(p->x + dx / d * q, p->z + dz / d * q)) wprost = 0;
  if (wprost) { p->np = p->ip = 0; p->ax = 1e6f; ped_go(p, dx, dz, sp, dt); return d; }
  if (hypotf(p->ax - x, p->az - z) > 2.5f || p->ip >= p->np) { p->gx = x; p->gz = z; p->bld = -1; if (!make_path(p)) { if (p->planT > 0) p->planT = 0; p->actMv = 0; return d; } p->ax = x; p->az = z; }
  const KxwkPt *t = &p->path[p->ip]; float vx = t->x - p->x, vz = t->z - p->z; if (vx * vx + vz * vz < 0.36f * 0.36f) { p->ip++; return d; }
  p->stuckT += dt; if (p->lastD > hypotf(vx, vz) + 0.05f) { p->lastD = hypotf(vx, vz); p->stuckT = 0; } else if (p->stuckT > 2.5f) { p->stuckT = 0; p->ghost = 1; p->lastD = 1e9f; p->ax = 1e6f; }
  ped_go(p, vx, vz, sp, dt); return d;
}
void people_act_face(int i, float x, float z, float dt) { Ped *p = &peds[i]; if (p->st == P_ACT) turn_to(p, atan2f(x - p->x, z - p->z), 7, dt); }
void people_act_look(int i, float x, float z, float t) { Ped *p = &peds[i]; p->lookAt = 1; p->lookX = x; p->lookZ = z; p->lookT = t; }
void people_act_clip(int i, int clip, int once) { Ped *p = &peds[i]; p->clip = clip; p->clipT = 0; p->once = (uint8_t)once; }
void people_act_gest(int i, int clip) { human_gesture(&peds[i].an, clip, 1); }
void people_act_talk(int i, float t, const char *txt) { Ped *p = &peds[i]; float k = 0; p->sayT = p->sayT0 = t; p->say = txt; p->sayMood = (int8_t)kxf_mood_of_text(txt, &k); p->sayK = k; }
int *people_act_prop(int i) { return &peds[i].prop; }
int people_act_kind(int i) { return peds[i].kind; }
int people_act_cop(int i) { const Ped *p = &peds[i]; return p->spot >= 0 && spots[p->spot].kind == S_BEAT; }
void people_act_fall(int i, float dx, float dz, float up) { Ped *p = &peds[i]; if (!p->alive || p->st == P_DOWN) return; p->fromX = p->x - dx; p->fromZ = p->z - dz; knock(p, v3(p->x, world_ground(p->x, p->z) + 0.62f, p->z), v3(dx, up, dz), 0); }
void people_act_flee(int i, float x, float z, float v) { Ped *p = &peds[i]; if (!p->alive || p->st == P_DOWN || p->st == P_RISE) return; int pr = p->prop; p->runV = v; run_from(p, x, z); p->prop = pr; p->panicT = 60; }
void people_act_stop(int i) { /* od teraz robi tylko to, co każe sztuka */
  Ped *p = &peds[i]; if (!p->act || p->st == P_ACT || p->st == P_DOWN || p->st == P_RISE || p->st == P_DOOR) return;
  if (p->spot >= 0) { spots[p->spot].who = -1; p->spot = -1; } if (p->gest) { human_gesture(&p->an, -1, 0); p->gest = 0; }
  p->panicT = 0; p->st = P_ACT; p->np = p->ip = 0; p->clip = -1; p->once = 0; p->ax = 1e6f; p->umbr = 0;
}
int people_act_type(int i) { return peds[i].type; }
void people_act_dress(int i, const char *typ) { Ped *p = &peds[i]; int t = human_find(typ); if (t < 0) return; human_variant_free(p->type); p->type = t; human_style(t, p->seed, &p->style); }
void people_act_walk(int i, const char *clip) { int c = human_clip(clip); if (c >= 0) peds[i].style.walk = (short)c; }
void people_act_bare(int i, int bare) { /* zdmuchnięty kapelusz: ta sama twarz i ubranie, goła głowa */
  Ped *p = &peds[i]; int t = human_variant(p->kind, p->seed, cold() | (bare ? 4 : 0)); human_variant_free(p->type); p->type = t;
}
void people_stare(float x, float z, float r, float t, int skip) { /* gapie: przystają i patrzą, a kto przechodzi tuż obok, ogląda się w marszu */
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; float d = hypotf(p->x - x, p->z - z); if (!p->alive || p->act || p->far || p->rail || p->st == P_DOWN || p->st == P_DOOR || p->panicT > 0 || d > r || (skip >= 0 && i == skip)) continue;
    p->lookAt = 1; p->lookX = x; p->lookZ = z; p->lookT = t; if (p->st == P_WALK && !p->cross && p->seed % 5 < 3 && wk_kind(p->x, p->z) == WK_WALK) { p->st = P_STAND; p->stT = t * (0.6f + rnd(50) / 100.0f); p->clip = p->prop || rnd(2) ? -1 : clipn(rnd(2) ? "arms_cross" : "idle_hip"); p->ang = p->ang; }
  }
}
int people_jostle(int who, float r, float *hx, float *hz) { /* biegnący potrąca przechodnia: ten się zatacza i ogląda; zwraca numer potrąconego albo -1 */
  Ped *p = &peds[who]; for (int i = 0; i < MAXP; i++) { Ped *q = &peds[i]; if (i == who || !q->alive || q->act || q->far || q->rail || q->spot >= 0 || q->panicT > 0 || (q->st != P_WALK && q->st != P_STAND) || hypotf(q->x - p->x, q->z - p->z) > r) continue;
    float dx = p->x - q->x, dz = p->z - q->z; q->st = P_STAND; q->stT = 2.2f; q->clip = clipn("shoved"); q->animT = 0; q->lookAt = 1; q->lookX = p->x + sinf(p->ang) * 6; q->lookZ = p->z + cosf(p->ang) * 6; q->lookT = 3; *hx = dx; *hz = dz; return i; }
  return -1;
}
int people_count(void) { return active ? npeds() : 0; }
/* gracz wbiega w przechodnia: ten się zatacza (albo siada na chodniku), ogląda się i mówi, co o tym myśli */
static struct { int i; float t; } Bump[4]; static float bumpWait;
static void player_bump(float dt) {
  for (int k = 0; k < 4; k++) if (Bump[k].t > 0) { /* po zatoczeniu się wygraża */
    Ped *p = &peds[Bump[k].i]; float t0 = Bump[k].t; Bump[k].t -= dt; if (!p->alive || p->act || p->st != P_STAND || p->panicT > 0) { Bump[k].t = 0; continue; }
    p->lookX = W.px; p->lookZ = W.pz; p->lookT = 0.5f; turn_to(p, atan2f(W.px - p->x, W.pz - p->z), 4, dt); if (t0 > 2.6f && Bump[k].t <= 2.6f) { p->clip = clipn("talk_angry"); p->animT = 0; }
  }
  if ((bumpWait -= dt) > 0 || car_player() >= 0 || W.ride) return;
  float v = sqrtf(W.vx * W.vx + W.vz * W.vz); if (v < 2.2f * g_spaceK) return;
  for (int i = 0; i < MAXP; i++) {
    Ped *q = &peds[i]; if (!q->alive || q->act || q->far || q->rail || q->high || q->spot >= 0 || q->panicT > 0 || (q->st != P_WALK && q->st != P_STAND)) continue;
    float dx = q->x - W.px, dz = q->z - W.pz, d = sqrtf(dx * dx + dz * dz); if (d > 0.46f || (dx * W.vx + dz * W.vz) < 0.55f * d * v) continue;
    unsigned h = hsh(q->seed, (unsigned)W.time); static const char *const L[] = {"Ej! Oczy masz do ozdoby?", "Patrz, jak leziesz!", "Mój kapelusz! Prawie mój kapelusz!", "Pali się gdzieś, młody?", "Chodnik ma trzy metry, a on akurat we mnie!", "Moje żebra! Miałem je całe życie!", "Bokser się znalazł!", "Przepraszam by wystarczyło!"};
    static const char *const LF[] = {"Co za maniery!", "Ej! Prawie mi pończocha poszła!", "Proszę uważać, tu ludzie chodzą!", "Matka cię nie uczyła chodzić?", "Wariat! Istny wariat!", "Moje zakupy! Dobrze, że nie jajka!"};
    if (q->sex == 0 && q->kind != VK_BOY && h % 7 == 0) people_act_fall(i, W.vx * 0.8f, W.vz * 0.8f, 0.4f);
    else {
      if (q->gest) { human_gesture(&q->an, -1, 0); q->gest = 0; } int b = 0; for (int k = 1; k < 4; k++) if (Bump[k].t < Bump[b].t) b = k;
      Bump[b].i = i; Bump[b].t = 4.4f; q->st = P_STAND; q->stT = 4.6f; q->clip = clipn("shoved"); q->animT = 0; q->lookAt = 1; q->lookX = W.px; q->lookZ = W.pz; q->lookT = 4;
    }
    W.vx *= 0.35f; W.vz *= 0.35f; bumpWait = 1.6f; sfx_play(SFX_PUNCH);
    static char nm[96]; ped_name(q, nm, sizeof nm); people_say(nm, q->sex ? LF[(h >> 8) % 6] : L[(h >> 8) % 8]);
    people_stare(q->x, q->z, 5, 1.6f, i); return;
  }
}

/* ciało przechodnia jest przeszkodą: gracz ślizga się po nim bokiem; gdy długo napiera (tłok, wąskie przejście), przeciska się */
int people_push(float *x, float *z, float y, float r) {
  static float tlok; static int cl; int hit = 0; if (!active) return 0;
  for (int i = 0; i < MAXP; i++) {
    const Ped *p = &peds[i]; if (!p->alive || p->far || p->rail || p->high || p->st == P_DOWN || p->st == P_DOOR || p->in) continue;
    float dx = *x - p->x, dz = *z - p->z, d2 = dx * dx + dz * dz, m = (r + 0.13f) * (tlok > 0.5f ? 0.45f : 1); if (d2 >= m * m || d2 < 1e-6f || fabsf(world_ground(p->x, p->z) - y) > 0.8f) continue;
    float d = sqrtf(d2); *x += dx / d * (m - d); *z += dz / d * (m - d); hit = 1;
  }
  if (W.time != cl) { float dt = (float)(W.time - cl) / 60; cl = W.time; tlok = hit ? fminf(1.2f, tlok + fminf(dt, 0.1f)) : fmaxf(0, tlok - fminf(dt, 0.1f) * 1.5f); }
  return hit;
}

/* do testów: staje dwa kroki przed najbliższym idącym przechodniem i patrzy na niego; co < 0: tylko wypisuje, co robi potrącony */
int people_debug_bump(int co) {
  static int last = -1; int b = -1; float bd = 1e9f;
  if (co < 0) { if (last < 0) return 0; Ped *p = &peds[last]; printf("potrącony %d: stan %d ruch %d (%.2f s) odległość %.2f, mówi: %s\n", last, p->st, p->clip, p->animT, sqrtf((p->x - W.px) * (p->x - W.px) + (p->z - W.pz) * (p->z - W.pz)), Say.t > 0 ? Say.line : "-"); return 1; }
  for (int i = 0; i < MAXP; i++) { Ped *p = &peds[i]; if (!p->alive || p->st != P_WALK || p->far || p->act || p->rail || p->high) continue; float dx = p->x - W.px, dz = p->z - W.pz, d = dx * dx + dz * dz; if (d < bd) { bd = d; b = i; } }
  if (b < 0) return 0;
  Ped *p = &peds[b]; W.px = p->x + sinf(p->ang) * 2.2f; W.pz = p->z + cosf(p->ang) * 2.2f; W.yaw = atan2f(p->x - W.px, p->z - W.pz); W.pitch = 0; last = b; return 1;
}

void people_update(float dt) {
  if (Say.t > 0) Say.t -= dt;
  if (!active) return;
  planUsed = 0;
  work_update(dt); player_bump(dt);
  { static float px, pz; float vx = (W.px - px) / fmaxf(dt, 1e-3f), vz = (W.pz - pz) / fmaxf(dt, 1e-3f); px = W.px; pz = W.pz; if (vx * vx + vz * vz < 60 * 60) { float k = fminf(1, dt * 2); jedX += (vx - jedX) * k; jedZ += (vz - jedZ) * k; jedV = hypotf(jedX, jedZ); } }
  spawnT -= dt;
  if (spawnT <= 0) { people_spawn_step(0); spawnT = jedV > 6 ? 0.07f : npeds() < g_pedBudget * crowd() * 0.6f ? 0.10f : 0.25f; }
  static int first; first = (first + 7) % MAXP; /* wyznaczanie drogi po kolei, żeby nikt nie czekał wiecznie */
  for (int k = 0; k < MAXP; k++) {
    Ped *p = &peds[(first + k) % MAXP]; if (!p->alive) continue;
    if (p->far && p->st != P_DOWN) { if ((W.time + (int)(p - peds)) & 3) { p->slack += dt; continue; } float d = p->slack + dt; p->slack = 0; ped_update(p, d); } /* daleki krok co czwartą klatkę */
    else { float d = dt + p->slack; p->slack = 0; ped_update(p, d); }
  }
  people_aimed();
  if (KX_ENV("KX_SKOKI") && Mi) { /* pomiar: kto zjawił się, zniknął albo zmienił wygląd na oczach gracza */
    static struct { unsigned seed; int type, drzwi; float x, z, k; } o[MAXP]; static int n[4];
    for (int i = 0; i < MAXP; i++) {
      Ped *p = &peds[i]; float d = p->alive ? hypotf(p->x - W.px, p->z - W.pz) : 0, k = p->alive && !p->in ? CLAMP(fminf(p->jest, (SEE_R - d) / 9), 0, 1) : 0; int ten = p->alive && o[i].seed == p->seed, co = 0;
      if (o[i].k > 0.2f && !ten && !o[i].drzwi && mi_na_oczach(o[i].x, o[i].z, 0)) co = 1; if (k > 0.2f && !ten && !(p->st == P_DOOR && p->doorOut) && mi_na_oczach(p->x, p->z, 0)) co |= 2; if (ten && o[i].type != p->type && k > 0.2f && mi_na_oczach(p->x, p->z, 0)) co |= 4;
      if (co) fprintf(stderr, "skok czlowieka %d t %d:%s%s%s z %.0f,%.0f (%.0f) do %.0f,%.0f (%.0f) stan %d miejsce %d k %.2f\n", i, W.time, co & 1 ? " zniknął" : "", co & 2 ? " zjawił się" : "", co & 4 ? " zmienił wygląd" : "", o[i].x, o[i].z, hypotf(o[i].x - W.px, o[i].z - W.pz), p->x, p->z, d, p->st, p->spot, k);
      for (int q = 0; q < 3; q++) n[q] += co >> q & 1; o[i].seed = p->alive ? p->seed : 0; o[i].type = p->type; o[i].drzwi = p->st == P_DOOR; o[i].x = p->x; o[i].z = p->z; o[i].k = k;
    }
    if (W.time % 300 == 0) fprintf(stderr, "skoki ludzi: zniknęło %d, zjawiło się %d, zmieniło wygląd %d; teraz %d, w głębi %d\n", n[0], n[1], n[2], npeds(), ngleb());
  }
  if (KX_ENV("KX_PEDDBG")) { /* pomiar: ile czasu piesi spędzają na chodniku, na pasach, na jezdni poza pasami i w murze; jak długo czekają */
    static int n[6];
    for (int i = 0; i < MAXP; i++) {
      Ped *p = &peds[i]; if (!p->alive || p->st == P_DOWN || p->spot >= 0 || p->rail) continue;
      int c = wk_kind(p->x, p->z), k = p->st == P_WAIT ? 4 : c == WK_ZEBRA ? 1 : c == WK_ROAD ? p->panicT > 0 ? 5 : 2 : p->st != P_DOOR && (wk_wall(p->x, p->z) || (Mi && kxc_overlap(city_coll(), p->x, p->z, 0.02f, KXC_SOLID))) ? 3 : 0;
      n[k]++;
      if ((k == 2 || k == 3) && W.time % 10 == 0) fprintf(stderr, "pieszy %d: %s %.1f,%.1f st %d ip %d/%d cel %.1f,%.1f skad %.1f,%.1f krok w bok %.2f przejscie %d dalej %d akt %d daleki %d alejka %d/%d rodz %d\n", i, k == 2 ? "na jezdni" : "w murze", p->x, p->z, p->st, p->ip, p->np, p->ip < p->np ? p->path[p->ip].x : 0, p->ip < p->np ? p->path[p->ip].z : 0, p->px, p->pz, p->shift, p->cross, p->more, p->act, p->far, p->alej ? p->go.path : -1, p->go.i, p->kind);
    }
    if (W.time % 600 == 0) { float t = 0; for (int i = 0; i < 6; i++) t += n[i]; fprintf(stderr, "piesi: chodnik %.1f%% pasy %.1f%% jezdnia %.2f%% mur %.2f%% czeka %.1f%% ucieka po jezdni %.1f%%\n", 100 * n[0] / t, 100 * n[1] / t, 100 * n[2] / t, 100 * n[3] / t, 100 * n[4] / t, 100 * n[5] / t); }
  }
}

static void look_hid(int i) { /* kto stoi za domami: z zapasem na boki, żeby wyszedł zza rogu już narysowany */
  Ped *p = &peds[i]; V3 c = g_camPos; if (p->alive && p->rail && p->in) return; /* wnętrza liczą to same */ p->hid = 0; if (!p->alive || p->rail) return;
  float dx = p->x - c.x, dz = p->z - c.z, d2 = dx * dx + dz * dz; int wys = c.y > world_ground(c.x, c.z) + 2.6f; if (!wys && d2 > 36) p->hid = !kxc_los_wide(city_coll(), c.x, c.z, p->x, p->z, 0.15f, 1.6f);
  if (!p->hid && d2 < SEE_R * SEE_R && dx * sinf(W.yaw) + dz * cosf(W.yaw) > -2) p->widT = W.time;
}
void people_draw(void) {
  if (!active) return;
  work_draw();
  if (Mi && !r_shadow_active()) { static V3 last; int all = fabsf(g_camPos.x - last.x) + fabsf(g_camPos.z - last.z) > 2.5f; /* cięcie kamery */ last = g_camPos; for (int k = 0; k < MAXP; k++) { float dx = peds[k].x - last.x, dz = peds[k].z - last.z; if (all || (k + W.time) % 6 == 0 || (dx * dx + dz * dz < 30 * 30 && (k + W.time) % 2 == 0)) look_hid(k); } }
  V3 c = g_camPos;
  float fx = sinf(W.yaw), fz = cosf(W.yaw), al = CLAMP(g_alpha, 0, 1);
  int sh = r_shadow_active();
  for (int i = 0; i < MAXP; i++) {
    Ped *p = &peds[i]; if (!sh) r_fade(0);
    if (!p->alive || (p->hid && Mi)) continue;
    float x = p->ox + (p->x - p->ox) * al, z = p->oz + (p->z - p->oz) * al, dx = x - c.x, dz = z - c.z, d2 = dx * dx + dz * dz;
    if (d2 > (Mi ? SEE_R * SEE_R : 44 * 44) || (sh && d2 > 26 * 26)) continue;
    if (sh != 3 && d2 > 4 && dx * fx + dz * fz < -2) continue; /* za plecami (w lusterku właśnie tam się patrzy) */
    if (!sh && Mi) { float k = fminf(p->jest, (SEE_R - sqrtf(d2)) / 9); if (k < 0.04f) continue; if (k < 1) r_fade(k); } /* na końcu zasięgu wyłania się z powietrza */
    if (p->far) { /* daleki: sam chód na najprostszej siatce */
      float gy = world_ground(x, z); if (!r_visible_sphere(x, gy + 0.9f, z, 1.0f)) continue;
      HumanPose hp; memset(&hp, 0, sizeof hp); hp.t = p->animT; hp.clip = -1; hp.anim = p->st == P_DOWN ? AN_DEAD : p->st == P_WALK || p->st == P_DOOR ? p->panicT > 0 ? AN_RUN : AN_WALK : AN_IDLE; hp.st = &p->an; hp.style = &p->style;
      if (!sh) { int wet = g_rainK > 0.12f && p->umbr && p->panicT <= 0 && p->st != P_DOWN; hp.prop = wet ? PR_UMBRELLA : p->prop == PR_CIG ? PR_NONE : p->prop; if (wet != (p->gest == 1)) { human_gesture(&p->an, wet ? clipn("umbrella") : -1, 1); p->gest = wet; } }
      human_draw(p->type, x, gy, z, p->ang, &hp, 0); continue;
    }
    int work = p->st == P_SPOT && p->spot >= 0 && spots[p->spot].kind == S_WORK;
    float gy = work || p->rail ? p->oyy + (p->yy - p->oyy) * al : p->high ? ped_floor(p) : world_ground(x, z);
    if (!r_visible_sphere(x, gy + 0.9f, z, 1.0f)) continue;
    HumanPose hp;
    memset(&hp, 0, sizeof hp);
    hp.t = p->animT; hp.clip = p->clip; hp.prop = p->prop;
    int moving = p->st == P_WALK || p->st == P_DOOR || p->rail == 2 || p->actMv;
    hp.anim = p->st == P_DOWN ? AN_DEAD : p->st == P_TALK ? AN_TALK : moving ? (p->panicT > 0 || p->actMv == 2 ? AN_RUN : AN_WALK) : p->clip >= 0 ? AN_CLIP : AN_IDLE;
    if (p->spot >= 0 && spots[p->spot].kind == S_BENCH && p->st == P_SPOT) { hp.anim = AN_SIT; if (spots[p->spot].slot) hp.prop = PR_NONE; gy += spots[p->spot].h - 0.25f; }
    if (p->act) { if (p->sayT > 0) { hp.talk = 1; hp.say = p->say; hp.sayAt = (p->sayT0 - p->sayT) * 16; if (p->sayMood) { hp.mood = p->sayMood; hp.moodK = p->sayK; } if (hp.anim == AN_IDLE) hp.anim = AN_TALK; } if (p->once && hp.anim == AN_CLIP) hp.clipT = CLAMP(p->clipT, 0.001f, human_clip_dur(p->clip) - 0.02f); }
    if (p->rail == 3) { hp.anim = AN_SIT; if (!p->in) hp.prop = PR_NONE; }
    if (p->rail && p->lie) { hp.anim = AN_IDLE; hp.lie = 1; hp.prop = PR_NONE; hp.clip = -1; }
    if (work) { /* tragarze: chód ze skrzynią, podnoszenie i odstawianie */
      const WorkPose *w = &p->wp;
      if (w->walk) hp.anim = AN_WALK;
      hp.clipT = w->once ? w->t : 0; hp.propK = w->blend; hp.propAt = w->at; hp.propYaw = w->atYaw;
      if (!sh && p->gest != w->gest + 2) { human_gesture(&p->an, w->gest, 0); p->gest = w->gest + 2; }
    }
    /* parasol w deszczu */
    int wet = g_rainK > 0.12f && p->umbr && p->spot < 0 && p->panicT <= 0 && (moving || p->st == P_WAIT || p->st == P_STAND || p->st == P_TALK) && !p->act;
    if (wet) { hp.prop = PR_UMBRELLA; if (hp.anim == AN_CLIP) hp.anim = AN_IDLE; }
    if (!work && !sh && wet != (p->gest == 1)) { human_gesture(&p->an, wet ? clipn("umbrella") : -1, 1); p->gest = wet; }
    if (hp.prop == PR_CIG && moving && !wet) hp.prop = PR_NONE;
    if (p->lookT > 0 && p->st != P_DOWN) { hp.look = 1; hp.lx = W.px; hp.lz = W.pz; hp.ly = W.gy + 0.80f - gy - 0.82f; if (p->lookAt) { hp.lx = p->lookX; hp.lz = p->lookZ; hp.ly = 0; } }
    if (sh) { hp.hairX = p->hair.ax; hp.hairZ = p->hair.az; }
    else {
      float dt = world_draw_dt(), da = wrapa(p->ang - p->prevAng);
      p->prevAng = p->ang;
      human_hair_step(&p->hair, moving ? p->speed : 0, da / (dt > 0 ? dt : 1.0f / 60), dt);
      hp.hairX = p->hair.ax; hp.hairZ = p->hair.az;
    }
    if (p->st == P_DOWN) { if (!ranny_pose(&p->an, &hp) && !ranny_zyje(&p->an)) hp.mood = -1; }
    else if (p->panicT > 0) { hp.mood = KXF_FEAR; hp.moodK = 1; }
    else if (hp.anim == AN_TALK) { /* pogawędka: mówią na zmianę, a mina zmienia się co kilka zdań */
      static const signed char M[8] = {KXF_HAPPY, KXF_NEUTRAL, KXF_DOUBT, KXF_LAUGHING, KXF_NEUTRAL, KXF_SURPRISE, KXF_HAPPY, KXF_ANGRY}; unsigned q = (unsigned)(g_time / 3.7f + (float)(i % 17)) * 2654435761u; hp.talk = p->act || (q >> 13 & 3) ? 1 : 0.01f;
      if (!hp.mood && !p->act) { hp.mood = M[q >> 20 & 7]; hp.moodK = 0.35f + 0.3f * (float)(q >> 24 & 3) / 3; }
    }
    hp.st = &p->an; hp.style = &p->style;
    human_draw(p->type, x, gy, z, p->ang, &hp, 0);
  }
  if (!sh) r_fade(0);
}
void people_work_fall(int i) { /* auto wyjeżdża spod nóg człowieka na pace */
  for (int k = 0; k < MAXP; k++) { Ped *p = &peds[k]; if (p->alive && p->spot >= 0 && spots[p->spot].kind == S_WORK && (int)spots[p->spot].h == i) { knock(p, v3(p->x, p->yy + 0.25f, p->z), v3(-sinf(p->ang) * 1.2f, 0.6f, -cosf(p->ang) * 1.2f), 5); return; } }
}
void people_debug(void) {
  static const char *const ST[] = {"idzie", "czeka", "drzwi", "miejsce", "stoi", "lezy", "wstaje", "kuli", "rece", "gada", "kolej", "gra"};
  int n[12] = {0}; for (int i = 0; i < MAXP; i++) if (peds[i].alive) n[peds[i].st]++;
  printf("ludzie %d (limit %d, tlok %.2f) mieszkancy %d miejsca %d parki %d:", people_count(), g_pedBudget, crowd(), nres, nspot, nPark);
  for (int i = 0; i < 12; i++) if (n[i]) printf(" %s %d", ST[i], n[i]);
  { int nf = 0, nh = 0, hist[12] = {0}; for (int i = 0; i < MAXP; i++) if (peds[i].alive) { nf += peds[i].far; nh += peds[i].hid; float d = hypotf(peds[i].x - g_camPos.x, peds[i].z - g_camPos.z); if (!peds[i].hid) hist[CLAMP((int)(d / 10), 0, 11)]++; } printf(" daleko %d zaslonieci %d widoczni co 10:", nf, nh); for (int i = 0; i < 12; i++) printf(" %d", hist[i]); }
  { int na = 0; for (int i = 0; i < MAXP; i++) na += peds[i].alive && peds[i].alej; printf(" alejkami %d (próbek %d, %.0f)", na, nAl, alL); }
  printf(" widac %d:", in_sight());
  for (int i = 0; i < MAXP; i++) if (peds[i].alive && world_los(W.px, W.pz, peds[i].x, peds[i].z)) printf(" %+.0f,%+.0f", peds[i].x - W.px, peds[i].z - W.pz);
  printf("\n");
  if (KX_ENV("KX_MIEJSCA")) for (int i = 0; i < nspot; i++) { Spot *s = &spots[i]; float d = hypotf(s->x - W.px, s->z - W.pz); if (d < 40 && s->slot) printf("  msc %d rodz %d rola %d %.1f,%.1f d %.0f godz %d-%d kto %d\n", s->kind, s->slot & 15, s->slot >> 4, s->x, s->z, d, s->h0, s->h1, s->who); }
  static float lx[MAXP], lz[MAXP]; static unsigned ls[MAXP]; static int lt; float el = (W.time - lt) / 60.0f; lt = W.time;
  for (int i = 0; i < MAXP; i++) { Ped *p = &peds[i]; if (!p->alive) { ls[i] = 0; continue; } if (ls[i] == p->seed && p->st < P_SPOT && el > 0.5f) { float d = sqrtf((p->x - lx[i]) * (p->x - lx[i]) + (p->z - lz[i]) * (p->z - lz[i])); if (d < el * p->speed * 0.35f) printf("  WOLNY #%d %.1f,%.1f %.2f/%.2f stan %d cel %.0f,%.0f ip %d/%d plan %d ang %.1f stT %.1f stuck %.1f kafel %c\n", i, p->x, p->z, d / el, p->speed, p->st, p->gx, p->gz, p->ip, p->np, p->plan, p->ang, p->stT, p->stuckT, city_tile((int)p->x, (int)p->z)); } ls[i] = p->seed; lx[i] = p->x; lz[i] = p->z; }
  for (int i = 0, k = 0; i < MAXP && k < 6; i++) { Ped *p = &peds[i]; if (!p->alive || p->st == P_DOWN) continue; char b[64]; ped_name(p, b, sizeof b); static const char *const GN[] = {"do domu", "do pracy", "na zakupy", "do lokalu", "do parku", "na spacer", "na stację"}; printf("  %s, idzie %s, %.0f kroków stąd: %s\n", b, p->spot >= 0 ? "(stały punkt)" : GN[p->goal], sqrtf((p->x - W.px) * (p->x - W.px) + (p->z - W.pz) * (p->z - W.pz)), line_for(p, p->seed)); k++; }
}
void people_debug_hit(int c, int sure) { /* najbliższy przechodzień dostaje kulę: h głowa, b tułów, l noga */
  extern int g_ranny_pewny; int b = -1; float bd = 1e9f; for (int i = 0; i < MAXP; i++) { Ped *p = &peds[i]; float d = hypotf(p->x - W.px, p->z - W.pz); if (p->alive && !p->far && p->hp > 0 && p->st != P_DOWN && !p->rail && d < bd) { bd = d; b = i; } }
  if (b < 0) { printf("trafp: nikogo\n"); return; }
  Ped *p = &peds[b]; float dx = (p->x - W.px) / bd, dz = (p->z - W.pz) / bd; int part = c == 'h' ? HC_HEAD : c == 'l' ? HC_LEG : HC_BODY;
  g_ranny_pewny = sure; streetlife_bullet(b, v3(p->x, world_ground(p->x, p->z) + (part == HC_HEAD ? 0.84f : part == HC_LEG ? 0.3f : 0.62f), p->z), v3(dx, 0, dz), 200, 0, part); g_ranny_pewny = 0; printf("trafp: %d w %.1f,%.1f (%.1f)\n", b, p->x, p->z, bd);
}
void people_debug_map(float x, float z) {
  for (float b = z - 2; b < z + 3; b += 0.2f) { for (float a = x - 3; a < x + 3; a += 0.1f) putchar(kxc_overlap(city_coll(), a, b, 0.02f, KXC_SOLID) ? '#' : city_tile((int)a, (int)b)); printf("  %.1f\n", b); }
}
void people_debug_spot(const char *n) { /* gracz przed najbliższym miejscem danego rodzaju */
  static const char *const SN_[S_N] = {"gazeta", "pucybut", "grajek", "zamiata", "oparty", "zebrak", "kosci", "rozmowa", "czeka", "szyby", "lawka", "przerwa", "ruch", "foto", "pijany", "praca"};
  int b = -1; float bd = 1e9f;
  for (int i = 0; i < nspot; i++) { if (strcmp(SN_[spots[i].kind], n) || spots[i].slot) continue; float d = fabsf(spots[i].x - W.px) + fabsf(spots[i].z - W.pz); if (d < bd && d > 3) { bd = d; b = i; } }
  if (b < 0) { printf("brak miejsca %s\n", n); return; }
  Spot *s = &spots[b]; float y = s->yaw + 0.5f, r = 1.7f;
  W.px = W.ppx = s->x + sinf(y) * r; W.pz = W.ppz = s->z + cosf(y) * r; W.yaw = y + PI_F; W.pitch = -0.12f; W.gy = world_ground(W.px, W.pz);
  city_stream(W.px, W.pz, 1);
  for (int i = 0; i < MAXP; i++) if (peds[i].alive) ped_free(&peds[i]);
  for (int i = 0; i < nspot; i++) if (!in_hours(clock_hour(), spots[i].h0, spots[i].h1)) continue; else if (fabsf(spots[i].x - s->x) + fabsf(spots[i].z - s->z) < 1.2f) { spots[i].who = -1; spawn_spot(i); }
  for (int i = 0; i < 40; i++) people_spawn_step(1);
}

/* kto depcze trawę przy kamerze: x, z i promień stopy */
int people_feet(float (*o)[4], int max, float x, float z, float R) {
  int n = 0; for (int i = 0; i < MAXP && n < max; i++) { const Ped *p = &peds[i]; if (!p->alive || p->in || p->high || p->rail) continue; float dx = p->x - x, dz = p->z - z; if (dx * dx + dz * dz > R * R) continue; o[n][0] = p->x; o[n][1] = p->z; o[n][2] = 0.24f; o[n++][3] = 0; }
  return n;
}
