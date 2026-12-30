/* KroniX Engine — żywa trawa: źdźbła liczone na karcie graficznej, włączane na końcu render.c.
 * Gra oddaje tylko mapę gruntu wokół kamery (wysokość, odległość od najbliższej przeszkody, wysokość źdźbeł, odmiana), kafel po kaflu przez RGrassFn.
 * Mapa jest zawinięta (torus), więc przy chodzeniu dochodzą same brzegi. Shader wierzchołków stawia źdźbła na siatce świata z numeru wierzchołka:
 * nie ma bufora z geometrią, a gęstość maleje w trzech pierścieniach. Światło, cienie i mgła pochodzą ze wspólnej części FS_WORLD,
 * a barwa z tej samej faktury co murawa pod spodem, więc granica pierścienia ginie. */
#define GR_T 10                      /* kafli na bok mapy */
#define GR_W (GR_T * RGR_N)
#define GR_L (RGR_N * RGR_Q)         /* bok kafla */
static struct { unsigned prog, tex, vao; int tier, have[GR_T * GR_T][2]; RGrass g; } GR = {.tier = -1};

static const char *VS_GRASS =
  "#version 330 core\n"
  "uniform mat4 uVP; uniform vec3 uCam; uniform float uTime, uWind, uSnow, uPix; uniform sampler2D uGm; uniform vec4 uG0, uG1, uG2; uniform vec4 uPu[8]; uniform int uNPu;\n"
  "vec3 vPos; out vec3 vRel; out vec3 vNrm; out vec3 vUV; out vec4 vCol;\n"
  "vec4 h4(ivec2 c){ uint n = (uint(c.x)*1597334677u) ^ (uint(c.y)*3812015801u); n = (n ^ (n >> 15u))*2246822519u; n ^= n >> 13u; uint m = n*3266489917u; m ^= m >> 16u; return vec4(float(n & 65535u), float(n >> 16u), float(m & 65535u), float(m >> 16u))/65535.0; }\n"
  "const vec2 K9[9] = vec2[9](vec2(-1.0, 0.0), vec2(1.0, 0.0), vec2(0.78, 0.52), vec2(-1.0, 0.0), vec2(0.78, 0.52), vec2(-0.78, 0.52), vec2(-0.78, 0.52), vec2(0.78, 0.52), vec2(0.0, 1.0));\n"
  "void main(){\n"
  "  int nv = int(uG2.y), b = gl_VertexID/nv, k = gl_VertexID - b*nv, nx = int(uG0.w); ivec2 c = ivec2(int(uG0.y) + b % nx, int(uG0.z) + b/nx); vec4 h = h4(c);\n"
  "  vPos = uCam; vRel = vec3(0.0); vNrm = vec3(0.0, 1.0, 0.0); vUV = vec3(0.0); vCol = vec4(1.0); gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
  "  vec2 p = (vec2(c) + h.xy)*uG0.x, rl = p - uCam.xz; float r = length(rl), f = smoothstep(uG1.x, uG1.y, r)*(1.0 - smoothstep(uG1.z, uG1.w, r)); if (f < 0.03 || uG1.y < 0.0 && r > uG1.w) return;\n"
  "  vec4 M = textureLod(uGm, p/uG2.z, 0.0); float H = M.z*(0.62 + 0.76*h.z)*(1.0 - 0.88*uSnow); if (M.y < 0.012 || H < 0.006) return;\n"
  "  H *= 1.0 + 0.95*exp(-M.y*8.5)*(1.0 - M.w); /* przy krawężniku i murze kosiarka nie dosięga */\n"
  "  float cl = sin(p.x*1.7 + 2.0*sin(p.y*0.9))*sin(p.y*1.9 + 1.3*sin(p.x*1.1)); H *= (0.86 + 0.22*cl)*f; /* kępy wyższe i niższe */\n"
  "  vec4 q = uVP*vec4(p.x - uCam.x, M.x + H*0.5 - uCam.y, p.y - uCam.z, 1.0); float mg = q.w*1.06 + 0.35; if (q.w < -0.3 || abs(q.x) > mg || abs(q.y) > mg) return;\n"
  "  float a = h.w*6.2831853; vec2 d = vec2(cos(a), sin(a)), ax = vec2(-d.y, d.x), vd = rl/max(r, 0.05); if (dot(ax, vec2(-vd.y, vd.x)) < 0.0) ax = -ax; ax = normalize(mix(ax, vec2(-vd.y, vd.x), 0.45));\n"
  "  vec2 K = nv == 9 ? K9[k] : vec2(k == 0 ? -1.0 : k == 1 ? 1.0 : 0.0, k == 2 ? 1.0 : 0.0); float t = K.y, w = max(uG2.x*(0.70 + 0.60*h.x), r*uPix*0.55);\n"
  "  const vec2 wd = vec2(0.93, 0.36); float g = sin(dot(p, wd)*0.62 - uTime*(1.1 + 1.7*uWind) + 0.8*sin(dot(p, wd.yx)*0.23)), fl = sin(uTime*(4.0 + 3.0*h.y) + h.x*6.28);\n"
  "  vec2 bn = d*H*(0.18 + 0.62*h.y) + wd*H*(uWind*(0.42 + 0.42*g) + 0.05*g) + d.yx*H*fl*(0.03 + 0.10*uWind);\n"
  "  for (int i = 0; i < uNPu; i++) { vec2 e = p - uPu[i].xy; float l = length(e), z = 1.0 - l/uPu[i].z; if (z > 0.0) { z = min(z*1.6, 1.0); bn += e/max(l, 0.02)*H*1.1*z; H *= 1.0 - 0.72*z; } } /* przydeptana */\n"
  "  float bl = length(bn); if (bl > H*1.15) bn *= H*1.15/bl; vec2 o = ax*(K.x*w) + bn*(t*t);\n"
  "  vPos = vec3(p.x + o.x, M.x - 0.006 + H*t*(1.0 - 0.32*t*dot(bn, bn)/(H*H + 1e-6)), p.y + o.y);\n"
  "  vNrm = vec3(ax.y*0.55 + bn.x*0.4/H, 1.0, -ax.x*0.55 + bn.y*0.4/H); vUV = vec3(t, h.z, M.w); vCol = vec4(h.x, clamp(M.y*3.0, 0.0, 1.0), cl, 1.0); vRel = vPos - uCam; gl_Position = uVP*vec4(vRel, 1.0);\n"
  "}\n";

static const char *FS_GRASS = /* dopisywane za wspólną częścią FS_WORLD */
  "uniform vec4 uGL; uniform vec3 uGT[2]; uniform float uDry;\n"
  "void main(){ vPos = vRel + uCam;\n"
  "  float t = vUV.x, wild = step(0.5, vUV.z); vec4 m = uMat[int(mix(uGL.x, uGL.y, wild) + 0.5)]; vec2 uv = vPos.xz*0.5*m.x; float la = mix(uGL.x, uGL.y, wild);\n"
  "  vec3 a0 = pow(textureLod(uTex, vec3(uv, la), 5.0).rgb, vec3(2.2)), a1 = pow(textureLod(uTex, vec3(uv, la), 2.0).rgb, vec3(2.2)), alb = mix(a1, a0, 0.35 + 0.5*t)*uGT[int(wild)];\n"
  "  float mw = fract(m.w), q = vnoise(vPos.xz*0.37)*0.6 + vnoise(vPos.xz*1.7 + 7.0)*0.4; alb *= 1.0 + (q - 0.5)*mw;\n"
  "  float l = dot(alb, vec3(0.30, 0.60, 0.10)); vec3 su = l*vec3(1.75, 1.22, 0.42); alb = mix(alb, su, clamp(uDry*(0.25 + 0.6*smoothstep(0.45, 1.0, vUV.y)) + 0.10*smoothstep(0.88, 1.0, vCol.x), 0.0, 1.0)*(0.4 + 0.6*t)); /* żółkną od czubków */\n"
  "  alb *= mix(vec3(0.74, 1.10, 0.62), vec3(1.10, 1.08, 0.66), vCol.x*vCol.x)*mix(0.74, 1.70, t)*(0.84 + 0.32*vUV.y); if (uSnow > 0.001) { vec2 sq = mat2(0.8, 0.6, -0.6, 0.8)*vPos.xz; float n = vnoise(sq*2.3)*0.40 + vnoise(vPos.xz*7.1)*0.25 + vnoise(vPos.xz*0.31)*0.45 + 0.085; alb = mix(alb, vec3(0.72, 0.75, 0.80), smoothstep(0.0, 0.30, uSnow*1.75 - n - (1.0 - uSnow)*0.35)*(0.35 + 0.6*t)); } /* śnieg kładzie się tymi samymi płatami co na ziemi */ alb *= 1.0 - 0.28*uWet;\n"
  "  vec3 V = uCam - vPos; float dist = length(V); V /= max(dist, 1e-4); if (dist < 0.10) discard; vec3 N = normalize(vNrm);\n"
  "  float sh = sunShadow(vPos, vec3(0.0, 1.0, 0.0));\n"
  "#if TIER > 0\n  if (uCSh > 0.0 && uSkyK > 0.5) sh *= mix(1.0, cloudSun(vPos), uCSh);\n#endif\n"
  "  vec3 amb = mix(uAmbGround, uAmbSky, N.y*0.5 + 0.5); float nd = clamp((dot(N, uSunDir) + 0.12)/1.12, 0.0, 1.0), bk = pow(max(dot(-V, uSunDir), 0.0), 4.0);\n"
  "  vec3 col = alb*amb + alb*uSunCol*sh*(nd + vec3(1.10, 1.25, 0.45)*bk*0.75*t);\n"
  "  if (uWet > 0.02) { vec3 H = normalize(V + uSunDir); col += (uSunCol*sh*pow(max(dot(N, H), 0.0), 60.0)*0.35 + amb*0.010*pow(1.0 - max(dot(N, V), 0.0), 3.0))*uWet*t; }\n"
  "  for (int i = 0; i < 16; i++) { if (i >= uNL) break; vec3 L = uLPos[i].xyz - vPos; float d = length(L), r = uLPos[i].w; if (d >= r) continue; L /= d; float at = 1.0 - d/r; at *= at; at /= 1.0 + d*d*0.05; if (uLCol[i].w < 0.999) at *= smoothstep(uLCol[i].w, mix(uLCol[i].w, 1.0, 0.45), dot(-L, uLDir[i].xyz)); col += alb*uLCol[i].rgb*at*(0.35 + 0.65*max(dot(N, L), 0.0)); }\n"
  "  if (uLmR.w > 0.5) col += alb*lampSum(vPos, N, 0.35);\n"
  "  float fogF = 1.0 - exp(-pow(dist*uFogDens, 1.4)); vec3 fogc = uSkyK > 0.5 ? mix(uFogCol, skyl(vec3(-V.x, 0.035 + 0.5*max(-V.y, 0.0), -V.z), 4.0), 0.80) : uFogCol + uSunCol*uOut*0.16*pow(max(dot(-V, uSunDir), 0.0), 6.0);\n"
  "  frag = vec4(min(mix(col, fogc, fogF), vec3(64.0)), 0.0);\n"
  "}\n";

static int gr_program(void) {
  int t = R.worldTier; if (GR.prog && GR.tier == t) return 1;
  const char *body = strchr(FS_WORLD, '\n') + 1, *end = strstr(FS_WORLD, "void main(){"); size_t a = (size_t)(end - body), n = a + strlen(FS_GRASS) + 64; char *fs = (char *)malloc(n); if (!fs) return 0;
  int k = snprintf(fs, n, "#version 330 core\n#define TIER %d\n", t); memcpy(fs + k, body, a); strcpy(fs + k + a, FS_GRASS);
  if (GR.prog) { glDeleteProgram(GR.prog); uloc_forget(); }
  GR.prog = compile(VS_GRASS, fs, "grass"); GR.tier = t; free(fs); if (!GR.prog) return 0;
  { unsigned b = glGetUniformBlockIndex(GR.prog, "Mater"); if (b != 0xFFFFFFFFu) glUniformBlockBinding(GR.prog, b, 0); }
  glUseProgram(GR.prog); static const struct { const char *n; int u; } S[] = {{"uSM0", 5}, {"uSM1", 6}, {"uTex", 0}, {"uNrm", 7}, {"uRn", 8}, {"uGd", 9}, {"uSkyT", 14}, {"uNz", 15}, {"uGm", 21}};
  for (int i = 0; i < (int)(sizeof S / sizeof *S); i++) glUniform1i(glGetUniformLocation(GR.prog, S[i].n), S[i].u);
  return 1;
}
static int gr_mod(int a) { a %= GR_T; return a < 0 ? a + GR_T : a; }
static float grMs; static int grN; /* pomiar: czas liczenia kafli */
static void gr_tile(int tx, int tz, int full) { /* full = 0: puste miejsce, zanim gra policzy kafel */
  static RGrassPt px[RGR_N * RGR_N]; int s = gr_mod(tz) * GR_T + gr_mod(tx); if (full) { double t0 = kx_time_now(); GR.g.fn(GR.g.ctx, tx * GR_L, tz * GR_L, RGR_Q, RGR_N, px); grMs += (float)(kx_time_now() - t0) * 1000; if (++grN == 64 && getenv("KX_STAT")) printf("trawa: kafel %.2f ms\n", grMs / grN); GR.have[s][0] = tx; GR.have[s][1] = tz; } else { memset(px, 0, sizeof px); GR.have[s][0] = GR.have[s][1] = -99999; }
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glTexSubImage2D(GL_TEXTURE_2D, 0, gr_mod(tx) * RGR_N, gr_mod(tz) * RGR_N, RGR_N, RGR_N, GL_RGBA, GL_FLOAT, px);
}
void r_grass_reset(void) { for (int i = 0; i < GR_T * GR_T; i++) GR.have[i][0] = GR.have[i][1] = 99999; } /* 99999: stara treść, do wyczyszczenia */
void r_grass(const RGrass *g) {
  if (R.smCasc || R.env.interior || !g->fn || g->radius < 1 || g->density <= 0) return; GR.g = *g; if (R.mirOn) return; R.grOn = 1;
  if (!GR.tex) {
    glGenTextures(1, &GR.tex); glActiveTexture(GL_TEXTURE0 + 21); glBindTexture(GL_TEXTURE_2D, GR.tex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, GR_W, GR_W, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenVertexArrays(1, &GR.vao); r_grass_reset();
  } else { glActiveTexture(GL_TEXTURE0 + 21); glBindTexture(GL_TEXTURE_2D, GR.tex); }
  /* kafle: najpierw czyszczenie miejsc po starych, potem najbliższe brakujące, najwyżej budget na klatkę (budget < 0 = wszystkie od razu) */
  int cx = (int)floorf(g_camPos.x / GR_L), cz = (int)floorf(g_camPos.z / GR_L), h = GR_T / 2, left = g->budget < 0 ? 1 << 20 : g->budget ? g->budget : 1; { int *q = GR.have[gr_mod(cz) * GR_T + gr_mod(cx)]; if (q[0] != cx || q[1] != cz) left = 1 << 20; } /* przeskok kamery: cała okolica od razu */ float R0 = fminf(g->radius, (h - 1) * GR_L) + 1;
  for (int j = -h; j < h; j++) for (int i = -h; i < h; i++) { int *q = GR.have[gr_mod(cz + j) * GR_T + gr_mod(cx + i)]; if (q[0] != -99999 && (q[0] != cx + i || q[1] != cz + j)) gr_tile(cx + i, cz + j, 0); }
  while (left-- > 0) { float bd = R0 * R0; int bi = 0, bj = 0, ok = 0;
    for (int j = -h; j < h; j++) for (int i = -h; i < h; i++) { int *q = GR.have[gr_mod(cz + j) * GR_T + gr_mod(cx + i)]; if (q[0] == cx + i && q[1] == cz + j) continue;
      float x0 = (cx + i) * GR_L, z0 = (cz + j) * GR_L, dx = fmaxf(fmaxf(x0 - g_camPos.x, g_camPos.x - x0 - GR_L), 0), dz = fmaxf(fmaxf(z0 - g_camPos.z, g_camPos.z - z0 - GR_L), 0), d = dx * dx + dz * dz; if (d < bd) { bd = d; bi = i; bj = j; ok = 1; } }
    if (!ok) break; gr_tile(cx + bi, cz + bj, 1); }
  glActiveTexture(GL_TEXTURE0);
}

static void grass_flush(void) {
  if (!R.grOn) return; R.grOn = 0; const RGrass *g = &GR.g; if (!GR.tex || R.mirOn || !gr_program()) return;
  unsigned p = GR.prog; const REnv *e = &R.env; glUseProgram(p); vp_send(p); glUniform3f(uloc(p, "uCam"), g_camPos.x, g_camPos.y, g_camPos.z);
  float pix = 2.0f / (fmaxf(fabsf(g_proj.m[5]), 0.05f) * (float)(R.rh > 0 ? R.rh : 720)); glUniform1f(uloc(p, "uPix"), pix);
  glUniform3fv(uloc(p, "uAmbSky"), 1, e->ambSky); glUniform3fv(uloc(p, "uAmbGround"), 1, e->ambGround); glUniform3fv(uloc(p, "uSunCol"), 1, e->sunCol); glUniform3fv(uloc(p, "uFogCol"), 1, e->fogCol);
  { V3 s = v3norm(v3(e->sunDir[0], e->sunDir[1], e->sunDir[2])); glUniform3f(uloc(p, "uSunDir"), s.x, s.y, s.z); }
  sky_bind(p); if (g_cfg.tier) { sky_cloud_uni(p, &SK.env); glUniform3f(uloc(p, "uSkM"), 0.0019f, SK.wx, SK.wz); float c = e->clouds; glUniform1f(uloc(p, "uCSh"), SK.ready ? 0.85f * (1 - sk_ss(0.70f, 0.95f, c)) * fminf(1, c * 8) : 0); }
  glUniform1f(uloc(p, "uFogDens"), e->fogDensity); glUniform1f(uloc(p, "uWind"), e->wind); glUniform1f(uloc(p, "uTime"), g_time); glUniform1f(uloc(p, "uWet"), e->wet); glUniform1f(uloc(p, "uSnow"), e->snow);
  shadow_uniforms_to(p); glUniform1i(uloc(p, "uNL"), LU.n); if (LU.n) { glUniform4fv(uloc(p, "uLPos"), LU.n, LU.pos); glUniform4fv(uloc(p, "uLCol"), LU.n, LU.col); glUniform4fv(uloc(p, "uLDir"), LU.n, LU.dir); } lamps_bind(p);
  glUniform4f(uloc(p, "uGL"), (float)g->layer[0], (float)g->layer[1], 0, 0); { float c[6]; for (int i = 0; i < 6; i++) c[i] = powf((float)(g->tint[i / 3] >> (16 - 8 * (i % 3)) & 255) / 255.0f, 2.2f); glUniform3fv(uloc(p, "uGT"), 2, c); } glUniform1f(uloc(p, "uDry"), g->dry);
  int np = g->npush < 0 ? 0 : g->npush > 8 ? 8 : g->npush; glUniform1i(uloc(p, "uNPu"), np); if (np) glUniform4fv(uloc(p, "uPu"), np, &g->push[0][0]);
  glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.matUbo); glActiveTexture(GL_TEXTURE0 + 21); glBindTexture(GL_TEXTURE_2D, GR.tex); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glBindVertexArray(GR.vao);
  /* prostokąt widocznej ziemi: wachlarz kierunków kamery, więc źdźbła za plecami nie są nawet liczone */
  float fx = -g_view.m[2], fz = -g_view.m[10], fl = hypotf(fx, fz), up = fabsf(g_view.m[6]), hf = atanf(1.0f / fmaxf(fabsf(g_proj.m[0]), 0.1f)) + 0.12f, yaw = atan2f(fx, fz); if (fl < 0.35f || up > 0.80f) hf = 3.2f; else hf /= fmaxf(fl, 0.5f);
  float dn = 1.0f / sqrtf(g->density), R1 = g->radius; static const struct { float s, w, r0, r1, r2, r3; int nv; } K[4] = {{0.028f, 0.0036f, -2, -1, 0.10f, 0.15f, 9}, {0.062f, 0.0056f, 0.09f, 0.14f, 0.24f, 0.32f, 3}, {0.125f, 0.0100f, 0.22f, 0.31f, 0.48f, 0.60f, 3}, {0.27f, 0.020f, 0.45f, 0.58f, 0.80f, 1.0f, 3}};
  for (int k = 0; k < 4; k++) {
    float s = K[k].s * dn, r3 = K[k].r3 * R1, x0 = -1.2f, x1 = 1.2f, z0 = -1.2f, z1 = 1.2f; if (hf >= 3.1f) { x0 = z0 = -r3; x1 = z1 = r3; } else for (int i = 0; i <= 8; i++) { float a = yaw - hf + 2 * hf * i / 8, x = sinf(a) * r3 * 1.02f, z = cosf(a) * r3 * 1.02f; x0 = fminf(x0, x - 0.3f); x1 = fmaxf(x1, x + 0.3f); z0 = fminf(z0, z - 0.3f); z1 = fmaxf(z1, z + 0.3f); }
    x0 = fmaxf(x0, -r3); z0 = fmaxf(z0, -r3); x1 = fminf(x1, r3); z1 = fminf(z1, r3); int ix = (int)floorf((g_camPos.x + x0) / s), iz = (int)floorf((g_camPos.z + z0) / s), nx = (int)((x1 - x0) / s) + 2, nz = (int)((z1 - z0) / s) + 2;
    glUniform4f(uloc(p, "uG0"), s, (float)ix, (float)iz, (float)nx); glUniform4f(uloc(p, "uG1"), K[k].r0 < 0 ? -2 : K[k].r0 * R1, K[k].r1 < 0 ? -1 : K[k].r1 * R1, K[k].r2 * R1, r3); glUniform4f(uloc(p, "uG2"), K[k].w * (0.6f + 0.4f * dn), (float)K[k].nv, GR_T * GR_L, 0);
    glDrawArrays(GL_TRIANGLES, 0, nx * nz * K[k].nv);
  }
  glEnable(GL_CULL_FACE); glUseProgram(R.world);
}
