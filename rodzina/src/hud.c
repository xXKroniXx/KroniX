/* HUD: okrągły plan okolicy z pierścieniami zdrowia i kamizelki, broń, licznik kasy, cel, podpowiedzi, nazwa miejsca.
 * Wszystko pojawia się wtedy, gdy jest potrzebne, i samo znika, żeby nie zasłaniać miasta. */
#include "engine.h"
#include "kx_ui.h"

#define MX 116.0f
#define MY (UI_H - 118.0f)
#define MR 80.0f
#define TS 8.6f

static float ca, sa;
static void blip_xy(float x, float z, float *sx, float *sy, int clampEdge) {
  float wx = x - W.px, wz = z - W.pz;
  *sx = -(wx * ca - wz * sa) * TS; *sy = -(wx * sa + wz * ca) * TS;
  float l = sqrtf(*sx * *sx + *sy * *sy), lim = MR - 9;
  if (clampEdge && l > lim) { *sx *= lim / l; *sy *= lim / l; }
}
static void pin(float x, float z, float r, u32 col) {
  float sx, sy;
  blip_xy(x, z, &sx, &sy, 1);
  d2_circle(MX + sx, MY + sy, r + 2, 0xC0140D09); d2_circle(MX + sx, MY + sy, r, col);
}
static void minimap(float al) {
  MapDef *m = &S.maps[W.map];
  ca = cosf(W.yaw); sa = sinf(W.yaw);
  d2_shadow(MX - MR, MY - MR, MR * 2, MR * 2, MR, 16, kxu_a(0xA0000000, al));
  d2_circle(MX, MY, MR, kxu_a(0xF01B1613, al));
  d2_clip_circle(MX, MY, MR - 1);
  int R = (int)(MR / TS) + 2;
  float hx = -ca * TS * 0.5f, hy = -sa * TS * 0.5f, lim2 = (MR + TS) * (MR + TS);
  for (int dz = -R; dz <= R; dz++)
    for (int dx = -R; dx <= R; dx++) {
      int tx = (int)floorf(W.px) + dx, tz = (int)floorf(W.pz) + dz;
      if (tx < 0 || tz < 0 || tx >= m->w || tz >= m->h) continue;
      int c = m->tiles[tz][tx];
      u32 col;
      if (m->city) col = minimap_city_col(c, tx, tz);
      else if (c == '~') col = 0xFF23404E;
      else if (tile_solid(c) && tile_prop_height(c) > 2) col = c == 'D' ? 0xFFB8903A : 0xFF2C2521;
      else if (tile_solid(c)) col = 0xFF53473C;
      else if (c == ',') col = 0xFF756A5B;
      else if (c == '.' || c == '-' || c == '|') col = 0xFF48413A;
      else col = 0xFF665746;
      float wx = tx + 0.5f - W.px, wz = tz + 0.5f - W.pz, px = -(wx * ca - wz * sa) * TS, py = -(wx * sa + wz * ca) * TS; /* góra = kierunek patrzenia */
      if (px * px + py * py > lim2) continue;
      d2_line(MX + px - hx, MY + py - hy, MX + px + hx, MY + py + hy, TS + 1.2f, col);
    }
  if (m->city) { /* trasa po ulicach do celu (albo do własnego znacznika) */
    static float rt[64][2], lastX, lastZ;
    static int nrt, rtT;
    float tx, tz;
    int has = world_marker_pos(&tx, &tz);
    if (!has && W.way) { tx = W.wayX; tz = W.wayZ; has = 1; }
    if (!has || (tx - W.px) * (tx - W.px) + (tz - W.pz) * (tz - W.pz) < 14 * 14) nrt = 0;
    else if (W.time - rtT > 30 || W.time < rtT || fabsf(tx - lastX) + fabsf(tz - lastZ) > 3) { rtT = W.time; lastX = tx; lastZ = tz; nrt = cars_route(W.px, W.gy, W.pz, tx, tz, rt, 64); }
    for (int i = 0; i + 1 < nrt; i++) {
      float q[4];
      for (int k = 0; k < 2; k++) blip_xy(rt[i + k][0], rt[i + k][1], &q[k * 2], &q[k * 2 + 1], 0);
      /* odcinek przycięty do okolicy kadru, żeby nie rysować kilometrów poza nim */
      float dx = q[2] - q[0], dy = q[3] - q[1], len = sqrtf(dx * dx + dy * dy);
      if (len < 0.5f) continue;
      float m0 = -(q[0] * dx + q[1] * dy) / (len * len), hw = 130 / len, a = fmaxf(0, m0 - hw), b = fminf(1, m0 + hw);
      if (a < b) d2_line(MX + q[0] + dx * a, MY + q[1] + dy * a, MX + q[0] + dx * b, MY + q[1] + dy * b, 4, 0xE0E2A23C);
    }
  }
  for (int i = 0; i < W.n; i++) {
    Ent *e = &W.ents[i];
    if (!e->vis || e->d->type == ENT_EVENT || e->spawnT > 0 || e->dead || e->d->type == ENT_WARP) continue;
    float sx, sy;
    blip_xy(e->x, e->z, &sx, &sy, 0);
    if (sx * sx + sy * sy > MR * MR) continue;
    d2_circle(MX + sx, MY + sy, e->hostile ? 4.6f : 3.6f, 0xB0140D09);
    d2_circle(MX + sx, MY + sy, e->hostile ? 3.6f : 2.6f, e->hostile ? UI_RED : e->ally ? UI_GREEN : e->d->type == ENT_OBJ ? UI_GOLD : 0xFFF3EADA);
  }
  if (m->city) {
    float lx, lz, nd = 1e9f; int low = car_low_fuel(), ni = -1;
    if (low) for (int i = 0; town_place(i, DK_GASSTATION, &lx, &lz); i++) { float d = (lx - W.px) * (lx - W.px) + (lz - W.pz) * (lz - W.pz); if (d < nd) { nd = d; ni = i; } }
    for (int q = 0; q < 2; q++) for (int i = 0; town_place(i, q ? DK_PARKROW : DK_GASSTATION, &lx, &lz); i++) { /* stacje i parkingi; przy pustym baku stacja trzyma się krawędzi */
      int ed; float sx, sy, d = (lx - W.px) * (lx - W.px) + (lz - W.pz) * (lz - W.pz); ed = !q && i == ni; if (d > 40 * 40 && !ed) continue;
      blip_xy(lx, lz, &sx, &sy, ed); if (sx * sx + sy * sy > (MR - 6) * (MR - 6) && !ed) continue;
      d2_circle(MX + sx, MY + sy, 7, 0xD0140D09); d2_circle(MX + sx, MY + sy, 5.8f, q ? 0xFF2A5A9A : 0xFFC25A18); d2_text_c(FONT_BOLD, 10, MX + sx, MY + sy - 6.5f, q ? "P" : "B", 0xFFF8F0DC);
    }
    law_blips(MX, MY, TS, ca, sa, MR - 9);
    mission_blips(MX, MY, TS, ca, sa, MR - 9);
    float ex, ez;
    if (events_blip(&ex, &ez)) { float sx, sy; pin(ex, ez, 6, UI_BLUE); blip_xy(ex, ez, &sx, &sy, 1); d2_text(FONT_BOLD, 13, MX + sx - 2, MY + sy - 8, "!", 0xFF14100D); }
    if (W.way) { if ((W.wayX - W.px) * (W.wayX - W.px) + (W.wayZ - W.pz) * (W.wayZ - W.pz) < 9) W.way = 0; else pin(W.wayX, W.wayZ, 4.5f, 0xFF6FA8D8); }
  }
  float gx, gz;
  if (world_marker_pos(&gx, &gz)) { float sx, sy, p = 0.5f + 0.5f * sinf(g_time * 4); blip_xy(gx, gz, &sx, &sy, 1); d2_circle(MX + sx, MY + sy, 6 + 6 * p, kxu_a(0xFFFFC040, 0.35f * (1 - p))); pin(gx, gz, 5, 0xFFFFC040); }
  d2_noclip();
  /* pierścień: zdrowie po lewej, kamizelka po prawej, N = północ */
  float hp = kxu_to(kxu_id("hud-hp", 0), H.mhp ? (float)(H.hp > 0 ? H.hp : 0) / H.mhp : 0, 1, 7), ar = kxu_to(kxu_id("hud-ar", 0), H.armor / 100.0f, 0, 7);
  int low = H.hp < H.mhp * 3 / 10;
  float pulse = low ? 0.6f + 0.4f * sinf(g_time * 7) : 1;
  d2_arc(MX, MY, MR + 0.5f, 2.4f, 0, 7, kxu_a(0xFF0F0A08, al)); d2_arc(MX, MY, MR + 11, 1.2f, 0, 7, kxu_a(UI_GOLD, al * 0.55f));
  float s0 = PI_F + 0.12f, sw = PI_F - 0.24f;
  d2_arc(MX, MY, MR + 6, 6, s0, sw, kxu_a(0xA8100B09, al)); d2_arc(MX, MY, MR + 6, 6, 0.12f, sw, kxu_a(0xA8100B09, al));
  d2_arc(MX, MY, MR + 6, 5, s0, sw * hp, kxu_a(low ? 0xFFE0483C : 0xFFD9C08A, al * pulse));
  if (ar > 0.004f) d2_arc(MX, MY, MR + 6, 5, 0.12f + sw * (1 - ar), sw * ar, kxu_a(0xFF86AFCB, al));
  for (int k = 1; k < 10; k++) for (int q = 0; q < 2; q++) { float a = (q ? 0.12f : s0) + sw * k / 10; d2_line(MX + sinf(a) * (MR + 3), MY - cosf(a) * (MR + 3), MX + sinf(a) * (MR + 9), MY - cosf(a) * (MR + 9), 1.4f, kxu_a(0xFF100B09, al)); }
  /* północ to -z świata */
  { float nx = -sa * 0 - (0 * ca - -1 * sa), ny = -(0 * sa + -1 * ca); d2_circle(MX + nx * (MR + 6), MY + ny * (MR + 6), 9, kxu_a(0xFF17100C, al)); d2_arc(MX + nx * (MR + 6), MY + ny * (MR + 6), 9, 1.2f, 0, 7, kxu_a(UI_GOLD, al)); d2_text(FONT_BOLD, 13, MX + nx * (MR + 6) - d2_text_w(FONT_BOLD, 13, "N") / 2, MY + ny * (MR + 6) - 8, "N", kxu_a(UI_GOLD, al)); }
  /* gracz */
  float p[8] = {MX, MY - 9, MX - 6.5f, MY + 7, MX, MY + 3.5f, MX, MY + 3.5f}, q[8] = {MX, MY - 9, MX, MY + 3.5f, MX + 6.5f, MY + 7, MX + 6.5f, MY + 7};
  u32 c1[4] = {0xFFFFF1CC, 0xFFE8C986, 0xFFE8C986, 0xFFE8C986}, c2[4] = {0xFFFFF1CC, 0xFFC99E52, 0xFFC99E52, 0xFFC99E52};
  d2_line(MX, MY - 9, MX - 6.5f, MY + 7, 3, 0xFF17100C); d2_line(MX, MY - 9, MX + 6.5f, MY + 7, 3, 0xFF17100C);
  d2_quad(p, c1); d2_quad(q, c2);
}

static float subT = -9; /* kiedy ostatnio był napis filmowy */
static void crosshair(const CombatHud *c) {
  float cx = UI_W / 2.0f, cy = UI_H / 2.0f;
  int moving = in.held[BTN_UP] || in.held[BTN_DOWN] || in.held[BTN_SL] || in.held[BTN_SR];
  float sp = kxu_to(kxu_id("celownik", 0), 6.5f + c->kick * 0.9f + (moving ? 3 : 0), 7, 22), gun = kxu_to(kxu_id("celownik", 1), H.weapon != WPN_FISTS && c->aim < 0.6f && !station_holding() ? 1 : 0, 0, 14);
  u32 ch = c->aimEnemy ? 0xF0FF5A48 : 0xE0FFF6E4;
  if (gun > 0.02f) for (int k = 0; k < 4; k++) {
    float a = k * PI_F / 2, dx = sinf(a), dy = cosf(a);
    d2_line(cx + dx * sp, cy + dy * sp, cx + dx * (sp + 8), cy + dy * (sp + 8), 3.4f, kxu_a(0x90000000, gun));
    d2_line(cx + dx * sp, cy + dy * sp, cx + dx * (sp + 8), cy + dy * (sp + 8), 1.7f, kxu_a(ch, gun));
  }
  if (c->aim < 0.6f) { d2_circle(cx, cy, 2.4f, 0x90000000); d2_circle(cx, cy, 1.5f, ch); }
  if (c->hitMark > 0) {
    u32 hc = kxu_a(c->hitMark > 10 ? 0xFFFF4A38 : 0xFFFFF1CC, fminf(1, c->hitMark / 8.0f));
    float r0 = 6 + c->hitMark * 0.35f, r1 = r0 + 7;
    for (int k = 0; k < 4; k++) { float a = PI_F / 4 + k * PI_F / 2; d2_line(cx + sinf(a) * r0, cy + cosf(a) * r0, cx + sinf(a) * r1, cy + cosf(a) * r1, 2.2f, hc); }
  }
}
static void weapon_block(const CombatHud *c, int enemies) {
  static int lastW = -1, lastC = -1; static float seen = -99;
  if (H.weapon != lastW || (H.weapon != WPN_FISTS && (H.clip[H.weapon] != lastC || c->reload > 0 || c->aim > 0.1f || enemies > 0 || in.held[BTN_FIRE]))) seen = g_time;
  lastW = H.weapon; lastC = H.clip[H.weapon];
  if (seen > g_time) seen = g_time;
  float a = kxu_to(kxu_id("hud-bron", 0), g_time - seen < (H.weapon == WPN_FISTS ? 1.6f : 5) && !station_holding() ? 1 : 0, 0, 7);
  if (a < 0.01f) return;
  float x = UI_W - 44, y = UI_H - 104 + 14 * (1 - a);
  char b[32];
  kxu_soft(UI_W - 300, y + 6, 290, 60, 0.62f * a);
  if (H.weapon == WPN_FISTS) { kxu_caps_r(FONT_BOLD, 15, x, y + 34, WPN_NAMES[0], 0.16f, kxu_a(UI_CREAM, a)); return; }
  int cl = H.clip[H.weapon], empty = cl == 0 && c->reload <= 0;
  snprintf(b, sizeof b, "%d", H.ammo[H.weapon]);
  float rw = d2_text_w(FONT_COND, 22, b);
  d2_text_sh(FONT_COND, 22, x - rw, y + 23, b, kxu_a(UI_GREY, a));
  d2_line(x - rw - 15, y + 46, x - rw - 9, y + 20, 1.4f, kxu_a(UI_GOLD, a));
  snprintf(b, sizeof b, "%d", cl);
  float cw = d2_text_w(FONT_COND, 46, b), pop = kxu_to(kxu_id("hud-nab", 0), (float)cl, (float)cl, 18) - cl;
  d2_text_sh(FONT_COND, 46, x - rw - 22 - cw, y - 2 - fminf(4, fabsf(pop) * 5), b, kxu_a(empty ? UI_RED : c->reload > 0 ? UI_DIM : 0xFFFFF4DA, a));
  icon_draw_weapon(H.weapon, x - rw - 40 - cw - (H.weapon == WPN_PISTOL ? 36 : 74), y + 27, H.weapon == WPN_PISTOL ? 74 : 150, a, 0xE8F3EADA);
  const char *s = empty && !H.ammo[H.weapon] ? "Brak amunicji" : WPN_NAMES[H.weapon];
  kxu_caps_r(FONT_BOLD, 12, x, y + 52, s, 0.16f, kxu_a(empty && !H.ammo[H.weapon] ? UI_RED : UI_GREY, a));
}
static void cash_block(float *y) { /* gotówka: przy zmianie pokazuje się z różnicą */
  static int last = -1, diff; static float t0 = -99;
  if (last < 0 || W.time < 5) last = H.gold;
  if (H.gold != last) { diff = g_time - t0 < 3 ? diff + H.gold - last : H.gold - last; last = H.gold; t0 = g_time; }
  if (t0 > g_time) t0 = -99;
  float a = kxu_to(kxu_id("hud-kasa", 0), g_time - t0 < 5 ? 1 : 0.0f, 0, 7), v = kxu_to(kxu_id("hud-kasa", 1), (float)H.gold, (float)H.gold, 6);
  char b[40];
  if (a < 0.01f) return;
  snprintf(b, sizeof b, "$ %d", (int)(v + (v < 0 ? -0.5f : 0.5f)));
  d2_text_r(FONT_COND, 32, UI_W - 40, *y, b, kxu_a(0xFFFFF1CC, a));
  if (diff && g_time - t0 < 4) { snprintf(b, sizeof b, "%s$ %d", diff > 0 ? "+" : "–", abs(diff)); float e = kxu_out((g_time - t0) / 0.4f); d2_text_r(FONT_COND, 20, UI_W - 40, *y + 38 + 10 * (1 - e), b, kxu_a(diff > 0 ? UI_GREEN : UI_RED, a * e)); *y += 24 * a; }
  *y += 44 * a;
}
static int newGoal; static float cardT0 = -99;
void hud_new_goal(void) { newGoal = 1; }
void hud_goal_seen(void) { newGoal = 0; } /* wstawka już go pokazała */
/* nowy cel: najpierw duży napis na środku, po czterech sekundach w rogu */
static float cardBot;
float hud_card_bottom(void) { return g_time - cardT0 < 4.4f && H.objective[0] ? cardBot : 0; } /* dół napisu „Nowy cel”: powiadomienia układają się pod nim */
static int goal_card(void) {
  static float lastT; if (g_time < lastT) cardT0 = -99;
  lastT = g_time;
  if (newGoal && scena_card_on()) return 1; /* najpierw tytuł zadania */
  if (newGoal) { newGoal = 0; cardT0 = g_time; if (!H.objective[0]) cardT0 = -99; }
  float t = g_time - cardT0, D = 4.4f;
  if (t > D || !H.objective[0]) return 0;
  float a = CLAMP(t / 0.35f, 0, 1) * CLAMP((D - t) / 0.45f, 0, 1), e = kxu_out(CLAMP(t / 0.6f, 0, 1)), up = kxu_out(CLAMP((t - D + 0.45f) / 0.45f, 0, 1));
  char ln[3][256]; int n = d2_wrap(FONT_SERIF, 34, H.objective, 860, ln, 3);
  float y = 132 - 40 * up, w = 0;
  for (int i = 0; i < n; i++) w = fmaxf(w, d2_text_w(FONT_SERIF, 34, ln[i]));
  cardBot = w > 520 ? y + 58 + n * 42 : 0;
  kxu_soft(UI_W / 2 - w / 2 - 50, y - 14, w + 100, 58 + n * 42, 0.7f * a);
  kxu_caps_c(FONT_BOLD, 14, UI_W / 2, y, "Nowy cel", 0.34f, kxu_a(UI_GOLD, a));
  d2_hgrad(UI_W / 2 - 150 * e, y + 21, 150 * e, 1.4f, 0x00D8B26A, kxu_a(UI_GOLD, a)); d2_hgrad(UI_W / 2, y + 21, 150 * e, 1.4f, kxu_a(UI_GOLD, a), 0x00D8B26A);
  for (int i = 0; i < n; i++) d2_text_c(FONT_SERIF, 34, UI_W / 2, y + 28 + i * 42, ln[i], kxu_a(0xFFFFF4DC, a));
  return t < D - 0.35f;
}
static void objective_block(void) {
  if (goal_card()) { kxu_forget(kxu_id("hud-cel", 0)); return; }
  static char last[256]; static float t0 = -99;
  if (strcmp(last, H.objective)) { snprintf(last, sizeof last, "%s", H.objective); t0 = g_time; kxu_forget(kxu_id("hud-cel", 0)); }
  if (t0 > g_time) t0 = g_time;
  if (!H.objective[0]) return;
  float e = kxu_out(kxu_age(kxu_id("hud-cel", 0)) / 0.5f), a = kxu_to(kxu_id("hud-cel", 1), g_time - t0 < 14 ? 1 : 0.62f, 1, 3) * e;
  char ln[3][256], db[48];
  int n = d2_wrap(FONT_SANS, 19, H.objective, 380, ln, 3);
  float x = 40 - 30 * (1 - e), y = 34, h = 26 + n * 25;
  float tw = 60;
  for (int k = 0; k < n; k++) tw = fmaxf(tw, d2_text_w(FONT_SANS, 19, ln[k]));
  kxu_soft(x - 4, y - 4, tw + 34, h + 8, 0.66f * a);
  d2_rect(x, y, 2.4f, h * e, kxu_a(UI_GOLD, a));
  kxu_caps(FONT_BOLD, 12, x + 14, y - 1, "Cel", 0.26f, kxu_a(UI_GOLD, a));
  float gx, gz;
  if (world_marker_pos(&gx, &gz)) { snprintf(db, sizeof db, "%d m", (int)(sqrtf((gx - W.px) * (gx - W.px) + (gz - W.pz) * (gz - W.pz)) * 1.9f)); d2_text_sh(FONT_COND, 15, x + 60, y - 3, db, kxu_a(0xFFFFC95A, a)); }
  for (int k = 0; k < n; k++) d2_text_sh(FONT_SANS, 19, x + 14, y + 18 + k * 25, ln[k], kxu_a(UI_CREAM, a));
}

void hud_draw(void) {
  if (g_mode != MODE_WORLD) return;
  int driving = car_player() >= 0, en = world_enemies_alive();
  CombatHud c;
  combat_hud_state(&c);
  if (W.hurtT > 0) { /* czerwone brzegi zamiast zalanego ekranu */
    float a = W.hurtT / 18.0f * 0.75f;
    d2_hgrad(-300, -200, 560, UI_H + 400, kxu_a(0xFF7A0A08, a), 0x007A0A08); d2_hgrad(UI_W - 260, -200, 560, UI_H + 400, 0x007A0A08, kxu_a(0xFF7A0A08, a));
    d2_grad(-300, UI_H - 170, UI_W + 600, 370, 0x007A0A08, kxu_a(0xFF7A0A08, a)); d2_grad(-300, -200, UI_W + 600, 330, kxu_a(0xFF7A0A08, a * 0.8f), 0x007A0A08);
  }
  if (!driving && !station_busy()) crosshair(&c);
  minimap(1);
  /* godzina i miejsce obok planu */
  char b[96];
  float tx = MX + MR + 26;
  if (W.bannerT <= 0) {
    d2_text_sh(FONT_COND, 21, tx, UI_H - 58, clock_text(), kxu_a(UI_CREAM, 0.92f));
    if (S.maps[W.map].city && W.region >= 0) kxu_caps(FONT_BOLD, 11, tx + 58, UI_H - 50, S.regions[W.region].name, 0.14f, kxu_a(UI_GREY, 0.85f));
  }
  if (H.hp < H.mhp && heal_items_count() > 0) { snprintf(b, sizeof b, "H|ulecz się (%d)", heal_items_count()); kxu_hints(tx, UI_H - 82, 14, b, H.hp < H.mhp / 2 ? 1 : 0.6f); }
  if (driving) cars_hud(); else weapon_block(&c, en);
  float y = 30;
  cash_block(&y);
  law_draw_hud(y);
  if (law_stars()) y += 58;
  if (en > 0) { snprintf(b, sizeof b, "Wrogowie  %d", en); kxu_caps_r(FONT_BOLD, 14, UI_W - 40, y + 4, b, 0.16f, UI_RED); }
  objective_block();
}

/* podpowiedź pod celownikiem: klawisz i czynność; „czynność — szczegół” rozdziela myślnik */
void hud_prompt(const char *s) {
  static char last[128];
  if (s && s[0]) snprintf(last, sizeof last, "%s", s);
  float a = kxu_to(kxu_id("hud-e", 0), s && s[0] ? 1 : 0, 0, 14);
  if (a < 0.02f || !last[0]) return;
  char head[128];
  snprintf(head, sizeof head, "%s", last);
  char *sep = strstr(head, "\xe2\x80\x94"), *tail = NULL;
  if (sep) { tail = sep + 3; while (*tail == ' ') tail++; while (sep > head && sep[-1] == ' ') sep--; *sep = 0; }
  float fs = 19, w1 = d2_text_w(FONT_BOLD, fs, head), w2 = tail ? d2_text_w(FONT_SANS, fs, tail) + 12 : 0, kw = kxu_key_w(28, "E"), w = kw + 12 + w1 + w2 + 28;
  float x = (UI_W - w) / 2, y = UI_H / 2 + 62 + 8 * (1 - a);
  kxu_chip(x, y, w, 42, a);
  kxu_key(x + 12, y + 7, 28, "E", a);
  d2_text_sh(FONT_BOLD, fs, x + kw + 24, y + 9, head, kxu_a(UI_CREAM, a));
  if (tail) d2_text_sh(FONT_SANS, fs, x + kw + 24 + w1 + 12, y + 9, tail, kxu_a(UI_GOLD, a));
}
/* nazwa dzielnicy, data i godzina: karta miejsca przy planie okolicy */
void hud_banner(const char *name, int t, int len) {
  if (t <= 0 || !name[0]) return;
  float a = t > len - 30 ? (len - t) / 30.0f : t < 40 ? t / 40.0f : 1, e = kxu_out(a), up = kxu_to(kxu_id("hud-baner", 0), g_time - subT < 0.3f && g_time >= subT ? 1 : 0, 0, 8), x = (MX + MR + 30) * (1 - up) + 40 * up - 26 * (1 - e), y = UI_H - 126 - 190 * up; /* pod napisem filmowym wędruje wyżej */
  char b[96];
  float w = d2_text_w(FONT_SERIF, 42, name);
  kxu_soft(x - 14, y + 2, w + 40, 82, 0.62f * a);
  d2_text_sh(FONT_SERIF, 42, x, y, name, kxu_a(0xFFF7E3B4, a));
  d2_hgrad(x, y + 55, (w + 60) * e, 1.6f, kxu_a(UI_GOLD, a), 0x00D8B26A);
  snprintf(b, sizeof b, "%s  \xe2\x80\xa2  %s", clock_date_text(), clock_text());
  kxu_caps(FONT_BOLD, 13, x + 1, y + 63, b, 0.16f, kxu_a(UI_GREY, a));
}
/* napis filmowy na dole: kto mówi i co */
void hud_subtitle(const char *who, const char *text, float y, float a) {
  char ln[4][256];
  subT = g_time;
  int n = d2_wrap(FONT_SANS, 24, text, 820, ln, 4);
  float w = 0;
  for (int k = 0; k < n; k++) w = fmaxf(w, d2_text_w(FONT_SANS, 24, ln[k]));
  if (who && who[0]) w = fmaxf(w, kxu_caps_w(FONT_BOLD, 14, who, 0.2f));
  y -= n * 31;
  d2_shadow(UI_W / 2 - w / 2 - 10, y - 22, w + 20, n * 31 + 28, 20, 26, kxu_a(0xB0000000, a));
  if (who && who[0]) kxu_caps_c(FONT_BOLD, 14, UI_W / 2, y - 24, who, 0.2f, kxu_a(UI_GOLD, a));
  for (int k = 0; k < n; k++) d2_text_c(FONT_SANS, 24, UI_W / 2, y + k * 31, ln[k], kxu_a(0xFFFFF8EA, a));
}
