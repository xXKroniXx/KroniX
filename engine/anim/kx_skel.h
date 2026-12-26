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
typedef struct { int chest, arm, fore, hand; } KxArmBones;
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
