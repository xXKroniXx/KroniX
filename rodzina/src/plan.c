/* Plan miasta (klawisz M): mapa w stylu drukowanego planu z lat 30. — ulice, budynki, tory, stacje kolejki „L”,
 * cel misji i własny znacznik. Ten sam ekran służy do wyboru stacji docelowej przy wejściu na peron. */
#include "engine.h"
#include "kx_ui.h"
#include <string.h>

#define PX 4 /* piksele tekstury na kafel */
static unsigned tex;
static int texMap = -1, tw, th;
static int station = -1, sel, cityMap = -1; /* station >= 0: wybór celu przejazdu */
static float zoom = 1, cxz = 0.5f, czz = 0.5f, vx, vy, vs; /* widok: skala, środek (0..1), lewy górny róg, piksele UI na kafel */
static Menu sm;
static int smap[CM_STATION];

static u32 plan_col(const MapDef *m, int x, int z) {
  switch (m->tiles[z][x]) {
    case '~': return 0xFF9CBCC4;
    case '.': case '+': case 'c': case 'C': case '-': case '|': return 0xFFF8F0DC;
    case ',': case '*': case 'L': case 'T': case 'J': return 0xFFE2D4B4;
    case ';': case '"': case 'N': return 0xFFB4C08E;
    case '^': return 0xFFB8B08E;
    case 'l': return 0xFFD0BE98;
    case 'v': return 0xFFEBDCA8;
    case '/': return 0xFFE6D6AC;
    case 'E': case ':': case '=': return 0xFFD4C49E;
    case 'U': case 'D': case 'G': case 'a': case '#': return 0xFFC09A74;
    case 'x': return 0xFFCDB48E;
    default: return tile_solid(m->tiles[z][x]) ? 0xFFC8AA84 : 0xFFD8C8A2;
  }
}
static void putpx(uint8_t *p, int x, int y, u32 c, float a) {
  if (x < 0 || y < 0 || x >= tw || y >= th) return;
  uint8_t *q = p + (y * tw + x) * 4;
  q[0] = (uint8_t)(q[0] + (((c >> 16) & 255) - q[0]) * a); q[1] = (uint8_t)(q[1] + (((c >> 8) & 255) - q[1]) * a); q[2] = (uint8_t)(q[2] + ((c & 255) - q[2]) * a);
}
static void disc(uint8_t *p, float x, float y, float r, u32 c) {
  for (int j = (int)(y - r - 1); j <= (int)(y + r + 1); j++) for (int i = (int)(x - r - 1); i <= (int)(x + r + 1); i++) {
    float d = r + 0.5f - sqrtf((i - x) * (i - x) + (j - y) * (j - y));
    if (d > 0) putpx(p, i, j, c, d > 1 ? 1 : d);
  }
}
static void stroke(uint8_t *p, float x0, float z0, float x1, float z1, float r, u32 c, int dash) {
  float dx = (x1 - x0) * PX, dz = (z1 - z0) * PX, l = sqrtf(dx * dx + dz * dz);
  for (float t = 0; t <= l; t += 0.7f) { if (dash && fmodf(t, dash * 2.0f) > dash) continue; disc(p, x0 * PX + dx * t / (l + 1e-5f), z0 * PX + dz * t / (l + 1e-5f), r, c); }
}
static void plan_make(int map) {
  const MapDef *m = &S.maps[map];
  const CityDef *G = m->city;
  tw = m->w * PX; th = m->h * PX;
  uint8_t *p = (uint8_t *)malloc((size_t)tw * th * 4);
  for (int y = 0; y < th; y++)
    for (int x = 0; x < tw; x++) {
      int tx = x / PX, tz = y / PX, c = m->tiles[tz][tx];
      u32 col = plan_col(m, tx, tz);
      float k = 1;
      /* cieniowanie wzgórz (światło z północnego zachodu) i obrys budynków oraz brzegów */
      float h0 = world_ground(tx + 0.5f, tz + 0.5f), h1 = world_ground(tx + 1.5f, tz + 1.5f);
      if (tx + 2 < m->w && tz + 2 < m->h && fabsf(h1 - h0) > 0.02f) k += CLAMP((h0 - h1) * 0.16f, -0.28f, 0.2f);
      int bld = tile_solid(c) && c != '~' && c != 'T' && c != 'L' && c != 'N' && c != '^';
      for (int q = 0; q < 4; q++) {
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        int nx = x + D[q][0], ny = y + D[q][1];
        if (nx < 0 || ny < 0 || nx >= tw || ny >= th) continue;
        int e = m->tiles[ny / PX][nx / PX], b2 = tile_solid(e) && e != '~' && e != 'T' && e != 'L' && e != 'N' && e != '^';
        if (bld && !b2) k *= 0.72f; else if ((c == '~') != (e == '~')) k *= 0.8f;
      }
      k *= 0.97f + ((x * 7919 ^ y * 104729) >> 3 & 7) * 0.006f; /* faktura papieru */
      uint8_t *q = p + (y * tw + x) * 4;
      q[0] = (uint8_t)CLAMP(((col >> 16) & 255) * k, 0, 255); q[1] = (uint8_t)CLAMP(((col >> 8) & 255) * k, 0, 255); q[2] = (uint8_t)CLAMP((col & 255) * k, 0, 255); q[3] = 255;
    }
  for (int i = 0; i < G->npath; i++) { /* autostrada i droga górska */
    const CPath *c = &G->path[i];
    for (int pass = 0; pass < 2; pass++)
      for (int k = 0; k + 1 < c->n; k++) stroke(p, G->pt[c->p0 + k].x, G->pt[c->p0 + k].z, G->pt[c->p0 + k + 1].x, G->pt[c->p0 + k + 1].z, (c->typ == 'H' ? 9.0f : 4.0f) - pass * 2, pass ? (c->typ == 'H' ? 0xFFE8B45A : 0xFFF4E6C0) : 0xFF8A6A3A, 0);
  }
  for (int i = 0; i < G->nrail; i++) /* kolejka „L” */
    for (int pass = 0; pass < 2; pass++)
      for (int k = 0; k + 1 < G->rail[i].n; k++) { const CPt *a = &G->pt[G->rail[i].p0 + k]; stroke(p, a[0].x, a[0].z, a[1].x, a[1].z, pass ? 1.2f : 2.6f, pass ? 0xFFF4E8D0 : 0xFF3A2C28, pass ? 6 : 0); }
  if (g_render) tex = r_tex2d(tw, th, p, 1);
  free(p);
  texMap = map;
}

static void plan_open(void) {
  cityMap = -1;
  for (int i = 0; i < S.nmaps; i++) if (S.maps[i].city) cityMap = i;
  if (cityMap < 0 || W.map != cityMap) { ui_toast("Plan miasta działa tylko na ulicy."); sfx_play(SFX_CANCEL); return; }
  if (texMap != cityMap) plan_make(cityMap);
  zoom = station >= 0 ? 1 : 2.2f;
  cxz = W.px / S.maps[cityMap].w; czz = W.pz / S.maps[cityMap].h;
  game_set_mode(MODE_PLAN);
  sfx_play(SFX_OK);
}
void ui_open_plan(void) { station = -1; plan_open(); }
void ui_open_stations(int from) {
  int r0, r;
  station = from; sel = -1;
  town_station_s(from, &r0);
  menu_init(&sm);
  int k = 0;
  for (int pass = 0; pass < 2; pass++) /* najpierw ta sama linia */
    for (int i = 0; i < town_station_count(); i++) {
      town_station_s(i, &r);
      if (i == from || (r == r0) != (pass == 0)) continue;
      char b[64];
      snprintf(b, sizeof b, "%s%s", town_station_name(i), pass ? "  (przesiadka)" : "");
      menu_add(&sm, b, 1);
      smap[k++] = i;
    }
  menu_add(&sm, "Rezygnuję", 1);
  smap[k] = -1;
  plan_open();
}

static void view_calc(void) {
  const MapDef *m = &S.maps[cityMap];
  float x0 = station >= 0 ? 380 : 40, w = UI_W - x0 - 40, h = UI_H - 130;
  float fit = fminf(w / m->w, h / m->h);
  vs = fit * zoom;
  float W2 = m->w * vs, H2 = m->h * vs;
  float cx = x0 + w / 2, cy = 84 + h / 2;
  vx = cx - cxz * W2; vy = cy - czz * H2;
  if (W2 <= w) vx = cx - W2 / 2; else vx = CLAMP(vx, x0 + w - W2, x0);
  if (H2 <= h) vy = cy - H2 / 2; else vy = CLAMP(vy, 84 + h - H2, 84);
}
void plan_update(void) {
  const MapDef *m = &S.maps[cityMap];
  view_calc();
  if (station >= 0) {
    int r = menu_input(&sm);
    if (sm.cur < sm.n) sel = smap[sm.cur];
    if (r == -2 || (r >= 0 && smap[r] < 0)) { game_set_mode(MODE_WORLD); return; }
    if (r >= 0) {
      if (H.gold < 1) { ui_toast("Bilet kosztuje 1 $."); return; }
      H.gold--;
      int to = smap[r];
      game_set_mode(MODE_WORLD);
      H.clock = (H.clock + 6) % 1440;
      if (!streetlife_board(station, to)) { /* inna linia: przejazd z przesiadką w skrócie */
        float x, z, y;
        if (town_station_spot(to, 0, &x, &z, &y)) {
          W.trans = 1; W.tExact = 1; W.tMap = W.map; W.tX = (int)floorf(x); W.tY = (int)floorf(z); W.tDir = DIR_DOWN;
          W.tPx = x; W.tPz = z; W.tYaw = y;
          H.clock = (H.clock + 12) % 1440;
        }
        sfx_play(SFX_TRAIN);
      } else { char b[96]; snprintf(b, sizeof b, "Kierunek: %s", town_station_name(to)); ui_toast(b); }
    }
    return;
  }
  if (in.pressed[BTN_B] || in.pressed[BTN_MAP]) { sfx_play(SFX_CANCEL); game_set_mode(MODE_WORLD); return; }
  if (in.pressed[BTN_WNEXT] || in.pressed[BTN_JUMP]) {
    if (in.mx >= 0) { cxz = CLAMP((in.mx - vx) / (m->w * vs), 0, 1); czz = CLAMP((in.my - vy) / (m->h * vs), 0, 1); }
    zoom = zoom > 3 ? 1 : zoom > 1.5f ? 4.0f : 2.2f;
    sfx_play(SFX_BLIP);
  }
  float sp = 0.012f / zoom;
  if (in.held[BTN_LEFT]) cxz -= sp;
  if (in.held[BTN_RIGHT]) cxz += sp;
  if (in.held[BTN_UP]) czz -= sp * 1.5f;
  if (in.held[BTN_DOWN]) czz += sp * 1.5f;
  cxz = CLAMP(cxz, 0, 1); czz = CLAMP(czz, 0, 1);
  if (in.click && in.my > 84 && in.my < UI_H - 46) { /* własny znacznik: klik stawia, klik na nim usuwa */
    float x = (in.mx - vx) / vs, z = (in.my - vy) / vs;
    if (W.way && fabsf(x - W.wayX) + fabsf(z - W.wayZ) < 14 / vs) W.way = 0;
    else if (x > 0 && z > 0 && x < m->w && z < m->h) { W.way = 1; W.wayX = x; W.wayZ = z; }
    sfx_play(SFX_BLIP);
  }
}

/* napisy na planie: zbierane, układane od najważniejszych; kolejny nie wchodzi na poprzedni */
#define NLAB 160
static struct { char s[48]; float x, y, w, h, size; int font, prio; u32 col; } lab[NLAB];
static int nlab;
static void label_c(int prio, int font, float size, float x, float y, const char *s, u32 col) {
  if (nlab >= NLAB) return;
  float w = d2_text_w(font, size, s) + 8;
  snprintf(lab[nlab].s, sizeof lab[0].s, "%s", s);
  lab[nlab].x = x; lab[nlab].y = y; lab[nlab].w = w; lab[nlab].h = size + 3; lab[nlab].size = size; lab[nlab].font = font; lab[nlab].prio = prio; lab[nlab].col = col;
  nlab++;
}
static void labels_flush(void) {
  static int done[NLAB]; int nd = 0;
  for (int p = 0; p < 4; p++) for (int i = 0; i < nlab; i++) if (lab[i].prio == p) {
    int hit = 0;
    for (int k = 0; k < nd && !hit; k++) { int j = done[k]; hit = fabsf(lab[i].x - lab[j].x) < (lab[i].w + lab[j].w) * 0.5f + 4 && fabsf(lab[i].y + lab[i].h * 0.5f - lab[j].y - lab[j].h * 0.5f) < (lab[i].h + lab[j].h) * 0.5f + 2; }
    if (hit) continue;
    done[nd++] = i;
    d2_rrect(lab[i].x - lab[i].w / 2, lab[i].y + 1, lab[i].w, lab[i].h, 3, 0xB8F4EAD0);
    d2_text_c(lab[i].font, lab[i].size, lab[i].x, lab[i].y, lab[i].s, lab[i].col);
  }
  nlab = 0;
}
void plan_draw(void) {
  const MapDef *m = &S.maps[cityMap];
  const CityDef *G = m->city;
  view_calc();
  float x0 = station >= 0 ? 380 : 40, w = UI_W - x0 - 40, h = UI_H - 130;
  ui_back(0.62f);
  d2_text_sh(FONT_SERIF, 40, 40, 22, station >= 0 ? "Kolejka „L”" : "Plan miasta Chicago, 1932", UI_GOLD);
  d2_shadow(x0, 84, w, h, 4, 18, 0xC0000000);
  d2_rect(x0, 84, w, h, 0xFFE4D6B4);
  d2_clip(x0, 84, w, h);
  d2_image(tex, vx, vy, m->w * vs, m->h * vs, 0, 0, 1, 1, 0xFFFFFFFF);
  /* nazwy ulic wzdłuż osi (tylko w zbliżeniu) i dzielnic */
  if (vs > 5) for (int i = 0; i < G->nst; i++) {
    const CStreet *s = &G->st[i];
    float c = s->pos + s->sw + s->rw * 0.5f;
    c = s->pos + (s->sw * 2 + s->rw) * 0.5f;
    for (float t = s->a + 14; t < s->b - 6; t += 44) {
      float X = vx + (s->ns ? c : t) * vs, Y = vy + (s->ns ? t : c) * vs;
      if (X < x0 || X > x0 + w || Y < 84 || Y > 84 + h) continue;
      label_c(3, FONT_SANS, 12, X, Y - 8, s->name, 0xFF6A4A30);
    }
  }
  for (int i = 0; i < S.nregions; i++) {
    const Region *r = &S.regions[i];
    if (r->map != cityMap) continue;
    char b[64];
    snprintf(b, sizeof b, "%s", r->name);
    char *d = strstr(b, " — ");
    if (d) *d = 0;
    float X = vx + (r->x + r->w * 0.5f) * vs, Y = vy + (r->y + r->h * 0.5f) * vs;
    if (r->w * vs < 60 && zoom < 1.5f) continue;
    label_c(1, FONT_SERIF, zoom > 1.5f ? 22 : 16, X, Y - 12, b, 0xFF5A2A20);
  }
  for (int i = 0; i < G->nsta; i++) {
    float X = vx + G->sta[i].x * vs, Y = vy + G->sta[i].z * vs;
    int hot = station >= 0 && (i == sel || i == station);
    d2_circle(X, Y, hot ? 9 : 6.5f, 0xFF2A1C18); d2_circle(X, Y, hot ? 6.5f : 4.2f, i == station ? 0xFF3A8A4A : hot ? 0xFFD8B26A : 0xFFF4E8D0);
    if (station >= 0 || zoom > 1.5f) label_c(2, FONT_BOLD, 14, X, Y - 26, G->sta[i].name, 0xFF2A1C18);
  }
  { /* ważne adresy i własne auta */
    static const struct { const char *map, *txt; u32 c; } POI[] = {
      {"komenda", "Policja", 0xFF2A4A8A}, {"szpital", "Szpital", 0xFFB02020}, {"salon_aut", "Salon aut", 0xFF2A7A4A}, {"warsztat", "Warsztat", 0xFF7A5A20}};
    for (int i = 0; i < m->nents; i++) {
      const EntDef *d = &m->ents[i];
      if (d->type != ENT_WARP || d->toMap < 0) continue;
      for (int k = 0; k < 4; k++) if (!strcmp(S.maps[d->toMap].id, POI[k].map)) {
        float X = vx + (d->x + 0.5f) * vs, Y = vy + (d->y + 0.5f) * vs;
        d2_rrect(X - 7, Y - 7, 14, 14, 3, 0xFF2A1C18); d2_rrect(X - 5, Y - 5, 10, 10, 2, POI[k].c);
        if (zoom > 1.5f) label_c(0, FONT_BOLD, 14, X, Y + 8, POI[k].txt, POI[k].c);
      }
    }
    static const struct { int kind; const char *t, *txt; u32 c; } PL[2] = {{DK_GASSTATION, "B", "Benzyna", 0xFFC25A18}, {DK_PARKROW, "P", "Parking", 0xFF2A5A9A}};
    for (int q = 0; q < 2; q++) { float gx, gz; for (int i = 0; town_place(i, PL[q].kind, &gx, &gz); i++) {
      float X = vx + gx * vs, Y = vy + gz * vs, r = zoom > 1.5f ? 10 : 7;
      d2_circle(X, Y, r + 1.5f, 0xFF2A1C18); d2_circle(X, Y, r, PL[q].c); d2_text_c(FONT_BOLD, r * 1.5f, X, Y - r * 0.95f, PL[q].t, 0xFFF8F0DC);
      if (zoom > 2.2f) label_c(0, FONT_BOLD, 13, X, Y + 10, PL[q].txt, PL[q].c);
    } }
    float ox, oz;
    for (int k = 0, r; (r = garage_marker(k, &ox, &oz)) != 0; k++) {
      if (r < 0) continue;
      float X = vx + ox * vs, Y = vy + oz * vs;
      d2_rrect(X - 9, Y - 6, 18, 12, 4, 0xFF2A1C18); d2_rrect(X - 7, Y - 4, 14, 8, 3, 0xFF3AA060);
    }
    const char *lab;
    for (int k = 0; domy_flats(k, &ox, &oz, &lab); k++) { /* własne mieszkania: domek z dachem */
      float X = vx + ox * vs, Y = vy + oz * vs;
      d2_rrect(X - 9, Y - 5, 18, 14, 3, 0xFF2A1C18); d2_rrect(X - 7, Y - 2, 14, 9, 1, 0xFFE8C878);
      for (int i = 0; i < 7; i++) d2_rect(X - 9 + i * 1.3f, Y - 3 - i, 18 - i * 2.6f, 1.2f, 0xFF8A2E24);
      d2_rect(X - 2, Y + 1, 4, 6, 0xFF5A3018);
      if (zoom > 1.8f) label_c(0, FONT_BOLD, 13, X, Y + 11, lab, 0xFFE8C878);
    }
  }
  labels_flush();
  float p = 0.7f + 0.3f * sinf(g_time * 5), gx, gz;
  if (world_marker_pos(&gx, &gz)) { float X = vx + gx * vs, Y = vy + gz * vs; d2_circle(X, Y, 11, 0xFF2A1C18); d2_circle(X, Y, 8.5f, WITH_A(0xE8A020, (int)(155 + 100 * p))); d2_text_c(FONT_BOLD, 15, X, Y - 9, "!", 0xFF2A1C18); }
  if (W.way) { float X = vx + W.wayX * vs, Y = vy + W.wayZ * vs; d2_circle(X, Y, 8, 0xFF2A1C18); d2_circle(X, Y, 5.5f, 0xFF3A78B8); }
  { /* gracz: strzałka w kierunku patrzenia */
    float X = vx + W.px * vs, Y = vy + W.pz * vs, fx = sinf(W.yaw), fy = cosf(W.yaw);
    d2_circle(X, Y, 10, 0xFF2A1C18); d2_circle(X, Y, 8, 0xFFB02020);
    d2_line(X - fx * 5, Y - fy * 5, X + fx * 14, Y + fy * 14, 3.5f, 0xFF2A1C18); d2_line(X - fx * 4, Y - fy * 4, X + fx * 12, Y + fy * 12, 2, 0xFFFFF0D0);
  }
  d2_noclip();
  d2_hgrad(x0, 84, 40, h, 0x38301808, 0x00301808); d2_hgrad(x0 + w - 40, 84, 40, h, 0x00301808, 0x38301808); d2_grad(x0, 84, w, 26, 0x30301808, 0x00301808); d2_grad(x0, 84 + h - 40, w, 40, 0x00301808, 0x40301808);
  for (int k = 1; k < 4; k++) { float X = x0 + w * k / 4; d2_hgrad(X - 9, 84, 9, h, 0x00301808, 0x20301808); d2_hgrad(X, 84, 7, h, 0x28FFFFFF, 0x00FFFFFF); } /* zagięcia składanego planu */
  d2_rrect_line(x0 - 3, 81, w + 6, h + 6, 2, 2, 0xFF8A6A3A); d2_rrect_line(x0 - 8, 76, w + 16, h + 16, 2, 1, 0x80D8B26A);
  if (station >= 0) {
    char b[80];
    snprintf(b, sizeof b, "Stacja %s  •  bilet 1 $", town_station_name(station));
    d2_text_sh(FONT_SANS, 17, 40, 76, b, UI_GREY);
    menu_draw(&sm, 40, 112, 300);
  } else {
    kxu_hints(40, UI_H - 34, 15, "KOL|przybliżenie|W||A||S||D|przesuń|LPM|własny znacznik|M|zamknij", 1);
    if (in.mx >= x0 && in.my >= 84 && in.my < 84 + h) { /* co jest pod kursorem */
      float x = (in.mx - vx) / vs, z = (in.my - vy) / vs;
      const char *ns = town_street_name(x, z, 1), *ew = town_street_name(x, z, 0);
      int r = region_at(cityMap, x, z);
      char b[128] = "";
      if (ns && ew) snprintf(b, sizeof b, "%s / %s", ns, ew); else if (ns || ew) snprintf(b, sizeof b, "%s", ns ? ns : ew); else if (r >= 0) snprintf(b, sizeof b, "%s", S.regions[r].name);
      if (b[0]) d2_text_r(FONT_BOLD, 18, UI_W - 40, 40, b, UI_CREAM);
    }
  }
}
