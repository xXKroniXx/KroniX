/* KroniX Engine — alejki i place: sieć ścieżek o wspólnym brzegu (parki, ogrody, cmentarze, wydeptane drogi).
 *
 * Każda ścieżka to łamana z połową szerokości; jeden punkt = okrągły placyk. Brzeg liczy się od sumy wszystkich ścieżek, więc skrzyżowania
 * i rozwidlenia zlewają się same, bez pasków trawy w środku i bez ręcznego łączenia. Moduł nie rysuje: oddaje trójkąty z udziałem gruntu
 * (0 = nawierzchnia, 1 = to, co leży pod spodem), a gra kładzie je na swoim terenie.
 *
 *   KxPaths N; kxpa_init(&N, sciezki, ile, 16);              sciezki: KxpaPath[], punkty zostają u wołającego
 *   float d = kxpa_dist(&N, x, z, 8, &nr);                 < 0: na alejce; nr = najbliższa ścieżka
 *   kxpa_emit(&N, x0, z0, x1, z1, 1.2f, 0.25f, cb, ctx);     siatka kawałka świata; każdy trójkąt trafia dokładnie do jednego kawałka
 *   kxpa_walk(&N, nr, 9.0f, 1.0f, 0.5f, cb, ctx);          rzeczy wzdłuż alejki: co 9 jednostek, na przemian z obu stron (ławki, latarnie, drzewa) */
#ifndef KX_PATH_H
#define KX_PATH_H
typedef struct { const float (*p)[2]; int n, kind; float hw; } KxpaPath; /* kind: numer nawierzchni, tylko dla gry */
typedef struct KxPaths { const KxpaPath *path; int npath, nseg, cw, ch; float x0, z0, cell; int *head, *next; struct { short path, i; } *seg; } KxPaths;
typedef void (*KxpaTri)(void *ctx, int path, const float p[3][2], const float w[3]);              /* przeciwnie do wskazówek patrząc z góry (y w górę) */
typedef int (*KxpaAt)(void *ctx, int path, int k, float x, float z, float yaw, int side);         /* yaw: ku alejce; side: -1 lewa, +1 prawa; 0 = miejsce odrzucone */
int kxpa_init(KxPaths *w, const KxpaPath *path, int npath, float cell);
void kxpa_free(KxPaths *w);
float kxpa_dist(const KxPaths *w, float x, float z, float maxd, int *path); /* odległość od brzegu najbliższej ścieżki; dalej niż maxd = maxd */
void kxpa_emit(const KxPaths *w, float x0, float z0, float x1, float z1, float step, float soft, KxpaTri cb, void *ctx);
void kxpa_walk(const KxPaths *w, int path, float every, float off, float phase, KxpaAt cb, void *ctx); /* off: od brzegu; miejsca wypadające na innej alejce są pomijane */
float kxpa_len(const KxpaPath *p);
#endif
