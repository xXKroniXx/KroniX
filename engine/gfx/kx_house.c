/* KroniX Engine — piętro domu: pokoje, otwory, siatka, kolizje, światło, rozstawianie mebli (opis w kx_house.h). */
#include "kx_house.h"
#include <string.h>
#include <stdlib.h>

#define FMIN(a, b) ((a) < (b) ? (a) : (b))
#define FMAX(a, b) ((a) > (b) ? (a) : (b))
#ifndef CLAMP
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#endif
static unsigned hsh(unsigned a, unsigned b) { a ^= b * 0x9E3779B9u; a ^= a >> 15; a *= 0x2C1B3C6Du; a ^= a >> 12; a *= 0x297A2D39u; return a ^ a >> 15; }

/* ---------------------------------------------------------------- plan */
void kxho_begin(KxhoPlan *P, float x0, float z0, float x1, float z1, float y, float h) {
  P->x0 = x0; P->z0 = z0; P->x1 = x1; P->z1 = z1; P->y = y; P->h = h; P->t = 0.08f; P->slab = 0.12f; P->nr = P->no = P->nb = P->nl = P->nv = 0;
}
int kxho_room(KxhoPlan *P, float x0, float z0, float x1, float z1, int type) {
  if (P->nr >= KXHO_NROOM || x1 - x0 < 0.2f || z1 - z0 < 0.2f) return -1;
  P->r[P->nr] = (KxhoRoom){x0, z0, x1, z1, type, 0, P->h}; return P->nr++;
}
int kxho_open_at(KxhoPlan *P, int side, float edge, float a, float b, float y0, float y1, int kind, float dep) {
  if (P->no >= KXHO_NHOLE) return -1;
  float lo = side < 2 ? P->x0 : P->z0, hi = side < 2 ? P->x1 : P->z1; if (a < lo + 0.03f) a = lo + 0.03f; if (b > hi - 0.03f) b = hi - 0.03f; if (b - a < 0.08f) return -1;
  y0 = FMAX(y0, P->y); y1 = FMIN(y1, P->y + P->h - 0.02f); if (y1 - y0 < 0.1f) return -1;
  P->o[P->no] = (KxhoHole){-1, -1, side, kind, P->no, edge, a, b, y0, y1, dep, 0}; return P->no++;
}
int kxho_open(KxhoPlan *P, int side, float a, float b, float y0, float y1, int kind, float dep) { return kxho_open_at(P, side, side == KXHO_BACK ? P->z0 : side == KXHO_FRONT ? P->z1 : side == KXHO_LEFT ? P->x0 : P->x1, a, b, y0, y1, kind, dep); }
void kxho_clear(const KxhoPlan *P, int i, float *x0, float *z0, float *x1, float *z1) {
  const KxhoRoom *r = &P->r[i]; const float t = P->t * 0.5f, e = 0.01f;
  *x0 = r->x0 + (r->x0 > P->x0 + e ? t : 0); *z0 = r->z0 + (r->z0 > P->z0 + e ? t : 0); *x1 = r->x1 - (r->x1 < P->x1 - e ? t : 0); *z1 = r->z1 - (r->z1 < P->z1 - e ? t : 0);
}
static float side_p(const KxhoRoom *r, int s) { return s == KXHO_BACK ? r->z0 : s == KXHO_FRONT ? r->z1 : s == KXHO_LEFT ? r->x0 : r->x1; }
void kxho_assign(KxhoPlan *P) { /* otwór na granicy dwóch pokoi dzieli się na dwa */
  int n = P->no;
  for (int k = 0; k < n; k++) {
    if (P->o[k].r0 >= 0) continue;
    KxhoHole h = P->o[k]; int first = 1;
    for (int i = 0; i < P->nr; i++) {
      const KxhoRoom *r = &P->r[i]; if (fabsf(side_p(r, h.side) - h.p) > 0.02f || h.y0 > P->y + r->h - 0.10f) continue; /* okno nad sufitem niższego pokoju zostaje malowane, inaczej widać przez nie niebo */
      float x0, z0, x1, z1; kxho_clear(P, i, &x0, &z0, &x1, &z1); float a = FMAX(h.a, (h.side < 2 ? x0 : z0) + 0.02f), b = FMIN(h.b, (h.side < 2 ? x1 : z1) - 0.02f); if (b - a < 0.08f) continue;
      if (first) { P->o[k].r0 = i; P->o[k].a = a; P->o[k].b = b; first = 0; }
      else if (P->no < KXHO_NHOLE) { P->o[P->no] = h; P->o[P->no].r0 = i; P->o[P->no].a = a; P->o[P->no].b = b; P->o[P->no].id = P->no; P->no++; }
    }
    if (first) P->o[k].kind = KXHO_BLIND;
  }
  /* przed drzwiami zostaje wolne miejsce */
  for (int k = 0; k < P->no; k++) {
    const KxhoHole *o = &P->o[k]; if (o->r0 < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH && o->kind != KXHO_GATE)) continue;
    for (int e = 0; e < 2; e++) {
      int ri = e ? o->r1 : o->r0, sd = e ? o->side ^ 1 : o->side; if (ri < 0) continue;
      float D = (o->kind == KXHO_ARCH ? 0.40f : o->kind == KXHO_GATE ? 1.2f : 0.52f) + (o->r1 < 0 && o->dep < 0 ? -o->dep : 0), a = o->a - 0.02f, b = o->b + 0.02f, p = o->p;
      if (sd == KXHO_BACK) kxho_block(P, ri, a, p, b, p + D, 9, 1); else if (sd == KXHO_FRONT) kxho_block(P, ri, a, p - D, b, p, 9, 1); else if (sd == KXHO_LEFT) kxho_block(P, ri, p, a, p + D, b, 9, 1); else kxho_block(P, ri, p - D, a, p, b, 9, 1);
    }
  }
}
static int cut_ok(const KxhoPlan *P, int alongZ, float v) { /* czy ścianka w tym miejscu nie dojdzie do fasady w środku okna */
  const float m = P->t * 0.5f + 0.07f; for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->r1 >= 0 || o->kind == KXHO_BLIND || (o->side < 2) != alongZ) continue; if (v > o->a - m && v < o->b + m) return 0; } return 1;
}
float kxho_cut(const KxhoPlan *P, int alongZ, float want, float lo, float hi) {
  float best = want < lo ? lo : want > hi ? hi : want, bd = 1e9f;
  for (int k = 0; k <= 80; k++) { float v = lo + (hi - lo) * k / 80.0f, d = fabsf(v - want); if (d < bd && cut_ok(P, alongZ, v)) { bd = d; best = v; } }
  return best;
}
/* linia ściany (alongZ: x = c) to wszystkie pokoje stykające się krawędzią c, spięte wzdłuż ściany; ręka w rękę przesuwają się o tyle samo */
static float *kr_(KxhoRoom *r, int alongZ, int hi) { return alongZ ? hi ? &r->x1 : &r->x0 : hi ? &r->z1 : &r->z0; }
static int w_oknie(const KxhoPlan *P, const signed char *kl, int alongZ, float c, float m) { /* czy linia złożona z pokoi kl dochodzi do fasady w oknie (m: zapas od szyby) */
  for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->r1 >= 0 || o->kind == KXHO_BLIND || (o->side < 2) != alongZ || c <= o->a - m || c >= o->b + m) continue; for (int r = 0; r < P->nr; r++) if (kl[r] && fabsf(side_p(&P->r[r], o->side) - o->p) < 0.02f && o->y0 < P->y + P->r[r].h - 0.10f) return 1; } return 0;
}
static int przesun(KxhoPlan *P, const signed char *kl, int alongZ, float c, float d) { /* na próbę: 1 = da się i zrobione */
  KxhoRoom R0[KXHO_NROOM]; KxhoHole O0[KXHO_NHOLE]; memcpy(R0, P->r, sizeof *R0 * (size_t)P->nr); memcpy(O0, P->o, sizeof *O0 * (size_t)P->no); int ok = 1; const float e = P->t * 0.5f + 0.045f;
  for (int r = 0; r < P->nr && ok; r++) if (kl[r]) { float *a = kr_(&P->r[r], alongZ, kl[r] == 1), *b = kr_(&P->r[r], alongZ, kl[r] != 1), w0 = fabsf(*a - *b); *a = c + d; float w = kl[r] == 1 ? *a - *b : *b - *a; if (w < FMIN(w0 - 0.001f, 1.35f)) ok = 0; }
  for (int k = 0; k < P->no && ok; k++) { KxhoHole *o = &P->o[k]; if (o->r1 < 0 || o->r0 < 0 || (!kl[o->r0] && !kl[o->r1])) continue; if ((o->side >= 2) == alongZ) { if (kl[o->r0] && kl[o->r1] && fabsf(o->p - c) < 0.01f) o->p = c + d; continue; } /* przejście w ścianie poprzecznej: musi zmieścić się we wspólnym odcinku */
    float lo = FMAX(*kr_(&P->r[o->r0], alongZ, 0), *kr_(&P->r[o->r1], alongZ, 0)) + e, hi = FMIN(*kr_(&P->r[o->r0], alongZ, 1), *kr_(&P->r[o->r1], alongZ, 1)) - e, w = o->b - o->a; if (hi - lo < w - 0.002f) { ok = 0; break; } if (o->a < lo) { o->a = lo; o->b = lo + w; } else if (o->b > hi) { o->b = hi; o->a = hi - w; } }
  if (!ok) { memcpy(P->r, R0, sizeof *R0 * (size_t)P->nr); memcpy(P->o, O0, sizeof *O0 * (size_t)P->no); } return ok;
}
int kxho_unsplit(KxhoPlan *P, const unsigned char *stale) {
  int n = 0; for (int alongZ = 1; alongZ >= 0; alongZ--) for (int r = 0; r < P->nr; r++) for (int s = 0; s < 2; s++) {
    const float c = *kr_(&P->r[r], alongZ, s); signed char kl[KXHO_NROOM] = {0}; kl[r] = s ? 1 : -1; const float zap = P->t * 0.5f + 0.03f; if (!w_oknie(P, kl, alongZ, c, zap)) continue;
    int zm = 1, ok = 1; while (zm) { zm = 0; for (int i = 0; i < P->nr; i++) if (!kl[i]) { int h = fabsf(*kr_(&P->r[i], alongZ, 1) - c) < 0.004f ? 1 : fabsf(*kr_(&P->r[i], alongZ, 0) - c) < 0.004f ? -1 : 0; if (!h) continue; for (int j = 0; j < P->nr; j++) if (kl[j] == -h && FMIN(*kr_(&P->r[i], !alongZ, 1), *kr_(&P->r[j], !alongZ, 1)) - FMAX(*kr_(&P->r[i], !alongZ, 0), *kr_(&P->r[j], !alongZ, 0)) > 0.02f) { kl[i] = (signed char)h; zm = 1; break; } } }
    float L[2] = {0, 0}; for (int i = 0; i < P->nr; i++) if (kl[i]) { L[kl[i] > 0] += *kr_(&P->r[i], !alongZ, 1) - *kr_(&P->r[i], !alongZ, 0); if (stale && stale[i]) ok = 0; } if (fabsf(L[0] - L[1]) > 0.03f) ok = 0; /* po obu stronach musi stać tyle samo ściany: inaczej to mur zewnętrzny */
    for (int i = 0; i < P->nb && ok; i++) if (P->b[i].room >= 0 && P->b[i].room < P->nr && kl[P->b[i].room]) ok = 0; if (!ok) continue;
    int gotowe = 0; for (int pr = 0; pr < 2 && !gotowe; pr++) { /* najpierw całą grubością w filar; gdy filary są węższe od ścianki, chociaż jej osią */
      const float m = pr ? 0 : zap; if (pr && !w_oknie(P, kl, alongZ, c, 0)) break;
      for (int k = 1; k <= 140 && !gotowe; k++) { float d = 0.01f * (float)k; for (int z = 0; z < 2 && !gotowe; z++, d = -d) if (!w_oknie(P, kl, alongZ, c + d, m) && przesun(P, kl, alongZ, c, d)) gotowe = 1; } } n += gotowe;
  }
  return n;
}
int kxho_split(KxhoPlan *P, int r, int alongZ, float want, float lo, float hi) { /* ścianka omija okna, drzwi i rzeczy już ustawione w tym pokoju; przejścia po drugiej stronie dostają nowy pokój */
  if (r < 0 || r >= P->nr || P->nr >= KXHO_NROOM || hi < lo) return -1; KxhoRoom *R = &P->r[r]; const float m = P->t * 0.5f + 0.07f; float best = 0, bd = 1e9f;
  for (int k = 0; k <= 60; k++) { float v = lo + (hi - lo) * k / 60.0f, d = fabsf(v - want); int ok = d < bd;
    for (int i = 0; i < P->no && ok; i++) { const KxhoHole *o = &P->o[i]; if (o->kind == KXHO_BLIND || (o->side < 2) != alongZ || (o->r0 >= 0 && o->r0 != r && o->r1 != r)) continue; if (o->r0 < 0) { float p = o->p; if (alongZ ? p < R->z0 - 0.02f || p > R->z1 + 0.02f : p < R->x0 - 0.02f || p > R->x1 + 0.02f) continue; } if (v > o->a - m && v < o->b + m) ok = 0; }
    for (int i = 0; i < P->nb && ok; i++) { const KxhoBox *b = &P->b[i]; if (b->room == r && v > (alongZ ? b->x0 : b->z0) - m && v < (alongZ ? b->x1 : b->z1) + m) ok = 0; }
    for (int i = 0; i < P->nv && ok; i++) if (P->v[i].x1 > R->x0 && P->v[i].x0 < R->x1 && P->v[i].z1 > R->z0 && P->v[i].z0 < R->z1 && v > (alongZ ? P->v[i].x0 : P->v[i].z0) - m && v < (alongZ ? P->v[i].x1 : P->v[i].z1) + m) ok = 0;
    if (ok) { bd = d; best = v; } }
  if (bd > 1e8f) return -1; int n = P->nr++; P->r[n] = *R; if (alongZ) P->r[n].x0 = R->x1 = best; else P->r[n].z0 = R->z1 = best;
  for (int i = 0; i < P->no; i++) { KxhoHole *o = &P->o[i]; if (o->r0 != r && o->r1 != r) continue; int dalej = (o->side < 2) == alongZ ? (o->a + o->b) * 0.5f > best : o->p > best; if (!dalej) continue; if (o->r0 == r) o->r0 = n; if (o->r1 == r) o->r1 = n; }
  for (int i = 0; i < P->nb; i++) if (P->b[i].room == r && (alongZ ? P->b[i].x0 + P->b[i].x1 : P->b[i].z0 + P->b[i].z1) * 0.5f > best) P->b[i].room = n;
  return n;
}
int kxho_door(KxhoPlan *P, int i, int j, float at, float w, float h, int kind) {
  if (i < 0 || j < 0 || P->no >= KXHO_NHOLE) return -1;
  const KxhoRoom *a = &P->r[i], *b = &P->r[j];
  for (int s = 0; s < 4; s++) {
    if (fabsf(side_p(a, s) - side_p(b, s ^ 1)) > 0.02f) continue;
    float u0 = s < 2 ? FMAX(a->x0, b->x0) : FMAX(a->z0, b->z0), u1 = s < 2 ? FMIN(a->x1, b->x1) : FMIN(a->z1, b->z1), e = P->t * 0.5f + 0.05f; if (u1 - u0 < 0.35f) continue;
    float W = FMIN(w, u1 - u0 - 2 * e); if (W < 0.24f) continue;
    float c = u0 + e + W * 0.5f + (u1 - u0 - 2 * e - W) * (at < 0 ? 0 : at > 1 ? 1 : at);
    P->o[P->no] = (KxhoHole){i, j, s, kind, P->no, side_p(a, s), c - W * 0.5f, c + W * 0.5f, P->y, P->y + FMIN(h, P->h - 0.03f), P->t * 0.5f, P->t}; return P->no++;
  }
  return -1;
}
int kxho_pane(KxhoPlan *P, int i, int j, float at, float w, float y0, float y1, int kind) {
  int k = kxho_door(P, i, j, at, w, y1, kind); if (k >= 0) { P->o[k].y0 = P->y + y0; P->o[k].y1 = P->y + FMIN(y1, FMIN(P->r[i].h > 0 ? P->r[i].h : P->h, P->r[j].h > 0 ? P->r[j].h : P->h) - 0.03f); } return k;
}
void kxho_void(KxhoPlan *P, float x0, float z0, float x1, float z1, int f, int c) { if (P->nv < KXHO_NVOID) { P->v[P->nv].x0 = x0; P->v[P->nv].z0 = z0; P->v[P->nv].x1 = x1; P->v[P->nv].z1 = z1; P->v[P->nv].floor = f; P->v[P->nv].ceil = c; P->nv++; } }
void kxho_lamp(KxhoPlan *P, int room, float x, float y, float z, float r, float g, float b) { if (P->nl < KXHO_NLAMP) P->l[P->nl++] = (KxhoLamp){x, y, z, r, g, b, room}; }
int kxho_at(const KxhoPlan *P, float x, float z) { for (int i = 0; i < P->nr; i++) if (x >= P->r[i].x0 && x <= P->r[i].x1 && z >= P->r[i].z0 && z <= P->r[i].z1) return i; return -1; }

/* ---------------------------------------------------------------- co widać: wzrok idzie przez okna i drzwi, za każdym otworem coraz węższym klinem */
typedef struct { const KxhoPlan *P; const unsigned char *shut; unsigned char *vis; float x, z; int n, praca; } Wid;
static void widz(Wid *w, int room, const float *R, const float *L, int skad, int gl) { /* R, L: prawa i lewa krawędź klina (NULL = cały widok) */
  const KxhoPlan *P = w->P; if (!w->vis[room]) { w->vis[room] = 1; w->n++; } if (gl > 9 || ++w->praca > 600) return;
  for (int i = 0; i < P->no; i++) {
    const KxhoHole *o = &P->o[i]; if (i == skad || o->r1 < 0 || (o->r0 != room && o->r1 != room) || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH && o->kind != KXHO_GATE && o->kind != KXHO_WIN && o->kind != KXHO_SHOP && o->kind != KXHO_FROST) || (w->shut && w->shut[i])) continue;
    int dal = o->r0 == room ? o->r1 : o->r0, wzdluzX = o->side < 2; float e = (wzdluzX ? w->z : w->x) - o->p, u = wzdluzX ? w->x : w->z, strona = (o->side & 1 ? -1.0f : 1.0f) * (o->r0 == room ? 1.0f : -1.0f); /* po której stronie ściany leży pokój, z którego patrzymy */
    if (e * strona < -0.12f) continue; if (fabsf(e) < 0.16f && u > o->a - 0.2f && u < o->b + 0.2f) { widz(w, dal, NULL, NULL, i, gl + 1); continue; }
    float A[2], B[2]; if (wzdluzX) { A[0] = o->a - 0.03f - w->x; B[0] = o->b + 0.03f - w->x; A[1] = B[1] = o->p - w->z; } else { A[1] = o->a - 0.03f - w->z; B[1] = o->b + 0.03f - w->z; A[0] = B[0] = o->p - w->x; }
    float r[2] = {A[0], A[1]}, l[2] = {B[0], B[1]}; if (r[0] * l[1] - r[1] * l[0] < 0) { r[0] = B[0]; r[1] = B[1]; l[0] = A[0]; l[1] = A[1]; }
    if (R) { if (R[0] * l[1] - R[1] * l[0] <= 0 || r[0] * L[1] - r[1] * L[0] <= 0) continue; if (R[0] * r[1] - R[1] * r[0] < 0) { r[0] = R[0]; r[1] = R[1]; } if (l[0] * L[1] - l[1] * L[0] < 0) { l[0] = L[0]; l[1] = L[1]; } }
    widz(w, dal, r, l, i, gl + 1);
  }
}
int kxho_visible(const KxhoPlan *P, float x, float z, int same, const unsigned char *shut, unsigned char *vis) {
  Wid w = {P, shut, vis, x, z, 0, 0}; memset(vis, 0, (size_t)P->nr); const float e = 0.16f; int w_srodku = 0;
  if (!same) for (int i = 0; i < P->nv; i++) for (int r = 0; r < P->nr; r++) { if (P->v[i].x1 > P->r[r].x0 && P->v[i].x0 < P->r[r].x1 && P->v[i].z1 > P->r[r].z0 && P->v[i].z0 < P->r[r].z1) widz(&w, r, NULL, NULL, -1, 0); }
  else {
    for (int r = 0; r < P->nr; r++) if (x > P->r[r].x0 - e && x < P->r[r].x1 + e && z > P->r[r].z0 - e && z < P->r[r].z1 + e) { w_srodku = 1; widz(&w, r, NULL, NULL, -1, 0); }
    if (!w_srodku || kxho_at(P, x, z) < 0) for (int i = 0; i < P->no; i++) { /* z dworu, także tuż przy murze: przez otwory w ścianach zwróconych do patrzącego */
      const KxhoHole *o = &P->o[i]; if (o->r1 >= 0 || o->r0 < 0 || o->kind == KXHO_BLIND || o->kind == KXHO_FROST || (shut && shut[i])) continue; float d = ((o->side < 2 ? z : x) - o->p) * (o->side & 1 ? 1.0f : -1.0f); if (d < -0.02f) continue;
      float A[2], B[2], q = (d < 0.4f ? 0.5f : 0.05f); if (o->side < 2) { A[0] = o->a - q - x; B[0] = o->b + q - x; A[1] = B[1] = o->p - z; } else { A[1] = o->a - q - z; B[1] = o->b + q - z; A[0] = B[0] = o->p - x; }
      if (d < 0.2f) { widz(&w, o->r0, NULL, NULL, i, 1); continue; } int zam = A[0] * B[1] - A[1] * B[0] < 0; widz(&w, o->r0, zam ? B : A, zam ? A : B, i, 1); }
  }
  if (w.praca > 600) { memset(vis, 1, (size_t)P->nr); return P->nr; } return w.n;
}

/* ---------------------------------------------------------------- rozstawianie */
void kxho_block(KxhoPlan *P, int room, float x0, float z0, float x1, float z1, float h, int zone) {
  if (P->nb < KXHO_NBOX) P->b[P->nb++] = (KxhoBox){FMIN(x0, x1), FMIN(z0, z1), FMAX(x0, x1), FMAX(z0, z1), h, room, zone};
}
static int hits(const KxhoPlan *P, int room, float x0, float z0, float x1, float z1, int zones) {
  const float e = 0.004f; for (int i = 0; i < P->nb; i++) { const KxhoBox *b = &P->b[i]; if ((b->zone == 1 && !zones) || (b->room >= 0 && b->room != room)) continue; if (x0 < b->x1 - e && x1 > b->x0 + e && z0 < b->z1 - e && z1 > b->z0 + e) return 1; } return 0;
}
int kxho_freebox(const KxhoPlan *P, int room, float x0, float z0, float x1, float z1) {
  float a, b, c, d; kxho_clear(P, room, &a, &b, &c, &d); if (x0 < a - 0.002f || z0 < b - 0.002f || x1 > c + 0.002f || z1 > d + 0.002f) return 0; return !hits(P, room, x0, z0, x1, z1, 1);
}
/* czy ze strefy pierwszych drzwi da się dojść do wszystkich pozostałych stref tego pokoju */
static int walkable(const KxhoPlan *P, int room) {
  enum { M = 72 }; static unsigned char g[M][M]; static short q[M * M]; float x0, z0, x1, z1; kxho_clear(P, room, &x0, &z0, &x1, &z1);
  const float r = 0.13f; float c = FMAX(0.11f, FMAX(x1 - x0, z1 - z0) / M); int w = (int)((x1 - x0) / c), d = (int)((z1 - z0) / c); if (w < 1 || d < 1) return 1; if (w > M) w = M; if (d > M) d = M;
  for (int j = 0; j < d; j++) for (int i = 0; i < w; i++) { float x = x0 + (i + 0.5f) * c, z = z0 + (j + 0.5f) * c; g[j][i] = x < x0 + r * 0.8f || x > x1 - r * 0.8f || z < z0 + r * 0.8f || z > z1 - r * 0.8f; }
  for (int k = 0; k < P->nb; k++) { /* każda bryła odciska się na siatce sama, zamiast żeby każda kratka pytała o wszystkie bryły */
    const KxhoBox *b = &P->b[k]; const float e = 0.004f; if (b->zone == 1 || (b->room >= 0 && b->room != room)) continue;
    int i0 = (int)floorf((b->x0 - r - x0) / c) - 1, i1 = (int)floorf((b->x1 + r - x0) / c) + 1, j0 = (int)floorf((b->z0 - r - z0) / c) - 1, j1 = (int)floorf((b->z1 + r - z0) / c) + 1;
    for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < d; j++) { float z = z0 + (j + 0.5f) * c; if (!(z - r < b->z1 - e && z + r > b->z0 + e)) continue;
      for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < w; i++) { float x = x0 + (i + 0.5f) * c; if (x - r < b->x1 - e && x + r > b->x0 + e) g[j][i] = 1; } }
  }
  int n = 0, h = 0, start = 0;
  for (int k = 0; k < P->nb; k++) { /* zalewanie od pierwszej strefy, potem każda następna musi być mokra */
    const KxhoBox *b0 = &P->b[k]; if (b0->zone != 1 || b0->room != room) continue; int found = 0, seen = 0; const float zp = start ? r + c * 0.5f : 0; /* strefa stołu przy ścianie nie ma w środku miejsca dla człowieka: wystarczy stanąć tuż obok */
    const KxhoBox bb = {b0->x0 - zp, b0->z0 - zp, b0->x1 + zp, b0->z1 + zp, 0, 0, 0}, *b = &bb;
    for (int j = (int)((b->z0 - z0) / c); j <= (int)((b->z1 - z0) / c); j++) for (int i = (int)((b->x0 - x0) / c); i <= (int)((b->x1 - x0) / c); i++) { if (i < 0 || j < 0 || i >= w || j >= d) continue; if (g[j][i] == 2) found = 1; else if (!g[j][i]) { seen = 1; if (!start) { g[j][i] = 2; q[n++] = (short)(j * M + i); found = 1; } } }
    if (!start) { if (!seen) return 0; start = 1; while (h < n) { int p = q[h++], i = p % M, j = p / M; static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; for (int e = 0; e < 4; e++) { int a = i + D[e][0], b2 = j + D[e][1]; if (a < 0 || b2 < 0 || a >= w || b2 >= d || g[b2][a]) continue; g[b2][a] = 2; q[n++] = (short)(b2 * M + a); } } }
    else if (!found) return 0;
  }
  return 1;
}
static float win_over(const KxhoPlan *P, int room, int side, float a, float b, float y) { /* ile okna zasłoni coś wysokiego do y */
  float s = 0; for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->r0 != room || o->side != side || o->r1 >= 0 || o->kind > KXHO_SHOP || o->y0 >= y - 0.02f) continue; float q = FMIN(b, o->b) - FMAX(a, o->a); if (q > 0) s += q; } return s;
}
int kxho_fit(KxhoPlan *P, int room, float w, float d, float h, int fl, float front, unsigned seed, KxhoSpot *out) {
  if (room < 0) return 0;
  typedef struct { float s, x, z, yaw; float b[4], q[4]; int side; } Cand; static Cand c[240]; int n = 0; float x0, z0, x1, z1; kxho_clear(P, room, &x0, &z0, &x1, &z1); const float gap = 0.012f;
  float dx = 0, dz = 0; int nd = 0; for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if ((o->r0 != room && o->r1 != room) || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH)) continue; float m = (o->a + o->b) * 0.5f; dx += o->side < 2 ? m : o->p; dz += o->side < 2 ? o->p : m; nd++; }
  if (nd) { dx /= nd; dz /= nd; } else { dx = (x0 + x1) * 0.5f; dz = z1; }
  if (fl & KXHO_WALL) for (int s = 0; s < 4; s++) {
    float lo = s < 2 ? x0 : z0, hi = s < 2 ? x1 : z1, L = hi - lo; if (L < w + 0.02f || (s < 2 ? z1 - z0 : x1 - x0) < d + 0.30f) continue;
    int k = (int)((L - w) / 0.12f) + 1; if (k > 56) k = 56;
    for (int i = 0; i <= k && n < 240; i++) {
      float a = lo + 0.01f + (L - w - 0.02f) * i / (k ? k : 1), m = a + w * 0.5f; Cand *q = &c[n]; float *b = q->b, *f = q->q;
      if (s == KXHO_BACK) { b[0] = a; b[1] = z0 + gap; b[2] = a + w; b[3] = z0 + gap + d; f[0] = a; f[1] = b[3]; f[2] = a + w; f[3] = b[3] + front; q->yaw = 0; q->x = m; q->z = z0 + gap + d * 0.5f; }
      else if (s == KXHO_FRONT) { b[0] = a; b[3] = z1 - gap; b[2] = a + w; b[1] = z1 - gap - d; f[0] = a; f[3] = b[1]; f[2] = a + w; f[1] = b[1] - front; q->yaw = 3.14159265f; q->x = m; q->z = z1 - gap - d * 0.5f; }
      else if (s == KXHO_LEFT) { b[1] = a; b[0] = x0 + gap; b[3] = a + w; b[2] = x0 + gap + d; f[1] = a; f[0] = b[2]; f[3] = a + w; f[2] = b[2] + front; q->yaw = 1.5707963f; q->x = x0 + gap + d * 0.5f; q->z = m; }
      else { b[1] = a; b[2] = x1 - gap; b[3] = a + w; b[0] = x1 - gap - d; f[1] = a; f[2] = b[0]; f[3] = a + w; f[0] = b[0] - front; q->yaw = -1.5707963f; q->x = x1 - gap - d * 0.5f; q->z = m; }
      if (hits(P, room, b[0], b[1], b[2], b[3], 1)) continue;
      float wo = win_over(P, room, s, a, a + w, P->y + h); if (wo > 0.05f && !(fl & KXHO_LOW)) continue;
      float sc = (hsh(seed, (unsigned)(s * 97 + i)) & 1023) / 1023.0f, e = FMIN(a - lo, hi - a - w); q->side = s;
      if (fl & KXHO_CORNER) sc += e < 0.05f ? 3 : -e * 0.6f; if (fl & KXHO_CENTRE) sc -= fabsf(m - (lo + hi) * 0.5f) * 2.2f;
      if (fl & KXHO_NEARWIN) sc += win_over(P, room, s, a, a + w, P->y + 9) * 2.5f; else sc -= wo * 1.5f;
      if (fl & KXHO_FARDOOR) sc += 0.7f * sqrtf((q->x - dx) * (q->x - dx) + (q->z - dz) * (q->z - dz));
      if (e < 0.05f && !(fl & KXHO_CENTRE)) sc += 0.35f; /* meble lubią stać w rogu, nie 10 cm od niego */ else if (e < 0.22f) sc -= 0.8f;
      if (fl & KXHO_FACEDOOR) { float vx = dx - q->x, vz = dz - q->z, l = sqrtf(vx * vx + vz * vz) + 1e-3f; sc += 2.0f * (sinf(q->yaw) * vx + cosf(q->yaw) * vz) / l; }
      q->s = sc; n++;
    }
  }
  if (fl & KXHO_MID) {
    float m = 0.36f, a0 = x0 + w * 0.5f + m, a1 = x1 - w * 0.5f - m, b0 = z0 + d * 0.5f + m, b1 = z1 - d * 0.5f - m;
    if (a1 >= a0 && b1 >= b0) for (int i = 0; i < 90 && n < 240; i++) {
      unsigned q = hsh(seed + 77, (unsigned)i); float u = (q & 255) / 255.0f, v = (q >> 8 & 255) / 255.0f; if (i == 0 || (fl & KXHO_CENTRE && i < 25)) { u = 0.5f + (i % 5 - 2) * 0.09f * (i > 0); v = 0.5f + (i / 5 - 2) * 0.09f * (i > 0); if (!i) u = v = 0.5f; }
      Cand *k = &c[n]; k->x = a0 + (a1 - a0) * u; k->z = b0 + (b1 - b0) * v; k->yaw = 0; k->side = -1; k->b[0] = k->x - w * 0.5f; k->b[1] = k->z - d * 0.5f; k->b[2] = k->x + w * 0.5f; k->b[3] = k->z + d * 0.5f; for (int e = 0; e < 4; e++) k->q[e] = k->b[e] + (e < 2 ? -front : front);
      if (hits(P, room, k->b[0], k->b[1], k->b[2], k->b[3], 1)) continue;
      k->s = (q >> 16 & 1023) / 1023.0f - ((fl & KXHO_CENTRE) ? 6 * (fabsf(u - 0.5f) + fabsf(v - 0.5f)) : 0); if (fl & KXHO_NEARWIN) for (int o = 0; o < P->no; o++) if (P->o[o].r0 == room && P->o[o].r1 < 0 && P->o[o].kind <= KXHO_SHOP) { float mm = (P->o[o].a + P->o[o].b) * 0.5f, ex = (P->o[o].side < 2 ? mm : P->o[o].p) - k->x, ez = (P->o[o].side < 2 ? P->o[o].p : mm) - k->z; k->s += 1.0f / (1 + ex * ex + ez * ez); }
      n++;
    }
  }
  for (int tries = 0; tries < 9 && n; tries++) {
    int b = 0; for (int i = 1; i < n; i++) if (c[i].s > c[b].s) b = i;
    Cand k = c[b]; c[b] = c[--n];
    if (front > 0.01f && !(fl & KXHO_MID)) { float f0 = FMAX(k.q[0], x0), f1 = FMAX(k.q[1], z0), f2 = FMIN(k.q[2], x1), f3 = FMIN(k.q[3], z1); if ((k.q[2] - k.q[0]) * (k.q[3] - k.q[1]) > (f2 - f0) * (f3 - f1) * 1.05f || hits(P, room, f0, f1, f2, f3, 0)) { tries -= tries > 0 && n > 20; continue; } }
    if (P->nb + 2 > KXHO_NBOX) return 0;
    int nb = P->nb; kxho_block(P, room, k.b[0], k.b[1], k.b[2], k.b[3], h, 0); if (front > 0.01f) kxho_block(P, room, FMAX(k.q[0], x0), FMAX(k.q[1], z0), FMIN(k.q[2], x1), FMIN(k.q[3], z1), 9, 1);
    if ((fl & KXHO_MID && front > 0.01f)) { P->b[nb + 1] = P->b[nb]; P->nb = nb + 1; } /* stół: krzesła zajmują miejsce osobno */
    if (!walkable(P, room)) { P->nb = nb; continue; }
    *out = (KxhoSpot){k.x, k.z, k.yaw, k.side}; return 1;
  }
  return 0;
}

/* ---------------------------------------------------------------- siatka: ściana pokoju z otworami */
typedef struct { float ox, oz, ux, uz, nx, nz, L; } Fc; /* lico ściany widziane z pokoju: s w prawo, d ku pokojowi */
static Fc face_of(float x0, float z0, float x1, float z1, int s) {
  if (s == KXHO_BACK) return (Fc){x0, z0, 1, 0, 0, 1, x1 - x0}; if (s == KXHO_FRONT) return (Fc){x1, z1, -1, 0, 0, -1, x1 - x0};
  if (s == KXHO_LEFT) return (Fc){x0, z1, 0, -1, 1, 0, z1 - z0}; return (Fc){x1, z0, 0, 1, -1, 0, z1 - z0};
}
static V3 fp_(const Fc *f, float s, float y, float d) { return v3(f->ox + f->ux * s + f->nx * d, y, f->oz + f->uz * s + f->nz * d); }
static float fs_(const Fc *f, float v) { return fabsf(f->ux) > 0.5f ? (v - f->ox) * f->ux : (v - f->oz) * f->uz; }
static float aoK(float d) { return d < 0 ? 0 : expf(-d / 0.11f); }
static void shade(MB *o, int n0, const Fc *f, float y0, float h) { /* przygaszone kąty: przy podłodze, suficie i w narożnikach */
  for (int i = n0; i < o->n; i++) { Vert *v = &o->v[i]; float s = f->ux != 0 ? (v->p[0] - f->ox) * f->ux : (v->p[2] - f->oz) * f->uz, y = v->p[1] - y0, k = 1 - 0.26f * aoK(y) - 0.24f * aoK(h - y) - 0.22f * aoK(s) - 0.22f * aoK(f->L - s); if (k < 0.45f) k = 0.45f; vert_dim(v, k); }
}
static void quad(MB *o, const Fc *f, float s0, float s1, float y0, float y1, float d) { if (s1 - s0 > 1e-4f && y1 - y0 > 1e-4f) mb_quad_world(o, fp_(f, s0, y0, d), fp_(f, s1, y0, d), fp_(f, s1, y1, d), fp_(f, s0, y1, d)); }
/* listwa: przód, wierzch, spód i końce */
static void strip(MB *o, const Fc *f, float s0, float s1, float y0, float y1, float d, int ends) {
  if (s1 - s0 < 1e-3f) return; quad(o, f, s0, s1, y0, y1, d);
  mb_quad_world(o, fp_(f, s0, y1, d), fp_(f, s1, y1, d), fp_(f, s1, y1, 0), fp_(f, s0, y1, 0)); mb_quad_world(o, fp_(f, s0, y0, 0), fp_(f, s1, y0, 0), fp_(f, s1, y0, d), fp_(f, s0, y0, d));
  if (ends & 1) mb_quad_world(o, fp_(f, s0, y0, 0), fp_(f, s0, y0, d), fp_(f, s0, y1, d), fp_(f, s0, y1, 0)); if (ends & 2) mb_quad_world(o, fp_(f, s1, y0, d), fp_(f, s1, y0, 0), fp_(f, s1, y1, 0), fp_(f, s1, y1, d));
}
/* pręt ramy okiennej: widoczny z obu stron szyby, d0 < d1 */
static void barbox(MB *o, const Fc *f, float s0, float s1, float y0, float y1, float d0, float d1) {
  quad(o, f, s0, s1, y0, y1, d1); mb_quad_world(o, fp_(f, s1, y0, d0), fp_(f, s0, y0, d0), fp_(f, s0, y1, d0), fp_(f, s1, y1, d0));
  mb_quad_world(o, fp_(f, s0, y1, d1), fp_(f, s1, y1, d1), fp_(f, s1, y1, d0), fp_(f, s0, y1, d0)); mb_quad_world(o, fp_(f, s0, y0, d0), fp_(f, s1, y0, d0), fp_(f, s1, y0, d1), fp_(f, s0, y0, d1));
  mb_quad_world(o, fp_(f, s0, y0, d0), fp_(f, s0, y0, d1), fp_(f, s0, y1, d1), fp_(f, s0, y1, d0)); mb_quad_world(o, fp_(f, s1, y0, d1), fp_(f, s1, y0, d0), fp_(f, s1, y1, d0), fp_(f, s1, y1, d1));
}
static void drape(MB *o, const Fc *f, float s0, float s1, float y0, float y1, float d, unsigned h, uint32_t c, int layer) { /* zasłona w fałdach, z obu stron */
  enum { N = 11 }; V3 p[N * 3]; for (int r = 0; r < 3; r++) for (int i = 0; i < N; i++) { float u = i / (float)(N - 1), w = 0.013f * sinf(u * 15.7f + (h & 7)) * (0.6f + 0.25f * r), y = y1 + (y0 - y1) * r * 0.5f, sq = 1 - 0.05f * (r == 1); p[r * N + i] = fp_(f, s0 + (s1 - s0) * (0.5f + (u - 0.5f) * sq), y, d + w); }
  mb_paint(c, layer); P_.uvs = 1.6f; mb_sheet(o, p, N, 3, (s1 - s0) * 5, (y1 - y0) * 1.6f, 1);
}
static void casing(MB *o, const Fc *f, const KxhoStyle *st, float s0, float s1, float y0, float y1, int sill, float yf) { /* opaska wokół otworu */
  const float w = 0.055f, t = 0.014f; mb_paint(st->trimC, st->trim); P_.uvs = 1.1f;
  strip(o, f, s0 - w, s0, y0, y1 + w, t, 3); strip(o, f, s1, s1 + w, y0, y1 + w, t, 3); strip(o, f, s0 - w - 0.012f, s1 + w + 0.012f, y1 + w, y1 + w + 0.022f, t + 0.012f, 3); strip(o, f, s0, s1, y1, y1 + w, t, 0);
  if (sill && y0 > yf + 0.12f) { strip(o, f, s0 - w - 0.02f, s1 + w + 0.02f, y0 - 0.022f, y0, 0.055f, 3); strip(o, f, s0 - w, s1 + w, y0 - 0.075f, y0 - 0.022f, t, 3); }
}
static void wall_face(const KxhoPlan *P, const KxhoStyle *S, int ri, int side, MB *o, MB *glass) {
  const KxhoRoom *r = &P->r[ri]; const KxhoStyle *st = &S[r->style]; float x0, z0, x1, z1; kxho_clear(P, ri, &x0, &z0, &x1, &z1);
  Fc f = face_of(x0, z0, x1, z1, side); const float y = P->y, h = r->h, wh = st->wain >= 0 ? st->wainH : 0;
  struct { float a, b, y0, y1; const KxhoHole *o; int own; } q[40]; int n = 0; float cs[90]; int nc = 0;
  cs[nc++] = 0; cs[nc++] = f.L; if (f.L > 0.7f) { cs[nc++] = 0.20f; cs[nc++] = f.L - 0.20f; }
  for (int i = 0; i < P->no && n < 40; i++) {
    const KxhoHole *k = &P->o[i]; if (k->kind == KXHO_BLIND) continue; int own = k->r0 == ri && k->side == side; if (!own && !(k->r1 == ri && (k->side ^ 1) == side)) continue;
    float a = fs_(&f, k->a), b = fs_(&f, k->b); if (a > b) { float t = a; a = b; b = t; } q[n].a = a; q[n].b = b; q[n].y0 = k->y0; q[n].y1 = k->y1; q[n].o = k; q[n].own = own; n++; if (nc < 88) { cs[nc++] = a; cs[nc++] = b; }
  }
  for (int i = 1; i < nc; i++) { float v = cs[i]; int j = i; for (; j > 0 && cs[j - 1] > v; j--) cs[j] = cs[j - 1]; cs[j] = v; }
  int n0 = o->n;
  for (int c = 0; c + 1 < nc; c++) { /* kolumna między krawędziami: kawałki muru nad, pod i między otworami */
    float a = cs[c], b = cs[c + 1], m = (a + b) * 0.5f; if (b - a < 1e-4f) continue;
    float ys[24]; int ny = 0; ys[ny++] = y; ys[ny++] = y + h; if (wh > 0) ys[ny++] = y + wh; ys[ny++] = y + 0.16f; ys[ny++] = y + h - 0.16f; const float yo = st->pict > 0 ? y + h - st->corn - st->pict : y + h + 9; if (st->pict > 0) ys[ny++] = yo;
    for (int i = 0; i < n; i++) if (m > q[i].a && m < q[i].b && ny < 22) { ys[ny++] = q[i].y0; ys[ny++] = q[i].y1; }
    for (int i = 1; i < ny; i++) { float v = ys[i]; int j = i; for (; j > 0 && ys[j - 1] > v; j--) ys[j] = ys[j - 1]; ys[j] = v; }
    for (int i = 0; i + 1 < ny; i++) {
      float ya = FMAX(ys[i], y), yb = FMIN(ys[i + 1], y + h), ym = (ya + yb) * 0.5f; if (yb - ya < 1e-4f) continue; int cut = 0; for (int k = 0; k < n; k++) cut |= m > q[k].a && m < q[k].b && ym > q[k].y0 && ym < q[k].y1; if (cut) continue;
      if (ym < y + wh) { mb_paint(st->wainC, st->wain); P_.uvs = st->wauv; } else if (ym > yo) { mb_paint(st->ceilC, st->ceil); P_.uvs = 0.8f; } else { mb_paint(st->wallC, st->wall); P_.uvs = st->wuv; P_.dye = st->wallC2; } quad(o, &f, a, b, ya, yb, 0);
    }
  }
  /* listwy: przypodłogowa, na boazerii i gzyms; pierwsza i druga przerywają się w otworach */
  for (int pass = 0; pass < 3; pass++) {
    if (pass == 1 && wh <= 0) continue; if (pass == 2 && st->pict <= 0) break; float yp = y + h - st->corn - st->pict, ya = pass == 0 ? y : pass == 1 ? y + wh - 0.012f : yp, yb = pass == 0 ? y + 0.075f : pass == 1 ? y + wh + 0.022f : yp + 0.024f, d = pass == 1 ? 0.018f : 0.014f;
    mb_paint(pass == 1 ? st->railC : st->trimC, st->trim); P_.uvs = 1.1f;
    float s = 0; for (;;) { /* następna przerwa */
      int k = -1; for (int i = 0; i < n; i++) if (q[i].b > s + 1e-3f && q[i].y0 < yb && q[i].y1 > ya && (k < 0 || q[i].a < q[k].a)) k = i; float e = k < 0 ? f.L : q[k].a - 0.055f; if (e > s) strip(o, &f, s, e, ya, yb, d, (s > 0) | (k >= 0) << 1);
      if (pass == 1 && st->panel > 0 && e - s > st->panel * 0.45f) { /* kwatery: ramki z listewek na gładkiej boazerii */
        int m = (int)((e - s) / st->panel + 0.5f); if (m < 1) m = 1; float w = (e - s) / m, y0 = y + 0.075f + 0.035f, y1 = y + wh - 0.012f - 0.035f; const float t = 0.013f, g = 0.009f; mb_paint(st->wainC, st->wain); P_.uvs = st->wauv; if (y1 - y0 > 0.08f) for (int i = 0; i < m; i++) { float a = s + w * i + 0.032f, b = s + w * (i + 1) - 0.032f; strip(o, &f, a, b, y0, y0 + t, g, 0); strip(o, &f, a, b, y1 - t, y1, g, 0); strip(o, &f, a, a + t, y0 + t, y1 - t, g, 3); strip(o, &f, b - t, b, y0 + t, y1 - t, g, 3); }
        mb_paint(st->railC, st->trim); P_.uvs = 1.1f; }
      if (k < 0) break; s = q[k].b + 0.055f; }
  }
  if (st->corn > 0) { mb_paint(st->ceilC, st->ceil); P_.uvs = 1; float ch = st->corn, yc = y + h; mb_quad_world(o, fp_(&f, 0, yc - ch, 0.004f), fp_(&f, f.L, yc - ch, 0.004f), fp_(&f, f.L, yc - ch * 0.35f, ch * 0.45f), fp_(&f, 0, yc - ch * 0.35f, ch * 0.45f)); mb_quad_world(o, fp_(&f, 0, yc - ch * 0.35f, ch * 0.45f), fp_(&f, f.L, yc - ch * 0.35f, ch * 0.45f), fp_(&f, f.L, yc, ch), fp_(&f, 0, yc, ch)); }
  shade(o, n0, &f, y, h);
  for (int i = 0; i < n; i++) { /* wnęki, opaski, okna */
    const KxhoHole *k = q[i].o; float a = q[i].a, b = q[i].b, ya = q[i].y0, yb = q[i].y1, D = q[i].own ? (k->r1 >= 0 ? k->t : k->dep) : 0; int door = k->kind == KXHO_DOOR || k->kind == KXHO_ARCH;
    if (D > 0.002f) {
      mb_paint(st->trimC, st->trim); P_.uvs = 1.1f;
      mb_quad_world(o, fp_(&f, a, ya, 0), fp_(&f, a, ya, -D), fp_(&f, a, yb, -D), fp_(&f, a, yb, 0)); mb_quad_world(o, fp_(&f, b, ya, -D), fp_(&f, b, ya, 0), fp_(&f, b, yb, 0), fp_(&f, b, yb, -D)); mb_quad_world(o, fp_(&f, a, yb, 0), fp_(&f, a, yb, -D), fp_(&f, b, yb, -D), fp_(&f, b, yb, 0));
      if (door) { mb_paint(st->floorC, st->floor); P_.uvs = st->fuv; P_.dye = st->floorC2; } mb_quad_world(o, fp_(&f, a, ya, 0), fp_(&f, b, ya, 0), fp_(&f, b, ya, -D), fp_(&f, a, ya, -D));
    }
    if (q[i].own && k->r1 < 0 && k->dep < -0.002f) { /* drzwi cofnięte: skrzynia wchodzi do pokoju, jej przód jest w płaszczyźnie skrzydła */
      const float E = -k->dep, w = 0.075f, yt = FMIN(yb + 0.16f, y + h - 0.01f); mb_paint(st->wainC, st->wain >= 0 ? st->wain : st->trim); P_.uvs = st->wain >= 0 ? st->wauv : 1.1f; float sa = a - w, sb = b + w; int la = 1, lb = 1;
      for (int j = 0; j < n; j++) if (j != i && q[j].own && q[j].o->r1 < 0 && q[j].o->dep < -0.002f) { /* skrzydła obok siebie mają jedną wspólną wnękę */
        if (q[j].a >= b - 0.01f && q[j].a < b + 2 * w) { sb = (q[j].a + b) * 0.5f; lb = 0; } if (q[j].b <= a + 0.01f && q[j].b > a - 2 * w) { sa = (q[j].b + a) * 0.5f; la = 0; } }
      quad(o, &f, sa, a, y, yt, E); quad(o, &f, b, sb, y, yt, E); quad(o, &f, a, b, yb, yt, E);
      if (la) mb_quad_world(o, fp_(&f, sa, y, 0), fp_(&f, sa, y, E), fp_(&f, sa, yt, E), fp_(&f, sa, yt, 0)); if (lb) mb_quad_world(o, fp_(&f, sb, y, E), fp_(&f, sb, y, 0), fp_(&f, sb, yt, 0), fp_(&f, sb, yt, E)); mb_quad_world(o, fp_(&f, sa, yt, E), fp_(&f, sb, yt, E), fp_(&f, sb, yt, 0), fp_(&f, sa, yt, 0));
      Fc g = f; g.ox += f.nx * E; g.oz += f.nz * E; casing(o, &g, st, a, b, ya, yb, 0, y); continue;
    }
    if (k->kind != KXHO_SHOP) casing(o, &f, st, a, b, ya, yb, !door && k->kind != KXHO_GATE, y);
    if (q[i].own && k->r1 >= 0 && !door && k->kind != KXHO_GATE) { /* okno w ściance: rama i szprosy na jej osi, szyba w siatce szyb, żaluzje od strony pokoju r0 */
      float m = -k->t * 0.5f, w = b - a, fr = 0.020f; int np = (int)(w / 0.52f + 0.5f); if (np < 1) np = 1; mb_paint(st->trimC, st->trim); P_.uvs = 1.1f;
      barbox(o, &f, a, a + fr, ya, yb, m - 0.012f, m + 0.012f); barbox(o, &f, b - fr, b, ya, yb, m - 0.012f, m + 0.012f); barbox(o, &f, a + fr, b - fr, ya, ya + fr, m - 0.012f, m + 0.012f); barbox(o, &f, a + fr, b - fr, yb - fr, yb, m - 0.012f, m + 0.012f);
      for (int c = 1; c < np; c++) { float s = a + w * c / np; barbox(o, &f, s - 0.011f, s + 0.011f, ya + fr, yb - fr, m - 0.012f, m + 0.012f); }
      if (st->pane > 0 && glass) { mb_paint(st->paneC, st->pane); P_.flags |= VF_ALPHATEST; P_.uvs = 1.0f; quad(glass, &f, a + fr, b - fr, ya + fr, yb - fr, m); mb_quad_world(glass, fp_(&f, b - fr, ya + fr, m), fp_(&f, a + fr, ya + fr, m), fp_(&f, a + fr, yb - fr, m), fp_(&f, b - fr, yb - fr, m)); }
      if (st->slat > 0) { mb_paint(st->slatC, st->trim); P_.uvs = 1.1f; const float D0 = 0.018f, sk = 0.040f; int ns = (int)((yb - ya - 0.03f) * FMIN(st->slat, 1) / sk); barbox(o, &f, a + 0.012f, b - 0.012f, yb - 0.028f, yb, D0 - 0.004f, D0 + 0.026f); /* listwa u góry */
        for (int i2 = 0; i2 < ns; i2++) { float y1 = yb - 0.034f - i2 * sk, y0 = y1 - 0.024f; V3 A = fp_(&f, a + 0.014f, y0, D0 + 0.020f), B = fp_(&f, b - 0.014f, y0, D0 + 0.020f), C = fp_(&f, b - 0.014f, y1, D0), E = fp_(&f, a + 0.014f, y1, D0); mb_quad_world(o, A, B, C, E); mb_quad_world(o, B, A, E, C); }
        float yd = yb - 0.034f - ns * sk; barbox(o, &f, a + 0.012f, b - 0.012f, yd - 0.012f, yd, D0, D0 + 0.022f); for (int e = 0; e < 2; e++) { float s = e ? b - 0.14f : a + 0.14f; barbox(o, &f, s - 0.004f, s + 0.004f, yd, yb - 0.02f, D0 + 0.020f, D0 + 0.023f); } }
    }
    if (!q[i].own || k->r1 >= 0) continue;
    if (k->kind == KXHO_WIN) {
      float d = -D, w = b - a, fr = 0.022f; mb_paint(st->trimC, st->trim); P_.uvs = 1.1f; int np = w > 1.0f ? (int)(w / 0.55f + 0.5f) : w > 0.62f ? 2 : 1; float ym = ya + (yb - ya) * 0.5f;
      barbox(o, &f, a, a + fr, ya, yb, d - 0.012f, d + 0.016f); barbox(o, &f, b - fr, b, ya, yb, d - 0.012f, d + 0.016f); barbox(o, &f, a + fr, b - fr, ya, ya + fr * 1.4f, d - 0.012f, d + 0.016f); barbox(o, &f, a + fr, b - fr, yb - fr, yb, d - 0.012f, d + 0.016f);
      barbox(o, &f, a + fr, b - fr, ym - 0.012f, ym + 0.012f, d - 0.010f, d + 0.020f); for (int c = 1; c < np; c++) { float s = a + w * c / np; barbox(o, &f, s - 0.014f, s + 0.014f, ya + fr, yb - fr, d - 0.012f, d + 0.016f); }
      unsigned hh = hsh((unsigned)(k->id * 31 + ri), (unsigned)(k->a * 100)); float bl = st->blind * (0.5f + (hh >> 5 & 7) / 7.0f); if (bl > 0.02f) { mb_paint(0xFFD8CCA8, st->ceil); P_.uvs = 1.2f; float yt = yb - (yb - ya) * FMIN(bl, 0.9f); quad(o, &f, a + 0.01f, b - 0.01f, yt, yb, d + 0.028f); mb_quad_world(o, fp_(&f, b - 0.01f, yt, d + 0.026f), fp_(&f, a + 0.01f, yt, d + 0.026f), fp_(&f, a + 0.01f, yb, d + 0.026f), fp_(&f, b - 0.01f, yb, d + 0.026f)); mb_paint(st->trimC, st->trim); barbox(o, &f, a + 0.01f, b - 0.01f, yt - 0.012f, yt, d + 0.020f, d + 0.034f); }
      if (st->net > 0) { enum { NF = 17 }; V3 p[NF * 2]; float ds = D > 0.09f ? -D + 0.055f : 0.022f; for (int r = 0; r < 2; r++) for (int i = 0; i < NF; i++) { float u = i / (float)(NF - 1); p[r * NF + i] = fp_(&f, a + 0.012f + (w - 0.024f) * u, r ? ya + 0.012f : yb - 0.02f, ds + 0.0065f * sinf(u * w * 62 + (hh & 7)) * (r ? 1 : 0.6f)); }
        mb_paint(st->netC, st->net); P_.flags |= VF_ALPHATEST; mb_sheet(glass, p, NF, 2, w * 3.0f, (yb - ya) * 3.0f, 1); }
      if (st->curt >= 0) { float cw = FMIN(0.20f, w * 0.30f), yl = ya > y + 0.30f && (hh & 1) ? ya - 0.09f : y + 0.03f, yt = yb + 0.045f; drape(o, &f, a - 0.07f, a - 0.07f + cw, yl, yt, 0.040f, hh, st->curtC, st->curt); drape(o, &f, b + 0.07f - cw, b + 0.07f, yl, yt, 0.040f, hh >> 3, st->curtC, st->curt); mb_paint(0xFFB08A3A, st->trim); barbox(o, &f, a - 0.11f, b + 0.11f, yt, yt + 0.014f, 0.032f, 0.048f); }
    }
  }
}
/* cień na podłodze przy meblach (zajęte miejsca planu): mebel stoi, a nie wisi. Podłoga ma do tego siatkę co ok. 17 cm */
static float under(const KxhoPlan *P, int ri, float x, float z) {
  float k = 1; for (int i = 0; i < P->nb; i++) { const KxhoBox *b = &P->b[i]; if (b->room != ri || b->zone || b->h < 0.12f) continue; float dx = FMAX(FMAX(b->x0 - x, x - b->x1), 0), dz = FMAX(FMAX(b->z0 - z, z - b->z1), 0), d = dx * dx + dz * dz; if (d > 0.12f) continue; k *= 1 - (b->h > 0.7f ? 0.46f : 0.36f) * expf(-sqrtf(d) / 0.085f); } return k < 0.40f ? 0.40f : k;
}
static void slab(const KxhoPlan *P, const KxhoStyle *st, int ri, int top, MB *o) { /* podłoga albo sufit pokoju bez otworu na schody */
  enum { MX = 46 }; float x0, z0, x1, z1; kxho_clear(P, ri, &x0, &z0, &x1, &z1); float cx[MX + 14], cz[MX + 14]; int nx = 0, nz = 0; const float e = 0.24f;
  if (!top) for (int a = 0; a < 2; a++) { float lo = a ? z0 : x0, L = (a ? z1 : x1) - lo; int m = (int)(L / 0.17f); if (m > MX) m = MX; for (int i = 1; i < m; i++) { if (a) cz[nz++] = lo + L * i / m; else cx[nx++] = lo + L * i / m; } }
  cx[nx++] = x0; cx[nx++] = x1; cz[nz++] = z0; cz[nz++] = z1; if (x1 - x0 > 0.8f) { cx[nx++] = x0 + e; cx[nx++] = x1 - e; } if (z1 - z0 > 0.8f) { cz[nz++] = z0 + e; cz[nz++] = z1 - e; }
  for (int i = 0; i < P->nv; i++) if (top ? P->v[i].ceil : P->v[i].floor) { cx[nx++] = CLAMP(P->v[i].x0, x0, x1); cx[nx++] = CLAMP(P->v[i].x1, x0, x1); cz[nz++] = CLAMP(P->v[i].z0, z0, z1); cz[nz++] = CLAMP(P->v[i].z1, z0, z1); }
  for (int i = 1; i < nx; i++) { float v = cx[i]; int j = i; for (; j > 0 && cx[j - 1] > v; j--) cx[j] = cx[j - 1]; cx[j] = v; } for (int i = 1; i < nz; i++) { float v = cz[i]; int j = i; for (; j > 0 && cz[j - 1] > v; j--) cz[j] = cz[j - 1]; cz[j] = v; }
  float y = P->y + (top ? P->r[ri].h : 0); if (top) { mb_paint(st->ceilC, st->ceil); P_.uvs = 0.8f; } else { mb_paint(st->floorC, st->floor); P_.uvs = st->fuv; P_.dye = st->floorC2; } int n0 = o->n;
  for (int j = 0; j + 1 < nz; j++) for (int i = 0; i + 1 < nx; i++) {
    float a = cx[i], b = cx[i + 1], c = cz[j], d = cz[j + 1]; if (b - a < 1e-4f || d - c < 1e-4f) continue; int cut = 0; for (int k = 0; k < P->nv; k++) cut |= (top ? P->v[k].ceil : P->v[k].floor) && (a + b) * 0.5f > P->v[k].x0 && (a + b) * 0.5f < P->v[k].x1 && (c + d) * 0.5f > P->v[k].z0 && (c + d) * 0.5f < P->v[k].z1; if (cut) continue;
    if (top) mb_quad_world(o, v3(a, y, c), v3(b, y, c), v3(b, y, d), v3(a, y, d)); else mb_quad_world(o, v3(a, y, d), v3(b, y, d), v3(b, y, c), v3(a, y, c));
  }
  for (int i = n0; i < o->n; i++) { Vert *v = &o->v[i]; float k = 1 - 0.24f * (aoK(v->p[0] - x0) + aoK(x1 - v->p[0]) + aoK(v->p[2] - z0) + aoK(z1 - v->p[2])); if (k < 0.5f) k = 0.5f; if (!top) k *= under(P, ri, v->p[0], v->p[2]); vert_dim(v, k); }
}
void kxho_mesh(const KxhoPlan *P, const KxhoStyle *S, MB *o, MB *gl) { kxho_mesh_rooms(P, S, o, gl, NULL); }
void kxho_mesh_rooms(const KxhoPlan *P, const KxhoStyle *S, MB *o, MB *gl, int *mark) {
  if (gl) { /* najpierw same szyby, ciemnym szkłem: firanki rysują się już na nich */
    for (int k = 0; k < P->no; k++) {
      const KxhoHole *q = &P->o[k]; if (q->r0 < 0 || q->r1 >= 0 || q->kind > KXHO_SHOP) continue; float x0, z0, x1, z1; kxho_clear(P, q->r0, &x0, &z0, &x1, &z1); Fc f = face_of(x0, z0, x1, z1, q->side); float a = fs_(&f, q->a), b = fs_(&f, q->b); if (a > b) { float t = a; a = b; b = t; }
      mb_paint(0xFF10181A, S[P->r[q->r0].style].trim); mb_quad_world(gl, fp_(&f, b, q->y0, -q->dep), fp_(&f, a, q->y0, -q->dep), fp_(&f, a, q->y1, -q->dep), fp_(&f, b, q->y1, -q->dep));
    }
  }
  for (int i = 0; i < P->nr; i++) {
    if (mark) mark[i] = o->n; const KxhoStyle *st = &S[P->r[i].style]; slab(P, st, i, 0, o); slab(P, st, i, 1, o);
    for (int s = 0; s < 4; s++) wall_face(P, S, i, s, o, gl ? gl : o);
  }
  if (mark) mark[P->nr] = o->n;
  for (int i = 0; i < P->nv; i++) { /* krawędź stropu w otworze na schody */
    float y0 = P->v[i].floor ? P->y - P->slab : P->y + P->h, y1 = P->v[i].floor ? P->y : P->y + P->h + P->slab; int ri = kxho_at(P, (P->v[i].x0 + P->v[i].x1) * 0.5f, (P->v[i].z0 + P->v[i].z1) * 0.5f); if (ri < 0) continue; if (!P->v[i].floor) continue;
    const KxhoStyle *st = &S[P->r[ri].style]; mb_paint(st->trimC, st->trim); P_.uvs = 1; Fc f; for (int s = 0; s < 4; s++) { f = face_of(P->v[i].x0, P->v[i].z0, P->v[i].x1, P->v[i].z1, s); quad(o, &f, 0, f.L, y0, y1, 0); }
  }
}

/* ---------------------------------------------------------------- schody */
void kxho_stairs(MB *o, float x0, float z0, float x1, float z1, int dir, float y, float rise, int n, int rail, uint32_t tread, uint32_t sidec, int layer, uint32_t runner, int runnerL) {
  int ax = dir < 2; float L = ax ? x1 - x0 : z1 - z0, W = ax ? z1 - z0 : x1 - x0, sg = dir & 1 ? -1.0f : 1.0f, ox = ax ? (sg > 0 ? x0 : x1) : (x0 + x1) * 0.5f, oz = ax ? (z0 + z1) * 0.5f : (sg > 0 ? z0 : z1), run = L / n, r = rise / n, hw = W * 0.5f;
  /* s wzdłuż biegu, w w prawo (patrząc w górę): przód (dx, dz), prawo (-dz, dx) */
  float dx = ax ? sg : 0, dz = ax ? 0 : sg;
#define SP(s, yy, w) v3(ox + dx * (s) - dz * (w), (yy), oz + dz * (s) + dx * (w))
#define SB(s0, s1, ya, yb, w0, w1) do { V3 a_ = SP(s0, ya, w0), b_ = SP(s1, yb, w1); mb_box(o, v3(FMIN(a_.x, b_.x), ya, FMIN(a_.z, b_.z)), v3(FMAX(a_.x, b_.x), yb, FMAX(a_.z, b_.z))); } while (0)
  for (int k = 0; k < n; k++) {
    float s0 = k * run, s1 = s0 + run, yt = y + (k + 1) * r, yb = FMAX(y, yt - r * 2.6f);
    mb_paint(tread, layer); P_.uvs = 1.2f; SB(s0 - 0.018f, s1, yt - 0.026f, yt, -hw, hw); mb_paint(sidec, layer); P_.uvs = 1.2f; SB(s0, s1, yb, yt - 0.026f, -hw + 0.01f, hw - 0.01f);
    if (runnerL >= 0) { mb_paint(runner, runnerL); P_.uvs = 1.5f; SB(s0 - 0.021f, s1, yt, yt + 0.006f, -hw * 0.62f, hw * 0.62f); SB(s0 - 0.005f, s0 + 0.001f, yt - r, yt, -hw * 0.62f, hw * 0.62f); }
  }
  if (rail & 4) { /* ścianka pod biegiem: słupki od podłogi do policzka, z czołem na końcu; widać ją od strony przejścia */
    mb_paint(sidec, layer); P_.uvs = 0.9f;
    for (int e = 0; e < 2; e++) if (rail >> e & 1) { float w = e ? hw + 0.004f : -hw - 0.004f; for (int k = 0; k < n; k++) { float s0 = k * run, s1 = s0 + run, yt = y + (k + 1) * r - 0.026f; if (e) mb_quad_world(o, SP(s1, y, w), SP(s0, y, w), SP(s0, yt, w), SP(s1, yt, w)); else mb_quad_world(o, SP(s0, y, w), SP(s1, y, w), SP(s1, yt, w), SP(s0, yt, w)); } }
    if (rail & 8) mb_quad_world(o, SP(L + 0.004f, y, -hw), SP(L + 0.004f, y, hw), SP(L + 0.004f, y + rise - 0.15f, hw), SP(L + 0.004f, y + rise - 0.15f, -hw));
  }
  for (int e = 0; e < 2; e++) if (rail >> e & 1) {
    float w = e ? hw - 0.025f : -hw + 0.025f; const float T = 0.44f;
    for (int k = 0; k < n; k++) for (int j = 0; j < 2; j++) { mb_paint(sidec, layer); V3 q = SP((k + 0.25f + j * 0.5f) * run, y + (k + 1) * r, w); mb_cyl(o, q, 0.0085f, 0.0085f, T - 0.02f + j * r * 0.5f - r * 0.25f, 6, 0); }
    mb_paint(0xFF4A2E1A, layer); mb_beam(o, SP(run * 0.5f, y + r + T, w), SP(L - run * 0.5f, y + rise + T, w), 0.020f);
    for (int j = 0; j < 2; j++) { V3 q = SP(j ? L - 0.03f : 0.03f, 0, w); float yy = j ? y + rise - r : y; mb_paint(0xFF4A2E1A, layer); mb_box(o, v3(q.x - 0.032f, yy, q.z - 0.032f), v3(q.x + 0.032f, yy + T + 0.16f, q.z + 0.032f)); mb_sphere(o, v3(q.x, yy + T + 0.19f, q.z), 0.034f, 0.034f, 0.034f, 10); }
  }
#undef SP
#undef SB
}

/* ---------------------------------------------------------------- kolizje */
typedef struct { float c, s, cx, cz, ox, oz; } Tf;
static void tpt(const Tf *t, float x, float z, float *wx, float *wz) { float a = x - t->ox, b = z - t->oz; *wx = t->cx + a * t->c + b * t->s; *wz = t->cz - a * t->s + b * t->c; }
static int lwall(KxLevel *L, int tag, const Tf *t, float yaw, float x0, float z0, float x1, float z1, float y0, float y1) { float wx, wz; tpt(t, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f, &wx, &wz); return kxlv_wall(L, 0, tag, wx, wz, fabsf(x1 - x0) * 0.5f, fabsf(z1 - z0) * 0.5f, yaw, y0, y1); }
static void wall_run(const KxhoPlan *P, KxLevel *L, int tag, const Tf *t, float yaw, int alongX, float p0, float p1, float a, float b, float pc) { /* pas muru; w otworach zostaje mur pod i nad nimi: kula przelatuje przez okno, a człowiek nie przejdzie przez parapet */
  const float yb = P->y - 0.02f, yt = P->y + P->h; float s = a;
#define PIECE(u, v, ya, yc) do { if ((v) - (u) > 0.01f && (yc) - (ya) > 0.02f) { if (alongX) lwall(L, tag, t, yaw, u, p0, v, p1, ya, yc); else lwall(L, tag, t, yaw, p0, u, p1, v, ya, yc); } } while (0)
  while (s < b - 1e-3f) { /* pionowe paski między krawędziami otworów; w pasku mur wypełnia przerwy między otworami, także gdy leżą jeden nad drugim */
    float e = b, y = yb; const KxhoHole *q[8]; int n = 0;
    for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->kind == KXHO_BLIND || (o->side < 2) != alongX || fabsf(o->p - pc) > 0.02f || o->b <= s + 1e-3f || o->a >= b) continue; if (o->a > s + 1e-3f) { if (o->a < e) e = o->a; continue; } if (o->b < e) e = o->b; int j = n < 8 ? n++ : 7; for (; j > 0 && q[j - 1]->y0 > o->y0; j--) q[j] = q[j - 1]; q[j] = o; }
    for (int i = 0; i < n; i++) { const KxhoHole *o = q[i]; int walk = o->kind == KXHO_DOOR || o->kind == KXHO_ARCH || o->kind == KXHO_GATE; if (!walk) PIECE(s, e, y, o->y0); if (o->y1 > y) y = o->y1; }
    PIECE(s, e, y, yt); s = e;
  }
#undef PIECE
}
void kxho_solid(const KxhoPlan *P0, KxLevel *L, int tag, float cx, float cy, float cz, float yaw, float ox, float oz, int ids[]) {
  static KxhoPlan Q; const KxhoPlan *P = &Q; Q = *P0; Q.y += cy; for (int i = 0; i < Q.no; i++) { Q.o[i].y0 += cy; Q.o[i].y1 += cy; }
  Tf t = {cosf(yaw), sinf(yaw), cx, cz, ox, oz}; const float T = 0.14f, h = P->t * 0.5f, e = 0.01f;
  wall_run(P, L, tag, &t, yaw, 1, P->z0 - T, P->z0, P->x0 - T, P->x1 + T, P->z0); wall_run(P, L, tag, &t, yaw, 1, P->z1, P->z1 + T, P->x0 - T, P->x1 + T, P->z1);
  wall_run(P, L, tag, &t, yaw, 0, P->x0 - T, P->x0, P->z0 - T, P->z1 + T, P->x0); wall_run(P, L, tag, &t, yaw, 0, P->x1, P->x1 + T, P->z0 - T, P->z1 + T, P->x1);
  for (int i = 0; i < P->nr; i++) { const KxhoRoom *r = &P->r[i]; /* każda ścianka raz: od strony pokoju, dla którego leży na z1 i x1 */
    if (r->z1 < P->z1 - e) wall_run(P, L, tag, &t, yaw, 1, r->z1 - h, r->z1 + h, r->x0, r->x1, r->z1); if (r->x1 < P->x1 - e) wall_run(P, L, tag, &t, yaw, 0, r->x1 - h, r->x1 + h, r->z0, r->z1, r->x1);
    if (r->z0 > P->z0 + e) { int has = 0; for (int j = 0; j < P->nr; j++) has |= fabsf(P->r[j].z1 - r->z0) < e && P->r[j].x0 <= r->x0 + e && P->r[j].x1 >= r->x1 - e; if (!has) wall_run(P, L, tag, &t, yaw, 1, r->z0 - h, r->z0 + h, r->x0, r->x1, r->z0); }
    if (r->x0 > P->x0 + e) { int has = 0; for (int j = 0; j < P->nr; j++) has |= fabsf(P->r[j].x1 - r->x0) < e && P->r[j].z0 <= r->z0 + e && P->r[j].z1 >= r->z1 - e; if (!has) wall_run(P, L, tag, &t, yaw, 0, r->x0 - h, r->x0 + h, r->z0, r->z1, r->x0); }
  }
  for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (!ids) break; ids[i] = -1; if ((o->kind != KXHO_DOOR && o->kind != KXHO_GATE) || o->r0 < 0) continue; float E = o->r1 < 0 && o->dep < 0 ? -o->dep : 0, d0 = o->r1 >= 0 ? -h : o->side & 1 ? -E - (E > 0) * 0.04f : -T, d1 = o->r1 >= 0 ? h : o->side & 1 ? T : E + (E > 0) * 0.04f;
    if (E > 0) for (int q = 0; q < 2; q++) { int sas = 0; for (int j = 0; j < P->no; j++) { const KxhoHole *w = &P->o[j]; if (j != i && w->side == o->side && w->r0 >= 0 && w->r1 < 0 && w->dep < 0 && fabsf(w->p - o->p) < 0.01f && fabsf(q ? w->a - o->b : o->a - w->b) < 0.14f) sas = 1; } if (sas) continue; float u = q ? o->b : o->a - 0.07f, v = u + 0.07f, e0 = o->side & 1 ? -E : 0, e1 = o->side & 1 ? 0 : E; if (o->side < 2) lwall(L, tag, &t, yaw, u, o->p + e0, v, o->p + e1, P->y - 0.02f, P->y + P->h); else lwall(L, tag, &t, yaw, o->p + e0, u, o->p + e1, v, P->y - 0.02f, P->y + P->h); } ids[i] = o->side < 2 ? lwall(L, tag, &t, yaw, o->a, o->p + d0, o->b, o->p + d1, P->y - 0.02f, P->y + P->h) : lwall(L, tag, &t, yaw, o->p + d0, o->a, o->p + d1, o->b, P->y - 0.02f, P->y + P->h); }
  for (int i = 0; i < P->nb; i++) { const KxhoBox *b = &P->b[i]; if (!b->zone && b->h > 0.06f) lwall(L, tag, &t, yaw, b->x0, b->z0, b->x1, b->z1, P->y - 0.02f, P->y + b->h); }
  /* podłoga; otwór na schody dzieli ją na paski */
  float xs[2 + KXHO_NVOID * 2]; int n = 0; xs[n++] = P->x0 - 0.3f; xs[n++] = P->x1 + 0.3f; for (int i = 0; i < P->nv; i++) if (P->v[i].floor) { xs[n++] = P->v[i].x0; xs[n++] = P->v[i].x1; }
  for (int i = 1; i < n; i++) { float v = xs[i]; int j = i; for (; j > 0 && xs[j - 1] > v; j--) xs[j] = xs[j - 1]; xs[j] = v; }
  for (int i = 0; i + 1 < n; i++) {
    float a = xs[i], b = xs[i + 1], m = (a + b) * 0.5f, s = P->z0 - 0.3f, E = P->z1 + 0.3f; if (b - a < 0.01f) continue;
    for (;;) { int k = -1; for (int j = 0; j < P->nv; j++) if (P->v[j].floor && m > P->v[j].x0 && m < P->v[j].x1 && P->v[j].z1 > s + 1e-3f && (k < 0 || P->v[j].z0 < P->v[k].z0)) k = j; float e2 = k < 0 ? E : P->v[k].z0; if (e2 - s > 0.01f) { float wx, wz; tpt(&t, m, (s + e2) * 0.5f, &wx, &wz); kxlv_floor(L, 0, tag, wx, wz, (b - a) * 0.5f, (e2 - s) * 0.5f, yaw, P->y, P->y); } if (k < 0) break; s = P->v[k].z1; }
  }
}

void kxho_stair_solid(const KxhoPlan *P, KxLevel *L, int tag, float cx, float cz, float yaw, float x0, float z0, float x1, float z1, int dir, float y, float rise, int rail, int base) {
  Tf t = {cosf(yaw), sinf(yaw), cx, cz, 0, 0}; (void)P; int ax = dir < 2, up = !(dir & 1); float wx, wz, hl = (ax ? x1 - x0 : z1 - z0) * 0.5f, hw = (ax ? z1 - z0 : x1 - x0) * 0.5f;
  tpt(&t, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f, &wx, &wz); /* rampa rośnie ku lokalnemu +x */
  float ry = ax ? (up ? 0 : 3.14159265f) : (up ? -1.5707963f : 1.5707963f); kxlv_floor(L, 0, tag, wx, wz, hl, hw, yaw + ry, y, y + rise);
  enum { SEG = 6 }; for (int e = 0; e < 2; e++) if (rail >> e & 1) for (int k = 0; k < SEG; k++) {
    float s0 = 2 * hl * k / SEG, s1 = 2 * hl * (k + 1) / SEG, h0 = y + rise * k / SEG, h1 = y + rise * (k + 1) / SEG, w = e ? hw : -hw, sg = up ? 1.0f : -1.0f; if (!k) s0 += 0.05f;
    float ox = ax ? (up ? x0 : x1) : (x0 + x1) * 0.5f, oz = ax ? (z0 + z1) * 0.5f : (up ? z0 : z1), dx = ax ? sg : 0, dz = ax ? 0 : sg, ax0 = ox + dx * s0 - dz * w, az0 = oz + dz * s0 + dx * w, bx0 = ox + dx * s1 - dz * w, bz0 = oz + dz * s1 + dx * w; const float T2 = 0.02f;
    lwall(L, tag, &t, yaw, FMIN(ax0, bx0) - (ax ? 0 : T2), FMIN(az0, bz0) - (ax ? T2 : 0), FMAX(ax0, bx0) + (ax ? 0 : T2), FMAX(az0, bz0) + (ax ? T2 : 0), base ? y - 0.02f : h0 - 0.2f, h1 + 0.44f);
  }
  if (base > 1) { float s = 2 * hl, sg = up ? 1.0f : -1.0f, ox = ax ? (up ? x0 : x1) : 0, oz = ax ? 0 : (up ? z0 : z1); if (ax) lwall(L, tag, &t, yaw, ox + sg * s - 0.03f, z0, ox + sg * s + 0.01f, z1, y - 0.02f, y + rise - 0.3f); else lwall(L, tag, &t, yaw, x0, oz + sg * s - 0.03f, x1, oz + sg * s + 0.01f, y - 0.02f, y + rise - 0.3f); }
}

/* ---------------------------------------------------------------- światło: okna i lampy świecą w swoim pokoju, przez przejścia dalej, a ściany oddają część */
typedef struct { float x, z, nx, nz, A; float day, r, g, b; int room; } Src;
static void src_at(const Src *s, float x, float z, float o[4]) { /* płaskie źródło w ścianie: im bliżej i bardziej na wprost, tym jaśniej */
  float dx = x - s->x, dz = z - s->z, f = dx * s->nx + dz * s->nz; if (f < -0.05f) return; float d2 = dx * dx + dz * dz + 0.10f, k = s->A * (0.25f + 0.75f * FMAX(f, 0) / sqrtf(d2)) / (3.14159f * d2 * 0.55f + s->A); o[0] += s->r * k; o[1] += s->g * k; o[2] += s->b * k; o[3] += s->day * k;
}
void kxho_light(const KxhoPlan *P, float gx0, float gz0, float gx1, float gz1, float day, float lampK, uint8_t *out) {
  enum { N = R_ROOMN }; static float g[N * N][4]; static short rm[N * N]; static Src src[KXHO_NHOLE * 3]; int ns = 0; float mean[KXHO_NROOM][4]; int cnt[KXHO_NROOM]; memset(mean, 0, sizeof mean); memset(cnt, 0, sizeof cnt); memset(g, 0, sizeof g);
  float cx = (gx1 - gx0) / N, cz = (gz1 - gz0) / N;
  for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { float x = gx0 + (i + 0.5f) * cx, z = gz0 + (j + 0.5f) * cz; int b = 0; float bd = 1e9f; for (int k = 0; k < P->nr; k++) { const KxhoRoom *r = &P->r[k]; float dx = FMAX(FMAX(r->x0 - x, x - r->x1), 0), dz = FMAX(FMAX(r->z0 - z, z - r->z1), 0), d = dx + dz; if (d < bd) { bd = d; b = k; } } rm[j * N + i] = (short)b; if (P->nr) cnt[b]++; }
  for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->r0 < 0 || o->r1 >= 0 || o->kind == KXHO_BLIND || o->kind == KXHO_GATE) continue; float k = o->kind == KXHO_FROST ? 0.55f : o->kind == KXHO_DOOR ? 0.10f : 1; int seg = o->b - o->a > 1.6f ? (int)((o->b - o->a) / 1.2f) + 1 : 1; if (seg > 8) seg = 8;
    for (int q = 0; q < seg && ns < KXHO_NHOLE * 2; q++) { float s = o->a + (o->b - o->a) * (q + 0.5f) / seg; src[ns++] = (Src){o->side < 2 ? s : o->p, o->side < 2 ? o->p : s, o->side == KXHO_LEFT ? 1 : o->side == KXHO_RIGHT ? -1 : 0, o->side == KXHO_BACK ? 1 : o->side == KXHO_FRONT ? -1 : 0, (o->b - o->a) / seg * (o->y1 - o->y0) * 1.5f, day * k, 0, 0, 0, o->r0}; } }
  int from = 0;
  for (int pass = 0; pass < 3; pass++) {
    float add[KXHO_NROOM][4]; memset(add, 0, sizeof add);
    for (int k = 0; k < N * N; k++) {
      int r = rm[k]; float x = gx0 + (k % N + 0.5f) * cx, z = gz0 + (k / N + 0.5f) * cz, v[4] = {0}; const KxhoRoom *R = P->nr ? &P->r[r] : NULL; if (!R) continue; x = CLAMP(x, R->x0 + 0.06f, R->x1 - 0.06f); z = CLAMP(z, R->z0 + 0.06f, R->z1 - 0.06f);
      for (int s = from; s < ns; s++) if (src[s].room == r) src_at(&src[s], x, z, v);
      if (!pass) for (int l = 0; l < P->nl; l++) if (P->l[l].room == r) { const KxhoLamp *q = &P->l[l]; float dx = x - q->x, dz = z - q->z, dy = FMAX(q->y - P->y - 0.45f, 0.25f), k2 = lampK / (1 + (dx * dx + dz * dz + dy * dy) * 1.15f); v[0] += q->r * k2; v[1] += q->g * k2; v[2] += q->b * k2; }
      for (int c = 0; c < 4; c++) { g[k][c] += v[c]; add[r][c] += v[c]; }
    }
    for (int r = 0; r < P->nr; r++) for (int c = 0; c < 4; c++) { float a = cnt[r] ? add[r][c] / cnt[r] : 0; mean[r][c] += a; add[r][c] = a; }
    from = ns; if (pass == 2) break;
    for (int i = 0; i < P->no; i++) { const KxhoHole *o = &P->o[i]; if (o->r0 < 0 || o->r1 < 0 || (o->kind != KXHO_ARCH && o->kind != KXHO_DOOR)) continue; float k = o->kind == KXHO_ARCH ? 1.5f : 0.55f; /* skrzydło bywa przymknięte */
      for (int e = 0; e < 2 && ns < KXHO_NHOLE * 3; e++) { int a = e ? o->r1 : o->r0, b = e ? o->r0 : o->r1, sd = e ? o->side : o->side ^ 1; float m = (o->a + o->b) * 0.5f; const float *v = add[a]; if (v[0] + v[1] + v[2] + v[3] < 0.004f) continue; /* sd: na której ścianie pokoju b leży otwór */
        src[ns++] = (Src){o->side < 2 ? m : o->p, o->side < 2 ? o->p : m, sd == KXHO_LEFT ? 1 : sd == KXHO_RIGHT ? -1 : 0, sd == KXHO_BACK ? 1 : sd == KXHO_FRONT ? -1 : 0, (o->b - o->a) * (o->y1 - o->y0) * 1.4f, v[3] * k, v[0] * k, v[1] * k, v[2] * k, b}; } }
  }
  for (int k = 0; k < N * N; k++) for (int c = 0; c < 4; c++) { float v = P->nr ? g[k][c] * 0.80f + mean[rm[k]][c] * 0.50f : 0; if (c == 3) v += 0.012f * day; v = sqrtf(v < 0 ? 0 : v > 1 ? 1 : v) * 255 + 0.5f; out[k * 4 + c] = (uint8_t)v; }
}

/* ---------------------------------------------------------------- oprawy lamp */
static void lathe(MB *o, float x, float y, float z, const float (*p)[2], int n, int seg) { /* bryła obrotowa: (promień, wysokość) z góry na dół */
  for (int i = 0; i + 1 < n; i++) for (int k = 0; k < seg; k++) { float a = k * 6.2831853f / seg, b = (k + 1) * 6.2831853f / seg, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), r0 = p[i][0], r1 = p[i + 1][0], y0 = y + p[i][1], y1 = y + p[i + 1][1];
    V3 q[4] = {{x + cb * r1, y1, z + sb * r1}, {x + ca * r1, y1, z + sa * r1}, {x + ca * r0, y0, z + sa * r0}, {x + cb * r0, y0, z + sb * r0}}; mb_quad_world(o, q[0], q[1], q[2], q[3]); }
}

/* ---------------------------------------------------------------- skrzydła drzwi */
static void plycina(MB *o, float x0, float y0, float x1, float y1, float t, float s) { /* jedna strona (s = 1: przód): ćwierćwałek, wpuszczone tło i wypukłe pole */
  const float a = 0.010f, b = fminf(0.034f, FMIN(x1 - x0, y1 - y0) * 0.30f); const float Z[4] = {t, t * 0.42f, t * 0.42f, t * 0.72f}, D[4] = {0, a, a + 0.004f, b};
#define W4(k, i) v3((i) == 0 || (i) == 3 ? x0 + D[k] : x1 - D[k], (i) < 2 ? y0 + D[k] : y1 - D[k], s * Z[k])
  for (int k = 0; k < 3; k++) for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; if (s > 0) mb_quad_world(o, W4(k, i), W4(k, j), W4(k + 1, j), W4(k + 1, i)); else mb_quad_world(o, W4(k, j), W4(k, i), W4(k + 1, i), W4(k + 1, j)); }
  if (s > 0) mb_quad_world(o, W4(3, 0), W4(3, 1), W4(3, 2), W4(3, 3)); else mb_quad_world(o, W4(3, 1), W4(3, 0), W4(3, 3), W4(3, 2));
#undef W4
}
void kxho_leaf(MB *o, int kind, float w, float h, float t, uint32_t c, int layer) {
  /* pola jako ułamki światła między ramiakami: x0, y0, x1, y1; między nimi zostają poprzeczki i słupek */
  static const float P4[][4] = {{0, 0, 0.44f, 0.36f}, {0.56f, 0, 1, 0.36f}, {0, 0.47f, 0.44f, 1}, {0.56f, 0.47f, 1, 1}}, P5[][4] = {{0, 0, 1, 0.16f}, {0, 0.21f, 1, 0.37f}, {0, 0.42f, 1, 0.58f}, {0, 0.63f, 1, 0.79f}, {0, 0.84f, 1, 1}},
    P2[][4] = {{0, 0, 1, 0.30f}, {0, 0.40f, 1, 1}}, P6[][4] = {{0, 0, 0.45f, 0.30f}, {0.55f, 0, 1, 0.30f}, {0, 0.38f, 0.45f, 0.78f}, {0.55f, 0.38f, 1, 0.78f}, {0, 0.85f, 0.45f, 1}, {0.55f, 0.85f, 1, 1}};
  static const struct { const float (*p)[4]; int n; } K[KXHO_D_N] = {{P4, 4}, {P5, 5}, {P2, 2}, {P6, 6}}; const float (*p)[4] = K[kind % KXHO_D_N].p; int n = K[kind % KXHO_D_N].n;
  const float ra = FMIN(0.068f, w * 0.17f), dol = h * 0.115f, gor = h * 0.075f, X = w - 2 * ra, Y = h - dol - gor; mb_paint(c, layer); P_.uvs = 1.2f;
  mb_box_faces(o, v3(0, 0, -t), v3(w, h, t), 15); /* krawędzie skrzydła */
  /* lico: pionowe ramiaki przez całą wysokość, między nimi pasy poziome, a w nich słupki; żadne dwa kawałki się nie nakrywają */
  for (int s = -1; s <= 1; s += 2) {
#define LICO(X0, Y0, X1, Y1) do { float a_ = (X0), b_ = (Y0), c_ = (X1), d_ = (Y1); if (c_ - a_ > 1e-4f && d_ - b_ > 1e-4f) { if (s > 0) mb_quad_world(o, v3(a_, b_, t), v3(c_, b_, t), v3(c_, d_, t), v3(a_, d_, t)); else mb_quad_world(o, v3(c_, b_, -t), v3(a_, b_, -t), v3(a_, d_, -t), v3(c_, d_, -t)); } } while (0)
    LICO(0, 0, ra, h); LICO(w - ra, 0, w, h); float y = 0;
    for (int i = 0; i < n; ) { int j = i; while (j < n && p[j][1] == p[i][1]) j++; float y0 = dol + Y * p[i][1], y1 = dol + Y * p[i][3]; LICO(ra, y, w - ra, y0); for (int k = i; k + 1 < j; k++) LICO(ra + X * p[k][2], y0, ra + X * p[k + 1][0], y1); y = y1; i = j; }
    LICO(ra, y, w - ra, h);
#undef LICO
    for (int i = 0; i < n; i++) plycina(o, ra + X * p[i][0], dol + Y * p[i][1], ra + X * p[i][2], dol + Y * p[i][3], t, (float)s);
  }
}
void kxho_knob(MB *o, float w, float h, float t, uint32_t plate, int layPlate, uint32_t knob, int layKnob) { /* szyldzik z dziurką i gałka na szyjce, po obu stronach */
  const float x = w - FMIN(0.068f, w * 0.17f) * 0.5f, y = h * 0.44f; for (int s = -1; s <= 1; s += 2) {
    mb_paint(plate, layPlate); float a = s > 0 ? t : -t - 0.003f, b = s > 0 ? t + 0.003f : -t; mb_box(o, v3(x - 0.014f, y - 0.058f, a), v3(x + 0.014f, y + 0.042f, b)); mb_cyl_z(o, v3(x, y, s * (t + 0.011f)), 0.0075f, 0.020f, 8, 0); mb_sphere(o, v3(x, y - 0.036f, s * (t + 0.003f)), 0.0040f, 0.0055f, 0.0012f, 6);
    mb_paint(knob, layKnob); mb_sphere(o, v3(x, y, s * (t + 0.026f)), 0.0165f, 0.0165f, 0.0115f, 10); }
}
void kxho_fixture(MB *o, int kind, float x, float y, float z, float drop, float on, uint32_t metal, uint32_t shade, int lm, int lg) {
  static const float KULA[7][2] = {{0.035f, 0.070f}, {0.066f, 0.050f}, {0.084f, 0.018f}, {0.084f, -0.018f}, {0.066f, -0.050f}, {0.035f, -0.070f}, {0.0f, -0.078f}}, STOZ[4][2] = {{0.022f, 0.075f}, {0.040f, 0.060f}, {0.150f, -0.010f}, {0.156f, -0.022f}}, SPOD[2][2] = {{0.150f, -0.0101f}, {0.030f, 0.055f}},
    PLAF[5][2] = {{0.105f, -0.020f}, {0.100f, -0.045f}, {0.078f, -0.072f}, {0.040f, -0.088f}, {0.0f, -0.092f}}, MISA[5][2] = {{0.170f, 0.045f}, {0.160f, 0.012f}, {0.118f, -0.022f}, {0.060f, -0.040f}, {0.0f, -0.045f}}, ROZ[5][2] = {{0.056f, 0.004f}, {0.056f, -0.008f}, {0.044f, -0.018f}, {0.018f, -0.027f}, {0.0f, -0.030f}} /* bez denka przy suficie: nic nie migocze */, KIEL[4][2] = {{0.036f, 0.040f}, {0.032f, 0.010f}, {0.018f, -0.012f}, {0.0f, -0.016f}};
  float yl = y - drop, em = on > 0.02f ? 0.35f + 0.65f * on : 0; mb_paint(metal, lm);
  if (kind == KXHO_L_DOME) { mb_cyl(o, v3(x, y - 0.024f, z), 0.108f, 0.112f, 0.024f, 16, 1); mb_paint(shade, lg); P_.emis = em; lathe(o, x, y, z, PLAF, 5, 16); return; }
  lathe(o, x, y, z, ROZ, 5, 14);
  if (kind == KXHO_L_BOWL) { for (int k = 0; k < 3; k++) { float a = k * 2.0944f; mb_beam(o, v3(x, y - 0.02f, z), v3(x + cosf(a) * 0.165f, yl + 0.045f, z + sinf(a) * 0.165f), 0.0035f); } mb_sphere(o, v3(x, yl - 0.052f, z), 0.012f, 0.014f, 0.012f, 6); mb_paint(shade, lg); P_.emis = em; lathe(o, x, yl, z, MISA, 5, 18); lathe(o, x, yl + 0.002f, z, (const float[2][2]){{0.0f, -0.030f}, {0.165f, 0.040f}}, 2, 18); return; }
  float top = kind == KXHO_L_GLOBE ? 0.068f : kind == KXHO_L_CONE ? 0.072f : 0.0f; mb_beam(o, v3(x, y - 0.015f, z), v3(x, yl + top, z), kind == KXHO_L_CONE || kind == KXHO_L_BULB ? 0.0035f : 0.006f);
  if (kind == KXHO_L_GLOBE) { mb_cyl(o, v3(x, yl + 0.062f, z), 0.038f, 0.030f, 0.030f, 12, 3); mb_paint(shade, lg); P_.emis = em; lathe(o, x, yl, z, KULA, 7, 14); }
  else if (kind == KXHO_L_CONE) { mb_paint(shade, lm); lathe(o, x, yl, z, STOZ, 4, 16); mb_paint(0xFFF4F0E4, lg); P_.emis = em * 0.35f; lathe(o, x, yl, z, SPOD, 2, 16); mb_paint(0xFFFFF0D0, lg); P_.emis = em; mb_sphere(o, v3(x, yl + 0.012f, z), 0.026f, 0.030f, 0.026f, 8); }
  else if (kind == KXHO_L_BULB) { mb_cyl(o, v3(x, yl, z), 0.014f, 0.012f, 0.030f, 8, 3); mb_paint(0xFFFFF0D0, lg); P_.emis = em; mb_sphere(o, v3(x, yl - 0.026f, z), 0.024f, 0.032f, 0.024f, 8); }
  else { /* żyrandol: toczony trzon i pięć ramion z kielichami */
    mb_sphere(o, v3(x, yl - 0.02f, z), 0.034f, 0.045f, 0.034f, 10); mb_sphere(o, v3(x, yl + 0.06f, z), 0.020f, 0.026f, 0.020f, 8); mb_sphere(o, v3(x, yl - 0.075f, z), 0.013f, 0.018f, 0.013f, 8);
    for (int k = 0; k < 5; k++) { float a = k * 1.2566f, c = cosf(a), s = sinf(a); V3 p = v3(x, yl - 0.02f, z); for (int i = 1; i <= 5; i++) { float t = i / 5.0f; V3 q = v3(x + c * 0.19f * t, yl - 0.02f - 0.045f * sinf(t * 3.14159f) + 0.02f * t, z + s * 0.19f * t); mb_beam(o, p, q, 0.006f); p = q; } mb_paint(metal, lm); mb_cyl(o, v3(p.x, p.y - 0.004f, p.z), 0.020f, 0.024f, 0.010f, 8, 3); mb_paint(shade, lg); P_.emis = em; lathe(o, p.x, p.y + 0.022f, p.z, KIEL, 4, 10); mb_paint(metal, lm); }
  }
}

/* ---------------------------------------------------------------- droga po piętrze */
int kxho_path(const KxhoPlan *P, float ax, float az, float bx, float bz, float r, float (*pts)[2], int max) {
  enum { M = 128 }; static unsigned char g[M * M]; static short q[M * M], from[M * M]; float W = P->x1 - P->x0, D = P->z1 - P->z0, c = FMAX(0.13f, FMAX(W, D) / (M - 1)); int w = (int)(W / c) + 1, d = (int)(D / c) + 1; if (w > M) w = M; if (d > M) d = M;
  memset(g, 0, sizeof g);
#define MARK(X0, Z0, X1, Z1) do { int i0 = (int)ceilf(((X0) - r - P->x0) / c - 0.5f), i1 = (int)floorf(((X1) + r - P->x0) / c - 0.5f), j0 = (int)ceilf(((Z0) - r - P->z0) / c - 0.5f), j1 = (int)floorf(((Z1) + r - P->z0) / c - 0.5f); if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 >= w) i1 = w - 1; if (j1 >= d) j1 = d - 1; for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) g[j * M + i] = 1; } while (0)
  const float h = P->t * 0.5f, e = 0.01f;
  MARK(P->x0 - 1, P->z0 - 1, P->x1 + 1, P->z0); MARK(P->x0 - 1, P->z1, P->x1 + 1, P->z1 + 1); MARK(P->x0 - 1, P->z0 - 1, P->x0, P->z1 + 1); MARK(P->x1, P->z0 - 1, P->x1 + 1, P->z1 + 1);
  for (int i = 0; i < P->nr; i++) { const KxhoRoom *R = &P->r[i]; if (R->z1 < P->z1 - e) MARK(R->x0, R->z1 - h, R->x1, R->z1 + h); if (R->x1 < P->x1 - e) MARK(R->x1 - h, R->z0, R->x1 + h, R->z1); if (R->z0 > P->z0 + e) MARK(R->x0, R->z0 - h, R->x1, R->z0 + h); if (R->x0 > P->x0 + e) MARK(R->x0 - h, R->z0, R->x0 + h, R->z1); }
  for (int k = 0; k < P->no; k++) { const KxhoHole *o = &P->o[k]; if (o->r1 < 0 || (o->kind != KXHO_DOOR && o->kind != KXHO_ARCH)) continue; float m = (o->a + o->b) * 0.5f, u = FMAX(c * 0.55f, (o->b - o->a) * 0.5f - r * 0.8f), v = h + r + c; /* przejście: pas przez ściankę */
    int i0 = (int)(((o->side < 2 ? m - u : o->p - v) - P->x0) / c), i1 = (int)(((o->side < 2 ? m + u : o->p + v) - P->x0) / c), j0 = (int)(((o->side < 2 ? o->p - v : m - u) - P->z0) / c), j1 = (int)(((o->side < 2 ? o->p + v : m + u) - P->z0) / c); for (int j = j0 < 0 ? 0 : j0; j <= j1 && j < d; j++) for (int i = i0 < 0 ? 0 : i0; i <= i1 && i < w; i++) g[j * M + i] = 0; }
  for (int k = 0; k < P->nb; k++) { const KxhoBox *b = &P->b[k]; if (b->zone != 1 && b->h > 0.06f) MARK(b->x0, b->z0, b->x1, b->z1); }
  for (int k = 0; k < P->nv; k++) if (P->v[k].floor) MARK(P->v[k].x0, P->v[k].z0, P->v[k].x1, P->v[k].z1);
#undef MARK
  int ends[2]; for (int k = 0; k < 2; k++) { /* cel przy meblu: najbliższe wolne miejsce */
    float X = k ? bx : ax, Z = k ? bz : az; int I = (int)((X - P->x0) / c), J = (int)((Z - P->z0) / c), best = -1; float bd = 1e9f; for (int j = J - 7; j <= J + 7; j++) for (int i = I - 7; i <= I + 7; i++) { if (i < 0 || j < 0 || i >= w || j >= d || g[j * M + i]) continue; float x = P->x0 + (i + 0.5f) * c - X, z = P->z0 + (j + 0.5f) * c - Z, s = x * x + z * z; if (s < bd) { bd = s; best = j * M + i; } } if (best < 0) return 0; ends[k] = best; }
  int n = 0, hd = 0; for (int i = 0; i < M * M; i++) from[i] = -1; q[n++] = (short)ends[1]; from[ends[1]] = (short)ends[1]; /* od celu, żeby odczytać drogę wprost */
  static const int D8[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  while (hd < n && from[ends[0]] < 0) { int p = q[hd++], i = p % M, j = p / M; for (int k = 0; k < 8; k++) { int a = i + D8[k][0], b = j + D8[k][1], o = b * M + a; if (a < 0 || b < 0 || a >= w || b >= d || g[o] || from[o] >= 0) continue; if (k > 3 && (g[j * M + a] || g[b * M + i])) continue; from[o] = (short)p; q[n++] = (short)o; } }
  if (from[ends[0]] < 0) return 0;
  int m = 0, p = ends[0], last = -1; /* zostają tylko zakręty */
  while (m < max - 1) { int nx = from[p]; if (nx == p) break; int dir = nx - p; if (dir != last) { pts[m][0] = P->x0 + (p % M + 0.5f) * c; pts[m][1] = P->z0 + (p / M + 0.5f) * c; m++; last = dir; } p = nx; }
  if (m < max) { pts[m][0] = P->x0 + (ends[1] % M + 0.5f) * c; pts[m][1] = P->z0 + (ends[1] / M + 0.5f) * c; m++; }
  return m;
}

int kxho_porches(const KxhoPlan *P, float hx, float hz, float y, float (*out)[5], int max) {
  float cx = (P->x0 + P->x1) * 0.5f, cz = (P->z0 + P->z1) * 0.5f; int n = 0;
  for (int i = 0; i < P->no && n < max; i++) {
    const KxhoHole *o = &P->o[i]; if (o->r0 < 0 || o->r1 >= 0 || o->dep >= -0.002f) continue;
    float E = -o->dep, a = o->side & 1 ? o->p - E : o->p - 1, b = o->side & 1 ? o->p + 1 : o->p + E, u = o->a - 0.03f, v = o->b + 0.03f; float *q = out[n++];
    if (o->side < 2) { q[0] = (u - cx) / hx; q[1] = (v - cx) / hx; q[2] = (a - cz) / hz; q[3] = (b - cz) / hz; }
    else { q[0] = (a - cx) / hx; q[1] = (b - cx) / hx; q[2] = (u - cz) / hz; q[3] = (v - cz) / hz; }
    q[4] = y + o->y1 + 0.10f;
  }
  return n;
}
