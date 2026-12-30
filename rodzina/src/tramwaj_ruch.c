/* Tramwaje w ruchu: motorniczy patrzy na światła, auta i ludzi, wagon staje na przystankach, a gracz wchodzi tylnym pomostem, kasuje bilet u konduktora,
 * siada i wysiada przodem. Tory, przystanki i linie zatrzymania układa tramwaj.c, bryły rysuje tramwaj_geo.c. */
#include "tramwaj.h"
#include "kolej.h"
#include "engine.h"
#include "graf.h"
#include "kx_prof.h"
#include "kx_weather.h"
extern KxWeather g_wx;

#define DT (1 / 60.0f)
#define BLISKO 95.0f   /* w tym promieniu od gracza motorniczy widzi auta i ludzi */
static struct { int fr, door, phys, crew[2]; u8 shown, st, stopn; float bell, stoi /* ile stoi mimo zielonego */; } Tt[TR_MAX];
static struct { int tr, last, sit, paid, warned, sta; float lx, lz, ltx, ltz, hitT, off; } He = {-1, -1, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0};
static TBox bx_[16]; static int nbx;

/* ---------------------------------------------------------------- podłogi */
void trm_levels(void) {
  Tm.lv = Ko.lv; if (!Tm.lv) return;
  KxLevel *L = Tm.lv;
  for (int t = 0; t < Tm.R.nt; t++) {
    int f = Tt[t].fr = kxlv_frame(L, 3.5f); Tt[t].crew[0] = Tt[t].crew[1] = Tt[t].phys = -1;
    kxlv_floor(L, f, 0, 0, 0, 3.02f, TW_IN, 0, TW_FLR, TW_FLR); kxlv_floor(L, f, 0, TW_D0, 0.78f, TW_DW + 0.03f, 0.16f, 0, TW_STP, TW_STP); kxlv_floor(L, f, 0, TW_D1, 0.78f, TW_DW + 0.03f, 0.16f, 0, TW_STP, TW_STP);
    kxlv_wall(L, f, 0, 0, -0.665f, 3.05f, 0.025f, 0, 0.15f, 1.6f); kxlv_wall(L, f, 0, (TW_D0 + TW_D1) * 0.5f, 0.665f, (TW_D1 - TW_D0) * 0.5f - TW_DW, 0.025f, 0, 0.15f, 1.6f);
    kxlv_wall(L, f, 0, -2.955f, 0.665f, 0.125f, 0.025f, 0, 0.15f, 1.6f); kxlv_wall(L, f, 0, 2.94f, 0.665f, 0.14f, 0.025f, 0, 0.15f, 1.6f);
    for (int e = -1; e <= 1; e += 2) {
      kxlv_wall(L, f, 0, e * 3.05f, 0, 0.04f, TW_W, 0, 0.15f, 1.6f);
      for (int s = -1; s <= 1; s += 2) { kxlv_wall(L, f, 0, e * TW_BH, s * 0.46f, 0.02f, 0.18f, 0, 0.35f, 1.6f); if (e > 0) kxlv_wall(L, f, 0, 0, s * 0.515f, 2.05f, 0.125f, 0, 0.35f, 0.9f); }
    }
    Tt[t].door = kxlv_wall(L, f, 0, TW_D1, 0.665f, TW_DW + 0.02f, 0.025f, 0, 0.15f, 1.6f);
  }
  /* wysepki: niski peron między pasami */
  for (int i = 0; i < Tm.nstop; i++) if (Tm.stop[i].isl) { const TStop *S = &Tm.stop[i]; float a = -0.2f, b = S->b; kxlv_floor(L, 0, 2, S->x + S->dx * a - S->dz * b, S->z + S->dz * a + S->dx * b, 3.25f, 0.34f, atan2f(-S->dz, S->dx), S->y + KXR_CURB, S->y + KXR_CURB); }
}
static V3 stop_pt(const TStop *S, float a, float b) { return v3(S->x + S->dx * a - S->dz * b, S->y, S->z + S->dz * a + S->dx * b); }
void trm_scan(KxColl *c) {
  for (int i = 0; i < Tm.nstop; i++) { const TStop *S = &Tm.stop[i]; V3 p = stop_pt(S, 1.5f, S->kb + 0.28f); kxc_circle(c, p.x, p.z, 0.06f, KXC_SOLID | KXC_CAR | KXC_BULLET); if (S->isl) { p = stop_pt(S, -3.42f, S->b); kxc_circle(c, p.x, p.z, 0.16f, KXC_SOLID | KXC_CAR | KXC_BULLET); } }
}
float trm_side(int e, int dir, int lane, float s) { /* płynnie w prawo przed wysepką i z powrotem za nią */
  int i = Tm.at && lane > 0 ? Tm.at[e * 2 + dir] : -1; if (i < 0 || !Tm.stop[i].isl) return 0; float d = s - Tm.stop[i].q; return d > -16 && d < 0.5f ? 0.92f : 0;
}

/* ---------------------------------------------------------------- co widzi motorniczy */
static float przod(float a, float len) { return a < 0 ? a + len : a; }
static const TSig *sygnal(const TLine *L, float s, float len, float *dist) { /* najbliższa linia zatrzymania przed czołem */
  int a = 0, b = L->nsig; const TSig *q = Tm.sig + L->sig0; if (!b) return NULL; while (a < b) { int m = (a + b) / 2; if (q[m].s > s - 0.35f) b = m; else a = m + 1; }
  if (a == L->nsig) a = 0; *dist = q[a].s - s; if (*dist < -0.5f) *dist += len; return &q[a];
}
static float zajete(const KxrlLeg *l, float s, float y, float reach, int *kto) { /* ile wolnego toru przed czołem: 1 auto, 2 człowiek */
  for (float u = 0.30f; u < reach; u += 0.5f) {
    KxrlPt p; kxrl_leg_at(l, s + u, &p); float vo; int k = cars_at(p.x, y, p.z, 0.80f, p.dx, p.dz, &vo);
    if (k) { *kto = 1; return fmaxf(0, u - 0.85f + (vo > 0 ? vo * vo / 4.4f : 0)); }
    int hero = car_player() < 0 && !W.ride && He.tr < 0 && hypotf(W.px - p.x, W.pz - p.z) < 0.92f && fabsf(W.gy - y) < 0.9f; if (hero || people_on_track(p.x, p.z, 0.82f)) { *kto = hero ? 3 : 2; return fmaxf(0, u - 1.0f); }
    for (int q = 0; q < W.n; q++) { const Ent *e = &W.ents[q]; if (!e->vis || e->dead || (e->d->type != ENT_NPC && e->d->type != ENT_MOB) || fabsf(e->x - p.x) > 0.8f || fabsf(e->z - p.z) > 0.8f || fabsf(world_ground(e->x, e->z) - y) > 0.8f) continue; *kto = 2; return fmaxf(0, u - 1.0f); }
  }
  return 1e9f;
}
static void patrz(int t) {
  KxrlTrain *q = &Tm.R.t[t]; const KxrlLeg *l = &Tm.R.leg[q->leg]; const TLine *L = &Tm.line[0]; for (int i = 0; i < TR_LIN; i++) if (Tm.line[i].axis >= 0 && Tm.line[i].leg == q->leg) L = &Tm.line[i];
  float br = q->v * q->v / (2 * Tm.R.par.brk), wolne = 1e9f, d = 99; KxrlPt f; kxrl_leg_at(l, q->s, &f); float dg = hypotf(f.x - W.px, f.z - W.pz); int near = dg < BLISKO, kto = 0, skr = 0;
  const TSig *g = sygnal(L, q->s, l->len, &d);
  if (near) wolne = zajete(l, q->s, f.y, br + 1.4f + q->v * 0.35f, &kto);
  if (g && d < fmaxf(16, br + 4) && d > -0.4f) {
    int go = 1; skr = g->turn;
    if (g->rule == 2) { int st = gr_light(g->e, g->d); go = st && (d < 0.6f ? st == 2 : d + 0.2f < q->v * gr_green(g->e, g->d) || (st == 2 && d > br + 1)); } /* długo palące się zielone: motorniczy hamuje, zanim zgaśnie */
    else if (g->rule == 1) { if (Tt[t].stopn != 1 && d < 3) { go = 0; if (d < 0.5f && q->v < 0.1f) Tt[t].stopn = 1; } }
    if (d > 6) Tt[t].stopn = 0;
    if (go && near && d < 2.2f + br && (g->turn || g->rule != 2)) { /* zakręt albo skrzyżowanie bez świateł: rusza, gdy cały łuk jest wolny i nikt w niego nie jedzie */
      int k = 0; float w = zajete(l, q->s + fmaxf(d, 0), f.y, g->turn ? 11.0f : 6.5f, &k); if (w < 9 && k) go = 0;
      if (go && Tt[t].stoi < 7) for (float u = 2.5f; u < (g->turn ? 11 : 7) && go; u += 1.7f) { KxrlPt p; kxrl_leg_at(l, q->s + d + u, &p); if (cars_across(p.x, p.z, 1.7f, f.x, f.z, f.dx, f.dz)) go = 0; }
      if (!go) Tt[t].stoi += DT;
    }
    if (go && q->v > 0.5f) Tt[t].stoi = 0;
    if (!go) wolne = fminf(wolne, fmaxf(0, d - 0.04f));
  }
  if (g) { const TSig *h = g + 1 < Tm.sig + L->sig0 + L->nsig ? g + 1 : Tm.sig + L->sig0; float e = h->s - q->s; if (e < 0) e += l->len; /* następne światła mogą stać tuż za pierwszymi */
    if (h->rule == 2 && e < br + 4 && e > d) { int st = gr_light(h->e, h->d); if (st < 2) wolne = fminf(wolne, e - 0.04f); } }
  q->ahead = wolne;
  if (Tt[t].bell > 0) Tt[t].bell -= DT;
  if (near && kto && wolne < br + 1.5f && dg < 45 && Tt[t].bell <= 0 && (kto != 2 || q->v > 1)) { sfx_play_pan(SFX_BELL, 0.5f / (1 + dg * 0.10f), 0); Tt[t].bell = kto == 3 ? 1.1f : 3.2f; }
  if (!near || nbx >= 16) return;
  TBox *b = &bx_[nbx++]; KxrlPose p; kxrl_car(&Tm.R, t, 0, 1, &p); *b = (TBox){p.x, p.y, p.z, p.yaw, q->v, {{0}}, 0, t}; float far_ = q->state == KXRL_RUN ? fminf(q->ahead, q->v > 0.3f || skr ? q->v * 3.6f + (skr && d < 1.5f ? 9 : 1.5f) : 0) : 0;
  if (q->state == KXRL_RUN) { int k = kxrl_next(&Tm.R, t); if (k >= 0) { float e = przod(l->stop[k].s - q->s, l->len); far_ = fminf(far_, e); } }
  for (float u = -TW_L * 2; u < far_ + 0.6f && b->np < 26; u += 1.1f) { KxrlPt k; kxrl_leg_at(l, q->s + fminf(u, fmaxf(far_, 0)), &k); b->p[b->np][0] = k.x; b->p[b->np++][1] = k.z; }
}
int trm_box(const TBox **o) { *o = bx_; return Mi ? nbx : 0; }

/* ---------------------------------------------------------------- pasażerowie */
enum { TP_WAIT, TP_ARRIVE, TP_BOARD, TP_SEAT, TP_RIDE, TP_OUT, TP_LEAVE };
typedef struct { int ped, st, sta, tr, slot, np, ip, in, sit; float a, b, y, yaw, spd, t, wait, blk, pa[6][2]; } Tp; /* a wzdłuż, b w prawo: względem miejsca wagonu na przystanku albo samego wagonu */
#define NTP 34
static Tp tp[NTP]; static int ntp; static unsigned rs_ = 90127;
static int rnd(int n) { rs_ = rs_ * 1103515245u + 12345u; return (int)((rs_ >> 16) % (unsigned)n); }
#define NSL 17
static void slot(int k, float *x, float *z, float *yaw, int *sit) {
  if (k < 14) { *x = -1.74f + (k % 7) * 0.58f; *z = k < 7 ? -0.495f : 0.495f; *yaw = k < 7 ? 0 : PI_F; *sit = 1; }
  else { static const float S[3][3] = {{-0.9f, 0.06f, 0.5f}, {1.2f, -0.06f, PI_F - 0.6f}, {-2.42f, 0.12f, 1.9f}}; *x = S[k - 14][0]; *z = S[k - 14][1]; *yaw = S[k - 14][2]; *sit = 0; }
}
static int slot_free(int t, int k) { float x, z, y; int s; for (int i = 0; i < ntp; i++) if (tp[i].tr == t && tp[i].slot == k) return 0; slot(k, &x, &z, &y, &s); return !(He.sit && He.tr == t && s && fabsf(He.lx - x) < 0.3f && (He.lz > 0) == (z > 0)); }
static int slot_pick(int t) { for (int q = 0, o = rnd(14); q < NSL; q++) { int k = q < 14 ? (o + q * 5) % 14 : q; if (slot_free(t, k)) return k; } return -1; }
static void place(Tp *p, int jump) {
  V3 w; float yaw, h; int mv = p->np > p->ip && p->wait <= 0;
  if (p->in) { float o[3], q[3]; h = p->b > 0.62f ? TW_STP + (TW_FLR - TW_STP) * CLAMP((0.74f - p->b) / 0.12f, 0, 1) : TW_FLR; p->y = jump ? h : p->y + (h - p->y) * 0.22f; kxlv_world(Tm.lv, Tt[p->tr].fr, p->a, p->y, p->b, o); kxlv_world(Tm.lv, Tt[p->tr].fr, p->a + sinf(p->yaw), p->y, p->b + cosf(p->yaw), q); w = v3(o[0], o[1], o[2]); yaw = atan2f(q[0] - o[0], q[2] - o[2]); }
  else { const TStop *S = &Tm.stop[p->sta]; w = stop_pt(S, p->a, p->b); h = mi_ground(w.x, S->y + 0.4f, w.z); p->y = jump ? h : p->y + (h - p->y) * 0.22f; w.y = p->y; float u = sinf(p->yaw), l = cosf(p->yaw); yaw = atan2f(S->dx * u - S->dz * l, S->dz * u + S->dx * l); }
  people_rail_set(p->ped, w, yaw, mv ? 1 : p->sit ? 2 : 0, jump);
}
static int tp_new(int st) {
  if (ntp >= NTP || ntp >= g_pedBudget * 34 / 78) return -1;
  int id = people_rail_new((unsigned)rnd(32000) * 65536u + (unsigned)rnd(65536)); if (id < 0) return -1;
  Tp *p = &tp[ntp]; memset(p, 0, sizeof *p); p->ped = id; p->st = st; p->slot = p->tr = p->sta = -1; p->spd = people_rail_speed(id); return ntp++;
}
static void tp_drop(int i, int street) { people_rail_free(tp[i].ped, street); tp[i] = tp[--ntp]; }
static void go(Tp *p, int n, const float (*q)[2]) { p->np = n; p->ip = 0; memcpy(p->pa, q, sizeof(float[2]) * (size_t)n); }
static int walk(Tp *p) {
  if (p->ip >= p->np) return 1;
  if (p->wait > 0) { p->wait -= DT; return 0; }
  float da = p->pa[p->ip][0] - p->a, db = p->pa[p->ip][1] - p->b, d = hypotf(da, db), st = p->spd * DT * (p->b > 0.6f && p->b < 1.0f ? 0.7f : 1); if (d < st + 0.01f) { p->a = p->pa[p->ip][0]; p->b = p->pa[p->ip][1]; p->ip++; return p->ip >= p->np; }
  float yaw = atan2f(da, db), k = yaw - p->yaw; while (k > PI_F) k -= 2 * PI_F; while (k < -PI_F) k += 2 * PI_F; p->yaw += CLAMP(k, -7 * DT, 7 * DT); p->a += da / d * st; p->b += db / d * st; return 0;
}
static void turn(Tp *p, float yaw) { float k = yaw - p->yaw; while (k > PI_F) k -= 2 * PI_F; while (k < -PI_F) k += 2 * PI_F; p->yaw += CLAMP(k * 0.12f, -5 * DT, 5 * DT); }
static void to_frame(Tp *p, int in) {
  float o[3], q[3]; const TStop *S = &Tm.stop[p->sta]; int fr = Tt[p->tr].fr;
  if (in) { V3 w = stop_pt(S, p->a, p->b), f = v3(S->dx * sinf(p->yaw) - S->dz * cosf(p->yaw), 0, S->dz * sinf(p->yaw) + S->dx * cosf(p->yaw)); kxlv_local(Tm.lv, fr, w.x, p->y, w.z, o); kxlv_local(Tm.lv, fr, w.x + f.x, p->y, w.z + f.z, q); p->a = o[0]; p->b = o[2]; p->y = o[1]; p->yaw = atan2f(q[0] - o[0], q[2] - o[2]); p->in = 1; }
  else { kxlv_world(Tm.lv, fr, p->a, p->y, p->b, o); kxlv_world(Tm.lv, fr, p->a + sinf(p->yaw), p->y, p->b + cosf(p->yaw), q); float dx = o[0] - S->x, dz = o[2] - S->z, ex = q[0] - o[0], ez = q[2] - o[2]; p->a = dx * S->dx + dz * S->dz; p->b = -dx * S->dz + dz * S->dx; p->y = o[1]; p->yaw = atan2f(ex * S->dx + ez * S->dz, -ex * S->dz + ez * S->dx); p->in = 0; }
}
static int na_przystanku(int t) { const KxrlTrain *q = &Tm.R.t[t]; return q->at < 0 ? -1 : Tm.R.leg[q->leg].stop[q->at].id; }
static int miejsce(int sta, float *a, float *b, int skip) { /* wolne miejsce przy przystanku, poza słupkami i latarniami */
  const TStop *S = &Tm.stop[sta]; for (int n = 0; n < 8; n++) {
    *a = -2.9f + rnd(100) * 0.052f; *b = S->isl ? S->b + (rnd(100) - 50) * 0.0022f : S->b + rnd(100) * 0.0075f; if (S->isl) *a = -3.0f + rnd(100) * 0.055f; int zle = 0;
    for (int i = 0; i < ntp && !zle; i++) if (i != skip && !tp[i].in && tp[i].sta == sta && tp[i].st <= TP_ARRIVE) { float *q = tp[i].np ? tp[i].pa[tp[i].np - 1] : &tp[i].a; zle = hypotf(q[0] - *a, q[1] - *b) < 0.46f; }
    V3 w = stop_pt(S, *a, *b); if (!zle && !world_solid_at(w.x, w.z)) return 1; }
  return 0;
}
static int wasNear[4] = {-1, -1, -1, -1};
static void tp_tick(void) {
  float X = W.px, Z = W.pz; int nr[4], nn = 0; static float arr;
  for (int i = 0; i < Tm.nstop && nn < 4; i++) if (fabsf(Tm.stop[i].x - X) < 46 && fabsf(Tm.stop[i].z - Z) < 46) nr[nn++] = i;
  for (int i = 0; i < ntp; i++) if (!people_rail_ok(tp[i].ped)) { tp[i] = tp[--ntp]; i--; }
  for (int i = 0; i < ntp; i++) { Tp *p = &tp[i]; float x, z; if (p->in) { float o[3]; kxlv_world(Tm.lv, Tt[p->tr].fr, 0, 0, 0, o); x = o[0]; z = o[2]; } else { x = Tm.stop[p->sta].x; z = Tm.stop[p->sta].z; } if (hypotf(x - X, z - Z) > (p->in ? 48 : 70)) { tp_drop(i, 0); i--; } }
  arr -= DT;
  for (int j = 0; j < nn; j++) {
    int sta = nr[j], first = 1, n = 0, want = (int)(5 * people_crowd() + 0.4f); const TStop *S = &Tm.stop[sta]; for (int k = 0; k < 4; k++) if (wasNear[k] == sta) first = 0;
    for (int i = 0; i < ntp; i++) n += !tp[i].in && tp[i].sta == sta && tp[i].st <= TP_ARRIVE;
    for (int q = 0; q < (first ? want : 1) && n < want && (first || arr <= 0); q++) {
      float a, b; if (!miejsce(sta, &a, &b, -1)) break; int i = tp_new(first ? TP_WAIT : TP_ARRIVE); if (i < 0) break; Tp *p = &tp[i]; p->sta = sta; p->a = a; p->b = b; p->yaw = PI_F + (rnd(100) - 50) / 70.0f; n++;
      if (!first) { float q3[3][2] = {{3.75f, S->kb + 0.5f}, {3.75f, b}, {a, b}}; if (S->isl) { p->a = 3.75f + rnd(3); p->b = S->kb + 1.2f; go(p, 3, (const float (*)[2])q3); } else { p->a = a + (rnd(2) ? 1 : -1) * (5 + rnd(4)); p->b = S->kb + 1.25f; float q2[2][2] = {{a, S->kb + 1.2f}, {a, b}}; go(p, 2, (const float (*)[2])q2); } p->yaw = p->a > a ? -PI_F / 2 : PI_F / 2; }
      place(p, 1); arr = 1.8f + rnd(40) / 10.0f;
    }
  }
  for (int k = 0; k < 4; k++) wasNear[k] = k < nn ? nr[k] : -1;
  for (int t = 0; t < Tm.R.nt; t++) { /* pasażerowie i obsługa w wagonach w pobliżu */
    float o[3]; kxlv_world(Tm.lv, Tt[t].fr, 0, 0, 0, o); float d = hypotf(o[0] - X, o[2] - Z);
    if (d < 44 && !Tt[t].shown) { Tt[t].shown = 1; int n = (int)((2 + rnd(6)) * people_crowd() + 0.5f); for (int i = 0; i < n; i++) { int s = slot_pick(t), id; if (s < 0 || (id = tp_new(TP_RIDE)) < 0) break; Tp *p = &tp[id]; p->tr = t; p->slot = s; p->in = 1; slot(s, &p->a, &p->b, &p->yaw, &p->sit); place(p, 1); } }
    if (d > 54) Tt[t].shown = 0;
    for (int c = 0; c < 2; c++) {
      int *id = &Tt[t].crew[c]; if (*id >= 0 && !people_rail_ok(*id)) *id = -1;
      if (*id >= 0 && d > 42) { people_rail_free(*id, 0); *id = -1; }
      if (*id < 0 && d < 34) { Osoba q; memset(&q, 0, sizeof q); q.seed = 7001u + (unsigned)t * 131u + (unsigned)c * 57u; q.kind = VK_WORKER; q.job = J_WORKER; q.res = -1; *id = people_in_new(&q, 1, c ? (t & 1 ? "konduktor" : "konduktor2") : "motorniczy"); if (*id >= 0) { people_in_role(*id, c ? "konduktor" : "motorniczy"); if (!c) people_in_act(*id, human_clip("lean_rail"), PR_NONE, 0); } }
      if (*id >= 0) { float lx = c ? -2.36f : 2.70f, lz = c ? -0.44f : -0.24f, yw = c ? 0.35f : PI_F / 2, w[3], q[3]; if (c && He.tr == t && He.lx < -1.6f) yw = atan2f(He.lx - lx, He.lz - lz); kxlv_world(Tm.lv, Tt[t].fr, lx, TW_FLR, lz, w); kxlv_world(Tm.lv, Tt[t].fr, lx + sinf(yw), TW_FLR, lz + cosf(yw), q); people_rail_set(*id, v3(w[0], w[1], w[2]), atan2f(q[0] - w[0], q[2] - w[2]), 0, 0); }
    }
  }
  for (int i = 0; i < ntp; i++) {
    Tp *p = &tp[i]; p->t += DT;
    switch (p->st) {
      case TP_ARRIVE: if (Tm.stop[p->sta].isl && p->ip == 1 && p->b > 2.0f && cars_coming(stop_pt(&Tm.stop[p->sta], p->a, p->b - 0.7f).x, stop_pt(&Tm.stop[p->sta], p->a, p->b - 0.7f).z, 2.0f) && p->b > Tm.stop[p->sta].kb) p->wait = 0.1f; if (walk(p)) { p->st = TP_WAIT; p->np = 0; } break;
      case TP_WAIT: turn(p, PI_F - 0.35f + 0.35f * sinf(p->t * 0.13f + p->ped));
        for (int t = 0; t < Tm.R.nt; t++) { const KxrlTrain *q = &Tm.R.t[t]; if (q->state != KXRL_OPEN || na_przystanku(t) != p->sta || q->tm > 5 || q->tm < 0.7f + (p->ped % 7) * 0.3f || (p->ped + (int)p->t / 50) % 6 == 0) continue;
          if ((p->slot = slot_pick(t)) < 0) break; float off = Tm.stop[p->sta].isl ? 1.1f : 1.45f, q2[2][2] = {{TW_D0, off}, {TW_D0, 0.90f}}; p->tr = t; go(p, 2, (const float (*)[2])q2); p->st = TP_BOARD; break; }
        break;
      case TP_BOARD: { const KxrlTrain *q = &Tm.R.t[p->tr];
        if (q->state != KXRL_OPEN && q->state != KXRL_OPENING && p->b > 1.05f) { p->st = TP_ARRIVE; p->tr = p->slot = -1; float a, b; if (!miejsce(p->sta, &a, &b, i)) { a = p->a; b = Tm.stop[p->sta].b; } float q1[1][2] = {{a, b}}; go(p, 1, (const float (*)[2])q1); break; }
        if (p->ip == 1) for (int j = 0; j < ntp; j++) if (j != i && tp[j].tr == p->tr && ((tp[j].st == TP_BOARD && tp[j].ip == 1 && tp[j].b < p->b - 0.02f) || (tp[j].st == TP_SEAT && tp[j].ip == 0))) { p->wait = 0.05f; break; }
        if (p->ip == 0) for (int j = 0; j < ntp; j++) if (j != i && tp[j].tr == p->tr && tp[j].st == TP_BOARD && hypotf(tp[j].a - p->a, tp[j].b - p->b) < 0.36f && hypotf(tp[j].a - TW_D0, tp[j].b - 1.1f) < hypotf(p->a - TW_D0, p->b - 1.1f)) { p->wait = 0.05f; break; }
        if (walk(p)) { float x, z, y; int s; to_frame(p, 1); slot(p->slot, &x, &z, &y, &s); float q4[4][2] = {{TW_D0, 0.30f}, {-2.14f, 0.02f}, {x, 0.02f}, {x, s ? (z > 0 ? 0.30f : -0.30f) : z}}; go(p, 4, (const float (*)[2])q4); p->st = TP_SEAT; } break; }
      case TP_SEAT: if (walk(p)) { slot(p->slot, &p->a, &p->b, &p->yaw, &p->sit); p->np = 0; p->st = TP_RIDE; p->t = 0; } break;
      case TP_RIDE: { const KxrlTrain *q = &Tm.R.t[p->tr]; if (q->state == KXRL_OPENING && q->door > 0.9f && rnd(100) < (p->t > 45 ? 14 : 3)) { p->sta = na_przystanku(p->tr); p->sit = 0; p->st = TP_OUT; float q4[4][2] = {{p->a, p->b > 0 ? 0.20f : -0.20f}, {2.14f, 0.0f}, {TW_D1, 0.22f}, {TW_D1, 0.92f}}; go(p, 4, (const float (*)[2])q4); p->wait = 0.05f + rnd(100) / 90.0f; } } break;
      case TP_OUT: if (Tm.R.t[p->tr].state == KXRL_RUN) { p->st = TP_SEAT; float x, z, y; int s; slot(p->slot, &x, &z, &y, &s); float q2[2][2] = {{x, 0}, {x, s ? (z > 0 ? 0.30f : -0.30f) : z}}; go(p, 2, (const float (*)[2])q2); break; }
        if (p->ip < 3) for (int j = 0; j < ntp; j++) if (j != i && tp[j].tr == p->tr && tp[j].st == TP_OUT && tp[j].a > p->a + 0.02f && hypotf(tp[j].a - p->a, tp[j].b - p->b) < 0.34f) { p->wait = 0.05f; break; }
        if (walk(p)) { const TStop *S = &Tm.stop[p->sta]; to_frame(p, 0); p->tr = p->slot = -1; if (S->isl) { float q4[4][2] = {{3.0f, S->b}, {3.75f, S->b}, {3.75f, S->kb + 0.6f}, {4.6f, S->kb + 1.3f}}; go(p, 4, (const float (*)[2])q4); } else { float q3[3][2] = {{TW_D1 + 0.25f, 1.5f}, {TW_D1 + 0.5f, S->kb + 0.5f}, {TW_D1 + (rnd(2) ? 2.0f : -2.4f), S->kb + 1.3f}}; go(p, 3, (const float (*)[2])q3); } p->st = TP_LEAVE; }
        break;
      case TP_LEAVE: if (Tm.stop[p->sta].isl && p->ip == 2 && p->b < 1.7f && cars_coming(stop_pt(&Tm.stop[p->sta], p->a, 2.7f).x, stop_pt(&Tm.stop[p->sta], p->a, 2.7f).z, 2.0f)) p->wait = 0.1f;
        if (walk(p)) { tp_drop(i, 1); i--; continue; } break;
    }
    if (p->np > p->ip && p->wait <= 0) { V3 w; float yw; if (people_rail_at(p->ped, &w, &yw)) { float dx = W.px - w.x, dz = W.pz - w.z, d = hypotf(dx, dz); int in = d < 0.5f && fabsf(W.gy - w.y) < 0.6f && (dx * sinf(yw) + dz * cosf(yw)) > 0; if (in && p->blk < 0.9f) { p->wait = 0.05f; p->blk += DT * 2; } else if (!in) p->blk = fmaxf(0, p->blk - DT * 0.5f); } }
    place(p, 0);
  }
}
int trm_people_push(float *x, float *z, float y, float r) {
  int hit = 0; for (int i = 0; i < ntp + 2; i++) { V3 w; float yw; int id = i < ntp ? tp[i].ped : He.tr >= 0 ? Tt[He.tr].crew[i - ntp] : -1; if (id < 0 || !people_rail_at(id, &w, &yw) || fabsf(w.y - y) > 0.7f) continue; float dx = *x - w.x, dz = *z - w.z, d = hypotf(dx, dz), m = (r + (i < ntp && tp[i].sit ? 0.09f : 0.11f)) * (i < ntp && tp[i].blk > 0.9f ? 0.5f : 1); if (d < m && d > 1e-4f) { *x += dx / d * (m - d); *z += dz / d * (m - d); hit = 1; } }
  return hit;
}

/* ---------------------------------------------------------------- krok */
static void pose_all(int jump) { for (int t = 0; t < Tm.R.nt; t++) { KxrlPose p; kxrl_car(&Tm.R, t, 0, 1, &p); if (jump) kxlv_jump(Tm.lv, Tt[t].fr, p.x, p.y, p.z, p.yaw, p.slope); else kxlv_pose(Tm.lv, Tt[t].fr, p.x, p.y, p.z, p.yaw, p.slope); kxlv_enable(Tm.lv, Tt[t].door, Tm.R.t[t].door < 0.55f); } }
static int bilety(void) { return var_find("TRAM_BILETY", 1); }
static void konduktor(const char *s) { if (He.tr >= 0 && Tt[He.tr].crew[1] >= 0) people_in_look(Tt[He.tr].crew[1], 3); people_say("KONDUKTOR", s); }
static const TLine *linia_t(int t) { for (int i = 0; i < TR_LIN; i++) if (Tm.line[i].axis >= 0 && Tm.line[i].leg == Tm.R.t[t].leg) return &Tm.line[i]; return &Tm.line[0]; }
static void bryly(void) { /* wagony w pobliżu są twarde dla aut */
  for (int t = 0; t < Tm.R.nt; t++) {
    KxBody *b = Tt[t].phys >= 0 ? kxp_body(Tt[t].phys) : NULL; if (b && b->user != (void *)&Tt[t]) { b = NULL; Tt[t].phys = -1; }
    KxrlPose p, q; kxrl_car(&Tm.R, t, 0, 1, &p); float d = hypotf(p.x - W.px, p.z - W.pz); if (d > 55) { if (b) kxp_remove(Tt[t].phys); Tt[t].phys = -1; continue; }
    V3 c = v3(p.x, p.y + 0.82f, p.z); if (!b) { int id = kxp_box(c, v3(TW_L - 0.04f, 0.60f, TW_W), 0, p.yaw); if (id < 0) continue; Tt[t].phys = id; b = kxp_body(id); b->user = &Tt[t]; b->walkIn = 1; }
    kxrl_car(&Tm.R, t, 0, 0, &q); float w = p.yaw - q.yaw; while (w > PI_F) w -= 2 * PI_F; while (w < -PI_F) w += 2 * PI_F; b->p = c; kxp_set_yaw(Tt[t].phys, p.yaw); b->v = v3((p.x - q.x) * 60, 0, (p.z - q.z) * 60); b->w = v3(0, w * 60, 0);
  }
}
void trm_update(void) {
  if (!Tm.lv || !Tm.R.nt || !Mi) return;
  static int first = 1; if (first) { first = 0; pose_all(1); }
  int foot = car_player() < 0 && !W.ride, was = He.tr; KxlvHit h; He.tr = -1;
  if (foot && kxlv_ground(Tm.lv, W.px, W.gy + 0.02f, W.pz, 0.1f, &h) && h.frame && fabsf(h.y - W.gy) < 0.14f) for (int t = 0; t < Tm.R.nt; t++) if (Tt[t].fr == h.frame) He.tr = t;
  if (He.tr >= 0) { float o[3]; kxlv_local(Tm.lv, Tt[He.tr].fr, W.px, W.gy, W.pz, o); if (!He.sit) { He.lx = o[0]; He.lz = o[2]; } }
  nbx = 0;
  for (int t = 0; t < Tm.R.nt; t++) {
    KxrlTrain *q = &Tm.R.t[t]; q->hold = 0; patrz(t); if (q->state != KXRL_OPEN && q->state != KXRL_CLOSING) continue;
    if (foot) { float o[3]; kxlv_local(Tm.lv, Tt[t].fr, W.px, W.gy, W.pz, o); if (o[1] > -0.3f && o[1] < 0.8f && o[2] > 0.42f && o[2] < 1.15f && (fabsf(o[0] - TW_D0) < 0.5f || fabsf(o[0] - TW_D1) < 0.5f)) q->hold = 1; }
    for (int i = 0; i < ntp && !q->hold; i++) if (tp[i].tr == t && ((tp[i].st == TP_BOARD && tp[i].b < 1.9f) || (tp[i].st == TP_SEAT && tp[i].ip == 0) || (tp[i].st == TP_OUT && tp[i].ip >= 2))) q->hold = 1;
  }
  kxrl_step(&Tm.R, DT); pose_all(0); bryly();
  if (He.tr >= 0) {
    if (He.sit) { if (!W.seated) He.sit = 0; else { W.ppx = W.px; W.ppz = W.pz; float y = W.gy, x = W.standX, z = W.standZ; kxlv_carry(Tm.lv, Tt[He.tr].fr, &x, &y, &z, NULL); W.standX = x; W.standZ = z; } }
    float y = W.gy; kxlv_carry(Tm.lv, Tt[He.tr].fr, &W.px, &y, &W.pz, &W.yaw); W.gy = y; He.off = 0;
  } else { He.sit = 0; if ((He.off += DT) > 6) He.paid = He.warned = 0, He.last = -1; }
  if (He.hitT > 0) He.hitT -= DT;
  if (foot && He.tr < 0) for (int i = 0; i < nbx; i++) { /* najechał na gracza */
    int t = bx_[i].t; float o[3], w[3]; kxlv_local(Tm.lv, Tt[t].fr, W.px, W.gy, W.pz, o); if (o[1] < -0.4f || o[1] > 0.12f || fabsf(o[0]) > TW_L + 0.22f || fabsf(o[2]) > TW_W + 0.12f) continue;
    float v = Tm.R.t[t].v; if (o[0] > TW_L - 0.2f) o[0] = TW_L + 0.24f; else o[2] = o[2] < 0 ? -TW_W - 0.14f : TW_W + 0.14f; kxlv_world(Tm.lv, Tt[t].fr, o[0], o[1], o[2], w); W.px = w[0]; W.pz = w[2]; if (v > 0.9f && He.hitT <= 0) { He.hitT = 1.5f; world_hurt_player((int)(8 + v * 7)); sfx_play(SFX_PUNCH); W.vx += (w[0] - W.ppx) * 6; }
  }
  /* konduktor: bilet i przystanki */
  static char sb[112]; int bi = bilety();
  if (He.tr >= 0) {
    const KxrlTrain *q = &Tm.R.t[He.tr]; const KxrlLeg *l = &Tm.R.leg[q->leg]; int n = kxrl_next(&Tm.R, He.tr); static int pst = -1, ptr = -1;
    if (He.tr != He.last) { He.last = He.tr; He.paid = He.warned = 0; }
    if (was != He.tr && !He.paid && !He.warned) { He.warned = 1; snprintf(sb, sizeof sb, bi >= 0 && H.vars[bi] > 0 ? "Proszę bilet do skasowania." : "Bilet poproszę! Karnet na czternaście przejazdów: dolar."); konduktor(sb); }
    if (ptr == He.tr && pst != q->state) {
      if (q->state == KXRL_RUN && pst == KXRL_READY && n >= 0) { if (!He.paid) konduktor(He.warned++ < 2 ? "Szanowny panie, za jazdę się płaci. Tutaj, na pomoście." : "Bilet albo spacer. Nie będę powtarzał."); else { snprintf(sb, sizeof sb, "Następny przystanek: %s.", Tm.stop[l->stop[n].id].name); konduktor(sb); } }
      if (q->state == KXRL_OPENING && q->at >= 0) { snprintf(sb, sizeof sb, "%s! Wysiadanie przodem.", Tm.stop[l->stop[q->at].id].name); konduktor(sb); }
    }
    pst = q->state; ptr = He.tr;
  }
  for (int i = 0; i < nbx; i++) { int t = bx_[i].t; const KxrlTrain *q = &Tm.R.t[t]; float d = hypotf(bx_[i].x - g_camPos.x, bx_[i].z - g_camPos.z); if (q->state != Tt[t].st) { if (d < 30) { if (q->state == KXRL_OPENING || q->state == KXRL_CLOSING) sfx_play_pan(SFX_DOOR, 0.35f / (1 + d * 0.12f), 0); if (q->state == KXRL_RUN && Tt[t].st == KXRL_READY) sfx_play_pan(SFX_BELL, 0.45f / (1 + d * 0.12f), 0); } Tt[t].st = (u8)q->state; } }
  He.sta = -1; if (foot && He.tr < 0) { float bd = 5.5f; for (int i = 0; i < Tm.nstop; i++) { const TStop *S = &Tm.stop[i]; if (fabsf(S->x - W.px) + fabsf(S->z - W.pz) > 16) continue; float dx = W.px - S->x, dz = W.pz - S->z, a = dx * S->dx + dz * S->dz, b = -dx * S->dz + dz * S->dx, d = fabsf(a) * 0.8f + fabsf(b - S->b); if (b > 0.7f && d < bd) { bd = d; He.sta = i; } } }
  tp_tick();
}
int trm_hero(void) { return Mi ? He.tr : -1; }

/* ---------------------------------------------------------------- obsługa gracza */
static int przy_konduktorze(void) { return He.tr >= 0 && hypotf(He.lx + 2.36f, He.lz + 0.44f) < 1.25f; }
static int seat_find(float *x, float *z, float *yaw) {
  float fx = sinf(W.yaw), fz = cosf(W.yaw), bd = 0.95f; int ok = 0; if (He.tr < 0) return 0;
  for (int k = 0; k < 14; k++) { float lx, lz, ly, o[3], q[3]; int s, fr = Tt[He.tr].fr; slot(k, &lx, &lz, &ly, &s); if (!slot_free(He.tr, k)) continue; kxlv_world(Tm.lv, fr, lx, TW_FLR, lz, o); float dx = o[0] - W.px, dz = o[2] - W.pz, d = hypotf(dx, dz); if (d > bd || (dx * fx + dz * fz) / (d + 1e-4f) < 0.5f) continue; bd = d; kxlv_world(Tm.lv, fr, lx + sinf(ly), TW_FLR, lz + cosf(ly), q); *x = o[0]; *z = o[2]; *yaw = atan2f(q[0] - o[0], q[2] - o[2]); He.ltx = lx; He.ltz = lz; ok = 1; }
  return ok;
}
int trm_use(void) {
  float x, z, y; int bi = bilety(); if (!Mi || He.tr < 0 || W.seated) return 0;
  if (!He.paid && przy_konduktorze() && bi >= 0) {
    static char b[96]; if (H.vars[bi] <= 0) { if (H.gold < 1) { He.paid = 1; konduktor("Ani centa? Dobra, jedź pan. Też kiedyś szukałem pracy."); return 1; } H.gold -= 1; H.vars[bi] = 14; sfx_play(SFX_CHEST); }
    H.vars[bi]--; He.paid = 1; sfx_play(SFX_PAPER); snprintf(b, sizeof b, "Dziękuję. Zostało przejazdów: %d. Proszę przejść do środka.", (int)H.vars[bi]); konduktor(b); return 1;
  }
  if (!seat_find(&x, &z, &y)) return 0;
  if (!He.paid) { konduktor("Najpierw bilet, potem siadanie."); return 1; }
  W.standX = W.px; W.standZ = W.pz; W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = y; W.pitch = 0; W.seatEye = 0.265f + 0.34f; W.seated = 1; He.sit = 1; He.lx = He.ltx; He.lz = He.ltz; return 1;
}
const char *trm_prompt(void) {
  float x, z, y; int bi; static char b[64]; if (!Mi || He.tr < 0 || W.seated) return NULL;
  if (!He.paid && przy_konduktorze() && (bi = bilety()) >= 0) { if (H.vars[bi] > 0) snprintf(b, sizeof b, "Skasuj bilet (zostało %d)", (int)H.vars[bi]); else snprintf(b, sizeof b, H.gold < 1 ? "Wytłumacz się konduktorowi" : "Kup karnet na 14 przejazdów ($1)"); return b; }
  return seat_find(&x, &z, &y) ? "Usiądź" : NULL;
}
const char *trm_info(void) {
  static char b[176]; if (!Mi) return NULL;
  if (He.tr >= 0) { const KxrlTrain *q = &Tm.R.t[He.tr]; const TLine *L = linia_t(He.tr); const KxrlLeg *l = &Tm.R.leg[q->leg]; int n = kxrl_next(&Tm.R, He.tr); if (q->at >= 0 && q->state != KXRL_RUN) { snprintf(b, sizeof b, "Przystanek %s", Tm.stop[l->stop[q->at].id].name); return b; } if (n < 0) return NULL; snprintf(b, sizeof b, "%s  •  kierunek %s  •  następny: %s", L->name, L->cel[trm_dir(L, q->s)], Tm.stop[l->stop[n].id].name); return b; }
  if (He.sta < 0) return NULL;
  static float tw = -9, eta; static int ts = -1; if (fabsf(g_time - tw) > 0.4f || ts != He.sta) { tw = g_time; ts = He.sta; const TLine *L = &Tm.line[Tm.stop[He.sta].line]; const KxrlLeg *l = &Tm.R.leg[L->leg]; eta = -1; for (int i = 0; i < l->nstop; i++) if (l->stop[i].id == He.sta) { int tr; eta = kxrl_eta(&Tm.R, L->leg, i, &tr); } }
  const TStop *S = &Tm.stop[He.sta]; const TLine *L = &Tm.line[S->line]; int s = (int)(eta / 5 + 0.5f) * 5; const char *c = L->cel[trm_dir(L, S->s)];
  if (eta < 0) snprintf(b, sizeof b, "Przystanek %s  •  %s", S->name, c); else if (eta <= 0) snprintf(b, sizeof b, "%s  •  tramwaj do: %s  •  wsiadanie z tyłu", S->name, c); else if (eta < 7) snprintf(b, sizeof b, "%s  •  %s: podjeżdża", S->name, c); else snprintf(b, sizeof b, "%s  •  %s za %d:%02d", S->name, c, s / 60, s % 60);
  return b;
}
int trm_src(int i, float *x, float *y, float *z, float *v, float *turnK, int *in) {
  if (!Mi || i >= Tm.R.nt) return 0; KxrlPose p; kxrl_car(&Tm.R, i, 0, 1, &p); *x = p.x; *y = p.y; *z = p.z; *v = Tm.R.t[i].v; KxrlPt a, b; const KxrlLeg *l = &Tm.R.leg[Tm.R.t[i].leg]; kxrl_leg_at(l, Tm.R.t[i].s, &a); kxrl_leg_at(l, Tm.R.t[i].s - 5, &b); *turnK = fabsf(a.dx * b.dz - a.dz * b.dx) * 0.8f; *in = He.tr == i; return 1;
}
int trm_dry(int i, KxrlPose *p) { if (!Mi || i >= nbx) return 0; kxrl_car(&Tm.R, bx_[i].t, 0, CLAMP(g_alpha, 0, 1), p); return 1; }

/* ---------------------------------------------------------------- rysowanie */
void trm_draw(void) {
  if (!Tm.lv || !Mi) return;
  trm_models(); V3 c = g_camPos; float al = CLAMP(g_alpha, 0, 1), nk = g_nightK; int sh = r_shadow_active();
  for (int t = 0; t < Tm.R.nt; t++) {
    const KxrlTrain *q = &Tm.R.t[t]; KxrlPose p; kxrl_car(&Tm.R, t, 0, al, &p); float d = hypotf(p.x - c.x, p.z - c.z); if (d > (sh ? 52 : g_viewFar + 6) || !r_visible_sphere(p.x, p.y + 1.2f, p.z, 3.9f)) continue;
    float sw = (sinf(g_time * 4.1f + t * 2) * 0.006f + sinf(g_time * 9.3f + t) * 0.002f) * fminf(1, q->v * 0.3f); M4 M = m4_mul(m4_mul(m4_translate(p.x, p.y, p.z), m4_roty(p.yaw)), m4_mul(m4_rotz(atanf(p.slope)), m4_rotx(sw))); float cs = cosf(p.yaw), sn = -sinf(p.yaw);
    if (d > (sh ? 24 : g_cfg.detail < 0.7f ? 30 : 44)) r_draw(&tr_mesh[TM_FAR], &M, 0);
    else {
      r_draw(&tr_mesh[TM_BODY], &M, 0); if (!sh || sh == 3) r_draw(&tr_mesh[TM_IN], &M, 0);
      const TLine *L = linia_t(t); if (!sh && d < 32) r_draw(&tr_sign[L - Tm.line][trm_dir(L, q->s)], &M, 0);
      if (!sh) auto_pane_wet(q->v, 200 + t, d < 24);
      float o = q->door * q->door * (3 - 2 * q->door); for (int k = 0; k < 2; k++) { M4 D = m4_mul(M, m4_mul(m4_translate(TW_D1 + (k ? TW_DW : -TW_DW), 0, 0.665f), m4_roty(k ? PI_F - o * 1.45f : o * 1.45f))); r_draw(&tr_mesh[TM_DOOR], &D, 0); if (!sh) r_draw_glass(&tr_mesh[TM_DGLASS], &D, 0x1CFFFFFF); }
      if (!sh) { r_draw_glass(&tr_mesh[TM_GLASS], &M, 0x1CFFFFFF); r_glass_wet(NULL); if (d < 26) for (int e = -1; e <= 1; e += 2) { float lk = 0.30f + 1.9f * nk; r_light(p.x + cs * e * 1.25f, p.y + 1.55f, p.z + sn * e * 1.25f, lk, 0.80f * lk, 0.50f * lk, 3.0f); } }
    }
    { /* pałąk z krążkiem: od dachu do przewodu, który biegnie nad osią toru */
      KxrlPt w; kxrl_leg_at(&Tm.R.leg[q->leg], q->ps + (q->s - q->ps) * al - 5.75f, &w); V3 b = v3(p.x + cs * 0.15f, p.y + 1.98f, p.z + sn * 0.15f), e = v3(w.x, w.y + TW_WIRE - 0.02f, w.z), u = v3sub(e, b); float l = v3len(u), h = hypotf(u.x, u.z);
      if (d < 60) { M4 D = m4_mul(m4_mul(m4_translate(b.x, b.y, b.z), m4_roty(atan2f(-u.z, u.x))), m4_mul(m4_rotz(atan2f(u.y, h)), m4_scale(l, 1, 1))); r_draw(&tr_mesh[TM_POLE], &D, 0); }
      if (!sh && q->v > 0.5f && (nk > 0.2f || g_wx.wet > 0.3f) && fmodf(g_time * 1.7f + t * 0.37f, 1) < 0.05f) { r_glow(e.x, e.y, e.z, 0.22f, 0.8f, 1.1f, 2.0f); if (d < 40) r_light(e.x, e.y - 0.1f, e.z, 0.6f, 0.9f, 1.8f, 4); }
    }
    if (sh) continue;
    float L = TW_L + 0.06f; V3 hl = v3(p.x + cs * L, p.y + 0.74f, p.z + sn * L); if ((c.x - hl.x) * cs + (c.z - hl.z) * sn > 0) r_glow(hl.x, hl.y, hl.z, 0.30f + 0.14f * nk, 1.25f, 1.05f, 0.70f); if (nk > 0.3f && d < 48) r_light(hl.x + cs * 2.2f, hl.y - 0.1f, hl.z + sn * 2.2f, 1.5f * nk, 1.25f * nk, 0.85f * nk, 6.5f);
    V3 tl = v3(p.x - cs * L + sn * 0.42f, p.y + 0.78f, p.z - sn * L - cs * 0.42f); if ((c.x - tl.x) * cs + (c.z - tl.z) * sn < 0) r_glow(tl.x, tl.y, tl.z, 0.13f, 1.0f, 0.10f, 0.05f);
  }
}

/* ---------------------------------------------------------------- próby */
static void skip(float sec) { /* sec < 0: aż wagon podjedzie pod przystanek gracza */
  int n = sec < 0 ? 60 * 400 : (int)(sec * 60); while (ntp) tp_drop(0, 0); for (int i = 0; i < n; i++) { for (int t = 0; t < Tm.R.nt; t++) { Tm.R.t[t].hold = 0; Tm.R.t[t].ahead = 1e9f; } kxrl_step(&Tm.R, DT); if (sec < 0 && He.sta >= 0 && i % 30 == 0) { const TLine *L = &Tm.line[Tm.stop[He.sta].line]; const KxrlLeg *l = &Tm.R.leg[L->leg]; int tr = 0; float e = -1; for (int j = 0; j < l->nstop; j++) if (l->stop[j].id == He.sta) e = kxrl_eta(&Tm.R, L->leg, j, &tr); if (e > 4 && e < 9) break; } }
  for (int t = 0; t < Tm.R.nt; t++) Tt[t].shown = 0; for (int k = 0; k < 4; k++) wasNear[k] = -1; pose_all(1);
}
static void proba(float min) { /* sama kolej: wszystkie wagony jadą według świateł, żaden nie staje na dobre i żadne dwa się nie stykają */
  static double dr[TR_MAX]; static float idl[TR_MAX], mxi; double t0 = kx_time_now(); memset(dr, 0, sizeof dr); memset(idl, 0, sizeof idl); mxi = 0; int n = (int)(min * 3600), styk = 0, sw = W.time, czerw = 0, st = 0; float px = W.px; W.px = -5000;
  for (int i = 0; i < n; i++) { W.time++; nbx = 0; for (int t = 0; t < Tm.R.nt; t++) { Tm.R.t[t].hold = 0; patrz(t); }
    static float ps[TR_MAX]; for (int t = 0; t < Tm.R.nt; t++) ps[t] = Tm.R.t[t].s; kxrl_step(&Tm.R, DT);
    for (int t = 0; t < Tm.R.nt; t++) { const KxrlTrain *q = &Tm.R.t[t]; float m = q->s - ps[t]; if (m < -10) m += Tm.R.leg[q->leg].len; dr[t] += m; if (m < 1e-5f && q->state == KXRL_RUN) { idl[t] += DT; mxi = fmaxf(mxi, idl[t]); } else idl[t] = 0; const TLine *L = linia_t(t); for (int k = L->sig0; k < L->sig0 + L->nsig; k++) if (Tm.sig[k].s + 0.15f > ps[t] && Tm.sig[k].s + 0.15f <= q->s && m > 0 && Tm.sig[k].rule == 2) { st++; if (gr_light(Tm.sig[k].e, Tm.sig[k].d) == 0) { if (czerw++ < 4) printf("  czerwone: wagon %d v %.1f wolne %.1f, tor %.1f, poprzednia linia %.1f wcześniej, %.0f,%.0f\n", t, q->v, q->ahead, Tm.sig[k].s, k > L->sig0 ? Tm.sig[k].s - Tm.sig[k - 1].s : -1, Mi->road.node[Tm.sig[k].node].x, Mi->road.node[Tm.sig[k].node].z); } } }
    if (i % 60 == 0) for (int a = 0; a < Tm.R.nt; a++) for (int b = a + 1; b < Tm.R.nt; b++) { KxrlPt p[3], r[3]; for (int k = 0; k < 3; k++) { kxrl_leg_at(&Tm.R.leg[Tm.R.t[a].leg], Tm.R.t[a].s - k * 3.1f, &p[k]); kxrl_leg_at(&Tm.R.leg[Tm.R.t[b].leg], Tm.R.t[b].s - k * 3.1f, &r[k]); } if (fabsf(p[0].x - r[0].x) + fabsf(p[0].z - r[0].z) > 16) continue; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) if (hypotf(p[k].x - r[j].x, p[k].z - r[j].z) < 1.4f) { styk++; if (styk < 4) printf("  styk %d %d przy %.0f,%.0f\n", a, b, p[k].x, p[k].z); } } }
  double mn = 1e18, su = 0; for (int t = 0; t < Tm.R.nt; t++) { mn = fmin(mn, dr[t]); su += dr[t]; } W.px = px; W.time = sw; int zle = styk || czerw || mxi > 60 || mn < min * 30 || !Tm.R.nt;
  printf("tramwaje: %d wagonów, %.0f min, średnio %.1f/min, najwolniejszy %.1f/min, najdłuższy postój %.0f s, przejazdów przez światła %d (na czerwonym %d), stłuczek %d, %.1f s liczenia%s\n", Tm.R.nt, min, su / Tm.R.nt / min, mn / min, mxi, st, czerw, styk, kx_time_now() - t0, zle ? " BŁĄD" : ": OK"); int v = var_find("TEST_TRAMWAJE", 1); if (v >= 0) H.vars[v] = zle ? 2 : 1; pose_all(1);
}
int trm_bot(int goal) { /* idzie sam (klawisze ruchu): 1 na tylny pomost, 2 do środka na wolne miejsce, 3 przednimi drzwiami na chodnik */
  static int g, ip; if (goal < 0) return g; if (goal) { g = goal; ip = 0; } if (!g || !Tm.lv) return 0; int t = He.tr; static int cel = -1; float lx, lz, o[3];
  if (g == 1) { if (t >= 0) { cel = t; } else { cel = -1; for (int i = 0; i < Tm.R.nt; i++) if (Tm.R.t[i].state == KXRL_OPEN && na_przystanku(i) == He.sta && He.sta >= 0) cel = i; } if (cel < 0) return 0; kxlv_local(Tm.lv, Tt[cel].fr, W.px, W.gy, W.pz, o); if (o[2] > 1.05f && fabsf(o[0] - TW_D0) > 0.12f) { lx = TW_D0; lz = 1.25f; } else { lx = TW_D0; lz = 0.10f; } if (o[2] < 0.2f) { g = 0; return 0; } }
  else { if (t < 0) { g = 0; return 0; } cel = t; kxlv_local(Tm.lv, Tt[t].fr, W.px, W.gy, W.pz, o); if (g == 2) { static const float Q[2][2] = {{-2.14f, 0}, {-0.2f, 0}}; lx = Q[ip][0]; lz = Q[ip][1]; if (hypotf(o[0] - lx, o[2] - lz) < 0.14f && ++ip > 1) { g = 0; return 0; } }
    else { static const float Q[3][2] = {{2.14f, 0}, {TW_D1, 0.10f}, {TW_D1, 1.6f}}; if (ip == 2 && (Tm.R.t[t].state != KXRL_OPEN)) return 0; lx = Q[ip][0]; lz = Q[ip][1]; if (hypotf(o[0] - lx, o[2] - lz) < 0.14f && ip < 2) ip++; } }
  kxlv_world(Tm.lv, Tt[cel].fr, lx, TW_FLR, lz, o); W.yaw = atan2f(o[0] - W.px, o[2] - W.pz); W.pitch = 0; return 1;
}
static int blisko_gracza(void) { int i = 0; float bd = 1e9f; for (int k = 0; k < Tm.R.nt; k++) { KxrlPose p; kxrl_car(&Tm.R, k, 0, 1, &p); float d = hypotf(p.x - W.px, p.z - W.pz); if (d < bd) { bd = d; i = k; } } return i; }
void trm_debug(int n, char **t) { /* tramwaj | przystanek NR [strona] | wez | przewin SEK | proba MIN | bot CEL | yaw */
  if (n < 2) { printf("tramwaje: pasażerów %d, gracz wagon %d (%.2f %.2f, bilet %d) przystanek %s\n", ntp, He.tr, He.lx, He.lz, He.paid, He.sta >= 0 ? Tm.stop[He.sta].name : "-"); { const char *i = trm_info(); if (i) printf("  tablica: %s\n", i); } for (int i = 0; i < nbx; i++) { const KxrlTrain *q = &Tm.R.t[bx_[i].t]; printf("  wagon %d %s stan %d v %.1f wolne %.1f drzwi %.2f stoi %.0f przy %.1f,%.1f\n", bx_[i].t, linia_t(bx_[i].t)->name, q->state, q->v, q->ahead > 999 ? 999 : q->ahead, q->door, q->idle, bx_[i].x, bx_[i].z); } return; }
  if (!strcmp(t[1], "przystanek") && n > 2) { const TStop *S = &Tm.stop[CLAMP(atoi(t[2]), 0, Tm.nstop - 1)]; V3 p = stop_pt(S, -1.0f, S->isl ? S->b : S->kb + 0.8f); W.px = W.ppx = p.x; W.pz = W.ppz = p.z; W.vx = W.vz = W.jumpY = 0; city_stream(p.x, p.z, 1); W.gy = mi_ground(p.x, S->y + 0.4f, p.z); W.yaw = atan2f(S->dz, -S->dx); W.pitch = 0; cars_init_map(); people_map(); printf("przystanek: %s (%s, %s)\n", S->name, Tm.line[S->line].name, S->isl ? "wysepka" : "chodnik"); }
  else if (!strcmp(t[1], "lista")) for (int i = 0; i < Tm.nstop; i++) printf("  %d %s: %s %.0f,%.0f %s\n", i, Tm.line[Tm.stop[i].line].name, Tm.stop[i].name, Tm.stop[i].x, Tm.stop[i].z, Tm.stop[i].isl ? "wysepka" : "");
  else if (!strcmp(t[1], "przewin") && n > 2) skip((float)atof(t[2]));
  else if (!strcmp(t[1], "proba") && n > 2) proba((float)atof(t[2]));
  else if (!strcmp(t[1], "bot") && n > 2) trm_bot(atoi(t[2]));
  else if (!strcmp(t[1], "yaw") && n > 2 && He.tr >= 0) { KxrlPose p; kxrl_car(&Tm.R, He.tr, 0, 1, &p); W.yaw = PI_F / 2 + p.yaw + (float)atof(t[2]); W.pitch = n > 3 ? (float)atof(t[3]) : 0; } /* 0 = ku przodowi wagonu */
  else if (!strcmp(t[1], "oko") && n > 6) { int i = blisko_gracza(); KxrlPose p; kxrl_car(&Tm.R, i, 0, 1, &p); float a = (float)atof(t[2]), b = (float)atof(t[4]), c = cosf(p.yaw), s = -sinf(p.yaw), o[5] = {p.x + c * a - s * b, p.y + (float)atof(t[3]), p.z + s * a + c * b, PI_F / 2 + p.yaw + (float)atof(t[5]), (float)atof(t[6])}; world_debug_cam(o); } /* kamera względem najbliższego wagonu: wzdłuż, wysokość, w prawo, obrót od kierunku jazdy, pochylenie */
  else if (!strcmp(t[1], "w") && n > 4) { int i = blisko_gracza(); float o[3]; kxlv_world(Tm.lv, Tt[i].fr, (float)atof(t[2]), TW_FLR, (float)atof(t[3]), o); W.px = W.ppx = o[0]; W.pz = W.ppz = o[2]; W.gy = o[1]; W.jumpY = 0; He.paid = atoi(t[4]); He.last = i; He.warned = 1; } /* w X Z BILET: do wnętrza najbliższego wagonu */
}
int trm_var(const char *n) {
  if (!strcmp(n, "tramwaj")) return He.tr >= 0; if (!strcmp(n, "tprzystanek")) return He.sta >= 0; if (!strcmp(n, "tbot")) return trm_bot(-1); if (!strcmp(n, "tbilet")) return He.paid; if (!strcmp(n, "tsiedzi")) return He.sit;
  if (!strcmp(n, "tpodjechal")) { for (int i = 0; i < Tm.R.nt; i++) if (He.sta >= 0 && Tm.R.t[i].state == KXRL_OPEN && na_przystanku(i) == He.sta) return 1; return 0; }
  if (!strcmp(n, "tstoi")) return He.tr >= 0 && Tm.R.t[He.tr].state == KXRL_OPEN; return 0;
}
