/* KroniX Engine — niebo (część render.c, dołączana tylko tam).
 *
 * Mapa nieba: cała półkula w jednej teksturze HDR (rgb = światło, a = ile widać tego, co za chmurami). Liczy ją jeden dokładny shader:
 * rozpraszanie światła w atmosferze (błękit, zachody i zorza wychodzą same z wysokości słońca) i trójwymiarowe chmury z samozacienieniem.
 * Na jedną klatkę przypada tylko mały kafel mapy, więc koszt jest stały i drobny także na słabej karcie; między gotowymi mapami obraz płynnie przechodzi.
 * Z tej samej mapy biorą się odbicia w lakierze, szybach i wodzie oraz barwa mgły na horyzoncie. Słońce, księżyc (z prawdziwą fazą) i gwiazdy
 * są dorysowane ostro w pełnej rozdzielczości. Cień chmur na ziemi liczy się z tego samego pola gęstości, więc pasuje do chmur na niebie. */

#ifndef KX_NIEBO_IMPL
/* kierunek → miejsce na mapie: u = azymut, v = pierwiastek z wysokości (najwięcej szczegółów nad horyzontem, bo tam się patrzy) */
#define GLSL_SKYUV \
  "vec2 skyUV(vec3 d){ return vec2(atan(d.z, d.x)*0.15915494, sqrt(clamp(asin(clamp(d.y, 0.0, 1.0))*0.63661977, 0.0, 1.0))); }\n"
/* pole chmur wspólne dla nieba i cienia na ziemi; q [km]: x, z z wiatrem, y = wysokość; h = 0 spód .. 1 wierzch warstwy */
#define GLSL_CLOUD \
  "uniform sampler3D uNz; uniform vec4 uCl; /* pokrycie, wypiętrzenie, spód i grubość warstwy [km] */ uniform vec4 uClW; /* wiatr x, z [km], przemiana kształtów, przesłonięcie w pełni */\n" \
  "float cloudBase(vec3 q, float h){ float w = textureLod(uNz, vec3(q.x*0.021 + 0.3, uClW.z*0.02, q.z*0.021), 0.0).a; float cov = clamp(uCl.x + (w - 0.5)*0.70*(1.0 - 0.55*uCl.x*uCl.x), 0.0, 1.0); if (cov < 0.01) return 0.0;\n" \
  "  float b = textureLod(uNz, vec3(q.x, q.y*1.3 + uClW.z, q.z)*0.175, 0.0).r, tp = mix(0.34, 0.92, clamp(uCl.y + cov*0.5 - 0.15 + (w - 0.5)*0.7, 0.0, 1.0));\n" \
  "  float p = smoothstep(0.0, 0.13, h)*(1.0 - smoothstep(tp*0.45, tp, h)); return clamp((b*mix(p, 1.0, uCl.x*uCl.x*0.25*step(h, 0.9)) - 1.0 + cov)/max(cov, 0.05), 0.0, 1.0); }\n"
/* cień chmur na ziemi: 1 = pełne słońce */
#define GLSL_CLOUDSH \
  "float cloudSun(vec3 P){ vec3 q = vec3((P.x*uSkM.x + uSkM.y), 0.0, (P.z*uSkM.x + uSkM.z)); float s = 0.0; vec2 k = uSunDir.xz/max(uSunDir.y, 0.12); for (int i = 0; i < 2; i++) { float h = i == 0 ? 0.25 : 0.55, y = uCl.z + uCl.w*h; s += cloudBase(vec3(q.x + k.x*y, y, q.z + k.y*y), h); } return exp(-s*4.0); }\n"

#else
/* ---------------------------------------------------------------- mapa nieba */
static const char *FS_SKYMAP =
  "in vec2 vUV; out vec4 frag;\n"
  "uniform vec3 uSun, uSunCol, uFar, uL, uAmbT, uAmbB, uNTop, uNHor, uGlow; uniform float uHaze, uRainK, uFogK, uJit;\n"
  GLSL_CLOUD
  "const float RE = 6360.0; const vec3 BR = vec3(5.8e-3, 13.5e-3, 33.1e-3), BO = vec3(0.65e-3, 1.881e-3, 0.085e-3); const float BM = 4.0e-3; const vec3 BA = vec3(0.82, 1.0, 1.32); /* drobny pył gasi błękit mocniej niż czerwień */\n"
  "/* droga optyczna do słońca w kulistej atmosferze (przybliżenie funkcji Chapmana) */\n"
  "float chap(float X, float h, float c){ float s = sqrt(X + h); if (c >= 0.0) return s/(s*c + 1.0)*exp(-h); float x0 = sqrt(max(1.0 - c*c, 0.0))*(X + h); return 2.0*sqrt(x0)*exp(min(X - x0, 30.0)) - s/(1.0 - s*c)*exp(-h); }\n"
  "vec3 sunT(float h, float c){ return exp(-(BR*8.0*chap(795.0, h/8.0, c) + BM*1.32*uHaze*BA*chap(5300.0, h/1.2, c) + BO*15.0*chap(420.0, 0.0, c))); }\n"
  "vec3 atmo(vec3 d, vec3 s){ float mu = dot(d, s), b = RE*d.y, tm = 2.0*RE*90.0/(b + sqrt(b*b + 2.0*RE*90.0)); vec3 tau = vec3(0.0), S = vec3(0.0), Mu = vec3(0.0);\n"
  "  float pR = 0.0597*(1.0 + mu*mu), g = 0.78, pM = 0.0796*(1.0 - g*g)/pow(1.0 + g*g - 2.0*g*mu, 1.5)*0.85 + 0.0796*0.15;\n"
  "  for (int i = 0; i < 14; i++) { float u = (float(i) + 0.5)/14.0, t = tm*u*u, dt = tm*2.0*u/14.0, h = t*d.y + t*t*(1.0 - d.y*d.y)/(2.0*RE);\n"
  "    float dr = exp(-h/8.0), dm = exp(-h/1.2)*uHaze, dz = max(0.0, 1.0 - abs(h - 25.0)/15.0); vec3 e = BR*dr + BM*1.1*BA*dm + BO*dz; vec3 T = exp(-(tau + e*dt*0.5)); tau += e*dt;\n"
  "    vec3 Ts = sunT(h, (s.y + t*mu/RE)/(1.0 + h/RE)); S += T*Ts*(BR*dr*pR + BM*dm*pM)*dt; Mu += T*(BR*dr + BM*dm)*dt*Ts; }\n"
  "  return (S + Mu*0.030)*22.0; }\n"
  "float shell(float dy, float h){ float b = RE*dy; return (2.0*RE*h + h*h)/(b + sqrt(b*b + 2.0*RE*h + h*h)); }\n"
  "float hg(float g, float m){ return 0.0796*(1.0 - g*g)/pow(1.0 + g*g - 2.0*g*m, 1.5); }\n"
  "void main(){ float az = vUV.x*6.2831853, el = vUV.y*vUV.y*1.5707963; vec3 d = vec3(cos(az)*cos(el), sin(el), sin(az)*cos(el));\n"
  "  vec3 sky = atmo(d, uSun); float hh = d.y; sky += mix(uNHor, uNTop, 1.0 - pow(1.0 - hh, 2.6)) + uGlow*exp(-hh*9.0);\n"
  "  float over = smoothstep(0.55, 0.95, uCl.x); vec3 hz = mix(uAmbB*1.1 + uAmbT*0.30, uFar, max(over, uFogK)), bg = mix(sky, hz, over), L = vec3(0.0); float T = 1.0 - over;\n"
  "  if (uCl.x > 0.01 && over < 0.98) { /* pierzaste, 9 km nad ziemią: krótkie pasma wygięte wolnym polem, zebrane w ławice, więc nie zbiegają się na horyzoncie w promienie */\n"
  "    float t = shell(d.y, 9.0); vec2 q = d.xz*t + uClW.xy*1.5; vec4 w = textureLod(uNz, vec3(q.x*0.0075 + 0.21, 0.13, q.y*0.0075), 0.0), m = textureLod(uNz, vec3(q.x*0.016, 0.55, q.y*0.016 + 0.37), 0.0);\n"
  "    vec2 s = vec2(q.x*0.83 + q.y*0.56, q.y*0.83 - q.x*0.56) + (vec2(w.a, m.a) - 0.5)*vec2(5.0, 6.0); vec4 a = textureLod(uNz, vec3(s.x*0.024, 0.31, s.y*0.055), 0.0), b = textureLod(uNz, vec3(s.x*0.060 + a.g*0.07, 0.77, s.y*0.24 + a.a*0.05), 0.0), f = textureLod(uNz, vec3(s.x*0.16 + b.g*0.10, 0.44, s.y*0.92 + b.a*0.16), 0.0);\n"
  "    float c = smoothstep(0.44, 0.86, a.a*0.55 + b.a*0.27 + b.g*0.18 + uCl.x*0.10)*smoothstep(0.44, 0.70, m.a*0.7 + w.a*0.3)*(0.55 + 0.45*smoothstep(0.30, 0.72, f.a*0.6 + f.g*0.4))*0.42*exp(-t/75.0)*(1.0 - over); bg = mix(bg, uSunCol*(0.10 + 0.35*hg(0.72, dot(d, uL))*4.0) + uAmbT*0.55 + sky*0.4, c); T *= 1.0 - c*0.75; }\n"
  "  float t0 = shell(d.y, uCl.z);\n"
  "  if (uCl.x > 0.01 && t0 < 85.0) {\n"
  "    float t1 = min(shell(d.y, uCl.z + uCl.w), t0 + 14.0), n = float(NSTEP), ds = (t1 - t0)/n, mu = dot(d, uL); float j = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) + uJit);\n"
  "    float p0 = mix(hg(0.80, mu), hg(-0.22, mu), 0.36), p1 = mix(hg(0.44, mu), hg(-0.12, mu), 0.4), p2 = 0.0796; float Tc = 1.0, tw = 0.0, dw = 0.0; vec3 Lc = vec3(0.0);\n"
  "    float t = t0 + ds*2.0*j; bool in_ = false; vec3 up = vec3(0.0, 0.22, 0.0);\n"
  "    for (int i = 0; i < NSTEP*2; i++) { if (t > t1 || Tc < 0.012) break; vec3 q = d*t; float alt = q.y + dot(q.xz, q.xz)/(2.0*RE), h = (alt - uCl.z)/uCl.w; q = vec3(q.x + uClW.x, alt, q.z + uClW.y);\n"
  "      float c = cloudBase(q, h); if (c <= 0.0) { in_ = false; t += ds*2.0; continue; } if (!in_) { in_ = true; t -= ds*(1.0 + 0.6*j); continue; } /* pusto: długie kroki; na brzegu chmury cofnij się i idź drobno */\n"
  "      vec3 nd = textureLod(uNz, vec3(q.x, q.y*1.15 - uClW.z*1.7, q.z)*0.64, 0.0).gba; float e = nd.x*0.55 + nd.y*0.30 + (textureLod(uNz, vec3(q.x, q.y - uClW.z*2.6, q.z)*2.9, 0.0).g)*0.24; float cr = 1.0 - e; e = mix(e, cr, clamp(h*3.0, 0.0, 1.0)); float k = 0.50*(1.0 - 0.45*over); c = clamp((c - e*k)/(1.0 - k), 0.0, 1.0);\n"
  "      c = c*c*(3.0 - 2.0*c)*0.35 + 0.65*min(c*2.6, 1.0)*step(0.0, c);\n"
  "      if (c > 0.004) {\n"
  "        float sg = c*mix(42.0, 26.0, over), od = 0.0, l = 0.045; vec3 r = q; float ha = h; for (int k = 0; k < NLIT; k++) { r += uL*l; ha += uL.y*l/uCl.w; if (ha > 1.0) break; od += cloudBase(r, ha)*l; l *= 1.9; } od *= 26.0;\n"
  "        float pw = 1.0 - 0.60*exp(-od*2.2 - c*1.2)*smoothstep(0.80, -0.3, mu), hv = clamp(h, 0.0, 1.0), au = exp(-(cloudBase(q + up, h + up.y/uCl.w) + cloudBase(q + up*2.6, h + up.y*2.6/uCl.w))*1.7); /* jaśniejsze kłęby niż rowki między nimi */\n"
  "        vec3 li = uSunCol*(p0*exp(-od) + p1*0.55*exp(-od*0.36) + p2*0.55*exp(-od*0.10))*5.6*pw*(1.20 - 0.70*cr) + uAmbT*(0.12 + 0.88*au)*(0.35 + 0.65*hv)*(1.12 - 0.40*cr) + uAmbB*(1.0 - 0.75*hv)*(0.30 + 0.55*au);\n"
  "        float a = 1.0 - exp(-sg*ds*0.55); Lc += Tc*a*li; tw += Tc*a*t; dw += Tc*a; Tc *= 1.0 - a; }\n"
  "      t += ds*0.55; }\n"
  "    if (dw > 0.0) { float td = tw/dw, ap = exp(-td/mix(30.0, 11.0, clamp(uFogK + uRainK*0.6, 0.0, 1.0)))*smoothstep(85.0, 40.0, td); L = Lc*ap + (1.0 - Tc)*(1.0 - ap)*bg; T *= Tc; bg *= Tc; }\n"
  "  }\n"
  "  vec3 c = bg + L; float fg = clamp(uFogK*1.1 + uRainK*0.35, 0.0, 1.0)*exp(-hh*mix(7.0, 1.6, uFogK)); c = mix(c, hz, fg); T *= 1.0 - fg;\n"
  "  frag = vec4(min(c, vec3(40.0)), clamp(T, 0.0, 1.0)); }\n";

/* ---------------------------------------------------------------- to, co widać: mapa, tarcza słońca, księżyc z fazą, gwiazdy, błyskawice */
static const char *VS_SKY = /* na dalekiej płaszczyźnie: test głębi przepuszcza tylko puste piksele */
  "#version 330 core\n"
  "out vec2 vUV;\n"
  "void main(){ vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2); vUV = p; gl_Position = vec4(p*2.0-1.0, 1.0, 1.0); }\n";
static const char *FS_SKY =
  "#version 330 core\n"
  "in vec2 vUV; out vec4 frag; uniform mat4 uInvVP; uniform sampler2D uSkA, uSkB; uniform float uMix, uStars, uTime, uFlash, uDay, uPix, uRot; uniform vec3 uSun, uSunCol, uMoonDir, uMoonCol; uniform vec4 uBolt;\n"
  GLSL_SKYUV
  "float h2(vec2 p){ p = fract(p*vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y)*p.y); }\n"
  "float vn(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0 - 2.0*f); return mix(mix(h2(i), h2(i + vec2(1,0)), f.x), mix(h2(i + vec2(0,1)), h2(i + vec2(1,1)), f.x), f.y); }\n"
  "float fb(vec2 p){ return vn(p)*0.5 + vn(p*2.1 + 3.1)*0.28 + vn(p*4.3 + 7.7)*0.22; }\n"
  "vec3 stars(vec3 d){ float c = cos(uRot), s = sin(uRot); d = vec3(d.x, 0.743*d.y + 0.669*d.z, -0.669*d.y + 0.743*d.z); d = vec3(c*d.x - s*d.y, s*d.x + c*d.y, d.z); /* obrót wokół bieguna: 42° szerokości */\n"
  "  vec3 a = abs(d), o = vec3(0.0); vec2 q; float f; if (a.x > a.y && a.x > a.z) { q = d.yz/a.x; f = d.x > 0.0 ? 0.0 : 1.0; } else if (a.y > a.z) { q = d.xz/a.y; f = d.y > 0.0 ? 2.0 : 3.0; } else { q = d.xy/a.z; f = d.z > 0.0 ? 4.0 : 5.0; }\n"
  "  float mw = exp(-pow(dot(d, normalize(vec3(0.45, 0.62, -0.64)))*3.4, 2.0)); /* droga mleczna */\n"
  "  for (int k = 0; k < 2; k++) { float g = k == 0 ? 26.0 : 71.0; vec2 p = q*g + f*17.0, i = floor(p), r = fract(p); float h = h2(i + float(k)*31.0); if (h > (k == 0 ? 0.80 : 0.74 - 0.34*mw)) { vec2 c0 = vec2(h2(i + 3.3), h2(i + 9.7))*0.8 + 0.1; float e = length(r - c0)/g, b = pow(h2(i + 5.1), 12.0)*3.4 + 0.022, w = max(uPix*0.60, 0.0006);\n"
  "      vec3 tint = mix(vec3(1.0, 0.80, 0.62), vec3(0.72, 0.84, 1.0), h2(i + 12.9)); o += tint*b*exp(-e*e/(w*w))*min(1.0, 0.0011*0.0011/(w*w))*(0.82 + 0.18*sin(uTime*(3.0 + 5.0*h) + h*90.0)); } }\n"
  "  return o + vec3(0.62, 0.70, 0.95)*mw*(0.35 + 0.65*fb(q*7.0 + f*5.0))*0.012; }\n"
  "void main(){ vec4 a = uInvVP*vec4(vUV*2.0 - 1.0, 1.0, 1.0); vec3 d = normalize(a.xyz/a.w); vec2 uv = skyUV(d);\n"
  "  vec4 m = mix(textureLod(uSkA, uv, 0.0), textureLod(uSkB, uv, 0.0), uMix); vec3 c = m.rgb; float T = m.a, up = smoothstep(-0.004, 0.006, d.y);\n"
  "  if (d.y < 0.0) c *= 1.0 - 0.45*min(-d.y*4.0, 1.0);\n"
  "  if (T > 0.003 && up > 0.0) { float T2 = T*T; vec3 e = vec3(0.0);\n"
  "    float sa = length(cross(d, uSun)); if (dot(d, uSun) > 0.0 && sa < 0.12) { float r = sa/0.0068; if (r < 1.0) e += uSunCol*70.0*pow(1.0 - r*r*0.86, 0.35)*smoothstep(1.0, 0.90, r); e += uSunCol*(0.55*exp(-sa*95.0) + 0.16*exp(-sa*26.0)); } /* tarcza ciemniejsza na brzegu i poświata */\n"
  "    float md = dot(d, uMoonDir); bool disc = false; if (md > 0.999) { vec3 X = normalize(cross(vec3(0.0, 1.0, 0.0), uMoonDir)), Y = cross(uMoonDir, X); vec2 q = vec2(dot(d, X), dot(d, Y))/0.0150; float r = length(q);\n"
  "      if (r < 1.0) { disc = true; float z = sqrt(1.0 - r*r); vec3 n = X*q.x + Y*q.y - uMoonDir*z; float lit = smoothstep(-0.02, 0.22, dot(n, uSun)); vec2 s = q/(0.55 + 0.45*z); /* morza i kratery */\n"
  "        float sea = smoothstep(0.44, 0.62, fb(s*1.55 + 4.2)*0.72 + fb(s*3.7 + 1.3)*0.28), cr = fb(s*9.0 + 8.0), ray = smoothstep(0.30, 0.0, length(s - vec2(-0.12, -0.62))); float alb = mix(0.92, 0.50, sea)*(0.84 + 0.32*cr) + ray*0.16;\n"
  "        e += (uMoonCol*lit*alb + uMoonCol*0.010*alb)*smoothstep(1.0, 0.95, r); } }\n"
  "    if (md > 0.0) { float ma = length(cross(d, uMoonDir)); e += uMoonCol*(0.030*exp(-ma*38.0) + 0.010*exp(-ma*9.0)); }\n"
  "    if (uStars > 0.004 && !disc) e += stars(d)*uStars*smoothstep(0.02, 0.35, d.y)*1.5;\n"
  "    c += e*T2*up; }\n"
  "  if (uFlash > 0.003) { float n = fb(d.xz/(d.y + 0.25)*2.2 + uBolt.w*7.0), az = max(dot(normalize(d.xz + 1e-5), uBolt.xy), 0.0); c += vec3(0.62, 0.70, 1.0)*uFlash*(1.0 - T)*(0.10 + 0.55*n*n + 0.9*n*pow(az, 6.0)*exp(-max(d.y, 0.0)*2.2))*up;\n"
  "    if (uBolt.z > 0.0 && d.y > 0.0) { /* sama błyskawica: łamana z odnogami, od chmury do ziemi */ vec2 s = vec2(-uBolt.y, uBolt.x); float x = dot(d.xz, s)/max(dot(d.xz, uBolt.xy), 0.05), y = d.y/max(dot(d.xz, uBolt.xy), 0.05); if (dot(d.xz, uBolt.xy) > 0.0 && y < 0.55) { float b = 0.0;\n"
  "      for (int k = 0; k < 3; k++) { float fk = float(k), y0 = k == 0 ? 0.0 : 0.10 + 0.14*h2(vec2(uBolt.w, fk)), o = (vn(vec2(y*9.0, uBolt.w*3.0 + 1.0)) - 0.5)*0.22 + (vn(vec2(y*31.0, uBolt.w*5.0)) - 0.5)*0.070 + (vn(vec2(y*90.0, uBolt.w)) - 0.5)*0.020; if (k > 0) { if (y > y0 || y < y0 - 0.16) continue; o += (y0 - y)*(k == 1 ? 0.8 : -0.9)*(0.6 + vn(vec2(y*40.0, fk))); }\n"
  "        float e = abs(x - o), w = max(uPix*0.9, k == 0 ? 0.0016 : 0.0008); b += (exp(-e*e/(w*w))*9.0 + exp(-e*60.0)*0.35)*(k == 0 ? 1.0 : 0.45); } c += vec3(0.80, 0.86, 1.0)*b*uBolt.z*smoothstep(0.55, 0.40, y)*uFlash; } } }\n"
  "  frag = vec4(c, 0.0); }\n";

static M4 m4_inverse(M4 m); enum { SKN = 64 };
static struct {
  unsigned map, fbo, nz, tex[3]; int w, h, ready, solo, cur, tile, tx, ty, tier, frame, jit; float mix; REnv env; /* env = migawka, z której powstaje bieżąca mapa */
  float wx, wz, morph, last; uint8_t *vol; float sunK;
} SK;

/* powtarzalny szum: r = kłęby (Perlin ze szkieletem Worleya), g, b = Worley gęstszy i drobny, a = gładki Perlin */
static uint32_t sk_h(int x, int y, int z, int s) { uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663) ^ (uint32_t)(z * 83492791) ^ (uint32_t)(s * 2654435761u); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ h >> 16; }
static float sk_grad(uint32_t h, float x, float y, float z) { h &= 15; float u = h < 8 ? x : y, v = h < 4 ? y : h == 12 || h == 14 ? x : z; return (h & 1 ? -u : u) + (h & 2 ? -v : v); }
static float sk_perlin(float x, float y, float z, int P, int s) {
  int i = (int)x, j = (int)y, k = (int)z; float f[3] = {x - i, y - j, z - k}, e[3], o[2][2]; for (int n = 0; n < 3; n++) e[n] = f[n] * f[n] * f[n] * (f[n] * (f[n] * 6 - 15) + 10);
  for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { float q[2]; for (int c = 0; c < 2; c++) q[c] = sk_grad(sk_h((i + c) % P, (j + b) % P, (k + a) % P, s), f[0] - c, f[1] - b, f[2] - a); o[a][b] = q[0] + (q[1] - q[0]) * e[0]; }
  float u = o[0][0] + (o[0][1] - o[0][0]) * e[1], v = o[1][0] + (o[1][1] - o[1][0]) * e[1]; return u + (v - u) * e[2];
}
static float sk_worley(float x, float y, float z, int P, int s) { /* 1 w środku kłębu, 0 na styku */
  int i = (int)x, j = (int)y, k = (int)z; float m = 9;
  for (int c = -1; c < 2; c++) for (int b = -1; b < 2; b++) for (int a = -1; a < 2; a++) { uint32_t h = sk_h((i + a + P) % P, (j + b + P) % P, (k + c + P) % P, s); float dx = i + a + (h & 1023) / 1023.0f - x, dy = j + b + (h >> 10 & 1023) / 1023.0f - y, dz = k + c + (h >> 20 & 1023) / 1023.0f - z, d = dx * dx + dy * dy + dz * dz; if (d < m) m = d; }
  m = 1 - sqrtf(m); return m < 0 ? 0 : m;
}
static uint8_t sk_b(float v) { return (uint8_t)(v <= 0 ? 0 : v >= 1 ? 255 : v * 255 + 0.5f); }
static void sky_noise(void) {
  uint8_t *d = SK.vol = (uint8_t *)malloc(SKN * SKN * SKN * 4); if (!d) return;
  for (int z = 0; z < SKN; z++) for (int y = 0; y < SKN; y++) for (int x = 0; x < SKN; x++) {
    float u = (x + 0.5f) / SKN, v = (y + 0.5f) / SKN, w = (z + 0.5f) / SKN, p = 0, a = 1, t = 0; for (int o = 0, f = 4; o < 4; o++, f *= 2, a *= 0.55f) { p += sk_perlin(u * f, v * f, w * f, f, o + 1) * a; t += a; } p = 0.5f + p / t * 0.95f;
    float w1 = sk_worley(u * 4, v * 4, w * 4, 4, 11), w2 = sk_worley(u * 8, v * 8, w * 8, 8, 12), w3 = sk_worley(u * 16, v * 16, w * 16, 16, 13), wf = w1 * 0.62f + w2 * 0.26f + w3 * 0.12f, b = wf + (1 - wf) * (p - 0.15f) * 0.92f; /* Perlin podniesiony kłębami */
    uint8_t *q = d + ((z * SKN + y) * SKN + x) * 4; q[0] = sk_b((b - 0.30f) / 0.66f); q[1] = sk_b(w2 * 0.66f + w3 * 0.34f); q[2] = sk_b(w3); q[3] = sk_b((p - 0.5f) * 1.5f + 0.5f);
  }
}
static float sk_tex(float x, float y, float z, int c) { /* to samo próbkowanie co w shaderze: potrzebne do przesłaniania słońca chmurami */
  float f[3] = {(x - floorf(x)) * SKN - 0.5f, (y - floorf(y)) * SKN - 0.5f, (z - floorf(z)) * SKN - 0.5f}; int i[3]; for (int k = 0; k < 3; k++) { i[k] = (int)floorf(f[k]); f[k] -= i[k]; }
  float o = 0; for (int k = 0; k < 8; k++) o += SK.vol[((((i[2] + (k >> 2 & 1)) & (SKN - 1)) * SKN + ((i[1] + (k >> 1 & 1)) & (SKN - 1))) * SKN + ((i[0] + (k & 1)) & (SKN - 1))) * 4 + c] * ((k & 1 ? f[0] : 1 - f[0]) * (k & 2 ? f[1] : 1 - f[1]) * (k & 4 ? f[2] : 1 - f[2]));
  return o / 255;
}
static float sk_ss(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static void sk_layer(const REnv *e, float *cl) { /* pokrycie, wypiętrzenie, spód, grubość */
  float c = e->clouds; cl[0] = c < 0.02f ? 0 : 0.26f + 0.74f * powf(c, 1.15f); cl[1] = 0.25f + 0.25f * sk_ss(0.2f, 0.6f, c) * (1 - sk_ss(0.7f, 0.95f, c)) + 0.6f * e->storm; cl[2] = 1.25f - 0.45f * sk_ss(0.6f, 1, c) - 0.15f * e->storm; cl[3] = 1.5f + 0.4f * sk_ss(0.5f, 1, c) + 2.0f * e->storm;
}
static float sk_density(const float *cl, float x, float y, float z, float h) {
  float w = sk_tex(x * 0.021f + 0.3f, SK.morph * 0.02f, z * 0.021f, 3), cov = cl[0] + (w - 0.5f) * 0.70f * (1 - 0.55f * cl[0] * cl[0]); cov = cov < 0 ? 0 : cov > 1 ? 1 : cov; if (cov < 0.01f) return 0;
  float b = sk_tex(x * 0.175f, (y * 1.3f + SK.morph) * 0.175f, z * 0.175f, 0), q = cl[1] + cov * 0.5f - 0.15f + (w - 0.5f) * 0.7f; q = q < 0 ? 0 : q > 1 ? 1 : q; float tp = 0.34f + 0.58f * q, p = sk_ss(0, 0.13f, h) * (1 - sk_ss(tp * 0.45f, tp, h)), m = cl[0] * cl[0] * 0.25f * (h < 0.9f);
  float d = (b * (p + (1 - p) * m) - 1 + cov) / (cov > 0.05f ? cov : 0.05f); return d < 0 ? 0 : d > 1 ? 1 : d;
}
static void sky_init(void) {
  SK.fbo = 0; sky_noise(); SK.tier = -1;
  glGenTextures(1, &SK.nz); glActiveTexture(GL_TEXTURE0 + 15); glBindTexture(GL_TEXTURE_3D, SK.nz); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  static const uint8_t z[4] = {0, 0, 0, 0}; if (SK.vol) glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, SKN, SKN, SKN, 0, GL_RGBA, GL_UNSIGNED_BYTE, SK.vol); else glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 1, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, z);
  glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glActiveTexture(GL_TEXTURE0);
  glGenFramebuffers(1, &SK.fbo);
}
static void sky_targets(int tier) {
  static const short W[4] = {1024, 1536, 2048, 2048}, H[4] = {288, 384, 512, 512}; int hi = tier > 1 && g_cfg.msaa; SK.tier = tier; SK.w = W[tier]; SK.h = H[tier]; SK.tx = 8; SK.ty = tier ? 8 : 6; (void)hi;
  if (SK.tex[0]) { glDeleteTextures(3, SK.tex); glDeleteProgram(SK.map); uloc_forget(); }
  for (int i = 0; i < 3; i++) { SK.tex[i] = make_tex(SK.w, SK.h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glGenerateMipmap(GL_TEXTURE_2D); }
  char *fs = (char *)malloc(strlen(FS_SKYMAP) + 100); sprintf(fs, "#version 330 core\n#define NSTEP %d\n#define NLIT %d\n%s", tier ? 44 : 30, tier ? 5 : 4, FS_SKYMAP); SK.map = compile(VS_SKY, fs, "skymap"); free(fs); SK.ready = 0;
}
static void sky_wind(const REnv *e) { /* chmury płyną ok. 15–45 m/s (czas gry biegnie szybciej) i powoli zmieniają kształt */
  float dt = g_time - SK.last; SK.last = g_time; if (dt < 0 || dt > 5) dt = 0; float v = 0.012f + 0.034f * e->wind; SK.wx -= v * dt * 0.93f; SK.wz -= v * dt * 0.36f; SK.morph += dt * 0.0035f;
}
static void sky_cloud_uni(unsigned p, const REnv *e) { float cl[4]; sk_layer(e, cl); glUniform1i(uloc(p, "uNz"), 15); glUniform4fv(uloc(p, "uCl"), 1, cl); glUniform4f(uloc(p, "uClW"), SK.wx, SK.wz, SK.morph, 0); }
static void sky_tiles(int n) {
  const REnv *e = &SK.env; unsigned p = SK.map; int tot = SK.tx * SK.ty; glUseProgram(p); sky_cloud_uni(p, e);
  V3 s = v3norm(v3(e->trueSun[0], e->trueSun[1], e->trueSun[2])), l = v3norm(v3(e->sunDir[0], e->sunDir[1], e->sunDir[2])); if (s.y > -0.05f && e->skySun[0] > 0.2f) { l = s; if (l.y < 0.02f) l.y = 0.02f; }
  glUniform3f(uloc(p, "uSun"), s.x, s.y, s.z); glUniform3f(uloc(p, "uL"), l.x, l.y, l.z); glUniform3fv(uloc(p, "uSunCol"), 1, e->skySun); glUniform3fv(uloc(p, "uAmbT"), 1, e->cloudAmb); glUniform3fv(uloc(p, "uFar"), 1, e->fogCol); glUniform3fv(uloc(p, "uAmbB"), 1, e->cloudLow); glUniform3fv(uloc(p, "uNTop"), 1, e->nightTop); glUniform3fv(uloc(p, "uNHor"), 1, e->nightHor);
  float gl[3] = {e->skyGlow[0], e->skyGlow[1], e->skyGlow[2]}; glUniform3fv(uloc(p, "uGlow"), 1, gl); glUniform1f(uloc(p, "uHaze"), e->haze > 0 ? e->haze : 1.6f); glUniform1f(uloc(p, "uRainK"), fmaxf(e->rain, e->snowfall)); glUniform1f(uloc(p, "uFogK"), e->mist); glUniform1f(uloc(p, "uJit"), SK.jit * 0.618f);
  glBindFramebuffer(GL_FRAMEBUFFER, SK.fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, SK.tex[SK.cur], 0);
  glViewport(0, 0, SK.w, SK.h); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glEnable(GL_SCISSOR_TEST); glBindVertexArray(R.emptyVao);
  for (; n > 0 && SK.tile < tot; n--, SK.tile++) { int k = SK.tile * 29 % tot, x = k % SK.tx, y = k / SK.tx, w = SK.w / SK.tx, h = SK.h / SK.ty; glScissor(x * w, y * h, w, y == SK.ty - 1 ? SK.h - y * h : h); glDrawArrays(GL_TRIANGLES, 0, 3); }
  glDisable(GL_SCISSOR_TEST); glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST);
  if (SK.tile >= tot) { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, SK.tex[SK.cur]); glGenerateMipmap(GL_TEXTURE_2D); }
}
/* numery tekstur: cur = powstaje, cur+1 = starsza gotowa, cur+2 = nowsza gotowa */
static void sky_update(REnv *e) {
  if (e->interior || !SK.nz) return;
  if (SK.frame == (int)R.frameNo) return; SK.frame = (int)R.frameNo;
  if (g_cfg.tier < 1 && SK.vol) { /* bez cieni chmur w shaderze przygasa całe słońce, gdy nad kamerą płynie chmura */
    float cl[4], q = 0, my = e->sunDir[1] > 0.12f ? e->sunDir[1] : 0.12f; sk_layer(e, cl); for (int i = 0; i < 2; i++) { float h = i ? 0.55f : 0.25f, y = cl[2] + cl[3] * h; q += sk_density(cl, R.eye.x * 0.0019f + SK.wx + e->sunDir[0] / my * y, y, R.eye.z * 0.0019f + SK.wz + e->sunDir[2] / my * y, h); }
    float k = 1 - 0.85f * (1 - expf(-4 * q)) * (1 - sk_ss(0.70f, 0.95f, e->clouds)) * fminf(1, e->clouds * 8); for (int i = 0; i < 3; i++) e->sunCol[i] *= k;
  }
  int tier = g_cfg.tier < 0 ? 0 : g_cfg.tier > 2 ? 2 : g_cfg.tier, tot; sky_wind(e); if (tier != SK.tier) sky_targets(tier); tot = SK.tx * SK.ty;
  float jump = fabsf(e->clouds - SK.env.clouds) + fabsf(e->storm - SK.env.storm) + fabsf(e->trueSun[0] - SK.env.trueSun[0]) + fabsf(e->trueSun[1] - SK.env.trueSun[1]) + fabsf(e->trueSun[2] - SK.env.trueSun[2]) + fabsf(e->mist - SK.env.mist);
  if (!SK.ready || jump > 0.16f) { /* pierwsza klatka albo skok w czasie: cała mapa naraz */
    SK.env = *e; SK.tile = 0; SK.jit = 0; sky_tiles(tot); SK.cur = (SK.cur + 1) % 3; SK.tile = 0; SK.jit = 1; SK.mix = 1; SK.ready = SK.solo = 1; return; /* gotowa jest pod numerem cur+2, a starszej jeszcze nie ma */
  }
  if (SK.tile == 0) SK.env = *e;
  sky_tiles(1); SK.mix = SK.solo ? 1 : (float)SK.tile / tot;
  if (SK.tile >= tot) { SK.cur = (SK.cur + 1) % 3; SK.tile = 0; SK.jit++; SK.mix = SK.solo = 0; }
}
static void sky_env(REnv *e) { /* gra bez kx_weather: proste wartości z tego, co podała */
  if (e->interior || fabsf(e->trueSun[0]) + fabsf(e->trueSun[1]) + fabsf(e->trueSun[2]) > 0.01f) return;
  int day = e->stars < 0.5f && e->sunCol[0] > 0.25f; memcpy(e->trueSun, e->sunDir, sizeof e->trueSun); memcpy(e->moonDir, e->sunDir, sizeof e->moonDir); if (day) for (int k = 0; k < 3; k++) e->moonDir[k] = -e->moonDir[k]; else e->trueSun[1] = -fabsf(e->trueSun[1]);
  for (int k = 0; k < 3; k++) { e->skySun[k] = e->sunCol[k]; e->sunDisc[k] = day ? e->sunCol[k] : 0; e->cloudAmb[k] = 0.4f * (e->skyTop[k] + e->skyHorizon[k]); e->cloudLow[k] = 0.45f * e->skyHorizon[k]; e->nightTop[k] = day ? 0 : e->skyTop[k]; e->nightHor[k] = day ? 0 : e->skyHorizon[k]; }
  e->haze = 1.6f;
}
static void sky_bind(unsigned p) { /* mapa nieba dla odbić i mgły (jednostka 14), szum chmur (15) */
  int on = SK.ready && !R.env.interior; glUniform1i(uloc(p, "uSkyT"), 14); glUniform1f(uloc(p, "uSkyK"), on ? 1.0f : 0.0f);
  if (on) { glActiveTexture(GL_TEXTURE0 + 14); glBindTexture(GL_TEXTURE_2D, SK.tex[(SK.cur + 2) % 3]); glActiveTexture(GL_TEXTURE0); }
}
static void sky_draw(void) {
  if (skyDone) return;
  skyDone = 1; if (!SK.ready) return;
  const REnv *e = &R.env; unsigned p = R.sky; V3 s = v3norm(v3(e->trueSun[0], e->trueSun[1], e->trueSun[2])), m = v3norm(v3(e->moonDir[0], e->moonDir[1], e->moonDir[2]));
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE); glUseProgram(p);
  M4 vr = g_view; vr.m[12] = vr.m[13] = vr.m[14] = 0; vr = m4_inverse(m4_mul(g_proj, vr)); /* sam obrót: z położeniem kamery w środku kierunki wykrzywiały się tym bardziej, im dalej od początku mapy */
  glUniformMatrix4fv(uloc(p, "uInvVP"), 1, GL_FALSE, vr.m); glUniform1i(uloc(p, "uSkA"), 14); glUniform1i(uloc(p, "uSkB"), 13); glUniform1f(uloc(p, "uMix"), SK.mix);
  glActiveTexture(GL_TEXTURE0 + 13); glBindTexture(GL_TEXTURE_2D, SK.tex[(SK.cur + 2) % 3]); glActiveTexture(GL_TEXTURE0 + 14); glBindTexture(GL_TEXTURE_2D, SK.tex[SK.mix >= 1 ? (SK.cur + 2) % 3 : (SK.cur + 1) % 3]);
  glUniform1f(uloc(p, "uStars"), e->stars); glUniform1f(uloc(p, "uTime"), g_time); glUniform1f(uloc(p, "uFlash"), e->flash); glUniform1f(uloc(p, "uPix"), 2.0f / (g_proj.m[5] * R.rh)); glUniform1f(uloc(p, "uRot"), e->starRot);
  glUniform3f(uloc(p, "uSun"), s.x, s.y, s.z); glUniform3f(uloc(p, "uMoonDir"), m.x, m.y, m.z); glUniform3f(uloc(p, "uMoonCol"), e->moon * 2.5f, e->moon * 2.35f, e->moon * 2.05f); glUniform3fv(uloc(p, "uSunCol"), 1, e->sunDisc); glUniform4fv(uloc(p, "uBolt"), 1, e->bolt);
  glBindVertexArray(R.emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3);
  glActiveTexture(GL_TEXTURE0 + 14); glBindTexture(GL_TEXTURE_2D, SK.tex[(SK.cur + 2) % 3]); glActiveTexture(GL_TEXTURE0);
  glDepthMask(GL_TRUE); gmark(GM_SKY); glEnable(GL_CULL_FACE); glUseProgram(R.world);
}
#endif
