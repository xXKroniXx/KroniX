/* Broń w widoku pierwszej osoby: wypalone modele (tools/props/bron.py) z ruchomymi częściami, dłonie bohatera ze szkieletem i rękawy marynarki.
 * Chwyty pochodzą z tools/people/chwyt.py (chwyty.h); przeładowanie to klucze dłoni i broni w czasie, a magazynek, nabój i bęben jadą w dłoni. */
#include "engine.h"
#include "assets.h"
#include "kx_hands.h"
#include "kx_anim.h"
#include "chwyty.h"

#define MMU (1.75f / 1900.0f) /* milimetr broni w jednostkach widoku z oczu */
enum { P_COLT, P_COLT_S, P_COLT_M, P_WIN, P_WIN_P, P_TOM, P_TOM_B, P_TOM_D, P_PIST, P_PIST_D, P_N };
static const char *const PNAME[P_N] = {"COLT", "COLT_S", "COLT_M", "WIN", "WIN_P", "TOMMY", "TOMMY_B", "TOMMY_D", "PIST", "PIST_D"};
static GMesh PART[P_N], AIMP[P_N], NOZL, SLEEVEX; /* SLEEVEX: rękaw przedłużony, gdy patrzy się z góry na wyciągniętą rękę */ /* AIMP: do celowania, bez kolby (oko jest tuż nad nią, zasłoniłaby pół ekranu) */
static GMesh HAND[2], SLEEVE[2], SHELL[3], FLASH; /* prawa, lewa; rękawy; na ziemi: łuska mosiężna, 12/70, magazynek */
static GMesh SLEEVEB[2]; static V3 ELB[2]; static float UPL[2]; /* rękaw zginany w łokciu (kierownica): łokieć w siatce i długość ramienia */
static M4 SLV[2]; /* rękaw osadzony na przedramieniu, układ dłoni w spoczynku */
static const KxHandRig RIG = {HAND_NB, HAND_PAR, HAND_PIV, HAND_TAIL, HAND_FLEX, HAND_AX, HAND_AC, HAND_PN, HAND_PAD, HAND_REST, HAND_RAD, HAND_PALM};
/* środek przekroju siatki na końcu osi z (od przodu albo od tyłu) */
static V3 end_center(const MB *b, int front, float depth) {
  float z0 = 1e9f, z1 = -1e9f, lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
  for (int i = 0; i < b->n; i++) { z0 = fminf(z0, b->v[i].p[2]); z1 = fmaxf(z1, b->v[i].p[2]); }
  for (int i = 0; i < b->n; i++) if (front ? b->v[i].p[2] < z0 + depth : b->v[i].p[2] > z1 - depth) for (int k = 0; k < 2; k++) { lo[k] = fminf(lo[k], b->v[i].p[k]); hi[k] = fmaxf(hi[k], b->v[i].p[k]); }
  return v3((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, front ? z0 : z1);
}

/* w: broń; +16 = uproszczona sylwetka */
void weapon_model(int w, MB *b) {
  static const char *const NM[4] = {"", "COLT", "WIN", "TOMMY"};
  static const char *const SUF[] = {"", "_S", "_P", "_B", "_D"};
  char s[20];
  int lo = w & 16; w &= 3;
  if (!w) return;
  if (lo) { snprintf(s, sizeof s, "%s_L", NM[w]); weapon_part(s, b); }
  else for (int k = 0; k < 5; k++) { snprintf(s, sizeof s, "%s%s", NM[w], SUF[k]); weapon_part(s, b); }
}
static void mirror(MB *b) {
  for (int i = 0; i < b->n; i++) { b->v[i].p[0] = -b->v[i].p[0]; b->v[i].n[0] = -b->v[i].n[0]; }
  for (int i = 0; i + 2 < b->n; i += 3) { Vert t = b->v[i]; b->v[i] = b->v[i + 2]; b->v[i + 2] = t; }
}
static void shell_mesh(MB *b, float r, float l, uint32_t hull) {
  mb_paint(0xFFFFD890, L_BRASS); mb_cyl_z(b, v3(0, 0, l * 0.36f), r * 1.10f, l * 0.05f, 12, 3); mb_cyl_z(b, v3(0, 0, l * (hull ? 0.22f : 0)), r, l * (hull ? 0.28f : 0.72f), 12, 3);
  if (hull) { mb_paint(hull, L_LINEN); mb_cyl_z(b, v3(0, 0, -l * 0.16f), r * 0.98f, l * 0.50f, 12, 3); }
}

void weapons_dress(void) { /* rękawy z ubrania bohatera; wołane też po przebraniu */
  int hero = human_find("vincenzo"); MB b; mb_init(&b);
  for (int left = 0; left < 2; left++) {
    if (SLEEVE[left].vao) gm_free(&SLEEVE[left]); if (SLEEVEB[left].vao) gm_free(&SLEEVEB[left]); if (!left && SLEEVEX.vao) gm_free(&SLEEVEX);
    { /* oś rękawa kładzie się na osi przedramienia, mankiet zachodzi na nadgarstek */
      mb_reset(&b); human_sleeve_mesh(hero, left, 0, 1.75f, &b); if (!b.n) continue;
      float s = left ? -1.0f : 1.0f; SLEEVE[left] = gm_upload(&b);
      V3 c0 = end_center(&b, 1, 0.020f), c1 = end_center(&b, 0, 0.040f), st = v3(HAND_STUB[0] * s, HAND_STUB[1], HAND_STUB[2]), ax = v3(HAND_WRIST_AXIS[0] * s, HAND_WRIST_AXIS[1], HAND_WRIST_AXIS[2]);
      V3 z = v3norm(v3sub(c1, c0)), cr = v3cross(z, ax); float q[4] = {cr.x, cr.y, cr.z, 1 + v3dot(z, ax)}, n = 1 / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
      for (int k = 0; k < 4; k++) q[k] *= n;
      { /* skóra na łokciu: przejście na 9 cm */
        float ez = human_elbow_at(hero, 1.75f), lo[2] = {9, 9}, hi[2] = {-9, -9}; MB e; mb_init(&e); memcpy(mb_push(&e, b.n), b.v, sizeof(Vert) * (size_t)b.n);
        for (int i = 0; i < e.n; i++) {
          Vert *v = &e.v[i]; float w = (v->p[2] - ez) / 0.09f + 0.5f; w = CLAMP(w, 0, 1); v->bone = 0; v->bone2 = 1; v->w2 = (uint8_t)(w * w * (3 - 2 * w) * 255);
          if (fabsf(v->p[2] - ez) < 0.03f) for (int k = 0; k < 2; k++) { lo[k] = fminf(lo[k], v->p[k]); hi[k] = fmaxf(hi[k], v->p[k]); }
        }
        ELB[left] = v3((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, ez); UPL[left] = c1.z - ez; SLEEVEB[left] = gm_upload(&e); mb_free(&e);
      }
      if (!left) { float zm = c0.z + (c1.z - c0.z) * 0.5f; for (int i = 0; i < b.n; i++) { float d = b.v[i].p[2] - zm; if (d > 0) b.v[i].p[2] += d * 1.6f; } SLEEVEX = gm_upload(&b); }
      st = v3sub(st, v3mul(ax, 0.032f)); SLV[left] = m4_mul(m4_translate(st.x, st.y, st.z), m4_mul(kxq_mat(q, v3(0, 0, 0)), m4_translate(-c0.x, -c0.y, -c0.z)));
    }
  }
  mb_free(&b);
}
void weapons_build(void) {
  MB b;
  mb_init(&b);
  for (int p = 0; p < P_N; p++) {
    mb_reset(&b);
    if (!weapon_part(PNAME[p], &b)) continue;
    PART[p] = gm_upload(&b);
    if (p == P_WIN || p == P_TOM) {
      int k = 0; float cut = p == P_WIN ? 9 : 0.030f;
      for (int i = 0; i + 2 < b.n; i += 3) {
        if (b.v[i].p[2] > cut || b.v[i + 1].p[2] > cut || b.v[i + 2].p[2] > cut) continue;
        if (k != i) memcpy(&b.v[k], &b.v[i], sizeof(Vert) * 3);
        k += 3;
      }
      b.n = k; AIMP[p] = gm_upload(&b);
    }
  }
  mb_reset(&b); if (weapon_part("PIST_L", &b)) NOZL = gm_upload(&b);
  for (int left = 0; left < 2; left++) {
    uint8_t *s4 = NULL; mb_reset(&b); hand_part(&b, &s4); if (left) { mirror(&b); for (int i = 0; s4 && i + 2 < b.n; i += 3) for (int c = 0; c < 4; c++) { uint8_t t = s4[i * 4 + c]; s4[i * 4 + c] = s4[i * 4 + 8 + c]; s4[i * 4 + 8 + c] = t; } }
    if (b.n) HAND[left] = gm_upload_skin(&b, s4);
    free(s4);
  }
  weapons_dress();
  mb_reset(&b); shell_mesh(&b, 5.9f * MMU, 23 * MMU, 0); SHELL[0] = gm_upload(&b);
  mb_reset(&b); shell_mesh(&b, 10.2f * MMU, 62 * MMU, 0xFF9A2A20); SHELL[1] = gm_upload(&b);
  SHELL[2] = PART[P_COLT_M];
  /* błysk */
  mb_reset(&b);
  mb_paint(0xFFFFD890, L_WHITE); P_.flags = VF_UNLIT; P_.emis = 1;
  for (int k = 0; k < 5; k++) {
    float a = k * 0.628f, w = k & 1 ? 0.030f : 0.052f;
    V3 u = v3(cosf(a) * w, sinf(a) * w, 0), z1 = v3(0, 0, k & 1 ? -0.15f : -0.10f);
    mb_quad(&b, v3(-u.x * 0.3f, -u.y * 0.3f, 0), v3(u.x * 0.3f, u.y * 0.3f, 0), v3(u.x, u.y, z1.z * 0.6f), v3(-u.x, -u.y, z1.z * 0.6f), 0, 0, 1, 1);
    mb_quad(&b, v3(u.x * 0.3f, u.y * 0.3f, 0), v3(-u.x * 0.3f, -u.y * 0.3f, 0), v3(-u.x, -u.y, z1.z * 0.6f), v3(u.x, u.y, z1.z * 0.6f), 0, 0, 1, 1);
  }
  FLASH = gm_upload(&b);
  mb_free(&b);
  mb_paint(0xFFFFFFFF, L_WHITE);
}

/* ---------------------------------------------------------------- łuski w powietrzu i na ziemi */
static struct { V3 p, v; float a, b, wa, wb; int t, kind; } CAS[20];
static int casN;
static void eject(V3 p, V3 right, V3 up, V3 back, int kind) {
  float r1 = (rand() % 100) / 100.0f, r2 = (rand() % 100) / 100.0f;
  int k = casN++ & 15;
  CAS[k].p = p; CAS[k].v = v3add(v3add(v3mul(right, 0.022f + 0.010f * r1), v3mul(up, 0.020f + 0.012f * r2)), v3mul(back, 0.004f + 0.006f * r1));
  CAS[k].a = r1 * 6; CAS[k].b = r2 * 6; CAS[k].wa = 0.25f + 0.3f * r2; CAS[k].wb = 0.2f + 0.3f * r1; CAS[k].t = 260; CAS[k].kind = kind;
}
void weapon_mag_drop(int w) { /* wypada z widoku pod nogi: tu ląduje ten, który już leży na ziemi */
  static int n; int k = 16 + (n++ & 3); (void)w;
  float c = cosf(W.yaw), s = sinf(W.yaw);
  CAS[k].p = v3(W.px + s * 0.16f - c * 0.05f, W.gy + 0.42f, W.pz + c * 0.16f + s * 0.05f); CAS[k].v = v3(s * 0.004f, -0.004f, c * 0.004f);
  CAS[k].a = W.yaw + 1.0f; CAS[k].b = 0.4f; CAS[k].wa = 0.03f; CAS[k].wb = 0.09f; CAS[k].t = 1500; CAS[k].kind = 2;
}
void casings_update(void) {
  for (int k = 0; k < 20; k++) {
    if (CAS[k].t <= 0) continue;
    CAS[k].t--;
    float g = world_ground(CAS[k].p.x, CAS[k].p.z) + 0.008f;
    CAS[k].p = v3add(CAS[k].p, CAS[k].v); CAS[k].v.y -= 0.0016f; CAS[k].a += CAS[k].wa; CAS[k].b += CAS[k].wb;
    if (CAS[k].p.y < g) { CAS[k].p.y = g; int hit = CAS[k].v.y < -0.012f; CAS[k].v = hit ? v3(CAS[k].v.x * 0.45f, -CAS[k].v.y * 0.34f, CAS[k].v.z * 0.45f) : v3(0, 0, 0); CAS[k].wa *= hit ? 0.6f : 0; CAS[k].wb *= hit ? 0.6f : 0; if (!hit) CAS[k].b = 0; }
  }
}
void casings_draw(void) {
  for (int k = 0; k < 20; k++) if (CAS[k].t > 0) {
    float s = 0.57f * (CAS[k].t < 20 ? CAS[k].t / 20.0f : 1);
    M4 m = m4_mul(m4_translate(CAS[k].p.x, CAS[k].p.y, CAS[k].p.z), m4_mul(m4_roty(CAS[k].a), m4_mul(CAS[k].kind == 2 ? m4_rotz(1.5708f + CAS[k].b) : m4_rotx(CAS[k].b), m4_scale(s, s, s))));
    r_draw(&SHELL[CAS[k].kind], &m, 0);
  }
}

/* ---------------------------------------------------------------- układ rąk i broni */
/* biodro: położenie i obrót broni; celowanie: wysokość linii celowania nad chwytem i odległość od oka */
static float HIP[4][6] = {{0}, {0.118f, -0.138f, -0.350f, 0.030f, 0.055f, -0.02f}, {0.120f, -0.135f, -0.235f, 0.015f, 0.070f, 0.0f}, {0.112f, -0.170f, -0.275f, 0.012f, 0.060f, 0.0f}};
static const float SIGHT_Y[4] = {0, 80.9f * MMU, 50.2f * MMU, 114.4f * MMU}, SIGHT_Z[4] = {0, -0.400f, -0.300f, -0.330f};
/* przeładowanie: o ile broń unosi się i przechyla, żeby było widać gniazdo i żeby lewa ręka miała do niego blisko */
static float RLD[4][6] = {{0}, {-0.060f, 0.112f, -0.010f, 0.34f, 0.10f, -0.42f}, {-0.070f, 0.085f, -0.050f, 0.26f, -0.10f, -1.62f}, {-0.040f, 0.060f, -0.02f, 0.20f, -0.05f, -0.26f}};
/* i jeszcze trochę, gdy lewa dłoń sięga do rączki zamka: broń kładzie się na bok, więc przedramię idzie od dołu i nie zasłania widoku */
static float RCK[4][6] = {{0}, {0}, {0}, {0.030f, -0.030f, -0.060f, -0.10f, 0.06f, 1.10f}};
static const uint8_t GR[4] = {HP_LUZ, HP_COLT_R, HP_WIN_R, HP_TOM_R}, GL_[4] = {HP_LUZ, HP_COLT_L, HP_WIN_L, HP_TOM_L};
static float ORB[4]; /* podgląd: kamera obraca się wokół broni (kąt, pochylenie, przybliżenie) */
void weapon_tune(int w, int what, const float *v) { /* dopasowywanie z konsoli testowej */
  if (what == 9) { memcpy(ORB, v, sizeof ORB); return; }
  if (w >= 1 && w <= 3) memcpy(what == 2 ? RCK[w] : what ? RLD[w] : HIP[w], v, sizeof HIP[w]);
}
/* dłoń z rękawem; h w układzie `base` (broń albo kamera), lewa liczona w odbiciu. Przedramię celuje w łokieć z długości ręki */
static float armPitch; /* barki nie pochylają się razem z głową: tyle radianów wraca do pionu */
static void arm_to(const M4 *cw, const M4 *base, KxHandPose h, int left, V3 l, int longs, const V3 *sho) { /* l: łokieć w układzie chwytu (lewa: w odbiciu); sho: bark w świecie, rękaw zgina się w łokciu */
  V3 ax = v3(HAND_WRIST_AXIS[0], HAND_WRIST_AXIS[1], HAND_WRIST_AXIS[2]); kxh_forearm(&RIG, &h, ax, l);
  M4 bn[KXH_MATS], m = m4_mul(*cw, *base); int n = kxh_bones(&RIG, &h, left, bn);
  r_draw_bones(&HAND[left], &m, bn, n, 0);
  m = m4_mul(m, m4_mul(bn[1], SLV[left]));
  if (sho && SLEEVEB[left].vao) {
    const float *c = m.m; float s2 = c[0] * c[0] + c[1] * c[1] + c[2] * c[2]; V3 d = v3sub(*sho, v3(c[12], c[13], c[14])); /* odwrotność obrotu ze skalą */
    M4 b2[2] = {m4_identity(), kxh_upper(ELB[left], v3((c[0] * d.x + c[1] * d.y + c[2] * d.z) / s2, (c[4] * d.x + c[5] * d.y + c[6] * d.z) / s2, (c[8] * d.x + c[9] * d.y + c[10] * d.z) / s2), UPL[left])};
    r_draw_bones(&SLEEVEB[left], &m, b2, 2, 0); return;
  }
  r_draw(longs && !left && SLEEVEX.vao ? &SLEEVEX : &SLEEVE[left], &m, 0);
}
static V3 elbow_at(const M4 *base, const KxHandPose *h, int left) { /* łokieć w układzie chwytu */
  float s = left ? -1.0f : 1.0f; V3 w = kxh_point(&RIG, h, 0, v3(HAND_PIV[1][0], HAND_PIV[1][1], HAND_PIV[1][2]));
  w.x *= s; w = m4_point(*base, w); /* nadgarstek w układzie kamery */
  V3 sh = v3(s * 0.185f, -0.250f, 0.050f); if (armPitch != 0) sh = m4_point(m4_rotx(-armPitch), sh);
  V3 e = kxh_elbow(sh, w, 0.29f, 0.25f, v3(s * 0.45f, -1.0f, 0.05f));
  const float *b = base->m; V3 d = v3sub(e, v3(b[12], b[13], b[14])); /* odwrotność obrotu = transpozycja */
  return v3((b[0] * d.x + b[1] * d.y + b[2] * d.z) * s, b[4] * d.x + b[5] * d.y + b[6] * d.z, b[8] * d.x + b[9] * d.y + b[10] * d.z);
}
static void arm(const M4 *cw, const M4 *base, KxHandPose h, int left) { arm_to(cw, base, h, left, elbow_at(base, &h, left), armPitch != 0, NULL); }
static float sstep(float u, float a, float b) { u = CLAMP((u - a) / (b - a), 0, 1); return u * u * (3 - 2 * u); }
static float bump01(float u, float a, float m, float b) { return u < m ? sstep(u, a, m) : 1 - sstep(u, m, b); }

/* ---------------------------------------------------------------- pistolet dystrybutora: rysowany w świecie (chowa się we wlewie i za autem), w skali ludzi */
void nozzle_draw(const M4 *pose, const M4 *cam, const M4 *hand, float grip, float squeeze, float pitch) {
  const float WS = 0.57f; M4 m = m4_mul(*pose, m4_scale(WS, WS, WS)); V3 d = v3sub(v3(m.m[12], m.m[13], m.m[14]), g_camPos);
  if (v3dot(d, d) > 5 * 5 && NOZL.vao) { r_draw(&NOZL, &m, 0); return; }
  r_draw(&PART[P_PIST], &m, 0);
  float a = squeeze * 0.13f, y = -19 * MMU, z = -63 * MMU; /* dźwignia wokół sworznia: ściśnięta idzie ku korpusowi */
  M4 l = m4_mul(m, m4_mul(m4_translate(0, y, z), m4_mul(m4_rotx(-a), m4_translate(0, -y, -z)))); r_draw(&PART[P_PIST_D], &l, 0);
  if (!cam || !hand) return;
  const float *C = cam->m, *H_ = hand->m; M4 b = m4_identity(); V3 o = v3((H_[12] - C[12]) / WS, (H_[13] - C[13]) / WS, (H_[14] - C[14]) / WS);
  for (int c = 0; c < 3; c++) for (int r = 0; r < 3; r++) b.m[c * 4 + r] = C[r * 4] * H_[c * 4] + C[r * 4 + 1] * H_[c * 4 + 1] + C[r * 4 + 2] * H_[c * 4 + 2];
  for (int r = 0; r < 3; r++) b.m[12 + r] = C[r * 4] * o.x + C[r * 4 + 1] * o.y + C[r * 4 + 2] * o.z;
  KxHandPose h = HAND_POSE[HP_NAL_R];
  if (grip < 1) { KxHandPose q = h; kxh_fingers(&q, &HAND_POSE[HP_LUZ], 1); kxh_shift(&q, v3(16 * MMU * (1 - grip), -14 * MMU * (1 - grip), 0), v3(0, 0, 0)); kxh_blend(&q, &h, grip, grip, &h); }
  for (int k = 5; k < KXH_MAXB; k++) kxq_nlerp(h.q[k], HAND_POSE[HP_PIESC].q[k], 0.10f * squeeze * grip, h.q[k]);
  M4 cw = m4_mul(*cam, m4_scale(WS, WS, WS)); armPitch = pitch * 0.8f; arm(&cw, &b, h, 0); armPitch = 0;
}

/* dłonie kierowcy z jego oczu: wheel = kierownica (oś +x ku desce, bez obrotu), promień wieńca r, angle = obrót wieńca; eye = oczy przypięte do fotela, więc ręce nie ruszają się razem z głową; wall = jak daleko w bok od oczu są drzwi */
void wheel_hands_draw(const M4 *wheel, float r, float angle, const M4 *eye, float wall) {
  /* łokcie opuszczone przy tułowiu, przedramiona dochodzą z dolnych rogów i nie zasłaniają zegarów; metry od oczu: x w prawo, y w górę, z do tyłu */
  static const float SHO[3] = {0.20f, -0.38f, 0.16f}, POLE[3] = {0.45f, -1.0f, 0.10f}, END[3] = {0.18f, -0.40f, 0.10f}; const float WS = 0.57f; /* END: gdzie rękaw znika w barku */
  for (int k = 0; k < 2; k++) { /* 0 lewa, 1 prawa */
    float a = kxb_wheel_at(k, angle), u = cosf(a), v = sinf(a), s = k ? 1.0f : -1.0f;
    /* układ chwytu: x od osi koła (lewa: odbity), y wzdłuż wieńca w stronę kciuka, z ku kierowcy */
    V3 X = v3(0, v * s, u), Y = v3(0, u, -v * s), Z = v3(-1, 0, 0), P = v3(0, v * r, u * r * s); M4 f = m4_identity();
    const V3 *ax[3] = {&X, &Y, &Z}; for (int c = 0; c < 3; c++) { f.m[c * 4] = ax[c]->x; f.m[c * 4 + 1] = ax[c]->y; f.m[c * 4 + 2] = ax[c]->z; } f.m[12] = P.x; f.m[13] = P.y; f.m[14] = P.z;
    M4 g = m4_mul(*wheel, f), w = m4_mul(g, m4_scale(WS, WS, WS)), I = m4_identity(); const float *W_ = g.m;
    V3 d = v3mul(v3sub(m4_point(*eye, v3(-SHO[2] * WS, SHO[1] * WS, SHO[0] * s * WS)), v3(W_[12], W_[13], W_[14])), 1 / WS), pw = m4_dir(*eye, v3(-POLE[2], POLE[1], POLE[0] * s)), sw = m4_dir(*eye, v3(0, 0, s)), sh = m4_point(*eye, v3(-END[2] * WS, END[1] * WS, END[0] * s * WS));
#define LOC(q) v3((W_[0] * (q).x + W_[1] * (q).y + W_[2] * (q).z) * s, W_[4] * (q).x + W_[5] * (q).y + W_[6] * (q).z, W_[8] * (q).x + W_[9] * (q).y + W_[10] * (q).z)
    KxRimArm A = {LOC(d), LOC(pw), 0.30f, 0.27f, 0.065f, LOC(sw), k ? 0 : fmaxf(0.01f, wall / WS - 0.065f - SHO[0])};
#undef LOC
    KxHandPose h; V3 e = kxh_rim(&RIG, &HAND_POSE[HP_KOLO], -0.95f, 0.95f, &A, &h); arm_to(&w, &I, h, !k, e, 0, &sh);
  }
}

/* ---------------------------------------------------------------- przeładowanie: klucze lewej dłoni i ruch broni, czas w klatkach (60/s) */
enum { SH0 = 20, SHT = 31, SH_IN = 19 }; /* strzelba: start pierwszego naboju, czas na nabój, chwila wsunięcia */
int weapon_reload_frames(int w, int rounds, int empty) { return w == WPN_PISTOL ? (empty ? 104 : 98) : w == WPN_SHOTGUN ? SH0 + SHT * (rounds > 0 ? rounds : 1) + (empty ? 46 : 20) : empty ? 162 : 128; }
int weapon_reload_shell(int f) { return f < SH0 ? 1 : (f - SH0) / SHT + 1; }
int weapon_reload_event(int w, int f, int rounds, int empty) {
  if (w == WPN_PISTOL) return f == 10 ? SFX_MAGOUT : f == 68 ? SFX_MAGIN : empty && f == 84 ? SFX_RACK : -1;
  if (w == WPN_TOMMY) return f == 25 ? SFX_MAGOUT : f == 90 ? SFX_MAGIN : empty && f == 122 ? SFX_RACK : -1;
  if (w != WPN_SHOTGUN) return -1;
  int e = SH0 + SHT * rounds;
  return f >= SH0 && f < e && (f - SH0) % SHT == SH_IN ? SFX_SHELL : empty && f == e + 17 ? SFX_PUMP : -1;
}
static KxHandKey KEY[40]; static int nKey;
static void key(float t, int root, int fing, float x, float y, float z, float rx, float ry, float rz, int stop) { /* mm i radiany w osiach broni, względem chwytu `root` */
  if (nKey >= 40) return;
  KxHandKey *k = &KEY[nKey++]; k->t = t; k->stop = stop; k->h = HAND_POSE[root];
  if (fing != root) kxh_fingers(&k->h, &HAND_POSE[fing], 1);
  kxh_shift(&k->h, v3(-x * MMU, y * MMU, z * MMU), v3(rx, -ry, -rz)); /* lewa ręka żyje w odbiciu */
  float d = sqrtf(x * x + y * y + z * z); k->free = fing == HP_LUZ ? CLAMP((d - 12) / 30, 0, 1) : CLAMP((d - 120) / 100, 0, 1); /* otwarta w drodze albo przy kieszeni: nadgarstek się prostuje */
}
#define WELL_Y -0.972f /* kierunek gniazda magazynka w Colcie */
#define WELL_Z 0.233f
#define WELL(d) 0, (d) * WELL_Y, (d) * WELL_Z
static void left_keys(int w, int rounds, int empty) {
  nKey = 0;
  if (w == WPN_PISTOL) {
    key(0, HP_COLT_L, HP_COLT_L, 0, 0, 0, 0, 0, 0, 1);
    key(8, HP_COLT_L, HP_LUZ, -26, -34, 8, 0, 0, 0, 0);
    key(24, HP_COLT_M, HP_LUZ, -70, -250, 90, 0.2f, 0, 0.3f, 0);
    key(30, HP_COLT_M, HP_COLT_M, -72, -262, 92, 0.25f, 0, 0.3f, 1); /* zza paska: magazynek już w dłoni */
    key(47, HP_COLT_M, HP_COLT_M, WELL(104), 0.05f, 0, 0.03f, 1);   /* celuje w gniazdo */
    key(55, HP_COLT_M, HP_COLT_M, WELL(38), 0, 0, 0, 0);
    key(58, HP_COLT_M, HP_LUZ, -7, -52, 14, 0, 0, 0.05f, 0);         /* puszcza i podkłada dłoń */
    key(63, HP_COLT_P, HP_COLT_P, WELL(62), 0, 0, 0, 1);
    key(68, HP_COLT_P, HP_COLT_P, 0, 0, 0, 0, 0, 0, 1);              /* dobicie */
    key(72, HP_COLT_P, HP_COLT_P, WELL(3), 0, 0, 0, 0);
    if (empty) {
      key(82, HP_COLT_L, HP_LUZ, -44, -36, 20, 0, 0, 0, 0);
      key(97, HP_COLT_L, HP_COLT_L, 0, 0, 0, 0, 0, 0, 1);
    } else { key(80, HP_COLT_L, HP_LUZ, -40, -34, 20, 0, 0, 0, 0); key(93, HP_COLT_L, HP_COLT_L, 0, 0, 0, 0, 0, 0, 1); }
  } else if (w == WPN_SHOTGUN) {
    float e = (float)(SH0 + SHT * rounds);
    key(0, HP_WIN_L, HP_WIN_L, 0, 0, 0, 0, 0, 0, 1);
    key(7, HP_WIN_L, HP_LUZ, 6, -52, 22, 0, 0, 0, 0);
    for (int i = 0; i < rounds; i++) {
      float b = (float)(SH0 + SHT * i);
      key(b, HP_WIN_N, HP_WIN_N, 215, -70, 96, 0.10f, 0.20f, 0.35f, 1);  /* nabój z kieszeni: broń leży na boku, więc „w dół” to jej prawa strona */
      key(b + 12, HP_WIN_N, HP_WIN_N, 16, -30, 16, 0.10f, 0, 0.06f, 0);
      key(b + 17, HP_WIN_N, HP_WIN_N, 0, 17, -2, 0.05f, 0, 0, 0);    /* w okno pod komorą */
      key(b + 21, HP_WIN_N, HP_WIN_N, 0, 15, -36, 0, 0, 0, 0);       /* kciuk wpycha go do rury */
      if (i + 1 == rounds) key(b + 25, HP_WIN_N, HP_LUZ, -20, -34, -50, 0, 0, 0, 0);
    }
    key(e + 10, HP_WIN_L, HP_LUZ, -14, -26, 14, 0, 0, 0, 0);
    key(e + 16, HP_WIN_L, HP_WIN_L, 0, 0, 0, 0, 0, 0, 1);
  } else {
    key(0, HP_TOM_L, HP_TOM_L, 0, 0, 0, 0, 0, 0, 1);
    key(9, HP_TOM_L, HP_LUZ, -44, -16, 20, 0, 0, 0, 0);
    key(17, HP_TOM_D, HP_LUZ, -40, -6, 0, 0, 0, 0, 0);
    key(23, HP_TOM_D, HP_TOM_D, 0, 0, 0, 0, 0, 0, 1);
    key(34, HP_TOM_D, HP_TOM_D, -66, -4, 0, 0, 0, 0, 0);             /* bęben wysuwa się w bok */
    key(50, HP_TOM_D, HP_TOM_D, -120, -400, 90, 0.2f, 0, 0.35f, 0);
    key(56, HP_TOM_D, HP_TOM_D, -120, -410, 90, 0.2f, 0, 0.35f, 1);  /* poza widokiem: zamiana na pełny */
    key(76, HP_TOM_D, HP_TOM_D, -84, -3, 0, 0, 0, 0.03f, 1);
    key(90, HP_TOM_D, HP_TOM_D, 0, 0, 0, 0, 0, 0, 1);
    key(94, HP_TOM_D, HP_TOM_D, 0, 0, 0, 0, 0, 0, 1);
    if (empty) {
      key(101, HP_TOM_D, HP_LUZ, -44, 30, 0, 0, 0, 0, 0);
      key(110, HP_TOM_B, HP_LUZ, -30, 26, 0, 0, 0, 0, 0);
      key(116, HP_TOM_B, HP_TOM_B, 0, 0, 0, 0, 0, 0, 1);
      key(125, HP_TOM_B, HP_TOM_B, 0, 0, 62, 0, 0, 0, 1);            /* rączka zamka do oporu */
      key(131, HP_TOM_B, HP_LUZ, -14, 26, 58, 0, 0, 0, 0);
      key(143, HP_TOM_L, HP_LUZ, -52, 10, 26, 0, 0, 0, 0);
      key(156, HP_TOM_L, HP_TOM_L, 0, 0, 0, 0, 0, 0, 1);
    } else { key(107, HP_TOM_L, HP_LUZ, -48, -12, 26, 0, 0, 0, 0); key(121, HP_TOM_L, HP_TOM_L, 0, 0, 0, 0, 0, 0, 1); }
  }
}

static void draw_fists(const WeaponView *v, const M4 *cw) {
  if (v->raise < 0.02f) return;
  float bx = sinf(v->bob) * 0.012f, by = -fabsf(cosf(v->bob)) * 0.010f, sway = sinf(g_time * 1.3f) * 0.003f;
  float g = v->guard, up = v->raise * v->raise * (3 - 2 * v->raise), low = 1 - up;
  for (int k = 0; k < 2; k++) { /* 0 prawa, 1 lewa */
    float s = k ? -1.0f : 1.0f, p = v->hand == k ? v->punch : 0, ext = p > 0 ? p : 0, wind = p < 0 ? -p : 0, off = v->hand != k && v->punch > 0 ? v->punch : 0;
    /* garda niska: pięści przed piersią; garda wysoka: przedramiona pionowo przed twarzą */
    V3 t = v3(s * (0.138f - 0.044f * g), -0.122f + 0.058f * g, -0.35f + 0.055f * g);
    float ry = s * (0.30f + 0.10f * g), rx = 0.55f + 0.34f * g, rz = s * (0.45f + 0.10f * g);
    t.x += bx + s * 0.03f * low; t.y += by + s * sway - 0.30f * low; rx -= 0.5f * low;
    t.z += v->block * 0.06f; t.y -= v->block * 0.018f; rx += v->block * 0.10f;
    if (v->hook) { /* sierpowy: szeroki łuk z boku */
      t.x += s * (0.10f * sinf(ext * 3.1416f) - 0.20f * ext) + s * 0.05f * wind; t.y += 0.085f * ext; t.z -= 0.15f * ext - 0.07f * wind;
      ry += s * (0.95f * ext); rx -= 0.42f * ext; rz += s * 1.10f * ext;
    } else { /* prosty: ręka wystrzela do przodu, pięść obraca się grzbietem do góry */
      t.x -= s * 0.108f * ext; t.y += 0.078f * ext; t.z -= 0.26f * ext - 0.06f * wind;
      ry -= s * 0.18f * ext; rx -= 0.46f * ext; rz += s * 0.95f * ext;
    }
    t.x += s * 0.012f * off; t.z += 0.045f * off; t.y += 0.018f * off; /* druga ręka cofa się do brody */
    M4 m = m4_mul(m4_translate(t.x, t.y, t.z), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_rotz(rz))));
    arm(cw, &m, HAND_POSE[HP_PIESC], k);
  }
}

static void draw_surrender(const WeaponView *v, const M4 *cw) { /* otwarte dłonie po bokach głowy, wnętrzem od siebie */
  float u = v->up; KxHandPose h = HAND_POSE[HP_LUZ];
  for (int b = 5; b < KXH_MAXB; b++) kxq_nlerp(HAND_POSE[HP_PIESC].q[b], HAND_POSE[HP_LUZ].q[b], 1.72f, h.q[b]); /* palce prostsze niż w luźnej dłoni: dalej od pięści */
  for (int k = 0; k < 2; k++) {
    float s = k ? -1.0f : 1.0f, br = sinf(g_time * 1.7f + k * 0.6f) * 0.0035f;
    V3 t = v3(s * (0.285f - 0.06f * (1 - u)), 0.010f + br - 0.42f * (1 - u), -0.43f);
    M4 m = m4_mul(m4_translate(t.x, t.y, t.z), m4_mul(m4_rotz(-s * 0.16f), m4_mul(m4_roty(-s * 1.40f), m4_rotx(1.74f - 0.7f * (1 - u)))));
    arm(cw, &m, h, k);
  }
}
void weapon_draw_fpp(const WeaponView *v) {
  M4 cw = r_cam_to_world();
  if (v->up > 0.01f) { draw_surrender(v, &cw); return; }
  int w = v->weapon;
  if (w == WPN_FISTS) { draw_fists(v, &cw); return; }
  static float ly, lp, sy, sp; /* bezwładność: broń nieco spóźnia się za obrotem głowy */
  { float dy = W.yaw - ly, dp = W.pitch - lp; ly = W.yaw; lp = W.pitch; while (dy > PI_F) dy -= 2 * PI_F; while (dy < -PI_F) dy += 2 * PI_F; if (fabsf(dy) > 0.5f) dy = 0; sy += (CLAMP(dy, -0.06f, 0.06f) - sy) * 0.16f; sp += (CLAMP(dp, -0.06f, 0.06f) - sp) * 0.16f; }
  float a = v->aim * v->aim * (3 - 2 * v->aim), hip = 1 - a, u = v->reload /* klatki */, s = v->since;
  float bx = sinf(v->bob) * 0.010f * (1 - 0.85f * a), by = -fabsf(cosf(v->bob)) * 0.008f * (1 - 0.85f * a), sway = sinf(g_time * 1.3f) * 0.0022f * (1 - 0.6f * a);
  float kick = s < 60 ? expf(-s * (w == WPN_SHOTGUN ? 0.13f : 0.24f)) * (1 - expf(-(s + 0.6f) * 1.5f)) : 0;
  float kz = kick * (w == WPN_SHOTGUN ? 0.085f : w == WPN_PISTOL ? 0.045f : 0.020f), kr = kick * (w == WPN_SHOTGUN ? 0.22f : w == WPN_PISTOL ? 0.24f : 0.035f) * (1 - 0.5f * a);
  const float *h = HIP[w];
  V3 t = v3(h[0] * hip + bx - sy * 0.35f * hip, h[1] * hip - SIGHT_Y[w] * a + by + sway - v->swap * 0.30f + sp * 0.25f * hip, h[2] * hip + SIGHT_Z[w] * a + kz);
  float rx = h[3] * hip + kr - v->swap * 0.7f + sp * 0.8f, ry = h[4] * hip - sy * 1.2f, rz = h[5] * hip + sinf(v->bob) * 0.012f * hip + sy * 0.9f;
  float slide = 0, pump = 0, bolt = 0, seat = 0, lfree = 0; int held = 0, magOn = 1;
  KxHandPose rh = HAND_POSE[GR[w]], lh = HAND_POSE[GL_[w]];
  /* ruch mechanizmu po strzale */
  if (w == WPN_PISTOL) { slide = s < 1.5f ? s / 1.5f : s < 6 ? 1 - (s - 1.5f) / 4.5f : 0; if (v->clip <= 0) slide = fmaxf(slide, s < 1.5f ? slide : 0.90f); }
  else if (w == WPN_TOMMY) bolt = s < 2 ? s / 2 : s < 5 ? 1 - (s - 2) / 3 : 0;
  else pump = bump01(s, 11, 20, 33);
  if (s < 8) for (int b = 5; b < 8; b++) kxq_nlerp(rh.q[b], HAND_POSE[HP_PIESC].q[b], 0.16f * (1 - sstep(s, 2, 8)), rh.q[b]); /* palec na spuście */
  if (u > 0) {
    float n = (float)weapon_reload_frames(w, v->rounds, v->empty), k = sstep(u, 0, w == WPN_SHOTGUN ? 18 : 13) - sstep(u, n - 20, n - 1), hit = 0, rk = 0;
    left_keys(w, v->rounds, v->empty); lfree = kxh_track(KEY, nKey, u, &lh);
    if (w == WPN_PISTOL) { /* stary magazynek wypada sam, dłoń podaje nowy i dobija go od spodu */
      for (int b = 2; b < 5; b++) kxq_nlerp(rh.q[b], HAND_POSE[HP_PIESC].q[b], 0.20f * bump01(u, 4, 9, 15), rh.q[b]); /* kciuk na zaczepie */
      seat = u < 30 ? 0 : u < 55 ? -1 : u < 63 ? 38 : 38 * (1 - sstep(u, 63.6f, 68)); held = u >= 27 && u < 55; magOn = u < 34 || u >= 55;
      hit = bump01(u, 65.5f, 68, 78);
      if (v->empty) { /* pusty Colt stoi z otwartym zamkiem: kciuk zwalnia zatrzask i zamek sam uderza do przodu */
        slide = u < 84 ? 0.90f : fmaxf(0, 0.90f * (1 - (u - 84) / 2.0f)); float r = bump01(u, 84, 86.5f, 97), th = bump01(u, 74, 83, 94);
        rx -= 0.055f * r; t.y -= 0.007f * r; t.z -= 0.006f * r;
        for (int b = 2; b < 5; b++) kxq_nlerp(rh.q[b], HAND_POSE[HP_LUZ].q[b], 0.55f * th, rh.q[b]);
      }
      t.y += 0.013f * hit; rx += 0.045f * hit; rz -= 0.03f * hit;
    } else if (w == WPN_SHOTGUN) {
      float f = u - SH0, e = (float)(SH0 + SHT * v->rounds); int i = f < 0 ? -1 : (int)(f / SHT); f -= i * SHT;
      held = i >= 0 && i < v->rounds && f < 21;
      if (i >= 0 && i < v->rounds) hit = bump01(f, 15, 20, 29);
      t.y += 0.004f * hit; t.z -= 0.004f * hit; rx += 0.012f * hit;
      k = sstep(u, 0, 18) - sstep(u, e + 1, e + 18);
      if (v->empty) { pump = fmaxf(pump, bump01(u, e + 18, e + 25, e + 34)); float r = bump01(u, e + 19, e + 25, e + 38); t.z += 0.010f * r; rx += 0.05f * r; }
    } else {
      held = u >= 23 && u < 90; magOn = 1;
      hit = bump01(u, 86, 90.5f, 101); t.x += 0.010f * hit; rz += 0.05f * hit; ry += 0.02f * hit;
      float tug = bump01(u, 23, 29, 38); t.x -= 0.005f * tug; rz -= 0.02f * tug;
      if (v->empty) rk = sstep(u, 95, 112) - sstep(u, 127, 152);
      if (v->empty) { bolt = u < 116 ? 0 : u < 125 ? sstep(u, 116, 125) : fmaxf(0, 1 - (u - 125.5f) / 2.5f); float r = bump01(u, 117, 125, 137); t.z += 0.012f * r; rx += 0.03f * r; }
    }
    /* broń żyje w ręku: lekki dryf, gdy trzyma ją tylko prawa */
    const float *q = RLD[w]; float dr = k * 0.006f;
    if (rk > 0) { const float *c = RCK[w]; t.x += c[0] * rk; t.y += c[1] * rk; t.z += c[2] * rk; rx += c[3] * rk; ry += c[4] * rk; rz += c[5] * rk; }
    t.x += q[0] * k + sinf(u * 0.071f) * dr; t.y += q[1] * k + sinf(u * 0.093f + 1) * dr; t.z += q[2] * k; rx += q[3] * k + sinf(u * 0.083f + 2) * dr * 3; ry += q[4] * k; rz += q[5] * k + sinf(u * 0.061f) * dr * 4;
  }
  if (ORB[0] != 0 || ORB[1] != 0 || ORB[2] != 0) cw = m4_mul(cw, m4_mul(m4_translate(0, 0, -0.36f + ORB[2]), m4_mul(m4_rotx(ORB[1]), m4_mul(m4_roty(ORB[0]), m4_translate(ORB[3], 0.10f, 0.36f)))));
  M4 local = m4_mul(m4_translate(t.x, t.y, t.z), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_rotz(rz))));
  M4 m = m4_mul(cw, local), p;
  int aimed = a > 0.3f;
#define DRAWP(id, tx, ty, tz) do { p = m4_mul(m, m4_translate(tx, ty, tz)); r_draw(aimed && AIMP[id].vao ? &AIMP[id] : &PART[id], &p, 0); } while (0)
  if (lfree > 0) kxh_ease(&RIG, &lh, elbow_at(&local, &lh, 1), 0.38f, lfree);
  M4 co = kxh_carry(&lh, &HAND_POSE[w == WPN_PISTOL ? HP_COLT_M : w == WPN_SHOTGUN ? HP_WIN_N : HP_TOM_D], 1); /* przedmiot w lewej dłoni */
  if (w == WPN_PISTOL) {
    r_draw(&PART[P_COLT], &m, 0);
    DRAWP(P_COLT_S, 0, 0, slide * 46 * MMU);
    if (u > 0 && magOn) {
      if (u >= 34) DRAWP(P_COLT_M, 0, seat * WELL_Y * MMU, seat * WELL_Z * MMU);
      else { /* spada: najpierw wzdłuż gniazda, potem swobodnie w dół */
        float f = fmaxf(0, u - 10), d = 0.5f * 2.4f * f * f, o = fminf(d, 96), g = fmaxf(0, d - 96) * MMU; V3 dn = v3(-local.m[1] * g, -local.m[5] * g, -local.m[9] * g);
        p = m4_mul(m, m4_mul(m4_translate(dn.x, o * WELL_Y * MMU + dn.y, o * WELL_Z * MMU + dn.z), m4_rotx(fmaxf(0, d - 96) * 0.0016f))); r_draw(&PART[P_COLT_M], &p, 0);
      }
    }
    if (held) { p = m4_mul(m, co); r_draw(&PART[P_COLT_M], &p, 0); }
  } else if (w == WPN_SHOTGUN) {
    DRAWP(P_WIN, 0, 0, 0);
    DRAWP(P_WIN_P, 0, 0, pump * 74 * MMU); lh.p[2] += pump * 74 * MMU;
    if (held) { float f = fmodf(u - SH0, SHT); p = m4_mul(m, m4_mul(co, m4_translate(0, -42 * MMU, (-164 - 26 * sstep(f, 18, 24)) * MMU))); r_draw(&SHELL[1], &p, 0); }
  } else {
    DRAWP(P_TOM, 0, 0, 0);
    DRAWP(P_TOM_B, 0, 0, bolt * 62 * MMU);
    if (held) { p = m4_mul(m, co); r_draw(&PART[P_TOM_D], &p, 0); } else DRAWP(P_TOM_D, 0, 0, 0);
  }
#undef DRAWP
  arm(&cw, &local, rh, 0);
  arm(&cw, &local, lh, 1);
  { /* łuska wylatuje przy cofnięciu zamka */
    static float last = 99; static int lastClip;
    float at = w == WPN_SHOTGUN ? 15 : 0.5f;
    if (u <= 0 && ((last < at && s >= at && s < at + 6) || (s < last && s >= at && s < 6))) { V3 q = w == WPN_PISTOL ? v3(14 * MMU, 72 * MMU, -70 * MMU) : w == WPN_SHOTGUN ? v3(18 * MMU, 32 * MMU, -165 * MMU) : v3(18 * MMU, 95 * MMU, -118 * MMU); eject(m4_point(m, q), v3norm(m4_dir(cw, v3(1, 0, 0))), v3norm(m4_dir(cw, v3(0, 1, 0))), v3norm(m4_dir(cw, v3(0, 0, 1))), w == WPN_SHOTGUN); }
    last = s; lastClip = v->clip; (void)lastClip;
  }
  if (v->flash) {
    V3 q = w == WPN_PISTOL ? v3(0, 64 * MMU, -164 * MMU) : w == WPN_SHOTGUN ? v3(0, 30 * MMU, -754 * MMU) : v3(0, 86 * MMU, -530 * MMU);
    float k = w == WPN_SHOTGUN ? 1.7f : w == WPN_PISTOL ? 0.9f : 1.1f;
    M4 mf = m4_mul(m, m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(m4_rotz(g_time * 40), m4_scale(k, k, k))));
    r_draw(&FLASH, &mf, 0);
    V3 e = m4_point(mf, v3(0, 0, -0.05f));
    r_glow(e.x, e.y, e.z, 0.12f * k, 4.0f, 2.6f, 1.0f);
  }
}
