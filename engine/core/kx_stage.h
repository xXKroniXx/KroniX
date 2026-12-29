/* kx_stage — małe sztuki grane w otwartym świecie przez postacie, które już w nim są (prefiks kxst_).
 *
 * Sztuka to zwykły tekst: warunki, role i kroki. Każdy aktor ma własną kolejkę kroków i gra ją niezależnie od innych, a na siebie nawzajem
 * czekają znakami (sign/wait). Silnik pilnuje kolejności, czasu, rozgałęzień i zakończenia. Co znaczy „idź”, „złap” albo „powiedz”, decyduje
 * gra: dostaje krok i co klatkę odpowiada, czy już skończony. Dzięki temu te same sztuki mogą grać ludzie, zwierzęta albo pojazdy.
 *
 *   play torebka                       ; początek sztuki
 *     weight 10                        ; jak często (0 = tylko na żądanie)
 *     hours 7 22
 *     when dry dzielnica:levee         ; warunki gry (kxst_book.. pick pyta grę o każdy)
 *     role ofiara lady near            ; imię roli i słowa dla reżysera obsady (gra decyduje, kto pasuje)
 *     role glina cop maybe             ; „maybe” = sztuka obejdzie się bez niego
 *     zlodziej: walk ofiara 0.6 behind; sign juz; flee
 *     ofiara: wait juz 12; say "Moja torebka!"; clip talk_angry 3
 *     zlodziej: :zlapany; clip hands_up 4  ; „:nazwa” to etykieta w kolejce tego aktora
 *
 * Kroki obsługiwane przez silnik (reszta trafia do gry):
 *   sign NAZWA            daje znak
 *   wait NAZWA [SEK]      czeka na znak, najwyżej tyle sekund
 *   wait SEK [SEK2]       czeka (losowo między SEK a SEK2)
 *   goto ETYKIETA   chance PROCENT ETYKIETA   if WARUNEK ETYKIETA   (WARUNEK: NAZWA znaku, !NAZWA albo warunek gry)
 *   par KROK              rozpoczyna krok i od razu przechodzi dalej (gra dostaje go raz)
 *   end                   aktor skończył; koniec kolejki znaczy to samo
 */
#ifndef KX_STAGE_H
#define KX_STAGE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define KXST_ROLES 6
#define KXST_ARGS 5
#define KXST_SIGNS 24

typedef struct { short verb, arg[KXST_ARGS]; uint8_t n, par; float num[KXST_ARGS]; } KxstStep; /* napisy: kxst_str(); num = ta sama wartość jako liczba */
typedef struct { short name; int step; uint8_t role; } KxstLabel;
typedef struct { short name, tags; } KxstRole; /* tags: słowa rozdzielone spacjami */
typedef struct {
  short name, when; float weight; uint8_t h0, h1, nrole; KxstRole role[KXST_ROLES];
  int first[KXST_ROLES], count[KXST_ROLES], label, nlabel;
} KxstPlay;
typedef struct { char *txt; int ntxt, captxt; KxstPlay *play; int nplay; KxstStep *step; int nstep; KxstLabel *label; int nlabel; char err[160]; int errs; } KxstBook;

typedef struct {
  const KxstBook *b; const KxstPlay *p; int on; float t;
  struct { int ip; float t, lim; uint8_t live, begun; } a[KXST_ROLES]; /* live: aktor gra; ip: krok w jego kolejce; t: czas kroku */
  short sign[KXST_SIGNS]; int nsign; uint32_t rnd;
} KxstRun;

typedef struct {
  int (*step)(void *u, int role, const KxstStep *s, float t, float dt); /* krok gry: 1 = skończony; t = 0 przy pierwszym wywołaniu */
  int (*cond)(void *u, int role, const char *what);                    /* warunek gry w „if” (role >= 0) i w „when” (role = -1) */
} KxstHost;

int  kxst_parse(KxstBook *b, const char *text);          /* zwraca liczbę błędów; pierwszy opisany w b->err */
void kxst_free(KxstBook *b);
int  kxst_find(const KxstBook *b, const char *name);
static inline const char *kxst_str(const KxstBook *b, int s) { return s >= 0 ? b->txt + s : ""; }
int  kxst_has(const KxstBook *b, const KxstPlay *p, int role, const char *tag); /* czy rola ma takie słowo */
/* losuje sztukę spośród możliwych teraz; skip[n]: numery, które mają odpocząć; -1 = żadna nie pasuje */
int  kxst_pick(const KxstBook *b, const KxstHost *h, void *u, float hour, const short *skip, int nskip, uint32_t seed);
void kxst_start(KxstRun *r, const KxstBook *b, int play, unsigned roles, uint32_t seed); /* roles: maska obsadzonych ról */
int  kxst_tick(KxstRun *r, const KxstHost *h, void *u, float dt);  /* 0 = koniec sztuki */
void kxst_sign(KxstRun *r, const char *name);                      /* znak z zewnątrz, na przykład od gracza */
int  kxst_signed(const KxstRun *r, const char *name);
int  kxst_jump(KxstRun *r, int role, const char *label);           /* przerywa krok i skacze do etykiety; 0 = nie ma takiej */
void kxst_leave(KxstRun *r, int role);                             /* aktor wypada ze sztuki */
int  kxst_role(const KxstRun *r, const char *name);                /* numer roli po imieniu albo -1 */
#ifdef __cplusplus
}
#endif
#endif
