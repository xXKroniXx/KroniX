/* KroniX Engine — światła stałe w siatce (część render.c): latarnie, neony, witryny.
 *
 * Miasto nocą to setki lamp naraz. Zamiast wybierać kilkanaście najbliższych (i patrzeć, jak się zapalają), cała okolica jest podzielona na kwadraty
 * LAMP_C x LAMP_C i każdy kwadrat zna najwyżej LAMP_K świateł, które do niego sięgają. Piksel czyta swój kwadrat i liczy tylko te lampy, więc koszt nie
 * zależy od liczby lamp na mapie, tylko od tego, ile ich naprawdę świeci w jednym miejscu (na ulicy 1-3).
 * Siatka powstaje od nowa tylko wtedy, gdy zmieni się lista (gen) albo kamera odejdzie o dwa kwadraty; mruganie neonu to jeden zapisany teksel.
 * Dane: uLmD RGBA32F 512 x (3 * wiersze): położenie i zasięg; barwa i cosinus stożka; kierunek i odległość, z której światło gaśnie.
 *       uLmC RGBA16UI (2 * LAMP_N) x LAMP_N: numery świateł kwadratu (0 = koniec). */
#define LAMP_N 96
#define LAMP_C 4.0f
#define LAMP_K 8
#define LAMP_W 512
#define LAMP_ROWS 4 /* 512 * 4 świateł w zasięgu siatki */
#define LAMP_U 17   /* jednostki tekstur 17 i 18 */

#define GLSL_LAMPS \
  "uniform sampler2D uLmD; uniform usampler2D uLmC; uniform vec4 uLmR; uniform float uLmK; uniform vec2 uLmQ; /* siatka lamp: początek, 1/bok, ile kwadratów (0 = wyłączona); jasność; kamera */\n" \
  "uvec4 lampCell(vec3 p, int b){ vec2 q = (p.xz - uLmR.xy)*uLmR.z; if (uLmR.w < 0.5 || min(q.x, q.y) < 0.0 || max(q.x, q.y) >= uLmR.w) return uvec4(0u); return texelFetch(uLmC, ivec2(int(q.x)*2 + b, int(q.y)), 0); }\n" \
  "void lampAt(uint id, out vec4 p, out vec4 c, out vec4 d){ int i = int(id) - 1; ivec2 q = ivec2(i & 511, (i >> 9)*3); p = texelFetch(uLmD, q, 0); c = texelFetch(uLmD, q + ivec2(0, 1), 0); d = texelFetch(uLmD, q + ivec2(0, 2), 0); }\n" \
  "/* ile światła lampy dochodzi z odległości d w kierunku L: kwadrat odległości, łagodny koniec zasięgu, stożek, gaśnięcie z dala od kamery */\n" \
  "float lampFall(vec4 p, vec4 c, vec4 d, vec3 L, float s){ float q = s/p.w; q *= q; q = max(1.0 - q*q, 0.0); float a = q*q/(s*s + 0.30); if (c.w > -0.99) a *= smoothstep(c.w, mix(c.w, 1.0, 0.45), dot(-L, d.xyz)); return a*uLmK*clamp((d.w - distance(p.xz, uLmQ))*0.05, 0.0, 1.0); }\n" \
  "/* prosta suma dla trawy i kropli: n = normalna, w = ile światła przechodzi na wylot */\n" \
  "vec3 lampSum(vec3 p, vec3 n, float w){ vec3 s = vec3(0.0); for (int b = 0; b < 2; b++) { uvec4 q = lampCell(p, b); for (int j = 0; j < 4; j++) { if (q[j] == 0u) return s; vec4 P, C, D; lampAt(q[j], P, C, D); vec3 L = P.xyz - p; float d = length(L); if (d >= P.w) continue; L /= d; s += C.rgb*lampFall(P, C, D, L, d)*(w + (1.0 - w)*max(dot(n, L), 0.0)); } } return s; }\n"

#ifdef LAMP_IMPL
static struct {
  unsigned td, tc, gen; int on, n, nh; float x0, z0, cx, cz, k;
  int *slot, nslot;                 /* numer z listy gry -> miejsce w teksturze + 1 (0 = poza siatką) */
  float *d;                         /* kopia danych (LAMP_W * 3 * LAMP_ROWS * 4) */
} LM;

static void lamps_bind(unsigned p) {
  glUniform1i(uloc(p, "uLmD"), LAMP_U); glUniform1i(uloc(p, "uLmC"), LAMP_U + 1);
  glUniform4f(uloc(p, "uLmR"), LM.x0, LM.z0, 1.0f / LAMP_C, LM.on ? (float)LAMP_N : 0); glUniform1f(uloc(p, "uLmK"), LM.k); glUniform2f(uloc(p, "uLmQ"), g_camPos.x, g_camPos.z);
}
static void lamps_tex(void) {
  static const int F[4] = {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER, GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T};
  LM.d = (float *)calloc((size_t)LAMP_W * 3 * LAMP_ROWS * 4, sizeof(float)); glGenTextures(1, &LM.td); glGenTextures(1, &LM.tc); glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  for (int q = 0; q < 2; q++) {
    glActiveTexture(GL_TEXTURE0 + LAMP_U + q); glBindTexture(GL_TEXTURE_2D, q ? LM.tc : LM.td);
    if (q) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16UI, LAMP_N * 2, LAMP_N, 0, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, NULL); else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, LAMP_W, 3 * LAMP_ROWS, 0, GL_RGBA, GL_FLOAT, NULL);
    for (int i = 0; i < 4; i++) glTexParameteri(GL_TEXTURE_2D, F[i], i < 2 ? GL_NEAREST : GL_CLAMP_TO_EDGE);
  }
  glActiveTexture(GL_TEXTURE0);
}
static void lamp_put(int s, const RLamp *l, float k) {
  float *a = LM.d + ((size_t)(s / LAMP_W) * 3 * LAMP_W + s % LAMP_W) * 4, *b = a + LAMP_W * 4, *c = b + LAMP_W * 4;
  a[0] = l->p.x; a[1] = l->p.y; a[2] = l->p.z; a[3] = l->r; b[0] = l->cr * k; b[1] = l->cg * k; b[2] = l->cb * k; b[3] = l->cosOut; c[0] = l->d.x; c[1] = l->d.y; c[2] = l->d.z; c[3] = l->far;
}
void r_lamps(const RLamp *l, int n, unsigned gen, float k) {
  LM.on = 0; if (!R.ready || k < 0.004f || n <= 0) return;
  if (!LM.td) lamps_tex();
  LM.k = k; LM.on = 1; if (gen == LM.gen && LM.n && fabsf(g_camPos.x - LM.cx) < 2 * LAMP_C && fabsf(g_camPos.z - LM.cz) < 2 * LAMP_C && LM.nslot == n) return;
  static uint16_t id[LAMP_N * LAMP_N][LAMP_K]; static float w[LAMP_N * LAMP_N][LAMP_K]; memset(id, 0, sizeof id);
  if (LM.nslot < n || !LM.slot) LM.slot = (int *)realloc(LM.slot, sizeof(int) * (size_t)n); LM.nslot = n; LM.gen = gen;
  LM.cx = g_camPos.x; LM.cz = g_camPos.z; LM.x0 = (floorf(LM.cx / LAMP_C) - LAMP_N / 2) * LAMP_C; LM.z0 = (floorf(LM.cz / LAMP_C) - LAMP_N / 2) * LAMP_C; LM.n = 0;
  for (int i = 0; i < n; i++) {
    const RLamp *q = &l[i]; LM.slot[i] = 0; float dx = q->p.x - LM.cx, dz = q->p.z - LM.cz, R_ = q->far + 3 * LAMP_C; if (dx * dx + dz * dz > R_ * R_ || LM.n >= LAMP_W * LAMP_ROWS) continue;
    int s = LM.n++; LM.slot[i] = s + 1; lamp_put(s, q, 1); float x = q->p.x - LM.x0, z = q->p.z - LM.z0, r = q->r, br = fmaxf(q->cr, fmaxf(q->cg, q->cb));
    int a0 = (int)floorf((x - r) / LAMP_C), a1 = (int)floorf((x + r) / LAMP_C), b0 = (int)floorf((z - r) / LAMP_C), b1 = (int)floorf((z + r) / LAMP_C);
    if (a0 < 0) a0 = 0; if (b0 < 0) b0 = 0; if (a1 >= LAMP_N) a1 = LAMP_N - 1; if (b1 >= LAMP_N) b1 = LAMP_N - 1;
    for (int b = b0; b <= b1; b++) for (int a = a0; a <= a1; a++) {
      float ex = x - (a + 0.5f) * LAMP_C, ez = z - (b + 0.5f) * LAMP_C, nx = fmaxf(fabsf(ex) - LAMP_C * 0.5f, 0), nz = fmaxf(fabsf(ez) - LAMP_C * 0.5f, 0), d2 = nx * nx + nz * nz; if (d2 >= r * r) continue;
      float f = 1 - d2 / (r * r), g = br * f * f / (d2 + 1.0f); if (g < 0.002f) continue; uint16_t *I = id[b * LAMP_N + a]; float *V = w[b * LAMP_N + a]; int m = LAMP_K; /* najważniejsze pierwsze */
      while (m > 0 && (!I[m - 1] || V[m - 1] < g)) m--; if (m == LAMP_K) continue;
      for (int j = LAMP_K - 1; j > m; j--) { I[j] = I[j - 1]; V[j] = V[j - 1]; } I[m] = (uint16_t)(s + 1); V[m] = g; }
  }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glActiveTexture(GL_TEXTURE0 + LAMP_U); glBindTexture(GL_TEXTURE_2D, LM.td);
  int rows = (LM.n + LAMP_W - 1) / LAMP_W * 3; if (rows) glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LAMP_W, rows, GL_RGBA, GL_FLOAT, LM.d);
  glActiveTexture(GL_TEXTURE0 + LAMP_U + 1); glBindTexture(GL_TEXTURE_2D, LM.tc); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LAMP_N * 2, LAMP_N, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, id); glActiveTexture(GL_TEXTURE0);
}
void r_lamp_dim(const RLamp *l, int i, float k) {
  if (!LM.on || i < 0 || i >= LM.nslot || !LM.slot[i]) return; int s = LM.slot[i] - 1; lamp_put(s, l, k);
  glActiveTexture(GL_TEXTURE0 + LAMP_U); glBindTexture(GL_TEXTURE_2D, LM.td); glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glTexSubImage2D(GL_TEXTURE_2D, 0, s % LAMP_W, s / LAMP_W * 3 + 1, 1, 1, GL_RGBA, GL_FLOAT, LM.d + ((size_t)(s / LAMP_W * 3 + 1) * LAMP_W + s % LAMP_W) * 4); glActiveTexture(GL_TEXTURE0);
}
int r_lamps_near(void) { return LM.on ? LM.n : 0; }
#endif
