/* Wspólne części wnętrz nowego miasta: lokale.c (stawianie, drzwi, kolizje, światło), lokale_plan.c (układ pokoi), lokale_meble.c (wyposażenie), lokale_akcje.c (ludzie i czynności). */
#ifndef LOKALE_INT_H
#define LOKALE_INT_H
#include "lokale.h"
#include "engine.h"
#include "kx_house.h"
#include "kx_batch.h"
#include "kx_level.h"

/* do czego służy pokój */
enum { PK_NIC, PK_KLATKA, PK_HOL, PK_KORYTARZ, PK_SALON, PK_JADALNIA, PK_KUCHNIA, PK_SYPIALNIA, PK_DZIECI, PK_LAZIENKA, PK_GABINET, PK_SPIZARNIA, PK_HOTELOWY,
       PK_SKLEP, PK_ODZIEZ, PK_RESTAURACJA, PK_BAR, PK_FRYZJER, PK_PRALNIA, PK_BILARD, PK_ZAPLECZE, PK_WC,
       PK_LOBBY, PK_RECEPCJA, PK_BIURO, PK_ARCHIWUM, PK_KLASA, PK_CHORYCH, PK_ZABIEGOWY, PK_KOMISARIAT, PK_CELA, PK_BANK, PK_SKARBIEC, PK_POCZEKALNIA,
       PK_MAGAZYN, PK_FABRYKA, PK_WARSZTAT, PK_AUTA, PK_NAWA, PK_WIDOWNIA, PK_TARG, PK_STODOLA, PK_PALMY, PK_SALA /* sala taneczna */, PK_WINDA /* szyb windy */, PK_N };
/* program budynku */
enum { PR_NIC, PR_PARTER, PR_DOM, PR_KAMIENICA, PR_SKLEPY, PR_BIURO, PR_HOTEL, PR_URZAD, PR_POLICJA, PR_SZPITAL, PR_SZKOLA, PR_BANK, PR_HALA };
enum { LF = 24 /* pięter w spisie */, NDOM = 20, NPIE = R_NROOM - 2 /* ostatnie numery: szyb windy i salon statku */, NIT = 1000, NSIT = 110, NSTY = 48 };
#define FLO 1.5f

/* rzeczy, które nie są gotowym modelem (LokIt.md) */
enum { RZ_DYWAN = -1, RZ_REGAL = -2, RZ_NABAR = -3, RZ_NALADE = -4, RZ_KASA = -5, RZ_WIESZAK = -6, RZ_MANEKIN = -7, RZ_PRZYMIERZALNIA = -8, RZ_TABLICA = -9, RZ_EKRAN = -10, RZ_TALERZE = -11, RZ_PIANINO = -12, RZ_AUTO = -13, RZ_LAMPKA = -14, RZ_ESTRADA = -15, RZ_GIRLANDA = -16,
       RZ_RECZNE = -17 /* bryła z warsztat.c: tint = los * 64 + numer */, RZ_AUTOW = -18 /* auto w naprawie: tint = typ | lakier << 8 | maska otwarta << 16 | na podnośniku << 20 */ };
/* miejsca urządzone ręcznie (warsztat.c) */
enum { RK_NIC, RK_WARSZTAT };

typedef struct { short md; u8 room, low; float x, y, z, yaw, s; uint32_t tint, tint2; } LokIt;      /* mebel: układ planu */
enum { SI_KRZESLO, SI_LOZKO, SI_LADA /* sprzedawca */, SI_STOI /* klient, ktoś przy pracy */, SI_KUCHARZ, SI_KANAPA };
typedef struct { float x, z, yaw, h; u8 kind, room; short grp; int who; } LokSit;              /* miejsce dla człowieka; yaw: dokąd patrzy; grp: wspólny stół */
typedef struct { float x0, z0, x1, z1, rise; int dir, rail, base; } LokSch;                    /* bieg schodów w górę */

typedef struct Dom {
  int b, prog, nfl, nop, nunit, nblok; unsigned h; float hh;   /* numer budynku, piętra dostępne, otwory, lokale, wysokość */
  int on, krok, seen; float dist;
  BldOpen op[BLD_NOPEN]; u8 use[BLD_NOPEN]; BldUnit unit[6]; struct { float x0, z0, x1, z1; } blok[6];
  unsigned mask, want, sent, face; /* piętra: urządzone, potrzebne, wysłane do przebudowy elewacji, otwarte w elewacji */
  float dx; int dop;              /* drzwi główne: położenie i numer otworu */
  int wieza;                      /* wieżowiec z mieszkaniami: cztery na piętrze wokół holu z windą */
  int winda;                      /* plan ma zostawić miejsce na szyb */
  int zamek;                      /* 1 = drzwi od ulicy zamknięte na klucz */
  int tag;
} Dom;

typedef struct Pietro {
  Dom *D; int f, slot, tag, krok, gotowe; unsigned h;
  KxhoPlan P; KxhoStyle st[NSTY]; int nst, sth[NSTY]; unsigned sts[NSTY];
  int kl;                                     /* klasa mieszkańców 0..4 */
  LokSch sch[2]; int nsch;
  short win, winR, winH;                      /* winda: numer drzwi, pokój szybu, pokój przed nią; win = -1: nie ma */
  struct { float x0, z0, x1, z1; } por[4]; int npor; /* balustrady wokół otworu na schody */
  u8 flat[KXHO_NROOM];                        /* mieszkanie albo lokal (0 = wspólne) */
  u8 wej[KXHO_NHOLE];                         /* drzwi wejściowe do mieszkania nr - 1 */
  short opk[KXHO_NHOLE];                      /* otwór elewacji albo -1 */
  int did[KXHO_NHOLE]; float ang[KXHO_NHOLE], tgt[KXHO_NHOLE]; u8 klucz[KXHO_NHOLE] /* 1 na klucz, 2 wyłamane */, samo[KXHO_NHOLE] /* klatki do samoczynnego zamknięcia */; signed char kier[KXHO_NHOLE];
  LokIt it[NIT]; int nit;
  LokSit sit[NSIT]; int nsit;
  struct { float x, z, y, r, g, b; int room; } lampa[48]; int nlampa; /* świecące punkty: kinkiety i lampy stojące */
  int recz; short rec0, recN, recd;           /* mieszkanie urządzone ręcznie (mieszkania.c): MZ_*, pierwszy pokój, ile pokoi, drzwi w regale */
  int towar[KXHO_NROOM];                      /* GD_* + 1 dla sklepu */
  int sign[KXHO_NROOM];
  GMesh shell, glass, szyb; int mk[KXHO_NROOM + 2], mk2[KXHO_NROOM + 2]; /* pokoje w siatce ścian: duże trójkąty i osobno drobne listwy */ int hasShell; /* szyb: ściany nad otworem na schody, dopóki wyższe piętro nie stoi */ KxbtMesh meb[KXHO_NROOM]; u8 mebOk[KXHO_NROOM] /* 0 brak, 1 z ulicy, 2 uproszczone, 3 dokładne */, vis[KXHO_NROOM], byl /* vis już policzone */; /* pokoje, które widać z oka kamery */ int mebRoom;
  unsigned swiatlo; KxbtMesh klosz; u8 nzyr /* żyrandoli na piętrze */; u8 zapal[KXHO_NROOM]; /* podpis policzonego światła, oprawy lamp, ręczny włącznik (0 sam, 1 zapalone, 2 zgaszone) */
} Pietro;

extern struct LokStan { Dom dom[NDOM]; Pietro *pie[NPIE]; struct KxLevel *lv; int in, inf; /* dom i piętro gracza albo -1 */ int tagn; } Lk;

static inline const CBld *lok_b(const Dom *D) { return &G->b[D->b]; }
static inline void lok_wsp(const Dom *D, float lx, float lz, float *x, float *z) { const CBld *b = lok_b(D); float c = cosf(b->yaw), s = sinf(b->yaw); *x = b->cx + lx * c + lz * s; *z = b->cz - lx * s + lz * c; }
static inline void lok_lok(const Dom *D, float x, float z, float *lx, float *lz) { const CBld *b = lok_b(D); float c = cosf(b->yaw), s = sinf(b->yaw), dx = x - b->cx, dz = z - b->cz; *lx = dx * c - dz * s; *lz = dx * s + dz * c; }
static inline unsigned lok_h(unsigned a, unsigned b) { a ^= b * 0x9e3779b9u; a ^= a >> 15; a *= 0x2c1b3c6du; a ^= a >> 12; a *= 0x297a2d39u; return a ^ a >> 15; }

/* lokale_plan.c */
void lok_program(Dom *D);                    /* po spisaniu otworów: program, piętra, drzwi, bryły pełne */
float lok_fy(const Dom *D, int f);           /* poziom podłogi piętra nad progiem domu */
int lok_plan(Dom *D, Pietro *F, int f);      /* pokoje, drzwi, schody, lampy; 0 = nie ma czego urządzać */
int lok_theme(const Pietro *F, int room);
int lok_pokoj(Pietro *F, float x0, float z0, float x1, float z1, int typ, int flat); int lok_drz(Pietro *F, int a, int b, float at, float w, int kind, float open);
/* lokale_meble.c */
void lok_meble(Pietro *F, int room);         /* rozstawia wyposażenie jednego pokoju (plan i spis) */
void lok_ludzie_widac(void); /* kto siedzi w pokoju, którego nie widać, ten się nie rysuje */
void lok_meble_siatka(Pietro *F, int room, int poziom); /* jedna siatka z całego pokoju; poziom 1..3 jak mebOk */
void lok_meble_free(Pietro *F);
LokIt *lok_rzecz(Pietro *F, int r, int md, float x, float y, float z, float yaw, uint32_t tint); LokIt *lok_model(Pietro *F, int r, int md, float x, float z, float przod, uint32_t tint);
void lok_blok(Pietro *F, int r, float x, float z, float w, float d, float yaw, float h); void lok_miejsce(Pietro *F, int r, int kind, float x, float z, float yaw, float h, int grp);
const float *model_bb(int md);
float lok_wys(int md); void lok_zastaw(Pietro *F, int r, const LokIt *m, const short *L, int n, int ile, unsigned los); void lok_blat(Pietro *F, int r, const LokIt *m, float y, float hmax, float zw, const short *L, int n, int ile, unsigned los); /* drobiazgi na półkach i na blacie */
int lok_polki(int md, float *y, int max);     /* wysokości półek i blatu */
/* warsztat.c: miejsca urządzone ręcznie */
int rk_miejsce(const Dom *D);                /* RK_* */
typedef struct { int q, prawo, tyl, hol, nr; float mx, mz, U, V, uc, vh, vk; } LokRog; /* narożnik wieżowca przeznaczony na mieszkanie (lokale_plan.c: wieza) */
/* mieszkania.c: mieszkania urządzone ręcznie */
int rk_mieszkanie(Dom *D, Pietro *F, const LokRog *R); /* 1 = to mieszkanie jest urządzone ręcznie */
int mz_pokoj(const Pietro *F, int r); int mz_styl(const Pietro *F, int r, KxhoStyle *s); int mz_meble(Pietro *F, int r); int mz_lampy(Pietro *F, int r); int mz_oprawa(const Pietro *F, int r); void mz_rzecz(MB *o, int nr, unsigned t); int mz_jak(uint32_t tint);
int mz_regal(const Pietro *F, int k); void mz_kolizje(Pietro *F); void mz_update(void); void mz_draw(void);
enum { MZ_NIC, MZ_WUJEK, MZ_MATKA }; /* Pietro.recz */
int mz_kamienica(const Dom *D, Pietro *F, int core, float x0, float c0, float m, float zc, float zf, int nr, float *tyl); int mz_matki(const Dom *D, int f, int flat); /* dom rodzinny: gracz zawsze jest tu u siebie */
int lok_to(const Dom *D, const char *id);    /* czy to dom o tej nazwie na mapie */
const char *mz_gospodarz(const Dom *D, int f, int flat); /* nazwisko, gdy mieszka tu ktoś z fabuły: nie ma losowych lokatorów i mieszkania nie da się kupić */
int rk_plan(Dom *D, Pietro *F); int rk_styl(const Pietro *F, int r, KxhoStyle *s); int rk_meble(Pietro *F, int r); void rk_rzecz(MB *o, int nr, unsigned t); void rk_ekstra(Pietro *F, MB *o); void rk_kolizje(Pietro *F);
void rk_auta(Pietro *F, int r, unsigned h0);
void rk_stan(void);
void rk_auto_stop(const Pietro *F, float *wx, float *wz); /* podnośnik zatrzymuje wjeżdżające auto */
float rk_dol(const Pietro *F, float lx, float lz); /* o ile podłoga jest tu niżej (kanał) */
int rk_podnosnik(const Pietro *F, float lx, float lz); int rk_podn_stan(void); void rk_podn_przelacz(void); void rk_update(float dt); void rk_draw(void); void rk_reset(void);
/* winda.c */
void winda_update(float dt); void winda_draw(void); void winda_reset(void); void winda_ekstra(Pietro *F, MB *o); int winda_pokoj(float x, float y, float z, int *room); unsigned winda_chce(const Dom *D);
int winda_cel(int *co); void winda_uzyj(int co); const char *winda_opis(int co); int winda_debug(const char *a, const char *b); void winda_hud(void); int winda_var(const char *n, int *v);
/* lokale.c */
Pietro *lok_drzwi_teraz(int *k);             /* drzwi przed graczem */
/* lokale_ludzie.c */
int lok_rodzina(const Dom *D, int f, int flat, Osoba *o);
int lok_osoba(float zas, int *rola, int *stan, Osoba *o, Pietro **F, int *pok); /* ktoś przed graczem; rola: 1 sprzedawca, 2 policjant */
void lok_ludzie_update(float dt); void lok_ludzie_reset(void); void lok_ludzie_debug(void);
int lok_people_push(float *x, float *z, float y, float r);
int lok_otwarte(int t, int prog, int *od, int *do_);
int lok_sprzedawca(const Pietro *F, int room);
void lok_osoba_mowi(int i, const char *co); void lok_osoba_patrz(int i, float t); /* odwraca się do gracza na t sekund */
void lok_osoba_nazwa(int i, char *b, int n); int lok_osoba_portfel(int i); int lok_osoba_stan(int i); /* 0 zwykły, 1 śpi, 2 ręce w górze, 3 krzyczy albo się kuli */
int lok_domownicy(const Pietro *F, int flat, int *nieSpi); int lok_miejsce_zajete(const Pietro *F, int sit);
int lok_idz_do(int i, float x, float z); int lok_wrocil(int i); void lok_wracaj(int i);
/* lokale_dom.c */
int lok_nr(const Pietro *F, int room);       /* numer mieszkania, do którego należy pokój; 0 = wspólne albo publiczne */
unsigned lok_klucz(const Dom *D, int f, int flat);
int lok_moje(const Dom *D, int f, int flat); /* 1 własne albo wynajęte, 2 pokój hotelowy */
int lok_pusty(const Dom *D, int f, int flat);
void lok_wystroj(const Dom *D, int f, int *kl, unsigned *h);
void lok_zamki(Pietro *F); int lok_zamkniete(Pietro *F, int k); int lok_pukaj(Pietro *F, int k); const char *lok_opis(Pietro *F, int k);
int lok_intruz(const Pietro *F, int flat); int lok_okradzione(const Pietro *F, int it, int teraz); /* mebel opróżniony w ostatnich dniach; teraz = właśnie to zrobił gracz */
int lok_wlam(Pietro *F, int k); void lok_sejf(Pietro *F, int it); int lok_wlam_trwa(void); void lok_wlam_hud(void); int Z_zajety(void);
void lok_szafa(void); int lok_schowek(void); int lok_dom_tu(void); int lok_hotel(const Pietro *F); void lok_dom_update(float dt); int lok_tablica(const Dom *D, float *x, float *z, float *yaw); void lok_dom_daj(Pietro *F, int k, int rent); int lok_hotel_mam(void); /* klucz do pokoju hotelowego */
int lok_dom_ile(void);
void lok_adres(const Dom *D, char *o, int n);
/* lokale_akcje.c */
void lok_sejf_otwarty(Pietro *F, int it); int lok_huk(void); void lok_przestepstwo(void); void lok_akcje_reset(void);
void lok_ekstra(Pietro *F, MB *o);           /* balustrady, obrazy, listwy: do siatki ścian */
#endif
