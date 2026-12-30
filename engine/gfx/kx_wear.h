/* kx_wear: ubrania z osobnych, pełnych części (koszula, kamizelka, marynarka, płaszcz...), składane w jeden strój w czasie działania gry.
 *
 * Każda część jest uszyta w całości i ma do trzech układów o tych samych trójkątach: 0 na wierzchu, 1 i 2 przyłożona ciaśniej, gdy coś na niej leży.
 * Szafa trzyma też pary (spodnia, wierzchnia): trójkąty spodniej, których na pewno nie widać, i cień, jaki rzuca na nią wierzchnia.
 * Składanie wybiera układy, wyrzuca zasłonięte trójkąty i przemnaża cienie, więc każde zestawienie wygląda jak szyte razem,
 * nie grubieje i nie rysuje tego, czego nie widać. Resztę danych wierzchołka (uv, kości, barwy) gra kopiuje sama według part/src.
 *
 * kxwe_poke to kontrola jakości: rysuje programowo ubraną postać w dowolnej pozie i liczy punkty obrazu, w których spodnia warstwa
 * wychodzi na wierzch przez materiał, pod którym powinna leżeć. */
#ifndef KX_WEAR_H
#define KX_WEAR_H
#include <stdint.h>

#define KXWE_MAX 24 /* części w jednym stroju */
typedef struct {
  char name[13];
  uint8_t place, order, press, states; /* miejsce na ciele, kolejność od ciała, układ narzucany częściom pod spodem, liczba układów */
  int nv, ni[3];
  const int16_t *pos[3]; const int8_t *nrm[3]; /* po trzy liczby na wierzchołek */
  const uint8_t *shade; const uint16_t *ix[3];
} KxWearPart;
typedef struct { uint8_t in, out; const uint8_t *hide[3], *shade; } KxWearPair; /* hide: bit na trójkąt; shade: 255 = bez cienia */
typedef struct { KxWearPart *part; int nparts; KxWearPair *pair; int npairs; } KxWardrobe;
typedef struct { /* wynik: tablice należą do niego, kxwe_free je zwalnia */
  int nv, ni[3]; uint8_t *part, *state, *shade; uint16_t *src, *ix[3]; /* part: numer części w szafie, src: numer wierzchołka w tej części */
} KxWorn;

int kxwe_find(const KxWardrobe *w, const char *name);
/* "koszula+krawat+marynarka" -> numery części od ciała na zewnątrz; -1 przy nieznanej nazwie. base: części zakładane zawsze (może być NULL) */
int kxwe_parse(const KxWardrobe *w, const char *base, const char *list, uint8_t *sel);
int kxwe_state(const KxWardrobe *w, int part, const uint8_t *sel, int n); /* układ części w tym zestawie */
int kxwe_compose(const KxWardrobe *w, const uint8_t *sel, int n, KxWorn *out);
int kxwe_compose_all(const KxWardrobe *w, const uint8_t *sel, int n, KxWorn *out); /* bez wycinania zasłoniętych miejsc: wzór do kxwe_gap */
void kxwe_free(KxWorn *o);

/* --- przebicia --- */
typedef struct {
  const float *pos; int nv; const uint16_t *ix; int ni;
  const uint8_t *part, *order, *layer, *loose; /* na wierzchołek: część, kolejność od ciała, warstwa w głębi obrazu, 1 = ma leżeć na wierzchu (kołnierz, dłoń) */
  const uint8_t *limb; /* na wierzchołek: kończyna (może być NULL); rękaw leżący na boku tułowia nie jest przebiciem */
  float step;  /* odstęp warstw jak w shaderze (KX_LAYER_STEP / skala postaci) */
  float deep;  /* do jakiej głębokości wyjście spod materiału jest przebiciem (np. 9 mm) */
} KxPokeIn;
typedef struct { int seen, poke, in, out; float at[3], over; } KxPoke; /* punkty postaci, punkty z przebiciem, najgorsza para części, gdzie i o ile */
/* widok równoległy z kierunku dir (od postaci do widza), punkt obrazu ma bok px */
void kxwe_poke(const KxPokeIn *in, const float dir[3], float px, KxPoke *sum);
/* dziury: all = ta sama poza z całymi częściami, cut = po wycięciu zasłoniętych miejsc. Punkt, w którym all pokazuje wierzch tkaniny, a cut tło,
 * lewą stronę albo coś wyraźnie głębiej, to dziura; wynik w sum->poke (sum->in = część, której brakuje) */
void kxwe_gap(const KxPokeIn *all, const KxPokeIn *cut, const float dir[3], float px, KxPoke *sum);
/* tkanina na nogach: wierzchołki trzymane przez kości first..last (poły, spódnica) nie wchodzą w kapsuły a-b (udo, łydka; [3] = promień),
 * tylko układają się na nich. cz = głębokość osi ciała w spoczynku. W shaderze: r_drape(&d) przed r_draw_skin; kxwe_drape to samo na CPU */
typedef struct { int first, last, n; float cz, a[4][4], b[4][4]; } KxDrape;
void kxwe_drape(const KxDrape *d, const float dir[3], float weight, float q[3]); /* dir: kierunek od osi ciała po ustawieniu kości, weight 0..1: udział kości pół */
#endif
