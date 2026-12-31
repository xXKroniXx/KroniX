/* KroniX Engine — alejki i place: sieć ścieżek o wspólnym brzegu (parki, ogrody, cmentarze, wydeptane drogi).
 *
 * Każda ścieżka to łamana z połową szerokości; jeden punkt = okrągły placyk. Brzeg liczy się od sumy wszystkich ścieżek, więc skrzyżowania
 * i rozwidlenia zlewają się same, bez pasków trawy w środku i bez ręcznego łączenia. Moduł nie rysuje: oddaje trójkąty z udziałem gruntu
 * (0 = nawierzchnia, 1 = to, co leży pod spodem), a gra kładzie je na swoim terenie.
 *
 *   KxPaths N; kxpa_init(&N, sciezki, ile, 16);              sciezki: KxpaPath[], punkty zostają u wołającego
 *   float d = kxpa_dist(&N, x, z, 8, &nr);                 < 0: na alejce; nr = najbliższa ścieżka
 *   kxpa_emit(&N, x0, z0, x1, z1, 1.2f, 0.25f, cb, ctx);     siatka kawałka świata; każdy trójkąt trafia dokładnie do jednego kawałka
 *   kxpa_area(&N, x0, z0, x1, z1, 0.5f, granica, lico, brzeg, ctx);   to samo z ostrym brzegiem: nawierzchnie się nie nakładają (wyższy numer wygrywa),
 *                                                          a każdy odcinek brzegu wraca osobno, żeby gra postawiła na nim krawężnik albo listwę
 *   KxpaGo g; if (kxpa_go_at(&N, x, z, 20, &g)) { kxpa_go(&N, &g, metry, los); kxpa_go_pos(&N, &g, 0.4f, &x, &z); }
 *                                                          spacer po sieci: punkt sunie środkiem alejki, na skrzyżowaniach sam skręca, na ślepym końcu zawraca;
 *                                                          kxpa_go_pos daje miejsce odsunięte w prawo (0 = środek, 1 = brzeg), więc z naprzeciwka każdy mija się swoją stroną
 *   kxpa_walk(&N, nr, 9.0f, 1.0f, 0.5f, cb, ctx);          rzeczy wzdłuż alejki: co 9 jednostek, na przemian z obu stron (ławki, latarnie, drzewa) */
#ifndef KX_PATH_H
#define KX_PATH_H
#define KXPA_NK 4
typedef struct { const float (*p)[2]; int n, kind; float hw; int flat; } KxpaPath; /* kind: numer nawierzchni 0..KXPA_NK-1; flat: końce ucięte prosto, bez zaokrąglenia */
typedef struct KxPaths { const KxpaPath *path; int npath, nseg, cw, ch; float x0, z0, cell; int *head, *next; struct { short path, i; } *seg; const float (*om)[3]; int nom; } KxPaths; /* om: okrągłe przeszkody na trasie (x, z, promień): fontanna, pomnik; spacer obchodzi je łukiem */
typedef void (*KxpaTri)(void *ctx, int path, const float p[3][2], const float w[3]);              /* przeciwnie do wskazówek patrząc z góry (y w górę) */
typedef int (*KxpaAt)(void *ctx, int path, int k, float x, float z, float yaw, int side);         /* yaw: ku alejce; side: -1 lewa, +1 prawa; 0 = miejsce odrzucone */
typedef float (*KxpaCut)(void *ctx, float x, float z);                                              /* > 0 wolno, < 0 tu alejek nie ma (ulica, woda); wartość = odległość od granicy */
typedef void (*KxpaFace)(void *ctx, int kind, const float p[3][2], const float d[3]);            /* d: odległość od brzegu nawierzchni, ujemna w środku */
typedef void (*KxpaEdge)(void *ctx, int in, int out, const float p[2][2], const float n[2][2]);  /* out: sąsiednia nawierzchnia albo -1 = grunt; idąc od p[0] do p[1] nawierzchnia jest po lewej, n pokazuje na zewnątrz */
int kxpa_init(KxPaths *w, const KxpaPath *path, int npath, float cell);
void kxpa_free(KxPaths *w);
float kxpa_dist(const KxPaths *w, float x, float z, float maxd, int *path); /* odległość od brzegu najbliższej ścieżki; dalej niż maxd = maxd */
float kxpa_dist_kind(const KxPaths *w, float x, float z, float maxd, int kind);
void kxpa_area(const KxPaths *w, float x0, float z0, float x1, float z1, float step, KxpaCut cut, KxpaFace face, KxpaEdge edge, void *ctx);
void kxpa_emit(const KxPaths *w, float x0, float z0, float x1, float z1, float step, float soft, KxpaTri cb, void *ctx);
void kxpa_walk(const KxPaths *w, int path, float every, float off, float phase, KxpaAt cb, void *ctx); /* off: od brzegu; miejsca wypadające na innej alejce są pomijane */
float kxpa_len(const KxpaPath *p);
typedef struct { short path, i; float t, od; signed char dir; } KxpaGo; /* odcinek i, t jednostek od jego początku, dir: kierunek po punktach; od: ile przeszedł od ostatniego skrętu */
int kxpa_go_at(const KxPaths *w, float x, float z, float maxd, KxpaGo *g); /* najbliższy punkt osi alejki; 0 = żadnej w zasięgu (placyki z jednego punktu się nie liczą) */
int kxpa_go(const KxPaths *w, KxpaGo *g, float ds, unsigned los);          /* idzie o ds; 1 = ślepy koniec i właśnie zawrócił */
void kxpa_go_pos(const KxPaths *w, const KxpaGo *g, float lane, float *x, float *z);
#endif
