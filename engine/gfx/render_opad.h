/* KroniX Engine — opad i woda na ziemi (część render.c, dołączana tylko tam).
 *
 * Mapa opadu: widok świata z góry, pochylony tak, jak wieje wiatr. Z niej wiadomo, gdzie jest dach: pod daszkiem,
 * wiaduktem i drzewem jest sucho, krople kończą lot na pierwszej przeszkodzie, a rozbryzgi siadają na jej wierzchu.
 * Mapa spływu (r_ground_map): gra mówi, gdzie woda się zbiera i w którą stronę płynie; drobne nierówności dodaje shader. */

#ifndef KX_OPAD_IMPL
#define R_NDROP 15000 /* tyle kropel (płatków) naraz przy pełnym deszczu */
/* ---------------------------------------------------------------- wspólne funkcje shaderów (wymagają hash i vnoise) */
/* ruchome dachy (r_dry_box): wagon, ciężarówka z plandeką. Wynik: wysokość dachu nad punktem albo -1000 */
#define GLSL_BOXES \
  "uniform int uDbN; uniform vec4 uDbX[12];\n" \
  "float boxTop(vec3 p){ for (int i = 0; i < uDbN; i++) { vec4 a = uDbX[i*2], b = uDbX[i*2 + 1]; vec2 d = p.xz - a.xy, q = abs(vec2(d.x*a.z - d.y*a.w, d.x*a.w + d.y*a.z)); if (q.x < b.x && q.y < b.y && p.y > b.z) return b.w; } return -1e3; }\n"

#define GLSL_OPAD \
  "uniform sampler2D uRn, uGd; uniform vec4 uRnA, uRnB, uGdA; /* A: środek, 1/bok, włączona; B: skos deszczu, góra, zasięg w dół */\n" \
  GLSL_BOXES \
  "/* 1 = nad punktem jest niebo, 0 = dach */\n" \
  "float cover(vec2 u, float z){ float d = (z - texture(uRn, u).r)*uRnB.w; return d <= 0.0 ? 1.0 : smoothstep(6.0, 11.0, d); } /* wysoka ściana obok nie osłania: zacina pod nią wiatr */\n" \
  "float openSky(vec3 P, float a){ if (uDbN > 0 && boxTop(P) > P.y + 0.12) return 0.0; if (uRnA.w < 0.5) return 1.0; vec2 u = (P.xz + uRnB.xy*P.y - uRnA.xy)*uRnA.z + 0.5, e = abs(u - 0.5)*2.0; float m = max(e.x, e.y); if (m > 0.99) return 1.0;\n" \
  "  float z = (uRnB.z - P.y)/uRnB.w - 0.0005;\n" \
  "#if TIER == 0\n  float s = cover(u, z);\n#else\n" \
  "  vec2 c = vec2(cos(a), sin(a))*0.16*uRnA.z, d = vec2(-c.y, c.x)*0.6; float s = (cover(u + c, z) + cover(u - c, z) + cover(u + d, z) + cover(u - d, z))*0.25;\n#endif\n" \
  "  return mix(s, 1.0, smoothstep(0.86, 0.99, m)); }\n" \
  "/* woda na nawierzchni: x = lustro kałuży, y = mokry brzeg, z = kierunek spływu */\n" \
  "vec3 puddle(vec2 p, float lum, float up){ vec2 g = uGdA.z > 0.0 ? texture(uGd, (p - uGdA.xy)*uGdA.zw).rg : vec2(0.36, 0.0); if (g.x < 0.02) return vec3(0.0);\n" \
  "  float n = vnoise(p*0.55)*0.50 + vnoise(p*1.9 + 11.0)*0.32;\n" \
  "#if TIER > 0\n  n += vnoise(p*6.3 + 5.0)*0.18;\n#else\n  n += 0.09;\n#endif\n" \
  "  float fl = texelFetch(uGd, ivec2((p - uGdA.xy)*uGdA.zw*vec2(textureSize(uGd, 0))), 0).g;\n" \
  "  float d = g.x*(0.40 + 1.20*n) - mix(1.25, 0.40, uPud) + (0.36 - lum)*0.05 - (1.0 - up)*14.0; return vec3(smoothstep(0.0, 0.07, d), smoothstep(-0.20, 0.01, d), fl); }\n"

#define GLSL_DROPS \
  "/* krople na wodzie: rozchodzące się kręgi */\n" \
  "vec2 drops(vec2 p){ vec2 g = vec2(0.0); for (int k = 0; k < 2; k++) { p = p*1.31 + 5.7; vec2 c = floor(p), f = fract(p) - 0.5; float h = hash(c + float(k)*19.0), t = fract(uTime*(0.9 + 0.5*h) + h*7.0);\n" \
  "  if (hash(c + floor(uTime*(0.9 + 0.5*h) + h*7.0)*3.1) > uRain*1.3) continue; f -= (vec2(h, fract(h*17.0)) - 0.5)*0.4; float r = length(f), w = r - t*0.42; g += f/max(r, 1e-3)*sin(w*48.0)*smoothstep(0.09, 0.0, abs(w))*(1.0 - t); } return g; }\n"

/* co odbija mokra ulica, gdy nic lepszego nie widać: nisko ciemne ściany, wyżej niebo (ta sama funkcja w świecie i w SSR) */
#define GLSL_WETENV \
  "vec3 wetEnv(vec3 R){ return mix(uAmbGround*0.30 + uAmbSky*0.10, mix(uSkyHor, uSkyTop, pow(max(R.y, 0.0), 0.55)), smoothstep(0.10, 0.62, R.y)); }\n"

/* szyba w deszczu; q w jednostkach modelu (y w górę). Wynik: xy = pochylenie powierzchni kropli, z = krople, w = cienka warstwa wody.
 * Wycieraczka: znana jest jej faza, więc dla każdego punktu wiadomo, ile czasu minęło, odkąd guma go starła. */
#define GLSL_PANE \
  "vec4 pane(vec2 q, float wet){ float fr = 1.0;\n" \
  "  if (uGP.z > 0.0) { vec2 d = q - uGP.xy; float r = length(d), th = atan(d.x, -d.y)/uGP.w; if (r < uGP.z && r > uGP.z*0.16 && abs(th) < 1.0) { float s = asin(th), a = min(mod(uGW.w - s, 6.2831853), mod(uGW.w - 3.1415927 + s, 6.2831853))/uGW.z; fr = smoothstep(0.0, 3.4, a)*smoothstep(0.0, 0.14, a); }\n" \
  "    else if (r < uGP.z*1.05 && abs(th) < 1.06) fr = 1.35; } /* woda zgarnięta na brzeg */\n" \
  "  float amt = clamp(wet*fr, 0.0, 1.0), det = 1.0 - smoothstep(0.22, 0.60, max(fwidth(q.x), fwidth(q.y))*110.0); vec4 o = vec4(0.0, 0.0, 0.0, amt*(1.0 + 0.5*(1.0 - det)));\n" \
  "#if TIER > 0\n" \
  "  if (det <= 0.0) return o;\n" \
  "  vec2 wob = vec2(vnoise(q*190.0), vnoise(q*190.0 + 31.0)) - 0.5; for (int k = 0; k < 3; k++) { vec2 p = q*(k == 0 ? 96.0 : k == 1 ? 185.0 : 330.0) + float(k)*vec2(3.7, 8.1), c = floor(p), f = fract(p) - 0.5; float h = hash(c + 0.5), e = uTime*(0.10 + 0.14*h) + h*19.0, n = floor(e), h2 = hash(c + n*1.93 + 3.0);\n" \
  "    float r = (0.10 + 0.27*h2*h2)*smoothstep(0.0, 0.25, amt*0.80 - hash(c + n*0.71 + 9.0))*smoothstep(0.0, 0.06, fract(e))*(1.0 - smoothstep(0.80, 1.0, fract(e))); if (r < 0.02) continue;\n" \
  "    vec2 d = (f - (vec2(hash(c + n + 1.7), hash(c + n + 4.1)) - 0.5)*0.40)/r; d += wob*(k == 0 ? 0.75 : 0.4); d.y *= 0.88 + 0.12*sign(d.y); float m = dot(d, d); if (m < 1.0) { float a = smoothstep(1.0, 0.72, m); o.xyz = mix(o.xyz, vec3(d*(0.35 + 0.65*m), 1.0), a); } }\n" \
  "  { /* strużki: kropla zjeżdża skokami i zostawia ślad */ float cx = q.x*27.0, c = floor(cx), h = hash(vec2(c, 7.0)), y = (q.y + uGW.y*(0.55 + 0.9*h))*4.6 + h*13.0; y += 0.16*sin(y*3.1 + h*6.0)*sin(y*1.7); float cy = floor(y), fy = fract(y), h2 = hash(vec2(c, cy)); if (h2 < amt*0.62) {\n" \
  "    float x0 = 0.5 + (h2/max(amt, 0.1) - 0.4)*0.5 + 0.06*sin(q.y*61.0 + h*9.0) + 0.04*sin(q.y*143.0 + h2*9.0), dx = fract(cx) - x0, up = (fy - 0.16)*5.9; vec2 d = vec2(dx*13.0, up*2.2*(up > 0.0 ? 0.75 : 1.0)); float m = dot(d, d);\n" \
  "    if (m < 1.0) o.xyz = mix(o.xyz, vec3(d*(0.35 + 0.65*m), 1.0), smoothstep(1.0, 0.75, m)); else if (up > 0.0) { float w = 0.015*(1.0 - 0.60*up/5.0), t = abs(dx)/w; if (t < 1.0) o.xyz = mix(o.xyz, vec3(dx/w*0.9, 0.0, 0.50), smoothstep(1.0, 0.5, t)*(1.0 - smoothstep(1.5, 4.9, up))*0.75); } } }\n" \
  "  o.z *= det;\n" \
  "#endif\n" \
  "  return o; }\n"

#else
/* ---------------------------------------------------------------- krople, śnieg, rozbryzgi */
#define GLSL_RAINLIT \
  "uniform int uNL; uniform vec4 uLPos[16], uLCol[16], uLDir[16]; uniform vec3 uCol, uCam; uniform sampler2D uRn; uniform vec4 uRnA, uRnB; uniform float uTime, uWind;\n" \
  GLSL_LAMPS GLSL_BOXES \
  "/* wysokość pierwszej przeszkody na drodze kropli */\n" \
  "float topY(vec3 p){ float bt = uDbN > 0 ? boxTop(p) : -1e3; vec2 u = (p.xz + uRnB.xy*p.y - uRnA.xy)*uRnA.z + 0.5; if (uRnA.w < 0.5 || any(greaterThan(abs(u - 0.5), vec2(0.495)))) return bt; return max(bt, uRnB.z - textureLod(uRn, u, 0.0).r*uRnB.w); }\n" \
  "/* kropla działa jak soczewka: najjaśniej świeci, gdy lampa stoi za nią */\n" \
  "vec3 lit(vec3 p, float fw){ vec3 c = uCol, v = normalize(p - uCam); for (int i = 0; i < 16; i++) { if (i >= uNL) break; vec3 L = uLPos[i].xyz - p; float d = length(L), r = uLPos[i].w; if (d >= r) continue; L /= d;\n" \
  "  float a = 1.0 - d/r; a *= a; a /= 1.0 + d*d*0.09; if (uLCol[i].w < 0.999) a *= smoothstep(uLCol[i].w, mix(uLCol[i].w, 1.0, 0.45), dot(-L, uLDir[i].xyz)); float f = max(dot(v, L), 0.0); f *= f; c += uLCol[i].rgb*a*(0.10 + fw*f*f*f); }\n" \
  "  if (uLmR.w > 0.5) { uvec4 q = lampCell(p, 0); for (int j = 0; j < 4; j++) { if (q[j] == 0u) break; vec4 P, C, D; lampAt(q[j], P, C, D); vec3 L = P.xyz - p; float d = length(L); if (d >= P.w) continue; L /= d; float f = max(dot(v, L), 0.0); f *= f; c += C.rgb*lampFall(P, C, D, L, d)*(0.10 + fw*f*f*f); } } return c; }\n"

#define VS_RAIN_SRC \
  "#version 330 core\n" \
  "layout(location=0) in vec4 aSeed;\n" \
  "uniform mat4 uVP; uniform float uMode, uNear, uFall, uPx, uInt; uniform vec3 uCamV;\n" \
  GLSL_RAINLIT \
  "out vec2 vC; out vec4 vK; flat out vec2 vS;\n" \
  "float gust(vec2 p){ return 0.5 + 0.25*(sin(p.x*0.31 + uTime*(0.7 + 2.0*uWind) + 1.7*sin(p.y*0.17)) + sin(p.y*0.43 - uTime*0.9 + 1.3*sin(p.x*0.23 + uTime*0.4))); }\n" \
  "void streak(vec3 p, vec3 m, float w, vec2 s){ vec3 rt = cross(m, uCam - p); rt /= max(length(rt), 1e-5); gl_Position = uVP*vec4(p + rt*s.x*w + m*(s.y*0.5) - uCam, 1.0); }\n" \
  "void main(){\n" \
  "  int c = gl_VertexID % 6, id = gl_VertexID/6; vec2 s = vec2((c == 1 || c == 2 || c == 4) ? 1.0 : -1.0, (c == 2 || c == 4 || c == 5) ? 1.0 : -1.0);\n" \
  "  vC = s; vK = vec4(0.0); vS = vec2(0.0); gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n" \
  "  if (uMode > 1.5) { /* upadek kropli: krąg na powierzchni i trzy odpryski, które lecą łukiem i zaraz spadają */\n" \
  "    int part = id % 4; float g = float(id/4); vec4 h = fract(sin(vec4(g*12.9898, g*78.233, g*37.719, g*4.581) + 1.0)*43758.5453);\n" \
  "    float q = uTime*(2.0 + h.w) + h.w*17.0, n = floor(q), ta = fract(q)/(2.0 + h.w), life = part == 0 ? 0.20 : 0.26; if (ta > life) return; h = fract(h + n*vec4(0.6180340, 0.7548777, 0.5698403, 0.8191725));\n" \
  "    vec3 p; p.xz = uCam.xz + mod(h.xz*13.0 - uCam.xz + 6.5, 13.0) - 6.5; p.y = uCam.y - 0.8; for (int k = 0; k < 3; k++) p.y = topY(p); float dist = length(uCam - p); if (p.y > uCam.y + 1.2 || p.y < uCam.y - 7.0 || dist < uNear + 0.3 || dist > 6.5) return;\n" \
  "    float t = ta/life, k = 1.0 - smoothstep(3.6, 6.5, dist); if (part == 0) { float r = 0.004 + 0.018*sqrt(t)*(0.5 + 0.9*h.y); k *= smoothstep(0.35, 1.4, r/(dist*uPx)); p += vec3(s.x*r, 0.004, s.y*r); vS = vec2(2.0, 0.0); vK = vec4(lit(p, 0.6), (1.0 - t)*k*0.13); gl_Position = uVP*vec4(p - uCam, 1.0); return; }\n" \
  "    float a = (h.w + float(part)*0.37)*6.2831853, e = fract(h.y*7.0 + float(part)*0.618); vec3 v = vec3(cos(a)*(0.10 + 0.24*e), 0.26 + 0.34*fract(e*5.3), sin(a)*(0.10 + 0.24*e)), u = v - vec3(0.0, 5.16*ta, 0.0); float y = v.y*ta - 2.58*ta*ta; if (y < 0.0) return; p += vec3(v.x*ta, y + 0.003, v.z*ta);\n" \
  "    float w0 = 0.0011 + 0.0011*e, w = max(w0, dist*uPx*0.6); vS = vec2(1.0, 0.0); vK = vec4(lit(p, 1.6)*1.15, min(1.0, w0/w*1.6)*k*0.75); streak(p, u*0.016 + normalize(u)*w*2.0, w, s); return; }\n" \
  "  vec2 kx = uRnB.xy;\n" \
  "  if (uMode > 0.5) { /* płatek śniegu */ float v = 0.62 + aSeed.w*0.55, box = 13.0, hgt = 7.0; vec3 p = aSeed.xyz*vec3(box, hgt, box) + vec3(kx.x*(1.2 + 6.0*uWind), -v, kx.y*(1.2 + 6.0*uWind))*uTime; p.x += sin(uTime*(0.8 + aSeed.w) + aSeed.x*40.0)*0.28; p.z += cos(uTime*(0.7 + aSeed.w*0.8) + aSeed.z*40.0)*0.28;\n" \
  "    p.xz = uCam.xz + mod(p.xz - uCam.xz + box*0.5, box) - box*0.5; float lo = uCam.y - hgt*0.40; p.y = lo + mod(p.y - lo, hgt); vec3 toC = uCam - p; float dist = length(toC); if (dist > 6.4 || dist < uNear || p.y < topY(p)) return;\n" \
  "    float k = (1.0 - smoothstep(3.5, 6.4, dist))*smoothstep(max(uNear, 0.30), max(uNear, 0.30) + 0.7, dist); vec3 z = toC/max(dist, 1e-3), rt = normalize(cross(vec3(0.0, 1.0, 0.0), z)), up = cross(z, rt), lc = lit(p, 0.5); float w = max(0.0040 + 0.0055*fract(aSeed.w*7.3), dist*uPx*0.8); p += (rt*s.x + up*s.y)*w; vK = vec4(lc, k*0.9); gl_Position = uVP*vec4(p - uCam, 1.0); return; }\n" \
  "  /* kropla: stoi w świecie, nie przy kamerze; trzy strefy (blisko, ulica, daleko); po każdym upadku spada w innym miejscu */\n" \
  "  int ly = id % 3; float box = ly == 0 ? 10.0 : ly == 1 ? 27.0 : 64.0, hgt = ly == 0 ? 6.5 : ly == 1 ? 13.0 : 24.0, sz = fract(aSeed.w*7.7), v = uFall*(0.80 + 0.40*sz), lo = uCam.y - hgt*0.40, y = aSeed.y*hgt - v*uTime, n = floor((y - lo)/hgt); y -= n*hgt;\n" \
  "  vec3 p = vec3(0.0, y, 0.0); p.xz = fract(aSeed.xz - n*vec2(0.6180340, 0.7548777))*box - kx*y; p.xz = uCam.xz + mod(p.xz - uCam.xz + box*0.5, box) - box*0.5;\n" \
  "  float dist = length(uCam - p), k = ly == 0 ? 1.0 - smoothstep(2.6, 4.9, dist) : ly == 1 ? smoothstep(2.0, 4.4, dist)*(1.0 - smoothstep(9.0, 13.4, dist)) : smoothstep(8.0, 13.0, dist)*(1.0 - smoothstep(21.0, 32.0, dist)); if (k < 0.01 || dist < uNear || p.y < topY(p)) return;\n" \
  "  k *= smoothstep(uNear, uNear + 0.25, dist)*mix(1.0, 0.35 + 1.3*gust(p.xz), ly == 0 ? 0.35 : 0.8); vec3 vel = vec3(kx.x*v, -v, kx.y*v) - uCamV; /* ruch względem oka: w pędzącym aucie deszcz zacina w szybę */\n" \
  "  float w0 = 0.0008 + 0.0010*sz, w = max(w0, dist*uPx*(ly == 0 ? 0.55 : 0.62)), sh = (ly == 0 ? 0.020 : ly == 1 ? 0.034 : 0.050) + 0.010*aSeed.w; k *= min(1.0, w0/w*(ly == 0 ? 1.7 : ly == 1 ? 3.0 : 5.0))*(0.55 + 0.45*fract(aSeed.w*13.7));\n" \
  "  vS = vec2(0.0, clamp(w0/(dist*uPx)*0.6 - 0.6, 0.0, 1.0)); vK = vec4(lit(p, 2.2), k*0.62*uInt); streak(p, vel*sh, w, s);\n" \
  "}\n"
#define FS_RAIN_SRC \
  "#version 330 core\n" \
  "in vec2 vC; in vec4 vK; flat in vec2 vS; uniform float uMode; out vec4 frag;\n" \
  "void main(){ float a, l = 1.0;\n" \
  "  if (uMode < 0.5) { float e = 1.0 - vC.x*vC.x, r = mix(1.0, sqrt(max(0.0, 1.0 - vC.y*vC.y)), vS.y); a = e*(1.0 - smoothstep(0.35, 1.0, abs(vC.y))); l = mix(1.0, 0.55 + 1.25*smoothstep(0.35, 0.95, abs(vC.x)/max(r, 0.05)) + 0.5*smoothstep(0.0, 1.0, -vC.y), vS.y); } /* z bliska widać soczewkę: jasne brzegi i niebo u dołu */\n" \
  "  else if (uMode < 1.5) a = 1.0 - smoothstep(0.35, 1.0, length(vC));\n" \
  "  else if (vS.x > 1.5) { float r = length(vC); a = smoothstep(0.55, 0.85, r)*smoothstep(1.0, 0.88, r); }\n" \
  "  else a = (1.0 - vC.x*vC.x)*(1.0 - smoothstep(0.4, 1.0, abs(vC.y)));\n" \
  "  a = min(a, 1.0)*vK.a; if (a < 0.004) discard; frag = vec4(vK.rgb*a*l, a*(uMode < 0.5 ? 0.60 : uMode < 1.5 ? 0.9 : 0.6)); }\n"

/* ---------------------------------------------------------------- stan */
enum { RN_SIZE = 512 };
static struct {
  unsigned fbo, tex, gd; int ok, age, on, gw, gh; float r, cx, cz, kx, kz, top, hgt, gx, gz, gsx, gsz; M4 vp;
  uint8_t *map; float puddle, wx, wz; /* kopia mapy spływu dla gry (r_puddle_at) */
} RN = {.r = 24};

static void opad_init(void) {
  RN.tex = make_tex(RN_SIZE, RN_SIZE, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
  glGenFramebuffers(1, &RN.fbo); glBindFramebuffer(GL_FRAMEBUFFER, RN.fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, RN.tex, 0); glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  if (!RN.gd) { static const uint8_t z[4] = {0, 0, 0, 0}; RN.gd = r_tex2d(1, 1, z, 1); }
}
void r_ground_map(const uint8_t *rg, int w, int h, float x0, float z0, float perUnit) {
  if (RN.gd) glDeleteTextures(1, &RN.gd);
  glGenTextures(1, &RN.gd); glBindTexture(GL_TEXTURE_2D, RN.gd); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, w, h, 0, GL_RG, GL_UNSIGNED_BYTE, rg);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  free(RN.map); RN.map = (uint8_t *)malloc((size_t)w * h * 2); if (RN.map) memcpy(RN.map, rg, (size_t)w * h * 2);
  RN.gw = w; RN.gh = h; RN.gx = x0; RN.gz = z0; RN.gsx = perUnit / w; RN.gsz = perUnit / h;
}
/* to samo co puddle() w shaderze */
static float cf(float x) { return x - floorf(x); }
static float chash(float x, float y) { x = cf(x * 0.1031f); y = cf(y * 0.1030f); float d = x * (y + 33.33f) + y * (x + 33.33f); x += d; y += d; return cf((x + y) * y); }
static float cnoise(float x, float y) { float i = floorf(x), j = floorf(y), f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g); float a = chash(i, j), b = chash(i + 1, j), c = chash(i, j + 1), d = chash(i + 1, j + 1); a += (b - a) * f; c += (d - c) * f; return a + (c - a) * g; }
float r_puddle_at(float x, float z) {
  if (!RN.map || RN.puddle < 0.01f) return 0;
  int u = (int)((x - RN.gx) * RN.gsx * RN.gw), v = (int)((z - RN.gz) * RN.gsz * RN.gh); if (u < 0 || v < 0 || u >= RN.gw || v >= RN.gh) return 0;
  float g = RN.map[(v * RN.gw + u) * 2] / 255.0f, n = cnoise(x * 0.55f, z * 0.55f) * 0.5f + cnoise(x * 1.9f + 11, z * 1.9f + 11) * 0.32f + cnoise(x * 6.3f + 5, z * 6.3f + 5) * 0.18f;
  float d = g * (0.40f + 1.20f * n) - (1.25f - 0.85f * RN.puddle); return g < 0.02f || d < 0 ? 0 : d > 0.07f ? 1 : d / 0.07f;
}

/* ---------------------------------------------------------------- mapa opadu */
static void rain_slant(const REnv *e, float *kx, float *kz) { float k = 0.05f + 0.36f * e->wind * e->wind; *kx = 0.93f * k; *kz = 0.36f * k; }
static int rainmap_begin(const RCam *cam, const REnv *env) {
  RN.puddle = env->interior ? RN.puddle : env->puddle;
  RN.on = !env->interior && (env->rain > 0.01f || env->snowfall > 0.01f || env->wet > 0.01f || env->snow > 0.01f);
  if (!RN.on || !R.shadow) { RN.ok = 0; return 0; }
  float kx, kz; rain_slant(env, &kx, &kz);
  float cy = cam->pos.y, cx = cam->pos.x + sinf(cam->yaw) * 9, cz = cam->pos.z + cosf(cam->yaw) * 9;
  RN.age++;
  if (RN.ok && fabsf(cx - RN.wx) + fabsf(cz - RN.wz) < 5 && RN.age < 160 && fabsf(kx - RN.kx) + fabsf(kz - RN.kz) < 0.03f && fabsf(cy + 34 - RN.top) < 6) return 0;
  float px = 2 * RN.r / RN_SIZE;
  RN.wx = cx; RN.wz = cz; RN.kx = kx; RN.kz = kz; RN.top = cy + 34; RN.hgt = 60; RN.ok = 1; RN.age = 0;
  RN.cx = floorf((cx + kx * cy) / px + 0.5f) * px; RN.cz = floorf((cz + kz * cy) / px + 0.5f) * px;
  M4 m = m4_identity(); float r = RN.r;
  m.m[0] = 1 / r; m.m[4] = kx / r; m.m[8] = 0; m.m[12] = -RN.cx / r;
  m.m[1] = 0; m.m[5] = kz / r; m.m[9] = 1 / r; m.m[13] = -RN.cz / r;
  m.m[2] = 0; m.m[6] = -2 / RN.hgt; m.m[10] = 0; m.m[14] = 2 * RN.top / RN.hgt - 1;
  RN.vp = m; R.smCasc = 4; gmark(-1); R.env = *env; g_camPos = cam->pos; frustum_extract(&m);
  glBindFramebuffer(GL_FRAMEBUFFER, RN.fbo); glViewport(0, 0, RN_SIZE, RN_SIZE);
  glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL); glClear(GL_DEPTH_BUFFER_BIT);
  glDisable(GL_CULL_FACE); glEnable(0x864F /* GL_DEPTH_CLAMP: wysokie dachy też zasłaniają */);
  glUseProgram(R.shadow); glUniformMatrix4fv(uloc(R.shadow, "uVP"), 1, GL_FALSE, m.m); glUniform1f(uloc(R.shadow, "uTime"), 0); glUniform1i(uloc(R.shadow, "uTex"), 0);
  M4 id = m4_identity(); glUniformMatrix4fv(R.smBones, 1, GL_FALSE, id.m); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
  return 1;
}
static void rainmap_end(void) { glDisable(0x864F); glEnable(GL_CULL_FACE); }
static struct { float v[R_NBOX * 2][4]; int n; } DB;
void r_dry_clear(void) { DB.n = 0; }
void r_dry_box(float x, float z, float yaw, float hx, float hz, float y0, float y1) {
  if (DB.n >= R_NBOX) return; float *a = DB.v[DB.n * 2], *b = DB.v[DB.n * 2 + 1]; DB.n++; a[0] = x; a[1] = z; a[2] = cosf(yaw); a[3] = sinf(yaw); b[0] = hx; b[1] = hz; b[2] = y0; b[3] = y1;
}
static void opad_uniforms(unsigned p, int un) { /* próbniki uRn, uGd na jednostkach un, un + 1 */
  int on = RN.ok && RN.on && !R.env.interior;
  glUniform1i(uloc(p, "uRn"), un); glUniform1i(uloc(p, "uGd"), un + 1);
  glUniform4f(uloc(p, "uRnA"), RN.cx, RN.cz, 0.5f / RN.r, on ? 1.0f : 0.0f); glUniform4f(uloc(p, "uRnB"), RN.kx, RN.kz, RN.top, RN.hgt > 0 ? RN.hgt : 1);
  glUniform4f(uloc(p, "uGdA"), RN.gx, RN.gz, RN.map ? RN.gsx : 0, RN.gsz);
  glUniform1i(uloc(p, "uDbN"), R.env.interior ? 0 : DB.n); if (DB.n) glUniform4fv(uloc(p, "uDbX"), DB.n * 2, &DB.v[0][0]);
  glActiveTexture(GL_TEXTURE0 + un); glBindTexture(GL_TEXTURE_2D, RN.tex); glActiveTexture(GL_TEXTURE0 + un + 1); glBindTexture(GL_TEXTURE_2D, RN.gd); glActiveTexture(GL_TEXTURE0);
}

const char *const KX_VS_RAIN = VS_RAIN_SRC, *const KX_FS_RAIN = FS_RAIN_SRC;

/* ---------------------------------------------------------------- rysowanie */
static void opad_program(unsigned p, const float *col) {
  const REnv *e = &R.env; glUseProgram(p);
  vp_send(p); glUniform3f(uloc(p, "uCam"), g_camPos.x, g_camPos.y, g_camPos.z);
  glUniform1f(uloc(p, "uTime"), g_time); glUniform1f(uloc(p, "uWind"), e->wind); glUniform3f(uloc(p, "uCol"), col[0], col[1], col[2]);
  glUniform1i(uloc(p, "uNL"), LU.n); if (LU.n) { glUniform4fv(uloc(p, "uLPos"), LU.n, LU.pos); glUniform4fv(uloc(p, "uLCol"), LU.n, LU.col); glUniform4fv(uloc(p, "uLDir"), LU.n, LU.dir); } lamps_bind(p);
  opad_uniforms(p, 8);
  if (!RN.ok) { float kx, kz; rain_slant(e, &kx, &kz); glUniform4f(uloc(p, "uRnB"), kx, kz, 0, 1); }
}
static void precip(int mode, float k, float nearCut) {
  if (k <= 0.01f) return;
  if (k > 1) k = 1;
  const REnv *e = &R.env; float col[3], fall = 2.6f + 2.3f * k; /* mżawka 5 m/s, ulewa 9 m/s */
  for (int i = 0; i < 3; i++) col[i] = mode ? 0.03f + e->ambSky[i] * 0.95f : 0.006f + e->ambSky[i] * 0.62f + e->skyHorizon[i] * 0.30f; /* kropla pokazuje odwrócony obraz nieba: w dzień jasna, nocą widać ją dopiero przy lampie */
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE);
  opad_program(R.rain, col);
  glUniform1f(uloc(R.rain, "uMode"), (float)mode); glUniform1f(uloc(R.rain, "uNear"), nearCut); glUniform3f(uloc(R.rain, "uCamV"), R.eyeV.x, R.eyeV.y, R.eyeV.z); glUniform1f(uloc(R.rain, "uFall"), fall);
  glUniform1f(uloc(R.rain, "uInt"), mode ? 1.0f : 0.70f + 0.30f * k); glUniform1f(uloc(R.rain, "uPx"), 2.0f / (g_proj.m[5] * R.rh));
  glBindVertexArray(R.rainVao);
  float q = g_cfg.tier > 1 ? 1.0f : g_cfg.tier ? 0.75f : 0.45f;
  glDrawArrays(GL_TRIANGLES, 0, (int)((mode ? 9000 : R_NDROP) * (0.10f + 0.90f * k) * q) * 6);
  if (!mode && RN.ok) { glUniform1f(uloc(R.rain, "uMode"), 2); glDrawArrays(GL_TRIANGLES, 0, (int)(6000 * k * q) * 6); }
  glEnable(GL_CULL_FACE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex); glUseProgram(R.world);
}
void r_precip(float rain, float snow, float nearCut) { precip(0, rain, nearCut); precip(1, snow, nearCut); }
void r_rain(float intensity) { precip(0, intensity, 0); }
#endif
