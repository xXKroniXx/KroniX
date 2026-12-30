/* Obiekty miasta: drzewa, kolejka „L” na łamanych torach ze stacjami, sygnalizacja z tabliczkami ulic,
 * ogrodzenia, wyposażenie chodników oraz duże obiekty (kominy, zbiorniki, wagony, dźwig, fontanna, latarnia morska...). */
#include "miasto.h"

static MB T_; /* obiekt w układzie lokalnym */
static MB *saveO;
static void loc_begin(void) { if (!T_.v) mb_init(&T_); mb_reset(&T_); saveO = O; O = &T_; }
static void loc_end(float x, float y, float z, float yaw, float s) {
  O = saveO;
  mb_append_tf(O, &T_, m4_mul(m4_translate(x, y, z), m4_mul(m4_roty(yaw), m4_scale(s, s, s))));
}
static void bx(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box_faces(O, v3(x0, y0, z0), v3(x1, y1, z1), 63 & ~4); }
static void bxa(float x0, float y0, float z0, float x1, float y1, float z1) { mb_box(O, v3(x0, y0, z0), v3(x1, y1, z1)); }
static void quad2n(V3 a, V3 b, V3 c, V3 d, float u0, float v0, float u1, float v1, V3 ctr, float up) { /* dwustronny liść z normalną od środka korony */
  for (int k = 0; k < 2; k++) {
    int n0 = O->n;
    if (k) mb_quad(O, b, a, d, c, u1, v0, u0, v1); else mb_quad(O, a, b, c, d, u0, v0, u1, v1);
    for (int i = n0; i < O->n; i++) { V3 p = v3(O->v[i].p[0], O->v[i].p[1], O->v[i].p[2]), n = v3sub(p, ctr); n.y += up; n = v3norm(n); O->v[i].n[0] = n.x; O->v[i].n[1] = n.y; O->v[i].n[2] = n.z; }
  }
}

/* ---------------------------------------------------------------- drzewa */
#define TREEV 3
static MB treeMB[4][TREEV][4]; /* 0 liściaste, 1 świerk, 2 przyuliczne, 3 wierzba płacząca */
/* karta liści: środek c, oś „góry” karty d, obrót a wokół niej; q = ćwiartka tekstury */
static void card(V3 c, V3 d, float a, float r, int q, V3 ctr) {
  V3 s0 = v3norm(v3cross(fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0), d)), s1 = v3cross(d, s0);
  V3 s = v3mul(v3add(v3mul(s0, cosf(a)), v3mul(s1, sinf(a))), r), t = v3mul(d, r);
  float u = (q & 1) * 0.5f, v = (q >> 1 & 1) * 0.5f;
  quad2n(v3sub(v3sub(c, s), t), v3sub(v3add(c, s), t), v3add(v3add(c, s), t), v3add(v3sub(c, s), t), u, v, u + 0.5f, v + 0.5f, ctr, 0.35f);
}
/* gałąź świerku: od pnia na zewnątrz, opadająca, z łamanym końcem; w = pół szerokości, vert = karta pionowa */
static void bough(V3 b, float a, float len, float rise, float w, int q, int vert, V3 ctr) {
  float u = (q & 1) * 0.5f, v = (q >> 1 & 1) * 0.5f, ca = cosf(a), sa = sinf(a);
  V3 m = v3(b.x + ca * len * 0.55f, b.y + rise * len, b.z + sa * len * 0.55f), e = v3(b.x + ca * len, b.y + rise * len - len * 0.20f, b.z + sa * len);
  V3 s = vert ? v3(0, w, 0) : v3(-sa * w, 0, ca * w);
  quad2n(v3sub(b, s), v3add(b, s), v3add(m, s), v3sub(m, s), u, v + 0.225f, u + 0.5f, v + 0.5f, ctr, 0.35f);
  quad2n(v3sub(m, s), v3add(m, s), v3add(e, s), v3sub(e, s), u, v, u + 0.5f, v + 0.225f, ctr, 0.35f);
}
/* konar o zmiennej grubości między punktami (kora) */
static void limb(V3 a, V3 b, float ra, float rb, int seg) {
  V3 d = v3norm(v3sub(b, a)), s = v3norm(v3cross(fabsf(d.y) > 0.9f ? v3(1, 0, 0) : v3(0, 1, 0), d)), t = v3cross(d, s);
  float L = v3len(v3sub(b, a)) * 1.6f;
  int n0 = O->n;
  for (int i = 0; i < seg; i++) {
    float p0 = i * 6.2832f / seg, p1 = (i + 1) * 6.2832f / seg;
    V3 n = v3add(v3mul(s, cosf(p0)), v3mul(t, sinf(p0))), m = v3add(v3mul(s, cosf(p1)), v3mul(t, sinf(p1)));
    n0 = O->n;
    mb_quad(O, v3add(a, v3mul(n, ra)), v3add(a, v3mul(m, ra)), v3add(b, v3mul(m, rb)), v3add(b, v3mul(n, rb)), i * 1.0f / seg, 0, (i + 1) * 1.0f / seg, L);
    for (int k = n0; k < O->n; k++) { V3 q = v3(O->v[k].p[0], O->v[k].p[1], O->v[k].p[2]), w = v3sub(q, a); w = v3norm(v3sub(w, v3mul(d, v3dot(w, d)))); O->v[k].n[0] = w.x; O->v[k].n[1] = w.y; O->v[k].n[2] = w.z; }
  }
}
/* pień jako jedna rura: pierścienie leżą poziomo i są wspólne dla sąsiednich odcinków, więc nie ma szpar na złączach; przy ziemi rozchodzą się korzenie */
static void pien(const V3 *p, const float *r, int n, int seg, float korz) {
  float v = 0; for (int k = 0; k + 1 < n; k++) { float L = v3len(v3sub(p[k + 1], p[k])) * 1.6f, sl = (r[k] - r[k + 1]) / fmaxf(0.02f, p[k + 1].y - p[k].y);
    for (int i = 0; i < seg; i++) { V3 q[4]; float nx[4], nz[4]; for (int c = 0; c < 4; c++) { int u = i + (c == 1 || c == 2), w = k + (c > 1); float a = u * 6.2832f / seg, kr = w ? w == 1 ? korz * 0.35f : 0 : korz, R = r[w] * (1 + kr * cosf(a * 5 + p[n - 1].x * 40)); nx[c] = cosf(a); nz[c] = -sinf(a); q[c] = v3(p[w].x + nx[c] * R, p[w].y, p[w].z + nz[c] * R); }
      int n0 = O->n; mb_quad(O, q[0], q[1], q[2], q[3], i * 1.0f / seg, v - L, (i + 1) * 1.0f / seg, v); for (int e = n0; e < O->n; e++) { static const int M_[6] = {0, 1, 2, 0, 2, 3}; int c = O->n - n0 == 6 ? M_[e - n0] : (e - n0) & 3; V3 m = v3norm(v3(nx[c], sl, nz[c])); O->v[e].n[0] = m.x; O->v[e].n[1] = m.y; O->v[e].n[2] = m.z; } }
    v -= L; }
}
static uint32_t leafcol(float l, float warm) { int r = (int)(255 * fminf(1, l * (1 + warm))), g = (int)(255 * fminf(1, l)), b = (int)(255 * fminf(1, l * (1 - warm))); return 0xFF000000u | (uint32_t)(r << 16 | g << 8 | b); }
#define RT(k) ((H32(k, q * 7 + kind, 777) & 1023) / 1023.0f)
void trees_init(void) {
  if (treeMB[0][0][0].v || !g_render) return;
  MB *keep = O;
  for (int kind = 0; kind < 4; kind++)
    for (int q = 0; q < TREEV; q++)
      for (int lv = 0; lv < 4; lv++) { /* 0 z bliska, 1 z daleka, 2 las z daleka: trzy karty, 3 gęsty las z bliska: ta sama sylwetka, trzecia część liści */
        int lod = lv == 3 ? 0 : lv, mid = lv == 3; MB *m = &treeMB[kind][q][lv];
        mb_init(m);
        O = m;
        if (kind == 1) { /* świerk */
          float H = 4.0f + q * 0.7f, R = 1.02f + q * 0.10f;
          mb_paint(0xFFB0A090, L_BARK);
          limb(v3(0, -0.15f, 0), v3(0, H * 0.92f, 0), 0.085f + q * 0.01f, 0.012f, lod ? 4 : 8);
          if (lod) {
            mb_paint(leafcol(0.92f, 0), L_FIR); P_.flags = VF_ALPHATEST | VF_FOLIAGE;
            for (int k = 0; k < 3; k++) { V3 c = v3(0, H * 0.53f, 0); float a = k * 1.047f, w = R * 1.12f; V3 s = v3(cosf(a) * w, 0, sinf(a) * w), t = v3(0, H * 0.49f, 0); quad2n(v3sub(v3sub(c, s), t), v3sub(v3add(c, s), t), v3add(v3add(c, s), t), v3add(v3sub(c, s), t), 0.5f, 0.5f, 1, 1, v3(0, H * 0.3f, 0), 0.3f); }
          } else {
            int tiers = mid ? 9 : 12, n = 0;
            for (int t = 0; t < tiers; t++) {
              float f = (float)t / tiers, y = 0.42f + f * (H - 1.25f), r = R * (1 - f * 0.80f) * (0.90f + 0.2f * RT(t));
              int k1 = mid ? 5 : t < 8 ? 6 : 5;
              for (int k = 0; k < k1; k++, n++) {
                float a = k * 6.2832f / k1 + t * 1.13f + (RT(n + 40) - 0.5f) * 0.5f, l = r * (0.84f + 0.3f * RT(n + 200)), yy = y + (RT(n + 90) - 0.5f) * 0.18f;
                mb_paint(leafcol(0.72f + 0.26f * RT(n + 300) + 0.10f * f, 0.05f), L_FIR); P_.flags = VF_ALPHATEST | VF_FOLIAGE;
                V3 b = v3(cosf(a) * 0.03f, yy, sinf(a) * 0.03f), c = v3(0, yy - 0.5f, 0);
                bough(b, a, l, 0.10f - 0.10f * f, l * 0.52f, n % 3, 0, c);
                if (!mid || t % 3 == 0) bough(v3(b.x, b.y - l * 0.06f, b.z), a, l * 0.96f, 0.10f - 0.10f * f, l * 0.30f, (n + 1) % 3, 1, c);
              }
            }
            mb_paint(leafcol(0.95f, 0.03f), L_FIR); P_.flags = VF_ALPHATEST | VF_FOLIAGE; /* czubek */
            for (int k = 0; k < 3; k++) card(v3(0, H - 0.62f, 0), v3(0, 1, 0), k * 1.047f + 0.4f, 0.66f, 3, v3(0, H - 1.2f, 0));
          }
        } else if (kind == 3) { /* wierzba płacząca: krótki pień, konary w górę i na boki, z nich zasłona długich witek */
          float tr = 0.95f + q * 0.12f, R = 1.55f + q * 0.12f, H = 2.55f + q * 0.2f; int na = lod == 2 ? 5 : lod ? 7 : 11, id = 0; V3 ctr = v3(0, H * 0.62f, 0);
          mb_paint(0xFFA8987E, L_BARK); if (!lod) pien((const V3[4]){v3(0, -0.10f, 0), v3(0.01f, 0.05f, 0), v3(0.02f, 0.22f, 0), v3(0.05f, tr, 0.03f)}, (const float[4]){0.28f, 0.215f, 0.17f, 0.13f}, 4, 15, 0.16f); else limb(v3(0.02f, -0.1f, 0), v3(0.05f, tr, 0.03f), 0.17f, 0.13f, 4);
          for (int k = 0; k < na; k++) { float a = k * 2.399f, rr = R * (0.45f + 0.5f * RT(k + 10)), y = H * (0.86f + 0.16f * RT(k + 30)) - rr * 0.10f; V3 m = v3(cosf(a) * rr * 0.45f, tr + (y - tr) * 0.72f, sinf(a) * rr * 0.45f), e = v3(cosf(a) * rr, y, sinf(a) * rr);
            if (lod < 2) { mb_paint(0xFFA8987E, L_BARK); limb(v3(0.05f, tr - 0.04f, 0.03f), m, 0.085f, 0.05f, lod ? 3 : 6); if (!lod) limb(m, e, 0.05f, 0.018f, 5); }
            int nw = lod == 2 ? 2 : lod ? 3 : mid ? 4 : 6; for (int j = 0; j < nw; j++, id++) { float b = a + (RT(60 + id) - 0.5f) * 1.5f, o = rr * (0.55f + 0.62f * (j + 0.5f) / nw), top = y + 0.10f - 0.12f * (float)j / nw, len = (1.15f + 0.75f * RT(100 + id)) * (top - 0.35f) / 2.1f, w = lod == 2 ? 0.95f : lod ? 0.62f : mid ? 0.46f : 0.36f;
              V3 t0 = v3(cosf(b) * o, top, sinf(b) * o), t1 = v3(cosf(b) * o * 1.10f, top - len, sinf(b) * o * 1.10f); mb_paint(leafcol(0.66f + 0.30f * RT(140 + id), 0.06f), L_LEAF); P_.flags = VF_ALPHATEST | VF_FOLIAGE; int qd = id & 3; float u = (qd & 1) * 0.5f, v = (qd >> 1) * 0.5f;
              for (int x = 0; x < (lod == 2 || mid ? 1 : 2); x++) { float c = b + 1.5708f + (x ? 1.35f : 0) + (RT(180 + id) - 0.5f) * 0.6f; V3 s = v3(cosf(c) * w * 0.5f, 0, sinf(c) * w * 0.5f); quad2n(v3sub(t1, s), v3add(t1, s), v3add(t0, s), v3sub(t0, s), u + 0.08f, v, u + 0.42f, v + 0.5f, v3(ctr.x, ctr.y, ctr.z), 0.35f); } }
            if (lod < 2 || k < 2) { mb_paint(leafcol(0.80f + 0.16f * RT(220 + k), 0.05f), L_LEAF); P_.flags = VF_ALPHATEST | VF_FOLIAGE; card(v3(e.x * 0.72f, y + 0.12f, e.z * 0.72f), v3norm(v3(e.x * 0.5f, 1, e.z * 0.5f)), RT(240 + k) * 3, lod == 2 ? 1.0f : 0.62f, k & 3, ctr); } }
        } else { /* drzewo liściaste: pień, konary, kępy liści na ich końcach */
          int street = kind == 2;
          float tr = street ? 1.35f + q * 0.1f : 1.05f + q * 0.18f, H = street ? 2.35f + q * 0.12f : 2.5f + q * 0.32f, R = street ? 0.92f + q * 0.05f : 1.30f + q * 0.14f;
          V3 lean = v3((RT(1) - 0.5f) * 0.22f, tr, (RT(2) - 0.5f) * 0.22f), ctr = v3(lean.x, H, lean.z);
          if (lod == 2) {
            mb_paint(0xFF9A8C7C, L_BARK); limb(v3(0, -0.1f, 0), v3(lean.x, H, lean.z), 0.115f, 0.06f, 3); /* pień aż w głąb korony: z daleka nie wisi ona w powietrzu */
            for (int k = 0; k < 3; k++) { float a = k * 1.0472f + RT(3); mb_paint(leafcol(0.80f + 0.14f * RT(5 + k), 0.05f), L_LEAF); P_.flags = VF_ALPHATEST | VF_FOLIAGE; card(v3add(ctr, v3(0, 0.1f, 0)), v3norm(v3(sinf(a) * 0.35f, 1, cosf(a) * 0.35f)), a, R * 1.18f, k, v3(ctr.x, ctr.y - R * 0.4f, ctr.z)); }
            continue;
          }
          mb_paint(street ? 0xFFBEBBA4 : 0xFFAAA68E, L_BARK);
          float tw = street ? 0.085f : 0.115f + q * 0.012f;
          if (!lod) pien((const V3[4]){v3(0, -0.10f, 0), v3(lean.x * 0.03f, 0.04f, lean.z * 0.03f), v3(lean.x * 0.12f, 0.19f, lean.z * 0.12f), lean}, (const float[4]){tw * 1.80f, tw * 1.36f, tw * 1.06f, tw * 0.80f}, 4, 15, 0.16f);
          else limb(v3(lean.x * 0.1f, -0.1f, lean.z * 0.1f), lean, tw * 1.08f, tw * 0.80f, 5);
          V3 cz = v3(ctr.x + (RT(7) - 0.5f) * 0.2f, ctr.y + R * 0.25f, ctr.z + (RT(8) - 0.5f) * 0.2f); limb(v3(lean.x, lean.y - 0.02f, lean.z), cz, tw * 0.78f, tw * 0.22f, lod ? 4 : 8); /* przewodnik: pień idzie dalej przez koronę, konary odchodzą od niego na różnych wysokościach */
          int nl = lod ? 6 : mid ? 8 : 10, id = 0;
          for (int k = 0; k <= nl; k++) {
            float a = k * 2.399f + RT(3), up = k == nl ? 1.0f : 0.02f + 0.86f * (k + 0.6f * RT(10 + k)) / nl, rr = k == nl ? 0.12f : sqrtf(1 - up * up * 0.72f) * (0.84f + 0.32f * RT(90 + k));
            V3 e = v3(ctr.x + cosf(a) * rr * R * 0.66f, ctr.y - R * 0.28f + up * R * 0.92f, ctr.z + sinf(a) * rr * R * 0.66f);
            float on = CLAMP(up * 0.72f - 0.10f, -0.10f, 0.62f); V3 od = on < 0 ? v3(lean.x, lean.y + on, lean.z) : v3add(lean, v3mul(v3sub(cz, lean), on)), kn = v3(od.x + (e.x - od.x) * 0.52f + (RT(20 + k) - 0.5f) * 0.16f, od.y + (e.y - od.y) * 0.40f + 0.02f, od.z + (e.z - od.z) * 0.52f + (RT(30 + k) - 0.5f) * 0.16f);
            mb_paint(street ? 0xFFBEBBA4 : 0xFFAAA68E, L_BARK);
            if (k < nl) { float gr = tw * (0.56f - 0.26f * up); if (lod) { if (k < 4) limb(od, e, gr, gr * 0.3f, 3); } else { limb(od, kn, gr, gr * 0.62f, mid ? 4 : 6); limb(kn, e, gr * 0.62f, gr * 0.18f, mid ? 3 : 5); if (!mid) for (int j = 0; j < 2; j++) { float ja = a + (j ? -0.75f : 0.75f); limb(kn, v3(kn.x + cosf(ja) * R * 0.34f, kn.y + R * (0.16f + 0.14f * RT(320 + k * 2 + j)), kn.z + sinf(ja) * R * 0.34f), gr * 0.42f, gr * 0.10f, 4); } } }
            int nc = lod ? 1 : mid ? 2 : k == nl ? 2 : 3;
            for (int j = 0; j < nc; j++, id++) {
              float ja = RT(50 + id) * 6.28f, jr = lod ? 0 : R * 0.30f, s = lod ? R * 0.62f : R * (0.36f + 0.09f * RT(80 + id));
              V3 c = !lod && j == 0 && k < nl ? v3(kn.x + (e.x - kn.x) * 0.30f, kn.y + (e.y - kn.y) * 0.3f + R * 0.10f, kn.z + (e.z - kn.z) * 0.30f) : v3(e.x + cosf(ja) * jr, e.y + (RT(110 + id) - 0.5f) * R * 0.42f, e.z + sinf(ja) * jr), out = v3sub(c, ctr); /* pierwsza kępa siedzi w środku konara i zasłania rozwidlenie */
              float dep = fminf(v3len(out) / R, 1), low = (c.y - ctr.y) / R;
              V3 d = v3norm(v3(out.x * 0.8f + (RT(140 + id) - 0.5f) * 0.5f, 0.55f * R + out.y, out.z * 0.8f + (RT(170 + id) - 0.5f) * 0.5f));
              mb_paint(leafcol(CLAMP(0.56f + 0.34f * dep + 0.18f * low + 0.10f * RT(200 + id), 0.45f, 1), 0.02f + 0.08f * RT(230 + id)), L_LEAF); P_.flags = VF_ALPHATEST | VF_FOLIAGE;
              float a0 = RT(260 + id) * 3.14f;
              for (int x = 0; x < (lod || mid ? 2 : 3); x++) card(c, d, a0 + x * (lod || mid ? 1.571f : 1.047f), mid ? s * 1.18f : s, (id + x) & 3, ctr);
              if (!lod && !mid) card(v3add(c, v3mul(d, s * 0.15f)), v3norm(v3(d.z + 0.2f, 0.15f, -d.x)), 1.45f, s * 0.95f, (id + 2) & 3, ctr); /* z góry i z dołu też widać liście */
            }
          }
        }
      }
  O = keep;
}
#undef RT
void tree_add(float x, float y, float z, int kind, int lod, uint32_t h) { tree_add_s(x, y, z, kind, lod, h, 1); }
void tree_add_s(float x, float y, float z, int kind, int lod, uint32_t h, float sk) {
  if (mi_mid && lod < 1) lod = 1;
  MB *m = &treeMB[kind][h % TREEV][lod < 0 ? 0 : lod > 3 ? 2 : lod];
  float s = ((kind == 2 ? 0.95f : 0.85f) + (h >> 8 & 15) * 0.024f) * sk;
  int n0 = O->n;
  mb_append_tf(O, m, m4_mul(m4_translate(x, y, z), m4_mul(m4_roty((h >> 12 & 31) * 0.2f), m4_scale(s, s * (0.92f + (h >> 17 & 7) * 0.025f), s))));
  float t = 0.80f + (h >> 20 & 15) * 0.013f, warm = (h >> 24 & 7) * 0.02f;
  for (int i = n0; i < O->n; i++) if (O->v[i].flags & VF_FOLIAGE) { O->v[i].c[0] = (uint8_t)(O->v[i].c[0] * fminf(1, t + warm)); O->v[i].c[1] = (uint8_t)(O->v[i].c[1] * t); O->v[i].c[2] = (uint8_t)(O->v[i].c[2] * t); }
}

/* ---------------------------------------------------------------- kolejka „L” */
#define R_YB 2.85f
#define R_YD 3.0f
#define R_YT 3.5f
typedef struct { PSample *p; int n; float len; } RailRT;
static RailRT Rl[CM_RAIL];
typedef struct { int rail; float s; } StaRT;
static StaRT Sta[CM_STATION];
int rail_count(void) { return G ? G->nrail : 0; }
float rail_len(int r) { return Rl[r].len; }
int rail_pt(int r, float s, V3 *p, V3 *dir) {
  RailRT *q = &Rl[r];
  if (q->n < 2) return 0;
  s = CLAMP(s, 0, q->len);
  int i = (int)(s / q->len * (q->n - 1));
  if (i > q->n - 2) i = q->n - 2;
  while (i > 0 && q->p[i].s > s) i--;
  while (i < q->n - 2 && q->p[i + 1].s < s) i++;
  float d = q->p[i + 1].s - q->p[i].s, t = d > 1e-5f ? (s - q->p[i].s) / d : 0;
  *p = v3(q->p[i].x + (q->p[i + 1].x - q->p[i].x) * t, R_YT, q->p[i].z + (q->p[i + 1].z - q->p[i].z) * t);
  float dx = q->p[i].dx + (q->p[i + 1].dx - q->p[i].dx) * t, dz = q->p[i].dz + (q->p[i + 1].dz - q->p[i].dz) * t, l = sqrtf(dx * dx + dz * dz) + 1e-6f;
  *dir = v3(dx / l, 0, dz / l);
  return 1;
}
void rail_init(void) {
  for (int r = 0; r < G->nrail; r++) {
    const CRail *c = &G->rail[r];
    const CPt *P = &G->pt[c->p0];
    RailRT *q = &Rl[r];
    free(q->p);
    int cap = 0;
    for (int k = 0; k + 1 < c->n; k++) cap += (int)(fabsf(P[k + 1].x - P[k].x) + fabsf(P[k + 1].z - P[k].z)) + 16;
    q->p = (PSample *)calloc((size_t)cap, sizeof(PSample));
    q->n = 0;
    for (int k = 0; k + 1 < c->n; k++) {
      float dx = P[k + 1].x - P[k].x, dz = P[k + 1].z - P[k].z, L = sqrtf(dx * dx + dz * dz), a = k > 0 ? 3.0f : 0, b = k + 2 < c->n ? L - 3.0f : L;
      dx /= L; dz /= L;
      int m = (int)(b - a + 0.5f);
      for (int i = 0; i <= m; i++) { float t = a + (b - a) * i / m; q->p[q->n++] = (PSample){P[k].x + dx * t, R_YT, P[k].z + dz * t, dx, dz, 0}; }
      if (k + 2 < c->n) { /* łuk w narożniku */
        float ex = P[k + 2].x - P[k + 1].x, ez = P[k + 2].z - P[k + 1].z, M = sqrtf(ex * ex + ez * ez);
        ex /= M; ez /= M;
        V3 A = v3(P[k + 1].x - dx * 3, 0, P[k + 1].z - dz * 3), B = v3(P[k + 1].x, 0, P[k + 1].z), C = v3(B.x + ex * 3, 0, B.z + ez * 3);
        for (int i = 1; i < 6; i++) { float t = i / 6.0f, u = 1 - t; V3 p = v3add(v3add(v3mul(A, u * u), v3mul(B, 2 * u * t)), v3mul(C, t * t)), d = v3norm(v3add(v3mul(v3sub(B, A), u), v3mul(v3sub(C, B), t))); q->p[q->n++] = (PSample){p.x, R_YT, p.z, d.x, d.z, 0}; }
      }
    }
    for (int i = 1; i < q->n; i++) { float ex = q->p[i].x - q->p[i - 1].x, ez = q->p[i].z - q->p[i - 1].z; q->p[i].s = q->p[i - 1].s + sqrtf(ex * ex + ez * ez); }
    q->len = q->p[q->n - 1].s;
  }
  for (int i = 0; i < G->nsta; i++) { /* położenie stacji na trasie */
    Sta[i].rail = G->sta[i].rail;
    RailRT *q = &Rl[Sta[i].rail];
    float best = 1e9f;
    for (int k = 0; k < q->n; k++) { float dx = q->p[k].x - G->sta[i].x, dz = q->p[k].z - G->sta[i].z, d = dx * dx + dz * dz; if (d < best) { best = d; Sta[i].s = q->p[k].s; } }
  }
}
static int other_rail(int r, float x, float z, float R) {
  for (int q = 0; q < G->nrail; q++) if (q != r) for (int k = 0; k < Rl[q].n; k++) { float dx = Rl[q].p[k].x - x, dz = Rl[q].p[k].z - z; if (dx * dx + dz * dz < R * R) return 1; }
  return 0;
}
int town_station_count(void) { return G ? G->nsta : 0; }
const char *town_station_name(int i) { return G->sta[i].name; }
float town_station_s(int i, int *rail) { *rail = Sta[i].rail; return Sta[i].s; }
/* wejście: dół schodów; side 0/1 */
int town_station_spot(int i, int side, float *x, float *z, float *yaw) {
  V3 p, d;
  if (!G || i < 0 || i >= G->nsta || !rail_pt(Sta[i].rail, Sta[i].s + 8.6f, &p, &d)) return 0;
  float sd = side ? 1.0f : -1.0f, nx = -d.z * sd, nz = d.x * sd;
  *x = p.x + nx * 2.62f; *z = p.z + nz * 2.62f; *yaw = atan2f(-d.x, -d.z);
  return 1;
}
#define RP(p, o, h) v3((p)->x - (p)->dz * (o), (h), (p)->z + (p)->dx * (o))
#define PIL_EVERY 5
static int pillar_ok(int r, int k, int s, float *x, float *z) {
  PSample *p = &Rl[r].p[k];
  *x = p->x - p->dz * s * 1.9f; *z = p->z + p->dx * s * 1.9f;
  int c = TT((int)floorf(*x), (int)floorf(*z));
  for (int q = -3; q <= 3; q++) if (q && is_road(TT((int)floorf(*x + p->dx * q * 0.55f), (int)floorf(*z + p->dz * q * 0.55f)))) return 0; /* róg skrzyżowania zostaje wolny dla skręcających */
  return !is_road(c) && tile_kind(c) != K_BLOCK && c != '~' && !other_rail(r, p->x, p->z, 2.6f);
}
void rail_scan(void) {
  for (int r = 0; r < G->nrail; r++)
    for (int k = 2; k < Rl[r].n; k += PIL_EVERY)
      for (int s = -1; s <= 1; s += 2) { float x, z; if (pillar_ok(r, k, s, &x, &z)) kxc_box(Tcoll, x, z, 0.2f, 0.2f, atan2f(-Rl[r].p[k].dz, Rl[r].p[k].dx), KXC_SOLID | KXC_CAR | KXC_BULLET); }
  for (int i = 0; i < G->nsta; i++)
    for (int s = -1; s <= 1; s += 2)
      for (int k = 0; k < 8; k++) { /* schody: bryła do wysokości głowy */
        V3 p, d;
        if (rail_pt(Sta[i].rail, Sta[i].s + 5.6f + k * 0.34f, &p, &d)) kxc_box(Tcoll, p.x - d.z * s * 2.62f, p.z + d.x * s * 2.62f, 0.2f, 0.3f, atan2f(-d.z, d.x), KXC_SOLID | KXC_CAR);
      }
  /* słupy sygnalizacji */
  for (int i = 0; i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    for (int k = 0; k < 4; k++) {
      float px = n->x + (k & 1 ? 1 : -1) * (n->hx + CORNER_POLE), pz = n->z + (k & 2 ? 1 : -1) * (n->hz + CORNER_POLE);
      if ((n->light || k == 3) && is_walk(TT((int)floorf(px), (int)floorf(pz)))) brk_add(BRK_SIGNAL, px, 0.06f, pz, 0, 0);
    }
  }
}
static void station_geom(int i) {
  V3 p, d;
  int r = Sta[i].rail;
  rail_pt(r, Sta[i].s, &p, &d);
  float yaw = atan2f(-d.z, d.x);
  const float A = -3.5f, B = 3.5f, yt = R_YT;
  loc_begin();
  for (int s = -1; s <= 1; s += 2) {
    float zi = s * 1.38f, zo = s * 2.35f, z0 = fminf(zi, zo), z1 = fmaxf(zi, zo);
    mb_paint(0xFFE8DCC8, L_WOODFLOOR); bxa(A, yt, z0, B, yt + 0.16f, z1);
    mb_paint(0xFFE8D8A0, L_PAINT); bxa(A, yt + 0.16f, s < 0 ? z1 - 0.06f : z0, B, yt + 0.165f, s < 0 ? z1 : z0 + 0.06f);
    mb_paint(0xFF3E5A48, L_PAINT);
    for (float x = A + 0.25f; x < B; x += 1.6f) { bxa(x, yt + 0.16f, zo - s * 0.14f - 0.04f, x + 0.08f, yt + 1.35f, zo - s * 0.14f + 0.04f); mb_beam(O, v3(x + 0.04f, yt + 1.0f, zo - s * 0.14f), v3(x + 0.04f, yt + 1.32f, zi + s * 0.15f), 0.02f); }
    mb_paint(0xFF8A9A90, L_CORRUGATED);
    { V3 a = v3(A - 0.1f, yt + 1.46f, zo + s * 0.12f), b = v3(B + 0.1f, yt + 1.46f, zo + s * 0.12f), c = v3(B + 0.1f, yt + 1.32f, zi - s * 0.05f), e = v3(A - 0.1f, yt + 1.32f, zi - s * 0.05f);
      if (s > 0) { mb_quad_world(O, a, b, c, e); mb_quad_world(O, b, a, e, c); } else { mb_quad_world(O, b, a, e, c); mb_quad_world(O, a, b, c, e); } }
    /* tylna ścianka z oknami i tablica z nazwą */
    mb_paint(0xFFA8C0A8, L_WOOD_LIGHT); bxa(A + 0.3f, yt + 0.16f, zo - s * 0.05f - 0.02f, B - 0.3f, yt + 0.62f, zo - s * 0.05f + 0.02f);
    int row = street_sign_row(G->sta[i].name);
    if (row >= 0) for (int q = -1; q <= 1; q += 2) {
      float zz = zo - s * 0.1f, x = q * 1.6f;
      mb_paint(0xFFFFFFFF, L_STREETS); P_.emis = 0.25f; P_.flags = VF_NIGHT;
      if (s < 0) mb_quad(O, v3(x - 0.9f, yt + 0.78f, zz), v3(x + 0.9f, yt + 0.78f, zz), v3(x + 0.9f, yt + 1.06f, zz), v3(x - 0.9f, yt + 1.06f, zz), 0, row / 32.0f, 0.5f, (row + 1) / 32.0f);
      else mb_quad(O, v3(x + 0.9f, yt + 0.78f, zz), v3(x - 0.9f, yt + 0.78f, zz), v3(x - 0.9f, yt + 1.06f, zz), v3(x + 0.9f, yt + 1.06f, zz), 0, row / 32.0f, 0.5f, (row + 1) / 32.0f);
    }
    for (float x = A + 1; x < B; x += 2.5f) { mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1; P_.flags = VF_NIGHT; mb_sphere(O, v3(x, yt + 1.22f, (zi + zo) * 0.5f), 0.07f, 0.07f, 0.07f, 6); }
    /* schody na chodnik */
    const int NS = 18;
    float xs = B, xe = B + 4.7f, zc = s * 2.62f, hw = 0.3f, h0 = yt + 0.16f;
    mb_paint(0xFFE8DCC8, L_WOODFLOOR); bxa(B - 0.7f, h0 - 0.06f, zo - 0.06f - (s < 0 ? 0.55f : 0), B, h0, zo + 0.06f + (s > 0 ? 0.55f : 0));
    for (int k = 0; k < NS; k++) { float t = (float)k / NS, y = h0 - (h0 - 0.06f) * (k + 1) / (NS + 1), x = xs + (xe - xs) * t; mb_paint(0xFF9A8468, L_WOODFLOOR); bxa(x, y - 0.03f, zc - hw, x + (xe - xs) / NS + 0.02f, y, zc + hw); }
    mb_paint(0xFF3E5A48, L_PAINT);
    for (int q = -1; q <= 1; q += 2) {
      mb_beam(O, v3(xs, h0 - 0.12f, zc + q * hw), v3(xe, 0.0f, zc + q * hw), 0.06f);
      mb_beam(O, v3(xs, h0 + 0.55f, zc + q * hw), v3(xe, 0.62f, zc + q * hw), 0.022f);
      for (int k = 0; k <= 6; k++) { float t = k / 6.0f, x = xs + (xe - xs) * t, y = h0 + (0.0f - h0) * t; bxa(x - 0.018f, fmaxf(0, y), zc + q * hw - 0.018f, x + 0.018f, y + 0.58f, zc + q * hw + 0.018f); }
    }
    bxa(xe - 0.05f, 0, zc - hw - 0.05f, xe + 0.05f, 1.5f, zc - hw + 0.05f); bxa(xe - 0.05f, 0, zc + hw - 0.05f, xe + 0.05f, 1.5f, zc + hw + 0.05f); /* brama z szyldem */
    bxa(xe - 0.05f, 1.35f, zc - 0.75f, xe + 0.05f, 1.68f, zc + 0.75f);
    if (row >= 0) { mb_paint(0xFFFFFFFF, L_STREETS); P_.emis = 0.4f; P_.flags = VF_NIGHT; mb_quad(O, v3(xe + 0.055f, 1.38f, zc + 0.72f), v3(xe + 0.055f, 1.38f, zc - 0.72f), v3(xe + 0.055f, 1.65f, zc - 0.72f), v3(xe + 0.055f, 1.65f, zc + 0.72f), 0, row / 32.0f, 0.5f, (row + 1) / 32.0f); }
  }
  loc_end(p.x, 0, p.z, yaw, 1);
  for (int s = -1; s <= 1; s += 2) {
    for (float x = A + 1; x < B; x += 2.5f) addlight(p.x + d.x * x - d.z * s * 1.8f, yt + 1.1f, p.z + d.z * x + d.x * s * 1.8f, 1.8f, 1.4f, 0.85f, 3.4f, 5);
    addlight(p.x + d.x * 8.6f - d.z * s * 2.62f, 1.3f, p.z + d.z * 8.6f + d.x * s * 2.62f, 2.0f, 1.6f, 1.0f, 3.6f, 5);
  }
}
static void signal_geom(const CNode *n, int k, float px, float pz) { /* słup z głowicą i tabliczkami ulic */
  const char *ns = town_street_name(n->x, n->z, 1), *ew = town_street_name(n->x, n->z, 0);
  mb_paint(0xFF2E4438, L_PAINT);
  mb_cyl(O, v3(px, 0.06f, pz), 0.075f, 0.05f, 0.14f, 8, 0); mb_cyl(O, v3(px, 0.2f, pz), 0.03f, 0.026f, 1.3f, 7, 0);
  if (n->light) { /* głowica trójkomorowa z daszkami */
    mb_paint(0xFF2A3A30, L_PAINT); mb_rbox(O, v3(px - 0.09f, 1.4f, pz - 0.09f), v3(px + 0.09f, 1.84f, pz + 0.09f), 0.015f);
    mb_cyl(O, v3(px, 1.84f, pz), 0.07f, 0.0f, 0.08f, 8, 0);
    for (int f = 0; f < 4; f++) for (int l = 0; l < 3; l++) {
      float fx = (f == 0) - (f == 1), fz = (f == 2) - (f == 3), y = 1.49f + l * 0.13f;
      mb_paint(0xFF1A1E1C, L_METAL); mb_box_faces(O, v3(px + fx * 0.125f - 0.05f * (fz != 0) - 0.03f * (fx != 0), y + 0.045f, pz + fz * 0.125f - 0.05f * (fx != 0) - 0.03f * (fz != 0)), v3(px + fx * 0.125f + 0.05f * (fz != 0) + 0.03f * (fx != 0), y + 0.055f, pz + fz * 0.125f + 0.05f * (fx != 0) + 0.03f * (fz != 0)), 63);
      mb_paint(l == 2 ? 0xFF5A1A14 : l == 1 ? 0xFF5A4414 : 0xFF14482A, L_WHITE); float cx = px + fx * 0.093f, cz = pz + fz * 0.093f;
      mb_box_faces(O, v3(cx - 0.042f * (fz != 0) - 0.002f, y - 0.042f, cz - 0.042f * (fx != 0) - 0.002f), v3(cx + 0.042f * (fz != 0) + 0.002f, y + 0.042f, cz + 0.042f * (fx != 0) + 0.002f), 63);
    }
  }
  if (k == 0 || k == 3) for (int q = 0; q < 2; q++) { /* tabliczki: ulica E–W wzdłuż x, N–S wzdłuż z */
    const char *nm = q ? ns : ew;
    int row = nm ? street_sign_row(nm) : -1;
    if (row < 0) continue;
    float y = 1.18f + q * 0.13f, w = 0.36f, v0 = row / 32.0f, v1 = (row + 1) / 32.0f, t = 0.012f;
    mb_paint(0xFFFFFFFF, L_STREETS); P_.emis = 0.12f; P_.flags = VF_NIGHT;
    if (!q) { mb_quad(O, v3(px - w, y, pz + t), v3(px + w, y, pz + t), v3(px + w, y + 0.11f, pz + t), v3(px - w, y + 0.11f, pz + t), 0, v0, 0.5f, v1); mb_quad(O, v3(px + w, y, pz - t), v3(px - w, y, pz - t), v3(px - w, y + 0.11f, pz - t), v3(px + w, y + 0.11f, pz - t), 0, v0, 0.5f, v1); }
    else { mb_quad(O, v3(px + t, y, pz + w), v3(px + t, y, pz - w), v3(px + t, y + 0.11f, pz - w), v3(px + t, y + 0.11f, pz + w), 0, v0, 0.5f, v1); mb_quad(O, v3(px - t, y, pz - w), v3(px - t, y, pz + w), v3(px - t, y + 0.11f, pz + w), v3(px - t, y + 0.11f, pz - w), 0, v0, 0.5f, v1); }
  }
}
void rail_chunk(float x0, float z0, float x1, float z1, int lod) {
#define IN(x, z) ((x) >= x0 && (x) < x1 && (z) >= z0 && (z) < z1)
  const uint32_t steel = 0xFF8AA090;
  for (int r = 0; r < G->nrail; r++) {
    RailRT *q = &Rl[r];
    int st = lod ? 2 : 1;
    for (int k = 0; k + 1 < q->n; k += st) {
      PSample *a = &q->p[k], *b = &q->p[k + st < q->n ? k + st : q->n - 1];
      if (!IN(a->x, a->z)) continue;
      float lo = r * 0.004f, yd = R_YD - lo, yt = R_YT - lo;
      int cross = other_rail(r, (a->x + b->x) * 0.5f, (a->z + b->z) * 0.5f, 2.3f);
      V3 pa = v3(a->x, 0, a->z), pb = v3(b->x, 0, b->z);
      mb_paint(steel, L_RIVET); P_.uvs = 0.6f;
      if (!cross) for (int s = -1; s <= 1; s += 2) { /* blachownice */
        bar(pa, pb, s * 1.95f, 0.05f, yd - 0.05f, yt + 0.05f, 4);
        if (!lod) { bar(pa, pb, s * 1.95f, 0.11f, yt + 0.05f, yt + 0.1f, 7); bar(pa, pb, s * 1.95f, 0.11f, yd - 0.1f, yd - 0.05f, 7); }
      }
      mb_paint(0xFF4A4C4C, L_METAL); P_.uvs = 0.6f;
      mb_quad_world(O, RP(a, 1.9f, yd), RP(a, -1.9f, yd), RP(b, -1.9f, yd), RP(b, 1.9f, yd));
      mb_paint(0xFF6A6058, L_GRAVEL); P_.uvs = 0.8f;
      mb_quad_world(O, RP(a, -1.9f, yt - 0.02f), RP(a, 1.9f, yt - 0.02f), RP(b, 1.9f, yt - 0.02f), RP(b, -1.9f, yt - 0.02f));
      if (!lod) {
        float L = sqrtf((b->x - a->x) * (b->x - a->x) + (b->z - a->z) * (b->z - a->z));
        for (int s = -1; s <= 1; s += 2) {
          mb_paint(0xFF5A4636, L_WOOD);
          for (int t = 0; t < 3; t++) { V3 c = v3add(pa, v3mul(v3sub(pb, pa), (t + 0.2f) / 3)), e = v3add(c, v3mul(v3sub(pb, pa), 0.13f / L)); bar(c, e, s * 0.8f, 0.42f, yt - 0.02f, yt + 0.04f, 13); }
          mb_paint(0xFF9A9A9A, L_CHROME);
          for (int w = -1; w <= 1; w += 2) bar(pa, pb, s * 0.8f + w * 0.25f, 0.02f, yt + 0.04f, yt + 0.1f, 5);
          if (!cross) { /* barierka i żebra */
            mb_paint(0xFF3A3C40, L_METAL);
            bar(pa, pb, s * 2.07f, 0.015f, yt + 0.57f, yt + 0.6f, 7);
            V3 e = v3add(pa, v3mul(v3sub(pb, pa), 0.035f / L));
            bar(pa, e, s * 2.07f, 0.015f, yt + 0.1f, yt + 0.57f, 12);
            mb_paint(steel, L_RIVET); bar(pa, e, s * 1.95f, 0.085f, yd - 0.05f, yt + 0.05f, 12);
          }
        }
      }
      if (k % PIL_EVERY == 2 || (lod && k % PIL_EVERY == 1 && 0)) { /* filary */
        int any = 0;
        for (int s = -1; s <= 1; s += 2) {
          float x, z;
          if (!pillar_ok(r, k, s, &x, &z)) continue;
          any = 1;
          float ux = a->dx, uz = a->dz, wx = a->dz * s, wz = -a->dx * s; /* w stronę osi */
          Face f = {x - ux * 0.11f + 0, z - uz * 0.11f, ux, uz, 0, 0};
          (void)f;
          mb_paint(steel, L_RIVET); P_.uvs = 0.6f;
          bar(v3(x - ux * 0.11f, 0, z - uz * 0.11f), v3(x + ux * 0.11f, 0, z + uz * 0.11f), 0, 0.11f, 0.3f, R_YB - 0.12f, 12);
          if (lod) continue;
          bar(v3(x - ux * 0.17f, 0, z - uz * 0.17f), v3(x + ux * 0.17f, 0, z + uz * 0.17f), 0, 0.17f, R_YB - 0.15f, R_YB, 14);
          mb_beam(O, v3(x + wx * 0.1f, R_YB - 0.75f, z + wz * 0.1f), v3(x + wx * 0.75f, R_YB - 0.02f, z + wz * 0.75f), 0.045f);
          for (int e = -1; e <= 1; e += 2) mb_beam(O, v3(x + e * ux * 0.1f, R_YB - 0.75f, z + e * uz * 0.1f), v3(x + e * ux * 0.75f, R_YB - 0.02f, z + e * uz * 0.75f), 0.04f);
          mb_paint(0xFFA8A298, L_STONE); bar(v3(x - ux * 0.2f, 0, z - uz * 0.2f), v3(x + ux * 0.2f, 0, z + uz * 0.2f), 0, 0.2f, 0.0f, 0.32f, 13);
        }
        if (any || !lod) { mb_paint(steel, L_RIVET); P_.uvs = 0.6f; bar(v3(a->x - a->dx * 0.12f, 0, a->z - a->dz * 0.12f), v3(a->x + a->dx * 0.12f, 0, a->z + a->dz * 0.12f), 0, 2.2f, R_YB, R_YD, 14); }
        if (!lod && k % 10 == 2) { mb_paint(0xFFFFE6B0, L_WHITE); P_.emis = 1; P_.flags = VF_NIGHT; mb_sphere(O, v3(a->x + a->dx, R_YD - 0.14f, a->z + a->dz), 0.07f, 0.07f, 0.07f, 6); addlight(a->x + a->dx, R_YD - 0.25f, a->z + a->dz, 1.7f, 1.3f, 0.8f, 4.2f, 5); }
      }
      if (!lod && (k == 0 || k + 2 >= q->n)) { mb_paint(0xFFB02A20, L_PAINT); PSample *e = k ? b : a; for (int s = -1; s <= 1; s += 2) bar(v3(e->x - e->dx * 0.1f, 0, e->z - e->dz * 0.1f), v3(e->x + e->dx * 0.1f, 0, e->z + e->dz * 0.1f), s * 0.8f, 0.35f, R_YT, R_YT + 0.42f, 13); }
    }
  }
  if (lod) return;
  for (int i = 0; i < G->nsta; i++) if (IN(G->sta[i].x, G->sta[i].z)) station_geom(i);
  /* sygnalizacja i tabliczki z nazwami ulic */
  for (int i = 0; i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    if (!IN(n->x, n->z)) continue;
    for (int k = 0; k < 4; k++) {
      float sx = k & 1 ? 1 : -1, sz = k & 2 ? 1 : -1, px = n->x + sx * (n->hx + CORNER_POLE), pz = n->z + sz * (n->hz + CORNER_POLE);
      if (!(n->light || k == 3) || !is_walk(TT((int)floorf(px), (int)floorf(pz)))) continue;
      if (!brk_gone(px, pz)) signal_geom(n, k, px, pz);
    }
  }
}

/* ---------------------------------------------------------------- ogrodzenia */
static void fence_iter(int geom, float x0, float z0, float x1, float z1) {
  for (int i = 0; i < G->nfence; i++) {
    const CFence *f = &G->fence[i];
    int line = f->x0 == f->x1 || f->z0 == f->z1;
    for (int e = 0; e < (line ? 1 : 4); e++) {
      float ax, az, bx_, bz;
      if (line) { ax = f->x0; az = f->z0; bx_ = f->x1; bz = f->z1; }
      else { float X[5] = {f->x0, f->x1, f->x1, f->x0, f->x0}, Z[5] = {f->z0, f->z0, f->z1, f->z1, f->z0}; ax = X[e]; az = Z[e]; bx_ = X[e + 1]; bz = Z[e + 1]; }
      float L = fabsf(bx_ - ax) + fabsf(bz - az);
      int n = (int)(L + 0.5f);
      for (int k = 0; k < n; k++) {
        V3 a = v3(ax + (bx_ - ax) * k / n, 0, az + (bz - az) * k / n), b = v3(ax + (bx_ - ax) * (k + 1) / n, 0, az + (bz - az) * (k + 1) / n);
        float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
        if (is_road(TT((int)floorf(mx - 0.1f), (int)floorf(mz - 0.1f))) || is_road(TT((int)floorf(mx + 0.1f), (int)floorf(mz + 0.1f)))) continue;
        if (f->kind == 1 && k % 14 == 7) continue; /* furtki do parku */
        int alongX = fabsf(b.x - a.x) > 0.5f;
        if (!geom) { kxc_box(Tcoll, mx, mz, alongX ? 0.5f : 0.06f, alongX ? 0.06f : 0.5f, 0, KXC_SOLID | KXC_CAR); continue; }
        if (!IN(mx, mz)) continue;
        if (f->kind == 1) { /* żeliwne z murkiem */
          mb_paint(0xFFB8B0A4, L_STONE); P_.uvs = 0.7f; bar(a, b, 0, 0.09f, 0, 0.2f, 5);
          mb_paint(0xFFFFFFFF, L_FENCE); P_.flags = VF_ALPHATEST;
          V3 a1 = a, b1 = b; a.y = b.y = 0.2f; a1.y = b1.y = 0.95f;
          mb_quad(O, a, b, b1, a1, 0, 0, 1, 1); mb_quad(O, b, a, a1, b1, 0, 0, 1, 1);
          if (k % 7 == 0) { mb_paint(0xFFC8C0B0, L_STONE); bx(a.x - 0.12f, 0, a.z - 0.12f, a.x + 0.12f, 1.05f, a.z + 0.12f); mb_sphere(O, v3(a.x, 1.13f, a.z), 0.1f, 0.1f, 0.1f, 8); }
        } else { /* drewniana zagroda */
          mb_paint(0xFF8A7458, L_WOOD); bx(a.x - 0.05f, 0, a.z - 0.05f, a.x + 0.05f, 0.75f, a.z + 0.05f);
          for (int q = 0; q < 3; q++) bar(a, b, 0.05f, 0.015f, 0.18f + q * 0.22f, 0.27f + q * 0.22f, 7);
        }
      }
    }
  }
}
void fence_chunk(float x0, float z0, float x1, float z1) { fence_iter(1, x0, z0, x1, z1); }
void fence_scan(void) { fence_iter(0, 0, 0, 0, 0); }

/* ---------------------------------------------------------------- wyposażenie chodników i dzielnic portowych */
static float yaw_open(int x, int z) {
  static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  int best = 0, bs = -1;
  for (int k = 0; k < 4; k++) {
    if (tile_kind(TT(x + D[k][0], z + D[k][1])) != K_FLOOR) continue;
    int s = 1 + (tile_kind(TT(x - D[k][0], z - D[k][1])) == K_BLOCK ? 4 : 0) + (tile_kind(TT(x + 2 * D[k][0], z + 2 * D[k][1])) == K_FLOOR);
    if (s > bs) { bs = s; best = k; }
  }
  return atan2f((float)D[best][0], (float)D[best][1]);
}
static void pole_geom(float x, float z, float fy) { /* słup telefoniczny ze skrzynką policyjną */
  mb_paint(0xFF5A4A3A, L_WOOD); P_.uvs = 2; mb_cyl(O, v3(x, 0.06f, z), 0.075f, 0.06f, 4.4f, 7, 0);
  mb_box(O, v3(x - 0.5f * fabsf(cosf(fy)) - 0.03f, 4.0f, z - 0.5f * fabsf(sinf(fy)) - 0.03f), v3(x + 0.5f * fabsf(cosf(fy)) + 0.03f, 4.08f, z + 0.5f * fabsf(sinf(fy)) + 0.03f));
  mb_paint(0xFF2A4A7A, L_PAINT); mb_rbox(O, v3(x - 0.1f, 0.75f, z - 0.1f), v3(x + 0.1f, 1.05f, z + 0.1f), 0.02f);
}
void town_post_mesh(int kind, float x, float z, MB *out) {
  MB *k = O; O = out;
  if (Mi) ul_post_mesh(x, z);
  else if (kind == BRK_POLE) pole_geom(x, z, brk_draw_yaw(x, z));
  else for (int i = 0; i < G->nnode; i++) {
    const CNode *n = &G->node[i];
    if (fabsf(fabsf(n->x - x) - n->hx - CORNER_POLE) + fabsf(fabsf(n->z - z) - n->hz - CORNER_POLE) < 0.05f) { signal_geom(n, (x > n->x) | (z > n->z) << 1, x, z); break; }
  }
  O = k;
  for (int v = 0; v < out->n; v++) { out->v[v].p[0] -= x; out->v[v].p[1] -= 0.06f; out->v[v].p[2] -= z; }
}
static void put(int md, float x, float y, float z, float yaw) { if (!Tscan && g_render) model_add(O, md, x, y, z, yaw, 1, 0); }
void furniture_tile(int x, int z) {
  int c = TT(x, z);
  float X = x + 0.5f, Z = z + 0.5f;
  uint32_t h = H32(x, z, 41);
  switch (c) {
    case 'L':
      if (Tscan) brk_add(BRK_LAMP, X, 0.06f, Z, 0, 0);
      else if (!brk_gone(X, Z)) { put(MD_LAMP, X, 0.06f, Z, 0); addlight(X, 2.11f, Z, 3.4f, 2.5f, 1.45f, 7.5f, 3); }
      return;
    case 'X': {
      if (Tscan) return;
      float y0 = (h % 7) * 0.2f - 0.6f, cy = cosf(y0), sy = sinf(y0);
      V3 he = v3(0.27f, 0.27f, 0.27f);
      static const float o[3][3] = {{-0.14f, 0, 0.02f}, {0.2f, 0, -0.05f}, {0, 0.54f, 0}};
      if (h % 3) add_dyn(MD_CRATE, X, 0, Z, y0, 1, he, 30);
      else for (int k = 0; k < 3; k++) add_dyn(MD_CRATE, X + o[k][0] * cy + o[k][2] * sy, o[k][1], Z - o[k][0] * sy + o[k][2] * cy, y0 + (k == 1 ? 0.3f : k == 2 ? -0.2f : 0), k == 2 ? 0.85f : 1.0f, he, 30);
      return;
    }
    case 'k': if (!Tscan) { add_dyn(MD_BARREL, X, 0, Z, (h % 9) * 0.7f, 1, v3(0.2f, 0.27f, 0.2f), 55); if (h % 2) add_dyn(MD_BARREL, X + 0.22f, 0, Z - 0.18f, 1, 0.9f, v3(0.2f, 0.27f, 0.2f), 55); } return;
    case 'C': { /* ciężarówka zajmująca kilka kafli */
      int n = 1;
      if (TT(x - 1, z) == 'C') return;
      while (TT(x + n, z) == 'C') n++;
      put(n > 1 ? MD_TRUCK : MD_CAR, x + n * 0.5f, 0, Z, 0);
      return;
    }
    case 'm': put(MD_MACHINE, X, 0, Z, (h % 4) * 1.57f); return;
    case 't': put(MD_TABLE, X, 0, Z, 0); return;
    case 'e': { float y = yaw_open(x, z); if (Tscan) { brk_add(BRK_BENCH, X, 0, Z, y + PI_F, y + PI_F); add_seat(X, Z, y, 0.25f); } else if (!brk_gone(X, Z)) put(MD_BENCH, X, 0, Z, y + PI_F); return; }
    case '/': /* ławki przy alejkach parkowych */
      if (h % 23 == 0 && (TT(x, z - 1) == '"' || TT(x - 1, z) == '"')) {
        int up = TT(x, z - 1) == '"';
        float bx_ = up ? X : x + 0.18f, bz = up ? z + 0.18f : Z, y = up ? 0 : PI_F / 2;
        if (Tscan) { brk_add(BRK_BENCH, bx_, 0, bz, y + PI_F, y + PI_F); add_seat(bx_, bz, y, 0.27f); } else if (!brk_gone(bx_, bz)) put(MD_BENCH, bx_, 0.0f, bz, y + PI_F);
      }
      return;
    default: break;
  }
  if (c != ',') return;
  h = H32(x, z, 61);
  static const int D[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
  int rd = -1, nr = 0, door = 0, wall = -1;
  for (int k = 0; k < 4; k++) {
    int n = TT(x + D[k][0], z + D[k][1]);
    if (n == '.' || n == 'c') { rd = k; nr++; }
    if (n == 'D' || n == 'G' || n == 'a') door = 1;
    if (tile_kind(n) == K_BLOCK && n != 'x') wall = k;
  }
  if (nr > 1) return; /* narożnik skrzyżowania */
  if (rd >= 0) {
    if (h % 100 > 8) return;
    float ox = D[rd][0] * 0.3f, oz = D[rd][1] * 0.3f, fy = atan2f((float)D[rd][0], (float)D[rd][1]);
    int pick = (h >> 8) % 5;
    if (!Tscan && brk_gone(X + ox, Z + oz)) return;
    if (pick <= 1) { if (Tscan) brk_add(BRK_HYDRANT, X + ox, 0.06f, Z + oz, 0, fy); else put(MD_HYDRANT, X + ox, 0.06f, Z + oz, fy); }
    else if (pick == 2) { if (Tscan) brk_add(BRK_MAILBOX, X + ox, 0.06f, Z + oz, fy, fy); else put(MD_MAILBOX, X + ox, 0.06f, Z + oz, fy); }
    else if (pick == 3) { if (!Tscan) add_dyn(MD_TRASH, X + ox, 0.06f, Z + oz, fy, 1, v3(0.14f, 0.18f, 0.14f), 12); }
    else if (Tscan) brk_add(BRK_POLE, X + ox, 0.06f, Z + oz, 0, fy);
    else if (g_render) pole_geom(X + ox, Z + oz, fy);
  } else if (wall >= 0 && !door && h % 100 < 3) {
    float yw = atan2f(-(float)D[wall][0], -(float)D[wall][1]);
    /* nie zastawiaj wejść do sklepów */
    float sx, sz, nx, nz;
    for (int i = 0; city_shop_spot(i, &sx, &sz, &nx, &nz); i++) if (fabsf(sx - X) < 1.5f && fabsf(sz - Z) < 1.5f) return;
    float bx_ = X + D[wall][0] * 0.26f, bz = Z + D[wall][1] * 0.26f;
    if (!Tscan && brk_gone(bx_, bz)) return;
    if ((h >> 8) % 3 == 0) { if (Tscan) brk_add(BRK_KIOSK, bx_, 0.06f, bz, yw, yw); else put(MD_NEWSSTAND, bx_, 0.06f, bz, yw); }
    else if (Tscan) { brk_add(BRK_BENCH, bx_, 0.06f, bz, yw + PI_F, yw + PI_F); add_seat(bx_, bz, yw, 0.31f); }
    else put(MD_BENCH, bx_, 0.06f, bz, yw + PI_F);
  }
}

/* ---------------------------------------------------------------- duże obiekty */
static void wheels(float cx, float r, int n, float step, float hz) {
  mb_paint(0xFF2A2624, L_METAL);
  for (int i = 0; i < n; i++) for (int s = -1; s <= 1; s += 2) mb_cyl_z(O, v3(cx + (i - (n - 1) * 0.5f) * step, r + 0.11f, s * hz), r, 0.07f, 12, 3);
}
static void bogie(float x) { wheels(x, 0.2f, 2, 0.75f, 0.38f); mb_paint(0xFF1E1C1A, L_METAL); bxa(x - 0.65f, 0.26f, -0.5f, x + 0.65f, 0.42f, -0.4f); bxa(x - 0.65f, 0.26f, 0.4f, x + 0.65f, 0.42f, 0.5f); }
static void cow(float x, float z, float a, uint32_t col) {
  MB *k = O; static MB c; if (!c.v) mb_init(&c); mb_reset(&c); O = &c;
  mb_paint(col, L_CLOTH);
  mb_sphere(O, v3(0, 0.52f, 0), 0.42f, 0.2f, 0.17f, 9); mb_sphere(O, v3(0.5f, 0.6f, 0), 0.15f, 0.1f, 0.08f, 7); mb_beam(O, v3(0.3f, 0.6f, 0), v3(0.45f, 0.62f, 0), 0.08f);
  for (int i = 0; i < 4; i++) { float lx = i & 1 ? 0.26f : -0.26f, lz = i & 2 ? 0.1f : -0.1f; mb_cyl(O, v3(lx, 0, lz), 0.03f, 0.045f, 0.42f, 5, 0); }
  mb_paint(0xFFE8D8C0, L_WHITE); mb_beam(O, v3(0.46f, 0.68f, -0.13f), v3(0.46f, 0.68f, 0.13f), 0.014f);
  mb_paint(0xFF2A2018, L_CLOTH); mb_beam(O, v3(-0.42f, 0.58f, 0), v3(-0.46f, 0.25f, 0), 0.015f);
  O = k; mb_append_tf(O, &c, m4_mul(m4_translate(x, 0, z), m4_roty(a)));
}
/* kolizje w układzie lokalnym obiektu */
static const CDeco *Dc;
static void cb(float x, float z, float hx, float hz, unsigned m) { float c = cosf(Dc->yaw), s = sinf(Dc->yaw), k = Dc->s; kxc_box(Tcoll, Dc->x + (x * c + z * s) * k, Dc->z + (-x * s + z * c) * k, hx * k, hz * k, Dc->yaw, m); }
static void cc(float x, float z, float r, unsigned m) { float c = cosf(Dc->yaw), s = sinf(Dc->yaw), k = Dc->s; kxc_circle(Tcoll, Dc->x + (x * c + z * s) * k, Dc->z + (-x * s + z * c) * k, r * k, m); }
void deco_scan(int i) {
  const unsigned A = KXC_SOLID | KXC_CAR | KXC_BULLET, B = KXC_SOLID | KXC_CAR;
  Dc = &G->deco[i];
  if (Dc->kind >= DK_GASSTATION) { CDeco one = *Dc; if (one.kind == DK_PARKROW) one.s = 1; Dc = &one; lot_scan(&one, cb, cc); return; }
  switch (Dc->kind) {
    case DK_CHIMNEY: cc(0, 0, 1.05f, A); break;
    case DK_GASHOLDER: cc(0, 0, 5.2f, A); break;
    case DK_WATERTOWER: for (int k = 0; k < 4; k++) cc(k & 1 ? 1.6f : -1.6f, k & 2 ? 1.6f : -1.6f, 0.2f, A); break;
    case DK_STOCKGATE: cb(-3.4f, 0, 1.1f, 0.8f, A); cb(3.4f, 0, 1.1f, 0.8f, A); cb(-1.5f, 0, 0.3f, 0.7f, A); cb(1.5f, 0, 0.3f, 0.7f, A); break;
    case DK_CATTLE: break;
    case DK_BOXCAR: case DK_TANKCAR: cb(0, 0, 3.0f, 0.75f, A); break;
    case DK_LOCO: cb(0, 0, 4.0f, 0.75f, A); cb(-5.6f, 0, 1.5f, 0.75f, A); break;
    case DK_SILO: for (int k = 0; k < 2; k++) cc(0, k * 3.6f - 1.8f, 1.9f, A); break;
    case DK_CRANE: for (int k = 0; k < 4; k++) cb(k & 1 ? 3.6f : -3.6f, k & 2 ? 1.6f : -1.6f, 0.3f, 0.3f, A); break;
    case DK_FOUNTAIN: cc(0, 0, 3.1f, B); break;
    case DK_STATUE: cb(0, 0, 0.8f, 0.6f, A); break;
    case DK_BANDSTAND: cc(0, 0, 2.6f, B); break;
    case DK_GAZEBO: for (int k = 0; k < 6; k++) { float a = k * 1.0472f; cc(cosf(a) * 1.5f, sinf(a) * 1.5f, 0.08f, B); } break;
    case DK_LIGHTHOUSE: cc(0, 0, 1.1f, A); break;
    case DK_BOAT: break;
    case DK_FREIGHTER: break;
    case DK_CABIN: cb(0, 0, 1.7f, 1.3f, A); break;
    case DK_WOODPILE: cb(0, 0, 0.9f, 0.35f, B); break;
    case DK_LOOKOUT: cb(0, -1.15f, 1.3f, 0.08f, B); cb(-1.25f, 0, 0.08f, 1.1f, B); break;
    case DK_RADIOMAST: cc(0, 0, 0.8f, A); break;
    case DK_LUMBER: cb(0, 0, 1.4f, 0.55f, A); break;
    case DK_COAL: cc(0, 0, 1.7f, B); break;
    case DK_STALL: cb(0, 0, 0.75f, 0.35f, B); break;
    default: break;
  }
}
void deco_build(int i, int lod) {
  const CDeco *d = &G->deco[i];
  float gy = town_terrain(d->x, d->z);
  int sg = lod ? 8 : 18;
  if (lod && (d->kind == DK_CATTLE || d->kind == DK_STALL || d->kind == DK_WOODPILE || d->kind == DK_LOOKOUT)) return;
  if (d->kind >= DK_GASSTATION) {
    if (lod && (d->kind == DK_CAROUSEL)) return;
    loc_begin(); lot_build(i, lod); loc_end(d->x, gy, d->z, d->yaw, d->kind == DK_PARKROW ? 1 : d->s);
    if (!lod) lot_lights(d, gy);
    return;
  }
  if (d->kind == DK_BOAT) return; /* łodzie kołyszą się: plywanie.c */
  loc_begin();
  switch (d->kind) {
    case DK_CHIMNEY: {
      const float H = 15;
      mb_paint(0xFFE8C8B0, L_BRICK_DARK); P_.uvs = 0.7f; bx(-1.1f, 0, -1.1f, 1.1f, 1.6f, 1.1f); mb_cyl(O, v3(0, 1.6f, 0), 0.92f, 0.58f, H - 1.6f, sg, 0);
      mb_paint(0xFFD0C8B8, L_STONE); bxa(-1.18f, 1.6f, -1.18f, 1.18f, 1.75f, 1.18f); mb_cyl(O, v3(0, H - 0.7f, 0), 0.72f, 0.72f, 0.22f, sg, 3);
      mb_paint(0xFF2A2420, L_BRICK_DARK); mb_cyl(O, v3(0, H - 0.05f, 0), 0.62f, 0.62f, 0.1f, sg, 3);
      if (!lod) { mb_paint(0xFF3A3C40, L_METAL); for (int k = 0; k < 6; k++) mb_cyl(O, v3(0, 3 + k * 2.0f, 0), 0.92f - (1.4f + k * 2.0f) * 0.0254f + 0.02f, 0.92f - (1.5f + k * 2.0f) * 0.0254f + 0.02f, 0.08f, sg, 0); }
      break;
    }
    case DK_GASHOLDER: {
      mb_paint(0xFF7A8A8A, L_RIVET); P_.uvs = 0.4f; mb_cyl(O, v3(0, 0, 0), 4.7f, 4.7f, 6.5f, lod ? 14 : 32, 0); mb_cyl(O, v3(0, 6.5f, 0), 4.7f, 0.4f, 0.8f, lod ? 14 : 32, 2);
      mb_paint(0xFF5A6A6A, L_METAL);
      int nc = lod ? 7 : 14;
      for (int k = 0; k < nc; k++) { float a = k * 6.2832f / nc, b = (k + 1) * 6.2832f / nc; V3 p = v3(cosf(a) * 5.1f, 0, sinf(a) * 5.1f), q = v3(cosf(b) * 5.1f, 0, sinf(b) * 5.1f); mb_beam(O, p, v3(p.x, 9.5f, p.z), 0.09f); for (int y = 1; y <= 3; y++) mb_beam(O, v3(p.x, y * 3.15f, p.z), v3(q.x, y * 3.15f, q.z), 0.05f); if (!lod) for (int y = 0; y < 3; y++) mb_beam(O, v3(p.x, y * 3.15f, p.z), v3(q.x, (y + 1) * 3.15f, q.z), 0.025f); }
      break;
    }
    case DK_WATERTOWER: {
      mb_paint(0xFF6A7A78, L_METAL);
      for (int k = 0; k < 4; k++) { float sx = k & 1 ? 1 : -1, sz = k & 2 ? 1 : -1; mb_beam(O, v3(sx * 1.6f, 0, sz * 1.6f), v3(sx * 1.05f, 7, sz * 1.05f), 0.1f); if (!lod) for (int y = 0; y < 3; y++) { float r0 = 1.6f - y * 0.18f, r1 = 1.6f - (y + 1) * 0.18f, y0 = y * 2.33f, y1 = y0 + 2.33f; mb_beam(O, v3(sx * r0, y0, -sx * sz * sx * r0), v3(-sx * r1, y1, -sx * sz * sx * r1), 0.03f); mb_beam(O, v3(-sz * sx * sz * r0, y0, sz * r0), v3(-sz * sx * sz * r1, y1, -sz * r1), 0.03f); } }
      mb_cyl(O, v3(0, 0, 0), 0.18f, 0.18f, 7, 8, 0);
      mb_paint(0xFFB8C8C4, L_RIVET); P_.uvs = 0.5f; mb_sphere(O, v3(0, 7.4f, 0), 2.0f, 0.9f, 2.0f, sg); mb_cyl(O, v3(0, 7.4f, 0), 2.0f, 2.0f, 2.6f, sg, 0); mb_paint(0xFF8A4A3A, L_METAL); mb_cyl(O, v3(0, 10, 0), 2.15f, 0.05f, 1.2f, sg, 0);
      break;
    }
    case DK_STOCKGATE: { /* kamienna brama rzeźni: łuk główny i dwa boczne, wieżyczki */
      mb_paint(0xFFE4D8C0, L_STONE); P_.uvs = 0.5f;
      for (int s = -1; s <= 1; s += 2) { bx(s * 3.4f - 1.1f, 0, -0.8f, s * 3.4f + 1.1f, 5.2f, 0.8f); bx(s * 1.5f - 0.3f, 0, -0.7f, s * 1.5f + 0.3f, 3.0f, 0.7f); bx(s * 2.05f - 0.3f, 2.4f, -0.6f, s * 2.05f + 0.3f, 4.0f, 0.6f); mb_cyl(O, v3(s * 3.4f, 5.2f, 0), 0.8f, 0.75f, 1.6f, 10, 0); mb_paint(0xFF6A7A70, L_SHINGLE); mb_cyl(O, v3(s * 3.4f, 6.8f, 0), 1.0f, 0.02f, 1.5f, 10, 0); mb_paint(0xFFE4D8C0, L_STONE); P_.uvs = 0.5f; }
      mb_arch_z(O, v3(0, 3.0f, 0), 1.2f, 0.5f, 0.7f, 0, PI_F, 12); bxa(-1.8f, 4.35f, -0.6f, 1.8f, 5.0f, 0.6f);
      { V3 a = v3(-2.0f, 5.0f, 0.62f), b = v3(2.0f, 5.0f, 0.62f), t = v3(0, 6.2f, 0.62f), a2 = v3(-2.0f, 5.0f, -0.62f), b2 = v3(2.0f, 5.0f, -0.62f), t2 = v3(0, 6.2f, -0.62f); mb_quad_world(O, a, b, t, t); mb_quad_world(O, b2, a2, t2, t2); mb_paint(0xFF6A7A70, L_SHINGLE); mb_quad_world(O, a2, a, t, t2); mb_quad_world(O, b, b2, t2, t); }
      mb_paint(0xFF5A4030, L_CLOTH); mb_sphere(O, v3(0, 4.68f, 0.68f), 0.2f, 0.24f, 0.14f, 8); mb_paint(0xFFE8DCC8, L_WHITE); mb_beam(O, v3(-0.34f, 4.86f, 0.68f), v3(0.34f, 4.86f, 0.68f), 0.03f); /* głowa byka */
      break;
    }
    case DK_CATTLE: { static const uint32_t C[4] = {0xFF6A4028, 0xFF8A6A4A, 0xFF3A2A22, 0xFFB09070}; for (int k = 0; k < 5; k++) { uint32_t h = H32(i, k, 91); cow(-1.2f + (k % 3) * 1.15f + (h & 3) * 0.08f, k < 3 ? -1.2f : 1.0f, (h >> 4) % 62 * 0.1f, C[(h >> 9) % 4]); } break; }
    case DK_BOXCAR: {
      static const uint32_t C[4] = {0xFF8A3A28, 0xFF6A4A38, 0xFF9A6A30, 0xFF4A5A4A};
      mb_paint(C[H32(i, 1, 3) % 4], L_SIDING); P_.uvs = 1.2f; bxa(-3.0f, 0.55f, -0.75f, 3.0f, 2.05f, 0.75f);
      mb_paint(0xFF5A5450, L_METAL); mb_quad_world(O, v3(-3.05f, 2.05f, 0.8f), v3(3.05f, 2.05f, 0.8f), v3(3.05f, 2.22f, 0), v3(-3.05f, 2.22f, 0)); mb_quad_world(O, v3(3.05f, 2.05f, -0.8f), v3(-3.05f, 2.05f, -0.8f), v3(-3.05f, 2.22f, 0), v3(3.05f, 2.22f, 0));
      if (!lod) { mb_paint(0xFF2A2624, L_METAL); for (int s = -1; s <= 1; s += 2) { bxa(-0.75f, 0.56f, s * 0.77f - 0.02f, 0.75f, 2.0f, s * 0.77f + 0.02f); bxa(-1.5f, 0.5f, s * 0.8f - 0.02f, 1.5f, 0.56f, s * 0.8f + 0.02f); bxa(-1.5f, 2.0f, s * 0.8f - 0.02f, 1.5f, 2.05f, s * 0.8f + 0.02f); for (int k = 0; k < 5; k++) bxa(2.7f, 0.7f + k * 0.26f, s * 0.78f - 0.02f, 2.95f, 0.73f + k * 0.26f, s * 0.78f + 0.02f); } mb_paint(0xFFE8E0D0, L_GHOST); P_.flags = VF_ALPHATEST; mb_quad(O, v3(-2.7f, 1.0f, 0.756f), v3(-1.0f, 1.0f, 0.756f), v3(-1.0f, 1.7f, 0.756f), v3(-2.7f, 1.7f, 0.756f), 0, 0.25f, 0.5f, 0.5f); }
      mb_paint(0xFF1E1C1A, L_METAL); bxa(-3.15f, 0.42f, -0.55f, 3.15f, 0.55f, 0.55f); bogie(-2.1f); bogie(2.1f);
      break;
    }
    case DK_TANKCAR: {
      mb_paint(0xFF2A2C30, L_RIVET); P_.uvs = 0.6f; mb_cyl_x(O, v3(0, 1.25f, 0), 0.68f, 5.6f, sg, 3); mb_cyl(O, v3(0, 1.85f, 0), 0.36f, 0.36f, 0.42f, 12, 2);
      mb_paint(0xFFE8E0D0, L_PAINT); bxa(-2.9f, 0.52f, -0.7f, 2.9f, 0.58f, 0.7f); mb_paint(0xFF1E1C1A, L_METAL); bxa(-3.1f, 0.4f, -0.5f, 3.1f, 0.52f, 0.5f); bogie(-2.1f); bogie(2.1f);
      break;
    }
    case DK_LOCO: { /* parowóz z tendrem, przód w +x */
      mb_paint(0xFF1C1E20, L_RIVET); P_.uvs = 0.6f; mb_cyl_x(O, v3(0.9f, 1.4f, 0), 0.62f, 5.4f, sg, 3); mb_paint(0xFF2A2C2E, L_METAL); mb_cyl_x(O, v3(3.7f, 1.4f, 0), 0.52f, 0.12f, sg, 3);
      mb_cyl(O, v3(3.0f, 1.95f, 0), 0.2f, 0.26f, 0.5f, 12, 0); mb_cyl(O, v3(1.4f, 1.95f, 0), 0.26f, 0.22f, 0.32f, 12, 2); mb_cyl(O, v3(0.0f, 1.95f, 0), 0.3f, 0.26f, 0.3f, 12, 2);
      bxa(-3.6f, 0.75f, -0.72f, -1.8f, 2.35f, 0.72f); mb_paint(0xFF3A3432, L_ROOF); bxa(-3.8f, 2.35f, -0.8f, -1.65f, 2.45f, 0.8f); mb_paint(0xFF5A6A74, L_WINDOW); bxa(-3.2f, 1.55f, -0.73f, -2.2f, 2.1f, 0.73f);
      mb_paint(0xFF1C1E20, L_METAL); bxa(-3.8f, 0.62f, -0.6f, 3.8f, 0.78f, 0.6f); bxa(3.6f, 0.25f, -0.7f, 3.9f, 0.7f, 0.7f); mb_quad_world(O, v3(4.35f, 0.12f, 0), v3(3.9f, 0.12f, -0.65f), v3(3.9f, 0.6f, -0.65f), v3(3.95f, 0.6f, 0)); mb_quad_world(O, v3(3.9f, 0.12f, 0.65f), v3(4.35f, 0.12f, 0), v3(3.95f, 0.6f, 0), v3(3.9f, 0.6f, 0.65f));
      mb_paint(0xFF3A3432, L_METAL); for (int k = 0; k < 4; k++) for (int s = -1; s <= 1; s += 2) mb_cyl_z(O, v3(-1.6f + k * 1.0f, 0.55f, s * 0.42f), 0.44f, 0.09f, sg, 3); wheels(2.9f, 0.24f, 2, 0.6f, 0.42f);
      mb_paint(0xFF9A9A98, L_CHROME); for (int s = -1; s <= 1; s += 2) { bxa(-1.6f, 0.52f, s * 0.5f - 0.03f, 1.4f, 0.6f, s * 0.5f + 0.03f); mb_cyl_x(O, v3(2.5f, 0.75f, s * 0.62f), 0.17f, 0.8f, 10, 3); }
      mb_paint(0xFFFFE8B0, L_WHITE); P_.emis = 0.5f; P_.flags = VF_NIGHT; mb_cyl_x(O, v3(3.82f, 1.75f, 0), 0.14f, 0.12f, 10, 3);
      mb_paint(0xFF1C1E20, L_RIVET); P_.uvs = 0.6f; bxa(-7.1f, 0.6f, -0.74f, -4.1f, 1.8f, 0.74f); mb_paint(0xFF2A2624, L_ROCK); mb_sphere(O, v3(-5.4f, 1.75f, 0), 1.3f, 0.35f, 0.6f, 9); bogie(-6.4f); bogie(-4.8f);
      break;
    }
    case DK_SILO: /* elewator zbożowy */
      for (int k = 0; k < 2; k++) { mb_paint(0xFFE0D8C8, L_CONCRETE); P_.uvs = 0.4f; mb_cyl(O, v3(0, 0, k * 3.6f - 1.8f), 1.8f, 1.8f, 13, sg, 2); if (!lod) { mb_paint(0xFF8A8478, L_METAL); for (int y = 1; y < 6; y++) mb_cyl(O, v3(0, y * 2.2f, k * 3.6f - 1.8f), 1.83f, 1.83f, 0.06f, sg, 0); } }
      mb_paint(0xFFC8C0B0, L_CORRUGATED); bx(-1.1f, 13, -3.2f, 1.1f, 15.2f, 3.2f); mb_paint(0xFFE8E0D0, L_GHOST); P_.flags = VF_ALPHATEST; mb_quad(O, v3(1.12f, 13.3f, 2.4f), v3(1.12f, 13.3f, -2.4f), v3(1.12f, 14.9f, -2.4f), v3(1.12f, 14.9f, 2.4f), 0.5f, 0.5f, 1, 0.75f);
      break;
    case DK_CRANE: { /* suwnica bramowa */
      mb_paint(0xFFC8A038, L_RIVET); P_.uvs = 0.6f;
      for (int k = 0; k < 4; k++) mb_beam(O, v3(k & 1 ? 3.6f : -3.6f, 0, k & 2 ? 1.6f : -1.6f), v3(k & 1 ? 3.3f : -3.3f, 6, k & 2 ? 0.7f : -0.7f), 0.13f);
      for (int s = -1; s <= 1; s += 2) { bxa(-5.5f, 6, s * 0.7f - 0.1f, 5.5f, 6.25f, s * 0.7f + 0.1f); bxa(-5.5f, 7, s * 0.7f - 0.06f, 5.5f, 7.12f, s * 0.7f + 0.06f); for (int k = 0; k < 11; k++) mb_beam(O, v3(-5.5f + k, 6.2f, s * 0.7f), v3(-5 + k, 7.05f, s * 0.7f), 0.03f), mb_beam(O, v3(-5 + k, 7.05f, s * 0.7f), v3(-4.5f + k, 6.2f, s * 0.7f), 0.03f); mb_beam(O, v3(s * 3.6f, 0.4f, -1.6f), v3(s * 3.6f, 0.4f, 1.6f), 0.1f); }
      mb_paint(0xFF5A3A2A, L_CORRUGATED); bxa(0.6f, 5.4f, -0.9f, 2.0f, 6.9f, 0.9f); mb_paint(0xFF1E2022, L_METAL); bxa(1.28f, 2.4f, -0.02f, 1.32f, 5.5f, 0.02f); bxa(0.9f, 2.0f, -0.3f, 1.7f, 2.4f, 0.3f);
      break;
    }
    case DK_FOUNTAIN: {
      mb_paint(0xFFE4DCCC, L_STONE); P_.uvs = 0.6f;
      for (int q = 0; q < (lod ? 10 : 24); q++) { float n = lod ? 10 : 24, a0 = q * 6.2832f / n, a1 = (q + 1) * 6.2832f / n; for (int k = 0; k < 2; k++) { float r0 = k ? 2.75f : 3.0f; V3 p = v3(cosf(a0) * r0, 0, sinf(a0) * r0), e = v3(cosf(a1) * r0, 0, sinf(a1) * r0), p1 = p, e1 = e; p1.y = e1.y = 0.42f; if (k) mb_quad_world(O, p, e, e1, p1); else mb_quad_world(O, e, p, p1, e1); } mb_quad_world(O, v3(cosf(a0) * 2.7f, 0.42f, sinf(a0) * 2.7f), v3(cosf(a1) * 2.7f, 0.42f, sinf(a1) * 2.7f), v3(cosf(a1) * 3.08f, 0.42f, sinf(a1) * 3.08f), v3(cosf(a0) * 3.08f, 0.42f, sinf(a0) * 3.08f)); }
      mb_paint(0xFF7AA0B0, L_WATER); P_.flags = VF_WATER; P_.uvs = 0.6f; mb_cyl(O, v3(0, 0.05f, 0), 2.76f, 2.76f, 0.25f, 20, 2);
      mb_paint(0xFFE4DCCC, L_STONE); mb_cyl(O, v3(0, 0, 0), 0.5f, 0.3f, 1.1f, 12, 0); mb_cyl(O, v3(0, 1.1f, 0), 0.3f, 1.4f, 0.28f, sg, 0); mb_cyl(O, v3(0, 1.38f, 0), 0.26f, 0.2f, 0.7f, 10, 0); mb_cyl(O, v3(0, 2.08f, 0), 0.2f, 0.75f, 0.18f, sg, 0);
      mb_paint(0xFF7AA0B0, L_WATER); P_.flags = VF_WATER; mb_cyl(O, v3(0, 1.3f, 0), 1.33f, 1.33f, 0.05f, 16, 2); mb_cyl(O, v3(0, 2.2f, 0), 0.7f, 0.7f, 0.04f, 12, 2);
      break;
    }
    case DK_STATUE: /* jeździec z brązu */
      mb_paint(0xFFD0C8B8, L_GRANITE); P_.uvs = 0.6f; bx(-0.95f, 0, -0.7f, 0.95f, 0.25f, 0.7f); bx(-0.75f, 0.25f, -0.5f, 0.75f, 1.7f, 0.5f); bx(-0.85f, 1.7f, -0.58f, 0.85f, 1.82f, 0.58f);
      mb_paint(0xFF6A9080, L_METAL); mb_sphere(O, v3(0, 2.75f, 0), 0.62f, 0.27f, 0.23f, 10); mb_beam(O, v3(0.45f, 2.85f, 0), v3(0.75f, 3.35f, 0), 0.11f); mb_sphere(O, v3(0.87f, 3.36f, 0), 0.22f, 0.1f, 0.09f, 8);
      for (int k = 0; k < 4; k++) { float x = k & 1 ? 0.42f : -0.42f, z = k & 2 ? 0.13f : -0.13f; mb_beam(O, v3(x, 2.65f, z), v3(x + (k == 1 ? 0.28f : 0), k == 1 ? 2.2f : 1.82f, z), 0.05f); } mb_beam(O, v3(-0.58f, 2.85f, 0), v3(-0.75f, 2.2f, 0), 0.04f);
      mb_cyl(O, v3(0, 2.95f, 0), 0.17f, 0.2f, 0.55f, 9, 2); mb_sphere(O, v3(0, 3.66f, 0), 0.11f, 0.14f, 0.11f, 8); mb_cyl(O, v3(0, 3.75f, 0), 0.18f, 0.08f, 0.09f, 9, 2); mb_beam(O, v3(0.05f, 3.4f, 0.2f), v3(0.42f, 3.62f, 0.3f), 0.05f); for (int s = -1; s <= 1; s += 2) mb_beam(O, v3(0.02f, 2.95f, s * 0.2f), v3(0.14f, 2.4f, s * 0.28f), 0.065f);
      break;
    case DK_BANDSTAND: {
      mb_paint(0xFFE0D8C8, L_STONE); P_.uvs = 0.6f; mb_cyl(O, v3(0, 0, 0), 2.6f, 2.6f, 0.45f, 16, 0); mb_paint(0xFFC8B490, L_WOODFLOOR); mb_cyl(O, v3(0, 0.4f, 0), 2.6f, 2.6f, 0.06f, 16, 2);
      for (int k = 0; k < 8; k++) { float a = k * 0.7854f; mb_paint(0xFFF0ECE0, L_PAINT); mb_cyl(O, v3(cosf(a) * 2.35f, 0.45f, sinf(a) * 2.35f), 0.07f, 0.06f, 1.95f, 8, 0); if (!lod && k != 2) { float b = a + 0.7854f; mb_beam(O, v3(cosf(a) * 2.35f, 0.95f, sinf(a) * 2.35f), v3(cosf(b) * 2.35f, 0.95f, sinf(b) * 2.35f), 0.03f); mb_beam(O, v3(cosf(a) * 2.35f, 0.62f, sinf(a) * 2.35f), v3(cosf(b) * 2.35f, 0.62f, sinf(b) * 2.35f), 0.02f); } }
      mb_paint(0xFFF0ECE0, L_PAINT); mb_cyl(O, v3(0, 2.4f, 0), 2.55f, 2.55f, 0.16f, 16, 1); mb_paint(0xFF5A8A78, L_METAL); mb_cyl(O, v3(0, 2.56f, 0), 2.8f, 0.7f, 1.0f, 16, 0); mb_cyl(O, v3(0, 3.56f, 0), 0.7f, 0.02f, 0.9f, 12, 0); mb_paint(0xFFE8C860, L_BRASS); mb_sphere(O, v3(0, 4.5f, 0), 0.1f, 0.1f, 0.1f, 8);
      break;
    }
    case DK_GAZEBO:
      mb_paint(0xFFC8B490, L_WOODFLOOR); mb_cyl(O, v3(0, 0, 0), 1.7f, 1.7f, 0.05f, 12, 2);
      for (int k = 0; k < 6; k++) { float a = k * 1.0472f, b = a + 1.0472f; mb_paint(0xFFF0ECE0, L_PAINT); mb_cyl(O, v3(cosf(a) * 1.5f, 0, sinf(a) * 1.5f), 0.06f, 0.05f, 1.7f, 7, 0); mb_beam(O, v3(cosf(a) * 1.5f, 1.68f, sinf(a) * 1.5f), v3(cosf(b) * 1.5f, 1.68f, sinf(b) * 1.5f), 0.05f); }
      mb_paint(0xFF6A5A50, L_SHINGLE); mb_cyl(O, v3(0, 1.72f, 0), 1.85f, 0.05f, 1.0f, 12, 0);
      break;
    case DK_LIGHTHOUSE:
      mb_paint(0xFFD8D0C4, L_STONE); P_.uvs = 0.6f; mb_cyl(O, v3(0, 0, 0), 1.3f, 1.15f, 0.7f, sg, 2);
      for (int k = 0; k < 5; k++) { mb_paint(k & 1 ? 0xFFB03028 : 0xFFF4F0E8, L_PLASTER); mb_cyl(O, v3(0, 0.7f + k * 1.25f, 0), 0.92f - k * 0.075f, 0.92f - (k + 1) * 0.075f, 1.25f, sg, 0); }
      mb_paint(0xFF2A2C30, L_METAL); mb_cyl(O, v3(0, 6.95f, 0), 0.85f, 0.85f, 0.1f, sg, 3); for (int k = 0; k < 10; k++) { float a = k * 0.6283f; mb_beam(O, v3(cosf(a) * 0.82f, 7.05f, sinf(a) * 0.82f), v3(cosf(a) * 0.82f, 7.4f, sinf(a) * 0.82f), 0.012f); } mb_cyl(O, v3(0, 7.38f, 0), 0.83f, 0.83f, 0.03f, sg, 0);
      mb_paint(0xFFFFF0C0, L_WINDOW); P_.emis = 0.7f; P_.flags = VF_NIGHT; mb_cyl(O, v3(0, 7.05f, 0), 0.42f, 0.42f, 0.75f, 10, 0); mb_paint(0xFFB03028, L_METAL); mb_cyl(O, v3(0, 7.8f, 0), 0.55f, 0.04f, 0.5f, 12, 0);
      break;
    case DK_FREIGHTER: { /* rudowiec: długi kadłub, sterówka na dziobie, maszynownia na rufie */
      const float A = 9, W2 = 1.9f;
      Face s0 = {-A, W2, 1, 0, 0, 1}, s1 = {A - 2, -W2, -1, 0, 0, -1};
      for (int q = 0; q < 2; q++) { float y0 = q ? 0.35f : -0.7f, y1 = q ? 1.8f : 0.35f; mb_paint(q ? 0xFF3A3432 : 0xFF7A2A20, L_RIVET); P_.uvs = 0.5f; fq(&s0, 0, 2 * A - 2, y0, y1, 0); fq(&s1, 0, 2 * A - 2, y0, y1, 0); mb_quad_world(O, v3(A - 2, y0, W2), v3(A, y0, 0), v3(A + 0.15f * (q + 1), y1, 0), v3(A - 2, y1, W2)); mb_quad_world(O, v3(A, y0, 0), v3(A - 2, y0, -W2), v3(A - 2, y1, -W2), v3(A + 0.15f * (q + 1), y1, 0)); mb_quad_world(O, v3(-A, y0, -W2), v3(-A, y0, W2), v3(-A, y1, W2), v3(-A, y1, -W2)); }
      mb_paint(0xFF8A5A48, L_METAL); mb_quad_world(O, v3(-A, 1.7f, -W2), v3(-A, 1.7f, W2), v3(A - 2, 1.7f, W2), v3(A - 2, 1.7f, -W2)); mb_quad_world(O, v3(A - 2, 1.7f, -W2), v3(A - 2, 1.7f, W2), v3(A + 0.2f, 1.7f, 0), v3(A + 0.2f, 1.7f, 0));
      mb_paint(0xFF9A8A78, L_METAL); for (int k = 0; k < 6; k++) bx(-5.2f + k * 1.7f, 1.7f, -1.3f, -4.1f + k * 1.7f, 1.95f, 1.3f);
      mb_paint(0xFFF0ECE0, L_PAINT); bx(-A + 0.4f, 1.7f, -1.5f, -A + 3.0f, 3.2f, 1.5f); bx(A - 3.6f, 1.7f, -1.4f, A - 1.9f, 3.0f, 1.4f); bx(A - 3.3f, 3.0f, -1.2f, A - 2.1f, 3.9f, 1.2f); mb_paint(0xFF4A5A68, L_WINDOW); P_.emis = 0.2f; P_.flags = VF_NIGHT; bxa(A - 3.32f, 3.3f, -1.1f, A - 2.08f, 3.7f, 1.1f); bxa(-A + 0.6f, 2.3f, -1.52f, -A + 2.8f, 2.65f, 1.52f);
      mb_paint(0xFF1E1C1A, L_METAL); mb_cyl(O, v3(-A + 1.6f, 3.2f, 0), 0.5f, 0.46f, 1.9f, 12, 2); mb_paint(0xFFB03028, L_PAINT); mb_cyl(O, v3(-A + 1.6f, 4.2f, 0), 0.5f, 0.49f, 0.4f, 12, 0); mb_paint(0xFF6A5A48, L_WOOD); mb_cyl(O, v3(A - 4.4f, 1.7f, 0), 0.07f, 0.04f, 4.5f, 6, 0); mb_cyl(O, v3(-A + 3.6f, 1.7f, 0), 0.07f, 0.04f, 4.2f, 6, 0);
      break;
    }
    case DK_CABIN: /* chata z bali */
      mb_paint(0xFF9A7450, L_WOOD); P_.uvs = 1.0f;
      if (lod) bx(-1.7f, 0, -1.3f, 1.7f, 1.35f, 1.3f);
      else for (int k = 0; k < 7; k++) { float y = 0.1f + k * 0.19f; for (int s = -1; s <= 1; s += 2) { mb_cyl_x(O, v3(0, y, s * 1.3f), 0.1f, 3.7f, 7, 3); mb_cyl_z(O, v3(s * 1.7f, y + 0.09f, 0), 0.1f, 2.9f, 7, 3); } }
      mb_paint(0xFF6A5A48, L_SHINGLE); mb_quad_world(O, v3(-2.1f, 1.25f, 1.75f), v3(2.1f, 1.25f, 1.75f), v3(2.1f, 2.3f, 0), v3(-2.1f, 2.3f, 0)); mb_quad_world(O, v3(2.1f, 1.25f, -1.75f), v3(-2.1f, 1.25f, -1.75f), v3(-2.1f, 2.3f, 0), v3(2.1f, 2.3f, 0)); mb_paint(0xFF9A7450, L_SIDING); for (int s = -1; s <= 1; s += 2) { V3 a = v3(s * 1.7f, 1.3f, 1.3f * s), b = v3(s * 1.7f, 1.3f, -1.3f * s), t = v3(s * 1.7f, 2.2f, 0); mb_quad_world(O, a, b, t, t); }
      door_paint(0xFFFFFFFF); mb_quad(O, v3(-0.3f, 0, 1.415f), v3(0.3f, 0, 1.415f), v3(0.3f, 1.1f, 1.415f), v3(-0.3f, 1.1f, 1.415f), 0, 0, 1, 1); mb_paint(0xFFFFD090, L_WINDOW); P_.emis = 0.4f; P_.flags = VF_NIGHT; mb_quad(O, v3(0.7f, 0.5f, 1.415f), v3(1.3f, 0.5f, 1.415f), v3(1.3f, 1.0f, 1.415f), v3(0.7f, 1.0f, 1.415f), 0, 0, 1, 1); mb_paint(0xFFA8A298, L_ROCK); bx(-1.5f, 0, -0.3f, -1.0f, 2.8f, 0.25f);
      break;
    case DK_WOODPILE: mb_paint(0xFFA07A50, L_WOOD); for (int r = 0; r < 4; r++) for (int k = 0; k < 9 - r; k++) mb_cyl_z(O, v3(-0.8f + k * 0.2f + r * 0.1f, 0.1f + r * 0.17f, 0), 0.1f, 0.6f, 7, 3); break;
    case DK_LOOKOUT: { /* taras widokowy z barierką i lunetą */
      mb_paint(0xFFB09870, L_WOODFLOOR); mb_box(O, v3(-1.3f, -0.4f, -1.2f), v3(1.3f, 0.06f, 1.2f)); mb_paint(0xFF6A5238, L_WOOD); for (int k = 0; k < 4; k++) bx(-1.27f + k * 0.83f, 0, -1.2f, -1.17f + k * 0.83f, 0.6f, -1.1f); bxa(-1.3f, 0.55f, -1.22f, 1.3f, 0.62f, -1.08f); bxa(-1.3f, 0.55f, -1.2f, -1.18f, 0.62f, 1.2f);
      mb_paint(0xFF8A7A40, L_BRASS); mb_cyl(O, v3(0.7f, 0.06f, -0.8f), 0.06f, 0.04f, 0.65f, 8, 0); mb_beam(O, v3(0.7f, 0.74f, -0.55f), v3(0.7f, 0.84f, -1.05f), 0.055f); break;
    }
    case DK_RADIOMAST: {
      const float H = 20;
      for (int y = 0; y < 14; y++) { float t0 = y / 14.0f, t1 = (y + 1) / 14.0f, r0 = 0.75f * (1 - t0) + 0.1f, r1 = 0.75f * (1 - t1) + 0.1f; mb_paint(y / 2 & 1 ? 0xFFE8E4DC : 0xFFB83028, L_METAL); for (int k = 0; k < 4; k++) { float a = k * 1.5708f + 0.785f, b = a + 1.5708f; V3 p = v3(cosf(a) * r0, t0 * H, sinf(a) * r0), q = v3(cosf(a) * r1, t1 * H, sinf(a) * r1), n = v3(cosf(b) * r1, t1 * H, sinf(b) * r1); mb_beam(O, p, q, 0.045f); if (!lod) { mb_beam(O, p, n, 0.02f); mb_beam(O, q, n, 0.02f); } } }
      mb_paint(0xFFC8C0B0, L_CONCRETE); bx(1.6f, 0, -0.8f, 3.2f, 1.3f, 0.8f); mb_paint(0xFF5A5450, L_ROOF); bxa(1.5f, 1.3f, -0.9f, 3.3f, 1.4f, 0.9f);
      break;
    }
    case DK_LUMBER: for (int r = 0; r < (lod ? 1 : 5); r++) { mb_paint(0xFFE0C090, L_WOOD_LIGHT); bxa(-1.4f, lod ? 0 : r * 0.24f, -0.55f, 1.4f, lod ? 1.2f : r * 0.24f + 0.18f, 0.55f); if (!lod) { mb_paint(0xFF7A5A38, L_WOOD); for (int k = -1; k <= 1; k++) bxa(k * 1.1f - 0.05f, r * 0.24f + 0.18f, -0.5f, k * 1.1f + 0.05f, r * 0.24f + 0.24f, 0.5f); } } break;
    case DK_COAL: mb_paint(0xFF2A2A2E, L_ROCK); P_.uvs = 0.8f; mb_cyl(O, v3(0, -0.1f, 0), 1.9f, 0.25f, 1.6f, lod ? 8 : 14, 2); mb_cyl(O, v3(0.9f, -0.1f, 0.5f), 1.1f, 0.1f, 0.9f, lod ? 6 : 11, 0); break;
    case DK_STALL: { /* stragan targowy */
      uint32_t h = H32(i, 2, 97);
      static const uint32_t F[6] = {0xFFE87A28, 0xFFC82A20, 0xFF5AA83A, 0xFFE8C838, 0xFF8A4A8A, 0xFFD8B080}, AW[3] = {0xFFFFFFFF, 0xFFB8E0B8, 0xFFB8C8F0};
      mb_paint(0xFF9A7A50, L_WOOD); bx(-0.75f, 0, -0.35f, 0.75f, 0.42f, 0.35f); for (int k = 0; k < 4; k++) bx((k & 1 ? 0.72f : -0.76f), 0, (k & 2 ? 0.32f : -0.36f), (k & 1 ? 0.76f : -0.72f), 1.3f, (k & 2 ? 0.36f : -0.32f));
      for (int k = 0; k < 3; k++) { float x = -0.5f + k * 0.5f; mb_paint(0xFFB89A68, L_CRATE); bxa(x - 0.22f, 0.42f, -0.28f, x + 0.22f, 0.5f, 0.28f); for (int q = 0; q < 12; q++) { mb_paint(F[(h >> (k * 3)) % 6], L_WHITE); mb_sphere(O, v3(x - 0.15f + (q % 4) * 0.1f, 0.53f, -0.18f + (q / 4) * 0.18f), 0.055f, 0.055f, 0.055f, 5); } }
      mb_paint(AW[(h >> 12) % 3], L_AWNING); P_.flags = VF_ALPHATEST; mb_quad(O, v3(-0.85f, 1.18f, 0.6f), v3(0.85f, 1.18f, 0.6f), v3(0.85f, 1.45f, 0), v3(-0.85f, 1.45f, 0), 0, 0, 1.5f, 1); mb_quad(O, v3(0.85f, 1.18f, -0.6f), v3(-0.85f, 1.18f, -0.6f), v3(-0.85f, 1.45f, 0), v3(0.85f, 1.45f, 0), 0, 0, 1.5f, 1); mb_quad(O, v3(0.85f, 1.17f, 0.6f), v3(-0.85f, 1.17f, 0.6f), v3(-0.85f, 1.44f, 0), v3(0.85f, 1.44f, 0), 0, 0, 1.5f, 1); mb_quad(O, v3(-0.85f, 1.17f, -0.6f), v3(0.85f, 1.17f, -0.6f), v3(0.85f, 1.44f, 0), v3(-0.85f, 1.44f, 0), 0, 0, 1.5f, 1);
      break;
    }
    default: break;
  }
  int water = d->kind == DK_FREIGHTER;
  loc_end(d->x, water ? -0.8f : gy, d->z, d->yaw, d->s);
  if (lod) return;
  if (d->kind == DK_CHIMNEY) addlight(d->x + 0.7f * d->s, gy + 14.6f * d->s, d->z, 3, 0.15f, 0.08f, 1, 4);
  if (d->kind == DK_RADIOMAST) for (int k = 0; k < 3; k++) addlight(d->x, gy + 20.2f - k * 6, d->z, 3, 0.15f, 0.08f, 1, 4);
  if (d->kind == DK_CABIN) addlight(d->x + 1.0f, gy + 0.9f, d->z + 1.8f, 2.0f, 1.3f, 0.6f, 4, 5);
  if (d->kind == DK_BANDSTAND) addlight(d->x, gy + 2.2f, d->z, 2.4f, 1.9f, 1.2f, 5, 5);
  if (d->kind == DK_CRANE) addlight(d->x + 1.3f, gy + 5.2f, d->z, 2.6f, 2.2f, 1.5f, 8, 5);
}
void deco_dynamic(void) {
  pl_dynamic();
  V3 c = g_camPos;
  float t = g_time, day = 0.72f - 0.45f * g_nightK;
  for (int i = 0; i < G->ndeco; i++) {
    const CDeco *d = &G->deco[i];
    if (d->kind != DK_CHIMNEY && d->kind != DK_FOUNTAIN && d->kind != DK_LIGHTHOUSE && d->kind != DK_LOCO && d->kind != DK_FREIGHTER) continue;
    float dx = d->x - c.x, dz = d->z - c.z, d2 = dx * dx + dz * dz;
    if (d->kind == DK_FOUNTAIN) {
      if (d2 > 40 * 40 || !r_visible_sphere(d->x, 1.5f, d->z, 3.5f)) continue;
      for (int k = 0; k < 40; k++) { /* pióropusz i strugi po łukach */
        float ph = fmodf(t * 0.8f + k * 0.137f, 1.0f), a = k * 2.399f, r = k < 12 ? ph * 0.55f : 1.3f + ph * 1.1f, y = k < 12 ? 2.25f + 4 * ph * (1 - ph) * 1.5f : 1.35f + ph * (0.5f - 1.6f * ph);
        r_puff(d->x + cosf(a) * r, y, d->z + sinf(a) * r, 0.1f + ph * 0.1f, day + 0.12f, day + 0.16f, day + 0.2f, 0.34f * (1 - ph * 0.6f));
      }
    } else if (d->kind == DK_LIGHTHOUSE) {
      if (g_nightK < 0.1f || d2 > 170 * 170) continue;
      float a = t * 0.7f, k = powf(fmaxf(0, (cosf(a) * -dx + sinf(a) * -dz) / (sqrtf(d2) + 0.1f)), 24) + 0.12f;
      r_glow(d->x, 7.4f, d->z, 0.8f + 3.5f * k, 1.8f * k * g_nightK, 1.6f * k * g_nightK, 1.1f * k * g_nightK);
    } else {
      if (d2 > 130 * 130) continue;
      float s = d->s, x0 = d->x, y0 = 15.0f * s, z0 = d->z, sc = 1;
      if (d->kind == DK_LOCO) { x0 = d->x + 3.0f; y0 = 2.5f; sc = 0.45f; }
      if (d->kind == DK_FREIGHTER) { x0 = d->x - 7.4f; y0 = 4.9f; sc = 0.5f; }
      if (!r_visible_sphere(x0 + 4 * sc, y0 + 3, z0, 9)) continue;
      int n = d2 > 70 * 70 ? 6 : 11;
      for (int k = 0; k < n; k++) {
        float ph = fmodf(t * 0.085f / (0.4f + 0.6f * sc) + (float)k / n + i * 0.21f, 1.0f), w = ph * ph;
        float g = (d->kind == DK_CHIMNEY ? 0.34f : 0.6f) * (1 - 0.6f * g_nightK);
        r_puff(x0 + (ph * 5.5f + 0.4f * sinf(t * 0.5f + k)) * sc, y0 + (ph * 6 - w * 1.5f) * sc, z0 + (0.6f * sinf(k * 1.7f + t * 0.2f) * ph + ph * 1.2f) * sc, (0.7f + ph * 2.8f) * sc, g, g * 0.98f, g * 0.96f, 0.42f * (1 - ph) * fminf(1, ph * 8));
      }
    }
  }
}
int tree_tris(int kind, int lod) { return treeMB[kind][0][lod].n / 3; } /* do statystyk */
