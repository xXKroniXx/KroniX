/* KroniX Engine — szkielet człowieka: prawdziwe stawy i prawdziwy zakres ruchu.
 * Dłoń ma 19 stawów opisanych 21 kątami (0 = palec prosty, + = zgięcie), nadgarstek zgina się i odchyla, a obrót dłoni wokół własnej osi
 * robi całe przedramię, tak jak u człowieka. Moduł pilnuje zakresów, więc palca ani nadgarstka nie da się „złamać”, a chwyt liczy z dotyku:
 * palce zamykają się staw po stawie i stają na powierzchni przedmiotu. Nowy przedmiot opisuje się kilkoma bryłami (KxShape) i to wystarcza.
 * Układ dłoni (KxHandRig): prawa; lewa to odbicie w x. Zero alokacji. Chwyt (kxsk_grasp, kxsk_bar) licz raz na przedmiot i budowę ciała, resztę co klatkę. */
#ifndef KX_SKEL_H
#define KX_SKEL_H
#include "kx_hands.h"
#ifdef __cplusplus
extern "C" {
#endif
/* kolejność kątów: kciuk (nasada: zgięcie, odwiedzenie, obrót; staw środkowy; końcowy), potem palce 2-5 po cztery: odwiedzenie, nasada, środkowy, końcowy */
#define KXSK_ANG 21
#define KXSK_FINGER(f) (5 + ((f) - 2) * 4) /* f = 2 (wskazujący) .. 5 (mały) */
extern const float KXSK_LO[KXSK_ANG], KXSK_HI[KXSK_ANG]; /* zakres ruchu [rad] */
void kxsk_rom(float *a);                                                     /* w zakres; zgięty palec prawie się nie rozchyla */
void kxsk_pose(const KxHandRig *g, const float *a, KxHandPose *h);           /* kąty -> obroty stawów (z pilnowaniem zakresu); reszta h bez zmian */
void kxsk_angles(const KxHandRig *g, const KxHandPose *h, float *a);         /* obroty -> prawdziwe kąty */

/* Nadgarstek: fore = kierunek od nadgarstka do łokcia w układzie dłoni; bend > 0 = zgięcie ku wnętrzu, dev > 0 = ku kciukowi [rad].
 * kxsk_wrist_limit przyciąga kierunek do zakresu (owal: zgięcie 72°, wyprost 62°, ku kciukowi 20°, ku małemu palcowi 34°, z miękkim kresem).
 * Zwraca wysiłek sprzed poprawki: 1 = dokładnie na granicy. */
void kxsk_wrist_get(const KxHandRig *g, V3 fore, float *bend, float *dev);
V3 kxsk_wrist_dir(const KxHandRig *g, float bend, float dev);
float kxsk_wrist_strain(float bend, float dev);
float kxsk_wrist_limit(const KxHandRig *g, V3 *fore);

/* ---------------------------------------------------------------- chwyt z dotyku */
enum { KXSK_CAPSULE, KXSK_BOX, KXSK_RING };
typedef struct {
  int kind; V3 a, b; float r;  /* kapsuła: odcinek a-b i promień; pierścień: środek a, oś b (jednostkowa), promień r, grubość rury r2 */
  float r2; V3 x, y, z;        /* pudło: środek a, osie x, y, z (jednostkowe), połówki w b, zaokrąglenie r */
} KxShape;
float kxsk_dist(const KxShape *s, int n, V3 p);
/* palce od pozy `open` ku `shut`, każdy staw staje, gdy jego paliczek dotknie bryły; kto nie dosięgnie, zostaje w `shut`. Bryły w układzie dłoni.
 * mask: które palce (bit 1 = kciuk .. 5 = mały, 0 = wszystkie). Zwraca maskę tych, które dotknęły */
int kxsk_grasp(const KxHandRig *g, const KxShape *s, int n, const float *open, const float *shut, int mask, float *a);
/* chwyt pręta (rączka, trzonek, wieniec kierownicy): punkt osi pręta i jej kierunek ku kciukowi w układzie prawej dłoni oraz kąty palców */
typedef struct { V3 c, y; float a[KXSK_ANG]; } KxBarGrip;
/* pręt o promieniu r w całej dłoni; fwd: ile za nasadą palców leży, tilt: skos ku czubkom palców [rad] (latarka, pałka: ok. 0,5; w poprzek: 0) */
void kxsk_bar(const KxHandRig *g, float r, float fwd, float tilt, KxBarGrip *o);
/* gotowe pozy palców: rozluźniona, otwarta (sięga po coś), płaska (oparta), pięść, szczypce (kartka, papieros), kołyska (coś leży na dłoni) */
extern const float KXSK_RELAX[KXSK_ANG], KXSK_OPEN[KXSK_ANG], KXSK_FLAT[KXSK_ANG], KXSK_FIST[KXSK_ANG], KXSK_PINCH[KXSK_ANG], KXSK_CRADLE[KXSK_ANG];
void kxsk_mix(float *a, const float *to, float w);                    /* a := mieszanka kątów; każda mieszanka pozostaje w zakresie ruchu */
void kxsk_follow(float *cur, const float *to, float dt, float rate);  /* palce dochodzą do pozy w czasie: chwyt i puszczenie nigdy nie przeskakują */

/* ---------------------------------------------------------------- ręka całej postaci (macierze kości: spoczynek -> poza, w układzie modelu) */
typedef struct { int chest, arm, fore, hand, neck; } KxArmBones; /* neck: nasada szyi, z niej silnik zna miejsce obojczyka; 0 = bark przykręcony do klatki */

/* Bark. Obojczyk z łopatką idzie za ręką (unosi się do 28 stopni, wysuwa do przodu i cofa), więc staw barkowy zmienia miejsce, a ręka sięga dalej, jak u człowieka.
 * Kolejność w klatce gry: poza z animacji -> kxsk_shoulder_fk -> ewentualne kxsk_arm* -> przed skórą kxsk_arm_plane i kxsk_shoulder_skin. */
V3 kxsk_shoulder(const M4 *bones, const V3 *piv, KxArmBones b, V3 dir);            /* gdzie w modelu jest staw barkowy, gdy ramię wskazuje dir */
float kxsk_arm_reach(V3 u, int left);                                              /* zakres ruchu: największe uniesienie ramienia od zwisu w kierunku u (układ klatki) [rad] */
void kxsk_shoulder_fk(M4 *bones, const V3 *piv, KxArmBones b);                     /* poza z animacji: bark na swoje miejsce; zgięta ręka trzyma dłoń tam, gdzie była */
/* ramię obrócone wokół własnej osi tak, że łokieć zgina się w swoim zawiasie, a nie w bok; skręt dłoni robi przedramię. Położenie łokcia i dłoni bez zmian */
void kxsk_arm_plane(M4 *bones, const V3 *piv, KxArmBones b);
/* Kości skóry barku: obojczyk i wachlarz pięciu kości (ćwierć, pół i trzy czwarte ruchu, nasada ramienia, środek ramienia). Skóra przechodzi przez nie po kolei,
 * więc zgina się na całym barku zamiast w jednym punkcie, a skręt rozkłada się od barku po łokieć. */
#define KXSK_FAN 5
void kxsk_shoulder_skin(const M4 *bones, const V3 *piv, KxArmBones b, M4 *clav, M4 *fan);
/* wagi wierzchołka p (klatka, obojczyk, ramię) -> wagi kości: out[0] klatka, [1] obojczyk, [2..6] wachlarz, [7] ramię; suma bez zmian */
int kxsk_shoulder_weights(const V3 *piv, KxArmBones b, V3 p, float chest, float clav, float arm, float *out);
/* Dłoń ma się znaleźć w `hand` (macierz kości dłoni); point = trzymane miejsce w modelu. Łokieć sam szuka położenia, w którym nadgarstek nie jest
 * wygięty, a gdy to nie wystarcza, dłoń obraca się wokół trzymanego miejsca. Skręt nadgarstka przejmuje przedramię, a nadmiar ramię. g i left jak wyżej. */
void kxsk_arm(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, const M4 *hand, V3 point, V3 pole);
/* to samo, gdy dłoń trzyma pręt: może się wokół niego przetoczyć (do `roll` radianów w każdą stronę), żeby nadgarstek był prosto.
 * p, y: punkt i kierunek pręta (ku kciukowi) w modelu; w < 1: dłoń dopiero do niego jedzie z bieżącej pozy */
void kxsk_arm_bar(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, V3 p, V3 y, const KxBarGrip *grip, float roll, V3 pole, float w);
/* dłoń płasko oparta: p = punkt pod wnętrzem dłoni, n = dokąd wnętrze patrzy (w głąb przedmiotu), f = dokąd wskazują palce; w jak wyżej */
void kxsk_arm_palm(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left, V3 p, V3 n, V3 f, V3 pole, float w);
/* sam nadgarstek w zakresie: poprawia bones[hand] względem przedramienia */
void kxsk_wrist_fix(M4 *bones, const V3 *piv, KxArmBones b, const KxHandRig *g, int left);
/* półobrót między kością rodzica a dziecka wokół stawu: skóra na zgięciu układa się po łuku */
M4 kxsk_half(const M4 *parent, const M4 *child, V3 piv);
/* skręt przedramienia: mid = w połowie, end = przy nadgarstku (tam skóra obraca się już razem z dłonią, tylko się nie zgina) */
void kxsk_twist(const M4 *fore, const M4 *hand, V3 elbow, V3 wrist, M4 *mid, M4 *end);
/* 15 kości palców i 15 półobrotów, hand = macierz dłoni; left = odbicie w x */
void kxsk_fingers(const KxHandRig *g, const KxHandPose *h, const M4 *hand, int left, M4 *out30);
void kxsk_quat(const M4 *m, float *q); /* sam obrót macierzy bez skali */
#ifdef __cplusplus
}
#endif
#endif
