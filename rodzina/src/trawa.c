/* Zieleń przy ziemi: gdzie rośnie trawa i ile wolnego miejsca ma krzak.
 *  - spis zajętego gruntu (betonowe ścieżki do domów, podjazdy, klomby, sterty, wydeptane place): powstaje raz razem z kolizjami,
 *  - mi_wolne(): odległość od chodników, dróg i alejek, pytają o nią wszystkie krzaki, żywopłoty i płoty,
 *  - mapa gruntu dla źdźbeł rysowanych przez silnik (r_grass). */
#include "miasto.h"
#include "auta_int.h"
int people_feet(float (*o)[4], int max, float x, float z, float R);
#include "kx_prof.h"

typedef struct { float x, z, s, c, hx, hz; int next; u8 el; } Zj;
static Zj *zj; static int nzj, czj, *zh, zw; static const Miasto *dla;
#define ZK 8
void zj_reset(void) { nzj = 0; if (!Mi) return; zw = Mi->w / ZK + 1; free(zh); zh = (int *)malloc(sizeof(int) * (size_t)(zw * zw)); if (zh) for (int i = 0; i < zw * zw; i++) zh[i] = -1; dla = Mi; }
void zj_add(float x, float z, float yaw, float hx, float hz, int elipsa) { /* prostokąt albo elipsa, w której nic nie rośnie */
  if (!zh || dla != Mi || hx <= 0 || hz <= 0) return; if (nzj == czj) { int n = czj ? czj * 2 : 8192; Zj *q = (Zj *)realloc(zj, sizeof(Zj) * (size_t)n); if (!q) return; zj = q; czj = n; }
  /* długa rzecz dzieli się na kawałki, żeby każda trafiła do właściwej kratki */
  if (!elipsa && fmaxf(hx, hz) > ZK * 0.5f) { int n = (int)(fmaxf(hx, hz) / (ZK * 0.5f)) + 1; float s = sinf(yaw), c = cosf(yaw), L = fmaxf(hx, hz) * 2; for (int i = 0; i < n; i++) { float o = ((i + 0.5f) / n - 0.5f) * L; if (hx > hz) zj_add(x + o * c, z - o * s, yaw, hx / n, hz, 0); else zj_add(x + o * s, z + o * c, yaw, hx, hz / n, 0); } return; }
  int i = CLAMP((int)(x / ZK), 0, zw - 1), j = CLAMP((int)(z / ZK), 0, zw - 1); Zj *q = &zj[nzj]; *q = (Zj){x, z, sinf(yaw), cosf(yaw), hx, hz, zh[j * zw + i], (u8)elipsa}; zh[j * zw + i] = nzj++;
}
static float zj_d(const Zj *q, float x, float z) {
  float dx = x - q->x, dz = z - q->z, a = fabsf(dx * q->c - dz * q->s), b = fabsf(dx * q->s + dz * q->c);
  if (q->el) { float k = hypotf(a / q->hx, b / q->hz); return (k - 1) * fminf(q->hx, q->hz); }
  a -= q->hx; b -= q->hz; return a > 0 && b > 0 ? hypotf(a, b) : fmaxf(a, b);
}
static int zebrane[1024], nzeb;
static void zbierz(float x0, float z0, float x1, float z1) { /* rzeczy z okolicy prostokąta (największa sięga ZK) */
  nzeb = 0; if (!zh || dla != Mi) return;
  for (int j = CLAMP((int)((z0 - ZK) / ZK), 0, zw - 1); j <= CLAMP((int)((z1 + ZK) / ZK), 0, zw - 1); j++) for (int i = CLAMP((int)((x0 - ZK) / ZK), 0, zw - 1); i <= CLAMP((int)((x1 + ZK) / ZK), 0, zw - 1); i++)
    for (int k = zh[j * zw + i]; k >= 0 && nzeb < 1024; k = zj[k].next) { float r = hypotf(zj[k].hx, zj[k].hz) + 1; if (zj[k].x + r > x0 && zj[k].x - r < x1 && zj[k].z + r > z0 && zj[k].z - r < z1) zebrane[nzeb++] = k; }
}
/* ile wolnego gruntu dzieli punkt od najbliższego chodnika, drogi albo alejki (z krawężnikiem); najwyżej 1 */
float mi_wolne(float x, float z) {
  float d = kxr_out(&Mi->road, x, z); const KxPaths *a = pk_paths(); if (a && a->head && d > -1) d = fminf(d, kxpa_dist(a, x, z, 1.2f, NULL) - PK_KRAW); return d;
}
float mi_miejsce(float x, float z) { /* jak wyżej, ale liczą się też rzeczy stojące na ziemi */
  float d = mi_wolne(x, z); if (d < 0) return d; zbierz(x, z, x, z); for (int i = 0; i < nzeb; i++) d = fminf(d, zj_d(&zj[zebrane[i]], x, z)); return d;
}

/* ---------------------------------------------------------------- mapa gruntu dla źdźbeł */
static float szum(float x, float z) { int i = (int)floorf(x), j = (int)floorf(z); float a = x - i, b = z - j; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
#define S(p, q) ((H32(p, q, 77) & 1023) / 1023.0f)
  return (S(i, j) * (1 - a) + S(i + 1, j) * a) * (1 - b) + (S(i, j + 1) * (1 - a) + S(i + 1, j + 1) * a) * b;
#undef S
}
static void grunt(void *ctx, float x0, float z0, float q, int n, RGrassPt *o) {
  (void)ctx; memset(o, 0, sizeof *o * (size_t)(n * n)); float x1 = x0 + n * q, z1 = z0 + n * q; if (!Mi || x0 < 2 || z0 < 2 || x1 > Mi->w - 2 || z1 > Mi->h - 2) return;
  static int dom[256]; int nd = 0; zbierz(x0, z0, x1, z1);
  for (int j = CLAMP((int)(z0 / 16) - 1, 0, Mi->bcw - 1); j <= CLAMP((int)(z1 / 16) + 1, 0, Mi->bcw - 1); j++) for (int i = CLAMP((int)(x0 / 16) - 1, 0, Mi->bcw - 1); i <= CLAMP((int)(x1 / 16) + 1, 0, Mi->bcw - 1); i++)
    for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0 && nd < 256; b = Mi->bnext[b]) { const CBld *B = &G->b[b]; float r = hypotf(B->fw, B->fd) * 0.5f + 1; if (B->cx + r > x0 && B->cx - r < x1 && B->cz + r > z0 && B->cz - r < z1) dom[nd++] = b; }
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    RGrassPt *p = &o[j * n + i]; float x = x0 + (i + 0.5f) * q, z = z0 + (j + 0.5f) * q; int la; uint32_t col; p->y = mi_terrain(x, z);
    float d = kxr_out(&Mi->road, x, z), sd = mi_sd(x, z), h = 0; if (sd > 0.6f) { p->d = -1; continue; }
    if (d < 0.02f) { float l = kxr_lawn(&Mi->road, x, z, mi_road_style, NULL); if (l > -0.5f) { p->d = l; p->h = 0.046f; continue; } }
    mi_surf(x, z, &la, &col); if (la == L_GRASS) { int k = mi_zone(x, z); float bieda = k >= 0 && Mi->zone[k].kl <= 1 ? 1 : 0; h = 0.044f + 0.026f * szum(x * 0.23f, z * 0.23f) + bieda * 0.050f * szum(x * 0.41f + 9, z * 0.41f); }
    else if (la == L_WILDGRASS) { h = 0.075f + 0.115f * szum(x * 0.31f, z * 0.31f) * szum(x * 0.09f + 31, z * 0.09f) * 1.6f; p->t = 1; }
    const KxPaths *a = pk_paths(); if (a && a->head) d = fminf(d, kxpa_dist(a, x, z, 1.1f, NULL) - PK_KRAW);
    d = fminf(d, -sd - 0.30f);
    for (int k = 0; k < nd; k++) { const CBld *b = &G->b[dom[k]]; float s = sinf(b->yaw), c = cosf(b->yaw), dx = x - b->cx, dz = z - b->cz, u = fabsf(dx * c - dz * s) - b->fw * 0.5f, v = fabsf(dx * s + dz * c) - b->fd * 0.5f; d = fminf(d, (u > 0 && v > 0 ? hypotf(u, v) : fmaxf(u, v)) - 0.03f); }
    for (int k = 0; k < nzeb; k++) d = fminf(d, zj_d(&zj[zebrane[k]], x, z));
    p->d = CLAMP(d, -1, 1); p->h = h;
  }
}
void mi_grass(int sync) {
  if (!Mi || !g_render) return; float k = g_cfg.detail; if (k < 0.45f) return;
  static RGrass g; g.fn = grunt; g.radius = CLAMP(30 * k, 14, 34); g.density = g_cfg.tier < 1 ? 0.45f : g_cfg.tier < 2 ? 0.8f : 1.0f; g.budget = sync ? -1 : 2; g.layer[0] = L_GRASS; g.layer[1] = L_WILDGRASS; g.tint[0] = 0xFFF4F6E8; g.tint[1] = 0xFFE6D8C0;
  int d = game_doy(); g.dry = d > 265 && d < 330 ? (d - 265) / 65.0f * 0.45f : d >= 330 || d < 85 ? 0.45f : d < 120 ? 0.45f * (120 - d) / 35.0f : 0; g.npush = 0;
  float X = g_camPos.x, Z = g_camPos.z; if (g_mode && drive < 0) { g.push[0][0] = W.px; g.push[0][1] = W.pz; g.push[0][2] = 0.26f; g.npush = 1; } /* bohater, auta (dwie osie), przechodnie */
  for (int i = 0; i < ncars && g.npush < 5; i++) { const Car *c = &cars[i]; if (!c->alive) continue; float dx = c->x - X, dz = c->z - Z; if (dx * dx + dz * dz > 64 || kxr_out(&Mi->road, c->x, c->z) < -1.2f) continue; for (int s = -1; s <= 1; s += 2) { float *q = g.push[g.npush++]; q[0] = c->x + cosf(c->ang) * 0.75f * s; q[1] = c->z - sinf(c->ang) * 0.75f * s; q[2] = 0.72f; q[3] = 0; } }
  g.npush += people_feet(g.push + g.npush, 8 - g.npush, X, Z, 7);
  if (dla != Mi) return;
  r_grass(&g);
}

/* debug rosliny: przegląd całej mapy. Każdy liść, żywopłot, kwiat i pień z siatek najbliższego poziomu nie może leżeć nad chodnikiem, jezdnią ani alejką. */
int mi_audyt(int gadaj) {
  static const u8 ROSL[] = {L_FOLIAGE, L_LIGUSTR}; /* klomby w kamiennej obręczy i donice stoją na placykach celowo */ int zle = 0, tr = 0, wyp = 0; MB m; memset(&m, 0, sizeof m); if (!Mi) return 0;
  int R0 = g_render; g_render = 1; for (int cz = 0; cz < Mi->h / 48 + 1; cz++) for (int cx = 0; cx < Mi->w / 48 + 1; cx++) {
    float x0 = cx * 48.0f, z0 = cz * 48.0f; m.n = 0; mi_zielen(&m, x0, z0, x0 + 48, z0 + 48);
    for (int k = 0; k + 2 < m.n; k += 3) { int L = (int)(m.v[k].uv[2] + 0.5f), r = 0; for (unsigned i = 0; i < sizeof ROSL; i++) r |= L == ROSL[i]; if (!r) continue; tr++; float d = 1, y = 1e9f, bx = 0, bz = 0; for (int e = 0; e < 3; e++) { const float *p = m.v[k + e].p; float w = mi_wolne(p[0], p[2]); if (w < d) { d = w; bx = p[0]; bz = p[2]; } y = fminf(y, p[1] - mi_terrain(p[0], p[2])); }
      if (d < -0.02f && y < 1.0f) { zle++; static float ox, oz; if (gadaj && wyp < 60 && hypotf(bx - ox, bz - oz) > 4) { wyp++; ox = bx; oz = bz; printf("  roślina nad chodnikiem: %.1f %.1f, warstwa %d, %.2f\n", bx, bz, L, d); } } } }
  g_render = R0; printf("zieleń: %d trójkątów, %d nad chodnikiem lub drogą\n", tr, zle); return zle;
}
