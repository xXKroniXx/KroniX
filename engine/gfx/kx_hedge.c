/* żywopłot: patrz kx_hedge.h */
#include "kx.h"
#include "kx_hedge.h"
#include <math.h>
#include <string.h>

static V3 lerp3(V3 a, V3 b, float t) { return v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }

/* żywopłot: przycięty, ale żywy. Przekrój o miękkich krawędziach, ściany lekko faluje ten sam szum po obu stronach złącza, nad wierzch wystają gałązki.
 * Razem z liśćmi mieści się w 0.23 od osi. */
static float fala(float x, float y, float z) { return 0.5f * sinf(x * 5.3f + z * 3.9f + y * 4) + 0.3f * sinf(x * 11.7f - z * 9.1f + y * 9) + 0.2f * sinf(z * 17.3f + x * 6.1f - y * 13); }
static const float PX_[8][2] = {{-0.165f, 0}, {-0.195f, 0.42f}, {-0.180f, 0.86f}, {-0.105f, 0.985f}, {0.105f, 0.985f}, {0.180f, 0.86f}, {0.195f, 0.42f}, {0.165f, 0}}; /* bok, wysokość */
static const float LX_[4][2] = {{-0.18f, 0}, {-0.17f, 1}, {0.17f, 1}, {0.18f, 0}};
#define TOP_(y) (0.62f + 0.38f * (y)) /* przy ziemi ciemniej */
/* koniec żywopłotu: półkole o przekroju takim jak bok. Dwa odcinki, które spotykają się w jednym punkcie, schodzą się dzięki temu bez szpary pod każdym kątem; wolny koniec jest zaokrąglony jak po strzyżeniu */
static void kopula(MB *O, V3 c, const V3 *prz, int np, int d, float dx, float dz, float hh, float gr, int lev, float u) {
  enum { KS = 6 }; int n = lev ? 3 : KS, k0 = np / 2, nk = np - k0; V3 R_[KS + 1][4], N_[KS + 1][4]; float va[4]; for (int k = 0; k < nk; k++) va[k] = lev ? (k ? 0 : 0.60f) : (const float[4]){0.68f, 0.58f, 0.28f, 0}[k];
  for (int j = 0; j <= n; j++) { float f = -PI_F / 2 + PI_F * j / n, C = cosf(f) * d, S_ = sinf(f), ex = dx * C - dz * S_, ez = dz * C + dx * S_;
    for (int k = 0; k < nk; k++) { const float *P0 = lev ? LX_[k0 + k] : PX_[k0 + k]; float s = P0[0] * gr, y = P0[1] * hh, w = lev ? 0 : fala(c.x + ex * s * 2, y, c.z + ez * s * 2); s *= 1 + 0.13f * w; if (P0[1] > 0.5f) y += 0.022f * w;
      R_[j][k] = j == 0 ? prz[k0 - 1 - k] : j == n ? prz[k0 + k] : v3(c.x + ex * s, c.y + y - (P0[1] == 0 ? 0.08f : 0), c.z + ez * s); float up = P0[1] > 0.95f ? 0.9f : P0[1] > 0.7f ? 0.45f : 0.1f, si = sqrtf(1 - up * up); N_[j][k] = v3(ex * si, up, ez * si); } }
  V3 top = lerp3(R_[0][0], R_[n][0], 0.5f), ny = v3(0, 1, 0); float ut = 0.22f;
  for (int j = 0; j < n; j++) { float a0 = u + 0.37f * j / n, a1 = u + 0.37f * (j + 1) / n; int n0;
#define TRZ(A, B, C_, NA, NB, NC, ua, va_, ub, vb_, uc, vc_, ga, gb, gc) do { V3 t_[3] = {A, B, C_}, m_[3] = {NA, NB, NC}; float U_[3][2] = {{ua, va_}, {ub, vb_}, {uc, vc_}}, g_[3] = {ga, gb, gc}; V3 kr = v3cross(v3sub(t_[1], t_[0]), v3sub(t_[2], t_[0])); int z_ = v3dot(kr, v3add(m_[0], v3add(m_[1], m_[2]))) < 0, i1 = z_ ? 2 : 1, i2 = z_ ? 1 : 2; n0 = O->n; mb_tri(O, t_[0], t_[i1], t_[i2], U_[0], U_[i1], U_[i2]); \
      for (int e = 0; e < 3; e++) { int q_ = e == 0 ? 0 : e == 1 ? i1 : i2; Vert *w = &O->v[n0 + e]; w->n[0] = m_[q_].x; w->n[1] = m_[q_].y; w->n[2] = m_[q_].z; for (int b = 0; b < 3; b++) w->c[b] = (u8)(w->c[b] * g_[q_]); } } while (0)
    for (int k = 0; k + 1 < nk; k++) { float g0 = TOP_((lev ? LX_ : PX_)[k0 + k][1]), g1 = TOP_((lev ? LX_ : PX_)[k0 + k + 1][1]); TRZ(R_[j][k], R_[j + 1][k], R_[j + 1][k + 1], N_[j][k], N_[j + 1][k], N_[j + 1][k + 1], a0, va[k], a1, va[k], a1, va[k + 1], g0, g0, g1); TRZ(R_[j][k], R_[j + 1][k + 1], R_[j][k + 1], N_[j][k], N_[j + 1][k + 1], N_[j][k + 1], a0, va[k], a1, va[k + 1], a0, va[k + 1], g0, g1, g1); }
    TRZ(top, R_[j][0], R_[j + 1][0], ny, N_[j][0], N_[j + 1][0], u + 0.18f, ut, u + 0.18f + (R_[j][0].x - top.x) * 1.1f, ut + (R_[j][0].z - top.z), u + 0.18f + (R_[j + 1][0].x - top.x) * 1.1f, ut + (R_[j + 1][0].z - top.z), 1, 1, 1);
#undef TRZ
  }
}
void kxhg_piece(MB *O, const KxHedge *H, V3 p, V3 q, float hh, float gr, int lev, int konce, float s0, float dx, float dz) { /* s0: długość żywopłotu przed tym odcinkiem, żeby wzór liści szedł bez przeskoku; dx, dz: kierunek całego żywopłotu, wspólny przekrój na łączeniach. */ /* gr: grubość, 1 = 0.36; konce: bit 0 zaokrąglić początek, bit 1 koniec (tam, gdzie nic się nie dokłada) */
  float L = hypotf(q.x - p.x, q.z - p.z); int m = lev ? 1 : (int)(L / 0.30f + 0.5f), np = lev ? 4 : 8; if (m < 1) m = 1; if (L < 0.02f) return; V3 r[2][8], nr[2][8];
  mb_paint(H->col, H->layer); P_.flags = 0; float u[2] = {0, 0};
  for (int i = 0; i <= m; i++) {
    float t = (float)i / m; V3 c = v3(p.x + (q.x - p.x) * t, 0, p.z + (q.z - p.z) * t); c.y = p.y + (q.y - p.y) * t; memcpy(r[0], r[1], sizeof r[0]); memcpy(nr[0], nr[1], sizeof nr[0]); u[0] = u[1]; u[1] = (s0 + L * t) * 1.1f;
    for (int k = 0; k < np; k++) { const float *P0 = lev ? LX_[k] : PX_[k]; float s = P0[0] * gr, y = P0[1] * hh, f = lev ? 0 : fala(c.x - dz * s * 2, y, c.z + dx * s * 2); s *= 1 + 0.13f * f; if (P0[1] > 0.5f) y += 0.022f * f; r[1][k] = v3(c.x - dz * s, c.y + y - (P0[1] == 0 ? 0.08f : 0), c.z + dx * s); float up = P0[1] > 0.95f ? 0.9f : P0[1] > 0.7f ? 0.45f : 0.1f, si = (s < 0 ? -1.0f : 1.0f) * sqrtf(1 - up * up); nr[1][k] = v3norm(v3(-dz * si + 0.25f * f * dx, up, dx * si + 0.25f * f * dz)); }
    if (i) for (int k = 0; k + 1 < np; k++) { int n0 = O->n; const float *A = lev ? LX_[k] : PX_[k], *B = lev ? LX_[k + 1] : PX_[k + 1]; static const float V_[2][7][2] = {{{0, 0.28f}, {0.28f, 0.58f}, {0.58f, 0.68f}, {0.12f, 0.33f}, {0.68f, 0.58f}, {0.58f, 0.28f}, {0.28f, 0}}, {{0, 0.60f}, {0.10f, 0.42f}, {0.60f, 0}}}; float va = V_[lev > 0][k][0], vb = V_[lev > 0][k][1], du = k >= np / 2 ? 0.37f : 0; mb_quad(O, r[0][k], r[0][k + 1], r[1][k + 1], r[1][k], 0, 0, 1, 1);
      for (int e = n0; e < O->n; e++) { Vert *w = &O->v[e]; int bi = 0, bk = 0; float bd = 1e9f; for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { V3 z = r[a][k + b]; float d = fabsf(z.x - w->p[0]) + fabsf(z.y - w->p[1]) + fabsf(z.z - w->p[2]); if (d < bd) { bd = d; bi = a; bk = b; } } V3 nn = nr[bi][k + bk]; w->n[0] = nn.x; w->n[1] = nn.y; w->n[2] = nn.z; w->uv[0] = u[bi] + du; w->uv[1] = bk ? vb : va; float g = TOP_(bk ? B[1] : A[1]); w->c[0] = (u8)(w->c[0] * g); w->c[1] = (u8)(w->c[1] * g); w->c[2] = (u8)(w->c[2] * g); } }
    if ((i == 0 && (konce & 1)) || (i == m && (konce & 2))) kopula(O, c, r[1], np, i ? 1 : -1, dx, dz, hh, gr, lev, u[1]);
  }
#undef TOP_
  if (lev) return; mb_paint(H->twig, H->layer); P_.flags = VF_ALPHATEST | VF_FOLIAGE; float u0 = s0 * 1.1f, u1 = (s0 + L) * 1.1f;
  for (int k = -1; k <= 1; k++) { float s = k * 0.125f * gr, ph = 0.31f * (k + 2), y0 = hh * (k ? 0.90f : 0.96f), h = (k ? 0.135f : 0.15f) * (0.35f + 0.65f * gr), s1 = s * 1.45f; V3 a = v3(p.x - dz * s, p.y + y0, p.z + dx * s), b = v3(q.x - dz * s, q.y + y0, q.z + dx * s), c = v3(q.x - dz * s1, q.y + y0 + h, q.z + dx * s1), d = v3(p.x - dz * s1, p.y + y0 + h, p.z + dx * s1); int n0 = O->n; mb_quad(O, a, b, c, d, u0 + ph, 0.99f, u1 + ph, 0.735f); mb_quad(O, b, a, d, c, u1 + ph, 0.99f, u0 + ph, 0.735f); for (int e = n0; e < O->n; e++) { O->v[e].n[0] = -dz * k * 0.5f; O->v[e].n[1] = 0.85f; O->v[e].n[2] = dx * k * 0.5f; } }
  for (int kk = 0; kk < 2; kk++) if (konce >> kk & 1) { V3 e = kk ? q : p; float d = kk ? 1 : -1, r0 = 0.125f * gr, r1_ = r0 * 1.45f, y0 = hh * 0.90f, h = 0.135f * (0.35f + 0.65f * gr); /* i dookoła zaokrąglonego końca */
      for (int j = 0; j < 3; j++) { float f0 = -PI_F / 2 + PI_F * j / 3, f1 = f0 + PI_F / 3, A0 = dx * cosf(f0) * d - dz * sinf(f0), B0 = dz * cosf(f0) * d + dx * sinf(f0), A1 = dx * cosf(f1) * d - dz * sinf(f1), B1 = dz * cosf(f1) * d + dx * sinf(f1), ua = u1 + j * 0.16f; V3 a = v3(e.x + A0 * r0, e.y + y0, e.z + B0 * r0), b = v3(e.x + A1 * r0, e.y + y0, e.z + B1 * r0), c = v3(e.x + A1 * r1_, e.y + y0 + h, e.z + B1 * r1_), g = v3(e.x + A0 * r1_, e.y + y0 + h, e.z + B0 * r1_); int n0 = O->n;
        mb_quad(O, a, b, c, g, ua, 0.99f, ua + 0.16f, 0.735f); mb_quad(O, b, a, g, c, ua + 0.16f, 0.99f, ua, 0.735f); for (int z = n0; z < O->n; z++) { O->v[z].n[0] = (A0 + A1) * 0.25f; O->v[z].n[1] = 0.85f; O->v[z].n[2] = (B0 + B1) * 0.25f; } } }
}
