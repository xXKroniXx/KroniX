/* Kolej nadziemna nowego miasta: trzy linie na prawdziwej estakadzie. Składy jeżdżą cały czas według rozkładu z silnika (kx_rail), na stacji otwierają
 * drzwi od strony peronu, a gracz po prostu wchodzi schodami, wsiada i jedzie: podłogi peronów, schodów i wagonów trzyma kx_level.
 * Pasażerowie czekają na peronach, wsiadają, siedzą w wagonach, wysiadają i schodzą na ulicę (postacie są w ludzie.c). */
#include "kolej.h"
#include "engine.h"
#include "tramwaj.h"
#include "statek.h"
#include "kx_prof.h"
#include "kx_motor.h"
#include "kx_weather.h"
extern KxWeather g_wx;

Kolej Ko;
#define DT (1 / 60.0f)
static struct { int fr[KO_NCAR], door[KO_NCAR][2][2], shown; } Tr[32]; /* układ i ściany drzwiowe każdego wagonu; shown: pasażerowie w środku */
static struct { int fr, sit, sta, side, leg, stop; float sx, sz, lx, lz, ltx, ltz, hitT, warnT; int tr, car; } He; /* gracz: wagon, w którym stoi; peron, na którym czeka */
static float loopY;

/* ---------------------------------------------------------------- trasy */
#define LX0 1826.0f
#define LX1 2085.0f
#define LZ0 1158.0f
#define LZ1 1497.0f
static float street(float x, float z) { return mi_ground(x, 60, z); }
static float line_h(void *ctx, float x, float z) { /* w śródmieściu wszystkie tory na jednym poziomie, dalej wysokość idzie za ulicą */
  (void)ctx; float d = fmaxf(fmaxf(LX0 - x, x - LX1), fmaxf(LZ0 - z, z - LZ1)), k = CLAMP((d - 28) / 70, 0, 1); k = k * k * (3 - 2 * k);
  return KO_LIFT + loopY + (street(x, z) - loopY) * k;
}
void ko_pt(const KSta *s, float u, float lat, KxrlPt *p) { kxrl_at(&Ko.R.ax[s->axis], s->s + u, p); if (lat) { p->x -= p->dz * lat; p->z += p->dx * lat; } }
float ko_stair_y(const KStair *t, float u) {
  float r1 = (t->run - KO_LAND) * 0.5f, k = (t->y0 - t->foot) / (2 * r1); if (u <= 0) return t->y0; if (u < r1) return t->y0 - k * u; if (u < r1 + KO_LAND) return t->y0 - k * r1; if (u < t->run) return t->y0 - k * (u - KO_LAND); return t->foot;
}
typedef struct { float x, z; const char *name; } StDef;
static const StDef S1[] = {{735, 1165, "Pulaski Road"}, {860, 1165, "Kedzie Avenue"}, {1010, 1165, "Western Avenue"}, {1280, 1165, "Ashland Avenue"}, {1515, 1165, "Halsted Street"}, {1925, 1165, "Clark Street"}, {2078, 1262, "Randolph Street"},
  {2077, 1392, "Adams Street"}, {2076, 1670, "Roosevelt Road"}, {2075, 1834, "Cermak Road"}, {2075, 1908, "35th Street"}};
static const StDef S2[] = {{1831, 650, "Lincoln Avenue"}, {1831, 790, "North Avenue"}, {1832, 927, "Chicago Avenue"}, {1833, 1262, "Randolph Street"}, {1834, 1392, "Monroe Street"}, {1517, 1490, "Halsted Street"}, {1400, 1490, "Racine Avenue"}, {1280, 1490, "Ashland Avenue"}, {1010, 1487, "Western Avenue"}};
static const StDef S3 = {1925, 1490, "LaSalle Street"};
static const char *const LEGN[5] = {"35th Street", "Pulaski Road", "Western Avenue", "Lincoln Avenue", "Pętla śródmiejska"};
static int add_sta(int ax, const StDef *d, int term) { /* term: 1 pierwsza, 2 ostatnia (peron tylko tam, gdzie skład przyjeżdża) */
  KSta *S = &Ko.sta[Ko.nsta]; memset(S, 0, sizeof *S); S->axis = (short)ax; S->s = kxrl_near(&Ko.R.ax[ax], d->x, d->z, NULL); KxrlPt p; kxrl_at(&Ko.R.ax[ax], S->s, &p);
  S->x = p.x; S->z = p.z; S->dx = p.dx; S->dz = p.dz; S->y = p.y; S->name = d->name; S->at = fabsf(p.dx) > 0.7f ? (p.z < 1300 ? "Lake" : "Van Buren") : p.x > 1950 ? "Wabash" : "Wells"; S->side = term == 1 ? 2 : term == 2 ? 1 : 3; S->term = (u8)(term != 0); return Ko.nsta++;
}
static int street_poly(const char *name, int alongX, float lo, float hi, float (*o)[2]) { /* węzły ulicy z torami, po kolei */
  int n = 0; const KxRoads *r = &Mi->road;
  for (int e = 0; e < r->nedge; e++) if ((Mi->eflag[e] & 2) && !strcmp(Mi->txt + Mi->ename[e], name)) for (int k = 0; k < 2; k++) {
    const KxrNode *q = &r->node[k ? r->edge[e].b : r->edge[e].a]; float v = alongX ? q->x : q->z; if (v < lo || v > hi) continue;
    int i = 0; for (; i < n; i++) if (fabsf((alongX ? o[i][0] : o[i][1]) - v) < 0.5f) break; if (i < n || n >= 60) continue;
    for (i = n++; i > 0 && (alongX ? o[i - 1][0] : o[i - 1][1]) > v; i--) { o[i][0] = o[i - 1][0]; o[i][1] = o[i - 1][1]; } o[i][0] = q->x; o[i][1] = q->z;
  }
  return n;
}
static void lines(void) {
  static float lake[64][2], wab[64][2], wel[64][2], van[64][2], v[200][2]; int nl = street_poly("Lake Street", 1, 690, 2085, lake), nw = street_poly("Wabash Avenue", 0, 1160, 1945, wab), ne = street_poly("Wells Street", 0, 600, 1495, wel), nv = street_poly("Van Buren Street", 1, 950, 2082, van), n = 0;
  const KxrlPar P = {9.0f, 0.75f, 0.85f, 0.95f, KW_L * 2, 0.25f, 4.4f, 1.66f}; kxrl_init(&Ko.R, &P); if (nl < 3 || nw < 3 || ne < 3 || nv < 3) return;
  loopY = -99; for (float x = 1826; x < 2085; x += 6) loopY = fmaxf(loopY, fmaxf(street(x, 1165), street(x, 1490))); for (float z = 1165; z < 1495; z += 6) loopY = fmaxf(loopY, fmaxf(street(1833, z), street(2078, z)));
  /* oś 1: Lake na wschód i Wabash na południe */
  for (int i = 0; i < nl; i++) { v[n][0] = lake[i][0]; v[n++][1] = lake[i][1]; } for (int i = 0; i < nw; i++) if (wab[i][1] > 1170) { v[n][0] = wab[i][0]; v[n++][1] = wab[i][1]; }
  int a1 = kxrl_axis(&Ko.R, (const float (*)[2])v, n, 0, 12, line_h, NULL, 9);
  n = 0; for (int i = 0; i < ne; i++) { v[n][0] = wel[i][0]; v[n++][1] = wel[i][1]; } for (int i = nv - 1; i >= 0; i--) if (van[i][0] < 1830) { v[n][0] = van[i][0]; v[n++][1] = van[i][1]; }
  int a2 = kxrl_axis(&Ko.R, (const float (*)[2])v, n, 0, 12, line_h, NULL, 9);
  n = 0; for (int i = 0; i < nl; i++) if (lake[i][0] > 1830) { v[n][0] = lake[i][0]; v[n++][1] = lake[i][1]; } for (int i = 0; i < nw; i++) if (wab[i][1] > 1170 && wab[i][1] < 1495) { v[n][0] = wab[i][0]; v[n++][1] = wab[i][1]; }
  for (int i = nv - 1; i >= 0; i--) if (van[i][0] < 2070 && van[i][0] > 1830) { v[n][0] = van[i][0]; v[n++][1] = van[i][1]; } for (int i = ne - 1; i >= 0; i--) if (wel[i][1] < 1485 && wel[i][1] > 1170) { v[n][0] = wel[i][0]; v[n++][1] = wel[i][1]; }
  int a3 = kxrl_axis(&Ko.R, (const float (*)[2])v, n, 1, 12, line_h, NULL, 9); Ko.nax = 3;
  int n1 = (int)(sizeof S1 / sizeof S1[0]), n2 = (int)(sizeof S2 / sizeof S2[0]), b1 = Ko.nsta; for (int i = 0; i < n1; i++) add_sta(a1, &S1[i], i == 0 ? 1 : i == n1 - 1 ? 2 : 0);
  int b2 = Ko.nsta; for (int i = 0; i < n2; i++) add_sta(a2, &S2[i], i == 0 ? 1 : i == n2 - 1 ? 2 : 0);
  int b3 = add_sta(a3, &S3, 0);
  float TL = KO_NCAR * KW_L * 2 + (KO_NCAR - 1) * 0.25f; KxRail *R = &Ko.R;
  for (int q = 0; q < 2; q++) {
    int b = q ? b2 : b1, m = q ? n2 : n1, ax = q ? a2 : a1; float e0 = Ko.sta[b].s - TL * 0.5f, e1 = Ko.sta[b + m - 1].s + TL * 0.5f; Ko.e0[ax] = e0 - 1.6f; Ko.e1[ax] = e1 + 1.6f; if (Ko.e0[ax] < 0.1f) Ko.e0[ax] = 0.1f;
    int l0 = kxrl_leg(R, ax, e0, e1, KO_TR, 0), l1 = kxrl_leg(R, ax, e1, e0, KO_TR, TL + 4); R->leg[l0].next = l1; R->leg[l1].next = l0;
    for (int i = 1; i < m; i++) kxrl_stop(R, l0, Ko.sta[b + i].s, b + i, i == m - 1 ? 16 : 10, KO_NCAR); for (int i = m - 2; i >= 0; i--) kxrl_stop(R, l1, Ko.sta[b + i].s, b + i, i == 0 ? 16 : 10, KO_NCAR);
  }
  Ko.e0[a3] = 0; Ko.e1[a3] = R->ax[a3].len; int l4 = kxrl_leg(R, a3, 0, R->ax[a3].len, KO_TR, 0), LS[6] = {b1 + 5, b1 + 6, b1 + 7, b3, b2 + 4, b2 + 3};
  for (int i = 0; i < 6; i++) kxrl_stop(R, l4, kxrl_near(&R->ax[a3], Ko.sta[LS[i]].x, Ko.sta[LS[i]].z, NULL), LS[i], 10, KO_NCAR);
  Ko.sta[b3].side = 1; /* tylko pętla: jeden peron od wewnątrz */
  kxrl_finish(R); static const int CN[5] = {5, 5, 4, 4, 2};
  for (int q = 0; q < 5; q++) for (int k = 0; k < CN[q]; k++) { float len = R->leg[q].len, s = len * (k + 0.3f) / CN[q]; int g = 0; while (kxrl_train(R, q, s, KO_NCAR) < 0 && g++ < 40) s += 9; }
}

/* ---------------------------------------------------------------- konstrukcja */
static int lat_in(int ax, float x, float z, int below, float *lat) { /* punkt w pasie innej, wcześniejszej osi: 2 = ten sam tor, 1 = krzyżuje się albo odchodzi */
  for (int b = 0; b < Ko.nax; b++) { if (b == ax || (below && b > ax)) continue; float l, s = kxrl_near(&Ko.R.ax[b], x, z, &l); if (!Ko.R.ax[b].closed && (s < Ko.e0[b] || s > Ko.e1[b])) continue; KxrlPt p; kxrl_at(&Ko.R.ax[b], s, &p); if (hypotf(p.x - x, p.z - z) > 3.2f) continue; *lat = l; return 1; }
  return 0;
}
static int walk_at(const KxrlPt *q, float lat) { float x = q->x - q->dz * lat, z = q->z + q->dx * lat; KxrHit h; return kxr_query(&Mi->road, x, z, &h) && h.kind == KXR_WALK && !ul_busy(x, z, 0.5f, 1); }
static int col_ok(const KxrlPt *q, float lat) { return walk_at(q, lat) && walk_at(q, lat + (lat > 0 ? 0.35f : -0.35f)) && walk_at(q, lat - (lat > 0 ? 0.2f : -0.2f)); }
static int no_col(int ax, float s, int *sta) { /* w pasie schodów nie ma słupów */
  *sta = -1; KxrlPt p; kxrl_at(&Ko.R.ax[ax], s, &p);
  for (int i = 0; i < Ko.nsta; i++) { const KSta *S = &Ko.sta[i]; float dx = p.x - S->x, dz = p.z - S->z; if (fabsf(dx) + fabsf(dz) > 40) continue; float u = dx * S->dx + dz * S->dz, l = -dx * S->dz + dz * S->dx; if (fabsf(l) > 1) continue; if (fabsf(u) < KO_HP) { *sta = i; return 0; } int e = u > 0; for (int k = 0; k < 2; k++) if (S->st[k][e].ok && fabsf(u) < KO_HP + S->st[k][e].run + 0.5f) return 1; }
  return 0;
}
static void put_bent(int ax, float s, float l0, float l1) {
  if (Ko.nbent % 256 == 0) Ko.bent = (KBent *)realloc(Ko.bent, sizeof(KBent) * (size_t)(Ko.nbent + 256));
  KBent *b = &Ko.bent[Ko.nbent++]; int st; no_col(ax, s, &st); KxrlPt q; kxrl_at(&Ko.R.ax[ax], s, &q); *b = (KBent){(short)ax, (short)st, s, q.x, q.z, {l0, l1}, {0, 0}};
  for (int k = 0; k < 2; k++) if (b->lat[k]) { float x = q.x - q.dz * b->lat[k], z = q.z + q.dx * b->lat[k]; b->gy[k] = street(x, z); ul_mark(x, z, 0.75f); }
}
static void bents(int ax) {
  const KxrlAxis *A = &Ko.R.ax[ax]; float s = Ko.e0[ax] + 0.6f, end = Ko.e1[ax] - 0.4f, last = -99; int st;
  while (s < end) {
    KxrlPt q; float best = -1; int wide = 0; float l0 = -KO_COL, l1 = KO_COL, lt; kxrl_at(A, s, &q);
    if (last > -50) { /* najdalsze dobre miejsce w normalnym rozstawie, potem pierwsze dalej, na końcu z odsuniętymi słupami (łuk nad skrzyżowaniem) */
      for (float t = last + 8.4f; t > last + 5.4f && best < 0; t -= 0.3f) { if (t > end) continue; kxrl_at(A, t, &q); if (!no_col(ax, t, &st) && col_ok(&q, KO_COL) && col_ok(&q, -KO_COL)) best = t; }
      for (float t = last + 8.5f; t < last + 15.5f && best < 0 && t < end; t += 0.3f) { kxrl_at(A, t, &q); if (!no_col(ax, t, &st) && col_ok(&q, KO_COL) && col_ok(&q, -KO_COL)) best = t; }
      if (best < 0) { /* łuk: szuka chodnika z obu stron, każdy słup osobno */
        float bs = 99; for (float t = last + 5; t < last + 12 && t < end; t += 0.4f) { if (no_col(ax, t, &st)) continue; kxrl_at(A, t, &q); float f[2] = {0, 0}; for (int k = 0; k < 2; k++) for (float l = 2.3f; l < 9.5f && !f[k]; l += 0.25f) if (col_ok(&q, k ? l : -l)) f[k] = k ? l : -l; float c = (f[0] ? fabsf(fabsf(f[0]) - KO_COL) : 6) + (f[1] ? fabsf(f[1] - KO_COL) : 6) + fabsf(t - last - 8.4f) * 0.3f; if ((f[0] || f[1]) && c < bs) { bs = c; best = t; l0 = f[0]; l1 = f[1]; wide = 1; } }
      }
      if (best < 0) { last += 8; s = last; continue; }
    } else { for (float t = s; t < s + 12 && best < 0; t += 0.4f) { kxrl_at(A, t, &q); if (!no_col(ax, t, &st) && col_ok(&q, KO_COL) && col_ok(&q, -KO_COL)) best = t; } if (best < 0) best = s; }
    (void)wide; kxrl_at(A, best, &q); if (!(lat_in(ax, q.x, q.z, 1, &lt) && fabsf(lt) < 2.6f)) put_bent(ax, best, l0, l1); last = best; s = best + 1;
  }
}
static void pieces(int ax) {
  const KxrlAxis *A = &Ko.R.ax[ax]; float s = Ko.e0[ax], end = Ko.e1[ax];
  while (s < end - 0.05f) {
    KxrlPt a, b, m; kxrl_at(A, s, &a); float L = 4; if (s + L > end) L = end - s; kxrl_at(A, s + L, &b); int arc = 0; if (a.dx * b.dx + a.dz * b.dz < 0.9995f) { arc = 2; L = fminf(L, 1.5f); }
    KPc c; memset(&c, 0, sizeof c); c.axis = (short)ax; c.s0 = s; c.s1 = s + L; c.over = (u8)arc; c.sta = -1; kxrl_at(A, s + L * 0.5f, &m); c.x = m.x; c.z = m.z; float l; s += L;
    if (lat_in(ax, m.x, m.z, 1, &l)) { if (fabsf(l) < 0.12f) continue; if (fabsf(l) < 1.5f) c.over |= 1; } /* wspólny tor już stoi */
    for (int k = 0; k < 2; k++) { float g = k ? 2.45f : -2.45f, ll; if (lat_in(ax, m.x - m.dz * g, m.z + m.dx * g, 0, &ll) && fabsf(ll) < 2.6f && fabsf(l) > 0.12f) c.open |= (u8)(1 << k); if (lat_in(ax, m.x - m.dz * g * 0.7f, m.z + m.dx * g * 0.7f, 0, &ll) && fabsf(ll) < 2.3f) c.open |= (u8)(1 << k); }
    for (int i = 0; i < Ko.nsta; i++) { const KSta *S = &Ko.sta[i]; float dx = m.x - S->x, dz = m.z - S->z, u = dx * S->dx + dz * S->dz, lt = -dx * S->dz + dz * S->dx; if (fabsf(lt) < 0.6f && fabsf(u) < KO_HP - 0.3f) { c.sta = (short)i; if (S->side & 1) c.open |= 2; if (S->side & 2) c.open |= 1; } }
    if (Ko.npc % 512 == 0) Ko.pc = (KPc *)realloc(Ko.pc, sizeof(KPc) * (size_t)(Ko.npc + 512));
    Ko.pc[Ko.npc++] = c;
  }
}
static void stair_plan(KSta *S) {
  for (int k = 0; k < 2; k++) if (S->side & (k ? 1 : 2)) for (int e = 0; e < 2; e++) {
    KStair *t = &S->st[k][e]; float d = e ? 1.0f : -1.0f, g = k ? 1.0f : -1.0f; KxrlPt q; ko_pt(S, d * KO_HP, 0, &q); t->y0 = q.y + KO_FLR; int ok = 1;
    ko_pt(S, d * (KO_HP + 7.6f), g * 3.93f, &q); t->foot = street(q.x, q.z); t->run = (t->y0 - t->foot) / KO_SLOPE + KO_LAND;
    for (float u = 0.5f; u < t->run + 1.0f && ok; u += 0.5f) for (int j = 0; j < 2; j++) { ko_pt(S, d * (KO_HP + u), g * (j ? KO_S1 + 0.1f : KO_S0 - 0.05f), &q); KxrHit h; if (!kxr_query(&Mi->road, q.x, q.z, &h) || h.kind != KXR_WALK || (u > 2 && ul_busy(q.x, q.z, 0.6f, 1))) ok = 0; }
    t->ok = (u8)ok; if (ok) for (float u = 1; u < t->run + 1; u += 1) { ko_pt(S, d * (KO_HP + u), g * 3.6f, &q); ul_mark(q.x, q.z, 0.8f); }
  }
}
/* podłogi i ściany nad ulicą */
static float yaw_of(float dx, float dz) { return atan2f(-dz, dx); }
static void slab(const KxrlPt *a, const KxrlPt *b, float l0, float l1, float y0, float y1, int wall) { /* prostokąt wzdłuż osi od a do b; wall: od y0 do y1 nad niższym końcem */
  float dx = b->x - a->x, dz = b->z - a->z, L = hypotf(dx, dz) + 1e-5f, lat = (l0 + l1) * 0.5f, x = (a->x + b->x) * 0.5f - dz / L * lat, z = (a->z + b->z) * 0.5f + dx / L * lat;
  if (wall) kxlv_wall(Ko.lv, 0, 1, x, z, L * 0.5f + 0.02f, fabsf(l1 - l0) * 0.5f, yaw_of(dx, dz), fminf(a->y, b->y) + y0, fmaxf(a->y, b->y) + y1); else kxlv_floor(Ko.lv, 0, 1, x, z, L * 0.5f + 0.02f, fabsf(l1 - l0) * 0.5f, yaw_of(dx, dz), a->y + y0, b->y + y1);
}
static void levels(void) {
  Ko.lv = kxlv_create((float)Mi->w, (float)Mi->h, 8);
  for (int i = 0; i < Ko.npc; i++) {
    const KPc *c = &Ko.pc[i]; KxrlPt a, b; kxrl_at(&Ko.R.ax[c->axis], c->s0, &a); kxrl_at(&Ko.R.ax[c->axis], c->s1, &b); slab(&a, &b, -KO_DK, KO_DK, -0.03f, -0.03f, 0);
    for (int k = 0; k < 2; k++) if (!(c->open >> k & 1)) { float g = k ? 1.0f : -1.0f; slab(&a, &b, g * 2.48f, g * 2.54f, -0.2f, 0.46f, 1); }
  }
  for (int i = 0; i < 2; i++) for (int e = 0; e < 2; e++) { KxrlPt a, b; float s = e ? Ko.e1[i] : Ko.e0[i]; kxrl_at(&Ko.R.ax[i], s - 0.05f, &a); kxrl_at(&Ko.R.ax[i], s + 0.05f, &b); slab(&a, &b, -2.5f, 2.5f, -0.2f, 0.62f, 1); }
  for (int i = 0; i < Ko.nsta; i++) for (int k = 0; k < 2; k++) {
    const KSta *S = &Ko.sta[i]; float g = k ? 1.0f : -1.0f; if (!(S->side & (k ? 1 : 2))) continue;
    for (int j = 0; j < 6; j++) { KxrlPt a, b; ko_pt(S, -KO_HP + 2 * KO_HP * j / 6, 0, &a); ko_pt(S, -KO_HP + 2 * KO_HP * (j + 1) / 6, 0, &b); slab(&a, &b, g * KO_P0, g * KO_P1, KO_FLR, KO_FLR, 0); slab(&a, &b, g * (KO_P0 + 0.01f), g * (KO_P0 + 0.07f), -0.6f, KO_FLR - 0.05f, 1); slab(&a, &b, g * (KO_P1 - 0.07f), g * KO_P1, 0.2f, 1.55f, 1); }
    for (int e = 0; e < 2; e++) {
      float d = e ? 1.0f : -1.0f; KxrlPt a, b, c; ko_pt(S, d * (KO_HP - 0.05f), 0, &a); ko_pt(S, d * KO_HP, 0, &b); const KStair *t = &S->st[k][e]; slab(e ? &a : &b, e ? &b : &a, g * 2.55f, g * (t->ok ? KO_S0 : KO_P1), 0.2f, 1.02f, 1);
      ko_pt(S, d * (KO_HP + 0.7f), 0, &c); if (e) slab(&b, &c, g * 1.86f, g * 2.52f, KO_FLR, -0.03f, 0); else slab(&c, &b, g * 1.86f, g * 2.52f, -0.03f, KO_FLR, 0); /* stopnie z pomostu na peron */
      if (!t->ok) continue;
      float r1 = (t->run - KO_LAND) * 0.5f, u[4] = {0, r1, r1 + KO_LAND, t->run + 0.1f}; b.y = 0;
      for (int j = 0; j < 3; j++) { KxrlPt p = b, q = b; p.x += b.dx * d * u[j]; p.z += b.dz * d * u[j]; q.x += b.dx * d * u[j + 1]; q.z += b.dz * d * u[j + 1]; float y0 = ko_stair_y(t, u[j]), y1 = j == 2 ? t->foot - 0.02f : ko_stair_y(t, u[j + 1]); if (e) slab(&p, &q, g * KO_S0, g * KO_S1, y0, y1, 0); else slab(&q, &p, g * KO_S0, g * KO_S1, y1, y0, 0); }
      for (float v = 0; v < t->run; v += 0.9f) { /* poręcze i zabudowa pod niskim końcem */
        float w = fminf(v + 0.9f, t->run), y0 = ko_stair_y(t, v), y1 = ko_stair_y(t, w); KxrlPt p = b, q = b; p.x += b.dx * d * v; p.z += b.dz * d * v; q.x += b.dx * d * w; q.z += b.dz * d * w; if (!e) { KxrlPt m = p; p = q; q = m; }
        for (int j = 0; j < 2; j++) { float l = j ? KO_S1 : KO_S0; slab(&p, &q, g * (l - 0.025f), g * (l + 0.025f), y1 - 0.15f, y0 + 0.46f, 1); }
        if (y0 - t->foot < 1.5f && y1 - 0.36f > t->foot) slab(&p, &q, g * KO_S0, g * KO_S1, t->foot - 0.5f, y1 - 0.36f, 1);
      }
    }
  }
  for (int t = 0; t < Ko.R.nt && t < 32; t++) for (int c = 0; c < KO_NCAR; c++) {
    int f = Tr[t].fr[c] = kxlv_frame(Ko.lv, 3.6f); KxLevel *L = Ko.lv; kxlv_floor(L, f, 0, 0, 0, KW_L, KW_W, 0, KO_FLR, KO_FLR);
    for (int e = -1; e <= 1; e += 2) { kxlv_floor(L, f, 0, e * KW_DX, 0, KW_DW, 0.93f, 0, KO_FLR - 0.006f, KO_FLR - 0.006f); kxlv_wall(L, f, 0, e * (KW_L - 0.02f), 0, 0.04f, KW_W, 0, 0.2f, 1.95f); }
    for (int s = 0; s < 2; s++) { float z = (s ? 1 : -1) * 0.755f; static const float SG[3][2] = {{-2.86f, 0.47f}, {0, 1.71f}, {2.86f, 0.47f}}; for (int k = 0; k < 3; k++) { kxlv_wall(L, f, 0, SG[k][0], z, SG[k][1], 0.03f, 0, 0.2f, 1.95f); kxlv_wall(L, f, 0, SG[k][0], z * 0.80f, k == 1 ? 1.66f : 0.36f, 0.125f, 0, 0.45f, 1.0f); } for (int e = 0; e < 2; e++) Tr[t].door[c][s][e] = kxlv_wall(L, f, 0, (e ? 1 : -1) * KW_DX, z, KW_DW + 0.02f, 0.03f, 0, 0.2f, 1.95f); }
  }
}
void kol_plan(void) {
  if (Ko.npc) return;
  double t0 = kx_time_now(); lines(); if (!Ko.nax) return;
  for (int i = 0; i < Ko.nsta; i++) stair_plan(&Ko.sta[i]);
  for (int a = 0; a < Ko.nax; a++) { pieces(a); bents(a); }
  levels(); He.fr = 0; He.sit = 0;
  if (KX_ENV("KX_STAT")) {
    int ns = 0, nn = 0; for (int i = 0; i < Ko.nsta; i++) for (int k = 0; k < 2; k++) if (Ko.sta[i].side & (k ? 1 : 2)) { int n = Ko.sta[i].st[k][0].ok + Ko.sta[i].st[k][1].ok; ns += n; if (!n) { nn++; fprintf(stderr, "  bez schodow: %s/%s strona %d\n", Ko.sta[i].name, Ko.sta[i].at, k); } }
    float mn = 99, gap = 0; for (int i = 0; i < Ko.nbent; i++) { KxrlPt q; kxrl_at(&Ko.R.ax[Ko.bent[i].axis], Ko.bent[i].s, &q); for (int k = 0; k < 2; k++) if (Ko.bent[i].lat[k]) mn = fminf(mn, q.y - Ko.bent[i].gy[k]); if (i && Ko.bent[i].axis == Ko.bent[i - 1].axis) gap = fmaxf(gap, Ko.bent[i].s - Ko.bent[i - 1].s); }
    fprintf(stderr, "kolej: %d przesel, %d ram (najnizej %.2f, najdluzszy odstep %.1f), %d stacji, %d schodow, perony bez schodow %d, skladow %d, ksztaltow %d, %.0f ms\n", Ko.npc, Ko.nbent, mn, gap, Ko.nsta, ns, nn, Ko.R.nt, kxlv_count(Ko.lv), (kx_time_now() - t0) * 1000);
  }
}
void kol_scan(KxColl *c) { /* kształty na poziomie ulicy: słupy, a dla aut także dolna część schodów */
  for (int i = 0; i < Ko.nbent; i++) for (int k = 0; k < 2; k++) if (Ko.bent[i].lat[k]) { KxrlPt q; kxrl_at(&Ko.R.ax[Ko.bent[i].axis], Ko.bent[i].s, &q); float l = Ko.bent[i].lat[k]; kxc_box(c, q.x - q.dz * l, q.z + q.dx * l, 0.15f, 0.15f, yaw_of(q.dx, q.dz), KXC_SOLID | KXC_CAR | KXC_BULLET); }
  for (int i = 0; i < Ko.nsta; i++) for (int k = 0; k < 2; k++) for (int e = 0; e < 2; e++) { const KSta *S = &Ko.sta[i]; const KStair *t = &S->st[k][e]; if (!t->ok) continue; KxrlPt q; ko_pt(S, (e ? 1 : -1) * (KO_HP + t->run * 0.5f + 0.2f), (k ? 1 : -1) * 3.93f, &q); kxc_box(c, q.x, q.z, t->run * 0.5f, 0.44f, yaw_of(q.dx, q.dz), KXC_CAR); }
}

/* ---------------------------------------------------------------- na czym się stoi */
int kol_ground(float x, float y, float z, float *g) { KxlvHit h; if (!Ko.lv || !kxlv_ground(Ko.lv, x, y, z, 0.34f, &h)) return 0; *g = h.y; return 1; }
int kol_level(float x, float y, float z) { KxlvHit h; return Ko.lv && kxlv_ground(Ko.lv, x, y, z, 0.34f, &h) && y < h.y + 0.6f && h.y > street(x, z) + 0.22f; }
int kol_resolve(float *x, float *z, float y, float r) { return Ko.lv && kxlv_resolve(Ko.lv, x, z, y + 0.34f, y + 0.92f, r); }
int kol_roof(float x, float y, float z) {
  if (!Ko.lv) return 0;
  if (He.fr || trm_hero() >= 0) return 2;
  KxlvHit h; if (kxlv_ground(Ko.lv, x, y + 5, z, 0, &h) && h.y > y + 0.9f && (!h.frame || h.frame == stk_frame())) return 1;
  return He.sta >= 0 && fabsf((x - Ko.sta[He.sta].x) * Ko.sta[He.sta].dx + (z - Ko.sta[He.sta].z) * Ko.sta[He.sta].dz) < 7;
}
int kol_ray(V3 a, V3 b, KxRayHit *h) {
  float A[3] = {a.x, a.y, a.z}, C[3] = {b.x, b.y, b.z}, t; if (!Ko.lv || !kxlv_ray(Ko.lv, A, C, &t)) return 0;
  if (h) { memset(h, 0, sizeof *h); h->t = t; V3 d = v3norm(v3sub(a, b)); h->n = fabsf(d.y) > 0.6f ? v3(0, d.y > 0 ? 1.0f : -1.0f, 0) : v3norm(v3(d.x, 0, d.z)); h->layer = L_METAL; } return 1;
}

/* ---------------------------------------------------------------- pasażerowie */
enum { PS_WAIT, PS_BOARD, PS_SEAT, PS_RIDE, PS_OUT, PS_LEAVE, PS_ARRIVE };
typedef struct { int ped, st, sta, k, tr, car, door, slot, np, ip, incar, sit; float a, b, y, yaw /* względem peronu albo wagonu */, spd, t, wait, blk /* jak długo stoi przez gracza */, pa[6][2]; } Pas; /* a, b: wzdłuż i w poprzek */
#define NPAS 40
static Pas pas[NPAS]; static int npas; static unsigned prs = 771;
static int rnd(int n) { prs = prs * 1103515245u + 12345u; return (int)((prs >> 16) % (unsigned)n); }
#define NSLOT 18
static void slot_pos(int k, float *x, float *z, float *yaw, int *sit) {
  if (k < 12) { *x = -1.40f + (k % 6) * 0.56f; *z = k < 6 ? -0.58f : 0.58f; *yaw = k < 6 ? 0 : PI_F; *sit = 1; }
  else if (k < 16) { *x = (k & 1 ? 1 : -1) * 2.84f; *z = k < 14 ? -0.58f : 0.58f; *yaw = k < 14 ? 0 : PI_F; *sit = 1; }
  else { *x = k == 16 ? -0.7f : 0.85f; *z = k == 16 ? 0.10f : -0.10f; *yaw = k == 16 ? 0.3f : PI_F - 0.4f; *sit = 0; }
}
static int slot_free(int t, int c, int k) { for (int i = 0; i < npas; i++) if (pas[i].tr == t && pas[i].car == c && pas[i].slot == k) return 0; return !(He.sit == 1 && He.tr == t && He.car == c && fabsf(He.lx - (k < 12 ? -1.40f + (k % 6) * 0.56f : (k & 1 ? 1 : -1) * 2.84f)) < 0.35f && (He.lz > 0) == (k < 12 ? k >= 6 : k >= 14)); }
static int slot_pick(int t, int c) { for (int q = 0, o = rnd(NSLOT); q < NSLOT; q++) { int k = (o + q * 7) % NSLOT; if (slot_free(t, c, k)) return k; } return -1; }
static void on_plat(const KSta *S, float a, float b, int k, V3 *p, float *base) { /* b: odległość od osi po stronie k */
  KxrlPt q; ko_pt(S, a, (k ? 1 : -1) * b, &q); int e = a > 0; const KStair *t = &S->st[k][e]; *p = v3(q.x, fabsf(a) > KO_HP && t->ok ? ko_stair_y(t, fabsf(a) - KO_HP) : q.y + KO_FLR, q.z); *base = 0; (void)base;
}
static void place(Pas *p, int jump) { /* położenie w świecie i poza */
  V3 w; float yaw; int fr = p->incar ? Tr[p->tr].fr[p->car] : 0;
  if (fr) { float o[3], q[3]; kxlv_world(Ko.lv, fr, p->a, KO_FLR, p->b, o); kxlv_world(Ko.lv, fr, p->a + sinf(p->yaw), KO_FLR, p->b + cosf(p->yaw), q); w = v3(o[0], o[1], o[2]); yaw = atan2f(q[0] - o[0], q[2] - o[2]); }
  else { const KSta *S = &Ko.sta[p->sta]; float b; on_plat(S, p->a, p->b, p->k, &w, &b); float g = p->k ? 1.0f : -1.0f, u = sinf(p->yaw), l = cosf(p->yaw) * g; yaw = atan2f(S->dx * u - S->dz * l, S->dz * u + S->dx * l); }
  int mv = p->np > p->ip && p->wait <= 0; people_rail_set(p->ped, w, yaw, mv ? 1 : p->sit ? 2 : 0, jump);
}
static int pas_new(int st) {
  if (npas >= NPAS || npas >= g_pedBudget * 40 / 78) return -1;
  int id = people_rail_new((unsigned)rnd(32000) * 65536u + (unsigned)rnd(65536)); if (id < 0) return -1;
  Pas *p = &pas[npas]; memset(p, 0, sizeof *p); p->ped = id; p->st = st; p->slot = p->tr = p->car = p->sta = -1; p->spd = people_rail_speed(id); return npas++;
}
static void pas_drop(int i, int toStreet) { people_rail_free(pas[i].ped, toStreet); pas[i] = pas[--npas]; }
static void go(Pas *p, int n, const float (*q)[2]) { p->np = n; p->ip = 0; memcpy(p->pa, q, sizeof(float[2]) * (size_t)n); }
static int walk(Pas *p) { /* krok do następnego punktu; 1 = doszedł */
  if (p->ip >= p->np) return 1;
  if (p->wait > 0) { p->wait -= DT; return 0; }
  float da = p->pa[p->ip][0] - p->a, db = p->pa[p->ip][1] - p->b, d = hypotf(da, db), st = p->spd * DT * (!p->incar && fabsf(p->a) > KO_HP ? 0.8f : 1); if (d < st + 0.01f) { p->a = p->pa[p->ip][0]; p->b = p->pa[p->ip][1]; p->ip++; return p->ip >= p->np; }
  float yaw = atan2f(da, db), k = yaw - p->yaw; while (k > PI_F) k -= 2 * PI_F; while (k < -PI_F) k += 2 * PI_F; p->yaw += CLAMP(k, -7 * DT, 7 * DT); p->a += da / d * st; p->b += db / d * st; return 0;
}
static void turn(Pas *p, float yaw) { float k = yaw - p->yaw; while (k > PI_F) k -= 2 * PI_F; while (k < -PI_F) k += 2 * PI_F; p->yaw += CLAMP(k * 0.12f, -5 * DT, 5 * DT); }
static int at_station(int t, int *sta, int *k) { const KxrlTrain *q = &Ko.R.t[t]; if (q->at < 0) return 0; const KxrlLeg *l = &Ko.R.leg[q->leg]; *sta = l->stop[q->at].id; KxrlPt p; float s = fmodf(q->s - 10 + l->len, l->len); kxrl_leg_at(l, s, &p); *k = p.dx * Ko.sta[*sta].dx + p.dz * Ko.sta[*sta].dz > 0; return 1; }
static int door_side(int t) { return Ko.R.t[t].rev ? 0 : 1; } /* peron zawsze po prawej: który bok wagonu */
static void door_plat(int t, int c, int e, const KSta *S, float *a, float *b) { float o[3]; kxlv_world(Ko.lv, Tr[t].fr[c], (e ? 1 : -1) * KW_DX, KO_FLR, door_side(t) ? 1.0f : -1.0f, o); float dx = o[0] - S->x, dz = o[2] - S->z; *a = dx * S->dx + dz * S->dz; *b = fabsf(-dx * S->dz + dz * S->dx); }
static void to_frame(Pas *p, int t, int c, int in) { /* przejście przez próg: z układu peronu do wagonu albo odwrotnie */
  V3 w; float d, o[3]; if (in) { on_plat(&Ko.sta[p->sta], p->a, p->b, p->k, &w, &d); kxlv_local(Ko.lv, Tr[t].fr[c], w.x, w.y, w.z, o); p->a = o[0]; p->b = o[2]; p->incar = 1; p->yaw = o[2] > 0 ? PI_F : 0; }
  else { kxlv_world(Ko.lv, Tr[t].fr[c], p->a, KO_FLR, p->b, o); const KSta *S = &Ko.sta[p->sta]; float dx = o[0] - S->x, dz = o[2] - S->z; p->a = dx * S->dx + dz * S->dz; p->b = fabsf(-dx * S->dz + dz * S->dx); p->incar = 0; p->yaw = 0; }
}
static int crowd_n(int base) { return (int)(base * people_crowd() + 0.5f); }
static int nearWas = -1; /* stacja, przy której był gracz */
static void pas_tick(void) {
  V3 c = v3(W.px, W.gy, W.pz); int near = -1; float nd = 48;
  for (int i = 0; i < Ko.nsta; i++) { float d = hypotf(Ko.sta[i].x - c.x, Ko.sta[i].z - c.z); if (d < nd) { nd = d; near = i; } }
  static float arr;
  for (int i = 0; i < npas; i++) if (!people_rail_ok(pas[i].ped)) { pas[i] = pas[--npas]; i--; } /* potrącony albo zastrzelony: dalej zajmuje się nim ludzie.c */
  /* znikają, gdy gracz odejdzie */
  for (int i = 0; i < npas; i++) { Pas *p = &pas[i]; float x, z; if (p->incar) { float o[3]; kxlv_world(Ko.lv, Tr[p->tr].fr[p->car], 0, 0, 0, o); x = o[0]; z = o[2]; } else { x = Ko.sta[p->sta].x; z = Ko.sta[p->sta].z; } if (hypotf(x - c.x, z - c.z) > (p->incar ? 46 : 62)) { pas_drop(i, 0); i--; } }
  /* stacja: ktoś już czeka, potem dochodzą kolejni */
  if (near >= 0) {
    const KSta *S = &Ko.sta[near]; int n = 0, want = crowd_n(S->side == 3 ? 9 : 5); for (int i = 0; i < npas; i++) n += !pas[i].incar && pas[i].sta == near && pas[i].st <= PS_BOARD; for (int i = 0; i < npas; i++) n += pas[i].st == PS_ARRIVE && pas[i].sta == near;
    int first = nearWas != near; arr -= DT;
    for (int q = 0; q < (first ? want : 1) && n < want && (first || arr <= 0); q++) {
      int k = S->side == 3 ? rnd(2) : S->side == 1; float u = -9.5f + rnd(20), l = 2.75f + rnd(80) / 100.0f; if (fabsf(fabsf(u) - 3.1f) < 0.9f && l > 3.4f) l = 3.2f;
      int cl = 0; for (int i = 0; i < npas; i++) cl |= !pas[i].incar && pas[i].sta == near && pas[i].k == k && fabsf((pas[i].np ? pas[i].pa[pas[i].np - 1][0] : pas[i].a) - u) < 0.6f; if (cl) continue;
      int e = S->st[k][0].ok && (!S->st[k][1].ok || rnd(2)) ? 0 : 1; if (!S->st[k][e].ok) continue; int i = pas_new(first ? PS_WAIT : PS_ARRIVE); if (i < 0) break;
      Pas *p = &pas[i]; p->sta = near; p->k = k; p->a = u; p->b = l; p->yaw = PI_F + (rnd(100) - 50) / 60.0f; n++; if (!first) { float g = e ? 1.0f : -1.0f, h = 3.93f - g * (k ? 1 : -1) * 0.21f /* w górę i w dół każdy trzyma się swojej prawej */, q4[4][2] = {{g * (KO_HP + S->st[k][e].run), h}, {g * KO_HP, h}, {g * (KO_HP - 0.7f), 3.6f}, {u, l}}; p->a = g * (KO_HP + S->st[k][e].run + 1); p->b = h; p->yaw = g > 0 ? -PI_F / 2 : PI_F / 2; go(p, 4, (const float (*)[2])q4); }
      place(p, 1); arr = 1.5f + rnd(40) / 10.0f;
    }
  }
  nearWas = near;
  /* wagony w pobliżu dostają pasażerów, zanim będzie widać, że są puste */
  for (int t = 0; t < Ko.R.nt; t++) {
    float dm = 99; for (int q = 0; q < KO_NCAR; q++) { float o[3]; kxlv_world(Ko.lv, Tr[t].fr[q], 0, 0, 0, o); float d = hypotf(o[0] - c.x, o[2] - c.z); if (d < dm) dm = d; if (d < 42 && !(Tr[t].shown >> q & 1)) { Tr[t].shown |= 1 << q; int n = crowd_n(3 + rnd(4)); for (int i = 0; i < n; i++) { int s = slot_pick(t, q), id; if (s < 0 || (id = pas_new(PS_RIDE)) < 0) break; Pas *p = &pas[id]; p->tr = t; p->car = q; p->slot = s; p->incar = 1; slot_pos(s, &p->a, &p->b, &p->yaw, &p->sit); place(p, 1); } } }
    if (dm > 52) Tr[t].shown = 0;
  }
  for (int i = 0; i < npas; i++) {
    Pas *p = &pas[i]; p->t += DT; int sta, k;
    switch (p->st) {
      case PS_ARRIVE: if (walk(p)) { p->st = PS_WAIT; p->np = 0; } break;
      case PS_WAIT:
        turn(p, PI_F + 0.4f * sinf(p->t * 0.13f + p->ped));
        for (int t = 0; t < Ko.R.nt; t++) if (Ko.R.t[t].state == KXRL_OPEN && at_station(t, &sta, &k) && sta == p->sta && k == p->k && Ko.R.t[t].tm < 5 && Ko.R.t[t].tm > 1.2f + (p->ped % 7) * 0.25f && (p->ped + (int)p->t / 40) % 5) {
          float best = 99; for (int q = 0; q < KO_NCAR * 2; q++) { float a, b, d; door_plat(t, q / 2, q & 1, &Ko.sta[sta], &a, &b); d = fabsf(a - p->a); for (int j = 0; j < npas; j++) d += pas[j].st == PS_BOARD && pas[j].tr == t && pas[j].car == q / 2 && pas[j].door == (q & 1) ? 1.6f : 0; if (d < best) { best = d; p->car = q / 2; p->door = q & 1; } }
          if (best > 6 || (p->slot = slot_pick(t, p->car)) < 0) { p->car = -1; break; }
          float a, b; door_plat(t, p->car, p->door, &Ko.sta[sta], &a, &b); float q2[3][2] = {{a, 2.45f}, {a, 1.95f}, {a, 1.72f}}; p->tr = t; go(p, 3, (const float (*)[2])q2); p->st = PS_BOARD; break;
        }
        break;
      case PS_BOARD: { const KxrlTrain *t = &Ko.R.t[p->tr];
        if ((t->state == KXRL_CLOSING || t->state == KXRL_READY || t->state == KXRL_RUN) && p->b > 2.0f) { p->st = PS_WAIT; p->np = 0; p->tr = p->car = p->slot = -1; float q1[1][2] = {{p->a, 2.9f}}; go(p, 1, (const float (*)[2])q1); p->st = PS_ARRIVE; break; }
        if (p->ip == 1 && p->b < 2.6f) for (int j = 0; j < npas; j++) if (j != i && pas[j].tr == p->tr && pas[j].car == p->car && ((pas[j].st == PS_BOARD && pas[j].b < p->b - 0.02f && fabsf(pas[j].a - p->a) < 0.4f) || (pas[j].st == PS_OUT && pas[j].door == p->door))) { p->wait = 0.05f; break; } /* najpierw wysiadający, potem po kolei */
        if (walk(p)) { float x, z, y; int s; slot_pos(p->slot, &x, &z, &y, &s); to_frame(p, p->tr, p->car, 1); float dx = (p->door ? 1 : -1) * KW_DX, q3[3][2] = {{dx, p->b > 0 ? 0.12f : -0.12f}, {x, z > 0 ? 0.12f : -0.12f}, {x, s ? (z > 0 ? 0.38f : -0.38f) : z}}; go(p, 3, (const float (*)[2])q3); p->st = PS_SEAT; } } break;
      case PS_SEAT: if (walk(p)) { slot_pos(p->slot, &p->a, &p->b, &p->yaw, &p->sit); p->np = 0; p->st = PS_RIDE; p->t = 0; } break;
      case PS_RIDE: if (Ko.R.t[p->tr].state == KXRL_OPENING && Ko.R.t[p->tr].door > 0.9f && at_station(p->tr, &sta, &k)) {
          if (rnd(100) < (Ko.sta[sta].term ? 25 : 1) || (p->t > 60 && rnd(100) < 4)) { p->sta = sta; p->k = k; p->sit = 0; p->st = PS_OUT; p->door = fabsf(p->a) < 0.3f ? rnd(2) : p->a > 0; float dx = (p->door ? 1 : -1) * KW_DX, sd = door_side(p->tr) ? 1.0f : -1.0f, q4[4][2] = {{p->a, p->b > 0 ? 0.18f : -0.18f}, {dx, 0}, {dx, sd * 0.8f}, {dx, sd * 1.05f}}; p->yaw = p->b > 0 ? PI_F : 0; go(p, 4, (const float (*)[2])q4); p->wait = 0.05f + rnd(100) / 90.0f; } }
        break;
      case PS_OUT: if (Ko.R.t[p->tr].state == KXRL_RUN) { p->st = PS_SEAT; float x, z, y; int s; slot_pos(p->slot, &x, &z, &y, &s); float q1[1][2] = {{x, s ? (z > 0 ? 0.38f : -0.38f) : z}}; go(p, 1, (const float (*)[2])q1); break; }
        if (walk(p)) { to_frame(p, p->tr, p->car, 0); p->tr = p->car = p->slot = -1; const KSta *S = &Ko.sta[p->sta]; int e = p->a > 0; if (!S->st[p->k][e].ok) e ^= 1; if (!S->st[p->k][e].ok) { p->st = PS_WAIT; break; }
          float g = e ? 1.0f : -1.0f, r = S->st[p->k][e].run, h = 3.93f + g * (p->k ? 1 : -1) * 0.21f, q5[5][2] = {{p->a + g * 0.5f, 2.75f}, {g * (KO_HP - 0.7f), 3.55f + rnd(20) / 100.0f}, {g * KO_HP, h}, {g * (KO_HP + r), h}, {g * (KO_HP + r + 0.9f), 4.0f}}; go(p, 5, (const float (*)[2])q5); p->st = PS_LEAVE; }
        break;
      case PS_LEAVE: if (walk(p)) { pas_drop(i, 1); i--; continue; } break;
    }
    /* gracz na drodze: przystaje i przepuszcza */
    if (p->np > p->ip && p->wait <= 0) { V3 w; float yw; if (people_rail_at(p->ped, &w, &yw)) { float dx = W.px - w.x, dz = W.pz - w.z, d = hypotf(dx, dz); int in = d < 0.55f && fabsf(W.gy - w.y) < 0.6f && (dx * sinf(yw) + dz * cosf(yw)) > 0; if (in && p->blk < 0.9f) { p->wait = 0.05f; p->blk += DT * 2; } else if (!in) p->blk = fmaxf(0, p->blk - DT * 0.5f); } }
    place(p, 0);
  }
}
int kol_people_push(float *x, float *z, float y, float r) { int hit = trm_people_push(x, z, y, r); for (int i = 0; i < npas; i++) { V3 w; float yw; if (!people_rail_at(pas[i].ped, &w, &yw) || fabsf(w.y - y) > 0.7f) continue; float dx = *x - w.x, dz = *z - w.z, d = hypotf(dx, dz), m = (r + (pas[i].sit ? 0.10f : 0.12f)) * (pas[i].blk > 0.9f ? 0.55f : 1); /* po chwili przeciska się bokiem */ if (d < m && d > 1e-4f) { *x += dx / d * (m - d); *z += dz / d * (m - d); hit = 1; } } return hit; }

/* ---------------------------------------------------------------- krok */
static void pose_all(float alpha, int jump) {
  for (int t = 0; t < Ko.R.nt; t++) for (int c = 0; c < KO_NCAR; c++) { KxrlPose p; kxrl_car(&Ko.R, t, c, alpha, &p); if (jump) kxlv_jump(Ko.lv, Tr[t].fr[c], p.x, p.y, p.z, p.yaw, p.slope); else kxlv_pose(Ko.lv, Tr[t].fr[c], p.x, p.y, p.z, p.yaw, p.slope); int s = door_side(t); for (int e = 0; e < 2; e++) { kxlv_enable(Ko.lv, Tr[t].door[c][s][e], Ko.R.t[t].door < 0.55f); kxlv_enable(Ko.lv, Tr[t].door[c][!s][e], 1); } }
}
static int leg_line(int leg) { return leg < 2 ? 1 : leg < 4 ? 2 : 3; }
static void hero_where(void) { /* peron, na którym stoi, i trasa, której używa ta krawędź */
  He.sta = -1; if (He.fr) return;
  for (int i = 0; i < Ko.nsta; i++) { const KSta *S = &Ko.sta[i]; float dx = W.px - S->x, dz = W.pz - S->z; if (fabsf(dx) + fabsf(dz) > 26) continue; float u = dx * S->dx + dz * S->dz, l = -dx * S->dz + dz * S->dx; if (fabsf(u) < KO_HP + 0.6f && fabsf(l) > KO_P0 - 0.1f && fabsf(l) < KO_P1 + 0.1f && W.gy > S->y - 0.2f) { He.sta = i; He.side = l > 0; } }
}
static void sounds(void) {
  static int prevSt[32]; int best[2] = {-1, -1}; float bd[2] = {70, 70}; V3 c = g_camPos;
  for (int t = 0; t < Ko.R.nt; t++) {
    KxrlPose p; kxrl_car(&Ko.R, t, 1, 1, &p); float d = hypotf(hypotf(p.x - c.x, p.z - c.z), p.y - c.y), dc = fmaxf(0, d - 6); if (He.fr && He.tr == t) d = -1;
    if (d < bd[0]) { best[1] = best[0]; bd[1] = bd[0]; best[0] = t; bd[0] = d; } else if (d < bd[1]) { best[1] = t; bd[1] = d; }
    int st = Ko.R.t[t].state; if (t < 32 && st != prevSt[t]) { if (dc < 26) { if (st == KXRL_OPENING || st == KXRL_CLOSING) sfx_play_pan(SFX_DOOR, 0.55f / (1 + dc * 0.12f), 0); if (st == KXRL_CLOSING) sfx_play_pan(SFX_BELL, 0.30f / (1 + dc * 0.15f), 0); } prevSt[t] = st; }
  }
  for (int i = 0; i < TR_MAX; i++) { float x, y, z, v, k; int in; if (!trm_src(i, &x, &y, &z, &v, &k, &in)) break; float d = in ? -1 : hypotf(hypotf(x - c.x, z - c.z), y - c.y) * 1.25f + 2; if (d > 60) continue; if (d < bd[0]) { best[1] = best[0]; bd[1] = bd[0]; best[0] = 100 + i; bd[0] = d; } else if (d < bd[1]) { best[1] = 100 + i; bd[1] = d; } }
  for (int q = 0; q < KX_TRAINS; q++) {
    int t = best[q]; if (t < 0) { audio_train(q, NULL); continue; }
    if (t >= 100) { /* tramwaj: ciszej, bez huku konstrukcji, za to zgrzyt na łukach */
      static float tv[2]; static int tt[2] = {-1, -1}; float x, y, z, v, k; int in; trm_src(t - 100, &x, &y, &z, &v, &k, &in); float acc = tt[q] == t ? (v - tv[q]) * 60 : 0, dx = x - c.x, dz = z - c.z, d = fmaxf(hypotf(dx, dz) - 3, 0); tv[q] = v; tt[q] = t;
      KxTrainIn i = {v * 1.7f, CLAMP(acc / 0.9f, 0, 1), CLAMP(-acc / 1.0f, 0, 1), k * CLAMP(v * 0.4f, 0, 1), 0.12f, in ? 0.6f : 0, (in ? 0.40f : 0.55f * powf(CLAMP(1 - d / 46, 0, 1), 1.6f)), in ? 0 : CLAMP(-(dx * cosf(W.yaw) - dz * sinf(W.yaw)) / (d + 6), -0.8f, 0.8f), in ? 3200 : CLAMP(8000 - d * 130, 900, 8000)};
      audio_train(q, &i); continue;
    }
    KxrlPose a, b, m; kxrl_car(&Ko.R, t, 0, 1, &a); kxrl_car(&Ko.R, t, KO_NCAR - 1, 1, &b); kxrl_car(&Ko.R, t, 1, 1, &m); float turnK = a.yaw - b.yaw; while (turnK > PI_F) turnK -= 2 * PI_F; while (turnK < -PI_F) turnK += 2 * PI_F;
    static float pv[2]; static int pt[2] = {-1, -1}; float v = Ko.R.t[t].v, acc = pt[q] == t ? (v - pv[q]) * 60 : 0; pv[q] = v; pt[q] = t; int in = He.fr && He.tr == t; float dx = m.x - c.x, dz = m.z - c.z, d = fmaxf(bd[q], 0), g = in ? 0.50f : 0.85f * powf(CLAMP(1 - fmaxf(0, d - 5) / 62, 0, 1), 2);
    KxTrainIn i = {v * 1.9f, CLAMP(acc / 0.7f, 0, 1), CLAMP(-acc / 0.8f, 0, 1), CLAMP(fabsf(turnK) * 1.4f, 0, 1), 1, (float)in, g, in ? 0 : CLAMP(-(dx * cosf(W.yaw) - dz * sinf(W.yaw)) / (d + 6), -0.8f, 0.8f), in ? 2600 : CLAMP(9000 - d * 120, 900, 9000)};
    audio_train(q, &i);
  }
}
void kol_update(void) {
  if (!Ko.lv || !Mi) return;
  static int first = 1; if (first) { first = 0; for (int i = 0; i < 240; i++) kxrl_step(&Ko.R, DT); pose_all(1, 1); }
  int foot = car_player() < 0 && !W.ride; KxlvHit h; int was = He.fr; He.fr = 0;
  if (foot && kxlv_ground(Ko.lv, W.px, W.gy + 0.02f, W.pz, 0.1f, &h) && h.frame && fabsf(h.y - W.gy) < 0.14f) { int ok = 0; He.fr = h.frame; for (int t = 0; t < Ko.R.nt; t++) for (int c = 0; c < KO_NCAR; c++) if (Tr[t].fr[c] == h.frame) { He.tr = t; He.car = c; ok = 1; } if (!ok) He.fr = 0; /* wagon tramwaju: tramwaj_ruch.c */ }
  /* ktoś w drzwiach: konduktor czeka */
  for (int t = 0; t < Ko.R.nt; t++) {
    KxrlTrain *q = &Ko.R.t[t]; q->hold = 0; if (q->state != KXRL_OPEN && q->state != KXRL_CLOSING) continue; float sd = door_side(t) ? 1.0f : -1.0f;
    if (foot) for (int c = 0; c < KO_NCAR; c++) { float o[3]; kxlv_local(Ko.lv, Tr[t].fr[c], W.px, W.gy, W.pz, o); if (fabsf(o[1] - KO_FLR) < 0.4f && fabsf(fabsf(o[0]) - KW_DX) < 0.55f && o[2] * sd > 0.46f && o[2] * sd < 1.06f) q->hold = 1; }
    for (int i = 0; i < npas && !q->hold; i++) if (pas[i].tr == t && ((pas[i].st == PS_BOARD && pas[i].b < 2.0f) || (pas[i].st == PS_SEAT && pas[i].ip == 0) || (pas[i].st == PS_OUT && pas[i].ip >= 2))) q->hold = 1;
  }
  kxrl_step(&Ko.R, DT); pose_all(1, 0);
  if (He.fr) {
    if (He.sit == 1) { float o[3]; if (!W.seated) He.sit = 0; else { W.ppx = W.px; W.ppz = W.pz; float y = W.gy, x = W.standX, z = W.standZ; kxlv_carry(Ko.lv, He.fr, &x, &y, &z, NULL); W.standX = x; W.standZ = z; kxlv_world(Ko.lv, He.fr, He.lx, KO_FLR, He.lz, o); } }
    float y = W.gy; kxlv_carry(Ko.lv, He.fr, &W.px, &y, &W.pz, &W.yaw); W.gy = y;
  } else if (He.sit == 1) He.sit = 0;
  /* skład najeżdża na kogoś, kto stoi na torach */
  if (He.hitT > 0) He.hitT -= DT;
  if (foot && !He.fr) for (int t = 0; t < Ko.R.nt; t++) for (int c = 0; c < KO_NCAR; c++) {
    float o[3], w[3]; kxlv_local(Ko.lv, Tr[t].fr[c], W.px, W.gy, W.pz, o); if (o[1] < -0.3f || o[1] > KO_FLR - 0.12f || fabsf(o[0]) > KW_L + 0.35f || fabsf(o[2]) > KW_W + 0.20f) continue;
    float v = Ko.R.t[t].v; o[2] = o[2] < 0 ? -KW_W - 0.24f : KW_W + 0.24f; kxlv_world(Ko.lv, Tr[t].fr[c], o[0], o[1], o[2], w); W.px = w[0]; W.pz = w[2]; if (v > 0.8f && He.hitT <= 0) { He.hitT = 1.5f; world_hurt_player((int)(12 + v * 8)); sfx_play(SFX_PUNCH); }
  }
  hero_where();
  static int pst = -1, ptr = -1; if (He.fr) { const KxrlTrain *q = &Ko.R.t[He.tr]; const KxrlLeg *l = &Ko.R.leg[q->leg]; int n = kxrl_next(&Ko.R, He.tr);
    if (ptr == He.tr && pst != q->state && q->state == KXRL_RUN && pst == KXRL_READY && n >= 0) { static char b[96]; const KSta *S = &Ko.sta[l->stop[n].id]; snprintf(b, sizeof b, "Następna stacja: %s.", S->name); people_say("Konduktor", b); }
    if (ptr == He.tr && pst != q->state && q->state == KXRL_OPENING && q->at >= 0) { static char b[96]; snprintf(b, sizeof b, "%s. Drzwi po prawej!", Ko.sta[l->stop[q->at].id].name); people_say("Konduktor", b); }
    pst = q->state; ptr = He.tr; } else { ptr = -1; pst = -1; }
  (void)was; pas_tick(); sounds();
}

/* ---------------------------------------------------------------- podpowiedzi i siadanie */
static int seat_find(float *x, float *z, float *yaw, float *h, int *incar) {
  float fx = sinf(W.yaw), fz = cosf(W.yaw), bd = 0.95f; int ok = 0;
  if (He.fr) for (int k = 0; k < 16; k++) { float lx, lz, ly, o[3], q[3]; int s; slot_pos(k, &lx, &lz, &ly, &s); if (!slot_free(He.tr, He.car, k)) continue; kxlv_world(Ko.lv, He.fr, lx, KO_FLR, lz, o); float dx = o[0] - W.px, dz = o[2] - W.pz, d = hypotf(dx, dz); if (d > bd || (dx * fx + dz * fz) / (d + 1e-4f) < 0.5f) continue; bd = d; kxlv_world(Ko.lv, He.fr, lx + sinf(ly), KO_FLR, lz + cosf(ly), q); *x = o[0]; *z = o[2]; *yaw = atan2f(q[0] - o[0], q[2] - o[2]); *h = 0.265f; *incar = 1; He.ltx = lx; He.ltz = lz; ok = 1; }
  else if (He.sta >= 0) for (int e = -1; e <= 1; e += 2) for (int j = -1; j <= 1; j += 2) { const KSta *S = &Ko.sta[He.sta]; float g = He.side ? 1.0f : -1.0f; KxrlPt q; ko_pt(S, e * 3.1f + j * 0.24f, g * 3.98f, &q); float dx = q.x - W.px, dz = q.z - W.pz, d = hypotf(dx, dz); if (d > bd || (dx * fx + dz * fz) / (d + 1e-4f) < 0.5f) continue; bd = d; *x = q.x; *z = q.z; *yaw = atan2f(q.dz * g, -q.dx * g); *h = 0.29f; *incar = 0; ok = 1; }
  return ok;
}
int kol_use(void) {
  if (stk_use()) return 1;
  float x, z, y, h; int in; if (!Ko.lv || !Mi || W.seated || !seat_find(&x, &z, &y, &h, &in)) return 0;
  W.standX = W.px; W.standZ = W.pz; W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = y; W.pitch = 0; W.seatEye = h + 0.34f; W.seated = 1; He.sit = in ? 1 : 2; He.lx = He.ltx; He.lz = He.ltz; return 1;
}
const char *kol_prompt(void) { float x, z, y, h; int in; { const char *q = Mi ? stk_prompt() : NULL; if (q) return q; } return Ko.lv && Mi && !W.seated && (He.fr || He.sta >= 0) && seat_find(&x, &z, &y, &h, &in) ? "Usiądź" : NULL; }
const char *kol_info(void) {
  static char b[160]; if (!Ko.lv || !Mi) return NULL;
  { const char *q = trm_info(); if (!q) q = stk_info(); if (q) return q; }
  if (He.fr) { const KxrlTrain *q = &Ko.R.t[He.tr]; int n = kxrl_next(&Ko.R, He.tr); const KxrlLeg *l = &Ko.R.leg[q->leg]; if (q->at >= 0 && q->state != KXRL_RUN) { snprintf(b, sizeof b, "Stacja %s", Ko.sta[l->stop[q->at].id].name); return b; } if (n < 0) return NULL; snprintf(b, sizeof b, "Kierunek %s  •  następna stacja %s", LEGN[q->leg], Ko.sta[l->stop[n].id].name); return b; }
  if (He.sta < 0) return NULL;
  static int ts = -1; static float eta[8], tw; static int leg[8], ne; if (fabsf(g_time - tw) > 0.3f || ts != He.sta * 2 + He.side) { /* najbliższe odjazdy z tej krawędzi */
    tw = g_time; ts = He.sta * 2 + He.side; ne = 0; for (int q = 0; q < Ko.R.nleg; q++) for (int i = 0; i < Ko.R.leg[q].nstop; i++) { const KxrlLeg *l = &Ko.R.leg[q]; if (l->stop[i].id != He.sta) continue; KxrlPt p; float s = l->stop[i].s - 10; if (s < 0) s = l->closed ? s + l->len : 0; kxrl_leg_at(l, s, &p); const KSta *S = &Ko.sta[He.sta]; if ((p.dx * S->dx + p.dz * S->dz > 0) != He.side) continue; int tr; float e = kxrl_eta(&Ko.R, q, i, &tr); if (e < 0) continue; int k = ne < 8 ? ne++ : 7; while (k > 0 && eta[k - 1] > e) { eta[k] = eta[k - 1]; leg[k] = leg[k - 1]; k--; } eta[k] = e; leg[k] = q; }
  }
  int n = snprintf(b, sizeof b, "%s", Ko.sta[He.sta].name); for (int i = 0; i < ne && i < 2 && n < 120; i++) { int q = leg[i]; const char *d = Ko.sta[He.sta].term ? LEGN[q ^ 1] : LEGN[q]; int t = (int)(eta[i] / 5 + 0.5f) * 5; if (eta[i] <= 0) n += snprintf(b + n, sizeof b - (size_t)n, "  •  %s: na peronie", d); else if (eta[i] < 7) n += snprintf(b + n, sizeof b - (size_t)n, "  •  %s: wjeżdża", d); else n += snprintf(b + n, sizeof b - (size_t)n, "  •  %s za %d:%02d", d, t / 60, t % 60); }
  return b;
}

/* ---------------------------------------------------------------- rysowanie */
void kol_dry(void) { /* przed klatką: dachy najbliższych wagonów zatrzymują deszcz */
  r_dry_clear(); if (!Ko.lv || !Mi || g_wx.now.rain + g_wx.now.snow + g_wx.wet < 0.01f) return; stk_dry(); float bd[R_NBOX]; KxrlPose bp[R_NBOX]; int n = 0, nt = 0;
  for (int t = 0; t < Ko.R.nt; t++) for (int c = 0; c < KO_NCAR; c++) {
    KxrlPose p; kxrl_car(&Ko.R, t, c, CLAMP(g_alpha, 0, 1), &p); float d = hypotf(p.x - W.px, p.z - W.pz); int k = n; if (d > 30) continue;
    while (k > 0 && bd[k - 1] > d) k--;
    if (k >= R_NBOX) continue;
    for (int q = n < R_NBOX ? n++ : R_NBOX - 1; q > k; q--) { bd[q] = bd[q - 1]; bp[q] = bp[q - 1]; } bd[k] = d; bp[k] = p;
  }
  KxrlPose tp; for (int i = 0; n < R_NBOX && trm_dry(i, &tp); i++) { if (hypotf(tp.x - W.px, tp.z - W.pz) > 30) continue; r_dry_box(tp.x, tp.z, tp.yaw, TW_L - 0.06f, TW_IN + 0.02f, tp.y + 0.30f, tp.y + TW_TOP + 0.30f); if (++nt >= R_NBOX - n) break; }
  for (int i = 0; i < n; i++) r_dry_box(bp[i].x, bp[i].z, bp[i].yaw, KW_L - 0.02f, KW_IN + 0.015f, bp[i].y + 0.35f, bp[i].y + KW_TOP + 0.34f);
}
void kol_draw(void) {
  if (!Ko.lv || !Mi) return;
  kol_models();
  V3 c = g_camPos; float al = CLAMP(g_alpha, 0, 1), nk = g_nightK; int sh = r_shadow_active();
  for (int t = 0; t < Ko.R.nt; t++) {
    const KxrlTrain *q = &Ko.R.t[t]; KxrlPose m; kxrl_car(&Ko.R, t, 1, al, &m); if (hypotf(m.x - c.x, m.z - c.z) > (sh ? 60 : g_viewFar + 12)) continue; int sd = door_side(t);
    for (int k = 0; k < KO_NCAR; k++) {
      KxrlPose p; kxrl_car(&Ko.R, t, k, al, &p); float d = hypotf(p.x - c.x, p.z - c.z); if (!r_visible_sphere(p.x, p.y + 1, p.z, 3.7f)) continue;
      float sw = sinf(g_time * 4.7f + t * 2 + k) * 0.0045f * fminf(1, q->v * 0.25f); M4 M = m4_mul(m4_mul(m4_translate(p.x, p.y, p.z), m4_roty(p.yaw)), m4_mul(m4_rotz(atanf(p.slope)), m4_rotx(sw)));
      if (d > (sh ? 26 : g_cfg.detail < 0.7f ? 30 : 44)) { r_draw(&ko_mesh[KM_FAR], &M, 0); }
      else {
        r_draw(&ko_mesh[KM_BODY], &M, 0); if (!sh || sh == 3) r_draw(&ko_mesh[KM_IN], &M, 0);
        if (!sh) auto_pane_wet(q->v, t * 3 + k, d < 24);
        for (int e = 0; e < 2; e++) for (int s = 0; s < 2; s++) { float x = (e ? 1 : -1) * (KW_DX - (s == sd ? 0.70f * (q->door * q->door * (3 - 2 * q->door)) : 0)); M4 D = m4_mul(M, m4_mul(m4_translate(x, 0, 0), s ? m4_identity() : m4_roty(PI_F))); r_draw(&ko_mesh[KM_DOOR], &D, 0); if (!sh) r_draw_glass(&ko_mesh[KM_DGLASS], &D, 0x1CFFFFFF); }
        if (!sh) { r_draw_glass(&ko_mesh[KM_GLASS], &M, 0x1CFFFFFF); r_glass_wet(NULL); if (d < 26) for (int e = -1; e <= 1; e += 2) { float cs = cosf(p.yaw), sn = sinf(p.yaw); r_light(p.x + cs * e * 1.6f, p.y + 1.75f, p.z - sn * e * 1.6f, 1.05f * (0.35f + 0.65f * nk), 0.84f * (0.35f + 0.65f * nk), 0.52f * (0.35f + 0.65f * nk), 2.6f); } }
      }
    }
    if (sh) continue;
    /* reflektor z przodu, czerwone światła z tyłu, iskry przy ruszaniu */
    int hd = q->rev ? KO_NCAR - 1 : 0; float g = q->rev ? -1.0f : 1.0f; KxrlPose a, b; kxrl_car(&Ko.R, t, hd, al, &a); kxrl_car(&Ko.R, t, KO_NCAR - 1 - hd, al, &b); float L = KW_L + 0.12f, dxh = cosf(a.yaw) * g, dzh = -sinf(a.yaw) * g, dxt = cosf(b.yaw) * g, dzt = -sinf(b.yaw) * g;
    V3 h = v3(a.x + dxh * L, a.y + 1.72f, a.z + dzh * L); if ((c.x - h.x) * dxh + (c.z - h.z) * dzh > 0) r_glow(h.x, h.y, h.z, 0.42f, 1.3f, 1.1f, 0.75f); if (nk > 0.3f && hypotf(h.x - c.x, h.z - c.z) < 50) r_light(h.x + dxh * 2.5f, h.y - 0.6f, h.z + dzh * 2.5f, 1.5f * nk, 1.25f * nk, 0.85f * nk, 7);
    for (int e = -1; e <= 1; e += 2) { V3 z = v3(b.x - dxt * L - dzt * 0.55f * e, b.y + 1.5f, b.z - dzt * L + dxt * 0.55f * e); if ((c.x - z.x) * dxt + (c.z - z.z) * dzt < 0) r_glow(z.x, z.y, z.z, 0.15f, 1.0f, 0.10f, 0.05f); }
    if (q->v > 0.6f && q->v < 4 && fmodf(g_time * 11 + t * 3, 1) < 0.22f) { r_glow(m.x + m.slope, m.y + 0.03f, m.z, 0.14f, 0.7f, 1.0f, 1.8f); if (hypotf(m.x - c.x, m.z - c.z) < 40) r_light(m.x, m.y + 0.2f, m.z, 0.5f, 0.8f, 1.6f, 3); }
  }
}
void kol_station(int i, int side, float *x, float *y, float *z, float *yaw) { const KSta *S = &Ko.sta[CLAMP(i, 0, Ko.nsta - 1)]; int k = S->side == 3 ? side & 1 : S->side == 1, e = S->st[k][1].ok; KxrlPt q; float g = k ? 1.0f : -1.0f; if (side & 2) { ko_pt(S, 0, g * 3.0f, &q); *y = q.y + KO_FLR; *yaw = atan2f(q.dz * g, -q.dx * g); } else { float d = e ? 1.0f : -1.0f; ko_pt(S, d * (KO_HP + S->st[k][e].run + 1.2f), g * 3.93f, &q); *y = street(q.x, q.z); *yaw = atan2f(-q.dx * d, -q.dz * d); } *x = q.x; *z = q.z; }
int kol_line(int ax, float (*o)[2], int max) { if (ax >= Ko.nax) return 0; float a = Ko.e0[ax], b = Ko.e1[ax]; int n = (int)((b - a) / 6) + 2; if (n > max) n = max; for (int i = 0; i < n; i++) { KxrlPt p; kxrl_at(&Ko.R.ax[ax], a + (b - a) * i / (n - 1), &p); o[i][0] = p.x; o[i][1] = p.z; } return n; }
void kol_debug(void) {
  int st[7] = {0}; for (int i = 0; i < npas; i++) st[pas[i].st]++;
  printf("kolej: pasazerow %d (czeka %d wsiada %d siada %d jedzie %d wysiada %d wychodzi %d nadchodzi %d), gracz wagon %d stacja %s, poz %.2f %.2f %.2f\n", npas, st[0], st[1], st[2], st[3], st[4], st[5], st[6], He.fr, He.sta >= 0 ? Ko.sta[He.sta].name : "-", W.px, W.gy, W.pz);
  { const char *i = kol_info(); if (i) printf("  tablica: %s\n", i); }
  for (int t = 0; t < Ko.R.nt; t++) { KxrlPose p; kxrl_car(&Ko.R, t, 1, 1, &p); float d = hypotf(p.x - W.px, p.z - W.pz); if (d < 90) printf("  sklad %d linia %d stan %d v %.1f drzwi %.2f odl %.0f\n", t, leg_line(Ko.R.t[t].leg), Ko.R.t[t].state, Ko.R.t[t].v, Ko.R.t[t].door, d); }
}
void kol_skip(float sec) { /* debug: przewija ruch; sec < 0: aż skład podjedzie na peron gracza */
  hero_where(); int n = sec < 0 ? 60 * 400 : (int)(sec * 60);
  for (int i = 0; i < n; i++) { for (int t = 0; t < Ko.R.nt; t++) Ko.R.t[t].hold = 0; kxrl_step(&Ko.R, DT); if (sec < 0 && He.sta >= 0 && i % 30 == 0) { int hit = 0; for (int q = 0; q < Ko.R.nleg; q++) for (int j = 0; j < Ko.R.leg[q].nstop; j++) { const KxrlLeg *l = &Ko.R.leg[q]; if (l->stop[j].id != He.sta) continue; KxrlPt p; kxrl_leg_at(l, fmaxf(0, l->stop[j].s - 10), &p); const KSta *S = &Ko.sta[He.sta]; if ((p.dx * S->dx + p.dz * S->dz > 0) != He.side) continue; int tr; float e = kxrl_eta(&Ko.R, q, j, &tr); hit |= e > 1 && e < 7; } if (hit) break; } }
  while (npas) pas_drop(0, 0);
  nearWas = -1;
  for (int t = 0; t < 32; t++) Tr[t].shown = 0;
  pose_all(1, 1);
}
int kol_bot(int goal) { /* debug: idzie sam (tylko klawisze ruchu): 1 schodami na peron, 2 do otwartych drzwi, 3 na siedzenie wzdłuż wagonu, 4 z wagonu na peron, 5 schodami na ulicę */
  static int g, k, e, ip; static KSta *S; if (goal < 0) return g; if (goal) { g = goal; ip = 0; float bd = 1e9f; for (int i = 0; i < Ko.nsta; i++) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (Ko.sta[i].st[a][b].ok) { KxrlPt q; ko_pt(&Ko.sta[i], (b ? 1 : -1) * (KO_HP + Ko.sta[i].st[a][b].run + 1), (a ? 1 : -1) * 3.93f, &q); float d = hypotf(q.x - W.px, q.z - W.pz); if (d < bd) { bd = d; S = &Ko.sta[i]; k = a; e = b; } } }
  if (!g || !S || !Ko.lv) return 0; float w[4][2], tx = 0, tz = 0, sg = e ? 1.0f : -1.0f, r = S->st[k][e].run; int n = 0;
  if (g == 1 || g == 5) { float q[4][2] = {{sg * (KO_HP + r + 1), 3.93f}, {sg * KO_HP, 3.93f}, {sg * (KO_HP - 0.8f), 3.3f}, {0, 3.0f}}; for (n = 0; n < 4; n++) for (int j = 0; j < 2; j++) w[n][j] = q[g == 1 ? n : 3 - n][j]; }
  if (n) { if (ip >= n) { g = 0; return 0; } KxrlPt q; ko_pt(S, w[ip][0], (k ? 1 : -1) * w[ip][1], &q); tx = q.x; tz = q.z; }
  else { int t = -1, c = 0, st, sd; if (g == 2 && He.fr) { t = He.tr; c = He.car; } else if (g == 2) { for (int i = 0; i < Ko.R.nt; i++) if (Ko.R.t[i].state == KXRL_OPEN && at_station(i, &st, &sd) && st == He.sta && sd == He.side) t = i; } else { t = He.fr ? He.tr : t; c = He.car; } if (t < 0) { if (g == 4) g = 0; return 0; }
    float s1 = door_side(t) ? 1.0f : -1.0f, o[3], bd = 99, bx = KW_DX; if (g == 2 && He.fr) { kxlv_local(Ko.lv, He.fr, W.px, W.gy, W.pz, o); bx = o[0] > 0 ? KW_DX : -KW_DX; } else if (g == 2) for (int i = 0; i < KO_NCAR * 2; i++) { kxlv_world(Ko.lv, Tr[t].fr[i / 2], (i & 1 ? 1 : -1) * KW_DX, KO_FLR, s1 * 1.3f, o); float d = hypotf(o[0] - W.px, o[2] - W.pz); if (d < bd) { bd = d; c = i / 2; bx = (i & 1 ? 1 : -1) * KW_DX; } }
    kxlv_local(Ko.lv, Tr[t].fr[c], W.px, W.gy, W.pz, o); if (g == 4) bx = o[0] > 0 ? KW_DX : -KW_DX; float lx = bx, lz = 0; if (g == 2) { if (fabsf(o[0] - bx) > 0.12f && fabsf(o[2]) > 0.8f) lz = s1 * 1.3f; else if (fabsf(o[2]) < 0.15f) { g = 0; return 0; } } else if (g == 3) { lx = 0.3f; if (fabsf(o[0] - lx) < 0.1f) { g = 0; return 0; } } else { lz = fabsf(o[0] - bx) > 0.12f && fabsf(o[2]) < 0.4f ? 0 : s1 * 1.6f; if (!He.fr) { g = 0; return 0; } }
    kxlv_world(Ko.lv, Tr[t].fr[c], lx, KO_FLR, lz, o); tx = o[0]; tz = o[2]; }
  float dx = tx - W.px, dz = tz - W.pz; if (n && hypotf(dx, dz) < 0.3f) ip++; W.yaw = atan2f(dx, dz); W.pitch = 0; return 1;
}
int kol_var(const char *n) { if (!strcmp(n, "wagon")) return He.fr != 0; if (!strcmp(n, "stacja")) return He.sta; if (!strcmp(n, "sklad")) { for (int t = 0; t < Ko.R.nt; t++) { int s, k; if (Ko.R.t[t].state == KXRL_OPEN && at_station(t, &s, &k) && s == He.sta && k == He.side) return 1; } return 0; } if (!strcmp(n, "drzwi")) return He.fr ? (int)(Ko.R.t[He.tr].door * 100) : 0; if (!strcmp(n, "pasazerowie")) return npas; if (!strcmp(n, "bot")) return kol_bot(-1); if (!strcmp(n, "naulicy")) return fabsf(W.gy - street(W.px, W.pz)) < 0.4f; return 0; }
