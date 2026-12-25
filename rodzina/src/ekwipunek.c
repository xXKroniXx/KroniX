/* Ekwipunek (Tab): skórzana walizka otwarta w 3D. W wieku na pasach broń, w przegródkach z aksamitu reszta rzeczy,
 * obok Vincenzo z bronią, którą właśnie wybrał. Świat stoi, a w tle jest rozmyty ostatni kadr, więc ekran jest lekki. */
#include "engine.h"
#include "assets.h"
#include "kx_ui.h"

#define COLS 6
#define ROWS 3
#define NSLOT (WPN_COUNT + COLS * ROWS)
#define CX 330 /* pole walizki na ekranie */
#define CY 104
#define CW 636
#define CH 560
#define LID_H 0.14f
#define HINGE 0.18f

static struct {
  int fromPause, cur, items[COLS * ROWS], nit, first, total, dirty, t, bad;
  float sx[NSLOT], sy[NSLOT], sr[NSLOT]; /* miejsca na ekranie */
  HumanAnim an;
} I;
static GMesh tray, lid, strapG, lining, lidLining, itemG[MAX_ITEMS], wpnG[WPN_COUNT], cashG;
static float itemR[MAX_ITEMS];
static int built;
/* broń na wieku: środek i długość */
static const float WP[WPN_COUNT][3] = {{0.02f, -0.19f, 0.36f}, {-0.46f, -0.20f, 0.34f}, {0.05f, -0.865f, 1.36f}, {0.05f, -0.485f, 1.16f}};
static void cell(int k, float *x, float *z) { *x = -0.775f + (k % COLS) * 0.31f; *z = 0.215f + (k / COLS) * 0.293f; }

/* ---------------------------------------------------------------- modele */
static void shell(MB *b, float z0, float z1, float h) { /* otwarte pudło ze skóry: dno i cztery ściany */
  float w = 1.0f, t = 0.045f;
  mb_paint(0xFFFFD9B0, L_LEATHER);
  mb_rbox(b, v3(-w, 0, z0), v3(w, 0.03f, z1), 0.012f);
  mb_rbox(b, v3(-w, 0, z0), v3(-w + t, h, z1), 0.012f); mb_rbox(b, v3(w - t, 0, z0), v3(w, h, z1), 0.012f);
  mb_rbox(b, v3(-w, 0, z0), v3(w, h, z0 + t), 0.012f); mb_rbox(b, v3(-w, 0, z1 - t), v3(w, h, z1), 0.012f);
  mb_paint(0xFFD8B87A, L_LINEN); /* przeszycia */
  for (int k = 0; k < 44; k++) { float x = -0.95f + k * 0.0442f; mb_box(b, v3(x, h - 0.002f, z0 + 0.018f), v3(x + 0.024f, h + 0.0015f, z0 + 0.023f)); mb_box(b, v3(x, h - 0.002f, z1 - 0.023f), v3(x + 0.024f, h + 0.0015f, z1 - 0.018f)); }
  mb_paint(0xFFC9A050, L_BRASS); /* okucia narożników */
  for (int c = 0; c < 4; c++) {
    float x = c & 1 ? w : -w, z = c & 2 ? z1 : z0, sx = c & 1 ? -1 : 1, sz = c & 2 ? -1 : 1, e = 0.005f;
    float x0 = fminf(x - sx * e, x + sx * 0.12f), x1 = fmaxf(x - sx * e, x + sx * 0.12f), zz0 = fminf(z - sz * e, z + sz * 0.12f), zz1 = fmaxf(z - sz * e, z + sz * 0.12f);
    mb_rbox(b, v3(x0, h - 0.05f, fminf(z - sz * e, z + sz * 0.05f)), v3(x1, h + e, fmaxf(z - sz * e, z + sz * 0.05f)), 0.008f);
    mb_rbox(b, v3(fminf(x - sx * e, x + sx * 0.05f), h - 0.05f, zz0), v3(fmaxf(x - sx * e, x + sx * 0.05f), h + e, zz1), 0.008f);
  }
}
static int lidPass;
static V3 velvet(float u, float v, const void *ctx, float *uv) { /* aksamit: miękkie wałki między przegródkami */
  float x = -0.955f + u * 1.91f, z = lidPass ? -0.955f + v * 0.91f : 0.045f + v * 0.91f, y = 0.045f;
  (void)ctx;
  uv[0] = x * 2.2f; uv[1] = z * 2.2f;
  if (!lidPass) {
    for (int k = 0; k <= COLS; k++) { float d = (x - (-0.93f + k * 0.31f)) / 0.022f; y += 0.075f * expf(-d * d); }
    for (int k = 0; k <= ROWS; k++) { float d = (z - (0.0685f + k * 0.293f)) / 0.022f; y = fmaxf(y, 0.045f + 0.075f * expf(-d * d)); }
  } else { /* łoża pod broń */
    static const float R[4][4] = {{0.0f, -0.80f, 0.88f, 0.105f}, {0.0f, -0.50f, 0.88f, 0.135f}, {-0.56f, -0.19f, 0.32f, 0.12f}, {0.33f, -0.19f, 0.55f, 0.12f}};
    float m = 1;
    for (int k = 0; k < 4; k++) { float dx = fmaxf(0, fabsf(x - R[k][0]) - R[k][2] + 0.05f), dz = fmaxf(0, fabsf(z - R[k][1]) - R[k][3] + 0.03f); m = fminf(m, 1 - expf(-(dx * dx + dz * dz) / 0.0016f)); }
    y += 0.055f * m;
  }
  return v3(x, y, z);
}
static float lining_ao(float x, float y, float z) {
  float a = 1, dx = 0.955f - fabsf(x), z0 = lidPass ? -0.955f : 0.045f, dz = fminf(z - z0, z0 + 0.91f - z);
  a *= 1 - 0.55f * expf(-dx / 0.05f); a *= 1 - 0.55f * expf(-dz / 0.05f);
  a *= 0.62f + 0.38f * CLAMP((y - 0.045f) / 0.06f, 0, 1);
  if (!lidPass) for (int k = 0; k < I.nit; k++) { float cx, cz; cell(k, &cx, &cz); float ex = (x - cx - 0.02f) / 0.10f, ez = (z - cz + 0.015f) / 0.09f; a *= 1 - 0.55f * expf(-(ex * ex + ez * ez)); }
  else for (int w = 0; w < WPN_COUNT; w++) if (H.hasWpn[w]) { float ex = fmaxf(0, fabsf(x - WP[w][0] - 0.02f) - WP[w][2] * 0.40f) / 0.08f, ez = (z - WP[w][1] + 0.01f) / 0.07f; a *= 1 - 0.5f * expf(-(ex * ex + ez * ez)); }
  return a;
}
static void build_lining(int isLid, GMesh *g) {
  MB b;
  mb_init(&b);
  lidPass = isLid;
  mb_paint(0xFF8C1424, L_LINEN);
  mb_surf(&b, 110, 56, velvet, NULL, 0, 0, 1, 1, SURF_FLIP);
  mb_colorize_ao(&b, lining_ao);
  gm_free(g);
  *g = gm_upload(&b);
  mb_free(&b);
}
static void build(void) {
  MB b, w;
  built = 1;
  mb_init(&b); mb_init(&w);
  shell(&b, 0.0f, 1.0f, 0.22f);
  mb_paint(0xFFC9A050, L_BRASS); /* zamki i zawiasy */
  for (int s = -1; s <= 1; s += 2) { mb_rbox(&b, v3(s * 0.55f - 0.07f, 0.10f, 0.995f), v3(s * 0.55f + 0.07f, 0.20f, 1.02f), 0.008f); mb_cyl_x(&b, v3(s * 0.60f, HINGE + 0.02f, 0), 0.018f, 0.20f, 12, 3); }
  mb_paint(0xFFE8B488, L_LEATHER); /* rączka */
  mb_rbox(&b, v3(-0.17f, 0.09f, 1.05f), v3(0.17f, 0.13f, 1.09f), 0.014f); for (int s = -1; s <= 1; s += 2) mb_rbox(&b, v3(s * 0.17f - 0.02f, 0.09f, 0.99f), v3(s * 0.17f + 0.02f, 0.13f, 1.09f), 0.01f);
  tray = gm_upload(&b);
  mb_reset(&b);
  shell(&b, -1.0f, 0.0f, LID_H);
  lid = gm_upload(&b);
  mb_reset(&b); /* pas ze sprzączką w poprzek broni */
  mb_paint(0xFFE0A878, L_LEATHER);
  { V3 P[7] = {{0, 0.05f, -0.13f}, {0, 0.12f, -0.085f}, {0, 0.150f, -0.035f}, {0, 0.153f, 0.0f}, {0, 0.150f, 0.035f}, {0, 0.12f, 0.085f}, {0, 0.05f, 0.13f}}, sh[14]; for (int i = 0; i < 7; i++) { sh[i * 2] = v3(-0.022f, P[i].y, P[i].z); sh[i * 2 + 1] = v3(0.022f, P[i].y, P[i].z); } mb_sheet(&b, sh, 2, 7, 0.1f, 0.6f, 1); }
  mb_paint(0xFFE8C070, L_BRASS); mb_box(&b, v3(-0.030f, 0.150f, -0.026f), v3(0.030f, 0.160f, -0.018f)); mb_box(&b, v3(-0.030f, 0.150f, 0.018f), v3(0.030f, 0.160f, 0.026f)); mb_box(&b, v3(-0.030f, 0.150f, -0.026f), v3(-0.024f, 0.160f, 0.026f)); mb_box(&b, v3(0.024f, 0.150f, -0.026f), v3(0.030f, 0.160f, 0.026f)); mb_box(&b, v3(-0.004f, 0.153f, -0.022f), v3(0.004f, 0.162f, 0.020f));
  strapG = gm_upload(&b);
  mb_reset(&b); /* plik banknotów z opaską */
  for (int k = 0; k < 9; k++) { mb_paint(k & 1 ? 0xFF6F8A60 : 0xFF869E74, L_LINEN); float o = 0.004f * ((k * 5) % 3 - 1); mb_box(&b, v3(-0.42f + o, k * 0.022f, -0.18f - o), v3(0.42f + o, k * 0.022f + 0.020f, 0.18f - o)); }
  mb_paint(0xFFE8DCC0, L_LINEN); mb_box(&b, v3(-0.07f, -0.002f, -0.186f), v3(0.07f, 0.203f, 0.186f));
  mb_paint(0xFF46603C, L_LINEN); mb_box(&b, v3(-0.36f, 0.198f, -0.13f), v3(-0.12f, 0.2005f, 0.13f)); mb_box(&b, v3(0.12f, 0.198f, -0.13f), v3(0.36f, 0.2005f, 0.13f));
  cashG = gm_upload(&b);
  for (int k = 0; k < WPN_COUNT; k++) {
    mb_reset(&b);
    if (k) weapon_model(k, &b);
    else for (int s = 0; s < 2; s++) { /* para skórzanych rękawiczek: palce ku -z, grzbiet ku -x (jak bok broni) */
      mb_reset(&w);
      mb_paint(s ? 0xFFD8A070 : 0xFFF0B888, L_LEATHER);
      mb_rbox(&w, v3(-0.02f, -0.055f, -0.05f), v3(0.02f, 0.055f, 0.12f), 0.018f); mb_rbox(&w, v3(-0.024f, -0.050f, 0.10f), v3(0.024f, 0.050f, 0.15f), 0.010f);
      for (int f = 0; f < 4; f++) { float y = -0.041f + f * 0.027f, l = f == 0 ? 0.075f : f == 3 ? 0.095f : 0.115f; mb_cyl_z(&w, v3(0, y, -0.05f - l / 2), 0.0135f, l, 10, 3); mb_sphere(&w, v3(0, y, -0.05f - l), 0.0135f, 0.0135f, 0.0135f, 8); }
      mb_append_tf(&b, &w, m4_mul(m4_translate(-0.022f * s, s ? 0.05f : -0.05f, 0), m4_rotx(s ? 0.25f : -0.12f)));
    }
    wpnG[k] = gm_upload(&b);
  }
  mb_free(&b); mb_free(&w);
}
static const GMesh *item_gm(int it) {
  if (!itemR[it]) {
    MB b;
    mb_init(&b);
    if (S.items[it].type == IT_WEAPON) weapon_model(S.items[it].power, &b); else item_mesh(S.items[it].id, &b);
    itemG[it] = gm_upload(&b);
    mb_free(&b);
    const GMesh *g = &itemG[it];
    itemR[it] = fmaxf(fmaxf(g->bmax[0] - g->bmin[0], g->bmax[2] - g->bmin[2]) * 0.5f, (g->bmax[1] - g->bmin[1]) * 0.62f);
  }
  return &itemG[it];
}

const GMesh *item_gmesh(int it, float *r) { const GMesh *g = item_gm(it); *r = itemR[it]; return g; }

/* ---------------------------------------------------------------- stan */
static void collect(void) {
  static const int ORDER[] = {IT_HEAL, IT_ELIXIR, IT_AMMO, IT_ARMOR, IT_CHARM, IT_WEAPON, IT_MANA, IT_KEY};
  int all[MAX_ITEMS], n = 0;
  for (int o = 0; o < 8; o++) for (int i = 0; i < S.nitems; i++) if (S.items[i].type == ORDER[o] && H.inv[i] > 0) all[n++] = i;
  I.total = n;
  if (I.first >= n) I.first = n ? (n - 1) / COLS * COLS : 0;
  if (n <= COLS * ROWS) I.first = 0;
  I.nit = 0;
  for (int k = I.first; k < n && I.nit < COLS * ROWS; k++) I.items[I.nit++] = all[k];
  I.dirty = 1;
}
void inv_open(int fromPause) {
  int f = I.fromPause;
  memset(&I, 0, sizeof I);
  (void)f;
  I.fromPause = fromPause;
  I.cur = H.weapon;
  collect();
  game_set_mode(MODE_INV);
  sfx_play(SFX_LOCKOK);
}
static void close_(void) {
  sfx_play(SFX_CHEST);
  if (I.fromPause) ui_open_pause(); else game_set_mode(MODE_WORLD);
}
static int slot_ok(int k) { return k < WPN_COUNT ? H.hasWpn[k] || k == 0 : k - WPN_COUNT < I.nit; }
static void act(void) {
  if (I.cur < WPN_COUNT) {
    if (!slot_ok(I.cur)) { sfx_play(SFX_CANCEL); I.bad = 14; return; }
    if (H.weapon != I.cur) { H.weapon = I.cur; sfx_play(I.cur ? SFX_RELOAD : SFX_OK); }
    return;
  }
  int k = I.cur - WPN_COUNT;
  if (k >= I.nit) return;
  char b[96];
  int it = I.items[k], hp = H.hp;
  if (!ui_use_item(it)) { I.bad = 14; if (S.items[it].type == IT_HEAL) ui_toast("Zdrowie pełne"); return; }
  if (S.items[it].type == IT_HEAL) { snprintf(b, sizeof b, "%s: +%d zdrowia", S.items[it].name, H.hp - hp); ui_toast(b); }
  else if (S.items[it].type == IT_AMMO) { snprintf(b, sizeof b, "%s: masz %d w zapasie", WPN_NAMES[S.items[it].power], H.ammo[S.items[it].power]); ui_toast(b); }
  collect();
  if (I.cur - WPN_COUNT >= I.nit) I.cur = I.nit ? WPN_COUNT + I.nit - 1 : H.weapon;
}
static void nav(int dx, int dy) { /* najbliższe miejsce w danym kierunku na ekranie */
  int best = -1;
  float bd = 1e9f;
  for (int k = 0; k < WPN_COUNT + I.nit; k++) {
    if (k == I.cur) continue;
    float x = I.sx[k] - I.sx[I.cur], y = I.sy[k] - I.sy[I.cur], a = x * dx + y * dy, s = fabsf(x * dy) + fabsf(y * dx);
    if (a < 12) continue;
    float d = a + s * 2.2f;
    if (d < bd) { bd = d; best = k; }
  }
  if (best >= 0) { I.cur = best; sfx_play(SFX_BLIP); }
}
void inv_update(void) {
  I.t++;
  if (I.bad > 0) I.bad--;
  if (g_autoplay || in.pressed[BTN_B] || in.pressed[BTN_TAB]) { close_(); return; }
  if (in.rep[BTN_LEFT]) nav(-1, 0);
  if (in.rep[BTN_RIGHT]) nav(1, 0);
  if (in.rep[BTN_UP]) nav(0, -1);
  if (in.rep[BTN_DOWN]) nav(0, 1);
  for (int k = 0; k < WPN_COUNT; k++) if (in.pressed[BTN_W1 + k]) { I.cur = k; act(); }
  if (I.total > COLS * ROWS && in.wheel) { int f = I.first - in.wheel * COLS; if (f >= 0 && f < I.total) { I.first = f; collect(); sfx_play(SFX_BLIP); } }
  static int lx, ly;
  int hit = -1;
  if (I.t > 16) for (int k = 0; k < WPN_COUNT + I.nit; k++) {
    float dx = fabsf(in.mx - I.sx[k]), dy = fabsf(in.my - I.sy[k]), rx = k < WPN_COUNT ? WP[k][2] * CW * 0.22f : I.sr[k], ry = k < WPN_COUNT ? 36 : I.sr[k];
    if (dx < rx && dy < ry) hit = k;
  }
  if (hit >= 0 && (in.mx != lx || in.my != ly || in.click) && hit != I.cur) { I.cur = hit; sfx_play(SFX_BLIP); }
  lx = in.mx; ly = in.my;
  if (in.pressed[BTN_A] || (in.click && hit >= 0)) act();
}

/* ---------------------------------------------------------------- obraz 3D */
static RTarget rtCase, rtMan;
/* bok broni ku górze, lufa w lewo, grzbiet od gracza */
static M4 flat_m(float x, float y, float z, float s) {
  M4 r = m4_identity();
  float *m = r.m;
  m[0] = 0; m[1] = -s; m[2] = 0; m[4] = 0; m[5] = 0; m[6] = -s; m[8] = s; m[9] = 0; m[10] = 0; m[12] = x; m[13] = y; m[14] = z;
  return r;
}
void inv_prerender(void) {
  if (!built) build();
  if (!rtCase.fbo) { int k = g_quality > 1 ? 2 : 1; rtCase = rt_create(CW * k + CW / 2 * (k == 1), CH * k + CH / 2 * (k == 1)); rtMan = rt_create(520, 1000); }
  if (I.dirty) { build_lining(0, &lining); build_lining(1, &lidLining); I.dirty = 0; }
  kxu_begin();
  float age = g_kxu_snap ? 9 : I.t / 60.0f, op = kxu_out((age - 0.05f) / 0.55f), th = (1 - op) * PI_F * 0.97f;
  r_portrait_begin(&rtCase, v3(0, 3.30f, 1.55f), v3(0, 0, 0.075f), 35);
  r_portrait_light(v3(-0.55f, 1.0f, -0.35f), v3(1.7f, 1.5f, 1.2f), v3(0.55f, 0.50f, 0.48f), v3(0.24f, 0.17f, 0.14f));
  M4 id = m4_identity(), L = m4_mul(m4_translate(0, HINGE, 0), m4_mul(m4_rotx(th), m4_translate(0, -HINGE, 0)));
  r_draw(&tray, &id, 0); r_draw(&lining, &id, 0);
  r_draw(&lid, &L, 0); r_draw(&lidLining, &L, 0);
  for (int w = 0; w < WPN_COUNT; w++) {
    const GMesh *g = &wpnG[w];
    float len = g->bmax[2] - g->bmin[2], s = WP[w][2] / len, k = kxu_to(kxu_id("inv-w", w), I.cur == w ? 1 : 0, 0, 12);
    float cy = (g->bmin[1] + g->bmax[1]) / 2 * s, cz = (g->bmin[2] + g->bmax[2]) / 2 * s, th_ = fabsf(g->bmin[0]) * s;
    int have = slot_ok(w);
    M4 m = flat_m(WP[w][0] - cz, have ? 0.05f + th_ + 0.13f * k : 0.052f, WP[w][1] + cy, s);
    if (!have) { m.m[1] *= 0.02f; } /* sam odcisk w aksamicie */
    m = m4_mul(L, m);
    r_draw(g, &m, have ? 0 : 0xFF5A2028);
    if (op > 0.98f) { float u, v; r_portrait_project(v3(WP[w][0], 0.06f, WP[w][1]), &u, &v); I.sx[w] = CX + u * CW; I.sy[w] = CY + v * CH; }
  }
  for (int k = 0; k < 4; k++) r_draw(&strapG, (M4[]){m4_mul(L, m4_translate((k & 1 ? 0.46f : -0.44f), 0, k < 2 ? -0.80f : -0.50f))}, 0);
  int nb = H.gold <= 0 ? 0 : H.gold < 60 ? 1 : H.gold < 250 ? 2 : H.gold < 900 ? 3 : H.gold < 4000 ? 4 : 6;
  for (int k = 0; k < nb; k++) { M4 m = m4_mul(L, m4_mul(m4_translate(0.44f + (k % 2) * 0.27f, 0.05f + (k / 2) * 0.052f, -0.20f + 0.006f * (k & 1)), m4_mul(m4_roty(PI_F / 2 + 0.05f * ((k * 7) % 3 - 1)), m4_scale(0.23f, 0.23f, 0.60f)))); r_draw(&cashG, &m, 0); }
  for (int k = 0; k < I.nit; k++) {
    const GMesh *g = item_gm(I.items[k]);
    float x, z, sel = kxu_to(kxu_id("inv-i", I.items[k]), I.cur == WPN_COUNT + k ? 1 : 0, 0, 12), s = 0.120f / itemR[I.items[k]] * (1 + 0.22f * sel);
    cell(k, &x, &z);
    float yaw = 0.18f * ((I.items[k] * 5) % 3 - 1) + sel * g_time * 0.9f;
    if (sel < 0.02f) yaw = 0.18f * ((I.items[k] * 5) % 3 - 1);
    float h = (g->bmax[1] - g->bmin[1]) * s;
    /* rzeczy wysokie leżą lekko pochylone ku graczowi, żeby było widać etykietę */
    M4 m = m4_mul(m4_translate(x, 0.05f + 0.10f * sel, z + (h > 0.16f ? 0.05f : 0)), m4_mul(m4_rotx(h > 0.16f ? -0.95f : -0.12f), m4_mul(m4_roty(yaw), m4_mul(m4_scale(s, s, s), m4_translate(-(g->bmin[0] + g->bmax[0]) / 2, -g->bmin[1], -(g->bmin[2] + g->bmax[2]) / 2)))));
    if (h > 0.16f) m = m4_mul(m4_translate(0, 0.03f, 0), m);
    r_draw(g, &m, 0);
  }
  for (int k = 0; k < COLS * ROWS; k++) {
    float x, z, u, v, u2, v2;
    cell(k, &x, &z);
    r_portrait_project(v3(x, 0.08f, z), &u, &v); r_portrait_project(v3(x + 0.145f, 0.08f, z), &u2, &v2);
    I.sx[WPN_COUNT + k] = CX + u * CW; I.sy[WPN_COUNT + k] = CY + v * CH; I.sr[WPN_COUNT + k] = (u2 - u) * CW;
  }
  r_portrait_end();
  rt_mipmaps(&rtCase);

  /* Vincenzo z wybraną bronią */
  HumanPose p;
  memset(&p, 0, sizeof p);
  p.anim = AN_IDLE; p.t = g_time; p.st = &I.an; p.weapon = H.weapon;
  r_portrait_begin(&rtMan, v3(0.0f, 0.56f, 2.55f), v3(0, 0.475f, 0), 24);
  r_portrait_light(v3(-0.7f, 0.8f, 0.9f), v3(1.35f, 1.16f, 0.94f), v3(0.30f, 0.29f, 0.32f), v3(0.14f, 0.10f, 0.09f));
  human_studio(1);
  human_draw(human_find("vincenzo"), 0, 0, 0, 0.42f + 0.10f * sinf(g_time * 0.35f), &p, 0);
  human_studio(0);
  r_portrait_end();
  rt_mipmaps(&rtMan);
}

/* ---------------------------------------------------------------- obraz 2D */
static void tag(int k, const char *s, float a) { /* mała plakietka z liczbą */
  float w = d2_text_w(FONT_COND, 15, s) + 12, x = I.sx[k] + I.sr[k] - w + 2, y = I.sy[k] + I.sr[k] - 22;
  d2_corner(D2_CHAMFER);
  d2_rrect(x, y, w, 20, 4, kxu_a(0xE8160F0B, a));
  d2_rrect_line(x, y, w, 20, 4, 1, kxu_a(UI_GOLD, a * 0.7f));
  d2_corner(D2_ROUND);
  d2_text(FONT_COND, 15, x + 6, y + 1, s, kxu_a(UI_CREAM, a));
}
void inv_draw(void) {
  char b[160], ln[8][256];
  float age = g_kxu_snap ? 9 : I.t / 60.0f, e = kxu_out(age / 0.35f), lab = kxu_out((age - 0.5f) / 0.3f);
  ui_back(0.60f);
  kxu_fan(190, 660, 560, -1.1f, 2.2f, 15, kxu_a(0x18D8B26A, e));
  /* postać */
  d2_shadow(110, 640, 150, 26, 13, 14, kxu_a(0xC0000000, e));
  d2_image(rtMan.tex, 40 - 30 * (1 - e), 118, 292, 562, 0, 1, 1, 0, kxu_a(0xFFFFFFFF, e));
  ui_header(56, 40, "Ekwipunek", clock_date_text());
  /* walizka */
  float k0 = 0.94f + 0.06f * e, w = CW * k0, h = CH * k0;
  d2_shadow(CX + 40, CY + 60, CW - 80, CH - 80, 30, 46, kxu_a(0xD0000000, e));
  d2_image(rtCase.tex, CX + (CW - w) / 2, CY + (CH - h) / 2 + 20 * (1 - e), w, h, 0, 1, 1, 0, kxu_a(0xFFFFFFFF, e));
  for (int k = 0; k < WPN_COUNT; k++) { /* klawisz przy każdej broni; ta w ręku ma romb */
    int have = slot_ok(k), eq = H.weapon == k;
    float c = kxu_to(kxu_id("inv-l", k), I.cur == k ? 1 : 0, 0, 12), x = I.sx[k] - WP[k][2] * CW * 0.232f - (k > WPN_FISTS ? 62 : 20), y = I.sy[k] - (k > WPN_PISTOL ? 36 : 24) - 2 * c;
    if (x < CX + 62) x = CX + 62;
    char num[4] = {(char)('1' + k), 0};
    kxu_key(x, y, 20, num, lab * (have ? 1 : 0.35f));
    if (eq) kxu_diamond(x + 30, y + 10, 4.5f, kxu_a(UI_GOLD, lab), 1);
    if (k && have) { snprintf(b, sizeof b, "%d / %d", H.clip[k], H.ammo[k]); d2_text_sh(FONT_COND, 15, x + (eq ? 40 : 27), y - 1, b, kxu_a(eq ? 0xFFF4DFAA : UI_CREAM, lab * (0.75f + 0.25f * c))); }
  }
  for (int k = 0; k < I.nit; k++) if (H.inv[I.items[k]] > 1) { snprintf(b, sizeof b, "\xc3\x97%d", H.inv[I.items[k]]); tag(WPN_COUNT + k, b, lab); }
  if (I.cur >= WPN_COUNT) { /* ramka wybranej przegródki */
    float x = kxu_to(kxu_id("inv-ramka", 0), I.sx[I.cur], I.sx[I.cur], 20), y = kxu_to(kxu_id("inv-ramka", 1), I.sy[I.cur], I.sy[I.cur], 20), r = I.sr[I.cur] + 2 + sinf(g_time * 4);
    x += I.bad ? sinf(I.bad * 1.4f) * 4 : 0;
    d2_corner(D2_STEP); d2_rrect_line(x - r, y - r * 0.92f, r * 2, r * 1.84f, 7, 1.8f, kxu_a(UI_GOLD, lab)); d2_corner(D2_ROUND);
  }
  /* kartka z opisem, pisana na maszynie */
  float px = 984 + 60 * (1 - e), py = 150, pw = 248, ph = 330;
  ui_paper(px, py, pw, ph, e);
  d2_rect(px + 18, py + 58, pw - 36, 1, kxu_a(0x80503820, e));
  const char *nm, *ds;
  if (I.cur < WPN_COUNT) {
    static const char *const WD_[WPN_COUNT] = {"Zawsze przy sobie i nigdy się nie zacinają. LPM bije, PPM trzyma gardę.", "Samopowtarzalny pistolet kalibru .45. Siedem naboi w magazynku. PPM celuje przez przyrządy.", "Strzelba na śrut. Z bliska nie zostawia pytań, z daleka tylko hałasuje.", "„Maszyna do pisania” z Chicago. Bęben na pięćdziesiąt naboi i odrzut, którego trzeba pilnować."};
    nm = WPN_NAMES[I.cur]; ds = slot_ok(I.cur) ? WD_[I.cur] : "Puste miejsce w walizce. Taką broń kupisz w lombardzie albo zdobędziesz po drodze.";
  } else { nm = S.items[I.items[I.cur - WPN_COUNT]].name; ds = S.items[I.items[I.cur - WPN_COUNT]].desc; }
  int n = d2_wrap(FONT_TYPE, 20, nm, pw - 40, ln, 2);
  for (int k = 0; k < n; k++) d2_text(FONT_TYPE, 20, px + 20, py + (n > 1 ? 10 : 22) + k * 22, ln[k], kxu_a(0xFF3A1210, e));
  n = d2_wrap(FONT_TYPE, 16.5f, ds, pw - 40, ln, 8);
  for (int k = 0; k < n; k++) d2_text(FONT_TYPE, 16.5f, px + 20, py + 72 + k * 22, ln[k], kxu_a(0xFF2A2420, e));
  const char *act_ = NULL;
  if (I.cur < WPN_COUNT) {
    if (slot_ok(I.cur)) act_ = H.weapon == I.cur ? "w ręku" : "weź do ręki";
    if (I.cur && slot_ok(I.cur)) snprintf(b, sizeof b, "W broni %d, w zapasie %d", H.clip[I.cur], H.ammo[I.cur]); else b[0] = 0;
  } else {
    ItemDef *d = &S.items[I.items[I.cur - WPN_COUNT]];
    act_ = d->type == IT_HEAL ? "użyj" : d->type == IT_AMMO ? "włóż do zapasu" : NULL;
    if (d->type == IT_HEAL) snprintf(b, sizeof b, "Zdrowie +%d, masz %d", d->power, H.inv[I.items[I.cur - WPN_COUNT]]); else if (d->type == IT_KEY) snprintf(b, sizeof b, "Rzecz ważna dla sprawy"); else snprintf(b, sizeof b, "Masz: %d", H.inv[I.items[I.cur - WPN_COUNT]]);
  }
  d2_text(FONT_TYPE, 15, px + 20, py + ph - 66, b, kxu_a(0xFF6A2018, e));
  if (act_) { float kw = kxu_key(px + 20, py + ph - 38, 24, "E", e); d2_text(FONT_TYPE, 16.5f, px + 30 + kw, py + ph - 36, act_, kxu_a(0xFF2A2420, e)); }
  /* stan */
  snprintf(b, sizeof b, "%d / %d", H.hp, H.mhp);
  kxu_caps(FONT_BOLD, 12, px, 508, "Zdrowie", 0.16f, kxu_a(UI_GREY, e)); d2_text_r(FONT_COND, 18, px + pw, 502, b, kxu_a(UI_CREAM, e));
  kxu_meter(px, 528, pw, 6, kxu_to(kxu_id("inv-hp", 0), H.mhp ? (float)H.hp / H.mhp : 0, 0, 7), 16, H.hp < H.mhp * 3 / 10 ? UI_RED : 0xFFC9A05A);
  snprintf(b, sizeof b, "%d", H.armor);
  kxu_caps(FONT_BOLD, 12, px, 550, "Kamizelka", 0.16f, kxu_a(UI_GREY, e)); d2_text_r(FONT_COND, 18, px + pw, 544, b, kxu_a(UI_CREAM, e));
  kxu_meter(px, 570, pw, 6, kxu_to(kxu_id("inv-hp", 1), H.armor / 100.0f, 0, 7), 16, UI_BLUE);
  snprintf(b, sizeof b, "$ %d", H.gold);
  kxu_caps(FONT_BOLD, 12, px, 594, "Gotówka", 0.16f, kxu_a(UI_GREY, e)); d2_text_r(FONT_COND, 24, px + pw, 584, b, kxu_a(0xFFF3E2B4, e));
  if (I.total > COLS * ROWS) { snprintf(b, sizeof b, "strona %d z %d", I.first / (COLS * ROWS) + 1, (I.total - 1) / (COLS * ROWS) + 1); kxu_hints_c(CX + CW / 2, 654, 13, "KOL|przewiń rzeczy", 1); }
  kxu_hints_r(UI_W - 48, UI_H - 34, 15, "1|–|4|broń|LPM|użyj|Tab|zamknij", e);
}
