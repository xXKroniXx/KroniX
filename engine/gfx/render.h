/* KroniX Engine — Renderer GPU (OpenGL 3.3 core): matematyka, budowanie siatek, oświetlenie, postprocess, UI 2D. */
#ifndef RENDER_H
#define RENDER_H
#include "kx_wear.h"
#include <math.h>
#include <stdint.h>

/* ------------------------------------------------------------------ matematyka */
typedef struct { float x, y, z; } V3;
typedef struct { float m[16]; } M4; /* kolumnowo, jak w OpenGL */

static inline V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 v3add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 v3sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 v3mul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 v3cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float v3len(V3 a) { return sqrtf(v3dot(a, a)); }
static inline V3 v3norm(V3 a) { float l = v3len(a); return l > 1e-8f ? v3mul(a, 1.0f / l) : (V3){0, 1, 0}; } /* zdegenerowany wektor → „w górę” (nigdy NaN w shaderze) */

M4 m4_identity(void);
M4 m4_mul(M4 a, M4 b);
M4 m4_translate(float x, float y, float z);
M4 m4_scale(float x, float y, float z);
M4 m4_rotx(float a);
M4 m4_roty(float a);
M4 m4_rotz(float a);
M4 m4_perspective(float fovy, float aspect, float zn, float zf);
M4 m4_ortho(float l, float r, float b, float t, float n, float f);
V3 m4_point(M4 m, V3 p);
V3 m4_dir(M4 m, V3 d);

/* ------------------------------------------------------------------ siatki */
enum { VF_ALPHATEST = 1, VF_UNLIT = 2, VF_NOFOG = 4, VF_WATER = 8, VF_FOLIAGE = 16, VF_FIRE = 32,
       VF_NIGHT = 64, /* emisja skalowana porą dnia (r_set_night): okna, neony, szyldy */
       VF_WINDOWS = 128 /* tekstura z oknami (alfa > 0.7 = szyba): w dzień szyby gasną do ciemnego szkła */ };
typedef struct {
  float p[3], n[3], uv[3]; /* uv[2] = warstwa tablicy tekstur */
  uint8_t c[4];            /* kolor (sRGB) + a = emisja */
  uint8_t bone, flags, bone2, w2; /* druga kość i jej waga (0..255): miękkie zgięcia */
} Vert;
#define VB_BLEND 255 /* bone siatki gruntu: bone2 to druga warstwa tekstury (ta sama w całym trójkącie), w2 jej udział; uv drugiej warstwy = pozycja * 0,5 * mnożnik materiału */
#define VB_DYE 252 /* bone siatki z materiałem MK_DYE: barwa części A to zwykła barwa wierzchołka, części B to 5-6-5 w bone2 | w2 << 8 (vert_dye) */
#define VB_WIRE 253 /* bone drutu (mb_wire): oś i kierunek, szerokość liczy shader */
#define VB_LINE 254 /* bone linii malowanej na jezdni: rysuje ją mb_line */

typedef struct { Vert *v; int n, cap; } MB; /* budowniczy siatki */
typedef struct { unsigned vao, vbo, ebo, sbo; int n, cap; int ni, wide; int nmid, nbig; /* gm_stream_*: tyle pierwszych indeksów wystarcza z daleka */ float bmin[3], bmax[3]; } GMesh; /* ni > 0: siatka indeksowana (wide: 32 bity) */

void mb_init(MB *b);
void mb_free(MB *b);
void mb_reset(MB *b);
/* linia na jezdni, wygładzona na każdą odległość: a, b = końce na osi linii, side = kierunek jej szerokości (poziomy, jednostkowy), hw = pół szerokości.
 * uva, uvb = położenie obu końców w układzie drogi {lat, s}, takie jak faktury jezdni; us = skala tej faktury, c0, c1 = barwa jezdni na końcach.
 * across = 1: linia biegnie w poprzek (wzdłuż lat). Kreska zajmuje duty okresu P (poniżej 16 jednostek) i zaczyna się w ułamku okresu phase; duty >= 1 = ciągła. yellow: żółta zamiast białej. */
void mb_line(MB *o, V3 a, V3 b, V3 side, float hw, const float uva[2], const float uvb[2], float us, int layer, uint32_t c0, uint32_t c1, int across, float P, float duty, float phase, int kind);
void vert_dye(Vert *v, int n, uint32_t a, uint32_t b); /* barwy części A i B siatki VB_DYE; 0 = bez zmiany (inne wierzchołki zostają) */
void vert_dim(Vert *v, float k); /* przyciemnia wierzchołek; w siatce VB_DYE obie barwy */
enum { KXL_WHITE, KXL_YELLOW, KXL_RAIL /* wyślizgana stal szyny */, KXL_GROOVE /* rowek przy szynie */ }; /* kind w mb_line; szyna i rowek tylko jako linie ciągłe */
void mb_wire(MB *o, V3 a, V3 b, float hw); /* cienki drut albo lina bieżącym kolorem: nie rozpada się na kropki w oddali */
Vert *mb_push(MB *b, int n);
/* Uproszczona kopia siatki na dal: wierzchołki z jednej kratki (bok cell) schodzą do ich środka ciężkości, znikają trójkąty, które się przy tym zapadły
 * albo powtórzyły. Bryła się nie dziurawi, więc nadaje się też do cieni. out musi być zainicjowane; dopisuje na końcu. */
void mb_cluster(const MB *in, float cell, MB *out);
/* wspólne parametry „malowania” kolejnych prymitywów */
typedef struct { uint32_t col; int layer; float emis; int bone; int flags; float uvs; uint32_t dye; /* barwa części B warstwy MK_DYE (col = część A); 0 = zwykła warstwa */ } Paint;
extern Paint P_; /* bieżący pędzel */
void mb_paint(uint32_t col, int layer); /* ustawia kolor i warstwę tekstury, zeruje resztę */
void mb_tri(MB *b, V3 a, V3 c, V3 d, const float *uva, const float *uvc, const float *uvd);
void mb_quad(MB *b, V3 a, V3 c, V3 d, V3 e, float u0, float v0, float u1, float v1); /* a-c-d-e CCW, uv a=(u0,v1) */
void mb_quad_world(MB *b, V3 a, V3 c, V3 d, V3 e); /* uv z położenia w świecie * P_.uvs */
void mb_layer_grain(int layer); /* warstwa ze słojami wzdłuż u (drewno): mb_quad_world, mb_box i mb_rbox kładą je wzdłuż dłuższego boku każdej deski */
void mb_box(MB *b, V3 mn, V3 mx);                    /* prostopadłościan, uv w skali świata */
void mb_box_faces(MB *b, V3 mn, V3 mx, int faceMask); /* bity: 1 -x, 2 +x, 4 -y, 8 +y, 16 -z, 32 +z */
void mb_cyl(MB *b, V3 base, float r0, float r1, float h, int seg, int caps);
void mb_cyl_x(MB *b, V3 c, float r, float len, int seg, int caps); /* oś X */
void mb_cyl_z(MB *b, V3 c, float r, float len, int seg, int caps); /* oś Z */
void mb_sphere(MB *b, V3 c, float rx, float ry, float rz, int seg);
void mb_rbox(MB *b, V3 mn, V3 mx, float bevel); /* fazowany prostopadłościan (miękki wygląd) */
void mb_arch_z(MB *b, V3 c, float r, float thick, float hw, float a0, float a1, int seg); /* łuk (błotnik, sklepienie) wokół osi z, kąty od +x do +y */
/* płat z siatki nu x nv punktów (wiersz po wierszu, od góry) z gładkimi normalnymi: zasłony, flagi, obrusy; two = widoczny z obu stron */
void mb_sheet(MB *b, const V3 *p, int nu, int nv, float u1, float v1, int two);
void mb_beam(MB *b, V3 a, V3 c, float hw); /* belka o przekroju kwadratowym 2*hw między punktami a i c (zastrzały, kratownice) */
/* Gładka powierzchnia parametryczna: f(u,v) dla u,v w 0..1, normalne liczone z siatki (wygładzone).
 * Strona zewnętrzna = dP/du x dP/dv. uv ma na wejściu wartości liniowe z prostokąta (u0,v0)-(u1,v1); funkcja może je nadpisać. */
enum { SURF_CLOSED = 1 /* u zawija się bez szwu */, SURF_TWOSIDED = 2, SURF_FLIP = 4 };
typedef V3 (*SurfFn)(float u, float v, const void *ctx, float *uv);
void mb_surf(MB *b, int nu, int nv, SurfFn f, const void *ctx, float u0, float v0, float u1, float v1, int mode);
/* Bryła z pierścieni (od dołu do góry): przekrój superelipsa |x/rx|^sq + |z/rz|^sq = 1 (2 = elipsa, 4 = prawie prostokąt).
 * Ręce, nogi, tułowia, wazony, dzioby łodzi... caps: 1 = dno, 2 = góra. */
typedef struct { float y, cx, cz, rx, rz; } MbRing;
void mb_loft(MB *b, const MbRing *r, int n, int seg, float sq, int caps);
MbRing mb_ring_at(const MbRing *r, int n, float y);             /* pierścień na wysokości y (interpolacja) */
V3 mb_ring_pt(MbRing r, float sq, float ang);                   /* punkt obwodu; ang od +z w stronę +x */
float mb_loft_z(const MbRing *r, int n, float sq, float x, float y, int back); /* z powierzchni nad punktem (x,y): przyklejanie detali */
void mb_append_tf(MB *dst, const MB *src, M4 tf);
/* otwór w poziomej nawierzchni (zejście do piwnicy, studnia, dół): prostokąt obrócony o yaw, y = poziom nawierzchni */
typedef struct { float x, z, yaw, hw, hd, y; } KxHole;
void mb_punch(MB *o, int from, const KxHole *h, int n); /* wycina otwory z poziomych trójkątów od wierzchołka from; resztę trójkąta dzieli bez śladu */
extern float mb_uvXZ; /* skala pozioma tekstur kładzionych według świata (domyślnie 1) */
void mb_colorize_ao(MB *b, float (*ao)(float x, float y, float z));

GMesh gm_upload(const MB *b);              /* statyczna: łączy powtórzone wierzchołki i dodaje indeksy (gładkie siatki: ~5x mniej pracy i pamięci GPU) */
GMesh gm_upload_raw(const MB *b);          /* bez sklejania: do siatek wysyłanych w trakcie gry (strumieniowanie), gdy liczy się czas klatki */
GMesh gm_upload_indexed(const Vert *v, int nv, const uint32_t *ix, int ni); /* gotowe indeksy (kx_batch) */
/* gotowa siatka z indeksami w kilku poziomach szczegółu na wspólnym buforze wierzchołków (postacie, pojazdy z plików) */
void gm_upload_lods(GMesh *out, int nlod, const Vert *v, int nv, const uint16_t *const *idx, const int *ni, const uint8_t *skin4);
/* skin4: po 4 bajty na wierzchołek (trzecia i czwarta kość, ich wagi 0..255; reszta wagi należy do Vert.bone i bone2); NULL = dwie kości wystarczą */
GMesh gm_upload_skin(const MB *b, const uint8_t *skin4);
/* strumieniowanie, krok 1 (sam procesor): szybkie sklejanie + trójkąty od największych. Porcjami po budget wierzchołków: from = 0 zaczyna,
 * potem podawaj zwróconą wartość; gotowe, gdy wynik > b->n */
int gm_stream_prepare(const MB *b, int from, int budget);
void gm_stream_keep(int on);              /* 1 = nie przestawiaj trójkątów (do r_draw_range); ustaw przed gm_stream_prepare(…, 0, …) */
GMesh gm_stream_upload(void);              /* krok 2 (karta), najlepiej w następnej klatce; r_draw_cut pomija potem drobiazgi z daleka i w cieniach */
/* To samo z własnym buforem roboczym: gm_prep może liczyć wątek w tle (bez OpenGL), a gm_prep_upload wysyła potem gotowe w wątku gry. */
typedef struct { Vert *v; uint32_t *ix, *ox, *slot; uint8_t *cl; int cap, nt, cnt[3], keep; uint32_t nu; float b0[3], b1[3]; } GmPrep;
int gm_prep(GmPrep *P, const MB *b, int from, int budget);
GMesh gm_prep_upload(GmPrep *P);
void gm_prep_free(GmPrep *P);
/* poziom pośredni z pełnej siatki: wyrzuca trójkąty o polu < area albo węższe niż thin; mark: rosnące granice zakresów (w wierzchołkach), przeliczane na nowe */
void mb_drop_small(MB *b, float area, float thin, int *mark, int nmark);
/* to samo, ale drobne zostają na końcu siatki: zakres q to mark[q]..mark[q+1] (duże) i mark2[q]..mark2[q+1] (drobne), a same duże to początek siatki */
void mb_split_small(MB *b, float area, float thin, int *mark, int *mark2, int nmark);
void gm_update(GMesh *g, const MB *b); /* dynamiczne */
void gm_free(GMesh *g);

/* ------------------------------------------------------------------ renderer */
typedef struct {
  int msaa;        /* 0, 2, 4 */
  int bloom;       /* 0/1 */
  int scale;       /* skala renderu 3D w % (50..100) */
  int maxLights;   /* 4..16 */
  int vsync;
  int fov;         /* pionowe pole widzenia w stopniach (62 = ok. 94 w poziomie przy 16:9) */
  int ssr;         /* odbicia ekranowe na mokrych powierzchniach 0/1 */
  int ssao;        /* cienie kontaktowe (ambient occlusion) 0/1 */
  int dynres;      /* dynamiczna rozdzielczość: obniża skalę, gdy GPU nie wyrabia 60 FPS */
  int fxaa;        /* tanie wygładzanie krawędzi w przebiegu końcowym (gdy MSAA wyłączone) */
  int tier;        /* shader świata: 0 lekki (bez map normalnych, światła tylko rozproszone), 1 średni, 2 pełny */
  int autoq;       /* 1 = poziom jakości dobiera się sam (r_auto_level), gdy gra o to pyta */
  int texLow;      /* 1 = tekstury o połowę mniejsze: szybciej na zintegrowanych kartach; pamięć zwalnia się po ponownym starcie */
  float detail;    /* mnożnik odległości, w których znikają drobiazgi (1 = zwykłe) */
  int shadows;     /* cienie słońca: 0 brak, 1 = mapa 1024, 2 = 2048, 3 = 2048 z miększą krawędzią */
  int maxPix;      /* najwięcej pikseli świata 3D przy skali 100 (0 = bez limitu): na ekranach Retina i 4K ostry zostaje interfejs, a karta nie liczy tego, czego nie widać */
} RCfg;
extern RCfg g_cfg;

typedef struct {
  V3 pos;
  float yaw, pitch, fov;
  float roll; /* przechył kamery [rad], + w prawo (0 = poziomo) */
  float shx, shy; /* przesunięcie obiektywu: to, na co patrzy kamera, wypada w tym miejscu kadru (-1..1, 0 = środek). Postać obok panelu menu
                     nie rozciąga się wtedy tak jak przy skręceniu kamery */
  float zn;       /* bliska płaszczyzna (0 = zwykła): wszystko bliżej znika, więc kamera może stanąć za ścianą i patrzeć przez nią wąskim kątem */
} RCam;

typedef struct {
  float skyTop[3], skyHorizon[3], skyGlow[3];
  float ambSky[3], ambGround[3];
  float sunDir[3], sunCol[3];
  float fogCol[3], fogDensity;
  float wet;        /* 0..1 mokra nawierzchnia */
  float rain;       /* 0..1 intensywność deszczu */
  float exposure;
  float roomShadow, roomFloor; /* wnętrze: siła miękkich cieni od góry (0 = brak) i wysokość podłogi */
  float adaptKey; /* średnia jasność, do której dąży oko (0 = domyślna 0.14); niżej = ciemniejszy nastrój */
  int interior;     /* 0 na dworze; 1 lub 2: pomieszczenie bez nieba (numer = własna mapa cieni, żeby dwa pokoje mogły być w jednym kadrze) */
  float moon;       /* 0..1 widoczność księżyca */
  float stars;
  float clouds;     /* 0..1 zachmurzenie (niebo proceduralne) */
  float puddle;     /* 0..1 kałuże */
  float snow;       /* 0..1 pokrywa śnieżna na wszystkim, co zwrócone do góry */
  float wind;       /* 0..1 siła wiatru: drzewa, kierunek deszczu i śniegu */
  float snowfall;   /* 0..1 padający śnieg */
  float leafTurn, leafFall, leafLitter; /* liście (MK_LEAF): ile zmieniło barwę, ile spadło z drzew, ile leży na ziemi; patrz kxw_leaves */
  float storm;      /* 0..1 burza: ciemne, kłębiaste chmury */
  /* niebo; wypełnia je kxw_env. Gdy trueSun jest zerem, silnik bierze sunDir i sunCol */
  float skySun[3];  /* światło słońca (nocą księżyca) nad chmurami */
  float sunDisc[3]; /* barwa tarczy słońca przy tej wysokości */
  float cloudAmb[3], cloudLow[3]; /* światło otoczenia na wierzchu i na spodzie chmur */
  float nightTop[3], nightHor[3]; /* blask nocnego nieba w zenicie i nad horyzontem */
  float trueSun[3], moonDir[3];   /* prawdziwe kierunki, także spod horyzontu; z nich wynika faza księżyca */
  float haze, mist, flash, starRot; /* przejrzystość powietrza (1 = kryształowe), mgła 0..1, błyskawica 0..1, obrót nieba [rad] */
  float bolt[4];    /* piorun: kierunek (x, z), siła, ziarno kształtu */
} REnv;

extern int g_winW, g_winH;
extern float g_viewFar;   /* zasięg widzenia kamery (domyślnie 450) */
extern float g_time;      /* sekundy (animacje shaderów) */
extern M4 g_view, g_proj, g_vp;
extern V3 g_camPos;

int r_init(void);               /* 0 = ok */
extern char g_glError[1024];    /* pierwszy błąd kompilacji shaderów (pusty = brak) */
void r_resize(int w, int h);
void r_frame_begin(const RCam *cam, const REnv *env);
/* cienie słońca (dwie kaskady, trzy przebiegi). Przed r_frame_begin, dla k = 0, 1, 2:
 *   if (r_shadow_begin(&cam, &env, k)) { k == RSH_DYN ? rysuj_ruchome() : rysuj_świat(); r_shadow_end(); }
 * RSH_STATIC: nieruchomy świat w pobliżu — mapa jest pamiętana i odświeżana dopiero, gdy kamera odejdzie, słońce się przesunie
 * albo gra zawoła r_shadow_dirty(); RSH_DYN: postacie i auta dorysowane co klatkę na kopii tej mapy; RSH_FAR: daleki świat.
 * W tym przebiegu r_visible_* odrzuca względem światła, a r_light/r_glow/r_cone/r_puff nic nie robią.
 * Zwraca 0, gdy cienie są wyłączone, słońce za słabe albo mapa jest jeszcze aktualna. */
enum { RSH_STATIC, RSH_DYN, RSH_FAR, RSH_RAIN /* na zewnątrz, po cieniach: nieruchomy świat z góry; stąd wiadomo, gdzie jest dach nad głową */ };
int r_shadow_begin(const RCam *cam, const REnv *env, int pass);
void r_shadow_dirty(int interior); /* nieruchomy świat się zmienił: 0 na dworze, 1 lub 2 pomieszczenie (REnv.interior). Każde ma własną mapę,
 * więc przejście przez drzwi niczego nie przelicza od nowa */
void r_shadow_end(void);
int r_shadow_active(void); /* 1, 2 = trwa przebieg cieni, 3 = widok do lusterka: gra pomija animacje zależne od czasu i bierze uproszczone siatki */
/* Lusterko (monitor, wizjer): prawdziwe odbicie w płaskiej tafli, liczone co drugą klatkę do małej tekstury. Wąski ostrosłup odrzuca prawie cały świat, więc kosztuje niewiele.
 *   RMirror m = {środek, oś w prawo i w górę widziane od patrzącego, pół szerokości, pół wysokości, promień rogów, zasięg};
 *   if (r_mirror_begin(oko, &env, &m)) { światła; r_lights_commit(); rysuj_świat(); r_mirror_end(); }  -- po cieniach, przed r_frame_begin
 *   r_mirror_draw(&m);  -- wśród zwykłych obiektów kadru. Na najniższym poziomie jakości tafla odbija samo niebo. */
typedef struct { V3 c, u, v; float hw, hh, r, range; } RMirror;
int r_mirror_begin(V3 eye, const REnv *env, const RMirror *m);
void r_mirror_end(void);
void r_mirror_draw(const RMirror *m);
void r_mirror_lost(void); /* inne auto, nowa mapa: stary obraz do kosza */
/* Portal: w tym samym kadrze widać przez otwór (otwarte drzwi, okno) inne miejsce, z własną kamerą, światłem, mgłą, niebem i skalą. Pełna jakość:
 * rysuje się prosto do kadru pod maską (stencil), z głębią ciągłą z resztą, a świat spoza prostokąta otworu odpada przed rysowaniem.
 *   RPortal q = {środek otworu, oś w prawo i w górę, pół szerokości, pół wysokości};     -- we współrzędnych bieżącego widoku
 *   if (r_portal_begin(&q, &kamera_po_drugiej_stronie, &env2, skala2, noc2)) { światła; r_lights_commit(); r_clip(płaszczyzna progu); rysuj_drugi_świat(); r_portal_end(); }
 * Wołaj po narysowaniu nieprzezroczystej części kadru, przed poświatami. Zwraca 0, gdy otworu nie widać (nic nie kosztuje). */
typedef struct { V3 c, u, v; float hw, hh; } RPortal;
int r_portal_begin(const RPortal *q, const RCam *cam, const REnv *env, float spaceK, float night);
void r_portal_end(void);
void r_clip(const float *plane); /* siatki i szkło za płaszczyzną {a, b, c, d} (a*x + b*y + c*z + d < 0) znikają; NULL = wyłącz */
void r_light(float x, float y, float z, float r, float g, float b, float radius);
void r_spot(float x, float y, float z, float dx, float dy, float dz, float cosOuter, float r, float g, float b, float radius); /* światło stożkowe (reflektory, latarki) */
void r_lights_commit(void);
void r_env_lerp(const REnv *a, const REnv *b, float t, REnv *out); /* płynne przejście (pora dnia, pogoda) */
void r_set_night(float k); /* 0 = dzień, 1 = noc: mnożnik emisji wierzchołków VF_NIGHT */
/* odrzucanie obiektów spoza kadru (płaszczyzny z bieżącej kamery, po r_frame_begin) */
int r_visible_box(float x0, float y0, float z0, float x1, float y1, float z1);
int r_visible_sphere(float x, float y, float z, float r);
V3 r_eye(void); /* położenie kamery bieżącej klatki */
float r_fog_far(void); /* odległość, za którą mgła całkiem zakrywa świat (do skracania zasięgu rysowania) */
/* statystyki ostatniej klatki: wywołania rysowania, trójkąty, aktywna skala renderu w % */
void r_stats(int *draws, int *tris, int *scale);
void r_tag(const char *name);         /* grupa kolejnych rysowań w licznikach pomiaru (bench) */
/* Automatyczny dobór poziomu jakości: wołaj raz na klatkę, w której rysował się świat; zwraca poziom lo..hi, jaki pasuje do tego sprzętu.
 * W dół od razu, gdy sama rozdzielczość dynamiczna nie wystarcza; w górę po dłuższym, dużym zapasie i nigdy na poziom, który już raz nie wyrobił.
 * Zmiana poziomu kompiluje shader, więc podnosić najlepiej w menu albo przy zmianie mapy. */
int r_auto_level(int level, int lo, int hi);
void r_set_quality_scale(int scale); /* skala z ustawień jakości = górna granica dynamicznej rozdzielczości */
void r_draw(const GMesh *m, const M4 *model, uint32_t tint);
/* Płynna podmiana (poziomy szczegółowości, ktoś pojawia się w głębi ulicy): następne rysowania pokazują część pikseli według stałego wzoru.
 * k > 0: ułamek k nowej siatki, k < 0: reszta (1 - |k|) starej; razem wypełniają obraz bez dziur. 0 = zwykłe rysowanie. Cienie tego nie używają. */
void r_fade(float k);
void r_draw_range(const GMesh *m, int i0, int n); /* tylko indeksy i0 .. i0 + n (kx_world) */
void r_draw_cut(const GMesh *m, int cut); /* siatka świata z gm_stream_upload: cut 0 = wszystko, 1 = bez drobiazgów < 5 cm, 2 = bez < 12 cm */
/* Przezroczyste szkło: rysowane po całej scenie (r_glow_flush), od najdalszego; tint = barwa, alfa = krycie samej szyby.
 * Odbicie ulicy i słońca jest osobno i nie słabnie z przezroczystością; w deszczu na szybie stoją krople. Nie rzuca cienia. */
void r_draw_glass(const GMesh *m, const M4 *model, uint32_t tint);
/* Deszcz na szybie: dotyczy następnych r_draw_glass (NULL = sucho). wet 0..1; flow: jaką drogę spłynęły krople (jednostki; pęd powietrza
 * może ją zmniejszać). Wycieraczka (len > 0) działa na szybach z normalną wzdłuż x modelu, leżących za x = front (przednia, nie tylna): oś px (z modelu) i py (y modelu), długość
 * ramienia, wychylenie amp [rad] od pionu w dół, kąt = amp*sin(phase), speed = prędkość fazy [rad/s]. */
typedef struct { float wet, flow, speed, phase, px, py, len, amp, front; } RGlassWet;
void r_glass_wet(const RGlassWet *w);
/* Wgniecenia: następne r_draw i r_draw_glass mają pogiętą blachę (w układzie modelu, normalne przeliczane w shaderze).
 * (x,y,z) środek, r promień, (dx,dy,dz) przesunięcie w środku, rough 0..1 pogniecenie i otarcie. n = 0 wyłącza.
 * Tablica d musi żyć do końca klatki (szyby rysują się później). */
typedef struct { float x, y, z, r, dx, dy, dz, rough; } RDent;
#define KX_MAX_BONES 112 /* kości jednej siatki w r_draw_bones (człowiek z palcami, oczami, półobrotami stawów i skrętem ramion: 102) */
#define R_MAXDENT 12
void r_deform(const RDent *d, int n);
void r_water_dry(V3 c, V3 x, V3 y, V3 z, V3 he); /* co klatkę, do 4: wnętrze bez lustra wody (kabina auta): środek, osie, połówki wymiarów */
/* żywa trawa (render_trawa.h): źdźbła powstają na karcie z mapy gruntu, którą gra oddaje kaflami RGR_N x RGR_N próbek co RGR_Q
 *   static void grunt(void *ctx, float x0, float z0, float q, int n, RGrassPt *o);   o[j * n + i] = punkt (x0 + (i + 0.5) * q, z0 + (j + 0.5) * q)
 *   RGrass g = {.fn = grunt, .radius = 30, .density = 1, .layer = {MURAWA, LAKA}, .tint = {...}}; r_grass(&g);   co klatkę, przed r_glow_flush */
#define RGR_N 20
#define RGR_Q 0.4f
typedef struct { float y, d, h, t; } RGrassPt; /* wysokość gruntu; odległość od brzegu lub przeszkody (rośnie tylko, gdzie > 0); wysokość źdźbeł; 0 = murawa, 1 = dzika trawa */
typedef void (*RGrassFn)(void *ctx, float x0, float z0, float q, int n, RGrassPt *out);
typedef struct { RGrassFn fn; void *ctx; float radius, density, dry; int budget; int layer[2]; uint32_t tint[2]; int npush; float push[8][4]; } RGrass; /* dry: ile pożółkło; budget: kafli na klatkę, < 0 = wszystkie od razu; push: x, z, promień (stopy, koła) */
void r_grass(const RGrass *g);
void r_grass_reset(void);  /* świat się zmienił: mapa gruntu policzy się od nowa */
void r_water(float at);   /* woda z kx_water: rysuje się po scenie, przed szkłem; at = sekundy od ostatniego kroku logiki */
void r_near_cut(float d); /* piksele bliżej kamery niż d znikają (własne ciało w widoku z oczu); 0 = wyłącz po narysowaniu */
void r_draw_bones(const GMesh *m, const M4 *model, const M4 *bones, int nbones, uint32_t tint);
/* jak wyżej, ale wierzchołki przypięte do kości, których nie podano (numer >= nbones), idą za kością a (numery < mid) albo b: daleka postać nie wysyła palców */
void r_draw_skin(const GMesh *m, const M4 *model, const M4 *bones, int nbones, int mid, int a, int b, uint32_t tint);
/* Warstwy na ciele: wierzchołek niesie w uv[2] warstwę tekstury i kolejność 0..12 (0 = skóra, 12 = wierzch). Gdy skóra, koszula i marynarka miną się w ruchu
 * o parę milimetrów, na wierzchu zostaje zawsze wyższa warstwa, bo niższe są cofnięte w głębi (VS_WORLD, uLay). r_skin_layers działa na następne r_draw_skin;
 * lining = 1: widać też lewą stronę materiału (przyciemnioną), więc przez rękaw, kołnierz i fryzurę nie widać na wylot. */
#define VERT_LAYER(tex, order) ((float)(tex) + (float)(order) / 32.0f)
#define KX_LAYER_STEP 0.00052f /* odstęp jednego stopnia kolejności w jednostkach świata (ok. 1 mm), z bliska */
void r_skin_layers(int lining);
void r_drape(const KxDrape *d); /* przed r_draw_skin: poły i spódnica układają się na nogach zamiast w nie wchodzić (kx_wear) */
/* Mimika (kx_face): wspólny dla wszystkich głów zestaw kształtów. d = nch * nv * 6 liczb: różnica położenia i normalnej (snorm16), ps i ns = ich skale.
 * Wierzchołek siatki wskazuje swój kształt numerem i+1 w pierwszych dwóch bajtach atrybutu kości 3-4 (młodszy, starszy) przy zerowych wagach.
 * r_face działa na następne r_draw_skin: w = n czwórek {kształt, waga lewej (x > 0), waga prawej strony, -}, wrinkle = siła zmarszczek w czterech strefach
 * (kanały RGBA warstwy ze zmarszczkami), flush -1 blady..1 rumiany, k = skala kształtów (dziecko ma mniejszą twarz). */
void r_face_shapes(const int16_t *d, int nv, int nch, float ps, float ns);
void r_face_layers(int wrinkle, int pores); /* warstwy tekstur: maski i rzeźba zmarszczek, pory skóry; -1 = brak */
int r_face_ready(void); /* 0 także w przebiegu cieni: tam mimiki nie trzeba */
void r_face(const float *w, int n, const float *wrinkle, float flush, float k);
/* Światła stałe na dworze (latarnie, neony, witryny): dowolnie dużo, bez przeskoków, każdy piksel liczy tylko te, które do niego sięgają.
 * r_lamps co klatkę przed r_lights_commit i sceną: lista może obejmować całe miasto, gen zmienia się razem z nią, k = jasność całości (zmierzch; 0 = dzień, nic nie kosztuje).
 * Jasność jak w fizyce: barwa / odległość^2, więc podłoga 2 jednostki pod lampą o barwie 8 dostaje 2. Światła ruchome (reflektory, wystrzały) dalej przez r_light i r_spot. */
typedef struct { V3 p; float r /* zasięg */, cr, cg, cb; V3 d; float cosOut; /* oś stożka i jego brzeg; -1 = we wszystkie strony */ float far; /* z tej odległości od kamery światła już nie ma (do 180) */ } RLamp;
void r_lamps(const RLamp *l, int n, unsigned gen, float k);
void r_lamp_dim(const RLamp *l, int i, float k); /* mruganie: l = opis i-tego światła z listy */
int r_lamps_near(void);
void r_glow(float x, float y, float z, float size, float r, float g, float b); /* addytywna poświata: jasny środek i miękki, niewidoczny brzeg */
void r_halo(float x, float y, float z, float R, float r, float g, float b); /* światło rozproszone w powietrzu wokół lampy: gaśnie jak 1/odległość, zero dopiero na brzegu R; im gęstsza mgła, tym jaśniej podawaj */
void r_glow_flush(void);
void r_rain(float intensity);
void r_precip(float rain, float snow, float nearCut); /* deszcz i śnieg wokół kamery; nearCut: bez opadu bliżej niż tyle (wnętrze auta) */
/* stożek światła (latarnia, reflektor): wierzchołek u góry, rozszerza się w dół */
void r_cone(float x, float y, float z, float topR, float botR, float h, float r, float g, float b);
/* kłąb pary/dymu (miękka, półprzezroczysta chmurka); a = krycie 0..1 */
void r_puff(float x, float y, float z, float size, float r, float g, float b, float a);
/* kłąb, który się porusza: stałe ziarno (0..1) trzyma ten sam kształt przez całe życie cząstki */
void r_puff_seed(float x, float y, float z, float size, float r, float g, float b, float a, float seed);
/* język ognia (środek w połowie wysokości, size = pół wysokości); heat: jasność HDR, np. 2..4 */
void r_flame(float x, float y, float z, float size, float heat, float a, float seed);
/* struga wody (fontanna, hydrant, rynna): wstęga zwrócona do kamery wzdłuż toru p + v*t - g*t*t/2, t = 0..T, połowa szerokości w0 -> w1, seg odcinków (z tej samej puli co ślady);
 * w0 > 0.09: zasłona wody zamiast strugi (gęstsze smugi, można stawiać na zakładkę) */
void r_jet(V3 p, V3 v, float g, float T, float w0, float w1, int seg, const float *rgb, float a, float seed);
/* ślad na ziemi: czworokąt q (początek lewy/prawy, koniec prawy/lewy), krycie na początku i końcu, u = droga dla faktury; patrz kx_trail */
void r_mark(const V3 q[4], const float *rgb, float a0, float a1, float u);
/* ślad na dowolnej powierzchni: p, normalna n, pół boku size, barwa pyłu albo odprysku, krycie, ziarno 0..1 (kształt i obrót) */
enum { RD_STONE, RD_METAL, RD_WOOD, RD_GLASS, RD_BLOOD, RD_SOFT };
void r_decal(V3 p, V3 n, float size, const float *rgb, float a, int kind, float seed);
/* skala pozioma świata (1 = zwykła): k > 1 zwęża obraz siatki x/z, więc pomieszczenia zbudowane z dużych kafli wyglądają na k razy mniejsze.
 * Postacie i meble rysuje się wtedy rozciągnięte o k w x i z (r_space()), dzięki czemu na ekranie zachowują proporcje. */
extern float g_spaceK;
static inline M4 r_space(void) { return m4_scale(g_spaceK, 1, g_spaceK); }
void r_viewmodel_begin(float fov);
void r_viewmodel_end(void);
M4 r_cam_to_world(void); /* lokalny układ kamery: +x prawo, +y góra, -z przód */
void r_frame_end(void);          /* postprocess na ekran */
/* rozmyta kopia gotowego kadru (tło menu, matowe szkło): po r_frame_end; zwraca teksturę dla d2_image (v odwrócone: 0,1,1,0) */
unsigned r_backdrop(void);
int r_project(float x, float y, float z, float *sx, float *sy); /* do UI (współrzędne 1280x720) */
int r_screenshot(const char *path);
void r_image_stats(float x0, float y0, float x1, float y1, float *black, float *white, float mean[3]); /* prostokąt bieżącego obrazu (0..1, y od góry): udział pikseli czarnych i wypalonych i średnia barwa; do testów, które mają złapać zepsuty shader */
void r_adapt_snap(void); /* oko od razu przyzwyczajone: po zmianie mapy, wczytaniu, cięciu kamery */
void r_dof(float focus, float strength); /* głębia ostrości w tej klatce (sceny, menu): ostro na odległości focus od kamery, siła 0..1.2 */
void r_grade(float sat, float warm, float vignette, float flash); /* korekcja koloru klatki */

/* tekstury: tablica warstw 512x512 + osobne */
#define TEXSZ 512
int r_texbc_ok(void);        /* czy karta czyta BC3 (sRGB) i BC5; KX_BC=0/1 wymusza */
unsigned r_texarray_bc(int layers, int levels, const uint8_t *const *lev, int normals); /* lev[l]: wszystkie warstwy poziomu l pod rząd (kx_bc3 albo kx_bc5) */
unsigned r_texarray(int layers, const uint8_t *rgba);
void r_tex_cutout(unsigned arr, int layer, const uint8_t *rgba); /* mipmapy warstwy z testem alfa zachowujące krycie: liście i kraty nie znikają z daleka */ /* RGBA 512x512 x layers */
unsigned r_texarray_rg(int layers, const uint8_t *rg); /* normalne: RG 512x512 x layers */
void r_set_world_textures(unsigned arr, unsigned normals);
/* materiał warstwy: mnożnik uv, siła normalnych, rodzaj, zmienność w skali metrów (0 = brak) */
#define R_MAXMAT 256
enum { MK_PLAIN, MK_METAL, MK_SKIN, MK_CLOTH, MK_HAIR, MK_ROAD /* jezdnia: śnieg zamienia się w breję */,
       MK_GROUND = 8 /* chodnik, żwir, ziemia: mogą na nich stać kałuże (na MK_ROAD też) */,
       MK_DYE = 12 /* mebel, obicie, sprzęt barwiony w grze: faktura sprowadzona do średniej 0.5, alfa = część (0.65..1 A, 0..0.35 B) razem z połyskiem; wierzchołki VB_DYE */,
       MK_LEAF = 11 /* liść drzewa zrzucającego liście: barwę i gęstość zmienia pora roku; bez VF_FOLIAGE = liść leżący na ziemi */,
       MK_EYE = 10 /* gałka oczna: atlas 2 x 2 tęczówek w rzucie od przodu, mokry odblask i wklęsła tęczówka */,
       MK_FACADE = 9 /* ściana z oknami na odległość: 8 x 8 okien na jednostkę uv (faktura może mieć ich mniej), alfa = szyba; rolety i światła w oknach losuje shader */,
       MK_COAT = 7 /* lakier: barwa pod gładką, bezbarwną warstwą, w której odbija się ulica i niebo (karoserie, porcelana) */,
       MK_DISPLAY = 6 /* wystawa za szybą: gotowy obraz z głębią w alfie (0 szyba, 1 tło), silnik liczy paralaksę; nrmK = głębokość / szerokość kafla,
                     macro = odległość oka wypalania / szerokość kafla (oko 0.111 kafla nad środkiem). Kafel musi mieć uv 0..1. uvMul > 1 = numer warstwy z ramą okna (alfa = pokrycie) rysowaną przed szybą */ }; /* MK_SKIN: alfa tekstury = pokrycie włosem (brwi, zarost), emisja wierzchołka = ton włosów: 0 czarne, 0.5 blond/rude, 1 siwe */
/* Suche bryły: ruchome dachy, których nie ma w mapie opadu (wagon, buda ciężarówki). Krople kończą lot na wysokości y1, w środku nie pada i nic nie moknie.
 * Podawane co klatkę przed r_begin; oś x bryły jak w m4_roty(yaw), hx i hz to połowy wymiarów. */
#define R_NBOX 6
void r_dry_clear(void);
void r_dry_box(float x, float z, float yaw, float hx, float hz, float y0, float y1);
/* Pokoje w otwartym świecie: piętro domu to obrócona bryła z siatką światła R_ROOMN x R_ROOMN (wiersz po wierszu od -z, od -x): rgb = lampy, a = światło
 * dzienne z okien, oba jako pierwiastek (0..255 -> 0..1). W środku nie działa niebo, deszcz ani lampy z ulicy. Bryły zostają, dopóki się ich nie zmieni.
 * r_rooms_use(1) włącza szukanie pokoju przy rysowaniu tego, co może stać w środku (wnętrza, ludzie, rekwizyty); dla całego miasta lepiej je wyłączyć. */
#define R_NROOM 28
#define R_NLISTA 10  /* tyle pokoi naraz sprawdza jeden rysowany przedmiot */
#define R_ROOMN 48
#define R_ROOMOUT 8  /* wnęki przed drzwiami w jednym piętrze */
#define R_NWNEK 16   /* wnęki najbliższe oku, o których wie shader */
void r_room(int slot, float x, float z, float yaw, float hx, float hz, float y0, float y1);
void r_room_off(int slot);
void r_room_out(int slot, const float (*box)[5], int n); /* wnęki w bryle piętra, które należą do ulicy (drzwi cofnięte w głąb domu): x0, x1, z0, z1 w skali -1..1 i góra w świecie */
void r_room_light(int slot, const uint8_t *rgba);
void r_rooms_use(int on);
int r_room_at(float x, float y, float z); /* numer piętra, w którym leży punkt, albo -1 */
/* Mapa spływu wody (rg: 2 bajty na punkt, perUnit punktów na jednostkę świata, od x0, z0): r = skłonność do zbierania wody
 * (0 nigdy .. 255 rynsztok), g = kierunek spływu: 0 brak, 64 +x, 128 -x, 192 +z, 255 -z. Drobne zagłębienia dodaje shader.
 * Bez mapy wszędzie jest średnio (0.36). r_puddle_at: 0..1 tafla wody w punkcie, to samo co widać na ekranie. */
void r_ground_map(const uint8_t *rg, int w, int h, float x0, float z0, float perUnit);
float r_puddle_at(float x, float z);
void r_set_material(int layer, float uvMul, float nrmK, int kind, float macro);
unsigned r_tex2d(int w, int h, const uint8_t *rgba, int filter); /* RGBA8 */

/* render do tekstury (portrety) */
typedef struct { unsigned fbo, tex, depth; int w, h; } RTarget;
RTarget rt_create(int w, int h);
void rt_begin(RTarget *t, uint32_t clear);
void rt_end(void);
void r_portrait_begin(RTarget *t, V3 eye, V3 target, float fov);
/* po r_portrait_begin: własne światło studia (kierunek DO światła) i rzut punktu na teksturę (u, v od lewego górnego rogu, 0..1) */
void r_portrait_light(V3 dir, V3 key, V3 ambSky, V3 ambGround);
void r_portrait_project(V3 p, float *u, float *v);
void rt_mipmaps(RTarget *t); /* po rt_end: gładkie zmniejszanie ikon */
void r_portrait_end(void);

/* ------------------------------------------------------------------ UI 2D (wirtualnie 1280x720) */
#define UI_W 1280
#define UI_H 720
enum { FONT_SANS, FONT_BOLD, FONT_SERIF /* ozdobna, tytułowa */, FONT_TYPE /* maszyna do pisania */, FONT_HAND /* pismo odręczne */, FONT_COND /* wąska: liczby, kapitaliki */ };
void d2_begin(void);
void d2_end(void);
void d2_rect(float x, float y, float w, float h, uint32_t col);
void d2_grad(float x, float y, float w, float h, uint32_t top, uint32_t bot);
void d2_hgrad(float x, float y, float w, float h, uint32_t left, uint32_t right);
void d2_rrect(float x, float y, float w, float h, float r, uint32_t col);
void d2_rrect_line(float x, float y, float w, float h, float r, float th, uint32_t col);
void d2_shadow(float x, float y, float w, float h, float r, float soft, uint32_t col);
void d2_rrect_grad(float x, float y, float w, float h, float r, uint32_t top, uint32_t bot);
/* kształt narożników następnych d2_rrect / _grad / _line (r = wielkość narożnika); d2_begin przywraca D2_ROUND */
enum { D2_ROUND, D2_CHAMFER /* ścięte */, D2_TICKET /* wklęsłe */, D2_STEP /* schodek art déco */ };
void d2_corner(int shape);
void d2_arc(float cx, float cy, float r, float th, float a0, float sweep, uint32_t col); /* łuk: kąty w radianach od góry, zgodnie z zegarem; sweep >= 2*pi = pierścień */
void d2_quad(const float *xy, const uint32_t *col); /* dowolny czworokąt: 4 punkty i 4 barwy, bez wygładzania krawędzi */
void d2_circle(float cx, float cy, float r, uint32_t col);
void d2_line(float x0, float y0, float x1, float y1, float th, uint32_t col);
void d2_image(unsigned tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t col);
void d2_image_quad(unsigned tex, const float *xy, const float *uv, uint32_t col); /* obraz w dowolnym czworokącie: 4 punkty i 4 współrzędne tekstury */
void d2_flush(void); /* przed zmianą tekstur w trakcie rysowania UI */
void d2_mask(unsigned tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t col); /* sam kształt z alfy tekstury w jednym kolorze (sylwetki, ikony) */
void d2_clip(float x, float y, float w, float h);
void d2_noclip(void);
void d2_clip_circle(float cx, float cy, float r); /* okrągły kadr z gładką krawędzią (do d2_noclip) */
void d2_track(float k); /* rozstrzelenie liter w częściach rozmiaru (0 = zwykły tekst); działa też na d2_text_w */
float d2_text(int font, float size, float x, float y, const char *s, uint32_t col); /* y = góra wiersza */
float d2_text_sh(int font, float size, float x, float y, const char *s, uint32_t col);
float d2_text_w(int font, float size, const char *s);
void d2_prof_overlay(float x, float y); /* FPS, czasy CPU/GPU, liczniki renderera (kx_prof.h) */
void d2_text_c(int font, float size, float cx, float y, const char *s, uint32_t col);
void d2_text_r(int font, float size, float xr, float y, const char *s, uint32_t col);
int d2_wrap(int font, float size, const char *s, float maxw, char out[][256], int maxlines);
float d2_line_h(int font, float size);
void d2_text_n(int font, float size, float x, float y, const char *s, uint32_t col, int maxChars);
void d2_tex_init(void);
extern float g_uiScale, g_uiOffX, g_uiOffY; /* odwzorowanie UI -> piksele okna */

#define ARGB(a, r, g, b) ((uint32_t)(((uint32_t)(a) << 24) | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))
#define WITH_A(c, a) (((c) & 0xFFFFFFu) | ((uint32_t)(a) << 24))

#endif
