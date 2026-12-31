/* Nowe miasto: wczytanie mapy, teren, ulice, drzewa, nabrzeża i strumieniowanie na trzech poziomach szczegółowości (kx_world). */
#include "miasto.h"
#include "kolej.h"
#include "tramwaj.h"
#include "lokale.h"
#include "woda.h"
#include "kx_img.h"
#include "kx_pak.h"
#include "kx_prof.h"
#include "kx_water.h"

Miasto *Mi;
static Miasto *Md;           /* wczytane dane (jedno miasto) */
static KxWorld Wd; static int built;
#define C4 4

/* ---------------------------------------------------------------- wczytanie */
typedef struct { const u8 *p; int n; } Sek;
static Sek sek(const u8 *raw, int len, const char *tag) {
  for (int i = 4; i + 8 <= len;) { int n; memcpy(&n, raw + i + 4, 4); if (n < 0 || i + 8 + n > len) break; if (!memcmp(raw + i, tag, 4)) return (Sek){raw + i + 8, n}; i += 8 + n; }
  return (Sek){NULL, 0};
}
static void *kopia(Sek s) { void *p = malloc((size_t)s.n + 4); if (p && s.n) memcpy(p, s.p, (size_t)s.n); return p; }
static short *siatka16(Sek s, int gn) { /* młodsze bajty, potem starsze; różnice wierszami */
  int n = gn * gn; short *o = (short *)malloc(sizeof(short) * (size_t)n); if (!o || s.n < n * 2) { free(o); return NULL; }
  for (int i = 0; i < n; i++) { short d = (short)(s.p[i] | s.p[n + i] << 8); o[i] = (short)(d + (i % gn ? o[i - 1] : i ? o[i - gn] : 0)); }
  return o;
}
static float roadh(void *ctx, float x, float z) { (void)ctx; return mi_terrain(x, z); }
static u8 *Raw; static int RawN; /* rozpakowany plik: trzymany od pierwszego użycia do wczytania mapy */
static u8 *surowe(int *n) {
  int len = 0, hint; if (Raw || Md) { *n = RawN; return Raw; }
  const u8 *d = kx_asset("miasto.bin", &len); if (!d || len < 16) return NULL;
  memcpy(&hint, d + 4, 4); Raw = kx_inflate(d + 8, len - 8, hint, &RawN);
  if (!Raw || RawN != hint || memcmp(Raw, "KXM1", 4)) { kx_jpg_free(Raw); Raw = NULL; return NULL; }
  *n = RawN; return Raw;
}
const char *miasto_street(int i) { /* i-ta nazwa ulicy (bez powtórzeń) albo NULL; działa już przed wczytaniem mapy (tekstury tabliczek) */
  static const char *nm[200]; static char buf[6000]; static int n = -1;
  if (n < 0) { n = 0; int rl = 0, bn = 0; u8 *raw = surowe(&rl); if (!raw) return NULL; Sek o = sek(raw, rl, "ODCI"), t = sek(raw, rl, "NAPI");
    for (int e = 0; e < o.n / 16 && n < 200; e++) { u16 q; memcpy(&q, o.p + e * 16 + 6, 2); if (q >= t.n) continue; const char *s = (const char *)t.p + q; int k = 0, l = (int)strlen(s); while (k < n && strcmp(nm[k], s)) k++; if (k < n || !l || bn + l + 1 > (int)sizeof buf) continue; memcpy(buf + bn, s, (size_t)l + 1); nm[n++] = buf + bn; bn += l + 1; } }
  return i >= 0 && i < n ? nm[i] : NULL;
}
int miasto_load(void) {
  if (Md) return 1;
  int rl = 0; u8 *raw = surowe(&rl); if (!raw || S.nmaps >= MAX_MAPS) return 0;
  Miasto *m = Md = (Miasto *)calloc(1, sizeof *m); int nag[4]; Sek s = sek(raw, rl, "NAGL"); memcpy(nag, s.p, 16);
  m->w = nag[0]; m->h = nag[1]; m->c = nag[2]; m->gn = nag[3];
  m->hy = siatka16(sek(raw, rl, "WYSO"), m->gn); m->wl = siatka16(sek(raw, rl, "POZW"), m->gn);
  m->tile = (u8 *)kopia(sek(raw, rl, "KAFL")); m->dz = (u8 *)kopia(sek(raw, rl, "DZIE")); m->las = (u8 *)kopia(sek(raw, rl, "LASY")); m->txt = (char *)kopia(sek(raw, rl, "NAPI"));
  { s = sek(raw, rl, "BRZE"); int w = m->w / 2; m->sd = (signed char *)kopia(s); for (int i = 0; i < s.n; i++) m->sd[i] = (signed char)(m->sd[i] + (i % w ? m->sd[i - 1] : i ? m->sd[i - w] : 0)); }
  static KxrProf PROF[9] = { /* ta sama kolejność co PORDER w tools/mapa/siec.py */
    {0, 3.0f, 0, 0, 0, 0, 0, 0}, {1, 1.7f, 1.15f, 0, 2.0f, 0, 1, 0}, {1, 2.1f, 1.25f, 0, 2.6f, 0, 1, 1}, {2, 1.75f, 1.25f, 0, 3.0f, 0, 1, 2}, {2, 1.75f, 0, 2.4f, 2.6f, 0, 1, 1},
    {2, 1.85f, 0, 0.9f, 0, 0.7f, 0, 1}, {1, 1.8f, 0, 0, 0, 0.8f, 0, 1}, {0, 2.9f, 0, 0, 0, 0.5f, 0, 0}, {1, 2.2f, 0.6f, 0, 1.3f, 0, 1, 1}};
  KxRoads *r = &m->road; r->prof = PROF; r->nprof = 9; r->h = roadh;
  s = sek(raw, rl, "WEZL"); r->nnode = s.n / 12; r->node = (KxrNode *)calloc((size_t)r->nnode + 1, sizeof(KxrNode));
  for (int i = 0; i < r->nnode; i++) { memcpy(&r->node[i].x, s.p + i * 12, 4); memcpy(&r->node[i].z, s.p + i * 12 + 4, 4); r->node[i].sig = s.p[i * 12 + 8]; }
  s = sek(raw, rl, "ODCI"); r->nedge = s.n / 16; r->edge = (KxrEdge *)calloc((size_t)r->nedge + 1, sizeof(KxrEdge)); m->ename = (u16 *)calloc((size_t)r->nedge + 1, 2); m->eflag = (u8 *)calloc((size_t)r->nedge + 1, 1);
  for (int i = 0; i < r->nedge; i++) { const u8 *p = s.p + i * 16; KxrEdge *e = &r->edge[i]; memcpy(&e->a, p, 2); memcpy(&e->b, p + 2, 2); e->prof = p[4]; m->eflag[i] = e->flags = p[5]; memcpy(&m->ename[i], p + 6, 2); memcpy(&e->p0, p + 8, 4); memcpy(&e->n, p + 12, 4); }
  s = sek(raw, rl, "PUNK"); r->npt = s.n / 8; r->pt = (KxrPt *)kopia(s);
  s = sek(raw, rl, "MOST"); r->nbr = s.n / 24; r->br = (KxrBridge *)calloc((size_t)r->nbr + 1, sizeof(KxrBridge));
  for (int i = 0; i < r->nbr; i++) { const u8 *p = s.p + i * 24; KxrBridge *b = &r->br[i]; memcpy(&b->e, p, 2); b->kind = p[2]; float f[5]; memcpy(f, p + 4, 20); b->s0 = f[0]; b->s1 = f[1]; b->y0 = f[2]; b->y1 = f[3]; b->hump = f[4]; }
  s = sek(raw, rl, "NDZI"); m->nzone = s.n / 4; m->zone = (MZone *)kopia(s);
  s = sek(raw, rl, "PARK"); m->npark = s.n / 28; m->park = (MPark *)kopia(s);
  s = sek(raw, rl, "PLAC"); m->nplac = s.n / 24; m->plac = (MPlac *)kopia(s);
  s = sek(raw, rl, "PROM"); m->nprom = s.n / 8; m->prom = (MAleja *)kopia(s); m->promp = kopia(sek(raw, rl, "PROP"));
  s = sek(raw, rl, "ALEJ"); m->nal = s.n / 8; m->al = (MAleja *)kopia(s); m->alp = kopia(sek(raw, rl, "ALEP")); s = sek(raw, rl, "DRZE"); m->ndrz = s.n / 6; m->drz = (MDrzewo *)kopia(s);
  s = sek(raw, rl, "MIEJ"); m->npl = s.n / 20; m->pl = (MPlace *)kopia(s);
  s = sek(raw, rl, "MURY"); m->nwrun = s.n / 8; m->wrun = kopia(s); m->wall = kopia(sek(raw, rl, "MURP"));
  s = sek(raw, rl, "TORY"); m->nrail = s.n / 16; m->rail = (MRail *)kopia(s); m->rp = kopia(sek(raw, rl, "TORP")); s = sek(raw, rl, "WIAD"); m->nspan = s.n / 12; m->span = (MSpan *)kopia(s);
  /* mapa i CityDef: te same domy i obiekty, których używa reszta gry */
  MapDef *md = &S.maps[S.nmaps++]; memset(md, 0, sizeof *md);
  snprintf(md->id, sizeof md->id, "chicago"); snprintf(md->name, sizeof md->name, "Chicago"); snprintf(md->music, sizeof md->music, "%s", S.nmaps > 1 ? S.maps[0].music : ""); snprintf(md->bg, sizeof md->bg, "miasto");
  md->w = m->w; md->h = m->h; md->big = m->tile; md->ambient = 1; md->ex = -1;
  CityDef *g = md->city = (CityDef *)calloc(1, sizeof *g); g->mi = m;
  s = sek(raw, rl, "DOMY"); g->nb = s.n / 44; g->b = (CBld *)calloc((size_t)g->nb + 1, sizeof(CBld));
  m->bcw = m->w / 16; int nc = m->bcw * m->bcw; m->bcell = (int *)malloc(sizeof(int) * (size_t)nc); m->dcell = (int *)malloc(sizeof(int) * (size_t)nc); for (int i = 0; i < nc; i++) m->bcell[i] = m->dcell[i] = -1;
  m->bnext = (int *)malloc(sizeof(int) * (size_t)(g->nb + 1));
#define CELL(X, Z) (CLAMP((int)((Z) / 16), 0, m->bcw - 1) * m->bcw + CLAMP((int)((X) / 16), 0, m->bcw - 1))
  for (int i = 0; i < g->nb; i++) {
    const u8 *p = s.p + i * 44; CBld *b = &g->b[i]; float f[6]; memcpy(f, p, 24); u16 q[2]; memcpy(q, p + 32, 4);
    b->cx = f[0]; b->cz = f[1]; b->y = f[2]; b->fw = f[3]; b->fd = f[4]; b->yaw = f[5]; b->floors = p[24]; b->style = p[25]; b->kl = p[26]; b->ul = p[27]; b->sign = (signed char)(p[28] == 255 ? -1 : p[28] >= 32 ? p[28] + 16 : p[28]); /* numery 32..47 zajmują szyldy starej mapy */ b->ty = p[29]; b->cof = p[30];
    b->seed = (short)(q[0] & 0x7FFF); memcpy(b->sas, p + 36, 4); b->place = -1; b->front = 1;
    float c = fabsf(cosf(b->yaw)), n = fabsf(sinf(b->yaw)), hx = (b->fw * c + b->fd * n) * 0.5f, hz = (b->fw * n + b->fd * c) * 0.5f; /* obrys do przybliżeń */
    b->x = (short)floorf(b->cx - hx); b->z = (short)floorf(b->cz - hz); b->w = (short)ceilf(hx * 2); b->d = (short)ceilf(hz * 2);
    int k = CELL(b->cx, b->cz); m->bnext[i] = m->bcell[k]; m->bcell[k] = i;
  }
  for (int i = 0; i < m->npl; i++) if (!m->pl[i].typ && m->pl[i].idx >= 0 && m->pl[i].idx < g->nb) g->b[m->pl[i].idx].place = (short)i;
  s = sek(raw, rl, "OBIE"); g->ndeco = s.n / 32; g->deco = (CDeco *)calloc((size_t)g->ndeco + 1, sizeof(CDeco)); m->dnext = (int *)malloc(sizeof(int) * (size_t)(g->ndeco + 1));
  for (int i = 0; i < g->ndeco; i++) {
    float f[7]; u16 q[2]; memcpy(f, s.p + i * 32, 28); memcpy(q, s.p + i * 32 + 28, 4); CDeco *o = &g->deco[i];
    o->kind = (u8)q[0]; o->x = f[0]; o->z = f[1]; o->yaw = f[5]; o->s = f[6] > 0 ? f[6] : 1; int k = CELL(o->x, o->z); m->dnext[i] = m->dcell[k]; m->dcell[k] = i;
  }
  kx_jpg_free(raw); Raw = NULL;
  if (!m->hy || !m->wl || !m->tile || !m->sd) { S.nmaps--; free(m); Md = NULL; return 0; }
  kxr_init(r);
  for (int i = 0; i < r->nbr; i++) { KxrBridge *b = &r->br[i]; float x, z, dx, dz; kxr_pt(r, b->e, b->s0, &x, &z, &dx, &dz); b->y0 = mi_terrain(x, z); kxr_pt(r, b->e, b->s1, &x, &z, &dx, &dz); b->y1 = mi_terrain(x, z); }
  for (int i = 0; i < g->nb; i++) { /* próg domu na poziomie chodnika albo ziemi przed wejściem */
    CBld *q = &g->b[i]; float s = sinf(q->yaw), c = cosf(q->yaw), d = q->fd * 0.5f + 0.35f, x = q->cx + s * d, z = q->cz + c * d; KxrHit k; float y = mi_terrain(x, z);
    if (kxr_query(r, x, z, &k) && !k.bridge) y = k.y; q->y = y;
  }
  return 1;
}

/* ---------------------------------------------------------------- pola */
static float spline(const short *g, float x, float z) { /* kwadratowy B-splajn: ciągły razem z nachyleniem */
  int n = Md->gn; float u = CLAMP(x / C4, 0, n - 1.001f), v = CLAMP(z / C4, 0, n - 1.001f); int i = (int)(u + 0.5f), j = (int)(v + 0.5f); float a = u - i, b = v - j;
  float wx[3] = {0.5f * (0.5f - a) * (0.5f - a), 0.75f - a * a, 0.5f * (0.5f + a) * (0.5f + a)}, wz[3] = {0.5f * (0.5f - b) * (0.5f - b), 0.75f - b * b, 0.5f * (0.5f + b) * (0.5f + b)}, s = 0;
  if (i > 0 && j > 0 && i < n - 1 && j < n - 1) { const short *p = g + (j - 1) * n + i - 1; for (int k = 0; k < 3; k++, p += n) s += wz[k] * (wx[0] * p[0] + wx[1] * p[1] + wx[2] * p[2]); }
  else for (int k = 0; k < 3; k++) for (int q = 0; q < 3; q++) s += wz[k] * wx[q] * g[CLAMP(j + k - 1, 0, n - 1) * n + CLAMP(i + q - 1, 0, n - 1)];
  return s / 256;
}
float mi_terrain(float x, float z) { return Md ? spline(Md->hy, x, z) : 0; }
static float wlev(float x, float z) { return spline(Md->wl, x, z); }
float mi_water(float x, float z) { return wlev(x, z); }
float mi_sd(float x, float z) {
  int w = Md->w / 2, h = Md->h / 2; float u = CLAMP(x * 0.5f - 0.5f, 0, w - 1.001f), v = CLAMP(z * 0.5f - 0.5f, 0, h - 1.001f); int i = (int)u, j = (int)v; float a = u - i, b = v - j; const signed char *p = Md->sd + j * w + i;
  return ((p[0] * (1 - a) + p[1] * a) * (1 - b) + (p[w] * (1 - a) + p[w + 1] * a) * b) / 8;
}
static int gi(float x, float z) { return CLAMP((int)(z / C4 + 0.5f), 0, Md->gn - 1) * Md->gn + CLAMP((int)(x / C4 + 0.5f), 0, Md->gn - 1); }
int mi_wall(float x, float z) { return Md->las[gi(x, z)] >> 7; }
int mi_zone(float x, float z) { int d = Md->dz[CLAMP((int)(z / C4), 0, Md->gn - 1) * Md->gn + CLAMP((int)(x / C4), 0, Md->gn - 1)]; return d < Md->nzone ? d : -1; }
static int ztyp(float x, float z) { int d = mi_zone(x, z); return d < 0 ? DT_NIC : Md->zone[d].typ; }
int mi_zone_typ(float x, float z) { return Md ? ztyp(x, z) : DT_NIC; }
const char *mi_zone_name(float x, float z) { int d = Md ? mi_zone(x, z) : -1; return d < 0 ? NULL : Md->txt + Md->zone[d].name; }
const char *mi_street(float x, float z, int k) {
  float s, l; int e = Md ? kxr_near(&Md->road, x, z, 9, &s, &l) : -1; if (e < 0) return NULL;
  const char *n = Md->txt + Md->ename[e]; if (!k) return *n ? n : NULL;
  for (int end = 0; end < 2; end++) { const KxrEdge *E = &Md->road.edge[e]; const KxrNode *N = &Md->road.node[end ? E->b : E->a]; if (hypotf(N->x - x, N->z - z) > 14) continue;
    for (int i = 0; i < N->deg; i++) { const char *q = Md->txt + Md->ename[Md->road.arm[N->c0 + i].e]; if (*q && strcmp(q, n)) return q; } }
  return NULL;
}
const MPlace *mi_place(const char *id) { for (int i = 0; Md && i < Md->npl; i++) if (!strcmp(Md->txt + Md->pl[i].id, id)) return &Md->pl[i]; return NULL; }
static int tl(int x, int z) { return x < 0 || z < 0 || x >= Md->w || z >= Md->h ? 'x' : Md->tile[(size_t)z * Md->w + x]; }

float mi_ground(float x, float y, float z) {
  KxrHit q; float t = mi_terrain(x, z), g;
  if (y < 55 && y > -20 && lok_ground(x, y, z, &g)) return g;
  if (y < 55 && kol_ground(x, y, z, &g)) return g;
  if (kxr_query(&Md->road, x, z, &q)) { if (!q.bridge || y > q.y - 1.0f) return q.y; }
  if (mi_sd(x, z) > 0 && mi_wall(x, z)) return wlev(x, z) - 2.4f;
  return t;
}

/* ---------------------------------------------------------------- grunt */
typedef struct { short layer; uint32_t col; } MSurf;
static int base_char(float x, float z) { /* podłoże pod domami i ulicami */
  switch (ztyp(x, z)) {
    case DT_LOOP: case DT_OBRZEZE: case DT_RIVERNORTH: case DT_LEVEE: case DT_CHINATOWN: case DT_MOTORY: case DT_RZEZNIE: case DT_RYNEK: return 'o';
    case DT_FABRYKI: case DT_HUTA: return 'l';
    case DT_NIC: return ';';
    default: return '"';
  }
}
static MSurf surf(int c, float x, float z) {
  if (c == '.' || c == ',' || c == 'U' || c == '+' || c == '*' || c == 'x') { /* pod skrajem chodnika i pod ścianą leży to, co obok: trawnik skweru dochodzi do samych płyt i do muru */
    int d = base_char(x, z), ix = (int)x, iz = (int)z; if (d == 'o' && c != 'x') for (int k = 0; k < 24; k++) { static const signed char S_[24][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1},{2,0},{-2,0},{0,2},{0,-2},{2,1},{-2,1},{2,-1},{-2,-1},{1,2},{-1,2},{1,-2},{-1,-2},{2,2},{-2,2},{2,-2},{-2,-2}}; int n = tl(ix + S_[k][0], iz + S_[k][1]); if (n == 'o') break; if (n == '"') { d = n; break; } }
    c = d;
  }
  if (c == '~') c = kxwa_big(x, z) ? 'v' : '/';
  switch (c) {
    case '"': return (MSurf){L_GRASS, 0xFFF4F6E8};
    case ';': return (MSurf){L_WILDGRASS, 0xFFE6D8C0};
    case '{': return (MSurf){L_WILDGRASS, 0xFFA8A088};
    case '}': return (MSurf){L_DIRT, 0xFFC0A890};
    case '(': return (MSurf){L_WILDGRASS, 0xFFFFE8A8};
    case 'l': return (MSurf){L_DIRT, 0xFFFFFFFF};
    case '/': if (pk_path(x, z) < 1.5f) return (MSurf){L_GRASS, 0xFFF4F6E8}; return (MSurf){L_GRAVEL, 0xFFE8DCC4}; /* alejka w parku to osobna wstęga (park.c): pod nią jest trawnik */
    case 'v': return (MSurf){L_SAND, 0xFFFFFFFF};
    case ':': return (MSurf){L_COBBLE, 0xFFE8E4DE};
    case '=': return (MSurf){L_SIDING, 0xFF948B7E}; /* deski mola */
    case 'c': return (MSurf){L_ASPHALT, 0xFFE0DCD8};
    default: return (MSurf){L_SIDEWALK, 0xFFE6E2DA}; /* w zwartej zabudowie plac między domem a chodnikiem to te same płyty */
  }
}
void mi_surf(float x, float z, int *layer, uint32_t *col) { MSurf s = surf(tl((int)x, (int)z), x, z); *layer = s.layer; *col = s.col; }
enum { GMAX = 26 };
typedef struct { float p[3], n[3]; float w, sd; float c[3]; } GV;
static void gv_mix(GV *o, const GV *a, const GV *b, float t) { const float *p = (const float *)a, *q = (const float *)b; float *r = (float *)o; for (unsigned i = 0; i < sizeof(GV) / sizeof(float); i++) r[i] = p[i] + (q[i] - p[i]) * t; }
static void gv_put(const GV *v, int la, int lb) {
  Vert *o = mb_push(O, 1); memset(o, 0, sizeof *o); memcpy(o->p, v->p, 12); memcpy(o->n, v->n, 12); o->uv[0] = v->p[0] * 0.5f; o->uv[1] = v->p[2] * 0.5f; o->uv[2] = (float)la;
  for (int k = 0; k < 3; k++) o->c[k] = (u8)CLAMP(v->c[k], 0, 255);
  if (lb >= 0) { o->bone = VB_BLEND; o->bone2 = (u8)lb; o->w2 = (u8)(CLAMP(v->w, 0, 1) * 255); }
}
static float road_drop(float x, float z) { /* grunt pod jezdnią i chodnikiem chowa się tuż pod nimi */
  KxrHit q; if (!kxr_query(&Md->road, x, z, &q) || q.bridge) return 0;
  return CLAMP(-q.out * 0.25f, 0, 0.24f);
}
/* pod urządzonym domem gruntu nie ma: obrys parteru wycina się z kafli */
static float hole[8][6]; static int nhole;
static void holes(float x0, float z0, float x1, float z1) {
  float o[6]; nhole = 0; for (int k = 0; nhole < 8 && lok_hole(k, o); k++) { float r = hypotf(o[4], o[5]); if (o[0] + r > x0 && o[0] - r < x1 && o[1] + r > z0 && o[1] - r < z1) memcpy(hole[nhole++], o, sizeof o); }
}
static int hole_cut(const GV *q, int la, int lb) { /* wielokąt minus prostokąty; 0 = kafel cały */
  static GV po[24][10], ne[24][10]; int cnt[24], nc[24], np = 1, hit = 0; memcpy(po[0], q, 4 * sizeof(GV)); cnt[0] = 4;
  for (int h = 0; h < nhole; h++) {
    const float *o = hole[h]; float mx = (q[0].p[0] + q[2].p[0]) * 0.5f - o[0], mz = (q[0].p[2] + q[2].p[2]) * 0.5f - o[1]; if (mx * mx + mz * mz > (hypotf(o[4], o[5]) + 1.6f) * (hypotf(o[4], o[5]) + 1.6f)) continue;
    int nn = 0;
    for (int p = 0; p < np; p++) {
      GV in[10]; int ni = cnt[p]; memcpy(in, po[p], (size_t)ni * sizeof(GV));
      for (int s = 0; s < 4 && ni >= 3; s++) { /* po kolei odcina to, co leży poza każdym bokiem */
        GV a[10], b[10]; int na = 0, nb = 0;
        for (int k = 0; k < ni; k++) {
          const GV *u = &in[k], *w = &in[(k + 1) % ni]; float d[2]; for (int t = 0; t < 2; t++) { const GV *g = t ? w : u; float x = g->p[0] - o[0], z = g->p[2] - o[1], lx = x * o[2] - z * o[3], lz = x * o[3] + z * o[2]; d[t] = s == 0 ? lx - o[4] : s == 1 ? -lx - o[4] : s == 2 ? lz - o[5] : -lz - o[5]; }
          if (d[0] <= 0 && ni < 10) a[na++] = *u; if (d[0] >= 0) b[nb++] = *u; if ((d[0] < 0 && d[1] > 0) || (d[0] > 0 && d[1] < 0)) { GV m; gv_mix(&m, u, w, d[0] / (d[0] - d[1])); a[na++] = m; b[nb++] = m; }
          if (na > 8 || nb > 8) break;
        }
        if (nb >= 3 && nn < 24) { memcpy(ne[nn], b, (size_t)nb * sizeof(GV)); nc[nn++] = nb; } ni = na; memcpy(in, a, (size_t)na * sizeof(GV));
      }
      if (ni >= 3) hit = 1;
    }
    np = nn; memcpy(po, ne, sizeof po); memcpy(cnt, nc, sizeof cnt);
  }
  if (!hit) return 0;
  for (int p = 0; p < np; p++) for (int k = 1; k + 1 < cnt[p]; k++) { gv_put(&po[p][0], la, lb); gv_put(&po[p][k], la, lb); gv_put(&po[p][k + 1], la, lb); }
  return 1;
}
/* równy kawałek n x n kafli tej samej nawierzchni: wachlarz ze środka przez wszystkie wierzchołki brzegu (4n trójkątów zamiast 2n², a brzeg pasuje do sąsiadów bez szpar) */
static int rowny(GV (*gv)[GMAX + 3], u8 (*pr)[GMAX + 3], int i0, int j0, int n, float tol, float tn) {
  int la = pr[j0][i0]; if (!la) return 0;
  for (int j = j0; j < j0 + n; j++) for (int i = i0; i < i0 + n; i++) if (pr[j][i] != la) return 0;
  const GV *a = &gv[j0][i0], *b = &gv[j0][i0 + n], *c = &gv[j0 + n][i0], *d = &gv[j0 + n][i0 + n]; if (fabsf(a->p[1] + d->p[1] - b->p[1] - c->p[1]) > tol * 2) return 0;
  for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) { const GV *q = &gv[j0 + j][i0 + i]; float y = a->p[1] + (b->p[1] - a->p[1]) * i / n + (c->p[1] - a->p[1]) * j / n; if (fabsf(q->p[1] - y) > tol) return 0; for (int k = 0; k < 3; k++) if (fabsf(q->c[k] - a->c[k]) > 2 || fabsf(q->n[k] - a->n[k]) > tn) return 0; }
  const GV *m = &gv[j0 + n / 2][i0 + n / 2]; for (int j = j0; j < j0 + n; j++) for (int i = i0; i < i0 + n; i++) pr[j][i] = 0;
  for (int k = 0; k < n; k++) { const GV *e[4][2] = {{&gv[j0 + k][i0], &gv[j0 + k + 1][i0]}, {&gv[j0 + n][i0 + k], &gv[j0 + n][i0 + k + 1]}, {&gv[j0 + n - k][i0 + n], &gv[j0 + n - k - 1][i0 + n]}, {&gv[j0][i0 + n - k], &gv[j0][i0 + n - k - 1]}};
    for (int q = 0; q < 4; q++) { gv_put(m, la - 1, -1); gv_put(e[q][0], la - 1, -1); gv_put(e[q][1], la - 1, -1); } }
  return 1;
}
static int GRt; /* dokładność scalania gruntu: poziom szczegółowości */
static void ground(float x0, float z0, float x1, float z1, int st, int lod) {
  static float hy[GMAX + 3][GMAX + 3], sd[GMAX + 3][GMAX + 3], dr[GMAX + 3][GMAX + 3]; static MSurf sf[GMAX + 3][GMAX + 3]; static GV gv[GMAX + 3][GMAX + 3];
  int nx = (int)((x1 - x0) / st + 0.5f), nz = (int)((z1 - z0) / st + 0.5f); if (nx > GMAX || nz > GMAX || nx < 1 || nz < 1) return;
  int wet = 0, wall = 0;
  for (int j = -1; j <= nz + 1; j++) for (int i = -1; i <= nx + 1; i++) { float x = x0 + i * st, z = z0 + j * st; hy[j + 1][i + 1] = mi_terrain(x, z); sd[j + 1][i + 1] = mi_sd(x, z); if (sd[j + 1][i + 1] > -1) { wet = 1; if (mi_wall(x, z)) wall = 1; } }
  for (int j = -1; j <= nz; j++) for (int i = -1; i <= nx; i++) { /* rodzaj gruntu kafla; stromizny są skaliste */
    float x = x0 + (i + 0.5f) * st, z = z0 + (j + 0.5f) * st; int c = tl(CLAMP((int)x, 0, Md->w - 1), CLAMP((int)z, 0, Md->h - 1)); MSurf s = surf(c, x, z);
    float a = hy[j + 1][i + 1], b = hy[j + 1][i + 2], d = hy[j + 2][i + 1], e = hy[j + 2][i + 2], r = (fmaxf(fmaxf(a, b), fmaxf(d, e)) - fminf(fminf(a, b), fminf(d, e))) / st;
    if ((s.layer == L_WILDGRASS || s.layer == L_GRASS) && r > 0.78f) s = (MSurf){L_ROCK, 0xFFF0ECE4};
    sf[j + 1][i + 1] = s;
  }
  int any = 0;
  for (int j = 0; j <= nz; j++) for (int i = 0; i <= nx; i++) {
    float x = x0 + i * st, z = z0 + j * st, y = hy[j + 1][i + 1]; GV *v = &gv[j][i];
    dr[j][i] = road_drop(x, z); if (dr[j][i] < 0.235f) any = 1;
    V3 n = v3norm(v3(hy[j + 1][i] - hy[j + 1][i + 2], 2.0f * st, hy[j][i + 1] - hy[j + 2][i + 1]));
    v->p[0] = x; v->p[1] = y - dr[j][i] - (lod > 1 ? 0.12f : 0); v->p[2] = z; v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z; v->sd = sd[j + 1][i + 1]; v->w = 0;
    for (int k = 0; k < 3; k++) v->c[k] = 0;
    for (int q = 0; q < 4; q++) { uint32_t c = sf[j + (q >> 1)][i + (q & 1)].col; v->c[0] += (c >> 16 & 255) * 0.25f; v->c[1] += (c >> 8 & 255) * 0.25f; v->c[2] += (c & 255) * 0.25f; }
    if (wet && v->sd > -9 && !wall) { float lv = wlev(x, z), k = 1 - CLAMP((y - lv - 0.03f) / 0.22f, 0, 1); if (k > 0) for (int q = 0; q < 3; q++) v->c[q] *= 1 - 0.46f * k; }
  }
  if (!any) return;
  holes(x0, z0, x1, z1); static u8 pr[GMAX + 3][GMAX + 3]; for (int j = 0; j < nz; j++) memset(pr[j], 0, (size_t)nx);
  static const int T0[6] = {0, 1, 2, 0, 2, 3}, T1[6] = {0, 1, 3, 1, 2, 3};
  for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) {
    GV q[4] = {gv[j][i], gv[j + 1][i], gv[j + 1][i + 1], gv[j][i + 1]}; /* CCW z góry */
    if (dr[j][i] >= 0.235f && dr[j][i + 1] >= 0.235f && dr[j + 1][i] >= 0.235f && dr[j + 1][i + 1] >= 0.235f) continue; /* cały pod ulicą */
    float mn = fminf(fminf(q[0].sd, q[1].sd), fminf(q[2].sd, q[3].sd)), mx = fmaxf(fmaxf(q[0].sd, q[1].sd), fmaxf(q[2].sd, q[3].sd)); int mur = wall && mx > 0 && mi_wall(q[0].p[0], q[0].p[2]);
    if (mur && mn > 0.05f) continue;
    if (!mur && mn > 0) { float lv = wlev(q[0].p[0], q[0].p[2]), top = fmaxf(fmaxf(q[0].p[1], q[1].p[1]), fmaxf(q[2].p[1], q[3].p[1])); if (top < lv - (lod ? 0.7f : 1.7f)) continue; } /* za głęboko, żeby było widać dno */
    int la = sf[j + 1][i + 1].layer, lb = -1, bn = 0;
    if (lod < 2) {
      int cnt[8], ly[8], nl = 0;
      for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) { int l = sf[j + 1 + b][i + 1 + a].layer, k = 0; if (l == la) continue; while (k < nl && ly[k] != l) k++; if (k == nl) { ly[nl] = l; cnt[nl++] = 0; } cnt[k]++; if (cnt[k] > bn) { bn = cnt[k]; lb = l; } }
      if (lb >= 0) for (int k = 0; k < 4; k++) { int ci = i + (k >= 2), cj = j + (k == 1 || k == 2), na = 0, nb = 0; for (int t = 0; t < 4; t++) { int l = sf[cj + (t >> 1)][ci + (t & 1)].layer; na += l == la; nb += l == lb; } q[k].w = nb / (float)(na + nb); }
      if (lb >= 0 && lb < la) { int l = la; la = lb; lb = l; for (int k = 0; k < 4; k++) q[k].w = 1 - q[k].w; } /* stała kolejność warstw: przejście nie przeskakuje na krawędzi kafla */
    }
    if (mur && mx > 0.05f) { /* nabrzeże: grunt kończy się dokładnie na murze */
      GV o[8]; int n = 0;
      for (int k = 0; k < 4; k++) { const GV *a = &q[k], *b = &q[(k + 1) & 3]; float sa = a->sd - 0.05f, sb = b->sd - 0.05f; if (sa <= 0) o[n++] = *a; if ((sa <= 0) != (sb <= 0)) gv_mix(&o[n++], a, b, sa / (sa - sb)); }
      for (int k = 1; k + 1 < n; k++) { gv_put(&o[0], la, lb); gv_put(&o[k], la, lb); gv_put(&o[k + 1], la, lb); }
      continue;
    }
    if (!lod && nhole && hole_cut(q, la, lb)) continue;
    if (lb < 0) { pr[j][i] = (u8)(la + 1); continue; }
    const int *t = fabsf(q[0].p[1] - q[2].p[1]) <= fabsf(q[1].p[1] - q[3].p[1]) ? T0 : T1;
    for (int k = 0; k < 6; k++) gv_put(&q[t[k]], la, lb);
  }
  static const int BL[5] = {24, 12, 16, 8, 4};
  for (int b = 0; b < 5; b++) for (int j = 0; j + BL[b] <= nz; j += BL[b]) for (int i = 0; i + BL[b] <= nx; i += BL[b]) rowny(gv, pr, i, j, BL[b], GRt > 2 ? 0.12f : GRt > 1 ? 0.05f : GRt ? 0.015f : 0.003f, GRt > 1 ? 0.12f : GRt ? 0.06f : 0.03f);
  for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) if (pr[j][i]) {
    const GV *q[4] = {&gv[j][i], &gv[j + 1][i], &gv[j + 1][i + 1], &gv[j][i + 1]}; const int *t = fabsf(q[0]->p[1] - q[2]->p[1]) <= fabsf(q[1]->p[1] - q[3]->p[1]) ? T0 : T1; for (int k = 0; k < 6; k++) gv_put(q[t[k]], pr[j][i] - 1, -1); }
  if (lod) { /* fartuch na brzegach: sąsiad może mieć inną gęstość siatki */
    float dn = lod > 1 ? 2.5f : 0.7f;
    for (int e = 0; e < 4; e++) for (int k = 0; k < (e < 2 ? nx : nz); k++) {
      int i0 = e < 2 ? k : e == 2 ? 0 : nx, j0 = e < 2 ? (e ? nz : 0) : k, i1 = e < 2 ? k + 1 : i0, j1 = e < 2 ? j0 : k + 1; GV a = gv[j0][i0], b = gv[j1][i1]; if (a.sd > -2 || b.sd > -2) continue;
      GV c = a, d = b; c.p[1] -= dn; d.p[1] -= dn; int l = sf[CLAMP(j0, 0, nz - 1) + 1][CLAMP(i0, 0, nx - 1) + 1].layer, fl = e == 0 || e == 3;
      if (fl) { gv_put(&a, l, -1); gv_put(&b, l, -1); gv_put(&d, l, -1); gv_put(&a, l, -1); gv_put(&d, l, -1); gv_put(&c, l, -1); } else { gv_put(&b, l, -1); gv_put(&a, l, -1); gv_put(&c, l, -1); gv_put(&b, l, -1); gv_put(&c, l, -1); gv_put(&d, l, -1); }
    }
  }
}

/* ---------------------------------------------------------------- ulice */
void mi_road_style(void *ctx, const KxRoads *r, int e, KxrStyle *s) {
  (void)ctx; const KxrEdge *E = &r->edge[e]; float x, z, dx, dz; kxr_pt(r, e, E->len * 0.5f, &x, &z, &dx, &dz); int t = ztyp(x, z), p = E->prof;
  s->road = L_ASPHALT; s->walk = L_SIDEWALK; s->curb = L_GRANITE; s->lawn = L_GRASS; s->paint = L_PAINT; s->med = L_GRASS;
  s->croad = 0xFFFFFFFF; s->cwalk = 0xFFFFFFFF; s->ccurb = 0xFFF0ECE4; s->clawn = 0xFFF4F6E8; s->cline = 0xFFD8D4C8; s->caxis = 0xFFD8B45A; s->uroad = 0.45f; s->uwalk = 0.5f; s->wear = 120; s->zebra = 1;
  s->tram = E->flags & 1;
  int bruk = t == DT_ITALIA || t == DT_RIVERNORTH || t == DT_LEVEE || t == DT_RZEZNIE || t == DT_FABRYKI || t == DT_HUTA;
  if (p == 0) { s->road = bruk || t == DT_LOOP || t == DT_OBRZEZE ? L_COBBLE : L_GRAVEL; s->croad = 0xFFD8D0C4; s->uroad = 0.7f; }
  else if (p == 7) { s->road = L_DIRT; s->croad = 0xFFFFFFFF; s->uroad = 0.4f; }
  else if (p == 1 && bruk) { s->road = L_COBBLE; s->croad = 0xFFD4CCC4; s->uroad = 0.8f; }
  if (r->prof[p].walk <= 0) { s->walk = p == 7 ? L_DIRT : L_GRAVEL; s->cwalk = p == 7 ? 0xFFB8A890 : 0xFFD8CCB8; s->uwalk = 0.5f; }
  s->loose = s->road == L_GRAVEL || s->road == L_DIRT;
  if (p >= 2 && p <= 4) s->zebra = 2;
  s->rail = L_METAL; s->setts = L_COBBLE; s->csetts = 0xFFD0C8BE;
  if (s->road == L_ASPHALT) switch (t) { case DT_LOOP: case DT_GOLD: case DT_WILLE: case DT_KENWOOD: case DT_BEVERLY: s->detail = 70; break; case DT_RZEZNIE: case DT_FABRYKI: case DT_HUTA: case DT_LEVEE: s->detail = 235; s->wear = 190; break; default: s->detail = 150; break; }
  else if (s->road == L_COBBLE) s->detail = 90;
  if (p == 1 || p == 2) switch (t) { case DT_ZACHOD: case DT_ZACHODB: case DT_POLUDNIE: case DT_KENWOOD: case DT_GOLD: case DT_OLDTOWN: case DT_BEVERLY: case DT_WILLE: case DT_MIASTECZKO: s->lawnw = p == 1 ? 0.75f : 0.9f; break; default: break; }
}

/* ---------------------------------------------------------------- drzewa */
static MB clump[2]; /* kępa lasu na horyzont */
static void clump_init(void) {
  if (clump[0].v || !g_render) return;
  MB *keep = O;
  for (int k = 0; k < 2; k++) {
    mb_init(&clump[k]); O = &clump[k];
    for (int a = 0; a < 3; a++) {
      float an = a * 1.0472f, R = k ? 3.4f : 4.4f, H = k ? 5.0f : 4.2f; V3 s = v3(cosf(an) * R, 0, sinf(an) * R); mb_paint(k ? 0xFF8E9A86 : 0xFFA6AE92, k ? L_FIR : L_LEAF); P_.flags = VF_ALPHATEST | VF_FOLIAGE;
      for (int q = 0; q < 2; q++) { V3 d = q ? v3mul(s, -1) : s; int n0 = O->n; mb_quad(O, v3(-d.x, -0.2f, -d.z), v3(d.x, -0.2f, d.z), v3(d.x, H, d.z), v3(-d.x, H, -d.z), 0, 0, 1, 1); for (int i = n0; i < O->n; i++) { Vert *v = &O->v[i]; V3 n = v3norm(v3(v->p[0], 1.6f + v->p[1], v->p[2])); v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z; } }
    }
  }
  O = keep;
}
int mi_tree(int x, int z, float *px, float *pz, int *kind, uint32_t *hs) { /* czy na tym kaflu rośnie drzewo: ta sama odpowiedź na każdym poziomie i w kolizjach */
  int d = Md->las[gi(x + 0.5f, z + 0.5f)] & 127; if (!d) return 0;
  int c = tl(x, z); if (c != '{' && c != ';' && c != '"' && c != 'l') return 0;
  uint32_t h = H32(x, z, 211); if ((int)(h & 1023) >= d * 13) return 0;
  *px = x + 0.2f + (h >> 10 & 63) * 0.01f; *pz = z + 0.2f + (h >> 16 & 63) * 0.01f;
  KxrHit q; if (kxr_query(&Md->road, *px, *pz, &q)) return 0;
  *kind = c == '{' ? (H32(x / 24, z / 24, 5) % 5 < 2 ? 1 : (h >> 22) % 5 == 0) : c == ';' ? (h >> 22) % 7 == 0 : 0; *hs = h; return 1;
}
void mi_clump(float x, float z, int kind, float s, uint32_t h) { mb_append_tf(O, &clump[kind & 1], m4_mul(m4_translate(x, mi_terrain(x, z), z), m4_scale(s, s * (0.9f + (h >> 20 & 7) * 0.04f), s))); }
static void trees(float x0, float z0, float x1, float z1, int lev) {
  if (lev > 1) {
    for (float z = z0 + 4; z < z1; z += 8) for (float x = x0 + 4; x < x1; x += 8) {
      int d = Md->las[gi(x, z)] & 127; uint32_t h = H32((int)x, (int)z, 77); if (!d || (int)(h % 8) >= d) continue;
      int c = tl((int)x, (int)z); if (c != '{' && c != ';' && c != '"') continue;
      int k = c == '{' && H32((int)x / 24, (int)z / 24, 5) % 5 < 2; float X = x + (h >> 8 & 15) * 0.2f - 1.5f, Z = z + (h >> 12 & 15) * 0.2f - 1.5f, sc = (d > 5 ? 1.0f : 0.42f) * (0.85f + (h >> 16 & 15) * 0.02f);
      mb_append_tf(O, &clump[k], m4_mul(m4_translate(X, mi_terrain(X, Z), Z), m4_scale(sc, sc * (0.9f + (h >> 20 & 7) * 0.04f), sc)));
    }
    return;
  }
  for (int z = (int)z0; z < (int)z1; z++) for (int x = (int)x0; x < (int)x1; x++) {
    float X, Z; int k; uint32_t h; if (!mi_tree(x, z, &X, &Z, &k, &h)) continue;
    int d = Md->las[gi(X, Z)] & 127; tree_add(X, mi_terrain(X, Z) - 0.03f, Z, k, lev ? (d > 5 ? 2 : 1) : d > 4 && (h >> 25 & 3) ? 3 : 0, h); if (!lev && k == 0) gr_leaves(X, Z, 1.9f, d > 4 ? 6 : 13, h);
  }
}

static void grass(float x0, float z0, float x1, float z1) { /* kępy trawy, paprocie i krzewy tuż przy graczu */
  for (int z = (int)z0; z < (int)z1; z++) for (int x = (int)x0; x < (int)x1; x++) {
    int c = tl(x, z); if (c != ';' && c != '{' && c != '(') continue; /* strzyżony trawnik kęp nie ma */ uint32_t h = H32(x, z, 311); int pole = c == '('; if (h % 9 >= (pole ? 9u : 4u)) continue;
    int big = !pole && h % 23 == 0, qd = big ? 2 : h >> 23 & 1; float cx = x + 0.15f + (h >> 16 & 7) * 0.1f, cz = z + 0.15f + (h >> 19 & 7) * 0.1f; if (mi_sd(cx, cz) > -0.4f) continue;
    float qu = (qd & 1) * 0.5f, qv = (qd >> 1) * 0.5f, a = (h >> 5 & 31) * 0.2f, r = 0.17f + (h >> 10 & 7) * 0.016f, hh = 0.12f + (h >> 13 & 7) * 0.018f, y = mi_terrain(cx, cz) - 0.02f;
    if (big) { r *= 2.2f; hh *= 3.0f; } else if (pole) { r *= 1.3f; hh *= 2.1f; } else if (c == '{') hh *= 1.3f;
    if (mi_miejsce(cx, cz) < r + 0.06f) { if (!big || mi_miejsce(cx, cz) < 0.30f) continue; hh *= 0.5f; r = mi_miejsce(cx, cz) - 0.06f; } /* cała kępa obok chodnika, alejki i tego, co stoi na ziemi */
    mb_paint(big ? 0xFFA0B084 : pole ? 0xFFF0D898 : c == '{' ? 0xFFB0BC88 : 0xFFE4DEA8, L_FOLIAGE); P_.flags = VF_ALPHATEST | VF_FOLIAGE; int n0 = O->n;
    for (int k = 0; k < (big ? 3 : 2); k++) { float dx = cosf(a + k * (big ? 1.05f : 1.57f)) * r, dz = sinf(a + k * (big ? 1.05f : 1.57f)) * r; mb_quad(O, v3(cx - dx, y, cz - dz), v3(cx + dx, y, cz + dz), v3(cx + dx, y + hh, cz + dz), v3(cx - dx, y + hh, cz - dz), qu, qv, qu + 0.5f, qv + 0.5f); mb_quad(O, v3(cx + dx, y, cz + dz), v3(cx - dx, y, cz - dz), v3(cx - dx, y + hh, cz - dz), v3(cx + dx, y + hh, cz + dz), qu + 0.5f, qv, qu, qv + 0.5f); }
    for (int k = n0; k < O->n; k++) { O->v[k].n[0] *= 0.25f; O->v[k].n[1] = 0.97f; O->v[k].n[2] *= 0.25f; } /* świecą się jak murawa pod nimi */
  }
}

/* ---------------------------------------------------------------- nabrzeża */
static void walls(float x0, float z0, float x1, float z1, int lod) {
  for (int w = 0; w < Md->nwrun; w++) {
    const float (*p)[2] = (const float (*)[2])Md->wall + Md->wrun[w][0]; int n = Md->wrun[w][1];
    float S = 0;
    for (int i = 0; i + 1 < n; i++) {
      float ax = p[i][0], az = p[i][1], bx = p[i + 1][0], bz = p[i + 1][1], L = hypotf(bx - ax, bz - az); S += L;
      float mx = (ax + bx) * 0.5f, mz = (az + bz) * 0.5f; if (mx < x0 || mx >= x1 || mz < z0 || mz >= z1 || L < 1e-3f) continue;
      float lv = wlev(mx, mz), ya = mi_terrain(ax, az), yb = mi_terrain(bx, bz), nx = (bz - az) / L, nz = -(bx - ax) / L; /* ku wodzie */
      /* ściana widziana od wody: „w prawo” to od b do a */
#define Q(y0a, y0b, y1a, y1b, o) mb_quad_world(O, v3(bx + nx * (o), y0b, bz + nz * (o)), v3(ax + nx * (o), y0a, az + nz * (o)), v3(ax + nx * (o), y1a, az + nz * (o)), v3(bx + nx * (o), y1b, bz + nz * (o)))
      mb_paint(0xFF3E4438, L_STONE); P_.uvs = 0.6f; Q(lv - 2.6f, lv - 2.6f, lv + 0.10f, lv + 0.10f, 0);
      mb_paint(0xFF77786A, L_STONE); P_.uvs = 0.6f; Q(lv + 0.10f, lv + 0.10f, lv + 0.26f, lv + 0.26f, 0);
      mb_paint(0xFFB4B0A6, L_STONE); P_.uvs = 0.6f; Q(lv + 0.26f, lv + 0.26f, ya - 0.10f, yb - 0.10f, 0);
      mb_paint(0xFFD0CCC2, L_GRANITE); P_.uvs = 0.8f; float up = 0.05f; Q(ya - 0.12f, yb - 0.12f, ya + up, yb + up, 0.05f);
      mb_quad_world(O, v3(ax + nx * 0.05f, ya + up, az + nz * 0.05f), v3(ax - nx * 0.32f, ya + up, az - nz * 0.32f), v3(bx - nx * 0.32f, yb + up, bz - nz * 0.32f), v3(bx + nx * 0.05f, yb + up, bz + nz * 0.05f));
      if (!lod) { mb_quad_world(O, v3(ax - nx * 0.32f, ya + up, az - nz * 0.32f), v3(ax - nx * 0.32f, ya - 0.1f, az - nz * 0.32f), v3(bx - nx * 0.32f, yb - 0.1f, bz - nz * 0.32f), v3(bx - nx * 0.32f, yb + up, bz - nz * 0.32f)); }
#undef Q
      if (lod) continue;
      int k = (int)(S / 5); if (k != (int)((S - L) / 5)) { mb_paint(0xFF4A3C2E, L_WOOD); mb_beam(O, v3(mx + nx * 0.1f, lv - 0.8f, mz + nz * 0.1f), v3(mx + nx * 0.1f, (ya + yb) * 0.5f - 0.18f, mz + nz * 0.1f), 0.07f); }
    }
  }
}

/* ---------------------------------------------------------------- domy i obiekty */
/* kolizje domów i obiektów powstają raz, dla całej mapy; drzewa i słupy dochodzą, gdy ktoś jest w pobliżu (coll_near) */
static void bld_colls(KxColl *c) {
  for (int i = 0; i < G->nb; i++) {
    CBld *b = &G->b[i]; float s = sinf(b->yaw), co = cosf(b->yaw), hx = b->fw * 0.5f, hz = b->fd * 0.5f;
    CBld l; bld_local(b, &l);
    kxc_box(c, b->cx, b->cz, hx, hz, b->yaw, KXC_SOLID | KXC_CAR | KXC_BULLET | (bld_height(b) > 1.6f ? KXC_SIGHT : 0)); (void)s; (void)co;
  }
}
static void houses(float x0, float z0, float x1, float z1, int lev) {
  for (int cz = (int)(z0 / 16); cz < (int)(z1 / 16 + 0.99f) && cz < Md->bcw; cz++) for (int cx = (int)(x0 / 16); cx < (int)(x1 / 16 + 0.99f) && cx < Md->bcw; cx++) {
    for (int i = Md->bcell[cz * Md->bcw + cx]; i >= 0; i = Md->bnext[i]) { if (lev == 0) bld_build(i); else if (lev == 1) bld_far(i); else bld_box(i); ul_yard(i, lev); if (!lev && g_render) gr_front(i, lev, NULL); }
    for (int i = Md->dcell[cz * Md->bcw + cx]; i >= 0; i = Md->dnext[i]) if (lev < 2 || G->deco[i].kind == DK_CHIMNEY || G->deco[i].kind == DK_GASHOLDER || G->deco[i].kind == DK_WATERTOWER || G->deco[i].kind == DK_SILO || G->deco[i].kind == DK_FERRIS) deco_build(i, lev ? 1 : 0);
  }
}

/* ---------------------------------------------------------------- komórki świata */
/* 0 pełny szczegół; 1 to samo z odległości: te same fasady, szyldy, słupy i ogrodzenia, bez źdźbeł, liści i śmieci, a silnik wyrzuca trójkąty mniejsze
 * niż piksel; 2 bryły z teksturą okien; 3 sylwetki na horyzoncie */
int mi_mid;
static void cell_build(void *ctx, int poz, float x0, float z0, float x1, float z1, MB *out) {
  (void)ctx; O = out; int lev = poz ? poz - 1 : 0; mi_mid = poz == 1; GRt = poz;
  int id = kxwd_cell(&Wd, x0 + 1, z0 + 1);
  if (!lev) { city_tag(Wd.rebuild ? TAG_MESHONLY : mi_mid ? kxwd_cell_at(&Wd, 1, x0 + 1, z0 + 1) | 1 << 24 : id); if (!Wd.rebuild && !mi_mid) brk_repair(x0, z0, x1, z1); }
  if (g_render) {
    ground(x0, z0, x1, z1, lev == 0 ? (mi_mid ? 2 : 1) : lev == 1 ? 3 : 12, mi_mid ? 1 : lev);
    kxr_emit(&Md->road, O, x0, z0, x1, z1, lev, mi_road_style, NULL);
    trees(x0, z0, x1, z1, mi_mid ? 1 : lev); pk_build(x0, z0, x1, z1, lev);
    if (!poz && g_cfg.detail >= 0.7f) grass(x0, z0, x1, z1);
    walls(x0, z0, x1, z1, lev); if (!poz) { gr_litter(x0, z0, x1, z1); KxHole h[24]; int n = gr_dziury(x0 - 9, z0 - 9, x1 + 9, z1 + 9, h, 24); if (n) mb_punch(O, 0, h, n); }
  }
  ul_build(x0, z0, x1, z1, lev);
  kol_build(x0, z0, x1, z1, lev); trm_build(x0, z0, x1, z1, lev);
  houses(x0, z0, x1, z1, lev);
  pl_build(x0, z0, x1, z1, lev);
  if (!lev) city_tag(-1); mi_mid = 0;
}
void mi_zielen(MB *out, float x0, float z0, float x1, float z1) { O = out; city_tag(TAG_MESHONLY); grass(x0, z0, x1, z1); ul_build(x0, z0, x1, z1, 0); pl_build(x0, z0, x1, z1, 0); city_tag(-1); } /* same rośliny i to, co stoi na ziemi: do przeglądu mapy */
static void cell_event(void *ctx, int cell, int on) { (void)ctx; if (cell >> 24) { if (!on) city_drop_tag(cell); return; } /* poziom 1: same światła */ if (on) city_phys_props(); else city_drop_tag(cell); }

/* ---------------------------------------------------------------- woda */
static float bed(void *ctx, float x, float z) { (void)ctx; return mi_terrain(x, z); }
static void water(void) {
  int w = Md->w / 2, h = Md->h / 2; size_t n = (size_t)w * h; float *sd = (float *)malloc(n * 4), *lv = (float *)malloc(n * 4); u8 *k = (u8 *)calloc(n, 1);
  if (sd && lv && k) {
    for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) { size_t i = (size_t)z * w + x; float X = x * 2 + 1.0f, Z = z * 2 + 1.0f; sd[i] = Md->sd[i] / 8.0f; lv[i] = wlev(X, Z); k[i] = (u8)((X > 2090 || Z < 0 ? 1 : 0) | (mi_wall(X, Z) ? 2 : 0)); }
    KxWaterField f = {w, h, 0, 0, 0.5f, sd, lv, k, NULL, 0, 0, bed, NULL}; kxwa_field(&f);
  }
  free(sd); free(lv); free(k);
}

/* ---------------------------------------------------------------- gdzie stoi woda po deszczu */
/* mapa kałuż jedzie za graczem: 192 x 192 jednostki, po kawałku na klatkę; rynsztok przy krawężniku, koleiny, suchy garb jezdni, dołki w gruncie */
enum { KQ = 2, KN = 384 };
static struct { u8 *b; int row, ok; float x0, z0, ax, az; } Ka = {.row = -1};
static void kaluza(float x, float z, u8 *o) {
  KxrHit q; float k = 0.30f; int dir = 0;
  if (kxr_query(&Md->road, x, z, &q)) {
    const KxrProf *p = &Md->road.prof[Md->road.edge[q.edge].prof]; float d = -q.d;
    if (q.kind == KXR_WALK) k = q.d < 0.15f ? 0.05f : 0.27f;
    else if (q.kind == KXR_SHOULDER) k = 0.50f;
    else if (q.kind == KXR_MEDIAN) k = 0.12f;
    else if (!p->lanes) k = 0.50f; /* zaułek i droga gruntowa: kałuże środkiem */
    else {
      k = q.kind == KXR_JUNCTION ? 0.31f : 0.25f;
      if (q.kind != KXR_JUNCTION) { float u = fmodf(fmaxf(fabsf(q.lat) - p->med * 0.5f, 0), p->lane) / p->lane; k += 0.24f * (fmaxf(0, 1 - fabsf(u - 0.27f) / 0.15f) + fmaxf(0, 1 - fabsf(u - 0.73f) / 0.15f)); }
      if (p->curb && d < 0.5f) { k = fmaxf(k, d < 0.27f ? 0.95f : 0.62f); if (d < 0.27f) { int fl = (int)(q.s / 28 + q.edge) & 1; dir = fabsf(q.dx) > fabsf(q.dz) ? fl ? 1 : 2 : fl ? 3 : 4; } }
    }
  } else switch (tl((int)x, (int)z)) { case 'c': k = 0.42f; break; case 'l': case '}': k = 0.56f; break; case '/': k = 0.46f; break; case ':': k = 0.42f; break; case 'v': case '~': k = 0; break; case '"': case ';': case '{': case '(': k = 0.13f; break; default: k = 0.36f; }
  o[0] = (u8)(k * 255); o[1] = (u8)(dir ? dir * 64 - 1 : 0);
}
static void kaluze(float x, float z, int all) {
  if (!g_render) return;
  if (!Ka.b) Ka.b = (u8 *)malloc(KN * KN * 2);
  if (Ka.row < 0 && (all || !Ka.ok || fmaxf(fabsf(x - Ka.ax), fabsf(z - Ka.az)) > 26)) { Ka.row = 0; Ka.ax = x; Ka.az = z; Ka.x0 = floorf(x) - KN / KQ / 2; Ka.z0 = floorf(z) - KN / KQ / 2; }
  if (Ka.row < 0) return;
  int to = all ? KN : Ka.row + 5; if (to > KN) to = KN;
  for (; Ka.row < to; Ka.row++) for (int i = 0; i < KN; i++) kaluza(Ka.x0 + (i + 0.5f) / KQ, Ka.z0 + (Ka.row + 0.5f) / KQ, Ka.b + (Ka.row * KN + i) * 2);
  if (to == KN) { r_ground_map(Ka.b, KN, KN, Ka.x0, Ka.z0, KQ); Ka.row = -1; Ka.ok = 1; }
}

/* ---------------------------------------------------------------- interfejs dla town.c */
int town_wide(void) { return Mi && town_active(); }
static KxColl *collFor;
void mi_build(MapDef *m, KxColl *coll) {
  Mi = m->city->mi; G = m->city;
  if (collFor != coll) { collFor = coll; ul_init(); zj_reset(); brk_clear(coll); ul_scan(coll); bld_colls(coll); pl_scan(coll); pk_scan(coll); Tcoll = coll; Tscan = 1; for (int i = 0; i < G->ndeco; i++) deco_scan(i); Tscan = 0; Tcoll = NULL; }
  if (built) return;
  built = 1;
  double t0 = kx_time_now();
  water(); trees_init(); clump_init();
  static const float SZ[4] = {16, 48, 96, 192};
  kxwd_init(&Wd, 4, SZ, (float)Mi->w, (float)Mi->h, cell_build, cell_event, NULL, g_render); Wd.rays = 1; Wd.events = 2; Wd.drop[1] = 0.012f; Wd.thin[1] = 0.04f; Wd.thin2[1] = 0.10f; Wd.cut[1] = 75; Wd.drop[2] = 0.02f; Wd.thin[2] = 0.10f; Wd.shFar = 2; Wd.raySkip = town_ray_skip();
  if (KX_ENV("KX_STAT") && g_render) { int tree_tris(int, int); for (int k = 0; k < 3; k++) fprintf(stderr, "drzewo %d: %d / %d / %d / %d trójkątów\n", k, tree_tris(k, 0), tree_tris(k, 3), tree_tris(k, 1), tree_tris(k, 2)); }
  if (KX_ENV("KX_STAT")) fprintf(stderr, "chicago: przygotowanie %.0f ms\n", (kx_time_now() - t0) * 1000);
}
static void zasieg(float r[4]) { int lo = g_cfg.detail < 0.7f; r[0] = lo ? 34 : 46; r[1] = lo ? 80 : 120; r[2] = lo ? 160 : 270; r[3] = lo ? 700 : 1500; const char *e = KX_ENV("KX_R"); if (e) sscanf(e, "%f,%f,%f,%f", r, r + 1, r + 2, r + 3); }
void mi_stream(float x, float z, int sync) {
  static float lx, lz, vx, vz; if (fmaxf(fabsf(x - lx), fabsf(z - lz)) > 90) sync = 1; /* skok w inne miejsce: od razu cała okolica, a nie po kawałku */
  if (sync) vx = vz = 0; else { vx += ((x - lx) * 60 - vx) * 0.05f; vz += ((z - lz) * 60 - vz) * 0.05f; }
  lx = x; lz = z;
  float r[4]; zasieg(r); double t0 = kx_time_now(); int n = 0;
  kaluze(x, z, sync && fmaxf(fabsf(x - Ka.ax), fabsf(z - Ka.az)) > 40);
  if (sync) n = kxwd_update(&Wd, x, z, r, 1);
  else { float q = 0.9f, v = hypotf(vx, vz) * q; if (v > 14) q *= 14 / v; /* w drodze liczy się to, co przed graczem */ kxwd_tick(&Wd, 1 / 60.0f); for (int k = 0; k < 4; k++) { kxwd_update(&Wd, x + vx * q, z + vz * q, r, 0); if ((kx_time_now() - t0) * 1000 > 1.5) break; } }
  if (sync && KX_ENV("KX_STAT")) {
    fprintf(stderr, "chicago: %d komórek w %.0f ms; trójkąty", n, (kx_time_now() - t0) * 1000);
    for (int l = 0; l < Wd.nlev; l++) { long t, b; kxwd_mem(&Wd, l, &t, &b); fprintf(stderr, " [%d] %ld tys. %.1f MB", l, t / 1000, b / 1048576.0f); }
    fprintf(stderr, "; najgorsza komórka: budowa %.2f ms, wysłanie %.2f ms\n", Wd.msBuild, Wd.msUpload);
    Wd.msBuild = Wd.msUpload = 0;
  }
  if (sync && G) lok_sync(x, z);
}
void mi_draw(float maxD) { kxwd_draw(&Wd, maxD); }
void mi_rebuild(float x, float z) { kxwd_invalidate(&Wd, x, z, 1); }
void mi_rebuild_all(float x, float z) { kxwd_invalidate(&Wd, x, z, 2); } /* zniknęło coś, co widać też z daleka (latarnia, słup) */
int mi_loaded(float x, float z) { return kxwd_loaded(&Wd, x, z); }
int mi_stale(float x, float z) { return kxwd_stale(&Wd, x, z); }
int mi_ray(V3 a, V3 b, KxRayHit *h) { /* to, co widać w kwartale, a dalej podłogi kolei i jadące wagony */
  int k = kxwd_loaded(&Wd, b.x, b.z) ? kxwd_ray(&Wd, a, b, h) : -1; KxRayHit q; if (h && kol_ray(a, b, &q) && (k <= 0 || q.t < h->t)) { q.skip = h->skip; *h = q; k = 1; }
  if (h && lok_ray(a, b, &q) && (k <= 0 || q.t < h->t)) { q.skip = h->skip; *h = q; return 1; } /* ścianki i meble w środku domów */
  return k;
}

/* ---------------------------------------------------------------- kto na co patrzy */
int mi_widzi(float x, float z, float w) {
  if (!Mi) return world_los(W.px, W.pz, x, z); const KxColl *c = city_coll(); if (kxc_los_wide(c, W.px, W.pz, x, z, 0.15f, w)) return 1;
  return g_render && fabsf(g_camPos.x - W.px) + fabsf(g_camPos.z - W.pz) > 2.5f && kxc_los_wide(c, g_camPos.x, g_camPos.z, x, z, 0.15f, w); /* scena: kamera jest gdzie indziej niż gracz */
}
int mi_na_oczach(float x, float z, float w) {
  float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz); int cam = g_render && fabsf(g_camPos.x - W.px) + fabsf(g_camPos.z - W.pz) > 2.5f;
  if (d > 6 && !cam && (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d < -0.05f) return 0; return mi_widzi(x, z, w);
}
