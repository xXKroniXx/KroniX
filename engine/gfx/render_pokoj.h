/* KroniX Engine — pokoje w otwartym świecie (część render.c, dołączana tylko tam).
 *
 * Wnętrze domu stoi w tym samym świecie co ulica, więc nie ma osobnej sceny, w której dałoby się ustawić inne światło otoczenia. Zamiast tego gra podaje
 * bryły pięter (r_room), a do każdej siatkę R_ROOMN x R_ROOMN punktów nad podłogą: ile dochodzi światła dziennego z okien i jakie światło dają lampy.
 * Shader sam poznaje, że punkt leży w pokoju, i bierze światło z siatki zamiast z nieba. Działa to tak samo dla ścian, mebli i ludzi, a w środku jest sucho.
 * Lampy (r_light) ze środka nie świecą przez ściany na ulicę ani odwrotnie. */

#ifndef KX_POKOJ_IMPL
#define GLSL_ROOMS \
  "uniform int uRmN, uRmL[" KX_STR(R_NLISTA) "]; uniform vec4 uRmX[" KX_STR(R_NROOM) "*2]; uniform sampler2DArray uRmT; /* środek, cos, sin; połowy wymiarów, dół, góra */\n" \
  "uniform int uRmEn; uniform vec4 uRmE[" KX_STR(R_NWNEK) "], uRmF[" KX_STR(R_NWNEK) "]; /* wnęki przed drzwiami: x0, x1, z0, z1 w skali pokoju; numer pokoju, góra */\n" \
  "int roomAt(vec3 P, out vec2 q){ q = vec2(0.0); for (int e = 0; e < uRmN; e++) { int i = uRmL[e]; vec4 b = uRmX[i*2 + 1]; if (P.y < b.z || P.y > b.w) continue; vec4 a = uRmX[i*2]; vec2 d = P.xz - a.xy;\n" \
  "    q = vec2(d.x*a.z - d.y*a.w, d.x*a.w + d.y*a.z)/b.xy; if (abs(q.x) < 1.0 && abs(q.y) < 1.0) {\n" \
  "      for (int j = 0; j < uRmEn; j++) if (int(uRmF[j].x) == i && P.y < uRmF[j].y && q.x > uRmE[j].x && q.x < uRmE[j].y && q.y > uRmE[j].z && q.y < uRmE[j].w) return -1; /* to jeszcze ulica */\n" \
  "      return i; } } return -1; }\n" \
  "/* próbka przesunięta wzdłuż normalnej: ściana bierze światło swojego pokoju, a strona zwrócona do okna jest jaśniejsza */\n" \
  "vec4 roomLight(int i, vec2 q, vec3 N){ vec4 a = uRmX[i*2]; vec2 n = vec2(N.x*a.z - N.z*a.w, N.x*a.w + N.z*a.z)*0.16/uRmX[i*2 + 1].xy; vec4 g = textureLod(uRmT, vec3(clamp((q + n)*0.5 + 0.5, 0.004, 0.996), float(i)), 0.0); return g*g; }\n"
#define KX_POKOJ_IMPL
#else

static struct { float v[R_NROOM * 2][4]; int on[R_NROOM], n, use, L[R_NLISTA], nL, lL, lN; unsigned tex; struct { int n; float b[R_ROOMOUT][5]; } out[R_NROOM]; } RM_;
static void rooms_tex(void) { /* siatki wszystkich pięter w jednej tablicy tekstur */
  if (RM_.tex) return;
  glGenTextures(1, &RM_.tex); glActiveTexture(GL_TEXTURE0 + 13); glBindTexture(GL_TEXTURE_2D_ARRAY, RM_.tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, R_ROOMN, R_ROOMN, R_NROOM, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glActiveTexture(GL_TEXTURE0);
}
static void rooms_send(void) { /* program świata musi być aktywny */
  int n = RM_.use && !R.env.interior ? RM_.n : 0; RM_.lL = uloc(R.world, "uRmL"); RM_.lN = uloc(R.world, "uRmN"); RM_.nL = 0; glUniform1i(RM_.lN, 0); glUniform1i(uloc(R.world, "uRmT"), 13);
  if (!n) return;
  glUniform4fv(uloc(R.world, "uRmX"), n * 2, &RM_.v[0][0]);
  float e[R_NWNEK][4], f[R_NWNEK][4], d[R_NWNEK]; int k = 0; V3 eye = r_eye(); /* wnęki najbliższe oku; dalszych i tak nie widać z bliska */
  for (int i = 0; i < n; i++) if (RM_.on[i]) for (int j = 0; j < RM_.out[i].n; j++) {
    const float *b = RM_.out[i].b[j], *a = RM_.v[i * 2], *s = RM_.v[i * 2 + 1]; float lx = (b[0] + b[1]) * 0.5f * s[0], lz = (b[2] + b[3]) * 0.5f * s[1], wx = a[0] + lx * a[2] + lz * a[3], wz = a[1] - lx * a[3] + lz * a[2], q = (wx - eye.x) * (wx - eye.x) + (wz - eye.z) * (wz - eye.z);
    if (k == R_NWNEK && d[k - 1] <= q) continue;
    int p = k < R_NWNEK ? k++ : k - 1;
    for (; p > 0 && d[p - 1] > q; p--) { memcpy(e[p], e[p - 1], sizeof e[p]); memcpy(f[p], f[p - 1], sizeof f[p]); d[p] = d[p - 1]; }
    d[p] = q; memcpy(e[p], b, sizeof e[p]); f[p][0] = (float)i + 0.5f; f[p][1] = b[4]; f[p][2] = f[p][3] = 0;
  }
  glUniform1i(uloc(R.world, "uRmEn"), k); if (k) { glUniform4fv(uloc(R.world, "uRmE"), k, &e[0][0]); glUniform4fv(uloc(R.world, "uRmF"), k, &f[0][0]); }
}
static int room_at(float x, float y, float z) {
  for (int i = 0; i < RM_.n; i++) {
    const float *a = RM_.v[i * 2], *b = RM_.v[i * 2 + 1]; if (!RM_.on[i] || y < b[2] || y > b[3]) continue;
    float dx = x - a[0], dz = z - a[1]; float qx = (dx * a[2] - dz * a[3]) / b[0], qz = (dx * a[3] + dz * a[2]) / b[1]; if (fabsf(qx) >= 1 || fabsf(qz) >= 1) continue;
    for (int j = 0; j < RM_.out[i].n; j++) { const float *o = RM_.out[i].b[j]; if (y < o[4] && qx > o[0] && qx < o[1] && qz > o[2] && qz < o[3]) return -1; }
    return i;
  }
  return -1;
}
int r_room_at(float x, float y, float z) { return room_at(x, y, z); }
void r_room(int slot, float x, float z, float yaw, float hx, float hz, float y0, float y1) {
  if (slot < 0 || slot >= R_NROOM) return;
  float *a = RM_.v[slot * 2], *b = RM_.v[slot * 2 + 1]; RM_.on[slot] = y1 > y0;
  a[0] = x; a[1] = z; a[2] = cosf(yaw); a[3] = sinf(yaw); b[0] = fmaxf(hx, 0.01f); b[1] = fmaxf(hz, 0.01f); b[2] = y0; b[3] = y1;
  RM_.n = 0; for (int i = 0; i < R_NROOM; i++) { if (RM_.on[i]) RM_.n = i + 1; else { RM_.v[i * 2 + 1][2] = 1; RM_.v[i * 2 + 1][3] = 0; } }
}
void r_room_off(int slot) { r_room(slot, 0, 0, 0, 0, 0, 1, 0); if (slot >= 0 && slot < R_NROOM) RM_.out[slot].n = 0; }
void r_room_out(int slot, const float (*b)[5], int n) {
  if (slot < 0 || slot >= R_NROOM) return;
  RM_.out[slot].n = n < R_ROOMOUT ? n : R_ROOMOUT; for (int i = 0; i < RM_.out[slot].n; i++) memcpy(RM_.out[slot].b[i], b[i], sizeof RM_.out[slot].b[i]);
}
void r_room_light(int slot, const uint8_t *rgba) {
  if (slot < 0 || slot >= R_NROOM || !R.world) return;
  rooms_tex(); glActiveTexture(GL_TEXTURE0 + 13); glBindTexture(GL_TEXTURE_2D_ARRAY, RM_.tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, slot, R_ROOMN, R_ROOMN, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba); glActiveTexture(GL_TEXTURE0);
}
/* przed każdym rysowaniem: które pokoje w ogóle dotykają tego przedmiotu. Na ulicy żaden, więc shader nie szuka pokoju w ani jednym pikselu. skin: siatka z kośćmi (granice z pozy spoczynkowej) */
static void rooms_pick(const GMesh *g, const M4 *model, int skin) {
  if (!RM_.use || R.env.interior || !RM_.n) return;
  float cx, cy, cz, r; const float *m = model->m;
  if (vmActive) { cx = g_camPos.x; cy = g_camPos.y; cz = g_camPos.z; r = 0.01f; } /* broń w rękach: liczy się miejsce oka */
  else { float hx = (g->bmax[0] - g->bmin[0]) * 0.5f, hy = (g->bmax[1] - g->bmin[1]) * 0.5f, hz = (g->bmax[2] - g->bmin[2]) * 0.5f, x = g->bmin[0] + hx, y = g->bmin[1] + hy, z = g->bmin[2] + hz, k = 0;
    if (hx < 0) return; for (int i = 0; i < 3; i++) k = fmaxf(k, m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2]);
    cx = m[0] * x + m[4] * y + m[8] * z + m[12]; cy = m[1] * x + m[5] * y + m[9] * z + m[13]; cz = m[2] * x + m[6] * y + m[10] * z + m[14]; r = sqrtf((hx * hx + hy * hy + hz * hz) * k) * (skin ? 1.5f : 1) + 0.03f; }
  int L[R_NLISTA], n = 0; float D[R_NLISTA]; /* lista zamiast zakresu: przy wielu otwartych domach kawałek ulicy pyta tylko o te, których dotyka; gdy jest ich za dużo, o najbliższe oku */
  for (int i = 0; i < RM_.n; i++) { const float *a = RM_.v[i * 2], *b = RM_.v[i * 2 + 1]; if (!RM_.on[i] || cy + r < b[2] || cy - r > b[3]) continue;
    float dx = cx - a[0], dz = cz - a[1]; if (fabsf(dx * a[2] - dz * a[3]) > b[0] + r || fabsf(dx * a[3] + dz * a[2]) > b[1] + r) continue;
    float ex = a[0] - g_camPos.x, ez = a[1] - g_camPos.z, d = ex * ex + ez * ez; int k = n < R_NLISTA ? n++ : D[n - 1] > d ? n - 1 : -1; if (k < 0) continue;
    for (; k > 0 && D[k - 1] > d; k--) { D[k] = D[k - 1]; L[k] = L[k - 1]; }
    D[k] = d; L[k] = i; }
  if (n && (n != RM_.nL || memcmp(L, RM_.L, sizeof(int) * (size_t)n))) { memcpy(RM_.L, L, sizeof(int) * (size_t)n); glUniform1iv(RM_.lL, n, L); }
  if (n != RM_.nL) glUniform1i(RM_.lN, RM_.nL = n);
}
void r_rooms_use(int on) { if (RM_.use == on) return; RM_.use = on; if (!R.smCasc && R.world) { glUseProgram(R.world); rooms_send(); } }
#endif
