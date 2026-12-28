/* Skutki spotkań z policją: kartoteka (co i jak mocno potrafią udowodnić), mandaty, akt oskarżenia z wyborem obrony,
 * konwój przez miasto, próba odbicia przez rodzinę (szansa rośnie z reputacją i siłą organizacji) i krótka odsiadka.
 * Kolejność: law.c zatrzymuje gracza -> wyrok_start -> ekran MODE_COURT -> konwój -> [zasadzka] -> cela -> wolność. */
#include "engine.h"
#include "assets.h"
#include "kx_ui.h"
#include "town_int.h"
#include <ctype.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* ---------------------------------------------------------------- kartoteka */
/* dni za pierwszy udowodniony czyn; kolejne liczą się w połowie */
static const u8 DAYS[CR_COUNT] = {[CR_THEFT] = 2, [CR_CARJACK] = 4, [CR_COPCAR] = 5, [CR_HIT] = 2, [CR_SHOT] = 2, [CR_RAM] = 2, [CR_COPHIT] = 6, [CR_COPKILL] = 20, [CR_BURGLARY] = 3, [CR_FLEE] = 1, [CR_TICKET] = 1, [CR_BRIBE] = 2, [CR_ESCAPE] = 6};
static struct { u8 sure, maybe, none; } A[CR_COUNT]; /* widziała policja, mówi świadek, nikt nie wie */
static int cleanDay;                                 /* poszlaki blakną: ostatni dzień porządków w aktach */

void wyrok_note(int kind, int proof) {
  if (kind < 0 || kind >= CR_COUNT) return;
  u8 *p = proof == WYK_POLICJA ? &A[kind].sure : proof == WYK_SWIADEK ? &A[kind].maybe : &A[kind].none;
  if (*p < 40) (*p)++;
}
static int soft; /* sam podniósł ręce: sędzia to widzi */
void wyrok_soft(void) { soft = 1; }
void wyrok_clear(void) { memset(A, 0, sizeof A); soft = 0; }
void wyrok_evaded(void) { for (int k = 0; k < CR_COUNT; k++) if (k != CR_TICKET) { int s = A[k].sure; A[k].sure = 0; A[k].maybe = (u8)MIN(40, A[k].maybe + s); } }
static float weight(int n, int d) { return n <= 0 ? 0 : d * (1 + (n - 1) * 0.5f); }
static int days_of(float sureK, float maybeK) {
  float s = 0;
  for (int k = 0; k < CR_COUNT; k++) { float a = weight(A[k].sure, DAYS[k]), b = weight(A[k].sure + A[k].maybe, DAYS[k]) - a; s += a * sureK + b * maybeK; }
  if (soft) s *= 0.75f;
  return CLAMP((int)(s + 0.5f), 0, 60);
}
static int open_cases(void) { int n = 0; for (int k = 0; k < CR_COUNT; k++) n += A[k].sure + A[k].maybe; return n; }

/* ---------------------------------------------------------------- mandat */
static struct { int kind, mph, lim, fine, tries; void (*done)(int); } M_;
static const char GL[] = "POSTERUNKOWY, DROGÓWKA";
static void mandat_ask(const char *t);
static void mandat_end(const char *ln) { people_say(GL, ln); if (M_.done) M_.done(1); }
static void mandat_cb(int k) {
  int fame = tycoon_active() ? tycoon_fame() : 0, r = rand() % 100; char b[160];
  if (k == 0) { H.gold -= M_.fine; snprintf(b, sizeof b, "Mandat zapłacony: $%d", M_.fine); ui_toast(b); sfx_play(SFX_CHEST); mandat_end("Pokwitowanie. I proszę zdjąć nogę z gazu."); return; }
  if (k == 1) {
    int c = MAX(3, M_.fine * 2 / 3);
    if (r < 58 + fame / 3) { H.gold -= c; sfx_play(SFX_CHEST); mandat_end("Słońce mnie oślepiło. Niczego nie widziałem."); return; }
    wyrok_note(CR_BRIBE, WYK_SWIADEK); M_.fine = M_.fine * 2; M_.tries |= 1; mandat_ask("Próbuje mnie pan kupić? Przy ludziach? Mandat właśnie urósł dwa razy."); return;
  }
  if (k == 2) {
    if (r < 20 + fame * 7 / 10) { tycoon_script_cmd("respect", "1", 1); mandat_end("Pan Vitale! Nie poznałem. Szerokiej drogi i ukłony dla rodziny."); return; }
    M_.fine = M_.fine * 3 / 2; M_.tries |= 2; mandat_ask("Wiem. Pan od tego mandatu. Dopisuję coś za ton."); return;
  }
  wyrok_note(CR_TICKET, WYK_POLICJA); ui_toast("Niezapłacony mandat trafił do kartoteki");
  mandat_end("Jak pan woli. Takie papierki lubią wracać, zwykle razem z sędzią.");
}
static void mandat_ask(const char *t) {
  static char o0[64], o1[80]; const char *o[4] = {o0, o1, "Wie pan, kim jestem?", "Proszę wypisać. Zapłacę kiedyś."};
  int fame = tycoon_active() ? tycoon_fame() : 0, c = MAX(3, M_.fine * 2 / 3);
  snprintf(o0, sizeof o0, "Płacę. ($%d)", M_.fine); snprintf(o1, sizeof o1, "Na kawę dla pana, bez kwitka. ($%d)", c);
  script_ask("Posterunkowy", human_find("gliniarz"), t, o, (unsigned)(H.gold >= M_.fine) | (unsigned)(H.gold >= c && !(M_.tries & 1)) << 1 | (unsigned)(fame >= 15 && !(M_.tries & 2)) << 2 | 8u, 4, mandat_cb);
}
static void stolen_cb(int k) { (void)k; if (M_.done) M_.done(0); }
void mandat_open(int kind, int mph, int lim, int stolen, void (*done)(int)) {
  char t[240];
  if (stolen) {
    static const char *const o[1] = {"To jakaś pomyłka..."};
    M_.done = done;
    script_ask("Posterunkowy", human_find("gliniarz"), "Chwila. Numery się nie zgadzają. Ten wóz od rana jest na liście skradzionych. Wysiadać, ręce na dach!", o, 1u, 1, stolen_cb); return;
  }
  int unpaid = A[CR_TICKET].sure;
  M_.kind = kind; M_.mph = mph; M_.lim = lim; M_.tries = 0; M_.done = done;
  M_.fine = (kind == CR_SPEED ? 5 + MAX(0, mph - lim) / 3 : kind == CR_RED ? 6 : kind == CR_BUMP ? 12 : 8) + unpaid * 4;
  switch (kind) {
    case CR_SPEED: snprintf(t, sizeof t, "Dzień dobry. Miał pan %d na zegarze, a tu wolno %d. Gdzie się pali?", mph, lim); break;
    case CR_RED: snprintf(t, sizeof t, "Dzień dobry. Tamto światło było czerwone. Jak pomidor. Jak mój nos zimą."); break;
    case CR_BUMP: snprintf(t, sizeof t, "Dzień dobry. Stłuczka na moich oczach. Kto panu dał prawo jazdy, ślepy brat?"); break;
    default: snprintf(t, sizeof t, "Dzień dobry. Chodnik jest do chodzenia, stąd nazwa. Pan po nim jechał."); break;
  }
  if (unpaid) snprintf(t + strlen(t), sizeof t - strlen(t), " W kartotece leży już %d niezapłacon%s.", unpaid, unpaid == 1 ? "y mandat" : unpaid < 5 ? "e mandaty" : "ych mandatów");
  mandat_ask(t);
}

/* ---------------------------------------------------------------- stan sprawy */
enum { WY_NIC, WY_AKT, WY_PRZEWOZ /* przejście na mapę miasta */, WY_KONWOJ, WY_ZASADZKA, WY_WYSIADKA, WY_DO_CELI, WY_CELA, WY_WYJSCIE };
enum { OB_PRZYZNAJE, OB_ADWOKAT, OB_RODZINA, OB_N };
#define MAXMEN 7
static struct {
  int st, sel, plan, hurt;
  float t, amb, ax, az, aang;   /* miejsce zasadzki */
  int car, esc, block[2], men[MAXMEN], nmen, win, chance, haveAmb, lost, arrived;
  int days, served, act;        /* wyrok w dniach, odsiedziane, zajęcie w celi */
  float dayT, dayLen; int asked, skip;
  int wpn[WPN_COUNT], cur;      /* depozyt */
  float clock0;
} Y;
int wyrok_state(void) { return Y.st; }
int wyrok_active(void) { return Y.st != WY_NIC; }
void wyrok_new(void) { memset(&Y, 0, sizeof Y); wyrok_clear(); cleanDay = H.day; }

typedef struct { const char *t; int v; } ChRow;
static int rescue_chance(ChRow *r, int *nr) { /* skąd się bierze szansa: każdy składnik widać na ekranie */
  int fame = tycoon_active() ? tycoon_fame() : 0, str = tycoon_active() ? tycoon_strength() : 0, d = days_of(1, 0.5f), n = 0;
  r[n++] = (ChRow){tycoon_active() ? "Lojalność rodziny" : "Rodzina ledwo cię zna", tycoon_active() ? 12 : 6};
  if (fame) r[n++] = (ChRow){"Reputacja", fame * 42 / 100};
  if (str) r[n++] = (ChRow){"Ludzie i broń", MIN(34, str * 30 / 100)};
  r[n++] = (ChRow){"Eskorta policji", -MIN(24, 4 + d * 3 / 4)};
  int s = 0; for (int i = 0; i < n; i++) s += r[i].v;
  if (nr) *nr = n;
  return CLAMP(s, 3, 93);
}
static int lawyer_cost(void) { return 40 + days_of(1, 0.5f) * 22; }
static int days_plan(int p) { return p == OB_PRZYZNAJE ? days_of(0.75f, 0.35f) : p == OB_ADWOKAT ? days_of(0.55f, 0) : days_of(1, 0.5f); }
static int plan_on(int p) { return p == OB_ADWOKAT ? H.gold >= lawyer_cost() : p == OB_RODZINA ? days_of(1, 0.5f) >= 2 && !Y.hurt : 1; }

static void disarm(void) { Y.cur = H.weapon; for (int w = 0; w < WPN_COUNT; w++) { Y.wpn[w] = H.hasWpn[w]; if (w != WPN_FISTS) H.hasWpn[w] = 0; } H.weapon = WPN_FISTS; }
static void rearm(int ammo) { for (int w = 0; w < WPN_COUNT; w++) if (w != WPN_FISTS) { H.hasWpn[w] = Y.wpn[w] || H.hasWpn[w]; if (!ammo) { H.ammo[w] /= 3; H.clip[w] = 0; } } if (H.hasWpn[Y.cur]) H.weapon = Y.cur; }

void wyrok_start(int stars, int hurt) {
  if (g_free) { game_free(); ui_toast("Wypuszczono cię za kaucją. W trybie zwiedzania nie ma więzienia."); return; }
  if (!open_cases()) wyrok_note(CR_FLEE, WYK_POLICJA);
  memset(&Y, 0, sizeof Y); (void)stars;
  Y.hurt = hurt; Y.car = Y.esc = Y.block[0] = Y.block[1] = -1;
  if (g_autoplay) { /* testy: bez ekranów, ten sam skutek */
    int f = MIN(H.gold, 10 + days_of(1, 0.5f) * 5); H.gold -= f; wyrok_clear(); H.hp = MAX(H.hp, H.mhp * 6 / 10); law_warp_police(); return;
  }
  Y.st = WY_AKT; Y.sel = 0;
  g_fade = 0; ui_toast_clear(); game_set_mode(MODE_COURT); sfx_play(SFX_RELOAD);
}

/* ---------------------------------------------------------------- akt oskarżenia */
#define PX 70.0f
#define PW_ 640.0f
#define OX 756.0f
#define OW 454.0f
static float opt_y(int i) { return 330 + i * 62.0f; }
static void cell_begin(void);
static void choose(void) {
  int p = Y.sel;
  if (!plan_on(p)) { sfx_play(SFX_CANCEL); return; }
  Y.plan = p; Y.days = days_plan(p);
  if (p == OB_ADWOKAT) H.gold -= lawyer_cost();
  Y.chance = p == OB_RODZINA ? rescue_chance((ChRow[8]){{0}}, NULL) : 0;
  Y.win = p == OB_RODZINA && rand() % 100 < Y.chance;
  sfx_play(SFX_OK);
  game_set_mode(MODE_WORLD); disarm();
  g_fade = 255; g_autofade = 0;
  if (Y.days <= 0) { Y.st = WY_WYJSCIE; Y.t = 0; return; }
  if (Y.days >= 2 && !Y.hurt) { Y.st = WY_PRZEWOZ; Y.t = 0; law_warp_police(); }
  else { Y.st = WY_DO_CELI; Y.t = 0; }
}
void wyrok_ui_update(void) {
  int o = Y.sel;
  if (in.pressed[BTN_UP] || in.pressed[BTN_SL]) Y.sel = (Y.sel + OB_N - 1) % OB_N;
  if (in.pressed[BTN_DOWN] || in.pressed[BTN_SR]) Y.sel = (Y.sel + 1) % OB_N;
  int hov = -1;
  for (int i = 0; i < OB_N; i++) if (in.mx >= OX && in.mx < OX + OW && in.my >= opt_y(i) && in.my < opt_y(i) + 54) hov = i;
  if (hov >= 0 && (in.mdx != 0 || in.mdy != 0 || in.click)) Y.sel = hov;
  if (o != Y.sel) sfx_play(SFX_BLIP);
  if (in.pressed[BTN_A] || (in.click && hov >= 0)) choose();
}
static const char *dni(int n) { return n == 1 ? "dzień" : "dni"; }
void wyrok_ui_draw(void) {
  char b[200], ds[48];
  float a = kxu_out(fminf(1, kxu_to(kxu_id("akt", 0), 1, 0, 6))), y0 = 44 + (1 - a) * 40;
  kxu_backdrop(g_uiBackTex, 0.62f, 0xFF1A120C);
  /* karta z maszyny do pisania */
  d2_shadow(PX, y0, PW_, 632, 4, 34, kxu_a(0xD0000000, a));
  d2_rrect_grad(PX, y0, PW_, 632, 3, kxu_a(0xFFF1E7D0, a), kxu_a(0xFFE2D4B6, a));
  for (int k = 0; k < 9; k++) d2_rect(PX + 30, y0 + 212 + k * 40, PW_ - 60, 1, kxu_a(0x30604A30, a));
  d2_rect(PX + 24, y0 + 20, PW_ - 48, 2, kxu_a(0xFF3A2C20, a)); d2_rect(PX + 24, y0 + 24, PW_ - 48, 0.8f, kxu_a(0xFF3A2C20, a));
  u32 ink = kxu_a(0xFF2A201A, a), dim = kxu_a(0xFF6A5844, a), red = kxu_a(0xFFA02A20, a);
  kxu_caps_c(FONT_BOLD, 13, PX + PW_ / 2, y0 + 38, "Stan Illinois · Sąd hrabstwa Cook", 0.22f, dim);
  d2_text_c(FONT_SERIF, 40, PX + PW_ / 2, y0 + 56, "Akt oskarżenia", ink);
  /* zdjęcie z kartoteki */
  d2_rect(PX + 34, y0 + 112, 92, 86, kxu_a(0xFFB8A888, a)); d2_image(human_portrait(human_find("vincenzo")), PX + 38, y0 + 115, 84, 66, 0.08f, 0.06f, 0.92f, 0.72f, kxu_a(0xFFE8D8C0, a));
  d2_rect(PX + 38, y0 + 178, 84, 16, ink); kxu_caps_c(FONT_BOLD, 9, PX + 80, y0 + 180, "CPD 04171", 0.1f, kxu_a(0xFFF1E7D0, a));
  d2_text(FONT_TYPE, 19, PX + 146, y0 + 114, "Vincenzo Vitale", ink);
  snprintf(ds, sizeof ds, "%s", clock_date_text());
  d2_text(FONT_TYPE, 15, PX + 146, y0 + 140, ds, dim);
  int unk = 0; for (int k = 0; k < CR_COUNT; k++) unk += A[k].none;
  if (unk) { snprintf(b, sizeof b, "Bez dowodów, umorzone: %d", unk); d2_text(FONT_TYPE, 15, PX + 146, y0 + 160, b, dim); }
  else d2_text(FONT_TYPE, 15, PX + 146, y0 + 160, Y.hurt ? "Doprowadzony ze szpitala więziennego" : "Zatrzymany na gorącym uczynku", dim);
  kxu_caps(FONT_BOLD, 11, PX + 34, y0 + 206, "Zarzut", 0.14f, dim); kxu_caps(FONT_BOLD, 11, PX + 356, y0 + 206, "Dowód", 0.14f, dim); kxu_caps_r(FONT_BOLD, 11, PX + PW_ - 34, y0 + 206, "Kara", 0.14f, dim);
  int row = 0, more = 0;
  for (int k = 0; k < CR_COUNT; k++) for (int q = 0; q < 2; q++) {
    int n = q ? A[k].maybe : A[k].sure; if (!n) continue;
    if (row >= 8) { more += n; continue; }
    float y = y0 + 226 + row * 40, in_ = kxu_out(CLAMP(kxu_age(kxu_id("akt", 0)) * 3 - row * 0.25f, 0, 1)); row++;
    if (n > 1) snprintf(b, sizeof b, "%s × %d", law_crime_name(k), n); else snprintf(b, sizeof b, "%s", law_crime_name(k));
    if ((u8)b[0] < 128) b[0] = (char)toupper(b[0]); else if (!strncmp(b, "ź", 2)) memcpy(b, "Ź", 2);
    float d = q ? (weight(A[k].sure + n, DAYS[k]) - weight(A[k].sure, DAYS[k])) * 0.5f : weight(n, DAYS[k]);
    d2_text(FONT_TYPE, 18, PX + 34, y, b, kxu_a(ink, in_));
    d2_text(FONT_TYPE, 16, PX + 356, y + 1, q ? "zeznanie świadka" : "widziała policja", kxu_a(q ? dim : red, in_));
    snprintf(b, sizeof b, d < 1 ? "do 1 dnia" : "%.0f %s", d, dni((int)(d + 0.5f))); d2_text_r(FONT_TYPE, 18, PX + PW_ - 34, y, b, kxu_a(ink, in_));
  }
  if (more) { snprintf(b, sizeof b, "oraz %d innych czynów", more); d2_text(FONT_TYPE, 15, PX + 34, y0 + 226 + 8 * 40, b, dim); }
  int full = days_of(1, 0.5f);
  d2_rect(PX + 24, y0 + 576, PW_ - 48, 1.6f, ink);
  d2_text(FONT_TYPE, 17, PX + 34, y0 + 588, "Prokurator żąda:", ink); snprintf(b, sizeof b, full ? "%d %s więzienia" : "grzywny i pouczenia", full, dni(full)); d2_text_r(FONT_TYPE, 22, PX + PW_ - 34, y0 + 584, b, red);
  /* prawa strona: obrona */
  kxu_caps(FONT_BOLD, 13, OX, 78, "Twoja linia obrony", 0.2f, kxu_a(UI_GOLD, a));
  kxu_rule(OX, 104, OW, a);
  static const char *const INFO[OB_N] = {
    "Skrucha skraca wyrok o jedną czwartą, a połowa poszlak idzie do kosza. Jedziesz odsiedzieć swoje.",
    "Mecenas Goldstein. Drogi garnitur, tani tusz. Zeznania świadków znikają, reszta topnieje prawie o połowę.",
    "Dajesz znać rodzinie, którędy pojedzie konwój. Uda się: jesteś wolny, ale szukany. Nie uda się: dłuższa odsiadka i straty w ludziach."};
  char ln[5][256]; int nl = d2_wrap(FONT_SANS, 17, INFO[Y.sel], OW, ln, 5);
  for (int k = 0; k < nl; k++) d2_text_sh(FONT_SANS, 17, OX, 120 + k * 24, ln[k], kxu_a(UI_CREAM, a));
  if (Y.sel == OB_RODZINA) {
    ChRow r[8]; int nr, c = rescue_chance(r, &nr); float y = 206;
    for (int i = 0; i < nr; i++) { snprintf(b, sizeof b, "%+d%%", r[i].v); d2_text_sh(FONT_SANS, 16, OX, y + i * 21, r[i].t, kxu_a(UI_GREY, a)); d2_text_r(FONT_COND, 18, OX + 250, y - 1 + i * 21, b, kxu_a(r[i].v < 0 ? UI_RED : 0xFFB9CF8C, a)); }
    float cx = OX + OW - 66, cy = 246, v = kxu_to(kxu_id("szansa", 0), c / 100.0f, 0, 4);
    d2_circle(cx, cy, 52, kxu_a(0xC0140E0B, a)); d2_arc(cx, cy, 48, 7, 0, 7, kxu_a(0x40D8B26A, a)); d2_arc(cx, cy, 48, 7, 0, 6.2832f * v, kxu_a(c > 60 ? 0xFFB9CF8C : c > 30 ? UI_GOLD : UI_RED, a));
    snprintf(b, sizeof b, "%d%%", c); d2_text_c(FONT_COND, 34, cx, cy - 22, b, kxu_a(UI_CREAM, a)); kxu_caps_c(FONT_BOLD, 9, cx, cy + 16, "szansa", 0.16f, kxu_a(UI_GREY, a));
  }
  for (int i = 0; i < OB_N; i++) {
    static const char *const T[OB_N] = {"Przyznaj się", "Wynajmij adwokata", "Odbicie z konwoju"};
    float y = opt_y(i), s = kxu_to(kxu_id("obrona", i), i == Y.sel, 0, 12); int on = plan_on(i);
    d2_rrect(OX, y, OW, 54, 6, kxu_a(0x9014100D, a)); kxu_select(OX, y, OW, 54, s * a);
    d2_text_sh(FONT_BOLD, 20, OX + 20, y + 7, T[i], kxu_a(!on ? UI_DIM : kxu_mix(UI_CREAM, 0xFFFFE6A8, s), a));
    int d = days_plan(i);
    if (i == OB_ADWOKAT) snprintf(b, sizeof b, H.gold >= lawyer_cost() ? "honorarium $%d" : "honorarium $%d, nie stać cię", lawyer_cost());
    else if (i == OB_RODZINA) snprintf(b, sizeof b, "%s", on ? "wszystko albo nic" : Y.hurt ? "ranny jedzie prosto do celi" : "za krótki wyrok, nie będzie konwoju");
    else snprintf(b, sizeof b, "%s", d ? "spokojna odsiadka" : "pouczenie i do domu");
    d2_text_sh(FONT_SANS, 14, OX + 20, y + 31, b, kxu_a(UI_GREY, a));
    if (i != OB_RODZINA) snprintf(b, sizeof b, "%d %s", d, dni(d)); else snprintf(b, sizeof b, "0 albo %d", d + 4);
    d2_text_r(FONT_COND, 26, OX + OW - 20, y + 11, b, kxu_a(on ? UI_GOLD : UI_DIM, a));
  }
  snprintf(b, sizeof b, "$ %d", H.gold); d2_text_r(FONT_BOLD, 24, UI_W - 70, 34, b, kxu_a(0xFFB9CF8C, a));
  kxu_hints_r(UI_W - 70, UI_H - 48, 16, "W||S|wybór|E|zatwierdź", a);
}

/* ---------------------------------------------------------------- konwój */
static Ent *man(int i) { return Y.men[i] >= 0 && Y.men[i] < W.n ? &W.ents[Y.men[i]] : NULL; }
static int men_alive(void) { int n = 0; for (int i = 0; i < Y.nmen; i++) { Ent *e = man(i); n += e && !e->dead; } return n; }
static int cops_alive(void) { int n = 0; for (int i = 0; i < W.n; i++) n += W.ents[i].cop && W.ents[i].vis && !W.ents[i].dead; return n; }
static void ambush_place(void) { /* prosty odcinek trasy, dość daleko, żeby nie było widać, jak auta stają w poprzek */
  static float pt[160][2]; float tx, tz, run = 0; CarInfo c;
  if (!cars_info(Y.car, &c) || !cars_far_spot(c.x, c.z, 120, 210, &tx, &tz)) return;
  Y.ax = tx; Y.az = tz; Y.haveAmb = 0;
  if (Y.plan != OB_RODZINA) return;
  int n = cars_route(c.x, c.y, c.z, tx, tz, pt, 160);
  for (int i = 1; i < n; i++) {
    float dx = pt[i][0] - pt[i - 1][0], dz = pt[i][1] - pt[i - 1][1], l = sqrtf(dx * dx + dz * dz), m = run + l * 0.5f;
    if (l > 13 && m > 40 && m < 150) {
      float mx = pt[i - 1][0] + dx * 0.55f, mz = pt[i - 1][1] + dz * 0.55f, ux = dx / l, uz = dz / l;
      if (town_level(mx, 0, mz)) { run += l; continue; }
      Y.ax = mx; Y.az = mz; Y.aang = atan2f(-uz, ux); Y.haveAmb = 1;
      Y.block[0] = cars_place(VT_LIMO, 0, mx - uz * 1.25f, mz + ux * 1.25f, Y.aang + PI_F / 2 + 0.18f, 1);
      Y.block[1] = cars_place(VT_SEDAN, 3, mx + uz * 1.45f, mz - ux * 1.45f, Y.aang + PI_F / 2 - 0.2f, 1);
      for (int q = 0; q < 2; q++) if (Y.block[q] >= 0) { cars_set(Y.block[q], 2, 100, 0); cars_ready(Y.block[q]); }
      int fame = tycoon_active() ? tycoon_fame() : 0; Y.nmen = CLAMP(3 + fame / 28, 3, MAXMEN);
      for (int k = 0; k < Y.nmen; k++) { /* za autami, na przemian po obu stronach */
        float s = ((k & 1) ? 1 : -1) * (0.5f + (k / 2) * 0.95f), back = 1.25f + (k % 3) * 0.35f, ex = mx + ux * back - uz * s, ez = mz + uz * back + ux * s;
        for (int q = 0; q < 6 && world_solid_at(ex, ez); q++) { ex += ux * 0.4f; ez += uz * 0.4f; } /* słup albo skrzynia: kawałek dalej za auta */
        Ent *e = world_spawn(k == 1 ? "nico_ally" : "nasz", (int)ex, (int)ez, 1); Y.men[k] = -1;
        if (!e) continue;
        e->x = e->homeX = ex; e->z = e->homeZ = ez; e->ang = atan2f(-ux, -uz); e->state = 2; e->hp = e->maxhp = 70; Y.men[k] = (int)(e - W.ents);
      }
      return;
    }
    run += l;
  }
}
static void convoy_begin(void) {
  float cx, cz, ca; CarInfo c;
  W.trans = 0;
  if (!cars_curb_spot(W.px, W.pz, &cx, &cz, &ca) || (Y.car = cars_place(VT_POLICE, 0, cx, cz, ca, 1)) < 0) { Y.st = WY_DO_CELI; Y.t = 0; return; }
  cars_captive(Y.car); cars_info(Y.car, &c);
  ambush_place();
  Y.esc = cars_mission(VT_POLICE, 0, cx - cosf(ca) * 7, cz + sinf(ca) * 7, Y.ax, Y.az, 0, 1.0f);
  cars_convoy_escort(Y.esc);
  Y.st = WY_KONWOJ; Y.t = 0; W.pitch = 0; W.bannerT = 0;
  people_say("KONWOJENT", Y.days > 12 ? "Joliet czeka, Vitale. Podobno cele tam mają widok na mur." : "Wygodnie z tyłu? To się ciesz, prycza będzie twardsza.");
}
/* po zasadzce: ile traci rodzina */
static void rescue_cost(int win) {
  int dead = Y.nmen - men_alive(); char a[16], b[120];
  if (!tycoon_active()) return;
  snprintf(a, sizeof a, "%d", -dead); tycoon_script_cmd("soldiers", a, -dead);
  tycoon_script_cmd("heat", win ? "10" : "14", 1); tycoon_script_cmd("respect", win ? "6" : "-4", 1);
  if (dead) { snprintf(b, sizeof b, "Rodzina straciła %d %s", dead, dead == 1 ? "człowieka" : "ludzi"); ui_toast(b); }
}
int wyrok_hold_allies(void) { return Y.st == WY_KONWOJ || Y.st == WY_WYSIADKA; }
int wyrok_dmg(const Ent *e, int dmg) { /* wynik jest już rozstrzygnięty: strzelanina prowadzi do niego sama */
  if (Y.st != WY_ZASADZKA) return dmg;
  int good = e->ally ? !Y.win : Y.win;
  if (e->ally && Y.win && men_alive() <= (Y.nmen + 1) / 2) return 0;
  return good ? dmg * 9 / 5 : dmg / 4;
}
static void finish_one(int cops) { /* przeciągająca się walka: kolejny z przegranych pada */
  for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->dead || !e->vis || (cops ? !e->cop : !e->ally)) continue; combat_kill(e); return; }
}
static void ride_update(float dt) {
  CarInfo c; if (!cars_info(Y.car, &c)) { Y.st = WY_DO_CELI; Y.t = 0; return; }
  Y.t += dt;
  if (Y.st == WY_KONWOJ) {
    cars_pilot(Y.ax, Y.az, 1.05f);
    if (Y.haveAmb && W.time % 10 == 0) cars_clear_road(Y.ax, Y.az, 26);
    float d = sqrtf((c.x - Y.ax) * (c.x - Y.ax) + (c.z - Y.az) * (c.z - Y.az));
    if (Y.haveAmb && d < 7.4f) {
      Y.st = WY_ZASADZKA; Y.t = 0; Y.amb = 0; cars_convoy_hold(1); cars_mission_hold(Y.esc, 1); sfx_play(SFX_HORN); gfx_shake(5);
      people_say("KONWOJENT", "Droga zablokowana... To zasadzka! Kryć się!"); return;
    }
    if (!Y.haveAmb && (Y.t > 13 || in.pressed[BTN_A] || in.pressed[BTN_JUMP])) { if (Y.plan == OB_RODZINA) { Y.days += Y.win ? 0 : 4; } Y.st = WY_DO_CELI; Y.t = 0; }
    if (Y.haveAmb && Y.t > 75) { Y.haveAmb = 0; } /* korek nie do przebicia: konwój dojeżdża inną drogą */
    return;
  }
  if (Y.st == WY_ZASADZKA) {
    cars_convoy_hold(1);
    if (Y.t > 1.1f && !Y.asked) { Y.asked = 1; cars_convoy_empty(1); law_guards_out(Y.car, 2); law_guards_out(Y.esc, 2); }
    if (!Y.asked) return;
    int co = cops_alive(), me = men_alive();
    if ((Y.win ? co : me) == 0) {
      rescue_cost(Y.win);
      if (Y.win) { Y.st = WY_WYSIADKA; Y.t = 0; Y.arrived = 0; people_say("CZŁOWIEK RODZINY", "Czysto! Otwieram, szefie."); }
      else { Y.days += 4; people_say("KONWOJENT", "Leżą. Wszyscy. Do Joliet, gazem, zanim przyjadą następni!"); Y.st = WY_DO_CELI; Y.t = -2.2f; }
      return;
    }
    if (Y.t > 8.5f && (Y.amb += dt) > 0.9f) { Y.amb = 0; finish_one(Y.win); }
    return;
  }
  /* WY_WYSIADKA: najbliższy podchodzi do tylnych drzwi */
  Ent *b = NULL; float bd = 1e9f, fx = cosf(c.ang), fz = -sinf(c.ang), dx = c.x - fz * 1.0f - fx * 0.35f, dz = c.z + fx * 1.0f - fz * 0.35f;
  for (int i = 0; i < Y.nmen; i++) { Ent *e = man(i); if (!e || e->dead) continue; float q = (e->x - dx) * (e->x - dx) + (e->z - dz) * (e->z - dz); if (q < bd) { bd = q; b = e; } }
  if (b && !Y.arrived) { if (bd > 0.5f * 0.5f && Y.t < 3.6f) combat_move(b, dx, dz, 2.6f / 60); else { Y.arrived = 1; Y.t = 0; b->moving = 0; b->state = 0; b->ang = atan2f(c.x - b->x, c.z - b->z); sfx_play(SFX_CARDOOR); people_say("CZŁOWIEK RODZINY", "Rodzina nie zapomina. Limuzyna z przodu, kluczyki w środku. W drogę!"); } }
  if (Y.arrived || !b) if (Y.t > 1.2f) { /* wolny */
    cars_convoy_hold(0); cars_captive(-1); cars_mission_hold(Y.esc, 0); cars_remove(Y.esc);
    rearm(1); wyrok_note(CR_ESCAPE, WYK_POLICJA); Y.st = WY_NIC; W.grace = 60;
    H.hp = MAX(H.hp, H.mhp * 6 / 10); W.yaw = atan2f(Y.ax - W.px, Y.az - W.pz);
    law_wanted(3); law_fire(); ui_toast("Jesteś wolny. Zgub pościg, zanim zjadą się posiłki"); sfx_play(SFX_OK);
  }
}

/* ---------------------------------------------------------------- cela */
static void act_cb(int k) { Y.act = k; if (k == 2 && Y.days > 1) Y.days = MAX(1, (int)(Y.days * 0.75f + 0.5f)); Y.dayLen = CLAMP(15.0f / Y.days, 0.45f, 3.6f); Y.dayT = 0; }
static void cell_begin(void) {
  int m = map_find("cela");
  cars_captive(-1);
  if (m < 0) { Y.st = WY_WYJSCIE; Y.t = 0; return; }
  for (int z = 0; z < S.maps[m].h; z++) for (int x = 0; x < S.maps[m].w; x++) { u8 *t = &TL(&S.maps[m], x, z); *t = *t == 'I' ? DR_BARS : *t == 'F' ? DR_GATE : *t == 'B' ? DR_BUNK : *t == 't' ? DR_FILL : *t == '1' ? DR_BASIN : *t; }
  W.trans = 0; world_load_map(m, 6, 2, DIR_DOWN); g_fade = 255; g_autofade = 1;
  W.yaw = 0; W.pitch = -0.02f; W.bannerT = 0; law_clear();
  Y.st = WY_CELA; Y.t = 0; Y.served = 0; Y.asked = 0; Y.act = -1; Y.dayLen = 3; sfx_play(SFX_DOOR);
}
static void cell_update(float dt) {
  Y.t += dt;
  if (!Y.asked && Y.t > 1.1f) {
    static const char *const o[3] = {"Ćwiczę. Pompki, drążek, pompki.", "Zawieram znajomości.", "Siedzę cicho. Za dobre sprawowanie coś utną."}; char t[200];
    Y.asked = 1;
    if (Y.days == 1) snprintf(t, sizeof t, "Jeden dzień? Dłużej czekałem na obiad. Jak chcesz go przesiedzieć?");
    else snprintf(t, sizeof t, Y.days > 14 ? "%d dni... No, to rozgość się. Jak chcesz to przesiedzieć?" : "%d dni? Ja siedzę od czasów Tafta. Jak chcesz to przesiedzieć?", Y.days);
    script_ask("Moe, sąsiad z celi", human_find("menel"), t, o, 7u, 3, act_cb); return;
  }
  if (Y.act < 0 || script_active()) return;
  if (in.pressed[BTN_JUMP]) Y.skip = 1;
  Y.dayT += dt * (Y.skip ? 6 : 1);
  if (Y.dayT < Y.dayLen) return;
  Y.dayT -= Y.dayLen; Y.served++; H.day++;
  if (Y.act == 0 && Y.served % 2 == 0 && H.mhp < 130) { H.mhp++; }
  if (tycoon_active() && Y.act == 1) { if (Y.served % 2 == 0) tycoon_script_cmd("respect", "1", 1); if (Y.served % 4 == 0) tycoon_script_cmd("soldiers", "1", 1); }
  sfx_play(SFX_TICK);
  if (Y.served >= Y.days) { Y.st = WY_WYJSCIE; Y.t = 0; g_autofade = 0; }
}
static void release(void) {
  char b[200]; int d = Y.served, net = tycoon_absence(d);
  rearm(0); wyrok_clear(); cleanDay = H.day;
  H.hp = d ? H.mhp : MAX(H.hp, H.mhp / 2);
  if (!d) { int f = MIN(H.gold, 15 + H.gold / 40); H.gold -= f; clock_sleep_until((H.clock / 60 + 3) % 24); snprintf(b, sizeof b, "Grzywna $%d i pouczenie. Jest %s", f, clock_text()); }
  else { H.clock = 8 * 60 + rand() % 90; snprintf(b, sizeof b, "Wolność po %d %s. Broń z depozytu zwrócona, większość amunicji przepadła", d, d == 1 ? "dniu" : "dniach"); }
  clock_update_env();
  Y.st = WY_NIC; law_clear(); law_warp_police(); g_fade = 255;
  ui_toast(b);
  if (net) { snprintf(b, sizeof b, net > 0 ? "Rodzina zarobiła w tym czasie $%d" : "Interesy pod twoją nieobecność: -$%d", abs(net)); ui_toast(b); }
  if (d) people_say("STRAŻNIK", "Vitale, wychodzisz! Pilnuję ci pryczy, wszyscy tu wracają.");
  autosave_request();
}

void wyrok_update(void) {
  const float dt = 1.0f / 60;
  if (H.day > cleanDay + 2) { cleanDay = H.day; for (int k = 0; k < CR_COUNT; k++) { if (A[k].maybe) A[k].maybe--; A[k].none = 0; } } /* świadkowie zapominają */
  switch (Y.st) {
    case WY_PRZEWOZ: if (!W.trans) convoy_begin(); break;
    case WY_KONWOJ: case WY_ZASADZKA: case WY_WYSIADKA: if (g_fade > 0) g_fade = MAX(0, g_fade - 8); ride_update(dt); break;
    case WY_DO_CELI: Y.t += dt; if (Y.t > 0) g_fade = MIN(255, g_fade + 10); if (g_fade >= 255 && Y.t > 0.4f) cell_begin(); break;
    case WY_CELA: cell_update(dt); break;
    case WY_WYJSCIE: g_fade = MIN(255, g_fade + 10); if (g_fade >= 255) release(); break;
  }
}
/* słońce wędruje przez okienko celi: każdy dzień to jeden przelot smugi */
void wyrok_lights(void) {
  if (Y.st != WY_CELA && Y.st != WY_WYJSCIE) return;
  float k = Y.act < 0 ? 0.35f : fmodf(Y.dayT / fmaxf(0.1f, Y.dayLen), 1), s = fmaxf(0, sinf(k * PI_F));
  r_spot(5.6f + k * 1.8f, 1.42f, 0.75f, (0.5f - k) * 0.9f, -0.75f, 0.75f, 0.72f, 3.2f * s, 2.7f * s, 1.9f * s, 5.0f);
  r_light(6.5f, 1.2f, 2.0f, 0.18f + 0.3f * s, 0.20f + 0.28f * s, 0.26f + 0.24f * s, 3.4f);
}
static void tallies(float x, float y, int n, float a) { /* kreski na murze, piąta w poprzek */
  for (int i = 0; i < n; i++) {
    int g = i / 5, q = i % 5; float X = x + g * 40.0f, w = sinf(i * 12.9898f) * 1.5f;
    if (q < 4) d2_line(X + q * 7, y + w * 0.5f, X + q * 7 + w, y + 24, 2.2f, kxu_a(0xFFE8E0CE, a)); else d2_line(X - 5, y + 20 + w, X + 27, y + 4, 2.2f, kxu_a(0xFFE8E0CE, a));
  }
}
void wyrok_hud(void) {
  char b[96];
  if (Y.st == WY_KONWOJ) {
    kxu_caps(FONT_BOLD, 13, 40, 34, "Konwój", 0.2f, UI_GOLD); snprintf(b, sizeof b, "Wyrok: %d %s", Y.days, dni(Y.days)); d2_text_sh(FONT_SANS, 17, 40, 54, b, UI_CREAM);
    if (Y.plan == OB_RODZINA) { snprintf(b, sizeof b, "Szansa na odbicie: %d%%", Y.chance); d2_text_sh(FONT_SANS, 15, 40, 78, b, UI_GREY); } else if (!Y.haveAmb) kxu_hints(40, UI_H - 48, 15, "E|pomiń przejazd", 0.8f);
  } else if (Y.st == WY_CELA && Y.act >= 0 && !script_active()) {
    int n = MIN(Y.served + 1, Y.days), g = (Y.days + 4) / 5; float w = fmaxf(260, g * 40.0f), x = UI_W / 2 - g * 20.0f + 6;
    kxu_soft(UI_W / 2 - w / 2 - 60, 20, w + 120, 118, 0.8f);
    snprintf(b, sizeof b, "Dzień %d z %d", n, Y.days); d2_text_c(FONT_SERIF, 34, UI_W / 2, 26, b, UI_GOLD);
    tallies(x, 76, Y.served, 1);
    static const char *const T[3] = {"Pompki o świcie, drążek po obiedzie", "Na spacerniaku wszyscy znają już twoje nazwisko", "Cisza, spokój, książka z biblioteki"};
    d2_text_c(FONT_SANS, 16, UI_W / 2, 112, T[CLAMP(Y.act, 0, 2)], UI_CREAM);
    if (!Y.skip) { kxu_soft(UI_W / 2 - 130, UI_H - 60, 260, 36, 0.8f); kxu_hints_c(UI_W / 2, UI_H - 52, 16, "Spacja|prześpij resztę", 1); }
  }
}

/* ---------------------------------------------------------------- zapis i test */
void wyrok_save(FILE *f) { for (int k = 0; k < CR_COUNT; k++) if (A[k].sure || A[k].maybe) fprintf(f, "akta %d %d %d\n", k, A[k].sure, A[k].maybe); }
int wyrok_load_line(const char *line) {
  int k, s, m;
  if (strncmp(line, "akta ", 5)) return 0;
  if (sscanf(line + 5, "%d %d %d", &k, &s, &m) == 3 && k >= 0 && k < CR_COUNT) { A[k].sure = (u8)CLAMP(s, 0, 40); A[k].maybe = (u8)CLAMP(m, 0, 40); }
  cleanDay = H.day;
  return 1;
}
void wyrok_debug(const char *a, const char *b) { /* debug wyrok start|czyn N|win 0/1|stan */
  if (!strcmp(a, "start")) wyrok_start(3, atoi(b));
  else if (!strcmp(a, "czyn")) wyrok_note(atoi(b), WYK_POLICJA);
  else if (!strcmp(a, "swiadek")) wyrok_note(atoi(b), WYK_SWIADEK);
  else if (!strcmp(a, "win")) Y.win = atoi(b);
  else { CarInfo c = {0}; if (Y.car >= 0) cars_info(Y.car, &c); printf("[wyrok] stan %d t %.1f dni %d/%d plan %d szansa %d wygrana %d zasadzka %d (%.0f,%.0f) auto %.1f,%.1f v%.1f ludzie %d/%d gliny %d mapa %s poz %.1f,%.1f gwiazdki %d gotówka %d\n", Y.st, Y.t, Y.served, Y.days, Y.plan, Y.chance, Y.win, Y.haveAmb, Y.ax, Y.az, c.x, c.z, c.speed, men_alive(), Y.nmen, cops_alive(), S.maps[W.map].id, W.px, W.pz, law_stars(), H.gold); if (atoi(b)) for (int i = 0; i < W.n; i++) { Ent *e = &W.ents[i]; if (e->cop || e->ally) printf("   %d %s ally %d cop %d vis %d dead %d hp %d stan %d wpn %d (%.1f,%.1f)\n", i, e->d->sprite, e->ally, e->cop, e->vis, e->dead, e->hp, e->state, e->enemyDef >= 0 ? S.enemies[e->enemyDef].weapon : -1, e->x, e->z); } }
}
