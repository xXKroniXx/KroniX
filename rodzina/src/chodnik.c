/* Drogi pieszych: patrz chodnik.h */
#include "engine.h"
#include "assets.h"
#include "kx_nav.h"
#include "kx_prof.h"
#include "miasto.h"
#include "chodnik.h"

int city_tile(int x, int z);
static KxWalk Wn; static int ready;
static KxwkPos *acc; /* wejście na działkę każdego domu: punkt chodnika na wprost drzwi */
#define CITY_WALKS (1u << 1 | 1u << 2 | 1u << 3 | 1u << 4 | 1u << 8) /* przekroje z chodnikiem */

/* ---------------------------------------------------------------- nowe miasto */
static float strip(void *ctx, const KxRoads *r, int e, float *l0, float *l1, float *cross) { /* kolejność przekrojów: N S M B P H R G D */
  (void)ctx; int pr = r->edge[e].prof; const KxrProf *p = &r->prof[pr]; float h = kxr_half(p);
  if (p->walk > 0) { /* latarnie i drzewa stoją przy krawężniku albo na pasie trawy */
    KxrStyle st; memset(&st, 0, sizeof st); mi_road_style(NULL, r, e, &st);
    *l0 = h + (st.lawnw > 0 ? st.lawnw + 0.12f : fminf(0.62f, p->walk * 0.35f)); *l1 = h + p->walk - 0.42f; if (*l1 < *l0 + 0.1f) *l1 = *l0 + 0.1f; /* pod murem stoją skrzynie i kosze */ if (Mi->eflag[e] & 2) *l0 = fmaxf(*l0, 4.62f); /* wzdłuż estakady: między słupami i schodami a domami */ *cross = 1; return 1;
  }
  switch (pr) {
    case 0: *l0 = h - 0.75f; *l1 = h - 0.35f; *cross = 1; return 1.7f;         /* zaułek */
    case 6: *l0 = h + 0.15f; *l1 = h + p->sh + 0.25f; *cross = 3; return 2.2f; /* szosa za miastem: poboczem */
    case 7: *l0 = h * 0.35f; *l1 = h * 0.8f; *cross = 1; return 1.5f;          /* droga gruntowa */
    default: *l0 = *l1 = h + 1; *cross = 0; return 0;                          /* autostrada */
  }
}
void wk_map(void) {
  if (!Mi) return;
  if (!ready) { ready = 1; kxwk_init(&Wn, &Mi->road, strip, NULL); acc = (KxwkPos *)calloc((size_t)G->nb + 1, sizeof *acc); for (int i = 0; i < G->nb; i++) acc[i].e = -2; }
}
int wk_reach(int b, const float d[4]) {
  float x, z; if (!Mi) return wk_place(d[0], d[1], 4, &x, &z);
  KxwkPos *p = &acc[b]; if (p->e != -2) return p->e >= 0;
  p->e = -1; KxrHit q;
  for (float t = 0.2f; t < 34; t += 0.6f) if (kxr_query(&Mi->road, d[0] + d[2] * t, d[1] + d[3] * t, &q)) { /* prosto przed drzwiami */
    if (Wn.ed[q.edge].cost <= 0) return 0;
    const KxrEdge *E = &Mi->road.edge[q.edge]; p->e = q.edge; p->side = (signed char)(q.lat < 0 ? -1 : 1); p->s = CLAMP(q.s, fminf(E->ta + 0.3f, E->len / 2), fmaxf(E->len - E->tb - 0.3f, E->len / 2)); return 1;
  }
  return kxwk_near(&Wn, d[0], d[1], 24, 0, p) ? 1 : (p->e = -1, 0);
}
int wk_round(float x, float z, float dist, int dir, float *ox, float *oz) { /* punkt o tyle dalej chodnikiem wokół tego samego kwartału */
  KxwkPos p; if (!Mi || !kxwk_near(&Wn, x, z, 12, CITY_WALKS, &p)) return 0;
  kxwk_round(&Wn, &p, dir, dist); kxwk_pt(&Wn, &p, 0.5f, ox, oz); return 1;
}
int wk_corner(int n, unsigned h, float *x, float *z) { return Mi && n >= 0 && n < Mi->road.nnode && Mi->road.node[n].deg && kxwk_corner(&Wn, n, (int)(h % Mi->road.node[n].deg), 0.45f, x, z); }

/* ---------------------------------------------------------------- stare miasto: kafle */
static int walk_c(int c) { return c == ',' || c == '*' || c == '/'; }
static int step_cost(void *ctx, int x, int z) { /* chodnik tani, trawa i podwórko drożej; przez jezdnię tylko po pasach; w panice na przełaj */
  int c = city_tile(x, z), panic = ctx != NULL;
  if (walk_c(c)) return 1;
  if (tile_kind(c) != K_FLOOR) return 0;
  if (is_road(c)) return panic ? 3 : town_zebra(x, z) ? 2 : 0;
  return panic ? 2 : 5;
}
static int park_cost(void *ctx, int x, int z) { /* nowe miasto poza chodnikiem: alejki, trawniki, podwórka */
  (void)ctx; int c = city_tile(x, z);
  switch (c) { case '/': return 1; case ',': return 2; case '"': case ';': return 4; case 'U': case '.': case '~': case '+': case '*': case 'x': return 0; case '{': return 7; default: return tile_kind(c) == K_FLOOR ? 5 : 0; }
}
int wk_kind(float x, float z) {
  if (Mi) {
    KxrHit q; if (!kxr_query(&Mi->road, x, z, &q)) return WK_OFF;
    if (q.kind == KXR_CROSS) return WK_ZEBRA;
    if (q.kind == KXR_WALK) return WK_WALK;
    if (Mi->road.prof[Mi->road.edge[q.edge].prof].walk <= 0 && Mi->road.edge[q.edge].prof != 5 && q.kind != KXR_JUNCTION && Mi->road.edge[q.edge].prof != 6) return WK_WALK; /* zaułek, droga gruntowa */
    return q.kind == KXR_SHOULDER ? WK_WALK : WK_ROAD;
  }
  int tx = (int)floorf(x), tz = (int)floorf(z), c = city_tile(tx, tz);
  return is_road(c) ? town_zebra(tx, tz) ? WK_ZEBRA : WK_ROAD : walk_c(c) ? WK_WALK : WK_OFF;
}
int wk_wall(float x, float z) { return Mi ? 0 : tile_move_solid(city_tile((int)floorf(x), (int)floorf(z))); }
int wk_place(float x, float z, float r, float *ox, float *oz) {
  if (Mi) {
    KxrHit q; KxwkPos p; if (kxr_query(&Mi->road, x, z, &q) && q.kind == KXR_WALK) { *ox = x; *oz = z; return 1; }
    if (!kxwk_near(&Wn, x, z, r + 5, CITY_WALKS, &p) && !kxwk_near(&Wn, x, z, r, 0, &p)) return 0;
    kxwk_pt(&Wn, &p, 0.5f, ox, oz); return 1;
  }
  int bx = (int)floorf(x), bz = (int)floorf(z), bd = 1 << 30, R = (int)r;
  for (int q = 0; q <= R && bd == 1 << 30; q++)
    for (int j = -q; j <= q; j++) for (int i = -q; i <= q; i++) {
      if ((i > -q && i < q && j > -q && j < q) || !walk_c(city_tile(bx + i, bz + j))) continue;
      int d = i * i + j * j; if (d < bd) { bd = d; *ox = bx + i + 0.5f; *oz = bz + j + 0.5f; }
    }
  return bd < 1 << 30;
}
/* po kaflach: punkt na każdy kafel, przesunięty w prawo o tor pieszego */
static int tiles(const WkAsk *q, float gx, float gz, int (*cost)(void *, int, int), int panic, KxwkPt *o, int max) {
  static short t[2 * 160]; if (max > 160) max = 160;
  int n = kxn_grid_path(cost, panic ? t : NULL, (int)floorf(q->x), (int)floorf(q->z), (int)floorf(gx), (int)floorf(gz), t, max), px = (int)floorf(q->x), pz = (int)floorf(q->z), m = 0;
  for (int i = 0; i < n; i++) {
    int x = t[i * 2], z = t[i * 2 + 1], sx = x - px, sz = z - pz, road = !Mi && is_road(city_tile(x, z)); float l = q->lane * (road ? 0.6f : 1);
    if (Mi && i + 1 < n && t[i * 2 + 2] - x == sx && t[i * 2 + 3] - z == sz && i % 8 != 7) { px = x; pz = z; continue; }
    o[m++] = (KxwkPt){x + 0.5f - sz * l, z + 0.5f + sx * l, -1, -1, (uint8_t)(road ? KXWK_CROSS : KXWK_WALK)}; px = x; pz = z;
  }
  return m;
}
int wk_path(const WkAsk *q, KxwkPt *o, int max, int *more) {
  *more = 0; float gx = q->gx, gz = q->gz;
  if (!Mi) {
    int out = !q->panic && wk_kind(q->x, q->z) == WK_ROAD; float tx, tz;
    if (out && wk_place(q->x, q->z, 8, &tx, &tz)) { gx = tx; gz = tz; } /* znalazł się na jezdni: najpierw najkrótszą drogą na chodnik */
    int n = tiles(q, gx, gz, step_cost, q->panic || out, o, max); if (n) { int dx = (int)floorf(o[n - 1].x) - (int)floorf(q->gx), dz = (int)floorf(o[n - 1].z) - (int)floorf(q->gz); *more = abs(dx) + abs(dz) > 1; }
    return n;
  }
  KxwkPos a, b; float keep = CLAMP((q->lane - 0.10f) / 0.16f, 0, 1), ax, az, bx, bz; int n = 0;
  if (q->bld >= 0 && acc[q->bld].e >= 0) b = acc[q->bld]; else if (!kxwk_near(&Wn, gx, gz, 60, 0, &b)) return 0;
  kxwk_pt(&Wn, &b, 0.6f, &bx, &bz);
  float off = hypotf(q->x - bx, q->z - bz), far_ = hypotf(gx - bx, gz - bz); int park = q->bld < 0 && far_ > 2.4f;
  if (park && off < 40 && (off < 2.2f || wk_kind(q->x, q->z) == WK_OFF)) return tiles(q, gx, gz, park_cost, 0, o, max); /* cel w parku: alejkami */
  if (q->from >= 0 && acc[q->from].e >= 0) a = acc[q->from]; else if (!kxwk_near(&Wn, q->x, q->z, 60, 0, &a)) return 0;
  kxwk_pt(&Wn, &a, 0.6f, &ax, &az);
  if (hypotf(ax - q->x, az - q->z) > 1.4f) o[n++] = (KxwkPt){ax, az, -1, -1, KXWK_WALK};
  int m = kxwk_route(&Wn, &a, &b, keep, o + n, max - n - 1); if (!m) return 0;
  n += m; if (n >= max - 1) { *more = 1; return n; }
  if (park) { *more = 1; return n; }
  if (q->bld >= 0 && q->door && hypotf(q->door[0] - bx, q->door[1] - bz) > 2.0f) o[n++] = (KxwkPt){q->door[0] + q->door[2] * 0.7f, q->door[1] + q->door[3] * 0.7f, -1, -1, KXWK_WALK};
  return n;
}
float wk_green(const KxwkPt *p, float x, float z, int ns) {
  if (!Mi) return town_walk_time(x, z, ns);
  if (p->arm < 0 || Mi->road.prof[Mi->road.edge[Mi->road.arm[p->arm].e].prof].walk <= 0) return 99;
  return mi_walk(p->arm, p->node);
}
