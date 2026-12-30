/* KroniX Engine — Renderer: shadery świata (światła per-piksel, mgła, mokra nawierzchnia, emisja), niebo,
 * deszcz, poświaty, HDR + MSAA + bloom + tonemapping (ACES) + korekcja barw, render do tekstur. */
#include "render.h"
#include "kx.h"
#include "kx_water.h"
#include "kx_prof.h"
#include "glapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float nightK = 1.0f; /* r_set_night: 0 dzień .. 1 noc */

float g_spaceK = 1;
RCfg g_cfg = {.msaa = 4, .bloom = 1, .scale = 100, .maxLights = 16, .vsync = 1, .fov = 62, .ssr = 1, .ssao = 1, .dynres = 1, .autoq = 1, .fxaa = 1, .tier = 2, .detail = 1, .shadows = 2};
int g_winW = 1280, g_winH = 720;
float g_time;
float g_viewFar = 450.0f; /* daleka płaszczyzna kamery */
M4 g_view, g_proj, g_vp;
V3 g_camPos;
V3 r_eye(void) { return g_camPos; }

/* ---------------------------------------------------------------- shadery */
#define KX_STR2(x) #x
#define KX_STR(x) KX_STR2(x)
#include "render_opad.h" /* funkcje shaderów: deszcz i woda na ziemi */
#include "render_niebo.h" /* funkcje shaderów: mapa nieba i chmury */
#include "kx_wear.h"
#include "render_pokoj.h" /* funkcje shaderów: pokoje w otwartym świecie */
#define GLSL_DRAPE \
  "uniform vec4 uDr, uDrA[4], uDrB[4]; /* tkanina na nogach (r_drape): numery kości pół, ile kapsuł, środek w głąb; końce i promienie kapsuł w układzie modelu */\n" \
  "vec3 drape(mat4 S, vec3 p, vec3 q){ ivec4 id = ivec4(int(aBF.x), int(aBF.z), int(aSk.x), int(aSk.y)); vec4 w = vec4(255.0 - aBF.w - aSk.z - aSk.w, aBF.w, aSk.z, aSk.w); int a = int(uDr.x), b = int(uDr.y); float k = 0.0;\n" \
  "  for (int i = 0; i < 4; i++) if (id[i] >= a && id[i] <= b) k += w[i]; if (k <= 0.0) return q; k = min(1.0, k/90.0);\n" \
  "  vec3 n = normalize(mat3(S)*vec3(p.x, 0.0, p.z - uDr.w) + vec3(0.0, 0.0, 1e-5)); float t = 0.0;\n" \
  "  for (int i = 0; i < int(uDr.z); i++) { vec3 e = uDrB[i].xyz - uDrA[i].xyz, d = q - uDrA[i].xyz; float s = clamp(dot(d, e)/dot(e, e), 0.0, 1.0), R = mix(uDrA[i].w, uDrB[i].w, s); d -= e*s; float h = dot(d, n), c = (dot(d, d) - h*h)/(R*R); if (c < 2.0) t = max(t, (R*sqrt(max(1.0 - c, 0.0)) - h)*(1.0 - smoothstep(1.0, 2.0, c))); }\n" \
  "  return q + n*(min(t, 0.07)*k); }\n"
static const char *VS_WORLD =
  "#version 330 core\n"
  "layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec3 aUV;\n"
  "layout(location=3) in vec4 aCol; layout(location=4) in vec4 aBF;\n"
  "uniform mat4 uVP; uniform vec3 uOrg; uniform mat4 uModel; uniform mat4 uBones[" KX_STR(KX_MAX_BONES) "]; uniform float uTime, uWind; uniform vec3 uNS; uniform vec4 uClip; out float gl_ClipDistance[1];\n"
  "uniform vec4 uGW; uniform float uGX; uniform int uND; uniform vec4 uDP[12]; uniform vec4 uDV[12]; /* wgniecenia (r_deform): środek i promień, przesunięcie i pogniecenie */\n"
  "/* miękki skinning do czterech kości; numery kości, których nie wysłano, idą na kości zastępcze (daleka postać: palce razem z dłonią) */\n"
  "layout(location=5) in vec4 aSk; uniform ivec4 uFold;\n"
  "int bi(float f){ int i = int(f); return i < uFold.x ? i : i < uFold.y ? uFold.z : uFold.w; }\n"
  "mat4 skin(){ if (aBF.x > 251.5) return uBones[0]; mat4 M = uBones[bi(aBF.x)]; float a = aBF.w, b = aSk.z + aSk.w; if (a + b > 0.0) { M = M*((255.0 - a - b)/255.0) + uBones[bi(aBF.z)]*(a/255.0); if (b > 0.0) M += uBones[bi(aSk.x)]*(aSk.z/255.0) + uBones[bi(aSk.y)]*(aSk.w/255.0); } return M; }\n"
  "/* mimika (r_face): wierzchołek z numerem w aSk.xy (bez wag) dodaje różnice kształtów twarzy z tekstury; każda strona twarzy ma własną wagę */\n"
  "uniform sampler2D uMor; uniform int uFN; uniform vec4 uFw[24]; uniform vec4 uFS; /* wiersze na kształt, skala położeń, skala normalnych */\n"
  "out vec3 vPos; out vec3 vRel; out vec3 vNrm; out vec3 vUV; out vec4 vCol; flat out int vFlags; flat out float vL2; out float vMx; /* grunt: druga warstwa i jej udział (VB_BLEND) */\n"
  GLSL_DRAPE
  "uniform float uLay; /* warstwy na ciele (VERT_LAYER): 1 = rysowana jest postać */\n"
  "uniform float uPix; out vec4 vLn; /* linia na jezdni (VB_LINE): wzór wzdłuż, odległość od osi, pół szerokości, wypełnienie */\n"
  "void main(){\n"
  "  mat4 Sk = skin(), M = uModel * Sk; vL2 = aBF.x > 251.5 && aBF.x < 252.5 ? aBF.z + aBF.w*256.0 : aBF.z; vMx = aBF.x > 254.5 ? aBF.w/255.0 : 0.0;\n"
  "  vec3 p = aPos; int fl = int(aBF.y);\n"
  "  if ((fl & 16) != 0) p.xz += (sin(uTime*1.3 + aPos.y*2.0 + aPos.z)*0.02 + sin(uTime*3.7 + aPos.x*3.0 + aPos.y)*0.012*uWind)*aPos.y*vec2(1.0, 0.4)*(0.6 + uWind*1.6);\n"
  "  vec3 nr = aNrm; float worn = 1.0; bool fc = false;\n"
  "  if (uFN > 0) if (aSk.z + aSk.w == 0.0) { int id = int(aSk.x) + int(aSk.y)*256 - 1; if (id >= 0) { fc = true; fl |= 256; ivec2 at = ivec2((id & 1023)*2, id >> 10); float sd = smoothstep(-0.0035, 0.0035, aPos.x);\n"
  "    for (int i = 0; i < uFN; i++) { float w = mix(uFw[i].z, uFw[i].y, sd); int y = at.y + int(uFw[i].x)*int(uFS.x); p += texelFetch(uMor, ivec2(at.x, y), 0).xyz*(w*uFS.y); nr += texelFetch(uMor, ivec2(at.x + 1, y), 0).xyz*(w*uFS.z); } } }\n"
  "  for (int i = 0; i < uND; i++) {\n"
  "    vec3 q = aPos - uDP[i].xyz, v = uDV[i].xyz; float i2 = 1.0/(uDP[i].w*uDP[i].w), k = 1.0 - dot(q, q)*i2; if (k <= 0.0) continue;\n"
  "    vec3 w1 = vec3(23.0, 41.0, 17.0), w2 = vec3(-37.0, 19.0, 53.0); float a = dot(aPos, w1) + float(i)*1.7, b = dot(aPos, w2), ru = uDV[i].w;\n"
  "    float cr = 1.0 + ru*(0.6*sin(a) + 0.4*sin(b)), f = k*k; vec3 g = -4.0*k*i2*cr*q + f*ru*(0.6*cos(a)*w1 + 0.4*cos(b)*w2);\n"
  "    p += v*f*cr; nr -= g*dot(v, nr)/max(0.35, 1.0 + dot(v, g)); worn *= 1.0 - 0.45*f*min(1.0, ru*2.0);\n"
  "  }\n"
  "  vec4 wr = uDr.z > 0.5 ? uModel * vec4(drape(Sk, aPos, (Sk*vec4(p, 1.0)).xyz), 1.0) : M * vec4(p, 1.0), wp = vec4(wr.xyz + uOrg, 1.0); /* wr: względem oka, dokładne także kilometry od początku układu */\n"
  "  vPos = wp.xyz; vNrm = mat3(M) * (uND > 0 || fc ? normalize(nr) : nr) * uNS; /* uNS: skala pozioma pomieszczeń (g_spaceK) */ vUV = aUV; if (uGW.x > 0.0) vUV.xy = abs(aNrm.x) > 0.5 ? aPos.zy + vec2(aPos.x > uGX ? 0.0 : 9.0, 0.0) : aPos.xy + vec2(18.0, 0.0);\n"
  "  vCol = vec4(pow(aCol.rgb, vec3(2.2))*worn, aCol.a); vFlags = fl;\n"
  "  vLn = vec4(0.0);\n"
  "  if (aBF.x > 253.5 && aBF.x < 254.5) { /* linia poszerza się o piksel z każdej strony, a prawdziwą szerokość odtwarza pokrycie piksela: nie migocze i nie znika w oddali */\n"
  "    float q = abs(aNrm.y), hw = floor(q), P = fract(q)*16.0, sg = 1.0, us = aBF.w; if (hw > 4095.5) { hw -= 4096.0; sg = -1.0; } hw *= 0.001; if (us > 127.5) us -= 128.0;\n"
  "    vec3 l = vec3(aNrm.x, 0.0, aNrm.z); float d = max(length(wr.xyz), 0.01), f = length(l - wr.xyz*(dot(l, wr.xyz)/(d*d))), w = hw + min(0.9*uPix*d/max(f, 0.012), 1.6);\n"
  "    wr.xyz += l*(w*sg); wp.xyz = wr.xyz + uOrg; vPos = wp.xyz; vNrm = vec3(0.0, 1.0, 0.0); bool tr = aNrm.y < 0.0; vec2 rc = aUV.xy + (tr ? vec2(0.0, w*sg) : vec2(w*sg, 0.0));\n"
  "    vUV.xy = vec2(rc.x, -rc.y)*(us*0.01); vLn = vec4((tr ? rc.x : rc.y)/P - aBF.z/255.0, w*sg, hw, aCol.a); vCol.a = 0.0; vMx = aBF.w > 127.5 ? -2.0 : -1.0; if (aCol.a > 0.995 && aBF.z > 253.5) vMx = aBF.z > 254.5 ? -3.0 : -4.0; }\n"
  "  else if (aBF.x > 252.5 && aBF.x < 253.5) { /* drut (mb_wire) */\n"
  "    float d = max(length(wr.xyz), 0.01), hw = abs(aUV.x), w = max(hw, 0.62*uPix*d); vec3 e = normalize(cross(vNrm, wr.xyz)); wr.xyz += e*(aUV.x < 0.0 ? -w : w); if ((fl & 96) == 96) wr.xyz *= max(1.0 - (0.02 + 2.0*w)/d, 0.5); /* neon stoi przed blachą, nie w niej */ wp.xyz = wr.xyz + uOrg; vPos = wp.xyz;\n"
  "    vNrm = normalize(vec3(0.0, 0.7, 0.0) - wr.xyz/d); vUV.xy = (fl & 96) == 96 ? vec2(0.0, aUV.y) : vec2(0.5); vLn = vec4(sqrt(hw/w), 0.0, 0.0, 0.0); vFlags |= 1024; }\n"
  "  vRel = wr.xyz; gl_Position = uVP * wr; gl_ClipDistance[0] = dot(uClip, wp);\n"
  "  if (uLay > 0.0) { /* niższa warstwa (skóra, koszula) cofa się w głębi o ułamek centymetra, a jej lewa strona jeszcze dalej: gdy materiały miną się w ruchu, na wierzchu zostaje ten właściwy */\n"
  "    float d = max(length(wr.xyz), 0.02), o = (fract(aUV.z + 0.5) - 0.5)*32.0, f = clamp(dot(vNrm, wr.xyz)*(-3.0)/(d*max(length(vNrm), 1e-4)), -1.0, 1.0);\n"
  "    vec4 c = uVP * vec4(wr.xyz*(1.0 + (12.0 - (f > 0.0 ? o*f : (o + 14.0)*f))*uLay*(1.0 + 0.2*d)/d), 1.0); if (c.w > 0.01) gl_Position.z = c.z/c.w*gl_Position.w; vFlags |= 512; }\n"
  "}\n";

#include "render_lampy.h"
static const char *FS_WORLD =
  "#version 330 core\n"
  "#if TIER == 0\n#define NRS 4.0\n#elif TIER == 1\n#define NRS 7.0\n#else\n#define NRS 12.0\n#endif\n"
  "in vec3 vRel; vec3 vPos; uniform vec3 uOrg; in vec3 vNrm; in vec3 vUV; in vec4 vCol; flat in int vFlags; flat in float vL2; in float vMx; in vec4 vLn;\n"
  "uniform sampler2DArray uTex, uNrm; uniform vec3 uCam; uniform int uNL;\n"
  "uniform vec4 uLPos[16]; uniform vec4 uLCol[16]; uniform vec4 uLDir[16];\n" GLSL_LAMPS
  "layout(std140) uniform Mater { vec4 uMat[256]; }; /* na warstwę: mnożnik uv, siła normalnych, rodzaj (1 metal, 2 skóra, 3 tkanina, 4 włosy), zmienność makro */\n"
  "uniform vec4 uFcW; uniform vec2 uFcL; uniform float uFlush; /* mimika: zmarszczki, warstwy ze zmarszczkami i z porami skóry (-1 = brak), rumieniec */\n"
  "uniform vec3 uAmbSky, uAmbGround, uSunDir, uSunCol, uFogCol; uniform float uFogDens, uWet, uPud, uSnow, uRain, uCSh, uWind, uTime, uExposure; uniform vec3 uLeaf; /* pora roku na liściach: ile zżółkło, ile opadło, ile leży na ziemi */\n"
  "uniform vec4 uTint; uniform int uViewModel; uniform float uNight, uGlass, uNearCut, uSSRon, uFade; uniform sampler2D uScn; uniform vec4 uScR; uniform vec3 uScX, uScY; /* scena za mokrą szybą: 1/rozmiar, proporcje, włączona; oś ekranu w prawo i w górę */ uniform vec4 uGW, uGP; /* mokra szyba: ile wody, droga spływu, obroty i faza wycieraczki; oś (z, y), ramię, wychylenie */\n"
  "uniform vec3 uSkyTop, uSkyHor; uniform float uOut, uShadow, uSoft; uniform mat4 uSM[2]; uniform sampler2DShadow uSM0, uSM1; uniform vec4 uSMi;\n"
  "out vec4 frag;\n"
  GLSL_SKYUV "uniform sampler2D uSkyT; uniform float uSkyK;\n"
  "#if TIER > 0\n" GLSL_CLOUD "uniform vec3 uSkM;\n" GLSL_CLOUDSH "#endif\n"
  "/* niebo w kierunku d: z mapy nieba, a gdy jej nie ma, z dwóch barw */\n"
  "vec3 skyl(vec3 d, float l){ if (uSkyK > 0.5) return textureLod(uSkyT, skyUV(d), l).rgb; return mix(uSkyHor, uSkyTop, pow(max(d.y, 0.0), 0.55)); }\n"
  "vec3 skyc(vec3 d){ return skyl(d, 1.5); }\n"
  "/* cień słońca: bliska kaskada, dalej druga; PCF 4 (8) próbek */\n"
  "float pcf(sampler2DShadow m, vec3 q, float r, float a){\n"
  "#if TIER == 0\n"
  "  return texture(m, q);\n"
  "#endif\n"
  "  vec2 c = vec2(cos(a), sin(a))*r, d = vec2(-c.y, c.x); float s = 0.0;\n"
  "  s += texture(m, vec3(q.xy + c, q.z)) + texture(m, vec3(q.xy - c, q.z)) + texture(m, vec3(q.xy + d, q.z)) + texture(m, vec3(q.xy - d, q.z));\n"
  "  if (uSoft > 0.5) { vec2 e = (c + d)*0.42, f = vec2(-e.y, e.x); s += texture(m, vec3(q.xy + e, q.z)) + texture(m, vec3(q.xy - e, q.z)) + texture(m, vec3(q.xy + f, q.z)) + texture(m, vec3(q.xy - f, q.z)); return s*0.125; }\n"
  "  return s*0.25; }\n"
  "float sunShadow(vec3 P, vec3 N){\n"
  "  if (uShadow <= 0.0) return 1.0;\n"
  "  const float a = 0.4636; /* stały obrót siatki: próbki z filtrem sprzętowym zachodzą na siebie, a szum dawał prążki na ubraniach */\n"
  "  float sl = 1.0 - max(dot(N, uSunDir), 0.0), s = 1.0;\n"
  "  vec3 q = (uSM[0]*vec4(P + N*uSMi.x*(0.6 + 1.6*sl), 1.0)).xyz*0.5 + 0.5;\n"
  "  vec2 e = abs(q.xy - 0.5)*2.0; float m = max(e.x, e.y);\n"
  "  if (m < 1.0 && q.z < 1.0) { s = pcf(uSM0, q, uSMi.z*1.6, a); if (m < 0.88) return mix(1.0, s, uShadow); }\n"
  "  vec3 q1 = (uSM[1]*vec4(P + N*uSMi.y*(0.6 + 1.6*sl), 1.0)).xyz*0.5 + 0.5;\n"
  "  vec2 e1 = abs(q1.xy - 0.5)*2.0; float m1 = max(e1.x, e1.y), s1 = 1.0;\n"
  "  if (m1 < 1.0 && q1.z < 1.0) s1 = mix(pcf(uSM1, q1, uSMi.w*1.3, a), 1.0, smoothstep(0.85, 1.0, m1));\n"
  "  s = m < 1.0 ? mix(s, s1, smoothstep(0.88, 1.0, m)) : s1;\n"
  "  return mix(1.0, s, uShadow); }\n"
  "/* wnętrza: miękki cień od góry (lampy pod sufitem) z mapy cieni rzuconej pionowo; szeroka półcień, 12 próbek po spirali */\n"
  "float roomShadow(vec3 P, vec3 N){\n"
  "  if (uShadow <= 0.0) return 1.0;\n"
  "  vec3 q = (uSM[0]*vec4(P + N*0.02, 1.0)).xyz*0.5 + 0.5; vec2 e = abs(q.xy - 0.5)*2.0; float m = max(e.x, e.y); if (m > 0.98) return 1.0;\n"
  "  float a = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))))*6.2831, s = 0.0; q.z -= 0.004;\n"
  "  for (float i = 0.0; i < NRS; i += 1.0) { float r = sqrt((i + 0.5)/NRS), t = i*2.39996 + a; s += texture(uSM0, vec3(q.xy + vec2(cos(t), sin(t))*r*r*uSMi.y, q.z)); }\n"
  "  return mix(1.0, mix(s/NRS, 1.0, smoothstep(0.80, 0.98, m)), uShadow); }\n"
  "float hash(vec2 p){ p = fract(p*vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y)*p.y); }\n"
  "float vnoise(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f);\n"
  "  return mix(mix(hash(i), hash(i+vec2(1,0)), f.x), mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y); }\n"
  "/* odblask GGX (rozkład, widzialność Smitha, Fresnel Schlicka); czynnik pi jest w natężeniu świateł */\n"
  "vec3 spec(vec3 N, vec3 V, vec3 L, float nl, float nv, float a, vec3 F0){\n"
  "  vec3 H = normalize(L + V + vec3(0.0, 1e-5, 0.0)); float nh = max(dot(N, H), 0.0), vh = max(dot(V, H), 0.0), a2 = a*a;\n"
  "  float d = nh*nh*(a2 - 1.0) + 1.0, g = 0.5/(nl*(nv*(1.0 - a) + a) + nv*(nl*(1.0 - a) + a) + 1e-4);\n"
  "  return min(a2/(d*d)*g*nl, 24.0)*(F0 + (1.0 - F0)*pow(1.0 - vh, 5.0)); }\n"
  "/* przybliżona całka odbicia otoczenia */\n"
  "vec3 envF(vec3 F0, float r, float nv){ vec4 q = r*vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);\n"
  "  float k = min(q.x*q.x, exp2(-9.28*nv))*q.x + q.y; vec2 ab = vec2(-1.04, 1.04)*k + q.zw; return F0*ab.x + ab.y; }\n"
  GLSL_DROPS GLSL_OPAD GLSL_WETENV GLSL_PANE GLSL_ROOMS
  "/* co widać w szybie: niebo nad dachami, niżej ciemne kamienice po drugiej stronie ulicy (zmyślone, ale stoją w miejscu) */\n"
  "vec3 street(vec3 P, vec3 R){ vec2 ar = abs(R.xz); bool sx = ar.x > ar.y; float k = 11.0/max(max(ar.x, ar.y), 0.05); vec3 q = P + R*k; float u = sx ? q.z : q.x, c = floor(u/5.0) + (sx ? 31.0 : 0.0) + ((sx ? R.x : R.z) > 0.0 ? 57.0 : 0.0), h = P.y + 2.2 + 4.2*hash(vec2(c, 3.0)), y = abs(R.y)*k + P.y;\n"
  "  vec2 fw = fract(vec2(y*0.95, u*0.85)); float w = smoothstep(0.36, 0.48, fw.x)*smoothstep(1.0, 0.92, fw.x)*smoothstep(0.32, 0.44, fw.y)*smoothstep(1.0, 0.92, fw.y); vec3 wall = (uAmbSky*0.30 + uSunCol*0.05)*(0.5 + 0.5*hash(vec2(c, 5.0)))*vec3(1.0, 0.88, 0.78)*(1.0 - 0.13*w) + vec3(1.0, 0.62, 0.26)*w*uNight*0.05*step(0.6, hash(floor(vec2(y*0.95, u*0.85))));\n"
  "  return mix(wall, skyc(vec3(R.x, abs(R.y), R.z)), smoothstep(-0.2, 0.2, y - h)); }\n"
  "/* włos: dwa przesunięte odblaski wzdłuż pasma (biały z łuski, barwny z wnętrza), pasma rozbijają je szumem */\n"
  "vec3 hairSpec(vec3 T, vec3 N, vec3 V, vec3 L, vec3 alb, float n){ vec3 H = normalize(L + V + vec3(0.0, 1e-4, 0.0)); float k = (n - 0.80)*0.7;\n"
  "  float a = dot(normalize(T + N*(k - 0.10)), H), b = dot(normalize(T + N*(k*1.4 + 0.16)), H); return vec3(0.045)*pow(sqrt(max(1.0 - a*a, 0.0)), 90.0) + alb*0.55*pow(sqrt(max(1.0 - b*b, 0.0)), 18.0); }\n"
  "void main(){ vPos = vRel + uOrg;\n"
  "  if (uFade != 0.0) { float n = fract(52.9829189*fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715)))); if (uFade > 0.0 ? n >= uFade : n < -uFade) discard; } /* płynna podmiana: r_fade */\n"
  "  int LY = clamp(int(vUV.z + 0.5), 0, 255); vec4 mat = uMat[LY]; int kind = int(mat.z + 0.5);\n"
  "  bool okno = kind == 6 && mat.x > 1.5; vec3 uv = vec3(okno ? vUV.xy : vUV.xy*mat.x, vUV.z);\n"
  "  if ((vFlags & 8) != 0) uv.xy += vec2(uTime*0.03, uTime*0.017);\n"
  "  vec4 t = texture(uTex, uv); vec3 dp1 = dFdx(vRel), dp2 = dFdy(vRel); /* względem oka: daleko od początku układu współrzędne świata są za grube na pochodne */ vec2 d1 = dFdx(uv.xy), d2 = dFdy(uv.xy), lnw = fwidth(vLn.xy); float mx = 0.0; vec4 m2 = vec4(0.0); vec2 uv2 = vec2(0.0);\n"
  "  if (vMx > 0.004) { /* przejście między dwoma rodzajami gruntu: granicę rozrywa szum i jasność obu faktur (trawa wchodzi między kamyki) */\n"
  "    int L2 = clamp(int(vL2 + 0.5), 0, 255); m2 = uMat[L2]; uv2 = vPos.xz*m2.x*0.5; vec4 s = textureGrad(uTex, vec3(uv2, vL2), dp1.xz*m2.x*0.5, dp2.xz*m2.x*0.5); float sg = float(LY) < vL2 ? 1.0 : -1.0;\n"
  "    float n = (vnoise(vPos.xz*1.9)*0.55 + vnoise(vPos.xz*6.7)*0.45 - 0.5)*0.75 + (dot(s.rgb, vec3(0.33))*sg - dot(t.rgb, vec3(0.33))*sg)*0.5;\n"
  "    mx = smoothstep(0.40, 0.60, vMx + sg*n); t = mix(t, s, mx); mat = mix(mat, m2, mx); if (mx > 0.5) kind = int(m2.z + 0.5); }\n"
  "#if TIER > 0\n"
  "  if (mat.w >= 1.0 && kind != 6 && mx < 0.96) { /* grunt: druga, przesunięta próbka tej samej faktury miesza się szumem, więc kafel przestaje się powtarzać */\n"
  "    float n = vnoise(vPos.xz*0.43)*0.65 + vnoise(vPos.xz*1.31 + 5.0)*0.35; vec2 rp = vec2(uv.x*0.83 + uv.y*0.55, uv.y*0.83 - uv.x*0.55)*0.87 + 0.37; vec4 s = textureGrad(uTex, vec3(rp, vUV.z), d1*0.9, d2*0.9);\n"
  "    t = mix(t, s, smoothstep(0.42, 0.58, n + (dot(s.rgb, vec3(0.33)) - dot(t.rgb, vec3(0.33)))*0.35)*(1.0 - mx)); }\n"
  "#endif\n"
  "  if (kind != 6) mat.w = fract(mat.w);\n"
  "  if (vLn.z > 0.0) { /* farba na jezdni: pokrycie piksela liczone z szerokości linii i długości kreski, starta tam, gdzie jeżdżą koła */\n"
  "    float fw = lnw.y + 1e-5, cv = clamp((min(vLn.y + fw*0.5, vLn.z) - max(vLn.y - fw*0.5, -vLn.z))/fw, 0.0, 1.0);\n"
  "    if (vLn.w < 0.995) { float fs = lnw.x + 1e-5, a = vLn.x - fs*0.5, b = vLn.x + fs*0.5; cv *= clamp((floor(b) + min(fract(b)/vLn.w, 1.0) - floor(a) - min(fract(a)/vLn.w, 1.0))*vLn.w/fs, 0.0, 1.0); }\n"
  "    float wn = vnoise(vPos.xz*2.3)*0.6 + vnoise(vPos.xz*11.0)*0.4; cv *= 0.93 - 0.55*smoothstep(0.52, 0.80, wn) - 0.25*(1.0 - smoothstep(0.10, 0.35, t.g));\n"
  "    if (vMx < -2.5) cv = clamp((min(vLn.y + fw*0.5, vLn.z) - max(vLn.y - fw*0.5, -vLn.z))/fw, 0.0, 1.0)*(vMx < -3.5 ? 0.8 : 1.0);\n"
  "    vec3 pc = vMx < -3.5 ? vec3(0.035) : vMx < -2.5 ? vec3(0.50, 0.485, 0.45)*(0.85 + 0.3*wn) : vMx < -1.5 ? vec3(0.62, 0.41, 0.085) : vec3(0.62, 0.60, 0.53); t.rgb = mix(t.rgb, pc/max(vCol.rgb, vec3(0.05)), clamp(cv, 0.0, 1.0)); mat.y *= 1.0 - 0.5*cv; }\n"
  "  float frm = 0.0;\n"
  "  if (kind == 6) { /* relief wystawy: promień wzroku idzie w głąb, aż trafi na towar */\n"
  "    vec4 fr = okno ? texture(uTex, vec3(uv.xy, mat.x)) : vec4(0.0); if (fr.a > 0.5) { kind = 0; t = vec4(fr.rgb, 0.42); uv.z = mat.x; frm = 1.0; } /* okno: rama z osobnej warstwy bierze zwykłe światło i barwę wierzchołka */\n"
  "#if TIER > 0\n"
  "    else if (max(dot(d1, d1), dot(d2, d2)) < (TIER > 1 ? 1.6e-4 : 0.5e-4)) {\n"
  "      vec3 n = normalize(vNrm), W = normalize(vPos - uCam), a = cross(dp2, n), b = cross(n, dp1); float de = dot(dp1, a); de = abs(de) < 1e-14 ? 1e-14 : de;\n"
  "      vec3 gu = (a*d1.x + b*d2.x)/de, gv = (a*d1.y + b*d2.y)/de; vec2 st = vec2(dot(gu, W), dot(gv, W))*mat.y/(max(-dot(W, n), okno ? 0.34 : 0.10)*length(gv)); float th = okno ? 0.34 : 0.13;\n"
  "      const vec2 c = vec2(0.5, 0.389); float z0 = 0.0, z = 0.0; vec2 s = uv.xy;\n"
  "      float ns = (TIER > 1 ? 1.0 : 0.5)*mix(34.0, 14.0, clamp(-dot(W, n), 0.0, 1.0)); for (float i = 0.0; i < ns; i += 1.0) { z = min((i + 0.6)/(ns - 0.6), 1.0); s = c + (uv.xy + st*z - c)*(mat.w/(mat.w + mat.y*z)); float h = textureGrad(uTex, vec3(clamp(s, 0.004, 0.996), uv.z), d1, d2).a;\n"
  "        if (h <= z && z - h < th) { /* towar ma grubość ok. 8 cm: za nim promień leci dalej */\n"
  "          for (int k = 0; k < 5; k++) { float m = (z0 + z)*0.5; s = c + (uv.xy + st*m - c)*(mat.w/(mat.w + mat.y*m)); if (textureGrad(uTex, vec3(clamp(s, 0.004, 0.996), uv.z), d1, d2).a <= m) z = m; else z0 = m; }\n"
  "          s = c + (uv.xy + st*z - c)*(mat.w/(mat.w + mat.y*z)); break; }\n"
  "        z0 = z; }\n"
  "      if (mat.y > 0.8) s = 1.0 - abs(1.0 - mod(s, 2.0)); /* daleki widok za oknem: poza brzegiem lustro, nie smuga */\n"
  "      t = textureGrad(uTex, vec3(clamp(s, 0.004, 0.996), uv.z), d1, d2); }\n"
  "#endif\n"
  "    if (frm < 0.5) { t.a = 0.95; mat.yw = vec2(0.0); if (okno) t.rgb = mix(t.rgb, fr.rgb*pow(vCol.rgb, vec3(0.4545)), fr.a); } else mat.yw = vec2(1.0, 0.0); }\n"
  "  if ((vFlags & 1) != 0 && uGlass <= 0.0 && t.a < 0.5) discard;\n"
  "  if (kind == 11) { bool lying = (vFlags & 16) == 0; float n = lying ? vnoise(vUV.xy*31.0 + floor(vPos.xz*0.7)*3.7)*0.35 + vnoise(vUV.xy*83.0)*0.65 : vnoise(vUV.xy*23.0 + floor(vPos.xz*0.7)*3.7)*0.75 + vnoise(vUV.xy*61.0)*0.25; if (lying ? n > uLeaf.z*1.15 : n < uLeaf.y*1.15 - 0.08) discard; /* każde drzewo żółknie w swoim tempie i na swój kolor */\n"
  "    float h = vnoise(vPos.xz*0.19 + 3.0), g = vnoise(vPos.zx*0.27 + 41.0), k = lying ? 0.97 : clamp(uLeaf.x*2.2 - clamp((h - 0.5)*2.0 + 0.5, 0.0, 1.0)*1.1 - (n - 0.45)*0.6, 0.0, 1.0), l = dot(t.rgb, vec3(0.30, 0.60, 0.10)); g = clamp((g - 0.5)*1.9 + 0.5 + (n - 0.5)*0.35, 0.0, 1.0);\n"
  "    vec3 au = g < 0.5 ? mix(vec3(1.30, 1.08, 0.46), vec3(1.40, 0.88, 0.38), g*2.0) : mix(vec3(1.40, 0.88, 0.38), vec3(1.16, 0.58, 0.38), g*2.0 - 1.0); if (lying) au *= 0.74; t.rgb = mix(t.rgb, min(l*au*1.68 + au*0.04, 1.0), k); kind = 0; }\n"
  "  float drop = 0.0, film = 0.0; vec2 dg = vec2(0.0);\n"
  "  if (uGlass > 0.0 && uGW.x > 0.01) { vec4 w = pane(vUV.xy, uGW.x); dg = w.xy; drop = w.z; film = w.w; }\n"
  "  vec3 alb = pow(t.rgb, vec3(2.2)) * (okno && frm < 0.5 ? vec3((vFlags & 64) != 0 ? mix(0.42, 1.0, uNight) : 1.0) : vCol.rgb) * uTint.rgb;\n"
  "  float gloss = ((vFlags & 1) != 0) ? 0.2 : t.a, glass = 0.0, emv = vCol.a*(1.0 - frm);\n"
  "  if (kind == 12) { /* sprzęt barwiony w grze: faktura ma średnią 0.5, a alfa mówi, czy to część A (barwa wierzchołka), czy B (barwa w vL2: 5-6-5), i niesie połysk obu */\n"
  "    float k = smoothstep(0.35, 0.65, t.a), q = floor(vL2 + 0.5); vec3 cb = pow(vec3(floor(q/2048.0)/31.0, mod(floor(q/32.0), 64.0)/63.0, mod(q, 32.0)/31.0), vec3(2.2));\n"
  "    alb = 2.0*pow(t.rgb, vec3(2.2))*mix(cb, vCol.rgb, k)*uTint.rgb; gloss = k > 0.5 ? clamp((t.a - 0.65)/0.35, 0.0, 1.0) : clamp(1.0 - t.a/0.35, 0.0, 1.0); kind = 0; }\n"
  "  if (kind == 2) { /* skóra: alfa = włoski (brwi, zarost, linia włosów) w tonie z vCol.a */\n"
  "    vec3 hc = emv < 0.5 ? mix(vec3(0.010, 0.007, 0.006), vec3(0.23, 0.115, 0.045), emv*2.0) : mix(vec3(0.09, 0.085, 0.08), vec3(0.50, 0.49, 0.47), emv*2.0 - 1.0);\n"
  "    alb = mix(alb, hc*(0.35 + 0.65*dot(vCol.rgb, vec3(0.4))), t.a); gloss = mix(0.44, 0.10, t.a); emv = 0.0;\n"
  "    if ((vFlags & 256) != 0) alb *= uFlush > 0.0 ? mix(vec3(1.0), vec3(1.10, 0.78, 0.74), uFlush) : mix(vec3(1.0), vec3(0.88, 0.95, 0.96), -uFlush); } /* rumieniec albo bladość */\n"
  "  if (kind == 2) { float ly = dot(alb, vec3(0.34, 0.52, 0.14)); alb = mix(ly*vec3(1.12, 0.99, 0.80), alb, 0.56); } /* cera matowa, bez różu */\n"
  "  if ((vFlags & 512) != 0 && !gl_FrontFacing) { if (kind == 2) discard; alb *= kind == 4 ? 0.62 : mix(0.40, 0.88, smoothstep(0.06, 0.26, dot(alb, vec3(0.333)))); } /* podszewka: wnętrze rękawa, kołnierza, fryzury */\n"
  "  float iris = 0.0; if (kind == 10) { vec2 q = (fract(vUV.xy*2.0) - 0.5)*2.1277; iris = smoothstep(0.54, 0.47, length(q)); gloss = 0.94; } /* oko: mokra gałka z tęczówką pod rogówką */\n"
  "  if (kind == 4) { if (emv > 0.27 && t.a < emv*2.0 - 0.5) discard; emv = 0.0; gloss = 0.42; } /* włosy: alfa = wysokość pasma, próg z wierzchołka rozcina brzeg fryzury na kosmyki */\n"
  "  if (kind == 9) { /* elewacja z daleka: alfa = udział szyby w pikselu; roletę, firankę i światło każde okno losuje samo, więc wzór się nie powtarza */\n"
  "    vec2 cw = vUV.xy*8.0, ci = floor(cw), cf = cw - ci; float fw = max(max(abs(dFdx(cw.x)), abs(dFdy(cw.x))), max(abs(dFdx(cw.y)), abs(dFdy(cw.y)))), av = smoothstep(0.35, 1.1, fw), g = clamp(t.a*1.15 - 0.06, 0.0, 1.0), h1 = hash(ci + 3.7), h2 = hash(ci*1.7 + 11.3), h3 = hash(ci*2.3 + 29.1);\n"
  "    float bl = mix(step(1.0 - (0.18 + 0.55*h2)*step(0.38, h1), cf.y), 0.32, av), li = mix(step(0.70, h3), 0.30, av); vec3 gl = mix(vec3(0.020, 0.026, 0.032)*(0.7 + 0.9*h1), mix(vec3(0.34, 0.29, 0.20), vec3(0.40, 0.38, 0.33), h3)*0.62, bl*0.85);\n"
  "    gl = mix(gl, mix(vec3(1.0, 0.60, 0.25), vec3(1.0, 0.76, 0.46), h2)*(0.62 + 0.38*bl), li*uNight); alb = mix(alb/max(1.0 - g*0.92, 0.12), gl, g); if (g > 0.94) alb = gl; emv = g*li*0.27*uNight; glass = g > 0.5 && li*uNight < 0.5 ? 1.0 : 0.0; gloss = mix(0.18, 0.92, g*g); }\n"
  "  if (kind == 9) {} else if ((vFlags & 128) != 0 && t.a > 0.7) { alb = mix(vec3(0.022, 0.028, 0.035)*(0.6 + t.b), alb, uNight); glass = 1.0; gloss = 0.94; }\n"
  "  if (kind != 9 && (vFlags & 128) != 0 && glass < 0.5) emv = 0.0; /* świeci szyba, nie rama */\n"
  "  if (kind == 6) glass = 1.0;\n"
  "  vec3 Ng = dot(vNrm, vNrm) > 1e-10 ? normalize(vNrm) : vec3(0.0, 1.0, 0.0); if (!gl_FrontFacing) Ng = -Ng;\n"
  "#if TIER > 0\n"
  "  if ((vFlags & 512) != 0 && kind != 4) { /* ubranie w ruchu: gdzie materiał się złożył (pacha, zgięcie łokcia), wygładzona normalna pamięta pozę spoczynkową i łapie słońce z niewłaściwej strony; tam liczy się prawdziwa powierzchnia */\n"
  "    vec3 g = cross(dp1, dp2); float gl = dot(g, g); if (gl > 1e-24) { g *= inversesqrt(gl); if (dot(g, vRel) > 0.0) g = -g; Ng = normalize(mix(g, Ng, smoothstep(0.20, 0.72, dot(g, Ng)))); } }\n"
  "#endif\n"
  "  vec3 V = uCam - vPos; float dist = length(V); V /= max(dist, 1e-4); if (dist < uNearCut) discard;\n"
  "  float emis = emv * (((vFlags & 64) != 0 && kind != 9) ? uNight : 1.0);\n"
  "  if ((vFlags & 2) != 0) { frag = vec4(alb * (1.0 + emis*6.0), 1.0); return; }\n"
  "  if ((vFlags & 96) == 96) { /* rurka neonu i żarówka szyldu (kx_neon): uv.y = grupa biegnących świateł + faza mrugania */\n"
  "    float ph = fract(vUV.y), ch = floor(vUV.y), q = 1.0, c = (vFlags & 1024) != 0 ? 0.80 : max(dot(Ng, V), 0.0); vec3 g = vCol.rgb;\n"
  "    if (ph > 0.003 && fract(uTime*0.13 + ph*37.0) < 0.22) q = fract(sin(floor(uTime*11.0)*12.9898 + ph*78.2)*437.58) > 0.45 ? 1.0 : 0.10; if (ch > 0.5) q *= fract(uTime*1.3 - ch/3.0) < 0.5 ? 1.0 : 0.14;\n"
  "    vec3 col = (g*mix(1.3, 4.2, c*c) + vec3(0.55)*c*c*c*c)*uNight*q + (g*0.45 + 0.10)*(uAmbSky*0.55 + uSunCol*max(dot(Ng, uSunDir), 0.0)*0.35)*(1.0 - 0.6*uNight*q); if ((vFlags & 1024) != 0) col *= clamp(vLn.x*vLn.x*1.15, 0.12, 1.0);\n"
  "    frag = vec4(mix(col, uFogCol, (1.0 - exp(-dist*uFogDens*0.35))*0.85), 1.0); return; }\n"
  "  if ((vFlags & 32) != 0) { float f = 0.75 + 0.25*sin(uTime*13.0+vPos.x*5.0)*sin(uTime*7.3+vPos.z*3.0); frag = vec4(alb*4.0*f, 1.0); return; }\n"
  "  /* normalna z mapy; styczne z pochodnych ekranowych, więc siatki nie muszą ich przechowywać */\n"
  "  vec3 N = Ng, tb = vec3(0.0);\n"
  "#if TIER > 0\n"
  "  vec2 nm = texture(uNrm, uv).rg*2.0 - 1.0039; if (mx > 0.004) nm = mix(nm, textureGrad(uNrm, vec3(uv2, vL2), dp1.xz*m2.x*0.5, dp2.xz*m2.x*0.5).rg*2.0 - 1.0039, mx); nm *= mat.y;\n"
  "  if ((vFlags & 256) != 0 && kind == 2) { /* twarz z bliska: pory i zmarszczki, które robi mimika */\n"
  "    if (uFcL.y >= 0.0) nm += (texture(uNrm, vec3(uv.xy*vec2(11.0, 7.0), uFcL.y)).rg*2.0 - 1.0039)*(0.30*smoothstep(0.99, 0.86, uv.y)); /* ku szyi gaśnie: niżej jest zwykła skóra */\n"
  "    if (uFcL.x >= 0.0) { vec3 wq = vec3(uv.xy, uFcL.x); float wk = dot(texture(uTex, wq), uFcW); if (wk > 0.01) { vec2 wn = texture(uNrm, wq).rg*2.0 - 1.0039; nm += wn*wk; alb *= 1.0 - min(0.45, wk*0.55*length(wn))*vec3(0.75, 1.0, 1.0); } } }\n"
  "  { vec3 a = cross(dp2, Ng), b = cross(Ng, dp1), T = a*d1.x + b*d2.x, B = a*d1.y + b*d2.y; if (!gl_FrontFacing) { T = -T; B = -B; }\n"
  "    float im = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-24)); tb = B*im;\n"
  "    if (mat.y > 0.0) N = normalize(Ng*sqrt(max(1.0 - dot(nm, nm), 0.06)) + T*im*nm.x - B*im*nm.y); }\n"
  "#endif\n"
  "  vec3 dD = vec3(0.0, 1.0, 0.0), dl = vec3(0.0); vec2 dO = vec2(0.0);\n"
  "  if (drop > 0.0) { vec2 e1 = dFdx(vUV.xy), e2 = dFdy(vUV.xy); vec3 a = cross(dp2, Ng), b = cross(Ng, dp1), T = a*e1.x + b*e2.x, B = a*e1.y + b*e2.y; float im = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-24)); vec3 o = (T*dg.x + B*dg.y)*im;\n"
  "    N = normalize(Ng + o*0.9); dD = normalize(-V - o*1.25); dO = vec2(dot(o, uScX), dot(o, uScY)); } /* kropla to mała soczewka: u góry widać w niej ziemię, u dołu niebo */\n"
  "  int rm = -1; vec4 rg = vec4(0.0); if (uRmN > 0) { vec2 rq; rm = roomAt(uViewModel == 1 ? uCam : vPos + Ng*0.02, rq); if (rm >= 0) rg = roomLight(rm, rq, uViewModel == 1 ? vec3(0.0) : N); }\n"
  "  bool oo = uOut > 0.5 && rm < 0; vec3 rday = (uAmbSky*1.04 + uAmbGround*0.54 + uSunCol*0.15)*rg.a, rlamp = rg.rgb*1.5; /* pokój w otwartym świecie: światło z okien i z lamp */\n"
  "  bool world = uViewModel == 0 && oo, leaf = (vFlags & 16) != 0, water = (vFlags & 8) != 0;\n"
  "  if (mat.w > 0.0) { /* plamy i zabrudzenia w skali metrów rozbijają powtarzalność kafla */\n"
  "    vec2 q = abs(Ng.y) > 0.6 ? vPos.xz : vec2(vPos.x + vPos.z, vPos.y);\n"
  "    float m = TIER > 0 ? vnoise(q*0.37)*0.6 + vnoise(q*1.7 + 7.0)*0.4 : vnoise(q*0.6); alb *= 1.0 + (m - 0.5)*mat.w; gloss *= 1.0 + (0.5 - m)*mat.w*0.7; }\n"
  "  if (world && kind == 0 && glass < 0.5 && (vFlags & 1) == 0) gloss = min(gloss, 0.30); /* na dworze drewno i farba dawno straciły połysk: czoła słupków nie świecą niebem */\n"
  "  float rough = clamp(1.0 - gloss, 0.04, 1.0), wet = 0.0, pud = 0.0, sn = 0.0, sky1 = 1.0; bool ground = kind == 5 || kind == 8;\n"
  "  if (world && !water && (uWet > 0.001 || uSnow > 0.001)) {\n"
  "    float up = smoothstep(0.55, 0.92, Ng.y); if (!leaf) sky1 = openSky(vPos + Ng*0.09, fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))))*6.2831); /* pod daszkiem i wiaduktem sucho */\n"
  "    if (uSnow > 0.001 && kind != 2) { vec2 sq = mat2(0.8, 0.6, -0.6, 0.8)*vPos.xz; float n = kind == 7 ? 0.42 : TIER == 0 ? vnoise(sq*3.1)*0.7 + 0.28 : vnoise(sq*2.3)*0.40 + vnoise(vPos.xz*7.1)*0.25 + vnoise(sq*23.0)*0.17 + vnoise(vPos.xz*0.31)*0.45;\n"
  "      sn = smoothstep(0.0, 0.30, uSnow*(kind == 5 ? 1.15 : 1.75) - n + (N.y - 1.0)*2.2 - (1.0 - uSnow)*0.35) * smoothstep(0.35, 0.75, Ng.y) * smoothstep(0.15, 0.75, sky1); if (leaf) sn = max(sn, uSnow*0.55*smoothstep(-0.2, 0.7, Ng.y)); }\n"
  "    float lum = dot(t.rgb, vec3(0.33)); vec3 pd = uPud > 0.001 && ground && Ng.y > 0.9 ? puddle(vPos.xz, lum, smoothstep(0.93, 0.995, Ng.y)) : vec3(0.0);\n"
  "    pud = pd.x*(1.0 - sn)*smoothstep(0.2, 0.7, sky1);\n"
  "    wet = max(uWet*mix(0.40, 1.0, up)*(0.10 + 0.90*sky1), pd.y*min(uPud*3.0, 1.0)*sky1)*(1.0 - sn)*(glass > 0.5 ? 0.0 : 1.0);\n"
  "    /* woda w porach: ciemniej i gładziej (asfalt najbardziej), pod taflą kałuży znika faktura podłoża */\n"
  "    float por0 = kind == 1 || kind == 7 ? 0.94 : ground ? 0.50 : 0.66; alb *= mix(1.0, por0, wet)*(1.0 - pud*0.30);\n"
  "    float rw = kind == 1 || kind == 7 ? rough : kind == 5 ? 0.24 + 0.22*rough + 0.10*lum : ground ? 0.30 + 0.34*rough : 0.42 + 0.44*rough; rough = mix(rough, min(rough, rw), wet); rough = mix(rough, 0.05, pud);\n"
  "    N = normalize(mix(N, Ng, max(pud*0.97, wet*(ground ? 0.45 : 0.2))));\n"
  "    if (TIER > 0 && pud > 0.05 && dist < 26.0) { float nr = 1.0 - smoothstep(12.0, 26.0, dist); vec2 g = uRain > 0.01 ? drops(vPos.xz*5.0)*0.22*nr*uRain : vec2(0.0);\n"
  "      if (pd.z > 0.1 && uRain > 0.05) { /* rynsztok: zmarszczki płyną do kratki */ vec2 fd = pd.z < 0.4 ? vec2(1.0, 0.0) : pd.z < 0.65 ? vec2(-1.0, 0.0) : pd.z < 0.9 ? vec2(0.0, 1.0) : vec2(0.0, -1.0); float al = dot(vPos.xz, fd), ac = dot(vPos.xz, vec2(-fd.y, fd.x));\n"
  "        vec2 q = vec2(al*4.5 - uTime*(1.1 + uRain), ac*17.0); g += (fd*(vnoise(q) - 0.5)*0.10 + vec2(-fd.y, fd.x)*(vnoise(q + 9.0) - 0.5)*0.16)*nr*min(uRain*1.6, 1.0); }\n"
  "      g += (vec2(vnoise(vPos.xz*3.1 + uTime*0.6*uWind), vnoise(vPos.xz*3.1 + 17.0 - uTime*0.5*uWind)) - 0.5)*0.035*uWind*nr; N = normalize(N + vec3(g.x, 0.0, g.y)*pud); }\n"
  "    if (kind == 5 && sn > 0.0) { float sl = vnoise(vPos.xz*vec2(3.1, 3.1) + 9.0)*0.6 + vnoise(vPos.xz*13.0)*0.4; wet = max(wet, sn*0.8); alb = mix(alb, vec3(0.30, 0.30, 0.31), sn*(0.35 + 0.45*sl)); sn *= 0.25 + 0.55*sl*sl; } /* rozjeżdżona breja */\n"
  "    if (sn > 0.0) { alb = mix(alb, vec3(0.80, 0.84, 0.90)*(0.9 + 0.1*(TIER > 0 ? vnoise(vPos.xz*31.0) : 0.5)), sn); rough = mix(rough, 0.72, sn); if (kind == 1 || kind == 7) kind = 0;\n"
  "#if TIER > 0\n"
  "      vec2 g = vec2(vnoise(vPos.xz*5.0 + 3.0) - 0.5, vnoise(vPos.xz*5.0 + 31.0) - 0.5); N = normalize(mix(N, normalize(Ng + vec3(g.x, 0.0, g.y)*0.35), sn));\n"
  "#endif\n"
  "    }\n"
  "  }\n"
  "  if (water) { rough = 0.06;\n"
  "    float wk = 0.085/(1.0 + dist*0.05); vec2 w = vPos.xz;\n"
  "    vec2 g = vec2(cos(w.x*1.7 + w.y*0.6 + uTime*1.1) + 0.7*cos(w.x*3.9 - w.y*2.3 + uTime*1.9), cos(w.y*1.9 - w.x*0.8 + uTime*0.9) + 0.7*cos(w.y*4.3 + w.x*2.7 - uTime*1.6));\n"
  "    g += (vec2(vnoise(w*2.6 + uTime*0.35), vnoise(w*2.6 + 17.0 - uTime*0.3)) - 0.5)*2.2; N = normalize(vec3(g.x*wk, 1.0, g.y*wk)); }\n"
  "  /* drobna faktura widziana z daleka zamienia się w chropowatość (bez iskrzenia) */\n"
  "  if (TIER > 0) { vec3 nx = dFdx(N), ny = dFdy(N); float v = min(0.5*(dot(nx, nx) + dot(ny, ny)), 0.18); rough = sqrt(sqrt(clamp(rough*rough*rough*rough + v*v + v*0.12, 0.0, 1.0))); }\n"
  "  float a = max(rough*rough, 0.0025), nv = max(dot(N, V), 0.001);\n"
  "  float metal = kind == 1 ? 1.0 : 0.0, por = 1.0 - 0.82*smoothstep(0.50, 0.92, rough)*(1.0 - metal), se = 0.0; /* trawa, ziemia, mur: pory gaszą odblask */\n"
  "  if ((kind == 8 || (kind == 0 && Ng.y > 0.6)) && world && glass < 0.5) por *= mix(mix(0.30, 0.03, 1.0 - nv*nv), 1.0, max(max(pud, wet), sn)); /* suche źdźbła i żwir cieniują same siebie: pod słońce nie bieleją jak tafla */\n"
  "  if (kind == 2) por *= clamp(dot(vCol.rgb, vec3(0.75)), 0.12, 1.0); /* pod brzegiem włosów i w fałdach skóra nie łapie odblasku słońca ani nieba */\n"
  "   vec3 F0 = mix(vec3(kind == 2 ? 0.028 : mix(0.04, 0.022, max(pud, wet*float(ground)))), alb, metal), dif = alb*(1.0 - metal);\n"
  "  vec3 amb = mix(uAmbGround, uAmbSky, N.y*0.5 + 0.5);\n"
  "  float rsh = 1.0; if (uOut < 0.5 && uViewModel == 0) { rsh = 1.0 - (1.0 - roomShadow(vPos, Ng))*smoothstep(-0.35, 0.5, Ng.y); amb *= 0.34 + 0.66*rsh; }\n"
  "  if (rm >= 0) amb = rday*(0.86 + 0.14*N.y) + rlamp*(0.66 + 0.34*N.y);\n"
  "  if (kind == 6) amb = uAmbSky*0.62;\n"
  "  vec3 col = dif*amb, wrap = kind == 2 ? vec3(0.34, 0.18, 0.12) : kind == 3 ? vec3(0.10) : kind == 10 ? vec3(0.30, 0.22, 0.20) : vec3(0.0);\n"
  "  bool skin = kind == 2; vec3 Nr = skin ? normalize(mix(N, Ng, 0.72)) : N, Ns = skin ? normalize(mix(N, Ng, 0.38)) : N; /* skóra: światło rozchodzi się pod powierzchnią, czerwone najdalej */\n"
  "  if (kind == 10) Nr = Ns = normalize(mix(N, N - 1.7*(N - V*dot(N, V)), iris)); /* tęczówka jest wklęsła: jaśnieje po stronie przeciwnej do światła */\n"
  "  if (kind == 6) dif = vec3(0.0); /* wystawa ma światło wypalone: słońce i lampy dają tylko odblask na szybie */\n"
  "  float ndR = dot(N, uSunDir), nd = max(ndR, 0.0);\n"
  "  float sh = uOut < 0.5 ? 1.0 : uViewModel == 1 ? sunShadow(uCam, vec3(0.0, 1.0, 0.0))*0.62 : uViewModel == 0 ? sunShadow(vPos, leaf ? uSunDir : Ng) : 1.0;\n"
  "#if TIER > 0\n  if (uCSh > 0.0 && uSkyK > 0.5) sh *= mix(1.0, cloudSun(vPos), uCSh); else /* cień tych samych chmur, które widać na niebie */\n#endif\n"
  "  if (uCSh > 0.0) { vec2 q = (vPos.xz + uSunDir.xz*vPos.y)*0.011 + uTime*vec2(0.010, 0.004)*(0.4 + uWind); sh *= 1.0 - uCSh*smoothstep(0.52, 0.72, vnoise(q)*0.72 + (TIER > 0 ? vnoise(q*2.7) : 0.5)*0.28); } /* cienie chmur suną po mieście */\n"
  "  if (leaf) { float hl = ndR*0.5 + 0.5, bl = max(dot(-V, uSunDir), 0.0); col += uSunCol*sh*dif*(0.12 + 0.80*hl*hl); /* korona jako bryła; pod słońce liście świecą */\n"
  "    col += uSunCol*sh*dif*vec3(1.15, 1.25, 0.55)*pow(bl, 5.0)*0.9; }\n"
  "  else { vec3 dl3 = clamp((vec3(dot(Nr, uSunDir), dot(Ns, uSunDir), ndR) + wrap)/(1.0 + wrap), 0.0, 1.0); if (skin) dl3 *= sqrt(dl3); col += uSunCol*(skin ? pow(vec3(sh), vec3(0.55, 0.90, 1.0)) : vec3(sh))*dif*dl3; /* brzeg cienia na skórze jest cieplejszy */\n"
  "    if (kind == 4) { if (TIER > 0) col += uSunCol*sh*hairSpec(tb, N, V, uSunDir, alb, t.r)*smoothstep(-0.2, 0.5, ndR); }\n"
  "    else if (TIER > 0 || rough < 0.6) col += uSunCol*sh*por*(skin ? spec(normalize(mix(N, Ng, 0.35)), V, uSunDir, nd, nv, a, F0)*0.55 + spec(Ns, V, uSunDir, nd, nv, a*0.42, F0)*0.10 : spec(N, V, uSunDir, nd, nv, max(a, 0.004), F0)); }\n"
  "  uvec4 lq = rm < 0 && uOut > 0.5 ? lampCell(vPos, 0) : uvec4(0u); /* 0..15 światła ruchome i domowe, 16..23 latarnie i neony z siatki */\n"
  "  for (int i=0;i<(TIER == 0 ? 20 : 24);i++){ vec4 lP, lC, lD; vec3 L; float d, at;\n"
  "    if (i < 16) { if (i >= uNL) { i = 15; continue; } lD = uLDir[i]; if (int(lD.w) != rm + 1) continue; /* przez ścianę nie świeci */\n"
  "      lP = uLPos[i]; L = lP.xyz - vPos; d = length(L); if (d >= lP.w) continue; lC = uLCol[i]; L /= d; at = 1.0 - d/lP.w; at *= at; at /= (1.0 + d*d*0.09); at *= mix(1.0, rsh, 0.85*smoothstep(0.0, 0.5, L.y));\n"
  "      if (lC.w < 0.999) { float cs = dot(-L, lD.xyz); at *= smoothstep(lC.w, mix(lC.w, 1.0, 0.45), cs); if (at <= 0.0) continue; } }\n"
  "    else { if (i == 20) lq = lampCell(vPos, 1); uint id = lq[i & 3]; if (id == 0u) break; lampAt(id, lP, lC, lD); L = lP.xyz - vPos; d = length(L); if (d >= lP.w) continue; L /= d; at = lampFall(lP, lC, lD, L, d); if (at*(lC.r + lC.g + lC.b) < 0.004) continue; }\n"
  "    float lr = dot(N, L), ln = max(lr, 0.0);\n"
  "    if (drop > 0.0) { float q = max(dot(dD, L), 0.0); q *= q; q *= q; q *= q; dl += lC.rgb*at*q*q*2.5; } /* lampa zapala się w kropli */\n"
  "    vec3 c = clamp((vec3(dot(Nr, L), dot(Ns, L), lr) + wrap)/(1.0 + wrap), 0.0, 1.0); if (skin) c *= sqrt(c); c *= dif;\n"
  "#if TIER > 0\n"
  "    if (kind == 4) c += hairSpec(tb, N, V, L, alb, t.r)*0.8*smoothstep(-0.2, 0.5, lr);\n"
  "    else if (ln > 0.0) c += por*spec(N, V, L, ln, nv, max(a, uOut < 0.5 ? 0.045 : 0.012), F0); /* żarówka ma rozmiar: odblask nie bywa punktem */\n"
  "#endif\n"
  "    col += lC.rgb*at*c;\n"
  "  }\n"
  "  if (kind == 3) col += alb*amb*pow(1.0 - nv, 3.0)*0.9; /* meszek tkaniny */\n"
  "  if (kind == 10) { col += alb*amb*iris*0.9; vec3 q = normalize(V + vec3(0.0, 0.62, 0.0) + normalize(vec3(V.z, 0.001, -V.x))*0.34); col += (amb*1.5 + uSunCol*0.10)*smoothstep(0.978, 0.990, dot(normalize(V + q), Ng))*dot(vCol.rgb, vec3(0.333)); } /* błysk w oku: w rogówce zawsze odbija się jakieś okno albo niebo */\n"
  "  if (skin) col += alb*amb*pow(1.0 - nv, 4.0)*0.45*por;\n"
  "  if (!leaf) { vec3 R = reflect(-V, N), ec; float up1 = smoothstep(0.5, 0.85, Ng.y);\n"
  "    if (rm >= 0) ec = (rday + rlamp)*(0.45 + 0.75*smoothstep(-0.4, 0.8, R.y))*(metal > 0.5 ? vec3(1.02, 0.97, 0.88) : vec3(1.02, 0.86, 0.66))*mix(metal > 0.5 ? 0.9 : 0.34, metal > 0.5 ? 0.6 : 0.16, smoothstep(0.15, 0.60, rough)); /* sufit i ściany są ciemniejsze od okien: matowa podłoga ich nie odbija */\n"
  "    else if (uOut > 0.5) { ec = mix(skyc(vec3(R.x, abs(R.y), R.z)), uAmbGround, smoothstep(0.02, -0.35, R.y)*(water ? 0.0 : 1.0)); ec = mix(ec, amb, water ? 0.0 : smoothstep(0.10, 0.52, rough)); /* matowa powierzchnia nie pokazuje kształtu chmur */ ec *= 0.45 + 0.55*sh; if (uViewModel == 0 && (glass > 0.5 || ((kind == 7 || kind == 1) && rough < 0.32))) { ec = TIER > 0 ? street(vPos, R) : mix(uAmbGround*0.30 + uAmbSky*0.10, ec, smoothstep(0.05, 0.65, R.y)); if (kind != 6 && glass < 0.5) ec = mix(ec, uAmbGround*0.24 + uSunCol*0.025*sh, smoothstep(0.03, -0.10, R.y)); }\n"
  "      if (wet > 0.0 && uViewModel == 0 && glass < 0.5 && kind != 7 && kind != 1) { vec3 we = uSSRon > 0.5 || TIER == 0 ? wetEnv(R) : street(vPos, vec3(R.x, abs(R.y), R.z)); ec = mix(ec, mix(we, amb*0.6, rough*rough), wet*up1); } /* mokra ulica nisko odbija kamienice, nie samo niebo */\n"
  "    } /* lakier i chrom: ulica, niebo i jezdnia */\n"
  "    else { float w = R.y*0.5 + 0.5; ec = mix(uAmbGround, uAmbSky, w)*(0.75 + 1.4*(1.0 - rough)*smoothstep(0.2, 0.9, w))*(0.25 + 0.75*rsh)*vec3(1.02, 0.86, 0.66); } /* odbija się ciepły sufit i ściany */\n"
  "    if (water) ec *= 0.62 + 0.38*smoothstep(0.02, 0.45, R.y); /* nad brzegiem stoi miasto */\n"
  "    vec3 E = envF(F0, rough, nv)*por; if (kind == 10) E *= mix(0.55, 0.16, iris)*dot(vCol.rgb, vec3(0.333)); /* powieka i rzęsy zasłaniają niebo, więc widać tęczówkę, a nie okolicę */\n"
  "    if (water) col = col*0.5 + ec*E*1.1 + uSunCol*sh*pow(max(dot(R, uSunDir), 0.0), 220.0)*1.4; else { col += ec*E*(kind == 4 ? 0.35 : 1.0); se = E.g*wet*up1; } }\n"
  "  col += alb * emis * 4.0;\n"
  "  float fogF = 0.0;\n"
  "  vec3 fogc = uSkyK > 0.5 ? mix(uFogCol, skyl(vec3(-V.x, 0.035 + 0.5*max(-V.y, 0.0), -V.z), 4.0), 0.80) : uFogCol + uSunCol * uOut * 0.16 * pow(max(dot(-V, uSunDir), 0.0), 6.0);\n"
  "  if ((vFlags & 4) == 0) { fogF = 1.0 - exp(-pow(dist*uFogDens, 1.4)); col = mix(col, fogc, fogF); }\n"
  "  else { fogF = 1.0 - exp(-dist*uFogDens*0.35); col = mix(col, uFogCol, fogF*0.85); }\n"
  "  if ((vFlags & 1024) != 0) col = mix(fogc*0.62, col, clamp(max(vLn.x*1.25, 1.0 - 12.0*(vPos.y - uCam.y)/max(dist, 0.1)), 0.45, 1.0)); /* pod niebem jaśnieje, na tle ziemi zostaje ciemny */\n"
  "  if (uViewModel == 2) col = pow(col / (col + 0.6) * 1.5, vec3(1.0/2.2));\n"
  "  /* alfa dla odbić ekranowych (SSR): > 1 mokra nawierzchnia, część całkowita = odbijalność*31, ułamek = chropowatość; < 0 podłoga we wnętrzu i woda, siła */\n"
  "  float refl = 0.0;\n"
  "  if (uOut < 0.5 && uViewModel == 0) refl = -clamp(gloss*1.6 - 0.5, 0.0, 0.5)*smoothstep(0.9, 0.98, Ng.y)*(1.0 - fogF);\n"
  "  else if (water) refl = -0.75*(1.0 - fogF);\n"
  "  else if (world && glass < 0.5) { se = min(se, 1.0)*(1.0 - fogF); if (se > 0.012) refl = floor(clamp(se*31.0 + 0.5, 1.0, 31.0)) + clamp(rough, 0.0, 1.0)*0.96; }\n"
  "  if (any(isnan(col))) col = vec3(0.0);\n"
  "  if (uGlass > 0.0 && (vFlags & 1) != 0) { float a = 1.0 - pow(1.0 - clamp(t.a*0.74, 0.0, 0.96), 1.0/max(nv, 0.35)), k = a*(1.0 - fogF); frag = vec4(min(col + alb*uAmbSky*0.34, vec3(64.0))*k, k); return; } /* firanka: nitka przepuszcza dzień z dworu, spomiędzy nitek widać ulicę */\n"
  "  if (uGlass > 0.0) { float k = 1.0 - fogF, f = clamp(uGlass + 0.9*pow(1.0 - nv, 4.0), 0.0, 0.92); col *= k; if (uGW.x > 0.0 && !gl_FrontFacing) { col *= 0.15; f = uGlass*0.5; } /* od środka odbija się ciemna kabina */\n"
  "    if (film > 0.0) { vec3 fc = uAmbSky*0.30 + uSunCol*0.03; float a = film*0.13*k; col = col*(1.0 - a) + fc*a; f = f*(1.0 - a) + a; }\n"
  "#if TIER > 0\n    if (uScR.w > 0.5 && film > 0.0) { /* przez krople i warstwę wody widać prawdziwą ulicę: w kropli odwróconą, w warstwie wody rozmazaną */\n"
  "      vec2 u = gl_FragCoord.xy*uScR.xy, z = vec2(vnoise(vUV.xy*46.0 + vec2(0.0, uGW.y*20.0)), vnoise(vUV.xy*46.0 + vec2(17.0, uGW.y*20.0))) - 0.5; float fa = film*0.62*k; vec3 bg = vec3(0.0); for (int i = 0; i < 4; i++) { vec2 j = vec2(i < 2 ? 1.0 : -1.0, i % 2 == 0 ? 1.0 : -1.0)*0.0035; bg += min(textureLod(uScn, clamp(u + (z*0.030 + j)*uScR.zz*vec2(1.0/uScR.z, 1.0), 0.002, 0.998), 0.0).rgb, vec3(12.0))*0.25; }\n"
  "      col = col*(1.0 - fa) + bg*fa; f = f*(1.0 - fa) + fa; if (drop > 0.0) { float m = dot(dO, dO); vec2 r = clamp(u - dO*(0.16 + 0.10*m)*vec2(1.0/uScR.z, 1.0), 0.002, 0.998); vec3 rc = min(textureLod(uScn, r, 0.0).rgb, vec3(16.0))*(1.06 - 0.62*smoothstep(0.45, 1.0, m)) + dl + (uAmbSky*0.35 + uSunCol*0.25)*smoothstep(0.80, 0.97, dot(normalize(vec3(-dO*1.1, 0.75)), normalize(vec3(0.35, -0.62, 0.70)))); float a = drop*0.94*k; col = col*(1.0 - a) + rc*a; f = f*(1.0 - a) + a; } }\n    else\n#endif\n"
  "    if (drop > 0.0) { vec3 rc = mix(uAmbGround*0.22 + uAmbSky*0.05, skyc(vec3(dD.x, abs(dD.y), dD.z))*0.85, smoothstep(-0.12, 0.34, dD.y)) + dl; float a = drop*0.62*k; col = col*(1.0 - a*0.6) + rc*a; f = f*(1.0 - a) + a; }\n"
  "    frag = vec4(min(col, vec3(64.0)), f*(film > 0.0 ? 1.0 : k)); return; }\n"
  "  frag = vec4(min(col, vec3(512.0)), uViewModel == 2 ? 1.0 : (uViewModel == 1 ? 0.0 : refl));\n"
  "}\n";

static const char *VS_FULL =
  "#version 330 core\n"
  "out vec2 vUV;\n"
  "void main(){ vec2 p = vec2((gl_VertexID<<1)&2, gl_VertexID&2); vUV = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); }\n";

/* ---- przebieg cieni: tylko głębia (liście i siatki z testem alfa) */
static const char *VS_SHADOW =
  "#version 330 core\n"
  "layout(location=0) in vec3 aPos; layout(location=2) in vec3 aUV; layout(location=4) in vec4 aBF;\n"
  "uniform mat4 uVP; uniform mat4 uModel; uniform mat4 uBones[" KX_STR(KX_MAX_BONES) "]; uniform float uTime;\n"
  "/* miękki skinning do czterech kości; numery kości, których nie wysłano, idą na kości zastępcze (daleka postać: palce razem z dłonią) */\n"
  "layout(location=5) in vec4 aSk; uniform ivec4 uFold;\n"
  "int bi(float f){ int i = int(f); return i < uFold.x ? i : i < uFold.y ? uFold.z : uFold.w; }\n"
  "mat4 skin(){ if (aBF.x > 251.5) return uBones[0]; mat4 M = uBones[bi(aBF.x)]; float a = aBF.w, b = aSk.z + aSk.w; if (a + b > 0.0) { M = M*((255.0 - a - b)/255.0) + uBones[bi(aBF.z)]*(a/255.0); if (b > 0.0) M += uBones[bi(aSk.x)]*(aSk.z/255.0) + uBones[bi(aSk.y)]*(aSk.w/255.0); } return M; }\n"
  GLSL_DRAPE
  "out vec3 vUV; flat out int vFlags;\n"
  "void main(){ vec3 p = aPos; int fl = int(aBF.y); if ((fl & 16) != 0) p.x += sin(uTime*1.3 + aPos.y*2.0 + aPos.z) * 0.02 * aPos.y;\n"
  "  mat4 M = skin();\n"
  "  vUV = aUV; vFlags = fl; gl_Position = uVP * uModel * (uDr.z > 0.5 ? vec4(drape(M, aPos, (M*vec4(p, 1.0)).xyz), 1.0) : M * vec4(p, 1.0)); }\n";
static const char *FS_SHADOW =
  "#version 330 core\n"
  "in vec3 vUV; flat in int vFlags; uniform sampler2DArray uTex; uniform float uFall; /* opadłe liście nie rzucają cienia */\n"
  "void main(){ if ((vFlags & 40) != 0) discard; if ((vFlags & 1) != 0) { if (texture(uTex, vUV).a < 0.5) discard; if ((vFlags & 16) != 0 && uFall > 0.0 && fract(sin(dot(floor(vUV.xy*26.0), vec2(12.9898, 78.233)))*43758.5) < uFall) discard; } }\n";

static const char *VS_GLOW =
  "#version 330 core\n"
  "layout(location=0) in vec3 aPos; layout(location=1) in vec2 aCorner; layout(location=2) in vec4 aCol;\n"
  "uniform mat4 uVP; uniform vec3 uRight, uUp, uOrg;\n"
  "out vec2 vC; out vec4 vCol;\n"
  "void main(){ vC = aCorner; vCol = aCol; vec3 p = aPos + (uRight*aCorner.x + uUp*aCorner.y) * abs(aCol.a); gl_Position = uVP*vec4(p - uOrg,1.0); }\n";
static const char *FS_GLOW =
  "#version 330 core\n"
  "in vec2 vC; in vec4 vCol; out vec4 frag;\n"
  "void main(){ float r = length(vC); if (r >= 1.0) discard; float a;\n"
  "  if (vCol.a < 0.0) { float R = -vCol.a; a = 0.09/(r*R + 0.09) - 0.09/(R + 0.09); a *= 1.0 - r*r; } /* powietrze wokół lampy: całka światła wzdłuż wzroku maleje jak 1/odległość */\n"
  "  else { float e = 1.0 - r*r; a = e*e*(0.72*exp(-r*r*14.0) + 0.09/(r*r*9.0 + 0.32)); } /* jasny rdzeń i miękki ogon, bez widocznego brzegu krążka */\n"
  "  frag = vec4(vCol.rgb * a, 1.0); }\n";

static const char *FS_BRIGHT =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc, uAd; uniform float uExp; out vec4 frag;\n"
  "void main(){ vec2 px = 1.0/vec2(textureSize(uSrc,0)); float ex = uExp*texelFetch(uAd, ivec2(0), 0).r;\n"
  "  vec3 c = (texture(uSrc, vUV+px*vec2(-0.5,-0.5)).rgb + texture(uSrc, vUV+px*vec2(0.5,-0.5)).rgb + texture(uSrc, vUV+px*vec2(-0.5,0.5)).rgb + texture(uSrc, vUV+px*vec2(0.5,0.5)).rgb)*0.25*ex;\n"
  "  float l = max(c.r, max(c.g, c.b)); float k = max(l - 1.0, 0.0) / max(l, 1e-4);\n"
  "  vec3 o = min(c * k, vec3(40.0)); if (any(isnan(o))) o = vec3(0.0);\n"
  "  frag = vec4(o, 1.0); }\n";
static const char *FS_BLUR =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc; uniform vec2 uDir; out vec4 frag;\n"
  "void main(){ vec2 px = uDir/vec2(textureSize(uSrc,0));\n"
  "  vec3 c = texture(uSrc, vUV).rgb*0.2270270;\n"
  "  c += (texture(uSrc, vUV+px*1.3846153).rgb + texture(uSrc, vUV-px*1.3846153).rgb)*0.3162162;\n"
  "  c += (texture(uSrc, vUV+px*3.2307692).rgb + texture(uSrc, vUV-px*3.2307692).rgb)*0.0702702;\n"
  "  frag = vec4(c, 1.0); }\n";
static const char *FS_DOWN =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc; out vec4 frag;\n"
  "void main(){ frag = vec4(texture(uSrc, vUV).rgb, 1.0); }\n";
/* oko: średnia jasność kadru (środek waży więcej) -> mnożnik ekspozycji, wygładzony w czasie; 1 piksel, bez czytania z GPU */
static const char *FS_ADAPT =
  "#version 330 core\n"
  "uniform sampler2D uSrc, uPrev; uniform float uExp, uDt, uKey; uniform vec3 uLim; out vec4 frag;\n"
  "void main(){ float s = 0.0, w = 0.0; for (int y = 0; y < 9; y++) for (int x = 0; x < 16; x++) {\n"
  "  vec2 p = (vec2(x, y) + 0.5)/vec2(16.0, 9.0), q = (p - vec2(0.5, 0.45))*vec2(1.0, 1.2); float k = exp(-dot(q, q)*5.0); vec3 c = textureLod(uSrc, p, 0.0).rgb;\n"
  "  float l = dot(c, vec3(0.2126, 0.7152, 0.0722))*uExp; if (!(l >= 0.0)) l = 0.0; s += k*log2(clamp(l, 0.004, 4.0)); w += k; }\n"
  "  float t = clamp(exp2((log2(uKey) - s/w)*uLim.z), uLim.x, uLim.y), p = texelFetch(uPrev, ivec2(0), 0).r;\n"
  "  if (!(p > 0.01)) p = t; float r = t < p ? 2.6 : 1.1; frag = vec4(mix(p, t, uDt < 0.0 ? 1.0 : 1.0 - exp(-uDt*r)), 0.0, 0.0, 1.0); }\n";
static const char *FS_FINAL =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc; uniform sampler2D uB1; uniform sampler2D uB2; uniform sampler2D uB3; uniform sampler2D uAd;\n"
  "uniform float uExp, uBloom, uTime, uSat, uWarm, uVig, uFlash, uFxaa, uSharp; uniform vec2 uRes;\n"
  "uniform sampler2D uDofT; uniform vec4 uDof;\n"
  "out vec4 frag;\n"
  "/* AgX: krzywa kliszy filmowej w przestrzeni logarytmicznej; światła bledną jak na taśmie, zamiast się przesycać */\n"
  "vec3 agx(vec3 v){\n"
  "  v = mat3(0.842479062, 0.0423282423, 0.0423756549, 0.0784336, 0.878468636, 0.0784336, 0.0792237451, 0.0791661275, 0.879142974)*max(v, vec3(1e-7));\n"
  "  vec3 x = clamp((log2(v) + 12.47393)/16.5, 0.0, 1.0), x2 = x*x, x4 = x2*x2;\n"
  "  x = 15.5*x4*x2 - 40.14*x4*x + 31.96*x4 - 6.868*x2*x + 0.4298*x2 + 0.1191*x - 0.00232;\n"
  "  x = pow(max(x, vec3(0.0)), vec3(1.36)); float l = dot(x, vec3(0.2126, 0.7152, 0.0722)); x = l + (x - l)*1.10;\n"
  "  x = mat3(1.19687900, -0.0528968518, -0.0529716355, -0.0980208811, 1.15190313, -0.0980434501, -0.0990297441, -0.0989611768, 1.15107367)*x;\n"
  "  return pow(clamp(x, 0.0, 1.0), vec3(2.2)); }\n"
  "float hash(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }\n"
  "float lum(vec3 x){ x *= uExp; x = x/(x + 0.6); return dot(x, vec3(0.299,0.587,0.114)); }\n"
  "/* FXAA (wariant „console”): wygładza krawędzie za ułamek kosztu MSAA */\n"
  "vec3 srcAA(vec2 uv){\n"
  "  vec3 m = texture(uSrc, uv).rgb; if (uFxaa < 0.5) return m;\n"
  "  vec2 tx = 1.0/vec2(textureSize(uSrc, 0));\n"
  "  vec3 cNW = texture(uSrc, uv+vec2(-1.0,-1.0)*tx).rgb, cNE = texture(uSrc, uv+vec2(1.0,-1.0)*tx).rgb, cSW = texture(uSrc, uv+vec2(-1.0,1.0)*tx).rgb, cSE = texture(uSrc, uv+vec2(1.0,1.0)*tx).rgb;\n"
  "  float lNW = lum(cNW), lNE = lum(cNE), lSW = lum(cSW), lSE = lum(cSE), lM = lum(m);\n"
  "  float mn = min(lM, min(min(lNW,lNE), min(lSW,lSE))), mx = max(lM, max(max(lNW,lNE), max(lSW,lSE)));\n"
  "  if (mx - mn < max(0.04, mx*0.125)) return max(m + (m - (cNW + cNE + cSW + cSE)*0.25)*uSharp, 0.0); /* obraz powiększony z mniejszej skali odzyskuje fakturę */\n"
  "  vec2 d = vec2(-((lNW+lNE)-(lSW+lSE)), (lNW+lSW)-(lNE+lSE));\n"
  "  float red = max((lNW+lNE+lSW+lSE)*0.03125, 1.0/128.0);\n"
  "  d = clamp(d / (min(abs(d.x), abs(d.y)) + red), -8.0, 8.0) * tx;\n"
  "  vec3 a = 0.5*(texture(uSrc, uv + d*(1.0/3.0-0.5)).rgb + texture(uSrc, uv + d*(2.0/3.0-0.5)).rgb);\n"
  "  vec3 b = a*0.5 + 0.25*(texture(uSrc, uv - d*0.5).rgb + texture(uSrc, uv + d*0.5).rgb);\n"
  "  float lb = lum(b); return (lb < mn || lb > mx) ? a : b;\n"
  "}\n"
  "void main(){\n"
  "  vec3 c = srcAA(vUV);\n"
  "  if (uDof.y > 0.0) { /* głębia ostrości: rozmyty kadr z r_dof tam, gdzie krążek rozproszenia jest większy od piksela */\n"
  "    vec4 b = texture(uDofT, vUV); c = mix(c, b.rgb, smoothstep(0.05, 0.38, b.a)); }\n"
  "  c *= uExp * texelFetch(uAd, ivec2(0), 0).r;\n"
  "  vec3 b = texture(uB1, vUV).rgb*0.5 + texture(uB2, vUV).rgb*0.35 + texture(uB3, vUV).rgb*0.3;\n"
  "  c += b * uBloom;\n"
  "  c = agx(c*2.05);\n"
  "  float l = dot(c, vec3(0.299,0.587,0.114));\n"
  "  c = mix(vec3(l), c, uSat);\n"
  "  c *= mix(vec3(1.0), vec3(1.06,1.0,0.88), uWarm);\n"
  "  c = mix(c, c*vec3(0.92,0.97,1.08), (1.0-l)*0.35*uWarm);\n"
  "  vec2 q = vUV - 0.5; float v = 1.0 - dot(q,q)*uVig*1.6; c *= clamp(v, 0.0, 1.0);\n"
  "  c += uFlash;\n"
  "  c = pow(clamp(c,0.0,1.0), vec3(1.0/2.2));\n"
  "  c += (hash(vUV*uRes + fract(uTime)*91.0) - 0.5) * 0.028;\n"
  "  frag = vec4(c, 1.0);\n"
  "}\n";


/* ---- głębia ostrości: krążki rozproszenia w połowie rozdzielczości; ostry pierwszy plan nie rozlewa się na tło */
static const char *FS_DOF =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc, uDepth; uniform vec4 uDof; uniform vec2 uRes; uniform float uLim; out vec4 frag;\n"
  "float zv(vec2 uv){ return uDof.w / (texture(uDepth, uv).r*2.0 - 1.0 + uDof.z); }\n"
  "float coc(float z){ float k = (z - uDof.x)/max(z, 0.05); return clamp((k > 0.0 ? k : -k*0.8) * uDof.y - 0.05, 0.0, 1.0); }\n"
  "void main(){\n"
  "  float z0 = zv(vUV), c0 = coc(z0); vec3 s = min(texture(uSrc, vUV).rgb, vec3(uLim)); float w = 1.0, cm = c0;\n"
  "  float rad = 0.017, asp = uRes.y/uRes.x;\n"
  "  for (int i = 0; i < 22; i++) {\n"
  "    float r = sqrt((float(i) + 0.5)/22.0), a = float(i)*2.39996; vec2 uv = vUV + vec2(cos(a)*asp, sin(a))*r*rad;\n"
  "    float z = zv(uv), c = coc(z); if (z > z0) c = min(c, c0*1.6 + 0.02);\n"
  "    float k = smoothstep(r - 0.12, r + 0.12, c); s += min(texture(uSrc, uv).rgb, vec3(uLim))*k; w += k; if (z < uDof.x) cm = max(cm, c*k*0.9);\n"
  "  }\n"
  "  frag = vec4(s/w, cm);\n"
  "}\n";

/* ---- post: odbicia ekranowe (SSR) na mokrych powierzchniach + cienie kontaktowe (SSAO) */
static const char *FS_POST =
  "#version 330 core\n"
  "in vec2 vUV; uniform sampler2D uSrc; uniform sampler2D uDepth;\n"
  "uniform mat4 uProj, uInvProj, uView, uInvView; uniform vec2 uRes; uniform float uTime, uSSR, uAO, uSpace2, uRain; uniform vec3 uAmbSky, uAmbGround, uSkyTop, uSkyHor;\n"
  "out vec4 frag;\n"
  "float hash(vec2 p){ p = fract(p*vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y)*p.y); }\n"
  GLSL_DROPS GLSL_WETENV
  "vec3 vpos(vec2 uv){ float d = texture(uDepth, uv).r; vec4 p = uInvProj * vec4(uv*2.0-1.0, d*2.0-1.0, 1.0); return p.xyz/p.w; }\n"
  "void main(){\n"
  "  vec4 src = texture(uSrc, vUV); vec3 col = src.rgb; float refl = src.a;\n"
  "  float d0 = texture(uDepth, vUV).r;\n"
  "  if (d0 >= 0.99999) { frag = vec4(col, 1.0); return; }\n"
  "  vec3 P = vpos(vUV);\n"
  "  float jit = hash(vUV*uRes + fract(uTime)*17.0);\n"
  "  if (uAO > 0.0 && -P.z > 0.15 && -P.z < 32.0) {\n"
  "    vec3 cx = cross(dFdx(P), dFdy(P));\n"
  "    vec3 N = dot(cx, cx) > 1e-14 ? normalize(cx) : vec3(0.0, 0.0, 1.0);\n"
  "    if (dot(N, P) > 0.0) N = -N;\n"
  "    float rad = 0.32, occ = 0.0;\n"
  "    float rpx = rad * uProj[1][1] / -P.z * 0.5;\n"
  "    for (int i = 0; i < 8; i++) {\n"
  "      float a = (float(i) + jit) * 2.39996; float r = (float(i) + 0.5) / 8.0;\n"
  "      vec2 o = vec2(cos(a), sin(a)) * r * rpx * vec2(uRes.y/uRes.x, 1.0);\n"
  "      vec3 S = vpos(vUV + o); vec3 v = S - P; float dl = length(v);\n"
  "      occ += max(dot(N, v/max(dl,1e-4)) - 0.12, 0.0) * (1.0 - smoothstep(rad*0.6, rad*2.0, dl));\n"
  "    }\n"
  "    float ao = clamp(1.0 - occ/8.0 * 2.2, 0.0, 1.0); if (isnan(ao)) ao = 1.0;\n"
  "    ao = mix(ao, 1.0, smoothstep(22.0, 32.0, -P.z));\n"
  "    col *= mix(1.0, ao, uAO * 0.85);\n"
  "  }\n"
  "  vec3 base = col;\n"
  "  if (uSSR > 0.0 && (refl > 1.0 || refl < -0.05)) { /* > 1: mokra ulica (odbijalność i chropowatość), < 0: podłoga wnętrza i woda (siła) */\n"
  "    bool st0 = refl > 1.0; float e0 = floor(refl)/31.0, ro = st0 ? fract(refl)/0.96 : 0.0, far = -P.z;\n"
  "    vec3 W = (uInvView * vec4(P, 1.0)).xyz, nw = vec3(0.0, 1.0, 0.0);\n"
  "    if (!st0) nw += vec3(sin(W.x*3.1 + uTime*0.5), 0.0, cos(W.z*2.7))*0.012; else if (ro < 0.12 && far < 26.0) { vec2 g = uRain > 0.01 ? drops(W.xz*5.0)*0.22*uRain*(1.0 - smoothstep(12.0, 26.0, far)) : vec2(0.0); nw += vec3(g.x, 0.0, g.y); }\n"
  "    vec3 N = normalize((uView * vec4(normalize(nw)*vec3(uSpace2, 1.0, uSpace2), 0.0)).xyz), V = normalize(P), R = reflect(V, N);\n"
  "    vec3 pos = P; float st = 0.14 + jit*0.1, len = 0.0, fadeI = 0.0; vec2 huv = vec2(-1.0);\n"
  "    for (int i = 0; i < 22; i++) {\n"
  "      pos += R * st; len += st; st *= 1.17;\n"
  "      vec4 c = uProj * vec4(pos, 1.0); vec2 uv = c.xy/c.w*0.5+0.5;\n"
  "      if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0 || pos.z > -0.05) break;\n"
  "      float sz = vpos(uv).z;\n"
  "      if (pos.z < sz && sz - pos.z < 0.3 + st*1.5) {\n"
  "        vec3 a = pos - R*st, b = pos;\n"
  "        for (int k = 0; k < 4; k++) { vec3 m = (a+b)*0.5; vec4 cm = uProj*vec4(m,1.0); vec2 um = cm.xy/cm.w*0.5+0.5; if (m.z < vpos(um).z) b = m; else a = m; }\n"
  "        vec4 cb = uProj*vec4(b,1.0); huv = cb.xy/cb.w*0.5+0.5; fadeI = 1.0 - pow(float(i)/22.0, st0 ? 3.0 : 1.0); break;\n"
  "      }\n"
  "    }\n"
  "    if (huv.x >= 0.0 && huv.x <= 1.0 && huv.y >= 0.0 && huv.y <= 1.0) {\n"
  "      vec2 ed = smoothstep(0.0, 0.12, huv) * smoothstep(0.0, 0.12, 1.0-huv); vec3 hc;\n"
  "      if (!st0) { hc = texture(uSrc, huv).rgb; if (any(isnan(hc)) || any(isinf(hc))) hc = vec3(0.0); hc = min(hc, vec3(6.0));\n"
  "        float k = -refl * ed.x * ed.y * fadeI * mix(0.3, 1.0, pow(1.0 - max(dot(-V, N), 0.0), 4.0)); col = mix(col, hc, k*0.45) + hc * k * 0.35; }\n"
  "      else { /* chropowata woda: odbicie rozmywa się z odległością i wyciąga w pionowe smugi */\n"
  "        float sp = ro*ro*len/(len + far), sy = sp*2.2*uProj[1][1]*0.5, lod = clamp(log2(1.0 + sp*uRes.y*0.22), 0.0, 5.0); hc = vec3(0.0); float w = 0.0;\n"
  "        for (int k = -2; k <= 2; k++) { vec2 u = huv + vec2(0.0, (float(k) + (jit - 0.5)*0.9)*0.5*sy); if (u.y < 0.0 || u.y > 1.0) continue; float g = exp(-float(k*k)*0.35); hc += min(textureLod(uSrc, u, lod).rgb, vec3(24.0))*g; w += g; }\n"
  "        hc /= max(w, 1e-3); if (any(isnan(hc)) || any(isinf(hc))) hc = vec3(0.0);\n"
  "        vec3 RW = normalize(mat3(uInvView)*R); col = max(col + (hc - mix(wetEnv(RW), uAmbSky*0.35, ro*ro))*e0*ed.x*ed.y*fadeI, vec3(0.0)); }\n"
  "    }\n"
  "  }\n"
  "  if (any(isnan(col)) || any(isinf(col))) col = base;\n"
  "  if (any(isnan(col)) || any(isinf(col))) col = vec3(0.0);\n"
  "  frag = vec4(min(col, vec3(256.0)), 1.0);\n"
  "}\n";

/* ---- stożki światła: addytywne, jaśniejsze przy osi i przy źródle */
static const char *VS_CONE =
  "#version 330 core\n"
  "layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec4 aCol;\n"
  "uniform mat4 uVP; uniform vec3 uCam; out vec4 vCol; out float vF;\n"
  "void main(){ vec3 V = normalize(uCam - aPos); vF = pow(abs(dot(normalize(aNrm), V)), 1.6); vCol = aCol;\n"
  "  float dc = length(uCam - aPos); vF *= smoothstep(1.6, 4.5, dc) * exp(-dc*0.02); gl_Position = uVP*vec4(aPos - uCam,1.0); }\n";
static const char *FS_CONE =
  "#version 330 core\n"
  "in vec4 vCol; in float vF; out vec4 frag;\n"
  "void main(){ float h = clamp(vCol.a, 0.0, 1.0); frag = vec4(vCol.rgb * vF * pow(1.0-h, 1.8) * 0.16, 0.0); }\n";

/* ---- kłęby pary i dymu: miękkie, półprzezroczyste, z szumem */
#define MARKMAX 1024 /* odcinki śladów na ziemi i dziur po kulach w jednej klatce */
static const char *VS_PUFF =
  "#version 330 core\n"
  "layout(location=0) in vec3 aPos; layout(location=1) in vec2 aCorner; layout(location=2) in vec4 aCol; layout(location=3) in float aSize; layout(location=4) in float aSeed;\n"
  "uniform mat4 uVP; uniform vec3 uRight, uUp, uOrg; out vec2 vC; out vec4 vCol; out float vSeed;\n"
  "void main(){ vC = aCorner; vCol = aCol; vSeed = aSize < 0.0 ? aSize : aSeed; vec3 p = aPos + (uRight*aCorner.x + uUp*aCorner.y)*max(aSize, 0.0); gl_Position = uVP*vec4(p - uOrg,1.0); }\n";
static const char *FS_PUFF =
  "#version 330 core\n"
  "in vec2 vC; in vec4 vCol; in float vSeed; uniform float uTime; out vec4 frag;\n"
  "float hash(vec2 p){ return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453); }\n"
  "float vn(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f); return mix(mix(hash(i), hash(i+vec2(1,0)), f.x), mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y); }\n"
  "void main(){\n"
  "  if (vSeed < -19.5) { float s = -vSeed*5.3, w = abs(vC.x), t = vC.y, F = vSeed < -39.5 ? 3.2 : 1.0, n = vn(vec2(vC.x*2.6*F + s, t*(F > 2.0 ? 1.6 : 5.0) - uTime*5.5))*0.55 + vn(vec2(vC.x*5.5*F - s, t*(F > 2.0 ? 4.0 : 13.0) - uTime*13.0))*0.45, br = clamp(t, 0.0, 1.0);\n" /* struga wody: przy wylocie zwarta, dalej rwie się na krople */
  "    float k = smoothstep(0.10 + 0.42*br, 0.42 + 0.34*br, n)*(1.0 - smoothstep(0.45, 1.0, w)); frag = vec4(vCol.rgb*(0.72 + 0.65*n), min(k, 1.0)*vCol.a); return; }\n"
  "  if (vSeed < -1.5) { float q = -vSeed - 2.0, kd = floor(q), s = fract(q)*37.0, r = length(vC), a = atan(vC.y, vC.x); if (r > 1.0) discard;\n" /* ślady po kulach (RD_*) */
  "    float j = vn(vec2(cos(a), sin(a))*2.2 + s) - 0.5, j2 = vn(vec2(cos(a), sin(a))*5.0 + s*3.0) - 0.5; vec3 c; float k;\n"
  "    if (kd < 0.5) { float R = r + j*0.55 + j2*0.25; k = 1.0 - smoothstep(0.52, 0.80, R); float h = 1.0 - smoothstep(0.16, 0.26, r + j2*0.10); c = mix(vCol.rgb*(0.80 + 0.5*vn(vC*9.0 + s) + 0.25*vC.y), vec3(0.012), max(h, smoothstep(0.5, 0.1, R)*0.35)); }\n"
  "    else if (kd < 1.5) { float h = 1.0 - smoothstep(0.24, 0.31, r + j2*0.06), rim = smoothstep(0.24, 0.34, r)*(1.0 - smoothstep(0.42, 0.62, r + j*0.35)); k = max(max(h, rim*0.95), (1.0 - smoothstep(0.4, 1.0, r))*0.35); c = mix(mix(vec3(0.02), vCol.rgb*(0.8 + 0.7*vC.y), rim), vec3(0.006), h); }\n"
  "    else if (kd < 2.5) { vec2 g = vec2(vC.x*0.55, vC.y*1.7); float R = length(vec2(vC.x*1.9, vC.y*0.75)) + (vn(vec2(vC.x*14.0, vC.y*2.0) + s) - 0.5)*0.55, h = 1.0 - smoothstep(0.20, 0.30, r + j2*0.12); k = max(1.0 - smoothstep(0.35, 0.62, R), h); c = mix(vCol.rgb*(0.75 + 0.6*vn(vec2(g.x*22.0, g.y*2.0) + s)), vec3(0.010), h); }\n"
  "    else if (kd < 3.5) { float n = 9.0 + floor(fract(s)*5.0), sect = a/6.2832*n + j*0.55*r, ln = abs(fract(sect) - 0.5)*2.0*6.2832/n*r*0.5, len = 0.45 + 0.55*hash(vec2(floor(sect), s)), ray = (1.0 - smoothstep(0.004, 0.020, ln))*(1.0 - smoothstep(len*0.6, len, r));\n"
  "      float rg = (1.0 - smoothstep(0.006, 0.022, abs(r - 0.26 - j*0.10)))*step(0.42, vn(vec2(a*2.0, s))) + (1.0 - smoothstep(0.005, 0.018, abs(r - 0.50 - j2*0.14)))*step(0.60, vn(vec2(a*2.6, s + 7.0))), h = 1.0 - smoothstep(0.070, 0.095, r + j2*0.03), fr = (1.0 - smoothstep(0.09, 0.24, r))*(0.45 + 0.4*vn(vC*24.0));\n"
  "      k = max(max(ray, rg)*0.62, max(fr, h)); c = mix(vCol.rgb, vec3(0.008), h); }\n"
  "    else if (kd < 4.5) { float R = r + j*0.7 + j2*0.5; k = 1.0 - smoothstep(0.50, 0.62, R); c = vCol.rgb*(0.75 + 0.5*vn(vC*6.0 + s)); }\n"
  "    else { k = (1.0 - smoothstep(0.1, 1.0, r))*(0.6 + 0.4*vn(vC*3.0 + s)); c = vCol.rgb; }\n"
  "    frag = vec4(c, k*vCol.a); return; }\n"
  "  if (vSeed < 0.0) { float w = abs(vC.x), k = (1.0 - smoothstep(0.62, 1.0, w)) * (0.62 + 0.38*vn(vec2(vC.x*5.0, vC.y*1.6))) * (0.75 + 0.25*vn(vec2(vC.x*2.0, vC.y*9.0))); frag = vec4(vCol.rgb, k*vCol.a); return; }\n" /* ślad na ziemi */
  "  if (vSeed >= 2.0) { float s = vSeed*13.7, y = vC.y*0.5 + 0.5, t = uTime*(2.6 + fract(s)), n = vn(vec2(vC.x*1.7 + s, vC.y*1.3 - t))*0.62 + vn(vec2(vC.x*3.6 - s, vC.y*2.6 - t*1.7))*0.38;\n" /* język ognia: zwęża się ku górze, szum płynie w górę i wyrywa strzępy */
  "    float x = vC.x + (vn(vec2(s, y*2.0 - t*0.8)) - 0.5)*0.9*y, w = mix(0.62, 0.16, y)*smoothstep(0.0, 0.16, y), f = 1.0 - abs(x)/max(w, 1e-3) - y*0.55 + (n - 0.45)*1.5; if (f <= 0.0) discard;\n"
  "    vec3 c = mix(vec3(0.55,0.05,0.01), vec3(1.0,0.36,0.05), smoothstep(0.0, 0.42, f)); c = mix(c, vec3(1.0,0.80,0.36), smoothstep(0.45, 1.05, f)); frag = vec4(c*vCol.rgb, smoothstep(0.0, 0.30, f)*vCol.a); return; }\n"
  "  float r = length(vC); if (r > 1.0) discard;\n"
  "  float n = vn(vC*2.5 + vec2(vSeed*7.0, uTime*0.4)) * 0.6 + vn(vC*5.0 - vec2(uTime*0.3, vSeed*3.0)) * 0.4;\n"
  "  float e = 1.0 - r, a = smoothstep(0.0, 0.75, e*(0.55 + n*1.15) - 0.10) * vCol.a; frag = vec4(vCol.rgb*(0.80 + 0.20*vC.y + (n - 0.5)*0.9), clamp(a, 0.0, 1.0)); }\n"; /* kłęby: góra jaśniejsza, wgłębienia ciemniejsze */

char g_glError[1024];
static void gl_err(const char *what, const char *name, const char *log) {
  fprintf(stderr, "%s %s: %s\n", what, name, log);
  if (!g_glError[0]) snprintf(g_glError, sizeof g_glError, "%s %s:\n%s", what, name, log);
}

static unsigned compile(const char *vs, const char *fs, const char *name) {
  unsigned p = glCreateProgram();
  if (KX_ENV("KX_DUMP_SHADERS")) for (int i = 0; i < 2; i++) { /* do sprawdzenia glslangValidatorem: sterowniki bywają bardziej wyrozumiałe niż norma */
    char f[400]; snprintf(f, sizeof f, "%s/%s.%s", KX_ENV("KX_DUMP_SHADERS"), name, i ? "frag" : "vert"); FILE *o = fopen(f, "w"); if (o) { fputs(i ? fs : vs, o); fclose(o); } }
  const char *src[2] = {vs, fs};
  GLenum ty[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
  for (int i = 0; i < 2; i++) {
    unsigned s = glCreateShader(ty[i]);
    glShaderSource(s, 1, &src[i], NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char log[2048];
      glGetShaderInfoLog(s, sizeof log, NULL, log);
      gl_err(i ? "shader fs" : "shader vs", name, log);
    }
    glAttachShader(p, s);
    glDeleteShader(s);
  }
  glLinkProgram(p);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[2048];
    glGetProgramInfoLog(p, sizeof log, NULL, log);
    gl_err("link", name, log);
  }
  return p;
}

static struct {
  unsigned frameNo; V3 eye, eyeV; unsigned world, sky, glow, rain, bright, blur, down, final, post, cone, puff, shadow, dof;
  /* uniformy świata */
  float nsK; /* ostatnio ustawione uNS */
  int wFade, wNear, wVP, wOrg, wModel, wNS, wBones, wTime, wTex, wCam, wNL, wLPos, wLCol, wLDir, wAmbSky, wAmbGround, wSunDir, wSunCol, wFogCol, wFogDens, wWet, wExp, wTint, wVM, wGlass, wND, wDP, wDV, wFN, wFw, wFS, wWr, wFcL, wFlush;
  unsigned worldTex, worldNrm;
  float mat[R_MAXMAT][4]; int matDirty; unsigned matUbo; /* tabela materiałów (r_set_material) w buforze karty */
  /* bufory */
  unsigned msFbo, msColor, msDepth;
  unsigned hdrFbo, hdrTex, hdrDepth; /* hdrDepth: tekstura głębi (SSR, SSAO) */
  unsigned postFbo, postTex;
  unsigned dofFbo, dofTex; int dw, dh; float dofZ, dofK; /* r_dof: odległość ostrości i siła w tej klatce */
  unsigned bFbo[6], bTex[6];
  unsigned adapt, aFbo[2], aTex[2]; int aCur, aSnap; float aTime, aWas; /* adaptacja oka */
  int rw, rh, bw[3], bh[3];
  unsigned emptyVao;
  /* poświaty */
  unsigned glowVao, glowVbo;
  float glowBuf[6 * 9 * 512];
  int nglow;
  /* deszcz */
  unsigned rainVao, rainVbo;
  /* stożki światła i kłęby pary */
  unsigned coneVao, coneVbo, puffVao, puffVbo, markVao, markVbo;
  float coneBuf[48 * 72 * 10], puffBuf[256 * 6 * 11], puffTmp[256 * 6 * 11], markBuf[MARKMAX * 6 * 10];
  int ncone, npuff, nmark;
  int ready;
  REnv env;
  float grade[4];
  int msaaActive;
  /* cienie słońca */
  struct ShadowSet { /* osobno na dworze [0] i dla dwóch pomieszczeń [1], [2]: dwa widoki mogą być w jednym kadrze (r_portal_begin) */
    unsigned smFbo[3], smTex[3]; /* 0 blisko (świat + ruchome), 1 daleko, 2 blisko sam świat (zapamiętany) */
    int smSize, smAge[2], smOk[2]; float smFloor, smK; /* rozmiar mapy; siła cieni (słabnie z zachodem) */
    M4 smVP[2]; V3 smC[2], smDir[2];
  } sh[3];
  int smSet, worldTier;
  unsigned mirFbo, mirTex, mirDepth, mirProg, mirVao, mirVbo; int mirW, mirH, mirOn, mirOk; float mirT; /* lusterko (r_mirror_*) */
  unsigned water, waUnd, waVao, waVbo, waIbo, waMap, waLv, waRip, waFbo, waTex, waDep, waQ; int waTier, waGen, waOn, waQon, waSeen, waCopyW, waCopyH; float waAt, waDry[16][4]; int waNd; /* woda (render_woda.h) */
  int smCasc;                  /* bieżąca kaskada + 1 podczas przebiegu cieni */
  int smModel, smBones, smFold, wFold, wLay, wDr, wDrA, wDrB, smDr, smDrA, smDrB; float fall;
  /* drugi widok w kadrze (r_portal_*) */
  int grOn; /* trawa (render_trawa.h) */
  int poOn; unsigned poProg, poVao, poVbo; REnv poEnv; V3 poCam; M4 poView, poProj, poVP; float poRight[3], poUp[3], poK, poNight; int poSky;
} R;
#define SH R.sh[R.smSet]
static int sm_set(int interior) { return interior < 0 ? 0 : interior > 2 ? 2 : interior; }
static const float SM_R[2] = {21.0f, 84.0f}; /* połówki zasięgu kaskad */

typedef struct { float x, y, z, r, cr, cg, cb, d2, dx, dy, dz, cosOut; } LightRec;
static LightRec lightsAll[512];
static int nLightsAll;

/* lokalizacje uniformów z pamięcią podręczną: nazwy to literały, więc wystarczy porównać wskaźnik */
static struct { unsigned p; const char *n; int loc; } ulC[1024];
static void uloc_forget(void) { memset(ulC, 0, sizeof ulC); } /* po skasowaniu programu: sterownik może oddać ten sam numer */
static int uloc(unsigned p, const char *n) {
  unsigned h = ((unsigned)(size_t)n * 2654435761u ^ p * 40503u) & 511;
  for (int i = 0; i < 512; i++) {
    unsigned k = (h + i) & 511;
    if (ulC[k].n == n && ulC[k].p == p) return ulC[k].loc;
    if (!ulC[k].n) { ulC[k].p = p; ulC[k].n = n; ulC[k].loc = glGetUniformLocation(p, n); return ulC[k].loc; }
  }
  return glGetUniformLocation(p, n);
}

static void destroy_targets(void) {
  if (R.msFbo) { glDeleteFramebuffers(1, &R.msFbo); glDeleteRenderbuffers(1, &R.msColor); glDeleteRenderbuffers(1, &R.msDepth); R.msFbo = 0; }
  if (R.hdrFbo) { glDeleteFramebuffers(1, &R.hdrFbo); glDeleteTextures(1, &R.hdrTex); glDeleteTextures(1, &R.hdrDepth); R.hdrFbo = 0; }
  if (R.postFbo) { glDeleteFramebuffers(1, &R.postFbo); glDeleteTextures(1, &R.postTex); R.postFbo = 0; }
  if (R.dofFbo) { glDeleteFramebuffers(1, &R.dofFbo); glDeleteTextures(1, &R.dofTex); R.dofFbo = 0; }
  for (int i = 0; i < 6; i++) if (R.bFbo[i]) { glDeleteFramebuffers(1, &R.bFbo[i]); glDeleteTextures(1, &R.bTex[i]); R.bFbo[i] = 0; }
}

static unsigned make_tex(int w, int h, GLenum ifmt, GLenum fmt, GLenum type, int filter) {
  unsigned t;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}
enum { GM_SHADOW = KXP_USER, GM_SCENE, GM_SKY, GM_FX, GM_POST, GM_BLOOM, GM_FINAL, GM_UI };
static void gmark(int id); static int skyDone = 1;
#define KX_NIEBO_IMPL
#include "render_niebo.h"

static void create_targets(void) {
  destroy_targets();
  int sc = g_cfg.scale < 40 ? 40 : g_cfg.scale > 100 ? 100 : g_cfg.scale;
  float q = sc / 100.0f, px = (float)g_winW * g_winH; if (g_cfg.maxPix > 0 && px > g_cfg.maxPix) q *= sqrtf(g_cfg.maxPix / px);
  R.rw = (int)(g_winW * q); R.rh = (int)(g_winH * q);
  if (R.rw < 64) R.rw = 64;
  if (R.rh < 64) R.rh = 64;
  /* HDR (rozwiązany) */
  glGenFramebuffers(1, &R.hdrFbo);
  glBindFramebuffer(GL_FRAMEBUFFER, R.hdrFbo);
  R.hdrTex = make_tex(R.rw, R.rh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.hdrTex, 0);
  R.hdrDepth = make_tex(R.rw, R.rh, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, GL_NEAREST);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, R.hdrDepth, 0);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "HDR FBO niekompletny\n");
  /* wynik przebiegu SSR/SSAO */
  glGenFramebuffers(1, &R.postFbo);
  glBindFramebuffer(GL_FRAMEBUFFER, R.postFbo);
  R.postTex = make_tex(R.rw, R.rh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.postTex, 0);
  /* MSAA */
  R.msaaActive = 0;
  if (g_cfg.msaa > 1) {
    GLint maxs = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxs);
    int s = g_cfg.msaa > maxs ? maxs : g_cfg.msaa;
    if (s > 1) {
      glGenFramebuffers(1, &R.msFbo);
      glBindFramebuffer(GL_FRAMEBUFFER, R.msFbo);
      glGenRenderbuffers(1, &R.msColor);
      glBindRenderbuffer(GL_RENDERBUFFER, R.msColor);
      glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_RGBA16F, R.rw, R.rh);
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, R.msColor);
      glGenRenderbuffers(1, &R.msDepth);
      glBindRenderbuffer(GL_RENDERBUFFER, R.msDepth);
      glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_DEPTH24_STENCIL8, R.rw, R.rh);
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, R.msDepth);
      if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) R.msaaActive = 1;
      else { glDeleteFramebuffers(1, &R.msFbo); R.msFbo = 0; }
    }
  }
  /* bloom: 3 poziomy x 2 (ping-pong) */
  int w = R.rw / 2, h = R.rh / 2;
  for (int l = 0; l < 3; l++) {
    if (w < 8) w = 8;
    if (h < 8) h = 8;
    R.bw[l] = w; R.bh[l] = h;
    for (int k = 0; k < 2; k++) {
      int i = l * 2 + k;
      glGenFramebuffers(1, &R.bFbo[i]);
      glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[i]);
      R.bTex[i] = make_tex(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.bTex[i], 0);
    }
    w /= 2; h /= 2;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void r_resize(int w, int h) {
  if (w < 64) w = 64;
  if (h < 64) h = 64;
  g_winW = w; g_winH = h;
  float sx = (float)w / UI_W, sy = (float)h / UI_H;
  g_uiScale = sx < sy ? sx : sy;
  g_uiOffX = (w - UI_W * g_uiScale) * 0.5f;
  g_uiOffY = (h - UI_H * g_uiScale) * 0.5f;
  if (R.ready) create_targets();
}

/* shader świata w wersji g_cfg.tier: poziom jest stałą kompilacji, więc karta nie liczy tego, czego nie widać */
static void world_program(void) {
  int t = g_cfg.tier < 0 ? 0 : g_cfg.tier > 2 ? 2 : g_cfg.tier;
  if (R.world && R.worldTier == t) return;
  size_t n = strlen(FS_WORLD) + 64; char *fs = (char *)malloc(n);
  if (!fs) return;
  const char *body = strchr(FS_WORLD, '\n') + 1;
  snprintf(fs, n, "#version 330 core\n#define TIER %d\n%s", t, body);
  if (R.world) { glDeleteProgram(R.world); uloc_forget(); }
  R.world = compile(VS_WORLD, fs, "world"); { unsigned b = glGetUniformBlockIndex(R.world, "Mater"); if (b != 0xFFFFFFFFu) glUniformBlockBinding(R.world, b, 0); } R.worldTier = t; R.nsK = 0; free(fs);
  unsigned w = R.world;
  R.wVP = uloc(w, "uVP"); R.wOrg = uloc(w, "uOrg"); R.wModel = uloc(w, "uModel"); R.wNS = uloc(w, "uNS"); R.wBones = uloc(w, "uBones"); R.wFold = uloc(w, "uFold"); R.wLay = uloc(w, "uLay"); R.wDr = uloc(w, "uDr"); R.wDrA = uloc(w, "uDrA"); R.wDrB = uloc(w, "uDrB"); R.wTime = uloc(w, "uTime");
  R.wTex = uloc(w, "uTex"); R.wCam = uloc(w, "uCam"); R.wNL = uloc(w, "uNL"); R.wLPos = uloc(w, "uLPos"); R.wLCol = uloc(w, "uLCol"); R.wLDir = uloc(w, "uLDir");
  R.wAmbSky = uloc(w, "uAmbSky"); R.wAmbGround = uloc(w, "uAmbGround"); R.wSunDir = uloc(w, "uSunDir"); R.wSunCol = uloc(w, "uSunCol");
  R.wFogCol = uloc(w, "uFogCol"); R.wFogDens = uloc(w, "uFogDens"); R.wWet = uloc(w, "uWet"); R.wExp = uloc(w, "uExposure");
  /* próbniki od razu na swoich jednostkach: dwa różne rodzaje na jednej to błąd GL przy rysowaniu */
  glUseProgram(w); glUniform1i(uloc(w, "uNrm"), 7); glUniform1i(uloc(w, "uSM0"), 5); glUniform1i(uloc(w, "uSM1"), 6); glUniform1i(uloc(w, "uRn"), 8); glUniform1i(uloc(w, "uGd"), 9); glUniform1i(uloc(w, "uSkyT"), 14); glUniform1i(uloc(w, "uNz"), 15); glUniform1i(uloc(w, "uScn"), 12); glUniform1i(uloc(w, "uRmT"), 13); glUniform1i(uloc(w, "uMor"), 16); glUniform1i(uloc(w, "uLmD"), LAMP_U); glUniform1i(uloc(w, "uLmC"), LAMP_U + 1);
  R.wTint = uloc(w, "uTint"); R.wVM = uloc(w, "uViewModel"); R.wGlass = uloc(w, "uGlass"); R.wNear = uloc(w, "uNearCut"); R.wFade = uloc(w, "uFade"); R.wND = uloc(w, "uND"); R.wDP = uloc(w, "uDP"); R.wDV = uloc(w, "uDV");
  R.wFN = uloc(w, "uFN"); R.wFw = uloc(w, "uFw"); R.wFS = uloc(w, "uFS"); R.wWr = uloc(w, "uFcW"); R.wFcL = uloc(w, "uFcL"); R.wFlush = uloc(w, "uFlush");
}

static void opad_init(void);
static void sky_init(void);
extern const char *const KX_VS_RAIN, *const KX_FS_RAIN;
int r_init(void) {
  world_program();
  R.sky = compile(VS_SKY, FS_SKY, "sky"); sky_init();
  R.glow = compile(VS_GLOW, FS_GLOW, "glow");
  R.rain = compile(KX_VS_RAIN, KX_FS_RAIN, "rain");
  R.bright = compile(VS_FULL, FS_BRIGHT, "bright");
  R.adapt = compile(VS_FULL, FS_ADAPT, "adapt");
  for (int i = 0; i < 2; i++) {
    glGenFramebuffers(1, &R.aFbo[i]); glBindFramebuffer(GL_FRAMEBUFFER, R.aFbo[i]);
    R.aTex[i] = make_tex(1, 1, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.aTex[i], 0);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0); R.aSnap = 1;
  R.blur = compile(VS_FULL, FS_BLUR, "blur");
  R.down = compile(VS_FULL, FS_DOWN, "down");
  R.final = compile(VS_FULL, FS_FINAL, "final");
  R.post = compile(VS_FULL, FS_POST, "post");
  R.dof = compile(VS_FULL, FS_DOF, "dof");
  R.cone = compile(VS_CONE, FS_CONE, "cone");
  R.puff = compile(VS_PUFF, FS_PUFF, "puff");
  R.shadow = compile(VS_SHADOW, FS_SHADOW, "shadow"); opad_init();
  R.smModel = uloc(R.shadow, "uModel"); R.smBones = uloc(R.shadow, "uBones"); R.smFold = uloc(R.shadow, "uFold"); R.smDr = uloc(R.shadow, "uDr"); R.smDrA = uloc(R.shadow, "uDrA"); R.smDrB = uloc(R.shadow, "uDrB");
  glGenVertexArrays(1, &R.coneVao);
  glGenBuffers(1, &R.coneVbo);
  glBindVertexArray(R.coneVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.coneVbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof R.coneBuf, NULL, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 40, (void *)0);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 40, (void *)12);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 40, (void *)24);
  glGenVertexArrays(1, &R.puffVao);
  glGenBuffers(1, &R.puffVbo);
  glBindVertexArray(R.puffVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.puffVbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof R.puffBuf, NULL, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 44, (void *)0);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 44, (void *)12);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 44, (void *)20);
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 44, (void *)36);
  glEnableVertexAttribArray(4); glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, 44, (void *)40);
  glGenVertexArrays(1, &R.markVao);
  glGenBuffers(1, &R.markVbo);
  glBindVertexArray(R.markVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.markVbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof R.markBuf, NULL, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 40, (void *)0);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 40, (void *)12);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 40, (void *)20);
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 40, (void *)36);
  glGenVertexArrays(1, &R.emptyVao);
  /* poświaty */
  glGenVertexArrays(1, &R.glowVao);
  glGenBuffers(1, &R.glowVbo);
  glBindVertexArray(R.glowVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.glowVbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof R.glowBuf, NULL, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * 4, (void *)0);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 9 * 4, (void *)12);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 9 * 4, (void *)20);
  /* deszcz: smuga = 2 trójkąty (6 wierzchołków) na kroplę */
  enum { NDROP = R_NDROP };
  static float seeds[NDROP * 6 * 4];
  unsigned s = 12345;
  for (int i = 0; i < NDROP; i++) {
    float v[4];
    for (int k = 0; k < 4; k++) { s = s * 1664525u + 1013904223u; v[k] = (s >> 8) / 16777216.0f; }
    for (int c = 0; c < 6; c++) memcpy(&seeds[(i * 6 + c) * 4], v, sizeof v);
  }
  glGenVertexArrays(1, &R.rainVao);
  glGenBuffers(1, &R.rainVbo);
  glBindVertexArray(R.rainVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.rainVbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof seeds, seeds, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 16, (void *)0);
  glBindVertexArray(0);
  for (int i = 0; i < R_MAXMAT; i++) if (R.mat[i][0] == 0) R.mat[i][0] = 1;
  R.matDirty = 1;
  R.ready = 1;
  R.grade[0] = 0.92f; R.grade[1] = 1.0f; R.grade[2] = 1.0f; R.grade[3] = 0;
  create_targets();
  d2_tex_init();
  return 0;
}

static int texHalf; /* tekstury świata wysłane w połowie rozmiaru */
/* przełączenie w trakcie gry: karta czyta od mniejszego poziomu (pamięć zwolni się po ponownym starcie) */
static void tex_level(void) {
  static int was; int b = g_cfg.texLow && !texHalf;
  if (b == was || !R.worldTex) return;
  was = b;
  unsigned t[2] = {R.worldTex, R.worldNrm};
  for (int i = 0; i < 2; i++) if (t[i]) { glBindTexture(GL_TEXTURE_2D_ARRAY, t[i]); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BASE_LEVEL, b); }
}
void r_set_world_textures(unsigned arr, unsigned nrm) { R.worldTex = arr; R.worldNrm = nrm; }
void r_set_material(int layer, float uvMul, float nrmK, int kind, float macro) {
  if (layer < 0 || layer >= R_MAXMAT) return;
  R.mat[layer][0] = uvMul; R.mat[layer][1] = nrmK; R.mat[layer][2] = (float)kind; R.mat[layer][3] = macro; R.matDirty = 1;
}

enum { KX_BC3_SRGB = 0x8C4F, KX_BC5_RG = 0x8DBD };
static void texfiltr(void);
static unsigned texarray(int layers, const uint8_t *px, int comp) {
  unsigned t;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D_ARRAY, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  texHalf = g_cfg.texLow != 0;
  int N = TEXSZ >> texHalf;
  if (comp == 2) glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RG8, N, N, layers, 0, GL_RG, GL_UNSIGNED_BYTE, texHalf ? NULL : px);
  else glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, N, N, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, texHalf ? NULL : px);
  if (texHalf) { /* słaba karta: warstwy pomniejszone od razu, ćwierć pamięci */
    uint8_t *q = (uint8_t *)malloc((size_t)N * N * comp);
    for (int l = 0; q && l < layers; l++) {
      const uint8_t *a = px + (size_t)l * TEXSZ * TEXSZ * comp; size_t st = (size_t)TEXSZ * comp;
      for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) for (int k = 0; k < comp; k++) {
        const uint8_t *p = a + (size_t)y * 2 * st + (size_t)x * 2 * comp + k;
        q[((size_t)y * N + x) * comp + k] = (uint8_t)((p[0] + p[comp] + p[st] + p[st + comp] + 2) >> 2);
      }
      glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, l, N, N, 1, comp == 2 ? GL_RG : GL_RGBA, GL_UNSIGNED_BYTE, q);
    }
    free(q);
  }
  glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
  texfiltr(); return t;
}
static void texfiltr(void) {
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
  float an = 0;
  glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &an);
  glGetError();
  if (an > 1) { glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY, an > 8 ? 8 : an); glGetError(); }
}
/* próba na jednym bloku zamiast listy rozszerzeń: sterowniki różnie ją podają. Na rasteryzatorze programowym rozpakowywanie jest wolniejsze od zwykłych tekstur */
int r_texbc_ok(void) {
  const char *e = KX_ENV("KX_BC"), *n = (const char *)glGetString(GL_RENDERER); if (e) { if (!atoi(e)) return 0; } else if (n && (strstr(n, "llvmpipe") || strstr(n, "softpipe") || strstr(n, "GDI Generic"))) return 0;
  static const uint8_t z[16]; unsigned t; int ok = 1; while (glGetError()) {}
  glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t);
  glCompressedTexImage3D(GL_TEXTURE_2D_ARRAY, 0, KX_BC3_SRGB, 4, 4, 1, 0, 16, z); if (glGetError()) ok = 0;
  glCompressedTexImage3D(GL_TEXTURE_2D_ARRAY, 0, KX_BC5_RG, 4, 4, 1, 0, 16, z); if (glGetError()) ok = 0;
  glDeleteTextures(1, &t); return ok;
}
unsigned r_texarray_bc(int layers, int levels, const uint8_t *const *lev, int nrm) {
  unsigned t; texHalf = g_cfg.texLow != 0; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (int l = texHalf; l < levels; l++) { int n = TEXSZ >> l, b = (n + 3) / 4; glCompressedTexImage3D(GL_TEXTURE_2D_ARRAY, l - texHalf, nrm ? KX_BC5_RG : KX_BC3_SRGB, n, n, layers, 0, b * b * 16 * layers, lev[l]); }
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, levels - 1 - texHalf); texfiltr(); return t;
}

unsigned r_texarray(int layers, const uint8_t *rgba) { return texarray(layers, rgba, 4); }
void r_tex_cutout(unsigned arr, int layer, const uint8_t *px) {
  int n = TEXSZ;
  float *a = (float *)malloc(sizeof(float) * 4 * n * n);
  if (!a) return;
  double cov = 0;
  for (int i = 0; i < n * n; i++) {
    for (int k = 0; k < 3; k++) { float v = px[i * 4 + k] / 255.0f; a[i * 4 + k] = v * v; }
    a[i * 4 + 3] = px[i * 4 + 3] / 255.0f;
    cov += px[i * 4 + 3] >= 128;
  }
  cov /= (double)n * n;
  glBindTexture(GL_TEXTURE_2D_ARRAY, arr);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  for (int l = 1; n > 1; l++) {
    n /= 2;
    for (int y = 0; y < n; y++) /* w miejscu: zapis nigdy nie wyprzedza odczytu */
      for (int x = 0; x < n; x++) for (int k = 0; k < 4; k++) {
        const float *q = a + ((size_t)y * 2 * n * 2 + x * 2) * 4 + k;
        a[((size_t)y * n + x) * 4 + k] = (q[0] + q[4] + q[n * 8] + q[n * 8 + 4]) * 0.25f;
      }
    float lo = 0.5f, hi = 8; /* mnożnik alfy, przy którym tyle samo tekseli przechodzi test co na poziomie 0 */
    for (int it = 0; it < 12; it++) {
      float m = (lo + hi) * 0.5f; int c = 0;
      for (int i = 0; i < n * n; i++) c += a[i * 4 + 3] * m >= 0.5f;
      if (c < cov * n * n) lo = m; else hi = m;
    }
    uint8_t *t = (uint8_t *)malloc((size_t)n * n * 4);
    if (!t) break;
    for (int i = 0; i < n * n; i++) {
      for (int k = 0; k < 3; k++) t[i * 4 + k] = (uint8_t)(sqrtf(a[i * 4 + k]) * 255 + 0.5f);
      t[i * 4 + 3] = (uint8_t)(fminf(a[i * 4 + 3] * hi, 1) * 255 + 0.5f);
    }
    if (l >= texHalf) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, l - texHalf, 0, 0, layer, n, n, 1, GL_RGBA, GL_UNSIGNED_BYTE, t);
    free(t);
  }
  free(a);
}
unsigned r_texarray_rg(int layers, const uint8_t *rg) { return texarray(layers, rg, 2); }

unsigned r_tex2d(int w, int h, const uint8_t *rgba, int filter) {
  unsigned t;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}

/* ---------------------------------------------------------------- klatka */
static M4 g_camToWorld;
/* Geometria liczona względem oka: przesunięcie macierzy widoku i modelu znosi się przed mnożeniem, więc kilometry od początku
 * układu cienkie warstwy (szyby na ścianach, napisy na szyldach) dalej wygrywają z tym, na czym leżą. */
static V3 orgW;
static M4 vp_rel(const M4 *proj, const M4 *view) { M4 v = *view; v.m[12] = v.m[13] = v.m[14] = 0; return m4_mul(*proj, v); }
static void vp_send(unsigned prog) { M4 m = vp_rel(&g_proj, &g_view); glUniformMatrix4fv(uloc(prog, "uVP"), 1, GL_FALSE, m.m); glUniform3f(uloc(prog, "uOrg"), g_camPos.x, g_camPos.y, g_camPos.z); }
static void vp_world(const M4 *proj, const M4 *view, V3 eye) { M4 m = vp_rel(proj, view); orgW = eye; glUniform1f(uloc(R.world, "uPix"), 2.0f / (fmaxf(fabsf(proj->m[5]), 0.05f) * (float)(R.rh > 0 ? R.rh : 720))); glUniformMatrix4fv(R.wVP, 1, GL_FALSE, m.m); glUniform3f(R.wOrg, eye.x, eye.y, eye.z); }
static void model_send(const M4 *m) { M4 q = *m; q.m[12] -= orgW.x; q.m[13] -= orgW.y; q.m[14] -= orgW.z; glUniformMatrix4fv(R.wModel, 1, GL_FALSE, q.m); }
M4 r_cam_to_world(void) { return g_camToWorld; }
static float camRight[3], camUp[3];
static int vmActive;

static M4 m4_inverse(M4 m) {
  float *a = m.m, inv[16];
  inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
  inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
  inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
  inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
  inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
  inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
  inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
  inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
  inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
  inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
  inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
  inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
  inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
  inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
  inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
  inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
  float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
  M4 r;
  if (fabsf(det) < 1e-12f) return m4_identity();
  for (int i = 0; i < 16; i++) r.m[i] = inv[i] / det;
  return r;
}

static void opad_uniforms(unsigned p, int un);
#include "render_pokoj.h"
static int ssr_on(void) { return g_cfg.ssr && !R.mirOn && (R.env.interior || R.env.wet > 0.01f); }
static void world_uniforms_env(void) {
  REnv *e = &R.env;
  glUniform3f(R.wAmbSky, e->ambSky[0], e->ambSky[1], e->ambSky[2]);
  glUniform3f(R.wAmbGround, e->ambGround[0], e->ambGround[1], e->ambGround[2]);
  V3 sd = v3norm(v3(e->sunDir[0], e->sunDir[1], e->sunDir[2]));
  glUniform3f(R.wSunDir, sd.x, sd.y, sd.z);
  glUniform3f(R.wSunCol, e->sunCol[0], e->sunCol[1], e->sunCol[2]);
  glUniform3f(R.wFogCol, e->fogCol[0], e->fogCol[1], e->fogCol[2]);
  glUniform1f(R.wFogDens, e->fogDensity);
  glUniform1f(R.wWet, e->interior ? 0 : e->wet);
  glUniform1f(uloc(R.world, "uPud"), e->interior ? 0 : e->puddle);
  glUniform1f(uloc(R.world, "uSnow"), e->interior ? 0 : e->snow);
  glUniform1f(uloc(R.world, "uWind"), e->wind); glUniform3f(uloc(R.world, "uLeaf"), e->leafTurn, e->leafFall, e->leafLitter); R.fall = e->leafFall;
  glUniform1f(uloc(R.world, "uRain"), e->interior ? 0 : e->rain); glUniform1f(uloc(R.world, "uSSRon"), ssr_on() ? 1.0f : 0.0f); opad_uniforms(R.world, 8); rooms_send();
  { float c = e->clouds; glUniform1f(uloc(R.world, "uCSh"), e->interior ? 0 : SK.ready && g_cfg.tier ? 0.85f * (1 - sk_ss(0.70f, 0.95f, c)) * fminf(1, c * 8) : 0.75f * fminf(1, c * 2.6f) * (c > 0.8f ? 0 : 1)); }
  sky_bind(R.world); if (g_cfg.tier) { sky_cloud_uni(R.world, &SK.env); glUniform3f(uloc(R.world, "uSkM"), 0.0019f, SK.wx, SK.wz); }
  if (R.matDirty) { if (!R.matUbo) glGenBuffers(1, &R.matUbo); glBindBuffer(GL_UNIFORM_BUFFER, R.matUbo); glBufferData(GL_UNIFORM_BUFFER, sizeof R.mat, R.mat, GL_STATIC_DRAW); glBindBuffer(GL_UNIFORM_BUFFER, 0); R.matDirty = 0; }
  glBindBufferBase(GL_UNIFORM_BUFFER, 0, R.matUbo);
  glUniform1i(uloc(R.world, "uNrm"), 7);
  glActiveTexture(GL_TEXTURE0 + 7); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldNrm); glActiveTexture(GL_TEXTURE0);
  glUniform1f(R.wTime, g_time);
  glUniform1f(R.wExp, e->exposure);
  glUniform1f(uloc(R.world, "uNight"), nightK);
}

/* ---- odrzucanie spoza kadru: 6 płaszczyzn z macierzy widok-rzut (Gribb/Hartmann) */
static float frPl[6][4];
static void frustum_extract(const M4 *m) {
  const float *a = m->m; /* kolumnowo: element (wiersz r, kolumna c) = a[c*4+r] */
  for (int i = 0; i < 6; i++) {
    int row = i / 2; float sg = (i & 1) ? -1.0f : 1.0f;
    for (int c = 0; c < 4; c++) frPl[i][c] = a[c * 4 + 3] + sg * a[c * 4 + row];
    float l = sqrtf(frPl[i][0] * frPl[i][0] + frPl[i][1] * frPl[i][1] + frPl[i][2] * frPl[i][2]);
    if (l > 1e-8f) for (int c = 0; c < 4; c++) frPl[i][c] /= l;
  }
}
int r_visible_box(float x0, float y0, float z0, float x1, float y1, float z1) {
  for (int i = 0; i < 6; i++) {
    const float *p = frPl[i];
    float x = p[0] >= 0 ? x1 : x0, y = p[1] >= 0 ? y1 : y0, z = p[2] >= 0 ? z1 : z0;
    if (p[0] * x + p[1] * y + p[2] * z + p[3] < 0) return 0;
  }
  return 1;
}
float r_fog_far(void) {
  /* mgła: 1-exp(-(d*gęstość)^1.4) > 0,997 dla d > 3,4/gęstość */
  return R.env.fogDensity > 0.001f && !R.env.interior ? 3.4f / R.env.fogDensity : 1e9f;
}
int r_visible_sphere(float x, float y, float z, float r) {
  for (int i = 0; i < 6; i++) if (frPl[i][0] * x + frPl[i][1] * y + frPl[i][2] * z + frPl[i][3] < -r) return 0;
  return 1;
}

/* ---- statystyki, pomiar GPU i dynamiczna rozdzielczość */
static int stDraws, stTris, lastDraws, lastTris;
static unsigned gpuQ[4];
static int gpuQi, gpuQn, gpuQok = -1, gpuOpen;
static double dynT, dynGpu, dynFrame, dynLast;
static int dynMax = 100;
void r_stats(int *draws, int *tris, int *scale) {
  if (draws) *draws = lastDraws;
  if (tris) *tris = lastTris;
  if (scale) *scale = g_cfg.scale;
}
/* KX_BENCH=gpu: czekaj na koniec każdego etapu i zmierz go osobno (tylko diagnostyka: zatrzymuje kartę) */
static int gmOn = -1, gmScene; static double gmT;
static void gmark(int id) {
  if (gmOn < 0) {
    const char *b = getenv("KX_BENCH"); gmOn = b && !strcmp(b, "gpu") && glFinish;
    if (gmOn) { kx_prof_name(GM_SHADOW, "cienie"); kx_prof_name(GM_SCENE, "scena"); kx_prof_name(GM_SKY, "niebo"); kx_prof_name(GM_FX, "szyby, pogoda"); kx_prof_name(GM_POST, "AO/SSR"); kx_prof_name(GM_BLOOM, "poświata"); kx_prof_name(GM_FINAL, "końcowy"); }
  }
  if (!gmOn) return;
  glFinish(); double t = kx_time_now(); if (id >= 0) kx_prof_add(id, (t - gmT) * 1000.0); gmT = t;
}
/* Bez liczników czasu na karcie (macOS, stare sterowniki) co kilkanaście klatek mierzymy jedną zegarem procesora:
 * od pierwszego polecenia do glFinish. Tak samo, gdy liczniki są, ale zwracają same zera. */
static int gpuProbe, gpuProbeN, gpuZero; static double gpuProbeT;
static void gpu_probe_begin(void) { gpuProbeT = ++gpuProbeN % 15 == 0 ? kx_time_now() : 0; }
static void gpu_probe_end(void) {
  if (gpuProbeT <= 0) return;
  glFinish(); double ms = (kx_time_now() - gpuProbeT) * 1000; gpuProbeT = 0; if (ms > 200) return;
  dynGpu += (ms - dynGpu) * 0.35; kx_prof_add(KXP_GPU, ms);
}
static void gpu_query_begin(void) {
  if (gpuQok < 0) {
    gpuQok = glGenQueries && glBeginQuery && glEndQuery && glGetQueryObjectiv && glGetQueryObjectui64v && !getenv("KX_NOGPUTIMER");
#ifdef __APPLE__
    gpuQok = 0; /* OpenGL nad Metalem: liczniki czasu są niewiarygodne */
#endif
    if (gpuQok) glGenQueries(4, gpuQ); else gpuProbe = 1, gpuQok = 1;
  }
  if (gpuProbe) { gpu_probe_begin(); return; }
  if (gpuQn >= 4) return;
  glBeginQuery(GL_TIME_ELAPSED, gpuQ[(gpuQi + gpuQn) & 3]);
  gpuOpen = 1;
}
static void gpu_query_end(void) {
  if (gpuProbe) { gpu_probe_end(); return; }
  if (!gpuOpen) return;
  glEndQuery(GL_TIME_ELAPSED);
  gpuOpen = 0;
  gpuQn++;
  /* odbieramy wyniki sprzed 1-3 klatek bez czekania na GPU */
  while (gpuQn > 0) {
    GLint avail = 0;
    glGetQueryObjectiv(gpuQ[gpuQi], GL_QUERY_RESULT_AVAILABLE, &avail);
    if (!avail && gpuQn < 4) break;
    unsigned long long ns = 0;
    glGetQueryObjectui64v(gpuQ[gpuQi], GL_QUERY_RESULT, &ns);
    double ms = ns / 1e6;
    if (ns) gpuZero = 0; else if (++gpuZero > 60) { gpuProbe = 1; gpuQn = 0; return; }
    kx_prof_add(KXP_GPU, ms);
    dynGpu += (ms - dynGpu) * 0.1;
    gpuQi = (gpuQi + 1) & 3;
    gpuQn--;
  }
}
/* co ~1,5 s: za wolno → skala -10%, z dużym zapasem → +10% (do skali z ustawień jakości) */
static void dynres_update(void) {
  double now = kx_time_now();
  double dt = dynLast > 0 ? now - dynLast : 0;
  dynLast = now;
  if (dt <= 0 || dt > 0.5) return;
  dynFrame += (dt * 1000.0 - dynFrame) * 0.05;
  if (!g_cfg.dynres) { dynMax = g_cfg.scale; return; }
  dynT += dt;
  if (dynT < 1.5) return;
  dynT = 0;
  double cost = gpuQok > 0 ? dynGpu : dynFrame; /* bez zapytań GPU: czas klatki */
  double hi = gpuQok > 0 ? 14.0 : 18.5, lo = gpuQok > 0 ? 9.0 : 0.0;
  int sc = g_cfg.scale;
  if (cost > hi && (gpuQok <= 0 || dynFrame > 17.3 || cost > 16.5) && sc > 55) sc -= 10; /* karta zwalniająca zegar, gdy i tak ma 60 FPS, to nie przeciążenie */
  else if (cost < lo && sc < dynMax) sc += 10;
  if (sc > dynMax) sc = dynMax;
  if (sc != g_cfg.scale) { g_cfg.scale = sc; create_targets(); }
}
int r_auto_level(int level, int lo, int hi) {
  static double last, win; static int cur = -1, slow, idle, fail = 99;
  double now = kx_time_now(), dt = now - last;
  last = now;
  if (level != cur) { cur = level; win = -1.5; slow = idle = 0; dynGpu = dynFrame = 12; } /* po zmianie: chwila na shadery i nowe siatki */
  if (dt <= 0 || dt > 0.6) return level; /* wczytywanie, okno w tle */
  win += dt;
  if (win < 1) return level;
  win = 0;
  int gpu = gpuQok > 0, full = !g_cfg.dynres || g_cfg.scale <= dynMax - 20 || g_cfg.scale <= 55;
  double c = gpu && dynGpu > dynFrame * 0.6 ? dynGpu : dynFrame; /* procesor też bywa wąskim gardłem: liczy się dłuższy z czasów */
  if (dynFrame > 45) slow += 3; else if (dynFrame > 18.5 && c > 15 && full) slow++; else if (slow) slow--;
  if (slow >= 3 && level > lo) { fail = level; return dynFrame > 45 && level - 2 >= lo ? level - 2 : level - 1; }
  if (gpu && dynGpu < 5.5 && dynFrame < 18 && g_cfg.scale >= dynMax) idle++; else idle = 0;
  if (idle >= 6 && level < hi && level + 1 < fail) return level + 1;
  return level;
}
void r_set_quality_scale(int scale) { dynMax = scale; g_cfg.scale = scale; if (R.ready) create_targets(); }

void r_set_night(float k) { nightK = k < 0 ? 0 : k > 1 ? 1 : k; }
void r_env_lerp(const REnv *a, const REnv *b, float t, REnv *out) {
  REnv r = *a;
  const float *pa = &a->skyTop[0], *pb = &b->skyTop[0];
  float *po = &r.skyTop[0];
  /* wszystkie pola float do 'exposure' włącznie leżą po kolei */
  int n = (int)(((const char *)&a->exposure - (const char *)&a->skyTop[0]) / sizeof(float)) + 1;
  for (int i = 0; i < n; i++) po[i] = pa[i] + (pb[i] - pa[i]) * t;
  r.moon = a->moon + (b->moon - a->moon) * t;
  r.stars = a->stars + (b->stars - a->stars) * t;
  r.clouds = a->clouds + (b->clouds - a->clouds) * t;
  r.puddle = a->puddle + (b->puddle - a->puddle) * t;
  r.snow = a->snow + (b->snow - a->snow) * t;
  r.wind = a->wind + (b->wind - a->wind) * t;
  r.snowfall = a->snowfall + (b->snowfall - a->snowfall) * t; r.storm = a->storm + (b->storm - a->storm) * t;
  for (int i = 0, m = (int)((&a->bolt[0] - &a->skySun[0])); i < m; i++) (&r.skySun[0])[i] = (&a->skySun[0])[i] + ((&b->skySun[0])[i] - (&a->skySun[0])[i]) * t;
  r.interior = t < 0.5f ? a->interior : b->interior;
  *out = r;
}

/* ---------------------------------------------------------------- cienie słońca */
static void shadow_targets(int size) {
  if (SH.smSize == size) return;
  for (int k = 0; k < 3; k++) {
    if (SH.smFbo[k]) { glDeleteFramebuffers(1, &SH.smFbo[k]); glDeleteTextures(1, &SH.smTex[k]); }
    glGenFramebuffers(1, &SH.smFbo[k]);
    glBindFramebuffer(GL_FRAMEBUFFER, SH.smFbo[k]);
    int sz = k == 1 && R.smSet ? 16 : size; /* pokój nie ma dalekiej kaskady */
    SH.smTex[k] = make_tex(sz, sz, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_LINEAR);
    if (k < 2) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, SH.smTex[k], 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
  }
  SH.smOk[0] = SH.smOk[1] = 0;
  SH.smSize = size;
}
int r_shadow_active(void) { return R.smCasc ? R.smCasc : R.mirOn ? 3 : 0; }
void r_shadow_dirty(int interior) { struct ShadowSet *s = &R.sh[sm_set(interior)]; s->smOk[0] = s->smOk[1] = 0; }
/* wspólny stan przebiegu cieni; fb: bufor docelowy, clr: czyść (inaczej rysuj na skopiowanej mapie) */
static void shadow_pass(int c, unsigned fb, int clr, const REnv *env, const RCam *cam) {
  R.smCasc = c + 1; gmark(-1);
  R.env = *env;
  g_camPos = cam->pos;
  frustum_extract(&SH.smVP[c]);
  glBindFramebuffer(GL_FRAMEBUFFER, fb);
  glViewport(0, 0, SH.smSize, SH.smSize);
  glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
  glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL);
  if (clr) glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
  glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.6f, 3.0f);
  glUseProgram(R.shadow);
  glUniformMatrix4fv(uloc(R.shadow, "uVP"), 1, GL_FALSE, SH.smVP[c].m);
  glUniform1f(uloc(R.shadow, "uTime"), clr ? 0 : g_time); /* zapamiętana mapa: liście bez kołysania, więc cień nie skacze przy odświeżeniu */
  glUniform1i(uloc(R.shadow, "uTex"), 0); glUniform1f(uloc(R.shadow, "uFall"), R.fall);
  M4 id = m4_identity();
  glUniformMatrix4fv(R.smBones, 1, GL_FALSE, id.m); glUniform4i(R.smFold, KX_MAX_BONES, KX_MAX_BONES, 0, 0); glVertexAttrib4f(5, 0, 0, 0, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
}
static int rainmap_begin(const RCam *cam, const REnv *env);
static void rainmap_end(void);
int r_shadow_begin(const RCam *cam, const REnv *env, int pass) {
  if (pass == RSH_RAIN) return rainmap_begin(cam, env);
  R.smSet = sm_set(env->interior);
  if (pass == RSH_DYN) { /* kopia zapamiętanej mapy świata, na niej postacie i auta */
    if (SH.smK <= 0 || !SH.smOk[0]) return 0;
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, SH.smFbo[2]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, SH.smFbo[0]);
    glBlitFramebuffer(0, 0, SH.smSize, SH.smSize, 0, 0, SH.smSize, SH.smSize, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    shadow_pass(0, SH.smFbo[0], 0, env, cam);
    return 1;
  }
  int c = pass == RSH_FAR; static int fresh; /* blisko odświeżone w tej klatce: daleka kaskada zaczeka na następną */
  float lum = (env->sunCol[0] + env->sunCol[1] + env->sunCol[2]) / 3;
  if (c == 0) { SH.smK = env->interior || !g_cfg.shadows ? 0 : fmaxf(0, fminf(1, (lum - 0.22f) / 0.35f)); fresh = 0; }
  if (c == 0 && env->interior && g_cfg.shadows) SH.smK = env->roomShadow;
  if (SH.smK <= 0 || !R.shadow || (c && env->interior)) { SH.smOk[c] = 0; return 0; }
  shadow_targets(g_cfg.shadows > 1 ? 2048 : 1024);
  V3 sd = v3norm(v3(env->sunDir[0], env->sunDir[1], env->sunDir[2]));
  float r = env->interior ? 11 : SM_R[c], fw = c ? 0.45f : env->interior ? 0.6f : 0.55f, cp = env->interior ? 1 : cosf(cam->pitch);
  V3 ctr = v3(cam->pos.x + sinf(cam->yaw) * cp * r * fw, cam->pos.y, cam->pos.z + cosf(cam->yaw) * cp * r * fw);
  float mv = v3len(v3sub(ctr, SH.smC[c]));
  SH.smAge[c]++;
  if (SH.smOk[c] && mv < (c ? 5.0f : env->interior ? 1.6f : 3.2f) && SH.smAge[c] < (c ? 45 : 120) &&
      (env->interior ? fabsf(SH.smFloor - env->roomFloor) < 0.01f : v3dot(sd, SH.smDir[c]) > (c ? 0.99999f : 0.999995f))) return 0;
  if (c && fresh && SH.smOk[1] && mv < 9) return 0;
  if (!c) { fresh = 1; SH.smFloor = env->roomFloor; }
  /* układ światła, środek przyciągnięty do siatki tekseli (cień nie migocze przy ruchu kamery) */
  V3 z = sd, x = v3norm(v3cross(fabsf(z.y) > 0.98f ? v3(1, 0, 0) : v3(0, 1, 0), z)), y = v3cross(z, x);
  float px = 2 * r / SH.smSize, cx = floorf(v3dot(ctr, x) / px + 0.5f) * px, cy = floorf(v3dot(ctr, y) / px + 0.5f) * px, cz = v3dot(ctr, z);
  float zf = c ? 160.0f : 110.0f, zn = c ? 110.0f : 50.0f; /* w stronę słońca (wysokie budynki) i od słońca */
  M4 m = m4_identity();
  m.m[0] = x.x / r; m.m[4] = x.y / r; m.m[8] = x.z / r; m.m[12] = -cx / r;
  m.m[1] = y.x / r; m.m[5] = y.y / r; m.m[9] = y.z / r; m.m[13] = -cy / r;
  float d = 2 / (zf + zn);
  if (env->interior) { /* pokój: rzut z góry, lekko pochylony; sufit i belki leżą nad płaszczyzną bliską */
    float R0 = 11, kx = 0.16f, kz = 0.10f, top = env->roomFloor + 1.32f, lo = env->roomFloor - 0.6f, h = top - lo;
    px = 2 * R0 / SH.smSize; cx = floorf(ctr.x / px) * px; cy = floorf(ctr.z / px) * px;
    m = m4_identity();
    m.m[0] = 1 / R0; m.m[4] = -kx / R0; m.m[8] = 0; m.m[12] = (-cx + kx * env->roomFloor) / R0;
    m.m[1] = 0; m.m[5] = kz / R0; m.m[9] = -1 / R0; m.m[13] = (cy - kz * env->roomFloor) / R0;
    m.m[2] = 0; m.m[6] = -2 / h; m.m[10] = 0; m.m[14] = (top + lo) / h;
  } else { m.m[2] = -z.x * d; m.m[6] = -z.y * d; m.m[10] = -z.z * d; m.m[14] = cz * d + (zf - zn) / (zf + zn); }
  SH.smVP[c] = m; SH.smC[c] = ctr; SH.smDir[c] = sd; SH.smAge[c] = 0; SH.smOk[c] = 1;
  shadow_pass(c, SH.smFbo[c ? 1 : 2], 1, env, cam);
  return 1;
}
void r_shadow_end(void) {
  if (R.smCasc == 4) rainmap_end();
  R.smCasc = 0; gmark(GM_SHADOW);
  glDisable(GL_POLYGON_OFFSET_FILL);
  nLightsAll = 0; R.nglow = R.ncone = R.npuff = R.nmark = 0;
}
static void shadow_uniforms_to(unsigned w) {
  int on = SH.smK > 0 && SH.smOk[0] && (R.env.interior || SH.smOk[1]);
  if (!SH.smSize) shadow_targets(16); /* próbniki muszą mieć poprawną teksturę także bez cieni */
  glUniform1f(uloc(w, "uOut"), R.env.interior ? 0.0f : 1.0f);
  glUniform3f(uloc(w, "uSkyTop"), R.env.skyTop[0], R.env.skyTop[1], R.env.skyTop[2]);
  glUniform3f(uloc(w, "uSkyHor"), R.env.skyHorizon[0], R.env.skyHorizon[1], R.env.skyHorizon[2]);
  glUniform1f(uloc(w, "uShadow"), on ? SH.smK : 0.0f);
  glUniform1f(uloc(w, "uSoft"), g_cfg.shadows > 2 ? 1.0f : 0.0f);
  glUniform1i(uloc(w, "uSM0"), 5); glUniform1i(uloc(w, "uSM1"), 6);
  glUniformMatrix4fv(uloc(w, "uSM"), 2, GL_FALSE, SH.smVP[0].m);
  glUniform4f(uloc(w, "uSMi"), 2 * SM_R[0] / SH.smSize, R.env.interior ? 0.24f / 22 : 2 * SM_R[1] / SH.smSize, 1.0f / SH.smSize, 1.0f / SH.smSize);
  glActiveTexture(GL_TEXTURE0 + 5); glBindTexture(GL_TEXTURE_2D, SH.smTex[0]);
  glActiveTexture(GL_TEXTURE0 + 6); glBindTexture(GL_TEXTURE_2D, SH.smTex[1]);
  glActiveTexture(GL_TEXTURE0);
}

static void shadow_uniforms(void) { shadow_uniforms_to(R.world); }

/* stan karty na początku widoku: cel, czyszczenie, program świata z kamerą, środowiskiem i cieniami (g_view, g_proj i g_vp już policzone) */
static void cam_setup(const RCam *cam) {
  g_camPos = cam->pos;
  float aspect = (float)R.rw / R.rh;
  g_proj = m4_perspective(cam->fov * 3.14159265f / 180.0f, aspect, cam->zn > 0.045f ? cam->zn : 0.045f, g_viewFar);
  g_proj.m[8] = -cam->shx; g_proj.m[9] = -cam->shy;
  /* kamera: przód f=(sin yaw, 0, cos yaw), pitch w górę dodatni */
  M4 rot = m4_mul(m4_rotx(-cam->pitch), m4_roty(3.14159265f - cam->yaw)); if (cam->roll != 0) rot = m4_mul(m4_rotz(cam->roll), rot);
  g_view = m4_mul(rot, m4_mul(m4_scale(1 / g_spaceK, 1, 1 / g_spaceK), m4_translate(-cam->pos.x, -cam->pos.y, -cam->pos.z)));
  g_vp = m4_mul(g_proj, g_view);
  camRight[0] = rot.m[0] * g_spaceK; camRight[1] = rot.m[4]; camRight[2] = rot.m[8] * g_spaceK;
  camUp[0] = rot.m[1] * g_spaceK; camUp[1] = rot.m[5]; camUp[2] = rot.m[9] * g_spaceK;
}
static int clipOn;
static void clip_gl(int on) { if (clipOn) { if (on) glEnable(GL_CLIP_DISTANCE0); else glDisable(GL_CLIP_DISTANCE0); } }
/* wszystko za tą płaszczyzną (a*x + b*y + c*z + d < 0) znika; NULL = bez cięcia. Dotyczy tylko zwykłych siatek i szkła. */
void r_clip(const float *pl) {
  if (R.smCasc) return;
  if (!pl) { if (clipOn) { glDisable(GL_CLIP_DISTANCE0); glUseProgram(R.world); glUniform4f(uloc(R.world, "uClip"), 0, 0, 0, 1); } clipOn = 0; return; }
  glUseProgram(R.world); glUniform4f(uloc(R.world, "uClip"), pl[0], pl[1], pl[2], pl[3]); clipOn = 1; clip_gl(1);
}
static void view_program(void) { /* program świata z kamerą, środowiskiem i cieniami bieżącego widoku */
  R.smSet = sm_set(R.env.interior);
  glUseProgram(R.world);
  vp_world(&g_proj, &g_view, g_camPos);
  glUniform3f(R.wCam, g_camPos.x, g_camPos.y, g_camPos.z);
  glUniform1i(R.wTex, 0);
  glUniform1i(R.wVM, 0);
  world_uniforms_env();
  shadow_uniforms();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
  M4 id = m4_identity();
  glUniformMatrix4fv(R.wBones, 1, GL_FALSE, id.m); glUniform4i(R.wFold, KX_MAX_BONES, KX_MAX_BONES, 0, 0); glVertexAttrib4f(5, 0, 0, 0, 0);
  glUniform1i(R.wNL, 0); R.nsK = 0;
}
static void view_begin(unsigned fbo, int w, int h, const REnv *env) {
  frustum_extract(&g_vp);

  g_camToWorld = m4_inverse(g_view);
  nLightsAll = 0;
  R.nglow = 0;
  vmActive = 0; gmScene = 0;
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(0, 0, w, h);
  gmark(-1);
  glDisable(GL_SCISSOR_TEST);
  glDepthMask(GL_TRUE);
  glClearColor(env->fogCol[0], env->fogCol[1], env->fogCol[2], 0);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  R.ncone = R.npuff = R.nmark = 0; R.waOn = R.waNd = R.grOn = 0;
  glDisable(GL_BLEND);
  skyDone = env->interior; /* niebo rysuje się po scenie: tylko tam, gdzie naprawdę je widać */
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  R.smSet = sm_set(env->interior);
  if (!SH.smSize) { shadow_targets(16); glBindFramebuffer(GL_FRAMEBUFFER, fbo); }
  view_program();
}
void r_frame_begin(const RCam *cam, const REnv *env) {
  lastDraws = stDraws; lastTris = stTris; stDraws = stTris = 0;
  gpu_query_begin();
  world_program(); tex_level();
  R.env = *env;
  if (R.env.exposure <= 0) R.env.exposure = 1;
  R.frameNo++; { static float lt; float dt = g_time - lt; V3 d = v3sub(cam->pos, R.eye); lt = g_time; if (dt > 0.001f) { d = v3mul(d, 1 / dt); if (v3len(d) > 40) d = v3(0, 0, 0); R.eyeV = v3add(v3mul(R.eyeV, 0.7f), v3mul(d, 0.3f)); } R.eye = cam->pos; } /* prędkość oka: smugi deszczu */
  sky_env(&R.env); env = &R.env; sky_update(&R.env);
  cam_setup(cam);
  view_begin(R.msaaActive ? R.msFbo : R.hdrFbo, R.rw, R.rh, env);
}

void r_light(float x, float y, float z, float r, float g, float b, float radius) {
  if (nLightsAll >= 512 || R.smCasc) return;
  LightRec *l = &lightsAll[nLightsAll++];
  l->x = x; l->y = y; l->z = z; l->r = radius; l->cr = r; l->cg = g; l->cb = b;
  l->dx = 0; l->dy = -1; l->dz = 0; l->cosOut = 1;
  float dx = x - g_camPos.x, dy = y - g_camPos.y, dz = z - g_camPos.z;
  l->d2 = dx * dx + dy * dy + dz * dz;
}

void r_spot(float x, float y, float z, float dx, float dy, float dz, float cosOuter, float r, float g, float b, float radius) {
  if (nLightsAll >= 512 || R.smCasc) return;
  r_light(x, y, z, r, g, b, radius);
  LightRec *l = &lightsAll[nLightsAll - 1];
  float len = sqrtf(dx * dx + dy * dy + dz * dz);
  if (len < 1e-6f) return;
  l->dx = dx / len; l->dy = dy / len; l->dz = dz / len;
  l->cosOut = cosOuter < -0.99f ? -0.99f : cosOuter > 0.99f ? 0.99f : cosOuter;
}

static int light_cmp(const void *a, const void *b) {
  const LightRec *x = (const LightRec *)a, *y = (const LightRec *)b;
  /* ważność: odległość pomniejszona o zasięg i jasność */
  float wx = sqrtf(x->d2) - x->r * 1.5f, wy = sqrtf(y->d2) - y->r * 1.5f;
  return wx < wy ? -1 : wx > wy;
}

typedef struct { float pos[64], col[64], dir[64]; int n; } LightSet;
static LightSet LU, LUsave; /* światła wysłane do karty; portal po sobie przywraca poprzednie */
#define LAMP_IMPL
#include "render_lampy.h"
static int LMsave;
static void lights_send(void) {
  glUseProgram(R.world);
  glUniform1i(R.wNL, LU.n);
  if (LU.n) { glUniform4fv(R.wLPos, LU.n, LU.pos); glUniform4fv(R.wLCol, LU.n, LU.col); glUniform4fv(R.wLDir, LU.n, LU.dir); }
  lamps_bind(R.world);
}
void r_lights_commit(void) {
  qsort(lightsAll, nLightsAll, sizeof(LightRec), light_cmp);
  int n = nLightsAll < g_cfg.maxLights ? nLightsAll : g_cfg.maxLights;
  if (n > 16) n = 16;
  float *pos = LU.pos, *col = LU.col, *dir = LU.dir;
  for (int i = 0; i < n; i++) {
    pos[i * 4] = lightsAll[i].x; pos[i * 4 + 1] = lightsAll[i].y; pos[i * 4 + 2] = lightsAll[i].z; pos[i * 4 + 3] = lightsAll[i].r;
    col[i * 4] = lightsAll[i].cr; col[i * 4 + 1] = lightsAll[i].cg; col[i * 4 + 2] = lightsAll[i].cb; col[i * 4 + 3] = lightsAll[i].cosOut;
    dir[i * 4] = lightsAll[i].dx; dir[i * 4 + 1] = lightsAll[i].dy; dir[i * 4 + 2] = lightsAll[i].dz; dir[i * 4 + 3] = (float)(R.env.interior ? 0 : room_at(lightsAll[i].x, lightsAll[i].y, lightsAll[i].z) + 1);
  }
  LU.n = n; lights_send();
}

static void set_tint(uint32_t tint) {
  float a = ((tint >> 24) & 255) / 255.0f;
  if (tint == 0) { glUniform4f(R.wTint, 1, 1, 1, 1); return; }
  glUniform4f(R.wTint, powf(((tint >> 16) & 255) / 255.0f, 2.2f), powf(((tint >> 8) & 255) / 255.0f, 2.2f), powf((tint & 255) / 255.0f, 2.2f), a); /* barwa w sRGB jak w wierzchołkach */
}

/* liczniki wg grup obiektów (r_tag): co ile kosztuje w cieniach (2 kaskady) i w scenie; wypisuje je bench */
enum { NTAG = 12 };
static struct { const char *n; long d[3], t[3]; } tag[NTAG]; static int tagN, tagCur;
static void tag_report(int fr) {
  if (fr) for (int i = 0; i < tagN; i++) fprintf(stderr, "   %-14s cień bliski %4ld / %6.1fk   daleki %4ld / %6.1fk   scena %4ld / %6.1fk\n", tag[i].n, tag[i].d[0] / fr, tag[i].t[0] / 1000.0 / fr, tag[i].d[1] / fr, tag[i].t[1] / 1000.0 / fr, tag[i].d[2] / fr, tag[i].t[2] / 1000.0 / fr);
  for (int i = 0; i < NTAG; i++) memset(tag[i].d, 0, sizeof tag[i].d + sizeof tag[i].t);
}
void r_tag(const char *name) {
  if (!tagN) { tag[tagN++].n = "inne"; g_prof_report = tag_report; }
  for (tagCur = 0; tagCur < tagN; tagCur++) if (tag[tagCur].n == name || !strcmp(tag[tagCur].n, name)) return;
  if (tagN < NTAG) tag[tagN++].n = name; else tagCur = 0;
}
static int skinDraw; /* r_draw woła r_draw_skin */
static int meshAt; /* pierwszy indeks (r_draw_range) */
static void draw_mesh(const GMesh *m) {
  if (R.smCasc < 4) { int k = R.smCasc ? R.smCasc - 1 : 2; if (k > 2) k = 2; tag[tagCur].d[k]++; tag[tagCur].t[k] += m->n / 3; }
  glBindVertexArray(m->vao);
  if (m->ni) glDrawElements(GL_TRIANGLES, m->ni, m->wide ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT, (const void *)((size_t)meshAt * (m->wide ? 4 : 2)));
  else glDrawArrays(GL_TRIANGLES, meshAt, m->n);
  stDraws++; stTris += m->n / 3;
}
void r_draw_cut(const GMesh *m, int cut) {
  GMesh q = *m;
  if (cut > 0 && m->nmid) q.n = q.ni = cut > 1 ? m->nbig : m->nmid;
  r_draw(&q, NULL, 0);
}
void r_draw_range(const GMesh *m, int i0, int n) {
  GMesh q = *m; if (i0 < 0 || n <= 0 || i0 + n > m->n) return;
  q.n = n; if (m->ni) q.ni = n;
  meshAt = i0; r_draw(&q, NULL, 0); meshAt = 0;
}
void r_draw(const GMesh *m, const M4 *model, uint32_t tint) {
  if (!m || !m->n) return;
  M4 id = m4_identity();
  if (R.smCasc) {
    glUniformMatrix4fv(R.smModel, 1, GL_FALSE, model ? model->m : id.m);
    draw_mesh(m);
    return;
  }
  model_send(model ? model : &id); rooms_pick(m, model ? model : &id, skinDraw);
  { float q = model && g_spaceK != 1 ? 1 / (g_spaceK * g_spaceK) : 1; if (q != R.nsK) { R.nsK = q; glUniform3f(R.wNS, q, 1, q); } }
  set_tint(tint);
  draw_mesh(m);
}

enum { GLASSMAX = 96 };
static struct { const GMesh *m; M4 tf; uint32_t tint; float d; const RDent *dn; int nd, gw; float fade; } glassQ[GLASSMAX];
static RGlassWet paneQ[48]; static int npane, paneCur = -1;
void r_glass_wet(const RGlassWet *w) { paneCur = -1; if (w && w->wet > 0.01f && !R.smCasc && npane < 48) { paneQ[npane] = *w; paneCur = npane++; } }
static const RDent *dentP; static int dentN;
static void dents_set(const RDent *d, int n) { /* program świata musi być aktywny */
  float a[R_MAXDENT * 4], b[R_MAXDENT * 4];
  for (int i = 0; i < n; i++) { memcpy(a + i * 4, &d[i].x, 16); memcpy(b + i * 4, &d[i].dx, 16); }
  if (n) { glUniform4fv(R.wDP, n, a); glUniform4fv(R.wDV, n, b); }
  glUniform1i(R.wND, n);
}
void r_deform(const RDent *d, int n) {
  if (R.smCasc || (!n && !dentN)) return;
  dentP = d; dentN = n > R_MAXDENT ? R_MAXDENT : n;
  dents_set(dentP, dentN);
}
static int nGlass; static float fadeK;
void r_draw_glass(const GMesh *m, const M4 *model, uint32_t tint) {
  if (!m || !m->n || R.smCasc || nGlass >= GLASSMAX) return;
  M4 tf = model ? *model : m4_identity();
  float dx = tf.m[12] - g_camPos.x, dy = tf.m[13] - g_camPos.y, dz = tf.m[14] - g_camPos.z, d = dx * dx + dy * dy + dz * dz;
  int i = nGlass++; /* sortowanie przez wstawianie: najdalsze najpierw */
  for (; i > 0 && glassQ[i - 1].d < d; i--) glassQ[i] = glassQ[i - 1];
  glassQ[i].m = m; glassQ[i].tf = tf; glassQ[i].tint = tint; glassQ[i].d = d; glassQ[i].dn = dentP; glassQ[i].nd = dentN; glassQ[i].gw = paneCur; glassQ[i].fade = fadeK;
}
static int wa_copy(void);
static void glass_flush(void) {
  if (!nGlass) { npane = 0; paneCur = -1; return; }
  int gw = -1; float fade = fadeK;
  glUseProgram(R.world);
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); glDepthMask(GL_FALSE);
  int wetp = 0; for (int i = 0; i < nGlass; i++) wetp |= glassQ[i].gw >= 0;
  if (wetp && !R.mirOn && !R.poOn && g_cfg.tier > 0 && wa_copy()) { /* krople załamują obraz, który już jest za szybą */
    glUseProgram(R.world); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE); glDepthMask(GL_FALSE); glEnable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, R.msaaActive ? R.hdrTex : R.waTex); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
    glUniform4f(uloc(R.world, "uScR"), 1.0f / R.rw, 1.0f / R.rh, (float)R.rw / R.rh, 1); glUniform3f(uloc(R.world, "uScX"), g_view.m[0], g_view.m[4], g_view.m[8]); glUniform3f(uloc(R.world, "uScY"), g_view.m[1], g_view.m[5], g_view.m[9]);
  } else wetp = 0;
  for (int i = 0; i < nGlass; i++) {
    glUniform1f(R.wGlass, fmaxf(0.02f, (glassQ[i].tint >> 24) / 255.0f));
    model_send(&glassQ[i].tf);
    { float q = 1 / (g_spaceK * g_spaceK); if (q != R.nsK) { R.nsK = q; glUniform3f(R.wNS, q, 1, q); } }
    set_tint(glassQ[i].tint | 0xFF000000u);
    if (glassQ[i].gw != gw) { gw = glassQ[i].gw; if (gw < 0) { glUniform4f(uloc(R.world, "uGW"), 0, 0, 0, 0); glEnable(GL_CULL_FACE); } else { glDisable(GL_CULL_FACE); /* krople widać też od środka */ const RGlassWet *w = &paneQ[gw]; glUniform4f(uloc(R.world, "uGW"), w->wet, w->flow, w->speed, w->phase); glUniform4f(uloc(R.world, "uGP"), w->px, w->py, w->len, w->amp); glUniform1f(uloc(R.world, "uGX"), w->front); } }
    if (glassQ[i].nd || (i && glassQ[i - 1].nd)) dents_set(glassQ[i].dn, glassQ[i].nd);
    if (glassQ[i].fade != fade) glUniform1f(R.wFade, fade = glassQ[i].fade);
    draw_mesh(glassQ[i].m);
  }
  if (fade != fadeK) glUniform1f(R.wFade, fadeK);
  if (glassQ[nGlass - 1].nd) dents_set(NULL, 0);
  if (wetp) { glUniform4f(uloc(R.world, "uScR"), 0, 0, 1, 0); glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0); }
  glUniform1f(R.wGlass, 0); if (gw >= 0) { glUniform4f(uloc(R.world, "uGW"), 0, 0, 0, 0); glEnable(GL_CULL_FACE); }
  npane = 0; paneCur = -1;
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
  nGlass = 0;
}

void r_fade(float k) { if (R.smCasc || k == fadeK) return; fadeK = k; glUniform1f(R.wFade, k); }
void r_near_cut(float d) { if (!R.smCasc) glUniform1f(R.wNear, d); }
void r_draw_bones(const GMesh *m, const M4 *model, const M4 *bones, int nb, uint32_t tint) { r_draw_skin(m, model, bones, nb, KX_MAX_BONES, 0, 0, tint); }
/* ---- mimika: różnice kształtów twarzy leżą w teksturze (położenie i normalna na wierzchołek, wiersze po 1024 wierzchołki) */
static struct { unsigned tex; int nv, nch, rows, on; float ps, ns, lw, lp; } FC = {0, 0, 0, 0, 0, 0, 0, -1, -1};
void r_face_shapes(const int16_t *d, int nv, int nch, float ps, float ns) {
  int rows = (nv + 1023) / 1024, h = rows * nch; if (nv < 1 || nch < 1 || h > 4096) return;
  int16_t *px = (int16_t *)calloc((size_t)(2048 * h * 4), sizeof(int16_t)); if (!px) return;
  for (int c = 0; c < nch; c++) for (int i = 0; i < nv; i++) { const int16_t *q = d + ((size_t)c * (size_t)nv + (size_t)i) * 6; int16_t *o = px + (((size_t)(c * rows + (i >> 10)) * 2048) + (size_t)(i & 1023) * 2) * 4; for (int k = 0; k < 3; k++) { o[k] = q[k]; o[4 + k] = q[3 + k]; } }
  if (!FC.tex) glGenTextures(1, &FC.tex);
  glActiveTexture(GL_TEXTURE0 + 16); glBindTexture(GL_TEXTURE_2D, FC.tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexImage2D(GL_TEXTURE_2D, 0, 0x8F9B /* GL_RGBA16_SNORM */, 2048, h, 0, GL_RGBA, 0x1402 /* GL_SHORT */, px);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glActiveTexture(GL_TEXTURE0); free(px); FC.nv = nv; FC.nch = nch; FC.rows = rows; FC.ps = ps; FC.ns = ns;
}
void r_face_layers(int wrinkle, int pores) { FC.lw = (float)wrinkle; FC.lp = (float)pores; }
int r_face_ready(void) { return FC.tex != 0 && !R.smCasc; }
void r_face(const float *w, int n, const float *wrinkle, float flush, float k) {
  if (!r_face_ready()) return;
  float z[24][4]; int m = 0; for (int i = 0; i < n && m < 24; i++) { const float *q = w + i * 4; if ((int)q[0] >= 0 && (int)q[0] < FC.nch) { memcpy(z[m], q, 16); m++; } }
  if (!m) { memset(z[0], 0, 16); m = 1; } /* sama flaga twarzy: pory i zmarszczki */
  glActiveTexture(GL_TEXTURE0 + 16); glBindTexture(GL_TEXTURE_2D, FC.tex); glActiveTexture(GL_TEXTURE0);
  glUniform1i(R.wFN, m); glUniform4fv(R.wFw, m, z[0]); glUniform4f(R.wFS, (float)FC.rows, FC.ps * k, FC.ns, 0);
  glUniform4f(R.wWr, wrinkle[0], wrinkle[1], wrinkle[2], wrinkle[3]); glUniform2f(R.wFcL, FC.lw, FC.lp); glUniform1f(R.wFlush, flush); FC.on = 1;
}
static int skinLayers;
void r_skin_layers(int lining) { skinLayers = 1 + (lining != 0); }
static KxDrape drapeNow;
void r_drape(const KxDrape *d) { drapeNow = *d; }
void r_draw_skin(const GMesh *m, const M4 *model, const M4 *bones, int nb, int mid, int a, int b, uint32_t tint) {
  if (!m || !m->n) return;
  int bl = R.smCasc ? R.smBones : R.wBones, fl = R.smCasc ? R.smFold : R.wFold, fold = nb < KX_MAX_BONES && (a || b);
  if (fold) glUniform4i(fl, nb, mid, a, b);
  glUniformMatrix4fv(bl, nb > KX_MAX_BONES ? KX_MAX_BONES : nb, GL_FALSE, bones[0].m);
  int lay = R.smCasc ? 0 : skinLayers; skinLayers = 0;
  if (lay) { glUniform1f(R.wLay, KX_LAYER_STEP); if (lay > 1) glDisable(GL_CULL_FACE); }
  int dr = drapeNow.n, ul = R.smCasc ? R.smDr : R.wDr;
  if (dr) { glUniform4f(ul, (float)drapeNow.first, (float)drapeNow.last, (float)dr, drapeNow.cz); glUniform4fv(R.smCasc ? R.smDrA : R.wDrA, dr, drapeNow.a[0]); glUniform4fv(R.smCasc ? R.smDrB : R.wDrB, dr, drapeNow.b[0]); }
  drapeNow.n = 0; skinDraw = 1; r_draw(m, model, tint); skinDraw = 0; if (dr) glUniform4f(ul, 0, 0, 0, 0);
  if (lay) { glUniform1f(R.wLay, 0); if (lay > 1) glEnable(GL_CULL_FACE); }
  if (fold) glUniform4i(fl, KX_MAX_BONES, KX_MAX_BONES, 0, 0);
  if (FC.on && !R.smCasc) { glUniform1i(R.wFN, 0); FC.on = 0; }
  M4 id = m4_identity();
  glUniformMatrix4fv(bl, 1, GL_FALSE, id.m);
}

void r_glow(float x, float y, float z, float size, float r, float g, float b) {
  if (R.nglow >= 512 || R.smCasc) return;
  static const float C[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
  float *v = &R.glowBuf[R.nglow * 6 * 9];
  for (int i = 0; i < 6; i++) {
    v[i * 9 + 0] = x; v[i * 9 + 1] = y; v[i * 9 + 2] = z;
    v[i * 9 + 3] = C[i][0]; v[i * 9 + 4] = C[i][1];
    v[i * 9 + 5] = r; v[i * 9 + 6] = g; v[i * 9 + 7] = b; v[i * 9 + 8] = size;
  }
  R.nglow++;
}

void r_halo(float x, float y, float z, float R_, float r, float g, float b) { r_glow(x, y, z, -R_, r, g, b); }

static void puff_flush(void) {
  if (!R.npuff && !R.nmark) return;
  glUseProgram(R.puff);
  vp_send(R.puff);
  glUniform3f(uloc(R.puff, "uRight"), camRight[0], camRight[1], camRight[2]);
  glUniform3f(uloc(R.puff, "uUp"), camUp[0], camUp[1], camUp[2]);
  glUniform1f(uloc(R.puff, "uTime"), g_time);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  if (R.nmark) {
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-2, -4);
    glBindVertexArray(R.markVao); glBindBuffer(GL_ARRAY_BUFFER, R.markVbo); glBufferSubData(GL_ARRAY_BUFFER, 0, R.nmark * 6 * 10 * 4, R.markBuf); glDrawArrays(GL_TRIANGLES, 0, R.nmark * 6);
    glDisable(GL_POLYGON_OFFSET_FILL); R.nmark = 0;
  }
  glBindVertexArray(R.puffVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.puffVbo);
  if (R.npuff) { /* od najdalszych, żeby ogień i dym dobrze się przesłaniały */
    static float key[256]; static short ord[256]; int n = R.npuff;
    for (int i = 0; i < n; i++) {
      const float *q = &R.puffBuf[i * 66]; float dx = q[0] - g_camPos.x, dy = q[1] - g_camPos.y, dz = q[2] - g_camPos.z, d = dx * dx + dy * dy + dz * dz; int j = i;
      while (j > 0 && key[j - 1] < d) { key[j] = key[j - 1]; ord[j] = ord[j - 1]; j--; }
      key[j] = d; ord[j] = (short)i;
    }
    for (int i = 0; i < n; i++) memcpy(&R.puffTmp[i * 66], &R.puffBuf[ord[i] * 66], 66 * sizeof(float));
    glBufferSubData(GL_ARRAY_BUFFER, 0, n * 66 * 4, R.puffTmp);
  }
  glDrawArrays(GL_TRIANGLES, 0, R.npuff * 6);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  R.npuff = 0;
  glUseProgram(R.world);
}

static void cone_flush(void) {
  if (!R.ncone) return;
  glUseProgram(R.cone);
  vp_send(R.cone);
  glUniform3f(uloc(R.cone, "uCam"), g_camPos.x, g_camPos.y, g_camPos.z);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(R.coneVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.coneVbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, R.ncone * 72 * 10 * 4, R.coneBuf);
  glDrawArrays(GL_TRIANGLES, 0, R.ncone * 72);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  R.ncone = 0;
  glUseProgram(R.world);
}

void r_cone(float x, float y, float z, float topR, float botR, float h, float r, float g, float b) {
  if (R.ncone >= 48 || R.smCasc) return;
  float dx = x - g_camPos.x, dz = z - g_camPos.z;
  if (dx * dx + dz * dz > 60 * 60) return;
  float *v = &R.coneBuf[R.ncone * 72 * 10];
  int k = 0;
  for (int i = 0; i < 12; i++) {
    float a0 = i * 6.2831853f / 12, a1 = (i + 1) * 6.2831853f / 12;
    float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
    float P[4][3] = {{x + c0 * topR, y, z + s0 * topR}, {x + c1 * topR, y, z + s1 * topR},
                     {x + c1 * botR, y - h, z + s1 * botR}, {x + c0 * botR, y - h, z + s0 * botR}};
    float Hh[4] = {0, 0, 1, 1}, C[4][2] = {{c0, s0}, {c1, s1}, {c1, s1}, {c0, s0}};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    for (int q = 0; q < 6; q++) {
      int j = idx[q];
      float *o = &v[k++ * 10];
      o[0] = P[j][0]; o[1] = P[j][1]; o[2] = P[j][2];
      o[3] = C[j][0]; o[4] = (botR - topR) / (fabsf(h) > 0.01f ? fabsf(h) : 0.01f); o[5] = C[j][1];
      o[6] = r; o[7] = g; o[8] = b; o[9] = Hh[j];
    }
  }
  R.ncone++;
}

static void puff_add(float x, float y, float z, float size, float r, float g, float b, float a, float seed) {
  if (R.npuff >= 256 || R.smCasc) return;
  static const float C[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
  float *v = &R.puffBuf[R.npuff * 6 * 11];
  for (int i = 0; i < 6; i++) {
    v[i * 11 + 0] = x; v[i * 11 + 1] = y; v[i * 11 + 2] = z;
    v[i * 11 + 3] = C[i][0]; v[i * 11 + 4] = C[i][1];
    v[i * 11 + 5] = r; v[i * 11 + 6] = g; v[i * 11 + 7] = b; v[i * 11 + 8] = a; v[i * 11 + 9] = size; v[i * 11 + 10] = seed;
  }
  R.npuff++;
}
void r_puff(float x, float y, float z, float size, float r, float g, float b, float a) { float s = x * 1.7f + z * 3.1f; puff_add(x, y, z, size, r, g, b, a, s - floorf(s)); }
void r_puff_seed(float x, float y, float z, float size, float r, float g, float b, float a, float seed) { puff_add(x, y, z, size, r, g, b, a, seed - floorf(seed)); }
void r_flame(float x, float y, float z, float size, float heat, float a, float seed) { puff_add(x, y, z, size, heat, heat, heat, a, 2 + seed - floorf(seed)); }

void r_decal(V3 p, V3 n, float size, const float *rgb, float al, int kind, float seed) {
  if (R.nmark >= MARKMAX || R.smCasc) return;
  static const float C[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
  V3 u = fabsf(n.y) > 0.9f ? v3(1, 0, 0) : v3norm(v3cross(v3(0, 1, 0), n)), w = v3cross(n, u); seed -= floorf(seed);
  if (kind != RD_WOOD) { float a = seed * 6.2831853f, c = cosf(a), s = sinf(a); V3 k = v3add(v3mul(u, c), v3mul(w, s)); w = v3cross(n, k); u = k; }
  float *v = &R.markBuf[R.nmark++ * 6 * 10], id = -2.0f - kind - fminf(seed, 0.98f) - 0.005f; p = v3add(p, v3mul(n, 0.0035f));
  for (int i = 0; i < 6; i++, v += 10) {
    V3 q = v3add(p, v3add(v3mul(u, C[i][0] * size), v3mul(w, C[i][1] * size)));
    v[0] = q.x; v[1] = q.y; v[2] = q.z; v[3] = C[i][0]; v[4] = C[i][1]; v[5] = rgb[0]; v[6] = rgb[1]; v[7] = rgb[2]; v[8] = al; v[9] = id;
  }
}
void r_jet(V3 p, V3 v, float g, float T, float w0, float w1, int seg, const float *rgb, float a, float seed) {
  if (R.smCasc || T <= 0) return; if (seg < 1) seg = 1; seed -= floorf(seed); V3 e[4]; /* 0, 1: poprzedni przekrój, 2, 3: bieżący */
  for (int i = 0; i <= seg && R.nmark < MARKMAX; i++) {
    float f = (float)i / seg, t = f * T, w = w0 + (w1 - w0) * f; V3 q = v3(p.x + v.x * t, p.y + v.y * t - 0.5f * g * t * t, p.z + v.z * t), s = v3mul(v3norm(v3cross(v3(v.x, v.y - g * t, v.z), v3sub(g_camPos, q))), w);
    e[2] = v3sub(q, s); e[3] = v3add(q, s);
    if (i) { static const unsigned char K[6] = {0, 1, 3, 0, 3, 2}; float *b = &R.markBuf[R.nmark++ * 6 * 10]; for (int j = 0; j < 6; j++, b += 10) { int k = K[j]; b[0] = e[k].x; b[1] = e[k].y; b[2] = e[k].z; b[3] = k & 1 ? 1 : -1; b[4] = k > 1 ? f : f - 1.0f / seg; b[5] = rgb[0]; b[6] = rgb[1]; b[7] = rgb[2]; b[8] = a; b[9] = (w0 > 0.09f ? -40 : -20) - seed; } }
    e[0] = e[2]; e[1] = e[3];
  }
}
void r_mark(const V3 q[4], const float *rgb, float a0, float a1, float u) {
  if (R.nmark >= MARKMAX || R.smCasc) return;
  static const unsigned char T[6] = {0, 1, 2, 0, 2, 3};
  float *v = &R.markBuf[R.nmark++ * 6 * 10], l = v3len(v3sub(q[3], q[0]));
  for (int i = 0; i < 6; i++, v += 10) {
    int k = T[i]; v[0] = q[k].x; v[1] = q[k].y; v[2] = q[k].z; v[3] = k == 1 || k == 2 ? 1 : -1; v[4] = k >= 2 ? u + l : u;
    v[5] = rgb[0]; v[6] = rgb[1]; v[7] = rgb[2]; v[8] = k >= 2 ? a1 : a0; v[9] = -1;
  }
}

#include "render_woda.h"
#include "render_trawa.h"
void r_glow_flush(void) {
  if (!gmScene) { gmScene = 1; gmark(GM_SCENE); }
  clip_gl(0); sky_draw(); grass_flush(); water_flush();
  clip_gl(1); glass_flush();
  clip_gl(0); puff_flush();
  cone_flush();
  if (!R.nglow) { clip_gl(1); return; }
  glUseProgram(R.glow);
  vp_send(R.glow);
  glUniform3f(uloc(R.glow, "uRight"), camRight[0], camRight[1], camRight[2]);
  glUniform3f(uloc(R.glow, "uUp"), camUp[0], camUp[1], camUp[2]);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(R.glowVao);
  glBindBuffer(GL_ARRAY_BUFFER, R.glowVbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, R.nglow * 6 * 9 * 4, R.glowBuf);
  glDrawArrays(GL_TRIANGLES, 0, R.nglow * 6);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  R.nglow = 0;
  glUseProgram(R.world); clip_gl(1);
}

/* ---------------------------------------------------------------- portal: drugi świat widziany przez otwór (otwarte drzwi, okno) */
static const char *VS_PO = "#version 330 core\nlayout(location=0) in vec3 aPos; uniform mat4 uVP; uniform vec3 uOrg;\nvoid main(){ gl_Position = uVP*vec4(aPos - uOrg, 1.0); }\n";
static const char *FS_PO = "#version 330 core\nout vec4 frag; uniform vec3 uC;\nvoid main(){ frag = vec4(uC, 0.0); }\n";
static void po_quad(void) { glBindVertexArray(R.poVao); glDrawArrays(GL_TRIANGLES, 0, 6); }
int r_portal_begin(const RPortal *q, const RCam *cam, const REnv *env, float spaceK, float night) {
  if (!R.ready || R.smCasc || R.mirOn || R.poOn) return 0;
  /* otwór na ekranie: przycięty do bliskiej płaszczyzny, prostokąt do nożyczek i węższego ostrosłupa odrzucania */
  float P[4][4], x0 = 1, y0 = 1, x1 = -1, y1 = -1; int in = 0; V3 w[4];
  for (int i = 0; i < 4; i++) {
    w[i] = v3add(q->c, v3add(v3mul(q->u, i == 0 || i == 3 ? -q->hw : q->hw), v3mul(q->v, i < 2 ? -q->hh : q->hh)));
    for (int r = 0; r < 4; r++) P[i][r] = g_vp.m[r] * w[i].x + g_vp.m[4 + r] * w[i].y + g_vp.m[8 + r] * w[i].z + g_vp.m[12 + r];
  }
  for (int i = 0; i < 4; i++) {
    const float *a = P[i], *b = P[(i + 1) & 3]; const float zn = 0.045f;
    if (a[3] > zn) { float x = a[0] / a[3], y = a[1] / a[3]; x0 = fminf(x0, x); x1 = fmaxf(x1, x); y0 = fminf(y0, y); y1 = fmaxf(y1, y); in++; }
    if ((a[3] > zn) != (b[3] > zn)) { float t = (zn - a[3]) / (b[3] - a[3]), x = (a[0] + (b[0] - a[0]) * t) / zn, y = (a[1] + (b[1] - a[1]) * t) / zn; x0 = fminf(x0, x); x1 = fmaxf(x1, x); y0 = fminf(y0, y); y1 = fmaxf(y1, y); in++; }
  }
  x0 = fmaxf(x0, -1); y0 = fmaxf(y0, -1); x1 = fminf(x1, 1); y1 = fminf(y1, 1);
  if (!in || x1 - x0 < 1e-3f || y1 - y0 < 1e-3f) return 0;
  r_glow_flush(); r_clip(NULL);
  if (!R.poProg) {
    R.poProg = compile(VS_PO, FS_PO, "portal"); glGenVertexArrays(1, &R.poVao); glGenBuffers(1, &R.poVbo); glBindVertexArray(R.poVao); glBindBuffer(GL_ARRAY_BUFFER, R.poVbo);
    glBufferData(GL_ARRAY_BUFFER, 72, NULL, GL_DYNAMIC_DRAW); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, (void *)0);
  }
  V3 t[6] = {w[0], w[1], w[2], w[0], w[2], w[3]};
  glBindVertexArray(R.poVao); glBindBuffer(GL_ARRAY_BUFFER, R.poVbo); glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof t, t);
  glUseProgram(R.poProg); vp_send(R.poProg); glUniform3f(uloc(R.poProg, "uC"), env->fogCol[0], env->fogCol[1], env->fogCol[2]);
  glDisable(GL_CULL_FACE); glEnable(GL_STENCIL_TEST); glStencilMask(0xFF);
  /* 1: gdzie otwór naprawdę widać; 2: w tym miejscu czysta głębia i tło drugiego świata */
  glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE); glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glDepthMask(GL_FALSE); po_quad();
  glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glDepthMask(GL_TRUE); glDepthFunc(GL_ALWAYS); glDepthRange(1, 1); po_quad();
  glDepthRange(0, 1); glDepthFunc(GL_LEQUAL); glEnable(GL_CULL_FACE);
  glEnable(GL_SCISSOR_TEST); { int a = (int)floorf((x0 * 0.5f + 0.5f) * R.rw), b = (int)floorf((y0 * 0.5f + 0.5f) * R.rh); glScissor(a, b, (int)ceilf((x1 * 0.5f + 0.5f) * R.rw) - a, (int)ceilf((y1 * 0.5f + 0.5f) * R.rh) - b); }
  R.poEnv = R.env; R.poCam = g_camPos; R.poView = g_view; R.poProj = g_proj; R.poVP = g_vp; R.poK = g_spaceK; R.poNight = nightK; R.poSky = skyDone; memcpy(R.poRight, camRight, 12); memcpy(R.poUp, camUp, 12); LUsave = LU; LMsave = LM.on;
  R.env = *env; if (R.env.exposure <= 0) R.env.exposure = 1;
  R.env.exposure = R.poEnv.exposure; g_spaceK = spaceK; nightK = night;
  cam_setup(cam); g_camToWorld = m4_inverse(g_view);
  { M4 n = g_vp; frustum_extract(&n); /* boczne ściany ostrosłupa tylko tak szerokie, jak widać otwór */
    for (int c = 0; c < 4; c++) { float *a = &g_vp.m[c * 4]; frPl[0][c] = a[0] - x0 * a[3]; frPl[1][c] = x1 * a[3] - a[0]; frPl[2][c] = a[1] - y0 * a[3]; frPl[3][c] = y1 * a[3] - a[1]; }
    for (int i = 0; i < 4; i++) { float l = sqrtf(frPl[i][0] * frPl[i][0] + frPl[i][1] * frPl[i][1] + frPl[i][2] * frPl[i][2]); if (l > 1e-8f) for (int c = 0; c < 4; c++) frPl[i][c] /= l; } }
  nLightsAll = 0; skyDone = env->interior; R.poOn = 1;
  if (!R.sh[sm_set(env->interior)].smSize) { R.smSet = sm_set(env->interior); shadow_targets(16); glBindFramebuffer(GL_FRAMEBUFFER, R.msaaActive ? R.msFbo : R.hdrFbo); }
  view_program();
  return 1;
}
void r_portal_end(void) {
  if (!R.poOn) return;
  r_glow_flush(); r_clip(NULL); R.poOn = 0;
  glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
  R.env = R.poEnv; g_camPos = R.poCam; g_view = R.poView; g_proj = R.poProj; g_vp = R.poVP; g_spaceK = R.poK; nightK = R.poNight; skyDone = R.poSky; memcpy(camRight, R.poRight, 12); memcpy(camUp, R.poUp, 12);
  g_camToWorld = m4_inverse(g_view); frustum_extract(&g_vp);
  view_program(); LU = LUsave; LM.on = LMsave; lights_send(); nLightsAll = 0;
}

/* ---------------------------------------------------------------- lusterko: drugi, wąski widok tej samej klatki */
static const char *VS_MIR = "#version 330 core\nlayout(location=0) in vec3 aPos; layout(location=1) in vec2 aUV; uniform mat4 uVP; uniform vec3 uOrg; out vec2 vUV;\nvoid main(){ vUV = aUV; gl_Position = uVP*vec4(aPos - uOrg, 1.0); }\n";
static const char *FS_MIR = "#version 330 core\nin vec2 vUV; out vec4 frag; uniform sampler2D uSrc; uniform vec4 uSky; uniform vec3 uTint;\n"
  "void main(){ vec3 c = mix(texture(uSrc, vUV).rgb, uSky.rgb*(0.35 + 0.65*vUV.y), uSky.a); vec2 e = min(vUV, 1.0 - vUV); float k = smoothstep(0.0, 0.10, min(e.x*4.0, e.y)); frag = vec4(c*uTint*mix(0.45, 1.0, k), 0.0); }\n";
int r_mirror_begin(V3 eye, const REnv *env, const RMirror *q) {
  if (!R.ready || g_cfg.tier < 1 || R.smCasc || KX_ENV("KX_NOMIRROR")) { R.mirOk = 0; return 0; }
  V3 n = v3cross(q->u, q->v), d = v3sub(q->c, eye); float dist = -v3dot(d, n); /* oko przed taflą: dist > 0 */
  if (dist < 0.03f) return 0;
  float age = g_time - R.mirT; if (R.mirOk && age >= 0 && age < 0.030f) return 0; /* połowa klatek: w wąskim lusterku tego nie widać */
  R.mirT = g_time;
  if (!R.mirFbo) {
    R.mirW = 512; R.mirH = 128;
    glGenFramebuffers(1, &R.mirFbo); glBindFramebuffer(GL_FRAMEBUFFER, R.mirFbo);
    R.mirTex = make_tex(R.mirW, R.mirH, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.mirTex, 0);
    R.mirDepth = make_tex(R.mirW, R.mirH, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, R.mirDepth, 0);
  }
  world_program(); tex_level();
  R.env = *env; if (R.env.exposure <= 0) R.env.exposure = 1;
  /* oko odbite za taflą patrzy przez nią jak przez okno: ukośny ostrosłup, którego bliska płaszczyzna leży na tafli */
  V3 e = v3add(eye, v3mul(n, -2 * dist)); g_camPos = e;
  V3 w = v3mul(q->u, -1); /* prawa strona widoku zza tafli to lewa patrzącego */
  float cx = v3dot(v3sub(q->c, e), w), cy = v3dot(v3sub(q->c, e), q->v), l = cx - q->hw, r = cx + q->hw, b = cy - q->hh, t = cy + q->hh, zn = dist, zf = q->range;
  M4 rot = m4_identity(); rot.m[0] = w.x; rot.m[4] = w.y; rot.m[8] = w.z; rot.m[1] = q->v.x; rot.m[5] = q->v.y; rot.m[9] = q->v.z; rot.m[2] = -n.x; rot.m[6] = -n.y; rot.m[10] = -n.z;
  M4 p = m4_identity(); p.m[0] = 2 * zn / (r - l); p.m[5] = 2 * zn / (t - b); p.m[8] = (r + l) / (r - l); p.m[9] = (t + b) / (t - b); p.m[10] = -(zf + zn) / (zf - zn); p.m[11] = -1; p.m[14] = -2 * zf * zn / (zf - zn); p.m[15] = 0;
  g_proj = p; g_view = m4_mul(rot, m4_translate(-e.x, -e.y, -e.z)); g_vp = m4_mul(g_proj, g_view);
  camRight[0] = rot.m[0]; camRight[1] = rot.m[4]; camRight[2] = rot.m[8]; camUp[0] = rot.m[1]; camUp[1] = rot.m[5]; camUp[2] = rot.m[9];
  view_begin(R.mirFbo, R.mirW, R.mirH, env); R.mirOn = 1;
  return 1;
}
void r_mirror_end(void) {
  nGlass = 0; r_glow_flush(); R.mirOn = 0; R.mirOk = 1; nLightsAll = 0; R.nglow = R.ncone = R.npuff = R.nmark = 0;
}
void r_mirror_draw(const RMirror *q) {
  if (R.smCasc || R.mirOn) return;
  if (!R.mirProg) {
    R.mirProg = compile(VS_MIR, FS_MIR, "mirror"); glGenVertexArrays(1, &R.mirVao); glGenBuffers(1, &R.mirVbo); glBindVertexArray(R.mirVao); glBindBuffer(GL_ARRAY_BUFFER, R.mirVbo);
    glBufferData(GL_ARRAY_BUFFER, 34 * 5 * 4, NULL, GL_DYNAMIC_DRAW); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void *)0); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void *)12);
  }
  float v[34 * 5]; int n = 0;
  for (int i = -1; i < 33; i++) { /* wachlarz: prostokąt o zaokrąglonych rogach */
    float x = 0, y = 0;
    if (i >= 0) { int k = (i & 31) / 8; float a = ((i & 31) % 8 / 7.0f + k) * 1.5707963f, sx = k == 0 || k == 3 ? 1 : -1, sy = k < 2 ? 1 : -1; x = sx * (q->hw - q->r) + cosf(a) * q->r; y = sy * (q->hh - q->r) + sinf(a) * q->r; }
    V3 p = v3add(q->c, v3add(v3mul(q->u, x), v3mul(q->v, y))); float *o = &v[n++ * 5]; o[0] = p.x; o[1] = p.y; o[2] = p.z; o[3] = 0.5f - 0.5f * x / q->hw; o[4] = 0.5f + 0.5f * y / q->hh;
  }
  glUseProgram(R.mirProg); vp_send(R.mirProg);
  const REnv *e = &R.env; glUniform4f(uloc(R.mirProg, "uSky"), e->skyHorizon[0] * 0.6f + e->ambSky[0] * 0.3f, e->skyHorizon[1] * 0.6f + e->ambSky[1] * 0.3f, e->skyHorizon[2] * 0.6f + e->ambSky[2] * 0.3f, R.mirOk ? 0 : 1); glUniform3f(uloc(R.mirProg, "uTint"), 0.80f, 0.83f, 0.82f);
  glUniform1i(uloc(R.mirProg, "uSrc"), 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, R.mirTex);
  glDisable(GL_CULL_FACE); glBindVertexArray(R.mirVao); glBindBuffer(GL_ARRAY_BUFFER, R.mirVbo); glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof v, v); glDrawArrays(GL_TRIANGLE_FAN, 0, n);
  glEnable(GL_CULL_FACE); glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex); glUseProgram(R.world);
}
void r_mirror_lost(void) { R.mirOk = 0; }

#define KX_OPAD_IMPL
#include "render_opad.h"

void r_viewmodel_begin(float fov) {
  r_glow_flush();
  glDepthRange(0.0, 0.02); /* broń zawsze z przodu, bez kasowania głębi sceny (potrzebnej SSR/SSAO) */
  float aspect = (float)R.rw / R.rh;
  M4 proj = m4_perspective(fov * 3.14159265f / 180.0f, aspect, 0.01f, 10.0f);
  glUseProgram(R.world);
  /* broń w przestrzeni świata (model = kamera->świat * lokalna), osobna projekcja */
  vp_world(&proj, &g_view, g_camPos);
  vmActive = 1;
  glUniform1i(R.wVM, 1);
}

void r_viewmodel_end(void) {
  glDepthRange(0.0, 1.0);
  glUseProgram(R.world);
  vp_world(&g_proj, &g_view, g_camPos);
  glUniform1i(R.wVM, 0);
  vmActive = 0;
}

static void fullscreen(void) {
  glBindVertexArray(R.emptyVao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

/* ostrość na odległości focus (w układzie kamery), strength 0..1.2; działa na najbliższą klatkę, 0 = wyłączone i bez kosztu */
void r_dof(float focus, float strength) { R.dofZ = focus; R.dofK = g_cfg.tier > 0 ? strength : 0; }
static void dof_pass(unsigned src) {
  if (!R.dofFbo) {
    R.dw = R.rw / 2; R.dh = R.rh / 2;
    glGenFramebuffers(1, &R.dofFbo); glBindFramebuffer(GL_FRAMEBUFFER, R.dofFbo);
    R.dofTex = make_tex(R.dw, R.dh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, R.dofTex, 0);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, R.dofFbo);
  glViewport(0, 0, R.dw, R.dh);
  glUseProgram(R.dof);
  glUniform1i(uloc(R.dof, "uSrc"), 0); glUniform1i(uloc(R.dof, "uDepth"), 1);
  glUniform4f(uloc(R.dof, "uDof"), R.dofZ, R.dofK, g_proj.m[10], g_proj.m[14]);
  glUniform2f(uloc(R.dof, "uRes"), (float)R.dw, (float)R.dh); glUniform1f(uloc(R.dof, "uLim"), 5.0f / fmaxf(R.env.exposure, 0.1f));
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, R.hdrDepth);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, src);
  fullscreen();
}

void r_adapt_snap(void) { R.aSnap = 1; }
void r_grade(float sat, float warm, float vignette, float flash) {
  R.grade[0] = sat; R.grade[1] = warm; R.grade[2] = vignette; R.grade[3] = flash;
}

void r_frame_end(void) {
  r_glow_flush(); gmark(GM_FX);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  if (R.msaaActive) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, R.msFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, R.hdrFbo);
    glBlitFramebuffer(0, 0, R.rw, R.rh, 0, 0, R.rw, R.rh, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
  }
  glActiveTexture(GL_TEXTURE0);
  unsigned src = R.hdrTex;
  int ssr = g_cfg.ssr && R.env.wet > 0.01f, mips = ssr && !R.env.interior; /* wnętrza też: wet = połysk podłogi */
  if (ssr || g_cfg.ssao) {
    glBindFramebuffer(GL_FRAMEBUFFER, R.postFbo);
    glViewport(0, 0, R.rw, R.rh);
    glUseProgram(R.post);
    glUniform1i(uloc(R.post, "uSrc"), 0);
    glUniform1i(uloc(R.post, "uDepth"), 1);
    M4 ip = m4_inverse(g_proj);
    glUniformMatrix4fv(uloc(R.post, "uProj"), 1, GL_FALSE, g_proj.m);
    glUniformMatrix4fv(uloc(R.post, "uInvProj"), 1, GL_FALSE, ip.m);
    glUniformMatrix4fv(uloc(R.post, "uView"), 1, GL_FALSE, g_view.m);
    glUniformMatrix4fv(uloc(R.post, "uInvView"), 1, GL_FALSE, g_camToWorld.m);
    glUniform2f(uloc(R.post, "uRes"), (float)R.rw, (float)R.rh);
    glUniform1f(uloc(R.post, "uTime"), g_time);
    glUniform1f(uloc(R.post, "uSSR"), ssr ? 1.0f : 0.0f); glUniform1f(uloc(R.post, "uRain"), R.env.interior ? 0 : R.env.rain);
    glUniform3fv(uloc(R.post, "uAmbSky"), 1, R.env.ambSky); glUniform3fv(uloc(R.post, "uAmbGround"), 1, R.env.ambGround); glUniform3fv(uloc(R.post, "uSkyTop"), 1, R.env.skyTop); glUniform3fv(uloc(R.post, "uSkyHor"), 1, R.env.skyHorizon);
    glUniform1f(uloc(R.post, "uSpace2"), g_spaceK * g_spaceK);
    glUniform1f(uloc(R.post, "uAO"), g_cfg.ssao ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, R.hdrDepth);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, R.hdrTex);
    if (mips) { glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 5); glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); }
    fullscreen();
    if (mips) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    src = R.postTex;
  }
  if (R.dofK > 0.01f) dof_pass(src);
  gmark(GM_POST);
  { /* adaptacja oka: cel z tego kadru, przejście płynne; po zmianie miejsca (r_adapt_snap) od razu */
    float dt = g_time - R.aTime; R.aTime = g_time;
    if (dt < 0 || dt > 0.25f) dt = 0.25f;
    if (R.env.adaptKey <= 0) { R.env.adaptKey = 0.14f; }
    int nx = R.aCur ^ 1;
    glBindFramebuffer(GL_FRAMEBUFFER, R.aFbo[nx]);
    glViewport(0, 0, 1, 1);
    glUseProgram(R.adapt);
    glUniform1i(uloc(R.adapt, "uSrc"), 0); glUniform1i(uloc(R.adapt, "uPrev"), 4);
    glUniform1f(uloc(R.adapt, "uExp"), R.env.exposure); glUniform1f(uloc(R.adapt, "uDt"), R.aSnap ? -1.0f : dt); glUniform1f(uloc(R.adapt, "uKey"), R.env.adaptKey);
    glUniform3f(uloc(R.adapt, "uLim"), 0.70f, 2.1f, 0.55f); /* najciemniej, najjaśniej, siła (1 = pełna) */
    glActiveTexture(GL_TEXTURE0 + 4); glBindTexture(GL_TEXTURE_2D, R.aTex[R.aCur]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, src);
    fullscreen();
    R.aCur = nx; R.aSnap = 0;
    glActiveTexture(GL_TEXTURE0 + 4); glBindTexture(GL_TEXTURE_2D, R.aTex[nx]); glActiveTexture(GL_TEXTURE0);
  }
  if (g_cfg.bloom) {
    /* jasne fragmenty -> poziom 0 */
    glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[0]);
    glViewport(0, 0, R.bw[0], R.bh[0]);
    glUseProgram(R.bright);
    glUniform1i(uloc(R.bright, "uSrc"), 0); glUniform1i(uloc(R.bright, "uAd"), 4);
    glUniform1f(uloc(R.bright, "uExp"), R.env.exposure);
    glBindTexture(GL_TEXTURE_2D, src);
    fullscreen();
    for (int l = 0; l < 3; l++) {
      if (l > 0) {
        glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[l * 2]);
        glViewport(0, 0, R.bw[l], R.bh[l]);
        glUseProgram(R.down);
        glUniform1i(uloc(R.down, "uSrc"), 0);
        glBindTexture(GL_TEXTURE_2D, R.bTex[(l - 1) * 2]);
        fullscreen();
      }
      glUseProgram(R.blur);
      glUniform1i(uloc(R.blur, "uSrc"), 0);
      glViewport(0, 0, R.bw[l], R.bh[l]);
      for (int it = 0; it < (l == 0 ? 1 : 2); it++) { /* największy poziom: 1 przebieg wystarcza */
        glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[l * 2 + 1]);
        glUniform2f(uloc(R.blur, "uDir"), 1, 0);
        glBindTexture(GL_TEXTURE_2D, R.bTex[l * 2]);
        fullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[l * 2]);
        glUniform2f(uloc(R.blur, "uDir"), 0, 1);
        glBindTexture(GL_TEXTURE_2D, R.bTex[l * 2 + 1]);
        fullscreen();
      }
    }
  }
  gmark(GM_BLOOM);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, g_winW, g_winH);
  glUseProgram(R.final);
  glUniform1i(uloc(R.final, "uSrc"), 0);
  glUniform1i(uloc(R.final, "uB1"), 1);
  glUniform1i(uloc(R.final, "uB2"), 2);
  glUniform1i(uloc(R.final, "uB3"), 3); glUniform1i(uloc(R.final, "uAd"), 4);
  glUniform1f(uloc(R.final, "uExp"), R.env.exposure);
  glUniform1f(uloc(R.final, "uBloom"), g_cfg.bloom ? 0.55f : 0.0f);
  glUniform1f(uloc(R.final, "uTime"), g_time);
  glUniform1f(uloc(R.final, "uSat"), R.grade[0]);
  glUniform1f(uloc(R.final, "uWarm"), R.grade[1]);
  glUniform1f(uloc(R.final, "uVig"), R.grade[2]);
  glUniform1f(uloc(R.final, "uFlash"), R.grade[3]);
  glUniform2f(uloc(R.final, "uRes"), (float)g_winW, (float)g_winH);
  glUniform1f(uloc(R.final, "uFxaa"), g_cfg.fxaa && !R.msaaActive ? 1.0f : 0.0f);
  glUniform1f(uloc(R.final, "uSharp"), R.rw >= g_winW ? 0.0f : fminf(1.1f, (100 - 100.0f * R.rw / g_winW) * 0.03f));
  glBindTexture(GL_TEXTURE_2D, src);
  for (int i = 1; i <= 3; i++) {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_2D, R.bTex[(i - 1) * 2]);
  }
  glUniform4f(uloc(R.final, "uDof"), R.dofZ, R.dofK > 0.01f ? R.dofK : 0.0f, 0, 0); glUniform1i(uloc(R.final, "uDofT"), 5);
  if (R.dofK > 0.01f) { glActiveTexture(GL_TEXTURE0 + 5); glBindTexture(GL_TEXTURE_2D, R.dofTex); }
  R.dofK = 0;
  glActiveTexture(GL_TEXTURE0);
  fullscreen(); gmark(GM_FINAL);
  gpu_query_end();
  dynres_update();
}

int r_project(float x, float y, float z, float *sx, float *sy) {
  float v[4] = {x, y, z, 1}, o[4];
  for (int r = 0; r < 4; r++) o[r] = g_vp.m[r] * v[0] + g_vp.m[4 + r] * v[1] + g_vp.m[8 + r] * v[2] + g_vp.m[12 + r];
  if (o[3] < 0.05f) return 0;
  float nx = o[0] / o[3], ny = o[1] / o[3];
  float px = (nx * 0.5f + 0.5f) * g_winW, py = (1 - (ny * 0.5f + 0.5f)) * g_winH;
  *sx = (px - g_uiOffX) / g_uiScale;
  *sy = (py - g_uiOffY) / g_uiScale;
  return 1;
}

/* ---------------------------------------------------------------- render do tekstury */
RTarget rt_create(int w, int h) {
  RTarget t;
  t.w = w; t.h = h;
  glGenFramebuffers(1, &t.fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
  t.tex = make_tex(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
  glGenRenderbuffers(1, &t.depth);
  glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return t;
}

/* portret: prosta scena ze światłem, bez postprocesu (ton mapowany w shaderze przez ekspozycję) */
void rt_begin(RTarget *t, uint32_t clear) {
  glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
  glViewport(0, 0, t->w, t->h);
  glClearColor(((clear >> 16) & 255) / 255.0f, ((clear >> 8) & 255) / 255.0f, (clear & 255) / 255.0f, ((clear >> 24) & 255) / 255.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glUseProgram(R.world);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, R.worldTex);
  M4 id = m4_identity();
  glUniformMatrix4fv(R.wBones, 1, GL_FALSE, id.m); glUniform4i(R.wFold, KX_MAX_BONES, KX_MAX_BONES, 0, 0); glVertexAttrib4f(5, 0, 0, 0, 0);
}
static M4 portraitVP;
/* portret: kamera patrzy z eye na target, oświetlenie studyjne (klucz + kontra), bez mgły */
void r_portrait_begin(RTarget *t, V3 eye, V3 target, float fov) {
  rt_begin(t, 0x00000000);
  M4 proj = m4_perspective(fov * 3.14159265f / 180.0f, (float)t->w / t->h, 0.05f, 20.0f);
  V3 f = v3norm(v3sub(target, eye));
  float yaw = atan2f(f.x, f.z), pitch = asinf(f.y);
  M4 rot = m4_mul(m4_rotx(-pitch), m4_roty(3.14159265f - yaw));
  M4 view = m4_mul(rot, m4_translate(-eye.x, -eye.y, -eye.z));
  M4 vp = m4_mul(proj, view);
  portraitVP = vp;
  vp_world(&proj, &view, eye);
  glUniform3f(R.wCam, eye.x, eye.y, eye.z);
  glUniform1f(uloc(R.world, "uOut"), 0); glUniform1f(uloc(R.world, "uShadow"), 0);
  if (!SH.smSize) { shadow_targets(16); glBindFramebuffer(GL_FRAMEBUFFER, t->fbo); }
  glUniform1i(uloc(R.world, "uSM0"), 5); glUniform1i(uloc(R.world, "uSM1"), 6);
  glActiveTexture(GL_TEXTURE0 + 5); glBindTexture(GL_TEXTURE_2D, SH.smTex[0]);
  glActiveTexture(GL_TEXTURE0 + 6); glBindTexture(GL_TEXTURE_2D, SH.smTex[1]);
  glActiveTexture(GL_TEXTURE0);
  glUniform1i(R.wTex, 0);
  glUniform1i(R.wVM, 2);
  glUniform3f(R.wAmbSky, 0.32f, 0.3f, 0.3f);
  glUniform3f(R.wAmbGround, 0.12f, 0.1f, 0.1f);
  glUniform3f(R.wSunDir, 0.6f, 0.5f, 0.7f);
  glUniform3f(R.wSunCol, 1.1f, 0.95f, 0.8f);
  glUniform3f(R.wFogCol, 0, 0, 0);
  glUniform1f(R.wFogDens, 0.0f);
  glUniform1f(R.wWet, 0);
  glUniform1f(R.wTime, g_time);
  float pos[4] = {-0.6f, 1.1f, -0.5f, 3.0f}, col[4] = {0.5f, 0.6f, 0.9f, 1};
  glUniform4fv(R.wLPos, 1, pos);
  glUniform4fv(R.wLCol, 1, col);
  glUniform1i(R.wNL, 1);
}
void r_portrait_light(V3 d, V3 key, V3 sky, V3 gnd) {
  d = v3norm(d);
  glUniform3f(R.wSunDir, d.x, d.y, d.z);
  glUniform3f(R.wSunCol, key.x, key.y, key.z);
  glUniform3f(R.wAmbSky, sky.x, sky.y, sky.z);
  glUniform3f(R.wAmbGround, gnd.x, gnd.y, gnd.z);
}
void r_portrait_project(V3 p, float *u, float *v) {
  const float *m = portraitVP.m;
  float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13], w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
  if (w < 1e-4f) w = 1e-4f;
  *u = 0.5f + 0.5f * x / w; *v = 0.5f - 0.5f * y / w;
}
void rt_mipmaps(RTarget *t) {
  glBindTexture(GL_TEXTURE_2D, t->tex);
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
}
void r_portrait_end(void) {
  glUniform1i(R.wVM, 0);
  rt_end();
}

void rt_end(void) {
  glBindFramebuffer(GL_FRAMEBUFFER, R.msaaActive ? R.msFbo : R.hdrFbo);
  glViewport(0, 0, R.rw, R.rh);
}

/* rozmyta kopia kadru: korzysta z buforów poświaty (po r_frame_end są wolne) */
unsigned r_backdrop(void) {
  if (!R.bFbo[4]) return 0;
  glDisable(GL_BLEND);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, R.bFbo[0]);
  glBlitFramebuffer(0, 0, g_winW, g_winH, 0, 0, R.bw[0], R.bh[0], GL_COLOR_BUFFER_BIT, GL_LINEAR);
  glActiveTexture(GL_TEXTURE0);
  glUseProgram(R.down);
  glUniform1i(uloc(R.down, "uSrc"), 0);
  for (int l = 1; l < 3; l++) {
    glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[l * 2]);
    glViewport(0, 0, R.bw[l], R.bh[l]);
    glBindTexture(GL_TEXTURE_2D, R.bTex[(l - 1) * 2]);
    fullscreen();
  }
  glUseProgram(R.blur);
  glUniform1i(uloc(R.blur, "uSrc"), 0);
  for (int it = 0; it < 4; it++) {
    glBindFramebuffer(GL_FRAMEBUFFER, R.bFbo[5 - (it & 1)]);
    glUniform2f(uloc(R.blur, "uDir"), it & 1 ? 0 : 1, it & 1 ? 1 : 0);
    glBindTexture(GL_TEXTURE_2D, R.bTex[4 + (it & 1)]);
    fullscreen();
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, g_winW, g_winH);
  return R.bTex[4];
}

void r_image_stats(float x0, float y0, float x1, float y1, float *black, float *white, float mean[3]) {
  int w = g_winW, h = g_winH, b = 0, c = 0, n = 0; double s[3] = {0}; uint8_t *px = (uint8_t *)malloc((size_t)w * h * 4); glBindFramebuffer(GL_FRAMEBUFFER, 0); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
  for (int y = (int)(h * (1 - y1)); y < (int)(h * (1 - y0)); y++) for (int x = (int)(w * x0); x < (int)(w * x1); x++, n++) { const uint8_t *p = px + ((size_t)y * w + x) * 4; b += p[0] < 5 && p[1] < 5 && p[2] < 5; c += p[0] > 248 && p[1] > 248 && p[2] > 248; for (int k = 0; k < 3; k++) s[k] += p[k]; }
  free(px); if (n < 1) n = 1; *black = (float)b / n; *white = (float)c / n; for (int k = 0; k < 3; k++) mean[k] = (float)(s[k] / n / 255);
}
/* ---------------------------------------------------------------- zrzut ekranu (BMP 24-bit) */
int r_screenshot(const char *path) {
  int w = g_winW, h = g_winH;
  uint8_t *px = (uint8_t *)malloc((size_t)w * h * 4);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
  FILE *f = fopen(path, "wb");
  if (!f) { free(px); return 0; }
  int row = (w * 3 + 3) & ~3;
  int size = 54 + row * h;
  uint8_t hd[54] = {'B', 'M'};
  hd[2] = size; hd[3] = size >> 8; hd[4] = size >> 16; hd[5] = size >> 24;
  hd[10] = 54; hd[14] = 40;
  hd[18] = w; hd[19] = w >> 8; hd[22] = h; hd[23] = h >> 8;
  hd[26] = 1; hd[28] = 24;
  fwrite(hd, 1, 54, f);
  uint8_t *line = (uint8_t *)calloc(row, 1);
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      uint8_t *p = px + ((size_t)y * w + x) * 4;
      line[x * 3] = p[2]; line[x * 3 + 1] = p[1]; line[x * 3 + 2] = p[0];
    }
    fwrite(line, 1, row, f);
  }
  free(line);
  fclose(f);
  free(px);
  return 1;
}
