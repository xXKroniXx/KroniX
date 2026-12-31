/* modele i działki nabrzeży, targów, promenady i lunaparku (molo.c); numery MQ_* idą dalej po modelach z place.c */
#ifndef MOLO_H
#define MOLO_H
enum { MQ_KOTWICA, MQ_KIOSK, MQ_KASA, MQ_LUNETA, MQ_KOLO, MQ_KUFRY, MQ_KWIATY, MQ_RYBY, MQ_OSTRYGI, MQ_WARZYWA, MQ_OWOCE, MQ_PIECZYWO, MQ_SZMATY, MQ_SKRZYNKI, MQ_SIECI, MQ_KOSZE, MQ_KUTER, MQ_KUTER2, MQ_BARKA,
       MQ_ZURAW, MQ_LADUNEK, MQ_BECZSTOS, MQ_WORKI, MQ_STRZELNICA, MQ_KOLKA, MQ_SILA, MQ_WOZEK, MQ_WATA, MQ_BALONY, MQ_NAMIOT, MQ_FOTO, MQ_SLUP, MQ_BRAMA, MQ_STOLIK, MQ_STOLIK2, MQ_BARIERA, MQ_DONICA, MQ_ROZA, /* od tego miejsca modele z tereny.c */
       MQ_GROB1, MQ_GROB2, MQ_GROB3, MQ_GROB4, MQ_GROB5, MQ_ANIOL, MQ_GROBOWIEC, MQ_GROBOWIEC2, MQ_SWIEZY, MQ_DOL, MQ_BRAMA_C, MQ_FLAGA, MQ_TEE, MQ_KIJE, MQ_KABINA, MQ_KABINA2, MQ_KABINA3, MQ_RATOWNIK, MQ_LEZAK, MQ_LEZAK2, MQ_PARASOL, MQ_LODKA, MQ_SIATKA, MQ_N };
#define MQ(x) (Q_MOLO + MQ_##x)
extern const QD MQD[MQ_N];
void molo_qbuild(int q);
void molo_gen(int k, float W, float D);
void tereny_qbuild(int q);
void tereny_gen(int k, float W, float D);
/* wspólne klocki molo.c i tereny.c */
#define dwa pl__dwa
#define linia pl__linia
#define szyld pl__szyld
#define pasy pl__pasy
#define stozek pl__stozek
#define stoisko pl__stoisko
void dwa(V3 a, V3 b, V3 c, V3 d);
void linia(const char *t, float x, float y, float z, float h, uint32_t c, int tyl);
void szyld(const char *t, float x, float y, float z, float hx, float hy, uint32_t tlo, uint32_t lit, float h);
void pasy(V3 a0, V3 a1, V3 b0, V3 b1, int n, uint32_t c0, uint32_t c1, float fal);
void stozek(float r, float y0, float y1, int n, uint32_t c0, uint32_t c1, float fal);
void stoisko(int q, float x, float z, float a, float tyl, float przod, int rola);
#endif
