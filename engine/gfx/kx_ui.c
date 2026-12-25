/* KroniX Engine — animowany interfejs 2D (patrz kx_ui.h) */
#include "kx_ui.h"
#include "render.h"
#include <stdio.h>
#include <string.h>

KxuTheme g_kxu = {0xF21C1612, 0xF20E0B09, 0xFFD8B26A, 0xFFF4DFAA, 0xFF8A6B38, 0xFFF3EADA, 0xFFBCAF9A, 0xFF7A7062, 0xFF9DBF7E, 0xFFE0564A, 0xFF8FB4CC, 0xFF7B1E2B,
                  FONT_SANS, FONT_BOLD, FONT_SERIF, FONT_COND, D2_STEP, 9};
int g_kxu_snap;

/* ---------------------------------------------------------------- ruch */
#define NST 512
static struct { uint32_t id; float v, seen, born; } st[NST];
static float now, dtv;
void kxu_begin(void) {
  float d = g_time - now;
  now = g_time;
  dtv = d < 0 ? 0 : d > 0.1f ? 0.1f : d;
}
float kxu_dt(void) { return dtv; }
uint32_t kxu_id(const char *s, int n) {
  uint32_t h = 2166136261u;
  while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
  h = (h ^ (uint32_t)n) * 16777619u;
  h ^= h >> 15;
  return h ? h : 1;
}
static int slot(uint32_t id, float start) {
  int best = 0;
  for (int k = 0; k < 16; k++) {
    int i = (id + (uint32_t)k * 7u) % NST;
    if (st[i].id == id) {
      if (now - st[i].seen > 0.4f || now < st[i].seen) { st[i].v = start; st[i].born = now; }
      return i;
    }
    if (k == 0 || !st[i].id || (st[best].id && st[i].seen < st[best].seen)) best = i;
    if (!st[i].id) break;
  }
  st[best].id = id; st[best].v = start; st[best].born = now; st[best].seen = now;
  return best;
}
float kxu_to(uint32_t id, float target, float start, float speed) {
  int i = slot(id, start);
  if (g_kxu_snap) st[i].v = target;
  if (st[i].seen != now || st[i].born == now) st[i].v += (target - st[i].v) * (1 - expf(-speed * dtv));
  if (fabsf(target - st[i].v) < 0.0015f) st[i].v = target;
  st[i].seen = now;
  return st[i].v;
}
float kxu_age(uint32_t id) {
  int i = slot(id, 0);
  st[i].seen = now;
  return g_kxu_snap ? 100 : now - st[i].born;
}
void kxu_forget(uint32_t id) { for (int k = 0; k < 16; k++) { int i = (id + (uint32_t)k * 7u) % NST; if (st[i].id == id) st[i].id = 0; } }
float kxu_out(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; t = 1 - t; return 1 - t * t * t; }
float kxu_back(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; t -= 1; return 1 + 2.2f * t * t * t + 1.2f * t * t; }
uint32_t kxu_a(uint32_t c, float a) {
  a = a < 0 ? 0 : a > 1 ? 1 : a;
  return (c & 0xFFFFFFu) | (uint32_t)((c >> 24) * a + 0.5f) << 24;
}
uint32_t kxu_mix(uint32_t a, uint32_t b, float t) {
  uint32_t r = 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  for (int s = 0; s < 32; s += 8) { float x = (float)((a >> s) & 255), y = (float)((b >> s) & 255); r |= (uint32_t)(x + (y - x) * t + 0.5f) << s; }
  return r;
}

/* ---------------------------------------------------------------- tekst */
const char *kxu_upper(const char *s) {
  static char buf[8][256];
  static int k;
  char *o = buf[k = (k + 1) & 7];
  int n = 0;
  while (*s && n < 252) {
    unsigned char c = (unsigned char)*s;
    if (c == '{' && s[1] && s[2] == '}') { o[n++] = *s++; o[n++] = *s++; o[n++] = *s++; continue; } /* kod koloru */
    if (c < 0x80) { o[n++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c); s++; continue; }
    if ((c & 0xE0) == 0xC0 && s[1]) {
      int cp = (c & 0x1F) << 6 | (s[1] & 0x3F);
      if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 32;
      else if (cp >= 0x100 && cp < 0x180) { /* pary wielka/mała; w środku bloku zmienia się parzystość */
        int odd = (cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E);
        if (odd ? !(cp & 1) : (cp & 1)) cp--;
      }
      o[n++] = (char)(0xC0 | cp >> 6); o[n++] = (char)(0x80 | (cp & 0x3F));
      s += 2;
      continue;
    }
    o[n++] = *s++;
  }
  o[n] = 0;
  return o;
}
void kxu_caps(int f, float sz, float x, float y, const char *s, float tr, uint32_t col) { d2_track(tr); d2_text_sh(f, sz, x, y, kxu_upper(s), col); d2_track(0); }
float kxu_caps_w(int f, float sz, const char *s, float tr) { d2_track(tr); float w = d2_text_w(f, sz, kxu_upper(s)); d2_track(0); return w; }
void kxu_caps_c(int f, float sz, float cx, float y, const char *s, float tr, uint32_t col) { kxu_caps(f, sz, cx - kxu_caps_w(f, sz, s, tr) * 0.5f, y, s, tr, col); }
void kxu_caps_r(int f, float sz, float xr, float y, const char *s, float tr, uint32_t col) { kxu_caps(f, sz, xr - kxu_caps_w(f, sz, s, tr), y, s, tr, col); }

/* ---------------------------------------------------------------- elementy */
void kxu_backdrop(unsigned tex, float dark, uint32_t tint) {
  float s = g_uiScale > 0 ? g_uiScale : 1, x = -g_uiOffX / s, y = -g_uiOffY / s, w = g_winW / s, h = g_winH / s;
  if (tex) d2_image(tex, x, y, w, h, 0, 1, 1, 0, 0xFFFFFFFF);
  d2_rect(x, y, w, h, kxu_a(tint, dark));
  d2_grad(x, y, w, h * 0.45f, kxu_a(0xFF000000, 0.45f * dark), 0);
  d2_grad(x, y + h * 0.55f, w, h * 0.45f, 0, kxu_a(0xFF000000, 0.6f * dark));
}
void kxu_diamond(float cx, float cy, float r, uint32_t col, int filled) {
  if (filled) {
    float d = r * 1.4142f; /* kwadrat obrócony o 45 stopni: gruba, gładka kreska */
    d2_line(cx - r * 0.5f, cy - r * 0.5f, cx + r * 0.5f, cy + r * 0.5f, d, col);
  } else {
    d2_line(cx - r, cy, cx, cy - r, 1.4f, col); d2_line(cx, cy - r, cx + r, cy, 1.4f, col);
    d2_line(cx + r, cy, cx, cy + r, 1.4f, col); d2_line(cx, cy + r, cx - r, cy, 1.4f, col);
  }
}
void kxu_rule(float x, float y, float w, float a) {
  uint32_t c = kxu_a(g_kxu.accent, a * 0.75f), z = g_kxu.accent & 0xFFFFFF;
  float m = x + w * 0.5f;
  d2_hgrad(x, y - 0.6f, w * 0.5f - 11, 1.2f, z, c);
  d2_hgrad(m + 11, y - 0.6f, w * 0.5f - 11, 1.2f, c, z);
  kxu_diamond(m, y, 4.5f, kxu_a(g_kxu.accent, a), 1);
  kxu_diamond(m, y, 8, kxu_a(g_kxu.accent, a * 0.5f), 0);
}
void kxu_fan(float cx, float cy, float r, float a0, float sweep, int rays, uint32_t col) {
  uint32_t z = col & 0xFFFFFF;
  for (int i = 0; i < rays; i++) {
    float a = a0 + sweep * (i + 0.5f) / rays, h = sweep / rays * 0.25f;
    float p[8] = {cx, cy, cx, cy, cx + sinf(a + h) * r, cy - cosf(a + h) * r, cx + sinf(a - h) * r, cy - cosf(a - h) * r};
    uint32_t c[4] = {col, col, z, z};
    d2_quad(p, c);
  }
}
void kxu_panel(float x, float y, float w, float h, float a) {
  float r = g_kxu.radius;
  d2_shadow(x, y + 6, w, h, 10, 26, kxu_a(0xB0000000, a));
  d2_corner(g_kxu.corner);
  d2_rrect_grad(x, y, w, h, r, kxu_a(g_kxu.panelTop, a), kxu_a(g_kxu.panelBot, a));
  d2_rrect_line(x, y, w, h, r, 1.4f, kxu_a(g_kxu.accent, a * 0.7f));
  if (w > 200 && h > 120) d2_rrect_line(x + 6, y + 6, w - 12, h - 12, r, 0.9f, kxu_a(g_kxu.accent, a * 0.22f));
  d2_corner(D2_ROUND);
}
void kxu_chip(float x, float y, float w, float h, float a) {
  d2_shadow(x, y, w, h, 6, 10, kxu_a(0x70000000, a));
  d2_corner(D2_CHAMFER);
  d2_rrect(x, y, w, h, 6, kxu_a(g_kxu.panelBot, a * 0.82f));
  d2_corner(D2_ROUND);
}
void kxu_soft(float x, float y, float w, float h, float a) { float f = h * 0.42f > 34 ? 34 : h * 0.42f; d2_shadow(x, y, w, h, h * 0.5f, f, kxu_a(0xFF080504, a)); }
void kxu_select(float x, float y, float w, float h, float k) {
  if (k <= 0.005f) return;
  d2_hgrad(x, y, w * (0.35f + 0.65f * k), h, kxu_a(g_kxu.mark, k * 0.92f), g_kxu.mark & 0xFFFFFF);
  d2_rect(x, y + h * 0.5f * (1 - k), 3, h * k, kxu_a(g_kxu.accent, k));
  d2_hgrad(x, y, w * 0.8f * k, 1, kxu_a(g_kxu.accent, k * 0.5f), g_kxu.accent & 0xFFFFFF);
  d2_hgrad(x, y + h - 1, w * 0.8f * k, 1, kxu_a(g_kxu.accent, k * 0.5f), g_kxu.accent & 0xFFFFFF);
}
void kxu_meter(float x, float y, float w, float h, float v, int seg, uint32_t col) {
  v = v < 0 ? 0 : v > 1 ? 1 : v;
  if (!seg) {
    d2_rrect(x, y, w, h, h * 0.5f, 0x90000000);
    if (v > 0) d2_rrect(x, y, w * v < h ? h : w * v, h, h * 0.5f, col);
    return;
  }
  float sw = w / seg;
  for (int i = 0; i < seg; i++) {
    float f = v * seg - i;
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    d2_rect(x + i * sw, y, sw - 2, h, 0x80000000);
    if (f > 0) d2_rect(x + i * sw, y, (sw - 2) * f, h, col);
  }
}

/* ---------------------------------------------------------------- klawisze */
static int mouse_kind(const char *s) { return !strcmp(s, "LPM") ? 1 : !strcmp(s, "PPM") ? 2 : !strcmp(s, "KOL") ? 3 : 0; }
float kxu_key_w(float h, const char *s) {
  if (mouse_kind(s)) return h * 0.72f;
  float w = d2_text_w(FONT_BOLD, h * 0.6f, s) + h * 0.55f;
  return w < h ? h : w;
}
float kxu_key(float x, float y, float h, const char *s, float a) {
  float w = kxu_key_w(h, s);
  int m = mouse_kind(s);
  uint32_t ivory = kxu_a(0xFFF0E7D4, a), ink = kxu_a(0xFF1A130E, a);
  if (m) {
    float r = w * 0.5f, cx = x + r;
    d2_rrect(x, y, w, h, r, ivory);
    d2_rrect(x + 1.6f, y + 1.6f, w - 3.2f, h - 3.2f, r - 1.6f, ink);
    uint32_t hi = kxu_a(g_kxu.accent, a);
    if (m == 1) { d2_clip(x, y, r, h * 0.42f); d2_rrect(x + 3, y + 3, w - 6, h - 6, r - 3, hi); d2_noclip(); }
    if (m == 2) { d2_clip(cx, y, r, h * 0.42f); d2_rrect(x + 3, y + 3, w - 6, h - 6, r - 3, hi); d2_noclip(); }
    d2_rect(cx - 0.6f, y + 2, 1.2f, h * 0.4f, ivory);
    d2_rect(x + 2, y + h * 0.42f, w - 4, 1.2f, ivory);
    d2_rrect(cx - 1.8f, y + h * 0.13f, 3.6f, h * 0.22f, 1.8f, m == 3 ? hi : ivory);
    return w;
  }
  d2_rrect(x, y + 1.5f, w, h, h * 0.2f, kxu_a(0xFF5A4A34, a));
  d2_rrect_grad(x, y, w, h - 1.5f, h * 0.2f, ivory, kxu_a(0xFFD6C6A6, a));
  float fs = h * 0.6f;
  d2_text(FONT_BOLD, fs, x + (w - d2_text_w(FONT_BOLD, fs, s)) * 0.5f, y + (h - 1.5f) * 0.5f - fs * 0.6f, s, ink);
  return w;
}
static float hints(float x, float y, float sz, const char *spec, float a, int draw) {
  char tok[64];
  float cx = x, kh = sz * 1.45f;
  int key = 1;
  while (*spec) {
    int n = 0;
    while (*spec && *spec != '|') { if (n < 63) tok[n++] = *spec; spec++; }
    tok[n] = 0;
    if (*spec == '|') spec++;
    if (key) { if (n) { if (draw) kxu_key(cx, y - kh * 0.5f, kh, tok, a); cx += kxu_key_w(kh, tok) + sz * 0.45f; } }
    else {
      if (draw) d2_text_sh(FONT_SANS, sz, cx, y - sz * 0.62f, tok, kxu_a(g_kxu.muted, a));
      cx += n ? d2_text_w(FONT_SANS, sz, tok) + sz * 1.5f : -sz * 0.15f; /* pusta podpowiedź: klawisze obok siebie */
    }
    key = !key;
  }
  return cx - x - sz * 1.5f;
}
float kxu_hints(float x, float y, float sz, const char *s, float a) { return hints(x, y, sz, s, a, 1); }
void kxu_hints_r(float xr, float y, float sz, const char *s, float a) { hints(xr - hints(0, 0, sz, s, 0, 0), y, sz, s, a, 1); }
void kxu_hints_c(float cx, float y, float sz, const char *s, float a) { hints(cx - hints(0, 0, sz, s, 0, 0) * 0.5f, y, sz, s, a, 1); }
