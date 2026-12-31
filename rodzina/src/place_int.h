/* wspólne narzędzia działek: place.c (miasto, parki) i molo.c (nabrzeża, targi, lunapark). Krótkie nazwy są makrami, żeby nie zaśmiecać reszty gry. */
#ifndef PLACE_INT_H
#define PLACE_INT_H
#include "miasto.h"
#define v3lerp pl__v3lerp
#define bx pl__bx
#define ba pl__ba
#define bm pl__bm
#define mr pl__mr
#define ton pl__ton
#define kopa pl__kopa
#define rf pl__rf
#define ri pl__ri
#define pt pl__pt
#define tu pl__tu
#define bryla pl__bryla
#define puts_ pl__puts_
#define put pl__put
#define mdl pl__mdl
#define plot pl__plot
#define ogrodz pl__ogrodz
#define szopa pl__szopa
#define plama pl__plama
#define sciezka pl__sciezka
#define lata pl__lata
#define drzewo pl__drzewo
#define latarnia pl__latarnia
#define lawka pl__lawka
#define ognisko pl__ognisko
#define miejsce pl__miejsce
#define kepa_kw pl__kepa_kw
#define szmata pl__szmata
#define P pl__P
#define Lv pl__Lv
#define Cl pl__Cl
#define Rn pl__Rn
#define Ck pl__Ck
#define Mr pl__Mr
enum { PL_ZAGRODY, PL_BOCZNICA, PL_DRZEWO, PL_WEGIEL, PL_ZLOM, PL_OGRODKI, PL_BOISKO, PL_PRANIE, PL_RUINA, PL_UGOR, PL_CIEZAROWKI, PL_SKLAD, PL_BUDY, PL_PLACZABAW, PL_GARAZE, PL_SKWER, PL_BUDOWA, PL_KORT, PL_SAD, PL_RONDO, PL_MUSZLA, PL_PERGOLA, PL_OGROD, PL_POMOST,
       PL_MPLAC, PL_MPASAZ, PL_TARG, PL_NABRZEZE, PL_LODZIE, PL_LUNAPARK, PL_TARAS, PL_CYPEL, /* molo.c: nabrzeża, targi i wesołe miasteczko */ PL_CMENTARZ, PL_PLOT, PL_GOLF, PL_PLAZA, /* tereny.c */ PL_N };
extern int pl__konce;
enum { FN_NONE, FN_PLANK, FN_PICKET, FN_IRON, FN_HEDGE, FN_WIRE, FN_NISKI }; /* jak w ulica.c */
enum { Q_KROWA, Q_KROWA2, Q_KROWA3, Q_KROWA4, Q_KROWAL, Q_KROWAL2, Q_KORYTO, Q_SIANO, Q_KORRAL, Q_POMOST, Q_TOR, Q_KOZIOL, Q_WAGON, Q_WAGON2, Q_WAGON3, Q_CYSTERNA, Q_WEGLARKA, Q_ZWROT, Q_PODKLADY,
       Q_STOS, Q_STOS2, Q_STOS3, Q_HALDA, Q_BOKS, Q_WIEZA, Q_OPONY, Q_WRAK, Q_WRAK2, Q_ZLOM, Q_KAPUSTA, Q_DYNIE, Q_KUKURYDZA, Q_SKOPANA, Q_STRACH, Q_BECZKA, Q_BACKSTOP, Q_LAWKA, Q_TRYBUNA, Q_BAZA,
       Q_PRANIE, Q_PRANIE2, Q_GRUZ, Q_MUR, Q_MUR2, Q_MUR3, Q_BELKI, Q_CHWAST, Q_CHWAST2, Q_BILL, Q_RURY, Q_BEBEN, Q_DZWIGARY, Q_CEGLY, Q_PLANDEKA, Q_BECZKI, Q_BUDA, Q_BUDA2, Q_BUDA3, Q_OGIEN,
       Q_HUSTAWKA, Q_ZJEZDZ, Q_ROWNOW, Q_PIASKOWN, Q_DERRICK, Q_PIACH, Q_TACZKA, Q_SIATKAT, Q_DRABINA, Q_KOSZ, Q_UL, Q_KLOMB, Q_POMNIK, Q_WOZEK, Q_KROKODYL,
       Q_FONTANNA, Q_JEZDZIEC, Q_DZIALO, Q_MASZT, Q_MUSZLA, Q_KRZESLO, Q_PULPIT, Q_PERGOLA, Q_RABATA, Q_LAWKA_O, Q_URNA, Q_ZEGAR, Q_PRZYSTAN, Q_LODKA, Q_MOLO /* od tego numeru modele z molo.c */ };
typedef struct { float hx, hz; u8 m, far_; } QD; /* pół wymiaru bryły kolizji (hz < 0: koło), 1 zatrzymuje, 2 także kule; far_: widać z daleka */
#include "molo.h"
/* układ działki: środek w (0,0), front ku +z; Lv: szczegółowość siatki 0..2, Cl: zbieranie kolizji, Ck: zbieranie miejsc dla ludzi */
extern const MPlac *P; extern int Lv; extern KxColl *Cl; extern uint32_t Rn, Mr; extern void (*Ck)(void *, int, float, float, float);
V3 v3lerp(V3 a, V3 b, float t);
void bx(float x0, float y0, float z0, float x1, float y1, float z1);
void ba(float x0, float y0, float z0, float x1, float y1, float z1);
void bm(float x0, float y0, float z0, float x1, float y1, float z1, float r);
float mr(float a, float b);
uint32_t ton(uint32_t c, float k);
void kopa(float rx, float rz, float h, int seg, int layer, uint32_t c, float uvs);
float rf(float a, float b);
int ri(int n);
V3 pt(float lx, float lz);
int tu(V3 p);
void bryla(float lx, float lz, float hx, float hz, float a, unsigned m);
void puts_(int q, float lx, float lz, float a, float s, float dy);
void put(int q, float lx, float lz, float a, float s);
void mdl(int md, float lx, float lz, float a, float s, float hx, float hz);
void plot(float ax, float az, float bx_, float bz, int kind, uint32_t col, float g0, float g1);
void ogrodz(int kind, uint32_t col, float bramka, float bx_);
void szopa(float lx, float lz, float a, float hx, float hz, float h, float dach, uint32_t c, uint32_t r, int drzwi);
void plama(float lx, float lz, float rx, float rz, int la, uint32_t col);
void sciezka(const float (*k)[2], int n, float hw, int la, uint32_t col);
void lata(float ax, float az, float bx_, float bz, int la, uint32_t col, float dy);
void drzewo(float lx, float lz, int kind, float s);
void latarnia(float lx, float lz);
void lawka(float lx, float lz, float a);
void ognisko(float lx, float lz);
void miejsce(int k, float lx, float lz, float a);
void kepa_kw(float x, float y, float z, float r, int kol, float a);
void szmata(float x, float y, float z, float w, float h, uint32_t c, int kr);
#endif
