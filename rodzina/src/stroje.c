/* Stroje bohatera: od koszuli roboczej po smoking. Strój zmienia wygląd postaci i rękawy w widoku z oczu, a ludzie patrzą na niego jak na człowieka z danej klasy. */
#include "engine.h"
#include "assets.h"

typedef struct { const char *nazwa, *opis; short cena; u8 kl, gdzie; HumanStroj s; } Stroj; /* gdzie: 1 krawiec, 2 konfekcja, 4 najlepszy dom mody, 8 używane */
#define C(h) (0xFF000000u | 0x##h)
static const Stroj ST[] = {
  {"Koszula robocza i kaszkiet", "Dla kogoś, kto zaczyna od zera.", 6, 0, 2 | 8, {"m1_shirt_", TOP_SHIRT, C(8A7E62), C(5A4A38), C(4A4038), C(8A7E62), C(5A4A38), C(3A2218), C(5E584E), C(3C362E), 'c', 5, 0.7f, 0.35f}},
  {"Kamizelka i podwinięte rękawy", "Porządnie, choć bez marynarki.", 16, 1, 2 | 8, {"m1_vest_sleevesrolled_tiedFalse", TOP_VEST, C(3A342E), C(2A2420), C(4A4038), C(E4DED0), C(5A2A2A), C(3A2218), C(4A3E34), C(2E2620), 'c', 3, 0.45f, 0.15f}},
  {"Używany garnitur", "Brązowy, po kimś wyższym. Łokcie jeszcze trzymają.", 28, 2, 2 | 8, {"m1_suit_", TOP_SUIT, C(5E4A38), C(46382A), C(5E4A38), C(E4DCCC), C(4A5A3A), C(3A2218), C(5A4636), C(2E2218), 'f', 3, 0.55f, 0.05f}},
  {"Prochowiec z paskiem", "Na deszcz i na kłopoty.", 48, 2, 1 | 2, {"m1_coat_beltedTrue", TOP_COAT, C(9A8458), C(7A6844), C(3A3A44), C(F0EEE8), C(24345A), C(1C1A22), C(55504A), C(2A2622), 'f', 1}},
  {"Granatowy garnitur z kamizelką", "Dobra wełna, dobry krój. Tak wchodzi się do banku.", 90, 3, 1, {"m1_suit_threeTrue", TOP_SUIT, C(2C3244), C(1E2230), C(2C3244), C(EEEAE0), C(7A1E28), C(1C1A22), C(3A3430), C(161210), 'f', 1}},
  {"Dwurzędowy w prążek", "Szary, włoski krój. Ludzie ustępują miejsca.", 130, 3, 1 | 4, {"m1_suit_dblTrue", TOP_SUIT, C(3A3A42), C(26262C), C(3A3A42), C(F2F0EA), C(6A1A24), C(1C1A22), C(2E2E34), C(121014), 'f', 2}},
  {"Płaszcz z wielbłądziej wełny", "Miękki, ciepły i widać z daleka, że drogi.", 190, 4, 4, {"m1_coat_", TOP_COAT, C(A8865A), C(866A46), C(3A3A42), C(F2F0EA), C(5A1E2A), C(1C1A22), C(4A3628), C(1E1610), 'f', 1}},
  {"Czarny smoking", "Do opery, do kasyna i na własny jubileusz.", 260, 4, 4, {"m1_suit_threeTrue", TOP_SUIT, C(16161C), C(0C0C10), C(16161C), C(F6F4F0), C(0E0E12), C(100E12), C(16161A), C(08080A), 'f', 0}},
};
#undef C
#define NST ((int)(sizeof ST / sizeof ST[0]))
static int teraz = -2;

static int *var(const char *n) { int v = var_find(n, 1); static int zero; return v >= 0 ? &H.vars[v] : &zero; }
int stroj_klasa(void) { int k = *var("STROJ") - 1; return k >= 0 && k < NST ? ST[k].kl : 3; }
int stroj_ile(void) { return NST; }
const char *stroj_nazwa(int k) { return k >= 0 && k < NST ? ST[k].nazwa : ""; }
int stroj_mam(int k) { return *var("STROJE_MAM") >> k & 1; }
void stroj_daj(int k) { if (k < 0 || k >= NST) return; *var("STROJE_MAM") |= 1 << k; }
void stroj_zaloz(int k) { if (k < 0 || k >= NST) return; stroj_daj(k); *var("STROJ") = k + 1; }
void stroj_update(void) { /* wygląd nadąża za zmienną (wczytanie zapisu, skrypt, sklep) */
  int k = *var("STROJ") - 1; if (k == teraz || !g_render) return; if (k < 0 && teraz == -2) { teraz = -1; return; } teraz = k; const HumanStroj *st = k >= 0 && k < NST ? &ST[k].s : NULL; human_dress(human_find("vincenzo"), st); weapons_dress();
}
/* wybór ze sklepu albo z szafy */
static int lista[ASK_MAX], nl, sklep;
static void wybor_cb(int i) {
  if (i < 0 || i >= nl) return; const int k = CLAMP(lista[i], 0, NST - 1), ma = stroj_mam(k); if (!ma) { if (H.gold < ST[k].cena) return; H.gold -= ST[k].cena; sfx_play(SFX_CHEST); } else sfx_play(SFX_SLIDE); g_fade = 255; g_autofade = 1; stroj_zaloz(k); char b[120]; snprintf(b, sizeof b, ma ? "%s" : "Kupione: %s", ST[k].nazwa); ui_toast(b);
  if (!ma) { if (law_stars() && law_stars() <= (ST[k].cena >= 28 ? 4 : 2)) { law_clear(); wyrok_evaded(); ui_toast("W lustrze stoi ktoś inny. Policja straciła trop"); } autosave_request(); }
}
static void pokaz(const char *kto, const char *co, int gdzie) {
  static char t[ASK_MAX][96]; const char *o[ASK_MAX]; unsigned on = 0; nl = 0; sklep = gdzie; int mam = *var("STROJ") - 1;
  for (int k = 0; k < NST && nl < ASK_MAX - 1; k++) { int ma = stroj_mam(k); if (gdzie ? !(ST[k].gdzie & gdzie) : !ma) continue; if (ma) snprintf(t[nl], sizeof t[nl], "%s%s", ST[k].nazwa, k == mam ? " (na sobie)" : gdzie ? " (masz)" : ""); else snprintf(t[nl], sizeof t[nl], "%s ($%d)", ST[k].nazwa, ST[k].cena); if (k != mam && (ma || H.gold >= ST[k].cena)) on |= 1u << nl; o[nl] = t[nl]; lista[nl++] = k; }
  o[nl] = gdzie ? "Tylko oglądam" : "Zostaję w tym"; on |= 1u << nl; script_ask(kto, -1, co, o, on, nl + 1, wybor_cb);
}
void stroj_szafa(void) { pokaz("Szafa", nl >= 0 ? "Co dziś wkładasz?" : "", 0); }
void stroj_sklep(const char *kto, const char *co, int gdzie) { pokaz(kto, co, gdzie); }
