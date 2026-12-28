/* Budynki miasta: elewacje wg stylu (kamienica, dom dwurodzinny, bungalow, sklepy, biurowiec, wieżowiec art déco,
 * magazyn, fabryka, ratusz, teatr, kościół...). Każdy budynek ma spójną fasadę: podział na osie okienne,
 * jedno wejście, szyld nad całą witryną, gzyms; ściany boczne i tylne są proste, a zasłoniętych sąsiadem nie rysujemy. */
#include "town_int.h"

enum { S_TENEMENT, S_TWOFLAT, S_BUNGALOW, S_COMMERCIAL, S_OFFICE, S_DECO, S_WAREHOUSE, S_FACTORY, S_SHED, S_CIVIC, S_THEATRE,
       S_CHURCH, S_GAS, S_HOUSE, S_HOTEL, S_DEPOT, S_SHOWROOM, S_POLICE, S_HOSPITAL, S_GARAGE, S_BANK };
#define FL 1.5f

typedef struct {
  int wall, side, trim;          /* tekstury: front, boki, detal */
  uint32_t wc, sc, tc;           /* barwy */
  float uvs, suvs;
  float bay, ww, wh, wy;         /* szerokość osi, szerokość okna (ułamek osi), wysokość i parapet w piętrze */
  int arch;                      /* łukowe nadproża */
  float corn;                    /* wysięg gzymsu */
  uint32_t wf;                   /* farba ram okiennych */
} Look;

static const uint32_t BRK[6] = {0xFFFFFFFF, 0xFFF0DCD0, 0xFFE8CCB8, 0xFFFFE8D8, 0xFFD8C4B8, 0xFFFFF4E8};
static Look look_of(const CBld *b) {
  uint32_t h = H32(b->seed, b->x, 17);
  Look l = {L_BRICK, L_BRICK, L_STONE, BRK[h % 6], 0xFFE0C8B8, 0xFFE8E0D0, 0.8f, 0.8f, 1.15f, 0.46f, 0.82f, 0.38f, 0, 0.16f};
  if ((h >> 4) % 3 == 0) { l.wall = L_BRICK_DARK; l.wc = 0xFFF8E8DC; }
  static const uint32_t RAM[6] = {0xFFE4DCC8, 0xFF2E3C32, 0xFF2A2622, 0xFF5E4030, 0xFFD8D4CC, 0xFF46524E};
  l.wf = RAM[(h >> 11) % 6];
  switch (b->style) {
    case S_TENEMENT: l.arch = (h >> 6) % 2; break;
    case S_TWOFLAT: if ((h >> 7) % 2) { l.wall = L_STONE; l.wc = 0xFFE8E4DA; l.uvs = 0.7f; } l.corn = 0.14f; break;
    case S_BUNGALOW: l.wc = (h >> 8) % 2 ? 0xFFE8C8A0 : 0xFFFFE0C8; l.corn = 0; break;
    case S_COMMERCIAL:
      if ((h >> 7) % 4 == 0) { l.wall = L_TERRACOTTA; l.wc = 0xFFF4ECDC; l.uvs = 0.6f; }
      else if ((h >> 7) % 4 == 1) { l.wc = 0xFFE8D0A8; }
      l.bay = 1.25f; l.ww = 0.56f; l.corn = 0.2f; break;
    case S_OFFICE: case S_HOTEL:
      l.wall = (h >> 7) % 3 == 0 ? L_BRICK : (h >> 7) % 3 == 1 ? L_TERRACOTTA : L_STONE;
      l.wc = l.wall == L_BRICK ? 0xFFE8D0B0 : 0xFFEAE4D6; l.uvs = 0.6f; l.bay = 1.9f; l.ww = 0.74f; l.wh = 0.88f; l.wy = 0.32f; l.corn = 0.3f;
      if (b->style == S_HOTEL) { l.wall = L_BRICK; l.wc = 0xFFE8C0A0; l.bay = 1.3f; l.ww = 0.5f; }
      break;
    case S_DECO: l.wall = l.side = L_STONE; l.wc = l.sc = (h >> 7) % 3 == 0 ? 0xFFE8D8BC : 0xFFE4E0D8; l.uvs = l.suvs = 0.5f; l.bay = 1.0f; l.ww = 0.5f; l.wh = 0.95f; l.wy = 0.28f; l.corn = 0; break;
    case S_WAREHOUSE: l.arch = 1; l.bay = 1.7f; l.ww = 0.6f; l.wh = 0.85f; l.corn = 0.08f; break;
    case S_FACTORY: l.bay = 2.4f; l.ww = 0.76f; l.corn = 0.05f; break;
    case S_SHED: l.wall = l.side = L_CORRUGATED; l.wc = l.sc = (h >> 7) % 2 ? 0xFFD8C8B8 : 0xFFC0C8C4; l.corn = 0; break;
    case S_CIVIC: case S_BANK: case S_POLICE: case S_DEPOT: l.wall = l.side = L_STONE; l.wc = l.sc = 0xFFECE6DA; l.uvs = l.suvs = 0.5f; l.bay = 1.5f; l.ww = 0.5f; l.wh = 0.95f; l.wy = 0.3f; l.corn = 0.26f; if (b->style == S_POLICE) { l.wall = L_BRICK_DARK; l.side = L_BRICK_DARK; l.wc = l.sc = 0xFFF8E4D4; l.uvs = 0.8f; } break;
    case S_HOSPITAL: l.wall = l.side = L_TERRACOTTA; l.wc = l.sc = 0xFFF6F0E4; l.uvs = l.suvs = 0.6f; l.bay = 1.3f; l.ww = 0.55f; break;
    case S_THEATRE: l.wall = L_TERRACOTTA; l.wc = 0xFFF0E0C8; l.uvs = 0.5f; l.bay = 1.8f; l.corn = 0.3f; break;
    case S_CHURCH: l.wall = l.side = L_BRICK_DARK; l.wc = l.sc = 0xFFFFF0E0; break;
    case S_HOUSE: l.wall = l.side = L_BRICK; l.wc = l.sc = 0xFFF0D8C8; l.bay = 1.6f; l.ww = 0.42f; l.wh = 0.95f; break;
    case S_GARAGE: case S_SHOWROOM: l.bay = 2.0f; l.ww = 0.7f; break;
    case S_GAS: l.wall = l.side = L_TERRACOTTA; l.wc = l.sc = 0xFFF8F4EC; break;
  }
  return l;
}
float bld_height(const CBld *b) {
  switch (b->style) {
    case S_BUNGALOW: return 1.45f;
    case S_FACTORY: return b->floors * FL + 1.6f;
    case S_SHED: return b->floors * FL + 0.7f;
    case S_GAS: return 1.5f;
    case S_CHURCH: return 3.4f;
    case S_CIVIC: case S_BANK: case S_POLICE: case S_DEPOT: return b->floors * FL + 0.5f;
    default: return b->floors * FL + 0.25f;
  }
}

static void side_face(const CBld *b, int side, Face *f, float *n) {
  float x0 = b->x, z0 = b->z, x1 = x0 + b->w, z1 = z0 + b->d;
  if (side == 0) *f = (Face){x1, z0, -1, 0, 0, -1};
  else if (side == 1) *f = (Face){x0, z1, 1, 0, 0, 1};
  else if (side == 2) *f = (Face){x0, z0, 0, 1, -1, 0};
  else *f = (Face){x1, z1, 0, -1, 1, 0};
  *n = side < 2 ? b->w : b->d;
}
/* wysokość sąsiada przylegającego do kolumny s ściany (0 = otwarte) */
static float neigh(const Face *f, int s) {
  int j = town_bld_at((int)floorf(f->ox + f->ux * (s + 0.5f) + f->nx * 0.5f), (int)floorf(f->oz + f->uz * (s + 0.5f) + f->nz * 0.5f));
  if (j < 0) return 0;
  const CBld *q = &G->b[j];
  return q->style == S_BUNGALOW || q->style == S_CHURCH || q->style == S_GAS || q->style == S_HOUSE ? 0 : bld_height(q);
}
static int front_tile(const Face *f, float s, float d) { return TT((int)floorf(f->ox + f->ux * s + f->nx * d), (int)floorf(f->oz + f->uz * s + f->nz * d)); }
/* położenie drzwi fabularnych ('D') na ścianie, -1 = brak */
static float door_tile(const Face *f, float n) {
  for (int s = 0; s < (int)n; s++) if (front_tile(f, s + 0.5f, -0.5f) == 'D') return s + 0.5f;
  return -1;
}
/* czy ściana wychodzi na ulicę (chodnik w zasięgu 3 kafli przez otwarty teren) */
static int street_side(const Face *f, float n) {
  int hit = 0, tot = 0;
  for (float s = 0.5f; s < n; s += 1) {
    tot++;
    for (float d = 0.5f; d < 3; d += 1) { int c = front_tile(f, s, d); if (c == ',' || c == '*' || c == 'L' || c == 'T') { hit++; break; } if (tile_kind(c) == K_BLOCK) break; }
  }
  return hit * 2 > tot;
}

/* ---------------------------------------------------------------- okna i ściany */
/* okno z pokojem w głębi (MK_DISPLAY): pięć urządzeń, każde po ciemku i z zapaloną lampą; panes = ile okien obok siebie */
static void okno(const Face *f, const Look *l, float s0, float s1, float y0, float y1, float out, int panes, uint32_t h, int frac, int office) {
  float w = (s1 - s0) / panes;
  for (int k = 0; k < panes; k++) {
    uint32_t q = H32((int)(h & 0xFFFFFF), k, 71);
    int lit = (int)((k ? q : h) % 100) < frac, v = office && q % 10 < 7 ? (q % 10 < 4 ? 3 : 1) : (int)((q >> 4) % 5), m = (q >> 9) & 1;
    mb_paint(l->wf, L_OKNO + (lit ? 5 : 0) + v); if (lit) { P_.emis = 0.42f + (q >> 13) % 5 * 0.07f; P_.flags = VF_NIGHT; }
    fquv(f, s0 + w * k, s0 + w * (k + 1), y0, y1, out, m ? 1 : 0, 0, m ? 0 : 1, 1);
  }
}
static void glass(uint32_t h, int frac) { /* sama szyba (łuki, świetliki): nocą część świeci */
  if ((int)(h % 100) < frac) { mb_paint(0xFFFFD49A, L_WINDOW); P_.emis = 0.36f; P_.flags = VF_NIGHT; } else mb_paint(0xFF4A5868, L_WINDOW);
}
static void reveal(const Face *f, float s0, float s1, float y0, float y1, float dep) {
  mb_quad_world(O, fp(f, s0, y0, 0), fp(f, s0, y0, -dep), fp(f, s0, y1, -dep), fp(f, s0, y1, 0));
  mb_quad_world(O, fp(f, s1, y0, -dep), fp(f, s1, y0, 0), fp(f, s1, y1, 0), fp(f, s1, y1, -dep));
  mb_quad_world(O, fp(f, s0, y1, 0), fp(f, s0, y1, -dep), fp(f, s1, y1, -dep), fp(f, s1, y1, 0));
}
/* rząd okien jednego piętra na odcinku a..b: ściana z otworami; deep = wnęki i parapety (blisko ulicy) */
static void floor_row(const Face *f, const Look *l, float a, float b, float y, float H, int deep, int side, int seed, int lit) {
  int n = (int)((b - a) / l->bay + 0.5f);
  int wl = side ? l->side : l->wall;
  uint32_t wc = side ? l->sc : l->wc;
  float uv = side ? l->suvs : l->uvs;
  if (n < 1) { mb_paint(wc, wl); P_.uvs = uv; fq(f, a, b, y, y + H, 0); return; }
  float bw = (b - a) / n, w = bw * l->ww, y0 = y + l->wy, y1 = y0 + l->wh;
  if (y1 > y + H - 0.12f) y1 = y + H - 0.12f;
  if (!deep) {
    mb_paint(wc, wl); P_.uvs = uv; fq(f, a, b, y, y + H, 0);
    for (int i = 0; i < n; i++) {
      float c = a + (i + 0.5f) * bw;
      uint32_t h = H32(seed + i * 13, (int)(y * 4), 23);
      if (y < 9.5f) { mb_paint(l->tc, l->trim); fb_(f, c - w / 2 - 0.03f, c + w / 2 + 0.03f, y0 - 0.05f, y0, 0, 0.04f, 24); }
      okno(f, l, c - w / 2, c + w / 2, y0, y1, 0.008f, l->bay > 1.6f && l->ww > 0.6f ? 2 : 1, h, lit, l->bay > 1.6f);
    }
    return;
  }
  const float dep = 0.075f;
  mb_paint(wc, wl); P_.uvs = uv;
  fq(f, a, b, y, y0, 0); fq(f, a, b, y1, y + H, 0);
  for (int i = 0; i <= n; i++) { float s0 = i ? a + (i - 0.5f) * bw + w / 2 : a, s1 = i < n ? a + (i + 0.5f) * bw - w / 2 : b; fq(f, s0, s1, y0, y1, 0); }
  for (int i = 0; i < n; i++) {
    float c = a + (i + 0.5f) * bw, s0 = c - w / 2, s1 = c + w / 2;
    uint32_t h = H32(seed + i * 13, (int)(y * 4), 23);
    mb_paint(0xFFC4BCAC, L_PLASTER); reveal(f, s0, s1, y0, y1, dep);
    mb_paint(l->tc, l->trim);
    fb_(f, s0 - 0.05f, s1 + 0.05f, y0 - 0.055f, y0, -dep, 0.05f, 31);
    if (l->arch) { /* łuk odcinkowy z klińcem */
      for (int k = 0; k < 4; k++) { float t0 = k / 4.0f, t1 = (k + 1) / 4.0f, r0 = 0.09f * 4 * t0 * (1 - t0), r1 = 0.09f * 4 * t1 * (1 - t1); float p0 = s0 - 0.03f + (w + 0.06f) * t0, p1 = s0 - 0.03f + (w + 0.06f) * t1;
        mb_quad_world(O, fp(f, p0, y1 - 0.01f + r0, 0.02f), fp(f, p1, y1 - 0.01f + r1, 0.02f), fp(f, p1, y1 + 0.1f + r1, 0.02f), fp(f, p0, y1 + 0.1f + r0, 0.02f)); }
    } else fb_(f, s0 - 0.06f, s1 + 0.06f, y1, y1 + 0.09f, 0, 0.025f, 31);
    okno(f, l, s0, s1, y0, y1, -dep, w > 1.0f ? 3 : 1, h, lit, w > 1.0f);
    if (h % 7 == 0 && !side) { /* skrzynka z kwiatami */
      mb_paint(0xFF6A4A30, L_WOOD); fb(f, s0 + 0.03f, s1 - 0.03f, y0, y0 + 0.08f, 0.0f, 0.1f);
      mb_paint(h % 2 ? 0xFFC86A5A : 0xFF8AB868, L_GRASS); fb_(f, s0 + 0.05f, s1 - 0.05f, y0 + 0.08f, y0 + 0.13f, 0.01f, 0.09f, 31);
    }
  }
}
static void cornice(const Face *f, const Look *l, float n, float h, int brackets) {
  if (l->corn <= 0) return;
  float c = l->corn;
  mb_paint(l->tc, l->trim); P_.uvs = 0.7f;
  fb(f, -c * 0.6f, n + c * 0.6f, h - 0.3f, h - 0.17f, 0, c * 0.5f);
  fb(f, -c, n + c, h - 0.17f, h, 0, c);
  fb_(f, 0, n, h - 0.44f, h - 0.4f, 0, 0.03f, 28);
  if (brackets && c > 0.1f)
    for (float s = 0.25f; s < n; s += 0.55f) fb_(f, s - 0.045f, s + 0.045f, h - 0.4f, h - 0.17f, 0, c * 0.85f, 23);
}
static void parapet_roof(const CBld *b, float h) {
  mb_paint(0xFFFFFFFF, L_ROOF); P_.uvs = 0.5f;
  float y = h - 0.22f;
  mb_quad_world(O, v3(b->x, y, b->z), v3(b->x, y, b->z + b->d), v3(b->x + b->w, y, b->z + b->d), v3(b->x + b->w, y, b->z));
}
static void fire_escape(const Face *f, float s0, float top) {
  float s1 = s0 + 1.5f;
  for (float y = FL; y < top - 0.6f; y += FL) {
    mb_paint(0xFFFFFFFF, L_GRATE); P_.flags = VF_ALPHATEST;
    mb_quad(O, fp(f, s0, y + 0.2f, 0.02f), fp(f, s0, y + 0.2f, 0.52f), fp(f, s1, y + 0.2f, 0.52f), fp(f, s1, y + 0.2f, 0.02f), 0, 0, 2, 0.7f);
    mb_paint(0xFF2A2C30, L_METAL);
    fb_(f, s0, s1, y + 0.62f, y + 0.65f, 0.49f, 0.52f, 31);
    fb_(f, s0, s1, y + 0.17f, y + 0.2f, 0.49f, 0.52f, 31);
    for (int k = 0; k < 6; k++) { float s = s0 + k * (1.48f / 5); fb_(f, s, s + 0.02f, y + 0.2f, y + 0.62f, 0.5f, 0.52f, 19); }
    fb_(f, s0, s0 + 0.02f, y + 0.6f, y + 0.63f, 0, 0.52f, 31); fb_(f, s1 - 0.02f, s1, y + 0.6f, y + 0.63f, 0, 0.52f, 31);
    if (y + FL < top - 0.6f) { /* skośne schodki */
      V3 a = fp(f, s0 + 0.25f, y + 0.2f, 0.3f), c = fp(f, s1 - 0.25f, y + FL + 0.2f, 0.3f);
      mb_beam(O, a, c, 0.02f);
      V3 a2 = fp(f, s0 + 0.25f, y + 0.2f, 0.46f), c2 = fp(f, s1 - 0.25f, y + FL + 0.2f, 0.46f);
      mb_beam(O, a2, c2, 0.02f);
      for (int k = 1; k < 8; k++) { float t = k / 8.0f, s = s0 + 0.25f + t * 1.0f; fb_(f, s - 0.05f, s + 0.05f, y + 0.2f + t * FL, y + 0.215f + t * FL, 0.3f, 0.46f, 24); }
    }
  }
}

/* ---------------------------------------------------------------- drzwi, witryny, szyldy */
static void sign_uv(int sg, int *layer, float *u, float *v) { *layer = sg >= 32 ? L_SIGNS3 : sg >= 16 ? L_SIGNS2 : L_SIGNS; sg &= 15; *u = (sg % 2) * 0.5f; *v = (sg / 2) / 8.0f; }
void sign_quad(const Face *f, float c, float w, float y0, float y1, float d, int sg) {
  int L; float u, v;
  sign_uv(sg, &L, &u, &v);
  mb_paint(0xFFFFFFFF, L); P_.emis = 0.22f; P_.flags = VF_NIGHT;
  fquv(f, c - w / 2, c + w / 2, y0, y1, d, u + 0.008f, v + 0.008f, u + 0.492f, v + 0.117f);
}
/* drzwi wejściowe domu: ościeżnica, nadświetle, schodki, daszek, kinkiet */
static void house_door(const Face *f, const Look *l, float c, float H, int steps, int lamp, float a, float b) {
  const float hw = 0.26f, y1 = 1.08f, dep = 0.12f;
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
  fq(f, a, c - hw, 0, H, 0); fq(f, c + hw, b, 0, H, 0); fq(f, c - hw, c + hw, y1 + 0.2f, H, 0);
  mb_paint(0xFF4A3826, L_WOOD); reveal(f, c - hw, c + hw, 0, y1 + 0.2f, dep);
  mb_paint(0xFF2A2018, L_WOOD); fq(f, c - hw - 0.01f, c + hw + 0.01f, 0, y1 + 0.21f, -dep - 0.004f); /* futryna za skrzydłem: bez szpar */
  drzwi(f, c - hw + 0.02f, c + hw - 0.02f, 0.06f, y1, -dep, H32((int)(f->ox * 3), (int)(f->oz * 3 + c * 5), 9) % 3 ? 0xFFFFFFFF : 0xFFB8D0B8, 0);
  mb_paint(0xFFFFDCA0, L_STAINED); P_.emis = 0.3f; P_.flags = VF_NIGHT;
  fquv(f, c - hw + 0.02f, c + hw - 0.02f, y1 + 0.02f, y1 + 0.18f, -dep, 0, 0.7f, 1, 0.95f);
  mb_paint(l->tc, l->trim); /* portal */
  fb(f, c - hw - 0.1f, c - hw, 0, y1 + 0.22f, 0, 0.06f); fb(f, c + hw, c + hw + 0.1f, 0, y1 + 0.22f, 0, 0.06f);
  fb(f, c - hw - 0.16f, c + hw + 0.16f, y1 + 0.22f, y1 + 0.34f, 0, 0.16f);
  mb_paint(0xFFC0B8AA, L_STONE);
  for (int k = 0; k < steps; k++) fb(f, c - hw - 0.12f, c + hw + 0.12f, 0, 0.055f * (steps - k) + 0.05f, 0, 0.14f + k * 0.13f);
  mb_paint(0xFFC8A040, L_BRASS); fb(f, c + hw - 0.09f, c + hw - 0.06f, 0.5f, 0.56f, -dep, -dep + 0.03f);
  if (lamp) {
    V3 p = fp(f, c, y1 + 0.42f, 0.0f);
    model_add(O, MD_SCONCE, p.x, p.y, p.z, atan2f(f->nx, f->nz), 1.0f, 0);
    p = fp(f, c, y1 + 0.35f, 0.3f);
    addlight(p.x, p.y, p.z, 1.7f, 1.25f, 0.75f, 3.0f, 5);
  }
}
/* podział parteru handlowego na lokale */
typedef struct { float a, b, door; int sign, story; } Unit;
static int shop_units(const CBld *b, const Face *f, float n, Unit *u) {
  uint32_t h = H32(b->seed, b->z, 41);
  float dt = door_tile(f, n);
  int k = (int)(n / 4.4f + 0.5f);
  if (k < 1) k = 1;
  if (k > 6) k = 6;
  static const signed char EXTRA[14] = {0, 1, 2, 4, 5, 6, 7, 11, 12, 21, 22, 23, 24, 25};
  for (int i = 0; i < k; i++) {
    u[i].a = n * i / k; u[i].b = n * (i + 1) / k;
    u[i].sign = i == 0 && b->sign >= 0 ? b->sign : EXTRA[(h >> (i * 4)) % 14];
    if (i && u[i].sign == u[i - 1].sign) for (int q = 0; q < 14; q++) if (EXTRA[q] == u[i].sign) { u[i].sign = EXTRA[(q + 5) % 14]; break; } /* sąsiedzi nie prowadzą tego samego */
    float w = u[i].b - u[i].a;
    u[i].door = u[i].a + w * ((h >> (i + 9)) % 3 == 0 ? 0.5f : (h >> (i + 9)) % 3 == 1 ? 0.24f : 0.76f);
    u[i].story = 0;
    if (dt >= u[i].a && dt < u[i].b) {
      u[i].door = CLAMP(dt, u[i].a + 0.45f, u[i].b - 0.45f); u[i].story = 1;
      if (b->sign >= 0 && u[0].sign == b->sign) { int t = u[i].sign; u[i].sign = b->sign; if (i) u[0].sign = t == b->sign ? 12 : t; }
    }
    /* drzwi na wprost otwartego kafla */
    if (tile_kind(front_tile(f, u[i].door, 0.5f)) != K_FLOOR) u[i].door = u[i].a + w * 0.5f;
  }
  return k;
}
/* rodzaj wystawy wg szyldu (16 wystaw w warstwach od L_SHOPWIN): każda branża ma swoją witrynę */
enum { WIN_KONFEKCJA, WIN_DELIKATESY, WIN_BUTELKI, WIN_LOMBARD, WIN_KWIATY, WIN_KSIAZKI, WIN_JUBILER, WIN_NARZEDZIA,
       WIN_PIEKARNIA, WIN_SZEWC, WIN_MUZYKA, WIN_FRYZJER, WIN_PRALNIA, WIN_TRAFIKA, WIN_HERBATA, WIN_JADALNIA };
static int win_kind(int sign, int seed) {
  static const signed char K[32] = {WIN_PIEKARNIA, WIN_DELIKATESY, WIN_FRYZJER, WIN_LOMBARD, WIN_NARZEDZIA, WIN_PRALNIA, WIN_TRAFIKA, WIN_BUTELKI,
    WIN_JADALNIA, WIN_BUTELKI, WIN_JADALNIA, WIN_KONFEKCJA, WIN_DELIKATESY, WIN_HERBATA, WIN_HERBATA, WIN_NARZEDZIA,
    WIN_LOMBARD, WIN_LOMBARD, WIN_NARZEDZIA, WIN_JADALNIA, WIN_JADALNIA, WIN_KWIATY, WIN_KSIAZKI, WIN_JUBILER,
    WIN_SZEWC, WIN_MUZYKA, WIN_KSIAZKI, WIN_LOMBARD, WIN_BUTELKI, WIN_LOMBARD, WIN_NARZEDZIA, WIN_BUTELKI};
  return sign >= 0 && sign < 32 ? K[sign] : seed & 15;
}
static void shopwin(const Face *f, float s0, float s1, float y0, float y1, float d, int kind) {
  int n = (int)((s1 - s0) / (y1 - y0) + 0.5f);
  if (n < 1) n = 1;
  float w = (s1 - s0) / n;
  mb_paint(0xFFFFFFFF, L_SHOPWIN + kind); P_.emis = 0.34f; P_.flags = VF_NIGHT;
  for (int i = 0; i < n; i++) fquv(f, s0 + w * i, s0 + w * (i + 1), y0, y1, d, i & 1 ? 1 : 0, 0, i & 1 ? 0 : 1, 1);
}
static void storefront(const Face *f, const Look *l, const Unit *u, float H, int seed) {
  uint32_t h = H32(seed, (int)(u->a * 7), 43);
  static const uint32_t FR[6] = {0xFF2E4A3A, 0xFF5A2420, 0xFF2A3A5A, 0xFF4A3420, 0xFF22252A, 0xFF6A5A3A};
  uint32_t fr = FR[h % 6];
  const float p = 0.14f, bk = 0.24f, gt = 1.02f, tr = 1.18f, dh = 0.27f, rec = 0.3f, dep = 0.06f;
  float a = u->a + p, b = u->b - p, d0 = u->door - dh, d1 = u->door + dh;
  /* pilastry na krawędziach lokalu */
  mb_paint(l->tc, l->trim); P_.uvs = 0.7f;
  fb(f, u->a, u->a + p, 0, tr + 0.04f, -0.05f, 0.05f); fb(f, u->b - p, u->b, 0, tr + 0.04f, -0.05f, 0.05f);
  /* witryny po obu stronach wejścia */
  for (int q = 0; q < 2; q++) {
    float s0 = q ? d1 : a, s1 = q ? b : d0;
    if (s1 - s0 < 0.12f) { mb_paint(fr, L_PAINT); if (s1 > s0) fq(f, s0, s1, 0, tr, 0); continue; }
    mb_paint(fr, L_PAINT); /* cokół z płycinami */
    fq(f, s0, s1, 0, bk, 0);
    int np = (int)((s1 - s0) / 0.55f) + 1;
    for (int k = 0; k < np; k++) { float w = (s1 - s0) / np; fb(f, s0 + k * w + 0.05f, s0 + (k + 1) * w - 0.05f, 0.05f, bk - 0.05f, 0, 0.018f); }
    fb(f, s0, s1, bk, bk + 0.04f, -dep, 0.03f);
    shopwin(f, s0, s1, bk + 0.04f, gt, -dep, win_kind(u->sign, (int)(s0 * 7)));
    mb_paint(0xFFFFE8C0, L_PRISM); P_.emis = 0.24f; P_.flags = VF_NIGHT | VF_WINDOWS; /* luksfery nad witryną */
    fquv(f, s0, s1, gt + 0.04f, tr, -dep, 0, 0, floorf((s1 - s0) * 17) / 8, 0.25f);
    mb_paint(fr, L_PAINT);
    fb(f, s0, s1, gt, gt + 0.04f, -dep, 0.015f);
    fb(f, s0, s0 + 0.045f, bk, tr, -dep, 0.012f); fb(f, s1 - 0.045f, s1, bk, tr, -dep, 0.012f);
  }
  /* wejście cofnięte, posadzka w szachownicę */
  mb_paint(fr, L_PAINT);
  mb_quad_world(O, fp(f, d0, 0, 0), fp(f, d0 + 0.04f, 0, -rec), fp(f, d0 + 0.04f, tr, -rec), fp(f, d0, tr, 0));
  mb_quad_world(O, fp(f, d1 - 0.04f, 0, -rec), fp(f, d1, 0, 0), fp(f, d1, tr, 0), fp(f, d1 - 0.04f, tr, -rec));
  mb_quad_world(O, fp(f, d0, tr, 0), fp(f, d0, tr, -rec), fp(f, d1, tr, -rec), fp(f, d1, tr, 0));
  mb_paint(0xFFFFFFFF, L_CHECKER); P_.uvs = 1.6f;
  mb_quad_world(O, fp(f, d0, 0.065f, 0.02f), fp(f, d1, 0.065f, 0.02f), fp(f, d1, 0.065f, -rec), fp(f, d0, 0.065f, -rec));
  mb_paint(0xFF2A2018, L_WOOD); fq(f, d0 + 0.02f, d1 - 0.02f, 0, tr + 0.01f, -rec); /* futryna */
  drzwi(f, d0 + 0.05f, d1 - 0.05f, 0.065f, 1.06f, -rec + 0.004f, 0xFFE8E0D0, 0);
  mb_paint(0xFFFFE0A8, L_WINDOW); P_.emis = 0.25f; P_.flags = VF_NIGHT; fquv(f, d0 + 0.05f, d1 - 0.05f, 1.07f, tr, -rec + 0.004f, 0, 0, 2, 0.5f);
  mb_paint(0xFFC8A040, L_BRASS); fb(f, d1 - 0.13f, d1 - 0.1f, 0.48f, 0.6f, -rec, -rec + 0.04f);
  /* szyld na całą szerokość lokalu */
  float sy0 = tr + 0.05f, sy1 = fminf(H - 0.02f, sy0 + 0.3f), w = u->b - u->a;
  mb_paint(l->tc, l->trim); P_.uvs = 0.7f; fq(f, u->a, u->b, tr, sy1 + 0.045f, 0); /* mur za szyldem */
  mb_paint(fr, L_PAINT);
  fb(f, u->a + 0.03f, u->b - 0.03f, sy0 - 0.03f, sy1, 0, 0.07f);
  fb(f, u->a, u->b, sy1, sy1 + 0.045f, 0, 0.13f);
  sign_quad(f, (u->a + u->b) * 0.5f, fminf(w - 0.3f, 1.55f), sy0, sy1 - 0.02f, 0.074f, u->sign);
  if (w > 3.4f) { mb_paint(0xFFC8A860, L_BRASS); for (int q = -1; q <= 1; q += 2) { float c = (u->a + u->b) * 0.5f + q * (0.8f + (w - 1.9f) * 0.25f); fb(f, c - (w - 1.9f) * 0.2f, c + (w - 1.9f) * 0.2f, (sy0 + sy1) * 0.5f - 0.012f, (sy0 + sy1) * 0.5f + 0.012f, 0.07f, 0.08f); } }
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
  if (sy1 + 0.045f < H) fq(f, u->a, u->b, sy1 + 0.04f, H, 0);
  /* markiza */
  if (h % 5 < 2 && w > 2) {
    static const uint32_t AC[4] = {0xFFFFFFFF, 0xFFB8E0B8, 0xFFB8C8F0, 0xFFF0D8A0};
    mb_paint(AC[(h >> 5) % 4], L_AWNING); P_.flags = VF_ALPHATEST;
    float uu = (u->b - u->a) * 0.9f;
    mb_quad(O, fp(f, u->a + 0.06f, 0.98f, 0.72f), fp(f, u->b - 0.06f, 0.98f, 0.72f), fp(f, u->b - 0.06f, tr + 0.03f, 0.08f), fp(f, u->a + 0.06f, tr + 0.03f, 0.08f), 0, 0, uu, 1);
    /* od spodu i po bokach to też płótno: w cieniu, z prześwitującymi pasami */
    mb_paint((AC[(h >> 5) % 4] & 0xFEFEFE) >> 1 | 0xFF282420, L_AWNING); P_.flags = VF_ALPHATEST;
    mb_quad(O, fp(f, u->b - 0.06f, 0.972f, 0.715f), fp(f, u->a + 0.06f, 0.972f, 0.715f), fp(f, u->a + 0.06f, tr + 0.018f, 0.08f), fp(f, u->b - 0.06f, tr + 0.018f, 0.08f), uu, 0, 0, 1);
    for (int q = 0; q < 4; q++) { float s = q & 2 ? u->b - 0.062f : u->a + 0.062f, s2 = s + ((q & 1) ? 0.003f : -0.003f); V3 lo = fp(f, s2, 1.0f, 0.70f), hi = fp(f, s2, tr + 0.02f, 0.08f), in = fp(f, s2, 1.0f, 0.08f); int out = (q & 1) == 0; /* policzki */
      if (out) mb_quad(O, in, lo, hi, hi, 0, 0.2f, 0.4f, 0.9f); else mb_quad(O, lo, in, hi, hi, 0, 0.2f, 0.4f, 0.9f); }
    mb_paint(0xFF22252A, L_METAL);
    for (int q = 0; q < 2; q++) { float s = q ? u->b - 0.08f : u->a + 0.08f; mb_beam(O, fp(f, s, 1.0f, 0.02f), fp(f, s, 1.0f, 0.7f), 0.012f); }
  }
  V3 lp = fp(f, (u->a + u->b) * 0.5f, 0.85f, 0.7f);
  addlight(lp.x, lp.y, lp.z, 1.5f, 1.12f, 0.66f, 3.2f, 5);
}
static void neon_blade(const Face *f, float s, float y, int row) { /* neon na wysięgniku */
  static const float NC[8][3] = {{0.3f, 0.8f, 1.0f}, {1.0f, 0.25f, 0.35f}, {1.0f, 0.75f, 0.25f}, {0.4f, 1.0f, 0.55f}, {1.0f, 0.4f, 0.8f}, {1.0f, 0.3f, 0.2f}, {0.4f, 0.6f, 1.0f}, {1.0f, 0.8f, 0.35f}};
  mb_paint(0xFF1A1A1E, L_METAL);
  fb(f, s - 0.03f, s + 0.03f, y - 0.03f, y + 0.37f, 0.1f, 0.96f);
  mb_beam(O, fp(f, s, y + 0.6f, 0.0f), fp(f, s, y + 0.37f, 0.75f), 0.012f);
  mb_paint(0xFFFFFFFF, L_NEON); P_.emis = 1.0f; P_.flags = VF_NIGHT;
  mb_quad(O, fp(f, s + 0.034f, y, 0.94f), fp(f, s + 0.034f, y, 0.12f), fp(f, s + 0.034f, y + 0.34f, 0.12f), fp(f, s + 0.034f, y + 0.34f, 0.94f), 0, row / 8.0f, 1, (row + 1) / 8.0f);
  mb_quad(O, fp(f, s - 0.034f, y, 0.12f), fp(f, s - 0.034f, y, 0.94f), fp(f, s - 0.034f, y + 0.34f, 0.94f), fp(f, s - 0.034f, y + 0.34f, 0.12f), 0, row / 8.0f, 1, (row + 1) / 8.0f);
  V3 p = fp(f, s, y + 0.17f, 0.6f);
  addlight(p.x, p.y, p.z, NC[row][0] * 2.0f, NC[row][1] * 2.0f, NC[row][2] * 2.0f, 3.6f, 1);
}
/* wykusz trójboczny na piętrach y0..y1 */
static void oriel(const Face *f, const Look *l, float c, float y0, float y1, int seed) {
  const float W = 0.75f, D = 0.38f, w = 0.45f;
  V3 P[4] = {fp(f, c - W, 0, 0), fp(f, c - w, 0, D), fp(f, c + w, 0, D), fp(f, c + W, 0, 0)};
  for (int k = 0; k < 3; k++) {
    V3 a = P[k], b = P[k + 1];
    float len = sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
    Face q = {a.x, a.z, (b.x - a.x) / len, (b.z - a.z) / len, 0, 0};
    q.nx = -q.uz; q.nz = q.ux;
    if (q.nx * f->nx + q.nz * f->nz < 0) { q.nx = -q.nx; q.nz = -q.nz; }
    for (float y = y0; y < y1 - 0.1f; y += FL) {
      mb_paint(l->tc, l->trim); P_.uvs = 0.7f; fq(&q, 0, len, y, y + FL, 0);
      mb_paint(l->tc, l->trim); fb_(&q, 0, len, y, y + 0.08f, 0, 0.03f, 28);
      okno(&q, l, len * 0.16f, len * 0.84f, y + 0.36f, y + 1.24f, 0.008f, 1, H32(seed + k, (int)(y * 3), 29), 40, 0);
    }
  }
  mb_paint(l->tc, l->trim);
  for (int e = 0; e < 2; e++) { float y = e ? y1 : y0; V3 a = P[0], b = P[1], d = P[2], g = P[3]; a.y = b.y = d.y = g.y = y; mb_quad_world(O, a, b, d, g); }
}
static void ghost_sign(const Face *f, float s0, float s1, float y0, float y1, uint32_t h) {
  int k = h % 8;
  mb_paint(0xFFE8E0D8, L_GHOST); P_.flags = VF_ALPHATEST;
  fquv(f, s0, s1, y0, y1, 0.012f, (k & 1) * 0.5f, (k >> 1) * 0.25f, (k & 1) * 0.5f + 0.5f, (k >> 1) * 0.25f + 0.25f);
}
/* billboard na dachu: rusztowanie z plakatem albo neonem */
static void roof_sign(const Face *f, float n, float h, uint32_t r) {
  float c = n * 0.5f, w = fminf(1.5f, n * 0.4f), d = -0.5f;
  mb_paint(0xFF2A2C30, L_METAL);
  for (int k = -1; k <= 1; k++) { fb(f, c + k * w * 0.8f - 0.025f, c + k * w * 0.8f + 0.025f, h - 0.2f, h + 1.7f, d - 0.06f, d); mb_beam(O, fp(f, c + k * w * 0.8f, h - 0.2f, d - 0.9f), fp(f, c + k * w * 0.8f, h + 1.2f, d - 0.05f), 0.02f); }
  if (r & 1) {
    int row = (r >> 3) % 8;
    mb_paint(0xFF1A1A1E, L_METAL); fb(f, c - w, c + w, h + 0.45f, h + 1.65f, d, d + 0.05f);
    mb_paint(0xFFFFFFFF, L_NEON); P_.emis = 1; P_.flags = VF_NIGHT; fquv(f, c - w + 0.08f, c + w - 0.08f, h + 0.68f, h + 1.42f, d + 0.056f, 0, row / 8.0f, 1, (row + 1) / 8.0f);
    V3 p = fp(f, c, h + 1.0f, 0.4f); addlight(p.x, p.y, p.z, 2.2f, 1.2f, 1.0f, 5, 1);
  } else {
    mb_paint(0xFF3A2A1E, L_WOOD); fb(f, c - w, c + w, h + 0.42f, h + 1.66f, d, d + 0.04f);
    mb_paint(0xFFFFFFFF, L_POSTER1 + (int)(r >> 3) % 3); fquv(f, c - w + 0.06f, c + w - 0.06f, h + 0.48f, h + 1.6f, d + 0.046f, 0, 0, 1, 1);
    V3 p = fp(f, c, h + 1.2f, 0.3f); addlight(p.x, p.y, p.z, 2.0f, 1.7f, 1.2f, 3, 5);
  }
}

/* ---------------------------------------------------------------- dachy spadziste */
static void hip_roof(float x0, float z0, float x1, float z1, float y, float rise, int layer, uint32_t col, float over) {
  x0 -= over; z0 -= over; x1 += over; z1 += over;
  float w = x1 - x0, d = z1 - z0;
  V3 a = v3(x0, y, z0), b = v3(x0, y, z1), c = v3(x1, y, z1), e = v3(x1, y, z0), r0, r1;
  float m = fminf(w, d) * 0.5f;
  if (w >= d) { r0 = v3(x0 + m, y + rise, (z0 + z1) / 2); r1 = v3(x1 - m, y + rise, (z0 + z1) / 2); }
  else { r0 = v3((x0 + x1) / 2, y + rise, z0 + m); r1 = v3((x0 + x1) / 2, y + rise, z1 - m); }
  mb_paint(col, layer); P_.uvs = 0.8f;
  if (w >= d) { mb_quad_world(O, b, c, r1, r0); mb_quad_world(O, e, a, r0, r1); mb_quad_world(O, a, b, r0, r0); mb_quad_world(O, c, e, r1, r1); }
  else { mb_quad_world(O, a, b, r1, r0); mb_quad_world(O, c, e, r0, r1); mb_quad_world(O, e, a, r0, r0); mb_quad_world(O, b, c, r1, r1); }
  mb_paint(0xFFE8E0D0, L_WOOD_LIGHT);
  mb_box_faces(O, v3(x0, y - 0.08f, z0), v3(x1, y, z1), 63 & ~8);
}
static void gable_roof(float x0, float z0, float x1, float z1, float y, float rise, int alongX, int layer, uint32_t col, int wall, uint32_t wc, float over) {
  mb_paint(col, layer); P_.uvs = 0.8f;
  if (alongX) {
    float zm = (z0 + z1) / 2, k = rise / (zm - z0), o = over;
    mb_quad_world(O, v3(x0 - o, y - k * o, z1 + o), v3(x1 + o, y - k * o, z1 + o), v3(x1 + o, y + rise, zm), v3(x0 - o, y + rise, zm));
    mb_quad_world(O, v3(x1 + o, y - k * o, z0 - o), v3(x0 - o, y - k * o, z0 - o), v3(x0 - o, y + rise, zm), v3(x1 + o, y + rise, zm));
    mb_paint(wc, wall); P_.uvs = 0.8f;
    mb_quad_world(O, v3(x0, y, z0), v3(x0, y, z1), v3(x0, y + rise, zm), v3(x0, y + rise, zm)); mb_quad_world(O, v3(x1, y, z1), v3(x1, y, z0), v3(x1, y + rise, zm), v3(x1, y + rise, zm));
  } else {
    float xm = (x0 + x1) / 2, k = rise / (xm - x0), o = over;
    mb_quad_world(O, v3(x0 - o, y - k * o, z0 - o), v3(x0 - o, y - k * o, z1 + o), v3(xm, y + rise, z1 + o), v3(xm, y + rise, z0 - o));
    mb_quad_world(O, v3(x1 + o, y - k * o, z1 + o), v3(x1 + o, y - k * o, z0 - o), v3(xm, y + rise, z0 - o), v3(xm, y + rise, z1 + o));
    mb_paint(wc, wall); P_.uvs = 0.8f;
    mb_quad_world(O, v3(x1, y, z0), v3(x0, y, z0), v3(xm, y + rise, z0), v3(xm, y + rise, z0)); mb_quad_world(O, v3(x0, y, z1), v3(x1, y, z1), v3(xm, y + rise, z1), v3(xm, y + rise, z1));
  }
}
static void chimney_stack(float x, float z, float y, float h) {
  mb_paint(0xFFE8D0C0, L_BRICK_DARK); P_.uvs = 1.2f; mb_box_faces(O, v3(x - 0.18f, y - 0.6f, z - 0.18f), v3(x + 0.18f, y + h, z + 0.18f), 63 & ~4);
  mb_paint(0xFFC0B8A8, L_STONE); mb_box(O, v3(x - 0.23f, y + h, z - 0.23f), v3(x + 0.23f, y + h + 0.07f, z + 0.23f));
}

/* ---------------------------------------------------------------- ściany boczne i tylne: zwykły mur, rzadkie okna */
static void plain_side(const CBld *b, const Look *l, const Face *f, float n, float H, int street, uint32_t h) {
  int in = (int)n;
  for (int s = 0; s < in;) {
    float nh = neigh(f, s);
    int e = s + 1;
    while (e < in && fabsf(neigh(f, e) - nh) < 0.01f) e++;
    if (nh < H - 0.01f) {
      float y = nh > 0 ? nh - 0.25f : 0;
      mb_paint(l->sc, l->side); P_.uvs = l->suvs;
      if (street || (nh <= 0 && e - s >= 3 && tile_kind(front_tile(f, s + 1.5f, 1.5f)) != K_BLOCK)) {
        /* wolnostojąca: okna co piętro, parter ślepy od podwórza */
        for (float q = 0; q < H - 0.3f; q += FL) {
          float fh = q + FL > H - 0.3f ? H - q : FL;
          Look sl = *l;
          if (!street) { sl.bay = 1.9f; sl.ww = 0.3f; sl.arch = 0; }
          if (q < 0.1f && !street) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(f, s, e, 0, fh, 0); }
          else floor_row(f, &sl, s, e, q, fh, street && q < 3, 1, b->seed + (int)(f->nx * 5 + f->nz * 9) + s, 26);
        }
      } else fq(f, s, e, y, H, 0);
      /* duża ślepa ściana nad niższym sąsiadem: malowana reklama */
      if (!street && e - s >= 4 && H - y > 2.6f && h % 5 < 2) { float w = fminf(4.4f, e - s - 0.6f), c = (s + e) * 0.5f, yt = H - 0.7f; ghost_sign(f, c - w / 2, c + w / 2, yt - w * 0.42f, yt, h >> 4); }
      mb_paint(0xFF9A9488, L_STONE); fb_(f, s, e, H - 0.05f, H + 0.02f, -0.16f, 0.03f, 24);
    }
    s = e;
  }
}
static void sides(const CBld *b, const Look *l, float H, int skipFront) {
  for (int k = 0; k < 4; k++) {
    if (skipFront && k == b->front) continue;
    Face f; float n;
    side_face(b, k, &f, &n);
    uint32_t h = H32(b->seed, k, 47);
    int st = street_side(&f, n);
    plain_side(b, l, &f, n, H, st, h);
    if (!st && b->floors >= 3 && b->style != S_CIVIC && h % 3 == 0 && n >= 4 && neigh(&f, 1) <= 0 && neigh(&f, 2) <= 0) fire_escape(&f, 1.0f, H);
  }
}
static void roof_clutter(const CBld *b, float H) {
  uint32_t h = H32(b->seed, 3, 53);
  float y = H - 0.22f;
  float cx = b->x + b->w * (0.3f + (h & 3) * 0.13f), cz = b->z + b->d * (0.3f + (h >> 2 & 3) * 0.13f);
  if (b->w * b->d > 24) { mb_paint(0xFFD8C8B8, L_BRICK_DARK); P_.uvs = 0.8f; mb_box_faces(O, v3(cx - 0.6f, y, cz - 0.5f), v3(cx + 0.6f, y + 0.95f, cz + 0.5f), 63 & ~4); door_paint(0xFF4A4038); mb_quad(O, v3(cx - 0.2f, y, cz + 0.51f), v3(cx + 0.2f, y, cz + 0.51f), v3(cx + 0.2f, y + 0.8f, cz + 0.51f), v3(cx - 0.2f, y + 0.8f, cz + 0.51f), 0, 0, 1, 1); }
  chimney_stack(b->x + 0.5f, b->z + b->d * 0.7f, y, 0.9f);
  if (h % 4 == 0 && b->floors >= 3 && b->w >= 5) model_add(O, MD_TANK, b->x + b->w - 1.4f, y, b->z + b->d - 1.5f, 0, 1.25f, 0);
  mb_paint(0xFF6A6E70, L_METAL);
  for (int k = 0; k < 2; k++) { float vx = b->x + 1 + (h >> (6 + k * 3) & 7) / 8.0f * (b->w - 2), vz = b->z + 1 + (h >> (12 + k * 3) & 7) / 8.0f * (b->d - 2); mb_cyl(O, v3(vx, y, vz), 0.07f, 0.07f, 0.4f, 7, 0); mb_cyl(O, v3(vx, y + 0.4f, vz), 0.14f, 0.02f, 0.1f, 7, 0); }
}
static void columns(const Face *f, float a, float b, int n, float y0, float y1, float d, float r, uint32_t col) {
  for (int i = 0; i < n; i++) {
    float s = n > 1 ? a + (b - a) * i / (n - 1) : (a + b) / 2;
    V3 p = fp(f, s, y0, d);
    mb_paint(col, L_STONE); P_.uvs = 0.6f;
    mb_cyl(O, v3(p.x, y0 + 0.1f, p.z), r, r * 0.84f, y1 - y0 - 0.24f, 10, 0);
    mb_box(O, v3(p.x - r * 1.35f, y0, p.z - r * 1.35f), v3(p.x + r * 1.35f, y0 + 0.1f, p.z + r * 1.35f));
    mb_box(O, v3(p.x - r * 1.3f, y1 - 0.14f, p.z - r * 1.3f), v3(p.x + r * 1.3f, y1, p.z + r * 1.3f));
  }
}
static void flagpole(float x, float y, float z, float h) {
  mb_paint(0xFFD8DAD6, L_CHROME); mb_cyl(O, v3(x, y, z), 0.035f, 0.02f, h, 6, 0);
  for (int k = 0; k < 7; k++) { mb_paint(k & 1 ? 0xFFF0ECE4 : 0xFFA83030, L_CLOTH); mb_quad_world(O, v3(x + 0.03f, y + h - 0.62f + k * 0.08f, z), v3(x + 1.0f, y + h - 0.66f + k * 0.08f, z + 0.08f), v3(x + 1.0f, y + h - 0.58f + k * 0.08f, z + 0.08f), v3(x + 0.03f, y + h - 0.54f + k * 0.08f, z)); }
  mb_paint(0xFF2A3A6A, L_CLOTH); mb_quad_world(O, v3(x + 0.02f, y + h - 0.36f, z + 0.01f), v3(x + 0.42f, y + h - 0.37f, z + 0.045f), v3(x + 0.42f, y + h - 0.05f, z + 0.045f), v3(x + 0.02f, y + h - 0.06f, z + 0.01f));
}
/* parter z lokalami handlowymi */
static void ground_shops(const CBld *b, const Look *l, const Face *f, float n, float H) {
  Unit u[6];
  int k = shop_units(b, f, n, u);
  for (int i = 0; i < k; i++) storefront(f, l, &u[i], H, b->seed + i);
  if (H32(b->seed, 5, 59) % 5 < 2) neon_blade(f, u[0].a + 0.25f, 1.75f, (int)(H32(b->seed, 6, 59) % 8));
}

/* ---------------------------------------------------------------- style */
static void style_rowhouse(const CBld *b, const Look *l, float H) { /* kamienica i dom handlowy */
  Face f; float n;
  side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61);
  float dt = door_tile(&f, n);
  if (b->style == S_COMMERCIAL) ground_shops(b, l, &f, n, FL);
  else {
    float c = dt >= 0 ? dt : n * 0.5f;
    Look gl = *l;
    gl.wc = 0xFFE4DCCE; gl.wall = L_STONE; gl.uvs = 0.6f; /* kamienny parter */
    float a = CLAMP(c - 0.62f, 0, n), e = CLAMP(c + 0.62f, 0, n);
    if (a > 0.5f) floor_row(&f, &gl, 0, a, 0, FL, 1, 0, b->seed, 34); else { mb_paint(gl.wc, gl.wall); P_.uvs = gl.uvs; if (a > 0) fq(&f, 0, a, 0, FL, 0); }
    if (n - e > 0.5f) floor_row(&f, &gl, e, n, 0, FL, 1, 0, b->seed + 50, 34); else { mb_paint(gl.wc, gl.wall); P_.uvs = gl.uvs; if (n > e) fq(&f, e, n, 0, FL, 0); }
    house_door(&f, &gl, c, FL, 3, 1, a, e);
    mb_paint(l->tc, l->trim); fb_(&f, 0, n, FL - 0.09f, FL, 0, 0.06f, 28);
  }
  for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, y < 4.6f, 0, b->seed + (int)(y * 3), 34);
  if (n >= 4 && b->floors >= 3 && h % 10 < 3) { oriel(&f, l, n * (h & 16 ? 0.28f : 0.72f), FL, FL * b->floors, b->seed); }
  else if (b->floors >= 3 && h % 10 < 6) fire_escape(&f, CLAMP(n * 0.5f - 0.75f, 0, n), H);
  cornice(&f, l, n, H, 1);
  if (h % 9 == 0 && n >= 4) roof_sign(&f, n, H, h >> 5);
}
static void style_twoflat(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61);
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : (h & 1 ? 0.8f : n - 0.8f);
  float a = CLAMP(c - 0.55f, 0, n), e = CLAMP(c + 0.55f, 0, n);
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
  if (a > 0) floor_row(&f, l, 0, a, 0, FL, 1, 0, b->seed, 36);
  if (e < n) floor_row(&f, l, e, n, 0, FL, 1, 0, b->seed + 9, 36);
  house_door(&f, l, c, FL, 4, 1, a, e);
  for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 1, 0, b->seed + (int)(y * 3), 36);
  if (n >= 4) oriel(&f, l, c < n * 0.5f ? n * 0.68f : n * 0.32f, 0.3f, 0.3f + FL * 2 - 0.35f, b->seed);
  cornice(&f, l, n, H, 1);
}
static void style_bungalow(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61);
  /* ganek z ceglanymi filarami wcięty w bryłę domu */
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  Face in = f; in.ox -= f.nx * 1.0f; in.oz -= f.nz * 1.0f;
  float a = CLAMP(c - 0.5f, 0, n), e = CLAMP(c + 0.5f, 0, n);
  if (a > 0.6f) floor_row(&in, l, 0, a, 0, H, 1, 0, b->seed, 50); else { mb_paint(l->wc, l->wall); if (a > 0) fq(&in, 0, a, 0, H, 0); }
  if (n - e > 0.6f) floor_row(&in, l, e, n, 0, H, 1, 0, b->seed + 5, 50); else { mb_paint(l->wc, l->wall); if (e < n) fq(&in, e, n, 0, H, 0); }
  house_door(&in, l, c, H, 1, 1, a, e);
  mb_paint(0xFFB8A890, L_WOODFLOOR); mb_quad_world(O, fp(&f, 0, 0.16f, 0), fp(&f, n, 0.16f, 0), fp(&f, n, 0.16f, -1), fp(&f, 0, 0.16f, -1));
  mb_paint(l->wc, l->wall); P_.uvs = 0.8f; fq(&f, 0, n, 0, 0.16f, 0);
  for (int k = 0; k < 2; k++) { float s = k ? n - 0.3f : 0.0f; mb_paint(l->wc, l->wall); fb(&f, s, s + 0.3f, 0, 0.75f, -0.3f, 0); mb_paint(0xFFF0E8D8, L_WOOD_LIGHT); fb(&f, s + 0.07f, s + 0.23f, 0.75f, H, -0.23f, -0.07f); }
  mb_paint(l->wc, l->wall); fb(&f, 0.3f, c - 0.5f, 0.16f, 0.55f, -0.12f, 0); fb(&f, c + 0.5f, n - 0.3f, 0.16f, 0.55f, -0.12f, 0);
  mb_paint(0xFFC0B8AA, L_STONE); fb(&f, c - 0.45f, c + 0.45f, 0, 0.11f, 0, 0.25f);
  /* boki i tył */
  for (int k = 0; k < 4; k++) if (k != b->front) { Face s; float m; side_face(b, k, &s, &m); floor_row(&s, l, 0, m, 0, H, 1, 0, b->seed + k * 7, 40); }
  static const uint32_t RC[4] = {0xFFE8D0C0, 0xFFC0D0C0, 0xFFD0C8C8, 0xFFF0D0B0};
  hip_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, 1.15f, L_SHINGLE, RC[h % 4], 0.22f);
  /* lukarna od frontu */
  { Face q = f; q.ox -= f.nx * 0.9f; q.oz -= f.nz * 0.9f; float m = n * 0.5f; mb_paint(0xFFE8E0D0, L_SIDING); fb(&q, m - 0.55f, m + 0.55f, H + 0.2f, H + 0.85f, -1.0f, 0); okno(&q, l, m - 0.38f, m + 0.38f, H + 0.42f, H + 0.78f, 0.01f, 3, h, 50, 0); mb_paint(RC[h % 4], L_SHINGLE); fb(&q, m - 0.7f, m + 0.7f, H + 0.85f, H + 0.95f, -1.0f, 0.14f); }
  chimney_stack(b->x + b->w * 0.75f, b->z + b->d * 0.6f, H + 0.6f, 0.6f);
}
static void style_office(const CBld *b, const Look *l, float H) { /* szkoła chicagowska: filary, szerokie okna, mocny gzyms */
  for (int k = 0; k < 4; k++) {
    Face f; float n;
    side_face(b, k, &f, &n);
    int st = k == b->front || street_side(&f, n);
    if (!st) { plain_side(b, l, &f, n, H, 0, H32(b->seed, k, 47)); if (H32(b->seed, k, 48) % 2 == 0 && neigh(&f, 1) <= 0 && n >= 4) fire_escape(&f, 1, H); continue; }
    if (k == b->front || n < 3) {
      if (b->sign >= 0 && b->style == S_OFFICE && k == b->front) ground_shops(b, l, &f, n, FL);
      else { /* hol wejściowy pod metalowym daszkiem */
        float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f, a = CLAMP(c - 0.9f, 0, n), e = CLAMP(c + 0.9f, 0, n);
        Look g = *l; g.wall = L_STONE; g.wc = 0xFFD8D0C4; g.uvs = 0.5f; g.bay = 1.8f; g.ww = 0.72f; g.wy = 0.25f; g.wh = 0.95f;
        if (a > 0.3f) floor_row(&f, &g, 0, a, 0, FL, 1, 0, b->seed, 70);
        if (n - e > 0.3f) floor_row(&f, &g, e, n, 0, FL, 1, 0, b->seed + 3, 70);
        mb_paint(0xFF4A3A28, L_MARBLE); P_.uvs = 0.5f; fq(&f, a, e, 1.2f, FL, 0); fq(&f, a, c - 0.6f, 0, 1.2f, 0); fq(&f, c + 0.6f, e, 0, 1.2f, 0);
        reveal(&f, c - 0.6f, c + 0.6f, 0, 1.2f, 0.3f);
        for (int q = -1; q <= 1; q++) { drzwi(&f, c + q * 0.4f - 0.19f, c + q * 0.4f + 0.19f, 0.06f, 1.12f, -0.29f, 0xFFE0D0B0, 0); }
        mb_paint(0xFFC8A860, L_BRASS); fb(&f, c - 0.62f, c + 0.62f, 1.12f, 1.2f, -0.3f, 0.02f);
        mb_paint(0xFF2A2C30, L_METAL); fb(&f, c - 1.0f, c + 1.0f, 1.26f, 1.36f, 0, 1.1f);
        mb_paint(0xFFC8A860, L_BRASS); fb(&f, c - 1.02f, c + 1.02f, 1.3f, 1.34f, 0, 1.12f);
        for (int q = -1; q <= 1; q += 2) mb_beam(O, fp(&f, c + q * 0.9f, 2.2f, 0), fp(&f, c + q * 0.9f, 1.36f, 0.95f), 0.012f);
        if (b->sign >= 0) sign_quad(&f, c, 1.7f, 1.4f, 1.75f, 0.03f, b->sign);
        V3 p = fp(&f, c, 1.15f, 0.7f); addlight(p.x, p.y, p.z, 2.4f, 1.8f, 1.1f, 4.0f, 0);
        if (b->style == S_HOTEL) neon_blade(&f, CLAMP(c + 1.4f, 0.2f, n - 0.2f), 2.6f, 2);
      }
    } else if (b->style == S_OFFICE) { Look g = *l; g.wy = 0.22f; g.wh = 1.0f; floor_row(&f, &g, 0, n, 0, FL, 1, 0, b->seed + k, 60); }
    else floor_row(&f, l, 0, n, 0, FL, 1, 0, b->seed + k, 60);
    mb_paint(l->tc, l->trim); P_.uvs = 0.6f; fb_(&f, 0, n, FL * 1.0f, FL + 0.12f, 0, 0.09f, 28);
    int top = b->floors;
    for (int q = 1; q < top; q++) floor_row(&f, l, 0, n, FL * q, q == top - 1 ? H - FL * q : FL, q < 3, 0, b->seed + q * 5 + k, 30);
    int nb = (int)(n / l->bay + 0.5f);
    if (nb < 1) nb = 1;
    if (b->style == S_OFFICE) { mb_paint(l->wc, l->wall); P_.uvs = l->uvs; for (int q = 0; q <= nb; q++) { float s = n * q / nb, w = 0.13f; fb_(&f, CLAMP(s - w, 0, n), CLAMP(s + w, 0, n), FL + 0.12f, H - 0.5f, 0, 0.09f, 19); } }
    if (top > 5) { mb_paint(l->tc, l->trim); fb_(&f, 0, n, FL * (top - 1) - 0.06f, FL * (top - 1) + 0.04f, 0, 0.1f, 28); }
    cornice(&f, l, n, H, 1);
  }
  parapet_roof(b, H);
  roof_clutter(b, H);
}
static void deco_tier(const CBld *b, const Look *l, float in, float y0, float y1, int base, int lodk) {
  float x0 = b->x + in, z0 = b->z + in, x1 = b->x + b->w - in, z1 = b->z + b->d - in;
  Face F[4] = {{x1, z0, -1, 0, 0, -1}, {x0, z1, 1, 0, 0, 1}, {x0, z0, 0, 1, -1, 0}, {x1, z1, 0, -1, 1, 0}};
  for (int k = 0; k < 4; k++) {
    float n = k < 2 ? x1 - x0 : z1 - z0;
    Face *f = &F[k];
    int nb = (int)(n / l->bay + 0.5f);
    if (nb < 1) nb = 1;
    float bw = n / nb, w = bw * l->ww;
    float yb = y0;
    if (base) { float nh = 1e9f; for (int s = 0; s < (int)n; s++) nh = fminf(nh, neigh(f, s)); if (nh > yb) yb = floorf(nh / FL) * FL; if (yb >= y1) continue; }
    mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(f, 0, n, yb, y1, 0);
    for (int i = 0; i < nb; i++) { /* pionowe pasy: szyby i ciemne podokienniki */
      float c = (i + 0.5f) * bw;
      mb_paint(0xFF6A6058, L_TERRACOTTA); P_.uvs = 0.8f; fq(f, c - w / 2, c + w / 2, yb + 0.1f, y1 - 0.35f, 0.006f);
      for (float y = yb; y < y1 - 0.6f; y += FL) { okno(f, l, c - w / 2, c + w / 2, y + l->wy, y + l->wy + l->wh, 0.012f, w > 1.0f ? 2 : 1, H32(b->seed + i, (int)(y * 2) + k * 77, 23), 30, 1); }
    }
    if (!lodk) { mb_paint(l->wc, l->wall); P_.uvs = l->uvs; for (int i = 0; i <= nb; i++) { float s = i * bw, q = i % 2 ? 0.08f : 0.13f; fb_(f, CLAMP(s - q, 0, n), CLAMP(s + q, 0, n), yb, y1 + (i % 2 ? 0.0f : 0.3f), 0, i % 2 ? 0.07f : 0.12f, 27); } }
    mb_paint(0xFFF0E8D8, L_TERRACOTTA); P_.uvs = 0.8f; fb_(f, 0, n, y1 - 0.3f, y1, 0, 0.05f, 28);
  }
  mb_paint(0xFFFFFFFF, L_ROOF); P_.uvs = 0.5f;
  mb_quad_world(O, v3(x0, y1, z0), v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0));
}
static void style_deco(const CBld *b, const Look *l, float H, int far) {
  float m = fminf(b->w, b->d), i1 = m > 7 ? 1.0f : 0.6f, i2 = m > 7 ? 2.2f : 1.2f;
  float y1 = floorf(b->floors * 0.5f) * FL, y2 = floorf(b->floors * 0.8f) * FL;
  if (!far) {
    Face f; float n;
    side_face(b, b->front, &f, &n);
    float g = FL * 1.5f; /* wysoki parter: portal i witryny */
    for (int k = 0; k < 4; k++) {
      side_face(b, k, &f, &n);
      if (k != b->front && !street_side(&f, n)) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(&f, 0, n, 0, g, 0); continue; }
      float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
      mb_paint(0xFF5A5450, L_MARBLE); P_.uvs = 0.5f; fq(&f, 0, n, 0, g, 0);
      int nb = (int)(n / 2);
      for (int q = 0; q < nb; q++) { float s = (q + 0.5f) * n / nb; if (k == b->front && fabsf(s - c) < 1.1f) continue; { static const signed char DT[8] = {WIN_KONFEKCJA, WIN_JUBILER, WIN_LOMBARD, WIN_SZEWC, WIN_KSIAZKI, WIN_KONFEKCJA, WIN_MUZYKA, WIN_KWIATY}; shopwin(&f, s - 0.72f, s + 0.72f, 0.25f, 1.35f, 0.01f, DT[(q * 3 + k * 5 + (b->seed & 7)) & 7]); } mb_paint(0xFFC8A860, L_BRASS); fb(&f, s - 0.76f, s + 0.76f, 1.35f, 1.42f, 0, 0.04f); }
      if (k == b->front) {
        mb_paint(0xFFE8E0D0, L_TERRACOTTA); fb(&f, c - 0.95f, c - 0.6f, 0, g + 0.5f, 0, 0.18f); fb(&f, c + 0.6f, c + 0.95f, 0, g + 0.5f, 0, 0.18f); fb(&f, c - 0.6f, c + 0.6f, 1.6f, g + 0.7f, 0, 0.12f);
        mb_paint(0xFFC8A860, L_BRASS); for (int q = 0; q < 5; q++) mb_quad_world(O, fp(&f, c + (q - 2) * 0.05f, 1.65f, 0.125f), fp(&f, c + (q - 2) * 0.05f + 0.03f, 1.65f, 0.125f), fp(&f, c + (q - 2) * 0.22f + 0.05f, g + 0.6f, 0.125f), fp(&f, c + (q - 2) * 0.22f - 0.02f, g + 0.6f, 0.125f));
        for (int q = -1; q <= 1; q++) { drzwi(&f, c + q * 0.38f - 0.18f, c + q * 0.38f + 0.18f, 0.06f, 1.2f, 0.015f, 0xFFE0C890, 0); }
        mb_paint(0xFFFFE0A0, L_STAINED); P_.emis = 0.4f; P_.flags = VF_NIGHT; fquv(&f, c - 0.58f, c + 0.58f, 1.22f, 1.58f, 0.015f, 0, 0.5f, 1, 0.8f);
        V3 p = fp(&f, c, 1.4f, 0.8f); addlight(p.x, p.y, p.z, 2.6f, 2.0f, 1.2f, 4.5f, 0);
      }
    }
    deco_tier(b, l, 0, g, y1, 1, 0);
  }
  deco_tier(b, l, i1, y1, y2, 0, far);
  deco_tier(b, l, i2, y2, H, 0, far);
  /* korona i iglica */
  float cx = b->x + b->w * 0.5f, cz = b->z + b->d * 0.5f, r = m * 0.5f - i2;
  for (int k = 0; k < 3; k++) { float q = r * (0.72f - k * 0.2f); mb_paint(l->wc, l->wall); P_.uvs = 0.5f; mb_box_faces(O, v3(cx - q, H + k * 0.9f, cz - q), v3(cx + q, H + (k + 1) * 0.9f, cz + q), 63 & ~4); if (k == 1) { mb_paint(0xFFFFD890, L_WHITE); P_.emis = 0.5f; P_.flags = VF_NIGHT; mb_box_faces(O, v3(cx - q - 0.02f, H + 1.15f, cz - q * 0.5f), v3(cx + q + 0.02f, H + 1.5f, cz + q * 0.5f), 3); mb_box_faces(O, v3(cx - q * 0.5f, H + 1.15f, cz - q - 0.02f), v3(cx + q * 0.5f, H + 1.5f, cz + q + 0.02f), 48); } }
  if (b->floors > 15) { mb_paint(0xFFB8BCC2, L_CHROME); mb_cyl(O, v3(cx, H + 2.7f, cz), 0.2f, 0.02f, 4.0f, 7, 0); if (!far) addlight(cx, H + 6.8f, cz, 3.0f, 0.15f, 0.08f, 1.0f, 4); }
}
static void arches_windows(const Face *f, const Look *l, float a, float b, int n, float y0, float y1, int seed) { /* wysokie okna łukowe */
  for (int i = 0; i < n; i++) {
    float bw = (b - a) / n, c = a + (i + 0.5f) * bw, w = bw * 0.27f;
    mb_paint(l->tc, l->trim); fb(f, c - w - 0.08f, c + w + 0.08f, y0 - 0.08f, y0, 0, 0.08f);
    enum { SG = 6 };
    for (int k = 0; k < SG; k++) {
      float t0 = PI_F * k / SG, t1 = PI_F * (k + 1) / SG;
      mb_paint(l->tc, l->trim);
      mb_quad_world(O, fp(f, c - cosf(t0) * w, y1 + sinf(t0) * w, 0.04f), fp(f, c - cosf(t1) * w, y1 + sinf(t1) * w, 0.04f), fp(f, c - cosf(t1) * (w + 0.1f), y1 + sinf(t1) * (w + 0.1f), 0.04f), fp(f, c - cosf(t0) * (w + 0.1f), y1 + sinf(t0) * (w + 0.1f), 0.04f));
      glass(H32(seed, i, 3), 50);
      mb_quad(O, fp(f, c, y1, 0.012f), fp(f, c, y1, 0.012f), fp(f, c - cosf(t1) * w, y1 + sinf(t1) * w, 0.012f), fp(f, c - cosf(t0) * w, y1 + sinf(t0) * w, 0.012f), 0.4f, 0.1f, 0.6f, 0.4f);
    }
    glass(H32(seed, i, 3), 50); fquv(f, c - w, c + w, y0, y1, 0.012f, 0, 0, 1, (y1 - y0) / 1.2f);
    mb_paint(l->tc, l->trim); fb(f, c - w - 0.09f, c - w, y0, y1, 0, 0.04f); fb(f, c + w, c + w + 0.09f, y0, y1, 0, 0.04f);
  }
}
static void style_civic(const CBld *b, const Look *l, float H) { /* ratusz, bank, komenda, dworzec */
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
  float po = b->style == S_POLICE ? 1.2f : fminf(n * 0.3f, 3.2f); /* połowa szerokości ryzalitu */
  float pa = CLAMP(c - po, 0, n), pb = CLAMP(c + po, 0, n);
  for (float y = 0; y < H - 0.6f; y += FL) {
    float fh = y + FL > H - 0.6f ? H - y : FL;
    if (pa > 0.8f) floor_row(&f, l, 0, pa, y, fh, y < 4.6f, 0, b->seed + (int)y, 40); else if (pa > 0) { mb_paint(l->wc, l->wall); fq(&f, 0, pa, y, y + fh, 0); }
    if (n - pb > 0.8f) floor_row(&f, l, pb, n, y, fh, y < 4.6f, 0, b->seed + 40 + (int)y, 40); else if (pb < n) { mb_paint(l->wc, l->wall); fq(&f, pb, n, y, y + fh, 0); }
  }
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, pa, pb, 0, H, 0);
  float ctop = fminf(H - 0.75f, 4.6f);
  if (b->style == S_DEPOT) {
    arches_windows(&f, l, pa, pb, 5, 1.6f, H - 1.6f, b->seed);
    mb_paint(0xFF2A2C30, L_METAL); fb(&f, pa, pb, 1.3f, 1.42f, 0, 1.5f); /* wiata nad podjazdem */
    for (int q = 0; q < 6; q++) { float s = pa + 0.2f + (pb - pa - 0.4f) * q / 5; mb_beam(O, fp(&f, s, 2.3f, 0), fp(&f, s, 1.42f, 1.35f), 0.015f); }
    float tx = b->x + b->w * 0.5f, tz = b->z + 1.6f + (b->front == 1 ? b->d - 3.2f : 0);
    mb_paint(l->wc, L_STONE); P_.uvs = 0.5f; mb_box_faces(O, v3(tx - 1.2f, H - 0.3f, tz - 1.2f), v3(tx + 1.2f, H + 5, tz + 1.2f), 63 & ~4); /* wieża zegarowa */
    Face w4[4] = {{tx + 1.2f, tz - 1.2f, -1, 0, 0, -1}, {tx - 1.2f, tz + 1.2f, 1, 0, 0, 1}, {tx - 1.2f, tz - 1.2f, 0, 1, -1, 0}, {tx + 1.2f, tz + 1.2f, 0, -1, 1, 0}};
    for (int k = 0; k < 4; k++) { mb_paint(0xFFFFF0D0, L_WHITE); P_.emis = 0.4f; P_.flags = VF_NIGHT; V3 p = fp(&w4[k], 1.2f, H + 3.6f, 0.02f); for (int q = 0; q < 12; q++) { float a0 = q * 0.5236f, a1 = a0 + 0.5236f; mb_quad_world(O, p, p, fp(&w4[k], 1.2f + cosf(a1) * 0.75f, H + 3.6f + sinf(a1) * 0.75f, 0.02f), fp(&w4[k], 1.2f + cosf(a0) * 0.75f, H + 3.6f + sinf(a0) * 0.75f, 0.02f)); } mb_paint(0xFF1A1A1A, L_WHITE); fb(&w4[k], 1.18f, 1.22f, H + 3.6f, H + 4.15f, 0.02f, 0.04f); mb_beam(O, fp(&w4[k], 1.2f, H + 3.6f, 0.035f), fp(&w4[k], 1.52f, H + 3.4f, 0.035f), 0.022f); }
    hip_roof(tx - 1.2f, tz - 1.2f, tx + 1.2f, tz + 1.2f, H + 5, 1.7f, L_SHINGLE, 0xFFB8D0C0, 0.2f);
  } else {
    /* portyk: stopnie, kolumny, belkowanie, tympanon */
    int nc = b->style == S_POLICE ? 2 : 6;
    float pd = 0.5f;
    mb_paint(0xFFD8D2C6, L_STONE); P_.uvs = 0.5f;
    for (int k = 0; k < 3; k++) fb(&f, pa - 0.1f, pb + 0.1f, 0, 0.18f - k * 0.055f, 0, pd + 0.14f + k * 0.12f);
    columns(&f, pa + 0.25f, pb - 0.25f, nc, 0.18f, ctop, pd, 0.17f, 0xFFF0EADE);
    mb_paint(0xFFE8E2D4, L_STONE); fb(&f, pa, pb, ctop, ctop + 0.5f, 0, pd + 0.24f);
    V3 a = fp(&f, pa - 0.1f, ctop + 0.5f, pd + 0.3f), e = fp(&f, pb + 0.1f, ctop + 0.5f, pd + 0.3f), t = fp(&f, (pa + pb) / 2, ctop + 0.5f + (pb - pa) * 0.17f, pd + 0.3f);
    V3 a2 = fp(&f, pa - 0.1f, ctop + 0.5f, 0), e2 = fp(&f, pb + 0.1f, ctop + 0.5f, 0), t2 = fp(&f, (pa + pb) / 2, t.y, 0);
    mb_quad_world(O, a, e, t, t); mb_paint(0xFFB8C8B8, L_STONE); mb_quad_world(O, a2, a, t, t2); mb_quad_world(O, e, e2, t2, t);
    for (int q = -1; q <= 1; q++) { if (b->style == S_POLICE && q) continue; float dc = c + q * 1.1f; drzwi(&f, dc - 0.3f, dc + 0.3f, 0.18f, 1.35f, 0.01f, 0xFFE0C8A0, 0); mb_paint(0xFFC8BEA8, L_STONE); fb(&f, dc - 0.38f, dc - 0.3f, 0.18f, 1.42f, 0, 0.06f); fb(&f, dc + 0.3f, dc + 0.38f, 0.18f, 1.42f, 0, 0.06f); fb(&f, dc - 0.44f, dc + 0.44f, 1.35f, 1.47f, 0, 0.1f); }
    if (b->sign >= 0) sign_quad(&f, c, fminf(pb - pa - 0.4f, 2.0f), ctop + 0.06f, ctop + 0.46f, pd + 0.245f, b->sign);
    if (b->style == S_POLICE) /* niebieskie kule przy wejściu */
      for (int q = -1; q <= 1; q += 2) { V3 p = fp(&f, c + q * 0.75f, 1.35f, pd + 0.3f); mb_paint(0xFF2A2C30, L_METAL); mb_cyl(O, v3(p.x, 0, p.z), 0.05f, 0.04f, 1.25f, 7, 0); mb_paint(0xFF5A90FF, L_WHITE); P_.emis = 0.6f; mb_sphere(O, p, 0.13f, 0.13f, 0.13f, 9); addlight(p.x, p.y, p.z, 0.5f, 0.9f, 2.4f, 4, 0); }
    else { V3 p = fp(&f, c, 1.5f, pd + 0.6f); addlight(p.x, p.y, p.z, 2.2f, 1.8f, 1.2f, 4.5f, 5); }
  }
  cornice(&f, l, n, H, 1);
  for (int k = 0; k < 4; k++) if (k != b->front) { Face s; float m; side_face(b, k, &s, &m); int st = street_side(&s, m); plain_side(b, l, &s, m, H, st, 3); if (st) cornice(&s, l, m, H, 0); }
  parapet_roof(b, H);
  if (b->style == S_CIVIC) { /* kopuła */
    float cx = b->x + b->w * 0.5f, cz = b->z + b->d * 0.5f;
    mb_paint(0xFFE8E2D4, L_STONE); P_.uvs = 0.5f; mb_cyl(O, v3(cx, H - 0.3f, cz), 2.2f, 2.2f, 1.5f, 18, 0);
    for (int k = 0; k < 9; k++) { float a = k * 0.698f; mb_paint(0xFFF0EADE, L_STONE); mb_cyl(O, v3(cx + cosf(a) * 2.35f, H - 0.3f, cz + sinf(a) * 2.35f), 0.12f, 0.1f, 1.4f, 7, 0); }
    mb_paint(0xFF9AC0A8, L_METAL); mb_sphere(O, v3(cx, H + 1.15f, cz), 2.3f, 1.9f, 2.3f, 16);
    mb_paint(0xFFE8E2D4, L_STONE); mb_cyl(O, v3(cx, H + 2.95f, cz), 0.4f, 0.35f, 0.7f, 10, 2); flagpole(cx, H + 3.6f, cz, 1.8f);
  } else if (b->style == S_POLICE || b->style == S_BANK) flagpole(b->x + b->w * 0.5f, H - 0.2f, b->z + b->d * 0.5f, 2.2f);
}
static void style_warehouse(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  /* rampa z bramami i daszkiem */
  int nb = (int)(n / 2.4f + 0.5f);
  if (nb < 1) nb = 1;
  float bw = n / nb;
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, 1.15f, FL, 0);
  for (int i = 0; i < nb; i++) {
    float c = (i + 0.5f) * bw, w = 0.62f;
    mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, i * bw, c - w, 0, 1.15f, 0); fq(&f, c + w, (i + 1) * bw, 0, 1.15f, 0);
    mb_paint(0xFF8A8478, L_STONE); reveal(&f, c - w, c + w, 0, 1.15f, 0.14f);
    uint32_t h = H32(b->seed, i, 67);
    mb_paint(h % 3 ? 0xFF7A8A78 : 0xFF8A5A48, L_GARAGE); fquv(&f, c - w, c + w, 0, 1.15f, -0.14f, 0, 0, 1, 1);
    mb_paint(0xFFE8B838, L_PAINT); fb(&f, c - w - 0.07f, c - w, 0, 0.45f, 0, 0.07f); fb(&f, c + w, c + w + 0.07f, 0, 0.45f, 0, 0.07f); /* odbojniki */
  }
  mb_paint(0xFF5A5450, L_CORRUGATED); mb_quad_world(O, fp(&f, 0.1f, 1.18f, 1.0f), fp(&f, n - 0.1f, 1.18f, 1.0f), fp(&f, n - 0.1f, 1.42f, 0), fp(&f, 0.1f, 1.42f, 0));
  mb_paint(0xFF2A2C30, L_METAL); for (float s = 0.3f; s < n; s += 2) mb_beam(O, fp(&f, s, 1.18f, 0.95f), fp(&f, s, 0.8f, 0.02f), 0.02f);
  V3 p = fp(&f, n / 2, 1.1f, 0.8f); addlight(p.x, p.y, p.z, 1.9f, 1.5f, 0.9f, 4.5f, 5);
  for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, y < 3.2f, 0, b->seed + (int)y, 14);
  mb_paint(0xFF2A2624, L_METAL); for (float y = FL; y < H - 0.5f; y += FL) for (int i = 0; i <= nb; i++) { float s = CLAMP(i * bw, 0.25f, n - 0.25f); fb_(&f, s - 0.09f, s + 0.09f, y - 0.015f, y + 0.015f, 0, 0.025f, 31); fb_(&f, s - 0.015f, s + 0.015f, y - 0.09f, y + 0.09f, 0, 0.025f, 31); } /* kotwy */
  cornice(&f, l, n, H, 0);
  if (H > 4 && n > 7) ghost_sign(&f, n / 2 - 2.6f, n / 2 + 2.6f, H - 1.15f, H - 0.5f, b->seed);
  sides(b, l, H, 1);
  parapet_roof(b, H);
  roof_clutter(b, H);
}
static void style_factory(const CBld *b, const Look *l, float H) { /* hala: wielkie okna, dach szedowy, komin */
  for (int k = 0; k < 4; k++) {
    Face f; float n;
    side_face(b, k, &f, &n);
    int nb = (int)(n / l->bay + 0.5f);
    if (nb < 1) nb = 1;
    float bw = n / nb, dt = k == b->front ? n * 0.5f : -9;
    mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, 0, H, 0);
    for (int i = 0; i < nb; i++) {
      float c = (i + 0.5f) * bw, w = bw * 0.38f;
      if (fabsf(c - dt) < bw * 0.6f) { mb_paint(0xFF6A7A70, L_GARAGE); fquv(&f, c - w, c + w, 0, 1.75f, 0.012f, 0, 0, 2, 1); mb_paint(0xFF4A4C50, L_METAL); fb(&f, c - w - 0.1f, c + w + 0.1f, 1.75f, 1.9f, 0, 0.12f); V3 p = fp(&f, c, 2.1f, 0.6f); addlight(p.x, p.y, p.z, 2.2f, 1.8f, 1.1f, 5, 5); continue; }
      uint32_t h = H32(b->seed, i + k * 9, 71);
      mb_paint(h % 3 ? 0xFFB8C8C8 : 0xFFFFD8A0, L_MULLION); if (h % 3 == 0) { P_.emis = 0.3f; P_.flags = VF_NIGHT; }
      fquv(&f, c - w, c + w, 0.7f, H - 0.6f, 0.012f, 0, 0, w * 2, (H - 1.3f) * 0.8f);
      mb_paint(0xFFC8C0B0, L_STONE); fb_(&f, c - w - 0.05f, c + w + 0.05f, 0.62f, 0.7f, 0, 0.07f, 31);
    }
    mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
    for (int i = 0; i <= nb; i++) { float s = i * bw; fb_(&f, CLAMP(s - 0.17f, 0, n), CLAMP(s + 0.17f, 0, n), 0, H - 0.1f, 0, 0.12f, 27); }
    mb_paint(0xFFC0B8A8, L_STONE); fb_(&f, 0, n, H - 0.12f, H, -0.1f, 0.15f, 28);
  }
  /* szedy: pochyłe połacie i pionowe świetliki */
  int alongX = b->w >= b->d;
  float L = alongX ? b->w : b->d, st = 2.6f;
  int ns = (int)(L / st + 0.5f);
  st = L / ns;
  for (int i = 0; i < ns; i++) {
    float a = i * st, e = a + st, r = 1.15f, y = H - 0.05f;
    V3 p[4];
    if (alongX) { p[0] = v3(b->x + a, y, b->z); p[1] = v3(b->x + a, y, b->z + b->d); p[2] = v3(b->x + e, y, b->z + b->d); p[3] = v3(b->x + e, y, b->z); }
    else { p[0] = v3(b->x + b->w, y, b->z + a); p[1] = v3(b->x, y, b->z + a); p[2] = v3(b->x, y, b->z + e); p[3] = v3(b->x + b->w, y, b->z + e); }
    V3 t0 = p[2], t1 = p[3];
    t0.y += r; t1.y += r;
    mb_paint(0xFF8A8480, L_CORRUGATED); mb_quad_world(O, p[0], p[1], t0, t1);
    mb_paint(0xFFC8D4D4, L_MULLION); P_.emis = 0.12f; P_.flags = VF_NIGHT; mb_quad(O, p[2], p[3], t1, t0, 0, 0, alongX ? b->d * 0.5f : b->w * 0.5f, 0.8f);
    mb_paint(l->wc, l->wall); mb_quad_world(O, p[1], p[2], t0, t0); mb_quad_world(O, p[3], p[0], t1, t1);
  }
}
static void style_shed(const CBld *b, const Look *l, float H) {
  Face f; float n;
  for (int k = 0; k < 4; k++) {
    side_face(b, k, &f, &n);
    mb_paint(l->wc, l->wall); P_.uvs = 0.6f; fq(&f, 0, n, 0, H, 0);
    mb_paint(0xFF5A5450, L_CONCRETE); fb_(&f, 0, n, 0, 0.14f, 0, 0.03f, 24);
    if (k == b->front) { float c = n * 0.5f; mb_paint(0xFF7A6A58, L_WOOD_LIGHT); fb(&f, c - 1.0f, c - 0.02f, 0, 1.7f, 0, 0.05f); fb(&f, c + 0.02f, c + 1.0f, 0, 1.7f, 0, 0.05f); mb_paint(0xFF3A3C40, L_METAL); fb(&f, c - 1.6f, c + 1.6f, 1.72f, 1.8f, 0, 0.09f); V3 p = fp(&f, c, 1.95f, 0.5f); addlight(p.x, p.y, p.z, 1.8f, 1.5f, 0.9f, 4.5f, 5); }
    else for (float s = 1; s < n - 0.6f; s += 2.2f) { mb_paint(0xFFA8B4B4, L_MULLION); fquv(&f, s, s + 1.0f, H - 0.95f, H - 0.4f, 0.012f, 0, 0, 1, 0.5f); }
  }
  gable_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, fminf(b->w, b->d) * 0.2f, b->w >= b->d, L_CORRUGATED, 0xFFA89888, l->wall, l->wc, 0.25f);
}
static void style_theatre(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  mb_paint(0xFF4A2A28, L_MARBLE); P_.uvs = 0.5f; fq(&f, 0, n, 0, FL, 0);
  for (int q = -2; q <= 2; q++) { drzwi(&f, c + q * 0.62f - 0.28f, c + q * 0.62f + 0.28f, 0.06f, 1.15f, 0.012f, 0xFFE0B878, 0); mb_paint(0xFFC8A860, L_BRASS); fb(&f, c + q * 0.62f - 0.31f, c + q * 0.62f - 0.28f, 0, 1.2f, 0, 0.04f); }
  for (int q = -1; q <= 1; q += 2) { float s = c + q * 2.6f; mb_paint(0xFFC8A860, L_BRASS); fb(&f, s - 0.44f, s + 0.44f, 0.22f, 1.28f, 0, 0.03f); mb_paint(0xFFFFFFFF, q < 0 ? L_POSTER1 : L_POSTER3); P_.emis = 0.1f; P_.flags = VF_NIGHT; fquv(&f, s - 0.4f, s + 0.4f, 0.26f, 1.24f, 0.034f, 0, 0, 1, 1); }
  /* markiza z żarówkami */
  float mw = fminf(3.0f, n * 0.4f), md = 1.55f;
  mb_paint(0xFF2A2024, L_PAINT); fb(&f, c - mw, c + mw, 1.42f, 2.0f, 0, md);
  sign_quad(&f, c, mw * 1.7f, 1.5f, 1.92f, md + 0.012f, b->sign >= 0 ? b->sign : 17);
  for (int q = 0; q < 2; q++) for (float s = -mw + 0.1f; s < mw; s += 0.2f) { V3 p = fp(&f, c + s, q ? 1.96f : 1.455f, md + 0.02f); mb_paint(0xFFFFE0A0, L_WHITE); P_.emis = 0.9f; mb_box_faces(O, v3(p.x - 0.03f, p.y - 0.03f, p.z - 0.03f), v3(p.x + 0.03f, p.y + 0.03f, p.z + 0.03f), 59); }
  mb_paint(0xFFFFE8B8, L_WHITE); P_.emis = 0.45f; mb_quad_world(O, fp(&f, c - mw + 0.1f, 1.415f, md - 0.1f), fp(&f, c + mw - 0.1f, 1.415f, md - 0.1f), fp(&f, c + mw - 0.1f, 1.415f, 0.1f), fp(&f, c - mw + 0.1f, 1.415f, 0.1f));
  V3 p = fp(&f, c, 1.2f, 0.9f); addlight(p.x, p.y, p.z, 3.4f, 2.6f, 1.5f, 5.5f, 0);
  /* pionowy szyld */
  mb_paint(0xFF6A1A1E, L_PAINT); fb(&f, c - 0.1f, c + 0.1f, 2.3f, H + 1.2f, 0.15f, 0.95f);
  mb_paint(0xFFFFD070, L_WHITE); P_.emis = 0.9f;
  for (float y = 2.4f; y < H + 1.1f; y += 0.22f) for (int q = 0; q < 2; q++) { V3 a = fp(&f, c, y, q ? 0.95f : 0.18f); mb_box_faces(O, v3(a.x - 0.13f, y - 0.03f, a.z - 0.13f * fabsf(f.ux ? 0.25f : 1)), v3(a.x + 0.13f, y + 0.03f, a.z + 0.13f * fabsf(f.ux ? 0.25f : 1)), 59); }
  mb_paint(0xFFFFFFFF, L_NEON); P_.emis = 1; P_.flags = VF_NIGHT;
  for (int q = 0; q < 2; q++) { float s = c + (q ? 0.108f : -0.108f); for (int k = 0; k < 3; k++) { float y = 2.7f + k * (H - 2.4f) / 3; float a = q ? 0.9f : 0.2f, e = q ? 0.2f : 0.9f; mb_quad(O, fp(&f, s, y, a), fp(&f, s, y, e), fp(&f, s, y + 0.34f, e), fp(&f, s, y + 0.34f, a), 0, 0, 1, 0.125f); } }
  p = fp(&f, c, H * 0.6f, 1.2f); addlight(p.x, p.y, p.z, 1.2f, 2.0f, 2.6f, 6, 1);
  for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 0, 0, b->seed + (int)y, 24);
  cornice(&f, l, n, H, 1);
  sides(b, l, H, 1);
  parapet_roof(b, H);
}
static void style_church(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  int ns = b->front < 2; /* nawa wzdłuż z */
  float x0 = b->x, z0 = b->z, x1 = x0 + b->w, z1 = z0 + b->d, half = (ns ? b->w : b->d) * 0.5f, rise = half * 1.15f;
  for (int k = 0; k < 4; k++) {
    Face s; float m;
    side_face(b, k, &s, &m);
    mb_paint(l->wc, l->wall); P_.uvs = 0.8f; fq(&s, 0, m, 0, H, 0);
    if (k == b->front || (k ^ 1) == b->front) continue;
    int nb = (int)(m / 2);
    for (int i = 0; i < nb; i++) { /* ostrołukowe witraże i przypory */
      float c = (i + 0.5f) * m / nb;
      mb_paint(0xFFD8D0C0, L_STONE); fb(&s, c - 0.36f, c + 0.36f, 0.8f, H - 0.75f, 0, 0.03f);
      mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.28f; P_.flags = VF_NIGHT; fquv(&s, c - 0.29f, c + 0.29f, 0.88f, H - 0.85f, 0.036f, 0, 0, 1, 1);
      mb_paint(l->wc, l->wall); fb(&s, i * m / nb - 0.14f, i * m / nb + 0.14f, 0, H - 0.5f, 0, 0.35f);
    }
  }
  gable_roof(x0, z0, x1, z1, H, rise, !ns, L_SHINGLE, 0xFFB0B8B8, l->wall, l->wc, 0.2f);
  /* fasada: portal, rozeta, wieża z iglicą */
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  mb_paint(0xFFD8D0C0, L_STONE); fb(&f, c - 0.75f, c + 0.75f, 0, 1.75f, 0, 0.16f);
  drzwi(&f, c - 0.5f, c, 0.12f, 1.35f, 0.165f, 0xFFE0C8A0, 0); fquv(&f, c, c + 0.5f, 0.12f, 1.35f, 0.165f, 1, 0, 0, 1);
  mb_paint(0xFFC0B8AA, L_STONE); for (int k = 0; k < 3; k++) fb(&f, c - 0.95f, c + 0.95f, 0, 0.17f - k * 0.055f, 0, 0.32f + k * 0.13f);
  { V3 r = fp(&f, n * 0.5f, H + 0.2f, 0.02f); (void)r; for (int q = 0; q < 14; q++) { float a0 = q * 0.4488f, a1 = a0 + 0.4488f, R = half * 0.34f, cy = H * 0.86f; mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.4f; P_.flags = VF_NIGHT; mb_quad(O, fp(&f, n * 0.5f, cy, 0.02f), fp(&f, n * 0.5f, cy, 0.02f), fp(&f, n * 0.5f + cosf(a1) * R, cy + sinf(a1) * R, 0.02f), fp(&f, n * 0.5f + cosf(a0) * R, cy + sinf(a0) * R, 0.02f), 0.5f, 0.2f, 0.6f, 0.9f); mb_paint(0xFFD8D0C0, L_STONE); mb_quad_world(O, fp(&f, n * 0.5f + cosf(a0) * R, cy + sinf(a0) * R, 0.03f), fp(&f, n * 0.5f + cosf(a1) * R, cy + sinf(a1) * R, 0.03f), fp(&f, n * 0.5f + cosf(a1) * (R + 0.12f), cy + sinf(a1) * (R + 0.12f), 0.03f), fp(&f, n * 0.5f + cosf(a0) * (R + 0.12f), cy + sinf(a0) * (R + 0.12f), 0.03f)); } }
  float tw = 1.15f, th = H + rise * 0.55f + 2.2f;
  for (int q = 0; q < 2; q++) { /* dwie wieże */
    V3 t = fp(&f, q ? n - tw : tw, 0, -tw + 0.25f);
    mb_paint(l->wc, l->wall); P_.uvs = 0.8f; mb_box_faces(O, v3(t.x - tw, 0, t.z - tw), v3(t.x + tw, th, t.z + tw), 63 & ~4);
    mb_paint(0xFFD8D0C0, L_STONE); for (int k = 0; k < 3; k++) { float y = (k + 1) * th / 3.2f; mb_box(O, v3(t.x - tw - 0.06f, y, t.z - tw - 0.06f), v3(t.x + tw + 0.06f, y + 0.1f, t.z + tw + 0.06f)); }
    mb_paint(0xFF1E2024, L_GRATE); mb_box_faces(O, v3(t.x - tw - 0.01f, th - 1.5f, t.z - 0.45f), v3(t.x + tw + 0.01f, th - 0.4f, t.z + 0.45f), 3); mb_box_faces(O, v3(t.x - 0.45f, th - 1.5f, t.z - tw - 0.01f), v3(t.x + 0.45f, th - 0.4f, t.z + tw + 0.01f), 48);
    mb_paint(0xFF9AC0A8, L_METAL); mb_cyl(O, v3(t.x, th, t.z), tw * 1.25f, 0.02f, 3.6f, 8, 0);
    mb_paint(0xFFE8C860, L_BRASS); mb_box(O, v3(t.x - 0.03f, th + 3.5f, t.z - 0.03f), v3(t.x + 0.03f, th + 4.3f, t.z + 0.03f)); mb_box(O, v3(t.x - 0.2f * fabsf(f.ux) - 0.03f, th + 4.0f, t.z - 0.2f * fabsf(f.uz) - 0.03f), v3(t.x + 0.2f * fabsf(f.ux) + 0.03f, th + 4.06f, t.z + 0.2f * fabsf(f.uz) + 0.03f));
  }
  V3 p = fp(&f, c, 1.9f, 0.6f); addlight(p.x, p.y, p.z, 1.9f, 1.5f, 0.9f, 4, 5);
}
static void style_gas(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dep = b->front < 2 ? b->d : b->w, hut = dep * 0.5f;
  Face in = f; in.ox -= f.nx * (dep - hut); in.oz -= f.nz * (dep - hut);
  mb_paint(0xFFFFFFFF, L_CONCRETE); P_.uvs = 0.4f; mb_quad_world(O, fp(&f, 0, 0.05f, 0), fp(&f, n, 0.05f, 0), fp(&f, n, 0.05f, -dep), fp(&f, 0, 0.05f, -dep));
  mb_paint(l->wc, l->wall); P_.uvs = 0.6f; fb(&in, 0.4f, n - 0.4f, 0, H, -hut, 0);
  mb_paint(0xFFB02A20, L_PAINT); fb(&in, 0.36f, n - 0.36f, H * 0.62f, H * 0.7f, -hut - 0.02f, 0.03f); fb(&in, 0.3f, n - 0.3f, H, H + 0.14f, -hut - 0.06f, 0.08f);
  shopwin(&in, 0.7f, n * 0.45f, 0.3f, 0.9f, 0.012f, 3);
  drzwi(&in, n * 0.55f, n * 0.55f + 0.5f, 0, 1.05f, 0.012f, 0xFFFFFFFF, 0);
  sign_quad(&in, n * 0.5f, 1.6f, H + 0.14f, H + 0.54f, 0.02f, b->sign >= 0 ? b->sign : 30);
  /* wiata i dystrybutory */
  mb_paint(0xFFF0ECE4, L_PAINT); fb(&f, 0.6f, n - 0.6f, 1.75f, 1.95f, -(dep - hut), 0.1f);
  mb_paint(0xFFB02A20, L_PAINT); fb(&f, 0.58f, n - 0.58f, 1.8f, 1.88f, -(dep - hut), 0.12f);
  for (int q = 0; q < 2; q++) {
    float s = q ? n - 1.6f : 1.6f;
    V3 p = fp(&f, s, 0.05f, -0.75f);
    mb_paint(0xFFF0ECE4, L_PAINT); mb_cyl(O, v3(p.x, 0, p.z), 0.07f, 0.07f, 1.75f, 8, 0);
    mb_paint(0xFFB8B4AC, L_CONCRETE); mb_box(O, v3(p.x - 0.5f, 0, p.z - 0.25f), v3(p.x + 0.5f, 0.1f, p.z + 0.25f));
    mb_paint(0xFFB02A20, L_PAINT); mb_rbox(O, v3(p.x + 0.16f, 0.1f, p.z - 0.13f), v3(p.x + 0.42f, 0.98f, p.z + 0.13f), 0.03f);
    mb_paint(0xFFFFF0D0, L_WHITE); P_.emis = 0.5f; P_.flags = VF_NIGHT; mb_sphere(O, v3(p.x + 0.29f, 1.12f, p.z), 0.13f, 0.13f, 0.13f, 9);
    mb_paint(0xFFE8E4DA, L_WHITE); mb_box_faces(O, v3(p.x + 0.19f, 0.62f, p.z - 0.135f), v3(p.x + 0.39f, 0.84f, p.z + 0.135f), 48);
    mb_paint(0xFF1A1A1A, L_TIRE); mb_beam(O, v3(p.x + 0.44f, 0.75f, p.z), v3(p.x + 0.5f, 0.35f, p.z + 0.05f), 0.02f);
    addlight(p.x, 1.6f, p.z, 2.4f, 2.1f, 1.5f, 5, 0);
  }
}
static void style_house(const CBld *b, const Look *l, float H) { /* willa: portyk, okiennice, dach czterospadowy */
  for (int k = 0; k < 4; k++) {
    Face f; float n;
    side_face(b, k, &f, &n);
    if (k == b->front) {
      float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f, a = CLAMP(c - 0.6f, 0, n), e = CLAMP(c + 0.6f, 0, n);
      if (a > 0.5f) floor_row(&f, l, 0, a, 0, FL, 1, 0, b->seed, 60);
      if (n - e > 0.5f) floor_row(&f, l, e, n, 0, FL, 1, 0, b->seed + 4, 60);
      house_door(&f, l, c, FL, 3, 1, a, e);
      floor_row(&f, l, 0, n, FL, H - FL, 1, 0, b->seed + 8, 60);
      columns(&f, c - 1.1f, c + 1.1f, 4, 0.1f, H - 0.35f, 0.9f, 0.11f, 0xFFF8F4EA);
      mb_paint(0xFFF8F4EA, L_WOOD_LIGHT); fb(&f, c - 1.35f, c + 1.35f, H - 0.35f, H, 0, 1.1f);
      V3 p0 = fp(&f, c - 1.45f, H, 1.15f), p1 = fp(&f, c + 1.45f, H, 1.15f), t = fp(&f, c, H + 0.75f, 1.15f), t2 = fp(&f, c, H + 0.75f, -0.6f), q0 = fp(&f, c - 1.45f, H, -0.6f), q1 = fp(&f, c + 1.45f, H, -0.6f);
      mb_quad_world(O, p0, p1, t, t); mb_paint(0xFFC0C8C8, L_SHINGLE); mb_quad_world(O, q0, p0, t, t2); mb_quad_world(O, p1, q1, t2, t);
      mb_paint(0xFFB8B4AC, L_STONE); fb(&f, c - 1.35f, c + 1.35f, 0, 0.1f, 0, 1.15f);
    } else for (float y = 0; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 1, 0, b->seed + k * 11 + (int)y, 45);
  }
  hip_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, 1.5f, L_SHINGLE, 0xFFC0C8C8, 0.28f);
  chimney_stack(b->x + 1.0f, b->z + b->d * 0.5f, H + 0.6f, 1.2f); chimney_stack(b->x + b->w - 1.0f, b->z + b->d * 0.5f, H + 0.6f, 1.2f);
}
static void style_showroom(const CBld *b, const Look *l, float H) { /* salon aut: otwarta witryna z samochodami w środku */
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f, dep = 3.4f, top = 1.42f;
  mb_paint(0xFFFFFFFF, L_CHECKER); P_.uvs = 0.6f; mb_quad_world(O, fp(&f, 0, 0.07f, 0), fp(&f, n, 0.07f, 0), fp(&f, n, 0.07f, -dep), fp(&f, 0, 0.07f, -dep));
  mb_paint(0xFFF0E8D8, L_PLASTER); mb_quad_world(O, fp(&f, 0, top, 0), fp(&f, n, top, 0), fp(&f, n, top, -dep), fp(&f, 0, top, -dep));
  mb_paint(0xFFE8D8B8, L_PLASTER); fq(&f, 0, n, 0, top, -dep); mb_quad_world(O, fp(&f, 0.02f, 0, 0), fp(&f, 0.02f, 0, -dep), fp(&f, 0.02f, top, -dep), fp(&f, 0.02f, top, 0)); mb_quad_world(O, fp(&f, n - 0.02f, 0, -dep), fp(&f, n - 0.02f, 0, 0), fp(&f, n - 0.02f, top, 0), fp(&f, n - 0.02f, top, -dep));
  static const uint32_t CC[4] = {0xFF6A1C22, 0xFF1E3A5A, 0xFFB8AC90, 0xFF2A4A34};
  int nc = (int)(n / 3);
  for (int i = 0; i < nc; i++) { float s = (i + 0.5f) * n / nc; V3 p = fp(&f, s, 0.07f, -1.9f); model_add(O, MD_CAR, p.x, p.y, p.z, atan2f(-f.uz, f.ux) + 0.5f, 1.0f, CC[i % 4]); p = fp(&f, s, 1.3f, -1.4f); addlight(p.x, p.y, p.z, 2.6f, 2.3f, 1.7f, 4.0f, 0); }
  mb_paint(0xFF3A3C40, L_CHROME); /* smukłe słupki witryny */
  int nm = (int)(n / 1.5f);
  for (int i = 0; i <= nm; i++) { float s = i * n / nm; if (fabsf(s - c) < 0.35f) continue; fb(&f, CLAMP(s - 0.025f, 0, n), CLAMP(s + 0.025f, 0, n), 0.07f, top, -0.05f, 0.02f); }
  mb_paint(0xFF22252A, L_PAINT); fb(&f, 0, c - 0.32f, 0, 0.2f, -0.06f, 0.03f); fb(&f, c + 0.32f, n, 0, 0.2f, -0.06f, 0.03f);
  drzwi(&f, c - 0.3f, c + 0.3f, 0.07f, 1.15f, -0.02f, 0xFFE8E0D0, 0);
  mb_paint(0xFF1E3A5A, L_PAINT); fb(&f, 0, n, top, top + 0.5f, 0, 0.12f); sign_quad(&f, n * 0.5f, 2.0f, top + 0.02f, top + 0.48f, 0.125f, b->sign >= 0 ? b->sign : 29);
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, top + 0.5f, 2.0f, 0);
  floor_row(&f, l, 0, n, 2.0f, H - 2.0f, 1, 0, b->seed, 40);
  cornice(&f, l, n, H, 1);
  neon_blade(&f, 0.4f, 2.2f, 5);
  sides(b, l, H, 1);
  parapet_roof(b, H);
}
static void style_garage(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n);
  int nb = (int)(n / 3.2f);
  if (nb < 2) nb = 2;
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, 0, FL + 0.3f, 0);
  for (int i = 0; i < nb; i++) { float c = (i + 0.5f) * n / nb; if (dt >= 0 && fabsf(dt - c) < 1.3f) { drzwi(&f, dt - 0.28f, dt + 0.28f, 0.05f, 1.1f, 0.012f, 0xFFE8E0D0, 0); okno(&f, l, dt + 0.5f, dt + 1.2f, 0.4f, 1.1f, 0.012f, 2, 3, 90, 1); continue; } mb_paint(0xFF4A5A6A, L_GARAGE); fquv(&f, c - 1.1f, c + 1.1f, 0, 1.45f, 0.012f, 0, 0, 2, 1); mb_paint(0xFFC8C0B0, L_STONE); fb(&f, c - 1.22f, c - 1.1f, 0, 1.55f, 0, 0.07f); fb(&f, c + 1.1f, c + 1.22f, 0, 1.55f, 0, 0.07f); fb(&f, c - 1.22f, c + 1.22f, 1.45f, 1.57f, 0, 0.09f); V3 p = fp(&f, c, 1.6f, 0.6f); addlight(p.x, p.y, p.z, 2.0f, 1.6f, 1.0f, 4.5f, 5); }
  sign_quad(&f, n * 0.5f, 2.2f, FL + 0.32f, FL + 0.86f, 0.05f, b->sign >= 0 ? b->sign : 18);
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, FL + 0.3f, H, 0);
  cornice(&f, l, n, H, 0);
  sides(b, l, H, 1);
  parapet_roof(b, H);
  roof_clutter(b, H);
}

/* ---------------------------------------------------------------- wejścia dla gry */
void bld_scan(int i) {
  const CBld *b = &G->b[i];
  Face f; float n;
  side_face(b, b->front, &f, &n);
  if (b->style == S_COMMERCIAL || (b->style == S_OFFICE && b->sign >= 0)) {
    Unit u[6];
    int k = shop_units(b, &f, n, u);
    for (int q = 0; q < k; q++) {
      if (u[q].story || !shop_interior(u[q].sign)) continue;
      V3 p = fp(&f, u[q].door, 0, 0.55f);
      if (tile_kind(TT((int)floorf(p.x), (int)floorf(p.z))) == K_FLOOR) add_shop(p.x, p.z, f.nx, f.nz, u[q].sign);
    }
  }
}
void bld_build(int i) {
  const CBld *b = &G->b[i];
  Look l = look_of(b);
  float H = bld_height(b);
  switch (b->style) {
    case S_TWOFLAT: style_twoflat(b, &l, H); sides(b, &l, H, 1); parapet_roof(b, H); chimney_stack(b->x + 0.5f, b->z + b->d * 0.6f, H - 0.2f, 0.8f); break;
    case S_BUNGALOW: style_bungalow(b, &l, H); break;
    case S_OFFICE: case S_HOTEL: case S_HOSPITAL: style_office(b, &l, H); break;
    case S_DECO: style_deco(b, &l, H, 0); break;
    case S_WAREHOUSE: style_warehouse(b, &l, H); break;
    case S_FACTORY: style_factory(b, &l, H); break;
    case S_SHED: style_shed(b, &l, H); break;
    case S_CIVIC: case S_BANK: case S_POLICE: case S_DEPOT: style_civic(b, &l, H); break;
    case S_THEATRE: style_theatre(b, &l, H); break;
    case S_CHURCH: style_church(b, &l, H); break;
    case S_GAS: style_gas(b, &l, H); break;
    case S_HOUSE: style_house(b, &l, H); break;
    case S_SHOWROOM: style_showroom(b, &l, H); break;
    case S_GARAGE: style_garage(b, &l, H); break;
    default: style_rowhouse(b, &l, H); sides(b, &l, H, 1); parapet_roof(b, H); roof_clutter(b, H); break;
  }
}
/* z daleka: bryła z teksturą okien, charakterystyczna sylwetka */
void bld_far(int i) {
  const CBld *b = &G->b[i];
  Look l = look_of(b);
  float H = bld_height(b);
  int L = l.wall == L_BRICK || l.wall == L_BRICK_DARK ? L_FAR_BRICK : b->style == S_DECO ? L_FAR_DECO : L_FAR_STONE;
  float y1 = b->style == S_DECO ? floorf(b->floors * 0.5f) * FL : H;
  for (int k = 0; k < 4; k++) {
    Face f; float n;
    side_face(b, k, &f, &n);
    float nh = 1e9f;
    for (int s = 0; s < (int)n; s++) nh = fminf(nh, neigh(&f, s));
    if (nh >= y1 - 0.01f) continue;
    float y = nh > 0 ? floorf(nh / FL) * FL : 0;
    if (b->style == S_SHED || b->style == S_FACTORY || b->style == S_CHURCH || b->style == S_BUNGALOW) { mb_paint(l.wc, l.wall); P_.uvs = l.uvs; fq(&f, 0, n, y, y1, 0); }
    else { mb_paint(l.wc, L); P_.emis = 0.09f; P_.flags = VF_NIGHT | VF_WINDOWS; fquv(&f, 0, n, y, y1, 0, 0, y / FL / 8, floorf(n / l.bay + 0.5f) / 8, y1 / FL / 8); }
    if (l.corn > 0.1f && k == b->front) { mb_paint(l.tc, l.trim); fb_(&f, 0, n, y1 - 0.2f, y1, 0, l.corn, 28); }
  }
  if (b->style == S_DECO) { mb_paint(0xFFFFFFFF, L_ROOF); mb_quad_world(O, v3(b->x, y1, b->z), v3(b->x, y1, b->z + b->d), v3(b->x + b->w, y1, b->z + b->d), v3(b->x + b->w, y1, b->z)); style_deco(b, &l, H, 1); return; }
  if (b->style == S_BUNGALOW || b->style == S_HOUSE) { hip_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, b->style == S_HOUSE ? 1.5f : 1.15f, L_SHINGLE, 0xFFD8C8C0, 0.2f); return; }
  if (b->style == S_SHED || b->style == S_CHURCH) {
    gable_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, b->style == S_CHURCH ? fminf(b->w, b->d) * 0.55f : fminf(b->w, b->d) * 0.2f, b->style == S_CHURCH ? b->front >= 2 : b->w >= b->d, L_CORRUGATED, 0xFFA8A098, l.wall, l.wc, 0.2f);
    if (b->style == S_CHURCH) { Face f; float n; side_face(b, b->front, &f, &n); for (int q = 0; q < 2; q++) { V3 t = fp(&f, q ? n - 1.15f : 1.15f, 0, -0.9f); mb_paint(l.wc, l.wall); mb_box_faces(O, v3(t.x - 1.15f, 0, t.z - 1.15f), v3(t.x + 1.15f, H + 5, t.z + 1.15f), 63 & ~4); mb_paint(0xFF9AC0A8, L_METAL); mb_cyl(O, v3(t.x, H + 5, t.z), 1.4f, 0.02f, 3.6f, 6, 0); } }
    return;
  }
  mb_paint(0xFFFFFFFF, L_ROOF); P_.uvs = 0.5f;
  mb_quad_world(O, v3(b->x, H, b->z), v3(b->x, H, b->z + b->d), v3(b->x + b->w, H, b->z + b->d), v3(b->x + b->w, H, b->z));
  if (b->style == S_CIVIC) { mb_paint(0xFF9AC0A8, L_METAL); mb_sphere(O, v3(b->x + b->w * 0.5f, H + 1.1f, b->z + b->d * 0.5f), 2.3f, 2.0f, 2.3f, 8); }
  if (b->style == S_DEPOT) { float tx = b->x + b->w * 0.5f, tz = b->z + 1.6f; mb_paint(l.wc, L_STONE); mb_box_faces(O, v3(tx - 1.2f, H, tz - 1.2f), v3(tx + 1.2f, H + 5, tz + 1.2f), 63 & ~4); }
}

int bld_door(int i, float *x, float *z, float *nx, float *nz) {
  if (!G || i < 0 || i >= G->nb) return 0;
  const CBld *b = &G->b[i];
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float c = door_tile(&f, n);
  if (c < 0) {
    if (b->style == S_COMMERCIAL) { Unit u[6]; int k = shop_units(b, &f, n, u); c = u[H32(b->seed, 3, 5) % (unsigned)k].door; }
    else c = n * 0.5f;
  }
  V3 p = fp(&f, c, 0, 0.35f);
  *x = p.x; *z = p.z; *nx = f.nx; *nz = f.nz;
  return 1;
}
int bld_class(int i) {
  switch (G->b[i].style) {
    case S_TENEMENT: case S_TWOFLAT: case S_BUNGALOW: case S_HOTEL: return BC_HOME;
    case S_HOUSE: return BC_RICHHOME;
    case S_COMMERCIAL: case S_SHOWROOM: return BC_SHOP;
    case S_OFFICE: case S_DECO: case S_BANK: return BC_OFFICE;
    case S_WAREHOUSE: case S_FACTORY: case S_SHED: case S_DEPOT: case S_GARAGE: return BC_PLANT;
    case S_THEATRE: return BC_FUN;
    case S_CIVIC: case S_CHURCH: case S_POLICE: case S_HOSPITAL: return BC_CIVIC;
    default: return BC_OTHER;
  }
}
