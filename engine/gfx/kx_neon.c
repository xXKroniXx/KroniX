/* KroniX Engine — neony z rurek (opis w kx_neon.h) */
#include "kx_neon.h"
#include <math.h>
#include <string.h>
/* Krój: siatka 8 x 12, punkt = dwa znaki (x 0..8, y 0..c), '/' = nowa kreska, na początku kreski '(' = duże łuki, '@' = duże łuki i kształt zamknięty */
static const char *GL_AZ[26] = {
  "004c80/1575", "000c/(0c7c7606/(06868000", "(8a8c0c008082", "000c/(0c8c8000", "8c0c0080/0666", "8c0c00/0666", "(8a8c0c00808656", "000c/808c/0686", "404c", "(8c800003", "000c/8c05/3780", "0c0080", "000c448c80",
  "000c808c", "@060c8c8000", "000c/(0c8c8606", "@060c8c8000/5381", "000c/(0c8c8606/4680", "(8a8c0c0686800002", "0c8c/404c", "(0c00808c", "0c408c", "0c2049608c", "0c80/008c", "0c468c/4640", "0c8c0080"};
static const char *GL_09[10] = {"@060c8c8000", "2a4c40", "(0a0c8c860080", "(0a0c8c8747/(4787800002", "606c0484", "(8c0c0787800002", "(8c0c00808606", "0c8c30", "@060c8c86/@06868000", "(00808c0c0686"};
static int hx(char c) { return c >= 'a' ? c - 'a' + 10 : c - '0'; }
static const char *glyph(char c) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 32);
  if (c >= 'A' && c <= 'Z') return GL_AZ[c - 'A']; if (c >= '0' && c <= '9') return GL_09[c - '0'];
  return c == '-' ? "1676" : c == '\'' ? "0c08" : c == '.' ? "0001" : c == '!' ? "0c04/0100" : c == '/' ? "008c" : "";
}
static float gl_width(char c) { const char *g = glyph(c); if (!*g) return 4; int m = 0; for (; *g; g++) { if (*g == '/' || *g == '(' || *g == '@') continue; if (!g[1]) break; if (hx(*g) > m) m = hx(*g); g++; } return (float)m; }
#define ODST 3.4f /* przerwa między literami */
float kxne_width(const char *s, float h) { float w = 0; for (const char *c = s; *c; c++) w += gl_width(*c) + (c[1] ? ODST : 0); return w * h / 12; }
float kxne_flicker(float time, float p) {
  if (p <= 0) return 1; float q = time * 0.13f + p * 37.0f, f = q - floorf(q); if (f > 0.22f) return 1;
  float h = sinf(floorf(time * 11.0f) * 12.9898f + p * 78.2f) * 437.58f; return h - floorf(h) > 0.45f ? 1.0f : 0.10f;
}
static void vtx(Vert *v, V3 p, V3 n, float u, float w, const KxneTube *t) {
  memset(v, 0, sizeof *v); v->p[0] = p.x; v->p[1] = p.y; v->p[2] = p.z; v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z; v->uv[0] = u; v->uv[1] = w; v->uv[2] = (float)P_.layer;
  uint32_t c = t->paint ? P_.col : t->col; v->c[0] = (uint8_t)(c >> 16); v->c[1] = (uint8_t)(c >> 8); v->c[2] = (uint8_t)c; v->c[3] = t->paint ? (uint8_t)(P_.emis * 255) : 255;
  v->bone = (uint8_t)P_.bone; v->flags = t->paint ? (uint8_t)P_.flags : VF_NIGHT | VF_FIRE;
}
#define MAXP 96
/* łamana po zaokrągleniu rogów -> rurka; p w układzie napisu (x w prawo, y w górę) */
static void tube(MB *o, V3 at, V3 X, V3 Y, const float (*p)[2], int n, int closed, const KxneTube *t) {
  V3 Z = v3norm(v3cross(X, Y)); int m = closed ? n : n - 1; if (n < 2) return; float ph = t->paint ? 0 : fminf(fmaxf(t->blink, 0), 0.996f);
#define PT(i) v3add(at, v3add(v3mul(X, p[i][0]), v3mul(Y, p[i][1])))
  if (t->lod && !t->paint) { P_.layer = 0; for (int i = 0; i < m; i++) { int from = o->n; mb_wire(o, PT(i), PT((i + 1) % n), t->r); for (int k = from; k < o->n; k++) { Vert *v = &o->v[k]; float u = v->uv[0]; V3 q = v3(v->n[0], v->n[1], v->n[2]), a = v3(v->p[0], v->p[1], v->p[2]); vtx(v, a, q, u, ph, t); v->bone = VB_WIRE; } } return; }
  static const float A[4][2] = {{-1.0f, -0.10f}, {-0.55f, 0.835f}, {0.55f, 0.835f}, {1.0f, -0.10f}}; int ns = t->paint ? 1 : 3; V3 q0[4], N0[4];
  for (int i = 0; i <= m; i++) {
    int a = i % n, b = closed ? (i + n - 1) % n : i > 0 ? i - 1 : 0, c = closed ? (i + 1) % n : i < n - 1 ? i + 1 : n - 1; float d0x = p[a][0] - p[b][0], d0y = p[a][1] - p[b][1], d1x = p[c][0] - p[a][0], d1y = p[c][1] - p[a][1], l0 = sqrtf(d0x * d0x + d0y * d0y), l1 = sqrtf(d1x * d1x + d1y * d1y);
    if (l0 < 1e-6f) { d0x = d1x; d0y = d1y; l0 = l1; } if (l1 < 1e-6f) { d1x = d0x; d1y = d0y; l1 = l0; } d0x /= l0; d0y /= l0; d1x /= l1; d1y /= l1;
    float sx = d0x + d1x, sy = d0y + d1y, sl = sqrtf(sx * sx + sy * sy); if (sl < 1e-4f) { sx = d1x; sy = d1y; sl = 1; } sx /= sl; sy /= sl; float k = 1.0f / fmaxf(0.5f, sx * d1x + sy * d1y); /* ścięcie w rogu */
    V3 S = v3add(v3mul(X, -sy), v3mul(Y, sx)), c0 = PT(a), q[4], N[4];
    if (t->paint) { q[0] = v3add(c0, v3mul(S, t->r * k)); q[1] = v3add(c0, v3mul(S, -t->r * k)); N[0] = N[1] = Z; }
    else for (int j = 0; j < 4; j++) { N[j] = v3add(v3mul(S, -A[j][0]), v3mul(Z, A[j][1])); q[j] = v3add(c0, v3add(v3mul(S, -A[j][0] * t->r * k), v3mul(Z, A[j][1] * t->r))); N[j] = v3norm(N[j]); }
    if (i) for (int j = 0; j < ns; j++) { Vert *v = mb_push(o, 6); if (!v) return; vtx(v, q0[j], N0[j], 0, ph, t); vtx(v + 1, q0[j + 1], N0[j + 1], 0, ph, t); vtx(v + 2, q[j + 1], N[j + 1], 0, ph, t); vtx(v + 3, q0[j], N0[j], 0, ph, t); vtx(v + 4, q[j + 1], N[j + 1], 0, ph, t); vtx(v + 5, q[j], N[j], 0, ph, t); }
    memcpy(q0, q, sizeof q); memcpy(N0, N, sizeof N);
  }
#undef PT
}
void kxne_path(MB *o, V3 at, V3 X, V3 Y, const float *xy, int n, int closed, float round, const KxneTube *t) {
  float p[MAXP][2]; int m = 0, seg = t->lod || t->paint ? 1 : 3; int L0 = P_.layer; if (!t->paint) P_.layer = 0; if (n > 24) n = 24;
  for (int i = 0; i < n; i++) {
    const float *a = xy + 2 * i; if (!closed && (i == 0 || i == n - 1)) { p[m][0] = a[0]; p[m++][1] = a[1]; continue; }
    const float *b = xy + 2 * ((i + n - 1) % n), *c = xy + 2 * ((i + 1) % n); float ux = b[0] - a[0], uy = b[1] - a[1], vx = c[0] - a[0], vy = c[1] - a[1], lu = sqrtf(ux * ux + uy * uy), lv = sqrtf(vx * vx + vy * vy), d = fminf(round, 0.5f * fminf(lu, lv));
    if (d < 1e-5f || lu < 1e-6f || lv < 1e-6f) { p[m][0] = a[0]; p[m++][1] = a[1]; continue; } ux /= lu; uy /= lu; vx /= lv; vy /= lv;
    for (int k = 0; k <= seg && m < MAXP; k++) { float s = (float)k / seg, w0 = (1 - s) * (1 - s), w1 = 2 * s * (1 - s) * 0.9f, w2 = s * s, w = w0 + w1 + w2; p[m][0] = a[0] + (ux * d * w0 + vx * d * w2) / w; p[m++][1] = a[1] + (uy * d * w0 + vy * d * w2) / w; }
  }
  int o2 = 1; for (int i = 1; i < m; i++) if (fabsf(p[i][0] - p[o2 - 1][0]) + fabsf(p[i][1] - p[o2 - 1][1]) > 1e-5f) { p[o2][0] = p[i][0]; p[o2++][1] = p[i][1]; }
  if (closed && o2 > 2 && fabsf(p[o2 - 1][0] - p[0][0]) + fabsf(p[o2 - 1][1] - p[0][1]) < 1e-5f) o2--;
  tube(o, at, X, Y, (const float (*)[2])p, o2, closed, t); P_.layer = L0;
}
static void letter(MB *o, char ch, V3 at, V3 X, V3 Y, float u, const KxneTube *t) { /* at = lewy dolny róg */
  const char *g = glyph(ch);
  while (*g) {
    float xy[48]; int n = 0, closed = 0; float rd = 1.1f; if (*g == '(' || *g == '@') { closed = *g == '@'; rd = 3.4f; g++; }
    while (*g && *g != '/' && g[1] && n < 24) { xy[2 * n] = hx(g[0]) * u; xy[2 * n + 1] = hx(g[1]) * u; n++; g += 2; } while (*g && *g != '/') g++; if (*g == '/') g++;
    if (n > 1) kxne_path(o, at, X, Y, xy, n, closed, rd * u, t);
  }
}
void kxne_text(MB *o, const char *s, V3 at, V3 X, V3 Y, float h, const KxneTube *t) {
  float u = h / 12, x = -kxne_width(s, h) * 0.5f; for (; *s; s++) { letter(o, *s, v3add(at, v3add(v3mul(X, x), v3mul(Y, -h * 0.5f))), X, Y, u, t); x += (gl_width(*s) + ODST) * u; }
}
void kxne_stack(MB *o, const char *s, V3 at, V3 X, V3 Y, float h, float gap, const KxneTube *t) {
  int n = (int)strlen(s); float u = h / 12, y = (n * h + (n - 1) * gap) * 0.5f - h; for (; *s; s++, y -= h + gap) letter(o, *s, v3add(at, v3add(v3mul(X, -gl_width(*s) * u * 0.5f), v3mul(Y, y))), X, Y, u, t);
}
void kxne_frame(MB *o, V3 at, V3 X, V3 Y, float w, float h, float round, const KxneTube *t) { w *= 0.5f; h *= 0.5f; float xy[8] = {-w, -h, w, -h, w, h, -w, h}; kxne_path(o, at, X, Y, xy, 4, 1, round, t); }
void kxne_bulbs(MB *o, V3 a, V3 b, V3 out, float step, float r, uint32_t col, int chase, int lod) {
  V3 d = v3sub(b, a); float L = v3len(d); int n = (int)(L / step + 0.5f); if (n < 1) n = 1; d = v3mul(d, 1 / fmaxf(L, 1e-5f)); V3 s = v3norm(v3cross(d, out)); KxneTube t = {col, r, 0, 0, lod}; int l0 = P_.layer; P_.layer = 0;
  for (int i = 0; i <= n; i++) {
    V3 c = v3add(a, v3mul(d, L * i / n)), tip = v3add(c, v3mul(out, r * 1.5f)), q[4]; float w = chase ? 1.0f + i % 3 : 0; for (int k = 0; k < 4; k++) { float A = k * 1.5707963f + 0.785f; q[k] = v3add(c, v3add(v3mul(d, cosf(A) * r), v3mul(s, sinf(A) * r))); }
    for (int k = 0; k < 4; k++) { V3 p = q[k], e = q[(k + 1) & 3]; V3 nn = v3norm(v3cross(v3sub(e, p), v3sub(tip, p))); int fl = v3dot(nn, out) < 0; if (fl) { V3 z = p; p = e; e = z; } Vert *v = mb_push(o, 3); if (!v) break; vtx(v, p, v3norm(v3sub(p, c)), 0, w, &t); vtx(v + 1, e, v3norm(v3sub(e, c)), 0, w, &t); vtx(v + 2, tip, out, 0, w, &t); }
  }
  P_.layer = l0;
}
