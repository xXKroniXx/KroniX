/* Wyposażenie ulic i działek nowego miasta: latarnie, drzewa przyuliczne, sygnalizatory, znaki, słupy z drutami, hydranty i skrzynki,
 * podwórka z płotami, podjazdami i garażami oraz parkingi. Lista powstaje raz, z tej samej sieci ulic (kx_road), z której są jezdnie,
 * więc nic nie stoi na pasie ruchu ani w drzwiach. Reguły pierwszeństwa i światła też są tutaj — jeden opis dla znaków, aut i pieszych. */
#include "miasto.h"
#include "town_int.h"
#include "kolej.h"
#include "tramwaj.h"
#include "kx_prof.h"

typedef struct { float x, y, z, yaw; u8 kind, sub; short ref; int next; } UIt;
static UIt *it; static int nit, cit, *icell, icw;
static u8 *grp, *rul; static short *armOf[2];   /* grupa świateł i reguła ramienia; ramię odcinka przy jego początku i końcu */
static u8 *occ; static int *occ0;               /* zajęte miejsca przy krawężniku: drzwi, podjazdy (co pół jednostki, osobno dla stron) */
typedef struct { float l, r, back, front, dx; u8 fence, drive /* 0 brak, 1 z lewej, 2 z prawej */, gar, own; } Lot;
static Lot *lot;
#define R (&Mi->road)
static V3 v3lerp(V3 a, V3 b, float t) { return v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }
#define RND(h, n) (((h) >> (n) & 255) / 255.0f)

static void add(int kind, int sub, float x, float y, float z, float yaw, int ref) {
  if (nit == cit) { cit = cit ? cit * 2 : 8192; it = (UIt *)realloc(it, sizeof *it * (size_t)cit); }
  int c = CLAMP((int)(z / 16), 0, icw - 1) * icw + CLAMP((int)(x / 16), 0, icw - 1);
  it[nit] = (UIt){x, y, z, yaw, (u8)kind, (u8)sub, (short)ref, icell[c]}; icell[c] = nit++;
}
/* punkt przy odcinku: lat w prawo od kierunku a -> b; yaw patrzy ku jezdni */
static void side_pt(int e, float s, float lat, float *x, float *y, float *z, float *yaw) {
  float dx, dz, px, pz; kxr_pt(R, e, s, &px, &pz, &dx, &dz); *x = px - dz * lat; *z = pz + dx * lat; *y = kxr_y(R, e, s, lat);
  float k = lat > 0 ? -1 : 1; *yaw = atan2f(-dz * k, dx * k);
}
static void mark(int e, float s, float lat, float hw) {
  int a = (int)((s - hw) * 2), b = (int)((s + hw) * 2 + 1), n = (int)(R->edge[e].len * 2) + 1; if (a < 0) a = 0; if (b >= n) b = n - 1;
  for (int i = a; i <= b; i++) occ[occ0[e] + i] |= lat > 0 ? 1 : 2;
}
static void mark_gate(int e, float s, float lat, float hw) { /* wjazd: tu się nie parkuje */
  int a = (int)((s - hw) * 2), b = (int)((s + hw) * 2 + 1), n = (int)(R->edge[e].len * 2) + 1; if (a < 0) a = 0; if (b >= n) b = n - 1;
  for (int i = a; i <= b; i++) occ[occ0[e] + i] |= lat > 0 ? 4 : 8;
}
int mi_curb(int e, float s, int side) { int n = (int)(R->edge[e].len * 2) + 1; for (float q = s - 1.4f; q <= s + 1.4f; q += 0.7f) { int i = (int)(q * 2); if (i < 0 || i >= n || (occ[occ0[e] + i] & (side > 0 ? 4 : 8))) return 0; } return 1; }
static int busy(int e, float s, float lat) { int i = (int)(s * 2), n = (int)(R->edge[e].len * 2) + 1; return i < 0 || i >= n || (occ[occ0[e] + i] & (lat > 0 ? 1 : 2)); }

void ul_mark(float x, float z, float hw) { float s, l; int e = kxr_near(R, x, z, 9, &s, &l); if (e >= 0) mark(e, s, l, hw); }
void ul_gate(int e, float s, float lat, float hw) { if (fabsf(lat) > 1.5f) mark(e, s, lat, hw); else { mark_gate(e, s, lat, hw); int a = (int)((s - hw) * 2), b = (int)((s + hw) * 2 + 1), n = (int)(R->edge[e].len * 2) + 1; for (int i = a < 0 ? 0 : a; i <= b && i < n; i++) occ[occ0[e] + i] |= lat > 0 ? 16 : 32; } } /* lat ±1: tu się nie parkuje (żółty krawężnik), ±2: zajęty chodnik */
static void zatoki(void) { /* tam, gdzie nie wolno parkować, nie ma malowanej zatoki */
  KxrNoPark *p = NULL; int n = 0, cap = 0;
  for (int e = 0; e < R->nedge; e++) for (int k = 0; k < 2; k++) { int m = (int)(R->edge[e].len * 2) + 1, g = k ? 8 : 4, y = k ? 32 : 16; const u8 *o = occ + occ0[e];
    for (int i = 0; i < m; i++) { if (!(o[i] & g)) continue; int j = i, yl = o[i] & y; while (j + 1 < m && (o[j + 1] & g) && (o[j + 1] & y) == yl) j++;
      if (n == cap) { cap = cap ? cap * 2 : 1024; p = (KxrNoPark *)realloc(p, sizeof *p * (size_t)cap); } p[n++] = (KxrNoPark){(short)e, (signed char)(k ? -1 : 1), yl != 0, i * 0.5f, j * 0.5f + 0.5f}; i = j; } }
  kxr_nopark(R, p, n); free(p);
}
int ul_busy(float x, float z, float hw, int gate) { /* gate: tylko wjazdy */
  float s, l; int e = kxr_near(R, x, z, 9, &s, &l); if (e < 0) return 0; int n = (int)(R->edge[e].len * 2) + 1, m = (l > 0 ? 4 : 8) | (gate ? 0 : l > 0 ? 1 : 2);
  for (float q = s - hw; q <= s + hw; q += 0.5f) { int i = (int)(q * 2); if (i >= 0 && i < n && (occ[occ0[e] + i] & m)) return 1; } return 0;
}

/* ---------------------------------------------------------------- pierwszeństwo i światła */
static const u8 RANK[9] = {0, 2, 4, 5, 6, 7, 3, 1, 3};
int mi_arm(int e, int end) { return armOf[end][e]; }
int mi_rule(int e, int end) { int a = armOf[end][e]; return a < 0 ? 0 : rul[a]; }
int mi_limit(int e) { static const u8 L[9] = {15, 25, 30, 35, 35, 50, 40, 20, 25}; return L[R->edge[e].prof]; }
static void rules(void) {
  int na = 0; for (int i = 0; i < R->nnode; i++) na += R->node[i].deg;
  grp = (u8 *)calloc((size_t)na + 1, 1); rul = (u8 *)calloc((size_t)na + 1, 1);
  for (int k = 0; k < 2; k++) { armOf[k] = (short *)malloc(sizeof(short) * (size_t)(R->nedge + 1)); for (int e = 0; e < R->nedge; e++) armOf[k][e] = -1; }
  for (int i = 0; i < R->nnode; i++) {
    const KxrNode *N = &R->node[i]; const KxrArm *A = R->arm + N->c0; int best = 0, lo = 99, hi = -1;
    for (int k = 0; k < N->deg; k++) { int q = RANK[R->edge[A[k].e].prof]; armOf[A[k].end][A[k].e] = (short)(N->c0 + k); if (q > hi) { hi = q; best = k; } if (q < lo) lo = q; }
    for (int k = 0; k < N->deg; k++) grp[N->c0 + k] = fabsf(cosf(A[k].ang - A[best].ang)) < 0.70f; /* naprzeciw głównej = ta sama faza */
    if (N->deg < 3) continue;
    for (int k = 0; k < N->deg; k++) {
      int q = RANK[R->edge[A[k].e].prof], stop;
      if (N->sig) { rul[N->c0 + k] = 2; continue; }
      if (lo < hi) stop = q < hi;                          /* podporządkowana */
      else if (N->deg == 3) { stop = 1; for (int j = 0; j < 3; j++) if (j != k && cosf(A[j].ang - A[k].ang) < -0.80f) stop = 0; } /* wylot litery T */
      else stop = grp[N->c0 + k];
      rul[N->c0 + k] = (u8)stop;
    }
  }
}
#define CYK 36.0f
static float faza(int node, int g) { const KxrNode *n = &R->node[node]; float t = W.time / 60.0f - (n->x + n->z) / 6.4f + 4000; return fmodf(t + (g ? CYK * 0.5f : 0), CYK); } /* przesunięcie = zielona fala */
int mi_light(int node, int g) { float t = faza(node, g); return t < 14.0f ? 2 : t < 16.6f ? 1 : 0; }
int mi_light_arm(int arm, int node) { return mi_light(node, grp[arm]); }
float mi_green_arm(int arm, int node) { float t = faza(node, grp[arm]); return t < 16.6f ? 16.6f - t : 0; } /* za ile sekund zapali się czerwone */
/* pieszy przechodzi w poprzek ramienia: ile sekund ma jeszcze na zejście z jezdni (99 = bez świateł, 0 = stój) */
float mi_walk(int arm, int node) { if (!R->node[node].sig) return 99; float t = faza(node, !grp[arm]); return t < 15.4f ? 15.4f - t : 0; }

/* ---------------------------------------------------------------- co gdzie stoi */
static int gesto(int t) { return t == DT_LOOP || t == DT_OBRZEZE || t == DT_LEVEE || t == DT_CHINATOWN || t == DT_ITALIA || t == DT_RIVERNORTH || t == DT_MOTORY || t == DT_RYNEK; }
static int ztyp(float x, float z) { int d = mi_zone(x, z); return d < 0 ? DT_NIC : Mi->zone[d].typ; }
static void edge_items(int e) {
  const KxrEdge *E = &R->edge[e]; const KxrProf *p = &R->prof[E->prof]; KxrStyle st; memset(&st, 0, sizeof st); mi_road_style(NULL, R, e, &st);
  float h = kxr_half(p), f = kxr_full(p), t0 = E->ta, t1 = E->len - E->tb, L = t1 - t0, x, y, z, w, mx, mz, dx, dz; int pr = E->prof;
  if (L < 6) return;
  kxr_pt(R, e, E->len * 0.5f, &mx, &mz, &dx, &dz); int t = ztyp(mx, mz); uint32_t H = H32(e, 17, 3);
  float lat = h + 0.30f; int wide = pr == 2 || pr == 3 || pr == 4 || pr == 8;
  if (p->walk > 0) {
    /* słupy trakcyjne: parami naprzeciw siebie, z linką nad jezdnią; pod koleją nadziemną przewód wisi na estakadzie */
    if ((Mi->eflag[e] & 10) == 8) { int m = (int)((L - 3) / 17 + 0.75f); if (m < 1) m = 1; for (int i = 0; i <= m; i++) { float s0 = t0 + 1.5f + (L - 3) * i / m, s = s0; int k = 0; for (; k < 10 && (busy(e, s, 1) || busy(e, s, -1)); k++) s = s0 + (k & 1 ? -1 : 1) * (k / 2 + 1) * 0.6f; int ob = k < 10; if (s < t0 + 0.6f || s > t1 - 0.6f) continue;
      for (int sd = -1; sd <= 1; sd += 2) { if (!ob && busy(e, s0, (float)sd)) continue; side_pt(e, ob ? s : s0, sd * (h + 0.26f), &x, &y, &z, &w); add(U_TROLEJ, ob, x, y, z, w, e); mark(e, ob ? s : s0, (float)sd, 0.4f); if (!ob) break; } } }
    /* latarnie: pary przy głównych ulicach, na zmianę przy bocznych; skrajne oświetlają skrzyżowania */
    float gap = wide ? 11.5f : gesto(t) ? 12.0f : 17.0f, a = t0 + 2.75f, b = t1 - 2.75f; int n = (int)((b - a) / gap + 0.6f); if (n < 1) n = 1;
    for (int i = 0; i <= n; i++) for (int sd = -1; sd <= 1; sd += 2) {
      if (!wide && ((i + (int)(H & 1)) & 1) == (sd > 0)) continue;
      float s = b > a ? a + (b - a) * i / n : (t0 + t1) * 0.5f; int k = 0; for (; k < 8 && busy(e, s, (float)sd); k++) s += (k & 1 ? -1 : 1) * (k + 1) * 0.6f;
      if (k == 8 || s < t0 + 1 || s > t1 - 1) continue;
      side_pt(e, s, sd * lat, &x, &y, &z, &w); add(U_LAMP, pr == 4 || pr == 3, x, y, z, w, e); mark(e, s, (float)sd, 0.9f);
    }
    for (int sd = -1; sd <= 1; sd += 2) {
      uint32_t q = H32(e, sd + 5, 29); float s;
      if (!kxr_bridge(R, e, (t0 + t1) * 0.5f)) {
        if (L > 26 && (q & 3) < 3 && (s = t0 + 5.2f + RND(q, 8) * 4, !busy(e, s, (float)sd))) { side_pt(e, s, sd * (h + 0.34f), &x, &y, &z, &w); add(U_HYDRANT, 0, x, y, z, w, e); mark(e, s, (float)sd, 0.8f); }
        if (L > 20 && (q >> 16 & 7) < (gesto(t) ? 4 : 1) && (s = t1 - 4.3f, !busy(e, s, (float)sd))) { side_pt(e, s, sd * (h + 0.36f), &x, &y, &z, &w); add(U_MAILBOX, 0, x, y, z, w, e); mark(e, s, (float)sd, 0.8f); }
        if (L > 24 && sd > 0 && (q >> 5 & 7) < (gesto(t) ? 4 : 2) && (s = t0 + 3.9f, !busy(e, s, (float)sd))) { side_pt(e, s, sd * (h + 0.34f), &x, &y, &z, &w); add(U_CALL, (q >> 21 & 3) == 0, x, y, z, w, e); mark(e, s, (float)sd, 0.7f); } /* skrzynki alarmowe stoją przy rogach */
        if (L > 34 && wide && gesto(t) && (q >> 24 & 7) < 3 && (s = (t0 + t1) * 0.5f + (RND(q, 6) - 0.5f) * 8, !busy(e, s, (float)sd))) { side_pt(e, s, sd * (h + 0.42f), &x, &y, &z, &w); add(U_CALL, 2, x, y, z, w, e); mark(e, s, (float)sd, 0.8f); }
        if (L > 30 && (q >> 27 & 7) < 2 && (s = t1 - 6.4f, !busy(e, s, (float)sd))) { side_pt(e, s, sd * (h + 0.36f), &x, &y, &z, &w); add(U_CALL, 3, x, y, z, w, e); mark(e, s, (float)sd, 0.7f); }
        if (gesto(t) || wide) for (s = t0 + 9 + RND(q, 3) * 8; s < t1 - 6; s += 21 + RND(q, 5) * 9) if (!busy(e, s, (float)sd)) { side_pt(e, s, sd * (h + 0.36f), &x, &y, &z, &w); add(U_TRASH, 0, x, y, z, w, e); mark(e, s, (float)sd, 0.6f); }
        if (gesto(t) && L > 40 && (q >> 20 & 7) < 3 && (s = t0 + 7.5f + RND(q, 11) * (L - 15), !busy(e, s, (float)sd)) && p->walk > 1.9f) { side_pt(e, s, sd * (h + 0.52f), &x, &y, &z, &w); add(U_KIOSK, 0, x, y, z, w + PI_F, e); mark(e, s, (float)sd, 1.0f); }
        else if ((wide || t == DT_GOLD) && p->walk > 2.2f && L > 30) for (s = t0 + 13 + RND(q, 9) * 9; s < t1 - 9; s += 34) if (!busy(e, s, (float)sd)) { side_pt(e, s, sd * (h + 0.44f), &x, &y, &z, &w); add(U_BENCH, 0, x, y, z, w + PI_F, e); mark(e, s, (float)sd, 0.9f); }
      }
      /* drzewa: w pasie trawy gęściej, w kamiennym chodniku w kwaterach */
      int zas = st.lawnw > 0 ? 1 : (t == DT_GOLD || t == DT_KENWOOD || t == DT_OLDTOWN || t == DT_OBRZEZE || t == DT_BEVERLY || t == DT_POLUDNIE || t == DT_ZACHOD) && p->walk > 1.9f ? 2 : 0;
      if (zas) { float g = zas == 1 ? 5.4f : 8.2f, tl = zas == 1 ? h + 0.12f + st.lawnw * 0.5f : h + 0.62f;
        for (s = t0 + 4.6f + RND(q, 7); s < t1 - 4.2f; s += g + RND(q, 13) * 0.8f) { q = q * 1664525u + 1013904223u; if ((q >> 9 & 15) < (zas == 1 ? 3u : 4u) || busy(e, s, (float)sd) || kxr_bridge(R, e, s)) continue; side_pt(e, s, sd * tl, &x, &y, &z, &w); add(U_TREE, zas, x, y, z, w, (int)(q >> 17)); } }
    }
    /* boczne ulice biedniejszych dzielnic: słupy energetyczne po jednej stronie, druty do domów (przylacza) */
    if (pr == 1 && L > 22 && st.lawnw <= 0 && !gesto(t) && t != DT_GOLD && t != DT_KENWOOD && t != DT_OLDTOWN && t != DT_BEVERLY && t != DT_POLUDNIE && t != DT_ZACHOD && t != DT_WILLE && t != DT_NIC && !Mi->eflag[e]) {
      float sd = H & 2 ? 1.0f : -1.0f; int n = (int)((L - 8) / 17 + 0.5f); if (n < 1) n = 1;
      for (int i = 0; i <= n; i++) { float s0 = t0 + 4 + (L - 8) * i / n, s = s0; int k = 0; for (; k < 10 && busy(e, s, sd); k++) s = s0 + (k & 1 ? -1 : 1) * (k / 2 + 1) * 0.7f; if (k == 10 || kxr_bridge(R, e, s)) continue;
        side_pt(e, s, sd * (h + 0.24f), &x, &y, &z, &w); add(U_POLE, i < n, x, y, z, w, e); mark(e, s, sd, 0.5f); }
    }
    if (p->med > 1.5f) { uint32_t q = H; for (float s = t0 + 5.5f; s < t1 - 5; s += 5.6f) { q = q * 1664525u + 1013904223u; if ((q >> 9 & 7) < 1 || kxr_bridge(R, e, s)) continue; side_pt(e, s, ((q >> 13 & 15) - 7.5f) * 0.02f, &x, &y, &z, &w); add(U_TREE, 1, x, y, z, w, (int)(q >> 17)); } }
  } else if (pr == 5 || pr == 6 || pr == 7) { /* szosa: słupy telegraficzne z drutami po jednej stronie */
    int n = (int)(L / 17 + 0.5f); if (n < 1) n = 1; float sd = (H32(Mi->ename[e], 1, 2) & 1) ? 1.0f : -1.0f;
    for (int i = 0; i <= n; i++) { float s = t0 + 1.2f + (L - 2.4f) * i / n; if (kxr_bridge(R, e, s)) continue; side_pt(e, s, sd * (f + 0.75f), &x, &y, &z, &w); y = mi_terrain(x, z); if (mi_sd(x, z) > -0.5f) continue; add(U_POLE, i < n && !kxr_bridge(R, e, t0 + 1.2f + (L - 2.4f) * (i + 1) / n), x, y, z, w, e); }
    if (pr == 5) for (int i = 0; i < (int)(L / 24); i++) { float s = t0 + 12 + i * 24.0f; if (s > t1 - 5) break; int q = i & 1 ? 1 : -1; if (ztyp(mx, mz) == DT_NIC && (i & 3) > 1) continue; side_pt(e, s, q * (f + 0.12f), &x, &y, &z, &w); add(U_LAMP, 1, x, y, z, w, e); }
  }
  /* przy skrzyżowaniach: sygnalizatory, znaki stopu, tabliczki z nazwami; ograniczenie prędkości za skrzyżowaniem */
  for (int end = 0; end < 2; end++) {
    int a = armOf[end][e]; const KxrNode *N = &R->node[end ? E->b : E->a]; if (a < 0) continue; int ru = rul[a]; float sg = end ? 1.0f : -1.0f, s; /* prawa strona dojeżdżającego */
    float off = p->walk > 0 ? h + 0.30f : f + 0.35f, dd = end ? 1.0f : -1.0f; kxr_pt(R, e, end ? t1 : t0, &x, &z, &dx, &dz); float look = atan2f(-dx * dd, -dz * dd); /* czoło ku nadjeżdżającym */
    if (ru == 2) { s = end ? t1 - 0.25f : t0 + 0.25f; side_pt(e, s, sg * off, &x, &y, &z, &w); add(U_SIGNAL, 0, x, y, z, look, a); mark(e, s, sg, 0.6f); }
    else if (ru == 1 && pr != 0 && !(p->walk <= 0 && L < 14)) { s = end ? E->len - (E->len - kxr_stop(R, e, 0)) - 0.1f : E->len - kxr_stop(R, e, 1) + 0.1f; side_pt(e, s, sg * off, &x, &y, &z, &w); add(U_STOP, 0, x, y, z, look, a); mark(e, s, sg, 0.6f); }
    if (N->deg > 2 && pr != 0) { /* tabliczki na narożniku: nazwa tej ulicy i poprzecznej */
      s = end ? t1 - 0.2f : t0 + 0.2f; if (ru != 2 && (H32(end ? E->b : E->a, 3, 3) % N->deg) == (uint32_t)(a - N->c0)) { side_pt(e, s, -sg * off, &x, &y, &z, &w); add(U_NAME, 0, x, y, z, look, a); }
    }
    if (pr && L > 40 && mi_limit(e) != 25) { int nz_ = 1; for (int k = 0; k < N->deg; k++) { const KxrArm *q = &R->arm[N->c0 + k]; if (q->e != e && mi_limit(q->e) == mi_limit(e) && cosf(q->ang - R->arm[a].ang) < -0.8f) nz_ = 0; }
      if (nz_) { s = end ? t1 - 8.5f : t0 + 8.5f; if (!busy(e, s, -sg)) { side_pt(e, s, -sg * off, &x, &y, &z, &w); add(U_LIMIT, mi_limit(e), x, y, z, look + PI_F, e); mark(e, s, -sg, 0.6f); } } }
  }
}

/* ---------------------------------------------------------------- działki */
static int in_house(float x, float z, int skip, int *who) {
  int cx = CLAMP((int)(x / 16), 0, Mi->bcw - 1), cz = CLAMP((int)(z / 16), 0, Mi->bcw - 1);
  for (int j = cz - 1; j <= cz + 1; j++) for (int i = cx - 1; i <= cx + 1; i++) {
    if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue;
    for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0; b = Mi->bnext[b]) {
      const CBld *q = &G->b[b]; if (b == skip) continue; float s = sinf(q->yaw), c = cosf(q->yaw), dx = x - q->cx, dz = z - q->cz;
      if (fabsf(dx * c - dz * s) < q->fw * 0.5f && fabsf(dx * s + dz * c) < q->fd * 0.5f) { if (who) *who = b; return 1; }
    }
  }
  return 0;
}
static int on_road(float x, float z) { KxrHit q; return kxr_query(R, x, z, &q); }
static V3 loc(const CBld *b, float lx, float lz) { float s = sinf(b->yaw), c = cosf(b->yaw), x = b->cx + lx * c + lz * s, z = b->cz - lx * s + lz * c; return v3(x, mi_terrain(x, z), z); }
static float reach(int i, float lx, float lz, float dx, float dz, float max, int *hit) { /* ile wolnego gruntu w tę stronę; dom sąsiada dzieli odstęp na pół */
  const CBld *b = &G->b[i]; *hit = 0;
  for (float d = 0.5f; d <= max; d += 0.5f) { V3 p = loc(b, lx + dx * d, lz + dz * d); if (in_house(p.x, p.z, i, NULL)) { *hit = 1; return d * 0.5f - 0.05f; } if (on_road(p.x, p.z) || mi_sd(p.x, p.z) > -1.5f || pl_at(p.x, p.z)) return d - 0.6f;
    if (dz < 0) for (int s = -1; s <= 1; s += 2) { V3 q = loc(b, lx + s * b->fw * 0.45f, lz + dz * d); if (pl_at(q.x, q.z)) return d - 0.6f; } }
  return max;
}
enum { FN_NONE, FN_PLANK, FN_PICKET, FN_IRON, FN_HEDGE, FN_WIRE };
static void lots(void) {
  lot = (Lot *)calloc((size_t)G->nb + 1, sizeof(Lot));
  for (int i = 0; i < G->nb; i++) {
    const CBld *b = &G->b[i]; Lot *l = &lot[i]; float x, z, nx, nz, s, lat; if (!bld_door(i, &x, &z, &nx, &nz)) continue;
    int e = kxr_near(R, x + nx * 0.5f, z + nz * 0.5f, 26, &s, &lat); float c = cosf(b->yaw), si = sinf(b->yaw), dxl = (x - b->cx) * c - (z - b->cz) * si; l->dx = dxl;
    if (e >= 0) mark(e, s, lat, 0.8f);
    if (b->style != BS_TWOFLAT && b->style != BS_BUNGALOW && b->style != BS_HOUSE && b->style != BS_COTTAGE && b->style != BS_ROWHOUSE && b->style != BS_MANSION && b->style != BS_VILLA && b->style != BS_FARMHOUSE) continue;
    if (e < 0) continue;
    float fr = fabsf(lat) - kxr_full(&R->prof[R->edge[e].prof]) - 0.15f; if (fr < 0.75f || fr > 16) continue;
    int hl, hr, hb; uint32_t h = H32(b->seed, i, 91); float W2 = b->fw * 0.5f, D2 = b->fd * 0.5f;
    l->own = 1; l->front = fr; l->l = fminf(reach(i, -W2, 0, -1, 0, 9, &hl), reach(i, -W2, D2 * 0.8f, -1, 0, 9, &hl)); l->r = fminf(reach(i, W2, 0, 1, 0, 9, &hr), reach(i, W2, D2 * 0.8f, 1, 0, 9, &hr)); l->back = reach(i, 0, -D2, 0, -1, 13, &hb);
    float lim = b->style == BS_VILLA ? 9 : b->style == BS_HOUSE || b->style == BS_MANSION || b->style == BS_FARMHOUSE ? 5 : 3; l->l = CLAMP(l->l, 0, lim); l->r = CLAMP(l->r, 0, lim); if (l->back < 0) l->back = 0;
    if (hl) l->own |= 2; if (hr) l->own |= 4; if (hb) l->own |= 8;
    int r = h % 100, k = b->kl; l->fence = (u8)(b->style == BS_VILLA ? (r < 60 ? FN_IRON : FN_HEDGE) : b->style == BS_MANSION ? FN_IRON : b->style == BS_ROWHOUSE ? (r < 75 ? FN_IRON : FN_NONE) : b->style == BS_FARMHOUSE ? (r < 60 ? FN_PICKET : FN_NONE)
      : k == 0 ? (r < 45 ? FN_PLANK : r < 75 ? FN_PICKET : FN_NONE) : k == 1 ? (r < 30 ? FN_PICKET : r < 55 ? FN_WIRE : r < 65 ? FN_HEDGE : FN_NONE) : (r < 30 ? FN_HEDGE : r < 55 ? FN_PICKET : FN_NONE));
    if (fr > 1.4f && b->kl >= 1 && b->style != BS_ROWHOUSE && b->style != BS_TWOFLAT) { float mx = fmaxf(l->l, l->r); if (mx > 1.35f && (int)(h >> 8 & 127) < (b->kl >= 3 ? 125 : b->kl == 2 ? 95 : 45)) l->drive = l->r > l->l ? 2 : 1; }
    if (l->drive) { float lx = l->drive == 2 ? W2 + fminf(l->r, 2.4f) * 0.5f + 0.05f : -W2 - fminf(l->l, 2.4f) * 0.5f - 0.05f; V3 p = loc(b, lx, D2 + fr); float s2, la2; int e2 = kxr_near(R, p.x, p.z, 26, &s2, &la2); if (e2 == e) { mark(e, s2, la2, 1.3f); mark_gate(e, s2, la2, 1.5f); } if (l->back > 4.2f && (l->drive == 2 ? l->r : l->l) > 1.9f && (h >> 16 & 7) < 6) l->gar = 1; }
  }
}
static float drive_x(const CBld *b, const Lot *l) { return l->drive == 2 ? b->fw * 0.5f + fminf(l->r, 2.4f) * 0.5f + 0.05f : -b->fw * 0.5f - fminf(l->l, 2.4f) * 0.5f - 0.05f; }
/* płot od a do b po ziemi; ga..gb: przerwy (w jednostkach od a) */
static uint32_t jasniej(uint32_t c) { uint32_t r = 0xFF; for (int s = 16; s >= 0; s -= 8) { uint32_t v = (c >> s & 255) * 3 / 2; r = r << 8 | (v > 255 ? 255 : v); } return r; }
/* żywopłot: przycięty, ale żywy. Przekrój o miękkich krawędziach, ściany lekko faluje ten sam szum po obu stronach złącza, nad wierzch wystają gałązki.
 * Razem z liśćmi mieści się w 0.23 od osi, o tyle odsuwa go od chodnika run(). */
static float fala(float x, float y, float z) { return 0.5f * sinf(x * 5.3f + z * 3.9f + y * 4) + 0.3f * sinf(x * 11.7f - z * 9.1f + y * 9) + 0.2f * sinf(z * 17.3f + x * 6.1f - y * 13); }
void ul_hedge(V3 p, V3 q, float hh, float gr, int lev) { /* gr: grubość, 1 = 0.36 */
  static const float PX_[8][2] = {{-0.165f, 0}, {-0.195f, 0.42f}, {-0.180f, 0.86f}, {-0.105f, 0.985f}, {0.105f, 0.985f}, {0.180f, 0.86f}, {0.195f, 0.42f}, {0.165f, 0}}; /* bok, wysokość */
  static const float LX_[4][2] = {{-0.18f, 0}, {-0.17f, 1}, {0.17f, 1}, {0.18f, 0}};
  float L = hypotf(q.x - p.x, q.z - p.z), dx = (q.x - p.x) / L, dz = (q.z - p.z) / L; int m = lev ? 1 : (int)(L / 0.30f + 0.5f), np = lev ? 4 : 8; if (m < 1) m = 1; if (L < 0.02f) return; V3 r[2][8], nr[2][8];
  mb_paint(0xFFD0D0BC, L_LIGUSTR); P_.flags = 0; float u[2] = {0, 0};
#define TOP_(y) (0.62f + 0.38f * (y)) /* przy ziemi ciemniej */
  for (int i = 0; i <= m; i++) {
    float t = (float)i / m; V3 c = v3(p.x + (q.x - p.x) * t, 0, p.z + (q.z - p.z) * t); c.y = p.y + (q.y - p.y) * t; memcpy(r[0], r[1], sizeof r[0]); memcpy(nr[0], nr[1], sizeof nr[0]); u[0] = u[1]; u[1] = (c.x * dx + c.z * dz) * 1.1f;
    for (int k = 0; k < np; k++) { const float *P0 = lev ? LX_[k] : PX_[k]; float s = P0[0] * gr, y = P0[1] * hh, f = lev ? 0 : fala(c.x + s * 2, y, c.z - s * 2); s *= 1 + 0.13f * f; if (P0[1] > 0.5f) y += 0.022f * f; r[1][k] = v3(c.x - dz * s, c.y + y - (P0[1] == 0 ? 0.08f : 0), c.z + dx * s); float up = P0[1] > 0.95f ? 0.9f : P0[1] > 0.7f ? 0.45f : 0.1f, si = (s < 0 ? -1.0f : 1.0f) * sqrtf(1 - up * up); nr[1][k] = v3norm(v3(-dz * si + 0.25f * f * dx, up, dx * si + 0.25f * f * dz)); }
    if (i) for (int k = 0; k + 1 < np; k++) { int n0 = O->n; const float *A = lev ? LX_[k] : PX_[k], *B = lev ? LX_[k + 1] : PX_[k + 1]; static const float V_[2][7][2] = {{{0, 0.28f}, {0.28f, 0.58f}, {0.58f, 0.68f}, {0.12f, 0.33f}, {0.68f, 0.58f}, {0.58f, 0.28f}, {0.28f, 0}}, {{0, 0.60f}, {0.10f, 0.42f}, {0.60f, 0}}}; float va = V_[lev > 0][k][0], vb = V_[lev > 0][k][1], du = k >= np / 2 ? 0.37f : 0; mb_quad(O, r[0][k], r[0][k + 1], r[1][k + 1], r[1][k], 0, 0, 1, 1);
      for (int e = n0; e < O->n; e++) { Vert *w = &O->v[e]; int bi = 0, bk = 0; float bd = 1e9f; for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { V3 z = r[a][k + b]; float d = fabsf(z.x - w->p[0]) + fabsf(z.y - w->p[1]) + fabsf(z.z - w->p[2]); if (d < bd) { bd = d; bi = a; bk = b; } } V3 nn = nr[bi][k + bk]; w->n[0] = nn.x; w->n[1] = nn.y; w->n[2] = nn.z; w->uv[0] = u[bi] + du; w->uv[1] = bk ? vb : va; float g = TOP_(bk ? B[1] : A[1]); w->c[0] = (u8)(w->c[0] * g); w->c[1] = (u8)(w->c[1] * g); w->c[2] = (u8)(w->c[2] * g); } }
    if (i == 0 || i == m) { int d = i ? 1 : -1; for (int k = 1; k + 1 < np; k++) { int n0 = O->n; static const float Z2[2] = {0, 0}; if (d > 0) mb_tri(O, r[1][0], r[1][k + 1], r[1][k], Z2, Z2, Z2); else mb_tri(O, r[1][0], r[1][k], r[1][k + 1], Z2, Z2, Z2); for (int e = n0; e < O->n; e++) { Vert *w = &O->v[e]; w->uv[0] = (w->p[0] * -dz + w->p[2] * dx) * 1.1f; w->uv[1] = CLAMP((w->p[1] - c.y) * 0.95f, 0, 0.69f); w->n[0] = dx * d; w->n[1] = 0.1f; w->n[2] = dz * d; } } }
  }
#undef TOP_
  if (lev) return; mb_paint(0xFFC0C0A8, L_LIGUSTR); P_.flags = VF_ALPHATEST | VF_FOLIAGE; float u0 = (p.x * dx + p.z * dz) * 1.1f, u1 = (q.x * dx + q.z * dz) * 1.1f;
  for (int k = -1; k <= 1; k++) { float s = k * 0.125f * gr, ph = 0.31f * (k + 2), y0 = hh * (k ? 0.90f : 0.96f), h = (k ? 0.135f : 0.15f) * (0.35f + 0.65f * gr), s1 = s * 1.45f; V3 a = v3(p.x - dz * s, p.y + y0, p.z + dx * s), b = v3(q.x - dz * s, q.y + y0, q.z + dx * s), c = v3(q.x - dz * s1, q.y + y0 + h, q.z + dx * s1), d = v3(p.x - dz * s1, p.y + y0 + h, p.z + dx * s1); int n0 = O->n; mb_quad(O, a, b, c, d, u0 + ph, 0.99f, u1 + ph, 0.735f); mb_quad(O, b, a, d, c, u1 + ph, 0.99f, u0 + ph, 0.735f); for (int e = n0; e < O->n; e++) { O->v[e].n[0] = -dz * k * 0.5f; O->v[e].n[1] = 0.85f; O->v[e].n[2] = dx * k * 0.5f; } }
}
static void run(V3 a, V3 b, int kind, uint32_t col, int lev, KxColl *c, float g0, float g1, float g2, float g3) {
  float L = hypotf(b.x - a.x, b.z - a.z); if (L < 0.4f) return;
  float st = lev ? 3.0f : 1.0f; int n = (int)(L / st + 0.5f); if (n < 1) n = 1; float dx = (b.x - a.x) / L, dz = (b.z - a.z) / L, yaw = atan2f(-dz, dx);
  static const float HH[6] = {0, 0.92f, 0.56f, 0.74f, 0.62f, 0.66f}; float hh = HH[kind];
  for (int i = 0; i < n; i++) {
    float s0 = L * i / n, s1 = L * (i + 1) / n, u0 = s0, u1 = s1;
    for (int k = 0; k < 2; k++) { float q0 = k ? g2 : g0, q1 = k ? g3 : g1; if (q1 <= q0) continue; if (s0 >= q0 && s1 <= q1) u1 = u0; else if (s0 < q0 && s1 > q0) u1 = fminf(u1, q0); else if (s0 < q1 && s1 > q1) u0 = fmaxf(u0, q1); }
    if (u1 - u0 < 0.08f) continue;
    V3 p = v3(a.x + dx * u0, 0, a.z + dz * u0), q = v3(a.x + dx * u1, 0, a.z + dz * u1); p.y = mi_terrain(p.x, p.z); q.y = mi_terrain(q.x, q.z);
    { float r = kind == FN_HEDGE ? 0.24f : 0.05f; if (mi_wolne(p.x, p.z) < r || mi_wolne(q.x, q.z) < r || mi_wolne((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f) < r) { /* cały płot i żywopłot obok chodnika: kawałek, który by na niego wszedł, skraca się albo znika */
        float t0 = 0, t1 = 1; while (t0 < 0.95f && mi_wolne(p.x + (q.x - p.x) * t0, p.z + (q.z - p.z) * t0) < r) t0 += 0.1f; while (t1 > t0 + 0.05f && mi_wolne(p.x + (q.x - p.x) * t1, p.z + (q.z - p.z) * t1) < r) t1 -= 0.1f; if (t1 - t0 < 0.15f) continue;
        V3 a0 = v3(p.x + (q.x - p.x) * t0, 0, p.z + (q.z - p.z) * t0), a1 = v3(p.x + (q.x - p.x) * t1, 0, p.z + (q.z - p.z) * t1); a0.y = mi_terrain(a0.x, a0.z); a1.y = mi_terrain(a1.x, a1.z); p = a0; q = a1; u1 = u0 + (u1 - u0) * (t1 - t0); } }
    if (c && kind == FN_HEDGE) zj_add((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f, yaw, (u1 - u0) * 0.5f, 0.19f, 0);
    if (c) { if (!on_road((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f)) kxc_box(c, (p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f, (u1 - u0) * 0.5f, kind == FN_HEDGE ? 0.2f : 0.05f, yaw, KXC_SOLID | KXC_CAR); continue; }
    if (on_road((p.x + q.x) * 0.5f, (p.z + q.z) * 0.5f)) continue;
    V3 P1 = p, Q1 = q; P1.y += hh; Q1.y += hh; float w = u1 - u0;
#define BOTH(la, uu0, uu1, v1) do { mb_quad(O, p, q, Q1, P1, uu0, 0, uu1, v1); mb_quad(O, q, p, P1, Q1, uu1, 0, uu0, v1); } while (0)
    switch (kind) {
      case FN_PLANK: mb_paint(jasniej(col), L_PLANKS); p.y -= 0.1f; q.y -= 0.1f; { MB *o = O; mb_quad(o, p, q, Q1, P1, 0, 0, 0.9f, w); mb_quad(o, q, p, P1, Q1, 0, 0, 0.9f, w); int k = o->n - 12; /* deski pionowo */ static const float U[12][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}, {0, 1}, {0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}}; for (int j = 0; j < 12 && k >= 0; j++) { o->v[k + j].uv[0] = (U[j][1] * w + u0) * 0.8f; o->v[k + j].uv[1] = 0.03f + U[j][0] * hh * 0.5f; } }
        if (!lev) { mb_paint(0xFFA99376, L_PLANKS); mb_beam(O, v3(p.x, p.y, p.z), v3(p.x, P1.y + 0.04f, p.z), 0.035f); } break;
      case FN_PICKET: mb_paint(col, L_PAINT);
        if (lev) { p.y += 0.18f; q.y += 0.18f; P1.y -= 0.1f; Q1.y -= 0.1f; BOTH(0, 0, 1, 1); }
        else { V3 r0 = p, r1 = q; r0.y += 0.18f; r1.y += 0.18f; mb_beam(O, r0, r1, 0.018f); r0.y += 0.22f; r1.y += 0.22f; mb_beam(O, r0, r1, 0.018f); int m = (int)(w / 0.17f + 0.5f); if (m < 1) m = 1;
          for (int k = 0; k < m; k++) { float t = (k + 0.5f) / m; V3 g = v3(p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t), l0 = v3(g.x - dx * 0.045f, g.y + 0.05f, g.z - dz * 0.045f), l1 = v3(g.x + dx * 0.045f, g.y + 0.05f, g.z + dz * 0.045f), u_0 = l0, u_1 = l1; u_0.y = u_1.y = g.y + hh - ((k & 1) ? 0.0f : 0.03f);
            for (int sd = -1; sd <= 1; sd += 2) { V3 o = v3(-dz * 0.022f * sd, 0, dx * 0.022f * sd); if (sd > 0) mb_quad(O, v3add(l0, o), v3add(l1, o), v3add(u_1, o), v3add(u_0, o), 0, 0, 1, 1); else mb_quad(O, v3add(l1, o), v3add(l0, o), v3add(u_0, o), v3add(u_1, o), 0, 0, 1, 1); } }
          V3 po = p; po.y += hh + 0.06f; mb_beam(O, p, po, 0.035f); }
        break;
      case FN_IRON: mb_paint(0xFFB8B0A4, L_STONE); P_.uvs = 0.7f; if (!lev) { bar(p, q, 0, 0.08f, -0.1f, 0.14f, 5); p.y += 0.14f; q.y += 0.14f; } mb_paint(0xFFFFFFFF, L_FENCE); P_.flags = VF_ALPHATEST; BOTH(0, u0, u1, 1); break;
      case FN_HEDGE: ul_hedge(p, q, hh, 1, lev); break;
      case FN_WIRE: if (lev) break; mb_paint(0xFFC3B6A6, L_PLANKS); { V3 po = p; po.y += hh + 0.04f; mb_beam(O, p, po, 0.035f); mb_paint(0xFF9A9A98, L_METAL); for (int k = 0; k < 4; k++) { V3 r0 = p, r1 = q; r0.y += 0.14f + k * 0.16f; r1.y += 0.14f + k * 0.16f; mb_beam(O, r0, r1, 0.006f); } } break;
      default: break;
    }
  }
}
static int spis; /* przebieg kolizji: ścieżki trafiają do spisu zajętego gruntu */
static void strip(const CBld *b, float x0, float z0, float x1, float z1, float hw, float up, int layer, uint32_t col) { /* ścieżka po ziemi w układzie domu */
  float L = hypotf(x1 - x0, z1 - z0); int n = (int)(L / 1.2f) + 1; if (L < 0.2f) return; if (spis) { V3 p = loc(b, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f); zj_add(p.x, p.z, b->yaw + atan2f(-(z1 - z0), x1 - x0), L * 0.5f, hw, 0); return; } float dx = (x1 - x0) / L, dz = (z1 - z0) / L; mb_paint(col, layer); P_.uvs = 0.5f;
  for (int i = 0; i < n; i++) { float a = L * i / n, c = L * (i + 1) / n; V3 p[4] = {loc(b, x0 + dx * a - dz * hw, z0 + dz * a + dx * hw), loc(b, x0 + dx * c - dz * hw, z0 + dz * c + dx * hw), loc(b, x0 + dx * c + dz * hw, z0 + dz * c - dx * hw), loc(b, x0 + dx * a + dz * hw, z0 + dz * a - dx * hw)}; for (int k = 0; k < 4; k++) p[k].y += up; mb_quad_world(O, p[0], p[1], p[2], p[3]); }
}
static void pudlo(const CBld *b, float cx, float cz, float hx, float hz, float y0, float h, float roof, uint32_t col, uint32_t rcol, int door) { /* szopa albo garaż: dwuspadowy dach, front ku ulicy */
  V3 c = loc(b, cx, cz); float s = sinf(b->yaw), k = cosf(b->yaw); Face F[4]; const float X[4][4] = {{-hx, hz, 1, 0}, {hx, hz, 0, -1}, {hx, -hz, -1, 0}, {-hx, -hz, 0, 1}}; float ln[4] = {hx * 2, hz * 2, hx * 2, hz * 2}, sk = g_spaceK; g_spaceK = 1;
#define LX(a, q) (c.x + (a) * k + (q) * s)
#define LZ(a, q) (c.z - (a) * s + (q) * k)
  for (int i = 0; i < 4; i++) { float ux = X[i][2], uz = X[i][3]; F[i] = (Face){LX(X[i][0], X[i][1]), LZ(X[i][0], X[i][1]), ux * k + uz * s, -ux * s + uz * k, -uz * k + ux * s, uz * s + ux * k}; }
  float y = c.y + y0; mb_paint(col, L_SIDING); P_.uvs = 0.9f;
  for (int i = 0; i < 4; i++) fq(&F[i], 0, ln[i], y - 0.3f, y + h, 0);
  for (int i = 0; i < 4; i += 2) { V3 a = fp(&F[i], 0, y + h, 0), d = fp(&F[i], ln[i], y + h, 0), t = fp(&F[i], ln[i] * 0.5f, y + h + roof, 0); float ua[2] = {0, 0}, ub[2] = {ln[i] * 0.9f, 0}, uc[2] = {ln[i] * 0.45f, roof * 0.9f}; mb_tri(O, a, d, t, ua, ub, uc); }
  mb_paint(rcol, L_SHINGLE); P_.uvs = 0.8f; float ov = 0.14f; V3 t0 = v3(LX(0, hz + ov), y + h + roof, LZ(0, hz + ov)), t1 = v3(LX(0, -hz - ov), y + h + roof, LZ(0, -hz - ov)); float dy = roof * ov / hx;
  V3 a0 = v3(LX(-hx - ov, hz + ov), y + h - dy, LZ(-hx - ov, hz + ov)), a1 = v3(LX(-hx - ov, -hz - ov), y + h - dy, LZ(-hx - ov, -hz - ov)), b0 = v3(LX(hx + ov, hz + ov), y + h - dy, LZ(hx + ov, hz + ov)), b1 = v3(LX(hx + ov, -hz - ov), y + h - dy, LZ(hx + ov, -hz - ov));
  mb_quad_world(O, a1, a0, t0, t1); mb_quad_world(O, b0, b1, t1, t0); mb_quad_world(O, a0, a1, t1, t0); mb_quad_world(O, b1, b0, t0, t1);
  if (door == 1) { mb_paint(0xFFE8E2D4, L_GARAGE); fquv(&F[0], hx - 0.72f, hx + 0.72f, y, y + 1.16f, 0.012f, 0, 0, 1, 1); } else { mb_paint(0xFF6A5844, L_DOOR); fquv(&F[0], hx - 0.24f, hx + 0.24f, y, y + 1.0f, 0.012f, 0, 0, 1, 1); }
  g_spaceK = sk;
#undef LX
#undef LZ
}
void ul_fence(V3 a, V3 b, int kind, uint32_t col, int lev, KxColl *c) { run(a, b, kind, col, lev, c, 0, 0, 0, 0); }
void ul_shed(float x, float z, float yaw, float hx, float hz, float h, float roof, uint32_t col, uint32_t rcol, int door) { CBld b; memset(&b, 0, sizeof b); b.cx = x; b.cz = z; b.yaw = yaw; pudlo(&b, 0, 0, hx, hz, 0, h, roof, col, rcol, door); }
static void yard(int i, int lev, KxColl *c) {
  Lot *l = &lot[i]; const CBld *b = &G->b[i]; if (!l->own) return; bld_door_x(i, &l->dx); /* furtka naprzeciwko drzwi */
  uint32_t h = H32(b->seed, i, 91); float W2 = b->fw * 0.5f, D2 = b->fd * 0.5f, x0 = -W2 - l->l, x1 = W2 + l->r, zf = D2 + l->front - (l->fence == FN_HEDGE ? 0.20f : 0), zb = -D2 - l->back, dx = drive_x(b, l); int k = b->kl; spis = c != NULL;
  static const uint32_t PIC[4] = {0xFFE8E4DA, 0xFFDCD4C0, 0xFFB8C0B0, 0xFFE8E4DA}, PLK[4] = {0xFF8A7862, 0xFF7A6E60, 0xFF9A8468, 0xFF706858};
  uint32_t col = l->fence == FN_PICKET ? PIC[h >> 4 & 3] : PLK[h >> 6 & 3]; int bf = k == 0 ? FN_PLANK : k <= 2 ? ((h >> 5 & 3) == 0 ? FN_WIRE : FN_PLANK) : FN_HEDGE, side = l->fence && l->front > 2.2f ? l->fence : 0;
  if (l->fence) { float gd = l->dx - x0; int two = l->drive != 0; run(loc(b, x0, zf), loc(b, x1, zf), l->fence, col, lev, c, gd - 0.45f, gd + 0.45f, two ? dx - x0 - 0.95f : 0, two ? dx - x0 + 0.95f : 0);
    if (side) { if (!(l->own & 2)) run(loc(b, x0, D2 * 0.6f), loc(b, x0, zf), side, col, lev, c, 0, 0, 0, 0); run(loc(b, x1, D2 * 0.6f), loc(b, x1, zf), side, col, lev, c, 0, 0, 0, 0); } }
  if (l->back > 2 && (h >> 12 & 7) < 6) { uint32_t bc = PLK[h >> 9 & 3]; if (!(l->own & 2)) run(loc(b, x0, zb), loc(b, x0, D2 * 0.6f), bf, bc, lev, c, 0, 0, 0, 0); run(loc(b, x1, zb), loc(b, x1, D2 * 0.6f), bf, bc, lev, c, 0, 0, 0, 0); if (!(l->own & 8) || (h & 1)) run(loc(b, x0, zb), loc(b, x1, zb), bf, bc, lev, c, 0.6f, 1.5f, 0, 0); }
  if (l->gar) { float gx = dx, gz = -D2 - 2.2f; if (c) { V3 p = loc(b, gx, gz); kxc_box(c, p.x, p.z, 0.95f, 1.6f, b->yaw, KXC_SOLID | KXC_CAR | KXC_BULLET); } else { static const uint32_t SC[4] = {0xFFE8E0D0, 0xFFB8C0B0, 0xFFC8B090, 0xFFA8A8A0}; pudlo(b, gx, gz, 0.95f, 1.6f, 0, 1.35f, 0.6f, SC[h >> 13 & 3], 0xFF6A625A, 1); } }
  int szopa = !l->gar && l->back > 3.4f && (h >> 17 & 7) < 3; float sx = (h >> 20 & 1 ? 1 : -1) * (W2 - 0.8f), sz = zb + 1.0f;
  if (szopa) { if (c) { V3 p = loc(b, sx, sz); kxc_box(c, p.x, p.z, 0.6f, 0.5f, b->yaw, KXC_SOLID | KXC_CAR | KXC_BULLET); } else pudlo(b, sx, sz, 0.6f, 0.5f, 0, 1.12f, 0.32f, PLK[h >> 21 & 3], 0xFF5A524A, 0); }
  float zk = zf + 0.12f; for (int q = 0; q < 36; q++) { V3 p = loc(b, l->dx, zk); KxrHit t; if (kxr_query(&Mi->road, p.x, p.z, &t)) { zk += 0.05f; break; } if (q == 35) { zk = zf + 0.12f; break; } zk += 0.1f; } /* ścieżka dochodzi do chodnika */
  strip(b, l->dx, D2 + 0.02f, l->dx, zk, 0.36f, lev ? 0.05f : 0.014f, L_CONCRETE, 0xFFE8E4DC);
  if (l->drive) { int zw = k < 3; float ze = l->gar ? -D2 - 0.6f : -D2 * 0.3f; if (zw) for (int q = -1; q <= 1; q += 2) strip(b, dx + q * 0.42f, zf + 0.12f, dx + q * 0.42f, ze, 0.2f, lev ? 0.05f : 0.013f, L_CONCRETE, 0xFFDCD6CC); else strip(b, dx, zf + 0.12f, dx, ze, 0.85f, lev ? 0.05f : 0.013f, L_GRAVEL, 0xFFE8E0D0); }
  if (c) { spis = 0; return; }
  if (l->back > 3.2f && (h >> 23 & 3) < 2) { V3 p = loc(b, -sx, zb + 1.4f); tree_add(p.x, p.y - 0.03f, p.z, 0, lev, h * 7u); if (!lev) gr_leaves(p.x, p.z, 1.6f, 12, h); }
  if (l->front > 3.0f && (h >> 25 & 3) < 2 && b->style != BS_ROWHOUSE) { float tx = (l->dx > 0 ? -1 : 1) * W2 * 0.62f; V3 p = loc(b, tx, D2 + l->front * 0.55f); tree_add(p.x, p.y - 0.03f, p.z, b->style == BS_VILLA && (h & 1) ? 1 : 0, lev, h * 11u); }
  if (lev) return;
  if (l->back > 3.6f && k <= 2 && (h >> 27 & 3) < 2) { /* sznur z praniem */
    V3 p = loc(b, -W2 * 0.6f, -D2 - l->back * 0.45f), q = loc(b, W2 * 0.6f, -D2 - l->back * 0.45f); p.y += 0.95f; q.y += 0.95f; mb_paint(0xFFA99376, L_PLANKS); V3 g = p; g.y -= 0.95f; mb_beam(O, g, p, 0.03f); g = q; g.y -= 0.95f; mb_beam(O, g, q, 0.03f); mb_paint(0xFFD8D4C8, L_CLOTH); mb_beam(O, p, q, 0.005f);
    static const uint32_t LC[6] = {0xFFF0ECE4, 0xFFE8E4F0, 0xFF9AB0C8, 0xFFC88A80, 0xFFF0ECE4, 0xFFD8C890}; float L = hypotf(q.x - p.x, q.z - p.z), dx_ = (q.x - p.x) / L, dz_ = (q.z - p.z) / L, s = 0.3f; uint32_t r = h;
    while (s < L - 0.6f) { r = r * 1664525u + 1013904223u; float w = 0.24f + (r >> 8 & 7) * 0.05f, hh = 0.26f + (r >> 12 & 7) * 0.05f; V3 a = v3(p.x + dx_ * s, p.y + (q.y - p.y) * s / L, p.z + dz_ * s), e = v3(a.x + dx_ * w, a.y, a.z + dz_ * w), a0 = a, e0 = e; a0.y -= hh; e0.y -= hh; mb_paint(LC[(r >> 16) % 6], L_LINEN); mb_quad(O, a0, e0, e, a, 0, 0, w, hh); mb_quad(O, e0, a0, a, e, 0, 0, w, hh); s += w + 0.08f + (r >> 20 & 7) * 0.04f; } }
  else if (l->back > 3.6f && k <= 1) { for (int q = 0; q < 3; q++) strip(b, -W2 * 0.5f, -D2 - 1.4f - q * 0.62f, W2 * 0.4f, -D2 - 1.4f - q * 0.62f, 0.22f, 0.02f, L_DIRT, 0xFFC0A890); } /* grządki */
}

/* ---------------------------------------------------------------- parkingi */
static int rows(const MPark *p, float zr[4], int fac[4]) { int n = 0; zr[n] = -p->d * 0.5f + 1.65f; fac[n++] = 0; if (p->d >= 19) { zr[n] = -1.45f; fac[n++] = 1; zr[n] = 1.45f; fac[n++] = 0; } if (p->d >= 12) { zr[n] = p->d * 0.5f - 1.65f; fac[n++] = 1; } return n; }
#define STALL 1.5f
static int gate(const MPark *p, int row, int nr, float x) { return row == nr - 1 && p->d >= 12 ? fabsf(x) < 2.0f : row && row < nr - 1 && fabsf(x) > p->w * 0.5f - 2.6f; } /* wjazd od ulicy i przejazd wokół środkowych rzędów */
static V3 ploc(const MPark *p, float lx, float lz) { float s = sinf(p->yaw), c = cosf(p->yaw), x = p->x + lx * c + lz * s, z = p->z - lx * s + lz * c; return v3(x, mi_terrain(x, z), z); }
int mi_stall(int lotN, int k, float *x, float *z, float *ang) { /* k-te stanowisko parkingu: środek i kierunek auta */
  if (lotN >= Mi->npark) return 0;
  const MPark *p = &Mi->park[lotN]; float zr[4]; int fac[4], nr = rows(p, zr, fac), nx = (int)((p->w - 0.6f) / STALL);
  for (int r = 0; r < nr; r++) for (int i = 0; i < nx; i++) { float lx = (i - (nx - 1) * 0.5f) * STALL; if (gate(p, r, nr, lx) || k--) continue; V3 q = ploc(p, lx, zr[r]); *x = q.x; *z = q.z; *ang = p->yaw + PI_F / 2 + (fac[r] ? PI_F : 0); return 1; }
  return 0;
}
static void park_build(int i, int lev) {
  const MPark *p = &Mi->park[i]; float zr[4]; int fac[4], nr = rows(p, zr, fac), nx = (int)((p->w - 0.6f) / STALL); float up = lev ? 0.05f : 0.016f; CBld b; memset(&b, 0, sizeof b); b.cx = p->x; b.cz = p->z; b.yaw = p->yaw;
  if (lev < 2) for (int r = 0; r < nr; r++) for (int q = 0; q <= nx; q++) { float lx = (q - nx * 0.5f) * STALL; if (gate(p, r, nr, lx - STALL * 0.5f) && gate(p, r, nr, lx + STALL * 0.5f)) continue; V3 e0 = ploc(p, lx, zr[r] - 1.35f), e1 = ploc(p, lx, zr[r] + 1.35f); e0.y += up; e1.y += up;
    const float ua[2] = {0, 0}, ub[2] = {0, 2.7f}; mb_line(O, e0, e1, v3(cosf(p->yaw), 0, -sinf(p->yaw)), 0.032f, ua, ub, 0.5f, L_ASPHALT, 0xFFE0DCD8, 0xFFE0DCD8, 0, 2, 1, 0, 0); }
  /* murek z betonowych bloczków dookoła, wolny wjazd, budka i latarnie */
  float X = p->w * 0.5f, Z = p->d * 0.5f; V3 c[4] = {ploc(p, -X, Z), ploc(p, -X, -Z), ploc(p, X, -Z), ploc(p, X, Z)}; mb_paint(0xFFD0CCC4, L_CONCRETE); P_.uvs = 0.6f;
  for (int k = 0; k < 4; k++) { V3 a = c[k], e = c[(k + 1) & 3]; float L = hypotf(e.x - a.x, e.z - a.z); int n = (int)(L / (lev ? 6 : 2) + 0.5f); for (int q = 0; q < n; q++) { float t0 = (float)q / n, t1 = (float)(q + 1) / n, m = (t0 + t1) * 0.5f * L; if (k == 3 && fabsf(m - L * 0.5f) < 2.4f) continue; V3 s0 = v3lerp(a, e, t0), s1 = v3lerp(a, e, t1); s0.y = mi_terrain(s0.x, s0.z); s1.y = mi_terrain(s1.x, s1.z); if (on_road(s0.x, s0.z) || on_road(s1.x, s1.z)) continue; bar(s0, s1, 0, 0.09f, -0.1f, 0.10f, lev ? 5 : 13); } }
}

/* ---------------------------------------------------------------- lista i kolizje */
static int natural(int c) { return c == '"' || c == ';' || c == '{'; }
/* brzeg mola: pachołki przy krawędzi, a za nimi latarnie i ławki zwrócone na wodę, co kilka kroków kosz */
static void mola(void) {
  for (int w = 0; w < Mi->nwrun; w++) {
    const float (*p)[2] = (const float (*)[2])Mi->wall + Mi->wrun[w][0]; int n = Mi->wrun[w][1]; float S = 0, nast = 3;
    for (int i = 0; i + 1 < n; i++) {
      float ax = p[i][0], az = p[i][1], dx = p[i + 1][0] - ax, dz = p[i + 1][1] - az, L = hypotf(dx, dz); if (L < 1e-3f) continue; dx /= L; dz /= L;
      for (; nast < S + L; nast += 3.5f) {
        float t = nast - S, x = ax + dx * t, z = az + dz * t, nx = dz, nz = -dx; /* ku wodzie */ int X = (int)(x - nx * 1.6f), Z = (int)(z - nz * 1.6f); if (X < 1 || Z < 1 || X >= Mi->w - 1 || Z >= Mi->h - 1 || Mi->tile[(size_t)Z * Mi->w + X] != '=') continue;
        int k = (int)(nast / 3.5f + 0.5f) % 8; float yw = atan2f(nx, nz), od = k & 1 ? 0.62f : k == 0 ? 1.5f : 1.9f; if (k == 2 || k == 6) continue;
        x -= nx * od; z -= nz * od; if (mi_sd(x, z) > -od * 0.8f || in_house(x, z, -1, NULL)) continue;
        add(k & 1 ? U_POLER : k == 0 ? U_LAMP : U_BENCH, 0, x, mi_terrain(x, z), z, k == 4 ? yw + PI_F : yw, -1);
      }
      S += L;
    }
  }
}
/* przy alejkach parku: latarnia co kilkanaście kroków, ławki przodem do alejki, co trzecia z koszem */
static int park_rzecz(void *ctx, int path, int k, float x, float z, float yaw, int side) {
  int co = *(int *)ctx; (void)path; (void)side; if (on_road(x, z) || mi_sd(x, z) > -1.2f || in_house(x, z, -1, NULL) || pl_at(x, z)) return 0; KxrHit q; if (kxr_query(R, x, z, &q)) return 0; float Y = mi_terrain(x, z);
  for (int t = icell[CLAMP((int)(z / 16), 0, icw - 1) * icw + CLAMP((int)(x / 16), 0, icw - 1)]; t >= 0; t = it[t].next) if (fabsf(it[t].x - x) < 1.1f && fabsf(it[t].z - z) < 1.1f) return 0;
  if (!co) { add(U_LAMP, 0, x, Y, z, yaw, -1); return 1; }
  add(U_BENCH, 1, x, Y, z, yaw + PI_F, -1); if (k % 3 == 1) { float tx = x + cosf(yaw) * 0.85f, tz = z - sinf(yaw) * 0.85f; add(U_TRASH, 0, tx, mi_terrain(tx, tz), tz, yaw, -1); } return 1;
}
void ul_init(void) {
  if (icell) return;
  icw = Mi->w / 16 + 1; icell = (int *)malloc(sizeof(int) * (size_t)(icw * icw)); for (int i = 0; i < icw * icw; i++) icell[i] = -1;
  occ0 = (int *)malloc(sizeof(int) * (size_t)(R->nedge + 1)); int n = 0; for (int e = 0; e < R->nedge; e++) { occ0[e] = n; n += (int)(R->edge[e].len * 2) + 2; } occ = (u8 *)calloc((size_t)n + 1, 1);
  rules(); lots();
  for (int i = 0; i < Mi->npark; i++) { V3 p = ploc(&Mi->park[i], 0, Mi->park[i].d * 0.5f + 1); float s, l; int e = kxr_near(R, p.x, p.z, 14, &s, &l); if (e >= 0) { mark(e, s, l, 2.6f); mark_gate(e, s, l, 3.2f); } }
  for (int i = 0; i < Mi->npl; i++) { float s, l; int e = kxr_near(R, Mi->pl[i].x, Mi->pl[i].z, 14, &s, &l); if (e >= 0) mark(e, s, l, 1.4f); }
  trm_plan(); kol_plan(); trm_levels(); /* tory; słupy i schody kolei: przed latarniami, żeby nic na nich nie stanęło */
  { double t = kx_time_now(); int n = kxr_isles(R, 0.92f, 8.5f); if (KX_ENV("KX_STAT")) fprintf(stderr, "wysepki: %d w %.1f ms\n", n, (kx_time_now() - t) * 1000); /* wysepki na dużych skrzyżowaniach: tam, gdzie nikt nie jeździ */
    for (int i = 0; i < n; i++) { const KxrIsle *I = &R->isle[i]; int b = 0; for (int k = 1; k < KXR_ISR; k++) if (I->r[k] > I->r[b]) b = k; float a = b * 2 * PI_F / KXR_ISR, q = I->mean > 1.7f ? I->r[b] * 0.55f : 0, x = I->x + cosf(a) * q, z = I->z + sinf(a) * q; add(q > 0 ? U_LAMP : U_CALL, q > 0 ? 1 : 4, x, mi_terrain(x, z), z, a, -1);
      if (q > 0) { x = I->x - cosf(a) * 0.5f; z = I->z - sinf(a) * 0.5f; add(U_TREE, 1, x, mi_terrain(x, z), z, 0, (int)(H32((int)x, (int)z, 5) >> 17)); } } }
  for (int e = 0; e < R->nedge; e++) edge_items(e);
  zatoki();
  for (int i = 0; i < Mi->npark; i++) { const MPark *p = &Mi->park[i]; for (int k = -1; k <= 1; k += 2) { V3 q = ploc(p, k * (p->w * 0.5f - 0.35f), 0); add(U_LAMP, 0, q.x, q.y, q.z, p->yaw, -1); } V3 q = ploc(p, 2.9f, p->d * 0.5f - 0.5f); add(U_PARKSIGN, 0, q.x, q.y, q.z, p->yaw, i); }
  { const KxPaths *a = pk_paths(); for (int co = 0; co < 2; co++) for (int i = 0; a && i < Mi->nal; i++) kxpa_walk(a, i, co ? a->path[i].kind ? 8.5f : 12.0f : a->path[i].kind ? 12.0f : 17.0f, 0.5f, co ? 0.55f : 0.3f, park_rzecz, &co); }
  for (int z = 2; z < Mi->h - 2; z++) for (int x = 2; x < Mi->w - 2; x++) { /* ścieżki nad wodą poza parkami: ławki, latarnie, kosze */
    const u8 *t = Mi->tile + (size_t)z * Mi->w + x; if (*t != '/') continue; uint32_t h = H32(x, z, 41); int m = h % 26; if (m > 3 || pk_path(x + 0.5f, z + 0.5f) < 2.5f) continue;
    int d = natural(t[1]) ? 0 : natural(t[-1]) ? 1 : natural(t[Mi->w]) ? 2 : natural(t[-Mi->w]) ? 3 : -1; if (d < 0) continue; float X = x + 0.5f + (d == 0) * 0.85f - (d == 1) * 0.85f, Z = z + 0.5f + (d == 2) * 0.85f - (d == 3) * 0.85f, yw = d == 0 ? -PI_F / 2 : d == 1 ? PI_F / 2 : d == 2 ? PI_F : 0;
    if (on_road(X, Z) || mi_sd(X, Z) > -2 || in_house(X, Z, -1, NULL) || ztyp(X, Z) == DT_FABRYKI || Mi->tile[(size_t)z * Mi->w + x + 1] == '{' || Mi->tile[(size_t)z * Mi->w + x - 1] == '{') continue; float Y = mi_terrain(X, Z);
    if (m == 0) add(U_LAMP, 0, X, Y, Z, yw, -1); else if (m == 3) add(U_TRASH, 0, X, Y, Z, yw, -1); else add(U_BENCH, 1, X, Y, Z, yw + PI_F, -1);
  }
  mola();
  if (KX_ENV("KX_ZNAK")) for (int i = 0, n = 0; i < nit && n < 9; i++) if (it[i].x > 1400 && it[i].x < 1500 && it[i].z > 1300 && it[i].z < 1500 && (it[i].kind == U_STOP || it[i].kind == U_LIMIT || it[i].kind == U_PARKSIGN)) { n++; fprintf(stderr, "znak %d %.1f %.1f yaw %.2f: oko %.2f 1.2 %.2f %.2f 0\n", it[i].kind, it[i].x, it[i].z, it[i].yaw, it[i].x + sinf(it[i].yaw) * 1.3f, it[i].z + cosf(it[i].yaw) * 1.3f, it[i].yaw + PI_F); }
  if (KX_ENV("KX_STAT")) { int k[U_N] = {0}; for (int i = 0; i < nit; i++) k[it[i].kind]++; fprintf(stderr, "ulice: %d rzeczy (latarnie %d, drzewa %d, sygnalizatory %d, stopy %d, słupy %d, ławki %d)\n", nit, k[U_LAMP], k[U_TREE], k[U_SIGNAL], k[U_STOP], k[U_POLE], k[U_BENCH]); }
}
void ul_near(int kind, float X, float Z, float rad, void (*cb)(void *, float, float, float), void *ctx) { /* rzeczy jednego rodzaju w okolicy */
  for (int j = (int)((Z - rad) / 16); j <= (int)((Z + rad) / 16); j++) for (int i = (int)((X - rad) / 16); i <= (int)((X + rad) / 16); i++) {
    if (i < 0 || j < 0 || i >= icw || j >= icw) continue;
    for (int q = icell[j * icw + i]; q >= 0; q = it[q].next) if (it[q].kind == kind && fabsf(it[q].x - X) < rad && fabsf(it[q].z - Z) < rad) cb(ctx, it[q].x, it[q].z, it[q].yaw + (kind == U_BENCH ? PI_F : 0));
  }
}
static const signed char BRK[U_N] = {[U_LAMP] = BRK_LAMP, [U_SIGNAL] = BRK_SIGNAL, [U_STOP] = BRK_SIGN, [U_NAME] = BRK_SIGN, [U_LIMIT] = BRK_SIGN, [U_PARKSIGN] = BRK_SIGN, [U_HYDRANT] = BRK_HYDRANT, [U_MAILBOX] = BRK_MAILBOX, [U_TRASH] = -1, [U_BENCH] = BRK_BENCH, [U_POLE] = BRK_POLE, [U_KIOSK] = BRK_KIOSK, [U_TREE] = -1, [U_POLER] = -1, [U_TROLEJ] = -1, [U_CALL] = -1};
void ul_scan(KxColl *c) {
  for (int i = 0; i < nit; i++) {
    const UIt *u = &it[i]; int b = BRK[u->kind]; if (u->kind == U_TREE || u->kind == U_POLER || u->kind == U_TROLEJ || u->kind == U_CALL) { kxc_circle(c, u->x, u->z, 0.15f, KXC_SOLID | KXC_CAR | KXC_BULLET); continue; }
    if (b >= 0) brk_add(b, u->x, u->y, u->z, u->yaw, u->yaw);
    if (u->kind == U_BENCH) add_seat(u->x, u->z, u->yaw + PI_F, 0.29f);
  }
  for (int i = 0; i < G->nb; i++) { yard(i, 0, c); gr_front(i, 0, c); }
  kol_scan(c); trm_scan(c);
}

/* ---------------------------------------------------------------- geometria */
static void plate(V3 c, float yaw, float hw, float y0, float y1, float off, const float uv[4]) { /* tabliczka patrząca w stronę yaw */
  float s = sinf(yaw), k = cosf(yaw), ux = k, uz = -s; V3 o = v3(c.x + s * off, 0, c.z + k * off);
  mb_quad(O, v3(o.x - ux * hw, y0, o.z - uz * hw), v3(o.x + ux * hw, y0, o.z + uz * hw), v3(o.x + ux * hw, y1, o.z + uz * hw), v3(o.x - ux * hw, y1, o.z - uz * hw), uv[0], uv[1], uv[2], uv[3]);
}
static void names(const UIt *u, float y) { /* dwie tabliczki: nazwa ulicy wzdłuż niej samej */
  const KxrArm *A = &R->arm[u->ref]; const KxrEdge *E = &R->edge[A->e]; const KxrNode *N = &R->node[A->end ? E->b : E->a]; int done = 0; V3 c = v3(u->x, 0, u->z);
  for (int g = 0; g < 2; g++) for (int k = 0; k < N->deg; k++) {
    int a = N->c0 + k; if (grp[a] != g || R->arm[a].e < 0) continue; int L; float uv[4]; const char *nm = Mi->txt + Mi->ename[R->arm[a].e]; if (!*nm || !street_sign_uv(nm, &L, uv)) continue;
    float yw = atan2f(-R->arm[a].uz, R->arm[a].ux), yy = y + done * 0.14f; mb_paint(0xFFFFFFFF, L); P_.emis = 0.12f; P_.flags = VF_NIGHT; plate(c, yw, 0.40f, yy, yy + 0.12f, 0.022f, uv); plate(c, yw + PI_F, 0.40f, yy, yy + 0.12f, 0.022f, uv); done++; break;
  }
}
static void sign_uv(int k, float uv[4]) { /* znaki drogowe w dolnej części trzeciej warstwy tabliczek: 4 kratki po 128 px */ uv[0] = k * 0.25f; uv[1] = 0.75f; uv[2] = (k + 1) * 0.25f; uv[3] = 1; }
static void item_geom(const UIt *u, float px, float py, float pz) {
  float x = px, y = py, z = pz; V3 c = v3(x, 0, z); float uv[4];
  switch (u->kind) {
    case U_SIGNAL: {
      mb_paint(0xFF2E4438, L_PAINT); mb_cyl(O, v3(x, y, z), 0.085f, 0.055f, 0.16f, 8, 0); mb_cyl(O, v3(x, y + 0.16f, z), 0.034f, 0.028f, 1.36f, 7, 0);
#define P(a, h, d) v3(x + (a) * k + (d) * s, y + (h), z - (a) * s + (d) * k)
      static MB t; if (!t.v) mb_init(&t); mb_reset(&t); MB *o = O; O = &t; mb_paint(0xFF2A3A30, L_PAINT); mb_rbox(O, v3(-0.09f, 1.46f, -0.085f), v3(0.09f, 1.92f, 0.085f), 0.015f); mb_cyl(O, v3(0, 1.92f, 0), 0.07f, 0.0f, 0.08f, 8, 0);
      for (int f = 0; f < 2; f++) for (int l = 0; l < 3; l++) { float sg = f ? -1.0f : 1.0f, h = 1.56f + l * 0.13f; mb_paint(0xFF1A1E1C, L_METAL); mb_box_faces(O, v3(-0.05f, h + 0.045f, sg > 0 ? 0.085f : -0.155f), v3(0.05f, h + 0.056f, sg > 0 ? 0.155f : -0.085f), 63);
        mb_paint(l == 2 ? 0xFF5A1A14 : l == 1 ? 0xFF5A4414 : 0xFF14482A, L_WHITE); mb_box_faces(O, v3(-0.042f, h - 0.042f, sg * 0.088f - 0.002f), v3(0.042f, h + 0.042f, sg * 0.088f + 0.002f), 63); }
      O = o; mb_append_tf(O, &t, m4_mul(m4_translate(x, y, z), m4_roty(u->yaw)));
      const KxrArm *A = &R->arm[u->ref]; if ((A->end ? R->edge[A->e].b : R->edge[A->e].a) >= 0 && (u->ref - R->node[A->end ? R->edge[A->e].b : R->edge[A->e].a].c0) % 2 == 0) names(u, y + 1.12f);
      break; }
    case U_STOP: mb_paint(0xFF5A5C5E, L_METAL); mb_cyl(O, v3(x, y, z), 0.026f, 0.022f, 1.42f, 6, 0); sign_uv(0, uv); mb_paint(0xFFFFFFFF, L_STREETS3); P_.flags = VF_ALPHATEST; plate(c, u->yaw, 0.21f, y + 1.06f, y + 1.48f, 0.03f, uv); mb_paint(0xFF6A6C70, L_STREETS3); P_.flags = VF_ALPHATEST; sign_uv(3, uv); plate(c, u->yaw + PI_F, 0.21f, y + 1.06f, y + 1.48f, -0.024f, uv); break;
    case U_LIMIT: mb_paint(0xFF5A5C5E, L_METAL); mb_cyl(O, v3(x, y, z), 0.026f, 0.022f, 1.36f, 6, 0); { static const u8 V[6] = {15, 20, 30, 35, 40, 50}; int k = 0; while (k < 5 && V[k] != u->sub) k++; uv[0] = 0.25f + (k % 3) * 0.25f / 3; uv[2] = uv[0] + 0.25f / 3; uv[1] = 0.75f + (k / 3) * 0.125f; uv[3] = uv[1] + 0.125f; } mb_paint(0xFFFFFFFF, L_STREETS3); plate(c, u->yaw, 0.15f, y + 0.94f, y + 1.38f, 0.03f, uv); mb_paint(0xFF8A8C90, L_METAL); uv[0] = uv[1] = 0; uv[2] = uv[3] = 1; plate(c, u->yaw + PI_F, 0.15f, y + 0.94f, y + 1.38f, -0.024f, uv); break;
    case U_PARKSIGN: mb_paint(0xFF3A3C40, L_METAL); mb_cyl(O, v3(x, y, z), 0.04f, 0.035f, 1.9f, 8, 0); sign_uv(2, uv); for (int f = 0; f < 2; f++) { mb_paint(0xFFFFFFFF, L_STREETS3); P_.emis = 0.35f; P_.flags = VF_NIGHT; plate(c, u->yaw + f * PI_F, 0.32f, y + 1.4f, y + 2.04f, 0.045f, uv); } break;
    case U_TROLEJ: { /* stalowy słup trakcyjny i linka do środka jezdni (sub: naprzeciw stoi drugi) */
      float h = kxr_half(&R->prof[R->edge[u->ref].prof]) + 0.26f, sx = sinf(u->yaw), sz = cosf(u->yaw), H = TW_WIRE + 0.42f; mb_paint(0xFF35403A, L_PAINT); mb_cyl(O, v3(x, y - 0.1f, z), 0.062f, 0.058f, 0.75f, 8, 0); mb_cyl(O, v3(x, y + 0.65f, z), 0.045f, 0.034f, H - 0.60f, 8, 2);
      mb_sphere(O, v3(x, y + H + 0.06f, z), 0.045f, 0.045f, 0.045f, 6); mb_paint(0xFF242624, L_PAINT); float r = u->sub ? h : h * 1.45f; mb_wire(O, v3(x, y + H - 0.05f, z), v3(x + sx * r, y + TW_WIRE + 0.10f, z + sz * r), 0.0065f);
      if (!u->sub) { mb_paint(0xFF35403A, L_PAINT); mb_beam(O, v3(x, y + H - 0.02f, z), v3(x + sx * r, y + TW_WIRE + 0.12f, z + sz * r), 0.018f); mb_wire(O, v3(x, y + H - 0.40f, z), v3(x + sx * h * 0.6f, y + TW_WIRE + 0.20f, z + sz * h * 0.6f), 0.010f); }
      break; }
    case U_POLER: { /* żeliwny pachołek cumowniczy; co drugi z obłożoną liną */
      mb_paint(0xFF2A2C2E, L_METAL); mb_cyl(O, v3(x, y - 0.02f, z), 0.17f, 0.15f, 0.06f, 12, 2); mb_cyl(O, v3(x, y + 0.04f, z), 0.10f, 0.085f, 0.20f, 12, 0); mb_sphere(O, v3(x, y + 0.27f, z), 0.135f, 0.055f, 0.135f, 12);
      if ((int)(x * 3 + z * 5) & 1) { mb_paint(0xFFB8A070, L_CLOTH); P_.uvs = 3; for (int q = 0; q < 3; q++) mb_cyl(O, v3(x, y + 0.05f + q * 0.045f, z), 0.128f, 0.128f, 0.04f, 12, 3); }
      break; }
    case U_NAME: mb_paint(0xFF2E4438, L_PAINT); mb_cyl(O, v3(x, y, z), 0.028f, 0.024f, 1.5f, 7, 0); names(u, y + 1.24f); break;
    case U_POLE: { float s = sinf(u->yaw), k = cosf(u->yaw); mb_paint(0xFF96795C, L_PLANKS); P_.uvs = 2; mb_cyl(O, v3(x, y - 0.2f, z), 0.075f, 0.055f, 4.4f, 6, 0); for (int q = 0; q < 2; q++) mb_beam(O, P(-0.55f, 3.95f - q * 0.42f, 0.04f), P(0.55f, 3.95f - q * 0.42f, 0.04f), 0.035f); mb_paint(0xFF9AB8A8, L_CHROME); for (int q = 0; q < 6; q++) mb_cyl(O, P((q % 3 - 1) * 0.42f, 3.98f - (q / 3) * 0.42f, 0.04f), 0.022f, 0.016f, 0.07f, 5, 1); break; }
    case U_CALL: {
      static MB t; if (!t.v) mb_init(&t); mb_reset(&t); MB *o = O; O = &t; const float C = 340 / 512.0f, D = 170 / 512.0f;
      if (u->sub == 2) { /* zegar na żeliwnej kolumnie: dwie tarcze, wskazówki dorysowuje ul_draw */
        mb_paint(0xFF26382F, L_PAINT); mb_cyl(O, v3(0, -0.02f, 0), 0.16f, 0.15f, 0.10f, 8, 2); mb_cyl(O, v3(0, 0.08f, 0), 0.115f, 0.085f, 0.42f, 8, 0); mb_cyl(O, v3(0, 0.50f, 0), 0.10f, 0.10f, 0.05f, 10, 3); mb_cyl(O, v3(0, 0.55f, 0), 0.058f, 0.045f, 1.16f, 10, 0); mb_cyl(O, v3(0, 1.71f, 0), 0.05f, 0.11f, 0.10f, 10, 0);
        mb_cyl_z(O, v3(0, 2.10f, 0), 0.315f, 0.20f, 24, 3); mb_paint(0xFFB89040, L_BRASS); for (int s = -1; s <= 1; s += 2) mb_arch_z(O, v3(0, 2.10f, s * 0.108f), 0.285f, 0.022f, 0.012f, 0, 6.2831853f, 24); mb_sphere(O, v3(0, 2.46f, 0), 0.045f, 0.06f, 0.045f, 8);
        mb_paint(0xFFFFFFFF, L_AFISZE); P_.emis = 0.22f; P_.flags = VF_NIGHT; for (int s = -1; s <= 1; s += 2) { V3 c = v3(0, 2.10f, s * 0.1035f); for (int i = 0; i < 20; i++) { float a = i * 0.31415927f, b = a + 0.31415927f, r = 0.275f, uc[2] = {C + D * 0.5f, 0.5f + D * 0.5f}, ua[2] = {uc[0] + sinf(a) * D * 0.485f, uc[1] - cosf(a) * D * 0.485f}, ub[2] = {uc[0] + sinf(b) * D * 0.485f, uc[1] - cosf(b) * D * 0.485f};
          V3 p = v3(c.x + s * sinf(a) * r, c.y + cosf(a) * r, c.z), q = v3(c.x + s * sinf(b) * r, c.y + cosf(b) * r, c.z); if (s > 0) mb_tri(O, c, q, p, uc, ub, ua); else mb_tri(O, c, p, q, uc, ua, ub); } } }
      else if (u->sub == 4) { mb_paint(0xFFD8D4C8, L_CONCRETE); mb_cyl(O, v3(0, -0.03f, 0), 0.17f, 0.15f, 0.33f, 10, 2); for (int i = 0; i < 5; i++) { mb_paint(i & 1 ? 0xFFD8D4C8 : 0xFF1E1E1E, L_PAINT); mb_cyl(O, v3(0, 0.30f + i * 0.13f, 0), 0.055f, 0.055f, 0.13f, 8, i == 4 ? 2 : 0); }
        mb_paint(0xFF1E1E1E, L_PAINT); mb_cyl(O, v3(0, 0.95f, 0), 0.07f, 0.085f, 0.05f, 8, 3); mb_paint(0xFFFFC860, L_WHITE); P_.emis = 0.85f; P_.flags = VF_NIGHT; mb_sphere(O, v3(0, 1.09f, 0), 0.10f, 0.105f, 0.10f, 9); }
      else if (u->sub == 3) { mb_paint(0xFF4A5238, L_PAINT); for (int i = 0; i < 4; i++) mb_box_faces(O, v3(i & 1 ? 0.10f : -0.14f, 0, i & 2 ? 0.08f : -0.12f), v3(i & 1 ? 0.14f : -0.10f, 0.12f, i & 2 ? 0.12f : -0.08f), 63 & ~12); mb_rbox(O, v3(-0.16f, 0.12f, -0.14f), v3(0.16f, 0.66f, 0.14f), 0.02f); mb_paint(0xFF3C442E, L_PAINT); mb_box(O, v3(-0.12f, 0.18f, 0.135f), v3(0.12f, 0.58f, 0.147f)); mb_paint(0xFF8A8478, L_METAL); mb_box(O, v3(0.07f, 0.36f, 0.147f), v3(0.095f, 0.41f, 0.155f)); }
      else { /* żeliwny postument ze skrzynką: czerwona straży, granatowa policji */
        uint32_t k0 = u->sub ? 0xFF1E2C40 : 0xFF6E211B, k1 = u->sub ? 0xFF182334 : 0xFF581A15; mb_paint(k1, L_PAINT); mb_cyl(O, v3(0, -0.02f, 0), 0.13f, 0.12f, 0.08f, 8, 2); mb_cyl(O, v3(0, 0.06f, 0), 0.075f, 0.05f, 0.62f, 8, 0); mb_cyl(O, v3(0, 0.66f, 0), 0.05f, 0.09f, 0.06f, 8, 0);
        mb_paint(k0, L_PAINT); mb_rbox(O, v3(-0.115f, 0.72f, -0.075f), v3(0.115f, 1.04f, 0.075f), 0.018f); mb_quad(O, v3(-0.13f, 1.035f, 0.09f), v3(0.13f, 1.035f, 0.09f), v3(0.0f, 1.13f, 0.09f), v3(0.0f, 1.13f, 0.09f), 0, 0, 1, 1); mb_quad(O, v3(0.13f, 1.035f, -0.09f), v3(-0.13f, 1.035f, -0.09f), v3(0.0f, 1.13f, -0.09f), v3(0.0f, 1.13f, -0.09f), 0, 0, 1, 1); mb_quad_world(O, v3(-0.13f, 1.035f, -0.09f), v3(-0.13f, 1.035f, 0.09f), v3(0, 1.13f, 0.09f), v3(0, 1.13f, -0.09f)); mb_quad_world(O, v3(0.13f, 1.035f, 0.09f), v3(0.13f, 1.035f, -0.09f), v3(0, 1.13f, -0.09f), v3(0, 1.13f, 0.09f));
        float v0 = (426 + u->sub * 43) / 512.0f; mb_paint(0xFFFFFFFF, L_AFISZE); mb_quad(O, v3(-0.098f, 0.93f, 0.0765f), v3(0.098f, 0.93f, 0.0765f), v3(0.098f, 0.98f, 0.0765f), v3(-0.098f, 0.98f, 0.0765f), C, v0, C + D, v0 + 43 / 512.0f); mb_paint(0xFFC8C0B0, L_METAL); mb_box(O, v3(-0.05f, 0.80f, 0.075f), v3(0.05f, 0.87f, 0.083f)); mb_paint(0xFF1A1A1A, L_METAL); mb_box(O, v3(-0.008f, 0.79f, 0.083f), v3(0.008f, 0.85f, 0.094f));
        mb_paint(k1, L_PAINT); mb_cyl(O, v3(0, 1.10f, 0), 0.012f, 0.012f, 0.14f, 6, 0); mb_paint(u->sub ? 0xFF80A8E8 : 0xFFE85030, L_WHITE); P_.emis = 0.6f; P_.flags = VF_NIGHT; mb_sphere(O, v3(0, 1.28f, 0), 0.045f, 0.05f, 0.045f, 8); }
      O = o; mb_append_tf(O, &t, m4_mul(m4_translate(x, y, z), m4_roty(u->yaw))); break; }
    default: break;
  }
#undef P
}
static void wires(const UIt *u, int lev) { /* druty do następnego słupa (dopisany zaraz po tym) */
  const UIt *v = u + 1; if (!u->sub || v >= it + nit || v->kind != U_POLE || v->ref != u->ref) return;
  float L = hypotf(v->x - u->x, v->z - u->z), sag = L * 0.022f; int n = lev ? 2 : 6; if (L > 40) return; mb_paint(0xFF1C1C1E, L_METAL);
  for (int w = 0; w < (lev ? 2 : 6); w++) { float o = lev ? (w ? 0.42f : -0.42f) : (w % 3 - 1) * 0.42f, h = 4.05f - (lev ? 0 : w / 3) * 0.42f; V3 a = v3(u->x + cosf(u->yaw) * o, u->y + h, u->z - sinf(u->yaw) * o), b = v3(v->x + cosf(v->yaw) * o, v->y + h, v->z - sinf(v->yaw) * o), p = a;
    for (int k = 1; k <= n; k++) { float t = (float)k / n; V3 q = v3lerp(a, b, t); q.y -= sag * 4 * t * (1 - t); mb_wire(O, p, q, 0.007f); p = q; } }
}
/* przyłącza: od słupa w alejce do najbliższych domów po obu stronach, z izolatorem na murze */
static void przylacza(const UIt *u, int lev) {
  int bi[3] = {-1, -1, -1}; float bd[3] = {13, 13, 13}; int cx = (int)(u->x / 16), cz = (int)(u->z / 16);
  for (int j = cz - 1; j <= cz + 1; j++) for (int i = cx - 1; i <= cx + 1; i++) { if (i < 0 || j < 0 || i >= Mi->bcw || j >= Mi->bcw) continue;
    for (int b = Mi->bcell[j * Mi->bcw + i]; b >= 0; b = Mi->bnext[b]) { const CBld *B = &G->b[b]; float s = sinf(B->yaw), c = cosf(B->yaw), dx = u->x - B->cx, dz = u->z - B->cz, lx = fabsf(dx * c - dz * s) - B->fw * 0.5f, lz = fabsf(dx * s + dz * c) - B->fd * 0.5f, d = hypotf(fmaxf(lx, 0), fmaxf(lz, 0)); if (d < 0.8f || B->style == BS_GAS) continue;
      for (int k = 0; k < 3; k++) if (d < bd[k]) { for (int q = 2; q > k; q--) { bd[q] = bd[q - 1]; bi[q] = bi[q - 1]; } bd[k] = d; bi[k] = b; break; } } }
  for (int k = 0; k < 3; k++) { if (bi[k] < 0) continue; const CBld *B = &G->b[bi[k]]; float s = sinf(B->yaw), c = cosf(B->yaw), dx = u->x - B->cx, dz = u->z - B->cz, lx = dx * c - dz * s, lz = dx * s + dz * c, W = B->fw * 0.5f, D = B->fd * 0.5f, px = fminf(fmaxf(lx + (k - 1) * 0.5f, -W + 0.35f), W - 0.35f), pz = fminf(fmaxf(lz, -D), D); if (fabsf(lz) < D) { px = lx > 0 ? W : -W; pz = fminf(fmaxf(lz, -D + 0.35f), D - 0.35f); }
    float h = fminf(bld_height(B) - 0.35f, 3.35f); if (h < 1.6f) continue; V3 a = v3(u->x + cosf(u->yaw) * (k - 1) * 0.42f, u->y + 3.63f, u->z - sinf(u->yaw) * (k - 1) * 0.42f), b = v3(B->cx + px * c + pz * s, B->y + h, B->cz - px * s + pz * c), p = a; float L = hypotf(b.x - a.x, b.z - a.z), g = 0.05f / (L + 0.01f); int n = lev ? 2 : 5;
    b.x += (a.x - b.x) * g; b.z += (a.z - b.z) * g; mb_paint(0xFF1C1C1E, L_METAL); for (int i = 1; i <= n; i++) { float t = (float)i / n; V3 q = v3lerp(a, b, t); q.y -= L * 0.03f * 4 * t * (1 - t); mb_wire(O, p, q, 0.006f); p = q; }
    if (!lev) { mb_paint(0xFFD8D4C8, L_WHITE); mb_sphere(O, b, 0.028f, 0.034f, 0.028f, 6); mb_paint(0xFF3A3A3C, L_PAINT); mb_beam(O, b, v3(B->cx + px * c + pz * s, b.y, B->cz - px * s + pz * c), 0.010f); mb_beam(O, v3(b.x, b.y - 0.03f, b.z), v3(b.x, b.y - 0.55f, b.z), 0.006f); } }
}
void ul_build(float x0, float z0, float x1, float z1, int lev) {
  for (int cz = (int)(z0 / 16); cz < (int)(z1 / 16 + 0.99f) && cz < icw; cz++) for (int cx = (int)(x0 / 16); cx < (int)(x1 / 16 + 0.99f) && cx < icw; cx++) for (int i = icell[cz * icw + cx]; i >= 0; i = it[i].next) {
    const UIt *u = &it[i]; int gone = lev < 2 && BRK[u->kind] >= 0 && brk_gone(u->x, u->z);
    if (u->kind == U_LAMP) {
      if (gone) continue;
      if (!lev) { if (g_render) model_add(O, MD_LAMP, u->x, u->y, u->z, u->yaw, 1, 0); }
      else if (g_render && lev == 1) { mb_paint(0xFF2E3A34, L_PAINT); mb_cyl(O, v3(u->x, u->y, u->z), 0.05f, 0.035f, 1.9f, 4, 0); mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1; P_.flags = VF_NIGHT; mb_sphere(O, v3(u->x, u->y + 2.05f, u->z), 0.13f, 0.15f, 0.13f, 5); }
      else if (g_render && u->sub) { mb_paint(0xFFFFE0A0, L_WHITE); P_.emis = 1; P_.flags = VF_NIGHT; for (int k = 0; k < 2; k++) { float a = k * 1.57f + 0.4f, r = 0.2f; V3 d = v3(cosf(a) * r, 0, sinf(a) * r); for (int q = -1; q <= 1; q += 2) { V3 p0 = v3(u->x - d.x * q, u->y + 1.9f, u->z - d.z * q), p1 = v3(u->x + d.x * q, u->y + 1.9f, u->z + d.z * q), q1 = p1, q0 = p0; q0.y += 0.34f; q1.y += 0.34f; mb_quad(O, p0, p1, q1, q0, 0, 0, 1, 1); } } }
      continue;
    }
    if (u->kind == U_TREE) { if (!g_render || lev > 1) continue; if (!lev && u->sub == 2) { float s = sinf(u->yaw), k = cosf(u->yaw); mb_paint(0xFF6A5A48, L_DIRT); P_.uvs = 0.5f; V3 q[4]; for (int j = 0; j < 4; j++) { float a = (j == 1 || j == 2 ? 0.36f : -0.36f), b = j < 2 ? 0.36f : -0.36f; q[j] = v3(u->x + a * k + b * s, u->y + 0.012f, u->z - a * s + b * k); } mb_quad_world(O, q[0], q[1], q[2], q[3]); }
      tree_add(u->x, u->y - 0.02f, u->z, u->sub == 2 ? 2 : 0, lev, (uint32_t)(unsigned short)u->ref * 2654435761u); if (!lev) gr_leaves(u->x, u->z, 1.9f, 26, (uint32_t)u->ref * 7919u + 5); continue; }
    if (u->kind == U_TRASH) { if (!lev) add_dyn(MD_TRASH, u->x, u->y, u->z, u->yaw, 1, v3(0.14f, 0.18f, 0.14f), 12); continue; }
    if (!g_render) continue;
    if (u->kind == U_POLE) { if (!gone && lev < 2) { if (lev) { mb_paint(0xFF96795C, L_PLANKS); mb_cyl(O, v3(u->x, u->y, u->z), 0.07f, 0.055f, 4.2f, 4, 0); } else item_geom(u, u->x, u->y, u->z); } if (lev < 2) { wires(u, lev); if (!gone) przylacza(u, lev); } continue; }
    if (u->kind == U_TROLEJ && lev == 1) { mb_paint(0xFF35403A, L_PAINT); mb_cyl(O, v3(u->x, u->y, u->z), 0.055f, 0.036f, TW_WIRE + 0.42f, 4, 0); continue; }
    if (gone || lev) continue;
    if (u->kind == U_HYDRANT) model_add(O, MD_HYDRANT, u->x, u->y, u->z, u->yaw, 1, 0);
    else if (u->kind == U_MAILBOX) model_add(O, MD_MAILBOX, u->x, u->y, u->z, u->yaw, 1, 0);
    else if (u->kind == U_BENCH) model_add(O, MD_BENCH, u->x, u->y, u->z, u->yaw, 1, 0);
    else if (u->kind == U_KIOSK) model_add(O, MD_NEWSSTAND, u->x, u->y, u->z, u->yaw, 1, 0);
    else item_geom(u, u->x, u->y, u->z);
  }
  if (!g_render) return;
  if (lev < 2) for (int i = 0; i < Mi->npark; i++) { const MPark *p = &Mi->park[i]; if (p->x >= x0 && p->x < x1 && p->z >= z0 && p->z < z1) park_build(i, lev); }
}
/* latarnie całego miasta dla siatki świateł; przewrócone nie świecą */
int ul_lamps(RLamp *o, int max) {
  int n = 0; for (int i = 0; i < nit && n < max; i++) if (it[i].kind == U_LAMP && !brk_gone(it[i].x, it[i].z)) o[n++] = (RLamp){v3(it[i].x, it[i].y + 2.05f, it[i].z), 14.0f, 12.4f, 8.9f, 4.9f, v3(0, -1, 0), -0.80f, 175.0f};
  if (n >= max) { static int raz; if (!raz++) fprintf(stderr, "ulica: latarni jest więcej niż miejsca na liście świateł (%d)\n", max); }
  return n;
}
void ul_yard(int i, int lev) { if (g_render && lev < 2) yard(i, lev, NULL); }
void ul_post_mesh(float x, float z) { /* zerwany słup jako osobna siatka: te same współrzędne, co w kwartale */
  int c = CLAMP((int)(z / 16), 0, icw - 1) * icw + CLAMP((int)(x / 16), 0, icw - 1);
  for (int i = icell[c]; i >= 0; i = it[i].next) if (fabsf(it[i].x - x) + fabsf(it[i].z - z) < 0.02f) { item_geom(&it[i], x, 0.06f, z); return; }
}
/* wskazówki zegara ulicznego: ta sama godzina, co w grze */
static void zegar(const UIt *u) {
  static GMesh w[2]; static int ok; if (!ok) { ok = 1; MB b; mb_init(&b); for (int k = 0; k < 2; k++) { mb_reset(&b); mb_paint(0xFF14120F, L_PAINT); float h = k ? 0.235f : 0.155f, r = k ? 0.008f : 0.012f; mb_box(&b, v3(-r, -0.04f, 0), v3(r, h, 0.004f)); w[k] = gm_upload(&b); } mb_free(&b); }
  float m = (float)(H.clock % 60), h = (float)(H.clock % 720) / 60; for (int s = 0; s < 2; s++) for (int k = 0; k < 2; k++) { float a = (k ? m / 60 : h / 12) * 6.2831853f; M4 t = m4_mul(m4_mul(m4_translate(u->x, u->y + 2.10f, u->z), m4_roty(u->yaw + s * PI_F)), m4_mul(m4_translate(0, 0, 0.106f + k * 0.005f), m4_rotz(-a))); r_draw(&w[k], &t, 0); }
}
/* świecące soczewki sygnalizatorów wokół kamery */
void ul_draw(void) {
  V3 c = g_camPos; static const float C3[3][3] = {{1.4f, 0.12f, 0.06f}, {1.3f, 0.8f, 0.1f}, {0.15f, 1.2f, 0.45f}};
  int x0 = (int)((c.x - 64) / 16), x1 = (int)((c.x + 64) / 16), z0 = (int)((c.z - 64) / 16), z1 = (int)((c.z + 64) / 16);
  for (int cz = z0 < 0 ? 0 : z0; cz <= z1 && cz < icw; cz++) for (int cx = x0 < 0 ? 0 : x0; cx <= x1 && cx < icw; cx++) for (int i = icell[cz * icw + cx]; i >= 0; i = it[i].next) {
    const UIt *u = &it[i]; if (u->kind == U_CALL && u->sub == 2 && fabsf(u->x - c.x) + fabsf(u->z - c.z) < 34 && r_visible_sphere(u->x, u->y + 2.1f, u->z, 0.4f)) { zegar(u); continue; } if (u->kind != U_SIGNAL) continue; float dx = u->x - c.x, dz = u->z - c.z; if (dx * dx + dz * dz > 64 * 64 || !r_visible_sphere(u->x, u->y + 1.6f, u->z, 0.6f) || brk_gone(u->x, u->z)) continue;
    const KxrArm *A = &R->arm[u->ref]; int st = mi_light(A->end ? R->edge[A->e].b : R->edge[A->e].a, grp[u->ref]); float h = u->y + 1.56f + (st == 0 ? 0.26f : st == 1 ? 0.13f : 0), s = sinf(u->yaw), k = cosf(u->yaw), f = dx * s + dz * k < 0 ? 0.10f : -0.10f;
    r_glow(u->x + s * f, h, u->z + k * f, 0.14f, C3[st][0], C3[st][1], C3[st][2]);
  }
}
/* podjazdy: auto domowników; zwraca 0, gdy i-ty dom nie ma podjazdu */
int mi_driveway(int i, float *x, float *z, float *ang, uint32_t *h) { if (i >= G->nb || !lot || !lot[i].drive) return 0; const CBld *b = &G->b[i]; V3 p = loc(b, drive_x(b, &lot[i]), b->fd * 0.5f + fminf(lot[i].front - 1.6f, 0.2f)); *x = p.x; *z = p.z; *ang = b->yaw - PI_F / 2 + (H32(i, 5, 1) & 1 ? PI_F : 0); *h = H32(b->seed, i, 33); return 1; }
