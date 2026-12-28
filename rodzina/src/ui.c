/* Interfejs: menu (mysz + klawiatura), pauza (rodzina/dziennik/zapis/opcje), sklep, ekran tytułowy z żywą
 * sceną 3D, śmierć, zakończenia, powiadomienia. Klocki i animacje: engine/gfx/kx_ui; ekwipunek: ekwipunek.c. */
#include "engine.h"
#include "kx_prof.h"
#include "kx_ui.h"

/* ---------------------------------------------------------------- elementy */
void ui_panel(float x, float y, float w, float h) { kxu_panel(x, y, w, h, 1); }

void ui_button(float x, float y, float w, float h, const char *label, int sel, int en) {
  float k = kxu_to(kxu_id(label, (int)(x * 3 + y * 7)), sel ? 1 : 0, 0, 16);
  d2_corner(D2_CHAMFER);
  d2_rrect(x, y, w, h, 7, kxu_mix(0xB0120E0B, 0xE0541722, k));
  d2_rrect_line(x, y, w, h, 7, 1.2f, kxu_a(UI_GOLD, 0.3f + 0.7f * k));
  d2_corner(D2_ROUND);
  float fs = h * 0.4f;
  d2_text_sh(FONT_BOLD, fs, x + 20 + 8 * k, y + (h - fs) * 0.5f - fs * 0.1f, label, !en ? UI_DIM : kxu_mix(UI_CREAM, 0xFFFBE9BE, k));
}

/* ---------------------------------------------------------------- menu */
void menu_init(Menu *m) { memset(m, 0, sizeof *m); m->lmx = m->lmy = -9999; }
void menu_add(Menu *m, const char *label, int enabled) {
  if (m->n >= 16) return;
  m->items[m->n] = label;
  m->enabled[m->n] = enabled;
  m->n++;
}
static int menu_hit(Menu *m) {
  if (in.mx < 0 || m->rh <= 0) return -1;
  for (int i = 0; i < m->n; i++)
    if (in.mx >= m->dx && in.mx < m->dx + m->dw && in.my >= m->dy + i * m->rh && in.my < m->dy + (i + 1) * m->rh) return i;
  return -1;
}
int menu_input(Menu *m) {
  if (!m->n) return -2;
  if (in.rep[BTN_UP]) { m->cur = (m->cur + m->n - 1) % m->n; sfx_play(SFX_BLIP); }
  if (in.rep[BTN_DOWN]) { m->cur = (m->cur + 1) % m->n; sfx_play(SFX_BLIP); }
  int h = menu_hit(m);
  if (h >= 0 && (in.mx != m->lmx || in.my != m->lmy) && h != m->cur) { m->cur = h; sfx_play(SFX_BLIP); }
  m->lmx = in.mx; m->lmy = in.my;
  if (in.pressed[BTN_A] || (in.click && h >= 0)) {
    if (in.click) m->cur = h;
    if (m->enabled[m->cur]) { sfx_play(SFX_OK); return m->cur; }
    sfx_play(SFX_CANCEL);
  }
  if (in.pressed[BTN_B]) { sfx_play(SFX_CANCEL); return -2; }
  return -1;
}
/* lista bez ramek: pozycje wjeżdżają po kolei, wybrana wysuwa się na winnej wstędze */
void menu_draw(Menu *m, float x, float y, float w) {
  float fs = 21, age = kxu_age(kxu_id("menu", (int)(x * 31 + y * 17) + m->n));
  m->dx = x; m->dy = y; m->dw = w; m->rh = 46;
  for (int i = 0; i < m->n; i++) {
    float e = kxu_out((age - i * 0.045f) / 0.35f), k = kxu_to(kxu_id(m->items[i], (int)(x + y) + i), i == m->cur ? 1 : 0, 0, 15), yy = y + i * m->rh;
    kxu_select(x, yy + 2, w, m->rh - 4, k * e);
    if (k > 0.02f) kxu_diamond(x + 17, yy + m->rh * 0.5f, 5 * k, kxu_a(UI_GOLD, k * e), 1);
    kxu_caps(FONT_BOLD, fs, x + 14 + 20 * k - 26 * (1 - e), yy + m->rh * 0.5f - fs * 0.62f, m->items[i], 0.07f,
             kxu_a(!m->enabled[i] ? UI_DIM : kxu_mix(0xFFD9CDB8, 0xFFFFF1CC, k), e));
  }
}

void ui_cursor(void) {
  if (in.mx < 0 || in.my < 0) return;
  float x = (float)in.mx, y = (float)in.my;
  static const float P[7][2] = {{0, 0}, {0, 19}, {4.6f, 14.8f}, {8.2f, 22.4f}, {11.4f, 21}, {7.9f, 13.6f}, {13.8f, 13.2f}};
  for (int pass = 0; pass < 2; pass++) /* wypełnienie z czworokątów, potem obrys */
    if (!pass) {
      float a[8] = {x, y, x, y + 19, x + 4.6f, y + 14.8f, x + 13.8f, y + 13.2f}, b[8] = {x + 4.6f, y + 14.8f, x + 8.2f, y + 22.4f, x + 11.4f, y + 21, x + 7.9f, y + 13.6f};
      u32 c[4] = {0xFFFFF4DA, 0xFFE8C986, 0xFFE8C986, 0xFFF0DAA6};
      d2_quad(a, c); d2_quad(b, c);
    } else for (int i = 0; i < 7; i++) d2_line(x + P[i][0], y + P[i][1], x + P[(i + 1) % 7][0], y + P[(i + 1) % 7][1], 1.6f, 0xFF1A110A);
}

/* tło menu: rozmyty kadr gry (przygotowuje game.c) */
unsigned g_uiBackTex;
void ui_back(float dark) { kxu_backdrop(g_uiBackTex, dark, 0xFF0C0807); }
/* nagłówek ekranu: tytuł ozdobnym krojem, podtytuł rozstrzelonymi kapitalikami */
void ui_header(float x, float y, const char *title, const char *sub) {
  float e = kxu_out(kxu_age(kxu_id(title, 77)) / 0.4f);
  d2_text_sh(FONT_SERIF, 54, x - 18 * (1 - e), y, title, kxu_a(UI_GOLD, e));
  float w = d2_text_w(FONT_SERIF, 54, title);
  if (sub && sub[0]) kxu_caps(FONT_BOLD, 12, x + 2, y + 68, sub, 0.12f, kxu_a(UI_GREY, e));
  d2_hgrad(x, y + 62, (w + 150) * e, 1.4f, kxu_a(UI_GOLD, e), UI_GOLD & 0xFFFFFF);
}
/* kartka papieru (dziennik, opisy) */
void ui_paper(float x, float y, float w, float h, float a) {
  d2_shadow(x + 4, y + 8, w, h, 2, 22, kxu_a(0xB0000000, a));
  d2_grad(x, y, w, h, kxu_a(0xFFEDE1C6, a), kxu_a(0xFFD8C6A0, a));
  d2_hgrad(x, y, 34, h, kxu_a(0x38483018, a), 0x00483018);
  d2_hgrad(x + w - 26, y, 26, h, 0x00483018, kxu_a(0x24483018, a));
}

/* ---------------------------------------------------------------- powiadomienia: depesze z prawej strony */
#define NTOAST 5
static struct { char s[120]; float x, y; int t; } toast[NTOAST];
static int toastN;
void ui_toast(const char *s) {
  if (g_autoplay) return;
  if (toastN && !strcmp(toast[toastN - 1].s, s) && toast[toastN - 1].t < 200) { toast[toastN - 1].t = 20; return; }
  if (toastN == NTOAST) { memmove(toast, toast + 1, sizeof toast[0] * (NTOAST - 1)); toastN--; }
  snprintf(toast[toastN].s, 120, "%s", s);
  toast[toastN].x = 0; toast[toastN].y = -1; toast[toastN].t = 0;
  toastN++;
}
void ui_toast_clear(void) { toastN = 0; }
int crew_fpp(void), car_player(void);
void ui_toast_draw(void) {
  extern int g_hudOff;
  static int lastF;
  int df = g_frame - lastF;
  lastF = g_frame;
  if (scena_on() || g_hudOff) return; /* w scenie nic nie wyskakuje: poczekają */
  if (df < 0 || df > 12) df = 12;
  float y = g_mode == MODE_WORLD ? fmaxf(car_player() >= 0 && crew_fpp() ? 236 : 128 /* z kabiny: pod lusterkiem */, hud_card_bottom()) : 92;
  for (int i = 0; i < toastN; i++) {
    toast[i].t += df;
    int t = toast[i].t, life = 190 + (int)strlen(toast[i].s) * 2;
    if (t > life + 18) { memmove(toast + i, toast + i + 1, sizeof toast[0] * (toastN - i - 1)); toastN--; i--; continue; }
    float e = t < 18 ? kxu_out(t / 18.0f) : t > life ? 1 - kxu_out((t - life) / 18.0f) : 1;
    char ln[3][256];
    int n = d2_wrap(FONT_SANS, 19, toast[i].s, 330, ln, 3);
    float tw = 0, h = 20 + n * 24;
    for (int k = 0; k < n; k++) tw = fmaxf(tw, d2_text_w(FONT_SANS, 19, ln[k]));
    if (toast[i].y < 0) toast[i].y = y;
    toast[i].y += (y - toast[i].y) * (1 - expf(-0.2f * df));
    float w = tw + 44, x = UI_W - 28 - w + (1 - e) * (w + 60), yy = toast[i].y;
    kxu_chip(x, yy, w, h, e);
    d2_rect(x + w - 4, yy + 6, 2.4f, h - 12, kxu_a(UI_GOLD, e));
    kxu_diamond(x + 15, yy + h * 0.5f, 4, kxu_a(UI_GOLD, e), 1);
    for (int k = 0; k < n; k++) d2_text_sh(FONT_SANS, 19, x + 28, yy + 8 + k * 24, ln[k], kxu_a(UI_CREAM, e));
    y += (h + 8) * e;
  }
}

/* ---------------------------------------------------------------- ustawienia */
int g_quality = 2;
static const char *const QNAMES[4] = {"Niska", "Średnia", "Wysoka", "Ultra"};
static const char *quality_name(void) {
  static char b[48];
  if (!g_cfg.autoq) return QNAMES[g_quality];
  snprintf(b, sizeof b, "Automatyczna (%s)", QNAMES[g_quality]);
  return b;
}
static void quality_step(int d) { /* Automatyczna → Niska → … → Ultra */
  int q = (g_cfg.autoq ? 0 : g_quality + 1) + d;
  q = (q + 5) % 5;
  g_cfg.autoq = q == 0;
  if (q) quality_apply(q - 1);
}
/* raz na klatkę ze światem: w dół natychmiast, w górę dopiero w menu, żeby kompilacja shadera nie szarpnęła w trakcie gry */
void quality_auto(int calm) {
  static int up;
  if (!g_cfg.autoq || !g_render) return;
  int q = r_auto_level(g_quality, 0, 3);
  if (KX_ENV("KX_STAT") && q != g_quality) fprintf(stderr, "jakość: %d -> %d\n", g_quality, q);
  if (q < g_quality) { quality_apply(q); settings_save(); up = 0; }
  else if (q > g_quality) up = 1;
  if (up && calm) { up = 0; quality_apply(g_quality + 1); settings_save(); }
}
void quality_apply(int q) {
  /* Niska: zintegrowane karty (lekki shader, bez cieni, mniejsze tekstury); Średnia: 1024 cienie i mapy normalnych;
   * Wysoka: wszystko poza MSAA; Ultra: MSAA 4x, miękkie cienie, dalsze szczegóły */
  static const struct { int msaa, bloom, scale, lights, fxaa, shadows, ssr, ssao, tier, texLow, people; float detail; } Q[4] = {
    {0, 0,  75,  5, 1, 0, 0, 0, 0, 1, 30, 0.55f},
    {0, 1,  85,  8, 1, 1, 0, 0, 1, 0, 46, 0.80f},
    {0, 1, 100, 12, 1, 2, 1, 1, 2, 0, 64, 1.00f},
    {4, 1, 100, 16, 0, 3, 1, 1, 2, 0, 78, 1.40f}};
  g_quality = q < 0 ? 0 : q > 3 ? 3 : q;
  g_cfg.msaa = Q[g_quality].msaa; g_cfg.bloom = Q[g_quality].bloom; g_cfg.scale = Q[g_quality].scale; g_cfg.maxLights = Q[g_quality].lights;
  g_cfg.fxaa = Q[g_quality].fxaa; g_cfg.shadows = Q[g_quality].shadows; g_cfg.ssr = Q[g_quality].ssr; g_cfg.ssao = Q[g_quality].ssao;
  g_cfg.tier = Q[g_quality].tier; g_cfg.texLow = Q[g_quality].texLow; g_cfg.detail = Q[g_quality].detail;
  g_pedBudget = Q[g_quality].people;
  if (g_render) { r_set_quality_scale(g_cfg.scale); r_resize(g_winW, g_winH); }
}
static void settings_path(char *p, int n) { snprintf(p, n, "%skronix_rodzina_ustawienia.txt", g_data_dir); }
void settings_save(void) {
  if (g_headless) return;
  char p[600];
  settings_path(p, sizeof p);
  FILE *f = fopen(p, "w");
  if (!f) return;
  fprintf(f, "glosnosc %d\nmysz %d\njakosc %d\nfovv %d\nkolysanie %d\ndynres %d\nautojakosc %d\nkabina %d\nsport %d\n", g_volume, g_mouse_sens, g_quality, g_cfg.fov, g_headbob, g_cfg.dynres, g_cfg.autoq, g_carview, g_sport);
  fclose(f);
}
void settings_load(void) {
  char p[600], k[32];
  int v;
  settings_path(p, sizeof p);
  FILE *f = g_headless ? NULL : fopen(p, "r");
  if (!f) { if (g_cfg.autoq) g_quality = 1; quality_apply(g_quality); return; } /* pierwsze uruchomienie: od średniej, ekran tytułowy sprawdzi, na co stać komputer */
  while (fscanf(f, "%31s %d", k, &v) == 2) {
    if (!strcmp(k, "glosnosc")) g_volume = CLAMP(v, 0, 10);
    else if (!strcmp(k, "mysz")) g_mouse_sens = CLAMP(v, 1, 10);
    else if (!strcmp(k, "jakosc")) g_quality = CLAMP(v, 0, 3);
    else if (!strcmp(k, "fovv")) g_cfg.fov = CLAMP(v, 50, 86);
    else if (!strcmp(k, "kolysanie")) g_headbob = CLAMP(v, 0, 2);
    else if (!strcmp(k, "kabina")) g_carview = v ? 1 : 0;
    else if (!strcmp(k, "sport")) g_sport = v ? 1 : 0;
    else if (!strcmp(k, "dynres")) g_cfg.dynres = v ? 1 : 0;
    else if (!strcmp(k, "autojakosc")) g_cfg.autoq = v ? 1 : 0;
  }
  fclose(f);
  quality_apply(g_quality);
}

/* ---------------------------------------------------------------- pauza */
static Menu pm;
static int pSub, pOptCur, pQuestScroll;
enum { PI_BACK, PI_STATUS, PI_INV, PI_JOURNAL, PI_SAVE, PI_OPT, PI_TITLE };
#define NOPTS 10
#define OPT_X 440
#define OPT_Y 142
#define OPT_W 760
#define OPT_H 30

void ui_open_pause(void) {
  menu_init(&pm);
  menu_add(&pm, "Wróć do gry", 1);
  menu_add(&pm, "Rodzina", 1);
  menu_add(&pm, "Ekwipunek", 1);
  menu_add(&pm, "Dziennik", 1);
  menu_add(&pm, "Zapisz grę", !tycoon_mission_active() && !script_active()); /* w misji zapisują punkty kontrolne */
  menu_add(&pm, "Opcje", 1);
  menu_add(&pm, "Menu główne", 1);
  pSub = 0;
  game_set_mode(MODE_MENU);
  sfx_play(SFX_OK);
}
void ui_open_options(void) { ui_open_pause(); pm.cur = PI_OPT; pSub = 3; pOptCur = 0; }

static const int AMMO_PACK[WPN_COUNT] = {0, 14, 8, 50};
/* użycie przedmiotu z ekwipunku; 1 = zużyty */
int ui_use_item(int it) {
  ItemDef *d = &S.items[it];
  if (H.inv[it] <= 0) return 0;
  switch (d->type) {
    case IT_HEAL: case IT_ELIXIR:
      if (H.hp >= H.mhp) { sfx_play(SFX_CANCEL); return 0; }
      H.hp = H.hp + d->power > H.mhp ? H.mhp : H.hp + d->power;
      H.inv[it]--;
      sfx_play(SFX_HEAL);
      return 1;
    case IT_AMMO:
      if (d->power <= 0 || d->power >= WPN_COUNT) return 0;
      H.ammo[d->power] += AMMO_PACK[d->power];
      H.inv[it]--;
      combat_top_up(d->power);
      sfx_play(SFX_RELOAD);
      return 1;
    default: sfx_play(SFX_CANCEL); return 0;
  }
}

static void opt_change(int d) {
  switch (pOptCur) {
    case 0: g_volume = CLAMP(g_volume + d, 0, 10); break;
    case 1: g_mouse_sens = CLAMP(g_mouse_sens + d, 1, 10); break;
    case 2: quality_step(d); break;
    case 3: g_cfg.fov = CLAMP(g_cfg.fov + d * 3, 50, 86); break;
    case 4: g_headbob = CLAMP(g_headbob + d, 0, 2); break;
    case 5: g_carview ^= 1; break;
    case 6: g_sport ^= 1; break;
    case 7: g_cfg.dynres = !g_cfg.dynres; if (!g_cfg.dynres) quality_apply(g_quality); break;
    case 8: g_prof_show = !g_prof_show; break;
    case 9: if (d) g_fullscreen_toggle = 1; break;
  }
  sfx_play(SFX_BLIP);
  settings_save();
}

void ui_pause_update(void) {
  if (pSub == 0) {
    int r = menu_input(&pm);
    if (r == -2 || r == PI_BACK) { game_set_mode(MODE_WORLD); return; }
    if (r == PI_INV) { inv_open(1); return; }
    if (r == PI_JOURNAL) { pSub = 2; pQuestScroll = 0; }
    if (r == PI_SAVE) ui_toast(save_game() ? "Gra zapisana" : "Nie udało się zapisać!");
    if (r == PI_OPT) { pSub = 3; pOptCur = 0; }
    if (r == PI_TITLE) { pSub = 4; }
  } else if (pSub == 2) {
    if (in.pressed[BTN_B] || in.pressed[BTN_A]) { pSub = 0; sfx_play(SFX_PAPER); }
    if (in.rep[BTN_DOWN] || in.pressed[BTN_WNEXT] || in.wheel < 0) pQuestScroll++;
    if ((in.rep[BTN_UP] || in.wheel > 0) && pQuestScroll > 0) pQuestScroll--;
  } else if (pSub == 3) {
    if (in.pressed[BTN_B]) { pSub = 0; sfx_play(SFX_CANCEL); return; }
    if (in.rep[BTN_UP]) { pOptCur = (pOptCur + NOPTS - 1) % NOPTS; sfx_play(SFX_BLIP); }
    if (in.rep[BTN_DOWN]) { pOptCur = (pOptCur + 1) % NOPTS; sfx_play(SFX_BLIP); }
    for (int i = 0; i < NOPTS; i++) { /* mysz: wiersze opcji */
      float y = OPT_Y + i * OPT_H;
      if (in.mx >= OPT_X && in.mx < OPT_X + OPT_W && in.my >= y && in.my < y + OPT_H) {
        if (pOptCur != i) sfx_play(SFX_BLIP);
        pOptCur = i;
        if (in.click) opt_change(in.mx > OPT_X + OPT_W * 0.72f ? 1 : -1);
      }
    }
    if (in.rep[BTN_LEFT]) opt_change(-1);
    if (in.rep[BTN_RIGHT]) opt_change(1);
    if (in.pressed[BTN_A] && pOptCur >= 5) opt_change(1);
  } else if (pSub == 4) {
    if (in.pressed[BTN_B]) { pSub = 0; sfx_play(SFX_CANCEL); }
    if (in.pressed[BTN_A] || in.click) { ui_title_enter(); }
  }
}

/* portret w ramie */
void ui_portrait(unsigned tex, float x, float y, float s, float a) {
  d2_shadow(x, y + 4, s, s, 6, 16, kxu_a(0xA0000000, a));
  d2_corner(D2_STEP);
  d2_rrect_grad(x, y, s, s, 8, kxu_a(0xFF5A3A34, a), kxu_a(0xFF1C1210, a));
  d2_corner(D2_ROUND);
  if (tex) d2_image(tex, x + 3, y + 3, s - 6, s - 6, 0, 1, 1, 0, kxu_a(0xFFFFFFFF, a));
  d2_corner(D2_STEP);
  d2_rrect_line(x, y, s, s, 8, 2, kxu_a(UI_GOLD, a));
  d2_corner(D2_ROUND);
}
static void stat_row(float x, float y, const char *name, const char *val, float v, u32 col) {
  kxu_caps(FONT_BOLD, 13, x, y, name, 0.14f, UI_GREY);
  d2_text_r(FONT_COND, 20, x + 420, y - 6, val, UI_CREAM);
  if (v >= 0) kxu_meter(x, y + 20, 420, 6, kxu_to(kxu_id(name, 5), v, 0, 6), 20, col);
}
static void view_status(float x, float y) {
  char b[200];
  int chief = var_find("SZEF", 0) >= 0 && H.vars[var_find("SZEF", 0)];
  ui_portrait(human_portrait(human_find("vincenzo")), x, y, 230, 1);
  float sx = x + 270;
  d2_text_sh(FONT_SERIF, 38, sx, y - 6, "Vincenzo Vitale", UI_GOLD);
  kxu_caps(FONT_BOLD, 13, sx + 2, y + 44, chief ? "Głowa rodziny Marino" : "Syn zegarmistrza z Taylor Street", 0.16f, UI_GREY);
  snprintf(b, sizeof b, "%d / %d", H.hp, H.mhp);
  stat_row(sx, y + 82, "Zdrowie", b, H.mhp ? (float)H.hp / H.mhp : 0, H.hp < H.mhp * 3 / 10 ? UI_RED : 0xFFC9A05A);
  snprintf(b, sizeof b, "%d", H.armor);
  stat_row(sx, y + 126, "Kamizelka", b, H.armor / 100.0f, UI_BLUE);
  snprintf(b, sizeof b, "$ %d", H.gold);
  stat_row(sx, y + 170, "Gotówka", b, -1, 0);
  snprintf(b, sizeof b, "%ld:%02ld", H.playFrames / 216000, (H.playFrames / 3600) % 60);
  stat_row(sx, y + 200, "Czas gry", b, -1, 0);
  kxu_rule(x, y + 262, 690, 1);
  kxu_caps(FONT_BOLD, 14, x, y + 284, "Jak na ciebie patrzą", 0.18f, UI_GOLD);
  for (int i = 0; i < S.nstats; i++) {
    int v = var_find(S.stats[i].var, 0), val = v >= 0 ? H.vars[v] : 0;
    float ry = y + 318 + (i % 4) * 34, rx = x + (i / 4) * 360, bx = rx + 170, bw = 150, c = bx + bw / 2;
    d2_text_sh(FONT_SANS, 17, rx, ry, S.stats[i].label, UI_CREAM);
    float f = kxu_to(kxu_id(S.stats[i].label, 9), CLAMP(val, -100, 100) / 100.0f, 0, 6) * bw / 2;
    d2_rect(bx, ry + 11, bw, 2, 0x50F3EADA);
    if (f >= 0) d2_rect(c, ry + 8, f, 8, UI_GREEN); else d2_rect(c + f, ry + 8, -f, 8, UI_RED);
    kxu_diamond(c + f, ry + 12, 5, UI_GOLD, 1);
  }
}
/* notes: linie, margines i pismo odręczne; sprawy załatwione są przekreślone */
static void view_journal(float px, float py, float pw, float ph) {
  float age = kxu_age(kxu_id("dziennik", 0)), e = kxu_out(age / 0.35f), x = px + 74, y = py + 74, lh = 29;
  py += 22 * (1 - e);
  ui_paper(px, py, pw, ph, e);
  for (int i = 0; i < (int)((ph - 80) / lh); i++) d2_rect(px + 20, y + 25 + i * lh, pw - 40, 1, kxu_a(0x3A3A5A80, e));
  d2_rect(px + 58, py, 1.4f, ph, kxu_a(0x70B04038, e));
  for (int k = 0; k < 3; k++) { d2_circle(px + 28, py + 60 + k * (ph - 120) / 2, 8, kxu_a(0xFF1A120E, e)); d2_circle(px + 28, py + 61 + k * (ph - 120) / 2, 7, kxu_a(0xFF0C0807, e)); }
  d2_text(FONT_HAND, 38, x, py + 20, "Dziennik", kxu_a(0xFF6A1C22, e));
  d2_text(FONT_HAND, 24, px + pw - 40 - d2_text_w(FONT_HAND, 24, clock_date_text()), py + 32, clock_date_text(), kxu_a(0xFF4A4038, e));
  d2_clip(px + 10, y - 4, pw - 20, ph - 100);
  int line = 0;
  float yy = y;
  for (int pass = 0; pass < 2; pass++)
    for (int i = H.nq - 1; i >= 0; i--) {
      if (H.q[i].done != pass) continue;
      char lines[5][256];
      int n = d2_wrap(FONT_HAND, 25, H.q[i].text, pw - 130, lines, 5);
      for (int k = 0; k < n; k++, line++) {
        if (line < pQuestScroll) continue;
        u32 ink = kxu_a(pass ? 0x90445068 : 0xFF22304E, e);
        if (k == 0) d2_text(FONT_HAND, 25, x - 12, yy, pass ? "" : "–", ink);
        d2_text(FONT_HAND, 25, x + 6, yy, lines[k], ink);
        if (pass) d2_line(x + 2, yy + 17, x + 10 + d2_text_w(FONT_HAND, 25, lines[k]), yy + 15, 1.6f, kxu_a(0xA0445068, e));
        yy += lh;
      }
    }
  d2_noclip();
  if (!H.nq) d2_text(FONT_HAND, 27, x, y, "Na razie pusto. Coś się zaraz wydarzy.", 0xFF44506A);
}
#ifdef __APPLE__ /* gładzik nie ma wygodnego prawego przycisku, a F11 zabiera system */
#define KEY_AIM "PPM||Option"
#define KEY_FULL "Ctrl||Cmd||F"
#else
#define KEY_AIM "PPM"
#define KEY_FULL "F11"
#endif
static const char *const CONTROLS[][2] = {
  {"W||A||S||D|ruch|Shift|bieg|Ctrl|kucanie|Spacja|skok", "LPM|cios / strzał|" KEY_AIM "|garda / celowanie|R|przeładuj|KOL|zmiana broni"},
  {"E|rozmowa, drzwi, auto|H|ulecz się|Tab|ekwipunek|K|Księga Rodziny", "M|plan miasta|N|koniec dnia|C|kamera w aucie|" KEY_FULL "|pełny ekran"},
};
static void view_options(void) {
  static const char *const names[NOPTS] = {"Głośność", "Czułość myszy", "Jakość grafiki", "Pole widzenia", "Kołysanie kamery", "Kamera w aucie (C)", "Tryb jazdy (Shift)", "Dynamiczna rozdzielczość", "Licznik FPS (F3)", "Pełny ekran (F11)"};
  for (int i = 0; i < NOPTS; i++) {
    float ry = OPT_Y + i * OPT_H, k = kxu_to(kxu_id("opcja", i), pSub == 3 && pOptCur == i, 0, 16), cx = OPT_X + OPT_W * 0.72f;
    kxu_select(OPT_X, ry + 1, OPT_W, OPT_H - 2, k);
    d2_text_sh(FONT_SANS, 19, OPT_X + 18 + 8 * k, ry + 6, names[i], kxu_mix(UI_CREAM, 0xFFFFF1CC, k));
    char v[64] = "";
    if (i == 0) snprintf(v, sizeof v, "%d", g_volume);
    if (i == 1) snprintf(v, sizeof v, "%d", g_mouse_sens);
    if (i == 2) snprintf(v, sizeof v, "%s", quality_name());
    if (i == 3) snprintf(v, sizeof v, "%d°", (int)(2 * atanf(tanf(g_cfg.fov * PI_F / 360) * 16 / 9) * 180 / PI_F + 0.5f)); /* pokazujemy kąt w poziomie */
    if (i == 4) snprintf(v, sizeof v, "%s", g_headbob == 0 ? "wyłączone" : g_headbob == 1 ? "słabe" : "normalne");
    if (i == 5) snprintf(v, sizeof v, "%s", g_carview ? "z kabiny" : "zza auta");
    if (i == 6) snprintf(v, sizeof v, "%s", g_sport ? "sport: bez limitu" : "eko: przepisowo");
    if (i == 7) snprintf(v, sizeof v, "%s", g_cfg.dynres ? "włączona" : "wyłączona");
    if (i == 8) snprintf(v, sizeof v, "%s", g_prof_show ? "widoczny" : "ukryty");
    if (i == 9) snprintf(v, sizeof v, "przełącz");
    if (i <= 1) { kxu_meter(cx - 100, ry + 13, 200, 7, (i == 0 ? g_volume : g_mouse_sens) / 10.0f, 10, UI_GOLD); d2_text_r(FONT_COND, 19, OPT_X + OPT_W - 46, ry + 5, v, UI_CREAM); }
    else d2_text_c(FONT_BOLD, 18, cx, ry + 6, v, UI_CREAM);
    d2_text(FONT_SANS, 20, cx - 128, ry + 5, "\xe2\x86\x90", kxu_a(UI_GOLD, 0.35f + 0.65f * k));
    d2_text(FONT_SANS, 20, cx + 110, ry + 5, "\xe2\x86\x92", kxu_a(UI_GOLD, 0.35f + 0.65f * k));
  }
  float y = OPT_Y + NOPTS * OPT_H + 30;
  kxu_rule(OPT_X, y, OPT_W, 1);
  kxu_caps(FONT_BOLD, 14, OPT_X, y + 18, "Sterowanie", 0.18f, UI_GOLD);
  for (int i = 0; i < 4; i++) kxu_hints(OPT_X, y + 56 + i * 31, 14.5f, CONTROLS[i / 2][i % 2], 1);
}

void ui_pause_draw(void) {
  ui_back(0.62f);
  float e = kxu_out(kxu_age(kxu_id("pauza", 0)) / 0.35f);
  d2_hgrad(-400, -200, 760, UI_H + 400, 0xC0080504, 0x00080504);
  ui_header(72, 52, "Pauza", clock_date_text());
  menu_draw(&pm, 58, 168, 290);
  int view = pSub ? pSub : pm.cur == PI_JOURNAL ? 2 : pm.cur == PI_OPT ? 3 : 0;
  float px = 400, py = 84, pw = 820, ph = 566;
  if (view == 2) view_journal(px + 40, py, pw - 80, ph);
  else {
    kxu_panel(px, py, pw, ph, e);
    if (view == 0) view_status(px + 60, py + 48);
    if (view == 3) { kxu_caps(FONT_BOLD, 15, OPT_X, py + 30, "Opcje", 0.2f, UI_GOLD); view_options(); }
    if (view == 4) {
      kxu_fan(px + pw / 2, py + ph + 40, 420, -1.2f, 2.4f, 13, 0x20D8B26A);
      d2_text_c(FONT_SERIF, 38, px + pw / 2, py + 190, "Wrócić do menu głównego?", UI_GOLD);
      d2_text_c(FONT_SANS, 20, px + pw / 2, py + 256, "Niezapisany postęp przepadnie.", UI_CREAM);
      kxu_hints_c(px + pw / 2, py + 330, 18, "E|tak, wracam|Esc|nie, gram dalej", 1);
    }
  }
  char b[64];
  snprintf(b, sizeof b, "%s   \xe2\x80\xa2   $ %d", clock_text(), H.gold);
  d2_text_sh(FONT_COND, 18, 76, UI_H - 62, b, UI_GREY);
  kxu_hints_r(UI_W - 60, UI_H - 38, 15, view == 3 && pSub ? "A||D|zmień|Esc|wróć" : pSub == 2 ? "W||S|przewiń|Esc|wróć" : "E|wybierz|Esc|wróć do gry", 1);
}

/* ---------------------------------------------------------------- sklep */
static int shopIds[MAX_ARGS], shopN, shopCur;
static char shopTitle[48];
void ui_shop_title(const char *t) { snprintf(shopTitle, sizeof shopTitle, "%s", t); }
/* sklepy uliczne: szyld witryny (SIGN_TEXT) → nazwa i asortyment */
static const struct { int sign; const char *name, *map; const char *items[8]; } SHOPS[] = {
  {0, "Piekarnia", "s_piekarnia", {"chleb", "kawa"}},
  {1, "Delikatesy", "s_delikatesy", {"kanapka", "chleb", "kawa", "whisky"}},
  {3, "Lombard", "s_lombard", {"naboje_p", "naboje_s", "naboje_t", "kamizelka", "pistolet", "strzelba", "wytrychy"}},
  {6, "Trafika", "s_trafika", {"kawa", "whisky"}},
  {7, "Apteka", "s_apteka", {"usl_lekarz", "bandaz", "apteczka"}},
  {9, "Pub", "s_pub", {"whisky", "kanapka"}},
  {10, "Restauracja hotelu Lexington", "s_restauracja", {"kawa"}},
  {12, "Sklep spożywczy", "s_delikatesy", {"chleb", "kanapka", "kawa"}},
  {13, "Bar chop suey", "s_chopsuey", {"ryz", "herbata"}},
  {14, "Herbaciarnia", "s_herbaciarnia", {"herbata", "ryz"}},
  {15, "Narzędzia i broń Gina", "s_lombard", {"narzedzia", "kanister", "wytrychy", "lom", "naboje_p", "naboje_s", "kamizelka"}},
  {30, "Stacja benzynowa", "s_stacja", {"kanister", "narzedzia", "kawa", "kanapka"}},
};
const char *shop_interior(int sign) {
  for (int i = 0; i < (int)(sizeof SHOPS / sizeof SHOPS[0]); i++) if (SHOPS[i].sign == sign) return SHOPS[i].map;
  return NULL;
}
const char *shop_name(int sign) {
  for (int i = 0; i < (int)(sizeof SHOPS / sizeof SHOPS[0]); i++) if (SHOPS[i].sign == sign) return SHOPS[i].name;
  return NULL;
}
int shop_open_sign(int sign) {
  for (int i = 0; i < (int)(sizeof SHOPS / sizeof SHOPS[0]); i++) {
    if (SHOPS[i].sign != sign) continue;
    int n = 0;
    while (n < 8 && SHOPS[i].items[n]) n++;
    ui_open_shop((const char **)SHOPS[i].items, n);
    snprintf(shopTitle, sizeof shopTitle, "%s", SHOPS[i].name);
    return 1;
  }
  return 0;
}
/* H: najlepiej dobrany środek leczniczy z ekwipunku (najmniejszy, który pokryje braki) */
int ui_quick_heal(void) {
  if (H.hp >= H.mhp) { ui_toast("Zdrowie pełne"); return 0; }
  int miss = H.mhp - H.hp, best = -1;
  for (int i = 0; i < S.nitems; i++) {
    ItemDef *d = &S.items[i];
    if (!H.inv[i] || d->type != IT_HEAL) continue;
    if (best < 0) { best = i; continue; }
    int bp = S.items[best].power;
    if ((d->power >= miss && (bp < miss || d->power < bp)) || (bp < miss && d->power > bp)) best = i;
  }
  if (best < 0) { ui_toast("Nie masz nic do leczenia — apteka, piekarnia, pub"); sfx_play(SFX_CANCEL); return 0; }
  int before = H.hp;
  H.hp = H.hp + S.items[best].power > H.mhp ? H.mhp : H.hp + S.items[best].power;
  H.inv[best]--;
  sfx_play(SFX_HEAL);
  char b[96];
  snprintf(b, sizeof b, "%s  +%d", S.items[best].name, H.hp - before);
  ui_toast(b);
  return 1;
}
int heal_items_count(void) {
  int n = 0;
  for (int i = 0; i < S.nitems; i++) if (S.items[i].type == IT_HEAL) n += H.inv[i];
  return n;
}
void ui_open_shop(const char **ids, int n) {
  shopTitle[0] = 0;
  if (S.maps[W.map].interior) snprintf(shopTitle, sizeof shopTitle, "%s", S.maps[W.map].name);
  shopN = 0;
  for (int i = 0; i < n && shopN < MAX_ARGS; i++) {
    int it = item_find(ids[i]);
    if (it >= 0) shopIds[shopN++] = it;
  }
  shopCur = 0;
  game_set_mode(MODE_SHOP);
}
static void shop_buy(void) {
  ItemDef *d = &S.items[shopIds[shopCur]];
  if (!strncmp(d->id, "usl_", 4)) { /* usługa na miejscu (np. opatrzenie ran) */
    if (H.gold < d->price || H.hp >= H.mhp) { sfx_play(SFX_CANCEL); return; }
    H.hp = H.hp + d->power > H.mhp ? H.mhp : H.hp + d->power;
    H.gold -= d->price;
    sfx_play(SFX_HEAL);
    return;
  }
  if (H.gold >= d->price) {
    if (d->type == IT_WEAPON && H.hasWpn[d->power]) { H.ammo[d->power] += AMMO_PACK[d->power]; }
    else if (d->type == IT_WEAPON) { H.hasWpn[d->power] = 1; H.ammo[d->power] += AMMO_PACK[d->power]; H.weapon = d->power; combat_top_up(d->power); }
    else if (d->type == IT_ARMOR) { if (H.armor >= 100) { sfx_play(SFX_CANCEL); return; } H.armor = H.armor + d->power > 100 ? 100 : H.armor + d->power; }
    else H.inv[shopIds[shopCur]]++;
    H.gold -= d->price;
    sfx_play(SFX_CHEST);
  } else sfx_play(SFX_CANCEL);
}
#define SH_COLS 5
#define SH_W 164
#define SH_H 186
static float shop_y0(void) { int rows = (shopN + SH_COLS - 1) / SH_COLS; return rows > 1 ? 168 : 216; }
static void shop_card(int i, float *x, float *y) {
  int rows = (shopN + SH_COLS - 1) / SH_COLS, r = i / SH_COLS, n = r < rows - 1 ? SH_COLS : shopN - r * SH_COLS;
  *x = UI_W / 2 - n * SH_W * 0.5f + (i % SH_COLS) * SH_W;
  *y = shop_y0() + r * SH_H;
}
void ui_shop_update(void) {
  if (g_autoplay || in.pressed[BTN_B] || !shopN) { game_set_mode(MODE_WORLD); sfx_play(SFX_CANCEL); return; }
  int c = shopCur;
  if (in.rep[BTN_LEFT]) c = (c + shopN - 1) % shopN;
  if (in.rep[BTN_RIGHT]) c = (c + 1) % shopN;
  if (in.rep[BTN_UP] && c >= SH_COLS) c -= SH_COLS;
  if (in.rep[BTN_DOWN] && c + SH_COLS < shopN) c += SH_COLS;
  if (in.rep[BTN_UP] && shopN <= SH_COLS) c = (c + shopN - 1) % shopN;
  if (in.rep[BTN_DOWN] && shopN <= SH_COLS) c = (c + 1) % shopN;
  int hit = 0;
  static int lx, ly;
  for (int i = 0; i < shopN; i++) {
    float x, y;
    shop_card(i, &x, &y);
    if (in.mx >= x && in.mx < x + SH_W && in.my >= y && in.my < y + SH_H) { hit = 1; if (in.mx != lx || in.my != ly || in.click) c = i; }
  }
  lx = in.mx; ly = in.my;
  if (c != shopCur) { shopCur = c; sfx_play(SFX_BLIP); }
  if (in.pressed[BTN_A] || (in.click && hit)) shop_buy();
}
void ui_shop_draw(void) {
  ui_back(0.55f);
  char b[96];
  ui_header(72, 44, shopTitle[0] ? shopTitle : "Co podać?", "Co dla ciebie?");
  static float gold; /* licznik gotówki dojeżdża do nowej kwoty */
  gold = kxu_to(kxu_id("kasa", 0), (float)H.gold, (float)H.gold, 9);
  snprintf(b, sizeof b, "$ %d", (int)(gold + 0.5f));
  d2_text_r(FONT_COND, 34, UI_W - 72, 52, b, 0xFFF3E2B4);
  snprintf(b, sizeof b, "Zdrowie %d/%d", H.hp, H.mhp);
  kxu_caps_r(FONT_BOLD, 13, UI_W - 72, 100, b, 0.12f, H.hp < H.mhp / 2 ? UI_RED : UI_GREY);
  for (int i = 0; i < shopN; i++) {
    ItemDef *d = &S.items[shopIds[i]];
    float x, y, k = kxu_to(kxu_id("towar", i), i == shopCur, 0, 14), e = kxu_out((kxu_age(kxu_id("towar", 100 + i)) - i * 0.04f) / 0.35f);
    int can = H.gold >= d->price;
    shop_card(i, &x, &y);
    x += 7; y += 7 + 24 * (1 - e) - 6 * k;
    float w = SH_W - 14, h = SH_H - 14;
    d2_shadow(x, y + 6 + 6 * k, w, h, 6, 14 + 8 * k, kxu_a(0xA0000000, e));
    d2_corner(D2_CHAMFER);
    d2_rrect_grad(x, y, w, h, 10, kxu_a(kxu_mix(0xF0241B15, 0xF04A1A20, k), e), kxu_a(kxu_mix(0xF0130E0B, 0xF01E0D0E, k), e));
    d2_rrect_line(x, y, w, h, 10, 1.4f, kxu_a(UI_GOLD, e * (0.28f + 0.72f * k)));
    d2_corner(D2_ROUND);
    float is = 104 + 10 * k;
    icon_draw_item(shopIds[i], x + w * 0.5f, y + 62, is, e * (can ? 1 : 0.45f));
    char ln[2][256];
    int n = d2_wrap(FONT_SANS, 15, d->name, w - 14, ln, 2);
    for (int q = 0; q < n; q++) d2_text_c(FONT_SANS, 15, x + w * 0.5f, y + (n > 1 ? 109 : 118) + q * 17, ln[q], kxu_a(can ? UI_CREAM : UI_DIM, e));
    snprintf(b, sizeof b, "$ %d", d->price);
    d2_text_c(FONT_COND, 19, x + w * 0.5f, y + h - 27, b, kxu_a(can ? 0xFFF0D595 : UI_RED, e));
  }
  ItemDef *d = &S.items[shopIds[shopCur]];
  float dy = shop_y0() + ((shopN + SH_COLS - 1) / SH_COLS) * SH_H + 24;
  char ln[2][256];
  int n = d2_wrap(FONT_SANS, 19, d->desc, 700, ln, 2);
  kxu_rule(UI_W / 2 - 260, dy, 520, 1);
  for (int k = 0; k < n; k++) d2_text_c(FONT_SANS, 19, UI_W / 2, dy + 14 + k * 25, ln[k], UI_CREAM);
  if (!strncmp(d->id, "usl_", 4)) snprintf(b, sizeof b, "usługa na miejscu");
  else if (d->type == IT_WEAPON) snprintf(b, sizeof b, H.hasWpn[d->power] ? "masz już tę broń: dostaniesz amunicję" : "nowa broń");
  else if (d->type == IT_ARMOR) snprintf(b, sizeof b, "stan kamizelki: %d", H.armor);
  else snprintf(b, sizeof b, "masz przy sobie: %d", H.inv[shopIds[shopCur]]);
  kxu_caps_c(FONT_BOLD, 13, UI_W / 2, dy + 20 + n * 25, b, 0.14f, UI_GREY);
  kxu_hints_c(UI_W / 2, UI_H - 36, 16, "E|kup|LPM|kup|Esc|wyjdź", 1);
}

/* ---------------------------------------------------------------- tytuł */
static Menu tm;
static int titleT;
static int titleMap = -1, titleReg = -1;
void ui_title_enter(void) {
  menu_init(&tm);
  menu_add(&tm, "Nowa gra", 1);
  menu_add(&tm, "Kontynuuj", save_exists());
  menu_add(&tm, "Zwiedzaj nowe Chicago", map_find("chicago") >= 0);
  menu_add(&tm, "Opcje: jakość grafiki", 1);
  menu_add(&tm, "Pełny ekran", 1);
  menu_add(&tm, "Wyjście", 1);
  if (save_exists()) tm.cur = 1;
  titleT = 0;
  script_stop();
  titleReg = region_find("italia");
  titleMap = titleReg >= 0 ? S.regions[titleReg].map : map_find(S.startMap);
  if (titleMap >= 0) world_load_map(titleMap, titleReg >= 0 ? S.regions[titleReg].x + 1 : 1, titleReg >= 0 ? S.regions[titleReg].y + 5 : 5, DIR_RIGHT);
  W.bannerT = 0;
  game_set_mode(MODE_TITLE);
  music_play("tytul");
  audio_ambience(AMB_STREET, 1.0f, 0);
}
void ui_title_update(void) {
  titleT++;
  for (int i = 0; i < W.n; i++) W.ents[i].animT += 1.0f / 60.0f;
  /* kamera dryfuje wzdłuż ulicy */
  MapDef *m = titleMap >= 0 ? &S.maps[titleMap] : NULL;
  if (m) {
    float t = titleT / 60.0f;
    int rx = 0, rz = 0, rw = m->w, rh = m->h;
    if (titleReg >= 0) { Region *g = &S.regions[titleReg]; rx = g->x; rz = g->y; rw = g->w; rh = g->h; }
    float len = rw - 6.0f;
    float u = fmodf(t * 0.35f, len * 2);
    if (u > len) u = len * 2 - u;
    W.ppx = W.px; W.ppz = W.pz; W.pbob = W.bob = 0;
    W.px = rx + 3 + u;
    W.pz = rz + rh * 0.5f + sinf(t * 0.2f) * 0.6f;
    W.yaw = 1.5708f + sinf(t * 0.13f) * 0.5f;
    W.pitch = 0.08f + sinf(t * 0.17f) * 0.05f;
  }
  int r = menu_input(&tm);
  if (r == 0) {
    hero_new();
    combat_init();
    tycoon_init();
    int mm = map_find(S.startMap);
    world_load_map(mm, S.startX, S.startY, S.startDir);
    game_set_mode(MODE_WORLD);
    g_fade = 255;
    g_autofade = S.startScript[0] ? 0 : 1;
    if (S.startScript[0]) script_start(script_find(S.startScript), NULL);
  } else if (r == 1) {
    if (load_game()) { world_retry(40); if (g_mode != MODE_TYCOON) game_set_mode(MODE_WORLD); g_fade = 255; }
    else ui_toast("Nie udało się wczytać zapisu.");
  } else if (r == 2) game_free();
  else if (r == 3) { quality_step(1); settings_save(); }
  else if (r == 4) g_fullscreen_toggle = 1;
  else if (r == 5) g_quit = 1;
}

void ui_title_draw(void) {
  float a = kxu_out(titleT / 80.0f);
  d2_hgrad(-400, -200, 1200, UI_H + 400, 0xE6070403, 0x00070403);
  d2_grad(-400, UI_H - 260, UI_W + 800, 460, 0x00000000, 0xD0000000);
  kxu_fan(300, 246, 620 * a, -1.45f, 2.9f, 19, kxu_a(0x26D8B26A, a));
  d2_arc(300, 246, 250 * a, 1.2f, -PI_F / 2, PI_F, kxu_a(0x50D8B26A, a));
  d2_arc(300, 246, 262 * a, 2.4f, -PI_F / 2, PI_F, kxu_a(0x38D8B26A, a));
  d2_rect(-100, 246, 800, 90, 0x00000000);
  d2_text(FONT_SERIF, 124, 80, 92, "KroniX", kxu_a(0xC0000000, a));
  d2_text(FONT_SERIF, 124, 76, 86, "KroniX", kxu_a(0xFFE4BE74, a));
  d2_hgrad(78, 236, 470 * a, 2, kxu_a(UI_GOLD, a), 0x00D8B26A);
  kxu_caps(FONT_BOLD, 34, 80, 248, "Rodzina", 0.62f, kxu_a(0xFFF3EADA, a));
  kxu_caps(FONT_BOLD, 13, 82, 298, "Chicago, Illinois  \xe2\x80\xa2  1932", 0.24f, kxu_a(UI_GREY, a));
  menu_draw(&tm, 66, 356, 330);
  char q[64];
  snprintf(q, sizeof q, "Grafika: %s", quality_name());
  kxu_caps(FONT_BOLD, 12, 82, UI_H - 46, q, 0.14f, UI_DIM);
  kxu_hints_r(UI_W - 48, UI_H - 38, 15, "W||S|ruch|E|wybierz", a);
}

/* ---------------------------------------------------------------- śmierć */
static Menu gm;
static int goT;
void ui_gameover_update(void) {
  if (goT == 0) {
    menu_init(&gm);
    menu_add(&gm, mission_fail_text() || g_free ? "Spróbuj jeszcze raz" : "Wróć do ostatniego zapisu", g_free || save_exists());
    menu_add(&gm, "Menu główne", 1);
    if (!save_exists() && !g_free) gm.cur = 1;
    music_play("-");
  }
  goT++;
  if (goT < 60) return;
  int r = menu_input(&gm);
  if (r >= 0) mission_fail_clear();
  if (r == 0 && g_free) { goT = 0; game_free(); }
  else if (r == 0) { goT = 0; if (load_game()) { world_retry(70); if (g_mode != MODE_TYCOON) game_set_mode(MODE_WORLD); g_fade = 255; } }
  else if (r == 1) { goT = 0; ui_title_enter(); }
}
void ui_gameover_draw(void) {
  float a = goT / 60.0f, t = kxu_out((goT - 20) / 50.0f);
  ui_back(0.35f + 0.5f * CLAMP(a, 0, 1));
  d2_rect(-400, -200, UI_W + 800, UI_H + 400, kxu_a(0xFF3A060A, 0.45f * CLAMP(a, 0, 1)));
  if (goT > 20) {
    const char *h = mission_fail_text() ? "Misja nieudana" : "Nie żyjesz";
    d2_track(0.05f * (1 - t));
    d2_text_c(FONT_SERIF, 92, UI_W / 2, 168, h, kxu_a(0xFFE9D7B4, t));
    d2_track(0);
    kxu_rule(UI_W / 2 - 300 * t, 290, 600 * t, t);
    d2_text_c(FONT_SANS, 22, UI_W / 2, 312, mission_fail_text() ? mission_fail_text() : "W tym mieście drugiej szansy nie ma. Prawie.", kxu_a(UI_CREAM, t));
  }
  if (goT >= 60) menu_draw(&gm, UI_W / 2 - 190, 410, 380);
}

/* ---------------------------------------------------------------- zakończenie */
static char endTitle[80];
static char endText[2400];
static char endLines[48][256];
static int endN, endT;
void ui_ending_start(const char *title, const char *text) {
  snprintf(endTitle, sizeof endTitle, "%s", title);
  snprintf(endText, sizeof endText, "%s", text);
  endN = g_render ? d2_wrap(FONT_SANS, 24, text, 820, endLines, 48) : 1;
  endT = 0;
  game_set_mode(MODE_ENDING);
  music_play("koniec");
  audio_ambience(AMB_NONE, 0.4f, 1);
  H.vars[var_find("_UKONCZONO", 1)] = 1;
  if (g_autoplay) printf("[test] zakończenie: %s\n", title);
}
void ui_ending_update(void) {
  endT++;
  int total = 90 + endN * 50 + 200;
  if (g_autoplay && endT > 10) { ui_title_enter(); return; }
  if (endT > 120 && in.held[BTN_A]) endT += 3;
  if (endT > total && (in.pressed[BTN_A] || in.click)) ui_title_enter();
}
void ui_ending_draw(void) {
  d2_rect(-400, -200, UI_W + 800, UI_H + 400, 0xFF080504);
  float a = kxu_out(endT / 70.0f);
  kxu_fan(UI_W / 2, UI_H + 60, 760 * a, -1.3f, 2.6f, 21, kxu_a(0x16D8B26A, a));
  d2_text_c(FONT_SERIF, 60, UI_W / 2, 48, endTitle, kxu_a(UI_GOLD, a));
  kxu_rule(UI_W / 2 - 320 * a, 142, 640 * a, a);
  int shown = (endT - 60) / 50;
  if (shown >= endN) shown = endN - 1;
  float y0 = 180, maxY = UI_H - 120;
  if (y0 + shown * 34 > maxY) y0 -= y0 + shown * 34 - maxY;
  for (int i = 0; i < endN && i <= shown; i++) {
    float y = y0 + i * 34;
    if (y < 158) continue;
    float la = i == shown ? kxu_out(((endT - 60) % 50) / 42.0f) : 1;
    d2_text_sh(FONT_SANS, 24, 230, y, endLines[i], kxu_a(UI_CREAM, la * (y < 190 ? (y - 158) / 32 : 1)));
  }
  int total = 90 + endN * 50;
  if (endT > total + 200) kxu_hints_c(UI_W / 2, UI_H - 44, 16, "E|menu główne", 1);
}
