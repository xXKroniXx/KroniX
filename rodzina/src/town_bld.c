/* Budynki miasta: elewacje wg stylu (kamienica, dom dwurodzinny, bungalow, sklepy, biurowiec, wieżowiec art déco,
 * magazyn, fabryka, ratusz, teatr, kościół...). Każdy budynek ma spójną fasadę: podział na osie okienne,
 * jedno wejście, szyld nad całą witryną, gzyms; ściany boczne i tylne są proste, a zasłoniętych sąsiadem nie rysujemy. */
#include "town_int.h"
#include "miasto.h"
#include "kx_neon.h"

enum { S_TENEMENT, S_TWOFLAT, S_BUNGALOW, S_COMMERCIAL, S_OFFICE, S_DECO, S_WAREHOUSE, S_FACTORY, S_SHED, S_CIVIC, S_THEATRE,
       S_CHURCH, S_GAS, S_HOUSE, S_HOTEL, S_DEPOT, S_SHOWROOM, S_POLICE, S_HOSPITAL, S_GARAGE, S_BANK,
       S_ROWHOUSE, S_MANSION, S_VILLA, S_COTTAGE, S_FARMHOUSE, S_BARN, S_CABIN, S_COURT, S_SKY, S_MARKET, S_DINER, S_SCHOOL, S_ELEVATOR, S_STADIUM, S_GLASSHOUSE, S_PAVILION, S_LIGHTHOUSE, S_BOATHOUSE, S_CHAPEL, S_RESORT, S_WARSZTAT };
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

static uint32_t tint(uint32_t c, float r, float g, float b) { int q[3] = {(int)((c >> 16 & 255) * r), (int)((c >> 8 & 255) * g), (int)((c & 255) * b)}; for (int k = 0; k < 3; k++) if (q[k] > 255) q[k] = 255; return 0xFF000000 | (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | (uint32_t)q[2]; }
static void far_paint(const Look *l) { /* tekstura elewacji na odległość w barwie właściwego muru */
  int w = l->wall;
  if (w == L_BRICK) mb_paint(l->wc, L_FAR_BRICK); else if (w == L_BRICK_DARK) mb_paint(tint(l->wc, 0.76f, 0.87f, 0.90f), L_FAR_BRICK);
  else if (w == L_WOOD) mb_paint(tint(l->wc, 0.95f, 0.78f, 0.60f), L_FAR_STONE); else if (w == L_PLASTER || w == L_TERRACOTTA) mb_paint(tint(l->wc, 1.08f, 1.08f, 1.06f), L_FAR_STONE); else mb_paint(l->wc, L_FAR_STONE);
}
static void wall_far(const Face *f, const Look *l, float n, float y0, float y1) { /* ściana z oknami na odległość: osie i piętra trafiają w prawdziwe okna */
  int nb = (int)(n / l->bay + 0.5f), of = (int)(H32((int)(f->ox * 7 + f->nx * 3), (int)(f->oz * 7 + f->nz * 5), l->wc & 0xFFFF) & 63); far_paint(l); fquv(f, 0, n, y0, y1, 0, of / 8.0f, y0 / FL / 8, (of + nb) / 8.0f, y1 / FL / 8);
}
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
    case S_ROWHOUSE: { /* brązowy piaskowiec, szary wapień, cegła, kremowa kamienica */
      static const uint32_t PC[5] = {0xFFB08468, 0xFFDCD8CC, 0xFFFFFFFF, 0xFFECDCC0, 0xFFC8A48C}; int q = (h >> 7) % 5; l.wall = q == 2 ? L_BRICK : L_STONE; l.wc = PC[q]; l.uvs = q == 2 ? 0.8f : 0.6f;
      l.bay = 1.1f; l.ww = 0.44f; l.wh = 0.95f; l.wy = 0.30f; l.arch = (h >> 10) % 3 == 0; l.corn = 0.22f; l.tc = q == 0 ? 0xFF9A7058 : 0xFFE8E0D0; } break;
    case S_MANSION: { int q = (h >> 7) % 4; l.wall = l.side = q == 0 ? L_BRICK : q == 1 ? L_BRICK_DARK : L_STONE; l.wc = l.sc = q == 3 ? 0xFFC8A890 : 0xFFECE4D6; l.uvs = l.suvs = 0.6f; l.bay = 1.7f; l.ww = 0.44f; l.wh = 0.98f; l.wy = 0.30f; l.corn = 0.24f; } break;
    case S_VILLA: { int q = (h >> 7) % 4; l.wall = l.side = q == 0 ? L_BRICK : q == 1 ? L_STONE : L_PLASTER; l.wc = l.sc = q == 2 ? 0xFFF4ECDC : q == 3 ? 0xFFECD8B8 : 0xFFF0E4D6; l.uvs = l.suvs = 0.6f; l.bay = 1.9f; l.ww = 0.42f; l.wh = 1.0f; l.wy = 0.28f; l.corn = 0.16f; l.arch = q == 3; } break;
    case S_COTTAGE: case S_FARMHOUSE: { static const uint32_t PC[6] = {0xFFF4F0E4, 0xFFE4D8B4, 0xFFB8C8BC, 0xFFC8B8A0, 0xFFA8B4C0, 0xFFD0A890}; l.wall = l.side = L_SIDING; l.wc = l.sc = PC[b->style == S_FARMHOUSE ? (h >> 7) % 2 : (h >> 7) % 6]; l.tc = 0xFFF4F0E8; l.trim = L_WOOD_LIGHT; l.uvs = l.suvs = 0.8f; l.bay = 1.7f; l.ww = 0.40f; l.corn = 0; } break;
    case S_BARN: case S_BOATHOUSE: l.wall = l.side = L_SIDING; l.wc = l.sc = b->style == S_BARN ? 0xFFA84A3C : 0xFF8CA0A8; l.tc = 0xFFF0ECE0; l.trim = L_WOOD_LIGHT; l.uvs = l.suvs = 0.5f; l.corn = 0; break;
    case S_CABIN: l.wall = l.side = L_WOOD; l.wc = l.sc = 0xFFA88864; l.tc = 0xFF6A4E38; l.trim = L_WOOD; l.uvs = l.suvs = 0.7f; l.bay = 1.8f; l.ww = 0.36f; l.corn = 0; break;
    case S_COURT: { int q = (h >> 7) % 3; l.wall = L_BRICK; l.wc = q == 0 ? 0xFFF0D8B0 : q == 1 ? 0xFFFFFFFF : 0xFFD8B8A4; if (q == 2) l.wall = L_BRICK_DARK; l.bay = 1.35f; l.ww = 0.56f; l.corn = 0.14f; } break;
    case S_SKY: { int q = (h >> 7) % 5; l.wall = l.side = q == 0 ? L_TERRACOTTA : q == 1 ? L_BRICK : q == 2 ? L_BRICK_DARK : L_STONE; l.wc = l.sc = q == 0 ? 0xFFF4ECDC : q == 1 ? 0xFFE8CDA8 : q == 2 ? 0xFFF0D8C8 : q == 3 ? 0xFFE0DCD2 : 0xFFD8C8AC; l.uvs = l.suvs = 0.5f; l.bay = 1.15f + (h >> 10) % 3 * 0.15f; l.ww = 0.5f; l.wh = 0.92f; l.wy = 0.30f; l.corn = 0.2f; } break;
    case S_SCHOOL: l.wall = l.side = L_BRICK; l.wc = l.sc = 0xFFF0D0B8; l.bay = 2.0f; l.ww = 0.74f; l.wh = 0.95f; l.wy = 0.32f; l.corn = 0.22f; break;
    case S_MARKET: l.wall = l.side = L_BRICK; l.wc = l.sc = 0xFFF4DCC0; l.bay = 2.2f; l.corn = 0.12f; break;
    case S_WARSZTAT: l.wall = L_BRICK; l.wc = 0xFFFFE2CE; l.side = L_BRICK; l.sc = 0xFFE8D0BC; l.tc = 0xFFE4DCCC; l.wf = 0xFF2C4438; l.corn = 0; break;
    case S_RESORT: { static const uint32_t F_[4] = {0xFF2E5A50, 0xFF34506E, 0xFF7A2E28, 0xFF2E5A50}; l.wall = l.side = L_SIDING; l.wc = l.sc = (h >> 7) % 3 ? 0xFFF8F4EA : 0xFFF2E8CC; l.tc = 0xFFFAF8F2; l.trim = L_WOOD_LIGHT; l.wf = F_[(h >> 9) & 3]; l.uvs = l.suvs = 0.5f; l.corn = 0; break; }
    case S_DINER: l.wall = l.side = L_TERRACOTTA; l.wc = l.sc = 0xFFF8F4EC; l.corn = 0; break;
    case S_ELEVATOR: l.wall = l.side = L_CONCRETE; l.wc = l.sc = 0xFFECE8E0; l.corn = 0; break;
    case S_STADIUM: l.wall = l.side = L_CONCRETE; l.wc = l.sc = 0xFFE8E2D6; l.corn = 0.15f; break;
    case S_GLASSHOUSE: case S_PAVILION: case S_CHAPEL: case S_LIGHTHOUSE: l.wall = l.side = b->style == S_GLASSHOUSE ? L_STONE : L_SIDING; l.wc = l.sc = 0xFFF6F2E8; l.tc = 0xFFF4F0E8; l.uvs = l.suvs = 0.8f; l.corn = 0; break;
  }
  return l;
}
float bld_height(const CBld *b) {
  switch (b->style) {
    case S_BUNGALOW: return 1.45f;
    case S_COTTAGE: case S_CABIN: return b->floors > 1 ? 2.7f : 1.45f;
    case S_BARN: case S_BOATHOUSE: return 1.9f;
    case S_MARKET: return 3.0f;
    case S_DINER: return 1.55f;
    case S_ELEVATOR: return 13.0f;
    case S_STADIUM: return 4.6f;
    case S_GLASSHOUSE: return 2.0f;
    case S_PAVILION: return 2.0f;
    case S_LIGHTHOUSE: return 1.5f;
    case S_CHAPEL: return 2.6f; case S_RESORT: return b->floors * FL + 1.15f;
    case S_SCHOOL: return b->floors * FL + 0.5f;
    case S_FACTORY: return b->floors * FL + 1.6f;
    case S_SHED: return b->floors * FL + 0.7f;
    case S_GAS: return 1.5f;
    case S_CHURCH: return 3.4f;
    case S_CIVIC: case S_BANK: case S_POLICE: case S_DEPOT: return b->floors * FL + 0.5f;
    default: return b->floors * FL + 0.25f;
  }
}

/* Nowe miasto: dom stoi dowolnie obrócony, więc buduje się go w układzie własnym (róg w (0,0), front ku +z), a gotowe
 * wierzchołki, światła, drzwi i rekwizyty trafiają na miejsce przez bl_begin/bl_end. O sąsiadach i ulicach mówi mapa. */
static const CBld *Lb; static CBld lbCopy; static int lbN; static const CBld *lbSrc;
static const signed char UB[4] = {2, 0, 1, 3}; /* ściana (tył, front, -x, +x) -> bit w ul i miejsce w sas */
static inline int lside(const Face *f) { return UB[f->nz < -0.5f ? 0 : f->nz > 0.5f ? 1 : f->nx < -0.5f ? 2 : 3]; }
void bld_local(const CBld *b, CBld *o) { *o = *b; o->x = o->z = 0; o->w = (short)(b->fw + 0.5f); o->d = (short)(b->fd + 0.5f); if (o->w < 1) o->w = 1; if (o->d < 1) o->d = 1; o->front = 1; }
static const CBld *bl_begin(int i) {
  const CBld *b = &G->b[i]; Lb = NULL; if (!G->mi) return b;
  bld_local(b, &lbCopy); Lb = &lbCopy; lbSrc = b; lbN = O ? O->n : 0;
  city_frame(b->cx, b->y, b->cz, b->yaw, b->fw / lbCopy.w, b->fd / lbCopy.d, lbCopy.w * 0.5f, lbCopy.d * 0.5f);
  return Lb;
}
static void bl_end(void) {
  if (!Lb) return;
  float c = cosf(lbSrc->yaw), s = sinf(lbSrc->yaw), kx = lbSrc->fw / Lb->w, kz = lbSrc->fd / Lb->d, ox = Lb->w * 0.5f, oz = Lb->d * 0.5f;
  for (int i = lbN; O && i < O->n; i++) {
    Vert *v = &O->v[i]; float x = (v->p[0] - ox) * kx, z = (v->p[2] - oz) * kz, nx = v->n[0], nz = v->n[2];
    v->p[0] = lbSrc->cx + x * c + z * s; v->p[1] += lbSrc->y; v->p[2] = lbSrc->cz - x * s + z * c; v->n[0] = nx * c + nz * s; v->n[2] = -nx * s + nz * c;
  }
  Lb = NULL; city_frame(0, 0, 0, 0, 0, 0, 0, 0);
}
/* ---------------------------------------------------------------- otwory elewacji
 * Ten sam kod, który stawia dom, potrafi też tylko spisać okna, witryny i drzwi (bld_open_scan), a potem postawić ścianę z prawdziwymi dziurami
 * w tych, za którymi lokale.c urządza pokoje (bld_open_set). Otwory są w układzie domu: środek w (0,0), front ku +z, prawdziwe miary. */
static struct { int mode, n, max; BldOpen *v; const u8 *use; struct { u8 side; float a, b, y0, y1, p; } cut[BLD_NOPEN]; int nc; } Op; /* mode: 0 zwykły dom, 1 spis, 2 z dziurami */
static int op_side(const Face *f) { return f->nz < -0.99f ? 0 : f->nz > 0.99f ? 1 : f->nx < -0.99f ? 2 : f->nx > 0.99f ? 3 : -1; }
static int otwor(const Face *f, float s0, float s1, float y0, float y1, float d, int kind, uint32_t col, int flip) { /* 1 = nie rysuj: tu jest dziura */
  if (!Op.mode || !Lb) return 0;
  int sd = op_side(f); if (sd < 0) return 0;
  int k = Op.n++; if (k >= Op.max) return 0;
  if (Op.mode == 2) return Op.use[k];
  V3 p = fp(f, s0, 0, d), q = fp(f, s1, 0, d); float kx = lbSrc->fw / Lb->w, kz = lbSrc->fd / Lb->d, ax = (p.x - Lb->w * 0.5f) * kx, bx = (q.x - Lb->w * 0.5f) * kx, az = (p.z - Lb->d * 0.5f) * kz, bz = (q.z - Lb->d * 0.5f) * kz;
  Op.v[k] = (BldOpen){(u8)sd, (u8)kind, (u8)flip, col, sd < 2 ? fminf(ax, bx) : fminf(az, bz), sd < 2 ? fmaxf(ax, bx) : fmaxf(az, bz), y0, y1, sd < 2 ? az : ax}; return 0;
}
/* prostokąt ściany bez dziur leżących tuż przed nim */
typedef struct { float a, b, c, d; } Rc;
static int rc_cut(const Face *f, float s0, float s1, float y0, float y1, float d, Rc *o, int max) {
  int sd = op_side(f), n = 1; o[0] = (Rc){s0, s1, y0, y1}; if (sd < 0) return 1;
  float pl = sd < 2 ? f->oz + f->nz * d : f->ox + f->nx * d, sg = sd & 1 ? 1.0f : -1.0f;
  for (int k = 0; k < Op.nc; k++) {
    if (Op.cut[k].side != sd) continue; float q = (Op.cut[k].p - pl) * sg; if (q < -0.012f || q > 0.45f) continue;
    float u = sd < 2 ? (Op.cut[k].a - f->ox) * f->ux : (Op.cut[k].a - f->oz) * f->uz, v = sd < 2 ? (Op.cut[k].b - f->ox) * f->ux : (Op.cut[k].b - f->oz) * f->uz; if (u > v) { float t = u; u = v; v = t; }
    for (int i = 0, m = n; i < m; i++) {
      Rc r = o[i]; float a = fmaxf(r.a, u), b = fminf(r.b, v), c = fmaxf(r.c, Op.cut[k].y0), e = fminf(r.d, Op.cut[k].y1); if (b - a < 1e-3f || e - c < 1e-3f) continue;
      Rc g[4]; int ng = 0; if (c - r.c > 1e-3f) g[ng++] = (Rc){r.a, r.b, r.c, c}; if (r.d - e > 1e-3f) g[ng++] = (Rc){r.a, r.b, e, r.d}; if (a - r.a > 1e-3f) g[ng++] = (Rc){r.a, a, c, e}; if (r.b - b > 1e-3f) g[ng++] = (Rc){b, r.b, c, e};
      if (!ng) { o[i] = (Rc){0, 0, 0, 0}; continue; } o[i] = g[0]; for (int j = 1; j < ng && n < max; j++) o[n++] = g[j];
    }
  }
  return n;
}
static void fq_dz(const Face *f, float s0, float s1, float y0, float y1, float d) {
  if (Op.mode == 1) return; if (Op.mode != 2 || !Op.nc) { fq(f, s0, s1, y0, y1, d); return; }
  Rc r[96]; int n = rc_cut(f, s0, s1, y0, y1, d, r, 96); for (int i = 0; i < n; i++) if (r[i].b - r[i].a > 1e-3f && r[i].d - r[i].c > 1e-3f) fq(f, r[i].a, r[i].b, r[i].c, r[i].d, d);
}
static void fbm_dz(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1, int mask) {
  if (Op.mode == 1) return; if (Op.mode != 2 || !Op.nc || !(mask & 16)) { fb_(f, s0, s1, y0, y1, d0, d1, mask); return; }
  Rc r[96]; int n = rc_cut(f, s0, s1, y0, y1, d1, r, 96); if (n == 1 && r[0].b > r[0].a) { fb_(f, s0, s1, y0, y1, d0, d1, mask); return; }
  if (mask & 15) fb_(f, s0, s1, y0, y1, d0, d1, mask & 15); for (int i = 0; i < n; i++) if (r[i].b - r[i].a > 1e-3f && r[i].d - r[i].c > 1e-3f) fq(f, r[i].a, r[i].b, r[i].c, r[i].d, d1);
}
static void fb_dz(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1) { fbm_dz(f, s0, s1, y0, y1, d0, d1, 31); }
static void drzwi_dz(const Face *f, float s0, float s1, float y0, float y1, float d, uint32_t col, int flip) { if (!otwor(f, s0, s1, y0, y1, d, BO_DOOR, col, flip)) drzwi(f, s0, s1, y0, y1, d, col, flip); }
/* szyba matowa, witraż, brama: obrazek na ścianie, a w otwartym domu prawdziwa przegroda (matowe zostają na miejscu) */
static void szyba(const Face *f, float s0, float s1, float y0, float y1, float d, float u0, float v0, float u1, float v1) { otwor(f, s0, s1, y0, y1, d, BO_FROST, 0, 0); fquv(f, s0, s1, y0, y1, d, u0, v0, u1, v1); }
static void brama(const Face *f, float s0, float s1, float y0, float y1, float d, float u, float v) { uint32_t c = P_.col; if (!otwor(f, s0, s1, y0, y1, d, BO_GATE, c, 0)) fquv(f, s0, s1, y0, y1, d, 0, 0, u, v); }
#define fq fq_dz
#define fb_ fbm_dz
#define fb fb_dz
#define drzwi drzwi_dz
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
  if (Lb) return Lb->sas[lside(f)] / 4.0f;
  int j = town_bld_at((int)floorf(f->ox + f->ux * (s + 0.5f) + f->nx * 0.5f), (int)floorf(f->oz + f->uz * (s + 0.5f) + f->nz * 0.5f));
  if (j < 0) return 0;
  const CBld *q = &G->b[j];
  return q->style == S_BUNGALOW || q->style == S_CHURCH || q->style == S_GAS || q->style == S_HOUSE ? 0 : bld_height(q);
}
static int front_tile(const Face *f, float s, float d) { if (Lb) return d < 0 ? 'U' : Lb->ul >> lside(f) & 1 ? ',' : Lb->sas[lside(f)] ? 'U' : ';'; return TT((int)floorf(f->ox + f->ux * s + f->nx * d), (int)floorf(f->oz + f->uz * s + f->nz * d)); }
/* położenie drzwi fabularnych ('D') na ścianie, -1 = brak */
static float door_tile(const Face *f, float n) {
  if (Lb) return -1;
  for (int s = 0; s < (int)n; s++) if (front_tile(f, s + 0.5f, -0.5f) == 'D') return s + 0.5f;
  return -1;
}
/* czy ściana wychodzi na ulicę (chodnik w zasięgu 3 kafli przez otwarty teren) */
static int street_side(const Face *f, float n) {
  if (Lb) return Lb->ul >> lside(f) & 1;
  int hit = 0, tot = 0;
  for (float s = 0.5f; s < n; s += 1) {
    tot++;
    for (float d = 0.5f; d < 3; d += 1) { int c = front_tile(f, s, d); if (c == ',' || c == '*' || c == 'L' || c == 'T') { hit++; break; } if (tile_kind(c) == K_BLOCK) break; }
  }
  return hit * 2 > tot;
}

/* ---------------------------------------------------------------- okna i ściany */
/* okno z pokojem w głębi (MK_DISPLAY): pięć urządzeń, każde po ciemku i z zapaloną lampą; panes = ile okien obok siebie */
static float okY = 1e9f; /* powyżej tej wysokości nie ma już pokoju: okno jest malowane, a nie wycięte */
static void okno(const Face *f, const Look *l, float s0, float s1, float y0, float y1, float out, int panes, uint32_t h, int frac, int office) {
  float w = (s1 - s0) / panes; int hole = otwor(f, s0, s1, y0, y1, out, y0 > okY ? BO_FROST : BO_WIN, 0, panes); if (y0 > okY) hole = 0;
  if (hole || Op.mode == 1) return;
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
  if (h > 2.1f) fb_(f, 0, n, h - 0.44f, h - 0.4f, 0, 0.03f, 28);
  if (brackets && c > 0.1f)
    for (float s = 0.25f; s < n; s += 0.55f) fb_(f, s - 0.045f, s + 0.045f, h - 0.4f, h - 0.17f, 0, c * 0.85f, 23);
}
/* dach płaski: papa, żwir, srebrna farba, beton. Odcień zależy od domu i jest ten sam z bliska i z daleka */
static int dachLod;
static void dach_paint(const CBld *b) {
  static const struct { short l; uint32_t c; } D[16] = {{L_ROOF, 0xFFFFFFFF}, {L_ROOF, 0xFFE4CDB8}, {L_ROOF, 0xFFC4C2C4}, {L_ROOF, 0xFFA8A29C}, {L_GRAVEL, 0xFFC8C0B4}, {L_GRAVEL, 0xFFDCD6CC}, {L_GRAVEL, 0xFFB4A084}, {L_CONCRETE, 0xFFE4D8C8}, {L_CONCRETE, 0xFFB4A898},
    {L_CONCRETE, 0xFFC49A80}, {L_GRANITE, 0xFFC8CCD0}, {L_GRANITE, 0xFFA4B0A0}, {L_CONCRETE, 0xFFA88C7C}, {L_GRANITE, 0xFFE8EAEC}, {L_ROOF, 0xFFD0DCC8}, {L_ROOF, 0xFFE8B49C}}; /* papa nowa i spłowiała, żwir szary i piaskowy, beton, czerwona papa, srebrna farba */
  int k = (int)(H32(b->seed, 9, 71) & 15); mb_paint(D[k].c, D[k].l); P_.uvs = 0.5f;
}
static void parapet_roof(const CBld *b, float h) {
  float x0 = b->x, z0 = b->z, x1 = x0 + b->w, z1 = z0 + b->d, y = h - (dachLod ? 0.10f : 0.22f), e = 0.13f, t = h + 0.012f;
  dach_paint(b); mb_quad_world(O, v3(x0, y, z0), v3(x0, y, z1), v3(x1, y, z1), v3(x1, y, z0));
  if (dachLod > 1 || b->w < 2 || b->d < 2) return;
  static const uint32_t C[4] = {0xFFD8CEBC, 0xFFB8AE9E, 0xFFC08C6C, 0xFF9A948A}; mb_paint(C[H32(b->seed, 4, 71) & 3], L_STONE); P_.uvs = 0.8f; /* czapa attyki, a pod nią mur od strony dachu */
  mb_quad_world(O, v3(x0, t, z0), v3(x0, t, z0 + e), v3(x1, t, z0 + e), v3(x1, t, z0)); mb_quad_world(O, v3(x0, t, z1 - e), v3(x0, t, z1), v3(x1, t, z1), v3(x1, t, z1 - e));
  mb_quad_world(O, v3(x0, t, z0 + e), v3(x0, t, z1 - e), v3(x0 + e, t, z1 - e), v3(x0 + e, t, z0 + e)); mb_quad_world(O, v3(x1 - e, t, z0 + e), v3(x1 - e, t, z1 - e), v3(x1, t, z1 - e), v3(x1, t, z0 + e));
  if (dachLod) return;
  mb_paint(0xFFB0A498, L_BRICK_DARK); P_.uvs = 0.8f;
  mb_quad_world(O, v3(x0, y, z0 + e), v3(x1, y, z0 + e), v3(x1, t, z0 + e), v3(x0, t, z0 + e)); mb_quad_world(O, v3(x1, y, z1 - e), v3(x0, y, z1 - e), v3(x0, t, z1 - e), v3(x1, t, z1 - e));
  mb_quad_world(O, v3(x0 + e, y, z1), v3(x0 + e, y, z0), v3(x0 + e, t, z0), v3(x0 + e, t, z1)); mb_quad_world(O, v3(x1 - e, y, z0), v3(x1 - e, y, z1), v3(x1 - e, t, z1), v3(x1 - e, t, z0));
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
static void sign_uv(int sg, int *layer, float *u, float *v) { *layer = sg >= 48 ? L_SIGNS4 + (sg - 48) / 16 : sg >= 32 ? L_SIGNS3 : sg >= 16 ? L_SIGNS2 : L_SIGNS; sg &= 15; *u = (sg % 2) * 0.5f; *v = (sg / 2) / 8.0f; }
void sign_quad(const Face *f, float c, float w, float y0, float y1, float d, int sg) {
  int L; float u, v;
  sign_uv(sg, &L, &u, &v);
  mb_paint(0xFFFFFFFF, L); P_.emis = 0.22f; P_.flags = VF_NIGHT;
  fquv(f, c - w / 2, c + w / 2, y0, y1, d, u + 0.008f, v + 0.008f, u + 0.492f, v + 0.117f);
}
/* drzwi wejściowe domu: ościeżnica, nadświetle, schodki, daszek, kinkiet */
static void house_door(const Face *f, const Look *l, float c, float H, int steps, int lamp, float a, float b) {
  const float hw = 0.26f, sill = Lb ? 0.105f : 0.06f, y1 = Lb ? 1.12f : 1.08f, dep = 0.12f; /* nowe miasto: skrzydło stoi na progu, a nie za schodkami */
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs;
  fq(f, a, c - hw, 0, H, 0); fq(f, c + hw, b, 0, H, 0); fq(f, c - hw, c + hw, y1 + 0.2f, H, 0);
  mb_paint(0xFF4A3826, L_WOOD); reveal(f, c - hw, c + hw, 0, y1 + 0.2f, dep);
  mb_paint(0xFF2A2018, L_WOOD); fq(f, c - hw - 0.01f, c + hw + 0.01f, 0, y1 + 0.21f, -dep - 0.004f); /* futryna za skrzydłem: bez szpar */
  drzwi(f, c - hw + 0.02f, c + hw - 0.02f, sill, y1, -dep, H32((int)(f->ox * 3), (int)(f->oz * 3 + c * 5), 9) % 3 ? 0xFFFFFFFF : 0xFFB8D0B8, 0);
  mb_paint(0xFFFFDCA0, L_STAINED); P_.emis = 0.3f; P_.flags = VF_NIGHT;
  fquv(f, c - hw + 0.02f, c + hw - 0.02f, y1 + 0.02f, y1 + 0.18f, -dep, 0, 0.7f, 1, 0.95f);
  mb_paint(l->tc, l->trim); /* portal */
  fb(f, c - hw - 0.1f, c - hw, 0, y1 + 0.22f, 0, 0.06f); fb(f, c + hw, c + hw + 0.1f, 0, y1 + 0.22f, 0, 0.06f);
  fb(f, c - hw - 0.16f, c + hw + 0.16f, y1 + 0.22f, y1 + 0.34f, 0, 0.16f);
  mb_paint(0xFFC0B8AA, L_STONE);
  if (Lb) { fb(f, c - hw - 0.12f, c + hw + 0.12f, -0.25f, sill, -dep, 0.24f); fb(f, c - hw - 0.18f, c + hw + 0.18f, -0.25f, 0.05f, 0.24f, 0.44f); }
  else for (int k = 0; k < steps; k++) fb(f, c - hw - 0.12f, c + hw + 0.12f, 0, 0.055f * (steps - k) + 0.05f, 0, 0.14f + k * 0.13f);
  mb_paint(0xFFC8A040, L_BRASS); if (!Lb || Op.mode != 2) fb(f, c + hw - 0.09f, c + hw - 0.06f, 0.5f, 0.56f, -dep, -dep + 0.03f);
  if (lamp) {
    V3 p = fp(f, c, y1 + 0.42f, 0.0f);
    model_add(O, MD_SCONCE, p.x, p.y, p.z, atan2f(f->nx, f->nz), 1.0f, 0);
    p = fp(f, c, y1 + 0.35f, 0.3f);
    addlight(p.x, p.y, p.z, 1.7f, 1.25f, 0.75f, 3.0f, 5);
  }
}
/* podział parteru handlowego na lokale */
typedef struct { float a, b, door; int sign, story; } Unit;
/* co jeszcze mieści się w kamienicy obok sklepu wpisanego w plan: biedna, zwykła i bogata ulica */
static int obok(const CBld *b, uint32_t r) {
  static const u8 L0[] = {0, 1, 2, 3, 4, 5, 6, 11, 12, 24, SG_LUNCH, SG_SALOON, SG_BUTCHER, SG_LOANS, SG_CANDY, SG_DRUGS, SG_PLUMBER, SG_FISH}, L2[] = {0, 1, 2, 5, 11, 12, 21, 22, 24, 25, SG_CAFE, SG_CAFETERIA, SG_DIME, SG_DRUGS, SG_RADIO, SG_FURNITURE, SG_PHOTO, SG_DENTIST, SG_ICECREAM, SG_BICYCLES, SG_TOYS, SG_OPTICIAN, SG_MENSWEAR, SG_HATS, SG_CIGARS, SG_LOCKSMITH, SG_PAINT},
    L4[] = {2, 11, 21, 22, 23, 25, SG_FURS, SG_GOWNS, SG_MENSWEAR, SG_HATS, SG_CAFE, SG_STEAK, SG_CIGARS, SG_DRUGS, SG_RISTORANTE, SG_OPTICIAN, SG_PHOTO, SG_OYSTER, SG_CANDY, SG_TOYS};
  return b->kl <= 1 ? L0[r % sizeof L0] : b->kl <= 2 ? L2[r % sizeof L2] : L4[r % sizeof L4];
}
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
    if (Lb && !(i == 0 && b->sign >= 0)) { uint32_t r = H32(b->seed + i * 37, b->z + i, 57); u[i].sign = (signed char)obok(b, r); for (int q = 0; q < 4; q++) { int zle = u[i].sign == b->sign; for (int j = 0; j < i; j++) zle |= u[j].sign == u[i].sign; if (!zle) break; u[i].sign = (signed char)obok(b, r = r * 31u + 7u); } } else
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
  static const signed char N[NSIGNS - 48] = {WIN_JADALNIA, WIN_HERBATA, WIN_JADALNIA, WIN_JADALNIA, WIN_JADALNIA, WIN_JADALNIA, WIN_JADALNIA, WIN_KONFEKCJA, WIN_KONFEKCJA, WIN_KONFEKCJA, WIN_KONFEKCJA, WIN_LOMBARD, WIN_BUTELKI, WIN_DELIKATESY, WIN_DELIKATESY, WIN_PIEKARNIA,
    WIN_MUZYKA, WIN_LOMBARD, WIN_JUBILER, WIN_LOMBARD, WIN_BUTELKI, WIN_KWIATY, WIN_MUZYKA, WIN_BUTELKI, WIN_JUBILER, WIN_JUBILER, WIN_JADALNIA, WIN_JADALNIA, WIN_JADALNIA, WIN_HERBATA, WIN_NARZEDZIA, WIN_NARZEDZIA,
    WIN_NARZEDZIA, WIN_TRAFIKA, WIN_KSIAZKI, WIN_BUTELKI, WIN_NARZEDZIA, WIN_BUTELKI, WIN_JADALNIA, WIN_LOMBARD, WIN_KSIAZKI, WIN_NARZEDZIA, WIN_KSIAZKI, WIN_KSIAZKI, WIN_KSIAZKI, WIN_DELIKATESY, WIN_DELIKATESY, WIN_BUTELKI,
    WIN_NARZEDZIA, WIN_NARZEDZIA, WIN_NARZEDZIA, WIN_KONFEKCJA, WIN_JUBILER, WIN_JUBILER, WIN_KSIAZKI, WIN_KSIAZKI, WIN_KSIAZKI, WIN_KSIAZKI, WIN_BUTELKI, WIN_NARZEDZIA, WIN_NARZEDZIA, WIN_NARZEDZIA, WIN_LOMBARD, WIN_JUBILER};
  return sign >= 48 && sign < NSIGNS ? N[sign - 48] : sign >= 0 && sign < 32 ? K[sign] : seed & 15;
}
static void shopwin(const Face *f, float s0, float s1, float y0, float y1, float d, int kind) {
  int n = (int)((s1 - s0) / (y1 - y0) + 0.5f);
  if (n < 1) n = 1;
  if (otwor(f, s0, s1, y0, y1, d, BO_SHOP, 0, kind)) return;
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
    if (s1 - s0 < 0.12f) { mb_paint(fr, L_PLASTER); P_.uvs = 0.6f; if (s1 > s0) fq(f, s0, s1, 0, tr, 0); continue; }
    mb_paint(fr, L_PLASTER); P_.uvs = 0.6f; /* cokół z płycinami */
    fq(f, s0, s1, 0, bk, 0);
    int np = (int)((s1 - s0) / 0.55f) + 1;
    for (int k = 0; k < np; k++) { float w = (s1 - s0) / np; fb(f, s0 + k * w + 0.05f, s0 + (k + 1) * w - 0.05f, 0.05f, bk - 0.05f, 0, 0.018f); }
    fb(f, s0, s1, bk, bk + 0.04f, -dep, 0.03f);
    shopwin(f, s0, s1, bk + 0.04f, gt, -dep, win_kind(u->sign, (int)(s0 * 7)));
    mb_paint(0xFFFFE8C0, L_PRISM); P_.emis = 0.24f; P_.flags = VF_NIGHT | VF_WINDOWS; /* luksfery nad witryną */
    szyba(f, s0, s1, gt + 0.04f, tr, -dep, 0, 0, floorf((s1 - s0) * 17) / 8, 0.25f);
    mb_paint(fr, L_PLASTER); P_.uvs = 0.6f;
    fb(f, s0, s1, gt, gt + 0.04f, -dep, 0.015f);
    fb(f, s0, s0 + 0.045f, bk, tr, -dep, 0.012f); fb(f, s1 - 0.045f, s1, bk, tr, -dep, 0.012f);
  }
  /* wejście cofnięte, posadzka w szachownicę */
  mb_paint(fr, L_PLASTER); P_.uvs = 0.6f;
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
  mb_paint(fr, L_PLASTER); P_.uvs = 0.6f;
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
/* ---- neony: rurki silnika (kx_neon) na emaliowanej blasze; słowo pasuje do lokalu, a barwa świeci na ścianę i chodnik */
static const uint32_t NEO[7] = {0xFFFF4A20, 0xFF5AB4FF, 0xFFFFB43C, 0xFF52F08C, 0xFFFF5A9C, 0xFFFF3428, 0xFFB08CFF};
static const char *neon_word(int sg) { /* NULL = taki lokal neonu nie wiesza */
  static const char *const A[32] = {"BAKERY", "DELI", "BARBER", "LOANS", NULL, "LAUNDRY", "CIGARS", "DRUGS", "SPAGHETTI", NULL, "HOTEL", "TAILOR", NULL, "CHOP SUEY", "TEA", NULL, NULL, NULL, "GARAGE", "HOTEL", "EAT", "FLOWERS", "BOOKS", "JEWELS", "SHOES", "MUSIC", NULL, NULL, NULL, "MOTORS", "GAS", "BILLIARDS"};
  static const char *const B[] = {"STEAKS", "CAFE", "OYSTERS", "EAT", "LUNCH", "KITCHEN", "SPAGHETTI", "HATS", "SUITS", "GOWNS", "FURS", "5-10", "DRUGS", "MEATS", "FISH", "CANDY", "RADIO", NULL, "PHOTO", "LOANS", "DENTIST", NULL, "DANCING", "BOWLING", "CINEMA", "RIALTO", "PALACE", "HOTEL", "ROOMS", "ICE CREAM", "CYCLES", "KEYS",
    "GUNS", "CIGARS", "NEWS", "PAINTS", NULL, "SODA", "CABARET", "GYM", NULL, NULL, NULL, NULL, NULL, NULL, NULL, "DANCING", "TIRES", "MOTORS", "AUTOS", NULL, "OPERA"};
  return sg >= 0 && sg < 32 ? A[sg] : sg >= 48 && sg - 48 < (int)(sizeof B / sizeof *B) ? B[sg - 48] : NULL;
}
static void neon_light(V3 p, uint32_t c, float k, float rad, float blink) { float r = (c >> 16 & 255) / 255.0f, g = (c >> 8 & 255) / 255.0f, b = (c & 255) / 255.0f; addneon(p.x, p.y, p.z, r * r * k, g * g * k, b * b * k, rad, blink); }
/* napis z rurek na blasze: najpierw malowana litera (czytelna w dzień), nad nią szkło; Z = kierunek, w który patrzy szyld */
static void neon_on(V3 c, V3 Z, const char *w, float h, int stack, uint32_t col, uint32_t farba, float blink) {
  V3 Y = v3(0, 1, 0), X = v3cross(Y, Z); KxneTube t = {farba, h * 0.085f, 1, 0, 0}, n = {col, fmaxf(0.0068f, h * 0.036f), 0, blink, mi_mid};
  if (!mi_mid) { mb_paint(farba, L_PAINT); P_.emis = 0.02f; V3 q = v3add(c, v3mul(Z, 0.003f)); if (stack) kxne_stack(O, w, q, X, Y, h, h * 0.30f, &t); else kxne_text(O, w, q, X, Y, h, &t); }
  c = v3add(c, v3mul(Z, 0.020f)); if (stack) kxne_stack(O, w, c, X, Y, h, h * 0.30f, &n); else kxne_text(O, w, c, X, Y, h, &n);
}
static void neon_blade(const Face *f, float s, float y, const char *w, uint32_t r, float top) { /* szyld na wysięgniku, prostopadle do ściany; top = dokąd wolno mu sięgnąć */
  static const uint32_t BL[6] = {0xFF1C2430, 0xFF4A1416, 0xFF14342C, 0xFF20201E, 0xFF2C2450, 0xFF3A2A18}; static const uint32_t FA[3] = {0xFFE8DCC0, 0xFFE0C070, 0xFFD8E0E0};
  if (!w) return; int n = (int)strlen(w), ci = (int)(r % 7), pion = n >= 4 && n <= 8 && !strchr(w, ' ') && (r >> 4 & 3) && top - y > n * 0.275f + 0.30f; uint32_t col = NEO[ci], ram = NEO[(ci + 1 + (r >> 7) % 5) % 7], bl = BL[(r >> 10) % 6], fa = FA[(r >> 13) % 3]; float bk = (r >> 16) % 8 == 0 ? ((r >> 20 & 63) + 1) / 65.0f : 0;
  float h = pion ? 0.21f : fminf(0.21f, 1.02f * 0.21f / kxne_width(w, 0.21f)), W = pion ? 0.36f : kxne_width(w, h) + 0.17f, Hh = pion ? n * h * 1.30f - h * 0.30f + 0.20f : h + 0.17f, d0 = 0.14f, dm = d0 + W * 0.5f, ym = y + Hh * 0.5f; int ark = pion && (r >> 23 & 1);
  mb_paint(bl, L_CARPAINT); fb(f, s - 0.036f, s + 0.036f, y, y + Hh, d0, d0 + W); if (ark) fb(f, s - 0.036f, s + 0.036f, y + Hh, y + Hh + 0.07f, d0 + W * 0.18f, d0 + W * 0.82f);
  mb_paint(0xFFB8B0A0, L_CHROME); if (!mi_mid) for (int k = 0; k < 2; k++) { float yy = k ? y + Hh : y - 0.012f; fb(f, s - 0.041f, s + 0.041f, yy, yy + 0.012f, d0 - 0.005f, d0 + W + 0.005f); }
  mb_paint(0xFF1C1C20, L_METAL); for (int k = 0; k < 2; k++) mb_beam(O, fp(f, s, y + Hh * (k ? 0.88f : 0.12f), 0), fp(f, s, y + Hh * (k ? 0.88f : 0.12f), d0 + 0.02f), 0.014f);
  if (!pion) mb_beam(O, fp(f, s, y + Hh + 0.34f, 0), fp(f, s, y + Hh, d0 + W * 0.75f), 0.007f);
  for (int q = -1; q <= 1; q += 2) {
    V3 Z = v3(f->ux * q, 0, f->uz * q), c = fp(f, s + q * 0.0375f, ym, dm); neon_on(c, Z, w, h, pion, col, fa, bk);
    KxneTube t = {ram, 0.0066f, 0, 0, mi_mid}; kxne_frame(O, v3add(c, v3mul(Z, 0.016f)), v3cross(v3(0, 1, 0), Z), v3(0, 1, 0), W - 0.045f, Hh - 0.045f, 0.06f, &t);
  }
  neon_light(fp(f, s, ym, dm + (pion ? 0.10f : 0)), col, pion ? 2.6f : 2.0f, 4.2f, bk);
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
  float k = n > 13 ? 1.75f : n > 9 ? 1.35f : 1, c = n * 0.5f, w = fminf(1.5f * k, n * 0.4f), d = -0.5f, b = h + 0.12f + 0.3f * k, t = b + 1.24f * k; int neon = r & 1;
  mb_paint(0xFF2A2C30, L_METAL);
  for (int q = -1; q <= 1; q++) { fb(f, c + q * w * 0.8f - 0.025f, c + q * w * 0.8f + 0.025f, h - 0.2f, t + 0.04f, d - 0.06f, d); if (!dachLod) mb_beam(O, fp(f, c + q * w * 0.8f, h - 0.2f, d - 0.9f * k), fp(f, c + q * w * 0.8f, h + (t - h) * 0.72f, d - 0.05f), 0.02f); }
  if (!dachLod) { mb_beam(O, fp(f, c - w * 0.8f, h - 0.1f, d - 0.03f), fp(f, c, b, d - 0.03f), 0.014f); mb_beam(O, fp(f, c + w * 0.8f, h - 0.1f, d - 0.03f), fp(f, c, b, d - 0.03f), 0.014f); if (k > 1) for (int q = 0; q < 5; q++) { float s = c + (q - 2) * w * 0.44f; mb_beam(O, fp(f, s, t + 0.02f, d + 0.02f), fp(f, s, t + 0.10f, d + 0.32f), 0.010f); mb_sphere(O, fp(f, s, t + 0.07f, d + 0.34f), 0.05f, 0.03f, 0.05f, 5); } } /* zastrzały i reflektorki nad planszą */
  if (neon) {
    int row = (r >> 3) % 8;
    static const char *const DW[8] = {"PIANOS", "COAL", "BREAD", "CIGARS", "RADIO", "MILK", "TIRES", "COFFEE"}; const char *nap = DW[row]; uint32_t col = NEO[(r >> 6) % 7], ram = NEO[((r >> 6) + 2 + (r >> 9) % 3) % 7]; float hh = fminf(0.62f * k, 2 * w * 0.92f * 0.62f / kxne_width(nap, 0.62f)), bk = (r >> 12) % 6 == 0 ? ((r >> 15 & 63) + 1) / 65.0f : 0;
    mb_paint(0xFF1C1E22, L_CORRUGATED); fb(f, c - w, c + w, (b + t) * 0.5f - hh * 0.72f, (b + t) * 0.5f + hh * 0.72f, d - 0.05f, d); /* blacha pod literami: odcina je od nieba */
    V3 Z = v3(f->nx, 0, f->nz), X = v3cross(v3(0, 1, 0), Z), q = fp(f, c, (b + t) * 0.5f, d + 0.006f); KxneTube far_ = {0xFFE0D4B8, hh * 0.085f, 1, 0, 0}, tb = {col, hh * 0.040f, 0, bk, dachLod || mi_mid}, rm = {ram, hh * 0.024f, 0, 0, dachLod || mi_mid};
    if (!dachLod) { mb_paint(0xFFE0D4B8, L_PAINT); kxne_text(O, nap, q, X, v3(0, 1, 0), hh, &far_); } q = v3add(q, v3mul(Z, 0.03f)); kxne_text(O, nap, q, X, v3(0, 1, 0), hh, &tb); kxne_frame(O, q, X, v3(0, 1, 0), 2 * w - 0.08f, hh * 1.36f, 0.14f, &rm);
    if (!dachLod) neon_light(fp(f, c, (b + t) * 0.5f, 0.5f), col, 3.2f, 6, bk);
  } else {
    mb_paint(0xFF3A2A1E, L_WOOD); fb(f, c - w, c + w, b, t, d, d + 0.04f);
    mb_paint(0xFFFFFFFF, L_POSTER1 + (int)(r >> 3) % 3); fquv(f, c - w + 0.06f, c + w - 0.06f, b + 0.06f, t - 0.06f, d + 0.046f, 0, 0, 1, 1);
    if (!dachLod) { V3 p = fp(f, c, h + 1.2f, 0.3f); addlight(p.x, p.y, p.z, 2.0f, 1.7f, 1.2f, 3, 5); }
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
static void komin(float x, float z, float y, float h, float dol) { /* dol: ile trzonu schodzi pod dach; na płaskim dachu nic, bo pod spodem jest czyjś pokój */
  mb_paint(0xFFE8D0C0, L_BRICK_DARK); P_.uvs = 1.2f; mb_box_faces(O, v3(x - 0.18f, y - dol, z - 0.18f), v3(x + 0.18f, y + h, z + 0.18f), 63 & ~4);
  mb_paint(0xFFC0B8A8, L_STONE); mb_box(O, v3(x - 0.23f, y + h, z - 0.23f), v3(x + 0.23f, y + h + 0.07f, z + 0.23f));
}
static void chimney_stack(float x, float z, float y, float h) { komin(x, z, y, h, 0.6f); } /* spadzisty dach: y przy kalenicy */

/* ---------------------------------------------------------------- ściany boczne i tylne: zwykły mur, rzadkie okna */
static void plain_side(const CBld *b, const Look *l, const Face *f, float n, float H, int street, uint32_t h) {
  int in = (int)n;
  for (int s = 0; s < in;) {
    float nh = neigh(f, s);
    int e = s + 1;
    while (e < in && fabsf(neigh(f, e) - nh) < 0.01f) e++;
    if (Lb && nh > 0) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(f, s, e, 0, nh < H - 0.01f ? nh - 0.2f : H, 0); } /* sąsiad bywa płytszy */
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
static void budka(float x, float z, float y, float hx, float hz, float h, uint32_t col, int door) { /* nadbudówka: klatka schodowa albo maszynownia windy */
  mb_paint(col, L_BRICK_DARK); P_.uvs = 0.8f; mb_box_faces(O, v3(x - hx, y, z - hz), v3(x + hx, y + h, z + hz), dachLod ? 63 & ~12 : 63 & ~4);
  mb_paint(0xFFAEACA8, L_ROOF); if (dachLod) { mb_quad_world(O, v3(x - hx, y + h, z - hz), v3(x - hx, y + h, z + hz), v3(x + hx, y + h, z + hz), v3(x + hx, y + h, z - hz)); return; }
  mb_box(O, v3(x - hx - 0.07f, y + h, z - hz - 0.07f), v3(x + hx + 0.07f, y + h + 0.06f, z + hz + 0.07f));
  if (door) { door_paint(0xFF4A4038); mb_quad(O, v3(x - 0.2f, y, z + hz + 0.01f), v3(x + 0.2f, y, z + hz + 0.01f), v3(x + 0.2f, y + 0.8f, z + hz + 0.01f), v3(x - 0.2f, y + 0.8f, z + hz + 0.01f), 0, 0, 1, 1); }
}
static void swietlik(float x, float z, float y, float hx, float hz) { /* świetlik: niska podmurówka i dwuspadowe szyby */
  mb_paint(0xFF8A8478, L_CONCRETE); mb_box_faces(O, v3(x - hx, y, z - hz), v3(x + hx, y + 0.16f, z + hz), 63 & ~4); float a = y + 0.16f, r = a + hx * 0.55f;
  mb_paint(0xFF5E7078, L_WINDOW); P_.emis = 0.10f; P_.flags = VF_NIGHT; mb_quad_world(O, v3(x - hx, a, z - hz), v3(x - hx, a, z + hz), v3(x, r, z + hz), v3(x, r, z - hz)); mb_quad_world(O, v3(x + hx, a, z + hz), v3(x + hx, a, z - hz), v3(x, r, z - hz), v3(x, r, z + hz));
  mb_paint(0xFF4A4E50, L_METAL); mb_quad_world(O, v3(x + hx, a, z - hz), v3(x - hx, a, z - hz), v3(x, r, z - hz), v3(x, r, z - hz)); mb_quad_world(O, v3(x - hx, a, z + hz), v3(x + hx, a, z + hz), v3(x, r, z + hz), v3(x, r, z + hz)); mb_beam(O, v3(x, r, z - hz), v3(x, r, z + hz), 0.02f);
  if (!dachLod) for (float q = z - hz; q <= z + hz + 0.01f; q += hz * 0.5f) { mb_beam(O, v3(x - hx, a, q), v3(x, r, q), 0.012f); mb_beam(O, v3(x + hx, a, q), v3(x, r, q), 0.012f); }
}
/* ślady ludzi i instalacji: kładka z desek od drzwi budki, leżaki i skrzynki lokatorów, wyciąg z kuchni, rura przy attyce, wentylatory fabryki */
static void roof_life(const CBld *b, float y, float cx, float cz, float hx, float hz, int mieszk) {
  uint32_t q = H32(b->seed, 21, 53); float x0 = b->x + 0.35f, z0 = b->z + 0.35f, x1 = b->x + b->w - 0.35f, z1 = b->z + b->d - 0.35f;
#define WOLNE(x, z, r) ((x) - (r) > x0 && (x) + (r) < x1 && (z) - (r) > z0 && (z) + (r) < z1 && (fabsf((x) - cx) > hx + (r) || fabsf((z) - cz) > hz + (r)))
  if (q & 1) { float a = cz + hz + 0.05f, e = fminf(z1 - 0.3f, a + 3.6f); mb_paint(0xFF9A9084, L_PLANKS); P_.uvs = 1.1f; for (float s = a; s + 0.78f < e; s += 0.82f) mb_box_faces(O, v3(cx - 0.24f, y, s), v3(cx + 0.24f, y + 0.045f, s + 0.78f), 63 & ~4); }
  if (mieszk && (q >> 1 & 3)) { float a = cx + (q & 8 ? 1 : -1) * (hx + 0.75f), c = cz + ((q >> 4 & 7) - 3) * 0.3f; if (WOLNE(a, c, 0.5f)) { static const uint32_t PL[4] = {0xFF8A3A30, 0xFF3E5A6A, 0xFFB09A5A, 0xFF5A6A48};
      for (int k = 0; k < 1 + (int)(q >> 7 & 1); k++) { float u = a, v = c + k * 0.62f; if (!WOLNE(u, v, 0.4f)) break; mb_paint(0xFF9A7A56, L_PLANKS); mb_beam(O, v3(u - 0.32f, y, v - 0.17f), v3(u + 0.30f, y + 0.46f, v - 0.17f), 0.014f); mb_beam(O, v3(u - 0.32f, y, v + 0.17f), v3(u + 0.30f, y + 0.46f, v + 0.17f), 0.014f); mb_beam(O, v3(u + 0.22f, y, v - 0.17f), v3(u - 0.22f, y + 0.24f, v - 0.17f), 0.014f); mb_beam(O, v3(u + 0.22f, y, v + 0.17f), v3(u - 0.22f, y + 0.24f, v + 0.17f), 0.014f);
        mb_paint(PL[(q >> (9 + k * 2)) & 3], L_CLOTH); V3 A = v3(u - 0.22f, y + 0.24f, v), B = v3(u - 0.02f, y + 0.17f, v), C = v3(u + 0.30f, y + 0.46f, v), w = v3(0, 0, 0.16f); V3 P[3] = {A, B, C}; for (int i = 0; i < 2; i++) { mb_quad_world(O, v3sub(P[i], w), v3add(P[i], w), v3add(P[i + 1], w), v3sub(P[i + 1], w)); mb_quad_world(O, v3add(P[i], w), v3sub(P[i], w), v3sub(P[i + 1], w), v3add(P[i + 1], w)); } } /* leżak */
      if (WOLNE(a, c - 0.55f, 0.3f)) model_add(O, q & 4096 ? MD_BOTTLECRATE : MD_CRATE, a, y, c - 0.55f, (q >> 13 & 7) * 0.4f, 0.75f, 0); } }
  if (!mieszk || b->style == S_COMMERCIAL) { /* wyciąg: kanał z blachy z kolankiem i daszkiem */
    float a = b->x + b->w * (q & 16384 ? 0.30f : 0.68f), c = b->z + b->d * (q & 32768 ? 0.62f : 0.36f); if (WOLNE(a, c, 0.6f)) { mb_paint(0xFF8E9290, L_CORRUGATED); P_.uvs = 1.4f; mb_box_faces(O, v3(a - 0.2f, y, c - 0.2f), v3(a + 0.2f, y + 0.55f, c + 0.2f), 63 & ~4); mb_box_faces(O, v3(a + 0.2f, y + 0.2f, c - 0.15f), v3(a + 0.95f, y + 0.5f, c + 0.15f), 63 & ~1); mb_cyl(O, v3(a, y + 0.55f, c), 0.13f, 0.13f, 0.45f, 9, 0); mb_cyl(O, v3(a, y + 1.04f, c), 0.24f, 0.03f, 0.12f, 9, 1); } }
  if (b->style == S_WAREHOUSE || b->style == S_FACTORY) for (int k = 0, n = (int)fminf(5, b->w / 3); k < n; k++) { float a = b->x + b->w * (k + 0.5f) / n, c = b->z + b->d * 0.5f; if (!WOLNE(a, c, 0.4f)) continue; mb_paint(0xFF9A9C98, L_CORRUGATED); mb_cyl(O, v3(a, y, c), 0.17f, 0.17f, 0.34f, 9, 0); mb_sphere(O, v3(a, y + 0.46f, c), 0.27f, 0.20f, 0.27f, 9); } /* wentylatory kuliste */
  if (q >> 16 & 1) { float a = x1 - 0.12f; mb_paint(0xFF6E5A4C, L_PAINT); mb_beam(O, v3(a, y + 0.14f, z0 + 0.2f), v3(a, y + 0.14f, z1 - 0.2f), 0.035f); mb_paint(0xFF6A5A48, L_PLANKS); for (float s = z0 + 0.6f; s < z1 - 0.4f; s += 2.2f) mb_box_faces(O, v3(a - 0.09f, y, s), v3(a + 0.09f, y + 0.10f, s + 0.1f), 63 & ~4); }
#undef WOLNE
}
/* to, co stoi na płaskim dachu: im większy dach, tym więcej; budki, zbiorniki i świetliki widać też z daleka, więc nic nie wyskakuje */
static void roof_clutter(const CBld *b, float H) {
  uint32_t h = H32(b->seed, 3, 53), g = H32(b->seed, 8, 53); float w = b->w, d = b->d, A = w * d, y = H - (dachLod ? 0.10f : 0.22f), x0 = b->x, z0 = b->z; int far = dachLod;
  float cx = x0 + w * (0.3f + (h & 3) * 0.13f), cz = z0 + d * (0.3f + (h >> 2 & 3) * 0.13f);
  int mieszk = b->style == S_TENEMENT || b->style == S_TWOFLAT || b->style == S_COMMERCIAL || b->style == S_ROWHOUSE || b->style == S_COURT, duzy = A > 110 && b->floors >= 4;
  static const uint32_t BC[4] = {0xFFD8C8B8, 0xFFB8A494, 0xFFC8B0A0, 0xFFE0D8CC};
  if (duzy) { budka(cx, cz, y, 1.3f, 1.05f, 1.55f, BC[g & 3], 1); if (A > 260) budka(x0 + w - (cx - x0), z0 + d - (cz - z0), y, 0.7f, 0.6f, 1.0f, BC[g >> 2 & 3], 1); }
  else if (A > 24) budka(cx, cz, y, 0.6f, 0.5f, 0.95f, BC[g & 3], 1);
  /* zbiornik na wodę: w rogu, za attyką */
  if (h % (duzy ? 2 : 5) == 0 && b->floors >= 3 && w >= 5 && d >= 6) { float s = duzy ? 1.7f : 1.25f, tx = g & 16 ? x0 + 1.5f * s * 0.8f : x0 + w - 1.4f * s * 0.8f, tz = g & 32 ? z0 + 1.4f * s * 0.8f : z0 + d - 1.4f * s * 0.8f;
    if (fabsf(tx - cx) > 2.0f || fabsf(tz - cz) > 2.0f) { if (!far) model_add(O, MD_TANK, tx, y, tz, 0, s, 0); else { mb_paint(0xFF9C8468, L_PLANKS); mb_cyl(O, v3(tx, y + 0.6f * s, tz), 0.6f * s, 0.58f * s, 0.9f * s, 8, 0); mb_paint(0xFFA89884, L_SHINGLE); mb_cyl(O, v3(tx, y + 1.49f * s, tz), 0.66f * s, 0.02f, 0.40f * s, 8, 0); mb_paint(0xFF4A4642, L_PAINT); mb_box_faces(O, v3(tx - 0.36f * s, y, tz - 0.36f * s), v3(tx + 0.36f * s, y + 0.62f * s, tz + 0.36f * s), 63 & ~12); } } }
  if (A > 60 && (g >> 6 & 3)) for (int k = 0, n = A > 200 ? 3 : 1 + (g >> 8 & 1); k < n; k++) { float hx = 0.45f, hz = 0.9f, sx = x0 + w * (0.22f + 0.28f * k), sz = z0 + d * (g >> (9 + k) & 1 ? 0.24f : 0.76f); if (fabsf(sx - cx) < 1.9f && fabsf(sz - cz) < 2.1f) continue; if (sx - hx < x0 + 0.4f || sx + hx > x0 + w - 0.4f || sz - hz < z0 + 0.4f || sz + hz > z0 + d - 0.4f) continue; swietlik(sx, sz, y, hx, hz); }
  if ((b->style == S_OFFICE || b->style == S_WAREHOUSE) && b->floors >= 3 && b->kl > 0 && H32(b->seed, 12, 53) % 5 == 0) { Face f; float n; side_face(b, b->front, &f, &n); if (n >= 7) roof_sign(&f, n, H, g >> 3); }
  /* kominy przy ścianach szczytowych */
  for (int k = 0, n = 1 + (int)(A / 90); k < n && k < 4; k++) komin(k & 1 ? x0 + w - 0.45f : x0 + 0.45f, z0 + d * (0.7f - 0.5f * (k >> 1) - 0.08f * (k & 1)), y, 0.7f + (g >> (12 + k) & 3) * 0.12f, 0.02f);
  if (far) return;
  /* pasy i łaty papy, żeby wielki dach nie był jednym kocem */
  if (A > 30) { mb_paint(0xFF6E6862, L_ROOF); P_.uvs = 0.5f; for (float s = 1.4f; s < w - 0.6f; s += 1.9f) mb_quad_world(O, v3(x0 + s, y + 0.006f, z0 + 0.14f), v3(x0 + s, y + 0.006f, z0 + d - 0.14f), v3(x0 + s + 0.06f, y + 0.006f, z0 + d - 0.14f), v3(x0 + s + 0.06f, y + 0.006f, z0 + 0.14f));
    for (int k = 0; k < 2 + (A > 90); k++) { float px = x0 + w * (0.15f + ((h >> (8 + k * 3)) & 7) * 0.09f), pz = z0 + d * (0.12f + ((g >> (4 + k * 3)) & 7) * 0.10f), a = 0.3f + (g >> (k * 2) & 3) * 0.16f, c = 0.4f + (h >> (k * 2) & 3) * 0.18f; if (px + a > x0 + w - 0.2f || pz + c > z0 + d - 0.2f) continue; mb_paint(k & 1 ? 0xFF8C867E : 0xFF5A5450, L_ROOF); mb_quad_world(O, v3(px, y + 0.009f, pz), v3(px, y + 0.009f, pz + c), v3(px + a, y + 0.009f, pz + c), v3(px + a, y + 0.009f, pz)); } }
  if (A > 45) roof_life(b, y, cx, cz, duzy ? 1.3f : 0.6f, duzy ? 1.05f : 0.5f, mieszk);
  mb_paint(0xFF6A6E70, L_METAL);
  for (int k = 0, n = 2 + (int)fminf(4, A / 70); k < n; k++) { uint32_t q = H32(b->seed, k, 57); float vx = x0 + 0.6f + (q & 255) / 255.0f * (w - 1.2f), vz = z0 + 0.6f + (q >> 8 & 255) / 255.0f * (d - 1.2f), vh = 0.28f + (q >> 16 & 7) * 0.04f; mb_cyl(O, v3(vx, y, vz), 0.06f, 0.06f, vh, 7, 0); mb_cyl(O, v3(vx, y + vh, vz), 0.13f, 0.02f, 0.09f, 7, 0); }
  if (mieszk && A > 40 && w > 5) { /* kamienica: sznury z praniem albo gołębnik, a nad tym druty anten */
    float lz = z0 + d * (g & 64 ? 0.18f : 0.86f); int co = g >> 20 & 3;
    if (co < 2) { mb_paint(0xFF5A4A3A, L_WOOD); for (int k = 0; k < 2; k++) { float px = k ? x0 + w - 0.9f : x0 + 0.9f; mb_beam(O, v3(px, y, lz), v3(px, y + 0.95f, lz), 0.03f); mb_beam(O, v3(px, y + 0.9f, lz - 0.35f), v3(px, y + 0.9f, lz + 0.35f), 0.02f); }
      static const uint32_t PR[5] = {0xFFE8E4DA, 0xFFD8D4C8, 0xFF9AAAB8, 0xFFB8A08A, 0xFFC8B8B0}; for (int r = -1; r <= 1; r += 2) { mb_paint(0xFFB8B0A0, L_CLOTH); mb_wire(O, v3(x0 + 0.9f, y + 0.9f, lz + r * 0.32f), v3(x0 + w - 0.9f, y + 0.9f, lz + r * 0.32f), 0.005f);
        if (b->kl <= 2) for (float s = 1.3f; s < w - 1.6f; s += 0.62f) { uint32_t q = H32(b->seed, (int)(s * 10) + r, 58); if (q & 3) continue; float hh = 0.3f + (q >> 4 & 3) * 0.09f, ww = 0.36f + (q >> 6 & 1) * 0.14f; mb_paint(PR[(q >> 8) % 5], L_CLOTH); V3 p = v3(x0 + s, y + 0.9f - hh, lz + r * 0.32f + 0.03f), e = v3(x0 + s + ww, y + 0.9f - hh, lz + r * 0.32f + 0.03f), u = v3(x0 + s + ww, y + 0.9f, lz + r * 0.32f), v = v3(x0 + s, y + 0.9f, lz + r * 0.32f); mb_quad_world(O, p, e, u, v); mb_quad_world(O, e, p, v, u); } } }
    else if (co == 2 && b->kl <= 1) { float px = x0 + w * 0.7f; mb_paint(0xFF8A6E50, L_PLANKS); P_.uvs = 1.2f; mb_box_faces(O, v3(px - 0.8f, y + 0.12f, lz - 0.4f), v3(px + 0.8f, y + 0.95f, lz + 0.4f), 63); mb_paint(0xFF5A5450, L_CORRUGATED); mb_box(O, v3(px - 0.9f, y + 0.95f, lz - 0.5f), v3(px + 0.9f, y + 1.0f, lz + 0.5f)); mb_paint(0xFF2A2A2A, L_GRATE); P_.flags = VF_ALPHATEST; mb_quad(O, v3(px - 0.7f, y + 0.35f, lz + 0.405f), v3(px + 0.7f, y + 0.35f, lz + 0.405f), v3(px + 0.7f, y + 0.85f, lz + 0.405f), v3(px - 0.7f, y + 0.85f, lz + 0.405f), 0, 0, 3, 1); }
    if (g >> 24 & 1) { mb_paint(0xFF4A443C, L_WOOD); V3 a = v3(x0 + 0.5f, y, z0 + d * 0.5f), c = v3(x0 + w - 0.5f, y, z0 + d * 0.55f); mb_beam(O, a, v3(a.x, y + 1.5f, a.z), 0.022f); mb_beam(O, c, v3(c.x, y + 1.35f, c.z), 0.022f); mb_paint(0xFF26262A, L_PAINT); V3 mid = v3((a.x + c.x) * 0.5f, y + 1.32f, (a.z + c.z) * 0.5f); mb_wire(O, v3(a.x, y + 1.48f, a.z), mid, 0.004f); mb_wire(O, mid, v3(c.x, y + 1.33f, c.z), 0.004f); }
  }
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
  float top = b->floors * FL - 0.15f; int ost = -9;
  for (int i = 0; i < k; i++) { uint32_t r = H32(b->seed + i * 7, 6, 59); const char *w = neon_word(u[i].sign); if (!w || i - ost < 2 || r / 7 % 10 >= (b->kl >= 2 ? 6u : 4u)) continue; ost = i; neon_blade(f, u[i].a + 0.25f, 1.75f, w, r, top); }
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
        if (b->style == S_HOTEL) neon_blade(&f, CLAMP(c + 1.4f, 0.2f, n - 0.2f), 2.6f, "HOTEL", H32(b->seed, 6, 59) | 48, b->floors * FL);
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
  dach_paint(b);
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
    glass(H32(seed, i, 3), 50); szyba(f, c - w, c + w, y0, y1, 0.012f, 0, 0, 1, (y1 - y0) / 1.2f);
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
    for (int q = -1; q <= 1; q++) { float dc = c + q * fminf(1.5f, (pb - pa) * 0.31f); for (int e = 0; e < 2; e++) drzwi(&f, dc + (e ? 0 : -0.40f), dc + (e ? 0.40f : 0), 0.105f, 1.22f, 0.012f, 0xFFD8B890, e); mb_paint(l->tc, L_STONE); fb(&f, dc - 0.50f, dc - 0.41f, 0, 1.30f, 0, 0.06f); fb(&f, dc + 0.41f, dc + 0.50f, 0, 1.30f, 0, 0.06f); fb(&f, dc - 0.52f, dc + 0.52f, 0, 0.10f, 0, 0.30f); }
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
  } else { roof_clutter(b, H); if (b->style == S_POLICE || b->style == S_BANK) { Face g; float m; side_face(b, b->front, &g, &m); V3 p = fp(&g, m * 0.5f, H - 0.2f, -0.55f); flagpole(p.x, p.y, p.z, 2.2f); } } /* maszt nad wejściem */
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
    mb_paint(h % 3 ? 0xFF7A8A78 : 0xFF8A5A48, L_GARAGE); brama(&f, c - w, c + w, 0, 1.15f, -0.14f, 1, 1);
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
      if (fabsf(c - dt) < bw * 0.6f) { mb_paint(0xFF6A7A70, L_GARAGE); brama(&f, c - w, c + w, 0, 1.75f, 0.012f, 2, 1); mb_paint(0xFF4A4C50, L_METAL); fb(&f, c - w - 0.1f, c + w + 0.1f, 1.75f, 1.9f, 0, 0.12f); V3 p = fp(&f, c, 2.1f, 0.6f); addlight(p.x, p.y, p.z, 2.2f, 1.8f, 1.1f, 5, 5); continue; }
      uint32_t h = H32(b->seed, i + k * 9, 71);
      mb_paint(h % 3 ? 0xFFB8C8C8 : 0xFFFFD8A0, L_MULLION); if (h % 3 == 0) { P_.emis = 0.3f; P_.flags = VF_NIGHT; }
      szyba(&f, c - w, c + w, 0.7f, H - 0.6f, 0.012f, 0, 0, w * 2, (H - 1.3f) * 0.8f);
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
    if (k == b->front) { float c = n * 0.5f; mb_paint(0xFF7A6A58, L_WOOD_LIGHT); if (!otwor(&f, c - 1.0f, c + 1.0f, 0, 1.7f, 0.03f, BO_GATE, 0xFF7A6A58, 1)) { fb(&f, c - 1.0f, c - 0.02f, 0, 1.7f, 0, 0.05f); fb(&f, c + 0.02f, c + 1.0f, 0, 1.7f, 0, 0.05f); } mb_paint(0xFF3A3C40, L_METAL); fb(&f, c - 1.6f, c + 1.6f, 1.72f, 1.8f, 0, 0.09f); V3 p = fp(&f, c, 1.95f, 0.5f); addlight(p.x, p.y, p.z, 1.8f, 1.5f, 0.9f, 4.5f, 5); }
    else for (float s = 1; s < n - 0.6f; s += 2.2f) { mb_paint(0xFFA8B4B4, L_MULLION); szyba(&f, s, s + 1.0f, H - 0.95f, H - 0.4f, 0.012f, 0, 0, 1, 0.5f); }
  }
  gable_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, fminf(b->w, b->d) * 0.2f, b->w >= b->d, L_CORRUGATED, 0xFFA89888, l->wall, l->wc, 0.25f);
}
static void style_theatre(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  mb_paint(0xFF4A2A28, L_MARBLE); P_.uvs = 0.5f; fq(&f, 0, n, 0, FL, 0);
  for (int q = -2; q <= 2; q++) { drzwi(&f, c + q * 0.62f - 0.28f, c + q * 0.62f + 0.28f, 0.06f, 1.15f, 0.012f, 0xFFE0B878, 0); mb_paint(0xFFC8A860, L_BRASS); fb(&f, c + q * 0.62f - 0.31f, c + q * 0.62f - 0.28f, 0.06f, 1.15f, 0, 0.03f); }
  for (int q = -1; q <= 1; q += 2) { float s = c + q * 2.6f; mb_paint(0xFFC8A860, L_BRASS); fb(&f, s - 0.44f, s + 0.44f, 0.22f, 1.28f, 0, 0.03f); mb_paint(0xFFFFFFFF, q < 0 ? L_POSTER1 : L_POSTER3); P_.emis = 0.1f; P_.flags = VF_NIGHT; fquv(&f, s - 0.4f, s + 0.4f, 0.26f, 1.24f, 0.034f, 0, 0, 1, 1); }
  /* markiza z żarówkami */
  float mw = fminf(3.0f, n * 0.4f), md = 1.55f;
  mb_paint(0xFF2A2024, L_PAINT); fb(&f, c - mw, c + mw, 1.42f, 2.0f, 0, md);
  sign_quad(&f, c, mw * 1.7f, 1.5f, 1.92f, md + 0.012f, b->sign >= 0 ? b->sign : 17);
  for (int q = 0; q < 2; q++) { float y = q ? 1.965f : 1.455f; kxne_bulbs(O, fp(&f, c - mw + 0.06f, y, md + 0.002f), fp(&f, c + mw - 0.06f, y, md + 0.002f), v3(f.nx, 0, f.nz), 0.15f, 0.024f, 0xFFFFD890, 1, mi_mid); for (int e = -1; e <= 1; e += 2) kxne_bulbs(O, fp(&f, c + e * (mw + 0.002f), y, 0.1f), fp(&f, c + e * (mw + 0.002f), y, md - 0.04f), v3(f.ux * e, 0, f.uz * e), 0.15f, 0.024f, 0xFFFFD890, 1, mi_mid); }
  mb_paint(0xFFFFE8B8, L_WHITE); P_.emis = 0.45f; mb_quad_world(O, fp(&f, c - mw + 0.1f, 1.415f, md - 0.1f), fp(&f, c + mw - 0.1f, 1.415f, md - 0.1f), fp(&f, c + mw - 0.1f, 1.415f, 0.1f), fp(&f, c - mw + 0.1f, 1.415f, 0.1f));
  V3 p = fp(&f, c, 1.2f, 0.9f); addlight(p.x, p.y, p.z, 3.4f, 2.6f, 1.5f, 5.5f, 0);
  /* pionowy szyld */
  { const char *w = b->sign == 17 ? "MAJESTIC" : neon_word(b->sign); if (!w) w = "RIALTO"; int m = (int)strlen(w); float y0 = 2.35f, y1 = H + 1.2f, h = fminf(0.62f, (y1 - y0 - 0.36f) / (m * 1.30f - 0.30f)); uint32_t col = NEO[(b->seed >> 3) % 7], ram = NEO[((b->seed >> 3) + 2) % 7]; float ym = (y0 + y1) * 0.5f;
    mb_paint(0xFF5A1418, L_CARPAINT); fb(&f, c - 0.1f, c + 0.1f, y0, y1, 0.15f, 0.95f); mb_paint(0xFFC8A860, L_BRASS); fb(&f, c - 0.12f, c + 0.12f, y0 - 0.04f, y0, 0.12f, 0.98f); fb(&f, c - 0.12f, c + 0.12f, y1, y1 + 0.05f, 0.12f, 0.98f); fb(&f, c - 0.07f, c + 0.07f, y1 + 0.05f, y1 + 0.16f, 0.32f, 0.78f);
    for (int q = -1; q <= 1; q += 2) { V3 Z = v3(f.ux * q, 0, f.uz * q), at = fp(&f, c + q * 0.1015f, ym, 0.55f); neon_on(at, Z, w, h, 1, col, 0xFFE8D8B0, 0); KxneTube t = {ram, 0.009f, 0, 0, mi_mid}; kxne_frame(O, v3add(at, v3mul(Z, 0.016f)), v3cross(v3(0, 1, 0), Z), v3(0, 1, 0), 0.60f, y1 - y0 - 0.20f, 0.10f, &t);
      for (int e = 0; e < 2; e++) kxne_bulbs(O, fp(&f, c + q * 0.1f, y0 + 0.08f, e ? 0.905f : 0.195f), fp(&f, c + q * 0.1f, y1 - 0.08f, e ? 0.905f : 0.195f), Z, 0.17f, 0.024f, 0xFFFFD890, 1, mi_mid); }
    kxne_bulbs(O, fp(&f, c, y0 + 0.08f, 0.95f), fp(&f, c, y1 - 0.08f, 0.95f), v3(f.nx, 0, f.nz), 0.17f, 0.03f, 0xFFFFD890, 1, mi_mid);
    neon_light(fp(&f, c, ym, 1.25f), col, 5.0f, 7, 0); neon_light(fp(&f, c, y0 + 0.5f, 1.25f), 0xFFFFC878, 3.0f, 5, 0); }
  for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 0, 0, b->seed + (int)y, 24);
  cornice(&f, l, n, H, 1);
  sides(b, l, H, 1);
  parapet_roof(b, H); roof_clutter(b, H);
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
      mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.28f; P_.flags = VF_NIGHT; szyba(&s, c - 0.29f, c + 0.29f, 0.88f, H - 0.85f, 0.036f, 0, 0, 1, 1);
      mb_paint(l->wc, l->wall); fb(&s, i * m / nb - 0.14f, i * m / nb + 0.14f, 0, H - 0.5f, 0, 0.35f);
    }
  }
  gable_roof(x0, z0, x1, z1, H, rise, !ns, L_SHINGLE, 0xFFB0B8B8, l->wall, l->wc, 0.2f);
  /* fasada: portal, rozeta, wieża z iglicą */
  float dt = door_tile(&f, n), c = dt >= 0 ? dt : n * 0.5f;
  mb_paint(0xFFD8D0C0, L_STONE); fb(&f, c - 0.75f, c + 0.75f, 0, 1.75f, 0, 0.16f);
  drzwi(&f, c - 0.5f, c, 0.12f, 1.35f, 0.165f, 0xFFE0C8A0, 0); drzwi(&f, c, c + 0.5f, 0.12f, 1.35f, 0.165f, 0xFFE0C8A0, 1);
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
  const int otw = Op.mode == 2; /* prawdziwa sala stoi za witryną: bez atrapy */
  if (!otw) {
  mb_paint(0xFFFFFFFF, L_CHECKER); P_.uvs = 0.6f; mb_quad_world(O, fp(&f, 0, 0.07f, 0), fp(&f, n, 0.07f, 0), fp(&f, n, 0.07f, -dep), fp(&f, 0, 0.07f, -dep));
  mb_paint(0xFFF0E8D8, L_PLASTER); mb_quad_world(O, fp(&f, 0, top, 0), fp(&f, n, top, 0), fp(&f, n, top, -dep), fp(&f, 0, top, -dep));
  mb_paint(0xFFE8D8B8, L_PLASTER); fq(&f, 0, n, 0, top, -dep); mb_quad_world(O, fp(&f, 0.02f, 0, 0), fp(&f, 0.02f, 0, -dep), fp(&f, 0.02f, top, -dep), fp(&f, 0.02f, top, 0)); mb_quad_world(O, fp(&f, n - 0.02f, 0, -dep), fp(&f, n - 0.02f, 0, 0), fp(&f, n - 0.02f, top, 0), fp(&f, n - 0.02f, top, -dep));
  static const uint32_t CC[4] = {0xFF6A1C22, 0xFF1E3A5A, 0xFFB8AC90, 0xFF2A4A34};
  int nc = (int)(n / 3);
  for (int i = 0; i < nc; i++) { float s = (i + 0.5f) * n / nc; V3 p = fp(&f, s, 0.07f, -1.9f); model_add(O, MD_CAR, p.x, p.y, p.z, atan2f(-f.uz, f.ux) + 0.5f, 1.0f, CC[i % 4]); p = fp(&f, s, 1.3f, -1.4f); addlight(p.x, p.y, p.z, 2.6f, 2.3f, 1.7f, 4.0f, 0); }
  }
  mb_paint(0xFF3A3C40, L_CHROME); /* smukłe słupki witryny */
  int nm = (int)(n / 1.5f);
  for (int i = 0; i <= nm; i++) { float s = i * n / nm; if (fabsf(s - c) < 0.35f) continue; fb(&f, CLAMP(s - 0.025f, 0, n), CLAMP(s + 0.025f, 0, n), 0.07f, top, -0.05f, 0.02f); }
  mb_paint(0xFF22252A, L_PAINT); fb(&f, 0, c - 0.32f, 0, 0.2f, -0.06f, 0.03f); fb(&f, c + 0.32f, n, 0, 0.2f, -0.06f, 0.03f);
  drzwi(&f, c - 0.3f, c + 0.3f, 0.07f, 1.15f, -0.02f, 0xFFE8E0D0, 0);
  mb_paint(0xFF1E3A5A, L_PLASTER); P_.uvs = 0.6f; fb(&f, 0, n, top, top + 0.5f, 0, 0.12f); sign_quad(&f, n * 0.5f, 2.0f, top + 0.02f, top + 0.48f, 0.125f, b->sign >= 0 ? b->sign : 29);
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, top + 0.5f, 2.0f, 0);
  floor_row(&f, l, 0, n, 2.0f, H - 2.0f, 1, 0, b->seed, 40);
  cornice(&f, l, n, H, 1);
  neon_blade(&f, 0.4f, 2.2f, "MOTORS", H32(b->seed, 6, 59) | 48, H);
  sides(b, l, H, 1);
  parapet_roof(b, H); roof_clutter(b, H);
}
static void style_garage(const CBld *b, const Look *l, float H) {
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float dt = door_tile(&f, n);
  int nb = (int)(n / 3.2f);
  if (nb < 2) nb = 2;
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, 0, FL + 0.3f, 0);
  for (int i = 0; i < nb; i++) { float c = (i + 0.5f) * n / nb; if (dt >= 0 && fabsf(dt - c) < 1.3f) { drzwi(&f, dt - 0.28f, dt + 0.28f, 0.05f, 1.1f, 0.012f, 0xFFE8E0D0, 0); okno(&f, l, dt + 0.5f, dt + 1.2f, 0.4f, 1.1f, 0.012f, 2, 3, 90, 1); continue; } mb_paint(0xFF4A5A6A, L_GARAGE); brama(&f, c - 1.1f, c + 1.1f, 0, 1.45f, 0.012f, 2, 1); mb_paint(0xFFC8C0B0, L_STONE); fb(&f, c - 1.22f, c - 1.1f, 0, 1.55f, 0, 0.07f); fb(&f, c + 1.1f, c + 1.22f, 0, 1.55f, 0, 0.07f); fb(&f, c - 1.22f, c + 1.22f, 1.45f, 1.57f, 0, 0.09f); V3 p = fp(&f, c, 1.6f, 0.6f); addlight(p.x, p.y, p.z, 2.0f, 1.6f, 1.0f, 4.5f, 5); }
  sign_quad(&f, n * 0.5f, 2.2f, FL + 0.32f, FL + 0.86f, 0.05f, b->sign >= 0 ? b->sign : 18);
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, FL + 0.3f, H, 0);
  cornice(&f, l, n, H, 0);
  sides(b, l, H, 1);
  parapet_roof(b, H);
  roof_clutter(b, H);
}

/* ---------------------------------------------------------------- style nowego miasta
 * Każdy ma kilka odmian z ziarna domu: inny dach, ganek, wieżyczkę, barwę. far = 1: z daleka bez drobiazgów. */
static void wall_side(const CBld *b, const Look *l, int k, float H, int far, int lit) { /* bok albo tył domu wolnostojącego */
  Face f; float n; side_face(b, k, &f, &n); float nh = neigh(&f, 0);
  if (nh >= H) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(&f, 0, n, 0, H, 0); return; }
  if (far) { if (nh > 0) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(&f, 0, n, 0, H, 0); } else wall_far(&f, l, n, 0, H); return; }
  for (float y = 0; y < H - 0.3f; y += FL) { float fh = y + FL > H - 0.3f ? H - y : FL; if (nh > 0) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(&f, 0, n, y, y + fh, 0); } else floor_row(&f, l, 0, n, y, fh, street_side(&f, n) && y < 3, 1, b->seed + k * 11 + (int)(y * 3), lit); }
}
static void dormer(const Face *f, const Look *l, float c, float w, float y, float back, uint32_t rc, uint32_t h, int far) { /* lukarna: ścianka z oknem i daszek; back = cofnięcie ściany od lica */
  const float hh = 0.72f, ri = w * 0.75f; float d0 = -back, d1 = -back - 1.1f;
  mb_paint(l->tc, L_SIDING); P_.uvs = 0.8f; fq(f, c - w, c + w, y, y + hh, d0);
  mb_quad_world(O, fp(f, c + w, y, d0), fp(f, c + w, y, d1), fp(f, c + w, y + hh, d1), fp(f, c + w, y + hh, d0)); mb_quad_world(O, fp(f, c - w, y, d1), fp(f, c - w, y, d0), fp(f, c - w, y + hh, d0), fp(f, c - w, y + hh, d1));
  V3 a = fp(f, c - w - 0.08f, y + hh - 0.05f, d0 + 0.1f), e = fp(f, c + w + 0.08f, y + hh - 0.05f, d0 + 0.1f), t = fp(f, c, y + hh + ri, d0 + 0.1f), a2 = fp(f, c - w - 0.08f, y + hh - 0.05f, d1), e2 = fp(f, c + w + 0.08f, y + hh - 0.05f, d1), t2 = fp(f, c, y + hh + ri, d1);
  mb_paint(l->tc, L_SIDING); mb_quad_world(O, fp(f, c - w, y + hh - 0.02f, d0), fp(f, c + w, y + hh - 0.02f, d0), fp(f, c, y + hh + ri - 0.06f, d0), fp(f, c, y + hh + ri - 0.06f, d0));
  mb_paint(rc, L_SHINGLE); P_.uvs = 0.8f; mb_quad_world(O, a2, a, t, t2); mb_quad_world(O, e, e2, t2, t);
  if (!far) okno(f, l, c - w * 0.62f, c + w * 0.62f, y + 0.14f, y + hh - 0.06f, d0 + 0.012f, w > 0.45f ? 2 : 1, h, 40, 0);
}
/* dach mansardowy: strome boki z lukarnami, płaski wierzch */
static void mansard(const CBld *b, const Look *l, float H, float hh, uint32_t rc, int sidesToo, int far) {
  float in = 0.55f, x0 = b->x, z0 = b->z, x1 = x0 + b->w, z1 = z0 + b->d, sx = sidesToo ? in : 0;
  V3 a = v3(x0, H, z0), e = v3(x0, H, z1), c = v3(x1, H, z1), g = v3(x1, H, z0), A = v3(x0 + sx, H + hh, z0 + sx), E = v3(x0 + sx, H + hh, z1 - in), C = v3(x1 - sx, H + hh, z1 - in), D = v3(x1 - sx, H + hh, z0 + sx);
  mb_paint(rc, L_SHINGLE); P_.uvs = 0.9f; mb_quad_world(O, e, c, C, E);
  if (sidesToo) { mb_quad_world(O, a, e, E, A); mb_quad_world(O, c, g, D, C); mb_quad_world(O, g, a, A, D); }
  else { mb_paint(l->sc, l->side); P_.uvs = l->suvs; mb_quad_world(O, a, e, E, A); mb_quad_world(O, c, g, D, C); mb_quad_world(O, g, a, A, D); }
  dach_paint(b); mb_quad_world(O, A, E, C, D);
  Face f; float n; side_face(b, b->front, &f, &n); int k = (int)(n / 2.4f + 0.5f); if (k < 1) k = 1;
  for (int i = 0; i < k; i++) dormer(&f, l, (i + 0.5f) * n / k, 0.40f, H + 0.12f, 0.10f, rc, H32(b->seed, i, 91), far);
  if (!far) { mb_paint(0xFF4A5A50, L_METAL); fb_(&f, 0, n, H + hh - 0.02f, H + hh + 0.07f, -in - 0.02f, -in + 0.06f, 27); }
}
static void walec(const CBld *b, float x, float z, float y, float r, float h, int seg, int caps) { /* walec; gdy w domu stoją prawdziwe pokoje, tylko to, co wystaje poza obrys */
  if (Op.mode != 2) { mb_cyl(O, v3(x, y, z), r, r, h, seg, caps); return; }
  const float e = 0.17f, X0 = b->x + e, X1 = b->x + b->w - e, Z0 = b->z + e, Z1 = b->z + b->d - e; const int n = 28;
  for (int i = 0; i < n; i++) {
    float a = i * 2 * PI_F / n, q = (i + 1) * 2 * PI_F / n, ca = cosf(a), sa = sinf(a), cq = cosf(q), sq = sinf(q), mx = x + (ca + cq) * 0.5f * r, mz = z + (sa + sq) * 0.5f * r; if (mx > X0 && mx < X1 && mz > Z0 && mz < Z1) continue;
    V3 p = v3(x + ca * r, y, z + sa * r), s = v3(x + cq * r, y, z + sq * r), t = s, u = p; t.y += h; u.y += h; mb_quad_world(O, s, p, u, t);
    if (caps & 2) mb_tri(O, u, v3(x, y + h, z), t, 0, 0, 0); if (caps & 1) mb_tri(O, s, v3(x, y, z), p, 0, 0, 0);
  }
}
static void turret(const CBld *b, float x, float z, float r, float y0, float y1, const Look *l, uint32_t rc, int far) { /* okrągła wieżyczka narożna */
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; walec(b, x, z, y0, r, y1 - y0, far ? 8 : 14, 0);
  mb_paint(l->tc, l->trim); if (!far) for (float y = y0 + FL; y < y1; y += FL) walec(b, x, z, y - 0.06f, r + 0.05f, 0.1f, 14, Op.mode == 2 ? 0 : 3);
  mb_cyl(O, v3(x, y1 - 0.12f, z), r + 0.12f, r + 0.12f, 0.14f, far ? 8 : 14, 3);
  if (!far) for (float y = y0; y < y1 - 1.2f; y += FL) for (int k = 0; k < 8; k++) { float a = k * 0.785f + 0.39f, ca = cosf(a), sa = sinf(a), R = r * 0.985f + 0.012f; if (Op.mode == 2 && x + ca * r > b->x + 0.17f && x + ca * r < b->x + b->w - 0.17f && z + sa * r > b->z + 0.17f && z + sa * r < b->z + b->d - 0.17f) continue; Face q = {x + ca * R - sa * 0.26f, z + sa * R + ca * 0.26f, sa, -ca, ca, sa}; okno(&q, l, 0.03f, 0.49f, y + 0.34f, y + 1.24f, 0, 1, H32((int)(x * 9), k, (int)(y * 5)), 30, 0); }
  mb_paint(rc, L_SHINGLE); P_.uvs = 0.9f; mb_cyl(O, v3(x, y1, z), r + 0.2f, 0.02f, r * 2.3f, far ? 8 : 14, 0);
  mb_paint(0xFFC8A860, L_BRASS); if (!far) mb_cyl(O, v3(x, y1 + r * 2.25f, z), 0.025f, 0.008f, 0.6f, 6, 0);
}
static const uint32_t RC_[6] = {0xFFB8C0C0, 0xFFD8C4B4, 0xFFB0C4B0, 0xFFC4B8C0, 0xFFE0B8A0, 0xFFA8B0B8};
static void style_rowh(const CBld *b, const Look *l, float H, int far) { /* kamienica z wysokim gankiem i wykuszem */
  Face f; float n; side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61); int kind = h % 3; /* 0 gzyms, 1 mansarda, 2 schodkowy szczyt */
  float c = (h >> 3) % 3 ? ((h >> 3) & 1 ? 0.75f : n - 0.75f) : n * 0.5f; if (n < 3) c = n * 0.5f;
  if (far) wall_far(&f, l, n, 0, H);
  else {
    float a = CLAMP(c - 0.55f, 0, n), e = CLAMP(c + 0.55f, 0, n);
    if (a > 0.5f) floor_row(&f, l, 0, a, 0, FL, 1, 0, b->seed, 36); else if (a > 0) { mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, a, 0, FL, 0); }
    if (n - e > 0.5f) floor_row(&f, l, e, n, 0, FL, 1, 0, b->seed + 9, 36); else if (e < n) { mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, e, n, 0, FL, 0); }
    house_door(&f, l, c, FL, 4, 1, a, e);
    for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, y < 4.6f, 0, b->seed + (int)(y * 3), 36);
    mb_paint(l->tc, l->trim); fb_(&f, 0, n, FL - 0.08f, FL, 0, 0.05f, 28);
    if (n >= 5 && fabsf(c - n * 0.5f) > 1) oriel(&f, l, c < n * 0.5f ? n * 0.68f : n * 0.32f, 0.3f, FL * (b->floors - (kind == 1 ? 0 : 1)) + 0.3f, b->seed);
    /* żeliwna balustrada przedogródka */
    mb_paint(0xFF1E2024, L_METAL); for (int q = 0; q < 2; q++) { float s = c + (q ? 0.46f : -0.46f); for (int k = 0; k < 4; k++) fb_(&f, s - 0.012f, s + 0.012f, 0, 0.55f - k * 0.05f, 0.12f + k * 0.14f, 0.144f + k * 0.14f, 19); mb_beam(O, fp(&f, s, 0.56f, 0.1f), fp(&f, s, 0.40f, 0.6f), 0.014f); }
  }
  for (int k = 0; k < 4; k++) if (k != b->front) { Face s; float m; side_face(b, k, &s, &m); if (far) wall_side(b, l, k, H, 1, 30); else plain_side(b, l, &s, m, H, street_side(&s, m), h >> k); }
  if (kind == 1) { cornice(&f, l, n, H, !far); mansard(b, l, H, 1.35f, RC_[(h >> 9) % 6], 0, far); }
  else {
    cornice(&f, l, n, H, !far); parapet_roof(b, H); roof_clutter(b, H);
    if (kind == 2) { mb_paint(l->wc, l->wall); P_.uvs = l->uvs; for (int k = 0; k < 3; k++) fb(&f, n * (0.16f + k * 0.12f), n * (0.84f - k * 0.12f), H + k * 0.3f - 0.01f, H + (k + 1) * 0.3f, -0.18f, 0); mb_paint(l->tc, l->trim); fb(&f, n * 0.36f, n * 0.64f, H + 0.88f, H + 0.97f, -0.22f, 0.05f); }
  }
  komin(b->x + 0.45f, b->z + b->d * 0.45f, H, 1.0f + (kind == 1), 0.24f);
}
static void porch(const Face *f, float a, float b, float d, float y1, int posts, uint32_t col, uint32_t roof, int far) { /* ganek na słupkach */
  mb_paint(0xFFB8A890, L_WOODFLOOR); P_.uvs = 0.8f; fb_(f, a, b, 0, 0.12f, 0, d, 27);
  mb_paint(roof, L_SHINGLE); P_.uvs = 0.8f; mb_quad_world(O, fp(f, a - 0.12f, y1, d + 0.12f), fp(f, b + 0.12f, y1, d + 0.12f), fp(f, b + 0.12f, y1 + 0.42f, 0), fp(f, a - 0.12f, y1 + 0.42f, 0));
  mb_paint(col, L_WOOD_LIGHT); mb_quad_world(O, fp(f, a - 0.12f, y1 - 0.01f, 0), fp(f, b + 0.12f, y1 - 0.01f, 0), fp(f, b + 0.12f, y1 - 0.01f, d + 0.12f), fp(f, a - 0.12f, y1 - 0.01f, d + 0.12f)); fb_(f, a - 0.12f, b + 0.12f, y1 - 0.12f, y1, d - 0.02f, d + 0.12f, 27);
  if (far) return;
  for (int k = 0; k < posts; k++) { float s = a + 0.08f + (b - a - 0.16f) * k / (posts - 1); fb_(f, s - 0.05f, s + 0.05f, 0.12f, y1 - 0.12f, d - 0.12f, d - 0.02f, 19 | 32); }
  float mid = (a + b) * 0.5f;
  for (int q = 0; q < 2; q++) { float s0 = q ? mid + 0.4f : a + 0.08f, s1 = q ? b - 0.08f : mid - 0.4f; if (s1 - s0 < 0.3f) continue; fb_(f, s0, s1, 0.50f, 0.55f, d - 0.09f, d - 0.05f, 28); int nb = (int)((s1 - s0) / 0.16f); for (int k = 1; k < nb; k++) { float s = s0 + (s1 - s0) * k / nb; fb_(f, s - 0.012f, s + 0.012f, 0.12f, 0.50f, d - 0.082f, d - 0.058f, 19); } }
  mb_paint(0xFFB8B4AC, L_STONE); fb_(f, mid - 0.4f, mid + 0.4f, 0, 0.06f, d, d + 0.22f, 27);
}
static void style_cottage(const CBld *b, const Look *l, float H, int far) { /* drewniany domek: szczyt do ulicy albo wzdłuż, ganek */
  Face f; float n; side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61), rc = RC_[(h >> 4) % 6]; int gab = b->style == S_FARMHOUSE ? (h & 1) : (h % 3 != 0), log = b->style == S_CABIN; float ri = (gab ? b->w : b->d) * (log ? 0.30f : 0.36f), c = n * ((h >> 8) % 3 == 0 ? 0.3f : 0.5f);
  if (ri > 2.4f) ri = 2.4f;
  if (far) wall_far(&f, l, n, 0, H);
  else {
    float a = CLAMP(c - 0.5f, 0, n), e = CLAMP(c + 0.5f, 0, n);
    if (a > 0) floor_row(&f, l, 0, a, 0, fminf(H, FL), 1, 0, b->seed, 45);
    if (e < n) floor_row(&f, l, e, n, 0, fminf(H, FL), 1, 0, b->seed + 5, 45);
    house_door(&f, l, c, fminf(H, FL), 1, 1, a, e);
    if (H > FL + 0.1f) floor_row(&f, l, 0, n, FL, H - FL, 1, 0, b->seed + 8, 45);
  }
  for (int k = 0; k < 4; k++) if (k != b->front) wall_side(b, l, k, H, far, 40);
  gable_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, ri, !gab, L_SHINGLE, rc, l->wall, l->wc, 0.24f);
  if (!far) {
    Face q; float m; int k0 = gab ? b->front : 2; side_face(b, k0, &q, &m); if (ri > 1.0f) okno(&q, l, m * 0.5f - 0.27f, m * 0.5f + 0.27f, H + 0.12f, H + 0.72f, 0.012f, 1, h, 40, 0);
    if (!gab && !log && n > 4) dormer(&f, l, n * 0.5f, 0.45f, H + 0.25f, 0.55f, rc, h, 0);
    mb_paint(l->tc, l->trim); for (int k = 0; k < 4; k++) { float x = k & 1 ? b->x + b->w : b->x, z = k & 2 ? b->z + b->d : b->z; mb_box(O, v3(x - 0.06f, 0, z - 0.06f), v3(x + 0.06f, H, z + 0.06f)); } /* listwy narożne */
    if (log) { mb_paint(0xFF7A5A3E, L_BARK); for (int k = 0; k < 4; k++) { Face s; float w; side_face(b, k, &s, &w); for (float y = 0.12f; y < H; y += 0.24f) for (int q2 = 0; q2 < 2; q2++) fb_(&s, q2 ? w : -0.18f, q2 ? w + 0.18f : 0, y - 0.09f, y + 0.09f, -0.2f, 0.0f, 31); } }
  }
  if (b->style == S_FARMHOUSE || (h >> 6) % 3) porch(&f, b->style == S_FARMHOUSE ? 0 : CLAMP(c - 1.3f, 0, n), b->style == S_FARMHOUSE ? n : CLAMP(c + 1.3f, 0, n), 1.15f, 1.25f, n > 5 ? 5 : 4, l->tc, rc, far);
  chimney_stack(b->x + b->w * 0.72f, b->z + b->d * 0.5f, H + ri * 0.6f, 0.9f);
}
static void style_mansion(const CBld *b, const Look *l, float H, int far) { /* rezydencja: wieżyczka, mansarda albo wysoki dach, portyk */
  Face f; float n; side_face(b, b->front, &f, &n);
  uint32_t h = H32(b->seed, 7, 61), rc = RC_[(h >> 4) % 6]; int kind = h % 3; float c = n * 0.5f;
  if (far) wall_far(&f, l, n, 0, H);
  else {
    float a = c - 0.75f, e = c + 0.75f;
    floor_row(&f, l, 0, a, 0, FL, 1, 0, b->seed, 45); floor_row(&f, l, e, n, 0, FL, 1, 0, b->seed + 4, 45); house_door(&f, l, c, FL, 4, 1, a, e);
    for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 1, 0, b->seed + (int)(y * 3), 45);
    mb_paint(l->tc, l->trim); fb_(&f, 0, n, FL - 0.06f, FL + 0.05f, 0, 0.07f, 28);
    for (float y = 0; y < H - 0.4f; y += 0.42f) for (int q = 0; q < 2; q++) fb_(&f, q ? n - 0.32f : 0, q ? n : 0.32f, y, y + 0.36f, 0, 0.045f, 31); /* boniowane naroża */
  }
  for (int k = 0; k < 4; k++) if (k != b->front) wall_side(b, l, k, H, far, 40);
  columns(&f, c - 1.15f, c + 1.15f, far ? 2 : 4, 0.1f, FL + 0.05f, 1.0f, 0.11f, 0xFFF4EEE2);
  mb_paint(0xFFECE6DA, L_STONE); fb(&f, c - 1.4f, c + 1.4f, FL + 0.05f, FL + 0.32f, 0, 1.2f); fb(&f, c - 1.4f, c + 1.4f, 0, 0.1f, 0, 1.25f);
  if (!far) { for (int k = 0; k < 9; k++) { float s = c - 1.3f + k * 0.325f; fb_(&f, s - 0.03f, s + 0.03f, FL + 0.32f, FL + 0.62f, 1.05f, 1.12f, 19); } fb_(&f, c - 1.38f, c + 1.38f, FL + 0.62f, FL + 0.68f, 1.03f, 1.14f, 31); }
  if (kind == 1) { hip_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, fminf(b->w, b->d) * 0.32f, L_SHINGLE, rc, 0.3f); for (int q = -1; q <= 1; q += 2) dormer(&f, l, c + q * n * 0.22f, 0.45f, H + 0.35f, 0.7f, rc, h >> (4 + q), far); }
  else { cornice(&f, l, n, H, !far); mansard(b, l, H, 1.5f, rc, 1, far); }
  if (kind != 2 && b->w >= 8) { V3 p = fp(&f, h & 64 ? n - 0.5f : 0.5f, 0, -0.5f); turret(b, p.x, p.z, 1.25f, 0, H + 1.0f, l, rc, far); }
  chimney_stack(b->x + b->w * 0.2f, b->z + b->d * 0.4f, H + 0.6f, 1.9f); chimney_stack(b->x + b->w * 0.82f, b->z + b->d * 0.4f, H + 0.6f, 1.9f);
}
static void style_villa(const CBld *b, const Look *l0, float H, int far) { /* willa: korpus i dwa skrzydła, trzy odmiany */
  Look l = *l0; uint32_t h = H32(b->seed, 7, 61); int kind = h % 3; /* 0 kolonialna, 1 śródziemnomorska, 2 tudorska */
  uint32_t rc = kind == 1 ? 0xFFF0A080 : RC_[(h >> 4) % 6]; float w = b->w, d = b->d, ww = floorf(w * 0.28f);
  CBld main = *b; main.x = (short)(b->x + ww * 0.5f); main.w = (short)(w - ww); main.d = (short)(d * 0.72f);
  if (kind == 2) { l.wall = l.side = L_PLASTER; l.wc = l.sc = 0xFFF4ECDC; }
  Face f; float n; side_face(&main, main.front, &f, &n); float c = n * 0.5f;
  if (far) wall_far(&f, &l, n, 0, H);
  else {
    floor_row(&f, &l, 0, c - 0.8f, 0, FL, 1, 0, b->seed, 55); floor_row(&f, &l, c + 0.8f, n, 0, FL, 1, 0, b->seed + 4, 55); house_door(&f, &l, c, FL, 3, 1, c - 0.8f, c + 0.8f);
    for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, &l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 1, 0, b->seed + (int)(y * 3), 50);
    if (kind == 2) { mb_paint(0xFF4A382A, L_WOOD); for (float s = 0; s <= n; s += 1.0f) fb_(&f, CLAMP(s - 0.05f, 0, n), CLAMP(s + 0.05f, 0, n), FL, H, 0, 0.03f, 27); fb_(&f, 0, n, FL - 0.06f, FL + 0.06f, 0, 0.04f, 28); fb_(&f, 0, n, H - 0.12f, H, 0, 0.04f, 28); }
    if (kind == 0) for (float y = FL; y < H - 0.3f; y += FL) { int nb = (int)(n / l.bay + 0.5f); mb_paint(0xFF2E4438, L_WOOD_LIGHT); for (int i = 0; i < nb; i++) { float bw = n / nb, cc = (i + 0.5f) * bw, w2 = bw * l.ww * 0.5f; for (int q = -1; q <= 1; q += 2) fb_(&f, cc + q * (w2 + 0.15f) - 0.11f, cc + q * (w2 + 0.15f) + 0.11f, y + l.wy, y + l.wy + l.wh, 0, 0.03f, 31); } }
  }
  for (int k = 0; k < 4; k++) if (k != b->front) { CBld m = main; Look s = l; if (far) { Face g; float z; side_face(&m, k, &g, &z); wall_far(&g, &s, z, 0, H); } else { Face g; float z; side_face(&m, k, &g, &z); for (float y = 0; y < H - 0.3f; y += FL) floor_row(&g, &s, 0, z, y, y + FL > H - 0.3f ? H - y : FL, 0, 1, b->seed + k * 11 + (int)y, 45); } }
  float mx0 = main.x, mx1 = main.x + main.w, mz1 = main.z + main.d, ri = kind == 1 ? main.d * 0.18f : main.d * 0.30f; if (ri > 2.6f) ri = 2.6f;
  if (kind == 2) gable_roof(mx0, main.z, mx1, mz1, H, ri * 1.2f, 1, L_SHINGLE, rc, l.wall, l.wc, 0.3f); else hip_roof(mx0, main.z, mx1, mz1, H, ri, L_SHINGLE, rc, 0.32f);
  /* skrzydła: niższe, wysunięte naprzód i do tyłu */
  for (int q = 0; q < 2; q++) {
    CBld v = *b; v.w = (short)ww; v.x = (short)(q ? b->x + w - ww : b->x); v.z = (short)(b->z + (q ? d * 0.15f : d * 0.22f)); v.d = (short)(d * (q ? 0.85f : 0.62f)); float hh = FL + 0.25f;
    for (int k = 0; k < 4; k++) { Face g; float z; side_face(&v, k, &g, &z); if (far) wall_far(&g, &l, z, 0, hh); else if (q && k == b->front && ww > 3) { mb_paint(l.wc, l.wall); P_.uvs = l.uvs; fq(&g, 0, z, 0, hh, 0); mb_paint(0xFF6A5A48, L_GARAGE); brama(&g, z * 0.5f - 1.05f, z * 0.5f + 1.05f, 0, 1.28f, 0.012f, 1, 1); mb_paint(l.tc, l.trim); fb(&g, z * 0.5f - 1.18f, z * 0.5f + 1.18f, 1.28f, 1.42f, 0, 0.08f); } else floor_row(&g, &l, 0, z, 0, hh, 1, 0, b->seed + q * 40 + k, 50); }
    if (kind == 2) gable_roof(v.x, v.z, v.x + v.w, v.z + v.d, hh, v.w * 0.42f, 0, L_SHINGLE, rc, l.wall, l.wc, 0.22f); else hip_roof(v.x, v.z, v.x + v.w, v.z + v.d, hh, 1.1f, L_SHINGLE, rc, 0.24f);
  }
  if (kind == 0) { columns(&f, c - 1.7f, c + 1.7f, 4, 0.1f, H - 0.3f, 1.2f, 0.15f, 0xFFF8F4EA); mb_paint(0xFFF8F4EA, L_WOOD_LIGHT); fb(&f, c - 2.0f, c + 2.0f, H - 0.3f, H + 0.05f, 0, 1.45f); V3 a = fp(&f, c - 2.05f, H + 0.05f, 1.5f), e = fp(&f, c + 2.05f, H + 0.05f, 1.5f), t = fp(&f, c, H + 1.0f, 1.5f), a2 = fp(&f, c - 2.05f, H + 0.05f, -1.4f), e2 = fp(&f, c + 2.05f, H + 0.05f, -1.4f), t2 = fp(&f, c, H + 1.0f, -1.4f); mb_quad_world(O, a, e, t, t); mb_paint(rc, L_SHINGLE); mb_quad_world(O, a2, a, t, t2); mb_quad_world(O, e, e2, t2, t); mb_paint(0xFFB8B4AC, L_STONE); fb(&f, c - 2.0f, c + 2.0f, 0, 0.1f, 0, 1.5f); }
  else if (kind == 1) { mb_paint(l.wc, l.wall); P_.uvs = l.uvs; fb(&f, c - 1.5f, c - 1.1f, 0, 1.6f, 0, 1.2f); fb(&f, c + 1.1f, c + 1.5f, 0, 1.6f, 0, 1.2f); fb(&f, c - 1.5f, c + 1.5f, 1.35f, 1.75f, 0, 1.2f); mb_paint(rc, L_SHINGLE); mb_quad_world(O, fp(&f, c - 1.7f, 1.7f, 1.4f), fp(&f, c + 1.7f, 1.7f, 1.4f), fp(&f, c + 1.7f, 2.2f, 0), fp(&f, c - 1.7f, 2.2f, 0)); }
  else for (int q = -1; q <= 1; q += 2) dormer(&f, &l, c + q * n * 0.25f, 0.55f, H + 0.3f, 0.5f, rc, h >> (5 + q), far);
  chimney_stack(mx0 + 0.9f, main.z + main.d * 0.5f, H + 0.8f, 1.8f); chimney_stack(mx1 - 0.9f, main.z + main.d * 0.5f, H + 0.8f, 1.8f);
}
static void style_barn(const CBld *b, const Look *l, float H, int far) { /* stodoła z łamanym dachem, szczytem do drogi */
  float x0 = b->x, x1 = x0 + b->w, z0 = b->z, z1 = z0 + b->d, xm = (x0 + x1) * 0.5f, hw = b->w * 0.5f, y1 = H + hw * 0.62f, y2 = H + hw * 0.95f, xa = x0 + hw * 0.36f, xb = x1 - hw * 0.36f;
  for (int k = 0; k < 4; k++) { Face f; float n; side_face(b, k, &f, &n); mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&f, 0, n, 0, H, 0); if (!far && k >= 2) { mb_paint(l->tc, l->trim); for (float s = 2; s < n - 1; s += 3) { fb_(&f, s - 0.32f, s + 0.32f, 0.7f, 1.3f, 0, 0.03f, 31); mb_paint(0xFF3A4048, L_WINDOW); szyba(&f, s - 0.25f, s + 0.25f, 0.76f, 1.24f, 0.036f, 0, 0, 1, 1); mb_paint(l->tc, l->trim); } } }
  for (int q = 0; q < 2; q++) { float z = q ? z1 : z0; V3 p[5] = {v3(x0, H, z), v3(x1, H, z), v3(xb, y1, z), v3(xm, y2, z), v3(xa, y1, z)}; mb_paint(l->wc, l->wall); P_.uvs = l->uvs; if (q) { mb_quad_world(O, p[0], p[1], p[2], p[4]); mb_quad_world(O, p[4], p[2], p[3], p[3]); } else { mb_quad_world(O, p[1], p[0], p[4], p[2]); mb_quad_world(O, p[2], p[4], p[3], p[3]); } }
  float o = 0.3f; mb_paint(0xFFB0A8A0, L_SHINGLE); P_.uvs = 0.7f;
  mb_quad_world(O, v3(x0 - 0.2f, H - 0.3f, z0 - o), v3(x0 - 0.2f, H - 0.3f, z1 + o), v3(xa, y1 + 0.03f, z1 + o), v3(xa, y1 + 0.03f, z0 - o)); mb_quad_world(O, v3(xa, y1 + 0.03f, z0 - o), v3(xa, y1 + 0.03f, z1 + o), v3(xm, y2 + 0.03f, z1 + o), v3(xm, y2 + 0.03f, z0 - o));
  mb_quad_world(O, v3(x1 + 0.2f, H - 0.3f, z1 + o), v3(x1 + 0.2f, H - 0.3f, z0 - o), v3(xb, y1 + 0.03f, z0 - o), v3(xb, y1 + 0.03f, z1 + o)); mb_quad_world(O, v3(xb, y1 + 0.03f, z1 + o), v3(xb, y1 + 0.03f, z0 - o), v3(xm, y2 + 0.03f, z0 - o), v3(xm, y2 + 0.03f, z1 + o));
  Face f; float n; side_face(b, b->front, &f, &n); float c = n * 0.5f;
  mb_paint(b->style == S_BARN ? 0xFF943C30 : 0xFF7A8E96, L_WOOD_LIGHT); int bram = !far && otwor(&f, c - 1.1f, c + 1.1f, 0, 1.75f, 0.03f, BO_GATE, b->style == S_BARN ? 0xFF943C30 : 0xFF7A8E96, 1); if (!bram) fb_(&f, c - 1.1f, c + 1.1f, 0, 1.75f, 0, 0.04f, 31);
  if (!far) { mb_paint(l->tc, l->trim); for (int q = bram ? 2 : 0; q < 2; q++) { float a = c + (q ? 0.02f : -1.1f), e = a + 1.08f; fb_(&f, a, e, 0, 0.1f, 0.04f, 0.06f, 31); fb_(&f, a, e, 1.65f, 1.75f, 0.04f, 0.06f, 31); fb_(&f, a, a + 0.1f, 0, 1.75f, 0.04f, 0.06f, 31); fb_(&f, e - 0.1f, e, 0, 1.75f, 0.04f, 0.06f, 31); mb_beam(O, fp(&f, a + 0.05f, 0.05f, 0.05f), fp(&f, e - 0.05f, 1.7f, 0.05f), 0.045f); } fb_(&f, c - 0.45f, c + 0.45f, H + 0.2f, H + 1.0f, 0, 0.04f, 31); mb_paint(l->wc, l->wall); fb_(&f, c - 0.37f, c + 0.37f, H + 0.28f, H + 0.92f, 0.04f, 0.05f, 16); V3 p = fp(&f, c, 1.95f, 0.5f); addlight(p.x, p.y, p.z, 1.6f, 1.2f, 0.7f, 3.5f, 5); }
}
static void style_court(const CBld *b, const Look *l, float H, int far) { /* kamienica w podkowę wokół ogródka */
  int gap = b->w >= 12 ? (int)(b->w * 0.34f) : 3, wd = (b->w - gap) / 2, dep = (int)(b->d * 0.55f);
  CBld p[3] = {*b, *b, *b}; p[0].w = (short)wd; p[1].w = (short)(b->w - wd - gap); p[1].x = (short)(b->x + wd + gap); p[2].x = (short)(b->x + wd); p[2].w = (short)gap; p[2].d = (short)(b->d - dep);
  uint32_t h = H32(b->seed, 7, 61);
  for (int q = 0; q < 3; q++) for (int k = 0; k < 4; k++) {
    int outer = q == 0 ? k == 2 : q == 1 ? k == 3 : 0; Face f; float n;
    if (q == 2 && k >= 2) continue; /* łącznik: boki zasłonięte skrzydłami */
    if (q < 2 && ((q == 0 && k == 3) || (q == 1 && k == 2))) { /* ściana na dziedziniec */
      side_face(&p[q], k, &f, &n); float s0 = q == 0 ? 0 : (float)(b->d - dep), s1 = q == 0 ? (float)dep : n; if (far) { Face g = f; g.ox += f.ux * s0; g.oz += f.uz * s0; wall_far(&g, l, s1 - s0, 0, H); } else for (float y = 0; y < H - 0.3f; y += FL) floor_row(&f, l, s0, s1, y, y + FL > H - 0.3f ? H - y : FL, y < 3.2f, 0, b->seed + q * 7 + (int)(y * 3), 40); continue; }
    side_face(&p[q], k, &f, &n);
    if (outer || k == 0) { if (far) { if (neigh(&f, 0) > 0) { mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(&f, 0, n, 0, H, 0); } else wall_far(&f, l, n, 0, H); } else plain_side(&p[q], l, &f, n, H, street_side(&f, n), h >> q); continue; }
    if (far) wall_far(&f, l, n, 0, H);
    else if (q == 2) { float c = n * 0.5f, a = CLAMP(c - 0.7f, 0, n), e = CLAMP(c + 0.7f, 0, n); if (a > 0) floor_row(&f, l, 0, a, 0, FL, 1, 0, b->seed, 40); if (e < n) floor_row(&f, l, e, n, 0, FL, 1, 0, b->seed + 3, 40); house_door(&f, l, c, FL, 3, 1, a, e); for (float y = FL; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, 0, 0, b->seed + (int)y, 40); }
    else { for (float y = 0; y < H - 0.3f; y += FL) floor_row(&f, l, 0, n, y, y + FL > H - 0.3f ? H - y : FL, y < 4.6f, 0, b->seed + q * 9 + (int)(y * 3), 40); if (n >= 4) oriel(&f, l, n * 0.5f, 0.3f, FL * b->floors - 0.1f, b->seed + q); mb_paint(l->tc, l->trim); fb_(&f, 0, n, FL - 0.08f, FL, 0, 0.05f, 28); }
    cornice(&f, l, n, H, 0);
  }
  for (int q = 0; q < 3; q++) parapet_roof(&p[q], H);
  Face f; float n; side_face(b, b->front, &f, &n); /* ogródek na dziedzińcu */
  mb_paint(0xFFF0F4E4, L_GRASS); P_.uvs = 0.6f; for (int q = 0; q < 2; q++) { float s0 = wd + (q ? gap * 0.5f + 0.45f : 0.1f), s1 = wd + (q ? gap - 0.1f : gap * 0.5f - 0.45f); mb_quad_world(O, fp(&f, s0, 0.09f, -0.2f), fp(&f, s1, 0.09f, -0.2f), fp(&f, s1, 0.09f, -(float)dep + 0.3f), fp(&f, s0, 0.09f, -(float)dep + 0.3f)); }
  mb_paint(0xFFE8E0D4, L_SIDEWALK); P_.uvs = 0.5f; mb_quad_world(O, fp(&f, wd + gap * 0.5f - 0.45f, 0.07f, 0.02f), fp(&f, wd + gap * 0.5f + 0.45f, 0.07f, 0.02f), fp(&f, wd + gap * 0.5f + 0.45f, 0.07f, -(float)dep), fp(&f, wd + gap * 0.5f - 0.45f, 0.07f, -(float)dep));
  if (!far) { mb_paint(0xFF6A8A50, L_FOLIAGE); P_.flags = VF_FOLIAGE; for (int q = 0; q < 2; q++) for (float d = 0.8f; d < dep - 0.6f; d += 1.3f) { V3 p2 = fp(&f, wd + (q ? gap - 0.45f : 0.45f), 0.25f, -d); mb_sphere(O, p2, 0.32f, 0.30f, 0.32f, 7); }
    mb_paint(l->tc, l->trim); fb(&f, wd - 0.2f, wd + 0.25f, 0, 1.3f, -0.25f, 0.2f); fb(&f, wd + gap - 0.25f, wd + gap + 0.2f, 0, 1.3f, -0.25f, 0.2f); }
  if (!far) roof_clutter(&p[2], H);
}
static void sky_tier(const CBld *b, const Look *l, float in, float y0, float y1, int far, int base) { /* trzon wieżowca: okna, filary co oś */
  float x0 = b->x + in, z0 = b->z + in, x1 = b->x + b->w - in, z1 = b->z + b->d - in; if (x1 - x0 < 2 || z1 - z0 < 2) return;
  Face F[4] = {{x1, z0, -1, 0, 0, -1}, {x0, z1, 1, 0, 0, 1}, {x0, z0, 0, 1, -1, 0}, {x1, z1, 0, -1, 1, 0}};
  for (int k = 0; k < 4; k++) {
    float n = k < 2 ? x1 - x0 : z1 - z0, yb = y0; Face *f = &F[k]; int nb = (int)(n / l->bay + 0.5f); if (nb < 1) nb = 1;
    if (base) { float nh = neigh(f, 0); if (nh > yb) { yb = floorf(nh / FL) * FL; mb_paint(l->sc, l->side); P_.uvs = l->suvs; fq(f, 0, n, 0, fminf(yb, y1), 0); if (yb >= y1) continue; } }
    if (far) { far_paint(l); int of = (b->seed + k * 13) & 63; fquv(f, 0, n, yb, y1, 0, of / 8.0f, yb / FL / 8, (of + nb) / 8.0f, y1 / FL / 8); }
    else {
      float w = n / nb * l->ww; mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(f, 0, n, yb, y1, 0);
      for (int i = 0; i < nb; i++) { float c = (i + 0.5f) * n / nb; for (float y = yb; y < y1 - 0.8f; y += FL) okno(f, l, c - w / 2, c + w / 2, y + l->wy, y + l->wy + l->wh, 0.012f, 1, H32(b->seed + i, (int)(y * 2) + k * 77, 23), 30, 1); }
      mb_paint(l->wc, l->wall); P_.uvs = l->uvs; for (int i = 0; i <= nb; i += 2) { float s = i * n / nb; fb_(f, CLAMP(s - 0.14f, 0, n), CLAMP(s + 0.14f, 0, n), yb, y1, 0, 0.10f, 19); }
    }
    mb_paint(l->tc, l->trim); P_.uvs = 0.6f; fb_(f, -0.08f, n + 0.08f, y1 - 0.26f, y1 + 0.05f, -0.05f, 0.16f, far ? 24 : 31);
  }
  dach_paint(b); mb_quad_world(O, v3(x0, y1, z0), v3(x0, y1, z1), v3(x1, y1, z1), v3(x1, y1, z0));
}
static void style_sky(const CBld *b, const Look *l, float H, int far) { /* drapacz chmur: sześć zwieńczeń */
  uint32_t h = H32(b->seed, 7, 61); int kind = h % 6; float m = fminf(b->w, b->d), g = FL * 2;
  float y1 = floorf(b->floors * (kind == 3 ? 0.92f : 0.62f)) * FL, y2 = floorf(b->floors * 0.85f) * FL, i1 = m * 0.10f, i2 = m * 0.20f;
  /* cokół: kamienne arkady ze szkłem na dwie kondygnacje */
  for (int k = 0; k < 4; k++) {
    Face f; float n; side_face(b, k, &f, &n); float nh = neigh(&f, 0); if (nh >= g) continue;
    int st = k == b->front || street_side(&f, n), nb = (int)(n / 2.6f + 0.5f); if (nb < 1) nb = 1; if (nb % 2 == 0) nb++;
    mb_paint(0xFFE4DED2, L_GRANITE); P_.uvs = 0.6f; fq(&f, 0, n, 0, g, 0);
    if (far) { mb_paint(0xFFE4DED2, L_FAR_STONE); fquv(&f, 0, n, 0.3f, g - 0.3f, 0.01f, 0, 0, nb / 8.0f, 0.25f); continue; }
    if (!st) continue;
    for (int i = 0; i < nb; i++) {
      float c = (i + 0.5f) * n / nb, w = n / nb * 0.36f; int door = k == b->front && i == nb / 2;
      if (door) { reveal(&f, c - w, c + w, 0, 2.1f, 0.35f); mb_paint(0xFF3A3028, L_MARBLE); fq(&f, c - w, c + w, 1.3f, 2.1f, -0.34f); for (int q = 0; q < 3; q++) { float a = c - w + 2 * w * q / 3, e = a + 2 * w / 3; drzwi(&f, a + 0.02f, e - 0.02f, 0.05f, 1.28f, -0.34f, 0xFFE0C890, 0); } mb_paint(0xFFFFE0A0, L_STAINED); P_.emis = 0.4f; P_.flags = VF_NIGHT; fquv(&f, c - w + 0.05f, c + w - 0.05f, 1.36f, 2.04f, -0.33f, 0, 0.4f, 1, 0.8f); mb_paint(0xFFC8A860, L_BRASS); fb(&f, c - w - 0.1f, c + w + 0.1f, 2.1f, 2.25f, 0, 0.9f); V3 p = fp(&f, c, 1.7f, 0.8f); addlight(p.x, p.y, p.z, 2.8f, 2.1f, 1.3f, 5.0f, 0); }
      else { static const signed char DT[8] = {WIN_KONFEKCJA, WIN_JUBILER, WIN_LOMBARD, WIN_SZEWC, WIN_KSIAZKI, WIN_KONFEKCJA, WIN_TRAFIKA, WIN_KWIATY}; shopwin(&f, c - w, c + w, 0.35f, 1.35f, 0.012f, DT[H32(b->seed, i + k * 9, 5) % 8]); mb_paint(0xFFB8C8C8, L_MULLION); P_.emis = 0.2f; P_.flags = VF_NIGHT; szyba(&f, c - w, c + w, 1.5f, 2.6f, 0.012f, 0, 0, w * 2, 0.9f); mb_paint(0xFFC8A860, L_BRASS); fb_(&f, c - w - 0.04f, c + w + 0.04f, 1.36f, 1.47f, 0, 0.05f, 28); fb_(&f, c - w - 0.04f, c + w + 0.04f, 0.28f, 0.35f, 0, 0.06f, 28); }
      mb_paint(0xFFD8D2C6, L_STONE); fb_(&f, i * n / nb, i * n / nb + 0.22f, 0, g - 0.3f, 0, 0.1f, 19);
    }
    mb_paint(0xFFE4DED2, L_STONE); fb_(&f, -0.1f, n + 0.1f, g - 0.3f, g, 0, 0.2f, 31);
  }
  sky_tier(b, l, 0, g, y1, far, 1);
  float cx = b->x + b->w * 0.5f, cz = b->z + b->d * 0.5f, top = H;
  if (kind != 3) { sky_tier(b, l, i1, y1, y2, far, 0); sky_tier(b, l, i2, y2, H, far, 0); } else sky_tier(b, l, i1, y1, H, far, 0);
  float r = m * 0.5f - (kind == 3 ? i1 : i2); if (r < 1) r = 1;
  if (kind == 0) { mb_paint(0xFF9AC0A8, L_METAL); P_.uvs = 0.6f; hip_roof(cx - r, cz - r, cx + r, cz + r, top, r * 1.5f, L_METAL, 0xFF9AC0A8, 0.1f); }            /* miedziany hełm */
  else if (kind == 1) { for (int k = 0; k < 4; k++) { float x = cx + (k & 1 ? r : -r) * 0.9f, z = cz + (k & 2 ? r : -r) * 0.9f; mb_paint(l->wc, l->wall); mb_box_faces(O, v3(x - 0.3f, top - 1, z - 0.3f), v3(x + 0.3f, top + 1.6f, z + 0.3f), 63 & ~4); mb_paint(0xFFC8C0B0, L_STONE); mb_cyl(O, v3(x, top + 1.6f, z), 0.42f, 0.02f, 1.7f, 4, 0); } mb_paint(l->wc, l->wall); P_.uvs = 0.5f; mb_cyl(O, v3(cx, top, cz), r * 0.62f, r * 0.5f, 3.4f, 8, 0); mb_paint(0xFFB0C0B8, L_SHINGLE); mb_cyl(O, v3(cx, top + 3.4f, cz), r * 0.6f, 0.02f, 4.2f, 8, 0); } /* gotyckie sterczyny */
  else if (kind == 2) { mb_paint(l->wc, l->wall); P_.uvs = 0.5f; mb_cyl(O, v3(cx, top, cz), r * 0.7f, r * 0.7f, 1.6f, 14, 2); mb_paint(0xFFE0C070, L_BRASS); mb_sphere(O, v3(cx, top + 1.6f, cz), r * 0.68f, r * 0.75f, r * 0.68f, far ? 9 : 14); mb_paint(0xFFE8E2D4, L_STONE); mb_cyl(O, v3(cx, top + 1.5f + r * 0.72f, cz), 0.3f, 0.2f, 1.2f, 8, 2); } /* złota kopuła */
  else if (kind == 3) { model_add(O, MD_TANK, cx - r * 0.4f, top, cz - r * 0.3f, 0, 1.6f, 0); mb_paint(0xFFD8C8B8, L_BRICK_DARK); mb_box_faces(O, v3(cx, top, cz - 0.8f), v3(cx + r * 0.7f, top + 1.6f, cz + r * 0.6f), 63 & ~4); flagpole(cx + r * 0.5f, top + 1.5f, cz, 2.6f); }
  else if (kind == 4) { for (int k = 0; k < 4; k++) { float q = r * (0.95f - k * 0.2f); mb_paint(l->wc, l->wall); P_.uvs = 0.5f; mb_box_faces(O, v3(cx - q, top + k * 0.9f, cz - q), v3(cx + q, top + (k + 1) * 0.9f, cz + q), 63 & ~4); } mb_paint(0xFFB8BCC2, L_CHROME); mb_cyl(O, v3(cx, top + 3.6f, cz), 0.16f, 0.02f, 5.5f, 6, 0); if (!far) addlight(cx, top + 8.8f, cz, 3.0f, 0.15f, 0.08f, 1.0f, 4); }
  else { Face w4[4] = {{cx + r, cz - r, -1, 0, 0, -1}, {cx - r, cz + r, 1, 0, 0, 1}, {cx - r, cz - r, 0, 1, -1, 0}, {cx + r, cz + r, 0, -1, 1, 0}}; mb_paint(l->wc, l->wall); P_.uvs = 0.5f; mb_box_faces(O, v3(cx - r, top, cz - r), v3(cx + r, top + r * 1.6f, cz + r), 63 & ~4); for (int k = 0; k < 4; k++) { V3 p = fp(&w4[k], r, top + r * 0.8f, 0.03f); mb_paint(0xFFFFF0D0, L_WHITE); P_.emis = 0.5f; P_.flags = VF_NIGHT; for (int q = 0; q < 12; q++) { float a0 = q * 0.5236f, a1 = a0 + 0.5236f, R = r * 0.62f; mb_quad_world(O, p, p, fp(&w4[k], r + cosf(a1) * R, top + r * 0.8f + sinf(a1) * R, 0.03f), fp(&w4[k], r + cosf(a0) * R, top + r * 0.8f + sinf(a0) * R, 0.03f)); } mb_paint(0xFF1A1A1E, L_METAL); fb_(&w4[k], r - 0.05f, r + 0.05f, top + r * 0.8f, top + r * 1.3f, 0.03f, 0.05f, 16); fb_(&w4[k], r, r + r * 0.36f, top + r * 0.77f, top + r * 0.84f, 0.03f, 0.05f, 16); } hip_roof(cx - r, cz - r, cx + r, cz + r, top + r * 1.6f, r * 1.2f, L_SHINGLE, 0xFFB8D0C0, 0.2f); } /* wieża zegarowa */
}
static void style_other(const CBld *b, const Look *l, float H, int far) {
  Face f; float n; side_face(b, b->front, &f, &n); uint32_t h = H32(b->seed, 7, 61); float w = b->w, d = b->d, cx = b->x + w * 0.5f, cz = b->z + d * 0.5f, c = n * 0.5f;
  switch (b->style) {
    case S_MARKET: { /* hala targowa: arkady i świetlik */
      for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&s, 0, m, 0, H, 0); int nb = (int)(m / 2.4f); if (nb < 1) nb = 1; if (!far) { arches_windows(&s, l, 0, m, nb, 0.5f, 1.7f, b->seed + k); for (int i = 0; i <= nb; i++) { float q = m * i / nb; mb_paint(l->tc, l->trim); fb_(&s, CLAMP(q - 0.13f, 0, m), CLAMP(q + 0.13f, 0, m), 0, H, 0, 0.1f, 27); } } mb_paint(l->tc, l->trim); fb_(&s, -0.1f, m + 0.1f, H - 0.2f, H, -0.1f, 0.18f, 31); }
      int ax = w >= d; float L = (ax ? w : d) * 0.5f - 1.2f, q = (ax ? d : w) * 0.22f; hip_roof(b->x, b->z, b->x + w, b->z + d, H, fminf(w, d) * 0.22f, L_CORRUGATED, 0xFFB0B8B0, 0.3f);
      V3 a = v3(cx - (ax ? L * 0.7f : q), H + 0.8f, cz - (ax ? q : L * 0.7f)), e = v3(cx + (ax ? L * 0.7f : q), H + fminf(w, d) * 0.22f + 0.7f, cz + (ax ? q : L * 0.7f)); mb_paint(0xFFB8C8C8, L_MULLION); P_.emis = 0.25f; P_.flags = VF_NIGHT; mb_box_faces(O, a, e, 63 & ~12); gable_roof(a.x, a.z, e.x, e.z, e.y, 0.8f, ax, L_CORRUGATED, 0xFFA0A8A0, L_MULLION, 0xFFC8D0D0, 0.25f);
      if (!far) { drzwi(&f, c - 0.55f, c - 0.02f, 0.05f, 1.5f, 0.03f, 0xFFE0D0B0, 0); drzwi(&f, c + 0.02f, c + 0.55f, 0.05f, 1.5f, 0.03f, 0xFFE0D0B0, 1); if (b->sign >= 0) sign_quad(&f, c, 2.6f, 2.15f, 2.65f, 0.12f, b->sign); V3 p = fp(&f, c, 1.8f, 0.7f); addlight(p.x, p.y, p.z, 2.4f, 1.9f, 1.2f, 4.5f, 0); }
    } break;
    case S_DINER: { /* emaliowany bar z pasem okien i neonem */
      static const uint32_t SC[4] = {0xFFB02A28, 0xFF2A6A78, 0xFF2E6A48, 0xFFC87A28}; uint32_t sc = SC[h % 4];
      for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); mb_paint(l->wc, l->wall); P_.uvs = 0.8f; fq(&s, 0, m, 0, H, 0); if (far) continue; if (k == 0) continue; mb_paint(sc, L_PAINT); fb_(&s, 0, m, 0.42f, 0.5f, 0, 0.03f, 28); fb_(&s, 0, m, 1.18f, 1.26f, 0, 0.03f, 28); float s0 = 0.3f, s1 = m - 0.3f; int door = k == b->front; if (door) s1 = c - 0.4f; for (int q = 0; q < (door ? 2 : 1); q++) { if (q) { s0 = c + 0.4f; s1 = m - 0.3f; } if (s1 - s0 > 0.4f) okno(&s, l, s0, s1, 0.54f, 1.14f, 0.014f, (int)((s1 - s0) / 0.7f + 0.6f), h + q, 95, 1); } }
      mb_paint(0xFFC8CCD0, L_CHROME); fb(&f, -0.1f, n + 0.1f, H, H + 0.1f, -d, 0.14f); mb_paint(0xFFFFFFFF, L_ROOF); mb_quad_world(O, v3(b->x, H + 0.11f, b->z), v3(b->x, H + 0.11f, b->z + d), v3(b->x + w, H + 0.11f, b->z + d), v3(b->x + w, H + 0.11f, b->z));
      if (!far) { drzwi(&f, c - 0.27f, c + 0.27f, 0.05f, 1.12f, 0.014f, 0xFFE8E4DC, 0); }
      sign_quad(&f, c, fminf(3.0f, n * 0.6f), H + 0.12f, H + 0.62f, -0.1f, b->sign >= 0 ? b->sign : 20); mb_paint(0xFF22252A, L_METAL); fb(&f, c - fminf(1.55f, n * 0.32f), c + fminf(1.55f, n * 0.32f), H + 0.1f, H + 0.65f, -0.18f, -0.11f); V3 p = fp(&f, c, H + 0.2f, 0.7f); if (!far) addlight(p.x, p.y, p.z, 2.6f, 1.6f, 1.2f, 4.5f, 1);
    } break;
    case S_SCHOOL: for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); if (far) { wall_far(&s, l, m, 0, H); continue; } if (k == b->front) { floor_row(&s, l, 0, c - 1.3f, 0, FL, 1, 0, b->seed, 20); floor_row(&s, l, c + 1.3f, m, 0, FL, 1, 0, b->seed + 1, 20); mb_paint(0xFFE8E0D0, L_STONE); P_.uvs = 0.5f; fq(&s, c - 1.3f, c + 1.3f, 0, FL, 0); for (int q = -1; q <= 1; q++) drzwi(&s, c + q * 0.6f - 0.26f, c + q * 0.6f + 0.26f, 0.06f, 1.2f, 0.02f, 0xFFD8C0A0, 0); fb(&s, c - 1.4f, c + 1.4f, FL, FL + 0.3f, 0, 0.25f); if (b->sign >= 0) sign_quad(&s, c, 2.0f, FL + 0.02f, FL + 0.28f, 0.255f, b->sign); for (float y = FL; y < H - 0.3f; y += FL) floor_row(&s, l, 0, m, y, y + FL > H - 0.3f ? H - y : FL, 1, 0, b->seed + (int)y, 20); } else for (float y = 0; y < H - 0.3f; y += FL) floor_row(&s, l, 0, m, y, y + FL > H - 0.3f ? H - y : FL, street_side(&s, m), 0, b->seed + (int)y + k, 20); cornice(&s, l, m, H, 0); }
      parapet_roof(b, H); mb_paint(0xFFE8E0D0, L_STONE); for (int k = 0; k < 3; k++) fb(&f, c - 1.6f + k * 0.4f, c + 1.6f - k * 0.4f, H + k * 0.28f - 0.02f, H + (k + 1) * 0.28f, -0.3f, 0.02f); flagpole(cx, H, cz, 2.4f); komin(b->x + w * 0.8f, b->z + d * 0.3f, H, 1.8f, 0.24f); break;
    case S_ELEVATOR: { /* elewator zbożowy */
      int nx = (int)(w / 4), nz = (int)(d / 4); if (nx < 1) nx = 1; if (nz < 1) nz = 1; float rx = w / nx * 0.5f, rz = d / nz * 0.5f, r = fminf(rx, rz);
      for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) { if (i > 0 && i < nx - 1 && j > 0 && j < nz - 1) continue; mb_paint(0xFFECE8E0, L_CONCRETE); P_.uvs = 0.4f; mb_cyl(O, v3(b->x + rx * (2 * i + 1), 0, b->z + rz * (2 * j + 1)), r, r, H, far ? 9 : 16, 0); }
      mb_paint(0xFFD8D4CC, L_CONCRETE); P_.uvs = 0.4f; mb_box_faces(O, v3(b->x + rx * 0.6f, 0, b->z + rz * 0.6f), v3(b->x + w - rx * 0.6f, H + 0.3f, b->z + d - rz * 0.6f), 63 & ~4); mb_paint(0xFFE4DCD0, L_CORRUGATED); P_.uvs = 0.5f; mb_box_faces(O, v3(cx - w * 0.42f, H + 0.3f, cz - d * 0.22f), v3(cx + w * 0.42f, H + 2.0f, cz + d * 0.22f), 63 & ~4); mb_box_faces(O, v3(cx - w * 0.42f, H + 2.0f, cz - d * 0.24f), v3(cx - w * 0.12f, H + 5.0f, cz + d * 0.24f), 63 & ~4); if (!far) { mb_paint(0xFF5A6A60, L_GARAGE); fquv(&f, c - 1.1f, c + 1.1f, 0, 1.6f, 0.05f - rz * 0.2f, 0, 0, 1, 1); addlight(cx, H + 5.4f, cz, 3, 0.15f, 0.08f, 1, 4); }
    } break;
    case S_STADIUM: { /* trybuny wokół boiska */
      float t = fminf(w, d) * 0.22f; mb_paint(0xFFE4F0D4, L_GRASS); P_.uvs = 0.5f; mb_quad_world(O, v3(b->x + t, 0.1f, b->z + t), v3(b->x + t, 0.1f, b->z + d - t), v3(b->x + w - t, 0.1f, b->z + d - t), v3(b->x + w - t, 0.1f, b->z + t));
      for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); mb_paint(l->wc, l->wall); P_.uvs = 0.4f; fq(&s, 0, m, 0, H, 0); if (!far) { int nb = (int)(m / 2.6f); arches_windows(&s, l, 0, m, nb, 0.2f, 1.5f, b->seed + k); for (int i = 0; i <= nb; i++) { float q = m * i / nb; mb_paint(l->tc, L_STONE); fb_(&s, CLAMP(q - 0.16f, 0, m), CLAMP(q + 0.16f, 0, m), 0, H, 0, 0.12f, 27); } } mb_paint(l->tc, l->trim); fb(&s, 0, m, H - 0.2f, H + 0.1f, -0.2f, 0.2f);
        int nr = far ? 1 : 8; for (int i = 0; i < nr; i++) { float a0 = t * i / nr, a1 = t * (i + 1) / nr, y0 = H - 0.5f - (H - 1.0f) * i / nr, y1 = H - 0.5f - (H - 1.0f) * (i + 1) / nr; mb_paint(i & 1 ? 0xFF7A9078 : 0xFFB8B0A0, L_WOODFLOOR); P_.uvs = 0.5f; if (far) mb_quad_world(O, fp(&s, a1, y1, -a1), fp(&s, m - a1, y1, -a1), fp(&s, m - a0, y0, -a0), fp(&s, a0, y0, -a0)); else { mb_quad_world(O, fp(&s, a1, y0, -a1), fp(&s, m - a1, y0, -a1), fp(&s, m - a0, y0, -a0), fp(&s, a0, y0, -a0)); mb_quad_world(O, fp(&s, m - a1, y1, -a1), fp(&s, a1, y1, -a1), fp(&s, a1, y0, -a1), fp(&s, m - a1, y0, -a1)); } }
        V3 p = fp(&s, 0.8f, 0, -0.8f); mb_paint(0xFF3A3C40, L_METAL); mb_cyl(O, v3(p.x, 0, p.z), 0.16f, 0.1f, H + 5, 6, 0); mb_paint(0xFFFFF4D8, L_WHITE); P_.emis = 0.8f; P_.flags = VF_NIGHT; mb_box(O, v3(p.x - 0.7f, H + 4.6f, p.z - 0.7f), v3(p.x + 0.7f, H + 5.6f, p.z + 0.7f)); if (!far) addlight(p.x, H + 4.4f, p.z, 5, 4.6f, 3.8f, 14, 0); }
      mb_paint(0xFF2A3A32, L_PAINT); fb(&f, c - 2.2f, c + 2.2f, 2.4f, 3.4f, 0, 0.3f); if (b->sign >= 0) sign_quad(&f, c, 4.0f, 2.45f, 3.35f, 0.31f, b->sign);
    } break;
    case S_GLASSHOUSE: { /* palmiarnia: szklane sklepienia na kamiennym cokole */
      for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); mb_paint(l->wc, l->wall); P_.uvs = 0.6f; fb_(&s, 0, m, 0, 0.45f, -0.2f, 0, 27); mb_paint(0xFFC0D4CC, L_MULLION); P_.emis = 0.12f; P_.flags = VF_NIGHT; fquv(&s, 0, m, 0.45f, H, -0.05f, 0, 0, m * 0.8f, (H - 0.45f) * 0.8f); }
      int seg = far ? 5 : 10; for (int q = 0; q < 2; q++) { float R = (q ? d * 0.5f : d * 0.5f), x0 = q ? cx - w * 0.16f : b->x, x1 = q ? cx + w * 0.16f : b->x + w, hh = q ? R * 1.05f : R * 0.55f; for (int k = 0; k < seg; k++) { float a0 = PI_F * k / seg, a1 = PI_F * (k + 1) / seg; mb_paint(0xFFC8DCD4, L_MULLION); P_.emis = 0.12f; P_.flags = VF_NIGHT; V3 p0 = v3(x0, H + sinf(a0) * hh, cz + cosf(a0) * R), p1 = v3(x1, H + sinf(a0) * hh, cz + cosf(a0) * R), p2 = v3(x1, H + sinf(a1) * hh, cz + cosf(a1) * R), p3 = v3(x0, H + sinf(a1) * hh, cz + cosf(a1) * R); mb_quad(O, p0, p1, p2, p3, 0, k * 0.4f, (x1 - x0) * 0.8f, k * 0.4f + 0.4f); mb_quad(O, v3(x1, H, cz), p1, p1, p2, 0, 0, 0.5f, 0.5f); mb_quad(O, v3(x1, H, cz), p1, p2, p2, 0, 0, 0.5f, 0.5f); mb_quad(O, v3(x0, H, cz), p3, p0, p0, 0, 0, 0.5f, 0.5f); } }
      if (!far) { mb_paint(0xFFF0ECE4, L_STONE); fb(&f, c - 1.0f, c + 1.0f, 0, 1.9f, -0.2f, 0.7f); drzwi(&f, c - 0.4f, c + 0.4f, 0.05f, 1.4f, 0.715f, 0xFFD8E0D8, 0); }
    } break;
    case S_PAVILION: { /* pawilon parkowy na kolumnach */
      mb_paint(0xFFE0DACE, L_STONE); P_.uvs = 0.5f; mb_box_faces(O, v3(b->x, 0, b->z), v3(b->x + w, 0.16f, b->z + d), 63 & ~4); for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); int q = (int)(m / 1.6f) + 1; if (far && q > 4) q = 4; columns(&s, 0.3f, m - 0.3f, q, 0.16f, H, -0.3f, 0.13f, 0xFFF6F2E8); }
      mb_paint(0xFFF0ECE2, L_STONE); mb_box(O, v3(b->x - 0.1f, H, b->z - 0.1f), v3(b->x + w + 0.1f, H + 0.35f, b->z + d + 0.1f)); hip_roof(b->x, b->z, b->x + w, b->z + d, H + 0.35f, fminf(w, d) * 0.28f, L_SHINGLE, RC_[h % 6], 0.35f); if (!far) addlight(cx, H - 0.2f, cz, 2.0f, 1.6f, 1.0f, 5, 0);
    } break;
    case S_CHAPEL: { /* biały drewniany kościółek */
      float zf = b->z + d, tw = fminf(1.1f, w * 0.2f), ri = w * 0.55f; for (int k = 0; k < 4; k++) { Face s; float m; side_face(b, k, &s, &m); mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&s, 0, m, 0, H, 0); if (!far && k >= 2) { int nb = (int)(m / 2.2f); for (int i = 0; i < nb; i++) { float q = (i + 0.5f) * m / nb; mb_paint(l->tc, l->trim); fb_(&s, q - 0.3f, q + 0.3f, 0.55f, 1.95f, 0, 0.03f, 31); mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.25f; P_.flags = VF_NIGHT; szyba(&s, q - 0.23f, q + 0.23f, 0.62f, 1.88f, 0.036f, 0, 0, 1, 1); } } }
      gable_roof(b->x, b->z, b->x + w, zf, H, ri, 0, L_SHINGLE, RC_[h % 6], l->wall, l->wc, 0.22f); float th = H + ri + 0.9f; mb_paint(l->wc, l->wall); P_.uvs = l->uvs; mb_box_faces(O, v3(cx - tw, 0, zf - tw * 1.6f), v3(cx + tw, th, zf + tw * 0.4f), 63 & ~4); mb_paint(0xFF2A2E32, L_GRATE); mb_box_faces(O, v3(cx - tw * 0.55f, th - 0.95f, zf - tw * 1.61f), v3(cx + tw * 0.55f, th - 0.25f, zf + tw * 0.41f), 48); mb_paint(RC_[h % 6], L_SHINGLE); mb_cyl(O, v3(cx, th, zf - tw * 0.6f), tw * 1.45f, 0.02f, 3.4f, 4, 0); mb_paint(0xFFE8D8A0, L_BRASS); mb_box(O, v3(cx - 0.03f, th + 3.3f, zf - tw * 0.6f - 0.03f), v3(cx + 0.03f, th + 4.1f, zf - tw * 0.6f + 0.03f)); mb_box(O, v3(cx - 0.2f, th + 3.75f, zf - tw * 0.6f - 0.03f), v3(cx + 0.2f, th + 3.82f, zf - tw * 0.6f + 0.03f));
      if (!far) { for (int s = -1; s <= 1; s += 2) { float q = c + s * (tw + (w * 0.5f - tw) * 0.5f); if (w * 0.5f - tw < 1.1f) break; mb_paint(l->tc, l->trim); fb_(&f, q - 0.36f, q + 0.36f, 0.60f, 2.10f, 0, 0.035f, 31); mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.25f; P_.flags = VF_NIGHT; szyba(&f, q - 0.28f, q + 0.28f, 0.68f, 2.02f, 0.041f, 0, 0, 1, 1); } }
      if (!far) { Face g = f; g.oz += tw * 0.4f; V3 rz = fp(&g, c, 2.45f, 0); mb_paint(l->tc, l->trim); mb_cyl_z(O, v3(rz.x, rz.y, rz.z), tw * 0.56f, 0.08f, 20, 3); mb_paint(0xFFFFFFFF, L_STAINED); P_.emis = 0.25f; P_.flags = VF_NIGHT; mb_cyl_z(O, v3(rz.x, rz.y, rz.z + 0.012f), tw * 0.44f, 0.08f, 20, 3); P_.flags = 0; P_.emis = 0; mb_paint(l->tc, l->trim); for (int k = 0; k < 4; k++) { float a = k * 0.7854f; mb_beam(O, v3(rz.x - cosf(a) * tw * 0.44f, rz.y - sinf(a) * tw * 0.44f, rz.z + 0.055f), v3(rz.x + cosf(a) * tw * 0.44f, rz.y + sinf(a) * tw * 0.44f, rz.z + 0.055f), 0.014f); } fb_(&g, c - 0.54f, c - 0.42f, 0.1f, 1.42f, 0, 0.05f, 31); fb_(&g, c + 0.42f, c + 0.54f, 0.1f, 1.42f, 0, 0.05f, 31); fb_(&g, c - 0.60f, c + 0.60f, 1.36f, 1.50f, 0, 0.09f, 31); drzwi(&g, c - 0.42f, c, 0.1f, 1.3f, 0.014f, 0xFFD0B090, 0); drzwi(&g, c, c + 0.42f, 0.1f, 1.3f, 0.014f, 0xFFD0B090, 1); mb_paint(0xFFC0B8AA, L_STONE); fb(&g, c - 0.7f, c + 0.7f, 0, 0.1f, 0, 0.4f); V3 p = fp(&g, c, 1.6f, 0.4f); addlight(p.x, p.y, p.z, 1.7f, 1.3f, 0.8f, 3.5f, 5); }
    } break;
    case S_LIGHTHOUSE: { float r = fminf(w, d) * 0.3f; if (r > 1.6f) r = 1.6f; for (int k = 0; k < 5; k++) { mb_paint(k & 1 ? 0xFFB03A30 : 0xFFF4F0E6, L_PLASTER); P_.uvs = 0.5f; mb_cyl(O, v3(cx, k * 2.2f, cz), r * (1 - k * 0.08f), r * (0.92f - k * 0.08f), 2.2f, far ? 10 : 18, 0); } mb_paint(0xFF2A2C30, L_METAL); mb_cyl(O, v3(cx, 11, cz), r * 0.85f, r * 0.85f, 0.12f, 14, 3); mb_paint(0xFFFFF0C0, L_WHITE); P_.emis = 1; mb_cyl(O, v3(cx, 11.12f, cz), r * 0.42f, r * 0.42f, 1.1f, 12, 0); mb_paint(0xFFB03A30, L_METAL); mb_cyl(O, v3(cx, 12.2f, cz), r * 0.6f, 0.03f, 0.9f, 12, 0); if (!far) addlight(cx, 11.6f, cz, 6, 5, 3, 16, 0); } break;
    default: break;
  }
}
/* warsztat wujka: ceglany garaż z lat dwudziestych, cztery osie: drzwi z oknem kantoru i trzy bramy, nad nimi fabryczne okna, schodkowa attyka z malowanym szyldem */
static void wa_okno(const Face *f, const Look *l, float s0, float s1, float y0, float y1, uint32_t h, int far) { /* drobne szybki, zakurzone: w otwartym domu mleczne */
  if (h % 5 < 2) { mb_paint(0xFFFFD8A0, L_MULLION); P_.emis = 0.3f; P_.flags = VF_NIGHT; } else mb_paint(0xFFB4C4C2, L_MULLION);
  if (far) { fquv(f, s0, s1, y0, y1, 0.012f, 0, 0, s1 - s0, y1 - y0); return; }
  szyba(f, s0, s1, y0, y1, 0.012f, 0, 0, s1 - s0, y1 - y0);
  mb_paint(l->wf, L_PAINT); fb_(f, s0 - 0.03f, s0, y0, y1, 0, 0.03f, 27); fb_(f, s1, s1 + 0.03f, y0, y1, 0, 0.03f, 27); mb_paint(l->tc, l->trim); fb_(f, s0 - 0.08f, s1 + 0.08f, y0 - 0.07f, y0, 0, 0.07f, 31); fb_(f, s0 - 0.08f, s1 + 0.08f, y1, y1 + 0.10f, 0, 0.035f, 31);
}
static void wa_mur(const Face *f, float s0, float s1, float y0, float y1, float d0, float d1) { /* odcinek attyki: pełna bryła, widać ją i od dachu */
  V3 a = fp(f, s0, y0, d0), b = fp(f, s1, y1, d1); mb_box_faces(O, v3(fminf(a.x, b.x), y0, fminf(a.z, b.z)), v3(fmaxf(a.x, b.x), y1, fmaxf(a.z, b.z)), 63 & ~4);
}
static void wa_lampa(const Face *f, float s, float y, float d, int swiatlo) { /* emaliowany klosz na gęsiej szyi */
  V3 P[7]; for (int k = 0; k < 7; k++) { float t = k / 6.0f, a = t * PI_F * 0.92f; P[k] = fp(f, s, y + sinf(a) * 0.24f, 0.01f + d * (1 - cosf(a)) * 0.51f); } mb_paint(0xFF26302A, L_PAINT); for (int k = 0; k < 6; k++) mb_beam(O, P[k], P[k + 1], 0.011f);
  V3 c = P[6]; mb_paint(0xFF2C5040, L_PAINT); mb_cyl(O, v3(c.x, c.y - 0.13f, c.z), 0.15f, 0.045f, 0.12f, 10, 2); mb_cyl(O, v3(c.x, c.y - 0.02f, c.z), 0.04f, 0.03f, 0.05f, 7, 2); mb_paint(0xFFF0EADA, L_PAINT); mb_cyl(O, v3(c.x, c.y - 0.131f, c.z), 0.143f, 0.04f, 0.001f, 10, 1);
  mb_paint(0xFFFFE8B0, L_WHITE); P_.emis = 0.9f; P_.flags = VF_NIGHT; mb_sphere(O, v3(c.x, c.y - 0.115f, c.z), 0.034f, 0.034f, 0.034f, 6); if (swiatlo) addlight(c.x, c.y - 0.16f, c.z, 2.3f, 1.8f, 1.05f, 3.6f, 5);
}
static void style_warsztat(const CBld *b, const Look *l, float H, int far) {
  const uint32_t COK = 0xFF7E8C80; const float w = b->w, d = b->d; Face f; float n;
  for (int k = 0; k < 4; k++) {
    side_face(b, k, &f, &n); int front = k == b->front; float nh = Lb ? Lb->sas[lside(&f)] / 4.0f : 0; int zas = nh > 0; const int wl = front ? l->wall : l->side; const uint32_t c = front ? l->wc : l->sc;
    mb_paint(COK, wl); P_.uvs = l->uvs; fq(&f, 0, n, 0, 0.52f, 0); mb_paint(c, wl); P_.uvs = l->uvs; fq(&f, 0, n, 0.52f, H, 0); if (zas && nh > H - 0.3f && !front) continue; uint32_t h = H32(b->seed, k, 33);
    if (front) {
      const float q = n / 4; okno(&f, l, q * 0.5f + 0.25f, q * 0.5f + 1.20f, 0.44f, 1.28f, 0.012f, 2, 7, 100, 1); drzwi(&f, 0.80f, 1.40f, 0.02f, 1.18f, 0.012f, 0xFF3C5A4A, 0);
      if (!far) { mb_paint(l->tc, l->trim); fb(&f, q * 0.5f + 0.15f, q * 0.5f + 1.30f, 0.36f, 0.44f, 0, 0.09f); fb(&f, 0.70f, q * 0.5f + 1.30f, 1.29f, 1.42f, 0, 0.05f); fb(&f, 0.70f, 0.79f, 0, 1.29f, 0, 0.04f); fb(&f, 1.41f, 1.50f, 0, 1.29f, 0, 0.04f); wa_lampa(&f, 1.10f, 1.52f, 0.42f, 1); }
      for (int i = 0; i < 4; i++) { float m = (i + 0.5f) * q; wa_okno(&f, l, m - 1.1f, m + 1.1f, 1.74f, 2.40f, h >> (i * 3), far); if (!i) continue;
        mb_paint(0xFF3E5A4C, L_GARAGE); brama(&f, m - 1.1f, m + 1.1f, 0, 1.45f, 0.012f, 2, 1); if (far) continue;
        mb_paint(l->tc, l->trim); P_.uvs = 0.7f; fb(&f, m - 1.24f, m - 1.1f, 0.52f, 1.45f, 0, 0.06f); fb(&f, m + 1.1f, m + 1.24f, 0.52f, 1.45f, 0, 0.06f); mb_paint(0xFF34383A, L_PAINT); fb(&f, m - 1.24f, m + 1.24f, 1.45f, 1.60f, 0, 0.05f); fb(&f, m - 1.24f, m + 1.24f, 1.45f, 1.475f, 0, 0.10f); fb(&f, m - 1.24f, m + 1.24f, 1.575f, 1.60f, 0, 0.10f); /* dwuteownik nad bramą */
        mb_paint(0xFFFFFFFF, L_FABULA); static const u8 PAS = FAB_PASY; for (int e = -1; e <= 1; e += 2) { V3 p = fp(&f, m + e * 1.17f, 0, 0.09f); fquv(&f, m + e * 1.17f - 0.07f, m + e * 1.17f + 0.07f, 0, 0.52f, 0.012f, FAB_RC[PAS][0] / 512.0f, FAB_RC[PAS][1] / 512.0f, FAB_RC[PAS][0] / 512.0f + 0.10f, FAB_RC[PAS][1] / 512.0f + 0.12f); mb_paint(0xFF2A2C2E, L_PAINT); mb_cyl(O, v3(p.x, -0.05f, p.z), 0.075f, 0.06f, 0.30f, 9, 2); mb_paint(0xFFFFFFFF, L_FABULA); } }
      if (!far) for (int i = 0; i <= 4; i++) { float s = CLAMP(i * q, 0.17f, n - 0.17f); mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fb(&f, s - 0.17f, s + 0.17f, 0.32f, 2.50f, 0, 0.09f); mb_paint(l->tc, l->trim); P_.uvs = 0.7f; fb(&f, s - 0.20f, s + 0.20f, 0, 0.32f, 0, 0.13f); fb(&f, s - 0.20f, s + 0.20f, 2.50f, 2.60f, 0, 0.13f); }
      mb_paint(l->tc, l->trim); P_.uvs = 0.7f; fb(&f, 0, n, 2.60f, 2.70f, 0, 0.07f);
      /* attyka: środek wysoki, barki niżej */
      static const float A[5][3] = {{0, 0.09f, 0.10f}, {0.09f, 0.24f, 0.42f}, {0.24f, 0.76f, 0.92f}, {0.76f, 0.91f, 0.42f}, {0.91f, 1, 0.10f}}; for (int i = 0; i < 5; i++) { float s0 = A[i][0] * n, s1 = A[i][1] * n, y = H + A[i][2]; mb_paint(l->wc, l->wall); P_.uvs = l->uvs; wa_mur(&f, s0, s1, H - 0.03f, y, -0.24f, 0); if (far) continue; mb_paint(l->tc, l->trim); wa_mur(&f, s0 - (i == 1 || i == 2 ? 0.05f : 0), s1 + (i == 3 || i == 2 ? 0.05f : 0), y, y + 0.09f, -0.28f, 0.06f); }
      { float sw = 4.96f, sh = sw * 0.25f, y0 = 2.80f; mb_paint(0xFFFFFFFF, L_FABULA); fquv(&f, n * 0.5f - sw * 0.5f, n * 0.5f + sw * 0.5f, y0, y0 + sh, 0.062f, FAB_UV(FAB_SZYLD)); if (!far) { mb_paint(0xFF2A1A14, L_PAINT); fb_(&f, n * 0.5f - sw * 0.5f, n * 0.5f + sw * 0.5f, y0, y0 + sh, 0, 0.06f, 15); } }
      if (far) continue; for (int e = -1; e <= 1; e++) wa_lampa(&f, n * 0.5f + e * 1.9f, H + 0.86f, 0.62f, e != 0);
      neon_blade(&f, n - 0.17f, 1.10f, "GARAGE", 0x810915, H + 0.1f); mb_paint(0xFFFFFFFF, L_FABULA);
      fquv(&f, q - 0.15f, q + 0.15f, 1.60f, 1.90f, 0.096f, FAB_UV(FAB_OLEJ)); fquv(&f, 0.16f + 0.30f, 0.70f, 0.95f, 1.07f, 0.012f, FAB_UV(FAB_NIE_PALIC));
      continue; }
    if (zas) continue;
    if (k == (b->front ^ 1)) { /* tył: okno kantoru, szatnia, toaleta */ wa_okno(&f, l, w * 0.42f, w * 0.42f + 0.80f, 0.70f, 1.30f, h, far); wa_okno(&f, l, w * 0.28f, w * 0.28f + 0.40f, 0.90f, 1.30f, h >> 3, far); okno(&f, l, w * 0.70f, w * 0.70f + 1.10f, 0.50f, 1.30f, 0.012f, 2, 11, 80, 1); if (!far) { mb_paint(l->tc, l->trim); fb(&f, w * 0.70f - 0.08f, w * 0.70f + 1.18f, 0.42f, 0.50f, 0, 0.07f); fb(&f, w * 0.70f - 0.08f, w * 0.70f + 1.18f, 1.30f, 1.40f, 0, 0.035f); } }
    else { const int lewa = (k & 1) == 0; const float L0 = 3.76f; for (int i = 0; i < 4; i++) { float s = L0 + (d - L0) * (i + 0.5f) / 4 + 0.05f; if (!lewa) s = n - s; wa_okno(&f, l, s - 0.85f, s + 0.85f, 1.42f, 2.30f, h >> (i * 2), far); }
      if (lewa) { drzwi(&f, 4.15f, 4.75f, 0.02f, 1.18f, 0.012f, 0xFF4A5A4E, 0); if (!far) { mb_paint(l->tc, l->trim); fb(&f, 4.05f, 4.85f, 1.19f, 1.30f, 0, 0.05f); wa_lampa(&f, 4.45f, 1.34f, 0.36f, 1); } okno(&f, l, 1.45f, 2.45f, 0.55f, 1.32f, 0.012f, 2, 5, 80, 1); if (!far) { mb_paint(l->tc, l->trim); fb(&f, 1.37f, 2.53f, 0.47f, 0.55f, 0, 0.07f); fb(&f, 1.37f, 2.53f, 1.32f, 1.42f, 0, 0.035f); } } else wa_okno(&f, l, n - 2.40f, n - 1.40f, 0.95f, 1.34f, h >> 9, far);
      if (!far) { mb_paint(0xFFFFFFFF, L_FABULA); float s = lewa ? n - 1.0f : 0.35f; fquv(&f, s, s + 0.70f, 0.90f, 1.25f, 0.012f, FAB_UV(FAB_OPONY)); mb_paint(l->sc, l->side); P_.uvs = l->suvs; for (int i = 0; i <= 5; i++) { float q = CLAMP(i * n / 5, 0.12f, n - 0.12f); fb_(&f, q - 0.12f, q + 0.12f, 0, 0.36f, 0, 0.06f, 27 | 8); } } }
  }
  parapet_roof(b, H); float y = H - (dachLod ? 0.10f : 0.22f); for (int e = 0; e < 3; e++) swietlik(b->x + w * 0.5f, b->z + d * (0.42f + e * 0.19f), y, 0.7f, 1.25f);
  komin(b->x + 0.55f, b->z + d * 0.64f, y, 0.95f, 0.02f); if (far) return;
  mb_paint(0xFF9A9C98, L_CORRUGATED); for (int e = -1; e <= 1; e += 2) { mb_cyl(O, v3(b->x + w * 0.5f + e * 3.6f, y, b->z + d * 0.52f), 0.17f, 0.17f, 0.34f, 9, 0); mb_sphere(O, v3(b->x + w * 0.5f + e * 3.6f, y + 0.46f, b->z + d * 0.52f), 0.27f, 0.20f, 0.27f, 9); }
}
static void style_resort(const CBld *b, const Look *l, float H, int far) { /* biały drewniany dom nad jeziorem: wysokie okna z półokrągłym naświetlem, portyk, dach czterospadowy z wieżyczką, nocą sznury żarówek */
  static const uint32_t D_[4] = {0xFF5F8E7C, 0xFFA85A44, 0xFF6E8CA4, 0xFF7E9A66}; uint32_t h = H32(b->seed, 5, 97), dc = D_[h & 3]; float w = b->w, d = b->d, cx = b->x + w * 0.5f, cz = b->z + d * 0.5f, he = H - 0.34f, rise = fminf(w, d) * 0.20f, yo = (b->floors - 1) * FL; const char *nap = b->sign >= 0 ? neon_word(b->sign) : NULL; int bal = nap && !strcmp(nap, "DANCING"); if (bal) nap = "BALLROOM"; else if (nap && !strcmp(nap, "OYSTERS")) nap = "OYSTER HOUSE";
  for (int k = 0; k < 4; k++) {
    Face s; float m; side_face(b, k, &s, &m); int front = k == b->front, nb = (int)(m / 1.9f + 0.5f); if (nb < 1) nb = 1; if (front && !(nb & 1)) nb--; float bw = m / nb; mb_paint(l->wc, l->wall); P_.uvs = l->uvs; fq(&s, 0, m, 0, H, 0); if (Lb && Lb->sas[lside(&s)] / 4.0f > H - 0.5f) continue;
    if (!far) { mb_paint(0xFFB8AC98, L_STONE); P_.uvs = 0.6f; fb_(&s, -0.05f, m + 0.05f, 0, 0.30f, 0, 0.05f, 24 | 3); }
    for (int i = 0; i < nb; i++) { float c = (i + 0.5f) * bw, r = fminf(0.50f, bw * 0.30f), y0 = 0.50f, y1 = 1.62f; uint32_t q = H32(b->seed + k * 31, i, 23); if (front && i == nb / 2) continue;
      if (far) { mb_paint(l->wf, L_OKNO + (q % 100 < 70 ? 5 : 0) + (int)(q >> 4) % 5); if (q % 100 < 70) { P_.emis = 0.42f; P_.flags = VF_NIGHT; } fquv(&s, c - r, c + r, y0 + yo, y1 + yo, 0.012f, 0, 0, 1, 1); if (yo > 0) fquv(&s, c - r, c + r, y0, y1 - 0.3f, 0.012f, 0, 0, 1, 1); continue; }
      if (yo > 0) { okno(&s, l, c - r, c + r, y0, 1.30f, 0.014f, 2, q ^ 77, 60, 0); mb_paint(l->tc, l->trim); fb_(&s, c - r - 0.07f, c - r, y0, 1.30f, 0, 0.035f, 27); fb_(&s, c + r, c + r + 0.07f, y0, 1.30f, 0, 0.035f, 27); fb_(&s, c - r - 0.09f, c + r + 0.09f, 1.30f, 1.40f, 0, 0.05f, 31); fb_(&s, c - r - 0.10f, c + r + 0.10f, y0 - 0.07f, y0, 0, 0.07f, 31); }
      float a0 = y0 + yo, a1 = y1 + yo; okno(&s, l, c - r, c + r, a0, a1, 0.014f, 2, q, 70, 0); mb_paint(l->tc, l->trim); fb_(&s, c - r - 0.07f, c - r, a0, a1, 0, 0.035f, 27); fb_(&s, c + r, c + r + 0.07f, a0, a1, 0, 0.035f, 27); fb_(&s, c - r - 0.10f, c + r + 0.10f, a0 - 0.07f, a0, 0, 0.07f, 31); fb_(&s, c - r - 0.07f, c + r + 0.07f, a1, a1 + 0.05f, 0, 0.045f, 31);
      enum { SG = 8 }; for (int e = 0; e < SG; e++) { float t0 = PI_F * e / SG, t1 = PI_F * (e + 1) / SG, c0 = cosf(t0), s0 = sinf(t0), c1 = cosf(t1), s1 = sinf(t1), r2 = r + 0.075f, yb = a1 + 0.05f; glass(q, 70); mb_quad(O, fp(&s, c, yb, 0.012f), fp(&s, c, yb, 0.012f), fp(&s, c - c1 * r, yb + s1 * r * 0.72f, 0.012f), fp(&s, c - c0 * r, yb + s0 * r * 0.72f, 0.012f), 0.4f, 0.1f, 0.6f, 0.4f); mb_paint(l->tc, l->trim); V3 p0 = fp(&s, c - c0 * r, yb + s0 * r * 0.72f, 0.035f), p1 = fp(&s, c - c1 * r, yb + s1 * r * 0.72f, 0.035f), q0 = fp(&s, c - c0 * r2, yb + s0 * r2 * 0.75f, 0.035f), q1 = fp(&s, c - c1 * r2, yb + s1 * r2 * 0.75f, 0.035f); mb_quad_world(O, p0, p1, q1, q0); if (e && !(e & 1)) mb_beam(O, fp(&s, c, yb, 0.022f), fp(&s, c - c0 * r, yb + s0 * r * 0.72f, 0.022f), 0.012f); }
    }
    if (far) continue; mb_paint(l->tc, l->trim); P_.uvs = 0.8f; for (int i = 0; i <= nb; i++) { float c = CLAMP(i * bw, 0.09f, m - 0.09f); fb_(&s, c - 0.09f, c + 0.09f, 0.30f, he, 0, 0.05f, 19); } if (yo > 0) fb_(&s, 0, m, FL - 0.04f, FL + 0.06f, 0, 0.06f, 28); fb_(&s, -0.06f, m + 0.06f, he, H, 0, 0.08f, 28 | 3); fb_(&s, -0.10f, m + 0.10f, H - 0.09f, H, 0, 0.18f, 31);
    kxne_bulbs(O, fp(&s, 0.1f, H - 0.13f, 0.205f), fp(&s, m - 0.1f, H - 0.13f, 0.205f), v3(s.nx, 0, s.nz), mi_mid ? 0.8f : 0.40f, 0.030f, 0xFFFFD890, 0, mi_mid);
  }
  hip_roof(b->x, b->z, b->x + w, b->z + d, H, rise, L_SIDING, dc, 0.42f); float tw = CLAMP(fminf(w, d) * 0.085f, 0.55f, 1.0f), ty = H + rise - 0.35f; /* wieżyczka z żaluzjami */
  mb_paint(l->wc, l->wall); P_.uvs = l->uvs; mb_box_faces(O, v3(cx - tw, ty - 0.5f, cz - tw), v3(cx + tw, ty + 1.25f, cz + tw), 63 & ~4); hip_roof(cx - tw, cz - tw, cx + tw, cz + tw, ty + 1.25f, tw * 1.1f, L_SIDING, dc, 0.16f); if (far) return;
  Face w4[4] = {{cx + tw, cz - tw, -1, 0, 0, -1}, {cx - tw, cz + tw, 1, 0, 0, 1}, {cx - tw, cz - tw, 0, 1, -1, 0}, {cx + tw, cz + tw, 0, -1, 1, 0}}; for (int k = 0; k < 4; k++) { mb_paint(0xFFFFD49A, L_WINDOW); P_.emis = 0.40f; P_.flags = VF_NIGHT; fquv(&w4[k], tw * 0.45f, tw * 1.55f, ty + 0.28f, ty + 0.98f, 0.012f, 0, 0, 1, 1); mb_paint(l->tc, l->trim); fb_(&w4[k], tw * 0.38f, tw * 1.62f, ty + 0.20f, ty + 0.28f, 0, 0.06f, 31); fb_(&w4[k], tw * 0.38f, tw * 1.62f, ty + 0.98f, ty + 1.06f, 0, 0.05f, 31); fb_(&w4[k], tw * 0.97f, tw * 1.03f, ty + 0.28f, ty + 0.98f, 0, 0.03f, 19); }
  flagpole(cx, ty + 1.25f + tw * 1.0f, cz, 2.0f); for (int k = 0; k < 4; k++) flagpole(k & 1 ? b->x + w - 0.1f : b->x + 0.1f, H + 0.02f, k & 2 ? b->z + d - 0.1f : b->z + 0.1f, 1.5f);
  /* portyk: dwoje drzwi, kolumny, tympanon z szyldem, nad nim litery na ramie */
  Face f; float n; side_face(b, b->front, &f, &n); float c = n * 0.5f, pw = 1.75f, pd = 1.05f, yb = 1.86f; mb_paint(0xFFC8BEAC, L_STONE); P_.uvs = 0.6f; fb(&f, c - pw, c + pw, 0, 0.10f, 0, pd + 0.12f);
  for (int e = 0; e < 2; e++) drzwi(&f, c + (e ? 0 : -0.44f), c + (e ? 0.44f : 0), 0.105f, 1.30f, 0.012f, l->wf, e); mb_paint(l->tc, l->trim); fb(&f, c - 0.54f, c - 0.45f, 0.10f, 1.70f, 0, 0.05f); fb(&f, c + 0.45f, c + 0.54f, 0.10f, 1.70f, 0, 0.05f); fb(&f, c - 0.54f, c + 0.54f, 1.70f, 1.78f, 0, 0.07f); fb(&f, c - 0.45f, c + 0.45f, 1.30f, 1.36f, 0, 0.04f); glass(3, 100); fquv(&f, c - 0.45f, c + 0.45f, 1.36f, 1.70f, 0.014f, 0, 0, 1, 0.4f);
  columns(&f, c - pw + 0.18f, c - 0.80f, 2, 0.10f, yb, pd - 0.12f, 0.10f, 0xFFFAF8F2); columns(&f, c + 0.80f, c + pw - 0.18f, 2, 0.10f, yb, pd - 0.12f, 0.10f, 0xFFFAF8F2); mb_paint(l->tc, l->trim); fb(&f, c - pw, c + pw, yb, yb + 0.42f, 0, pd + 0.04f); sign_quad(&f, c, 2.3f, yb + 0.03f, yb + 0.39f, pd + 0.045f, b->sign >= 0 ? b->sign : 33);
  { V3 a = fp(&f, c - pw - 0.12f, yb + 0.42f, pd + 0.14f), e = fp(&f, c + pw + 0.12f, yb + 0.42f, pd + 0.14f), t = fp(&f, c, yb + 1.05f, pd + 0.14f), a2 = fp(&f, c - pw - 0.12f, yb + 0.42f, -0.3f), e2 = fp(&f, c + pw + 0.12f, yb + 0.42f, -0.3f), t2 = fp(&f, c, yb + 1.05f, -0.3f); mb_paint(l->wc, l->wall); P_.uvs = l->uvs; mb_quad_world(O, a, e, t, t); mb_paint(dc, L_SIDING); P_.uvs = 0.8f; mb_quad_world(O, a2, a, t, t2); mb_quad_world(O, e, e2, t2, t); mb_paint(l->tc, l->trim); mb_beam(O, a, t, 0.04f); mb_beam(O, e, t, 0.04f);
    kxne_bulbs(O, a, t, v3(f.nx, 0, f.nz), 0.30f, 0.032f, 0xFFFFD890, 0, mi_mid); kxne_bulbs(O, t, e, v3(f.nx, 0, f.nz), 0.30f, 0.032f, 0xFFFFD890, 0, mi_mid); }
  if (nap) { float lh = 0.62f, L = kxne_width(nap, lh); if (L > n * 0.8f) { lh *= n * 0.8f / L; L = n * 0.8f; } V3 p = fp(&f, c, H + 0.62f + lh * 0.5f + 0.22f, 0.10f); mb_paint(0xFF33363A, L_PAINT); for (int q = 0; q < 2; q++) fb(&f, c - L * 0.5f - 0.15f, c + L * 0.5f + 0.15f, H + 0.66f + q * (lh + 0.24f), H + 0.69f + q * (lh + 0.24f), 0.03f, 0.06f); for (float x = c - L * 0.5f; x <= c + L * 0.5f + 0.01f; x += L / 5) { fb(&f, x - 0.015f, x + 0.015f, H - 0.05f, H + 0.62f + lh, 0.03f, 0.06f); mb_beam(O, fp(&f, x, H + 0.55f + lh, 0.03f), fp(&f, x, H + 0.35f, -0.75f), 0.014f); }
    neon_on(p, v3(f.nx, 0, f.nz), nap, lh, 0, bal ? 0xFFFF5A48 : 0xFF6AD8FF, 0xFFB02A28, 0); V3 q = fp(&f, c, H + 0.7f, 0.9f); neon_light(q, bal ? 0xFFFF5A48 : 0xFF6AD8FF, 2.2f, 6.0f, 0); }
  V3 p = fp(&f, c, 1.7f, 0.6f); addlight(p.x, p.y, p.z, 2.6f, 2.0f, 1.2f, 5.0f, 5);
}
static void style_new(const CBld *b, const Look *l, float H, int far) {
  switch (b->style) {
    case S_ROWHOUSE: style_rowh(b, l, H, far); break;
    case S_MANSION: style_mansion(b, l, H, far); break;
    case S_VILLA: style_villa(b, l, H, far); break;
    case S_COTTAGE: case S_FARMHOUSE: case S_CABIN: style_cottage(b, l, H, far); break;
    case S_BARN: case S_BOATHOUSE: style_barn(b, l, H, far); break;
    case S_RESORT: style_resort(b, l, H, far); break;
    case S_WARSZTAT: style_warsztat(b, l, H, far); break;
    case S_COURT: style_court(b, l, H, far); break;
    case S_SKY: style_sky(b, l, H, far); break;
    default: style_other(b, l, H, far); break;
  }
}
/* sylwetka na horyzont: pudło z oknami, dach i nic więcej */
void bld_box(int i) {
  const CBld *b = bl_begin(i); if (!Lb) return;
  Look l = look_of(b); float H = bld_height(b), w = b->w, d = b->d; int s = b->style, tall = s == S_SKY || s == S_DECO;
  int hip = s == S_BUNGALOW || s == S_HOUSE || s == S_MANSION || s == S_VILLA || s == S_PAVILION || s == S_RESORT, gab = s == S_COTTAGE || s == S_FARMHOUSE || s == S_CABIN || s == S_BARN || s == S_BOATHOUSE || s == S_CHAPEL || s == S_CHURCH || s == S_SHED;
  int L = l.wall == L_BRICK || l.wall == L_BRICK_DARK || l.wall == L_SIDING || l.wall == L_WOOD ? L_FAR_BRICK : s == S_DECO ? L_FAR_DECO : L_FAR_STONE, plain = s == S_ELEVATOR || s == S_STADIUM || s == S_SHED || s == S_BARN;
  float y1 = tall ? H * 0.62f : H;
  for (int t = 0; t < (tall ? 2 : 1); t++) {
    float in = t ? fminf(w, d) * 0.14f : 0, a = t ? y1 : 0, e = t ? H : y1; Face F[4] = {{w - in, in, -1, 0, 0, -1}, {in, d - in, 1, 0, 0, 1}, {in, in, 0, 1, -1, 0}, {w - in, d - in, 0, -1, 1, 0}};
    for (int k = 0; k < 4; k++) { float n = (k < 2 ? w : d) - 2 * in, nh = t ? 0 : neigh(&F[k], 0); if (nh >= e) continue; float y = nh > 0 ? floorf(nh / FL) * FL : a; if (!a && !nh) y = -0.6f; if (plain) mb_paint(l.wc, l.wall); else if (L == L_FAR_DECO) mb_paint(l.wc, L); else far_paint(&l); int of = (b->seed + k * 13) & 63; fquv(&F[k], 0, n, y, e, 0, of / 8.0f, y / FL / 8, (of + (int)(n / l.bay + 0.5f)) / 8.0f, e / FL / 8); }
    if (!hip && !gab) { dach_paint(b); mb_quad_world(O, v3(in, e, in), v3(in, e, d - in), v3(w - in, e, d - in), v3(w - in, e, in)); }
  }
  uint32_t rc = RC_[(H32(b->seed, 7, 61) >> 4) % 6];
  if (hip || gab) { float ri = fminf(w, d) * 0.3f; if (ri > 2.4f) ri = 2.4f; mb_paint(rc, L_SHINGLE); V3 A = v3(-0.2f, H, -0.2f), B = v3(-0.2f, H, d + 0.2f), C = v3(w + 0.2f, H, d + 0.2f), D = v3(w + 0.2f, H, -0.2f); if (w >= d) { float m = hip ? d * 0.5f : 0; V3 p = v3(m, H + ri, d * 0.5f), q = v3(w - m, H + ri, d * 0.5f); mb_quad_world(O, B, C, q, p); mb_quad_world(O, D, A, p, q); mb_quad_world(O, A, B, p, p); mb_quad_world(O, C, D, q, q); } else { float m = hip ? w * 0.5f : 0; V3 p = v3(w * 0.5f, H + ri, m), q = v3(w * 0.5f, H + ri, d - m); mb_quad_world(O, A, B, q, p); mb_quad_world(O, C, D, p, q); mb_quad_world(O, D, A, p, p); mb_quad_world(O, B, C, q, q); } }
  if (s == S_CHURCH) for (int q = 0; q < 2; q++) { mb_paint(l.wc, l.wall); mb_box_faces(O, v3(q ? w - 2.3f : 0, 0, d - 2.3f), v3(q ? w : 2.3f, H + 5, d), 63 & ~4); }
  if (tall && s == S_SKY && H > 24) { mb_paint(0xFF9AC0A8, L_METAL); mb_cyl(O, v3(w * 0.5f, H, d * 0.5f), fminf(w, d) * 0.3f, 0.05f, fminf(w, d) * 0.5f, 4, 0); }
  bl_end();
}
/* ---------------------------------------------------------------- wejścia dla gry */
void bld_scan(int i) {
  const CBld *b = bl_begin(i);
  Face f; float n;
  side_face(b, b->front, &f, &n);
  if (b->style == S_COMMERCIAL || (b->style == S_OFFICE && b->sign >= 0)) {
    Unit u[6];
    int k = shop_units(b, &f, n, u);
    for (int q = 0; q < k; q++) {
      if (u[q].story || !shop_interior(u[q].sign)) continue;
      V3 p = fp(&f, u[q].door, 0, 0.55f);
      if (Lb || tile_kind(TT((int)floorf(p.x), (int)floorf(p.z))) == K_FLOOR) add_shop(p.x, p.z, f.nx, f.nz, u[q].sign);
    }
  }
  bl_end();
}
/* podmurówka: dom na stoku stoi równo, a mur schodzi aż do ziemi */
static void foundation(const CBld *b, const Look *l) {
  if (!Lb) return;
  float lo = 0, c = cosf(lbSrc->yaw), s = sinf(lbSrc->yaw);
  for (int k = 0; k < 8; k++) { static const signed char Q[8][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {0, -1}, {0, 1}, {1, 0}, {-1, 0}}; float x = Q[k][0] * lbSrc->fw * 0.5f, z = Q[k][1] * lbSrc->fd * 0.5f; lo = fminf(lo, town_terrain(lbSrc->cx + x * c + z * s, lbSrc->cz - x * s + z * c) - lbSrc->y); }
  mb_paint(0xFFC4BCB0, l->wall == L_SIDING || l->wall == L_WOOD ? L_STONE : L_CONCRETE); P_.uvs = 0.6f;
  for (int k = 0; k < 4; k++) { Face f; float n; side_face(b, k, &f, &n); fq(&f, 0, n, lo - 0.25f, 0.012f, 0.004f); } /* zakładka na mur: styk brzeg w brzeg przeświecał punktami */
}
static void open_begin(int i); static void open_end(void);
void bld_build(int i) {
  const CBld *b = bl_begin(i); open_begin(i);
  Look l = look_of(b);
  float H = bld_height(b);
  switch (b->style) {
    case S_TWOFLAT: style_twoflat(b, &l, H); sides(b, &l, H, 1); parapet_roof(b, H); roof_clutter(b, H); break;
    case S_BUNGALOW: style_bungalow(b, &l, H); break;
    case S_OFFICE: case S_HOTEL: case S_HOSPITAL: style_office(b, &l, H); break;
    case S_DECO: style_deco(b, &l, H, 0); break;
    case S_WAREHOUSE: style_warehouse(b, &l, H); break;
    case S_FACTORY: style_factory(b, &l, H); break;
    case S_SHED: style_shed(b, &l, H); break;
    case S_CIVIC: case S_BANK: case S_POLICE: case S_DEPOT: okY = b->style == S_DEPOT ? 3.3f : 1e9f; style_civic(b, &l, H); okY = 1e9f; break;
    case S_THEATRE: style_theatre(b, &l, H); break;
    case S_CHURCH: style_church(b, &l, H); break;
    case S_GAS: style_gas(b, &l, H); break;
    case S_HOUSE: style_house(b, &l, H); break;
    case S_SHOWROOM: style_showroom(b, &l, H); break;
    case S_GARAGE: style_garage(b, &l, H); break;
    case S_ROWHOUSE: case S_MANSION: case S_VILLA: case S_COTTAGE: case S_FARMHOUSE: case S_BARN: case S_CABIN: case S_COURT: case S_SKY: case S_MARKET: case S_DINER: case S_SCHOOL:
    case S_ELEVATOR: case S_STADIUM: case S_GLASSHOUSE: case S_PAVILION: case S_LIGHTHOUSE: case S_BOATHOUSE: case S_CHAPEL: case S_RESORT: case S_WARSZTAT: style_new(b, &l, H, 0); break;
    default: style_rowhouse(b, &l, H); sides(b, &l, H, 1); parapet_roof(b, H); roof_clutter(b, H); break;
  }
  open_end(); foundation(b, &l);
  bl_end();
}
/* z daleka: bryła z teksturą okien, charakterystyczna sylwetka */
static void far_body(const CBld *b);
void bld_far(int i) { const CBld *b = bl_begin(i); far_body(b); Look l = look_of(b); foundation(b, &l); dachLod = 0; bl_end(); }
static void far_body(const CBld *b) {
  dachLod = 1;
  Look l = look_of(b);
  float H = bld_height(b);
  if (b->style >= S_ROWHOUSE) { style_new(b, &l, H, 1); return; }
  int L = l.wall == L_BRICK || l.wall == L_BRICK_DARK ? L_FAR_BRICK : b->style == S_DECO ? L_FAR_DECO : L_FAR_STONE;
  float y1 = b->style == S_DECO ? floorf(b->floors * 0.5f) * FL : H;
  for (int k = 0; k < 4; k++) {
    Face f; float n;
    side_face(b, k, &f, &n);
    float nh = 1e9f;
    for (int s = 0; s < (int)n; s++) nh = fminf(nh, neigh(&f, s));
    if (Lb && nh > 0) { mb_paint(l.sc, l.side); P_.uvs = l.suvs; fq(&f, 0, n, 0, fminf(nh, y1), 0); }
    if (nh >= y1 - 0.01f) continue;
    float y = nh > 0 ? floorf(nh / FL) * FL : 0;
    if (b->style == S_SHED || b->style == S_FACTORY || b->style == S_CHURCH || b->style == S_BUNGALOW) { mb_paint(l.wc, l.wall); P_.uvs = l.uvs; fq(&f, 0, n, y, y1, 0); }
    else { if (L == L_FAR_DECO) mb_paint(l.wc, L); else far_paint(&l); int of = (b->seed + k * 13) & 63; fquv(&f, 0, n, y, y1, 0, of / 8.0f, y / FL / 8, (of + floorf(n / l.bay + 0.5f)) / 8, y1 / FL / 8); }
    if (l.corn > 0.1f && k == b->front) { mb_paint(l.tc, l.trim); fb_(&f, 0, n, y1 - 0.2f, y1, 0, l.corn, 28); }
  }
  if (b->style == S_DECO) { dach_paint(b); mb_quad_world(O, v3(b->x, y1, b->z), v3(b->x, y1, b->z + b->d), v3(b->x + b->w, y1, b->z + b->d), v3(b->x + b->w, y1, b->z)); style_deco(b, &l, H, 1); return; }
  if (b->style == S_BUNGALOW || b->style == S_HOUSE) { hip_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, b->style == S_HOUSE ? 1.5f : 1.15f, L_SHINGLE, 0xFFD8C8C0, 0.2f); return; }
  if (b->style == S_SHED || b->style == S_CHURCH) {
    gable_roof(b->x, b->z, b->x + b->w, b->z + b->d, H, b->style == S_CHURCH ? fminf(b->w, b->d) * 0.55f : fminf(b->w, b->d) * 0.2f, b->style == S_CHURCH ? b->front >= 2 : b->w >= b->d, L_CORRUGATED, 0xFFA8A098, l.wall, l.wc, 0.2f);
    if (b->style == S_CHURCH) { Face f; float n; side_face(b, b->front, &f, &n); for (int q = 0; q < 2; q++) { V3 t = fp(&f, q ? n - 1.15f : 1.15f, 0, -0.9f); mb_paint(l.wc, l.wall); mb_box_faces(O, v3(t.x - 1.15f, 0, t.z - 1.15f), v3(t.x + 1.15f, H + 5, t.z + 1.15f), 63 & ~4); mb_paint(0xFF9AC0A8, L_METAL); mb_cyl(O, v3(t.x, H + 5, t.z), 1.4f, 0.02f, 3.6f, 6, 0); } }
    return;
  }
  parapet_roof(b, H); if (b->style != S_CIVIC && b->style != S_FACTORY && b->style != S_BUNGALOW) roof_clutter(b, H);
  if (b->style == S_CIVIC) { mb_paint(0xFF9AC0A8, L_METAL); mb_sphere(O, v3(b->x + b->w * 0.5f, H + 1.1f, b->z + b->d * 0.5f), 2.3f, 2.0f, 2.3f, 8); }
  if (b->style == S_DEPOT) { float tx = b->x + b->w * 0.5f, tz = b->z + 1.6f; mb_paint(l.wc, L_STONE); mb_box_faces(O, v3(tx - 1.2f, H, tz - 1.2f), v3(tx + 1.2f, H + 5, tz + 1.2f), 63 & ~4); }
}

/* spis otworów domu; siatka nie powstaje */
int bld_open_scan(int i, BldOpen *v, int max) {
  static MB tmp; MB *o = O; int sc = Tscan; tmp.n = 0; O = &tmp; Tscan = 1; int tg = city_tag_now(); city_tag(TAG_MESHONLY); Op.mode = 1; Op.n = Op.nc = 0; Op.v = v; Op.max = max < BLD_NOPEN ? max : BLD_NOPEN; bld_build(i); int n = Op.n < Op.max ? Op.n : Op.max; Op.mode = 0; O = o; Tscan = sc; city_tag(tg); return n;
}
int bld_units(int i, BldUnit *o) {
  const CBld *b = bl_begin(i); Face f; float n; Unit u[6]; int k = 0; if (Lb && (b->style == S_COMMERCIAL || (b->style == S_OFFICE && b->sign >= 0))) { side_face(b, b->front, &f, &n); k = shop_units(b, &f, n, u); float q = lbSrc->fw / Lb->w; for (int j = 0; j < k; j++) o[j] = (BldUnit){(u[j].a - n * 0.5f) * q, (u[j].b - n * 0.5f) * q, (u[j].door - n * 0.5f) * q, u[j].sign}; }
  int m = O ? O->n : 0; lbN = m; bl_end(); return k;
}
/* domy z otwartą elewacją: bld_build pyta, które otwory są prawdziwe */
static const u8 *(*opUse)(int i, const BldOpen **v, int *n);
void bld_open_set(const u8 *(*cb)(int i, const BldOpen **v, int *n)) { opUse = cb; }
static void open_begin(int i) { /* po bl_begin: Lb jest już ustawione */
  if (Op.mode == 1) return; Op.mode = 0; Op.nc = 0; if (!opUse || !Lb || mi_mid) return; /* z odległości: szyby malowane */
  const BldOpen *v; int n; const u8 *u = opUse(i, &v, &n); if (!u) return;
  Op.mode = 2; Op.n = 0; Op.max = n; Op.use = u; float kx = Lb->w / lbSrc->fw, kz = Lb->d / lbSrc->fd;
  for (int k = 0; k < n; k++) if (u[k]) { float q = v[k].side < 2 ? kx : kz, p = v[k].side < 2 ? kz : kx, oa = (v[k].side < 2 ? Lb->w : Lb->d) * 0.5f, op = (v[k].side < 2 ? Lb->d : Lb->w) * 0.5f; Op.cut[Op.nc].side = v[k].side; Op.cut[Op.nc].a = v[k].a * q + oa; Op.cut[Op.nc].b = v[k].b * q + oa; Op.cut[Op.nc].y0 = v[k].y0; Op.cut[Op.nc].y1 = v[k].y1; Op.cut[Op.nc].p = v[k].p * p + op; Op.nc++; }
}
static void open_end(void) { if (Op.mode == 2) Op.mode = 0; }
/* prawdziwe położenie drzwi od ulicy wzdłuż fasady (układ domu), odczytane z elewacji; liczone raz na dom */
int bld_door_x(int i, float *dx) {
  static float *c; static const void *g; static BldOpen v[BLD_NOPEN]; if (g != (const void *)G) { free(c); c = (float *)malloc(sizeof(float) * (size_t)(G->nb + 1)); g = G; if (c) for (int k = 0; k < G->nb; k++) c[k] = 2e9f; }
  if (!c) return 0; if (c[i] > 1.5e9f) { int n = bld_open_scan(i, v, BLD_NOPEN); float best = 1e9f; c[i] = 1e9f; for (int k = 0; k < n; k++) if (v[k].side == 1 && v[k].kind == BO_DOOR && v[k].y0 < 0.4f && fabsf(v[k].a + v[k].b) < best) { best = fabsf(v[k].a + v[k].b); c[i] = (v[k].a + v[k].b) * 0.5f; } }
  if (c[i] > 5e8f) return 0; *dx = c[i]; return 1;
}
int bld_door_fast; /* 1 = przybliżone położenie (przy zakładaniu całej mapy) */
int bld_door(int i, float *x, float *z, float *nx, float *nz) {
  if (!G || i < 0 || i >= G->nb) return 0; float ex = 0; int exact = Mi && !bld_door_fast && bld_door_x(i, &ex);
  const CBld *b = bl_begin(i);
  Face f; float n;
  side_face(b, b->front, &f, &n);
  float c = door_tile(&f, n);
  if (c < 0) {
    if (b->style == S_COMMERCIAL) { Unit u[6]; int k = shop_units(b, &f, n, u); c = u[H32(b->seed, 3, 5) % (unsigned)k].door; }
    else c = n * 0.5f;
  }
  V3 p = fp(&f, c, 0, 0.35f);
  *x = p.x; *z = p.z; *nx = f.nx; *nz = f.nz;
  if (Lb) { /* na miejsce w świecie */
    float co = cosf(lbSrc->yaw), si = sinf(lbSrc->yaw), lx = (p.x - Lb->w * 0.5f) * lbSrc->fw / Lb->w, lz = (p.z - Lb->d * 0.5f) * lbSrc->fd / Lb->d; if (exact) lx = ex;
    *x = lbSrc->cx + lx * co + lz * si; *z = lbSrc->cz - lx * si + lz * co; *nx = si; *nz = co;
  }
  bl_end();
  return 1;
}
int bld_class(int i) {
  switch (G->b[i].style) {
    case S_TENEMENT: case S_TWOFLAT: case S_BUNGALOW: case S_HOTEL: return BC_HOME;
    case S_HOUSE: case S_MANSION: case S_VILLA: return BC_RICHHOME;
    case S_ROWHOUSE: case S_COTTAGE: case S_FARMHOUSE: case S_CABIN: case S_COURT: return BC_HOME;
    case S_SKY: return BC_OFFICE;
    case S_MARKET: case S_DINER: return BC_SHOP;
    case S_BARN: case S_ELEVATOR: case S_BOATHOUSE: return BC_PLANT;
    case S_SCHOOL: case S_CHAPEL: return BC_CIVIC;
    case S_STADIUM: case S_GLASSHOUSE: case S_PAVILION: case S_LIGHTHOUSE: case S_RESORT: return BC_FUN;
    case S_COMMERCIAL: case S_SHOWROOM: return BC_SHOP;
    case S_OFFICE: case S_DECO: case S_BANK: return BC_OFFICE;
    case S_WAREHOUSE: case S_FACTORY: case S_SHED: case S_DEPOT: case S_GARAGE: case S_WARSZTAT: return BC_PLANT;
    case S_THEATRE: return BC_FUN;
    case S_CIVIC: case S_CHURCH: case S_POLICE: case S_HOSPITAL: return BC_CIVIC;
    default: return BC_OTHER;
  }
}
/* pomiar (KX_BLDSTAT): ile trójkątów ma dom z bliska i z daleka, i ile z nich ma najmniejszy wymiar powyżej progu */
void bld_stat(void) {
  static MB m; static long n[64], full[64], far_[64], t[64][5]; static const float PR_[5] = {0.003f, 0.006f, 0.012f, 0.024f, 0.05f}; MB *o = O; int sc = Tscan; Tscan = 1; int tg = city_tag_now(); city_tag(TAG_MESHONLY);
  for (int i = 0; i < G->nb; i += 7) { int s = G->b[i].style; O = &m; m.n = 0; bld_build(i); n[s]++; full[s] += m.n / 3;
    for (int k = 0; k + 2 < m.n; k += 3) { const float *a = m.v[k].p, *b = m.v[k + 1].p, *c = m.v[k + 2].p; V3 e = v3(b[0] - a[0], b[1] - a[1], b[2] - a[2]), f = v3(c[0] - a[0], c[1] - a[1], c[2] - a[2]), g = v3sub(f, e); float ar = v3len(v3cross(e, f)), l = fmaxf(v3len(e), fmaxf(v3len(f), v3len(g))), h = l > 0 ? ar / l : 0; for (int q = 0; q < 5; q++) t[s][q] += (h > 0) * ar * 0.5f > PR_[q]; }
    m.n = 0; bld_far(i); far_[s] += m.n / 3; }
  O = o; Tscan = sc; city_tag(tg); long N = 0, A = 0, B = 0, T[5] = {0};
  for (int s = 0; s < 64; s++) if (n[s]) { fprintf(stderr, "styl %2d: %4ld domow, blisko %6ld, daleko %5ld, .003 %5ld .006 %5ld .012 %5ld .024 %5ld .05 %5ld\n", s, n[s], full[s] / n[s], far_[s] / n[s], t[s][0] / n[s], t[s][1] / n[s], t[s][2] / n[s], t[s][3] / n[s], t[s][4] / n[s]); N += n[s]; A += full[s]; B += far_[s]; for (int q = 0; q < 5; q++) T[q] += t[s][q]; }
  if (N) fprintf(stderr, "razem %ld: blisko %ld, daleko %ld, .003 %ld .006 %ld .012 %ld .024 %ld .05 %ld\n", N, A / N, B / N, T[0] / N, T[1] / N, T[2] / N, T[3] / N, T[4] / N);
}
