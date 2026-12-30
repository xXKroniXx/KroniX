/* KroniX Engine — zestawy: wiele gotowych modeli złożonych w jedną siatkę w trakcie gry, bez zacięcia (umeblowany pokój, stragan, magazyn skrzyń).
 *
 * Model rejestruje się raz: silnik skleja jego wierzchołki i sam robi wersję uproszczoną. Składanie pokoju to potem samo przeliczenie położeń, więc
 * dziesiątki tysięcy trójkątów powstają w ułamku milisekundy, a cały pokój rysuje się jednym poleceniem, z bliska dokładnie, z daleka i w cieniach w skrócie.
 *
 *   int krzeslo = kxbt_model(&siatka, 0.05f);           raz; 0.05 = bok kratki uproszczenia
 *   KxbtBuild b = {0}; kxbt_begin(&b);
 *   kxbt_add(&b, krzeslo, &tf, 0);  kxbt_mb(&b, &reszta, NULL);
 *   KxbtMesh m = kxbt_upload(&b);   kxbt_draw(&m, 0);   kxbt_free(&m); */
#ifndef KX_BATCH_H
#define KX_BATCH_H
#include "render.h"
typedef struct { Vert *v; uint32_t *ix, *lo; int nv, cv, ni, ci, nl, cl, only; } KxbtBuild; /* bufory zostają do następnego zestawu */
/* only: 0 = zestaw dokładny z uproszczonym; 1 = sam uproszczony, 2 = sam bardzo uproszczony (coś widzianego przez okno z drugiej strony ulicy): mało pamięci */
typedef struct { GMesh m; int full, low; } KxbtMesh;        /* indeksy dokładne leżą pierwsze, uproszczone za nimi */
int kxbt_model(const MB *src, float cell);                  /* ten sam src zwraca ten sam numer */
void kxbt_begin(KxbtBuild *b);
void kxbt_add(KxbtBuild *b, int model, const M4 *tf, uint32_t tint); /* tint 0 = bez zmiany barwy; siatka VB_DYE dostaje barwę części A */
void kxbt_add2(KxbtBuild *b, int model, const M4 *tf, uint32_t tint, uint32_t tint2); /* także barwa części B (drewno pod obiciem, okucia) */
void kxbt_mb(KxbtBuild *b, const MB *m, const M4 *tf, int low);      /* zwykła siatka; low = 1: widoczna także z daleka */
KxbtMesh kxbt_upload(KxbtBuild *b);
void kxbt_mb_lod(KxbtBuild *b, const MB *m, const M4 *tf, float cell); /* zwykła siatka z wersją z daleka uproszczoną kratką o boku cell (lampy, drobiazgi z prymitywów) */
void kxbt_draw(const KxbtMesh *m, int low);                 /* współrzędne świata; w przebiegu cieni zawsze wersja uproszczona */
void kxbt_free(KxbtMesh *m);
void kxbt_release(KxbtBuild *b);
#endif
