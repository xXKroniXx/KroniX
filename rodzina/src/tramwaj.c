/* Tramwaje miasta. Każda linia to jedna zamknięta pętla: prawym torem tam, objazd kwartału na końcu i prawym torem z powrotem. Na skrzyżowaniach tor skręca
 * łukiem, a dwie linie, które się spotykają, skręcają w różne ćwiartki — tory nigdzie się nie przecinają. */
#include "tramwaj.h"
#include "engine.h"
#include "graf.h"
#include "kolej.h"
#include "kx_prof.h"

Tram Tm;

/* ---------------------------------------------------------------- trasy: węzły, w których linia skręca; między nimi najkrótsza droga ulicami */
typedef struct { float x, z; } TKey;
static const TKey KA[] = {{960, 900}, {890, 900}, {890, 980}, {960, 980}, {960, 900}, {1545, 900}, {1545, 1295}, {2020, 1295}, {2078, 1295}, {2078, 1230}, {2020, 1230}, {2020, 1295}, {1545, 1295}, {1545, 900}};
static const TKey KB[] = {{1545, 740}, {1721, 740}, {1600, 560}, {1545, 560}, {1545, 740}, {1545, 900}, {2080, 900}, {2079, 1010}, {2110, 1010}, {2140, 1010}, {2140, 955}, {2110, 955}, {2110, 1010}, {2079, 1010}, {2080, 900}, {1545, 900}};
static const TKey KC[] = {{700, 1295}, {635, 1295}, {635, 1390}, {700, 1390}, {700, 1295}, {1545, 1295}, {1545, 1800}, {2133, 1800}, {2180, 1800}, {2180, 1752}, {2136, 1752}, {2133, 1800}, {1545, 1800}, {1545, 1295}};
static const TKey KD[] = {{960, 1800}, {830, 1800}, {837, 1902}, {960, 1880}, {960, 1800}, {1545, 1800}, {1545, 2130}, {2128, 2130}, {2180, 2130}, {2180, 2037}, {2128, 2037}, {2128, 2130}, {1545, 2130}, {1545, 1800}};
static const TKey KE[] = {{1130, 2130}, {1130, 2040}, {960, 2040}, {960, 2130}, {1130, 2130}, {1545, 2130}, {1545, 2316}, {1545, 2380}, {1680, 2380}, {1680, 2316}, {1545, 2316}, {1545, 2130}};
#define NK(k) (int)(sizeof k / sizeof *k)
static const struct { const TKey *k; int n, ncar, ia, ib /* węzły, przy których pętle na końcach są w połowie */; const char *name, *a, *b, *sa, *sb; } LIN[TR_LIN] = {
  {KA, NK(KA), 9, 2, 9, "Chicago Avenue", "Western Avenue", "Śródmieście", "Western Avenue", "State Street"}, {KB, NK(KB), 8, 2, 10, "Halsted Północ", "Clybourn Avenue", "Grand Avenue i molo", "Clybourn Avenue", "Grand Avenue"},
  {KC, NK(KC), 10, 2, 9, "Madison – Cermak", "Cicero Avenue", "Prairie Avenue", "Cicero Avenue", "Prairie Avenue"}, {KD, NK(KD), 9, 2, 9, "Cermak – 47th", "Kedzie Avenue", "Prairie Avenue", "Kedzie Avenue", "Prairie Avenue"},
  {KE, NK(KE), 6, 2, 8, "Halsted Południe", "Stockyards", "63rd Street", "Packers Avenue", "63rd Street"}};

typedef struct { short e; u8 d; } Krok;
#define NKROK 400
static int wezel(float x, float z) { const KxRoads *r = &Mi->road; int b = 0; float bd = 1e18f; for (int i = 0; i < r->nnode; i++) { float dx = r->node[i].x - x, dz = r->node[i].z - z, d = dx * dx + dz * dz; if (d < bd) { bd = d; b = i; } } return b; }
static int droga(int a, int b, Krok *o, int max) {
  const KxRoads *r = &Mi->road; int n = r->nnode, c = b, m = 0; float *D = (float *)malloc(sizeof(float) * (size_t)n); short *pe = (short *)malloc(sizeof(short) * (size_t)n); u8 *f = (u8 *)calloc((size_t)n, 1);
  for (int i = 0; i < n; i++) { D[i] = 1e18f; pe[i] = -1; }
  D[a] = 0;
  for (;;) { int u = -1; for (int i = 0; i < n; i++) if (!f[i] && D[i] < 1e17f && (u < 0 || D[i] < D[u])) u = i; if (u < 0 || u == b) break; f[u] = 1;
    for (int k = 0; k < r->node[u].deg; k++) { int e = r->arm[r->node[u].c0 + k].e, v = r->edge[e].a == u ? r->edge[e].b : r->edge[e].a; float d = D[u] + r->edge[e].len; if (d < D[v]) { D[v] = d; pe[v] = (short)e; } } }
  while (c != a && pe[c] >= 0 && m < max) { int e = pe[c]; o[m].e = (short)e; o[m++].d = (u8)(r->edge[e].b != c); c = r->edge[e].a == c ? r->edge[e].b : r->edge[e].a; }
  for (int i = 0; i < m / 2; i++) { Krok t = o[i]; o[i] = o[m - 1 - i]; o[m - 1 - i] = t; }
  free(D); free(pe); free(f); return c == a ? m : 0;
}
static void os(Krok k, float s, float *x, float *z, float *dx, float *dz) { const KxrEdge *E = &Mi->road.edge[k.e]; kxr_pt(&Mi->road, k.e, k.d ? E->len - s : s, x, z, dx, dz); if (k.d) { *dx = -*dx; *dz = -*dz; } }
typedef struct { float v[2], T, r, th; } Zakret;
static float bok(Krok k) { return kxr_tram_off(&Mi->road, k.e); }
static int luk_ok(const float v[2], const float d0[2], const float d1[2], float r) { /* wagon jadący łukiem o promieniu r mieści się na jezdni: od środka schodzi pudło między wózkami, na zewnątrz końce */
  float th = atan2f(d0[0] * d1[1] - d0[1] * d1[0], d0[0] * d1[0] + d0[1] * d1[1]), sg = th > 0 ? 1.0f : -1.0f, T = r * tanf(fabsf(th) * 0.5f), ax = v[0] - d0[0] * T, az = v[1] - d0[1] * T, ox = ax - d0[1] * r * sg, oz = az + d0[0] * r * sg, a0 = atan2f(az - oz, ax - ox);
  float R[2] = {r - TW_W - 1.45f / r - 0.12f, r + TW_W + 3.4f / r + 0.12f};
  for (int i = 0; i <= 20; i++) for (int k = 0; k < 2; k++) { float g = a0 + th * i / 20; KxrHit h; if (!kxr_query(&Mi->road, ox + cosf(g) * R[k], oz + sinf(g) * R[k], &h) || h.d > -0.005f || h.kind == KXR_MEDIAN) return 0; } return 1;
}
static void zakret(Krok a, Krok b, Zakret *Z) { /* przecięcie obu torów i największy łuk, jaki się mieści */
  float x, z, d0[2], d1[2]; const KxrEdge *E = &Mi->road.edge[a.e]; os(a, E->len, &x, &z, &d0[0], &d0[1]); { float q, w; os(b, 0, &q, &w, &d1[0], &d1[1]); }
  float o0 = bok(a), o1 = bok(b), cr = d0[0] * d1[1] - d0[1] * d1[0], dot = d0[0] * d1[0] + d0[1] * d1[1]; Z->th = atan2f(cr, dot); Z->T = Z->r = 0; Z->v[0] = x - d0[1] * o0; Z->v[1] = z + d0[0] * o0; if (fabsf(Z->th) < 0.35f) return;
  float px = -d0[1] * o0, pz = d0[0] * o0, qx = -d1[1] * o1, qz = d1[0] * o1, t = ((qx - px) * d1[1] - (qz - pz) * d1[0]) / cr; Z->v[0] = x + px + d0[0] * t; Z->v[1] = z + pz + d0[1] * t;
  float r = Z->th > 0 ? 9.5f : 13.0f, k = tanf(fabsf(Z->th) * 0.5f), lim = fminf(E->len, Mi->road.edge[b.e].len) * 0.45f; while (r > 3 && (r * k > lim || !luk_ok(Z->v, d0, d1, r))) r -= 0.25f;
  Z->r = r; Z->T = r * k;
}
static int krzywa(Krok k) { const KxrEdge *E = &Mi->road.edge[k.e]; float x0, z0, x1, z1, x, z, dx, dz, m = 0; os(k, 0, &x0, &z0, &dx, &dz); os(k, E->len, &x1, &z1, &dx, &dz); float L = hypotf(x1 - x0, z1 - z0) + 1e-3f; for (int i = 1; i < 8; i++) { os(k, E->len * i / 8, &x, &z, &dx, &dz); m = fmaxf(m, fabsf((x - x0) * (z1 - z0) - (z - z0) * (x1 - x0)) / L); } return m > 0.12f; }
static float grunt(void *c, float x, float z) { KxrHit h; (void)c; return kxr_query(&Mi->road, x, z, &h) ? h.y : mi_terrain(x, z); }
static int trasa(int li, Krok *K) {
  int n = 0, m = LIN[li].n; for (int i = 0; i < m; i++) { int a = wezel(LIN[li].k[i].x, LIN[li].k[i].z), b = wezel(LIN[li].k[(i + 1) % m].x, LIN[li].k[(i + 1) % m].z), q = droga(a, b, K + n, NKROK - n); if (!q) return 0; n += q; }
  return n;
}
/* ---------------------------------------------------------------- przystanki i światła na torze */
static void krotko(char *o, int n, const char *s) { snprintf(o, (size_t)n, "%s", s); char *q = strrchr(o, ' '); static const char *const E[] = {" Street", " Avenue", " Road", " Boulevard", " Drive", " Court", " Place"}; for (int i = 0; q && i < 7; i++) if (!strcmp(q, E[i])) { *q = 0; break; } }
static int chodnik(int e, float s, float lat) { float x, z, dx, dz; kxr_pt(&Mi->road, e, s, &x, &z, &dx, &dz); KxrHit h; return kxr_query(&Mi->road, x - dz * lat, z + dx * lat, &h) && h.kind == KXR_WALK; }
static int ulica_ranga(int e) { static const u8 K[9] = {0, 1, 3, 4, 4, 4, 1, 0, 2}; return K[Mi->road.edge[e].prof]; }
typedef struct { TStop s; float w; } Kand;
static void przystanki(int li, const Krok *K, const Zakret *Z, int n) {
  const KxRoads *r = &Mi->road; TLine *L = &Tm.line[li]; const KxrlAxis *A = &Tm.R.ax[L->axis]; static Kand k[NKROK]; int nk = 0; L->sig0 = Tm.nsig; L->stop0 = Tm.nstop;
  for (int i = 0; i < n; i++) { /* linie zatrzymania: światła, stopy i zakręty */
    int e = K[i].e, d = K[i].d, nd = d ? r->edge[e].a : r->edge[e].b; const KxrEdge *E = &r->edge[e]; const Zakret *P = &Z[(i + n - 1) % n], *Q = &Z[i]; float x, z, dx, dz, o = bok(K[i]); if (r->node[nd].deg < 3 && Q->r <= 0) continue;
    float q = fminf(kxr_stop(r, e, d), E->len - Q->T - 0.2f); if (q < 0.5f) q = 0.5f; os(K[i], q, &x, &z, &dx, &dz);
    if (Tm.nsig % 256 == 0) Tm.sig = (TSig *)realloc(Tm.sig, sizeof(TSig) * (size_t)(Tm.nsig + 256));
    Tm.sig[Tm.nsig++] = (TSig){kxrl_near(A, x - dz * o, z + dx * o, NULL), (short)e, (short)nd, (u8)d, (u8)(r->node[nd].deg < 3 ? 0 : mi_rule(e, !d)), (signed char)(Q->r <= 0 ? 0 : Q->th > 0 ? 1 : -1)};
    /* kandydat na przystanek: cały wagon na prostej, z prawej chodnik */
    const KxrProf *p = &r->prof[E->prof]; float f = q - 0.25f, tyl = f - TW_L * 2, half = kxr_half(p), sg = d ? -1.0f : 1.0f; if (p->walk < 1.2f || tyl < P->T + 0.4f) continue;
    int ok = 0; for (int w = 0; w < 26 && !ok; w++) { if (w) { f -= 1.6f; if (f - TW_L * 2 < P->T + 0.4f) break; } ok = 1; /* róg ścięty albo most: wagon staje kawałek wcześniej */
     { float x0, z0, ax, az, bx, bz; os(K[i], f, &x0, &z0, &ax, &az); os(K[i], f - TW_L * 2, &x0, &z0, &bx, &bz); if (ax * bx + az * bz < 0.9994f) { ok = 0; continue; } } /* łuk ulicy */
     for (int c = 0; c < 4; c++) { float u = f - 0.4f - c * 1.8f; if (!chodnik(e, d ? E->len - u : u, sg * (half + 0.45f)) || kxr_bridge(r, e, d ? E->len - u : u)) ok = 0; } } if (!ok) continue;
    os(K[i], f - TW_L, &x, &z, &dx, &dz); Kand *c = &k[nk++]; memset(c, 0, sizeof *c); TStop *S = &c->s; S->x = x - dz * o; S->z = z + dx * o; S->dx = dx; S->dz = dz; S->q = f; S->line = (short)li; S->e = (short)e; S->d = (u8)d; S->node = (short)nd; S->s = kxrl_near(A, S->x, S->z, NULL) + TW_L; if (S->s > A->len) S->s -= A->len;
    S->kb = half - o; S->isl = (E->prof == 3 || E->prof == 4) && kxr_lanes(r, e) > 1; S->b = S->isl ? 1.24f : S->kb + 0.55f; S->y = grunt(NULL, S->x, S->z);
    int be = -1, br = -1; for (int a = 0; a < r->node[nd].deg; a++) { int g = r->arm[r->node[nd].c0 + a].e; if (g == e || !Mi->txt[Mi->ename[g]] || !strcmp(Mi->txt + Mi->ename[g], Mi->txt + Mi->ename[e])) continue; if (ulica_ranga(g) > br) { br = ulica_ranga(g); be = g; } } if (be < 0) { nk--; continue; }
    char a[40], b[40]; krotko(a, sizeof a, Mi->txt + Mi->ename[e]); krotko(b, sizeof b, Mi->txt + Mi->ename[be]); snprintf(S->name, sizeof S->name, "%.24s i %.24s", a, b);
    c->w = (r->node[nd].sig ? 1.0f : 0) + br * 0.35f; for (int j = 0; j < Tm.nstop; j++) if (Tm.stop[j].node == nd) c->w += Tm.stop[j].line == li ? 0.4f : 1.2f; /* przesiadka */
  }
  L->nsig = Tm.nsig - L->sig0; for (int i = 1; i < L->nsig; i++) for (int j = L->sig0 + i; j > L->sig0 && Tm.sig[j - 1].s > Tm.sig[j].s; j--) { TSig t = Tm.sig[j]; Tm.sig[j] = Tm.sig[j - 1]; Tm.sig[j - 1] = t; }
  for (int i = 1; i < nk; i++) for (int j = i; j > 0 && k[j - 1].s.s > k[j].s.s; j--) { Kand t = k[j]; k[j] = k[j - 1]; k[j - 1] = t; }
  if (nk < 2) return;
  int a = 0; for (int i = 1; i < nk; i++) if (k[i].w > k[a].w) a = i; /* od najważniejszego dookoła pętli, co jakieś 130 */
  static int w[NKROK]; int m = 0, cur = a; float went = 0; w[m++] = a;
  for (;;) {
    int best = -1; float bw = -1e9f, bg = 0; for (int q = 1; q < nk; q++) { int j = (cur + q) % nk; float g = k[j].s.s - k[cur].s.s; if (g <= 0) g += A->len; if (went + g > A->len - 60) break; if (g < 82) continue; if (g > 205 && best >= 0) break; float v = k[j].w - fabsf(g - 130) / 38; if (v > bw) { bw = v; best = j; bg = g; } if (g > 205) break; }
    if (best < 0 || m >= KXRL_STOPS - 2) break; went += bg; cur = best; w[m++] = best;
  }
  for (int i = 0; i < m; i++) { if (Tm.nstop % 64 == 0) Tm.stop = (TStop *)realloc(Tm.stop, sizeof(TStop) * (size_t)(Tm.nstop + 64)); Tm.stop[Tm.nstop++] = k[w[i]].s; }
  L->nstop = m;
  for (int i = L->stop0; i < Tm.nstop; i++) { const TStop *S = &Tm.stop[i]; const KxrEdge *E = &r->edge[S->e]; float sg = S->d ? -1.0f : 1.0f, c = S->q - (S->isl ? 8.2f : 3.0f), h = S->isl ? 9.8f : 4.6f; /* przy wysepce auta zjeżdżają do krawężnika: cała droga obok niej wolna */ Tm.at[S->e * 2 + S->d] = (short)i; ul_gate(S->e, S->d ? E->len - c : c, sg, h); c = S->q - 1.6f; ul_gate(S->e, S->d ? E->len - c : c, sg * 2, 0.7f); }
}
int trm_dir(const TLine *l, float s) { return s > l->sa && s < l->sb; }
static int linia(int li) {
  static Krok K[NKROK]; static Zakret Z[NKROK]; static float v[NKROK * 24][2], rd[NKROK * 24]; int n = trasa(li, K), m = 0; if (n < 4) return -1;
  for (int i = 0; i < n; i++) zakret(K[i], K[(i + 1) % n], &Z[i]); /* na końcu kroku i */
  for (int i = 0; i < n; i++) if (Z[i].r > 0 && Z[i].th < 0) for (int j = 0; j < n; j++) { /* w lewo, a w tym samym miejscu powrót w prawo: łuki współśrodkowe */
    Krok a = K[i], b = K[(i + 1) % n], c = K[j], d = K[(j + 1) % n]; if (c.e == b.e && c.d != b.d && d.e == a.e && d.d != a.d) { float r = Z[j].r + (bok(a) + bok(b)) * 0.5f; Z[i].T *= r / Z[i].r; Z[i].r = r; }
  }
  for (int i = 0; i < n; i++) {
    const Zakret *A = &Z[(i + n - 1) % n], *B = &Z[i]; const KxrEdge *E = &Mi->road.edge[K[i].e]; float o = bok(K[i]);
    if (krzywa(K[i])) { float s0 = fmaxf(4, A->T + 1.5f), s1 = E->len - fmaxf(4, B->T + 1.5f); int c = (int)((s1 - s0) / 4) + 1; for (int k = 0; k <= c && s1 > s0; k++) { float x, z, dx, dz; os(K[i], s0 + (s1 - s0) * k / c, &x, &z, &dx, &dz); v[m][0] = x - dz * o; v[m][1] = z + dx * o; rd[m++] = 14; } }
    if (B->r > 0) { v[m][0] = B->v[0]; v[m][1] = B->v[1]; rd[m++] = B->r; continue; }
    float o1 = bok(K[(i + 1) % n]), x, z, dx, dz; if (fabsf(o - o1) < 0.01f) { v[m][0] = B->v[0]; v[m][1] = B->v[1]; rd[m++] = 14; continue; }
    os(K[i], E->len - 4, &x, &z, &dx, &dz); v[m][0] = x - dz * o; v[m][1] = z + dx * o; rd[m++] = 20; os(K[(i + 1) % n], 4, &x, &z, &dx, &dz); v[m][0] = x - dz * o1; v[m][1] = z + dx * o1; rd[m++] = 20; /* zmiana odstępu od osi ulicy */
  }
  for (int i = 0; i < n; i++) Mi->eflag[K[i].e] |= 8; /* ulica z torami */
  if (KX_ENV("KX_STAT")) for (int i = 0; i < n; i++) if (Z[i].r > 0 && Z[i].r < 5.5f) { int nd = K[i].d ? Mi->road.edge[K[i].e].a : Mi->road.edge[K[i].e].b; fprintf(stderr, "  linia %c: ciasny łuk %.2f (kąt %.0f) przy %.0f,%.0f\n", 'A' + li, Z[i].r, Z[i].th * 57.3f, Mi->road.node[nd].x, Mi->road.node[nd].z); }
  int ax = kxrl_axis_r(&Tm.R, (const float (*)[2])v, rd, m, 1, grunt, NULL, 0.6f); if (ax < 0) return -1;
  TLine *L = &Tm.line[li]; L->axis = ax; L->leg = kxrl_leg(&Tm.R, ax, 0, Tm.R.ax[ax].len, 0, 0); L->sa = kxrl_near(&Tm.R.ax[ax], LIN[li].k[LIN[li].ia].x, LIN[li].k[LIN[li].ia].z, NULL); L->sb = kxrl_near(&Tm.R.ax[ax], LIN[li].k[LIN[li].ib].x, LIN[li].k[LIN[li].ib].z, NULL);
  przystanki(li, K, Z, n); return ax;
}
void trm_plan(void) {
  if (Tm.R.nax || !Mi) return;
  double t0 = kx_time_now(); const KxrlPar P = {5.6f, 0.62f, 0.75f, 0.55f, TW_L * 2, 0.2f, 3.4f, 1.55f, 1}; kxrl_init(&Tm.R, &P); Tm.at = (short *)malloc(sizeof(short) * (size_t)(Mi->road.nedge * 2 + 2)); for (int i = 0; i < Mi->road.nedge * 2; i++) Tm.at[i] = -1;
  for (int i = 0; i < Mi->road.nedge; i++) Mi->eflag[i] &= (u8)~8;
  int out = 0, np = 0; for (int i = 0; i < TR_LIN; i++) { int a = linia(i); Tm.line[i].axis = a; Tm.line[i].name = LIN[i].name; Tm.line[i].cel[0] = LIN[i].a; Tm.line[i].cel[1] = LIN[i].b; Tm.line[i].szyld[0] = LIN[i].sa; Tm.line[i].szyld[1] = LIN[i].sb; Tm.line[i].ncar = LIN[i].ncar; if (a < 0) continue; const KxrlAxis *A = &Tm.R.ax[a]; int o = kxr_rail(&Mi->road, &A->p[0].x, sizeof(KxrlPt) / sizeof(float), A->n, 1); out += o; np += A->n; if (KX_ENV("KX_STAT")) fprintf(stderr, "  linia %c: %.0f, punktów poza jezdnią %d\n", 'A' + i, A->len, o); }
  if (KX_ENV("KX_TRAM")) { FILE *f = fopen(getenv("KX_TRAM"), "w"); if (f) { for (int i = 0; i < TR_LIN; i++) for (int k = 0; Tm.line[i].axis >= 0 && k < Tm.R.ax[Tm.line[i].axis].n; k++) { const KxrlPt *p = &Tm.R.ax[Tm.line[i].axis].p[k]; fprintf(f, "%d %.3f %.3f %.3f\n", i, p->x, p->z, p->y); } fclose(f); } }
  KxRail *R = &Tm.R; for (int i = 0; i < TR_LIN; i++) { const TLine *L = &Tm.line[i]; if (L->axis >= 0) for (int k = L->stop0; k < L->stop0 + L->nstop; k++) { float s = Tm.stop[k].s - TW_L; kxrl_stop(R, L->leg, s < 0 ? s + R->ax[L->axis].len : s, k, 8, 1); } }
  kxrl_finish(R);
  for (int i = 0; i < TR_LIN; i++) { const TLine *L = &Tm.line[i]; if (L->axis >= 0) for (int k = 0; k < L->ncar && R->nt < TR_MAX; k++) { float s = R->leg[L->leg].len * (k + 0.2f) / L->ncar; int g = 0; while (kxrl_train(R, L->leg, s, 1) < 0 && g++ < 30) s += 7; } }
  if (KX_ENV("KX_STAT")) for (int i = 0; i < TR_LIN; i++) { const TLine *L = &Tm.line[i]; float mn = 1e9f, mx = 0; int wy = 0; for (int k = 0; k < L->nstop; k++) { const KxrlLeg *l = &R->leg[L->leg]; float g = l->stop[(k + 1) % l->nstop].s - l->stop[k].s; if (g <= 0) g += l->len; mn = fminf(mn, g); mx = fmaxf(mx, g); wy += Tm.stop[L->stop0 + k].isl; } fprintf(stderr, "  linia %c: przystanków %d (co %.0f–%.0f, wysepek %d), linii zatrzymania %d, okrążenie %.0f s, połówki %.0f/%.0f\n", 'A' + i, L->nstop, mn, mx, wy, L->nsig, R->leg[L->leg].tt[R->leg[L->leg].n - 1], L->sa, L->sb); }
  if (KX_ENV("KX_STAT")) fprintf(stderr, "tramwaje: %d wagonów, %d przystanków, %d punktów toru, %d poza jezdnią, %.0f ms\n", R->nt, Tm.nstop, np, out, (kx_time_now() - t0) * 1000);
}
int trm_line(int i, float (*o)[2], int max) { if (i >= TR_LIN || Tm.line[i].axis < 0 || !Tm.R.nax) return 0; const KxrlAxis *A = &Tm.R.ax[Tm.line[i].axis]; int st = A->n / (max - 1) + 1, n = 0; for (int k = 0; k < A->n && n < max - 1; k += st) { o[n][0] = A->p[k].x; o[n++][1] = A->p[k].z; } o[n][0] = A->p[0].x; o[n++][1] = A->p[0].z; return n; }
