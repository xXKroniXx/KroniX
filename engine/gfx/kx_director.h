/* KroniX Engine — reżyser kamery: sam układa ujęcia rozmów i wstawek.
 * Gra podaje obsadę (stopy, kierunek, wysokość oczu) i funkcję „czy widać odcinek"; moduł wybiera kadr, pilnuje osi 180 stopni,
 * nie wchodzi w ściany i cudze głowy, nie tnie między prawie takimi samymi ujęciami, powoli dojeżdża i śledzi idącą postać.
 *
 *   KxDirector d; kxd_init(&d, widac, ctx);
 *   kxd_begin(&d, skala_pozioma);                       // nowa scena
 *   kxd_line(&d, obsada, n, kto_mowi, do_kogo, 0);      // nowa kwestia: reżyser decyduje, czy i jak ciąć
 *   kxd_cut(&d, KXD_CLOSE, obsada, n, kto, do_kogo);    // albo konkretne ujęcie
 *   kxd_object(&d, srodek, promien, wysokosc, kat, KXD_OBJ_LOW, KXD_PUSH, 1); // auto, drzwi, grupa ludzi
 *   co klatkę: kxd_update(&d, obsada, n, dt); kxd_camera(&d, &cam); r_dof(kxd_focus(&d), 0.8f);
 *
 * Wszystkie kąty: 0 = +z, rosną ku +x (jak yaw kamery). Skala pozioma K: ile jednostek świata w poziomie przypada na jednostkę
 * wysokości (1 na zewnątrz, więcej we wnętrzach z rozciągniętym rzutem). */
#ifndef KX_DIRECTOR_H
#define KX_DIRECTOR_H
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
#define KXD_MAXA 16
typedef struct { V3 p; float yaw, eye; } KxdActor;             /* stopy, kierunek patrzenia, wysokość oczu nad stopami */
/* widoczność odcinka od kamery a do punktu b: 1 = czysto, 0 = zasłonięte, pomiędzy = coś drobnego; ma też zwrócić 0, gdy
 * kamera w punkcie a tkwi w ścianie albo tuż przy niej */
typedef float (*KxdClear)(void *ctx, V3 a, V3 b);
enum { KXD_NONE, KXD_WIDE, KXD_TWO, KXD_OTS, KXD_MED, KXD_CLOSE, KXD_PROFILE, KXD_LOW, KXD_HIGH, KXD_BACK, KXD_FREE, KXD_OBJ, KXD_EYES };
enum { KXD_HOLD, KXD_PUSH, KXD_PULL, KXD_ORBIT, KXD_CRANE };   /* ruch kamery */
enum { KXD_OBJ_LOW, KXD_OBJ_EYE, KXD_OBJ_HIGH };               /* wysokość kamery przy ujęciu rzeczy */
enum { KXD_THOUGHT = 1, KXD_NARR = 2, KXD_FIRST = 4 };         /* flagi kwestii: myśl bohatera, narrator, pierwsza w scenie */
typedef struct {
  KxdClear clear; void *ctx; float K;
  int kind, subj, other, prevKind, prevSubj, count;            /* bieżące i poprzednie ujęcie */
  float t, held, blockT;                                       /* czas ujęcia; ile już zasłonięte */
  float nx, nz; int axis;                                      /* strona osi rozmowy (normalna w układzie metrycznym) */
  int move; float amp;                                         /* ruch i jego siła */
  V3 ct, tt; float fov;                                        /* kamera i cel w chwili cięcia */
  V3 c1, t1; float fov1, dur;                                  /* KXD_FREE: koniec dojazdu */
  V3 a0, a;                                                    /* kotwica (postać) przy cięciu i teraz, wygładzona */
  float follow;                                                /* 0 kamera tylko obraca się za postacią, 1 jedzie razem z nią */
  float ceil;                                                  /* najwyższa dozwolona wysokość kamery (sufit); 0 = bez ograniczenia */
  float d0, ax0; V3 o0, oP;                                    /* oś i miejsce rozmówcy przy cięciu, poprzednie miejsce */
  V3 cam, tgt; float ofov;                                     /* wynik */
} KxDirector;

void kxd_init(KxDirector *d, KxdClear clear, void *ctx);
void kxd_begin(KxDirector *d, float K);
int kxd_active(const KxDirector *d);
void kxd_end(KxDirector *d);
/* 1 = ujęcie znalezione (w razie potrzeby inne niż żądane); s, o = numery w obsadzie, o = -1 gdy postać jest sama */
int kxd_cut(KxDirector *d, int kind, const KxdActor *a, int n, int s, int o);
int kxd_line(KxDirector *d, const KxdActor *a, int n, int s, int o, int flags);
int kxd_object(KxDirector *d, V3 c, float radius, float height, float yaw, int level, int move, float dist);
void kxd_free(KxDirector *d, V3 p0, V3 t0, float fov0, V3 p1, V3 t1, float fov1, float dur);
void kxd_axis(KxDirector *d, float nx, float nz);               /* kamera ma stać po tej stronie (kierunek w rzucie), np. przed maską auta */
void kxd_move(KxDirector *d, int move, float amp);             /* zmień ruch bieżącego ujęcia */
void kxd_follow(KxDirector *d, V3 anchor);                     /* ujęcie rzeczy, która jedzie: nowe położenie środka */
void kxd_update(KxDirector *d, const KxdActor *a, int n, float dt);
int kxd_camera(const KxDirector *d, RCam *out);
float kxd_focus(const KxDirector *d);                          /* odległość ostrości dla r_dof */
#ifdef __cplusplus
}
#endif
#endif
