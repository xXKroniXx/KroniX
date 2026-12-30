/* KroniX Engine — rysowanie wody (część render.c, dołączana tylko tam; opis modułu w kx_water.h).
 *
 * Jedna siatka w kształcie wachlarza leży przed kamerą: gęsta blisko, rzadka przy horyzoncie. Wierzchołki unoszą się na falach,
 * a piksele dostają z mapy akwenu głębokość, brzeg i nurt. Woda rysuje się po całej scenie i czyta jej kopię: stąd załamanie,
 * mętność zależna od głębokości, miękka linia brzegu, piana przy wszystkim, co stoi w wodzie, i odbicia tego, co widać na ekranie.
 * Najniższy poziom grafiki (i lusterko) obywa się bez kopii: głębokość bierze z mapy. */

#define WA_NA 128
#define WA_NR 160
#define WA_NIDX (WA_NA * WA_NR * 21 / 16) /* pełna siatka, co drugi i co czwarty punkt */

#define GLSL_WAVE \
  "uniform vec4 uWv[6], uSf, uWmA; uniform sampler2DArray uWm; /* A: początek mapy, 1/bok */\n" \
  "vec4 wmap(vec2 p, float l){ return textureLod(uWm, vec3((p - uWmA.xy)*uWmA.zw, l), 0.0); }\n" \
  "float softD(vec2 p){ return wmap(p, 1.0).z*10.0 - 2.0; }\n" \
  "float surfPh(vec2 p, float sf){ return uSf.x*sf + uSf.y + 1.25*sin(p.x*0.23 + p.y*0.31) + 0.8*sin(p.y*0.71 - p.x*0.13); }\n" \
  "float surfE(float sf, float sea){ return sf > 7.5 ? 0.0 : (1.0 - max(0.0, sf - 1.5)/6.0)*uSf.z*(sea > 0.5 ? 1.0 : 0.10); }\n" \
  "/* wysokość i pochodne fali; fp = odstęp próbek: krótsze fale znikają, zanim zaczną migotać (to samo liczy kxwa_h) */\n" \
  "vec3 waves(vec2 p, float op, float fp){ vec3 o = vec3(0.0); for (int i = 0; i < 6; i++) { vec4 w = uWv[i]; float f = 1.0 - smoothstep(0.7, 2.2, fp*length(w.xy)); if (f <= 0.0) break; float t = dot(w.xy, p) + w.z, c = cos(t), a = w.w*op*f; o.x += a*(c + 0.18*(2.0*c*c - 1.0)); o.yz -= a*sin(t)*(1.0 + 0.72*c)*w.xy; } return o; }\n"

static const char *VS_WATER =
  "#version 330 core\n"
  "layout(location=0) in vec2 aQ; uniform sampler2D uWl; uniform vec2 uWlR; uniform mat4 uVP; uniform vec4 uClip, uGrid; uniform vec3 uCam;\n"
  GLSL_WAVE
  "vec3 vPos; out vec3 vRel;\n"
  "void main(){ float a = uGrid.x + aQ.x*uGrid.y, r = uGrid.z*exp(uGrid.w*aQ.y); vec2 p = uCam.xz + r*vec2(sin(a), cos(a)); vec4 A = wmap(p, 0.0), B = wmap(p, 1.0);\n"
  "  float fp = r*max(uGrid.w/160.0, uGrid.y/64.0), sf = B.z*10.0 - 2.0, h = waves(p, A.z, fp).x, e = surfE(sf, B.w); if (e > 0.0) { float c = 0.5 + 0.5*cos(surfPh(p, sf)); h += e*(c*c*1.7 - 0.55); }\n"
  "  vPos = vec3(p.x, uWlR.x + uWlR.y*textureLod(uWl, (p - uWmA.xy)*uWmA.zw, 0.0).r + h, p.y); vRel = vPos - uCam; gl_Position = uVP*vec4(vRel, 1.0); gl_ClipDistance[0] = dot(uClip, vec4(vPos, 1.0)); }\n";

/* dopisywane za wspólną częścią FS_WORLD (światła, cienie, niebo, szum) */
static const char *FS_WATER =
  GLSL_WAVE
  "uniform sampler2D uWr, uSc, uSd; uniform mat4 uView, uProj; uniform vec4 uWa[2], uRing[12], uBo[12]; uniform vec2 uRes; uniform vec4 uWd; uniform int uNB, uND; uniform vec4 uDry[16]; uniform float uCopy; /* Wd: kierunek i siła wiatru */\n"
  "float linz(vec2 uv){ return -uProj[3][2]/(textureLod(uSd, uv, 0.0).r*2.0 - 1.0 + uProj[2][2]); }\n"
  "/* zmarszczki niesione prądem: dwie przeplatane fazy, więc wzór się nie rozciąga */\n"
  "vec2 rip(vec2 p, vec2 v, float s){ float t = uTime*0.42, a = fract(t), b = fract(t + 0.5); vec2 x = texture(uWr, (p - v*a*2.4)*s).rg*2.0 - 1.0, y = texture(uWr, (p - v*b*2.4)*s + 0.37).rg*2.0 - 1.0; return mix(y, x, 1.0 - abs(2.0*a - 1.0)); }\n"
  "/* odbicie bez trafienia na ekranie: niebo, a nisko nad rzeką zabudowa brzegu */\n"
  "vec3 wenv(vec3 R, float sea, float lee){ float y = max(R.y, 0.0), c = mix(0.30, 0.015, sea)*lee; vec3 s = skyc(vec3(R.x, y, R.z)); return mix(uAmbGround*0.26 + uAmbSky*0.12, s, smoothstep(c*0.35, c*1.1 + 0.01, y)); }\n"
  "vec4 trace(vec3 P, vec3 R){\n"
  "#if TIER > 1\n  const int NS = 22; const float G = 1.19;\n#else\n  const int NS = 13; const float G = 1.34;\n#endif\n"
  "  vec3 q = (uView*vec4(P, 1.0)).xyz, r = mat3(uView)*R; float st = 0.12 - q.z*0.020; vec2 uv;\n"
  "  for (int i = 0; i < NS; i++) { vec3 b = q + r*st; vec4 c = uProj*vec4(b, 1.0); uv = c.xy/c.w*0.5 + 0.5; if (b.z > -0.05 || any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break; float z = linz(uv);\n"
  "    if (b.z < z && z - b.z < 0.35 + st*1.5) { vec3 a = q; for (int k = 0; k < 4; k++) { vec3 m = (a + b)*0.5; vec4 d = uProj*vec4(m, 1.0); if (m.z < linz(d.xy/d.w*0.5 + 0.5)) b = m; else a = m; }\n"
  "      c = uProj*vec4(b, 1.0); uv = c.xy/c.w*0.5 + 0.5; vec2 e = smoothstep(vec2(0.0), vec2(0.10), uv)*smoothstep(vec2(0.0), vec2(0.06), 1.0 - uv); return vec4(min(textureLod(uSc, uv, 0.0).rgb, vec3(24.0)), e.x*e.y); }\n"
  "    q = b; st *= G; }\n"
  "  vec4 c = uProj*vec4(q + r*st*4.0, 1.0); if (c.w > 1e-3) { uv = c.xy/c.w*0.5 + 0.5; if (all(greaterThan(uv, vec2(0.0))) && all(lessThan(uv, vec2(1.0))) && linz(uv) < q.z) { vec2 e = smoothstep(vec2(0.0), vec2(0.10), uv)*smoothstep(vec2(0.0), vec2(0.10), 1.0 - uv); return vec4(min(textureLod(uSc, uv, 0.0).rgb, vec3(4.0)), e.x*e.y); } } /* dalej niż sięga promień: dalekie domy i prawdziwe chmury */\n"
  "  return vec4(0.0); }\n"
  "void main(){ vPos = vRel + uCam;\n"
  "  vec2 p = vPos.xz; vec4 A = wmap(p, 0.0), B = wmap(p, 1.0); float sd = A.x*10.0 - 2.0, op = A.z, dep = A.w*4.0, sf = B.z*10.0 - 2.0, sea = B.w; if (sd < -0.75 && sf > 9.0 || sd < -1.9) discard;\n"
  "  for (int i = 0; i < uND; i++) { vec3 d = vPos - uDry[i*4].xyz; if (abs(dot(d, uDry[i*4 + 1].xyz)) < 1.0 && abs(dot(d, uDry[i*4 + 2].xyz)) < 1.0 && abs(dot(d, uDry[i*4 + 3].xyz)) < 1.0) discard; } /* suche wnętrze auta */\n"
  "  vec3 V = uCam - vPos; float dist = length(V); V /= max(dist, 1e-4); bool under = V.y < 0.0;\n"
  "  float fp = max(length(dFdx(p)), length(dFdy(p))), wk = uWd.z, near = 1.0 - smoothstep(10.0, 34.0, dist);\n"
  "  vec3 w = waves(p, op, fp); vec2 g = w.yz, fl = (B.xy*4.0 - 2.0)*0.42; float foam = 0.0, paw = 0.55 + 0.9*vnoise(p*0.085 + uTime*0.05*uWd.xy);\n"
  "  /* przybój */\n"
  "  float se = surfE(sf, sea), crest = 0.0; if (se > 0.0) { float ph = surfPh(p, sf), c = 0.5 + 0.5*cos(ph); vec2 e = vec2(0.5, 0.0); vec2 gs = vec2(softD(p + e) - softD(p - e), softD(p + e.yx) - softD(p - e.yx)); g += gs*(-1.7*se*c*sin(ph)*uSf.x)*(1.0 - smoothstep(0.7, 2.2, fp*uSf.x));\n"
  "    crest = max(smoothstep(0.80, 0.98, c), 0.75*exp(-mod(ph, 6.2831853)*0.75))*smoothstep(3.6, 0.3, sf + vnoise(p*0.6)*1.2)*smoothstep(0.03, 0.10, se); }\n"
  "  /* zmarszczki: kilka skal, z nurtem i wiatrem; płaty gładszej wody jak od podmuchów */\n"
  "  float am = (0.055 + 0.17*wk + 0.05*sea)*paw*(1.0 - 0.35*exp(-max(sd, 0.0)*0.8)); vec2 wv = uWd.xy*(0.10 + 0.35*wk); mat2 rt = mat2(0.80, 0.60, -0.60, 0.80);\n"
  "  g += rip(p, fl + wv, 0.16)*am*0.9;\n"
  "#if TIER > 0\n  g += rip(rt*p, rt*(fl*1.2 + wv*0.7), 0.47)*rt*am*0.9;\n#endif\n"
  "#if TIER > 1\n  g += rip(p*rt, (fl + wv*1.3)*rt, 1.35)*am*0.55*near; if (dist < 9.0) g += rip(rt*p, rt*(fl + wv*1.6), 4.1)*rt*(am*0.42 + 0.012)*(1.0 - smoothstep(3.0, 9.0, dist));\n#endif\n"
  "#if TIER > 0\n"
  "  if (uRain > 0.01 && dist < 30.0) g += drops(p*3.4)*0.30*uRain*(1.0 - smoothstep(12.0, 30.0, dist));\n"
  "  for (int i = 0; i < 12; i++) { vec4 r = uRing[i]; if (r.w <= 0.0) continue; vec2 d = p - r.xy; float l = length(d), f = l - r.z*1.15 - 0.05, q = 1.0 + r.z*1.4; if (abs(f) > 0.9*q) continue; g += d/max(l, 0.05)*sin(f*17.0/q)*exp(-f*f*9.0/(q*q))*r.w*exp(-r.z*1.0)*0.55; foam += min(r.w, 1.0)*smoothstep(0.55, 0.0, l - r.w*0.22 - r.z*0.25)*exp(-r.z*1.3)*(0.22 + 0.62*vnoise(p*2.6 + r.xy)); }\n"
  "#endif\n"
  "  /* łodzie: spieniony kilwater i odkosy pod kątem 19 stopni */\n"
  "  for (int i = 0; i < uNB; i++) { vec4 b = uBo[i*2], q = uBo[i*2 + 1]; vec2 d = p - b.xy; float a = -dot(d, b.zw), l = dot(d, vec2(-b.w, b.z)), al = abs(l); if (a < -q.y || a > 34.0 || al > 14.0) continue;\n"
  "    float sp = min(q.x/3.0, 1.2), s = a + q.y*0.45, m = al - max(s, 0.0)*0.345 - q.z*0.35, wd = 0.22 + max(s, 0.0)*0.05, f = exp(-m*m/(wd*wd))*exp(-max(s, 0.0)*0.075)*sp*step(0.0, s);\n"
  "    vec2 nl = vec2(-b.w, b.z)*sign(l), dr = normalize(nl*0.94 + b.zw*0.34); g += dr*f*(0.30*sin((al*2.2 + s*0.9)*4.0) + 0.10); foam += f*smoothstep(4.0, 0.0, s)*0.8;\n"
  "    float t = a - q.y*0.42, wk2 = q.z*(0.45 + max(t, 0.0)*0.045); if (t > 0.0) foam += smoothstep(wk2, wk2*0.35, al)*exp(-t*0.16)*sp*0.95; }\n"
  "  float slope2 = dot(g, g), lim = 0.55; if (slope2 > lim*lim) g *= lim/sqrt(slope2);\n"
  "  vec3 N = normalize(vec3(-g.x, 1.0, -g.y)); if (dot(N, V) < 0.02 && !under) N = normalize(N + V*(0.03 - dot(N, V)));\n"
  "  float s2 = am*am*0.55*smoothstep(0.02, 0.55, fp) + op*op*wk*0.012*smoothstep(0.3, 3.0, fp) + 0.00012, sg = sqrt(s2), nv = max(dot(N, V), 0.02), a = clamp(sg*1.35, 0.022, 0.42);\n"
  "  vec4 K = mix(uWa[0], uWa[1], sea); \n"
  "  float sh = sunShadow(vPos, vec3(0.0, 1.0, 0.0)), nd = max(dot(N, uSunDir), 0.0); vec3 light = uAmbSky*0.75 + uSunCol*sh*(0.12 + 0.55*max(uSunDir.y, 0.0)), sc = K.rgb*light;\n"
  "  sc += K.rgb*uSunCol*sh*vec3(0.7, 1.2, 1.0)*clamp(w.x/max(op, 0.05)*0.9 + 0.1, 0.0, 0.6)*pow(max(dot(-V, uSunDir), 0.0), 3.0); /* słońce prześwituje przez grzbiet */\n"
  "  vec3 sig = K.a*mix(vec3(0.95, 0.90, 1.35), vec3(1.75, 0.80, 0.85), sea);\n"
  "  if (under) { /* od spodu: jasne okno nieba, dalej całkowite odbicie */ float c = -V.y + dot(g, V.xz)*0.8; vec3 o = mix(sc*1.3, skyc(vec3(0.0, 1.0, 0.0))*0.55 + sc, smoothstep(0.58, 0.80, c)); vec3 T = exp(-sig*dist); frag = vec4(o*T + sc*1.1*(1.0 - T), uCopy > 0.5 ? 0.0 : 1.0); return; }\n"
  "  float F = 0.02 + 0.98*pow(1.0 - nv, 5.0*exp(-2.69*sg))/(1.0 + 22.7*pow(sg, 1.5));\n"
  "  float th = dep/max(V.y, 0.12); vec3 bed = vec3(0.0); float vis = 1.0;\n"
  "#if TIER > 0\n"
  "  vec2 suv = gl_FragCoord.xy/uRes; float zw = dot(vPos - uCam, vec3(uView[0][2], uView[1][2], uView[2][2]));\n"
  "  if (uCopy > 0.5) { float zs = linz(suv); th = max((zw - zs)/max(-zw, 0.05)*dist, 0.0); vec2 o = (mat3(uView)*vec3(g.x, 0.0, g.y)).xy*vec2(uRes.y/uRes.x, 1.0)*min(th, 0.8)*0.16/max(1.0 + dist*0.12, 1.0), ru = clamp(suv - o, vec2(0.001), vec2(0.999)); float zr = linz(ru);\n"
  "    vis = smoothstep(0.0, 0.05, th); if (zr < zw) { bed = min(textureLod(uSc, ru, 0.0).rgb, vec3(24.0)); th = (zw - zr)/max(-zw, 0.05)*dist; } else bed = min(textureLod(uSc, suv, 0.0).rgb, vec3(24.0));\n"
  "    vec3 bp = vPos - V*th; float bd = vPos.y - bp.y; if (bd < 1.2 && th < 6.0) { vec2 cq = bp.xz + uSunDir.xz*bd; float cc = min(texture(uWr, cq*0.33 + uTime*vec2(0.021, 0.013)).a, texture(uWr, cq*0.41 - uTime*vec2(0.017, 0.024)).a); bed *= 1.0 + min(uSunCol*sh*0.5, vec3(1.1))*(cc*2.4 - 0.45)*smoothstep(0.02, 0.25, bd); } /* siatka światła na dnie */\n"
  "  }\n"
  "#endif\n"
  "  vec3 T = exp(-sig*th); if (uCopy < 0.5) T *= smoothstep(1.0, 0.25, dep); /* głębiej dna już nie ma */ vec3 body = bed*T + sc*(1.0 - T);\n"
  "  /* odbicie: ekran, a gdzie go brakuje — niebo i brzeg; średnie nachylenie drobnych fal podnosi promień */\n"
  "  vec3 Nr = normalize(vec3(-g.x*0.8, 1.0, -g.y*0.8)), R = reflect(-V, Nr); R.y = abs(R.y) + sg*0.9; R = normalize(R); float lee = clamp(1.4 - sd*0.05, 0.25, 1.0); vec3 ref = wenv(R, sea, lee);\n"
  "#if TIER > 0\n  if (uCopy > 0.5 && F > 0.03 && sg < 0.29) { vec4 h = trace(vPos + vec3(0.0, 0.02, 0.0), normalize(reflect(-V, normalize(vec3(-g.x*0.5, 1.0, -g.y*0.5))) + vec3(0.0, 0.01, 0.0))); ref = mix(ref, h.rgb, h.a*(1.0 - smoothstep(0.10, 0.30, sg))); }\n#endif\n"
  "  vec3 col = mix(body, ref, F), F0 = vec3(0.02), fd = uAmbSky*0.85 + uAmbGround*0.15 + uSunCol*sh*(0.25 + 0.75*nd)*step(0.0, uSunDir.y)*0.8;\n"
  "  if (uSunDir.y > 0.0) col += uSunCol*sh*spec(N, V, uSunDir, nd, nv, a, F0);\n"
  "  for (int i = 0; i < 16; i++) { if (i >= uNL) break; vec3 L = uLPos[i].xyz - vPos; float d = length(L), r = uLPos[i].w*1.6; if (d >= r) continue; L /= d; float at = 1.0 - d/r; at *= at; at /= 1.0 + d*d*0.05; if (uLCol[i].w < 0.999) at *= smoothstep(uLCol[i].w, mix(uLCol[i].w, 1.0, 0.45), dot(-L, uLDir[i].xyz)); float ln = max(dot(N, L), 0.0);\n"
  "    if (ln > 0.0) col += uLCol[i].rgb*at*(spec(N, V, L, ln, nv, max(a, 0.05), F0) + K.rgb*0.35); fd += uLCol[i].rgb*at*(0.3 + 0.7*ln)*0.8; }\n"
  "  if (uLmR.w > 0.5) for (int b = 0; b < 2; b++) { uvec4 q = lampCell(vPos, b); if (q.x == 0u) break; for (int j = 0; j < 4; j++) { if (q[j] == 0u) break; vec4 lP, lC, lD; lampAt(q[j], lP, lC, lD); vec3 L = lP.xyz - vPos; float d = length(L); if (d >= lP.w) continue; L /= d;\n"
  "    float ln = max(dot(N, L), 0.0); vec3 e = lC.rgb*lampFall(lP, lC, lD, L, d); if (ln > 0.0) col += e*(spec(N, V, L, ln, nv, max(a, 0.05), F0) + K.rgb*0.35); fd += e*(0.3 + 0.7*ln)*0.8; } }\n"
  "  /* piana: przybój, styk z tym, co stoi w wodzie, grzywy przy wietrze, kilwatery */\n"
  "  float cw = w.x/max(op*(0.34 + 0.5*wk), 0.02), cap = sea*smoothstep(0.42, 1.0, wk)*smoothstep(0.55, 1.05, cw + (vnoise(p*0.35 + 3.0) - 0.5)*0.9); foam = max(foam, max(crest, cap*0.85));\n"
  "#if TIER > 0\n  if (uCopy > 0.5) { float ct = 0.10 + 0.10*sin(uTime*1.1 + p.x*1.7 + p.y*1.3)*op + 0.05*wk; foam = max(foam, smoothstep(ct + 0.10, 0.0, th*max(V.y, 0.15))*(0.08 + 0.34*smoothstep(0.12, 0.45, op) + 0.4*sea)*(sd > 0.0 || sf < 9.0 ? 1.0 : 0.0)*smoothstep(0.55, 1.8, dist)); }\n#endif\n"
  "  if (uCopy < 0.5 && sf < 9.0) foam = max(foam, smoothstep(0.16, 0.02, dep)*(0.15 + 0.60*smoothstep(0.12, 0.45, op)));\n"
  "  if (foam > 0.01) { float f1 = texture(uWr, p*0.55 + g*0.10 + uTime*0.02*uWd.xy).b, f2 = texture(uWr, p*rt*0.19 - uTime*0.012*uWd.xy).b, f = mix(f1, f2, 0.4); f = mix(f, 0.5, smoothstep(0.15, 1.2, fp)); foam = clamp(foam, 0.0, 1.0); float k = smoothstep(1.0 - foam*0.95, 1.30 - foam*0.80, f + 0.12)*(0.35 + 0.65*foam); col = mix(col, vec3(0.74, 0.77, 0.75)*fd, k*0.92); }\n"
  "  float fogF = 1.0 - exp(-pow(dist*uFogDens, 1.4)); vec3 fogc = uSkyK > 0.5 ? mix(uFogCol, skyl(vec3(-V.x, 0.035 + 0.5*max(-V.y, 0.0), -V.z), 4.0), 0.80) : uFogCol + uSunCol*uOut*0.16*pow(max(dot(-V, uSunDir), 0.0), 6.0);\n"
  "  if (any(isnan(col))) col = sc;\n"
  "  col = min(col, vec3(256.0));\n"
  "  if (uCopy > 0.5) { col = mix(col, fogc, fogF); if (vis < 1.0) col = mix(bed, col, vis); frag = vec4(col, 0.0); }\n"
  "  else { float al = 1.0 - (1.0 - F)*dot(T, vec3(0.333)); al = mix(al, 1.0, fogF); frag = vec4(mix(col, fogc, fogF)*1.0, al); }\n"
  "}\n";

/* kamera pod wodą: mgła o barwie wody na całym kadrze; prostokąt suchy (kabina) nie jest zamglony, a linia wody może przecinać obraz */
static const char *VS_UNDER = "#version 330 core\nout vec2 vUV; void main(){ vUV = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0); gl_Position = vec4(vUV*2.0 - 1.0, 0.0, 1.0); }\n";
static const char *FS_UNDER =
  "#version 330 core\n"
  "in vec2 vUV; out vec4 frag; uniform sampler2D uSc, uSd; uniform mat4 uView, uProj; uniform vec3 uCam, uLv, uLit; uniform vec4 uK, uDry[16]; uniform int uND; uniform float uCopy, uTime, uSea;\n"
  "void main(){ vec3 v = vec3((vUV*2.0 - 1.0 + vec2(uProj[2][0], uProj[2][1]))/vec2(uProj[0][0], uProj[1][1]), -1.0), d = transpose(mat3(uView))*v;\n"
  "  float l = length(d), t0 = 0.0; d /= l;\n"
  "  for (int i = 0; i < uND; i++) { vec3 o = uCam - uDry[i*4].xyz; vec3 a = vec3(dot(o, uDry[i*4 + 1].xyz), dot(o, uDry[i*4 + 2].xyz), dot(o, uDry[i*4 + 3].xyz)), b = vec3(dot(d, uDry[i*4 + 1].xyz), dot(d, uDry[i*4 + 2].xyz), dot(d, uDry[i*4 + 3].xyz)); if (any(greaterThan(abs(a), vec3(1.0)))) continue; vec3 e = (sign(b) - a)/(b + sign(b)*1e-5 + 1e-9); t0 = max(t0, min(e.x, min(e.y, e.z))); }\n"
  "  vec3 n = uCam + d*max(t0, uProj[3][2]/(uProj[2][2] - 1.0)*l); if (n.y > uLv.x + dot(uLv.yz, n.xz - uCam.xz)) discard; /* z kabiny liczy się to, gdzie wzrok z niej wychodzi */\n"
  "  vec3 sc = uK.rgb*uLit*1.1*(1.0 + 0.55*d.y); if (uCopy < 0.5) { float a = uCopy < -0.5 ? 0.96 : t0 > 0.0 ? 0.5 : 0.85; frag = vec4(sc*a, a); return; }\n"
  "  vec2 w = t0 > 0.0 ? vec2(0.0) : vec2(sin(vUV.y*17.0 + uTime*2.1), cos(vUV.x*13.0 + uTime*1.7))*0.0035, uv = clamp(vUV + w, vec2(0.001), vec2(0.999));\n"
  "  float t = uProj[3][2]/(textureLod(uSd, uv, 0.0).r*2.0 - 1.0 + uProj[2][2])*l - t0; if (t <= 0.0) discard;\n"
  "  vec3 T = exp(-uK.a*mix(vec3(0.95, 0.90, 1.35), vec3(1.75, 0.80, 0.85), uSea)*t); frag = vec4(min(textureLod(uSc, uv, 0.0).rgb, vec3(24.0))*T + sc*(1.0 - T), 0.0); }\n";
static int wa_dive(void) { /* oczy pod lustrem albo w kabinie, która w nim tkwi */
  V3 c = g_camPos; if (kxwa_sd(c.x, c.z) < -0.2f) return 0;
  float h = kxwa_h(c.x, c.z); if (c.y < h + 0.12f) return 1;
  if (c.y < h + 1.2f) for (int i = 0; i < R.waNd; i++) { float (*d)[4] = &R.waDry[i * 4]; int in = 1; for (int k = 1; k < 4; k++) if (fabsf((c.x - d[0][0]) * d[k][0] + (c.y - d[0][1]) * d[k][1] + (c.z - d[0][2]) * d[k][2]) > 1) in = 0; if (in) return 1; }
  return 0;
}
static void wa_under(const KxWater *w, int copy) {
  V3 c = g_camPos; float h = kxwa_h(c.x, c.z);
  if (!R.waUnd) { R.waUnd = compile(VS_UNDER, FS_UNDER, "under"); if (!R.waUnd) return; glUseProgram(R.waUnd); glUniform1i(glGetUniformLocation(R.waUnd, "uSc"), 12); glUniform1i(glGetUniformLocation(R.waUnd, "uSd"), 13); }
  unsigned p = R.waUnd; const REnv *e = &R.env; V3 s = v3norm(v3(e->sunDir[0], e->sunDir[1], e->sunDir[2])); int sea = kxwa_big(c.x, c.z); glUseProgram(p);
  glUniformMatrix4fv(uloc(p, "uView"), 1, GL_FALSE, g_view.m); glUniformMatrix4fv(uloc(p, "uProj"), 1, GL_FALSE, g_proj.m); glUniform3f(uloc(p, "uCam"), c.x, c.y, c.z);
  glUniform3f(uloc(p, "uLv"), R.mirOn ? 1e6f : h, (kxwa_h(c.x + 0.1f, c.z) - kxwa_h(c.x - 0.1f, c.z)) * 5, (kxwa_h(c.x, c.z + 0.1f) - kxwa_h(c.x, c.z - 0.1f)) * 5);
  { float k = 0.12f + 0.55f * fmaxf(s.y, 0); glUniform3f(uloc(p, "uLit"), e->ambSky[0] * 0.75f + e->sunCol[0] * k, e->ambSky[1] * 0.75f + e->sunCol[1] * k, e->ambSky[2] * 0.75f + e->sunCol[2] * k); }
  glUniform4fv(uloc(p, "uK"), 1, sea ? w->sea : w->river); glUniform1f(uloc(p, "uSea"), (float)sea); glUniform1f(uloc(p, "uCopy"), copy ? 1.0f : R.mirOn ? -1.0f : 0.0f); glUniform1f(uloc(p, "uTime"), g_time);
  { int nd = R.mirOn ? 0 : R.waNd; /* w lusterku cały kadr jest za szybą */ glUniform1i(uloc(p, "uND"), nd); if (nd) glUniform4fv(uloc(p, "uDry"), nd * 4, &R.waDry[0][0]); }
  if (copy) { glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, R.msaaActive ? R.hdrTex : R.waTex); glActiveTexture(GL_TEXTURE0 + 13); glBindTexture(GL_TEXTURE_2D, R.msaaActive ? R.hdrDepth : R.waDep); glActiveTexture(GL_TEXTURE0); }
  glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); if (copy) glDisable(GL_BLEND); else { glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ZERO); }
  glBindVertexArray(R.waVao); glDrawArrays(GL_TRIANGLES, 0, 3); stDraws++; glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glBindVertexArray(0);
}
/* mapa zmarszczek: rg = nachylenie sumy wielu okresowych fal, b = koronka piany, a = siatka światła na dnie */
static void wa_ripples(void) {
  enum { N = 256 };
  static float sn[N]; for (int i = 0; i < N; i++) sn[i] = sinf(6.2831853f * i / N);
  float *gx = (float *)calloc(N * N * 2, sizeof(float)), *gz = gx + N * N; uint8_t *px = (uint8_t *)malloc(N * N * 4); if (!gx || !px) { free(gx); free(px); return; }
  unsigned s = 77123;
#define RD() (s = s * 1664525u + 1013904223u, (s >> 8) / 16777216.0f)
  for (int k = 0; k < 64; k++) {
    float a = 6.2831853f * RD(), f = 3 + 30 * powf(RD(), 1.6f); int fx = (int)lroundf(cosf(a) * f), fz = (int)lroundf(sinf(a) * f), ph = (int)(RD() * N); float am = 1.0f / powf(f, 0.72f);
    float dx = fx / f * am, dz = fz / f * am;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float c = sn[(x * fx + y * fz + ph) & (N - 1)]; gx[y * N + x] += dx * c; gz[y * N + x] += dz * c; }
  }
  float mx = 0; for (int i = 0; i < N * N * 2; i++) mx += gx[i] * gx[i];
  mx = 2.4f * sqrtf(mx / (N * N * 2));
  /* komórki: punkty na siatce z przesunięciem, zawijane */
  enum { C1 = 9, C2 = 13 };
  static float P1[C1 * C1][2], P2[C2 * C2][2]; for (int i = 0; i < C1 * C1; i++) { P1[i][0] = RD(); P1[i][1] = RD(); } for (int i = 0; i < C2 * C2; i++) { P2[i][0] = RD(); P2[i][1] = RD(); }
#undef RD
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    float d1[2], d2[2];
    for (int q = 0; q < 2; q++) {
      int C = q ? C2 : C1; const float (*P)[2] = q ? P2 : P1; float u = (x + 0.5f + (q ? 0 : gx[y * N + x] * 3)) * C / N, v = (y + 0.5f + (q ? 0 : gz[y * N + x] * 3)) * C / N, a = 9, b = 9; int i = (int)floorf(u), j = (int)floorf(v);
      for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) { const float *c = P[((j + dj + C) % C) * C + (i + di + C) % C]; float ex = i + di + c[0] - u, ey = j + dj + c[1] - v, d = sqrtf(ex * ex + ey * ey); if (d < a) { b = a; a = d; } else if (d < b) b = d; }
      d1[q] = a; d2[q] = b;
    }
    float e0 = d2[0] - d1[0], e1 = d2[1] - d1[1], lace = fmaxf(1 - e0 * 2.4f, 0) * 0.75f + fmaxf(1 - e1 * 2.8f, 0) * 0.45f, ca = powf(fmaxf(1 - e0 * 1.35f, 0), 2.6f);
    uint8_t *o = &px[(y * N + x) * 4];
    o[0] = (uint8_t)(CLAMP(gx[y * N + x] / mx * 0.5f + 0.5f, 0, 1) * 255 + 0.5f); o[1] = (uint8_t)(CLAMP(gz[y * N + x] / mx * 0.5f + 0.5f, 0, 1) * 255 + 0.5f);
    o[2] = (uint8_t)(CLAMP(lace, 0, 1) * 255); o[3] = (uint8_t)(CLAMP(ca, 0, 1) * 255);
  }
  glGenTextures(1, &R.waRip); glActiveTexture(GL_TEXTURE0 + 11); glBindTexture(GL_TEXTURE_2D, R.waRip);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, px); glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glActiveTexture(GL_TEXTURE0); free(gx); free(px);
}
static void wa_init(void) { /* dopiero gdy gra ma wodę */
  wa_ripples();
  float *v = (float *)malloc(sizeof(float) * 2 * (WA_NA + 1) * (WA_NR + 1)); unsigned short *ix = (unsigned short *)malloc(sizeof(unsigned short) * 6 * WA_NIDX); int n = 0; if (!v || !ix) { free(v); free(ix); return; }
  for (int j = 0; j <= WA_NR; j++) for (int i = 0; i <= WA_NA; i++) { v[(j * (WA_NA + 1) + i) * 2] = 2.0f * i / WA_NA - 1; v[(j * (WA_NA + 1) + i) * 2 + 1] = (float)j / WA_NR; }
  for (int q = 1; q <= 4; q *= 2) for (int j = 0; j < WA_NR; j += q) for (int i = 0; i < WA_NA; i += q) { /* trzy gęstości siatki, jedna za drugą */
    unsigned short a = (unsigned short)(j * (WA_NA + 1) + i), b = (unsigned short)(a + (WA_NA + 1) * q); ix[n++] = a; ix[n++] = (unsigned short)(a + q); ix[n++] = b; ix[n++] = (unsigned short)(a + q); ix[n++] = (unsigned short)(b + q); ix[n++] = b; }
  glGenVertexArrays(1, &R.waVao); glBindVertexArray(R.waVao);
  glGenBuffers(1, &R.waVbo); glBindBuffer(GL_ARRAY_BUFFER, R.waVbo); glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * (WA_NA + 1) * (WA_NR + 1), v, GL_STATIC_DRAW);
  glGenBuffers(1, &R.waIbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, R.waIbo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(unsigned short) * n, ix, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL); glBindVertexArray(0);
  glGenTextures(1, &R.waMap); free(v); free(ix);
}
static int wa_program(void) {
  int t = R.worldTier;
  if (R.water && R.waTier == t) return 1;
  const char *body = strchr(FS_WORLD, '\n') + 1, *end = strstr(FS_WORLD, "void main(){"); size_t a = (size_t)(end - body), n = a + strlen(FS_WATER) + 64; char *fs = (char *)malloc(n); if (!fs) return 0;
  int k = snprintf(fs, n, "#version 330 core\n#define TIER %d\n", t); memcpy(fs + k, body, a); strcpy(fs + k + a, FS_WATER);
  if (R.water) { glDeleteProgram(R.water); uloc_forget(); }
  R.water = compile(VS_WATER, fs, "water"); R.waTier = t; free(fs); if (!R.water) return 0;
  glUseProgram(R.water);
  static const struct { const char *n; int u; } S[] = {{"uSM0", 5}, {"uSM1", 6}, {"uWm", 10}, {"uWr", 11}, {"uSc", 12}, {"uSd", 13}, {"uTex", 0}, {"uNrm", 7}, {"uRn", 8}, {"uGd", 9}};
  for (int i = 0; i < (int)(sizeof S / sizeof *S); i++) glUniform1i(glGetUniformLocation(R.water, S[i].n), S[i].u);
  return 1;
}
void r_water(float at) { if (!R.smCasc && !R.env.interior && kxwa()->w) { R.waOn = 1; R.waAt = at; } }

/* kopia sceny: przy MSAA wystarczy wcześniej rozwiązać próbki do zwykłego bufora, bez MSAA potrzebne są osobne tekstury */
static int wa_copy(void) {
  unsigned src = R.msaaActive ? R.msFbo : R.hdrFbo, dst = R.hdrFbo;
  if (!R.msaaActive) {
    if (!R.waFbo || R.waCopyW != R.rw || R.waCopyH != R.rh) {
      if (R.waFbo) { glDeleteFramebuffers(1, &R.waFbo); glDeleteTextures(1, &R.waTex); glDeleteTextures(1, &R.waDep); }
      glGenFramebuffers(1, &R.waFbo); glBindFramebuffer(GL_FRAMEBUFFER, R.waFbo);
      R.waTex = make_tex(R.rw, R.rh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.waTex, 0);
      R.waDep = make_tex(R.rw, R.rh, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, GL_NEAREST); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, R.waDep, 0);
      int ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; glBindFramebuffer(GL_FRAMEBUFFER, src); R.waCopyW = R.rw; R.waCopyH = R.rh; if (!ok) { R.waCopyW = 0; return 0; }
    }
    dst = R.waFbo;
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, src); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst);
  glBlitFramebuffer(0, 0, R.rw, R.rh, 0, 0, R.rw, R.rh, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER, src);
  glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, R.msaaActive ? R.hdrTex : R.waTex); glActiveTexture(GL_TEXTURE0 + 13); glBindTexture(GL_TEXTURE_2D, R.msaaActive ? R.hdrDepth : R.waDep); glActiveTexture(GL_TEXTURE0);
  return 1;
}
/* wycinek wody w kadrze: kąt i zasięg siatki tylko tam, gdzie widać bloki z wodą */
static int wa_range(const KxWater *w, float grid[4]) {
  const float *c = g_camToWorld.m; V3 f = v3(-c[8], -c[9], -c[10]), e = g_camPos; float yaw = atan2f(f.x, f.z), lo = 9, hi = -9, r0 = 1e9f, r1 = 0, ly = -1.2f; int any = 0, all = 0;
  for (int j = 0; j < w->bh; j++) for (int i = 0; i < w->bw; i++) {
    int b = w->blk[j * w->bw + i]; if (!b) continue;
    float BS = w->bs / 16, x = w->x0 + (i * 16 + 8) * BS, z = w->z0 + (j * 16 + 8) * BS, y = w->bly ? w->bly[j * w->bw + i] * 0.5f : -1, px = i == 0 ? -1 : i == w->bw - 1 ? 1 : 0, pz = j == 0 ? -1 : j == w->bh - 1 ? 1 : 0; int n = (b & 2) ? 6 : 0;
    if (fabsf(x - e.x) + fabsf(z - e.z) > g_viewFar * 1.5f) continue;
    for (int k = 0; k <= n; k++) {
      float R1 = BS * (k ? 14.0f * (1 << (k - 1)) : 12), o = BS * (k ? 16.0f * (1 << (k - 1)) : 0), X = x + px * o, Z = z + pz * o; if (k && !px && !pz) break;
      if (!r_visible_sphere(X, y, Z, R1)) continue;
      float dx = X - e.x, dz = Z - e.z, d = sqrtf(dx * dx + dz * dz); any = 1; if (d < R1 + 150) ly = fmaxf(ly, y); r1 = fmaxf(r1, d + R1); r0 = fminf(r0, d - R1);
      if (d < R1 * 1.05f) { all = 1; continue; }
      float a = atan2f(dx, dz) - yaw, h = asinf(R1 / d); while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; lo = fminf(lo, a - h); hi = fmaxf(hi, a + h);
    }
  }
  if (!any) return 0;
  /* granice ostrosłupa: azymuty jego narożników; gdy widać punkt pod nogami — pełne koło */
  float tx = 1 / g_proj.m[0], ty = 1 / g_proj.m[5], mx = 0; int nadir = 0;
  { float vx = -c[1], vy = -c[5], vz = c[9]; /* „w dół” w układzie kamery */ if (vz > 0 && fabsf(vx) < tx * vz * 1.02f && fabsf(vy) < ty * vz * 1.02f) nadir = 1; }
  for (int k = 0; k < 8; k++) { static const float KX[8] = {-1, 1, -1, 1, 0, 0, -1, 1}, KY[8] = {-1, -1, 1, 1, -1, 1, 0, 0}; float ax = KX[k] * tx, ay = KY[k] * ty; V3 d = v3(f.x + c[0] * ax + c[4] * ay, 0, f.z + c[2] * ax + c[6] * ay); float a = atan2f(d.x, d.z) - yaw; while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; mx = fmaxf(mx, fabsf(a)); }
  mx = nadir ? 3.1416f : fminf(mx + 0.04f, 3.1416f);
  if (all) { lo = -mx; hi = mx; } else { lo = fmaxf(lo, -mx); hi = fminf(hi, mx); if (hi <= lo) return 0; }
  /* najbliższy punkt lustra w kadrze */
  float H = fabsf(e.y - ly), dn = -(f.y - c[5] * ty), fw = sqrtf(fmaxf(1e-6f, (f.x - c[4] * ty) * (f.x - c[4] * ty) + (f.z - c[6] * ty) * (f.z - c[6] * ty)));
  float hw = kxwa_h(e.x, e.z), rn = hw > -90 && fabsf(e.y - hw) < 0.15f ? 0.012f : nadir || e.y - ly < 2.7f ? 0.06f : dn > 0.01f ? 0.55f * fmaxf(H - 1.2f, 0.05f) * fw / dn : 1.0f;
  r0 = fmaxf(r0, rn); r1 = fminf(fmaxf(r1, r0 * 1.5f), fmaxf(900, g_viewFar));
  grid[0] = yaw + (lo + hi) * 0.5f; grid[1] = (hi - lo) * 0.5f; grid[2] = r0; grid[3] = logf(r1 / r0);
  return 1;
}
/* suche wnętrze: prostopadłościan (środek i trzy osie), w którym nie widać lustra wody — kabina auta, wnętrze łodzi */
void r_water_dry(V3 c, V3 x, V3 y, V3 z, V3 he) {
  if (R.waNd >= 4 || R.smCasc) return;
  float (*d)[4] = &R.waDry[R.waNd++ * 4]; V3 a[3] = {v3mul(x, 1 / he.x), v3mul(y, 1 / he.y), v3mul(z, 1 / he.z)};
  d[0][0] = c.x; d[0][1] = c.y; d[0][2] = c.z; for (int k = 0; k < 3; k++) { d[k + 1][0] = a[k].x; d[k + 1][1] = a[k].y; d[k + 1][2] = a[k].z; }
}
static void water_flush(void) {
  if (!R.waOn) return;
  R.waOn = 0; const KxWater *w = kxwa(); float grid[4];
  if (!w->w || !wa_range(w, grid)) return;
  if (!R.waVao) { wa_init(); if (!R.waVao) return; R.waSeen = 1; }
  if (!wa_program()) return;
  if (R.waGen != w->gen) {
    R.waGen = w->gen; glActiveTexture(GL_TEXTURE0 + 10); glBindTexture(GL_TEXTURE_2D_ARRAY, R.waMap); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, w->w, w->h, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, w->tex);
    if (!R.waLv) glGenTextures(1, &R.waLv);
    glActiveTexture(GL_TEXTURE0 + 20); glBindTexture(GL_TEXTURE_2D, R.waLv);
    if (w->lv16) glTexImage2D(GL_TEXTURE_2D, 0, GL_R16, w->w, w->h, 0, GL_RED, GL_UNSIGNED_SHORT, w->lv16);
    else { uint8_t *q = (uint8_t *)malloc((size_t)w->w * w->h); if (q) { for (int i = 0; i < w->w * w->h; i++) q[i] = w->tex[i * 4 + 1]; glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w->w, w->h, 0, GL_RED, GL_UNSIGNED_BYTE, q); free(q); } }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glActiveTexture(GL_TEXTURE0 + 10);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glActiveTexture(GL_TEXTURE0);
  }
  /* zapytanie z poprzedniej klatki: gdy domy zasłaniają wodę (albo widać jej skrawek na końcu ulicy), nie warto kopiować sceny */
  static int wasIn; int mainv = !R.mirOn && !R.poOn;
  if (mainv && R.waQ && R.waQon) { GLint ok = 0; glGetQueryObjectiv(R.waQ, GL_QUERY_RESULT_AVAILABLE, &ok); if (ok) { GLint v = 1; glGetQueryObjectiv(R.waQ, GL_QUERY_RESULT, &v); R.waSeen = wasIn || v > R.rw * R.rh * (R.msaaActive ? g_cfg.msaa : 1) / (R.waSeen ? 7000 : 4500); R.waQon = 0; } }
  int dive = wa_dive(), in = mainv && dive, copy = mainv && R.waTier > 0 && (R.waSeen || in) ? wa_copy() : 0;
  if (dive) wa_under(w, copy); if (mainv) { wasIn = in; if (in) R.waSeen = 1; }
  if (dive && R.mirOn) { glUseProgram(R.world); return; } /* w lusterku pod wodą widać tylko toń */
  unsigned p = R.water; const REnv *e = &R.env; glUseProgram(p);
  vp_send(p); glUniformMatrix4fv(uloc(p, "uView"), 1, GL_FALSE, g_view.m); glUniformMatrix4fv(uloc(p, "uProj"), 1, GL_FALSE, g_proj.m);
  glUniform3f(uloc(p, "uCam"), g_camPos.x, g_camPos.y, g_camPos.z); glUniform4fv(uloc(p, "uGrid"), 1, grid); glUniform4f(uloc(p, "uClip"), 0, 0, 0, 1); /* w portalu wystarczają nożyczki i maska */
  glUniform3fv(uloc(p, "uAmbSky"), 1, e->ambSky); glUniform3fv(uloc(p, "uAmbGround"), 1, e->ambGround); glUniform3fv(uloc(p, "uSunCol"), 1, e->sunCol); glUniform3fv(uloc(p, "uFogCol"), 1, e->fogCol);
  { V3 s = v3norm(v3(e->sunDir[0], e->sunDir[1], e->sunDir[2])); glUniform3f(uloc(p, "uSunDir"), s.x, s.y, s.z); }
  sky_bind(p); glUniform1i(uloc(p, "uNz"), 15);
  glUniform1f(uloc(p, "uFogDens"), e->fogDensity); glUniform1f(uloc(p, "uRain"), e->rain); glUniform1f(uloc(p, "uWind"), e->wind); glUniform1f(uloc(p, "uTime"), g_time); glUniform1f(uloc(p, "uNight"), nightK); glUniform1f(uloc(p, "uWet"), e->wet);
  shadow_uniforms_to(p);
  glUniform1i(uloc(p, "uNL"), LU.n); if (LU.n) { glUniform4fv(uloc(p, "uLPos"), LU.n, LU.pos); glUniform4fv(uloc(p, "uLCol"), LU.n, LU.col); glUniform4fv(uloc(p, "uLDir"), LU.n, LU.dir); } lamps_bind(p);
  { float wv[KXWA_NW][4], sf[4]; memcpy(wv, w->wave, sizeof wv); memcpy(sf, w->surf, sizeof sf); /* między krokami logiki fazy biegną dalej */
    for (int i = 0; i < KXWA_NW; i++) wv[i][2] -= sqrtf(5.16f * hypotf(wv[i][0], wv[i][1])) * R.waAt; sf[1] += (1.15f + 0.35f * sf[3]) * R.waAt; glUniform4fv(uloc(p, "uWv"), KXWA_NW, &wv[0][0]); glUniform4fv(uloc(p, "uSf"), 1, sf);
    glUniform4f(uloc(p, "uWd"), cosf(atan2f(wv[0][1], wv[0][0])), sinf(atan2f(wv[0][1], wv[0][0])), sf[3], 0); }
  { float k = w->q; glUniform4f(uloc(p, "uWmA"), w->x0, w->z0, k / w->w, k / w->h); }
  glUniform1i(uloc(p, "uWl"), 20); glUniform2f(uloc(p, "uWlR"), w->lv16 ? w->lv0 : -4.0f, w->lv16 ? w->lv1 - w->lv0 : 8.0f); glActiveTexture(GL_TEXTURE0 + 20); glBindTexture(GL_TEXTURE_2D, R.waLv); glActiveTexture(GL_TEXTURE0);
  glUniform4fv(uloc(p, "uWa"), 2, w->river); glUniform4fv(uloc(p, "uRing"), KXWA_NRING, &w->ring[0][0]); glUniform1i(uloc(p, "uNB"), w->nboat); if (w->nboat) glUniform4fv(uloc(p, "uBo"), w->nboat * 2, &w->boat[0][0]);
  glUniform1i(uloc(p, "uND"), R.waNd); if (R.waNd) glUniform4fv(uloc(p, "uDry"), R.waNd * 4, &R.waDry[0][0]);
  glUniform2f(uloc(p, "uRes"), (float)R.rw, (float)R.rh); glUniform1f(uloc(p, "uCopy"), copy ? 1.0f : 0.0f);
  glActiveTexture(GL_TEXTURE0 + 10); glBindTexture(GL_TEXTURE_2D_ARRAY, R.waMap); glActiveTexture(GL_TEXTURE0 + 11); glBindTexture(GL_TEXTURE_2D, R.waRip); if (!copy) for (int k = 12; k < 14; k++) { glActiveTexture(GL_TEXTURE0 + k); glBindTexture(GL_TEXTURE_2D, 0); } glActiveTexture(GL_TEXTURE0);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glDisable(GL_CULL_FACE);
  if (copy) glDisable(GL_BLEND); else { glEnable(GL_BLEND); glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ZERO); }
  int q = mainv && !R.waQon; if (q) { if (!R.waQ) glGenQueries(1, &R.waQ); glBeginQuery(GL_SAMPLES_PASSED, R.waQ); }
  glBindVertexArray(R.waVao); { /* woda zasłonięta w poprzedniej klatce: rzadka siatka wystarczy do sprawdzenia, czy się nie wyłoniła */
    int q = mainv && !R.waSeen ? 2 : R.waTier < 1 || !mainv ? 1 : 0, cnt = 6 * WA_NA * WA_NR >> (2 * q), off = q == 0 ? 0 : q == 1 ? 6 * WA_NA * WA_NR : 6 * WA_NA * WA_NR * 5 / 4;
    glDrawElements(GL_TRIANGLES, cnt, GL_UNSIGNED_SHORT, (void *)(sizeof(unsigned short) * (size_t)off)); stDraws++; stTris += cnt / 3; }
  if (q) { glEndQuery(GL_SAMPLES_PASSED); R.waQon = 1; }
  if (!copy) glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE); glBindVertexArray(0); glUseProgram(R.world);
}
