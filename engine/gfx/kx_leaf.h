/* KroniX Engine — lecące liście. Każdy liść to złożona wzdłuż nerwu blaszka z dwóch trójkątów: opada kołysząc się, wiatr niesie go i podrywa z ziemi,
 * a przejeżdżający pojazd ciągnie za sobą. Liczone na procesorze, rysowane jedną siatką, więc cała chmura kosztuje jedno wywołanie.
 *
 *   KxlfScene s = {ground, NULL, warstwa, 0.05f};
 *   kxlf_tree(x, y, z, r);                    // co jakiś czas po kxlf_trees_clear(): korony drzew w pobliżu kamery (środek i promień)
 *   kxlf_update(&s, dt, rate, wind, eye);     // rate: ile liści na sekundę gubi jedno drzewo (kxw_leaf_rate)
 *   kxlf_wake(p, v, r, litter);               // auto pędzące po liściach; litter 0..1: ile ich leży (REnv.leafLitter)
 *   kxlf_draw(); */
#ifndef KX_LEAF_H
#define KX_LEAF_H
#include "render.h"
typedef struct {
  float (*ground)(void *ctx, float x, float z); /* wysokość ziemi; poniżej -500: tam liść znika (dach, woda) */
  void *ctx; int layer; float size;             /* warstwa tekstury (matowa, jasna), długość liścia */
} KxlfScene;
void kxlf_trees_clear(void);
void kxlf_tree(float x, float y, float z, float r);
void kxlf_update(const KxlfScene *s, float dt, float rate, float wind, V3 eye);
void kxlf_wake(V3 p, V3 v, float r, float litter);
void kxlf_draw(void);
void kxlf_clear(void);
int kxlf_count(int *air); /* ile liści żyje; air: ile z nich leci */
#endif
