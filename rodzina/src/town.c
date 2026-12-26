/* Duże miasto: teren, ulice, woda, mosty, drogi krzywoliniowe (autostrada na wiadukcie, droga górska)
 * i strumieniowanie kwartałów (silnik: kx_stream). Budynki: town_bld.c, obiekty i tory: town_deco.c.
 * Dane: CityDef z tools/miasto.py. Współrzędne: x na wschód, z na południe, 1 kafel = ok. 1,9 m. */
#include "town_int.h"
#include "kx_prof.h"

#define CHS 16.0f
MB *O;
CityDef *G;
KxColl *Tcoll;
int Tscan;
PathRT Tpath[CM_PATH];
static MapDef *Tm;
static KxStream Ts;
static int builtMap = -1;
static short bid[MAX_MAP_H][MAX_MAP_W];                 /* budynek na kaflu + 1 */
static signed char sNS[MAX_MAP_H][MAX_MAP_W], sEW[MAX_MAP_H][MAX_MAP_W]; /* ulica na kaflu + 1 */
static short pgrid[MAX_MAP_H][MAX_MAP_W];               /* próbka drogi krzywoliniowej + 1 */
static GMesh farMesh;

int TT(int x, int z) { return !Tm || x < 0 || z < 0 || x >= Tm->w || z >= Tm->h ? 'x' : Tm->tiles[z][x]; }
int town_bld_at(int x, int z) { return !Tm || x < 0 || z < 0 || x >= Tm->w || z >= Tm->h ? -1 : bid[z][x] - 1; }
int town_active(void) { return Tm && &S.maps[W.map] == Tm; }

const char *town_street_name(float x, float z, int ns) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  if (!Tm || ix < 0 || iz < 0 || ix >= Tm->w || iz >= Tm->h) return NULL;
  int k = (ns ? sNS : sEW)[iz][ix] - 1;
  return k >= 0 ? G->st[k].name : NULL;
}

/* ---------------------------------------------------------------- pomocnicze bryły */
void fb_(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1, int m) {
  if (m & 16) fq(f, s0, s1, y0, y1, d1);
  if (m & 1) mb_quad_world(O, fp(f, s0, y0, d0), fp(f, s0, y0, d1), fp(f, s0, y1, d1), fp(f, s0, y1, d0));
  if (m & 2) mb_quad_world(O, fp(f, s1, y0, d1), fp(f, s1, y0, d0), fp(f, s1, y1, d0), fp(f, s1, y1, d1));
  if (m & 8) mb_quad_world(O, fp(f, s0, y1, d1), fp(f, s1, y1, d1), fp(f, s1, y1, d0), fp(f, s0, y1, d0));
  if (m & 4) mb_quad_world(O, fp(f, s0, y0, d0), fp(f, s1, y0, d0), fp(f, s1, y0, d1), fp(f, s0, y0, d1));
}
void bar(V3 a, V3 b, float off, float hw, float y0, float y1, int mask) {
  float dx = b.x - a.x, dz = b.z - a.z, l = sqrtf(dx * dx + dz * dz);
  if (l < 1e-5f) return;
  float nx = -dz / l, nz = dx / l; /* w prawo od kierunku jazdy */
  float o0 = off - hw, o1 = off + hw;
  V3 a0 = v3(a.x + nx * o0, a.y + y0, a.z + nz * o0), a1 = v3(a.x + nx * o1, a.y + y0, a.z + nz * o1);
  V3 b0 = v3(b.x + nx * o0, b.y + y0, b.z + nz * o0), b1 = v3(b.x + nx * o1, b.y + y0, b.z + nz * o1);
  V3 A0 = a0, A1 = a1, B0 = b0, B1 = b1;
  A0.y = A1.y = a.y + y1; B0.y = B1.y = b.y + y1;
  if (mask & 1) mb_quad_world(O, A0, A1, B1, B0);
  if (mask & 2) mb_quad_world(O, a1, a0, b0, b1);
  if (mask & 4) { mb_quad_world(O, b0, a0, A0, B0); mb_quad_world(O, a1, b1, B1, A1); }
  if (mask & 8) { mb_quad_world(O, a0, a1, A1, A0); mb_quad_world(O, b1, b0, B0, B1); }
}

/* ---------------------------------------------------------------- teren */
static float hraw(int x, int z) {
  x -= G->hx; z -= G->hz;
  if (!G->hm || x < 0 || z < 0 || x >= G->hw || z >= G->hh) return 0;
  return G->hm[z * G->hw + x] / 200.0f;
}
float town_terrain(float x, float z) {
  if (!G || !G->hm || x < G->hx || z < G->hz || x >= G->hx + G->hw || z >= G->hz + G->hh) return 0;
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - ix, fz = z - iz;
  float a = hraw(ix, iz), b = hraw(ix + 1, iz), c = hraw(ix, iz + 1), d = hraw(ix + 1, iz + 1);
  return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}
static int hilly(int x, int z) { return hraw(x, z) + hraw(x + 1, z) + hraw(x, z + 1) + hraw(x + 1, z + 1) > 0.004f; }
static V3 tnormal(float x, float z) {
  float e = 0.8f;
  return v3norm(v3(town_terrain(x - e, z) - town_terrain(x + e, z), 2 * e, town_terrain(x, z - e) - town_terrain(x, z + e)));
}
/* wypukły narożnik chodnika (jezdnia z dwóch sąsiednich stron): łuk o promieniu 1; zwraca kierunek do jezdni */
static int walk_corner(int x, int z, int *sx, int *sz) {
  int E = is_road(TT(x + 1, z)), Wd = is_road(TT(x - 1, z)), Sd = is_road(TT(x, z + 1)), Nd = is_road(TT(x, z - 1));
  if ((E && Wd) || (Sd && Nd) || !(E || Wd) || !(Sd || Nd)) return 0;
  *sx = E ? 1 : -1; *sz = Sd ? 1 : -1;
  return 1;
}
static float walk_h(float x, float z) {
  int ix = (int)floorf(x), iz = (int)floorf(z), sx, sz;
  int c = TT(ix, iz);
  if (!is_walk(c)) return 0;
  if (c == 'T' || c == 'L' || c == 'J') { /* drzewo w parku stoi na trawie, latarnia na chodniku */
    int w = 0;
    for (int k = 0; k < 4; k++) { int n = TT(ix + (k == 0) - (k == 1), iz + (k == 2) - (k == 3)); w += n == ',' || n == '*'; }
    if (!w) return 0;
  }
  if (walk_corner(ix, iz, &sx, &sz)) {
    float cx = ix + (sx > 0 ? 0.0f : 1.0f), cz = iz + (sz > 0 ? 0.0f : 1.0f);
    if ((x - cx) * (x - cx) + (z - cz) * (z - cz) > 1) return 0;
  }
  return 0.06f;
}

/* ---------------------------------------------------------------- drogi krzywoliniowe */
static void path_init(void) {
  memset(pgrid, 0, sizeof pgrid);
  for (int i = 0; i < CM_PATH; i++) { free(Tpath[i].p); memset(&Tpath[i], 0, sizeof Tpath[i]); }
  for (int i = 0; i < G->npath; i++) {
    const CPath *c = &G->path[i];
    const CPt *P = &G->pt[c->p0];
    PathRT *r = &Tpath[i];
    r->typ = c->typ;
    r->hw = c->typ == 'H' ? 3.8f : 1.7f;
    int cap = 64, n = 0;
    r->p = (PSample *)malloc(sizeof(PSample) * cap);
    for (int k = 0; k + 1 < c->n; k++) {
      CPt p0 = P[k ? k - 1 : 0], p1 = P[k], p2 = P[k + 1], p3 = P[k + 2 < c->n ? k + 2 : c->n - 1];
      float seg = sqrtf((p2.x - p1.x) * (p2.x - p1.x) + (p2.z - p1.z) * (p2.z - p1.z));
      int m = (int)(seg / 0.9f) + 1;
      for (int q = 0; q < m + (k + 2 == c->n); q++) {
        float t = (float)q / m, t2 = t * t, t3 = t2 * t;
#define CR(f) (0.5f * (2 * p1.f + (p2.f - p0.f) * t + (2 * p0.f - 5 * p1.f + 4 * p2.f - p3.f) * t2 + (3 * p1.f - p0.f - 3 * p2.f + p3.f) * t3))
        PSample s = {CR(x), 0, CR(z), 0, 0, 0};
        float sm = t2 * (3 - 2 * t);
        s.y = c->typ == 'H' ? fmaxf(0.02f, p1.h + (p2.h - p1.h) * sm) : town_terrain(s.x, s.z) + 0.03f;
        if (n == cap) { cap *= 2; r->p = (PSample *)realloc(r->p, sizeof(PSample) * cap); }
        r->p[n++] = s;
      }
    }
    r->n = n;
    for (int k = 0; k < n; k++) {
      PSample *a = &r->p[k > 0 ? k - 1 : 0], *b = &r->p[k + 1 < n ? k + 1 : n - 1];
      float dx = b->x - a->x, dz = b->z - a->z, l = sqrtf(dx * dx + dz * dz) + 1e-6f;
      r->p[k].dx = dx / l; r->p[k].dz = dz / l;
      if (k) { float ex = r->p[k].x - r->p[k - 1].x, ez = r->p[k].z - r->p[k - 1].z; r->p[k].s = r->p[k - 1].s + sqrtf(ex * ex + ez * ez); }
    }
    r->len = r->p[n - 1].s;
    /* siatka: najbliższa próbka dla każdego kafla w pasie drogi */
    for (int k = 0; k < n; k++) {
      int R = (int)(r->hw + 2);
      for (int z = (int)r->p[k].z - R; z <= (int)r->p[k].z + R; z++)
        for (int x = (int)r->p[k].x - R; x <= (int)r->p[k].x + R; x++) {
          if (x < 0 || z < 0 || x >= Tm->w || z >= Tm->h) continue;
          float d = (x + 0.5f - r->p[k].x) * (x + 0.5f - r->p[k].x) + (z + 0.5f - r->p[k].z) * (z + 0.5f - r->p[k].z);
          int old = pgrid[z][x] - 1;
          if (old >= 0) {
            PSample *q = &Tpath[old / 1000].p[old % 1000];
            if ((x + 0.5f - q->x) * (x + 0.5f - q->x) + (z + 0.5f - q->z) * (z + 0.5f - q->z) <= d) continue;
          }
          if (d < (r->hw + 1.5f) * (r->hw + 1.5f)) pgrid[z][x] = (short)(i * 1000 + k + 1);
        }
    }
  }
}
int path_query(float x, float z, int typ, float *h, float *lat, float *dx, float *dz, int *pi) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  if (!Tm || ix < 0 || iz < 0 || ix >= Tm->w || iz >= Tm->h || !pgrid[iz][ix]) return 0;
  int e = pgrid[iz][ix] - 1;
  PathRT *r = &Tpath[e / 1000];
  if (typ && r->typ != typ) return 0;
  int k = e % 1000;
  float best = 1e9f;
  for (int q = k - 2; q <= k + 2; q++) {
    if (q < 0 || q >= r->n) continue;
    float d = (x - r->p[q].x) * (x - r->p[q].x) + (z - r->p[q].z) * (z - r->p[q].z);
    if (d < best) { best = d; k = q; }
  }
  PSample *p = &r->p[k];
  float al = (x - p->x) * p->dx + (z - p->z) * p->dz, l = -(x - p->x) * p->dz + (z - p->z) * p->dx;
  if (fabsf(l) > r->hw + 0.2f) return 0;
  if ((k == 0 && al < -0.6f) || (k == r->n - 1 && al > 0.6f)) return 0;
  PSample *q = al > 0 ? (k + 1 < r->n ? p + 1 : p) : (k > 0 ? p - 1 : p);
  float ds = fabsf(q->s - p->s), t = ds > 1e-4f ? fminf(1, fabsf(al) / ds) : 0;
  *h = p->y + (q->y - p->y) * t;
  *lat = l;
  if (dx) { *dx = p->dx; *dz = p->dz; }
  if (pi) *pi = e / 1000;
  return 1;
}
float town_path_len(int i) { return G && i >= 0 && i < G->npath ? Tpath[i].len : 0; }
int town_path_pt(int i, float s, float *x, float *y, float *z, float *dx, float *dz) {
  if (!G || i < 0 || i >= G->npath || Tpath[i].n < 2) return 0;
  PathRT *r = &Tpath[i];
  int lo = 0, hi = r->n - 1;
  while (hi - lo > 1) { int m = (lo + hi) / 2; if (r->p[m].s <= s) lo = m; else hi = m; }
  float d = r->p[hi].s - r->p[lo].s, t = d > 1e-5f ? CLAMP((s - r->p[lo].s) / d, 0, 1) : 0;
#define LR(f) (r->p[lo].f + (r->p[hi].f - r->p[lo].f) * t)
  *x = LR(x); *y = LR(y); *z = LR(z); *dx = LR(dx); *dz = LR(dz);
  return 1;
}

float town_ground(float x, float y, float z) {
  float g = town_terrain(x, z) + walk_h(x, z), h, lat;
  if (path_query(x, z, 'H', &h, &lat, NULL, NULL, NULL)) {
    if (h < DECK_MIN) return fmaxf(g, h);
    if (y > h - 0.55f) return h;
  }
  return g;
}
int town_level(float x, float y, float z) {
  float h, lat;
  if (!town_active()) return 0;
  return path_query(x, z, 'H', &h, &lat, NULL, NULL, NULL) && h >= DECK_MIN && y > h - 0.5f;
}
int town_barrier(float x, float y, float z, float r, float *nx, float *nz, float *depth) {
  float h, lat, dx, dz;
  int pi;
  if (!town_active() || !path_query(x, z, 'H', &h, &lat, &dx, &dz, &pi)) return 0;
  if (h < DECK_MIN || y < h - 0.5f || y > h + 0.75f) return 0;
  float lim = Tpath[pi].hw - 0.2f - r;
  if (fabsf(lat) <= lim) return 0;
  float s = lat > 0 ? -1 : 1; /* w stronę osi jezdni */
  *nx = -dz * s; *nz = dx * s;
  *depth = fabsf(lat) - lim;
  return 1;
}

/* ---------------------------------------------------------------- sygnalizacja */
/* jezdnia albo tory nad głową: tu nie pada */
int town_roof(float x, float y, float z) { float h, lat; if (!town_active()) return 0; return (path_query(x, z, 'H', &h, &lat, NULL, NULL, NULL) && h > y + 0.9f) || (path_query(x, z, 'R', &h, &lat, NULL, NULL, NULL) && h > y + 0.9f); }
int town_road_over(float x, float z) { float h, lat; return Tm && (path_query(x, z, 'H', &h, &lat, NULL, NULL, NULL) || path_query(x, z, 'R', &h, &lat, NULL, NULL, NULL)); }
/* skrzyżowanie obejmujące ten punkt (z chodnikami): 1 = ze światłami (stan dla kierunku ns), 0 = bez, -1 = brak */
int town_crossing(float x, float z, int ns, int *state) {
  *state = 0;
  for (int i = 0; G && i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    if (fabsf(x - n->x) > n->hx + 3.2f || fabsf(z - n->z) > n->hz + 3.2f) continue;
    if (n->light) *state = town_light_state(i, ns);
    return n->light ? 1 : 0;
  }
  return -1;
}
static float light_phase(int node, int ns) { float t = fmodf(W.time / 60.0f + node * 3.7f, 20.0f); return ns ? t : fmodf(t + 10.0f, 20.0f); }
int town_light_state(int node, int ns) {
  float t = light_phase(node, ns);
  return t < 8.0f ? 2 : t < 9.4f ? 1 : 0;
}
/* pasy dla pieszych (te same, które maluje road_tile): 1 = przez ulicę biegnącą wzdłuż z (idzie się po x), 2 = przez ulicę wzdłuż x, 0 = zwykła jezdnia */
int town_zebra(int x, int z) {
  if (!Tm || !G || x < 0 || z < 0 || x >= Tm->w || z >= Tm->h) return 0;
  int a = sNS[z][x] - 1, b = sEW[z][x] - 1;
  if (a < 0 || b < 0) return 0;
  const CStreet *n = &G->st[a], *e = &G->st[b];
  int lx = x - n->pos - n->sw, lz = z - e->pos - e->sw, rx = lx >= 0 && lx < n->rw, rz = lz >= 0 && lz < e->rw;
  return rx && !rz ? 1 : rz && !rx ? 2 : 0;
}
/* ile sekund zostało pieszemu na przejście w kierunku ns: 99 = brak świateł, 0 = stój; w połowie jezdni liczy się do końca żółtego */
float town_walk_time(float x, float z, int ns) {
  for (int i = 0; G && i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    if (fabsf(x - n->x) > n->hx + 3.2f || fabsf(z - n->z) > n->hz + 3.2f) continue;
    if (!n->light) return 99;
    float t = light_phase(i, ns);
    return t < 9.4f ? 9.4f - t : 0;
  }
  return 99;
}

/* ---------------------------------------------------------------- nawierzchnie */
typedef struct { int layer; float uvs; uint32_t col; } Surf;
static Surf surf_of(int c) {
  switch (c) {
    case '.': case '+': case 'c': case 'C': case '-': case '|': return (Surf){L_ASPHALT, 0.45f, 0xFFFFFFFF};
    case ',': case '*': return (Surf){L_SIDEWALK, 0.4f, 0xFFFFFFFF};
    case ':': return (Surf){L_COBBLE, 0.8f, 0xFFE8E4DE};
    case '"': return (Surf){L_GRASS, 0.5f, 0xFFFFFFFF};
    case ';': return (Surf){L_WILDGRASS, 0.4f, 0xFFFFFFFF};
    case 'l': return (Surf){L_DIRT, 0.35f, 0xFFFFFFFF};
    case '/': return (Surf){L_GRAVEL, 0.8f, 0xFFF4E4C8};
    case 'E': return (Surf){L_GRAVEL, 0.7f, 0xFFB8AEA4};
    case 'v': return (Surf){L_SAND, 0.3f, 0xFFFFFFFF};
    case 'o': return (Surf){L_CONCRETE, 0.4f, 0xFFFFFFFF};
    case '=': return (Surf){L_WOODFLOOR, 0.7f, 0xFFB8A898};
    case 'x': return (Surf){L_WILDGRASS, 0.4f, 0xFFFFFFFF};
    default: return (Surf){L_CONCRETE, 0.4f, 0xFFFFFFFF};
  }
}
/* podłoże kafla: rekwizyty i drzewa stoją na tym, co sąsiad */
static int floor_char(int x, int z) {
  int c = TT(x, z), k = tile_kind(c);
  if (c == 'c' || c == 'C') return '.';
  if (c == 'M') return 'o'; /* ogrodzenie nabrzeża stoi na betonie */
  if (k == K_FLOOR || c == 'x') return c;
  if (k == K_WATER) return '~';
  static const int D[8][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
  int best = 0;
  for (int i = 0; i < 8; i++) {
    int n = TT(x + D[i][0], z + D[i][1]);
    if (tile_kind(n) != K_FLOOR) continue;
    if (n == ',' || n == '*') return ',';
    if (!best && !is_road(n)) best = n;
  }
  if (best) return best;
  return c == 'T' || c == 'N' || c == '^' ? ';' : ':';
}
static int natural(int f) { return f == '"' || f == ';' || f == 'v' || f == '/'; }
/* wysokość narożnika kafla naturalnego: teren, a nad wodą łagodny brzeg */
static float corner_h(int x, int z) {
  float h = hraw(x, z);
  if (TT(x, z) == '~' || TT(x - 1, z) == '~' || TT(x, z - 1) == '~' || TT(x - 1, z - 1) == '~') h -= 0.36f;
  return h;
}
static void natural_quad(int x, int z, int step, Surf s) {
  int x1 = x + step, z1 = z + step;
  V3 a = v3((float)x, corner_h(x, z), (float)z), b = v3((float)x, corner_h(x, z1), (float)z1), c = v3((float)x1, corner_h(x1, z1), (float)z1), d = v3((float)x1, corner_h(x1, z), (float)z);
  float rise = fmaxf(fmaxf(a.y, b.y), fmaxf(c.y, d.y)) - fminf(fminf(a.y, b.y), fminf(c.y, d.y));
  if (s.layer == L_WILDGRASS && rise > 0.62f * step) s = (Surf){L_ROCK, 0.3f, 0xFFFFFFFF};
  mb_paint(s.col, s.layer);
  P_.uvs = s.uvs;
  int n0 = O->n;
  mb_quad_world(O, a, b, c, d);
  if (rise > 0.01f && G->hm)
    for (int k = n0; k < O->n; k++) { /* gładkie cieniowanie wzgórz, tekstura rzutowana z góry */
      Vert *v = &O->v[k];
      V3 n = tnormal(v->p[0], v->p[2]);
      v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z;
      v->uv[0] = v->p[0] * s.uvs; v->uv[1] = v->p[2] * s.uvs;
    }
}
static void flat_quad(float x0, float z0, float x1, float z1, float y) {
  mb_quad_world(O, v3(x0, y, z0), v3(x0, y, z1), v3(x1, y, z1), v3(x1, y, z0));
}
/* chodnik: płyty, granitowy krawężnik, zaokrąglone narożniki */
#define CURB 0.13f
static void walk_tile(int x, int z) {
  float X = (float)x, Z = (float)z, y = 0.06f;
  Surf s = surf_of(',');
  int sx, sz;
  if (walk_corner(x, z, &sx, &sz)) {
    mb_paint(0xFFFFFFFF, L_ASPHALT); P_.uvs = 0.45f;
    flat_quad(X, Z, X + 1, Z + 1, 0);
    float cx = X + (sx > 0 ? 0 : 1), cz = Z + (sz > 0 ? 0 : 1);
    enum { SEG = 7 };
    for (int k = 0; k < SEG; k++) {
      float a0 = k * 1.5707963f / SEG, a1 = (k + 1) * 1.5707963f / SEG;
      V3 p0 = v3(cx + sx * cosf(a0), y, cz + sz * sinf(a0)), p1 = v3(cx + sx * cosf(a1), y, cz + sz * sinf(a1));
      float r = 1 - CURB;
      V3 q0 = v3(cx + sx * cosf(a0) * r, y, cz + sz * sinf(a0) * r), q1 = v3(cx + sx * cosf(a1) * r, y, cz + sz * sinf(a1) * r);
      V3 c = v3(cx, y, cz);
      float ua[2] = {c.x * s.uvs, c.z * s.uvs}, ub[2] = {q0.x * s.uvs, q0.z * s.uvs}, uc[2] = {q1.x * s.uvs, q1.z * s.uvs};
      mb_paint(s.col, s.layer);
      if (sx * sz > 0) mb_tri(O, c, q1, q0, ua, uc, ub); else mb_tri(O, c, q0, q1, ua, ub, uc);
      mb_paint(0xFFFFFFFF, L_GRANITE); P_.uvs = 1;
      if (sx * sz > 0) { mb_quad_world(O, q0, q1, p1, p0); mb_quad_world(O, v3(p1.x, 0, p1.z), v3(p0.x, 0, p0.z), p0, p1); }
      else { mb_quad_world(O, q1, q0, p0, p1); mb_quad_world(O, v3(p0.x, 0, p0.z), v3(p1.x, 0, p1.z), p1, p0); }
    }
    return;
  }
  float in_[4]; /* E W S N: szerokość krawężnika */
  int low[4];
  for (int k = 0; k < 4; k++) {
    int n = TT(x + (k == 0) - (k == 1), z + (k == 2) - (k == 3));
    in_[k] = is_road(n) ? CURB : 0;
    low[k] = tile_kind(n) == K_FLOOR && n != ',' && n != '*';
  }
  mb_paint(s.col, s.layer); P_.uvs = s.uvs;
  flat_quad(X + in_[1], Z + in_[3], X + 1 - in_[0], Z + 1 - in_[2], y);
  mb_paint(0xFFFFFFFF, L_GRANITE);
  if (in_[0] > 0) flat_quad(X + 1 - CURB, Z, X + 1, Z + 1, y);
  if (in_[1] > 0) flat_quad(X, Z, X + CURB, Z + 1, y);
  if (in_[2] > 0) flat_quad(X, Z + 1 - CURB, X + 1, Z + 1, y);
  if (in_[3] > 0) flat_quad(X, Z, X + 1, Z + CURB, y);
  if (low[0]) mb_quad_world(O, v3(X + 1, 0, Z + 1), v3(X + 1, 0, Z), v3(X + 1, y, Z), v3(X + 1, y, Z + 1));
  if (low[1]) mb_quad_world(O, v3(X, 0, Z), v3(X, 0, Z + 1), v3(X, y, Z + 1), v3(X, y, Z));
  if (low[2]) mb_quad_world(O, v3(X, 0, Z + 1), v3(X + 1, 0, Z + 1), v3(X + 1, y, Z + 1), v3(X, y, Z + 1));
  if (low[3]) mb_quad_world(O, v3(X + 1, 0, Z), v3(X, 0, Z), v3(X, y, Z), v3(X + 1, y, Z));
}
/* linia malowana na jezdni */
static void line(float x0, float z0, float x1, float z1, uint32_t col) {
  mb_paint(col, L_WHITE); P_.uvs = 1;
  flat_quad(x0, z0, x1, z1, 0.007f);
}
static void road_tile(int x, int z) {
  float X = (float)x, Z = (float)z;
  mb_paint(0xFFFFFFFF, L_ASPHALT); P_.uvs = 0.45f;
  flat_quad(X, Z, X + 1, Z + 1, 0);
  /* ściek przy krawężniku */
  mb_paint(0xFF7A766E, L_CONCRETE); P_.uvs = 0.5f;
  if (is_walk(TT(x + 1, z))) flat_quad(X + 0.84f, Z, X + 1, Z + 1, 0.004f);
  if (is_walk(TT(x - 1, z))) flat_quad(X, Z, X + 0.16f, Z + 1, 0.004f);
  if (is_walk(TT(x, z + 1))) flat_quad(X, Z + 0.84f, X + 1, Z + 1, 0.004f);
  if (is_walk(TT(x, z - 1))) flat_quad(X, Z, X + 1, Z + 0.16f, 0.004f);
  const uint32_t YEL = 0xFFB89A48, WHT = 0xFFA8A69E;
  int a = sNS[z][x] - 1, b = sEW[z][x] - 1;
  for (int pass = 0; pass < 2; pass++) {
    int i = pass ? b : a, j = pass ? a : b;
    if (i < 0) continue;
    const CStreet *s = &G->st[i];
    int lat = (pass ? z : x) - s->pos - s->sw, al = pass ? x : z;
    if (lat < 0 || lat >= s->rw) continue;
    int cross = 0;
    if (j >= 0) {
      const CStreet *t = &G->st[j];
      int k = al - t->pos;
      if (k >= t->sw && k < t->sw + t->rw) return; /* środek skrzyżowania */
      cross = 1;
      /* przejście dla pieszych: dwie linie wzdłuż pasa chodnika ulicy poprzecznej */
      int first = k == 0 || k == t->sw + t->rw, last = k == t->sw - 1 || k == t->sw + t->rw + t->sw - 1;
      float e[2] = {first ? 0.1f : -1, last ? 0.82f : -1};
      for (int q = 0; q < 2; q++) if (e[q] >= 0) { if (pass) line(X + e[q], Z, X + e[q] + 0.09f, Z + 1, WHT); else line(X, Z + e[q], X + 1, Z + e[q] + 0.09f, WHT); }
    }
    if (cross) continue;
    if (s->typ == 'B') { /* aleja: podwójna oś i przerywane pasy */
      if (lat == 3) for (int q = 0; q < 2; q++) { float o = 0.42f + q * 0.12f; if (pass) line(X, Z + o, X + 1, Z + o + 0.05f, YEL); else line(X + o, Z, X + o + 0.05f, Z + 1, YEL); }
      if ((lat == 1 || lat == 5) && al % 3) { float o = lat == 1 ? 0.72f : 0.22f; if (pass) line(X, Z + o, X + 0.8f, Z + o + 0.05f, WHT); else line(X + o, Z, X + o + 0.05f, Z + 0.8f, WHT); }
    } else if (lat == s->rw / 2 && s->typ != 'N' && al % 2) {
      if (pass) line(X, Z + 0.47f, X + 0.9f, Z + 0.53f, YEL); else line(X + 0.47f, Z, X + 0.53f, Z + 0.9f, YEL);
    }
    /* tory tramwajowe w bruku: Halsted i Cermak */
    if (s->typ == 'M' && (!strcmp(s->name, "Halsted Street") || !strcmp(s->name, "Cermak Road"))) {
      static const float R[4] = {1.35f, 1.95f, 3.05f, 3.65f};
      mb_paint(0xFF6A6C70, L_CHROME);
      for (int q = 0; q < 4; q++) if ((int)R[q] == lat) { float o = R[q] - lat; if (pass) flat_quad(X, Z + o, X + 1, Z + o + 0.045f, 0.009f); else flat_quad(X + o, Z, X + o + 0.045f, Z + 1, 0.009f); }
    }
  }
  uint32_t h = H32(x, z, 71);
  if (h % 61 == 0) { /* studzienka z parą */
    if (h % 3 == 0) add_vent(X + 0.5f, Z + 0.5f);
    mb_paint(0xFF3A3A40, L_METAL); mb_cyl(O, v3(X + 0.5f, 0, Z + 0.5f), 0.2f, 0.2f, 0.012f, 12, 0);
    mb_paint(0xFF4A4A4E, L_GRATE); mb_cyl(O, v3(X + 0.5f, 0, Z + 0.5f), 0.17f, 0.17f, 0.014f, 12, 2);
  }
}
static void water_edge(int x, int z) { /* mur nabrzeża od strony wody */
  float X = (float)x, Z = (float)z;
  for (int k = 0; k < 4; k++) {
    int nx = x + (k == 0) - (k == 1), nz = z + (k == 2) - (k == 3);
    int c = TT(nx, nz);
    if (tile_kind(c) == K_WATER || nx < 0 || nz < 0 || nx >= Tm->w || nz >= Tm->h || natural(floor_char(nx, nz))) continue;
    float top = is_walk(c) ? 0.06f : 0;
    if (c == '=') { mb_paint(0xFF5A4838, L_WOOD); }
    else mb_paint(0xFFB8B4AC, L_STONE);
    P_.uvs = 0.6f;
    if (k == 0) mb_quad_world(O, v3(X + 1, -0.7f, Z), v3(X + 1, -0.7f, Z + 1), v3(X + 1, top, Z + 1), v3(X + 1, top, Z));
    if (k == 1) mb_quad_world(O, v3(X, -0.7f, Z + 1), v3(X, -0.7f, Z), v3(X, top, Z), v3(X, top, Z + 1));
    if (k == 2) mb_quad_world(O, v3(X + 1, -0.7f, Z + 1), v3(X, -0.7f, Z + 1), v3(X, top, Z + 1), v3(X + 1, top, Z + 1));
    if (k == 3) mb_quad_world(O, v3(X, -0.7f, Z), v3(X + 1, -0.7f, Z), v3(X + 1, top, Z), v3(X, top, Z));
    if (c == '=' && (x + z) % 2 == 0) { /* pale molo */
      float px = X + 0.5f + ((k == 0) - (k == 1)) * 0.42f, pz = Z + 0.5f + ((k == 2) - (k == 3)) * 0.42f;
      mb_paint(0xFF4A3A2C, L_WOOD); mb_cyl(O, v3(px, -0.8f, pz), 0.09f, 0.08f, 1.15f, 7, 2);
    }
  }
}
/* most: stalowa kratownica i balustrada wzdłuż krawędzi, wieżyczki operatora na końcach */
static void bridge_edge(int x, int z) {
  for (int k = 0; k < 4; k++) {
    int dx = (k == 0) - (k == 1), dz = (k == 2) - (k == 3);
    if (TT(x + dx, z + dz) != '~') continue;
    Face f;
    float X = (float)x, Z = (float)z;
    if (k == 0) f = (Face){X + 1, Z + 1, 0, -1, 1, 0};
    else if (k == 1) f = (Face){X, Z, 0, 1, -1, 0};
    else if (k == 2) f = (Face){X, Z + 1, 1, 0, 0, 1};
    else f = (Face){X + 1, Z, -1, 0, 0, -1};
    int odd = (dx ? z : x) & 1;
    uint32_t red = 0xFF7A3A34;
    mb_paint(red, L_RIVET); P_.uvs = 0.6f;
    fb_(&f, 0, 1, -0.28f, 0.12f, -0.08f, 0.04f, 31 & ~3);
    fb_(&f, 0, 1, 0.92f, 1.04f, -0.08f, 0.04f, 31 & ~3);
    fb_(&f, 0, 0.08f, 0.1f, 0.95f, -0.06f, 0.02f, 19);
    V3 a = fp(&f, odd ? 0 : 1, 0.1f, -0.02f), b = fp(&f, odd ? 1 : 0, 0.95f, -0.02f);
    mb_beam(O, a, b, 0.035f);
    mb_paint(0xFF2A2C30, L_METAL);
    fb_(&f, 0, 1, 0.5f, 0.54f, -0.14f, -0.11f, 24);
  }
}
/* tory bocznicy: podkłady i szyny wzdłuż x */
static void yard_track(int x, int z) {
  if (TT(x, z - 1) == 'E') return; /* górny rząd pary kafli prowadzi tor */
  float X = (float)x, zc = z + 1.0f;
  mb_paint(0xFF5A4636, L_WOOD);
  for (int k = 0; k < 3; k++) mb_box_faces(O, v3(X + k * 0.333f, 0, zc - 0.55f), v3(X + k * 0.333f + 0.14f, 0.05f, zc + 0.55f), 63 & ~4);
  mb_paint(0xFF8A7A70, L_CHROME);
  for (int r = -1; r <= 1; r += 2) mb_box_faces(O, v3(X, 0.05f, zc + r * 0.36f - 0.025f), v3(X + 1, 0.11f, zc + r * 0.36f + 0.025f), 8 | 16 | 32);
}
/* trybuny stadionu: stopnie rosnące od boiska */
static void stand_tile(int x, int z) {
  int d = 1;
  for (; d < 7; d++) { int in = 0; for (int k = -d; k <= d && !in; k++) in = TT(x + k, z - d) == '"' || TT(x + k, z + d) == '"' || TT(x - d, z + k) == '"' || TT(x + d, z + k) == '"'; if (in) break; }
  float X = (float)x, Z = (float)z, h = 0.35f + d * 0.5f;
  mb_paint(0xFF9A8A70, L_WOODFLOOR); P_.uvs = 0.8f;
  flat_quad(X, Z, X + 1, Z + 1, h);
  mb_paint(0xFFB0A898, L_CONCRETE); P_.uvs = 0.5f;
  for (int k = 0; k < 4; k++) {
    int c = TT(x + (k == 0) - (k == 1), z + (k == 2) - (k == 3));
    float lo = c == 'O' ? h - 0.5f : 0, top = h;
    Face f = k == 0 ? (Face){X + 1, Z + 1, 0, -1, 1, 0} : k == 1 ? (Face){X, Z, 0, 1, -1, 0} : k == 2 ? (Face){X, Z + 1, 1, 0, 0, 1} : (Face){X + 1, Z, -1, 0, 0, -1};
    if (c != 'O' && c != '"' && c != 'o') { /* zewnętrzny mur z arkadami */
      mb_paint(0xFFFFFFFF, L_BRICK); P_.uvs = 0.7f; top = h + 0.9f;
      fq(&f, 0, 1, 0, top, 0);
      mb_paint(0xFF1E2226, L_WINDOW); fquv(&f, 0.22f, 0.78f, 0.2f, 1.15f, 0.01f, 0, 0, 1, 1); fquv(&f, 0.22f, 0.78f, 1.7f, 2.7f, 0.01f, 0, 0, 1, 1);
      mb_paint(0xFFD0C8B8, L_STONE); fb_(&f, 0, 1, 1.4f, 1.5f, 0, 0.05f, 28); fb_(&f, 0, 1, top - 0.1f, top, -0.05f, 0.08f, 28);
      mb_paint(0xFFB0A898, L_CONCRETE); P_.uvs = 0.5f;
    } else fq(&f, 0, 1, lo, top, 0);
  }
}

/* ---------------------------------------------------------------- wstęgi dróg krzywoliniowych */
/* filar estakady przy próbce k: co 8 próbek, przesunięty do 4 dalej, żeby nie stanął na ulicy pod spodem */
static int pier_clear(const PathRT *r, int k) {
  if (k < 0 || k >= r->n) return 0;
  const PSample *a = &r->p[k];
  for (int s = -1; s <= 1; s += 2)
    for (int q = 0; q < 4; q++) {
      float x = a->x - a->dz * s * 2.3f + (q & 1 ? 0.5f : -0.5f), z = a->z + a->dx * s * 2.3f + (q & 2 ? 0.5f : -0.5f);
      if (is_road(TT((int)floorf(x), (int)floorf(z)))) return 0;
    }
  return 1;
}
static int pier_here(const PathRT *r, int k) {
  static const int O_[9] = {0, 1, -1, 2, -2, 3, -3, 4, -4};
  int k0 = (k + 4) / 8 * 8; /* nominalne miejsce, do którego należy ta próbka */
  for (int q = 0; q < 9; q++) if (pier_clear(r, k0 + O_[q])) return k0 + O_[q] == k;
  return 0;
}
static void path_chunk(float x0, float z0, float x1, float z1, int lod) {
  for (int i = 0; i < G->npath; i++) {
    PathRT *r = &Tpath[i];
    int st = lod ? 2 : 1, H = r->typ == 'H';
    for (int k = 0; k + st < r->n + (st - 1); k += st) {
      int k1 = k + st < r->n ? k + st : r->n - 1;
      if (k1 == k) break;
      PSample *a = &r->p[k], *b = &r->p[k1];
      float mx = a->x, mz = a->z;
      if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1) continue;
      float hw = r->hw, ym = (a->y + b->y) * 0.5f;
      float lift = lod ? 0.03f : 0.012f;
      V3 al = v3(a->x + a->dz * hw, a->y + lift, a->z - a->dx * hw), ar = v3(a->x - a->dz * hw, a->y + lift, a->z + a->dx * hw);
      V3 bl = v3(b->x + b->dz * hw, b->y + lift, b->z - b->dx * hw), br = v3(b->x - b->dz * hw, b->y + lift, b->z + b->dx * hw);
      mb_paint(H ? 0xFFFFFFFF : 0xFFE0D8CC, H ? L_ASPHALT : L_GRAVEL);
      float u0 = a->s * 0.45f, u1 = b->s * 0.45f, w = hw * 2 * 0.45f;
      mb_quad(O, al, ar, br, bl, 0, u1, w, u0);
#define LP(p, o, h) v3((p)->x - (p)->dz * (o), (p)->y + (h), (p)->z + (p)->dx * (o))
#define STRIP(o0, o1, h) mb_quad_world(O, LP(a, o0, h), LP(a, o1, h), LP(b, o1, h), LP(b, o0, h))
      if (H) {
        if (!lod) {
          mb_paint(0xFFB89A48, L_WHITE); STRIP(-0.1f, -0.04f, 0.02f); STRIP(0.04f, 0.1f, 0.02f);
          mb_paint(0xFFA8A69E, L_WHITE);
          if (k % 4 < 2) { STRIP(-1.86f, -1.8f, 0.02f); STRIP(1.8f, 1.86f, 0.02f); }
          STRIP(-3.5f, -3.44f, 0.02f); STRIP(3.44f, 3.5f, 0.02f);
        }
        if (ym >= DECK_MIN * 0.7f) {
          mb_paint(0xFFE8E2D6, L_CONCRETE); P_.uvs = 0.5f;
          float under = ym > 1.7f ? -0.42f : -ym - 0.05f; /* niski najazd: pełny mur oporowy */
          for (int s = -1; s <= 1; s += 2) {
            float o0 = s * (hw - 0.02f), o1 = s * (hw + 0.16f), t = 0.42f;
            if (s > 0) { mb_quad_world(O, LP(b, o0, 0), LP(a, o0, 0), LP(a, o0, t), LP(b, o0, t)); mb_quad_world(O, LP(a, o1, under), LP(b, o1, under), LP(b, o1, t), LP(a, o1, t)); STRIP(o0, o1, t); }
            else { mb_quad_world(O, LP(a, o0, 0), LP(b, o0, 0), LP(b, o0, t), LP(a, o0, t)); mb_quad_world(O, LP(b, o1, under), LP(a, o1, under), LP(a, o1, t), LP(b, o1, t)); STRIP(o1, o0, t); }
          }
          if (ym > 1.7f) {
            mb_paint(0xFF9A968C, L_CONCRETE); P_.uvs = 0.5f;
            mb_quad_world(O, LP(a, hw + 0.16f, -0.42f), LP(a, -hw - 0.16f, -0.42f), LP(b, -hw - 0.16f, -0.42f), LP(b, hw + 0.16f, -0.42f));
            if (pier_here(r, k)) { /* filary z oczepem i łukowymi wspornikami */
              float g = town_terrain(a->x, a->z) - (TT((int)a->x, (int)a->z) == '~' ? 0.9f : 0);
              mb_paint(0xFFC8C2B4, L_CONCRETE); P_.uvs = 0.5f;
              V3 c0 = v3(a->x - a->dx * 0.3f, a->y, a->z - a->dz * 0.3f), c1 = v3(a->x + a->dx * 0.3f, a->y, a->z + a->dz * 0.3f);
              bar(c0, c1, 0, hw - 0.1f, -0.8f, -0.42f, 14);
              for (int s = -1; s <= 1; s += 2) { V3 p0 = c0, p1 = c1; p0.y = p1.y = 0; bar(p0, p1, s * 2.3f, 0.32f, g, a->y - 0.8f, 12); if (!lod) bar(v3(p0.x - a->dx * 0.1f, 0, p0.z - a->dz * 0.1f), v3(p1.x + a->dx * 0.1f, 0, p1.z + a->dz * 0.1f), s * 2.3f, 0.42f, g, g + 0.25f, 13); }
            }
          }
        }
        if (!lod && k % 14 == 7) { /* latarnie autostrady */
          float sd = (k / 14) & 1 ? 1.0f : -1.0f;
          V3 p = LP(a, sd * (hw + 0.05f), 0);
          mb_paint(0xFF3A4A42, L_PAINT); mb_cyl(O, v3(p.x, p.y, p.z), 0.06f, 0.04f, 2.7f, 7, 0);
          V3 e = LP(a, sd * (hw - 1.0f), 2.75f);
          mb_beam(O, v3(p.x, p.y + 2.68f, p.z), e, 0.03f);
          mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1; P_.flags = VF_NIGHT; mb_sphere(O, v3(e.x, e.y - 0.07f, e.z), 0.12f, 0.07f, 0.12f, 7);
          addlight(e.x, e.y - 0.1f, e.z, 3.2f, 2.5f, 1.5f, 8.5f, 3);
        }
      } else if (!lod && k % 2 == 0) { /* droga górska: słupki od strony spadku */
        for (int s = -1; s <= 1; s += 2) {
          V3 p = LP(a, s * (hw + 0.35f), 0), q = LP(a, s * (hw + 3.2f), 0);
          if (town_terrain(q.x, q.z) > a->y - 0.7f) continue;
          float g = town_terrain(p.x, p.z);
          mb_paint(0xFFE8E0D0, L_WOOD_LIGHT); mb_box_faces(O, v3(p.x - 0.05f, g - 0.1f, p.z - 0.05f), v3(p.x + 0.05f, g + 0.42f, p.z + 0.05f), 63 & ~4);
          V3 p2 = LP(b, s * (hw + 0.35f), 0);
          mb_beam(O, v3(p.x, g + 0.32f, p.z), v3(p2.x, town_terrain(p2.x, p2.z) + 0.32f, p2.z), 0.03f);
        }
      }
    }
  }
}
static void path_scan(void) {
  for (int i = 0; i < G->npath; i++) {
    PathRT *r = &Tpath[i];
    if (r->typ != 'H') continue;
    for (int k = 0; k < r->n; k++) {
      PSample *a = &r->p[k];
      float yaw = atan2f(-a->dz, a->dx);
      if (a->y > 0.22f && a->y < 1.75f) /* mur oporowy najazdu */
        for (int s = -1; s <= 1; s += 2) kxc_box(Tcoll, a->x - a->dz * s * (r->hw + 0.05f), a->z + a->dx * s * (r->hw + 0.05f), 0.55f, 0.12f, yaw, KXC_SOLID | KXC_CAR | KXC_BULLET);
      if (a->y > 1.7f && pier_here(r, k))
        for (int s = -1; s <= 1; s += 2) kxc_box(Tcoll, a->x - a->dz * s * 2.3f, a->z + a->dx * s * 2.3f, 0.32f, 0.34f, yaw, KXC_SOLID | KXC_CAR | KXC_BULLET);
    }
  }
}

/* ---------------------------------------------------------------- kwartał */
static int covered_by_path(int x, int z) { /* kafel w całości pod jezdnią na poziomie ziemi: bez drzew i trawy */
  float h, l;
  return path_query(x + 0.5f, z + 0.5f, 0, &h, &l, NULL, NULL, NULL) && h < town_terrain(x + 0.5f, z + 0.5f) + 1.8f;
}
static int hidden_block(int x, int z) { int c = TT(x, z); return tile_kind(c) == K_BLOCK && c != 'x' && c != 'M'; } /* grunt pod budynkiem */
/* ogrodzenie portu: od lądu płot z blachy falistej na słupach, od wody murek z relingiem */
static void quay_wall(int x, int z, int lod) {
  static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  float cx = x + 0.5f, cz = z + 0.5f;
  int wet = 0, links = 0;
  for (int k = 0; k < 4; k++) { if (tile_kind(TT(x + D[k][0], z + D[k][1])) == K_WATER) wet = 1; if (TT(x + D[k][0], z + D[k][1]) == 'M') links++; }
  for (int k = 0; k < 4; k++) {
    if (TT(x + D[k][0], z + D[k][1]) != 'M') continue;
    float dx = (float)D[k][0], dz = (float)D[k][1], ex = cx + dx * 0.5f, ez = cz + dz * 0.5f;
#define SEG(w, y0, y1) mb_box(O, v3((cx < ex ? cx : ex) - (dz ? (w) : 0), y0, (cz < ez ? cz : ez) - (dx ? (w) : 0)), v3((cx > ex ? cx : ex) + (dz ? (w) : 0), y1, (cz > ez ? cz : ez) + (dx ? (w) : 0)))
    if (wet) {
      mb_paint(0xFFB8B4AC, L_STONE); P_.uvs = 0.7f; SEG(0.16f, 0, 0.17f);
      mb_paint(0xFF8E8A84, L_CONCRETE); SEG(0.19f, 0.17f, 0.205f);
      if (!lod) { mb_paint(0xFF30383A, L_METAL); mb_beam(O, v3(cx, 0.37f, cz), v3(ex, 0.37f, ez), 0.012f); mb_beam(O, v3(cx, 0.54f, cz), v3(ex, 0.54f, ez), 0.016f); }
    } else {
      mb_paint((x + z) & 1 ? 0xFF8A9488 : 0xFF7E8A80, L_CORRUGATED); SEG(0.012f, 0.05f, 1.02f);
      mb_paint(0xFF5A4636, L_WOOD); SEG(0.035f, 0.22f, 0.27f); SEG(0.035f, 0.82f, 0.87f);
    }
#undef SEG
  }
  if (wet) { if (!lod) { mb_paint(0xFF30383A, L_METAL); mb_cyl(O, v3(cx, 0.2f, cz), 0.02f, 0.02f, 0.36f, 8, 2); } }
  else if (links < 2) { /* słup bramy */
    mb_paint(0xFFFFFFFF, L_BRICK); P_.uvs = 0.9f; mb_box(O, v3(cx - 0.24f, 0, cz - 0.24f), v3(cx + 0.24f, 1.25f, cz + 0.24f));
    mb_paint(0xFFC8C2B6, L_CONCRETE); mb_box(O, v3(cx - 0.29f, 1.25f, cz - 0.29f), v3(cx + 0.29f, 1.34f, cz + 0.29f));
  } else { mb_paint(0xFF5A4636, L_WOOD); mb_box(O, v3(cx - 0.05f, 0, cz - 0.05f), v3(cx + 0.05f, 1.08f, cz + 0.05f)); }
}
static void ground_tile(int x, int z) {
  int c = TT(x, z), f = floor_char(x, z), k = tile_kind(c);
  float X = (float)x, Z = (float)z;
  if (k == K_WATER) { water_edge(x, z); return; }
  if (c == 'O') { stand_tile(x, z); return; }
  if (hidden_block(x, z)) return; /* pod budynkami nic nie widać */
  if (c == 'M') quay_wall(x, z, 0);
  if (is_road(f)) road_tile(x, z);
  else if (f == ',' || f == '*') walk_tile(x, z);
  else if (natural(f) || f == 'x' || hilly(x, z)) natural_quad(x, z, 1, surf_of(f));
  else { Surf s = surf_of(f); mb_paint(s.col, s.layer); P_.uvs = s.uvs; flat_quad(X, Z, X + 1, Z + 1, 0); }
  if (c == 'E') yard_track(x, z);
  if (c == '+' || c == '*') bridge_edge(x, z);
  float gy = town_terrain(X + 0.5f, Z + 0.5f);
  uint32_t h = H32(x, z, 211);
  if (c == 'T' || c == 'N') {
    if (!covered_by_path(x, z)) {
      int urban = f == ',';
      if (urban) { mb_paint(0xFF5A4A3A, L_DIRT); flat_quad(X + 0.14f, Z + 0.14f, X + 0.86f, Z + 0.86f, 0.064f); }
      tree_add(X + 0.5f + (urban ? 0 : ((h & 15) - 7.5f) * 0.03f), gy, Z + 0.5f + (urban ? 0 : ((h >> 4 & 15) - 7.5f) * 0.03f), c == 'N' ? 1 : urban ? 2 : 0, 0, h);
    }
  } else if (c == '^') {
    mb_paint(0xFFFFFFFF, L_ROCK); P_.uvs = 0.6f;
    for (int q = 0; q < 3; q++) { float a = q * 2.1f + (h % 7), r = 0.22f + ((h >> (q * 3)) & 7) * 0.035f; mb_sphere(O, v3(X + 0.5f + cosf(a) * 0.24f * q, gy + r * 0.25f, Z + 0.5f + sinf(a) * 0.24f * q), r * 1.2f, r * 0.8f, r, 6); }
  } else if ((f == '"' || f == ';') && c == f && !covered_by_path(x, z) && h % 3 == 0) { /* kępy trawy i krzewy */
    int big = h % 27 == 0 && f == ';', qd = big ? 2 : h >> 23 & 1; /* krzew albo jedna z dwóch kęp */
    float qu = (qd & 1) * 0.5f, qv = (qd >> 1) * 0.5f;
    mb_paint(big ? 0xFFB8C098 : f == '"' ? 0xFFDCE8B8 : 0xFFE8E0B0, L_FOLIAGE); P_.flags = VF_ALPHATEST | VF_FOLIAGE;
    float a = (h >> 5 & 31) * 0.2f, r = 0.16f + (h >> 10 & 7) * 0.014f, hh = 0.12f + (h >> 13 & 7) * 0.018f;
    float cx = X + 0.2f + (h >> 16 & 7) * 0.08f, cz = Z + 0.2f + (h >> 19 & 7) * 0.08f, y = town_terrain(cx, cz) - 0.02f;
    if (big) { r *= 1.9f; hh *= 2.6f; }
    int n0 = O->n;
    for (int q = 0; q < 2; q++) { float dx = cosf(a + q * 1.57f) * r, dz = sinf(a + q * 1.57f) * r; mb_quad(O, v3(cx - dx, y, cz - dz), v3(cx + dx, y, cz + dz), v3(cx + dx, y + hh, cz + dz), v3(cx - dx, y + hh, cz - dz), qu, qv, qu + 0.5f, qv + 0.5f); mb_quad(O, v3(cx + dx, y, cz + dz), v3(cx - dx, y, cz - dz), v3(cx - dx, y + hh, cz - dz), v3(cx + dx, y + hh, cz + dz), qu, qv, qu + 0.5f, qv + 0.5f); }
    for (int q = n0; q < O->n; q++) { O->v[q].n[0] *= 0.25f; O->v[q].n[1] = 0.97f; O->v[q].n[2] *= 0.25f; } /* świecą się jak murawa pod nimi */
  }
}
static void chunk_water(int x0, int z0, int x1, int z1) {
  mb_paint(0xFF6A8A98, L_WATER); P_.flags = VF_WATER; P_.uvs = 0.3f;
  for (int z = z0; z < z1; z++)
    for (int x = x0; x < x1;) {
      if (TT(x, z) != '~') { /* pod mostami i brzegami też jest woda */
        int c = TT(x, z);
        int bank = c == '+' || c == '*' || TT(x + 1, z) == '~' || TT(x - 1, z) == '~' || TT(x, z + 1) == '~' || TT(x, z - 1) == '~' || TT(x + 1, z + 1) == '~' || TT(x - 1, z - 1) == '~' || TT(x + 1, z - 1) == '~' || TT(x - 1, z + 1) == '~';
        if (!bank || (!natural(floor_char(x, z)) && c != '+' && c != '*')) { x++; continue; }
      }
      int e = x + 1;
      while (e < x1 && TT(e, z) == '~') e++;
      flat_quad((float)x, (float)z, (float)e, (float)z + 1, -0.3f);
      x = e;
    }
}
static int in_chunk(float x, float z, int cx, int cz) { return (int)floorf(x / CHS) == cx && (int)floorf(z / CHS) == cz; }
static void town_chunk(void *ctx, int cx, int cz, int lod, MB *out) {
  (void)ctx;
  O = out;
  int x0 = cx * (int)CHS, z0 = cz * (int)CHS, x1 = x0 + (int)CHS, z1 = z0 + (int)CHS;
  if (x1 > Tm->w) x1 = Tm->w;
  if (z1 > Tm->h) z1 = Tm->h;
  if (!lod) city_tag(cz * Ts.cols + cx);
  if (!g_render) { /* testy bez grafiki: tylko ruchome rekwizyty */
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) furniture_tile(x, z);
    city_tag(-1);
    return;
  }
  chunk_water(x0, z0, x1, z1);
  if (lod) {
    /* teren uproszczony: pasy jednakowej nawierzchni */
    for (int z = z0; z < z1; z++)
      for (int x = x0; x < x1;) {
        int f = floor_char(x, z), k = tile_kind(TT(x, z));
        if (TT(x, z) == 'O') { stand_tile(x, z); x++; continue; }
        if (k == K_WATER || hidden_block(x, z)) { if (k == K_WATER) water_edge(x, z); x++; continue; }
        if (hilly(x, z)) {
          if (!(x & 1) && !(z & 1)) natural_quad(x, z, 2, surf_of(f == 'l' ? 'l' : ';'));
          else if (!hilly(x & ~1, z & ~1)) natural_quad(x, z, 1, surf_of(f));
          x++; continue;
        }
        int road = is_road(f), e = x + 1;
        if (natural(f) && (TT(x + 1, z) == '~' || TT(x - 1, z) == '~' || TT(x, z + 1) == '~' || TT(x, z - 1) == '~' || TT(x + 1, z + 1) == '~' || TT(x - 1, z - 1) == '~' || TT(x - 1, z + 1) == '~' || TT(x + 1, z - 1) == '~')) { natural_quad(x, z, 1, surf_of(f)); x++; continue; }
        while (e < x1 && !hilly(e, z)) {
          int g = floor_char(e, z), kk = tile_kind(TT(e, z));
          if (kk == K_WATER || (kk == K_BLOCK && TT(e, z) != 'M') || (g != f && !(road && is_road(g)))) break;
          if (natural(g) && TT(e + 1, z) == '~') break;
          e++;
        }
        Surf s = surf_of(road ? '.' : f);
        mb_paint(s.col, s.layer); P_.uvs = s.uvs;
        flat_quad((float)x, (float)z, (float)e, (float)z + 1, is_walk(f) ? 0.05f : 0);
        x = e;
      }
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
      int c = TT(x, z);
      if ((c == 'T' || c == 'N') && !covered_by_path(x, z)) { uint32_t h = H32(x, z, 211); if (c == 'T' || h % 3) tree_add(x + 0.5f, town_terrain(x + 0.5f, z + 0.5f), z + 0.5f, c == 'N' ? 1 : 0, 1, h); }
      if (c == '+' || c == '*') bridge_edge(x, z);
      if (c == 'M') quay_wall(x, z, 1);
    }
  } else {
    for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) { ground_tile(x, z); furniture_tile(x, z); }
    fence_chunk((float)x0, (float)z0, (float)x1, (float)z1);
  }
  path_chunk((float)x0, (float)z0, x0 + CHS, z0 + CHS, lod);
  rail_chunk((float)x0, (float)z0, x0 + CHS, z0 + CHS, lod);
  for (int i = 0; i < G->nb; i++) {
    const CBld *b = &G->b[i];
    if (!in_chunk(b->x + b->w * 0.5f, b->z + b->d * 0.5f, cx, cz)) continue;
    if (lod) bld_far(i); else bld_build(i);
  }
  for (int i = 0; i < G->ndeco; i++) if (in_chunk(G->deco[i].x, G->deco[i].z, cx, cz)) deco_build(i, lod);
  if (!lod) city_tag(-1);
}
static void town_event(void *ctx, int cx, int cz, int loaded) {
  (void)ctx;
  if (!loaded) city_drop_tag(cz * Ts.cols + cx);
  else city_phys_props(); /* bryły nowych rekwizytów */
}

/* ---------------------------------------------------------------- okolica poza mapą: przedmieścia, góry, jezioro */
static void outskirts(void) {
  MB far;
  mb_init(&far);
  O = &far;
  float Wd = (float)Tm->w, Hd = (float)Tm->h;
  mb_paint(0xFF5A7888, L_WATER); P_.flags = VF_WATER; P_.uvs = 0.1f;
  flat_quad(Wd, -300, Wd + 700, Hd + 300, -0.3f);
  flat_quad(316, -300, Wd, 0, -0.3f); flat_quad(308, Hd, Wd, Hd + 300, -0.3f);
  mb_paint(0xFF8A8474, L_WILDGRASS); P_.uvs = 0.15f;
  flat_quad(-300, -300, 316, 0, -0.02f); flat_quad(-300, Hd, 308, Hd + 300, -0.02f); flat_quad(-300, 0, 0, Hd, -0.02f);
  /* zabudowa ciągnąca się za granicę mapy */
  for (int i = 0; i < 420; i++) {
    uint32_t h = H32(i, 5, 303);
    int north = i & 1;
    float x = 92 + (h % 2100) * 0.1f, z = north ? -8 - ((h >> 11) % 900) * 0.1f : Hd + 6 + ((h >> 11) % 900) * 0.1f;
    if (x > 300) continue;
    float w = 5 + (h >> 5) % 8, d = 6 + (h >> 9) % 7, H = 3 + (h >> 13) % 3 * 1.5f + ((h >> 17) % 11 == 0 ? 9 : 0);
    int L = (h >> 20) % 3 ? L_FAR_BRICK : L_FAR_STONE;
    mb_paint(0xFFE8E0D8, L); P_.emis = 0.1f; P_.flags = VF_NIGHT;
    Face F[4] = {{x + w, z, -1, 0, 0, -1}, {x, z + d, 1, 0, 0, 1}, {x, z, 0, 1, -1, 0}, {x + w, z + d, 0, -1, 1, 0}};
    for (int k = 0; k < 4; k++) { float n = k < 2 ? w : d; fquv(&F[k], 0, n, 0, H, 0, 0, 0, n / 8, H / 12); }
    mb_paint(0xFFFFFFFF, L_ROOF); flat_quad(x, z, x + w, z + d, H);
  }
  /* pasmo wzgórz na zachodzie i północnym zachodzie */
  for (int ring = 0; ring < 3; ring++) {
    float R = 40 + ring * 55.0f;
    enum { NP = 60 };
    V3 prev = v3(0, 0, 0), prevB = prev;
    for (int i = 0; i <= NP; i++) {
      float t = (float)i / NP; /* od południowego zachodu na północ, potem na wschód do dzielnicy */
      float x, z;
      if (t < 0.62f) { x = -R; z = Hd * 0.75f - t / 0.62f * (Hd * 0.75f + R); }
      else { x = -R + (t - 0.62f) / 0.38f * (R + 78); z = -R; }
      float env = fminf(1, t * 5) * fminf(1, (1 - t) * 6);
      float ht = (7 + ring * 9 + 7 * sinf(i * 0.9f + ring * 2) + 4 * sinf(i * 2.3f + ring)) * env - 1;
      V3 p = v3(x, fmaxf(ht, -1), z), b = v3(x + (t < 0.62f ? 30 : 0), -1, z + (t < 0.62f ? 0 : 30));
      if (i) {
        mb_paint(ring == 0 ? 0xFFB8C8A0 : ring == 1 ? 0xFF98A898 : 0xFF8898A0, ring == 2 ? L_ROCK : L_WILDGRASS); P_.uvs = 0.12f;
        mb_quad_world(O, prevB, b, p, prev);
        mb_quad_world(O, v3(prev.x - (prevB.x - prev.x), -1, prev.z - (prevB.z - prev.z)), v3(p.x - (b.x - p.x), -1, p.z - (b.z - p.z)), p, prev);
      }
      prev = p; prevB = b;
    }
  }
  if (farMesh.vao) gm_free(&farMesh);
  farMesh = gm_upload(&far);
  mb_free(&far);
}

/* ---------------------------------------------------------------- budowa */
/* gdzie stoi woda: rynsztok przy krawężniku (woda płynie nim do kratki), koleiny kół, garb środkiem jezdni suchy;
 * 4 punkty na kafel, resztę (nierówności) dodaje shader silnika */
static void ground_map(const MapDef *m) {
  enum { Q = 4 };
  int w = m->w * Q, h = m->h * Q; uint8_t *g = (uint8_t *)calloc((size_t)w * h, 2);
  if (!g) return;
  for (int z = 0; z < m->h; z++) for (int x = 0; x < m->w; x++) {
    int c = floor_char(x, z), road = is_road(c) || TT(x, z) == 'c' || TT(x, z) == 'C'; float base;
    switch (c) {
      case ',': case '*': base = 0.30f; break;
      case ':': base = 0.42f; break;
      case 'l': base = 0.58f; break;
      case 'E': case '/': base = 0.47f; break;
      case 'o': base = 0.40f; break;
      case '"': case ';': case 'x': base = 0.13f; break;
      case 'v': case '=': case '~': base = 0; break;
      default: base = 0.36f;
    }
    int e = is_walk(TT(x + 1, z)), W = is_walk(TT(x - 1, z)), S1 = is_walk(TT(x, z + 1)), N = is_walk(TT(x, z - 1));
    int a = sNS[z][x] - 1, b = sEW[z][x] - 1;
    for (int j = 0; j < Q; j++) for (int i = 0; i < Q; i++) {
      float u = (i + 0.5f) / Q, v = (j + 0.5f) / Q, k = base; int dir = 0;
      if (road) {
        for (int p = 0; p < 2; p++) { /* w poprzek jezdni: garb pośrodku, na każdym pasie dwie koleiny */
          int q = p ? b : a; if (q < 0 || (a >= 0 && b >= 0)) continue;
          const CStreet *s = &G->st[q]; float lat = (p ? z + v : x + u) - s->pos - s->sw, half = s->rw * 0.5f, d = half - fabsf(lat - half), lane = fmodf(d, 2.0f);
          if (d < 0) continue;
          float rut = fmaxf(0, 1 - fabsf(lane - 0.55f) / 0.30f) + fmaxf(0, 1 - fabsf(lane - 1.45f) / 0.30f);
          k = 0.26f + 0.26f * rut + 0.10f * fmaxf(0, 1 - d / 1.2f);
        }
        if (a >= 0 && b >= 0) k = 0.33f;
        float dx = fminf(e ? 1 - u : 9, W ? u : 9), dz = fminf(S1 ? 1 - v : 9, N ? v : 9), d = fminf(dx, dz);
        if (d < 0.5f) { /* rynsztok; kratki co kilkanaście kafli, kierunek z wielkich odcinków, żeby nie zmieniał się co krok */
          k = fmaxf(k, d < 0.25f ? 0.96f : 0.62f);
          if (d < 0.25f) dir = dx <= dz ? (((z / 14) ^ (x / 40)) & 1 ? 3 : 4) : (((x / 14) ^ (z / 40)) & 1 ? 1 : 2);
        }
      }
      uint8_t *o = &g[((z * Q + j) * w + x * Q + i) * 2];
      o[0] = (uint8_t)(k * 255); o[1] = (uint8_t)(dir ? dir * 64 - 1 : 0);
    }
  }
  r_ground_map(g, w, h, 0, 0, Q); free(g);
}

void town_build(MapDef *m, KxColl *coll) {
  int idx = (int)(m - S.maps);
  Tm = m;
  G = m->city;
  if (builtMap == idx) return;
  builtMap = idx;
  memset(bid, 0, sizeof bid); memset(sNS, 0, sizeof sNS); memset(sEW, 0, sizeof sEW);
  for (int i = 0; i < G->nb; i++) {
    const CBld *b = &G->b[i];
    for (int z = b->z; z < b->z + b->d; z++) for (int x = b->x; x < b->x + b->w; x++) if (x >= 0 && z >= 0 && x < m->w && z < m->h) bid[z][x] = (short)(i + 1);
  }
  for (int i = 0; i < G->nst; i++) {
    const CStreet *s = &G->st[i];
    int tot = 2 * s->sw + s->rw;
    for (int t = s->a; t <= s->b; t++)
      for (int k = 0; k < tot; k++) {
        int x = s->ns ? s->pos + k : t, z = s->ns ? t : s->pos + k;
        if (x < 0 || z < 0 || x >= m->w || z >= m->h) continue;
        if (s->ns) sNS[z][x] = (signed char)(i + 1); else sEW[z][x] = (signed char)(i + 1);
      }
  }
  path_init();
  rail_init();
  trees_init();
  /* przebieg wstępny: kolizje, miejsca do siedzenia, sklepy (cała mapa, bez geometrii) */
  static MB scratch;
  if (!scratch.v) mb_init(&scratch);
  O = &scratch;
  Tcoll = coll; Tscan = 1;
  city_tag(-1);
  for (int z = 0; z < m->h; z++)
    for (int x = 0; x < m->w; x++) {
      int c = TT(x, z);
      float X = x + 0.5f, Z = z + 0.5f;
      if ((c == 'T' || c == 'N') && !covered_by_path(x, z)) kxc_circle(coll, X, Z, c == 'N' ? 0.13f : 0.15f, KXC_SOLID | KXC_CAR);
      else if (c == '^') kxc_circle(coll, X, Z, 0.4f, KXC_SOLID | KXC_CAR);
      furniture_tile(x, z);
    }
  for (int i = 0; i < G->nb; i++) bld_scan(i);
  for (int i = 0; i < G->ndeco; i++) deco_scan(i);
  fence_scan();
  rail_scan();
  path_scan();
  Tscan = 0; Tcoll = NULL;
  kxs_free(&Ts);
  kxs_init(&Ts, (m->w + 15) / 16, (m->h + 15) / 16, CHS, town_chunk, town_event, NULL, g_render);
  if (g_render) { outskirts(); ground_map(m); }
  if (KX_ENV("KX_STAT")) {
    int lo = 0, mx = 0;
    for (int i = 0; i < Ts.cols * Ts.rows; i++) { lo += Ts.ch[i].lo.n; if (Ts.ch[i].lo.n > mx) mx = Ts.ch[i].lo.n; }
    fprintf(stderr, "miasto: %d budynków, %d obiektów, %d węzłów, %d odcinków, LOD: %d wierzchołków (max %d), %d kolizji\n", G->nb, G->ndeco, G->nnode, G->nedge, lo, mx, kxc_count(coll));
  }
}
void town_stream(float x, float z, int sync) {
  float R = g_cfg.detail < 0.7f ? 34 : 46; /* zasięg pełnego szczegółu */
  int n = kxs_update(&Ts, x, z, R, sync ? 999 : 1);
  if (sync && KX_ENV("KX_STAT")) {
    int hi = 0;
    for (int i = 0; i < Ts.cols * Ts.rows; i++) if (Ts.ch[i].loaded) hi += Ts.ch[i].hi.n;
    fprintf(stderr, "miasto: wczytano %d kwartałów, %d wierzchołków szczegółowych, najgorszy kwartał: budowa %.2f ms, wysłanie %.2f ms\n", n, hi, Ts.msBuild, Ts.msUpload);
  }
}
void town_draw(float maxD) {
  kxs_draw(&Ts, maxD);
  r_draw(&farMesh, NULL, 0);
}
void town_dynamic_draw(void) {
  if (!town_active()) return;
  V3 c = g_camPos;
  /* sygnalizacja: świecące soczewki na słupach (słupy są w kwartałach) */
  for (int i = 0; i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    if (!n->light) continue;
    float dx = n->x - c.x, dz = n->z - c.z;
    if (dx * dx + dz * dz > 60 * 60 || !r_visible_sphere(n->x, 1.5f, n->z, 5)) continue;
    static const float C3[3][3] = {{1.4f, 0.12f, 0.06f}, {1.3f, 0.8f, 0.1f}, {0.15f, 1.2f, 0.45f}};
    for (int k = 0; k < 4; k++) {
      float sx = k & 1 ? 1 : -1, sz = k & 2 ? 1 : -1;
      float px = n->x + sx * (n->hx + CORNER_POLE), pz = n->z + sz * (n->hz + CORNER_POLE);
      int ns = town_light_state(i, 1), ew = town_light_state(i, 0);
      /* czoła: ku osi N–S i ku osi W–E */
      r_glow(px, 1.62f - (2 - ns) * 0.0f + (ns == 0 ? 0.13f : ns == 2 ? -0.13f : 0), pz + sz * 0.1f, 0.14f, C3[ns][0], C3[ns][1], C3[ns][2]);
      r_glow(px + sx * 0.1f, 1.62f + (ew == 0 ? 0.13f : ew == 2 ? -0.13f : 0), pz, 0.14f, C3[ew][0], C3[ew][1], C3[ew][2]);
    }
  }
  deco_dynamic();
}
