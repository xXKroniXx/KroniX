/* Scenki uliczne: co jakiś czas na chodniku obok gracza dzieje się coś, co grają zwykli przechodnie. Treść jest w danych (@scenka), kolejności
 * pilnuje silnik (kx_stage), a tu jest obsada, ruch, rzeczy leżące na bruku i to, co może w tej sprawie zrobić gracz.
 * Zasada: nikt nie pojawia się na oczach gracza. Główną rolę dostaje ktoś, kto już idzie ulicą, reszta przychodzi zza rogu albo z bramy. */
#include "engine.h"
#include "assets.h"
#include "kx_stage.h"
#include "kx_prof.h"
#include "kx_coll.h"
#include "kx_weather.h"
#include "miasto.h"
#include "chodnik.h"
#include <string.h>

int city_tile(int x, int z);
extern KxWeather g_wx;
#define NIT 4
#define NMK 4
enum { ROLA_BRAK = -1 };
static KxstBook B;
static KxstRun R;
static struct { int ped; const char *imie; uint8_t catch, wasDown, wina; /* wina: uciekał z cudzą rzeczą */ float lx, lz, v, bumpT; } A[KXST_ROLES]; /* aktorzy: numer przechodnia */
static struct { int prop, role; uint32_t tint; float x, y, z, yaw, vx, vy, vz, spin, tilt; uint8_t on, rest, wind; } It[NIT]; /* rzeczy na bruku */
static struct { short name; float x, z; } Mk[NMK];
static struct { int prop, role; uint32_t tint; float x, z; } Mam; /* rzecz, którą podniósł gracz; x, z: gdzie jej właściciel był ostatnio */
static struct { int role; const char *text, *sign; } Ask;          /* aktor czeka na E gracza */
static int car = -1, forced, lup; /* lup: ile zabrał kieszonkowiec */
static float cool = 2400, ancX, ancZ;
static short last[5] = {-1, -1, -1, -1, -1};
static uint32_t seed = 9001;

static const struct { const char *n; int p; } RZECZ[] = {{"nic", PR_NONE}, {"torebka", PR_HANDBAG}, {"kapelusz", PR_HAT}, {"kwiaty", PR_FLOWERS}, {"jablko", PR_APPLE}, {"butelka", PR_BOTTLE}, {"gazeta", PR_PAPER}, {"gazety", PR_PAPERS}, {"papieros", PR_CIG},
  {"laska", PR_CANE}, {"teczka", PR_CASE}, {"rachunek", PR_LETTER}, {"zakupy", PR_BAG}, {"miotla", PR_BROOM}, {"skrzypce", PR_VIOLIN}, {"gwizdek", PR_WHISTLE}, {"palka", PR_BATON}, {"kubek", PR_CUP}};
static int rzecz(const char *n) { for (unsigned i = 0; i < sizeof RZECZ / sizeof RZECZ[0]; i++) if (!strcmp(RZECZ[i].n, n)) return RZECZ[i].p; return -1; }
int scenki_load(const char *text) { /* nieznane słowa wychodzą od razu przy wczytaniu, a nie na ulicy */
  static const char *const V[] = {"sign", "wait", "goto", "chance", "if", "end", "imie", "sfx", "zmienna", "nagroda", "leczy", "napis", "gapie", "krzyk", "rzecz", "znacznik", "puszcza", "odchodzi", "idzie", "biegnie", "goni", "patrz", "zerka", "klip", "gest",
    "mowi", "daje", "bierze", "zdejmuje", "zaklada", "podmuch", "pada", "przewraca", "ucieka", "prosi", "chod", "okrada", "oddaje", "odstep"};
  kxst_free(&B); int e = kxst_parse(&B, text);
  for (int i = 0; i < B.nstep; i++) {
    const char *v = kxst_str(&B, B.step[i].verb), *a = B.step[i].n ? kxst_str(&B, B.step[i].arg[0]) : ""; int ok = 0; for (unsigned k = 0; k < sizeof V / sizeof V[0]; k++) ok |= !strcmp(V[k], v);
    if (ok && !strcmp(v, "sfx")) ok = sfx_find(a) >= 0;
    if (ok && !strcmp(v, "rzecz")) ok = rzecz(a) >= 0;
    if (!ok && !e++) snprintf(B.err, sizeof B.err, "scenki: nieznane słowo w kroku '%s %s'", v, a);
  }
  return e;
}
const char *scenki_err(void) { return B.err; }
static int rnd(int n) { seed = seed * 1103515245u + 12345u; return n > 0 ? (int)((seed >> 16) % (unsigned)n) : 0; }
static const char *S_(int s) { return kxst_str(&B, s); }

/* ---------------------------------------------------------------- słowa z danych → świat */
static const struct { const char *n; unsigned k; } WHO[] = {
  {"pani", 1u << VK_LADY | 1u << VK_MATRON | 1u << VK_LADYRICH}, {"mloda", 1u << VK_LADY}, {"dama", 1u << VK_LADYRICH}, {"starsza", 1u << VK_MATRON}, {"pan", 1u << VK_GENT | 1u << VK_CLERK | 1u << VK_RICH},
  {"elegant", 1u << VK_RICH | 1u << VK_GENT}, {"urzednik", 1u << VK_CLERK | 1u << VK_GENT}, {"robotnik", 1u << VK_WORKER}, {"typ", 1u << VK_THUG | 1u << VK_WORKER}, {"menel", 1u << VK_BUM}, {"chlopak", 1u << VK_BOY},
  {"dziewczynka", 1u << VK_GIRL}, {"facet", 1u << VK_GENT | 1u << VK_CLERK | 1u << VK_WORKER | 1u << VK_RICH}, {"glina", 1u << 31}, {"ktokolwiek", 0x7FF}};
static const char *const IMIE[VK_N] = {"Przechodzień", "Urzędnik", "Elegant", "Robotnik", "Typ w kaszkiecie", "Włóczęga", "Kobieta", "Dama", "Starsza pani", "Chłopak", "Dziewczynka"};
static unsigned who_mask(int role) { unsigned m = 0; const KxstPlay *p = R.p; for (unsigned i = 0; i < sizeof WHO / sizeof WHO[0]; i++) if (kxst_has(&B, p, role, WHO[i].n)) m |= WHO[i].k; return m; }
static int pick_kind(unsigned m) { int k[VK_N], n = 0; for (int i = 0; i < VK_N; i++) if (m >> i & 1) k[n++] = i; return n ? k[rnd(n)] : VK_GENT; }
static int item_near(float x, float z, float r) { int b = -1; for (int i = 0; i < NIT; i++) { float d = hypotf(It[i].x - x, It[i].z - z); if (It[i].on && d < r) { r = d; b = i; } } return b; }
static int car_side(int which, float *x, float *z, float *ang) { /* miejsce przy aucie: 0 przód, 1 przy drzwiach kierowcy, 2 tył */
  CarInfo c; if (car < 0 || !cars_info(car, &c)) return 0;
  VehInfo v; cars_spec(c.type, &v); float fx = cosf(c.ang), fz = -sinf(c.ang), rx = sinf(c.ang), rz = cosf(c.ang), l = which == 1 ? 0 : (which ? -1 : 1) * (v.L + 0.30f), s = which == 1 ? -0.82f : 0;
  *x = c.x + fx * l + rx * s; *z = c.z + fz * l + rz * s; if (ang) *ang = atan2f(c.x - *x, c.z - *z); return 1;
}
typedef struct { float x, z, r, ox, oz; int ok; } Lam;
static void lam_cb(void *u, float x, float z, float yaw) { (void)yaw; Lam *l = u; float d = hypotf(x - l->x, z - l->z); if (d < l->r) { l->r = d; l->ox = x; l->oz = z; l->ok = 1; } }
static int lampa(float x, float z, float r, float *ox, float *oz) { Lam l = {x, z, r, 0, 0, 0}; if (!Mi) return 0; ul_near(U_LAMP, x, z, r, lam_cb, &l); if (l.ok) { *ox = l.ox; *oz = l.oz; } return l.ok; }
static int target(const char *n, float *x, float *z, float *ang) { /* imię roli, gracz, rzecz, auto, znacznik; ang: dokąd cel patrzy */
  float a = 0; int ok = 0, r = kxst_role(&R, n);
  if (r >= 0) ok = A[r].ped >= 0 && people_act_at(A[r].ped, x, z, &a);
  else if (!strcmp(n, "gracz")) { *x = W.px; *z = W.pz; a = W.yaw; ok = 1; }
  else if (!strcmp(n, "rzecz")) { int i = item_near(ancX, ancZ, 60); if (i >= 0) { *x = It[i].x; *z = It[i].z; ok = 1; } }
  else if (!strcmp(n, "auto")) ok = car_side(0, x, z, &a);
  else if (!strcmp(n, "latarnia")) ok = lampa(ancX, ancZ, 16, x, z);
  else if (!strcmp(n, "drzwi_auta")) ok = car_side(1, x, z, &a);
  else for (int i = 0; i < NMK; i++) if (Mk[i].name >= 0 && !strcmp(S_(Mk[i].name), n)) { *x = Mk[i].x; *z = Mk[i].z; ok = 1; }
  if (ang) *ang = a;
  return ok;
}

/* ---------------------------------------------------------------- rzeczy na bruku */
static void item_new(int prop, int role, uint32_t tint, float x, float y, float z, float vx, float vy, float vz) {
  int k = -1; for (int i = 0; i < NIT && k < 0; i++) if (!It[i].on) k = i;
  if (k < 0) return;
  memset(&It[k], 0, sizeof It[k]); It[k].on = 1; It[k].prop = prop; It[k].role = role; It[k].tint = tint; It[k].x = x; It[k].y = y; It[k].z = z; It[k].vx = vx; It[k].vy = vy; It[k].vz = vz; It[k].yaw = rnd(628) / 100.0f; It[k].spin = rnd(2) ? 5.0f : -5.0f;
}
static void items_step(float dt) {
  for (int i = 0; i < NIT; i++) if (It[i].on && !It[i].rest) {
    float flat = It[i].prop == PR_HAT ? 0.0f : 0.02f; It[i].vy -= 5.16f * dt * (It[i].prop == PR_HAT ? 0.55f : 1); It[i].y += It[i].vy * dt;
    float nx = It[i].x + It[i].vx * dt, nz = It[i].z + It[i].vz * dt; if (wk_wall(nx, nz) || kxc_overlap(city_coll(), nx, nz, 0.06f, KXC_SOLID)) { It[i].vx *= -0.4f; It[i].vz *= -0.4f; } else { It[i].x = nx; It[i].z = nz; }
    It[i].yaw += It[i].spin * dt; float g = world_ground(It[i].x, It[i].z) + flat;
    if (It[i].y < g) { It[i].y = g; It[i].vy = It[i].vy < -0.5f ? -It[i].vy * 0.3f : 0; It[i].vx *= 0.55f; It[i].vz *= 0.55f; It[i].spin *= 0.5f; if (fabsf(It[i].vx) + fabsf(It[i].vz) < 0.08f && It[i].vy < 0.05f) It[i].rest = 1; }
  }
}
static void drop_from(int role, float vx, float vz, float up) {
  int ped = A[role].ped; if (ped < 0) return;
  int *pr = people_act_prop(ped); float x, z, a; if (*pr <= 0 || !people_act_at(ped, &x, &z, &a)) return;
  item_new(*pr, role, *pr == PR_HAT ? g_hatTint : 0xFFFFFFFF, x + sinf(a) * 0.18f, world_ground(x, z) + 0.42f, z + cosf(a) * 0.18f, vx, up, vz); *pr = PR_NONE;
}

/* ---------------------------------------------------------------- kroki */
static void say(int role, const char *txt, int shout) {
  static char buf[4][200]; static int cur; const char *s = txt; int n = 1; for (const char *q = txt; *q; q++) n += *q == '|';
  int k = rnd(n); while (k > 0) { s = strchr(s, '|') + 1; k--; }
  float x, z; if (A[role].ped < 0 || !people_act_at(A[role].ped, &x, &z, NULL)) return;
  cur = (cur + 1) & 3; int l = (int)strcspn(s, "|"); snprintf(buf[cur], sizeof buf[cur], "%.*s", l > 199 ? 199 : l, s);
  float d = hypotf(x - W.px, z - W.pz); people_act_talk(A[role].ped, 0.6f + l / 16.0f, buf[cur]);
  if (d < (shout ? 26 : 13)) people_say(A[role].imie ? A[role].imie : IMIE[people_act_kind(A[role].ped)], buf[cur]);
}
static float say_len(const char *s) { float n = (float)strlen(s); int k = 1; for (; *s; s++) k += *s == '|'; return 0.9f + n / (float)k / 17.0f; }
static void release(int role) { if (A[role].ped >= 0) people_act_drop(A[role].ped); A[role].ped = -1; kxst_leave(&R, role); }
static void reward(int cash) { H.gold += cash; char b[64]; snprintf(b, sizeof b, "+%d $", cash); ui_toast(b); sfx_play(SFX_OK); }

static int step(void *u, int role, const KxstStep *s, float t, float dt) {
  (void)u; const char *v = S_(s->verb), *a = s->n ? S_(s->arg[0]) : "", *b = s->n > 1 ? S_(s->arg[1]) : ""; int ped = A[role].ped, first = t == 0; float x, z, ang;
  if (ped < 0) return 1;
  int st = people_act_state(ped); float mx = 0, mz = 0, ma = 0; people_act_at(ped, &mx, &mz, &ma);
  /* kroki natychmiastowe działają także wtedy, gdy aktor jest zajęty */
  if (!strcmp(v, "imie")) { A[role].imie = a; return 1; }
  if (!strcmp(v, "sfx")) { sfx_play_at(sfx_find(a), hypotf(mx - W.px, mz - W.pz) * (s->n > 1 ? s->num[1] : 1) + 1); return 1; }
  if (!strcmp(v, "zmienna")) { int q = var_find(a, 0); if (q >= 0) H.vars[q] += (int)s->num[1]; return 1; }
  if (!strcmp(v, "nagroda")) { int lo = (int)s->num[0], hi = s->n > 1 ? (int)s->num[1] : lo; reward(lo + rnd(hi - lo + 1)); return 1; }
  if (!strcmp(v, "leczy")) { H.hp = H.hp + (int)s->num[0] > H.mhp ? H.mhp : H.hp + (int)s->num[0]; sfx_play(SFX_HEAL); return 1; }
  if (!strcmp(v, "napis")) { if (hypotf(mx - W.px, mz - W.pz) < 24) ui_toast(a); return 1; }
  if (!strcmp(v, "gapie")) { people_stare(mx, mz, s->n > 1 ? s->num[1] : 8, s->n ? s->num[0] : 4, ped); return 1; }
  if (!strcmp(v, "krzyk")) { say(role, a, 1); return 1; }
  if (!strcmp(v, "rzecz")) { int p = rzecz(a); if (p >= 0) *people_act_prop(ped) = p; if (p == PR_HAT) { uint32_t h = human_hat_color(people_act_type(ped), NULL); if (h) g_hatTint = h; } return 1; }
  if (!strcmp(v, "chod")) { people_act_walk(ped, a); return 1; }
  if (!strcmp(v, "okrada")) { int c = (int)s->num[0] + rnd((int)s->num[1] - (int)s->num[0] + 1); if (c > H.gold / 2) c = H.gold / 2; if (hypotf(mx - W.px, mz - W.pz) < 1.6f && c > 0) { lup = c; H.gold -= c; gfx_shake(3); sfx_play(SFX_PUNCH); char q[96]; snprintf(q, sizeof q, "Kieszonkowiec! Zniknęło %d $", c); ui_toast(q); kxst_sign(&R, "okradl"); } return 1; }
  if (!strcmp(v, "oddaje")) { if (lup > 0) { reward(lup); lup = 0; } return 1; }
  if (!strcmp(v, "znacznik")) { for (int i = 0; i < NMK; i++) if (Mk[i].name < 0 || Mk[i].name == s->arg[0]) { Mk[i].name = s->arg[0]; Mk[i].x = mx; Mk[i].z = mz; break; } return 1; }
  if (!strcmp(v, "puszcza")) { drop_from(role, sinf(ma) * 0.7f, cosf(ma) * 0.7f, 0.9f); return 1; }
  if (!strcmp(v, "odchodzi")) { release(role); return 1; }
  if (st == 5 && strcmp(v, "ucieka")) { A[role].catch = 0; people_act_stop(ped); st = 1; }
  if (st != 1 && st != 5) return 0; /* wstaje, wychodzi z bramy: krok poczeka */
  if (st == 1) people_act_stop(ped);
  if (!strcmp(v, "odstep")) { /* ROLA [ODL]: cofa się, aż będzie między nimi tyle miejsca (dwaj z jednych drzwi) */
    float x, z; if (!target(a, &x, &z, NULL) || t > 4) return 1;
    float dx = mx - x, dz = mz - z, d = hypotf(dx, dz), chce = s->n > 1 ? s->num[1] : 0.8f, k = chce + 0.3f; if (d >= chce) return 1;
    if (d < 0.08f) { dx = sinf(ma + 1.57f); dz = cosf(ma + 1.57f); d = 1; } dx /= d; dz /= d;
    float ex = x + dx * k, ez = z + dz * k; if (wk_kind(ex, ez) != WK_WALK) { ex = x - dz * k; ez = z + dx * k; if (wk_kind(ex, ez) != WK_WALK) { ex = x + dz * k; ez = z - dx * k; } }
    people_act_go(ped, ex, ez, 0.05f, 0, 0, dt); return 0;
  }
  if (!strcmp(v, "idzie") || !strcmp(v, "biegnie") || !strcmp(v, "goni")) { /* CEL [ODLEGŁOŚĆ] [za|przed|z_lewej|z_prawej|SEK] */
    int run = v[0] != 'i', goni = v[0] == 'g'; float d = s->n > 1 ? s->num[1] : 0.6f, lim = goni ? (s->n > 2 ? s->num[2] : 10) : 22, stop = d;
    if (!target(a, &x, &z, &ang)) return 1;
    float fx = sinf(ang), fz = cosf(ang), tx = x, tz = z; const char *q = s->n > 2 && !goni ? S_(s->arg[2]) : "";
    if (!strcmp(q, "za")) { x -= fx * d; z -= fz * d; stop = 0.12f; } else if (!strcmp(q, "przed")) { x += fx * d; z += fz * d; stop = 0.12f; }
    else if (!strcmp(q, "z_lewej")) { x += fz * d; z -= fx * d; stop = 0.12f; } else if (!strcmp(q, "z_prawej")) { x -= fz * d; z += fx * d; stop = 0.12f; }
    float left = people_act_go(ped, x, z, stop, run, s->n > 3 ? s->num[3] : 0, dt); if (left <= 0) { people_act_face(ped, tx, tz, dt); return 1; }
    return t > lim;
  }
  if (!strcmp(v, "patrz")) { if (target(a, &x, &z, NULL)) { people_act_face(ped, x, z, dt); people_act_look(ped, x, z, 1); } return t > 0.45f; }
  if (!strcmp(v, "zerka")) { if (target(a, &x, &z, NULL)) people_act_look(ped, x, z, s->n > 1 ? s->num[1] : 3); return 1; }
  if (!strcmp(v, "klip")) { /* NAZWA [SEK]: raz do końca albo tyle sekund; 0 = trwa w tle do następnego ruchu */
    int c = human_clip(a), raz = s->n < 2; float len = c < 0 ? 0 : raz ? human_clip_dur(c) - 0.05f : s->num[1]; if (first) people_act_clip(ped, c, raz); if (t < len) return 0; if (len > 0) people_act_clip(ped, -1, 0); return 1;
  }
  if (!strcmp(v, "gest")) { people_act_gest(ped, human_clip(a)); return 1; }
  if (!strcmp(v, "mowi")) { if (first) say(role, a, 0); return t > say_len(a); }
  if (!strcmp(v, "daje")) { int r = kxst_role(&R, a), *p = people_act_prop(ped); if (r >= 0 && A[r].ped >= 0) { *people_act_prop(A[r].ped) = *p; *p = PR_NONE; } return 1; }
  if (!strcmp(v, "bierze")) { /* rzecz z ręki roli albo z bruku */
    int r = kxst_role(&R, a); if (r >= 0) { if (A[r].ped >= 0) { int *q = people_act_prop(A[r].ped); *people_act_prop(ped) = *q; *q = PR_NONE; } return 1; }
    int i = item_near(mx, mz, 1.1f); if (i >= 0) { *people_act_prop(ped) = It[i].prop; if (It[i].prop == PR_HAT) g_hatTint = It[i].tint; It[i].on = 0; kxst_sign(&R, "wziete"); } return 1;
  }
  if (!strcmp(v, "zdejmuje")) { /* wiatr zrywa kapelusz (albo ktoś go zdejmuje: rola w a) */
    uint32_t h = human_hat_color(people_act_type(ped), NULL); if (!h) return 1; g_hatTint = h; people_act_bare(ped, 1); int r = kxst_role(&R, a); if (r >= 0 && A[r].ped >= 0) { *people_act_prop(A[r].ped) = PR_HAT; return 1; }
    item_new(PR_HAT, role, h, mx, world_ground(mx, mz) + 0.90f, mz, sinf(ma) * 1.6f + (rnd(100) - 50) / 90.0f, 1.0f, cosf(ma) * 1.6f + (rnd(100) - 50) / 90.0f); return 1;
  }
  if (!strcmp(v, "zaklada")) { people_act_bare(ped, 0); if (*people_act_prop(ped) == PR_HAT) *people_act_prop(ped) = PR_NONE; return 1; }
  if (!strcmp(v, "podmuch")) { int i = item_near(mx, mz, 3.5f); if (i >= 0) { float k = s->n ? s->num[0] : 2.0f; It[i].rest = 0; It[i].vx = sinf(ma) * k + (rnd(100) - 50) / 80.0f; It[i].vz = cosf(ma) * k + (rnd(100) - 50) / 80.0f; It[i].vy = 1.1f; It[i].spin = 7; } return 1; }
  if (!strcmp(v, "pada")) { /* [OD KOGO] [SIŁA] */
    if (first) { float k = s->n > 1 ? s->num[1] : 1.4f, dx = -sinf(ma), dz = -cosf(ma); if (s->n && target(a, &x, &z, NULL)) { float l = hypotf(mx - x, mz - z) + 0.01f; dx = (mx - x) / l; dz = (mz - z) / l; } people_act_fall(ped, dx * k, dz * k, 0.35f); sfx_play_at(SFX_HIT, hypotf(mx - W.px, mz - W.pz) + 2); return 0; }
    return t > 0.3f; /* tu wraca dopiero, gdy wstał */
  }
  if (!strcmp(v, "przewraca")) { int r = kxst_role(&R, a); if (r >= 0 && A[r].ped >= 0 && target(a, &x, &z, NULL)) { float l = hypotf(x - mx, z - mz) + 0.01f, k = s->n > 1 ? s->num[1] : 1.6f; people_act_fall(A[r].ped, (x - mx) / l * k, (z - mz) / l * k, 0.4f); sfx_play_at(SFX_PUNCH, hypotf(mx - W.px, mz - W.pz) + 1); } return 1; }
  if (!strcmp(v, "ucieka")) { /* [zlap] [TEMPO]: ulicami, byle dalej; „zlap” = gracz może go dopaść */
    if (st == 1) { float ox = W.px, oz = W.pz; int r = s->n > 2 ? kxst_role(&R, S_(s->arg[2])) : 0; if (r >= 0 && r != role && A[r].ped >= 0) people_act_at(A[r].ped, &ox, &oz, NULL); people_act_flee(ped, ox, oz, s->n > 1 ? s->num[1] : 2.3f); A[role].catch = !strcmp(a, "zlap"); A[role].wina |= A[role].catch; }
    return 0; /* kończy go czas, ukrycie albo gracz: patrz watch() */
  }
  if (!strcmp(v, "prosi")) { /* "TEKST" ZNAK SEK [mam]: czeka, aż gracz podejdzie i wciśnie E; mam = tylko z rzeczą w ręku */
    if (kxst_signed(&R, b)) return 1;
    if (s->n > 3 && Mam.prop <= 0) return t > s->num[2];
    float d = hypotf(mx - W.px, mz - W.pz); if (d < 9) { people_act_look(ped, W.px, W.pz, 0.5f); if (d < 4) people_act_face(ped, W.px, W.pz, dt); }
    if (d < 1.7f && car_player() < 0) { Ask.role = role; Ask.text = a; Ask.sign = b; }
    return t > s->num[2] && d > 3;
  }
  return 1; /* nieznane słowo: scenka toczy się dalej (wyłapuje je --validate) */
}
static int cond(void *u, int role, const char *c) {
  (void)u; float x, z;
  if (!strncmp(c, "jest:", 5)) { int r = kxst_role(&R, c + 5); return r >= 0 && A[r].ped >= 0; }
  if (!strcmp(c, "blisko")) return role >= 0 && A[role].ped >= 0 && people_act_at(A[role].ped, &x, &z, NULL) && hypotf(x - W.px, z - W.pz) < 5.5f;
  if (!strncmp(c, "przy:", 5)) { float a, b; return role >= 0 && A[role].ped >= 0 && people_act_at(A[role].ped, &x, &z, NULL) && target(c + 5, &a, &b, NULL) && hypotf(a - x, b - z) < 1.1f; }
  if (!strcmp(c, "slisko")) return g_wx.now.rain > 0.3f || g_wx.snow > 0.25f || forced;
  if (!strcmp(c, "kasa")) return H.gold > 24;
  if (!strcmp(c, "latarnia")) return lampa(W.px, W.pz, 14, &x, &z);
  if (!strcmp(c, "na_bruku")) return item_near(ancX, ancZ, 60) >= 0;
  if (!strcmp(c, "ma_gracz")) return Mam.prop > 0;
  if (!strcmp(c, "deszcz")) return g_wx.now.rain > 0.15f;
  if (!strcmp(c, "wiatr")) return g_wx.now.wind > 0.35f || forced;
  if (!strcmp(c, "auto")) { car = -1; float bd = 15; int p = car_player(); CarInfo ci; for (int i = 0; i < cars_count(); i++) { if (i == p || !cars_info(i, &ci) || ci.ai || ci.own || ci.cop || ci.police || fabsf(ci.speed) > 0.05f || cars_is_mission(i)) continue; float d = hypotf(ci.x - W.px, ci.z - W.pz); if (d > 4.5f && d < bd && (ci.x - W.px) * sinf(W.yaw) + (ci.z - W.pz) * cosf(W.yaw) > 0.5f * d) { bd = d; car = i; } } return car >= 0; }
  return 0;
}
static const KxstHost HOST = {step, cond};

/* ---------------------------------------------------------------- obsada i przebieg */
static void finish(void) {
  for (int i = 0; i < KXST_ROLES; i++) { if (A[i].ped >= 0 && people_act_state(A[i].ped)) people_act_drop(A[i].ped); A[i].ped = -1; }
  R.on = 0; Ask.role = -1; car = -1; forced = 0; cool = 60 * (40 + rnd(55));
}
void scenki_reset(void) { /* nowa mapa: przechodniów już nie ma */
  for (int i = 0; i < KXST_ROLES; i++) A[i].ped = -1;
  memset(It, 0, sizeof It); memset(&Mam, 0, sizeof Mam); R.on = 0; Ask.role = -1; car = -1; forced = 0; if (cool < 900) cool = 900;
}
static int start(int play) {
  const KxstPlay *p = &B.play[play]; unsigned got = 0; R.b = &B; R.p = p; /* target() i kxst_role() patrzą na obsadę tej sztuki */
  for (int i = 0; i < KXST_ROLES; i++) { memset(&A[i], 0, sizeof A[i]); A[i].ped = -1; } for (int i = 0; i < NMK; i++) Mk[i].name = -1;
  memset(It, 0, sizeof It); Ask.role = -1; car = -1; if (p->when >= 0 && strstr(S_(p->when), "auto") && !cond(NULL, -1, "auto")) return 0;
  for (int i = 0; i < p->nrole; i++) {
    unsigned m = who_mask(i); int ped = -1; float x = W.px, z = W.pz; int maybe = kxst_has(&B, p, i, "moze"), blisko = i == 0;
    if (car >= 0 && kxst_has(&B, p, i, "auto")) car_side(1, &x, &z, NULL);
    else if (!blisko) { x = ancX; z = ancZ; }
    if (kxst_has(&B, p, i, "drzwi")) { int c = kxst_has(&B, p, i, "lokal") ? 4 /* BC_FUN */ : kxst_has(&B, p, i, "sklep") ? 1 : 0; ped = people_act_new(pick_kind(m), W.px, W.pz, 4, blisko ? 20 : 26, c); if (ped < 0 && c == 4) ped = people_act_new(pick_kind(m), W.px, W.pz, 4, 20, 1); }
    else if (kxst_has(&B, p, i, "przychodzi")) ped = people_act_new(pick_kind(m), x, z, 5, 19, -1);
    else { ped = people_act_find(kxst_has(&B, p, i, "wkapeluszu") ? m | 1u << 30 : m, x, z, blisko && !kxst_has(&B, p, i, "auto") ? 5 : 1.2f, blisko ? 19 : 13, blisko); if (ped >= 0) people_act_take(ped); else if (!blisko && !maybe) ped = people_act_new(pick_kind(m), x, z, 5, 17, -1); else if (blisko && forced) { ped = people_act_find(kxst_has(&B, p, i, "wkapeluszu") ? m | 1u << 30 : m, x, z, 3, 40, 0); if (ped >= 0) people_act_take(ped); else ped = people_act_new(pick_kind(m), x, z, 5, 17, -1); } }
    for (int q = 0; q < 9 && ped >= 0 && kxst_has(&B, p, i, "wkapeluszu") && !human_hat_color(people_act_type(ped), NULL); q++) { people_act_drop(ped); ped = people_act_new(pick_kind(m), x, z, 5, 17, -1); }
    if (ped < 0) { if (maybe) continue; for (int k = 0; k < i; k++) if (A[k].ped >= 0) { people_act_drop(A[k].ped); A[k].ped = -1; } R.on = 0; return 0; }
    if (kxst_has(&B, p, i, "kelner")) people_act_dress(ped, "kelner");
    A[i].ped = ped; got |= 1u << i; if (blisko) people_act_at(ped, &ancX, &ancZ, NULL);
  }
  kxst_start(&R, &B, play, got, (uint32_t)(W.time * 31 + play)); memmove(last + 1, last, sizeof last - sizeof last[0]); last[0] = (short)play; lup = 0;
  if (KX_ENV("KX_SCENA")) printf("[scenka] %s\n", S_(p->name));
  return 1;
}
static void watch(float dt) { /* co zdarzyło się aktorom poza sztuką */
  for (int i = 0; i < R.p->nrole; i++) {
    int ped = A[i].ped; if (ped < 0) continue;
    int st = people_act_state(ped); float x = 0, z = 0; people_act_at(ped, &x, &z, NULL);
    if (st) { A[i].lx = x; A[i].lz = z; }
    if (st == 0) { A[i].ped = -1; kxst_leave(&R, i); kxst_sign(&R, "zniknal"); continue; }
    if (st == 6) { A[i].ped = -1; kxst_leave(&R, i); continue; } /* strzały: ucieka już sam */
    int down = st == 3 || st == 4;
    if (down && !A[i].wasDown) { drop_from(i, (rnd(100) - 50) / 60.0f, (rnd(100) - 50) / 60.0f, 1.2f); if (st == 4) { kxst_sign(&R, "trup"); A[i].ped = -1; kxst_leave(&R, i); continue; } if (A[i].catch) { A[i].catch = 0; kxst_sign(&R, "zlapany"); kxst_jump(&R, i, "zlapany"); } }
    A[i].wasDown = (uint8_t)down;
    if (st == 7 && A[i].catch) { A[i].catch = 0; people_act_stop(ped); drop_from(i, 0.3f, 0.2f, 0.8f); kxst_sign(&R, "zlapany"); kxst_jump(&R, i, "na_muszce"); }
    if (st == 5) { /* biegnie przez tłum: potrąca, ogląda się, a gdy zniknie z oczu, jest po wszystkim */
      float hx, hz, d = hypotf(x - W.px, z - W.pz); if ((A[i].bumpT -= dt) < 0 && people_jostle(ped, 0.42f, &hx, &hz) >= 0) { A[i].bumpT = 1.5f; if (d < 18) { static const char *const O[] = {"Ej! Uważaj, jak biegniesz!", "Moja noga!", "No co za ludzie!", "Pali się, czy co?!", "Mój garnitur!"}; people_say("Przechodzień", O[rnd(5)]); } }
      A[i].v += dt; if ((A[i].v > 6 && d > 30) || A[i].v > 45) { kxst_sign(&R, *people_act_prop(ped) > 0 ? "uciekl" : "zwial"); A[i].catch = 0; release(i); }
    }
  }
}
static int near_catch(void) { /* rola, którą gracz może teraz złapać */
  for (int i = 0; R.on && i < R.p->nrole; i++) if (A[i].ped >= 0 && A[i].catch) { float x, z; if (!people_act_at(A[i].ped, &x, &z, NULL)) continue; float dx = x - W.px, dz = z - W.pz, d = hypotf(dx, dz); if (d < 1.15f && (dx * sinf(W.yaw) + dz * cosf(W.yaw)) > 0.55f * d) return i; }
  return -1;
}
static int near_item(void) { int i = item_near(W.px, W.pz, 0.95f); return i >= 0 && Mam.prop <= 0 ? i : -1; }
static const struct { int p; const char *a, *b; } NAZWA[] = {{PR_HANDBAG, "Podnieś torebkę", "Masz torebkę. Właścicielka czeka tam, gdzie ją okradli"}, {PR_HAT, "Podnieś kapelusz", "Masz czyjś kapelusz"}, {PR_CASE, "Podnieś teczkę", "Masz czyjąś teczkę"}, {PR_LETTER, "Podnieś rachunek", "Rachunek na dwa dolary czterdzieści"}, {0, "Podnieś", NULL}};
static int nazwa(int p) { int i = 0; while (NAZWA[i].p && NAZWA[i].p != p) i++; return i; }
const char *scenki_prompt(void) {
  if (car_player() >= 0 || W.seated) return NULL;
  if (R.on && Ask.role >= 0) return Ask.text;
  if (near_catch() >= 0) return "Złap go!";
  int i = near_item(); return i >= 0 ? NAZWA[nazwa(It[i].prop)].a : NULL;
}
int scenki_use(void) {
  if (car_player() >= 0 || W.seated) return 0;
  if (R.on && Ask.role >= 0) { if (Mam.prop > 0) { int ped = A[Ask.role].ped; if (ped >= 0) *people_act_prop(ped) = Mam.prop; if (Mam.prop == PR_HAT) g_hatTint = Mam.tint; Mam.prop = 0; } kxst_sign(&R, Ask.sign); Ask.role = -1; sfx_play(SFX_OK); return 1; }
  int k = near_catch();
  if (k >= 0) { float x, z; people_act_at(A[k].ped, &x, &z, NULL); float d = hypotf(x - W.px, z - W.pz) + 0.01f; people_act_fall(A[k].ped, (x - W.px) / d * 1.9f, (z - W.pz) / d * 1.9f, 0.35f); gfx_shake(4); sfx_play(SFX_PUNCH); return 1; }
  int i = near_item(); if (i < 0) return 0;
  Mam.prop = It[i].prop; Mam.role = It[i].role; Mam.tint = It[i].tint; It[i].on = 0; Mam.x = ancX; Mam.z = ancZ; kxst_sign(&R, "wziete"); kxst_sign(&R, "ma_gracz"); sfx_play(SFX_CRATE); const char *b = NAZWA[nazwa(Mam.prop)].b; if (b) ui_toast(b);
  return 1;
}
int scenki_blip(float *x, float *z) { /* znak na mapie: uciekinier albo ten, komu trzeba coś oddać */
  if (!R.on) return 0;
  for (int i = 0; i < R.p->nrole; i++) if (A[i].ped >= 0 && A[i].catch && people_act_at(A[i].ped, x, z, NULL)) return 1;
  if (Mam.prop > 0 && A[0].ped >= 0) return people_act_at(A[0].ped, x, z, NULL);
  return 0;
}
static void keep(void) { /* gracz nie oddał: zostaje mu to, co w środku */
  if (Mam.prop == PR_HANDBAG) { int c = 4 + rnd(14); static const char *const W_[] = {"W torebce: %d $, szminka i zdjęcie dwójki dzieci", "W torebce: %d $ i lista zakupów. Mleko podkreślone dwa razy", "W torebce: %d $ i różaniec. Ładny początek dnia"}; char b[120]; H.gold += c; snprintf(b, sizeof b, W_[rnd(3)], c); ui_toast(b); int q = var_find("POLONIA", 0); if (q >= 0) H.vars[q]--; }
  else if (Mam.prop == PR_HAT) ui_toast("Kapelusz jest za duży. Zostawiasz go na hydrancie");
  Mam.prop = 0;
}
void scenki_update(float dt) {
  items_step(dt);
  if (S.maps[W.map].interior || !S.maps[W.map].city) return;
  if (R.on) {
    Ask.role = -1; watch(dt);
    float d = hypotf(ancX - W.px, ancZ - W.pz);
    if (!kxst_tick(&R, &HOST, NULL, dt) || R.t > 170 || (d > 75 && Mam.prop <= 0) || d > 140 || S.maps[W.map].interior) { if (KX_ENV("KX_SCENA")) printf("[scenka] koniec po %.1f s\n", R.t); finish(); }
    return;
  }
  if (Mam.prop > 0 && !script_blocking()) keep();
  if (g_autoplay || (g_testdrv && !KX_ENV("KX_SCENKI")) || script_blocking() || world_enemies_alive() || law_stars() || W.trans || W.ride || W.seated || tycoon_mission_active() || g_mode != MODE_WORLD || !B.nplay) return;
  if (car_player() >= 0) return;
  if ((cool -= 1) > 0) return;
  int p = kxst_pick(&B, &HOST, NULL, H.clock / 60.0f, last, B.nplay > 6 ? 5 : B.nplay / 2, (uint32_t)W.time + 7u * (unsigned)rnd(30000));
  if (p < 0 || !start(p)) cool = 240; /* akurat nikogo odpowiedniego w pobliżu: spróbuje za chwilę */
}
void scenki_draw(void) {
  for (int i = 0; i < NIT; i++) if (It[i].on && r_visible_sphere(It[i].x, It[i].y, It[i].z, 0.3f)) {
    M4 m = m4_mul(m4_translate(It[i].x, It[i].y, It[i].z), m4_roty(It[i].yaw)), id = m4_identity();
    if (It[i].prop == PR_HAT) { float k = It[i].rest ? 0.0f : 0.5f; m = m4_mul(m, m4_rotx(k * sinf(It[i].yaw * 1.7f))); g_hatTint = It[i].tint; }
    else m = m4_mul(m, m4_rotz(1.5708f)); /* leży na boku */
    hand_prop_draw(It[i].prop, &m, &id, 0xFFFFFFFF);
  }
}
int scenki_force(const char *name) { int p = kxst_find(&B, name); if (p < 0) return -1; if (R.on) finish(); forced = 1; int ok = start(p); if (!ok) forced = 0; return ok; }
int scenki_probe(const char *w) {
  if (!strcmp(w, "scenka")) return R.on; if (!strcmp(w, "scenka_mam")) return Mam.prop > 0; if (!strcmp(w, "scenka_lup")) return item_near(W.px, W.pz, 80) >= 0;
  if (!strcmp(w, "scenka_prosi")) return R.on && Ask.role >= 0;
  if (!strcmp(w, "scenka_goni")) { for (int i = 0; R.on && i < R.p->nrole; i++) if (A[i].ped >= 0 && A[i].catch) return 1; return 0; }
  return R.on && kxst_signed(&R, w);
}
int scenki_eye(int role, float dist, float *x, float *z, float *yaw) { /* debug: oko naprzeciw aktora */
  float px, pz, a; if (!R.on || role < 0 || role >= R.p->nrole || A[role].ped < 0 || !people_act_at(A[role].ped, &px, &pz, &a)) return 0;
  a += dist < 0 ? 2.0f : 0.6f; dist = fabsf(dist); for (int k = 0; k < 8; k++) { *x = px + sinf(a) * dist; *z = pz + cosf(a) * dist; if (world_los(px, pz, *x, *z) && !wk_wall(*x, *z)) break; a += 0.7f; }
  *yaw = atan2f(px - *x, pz - *z); return 1;
}
void scenki_goto(const char *who) { /* testy: gracz staje tuż przy aktorze (numer roli) albo przy rzeczy na bruku (r) */
  float x, z, a = 0; int r = who[0] == 'r' ? -1 : atoi(who); if (r < 0) { int i = item_near(W.px, W.pz, 90); if (i < 0) return; x = It[i].x; z = It[i].z; } else if (!R.on || A[r].ped < 0 || !people_act_at(A[r].ped, &x, &z, &a)) return;
  float s = r < 0 ? 1 : people_act_state(A[r].ped) == 5 ? -1 : 1; W.px = W.ppx = x + s * sinf(a) * 0.7f; W.pz = W.ppz = z + s * cosf(a) * 0.7f; W.gy = world_ground(W.px, W.pz); W.yaw = atan2f(x - W.px, z - W.pz);
}
int scenki_winny(int ped) { for (int i = 0; R.on && i < R.p->nrole; i++) if (A[i].ped == ped && A[i].wina) return 1; return 0; }
void scenki_debug(void) {
  if (!R.on) { printf("scenka: cisza (za %.0f s), sztuk %d\n", cool / 60, B.nplay); return; }
  printf("scenka %s %.1f s:", S_(R.p->name), R.t);
  for (int i = 0; i < R.p->nrole; i++) { float x = 0, z = 0; int st = A[i].ped >= 0 ? people_act_state(A[i].ped) : -1; if (st > 0) people_act_at(A[i].ped, &x, &z, NULL); const char *v = R.a[i].live && R.a[i].ip < R.p->count[i] ? S_(B.step[R.p->first[i] + R.a[i].ip].verb) : "-"; printf(" %s[%d %s %.1f,%.1f]", S_(R.p->role[i].name), st, v, x - W.px, z - W.pz); }
  printf("%s\n", Mam.prop > 0 ? " (gracz ma rzecz)" : "");
}
