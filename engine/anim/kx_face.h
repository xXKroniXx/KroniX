/* KroniX Engine: żywa twarz. Moduł zamienia stan postaci (nastrój, mowa, to, na co patrzy) w liczby dla mięśni twarzy: składowe mimiki (KXF_*),
 * powieki, żuchwę, kierunek gałek ocznych i rumieniec. Nie zna siatek ani kości: gra podaje wynik do r_face (składowe liczy karta graficzna)
 * i obraca swoje kości powiek, żuchwy i oczu. Stan mieści się w KxFace (jeden na postać), nic nie jest przydzielane w trakcie gry. */
#ifndef KX_FACE_H
#define KX_FACE_H
#ifdef __cplusplus
extern "C" {
#endif

/* składowe mimiki: w tej kolejności gra dostarcza różnice położeń wierzchołków (r_face_shapes) */
enum {
  KXF_WINK,      /* domknięcie powieki (osobno lewe i prawe oko) */
  KXF_WIDE,      /* szeroko otwarte oczy */
  KXF_SQUINT,    /* zmrużenie */
  KXF_BROW_DOWN, /* brwi ściągnięte w dół i do środka */
  KXF_BROW_OUT,  /* zewnętrzne końce brwi w górę */
  KXF_BROW_IN,   /* wewnętrzne końce brwi w górę (smutek, strach) */
  KXF_BROW_UP,   /* całe brwi w górę */
  KXF_PRESS,     /* zaciśnięte wargi */
  KXF_SMILE,     /* kąciki ust w górę */
  KXF_FROWN,     /* kąciki w dół */
  KXF_SNARL,     /* górna warga w górę */
  KXF_PART,      /* wargi lekko rozchylone */
  KXF_PUCKER,    /* dzióbek (u, ł) */
  KXF_ROUND,     /* okrągłe usta (o) */
  KXF_STRETCH,   /* usta rozciągnięte na boki (i, e) */
  KXF_LAUGH,     /* szeroki uśmiech z zębami */
  KXF_GRIMACE,   /* odsłonięte dolne zęby: wysiłek, ból */
  KXF_NOSE,      /* zmarszczony nos */
  KXF_FLARE,     /* rozdęte nozdrza */
  KXF_NECK,      /* napięta szyja */
  KXF_SCREAM,    /* szeroko otwarte usta */
  KXF_CH
};
enum { KXF_NEUTRAL, KXF_HAPPY, KXF_LAUGHING, KXF_ANGRY, KXF_SAD, KXF_FEAR, KXF_PAIN, KXF_SURPRISE, KXF_DISGUST, KXF_DOUBT, KXF_SMUG, KXF_TIRED, KXF_EFFORT, KXF_DRUNK, KXF_ASLEEP, KXF_DEAD, KXF_MOODS };

typedef struct {
  float w[KXF_CH], asym;      /* bieżące wagi i nierówność stron (-1 = tylko prawa, 1 = tylko lewa) */
  float lid, jaw, flush;      /* powieka 0 otwarta..1 zamknięta, żuchwa 0..1, rumieniec -1 blady..1 czerwony */
  float gy, gp, ty, tp;       /* spojrzenie teraz i cel [rad]: w prawo, w górę (względem głowy) */
  float tGaze, tBlink, blink; /* odliczanie do skoku oczu i mrugnięcia, faza mrugnięcia */
  float kick, stress;         /* krótki grymas (kxf_flinch), akcent w mowie */
  unsigned rng; short kickMood, live;
} KxFace;

typedef struct {
  int mood; float amount;       /* nastrój KXF_* i jego siła 0..1 (0 = pełna) */
  float talk;                   /* 0..1 głośność mowy; 0 = milczy */
  const char *say; float at;    /* wypowiadany tekst UTF-8 i miejsce w nim [znaki]; NULL = zmyślone sylaby */
  int look; float yaw, pitch;   /* cel wzroku względem głowy [rad]: w prawo, w górę */
  unsigned seed; float now, dt;
} KxFaceIn;

typedef struct {
  int n; struct { float ch, l, r, pad; } w[KXF_CH]; /* niezerowe składowe z wagą lewej i prawej strony twarzy (gotowe dla r_face) */
  float lid[2], jaw;            /* powieki (lewa, prawa) i żuchwa 0..1 */
  float yaw[2], pitch;          /* gałki oczne [rad] */
  float flush;                  /* -1 blady..1 czerwony */
  float wrinkle[4];             /* zmarszczki: czoło, między brwiami, kąciki oczu, wokół ust */
} KxFaceOut;

void kxf_step(KxFace *f, const KxFaceIn *in, KxFaceOut *o);
void kxf_flinch(KxFace *f, int mood, float strength); /* krótki grymas ponad nastrój: cios, huk, zaskoczenie */
int kxf_mood(const char *name);                       /* "radosc", "zlosc", "happy"...; -1 = nieznany */
int kxf_mood_of_text(const char *text, float *amount); /* domysł z interpunkcji i słów: "!", "?", "ha ha", "..." */

#ifdef __cplusplus
}
#endif
#endif
