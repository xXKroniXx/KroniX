/* KroniX Engine — wsiadanie i wysiadanie liczone ze szkieletu pojazdu.
 * Zamiast gotowego klipu gra podaje punkty wozu (zawias, klamka, próg, stopień, fotel, kierownica) i wymiary postaci, a moduł zwraca w każdej
 * chwili ustawienie ciała: miednica, tułów, stopy, dłonie i kąt drzwi. Ręka trzyma klamkę, bo cel ręki jedzie z drzwiami; stopa staje na ziemi,
 * na stopniu i na podłodze tego konkretnego auta. Ostatnia klatka to dokładnie poza kierowcy, więc przejście do jazdy jest niewidoczne.
 * Pozę na kości nakłada gra (dwie kości na kończynę: kxb_limb). Zero alokacji, około 1 µs na postać.
 * Układ pojazdu: +x przód, +y góra, +z prawa strona. Kończyny: [0] lewa, [1] prawa. */
#ifndef KX_BOARD_H
#define KX_BOARD_H
#include "render.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  float side;                     /* -1 lewe drzwi, +1 prawe */
  float hingeX, edgeX, wall;      /* zawias (z przodu) i tylna krawędź drzwi; bok nadwozia |z| */
  V3 handle, pull;                /* klamka i uchwyt od środka przy zamkniętych drzwiach; z = odległość od osi auta */
  float maxOpen, belt, roof, floor; /* kąt otwarcia [rad], dolna krawędź szyby, górna krawędź otworu (> 5 = auto otwarte), podłoga */
  float stepY, stepZ;             /* stopień pod drzwiami: wysokość i zewnętrzna krawędź |z| */
  V3 hip;                         /* biodra siedzącego (z ze znakiem) */
  V3 rest;                        /* czego chwyta się wolna ręka: wieniec kierownicy albo deska; z = odległość od osi */
  V3 restBar;                     /* kierunek chwytu: na wieńcu kierunek rury (kxb_wheel_grip), zero = poziomo wzdłuż deski */
  float toe, rise;                /* gródź: tu kończą się czubki butów siedzącego (x), 0 = bez ograniczenia; rise = o ile pochyła podłoga (kąt KXB_TOEBOARD) jest tam wyżej */
  float well, wellOut;            /* |z| ścianek wnęki na stopy: od strony silnika i od błotnika; but mieści się między nimi, 0 = płaska podłoga */
  float tight;                    /* 0..1: ciasno przy drzwiach, łokcie bliżej ciała */
  float slide;                    /* przesiadka na drugi fotel po wejściu (o tyle w z), 0 = zostaje */
  float ground;                   /* ziemia przy drzwiach w układzie auta */
  int wheel; V3 wheelC; float wheelR, wheelTilt; /* kierownica przed fotelem docelowym */
} KxSeat;
typedef struct { float hipH, ankH, hipW, torso, toe, bootW, leg; /* toe: kostka–czubek buta, bootW: pół szerokości buta, leg: biodro–kostka siedzącego przy prostej nodze */ V3 sit[2]; V3 sho; float arm; } KxFigure; /* sho: bark względem bioder (x przód, y, |z|), arm: bark–zaciśnięta dłoń */ /* biodra i kostka nad ziemią, pół rozstawu nóg, biodra–czubek głowy; stopy siedzącego względem bioder (x przód, y, z w prawo) */
typedef struct {
  V3 hip; float yaw;              /* biodra; yaw 0 = przodem do przodu auta, + w prawo */
  float lean, roll, spine, twist; /* miednica w przód i w prawo, dodatkowe zgięcie pleców, skręt klatki w prawo */
  float headYaw, headPitch;
  float seat;                     /* 0 stoi .. 1 siedzi */
  float tight;                    /* łokcie przy ciele, z KxSeat */
  float knee[2];                  /* o ile kolano odchylone na zewnątrz: kierowca trzyma nogi po obu stronach wieńca, a wsiadając przekłada kolano bokiem pod deską */
  V3 foot[2]; float footYaw[2], footPitch[2], footW;
  V3 hand[2], bar[2]; float handW[2], grip[2]; /* cel dłoni, kierunek trzymanego drążka, waga, zaciśnięcie */
  float door;                     /* wychylenie drzwi 0..1 */
  float wheelW;                   /* 1 = obie ręce na kierownicy */
  int rim;                        /* bity: 1 lewa, 2 prawa dłoń trzyma wieniec już teraz (chwyt kierownicy zamiast zwykłego drążka) */
} KxStance;

#define KXB_TOEBOARD 0.61f /* nachylenie podłogi pod stopami w aucie [rad] */
/* ruch wsiadania (0) i wysiadania (1) opisuje kilkanaście liczb: czasy, wychylenia, miejsca stóp. Dobiera się je pomiarem przenikania w grze (patrz kokpit.c: debug stroj) */
float *kxb_tune(int exit, int *n);
float kxb_enter_time(const KxSeat *s);
float kxb_exit_time(const KxSeat *s);
void kxb_enter(const KxSeat *s, const KxFigure *f, float t, KxStance *o);
void kxb_exit(const KxSeat *s, const KxFigure *f, float t, KxStance *o);
float kxb_reach(const KxStance *b, const KxFigure *f); /* o ile przysunąć biodra do przodu (+x), żeby obie ręce dosięgły swoich celów (0 = już sięgają) */
void kxb_mix(KxStance *o, const KxStance *from, float w); /* o := mieszanka, w = udział `from`: przejście, gdy etap zaczyna się od środka (ktoś został złapany, puszczony); drzwi zostają z o */
void kxb_seated(const KxSeat *s, const KxFigure *f, float wheel, KxStance *o);     /* siedzi i (przy kierownicy) prowadzi; wheel: obrót kierownicy [rad, + w lewo] */
void kxb_stand(const KxSeat *s, int out, float *x, float *z, float *yaw);        /* gdzie stanąć przed wsiadaniem albo gdzie kończy się wysiadanie */
V3 kxb_door_point(const KxSeat *s, V3 p, float open);                             /* punkt drzwi (z = |z|) po wychyleniu, w układzie auta */
/* Kierownica: jeden kąt [rad, + w lewo] obraca wieniec, dłonie z oczu i ręce postaci widzianej z zewnątrz, więc nic się nie rozjeżdża.
 * kxb_wheel_turn: z kąta kół; rusza się dokładnie wtedy co koła, ale szerzej (do KXB_LOCK), a przy małych skrętach czulej, żeby było to widać.
 * kxb_wheel_follow: wygładzenie dla auta gracza (ok. 0,05 s), ruch zaczyna się i kończy miękko.
 * kxb_wheel_at: kąt dłoni na wieńcu od poziomu w górę, dla lewej w odbiciu; spoczynek KXB_HOLD (odrobinę poniżej środka koła: łokcie wiszą swobodnie, nadgarstki są proste). */
#define KXB_LOCK 1.25f
#define KXB_HOLD -0.16f
typedef struct { float angle, vel; int on; } KxWheel;
float kxb_wheel_turn(float steer, float maxSteer);
void kxb_wheel_follow(KxWheel *w, float target, float dt);
float kxb_wheel_at(int right, float angle);
void kxb_wheel_grip(const KxSeat *s, int right, float angle, V3 *p, V3 *bar); /* punkt na wieńcu i kierunek rury w stronę kciuka */
/* czasy zdarzeń [s] do dźwięków: chwyt klamki / puszczenie zamka i trzaśnięcie drzwi */
void kxb_events(const KxSeat *s, int exit, float *latch, float *shut);

/* Kończyna z dwóch kości: bones to macierze „spoczynek → model”, parent to rodzic górnej kości; koniec trafia w T, kolano albo łokieć idzie ku pole.
 * bend = w którą stronę zgięcie wystaje w pozie spoczynkowej (kolano: przód), dzięki temu kość nie skręca się wokół osi; zero = najkrótszy obrót.
 * Kość `end` przejmuje obrót dolnej (stopę albo dłoń można potem ustawić samemu). */
void kxb_limb(M4 *bones, const V3 *piv, int parent, int up, int lo, int end, V3 T, V3 pole, V3 bend);
/* Kierunek zgięcia prowadzony w czasie: gdy cel przechodzi blisko osi `pole`, łokieć zostaje po swojej stronie zamiast przeskoczyć.
 * mem: pamięć jednej kończyny (zero = pusta), origin: bark, dt = 0 oddaje poprzedni wynik. Zwraca kierunek dla kxb_limb. */
V3 kxb_pole(V3 *mem, V3 origin, V3 T, V3 pole, float dt);
M4 kxb_aim(V3 a, V3 b, V3 p, V3 q); /* najkrótszy obrót a → b, który punkt p przenosi do q */
#ifdef __cplusplus
}
#endif
#endif
