/* KroniX Engine — winda: sama logika, bez rysowania. Pamięta, gdzie jest kabina, dokąd ją wezwano, jak otwierają się drzwi, i rusza łagodnie.
 *
 *   static const float Y[8] = {0, 1.5f, 3, …};                        poziomy przystanków
 *   KxElev E; kxel_init(&E, Y, 8, 0);                                  kabina stoi na przystanku 0
 *   kxel_call(&E, 5);                                                  guzik na korytarzu
 *   kxel_press(&E, 7);                                                 guzik w kabinie
 *   int ev = kxel_step(&E, dt, wolno, w_drzwiach);                     co krok; wolno = 0: piętro jeszcze się wczytuje, drzwi czekają
 *   if (ev & KXEL_STANAL) dzwonek();                                   zdarzenia do dźwięku i świateł
 *
 * Kabina zbiera wezwania po drodze i zawraca dopiero, gdy w tę stronę nie ma już nikogo, tak jak prawdziwa. E.y to poziom podłogi, E.door 0..1 to drzwi.
 * Przyspieszenie, prędkość i czasy można zmienić po kxel_init. Nadaje się też do podnośników, dźwigów towarowych i kolejek linowych. */
#ifndef KX_ELEV_H
#define KX_ELEV_H
enum { KXEL_MAX = 40 };
enum { KXEL_RUSZYL = 1, KXEL_STANAL = 2, KXEL_OTWIERA = 4, KXEL_ZAMYKA = 8, KXEL_OTWARTE = 16, KXEL_ZAMKNIETE = 32, KXEL_MIJA = 64 /* minął kolejne piętro */ };
typedef struct {
  int n; float lvl[KXEL_MAX];
  float y, v;                    /* poziom podłogi kabiny i prędkość */
  float door;                    /* 0 zamknięte .. 1 otwarte */
  int at;                        /* przystanek, na którym stoi; w ruchu najbliższy */
  int goal;                      /* dokąd jedzie; -1 = stoi bez celu */
  int dir;                       /* kierunek zbierania: 1 góra, -1 dół, 0 żaden */
  int state;                     /* KXEL_S_* */
  float t;                       /* ile jeszcze postoi z otwartymi drzwiami */
  unsigned char cab[KXEL_MAX], hall[KXEL_MAX]; /* naciśnięte guziki: w kabinie, na korytarzach */
  float vmax, acc, doorT, hold;  /* prędkość, przyspieszenie, czas ruchu drzwi, postój */
} KxElev;
enum { KXEL_S_STOI, KXEL_S_OTWIERA, KXEL_S_CZEKA, KXEL_S_ZAMYKA, KXEL_S_JEDZIE };
void kxel_init(KxElev *E, const float *lvl, int n, int at);
void kxel_call(KxElev *E, int floor);                 /* z korytarza */
void kxel_press(KxElev *E, int floor);                /* z kabiny */
void kxel_open(KxElev *E);                            /* guzik „otwórz”: działa tylko na postoju */
void kxel_close(KxElev *E);                           /* nie czeka do końca postoju */
int kxel_step(KxElev *E, float dt, int mayOpen, int blocked); /* blocked: ktoś stoi w drzwiach; zwraca KXEL_* */
float kxel_dial(const KxElev *E);                     /* położenie w piętrach, ułamkowe: strzałka nad drzwiami */
int kxel_busy(const KxElev *E);                       /* jedzie albo ma dokąd jechać */
float kxel_eta(const KxElev *E, int floor);           /* mniej więcej ile sekund do przyjazdu, bez postojów po drodze */
#endif
