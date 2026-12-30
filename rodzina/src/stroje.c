/* Szafa bohatera: każda część ubrania to osobna rzecz (koszula, krawat, kamizelka, marynarka, płaszcz...), kupowana i zakładana osobno.
 * Części składa kx_wear, więc każda koszula mieści się pod każdą marynarką. Przymierzalnia pokazuje zmiany od razu na postaci, w miejscu, w którym stoi.
 * Stan trzymają zmienne zapisu: UB_<miejsce> (rzecz + 1), UB_STYL (guziki i rękawy) i UB_MAM0..3 (co wisi w szafie). */
#include "engine.h"
#include "lokale.h"
#include "assets.h"
#include "kx_ui.h"
#include "kx_ray.h"

enum { UM_GLOWA, UM_KOSZULA, UM_SZYJA, UM_KAMIZELKA, UM_MARYNARKA, UM_PLASZCZ, UM_SPODNIE, UM_PAS, UM_BUTY, UM_DODATEK, UM_N };
enum { US_KOLNIERZ = 1, US_REKAWY = 2, US_MARYNARKA = 4 };
#define NROW (UM_N + 3)
typedef struct { const char *nazwa, *opis, *cz; u8 m, kl, gdzie, wz; short cena; uint32_t c, c2; float wear; } Ubr; /* gdzie: 1 krawiec, 2 konfekcja, 4 najlepszy dom mody, 8 robocze i używane; wz: 1 gładka wełna, 2 prążek, 3 jodełka, 4 tweed, 5 len, 6 drelich */
#define C(h) (0xFF000000u | 0x##h)
static const Ubr U[] = { /* kolejność zapisana w stanie gry: nowe rzeczy tylko na końcu */
  {"Szara koszula robocza", "Gruba bawełna. Smar schodzi, dziury się ceruje.", "kosz", UM_KOSZULA, 0, 8 | 2, 5, 2, C(8A8272), 0, 0.5f},
  {"Niebieska koszula robocza", "Taką noszą na przystani i w warsztatach.", "kosz", UM_KOSZULA, 0, 8 | 2, 5, 2, C(5C7088), 0, 0.4f},
  {"Koszula w kolorze rdzy", "Ciepła, na chłodne poranki.", "kosz", UM_KOSZULA, 1, 8 | 2, 5, 3, C(8E5636), 0, 0.2f},
  {"Biała koszula", "Świeżo wykrochmalona. Pasuje do wszystkiego.", "kosz", UM_KOSZULA, 2, 1 | 2, 5, 4, C(F0EEE8), 0, 0},
  {"Kremowa koszula", "Miękki kołnierzyk, perłowe guziki.", "kosz", UM_KOSZULA, 2, 1 | 2, 5, 4, C(E8DEC4), 0, 0},
  {"Błękitna koszula", "Dobra do granatu i szarości.", "kosz", UM_KOSZULA, 2, 1 | 2, 5, 5, C(BCCBDE), 0, 0},
  {"Bordowa koszula", "Kto ją wkłada, ten chce, żeby go zapamiętano.", "kosz", UM_KOSZULA, 3, 1 | 4, 5, 9, C(5C1E2A), 0, 0},
  {"Czarna koszula", "Na noce, po których się nie rozmawia.", "kosz", UM_KOSZULA, 3, 1 | 4, 5, 9, C(1E1C20), 0, 0},
  {"Jedwabna koszula", "Szyta na miarę. Prawie jej nie czuć.", "kosz", UM_KOSZULA, 4, 4, 5, 22, C(F6F3EA), 0, 0},
  {"Szary golf", "Gruby splot, nie wpuszcza wiatru znad jeziora.", "golf", UM_KOSZULA, 1, 8 | 2, 5, 5, C(6A6C70), 0, 0.1f},
  {"Granatowy golf", "Marynarski, z porządnej wełny.", "golf", UM_KOSZULA, 1, 2, 5, 6, C(26304A), 0, 0},
  {"Czarny golf", "Prosty i cichy.", "golf", UM_KOSZULA, 2, 2 | 4, 5, 8, C(1C1B1F), 0, 0},
  {"Granatowy krawat", "Klasyka do biura i do banku.", "krawat", UM_SZYJA, 2, 1 | 2, 0, 2, C(24345A), 0, 0},
  {"Bordowy krawat", "Jedwab w drobny wzór.", "krawat", UM_SZYJA, 2, 1 | 2, 0, 2, C(7A1E28), 0, 0},
  {"Zielony krawat", "Butelkowa zieleń, trochę po dziadku.", "krawat", UM_SZYJA, 2, 2 | 8, 0, 1, C(3E5236), 0, 0.2f},
  {"Złoty jedwabny krawat", "Widać go z drugiego końca sali.", "krawat", UM_SZYJA, 4, 1 | 4, 0, 9, C(A8843C), 0, 0},
  {"Czarna muszka", "Do smokingu. Wiązana, nie na gumkę.", "muszka", UM_SZYJA, 3, 1 | 4, 0, 3, C(121114), 0, 0},
  {"Czerwona chustka", "Chroni kark przed słońcem i smarem.", "chustka", UM_SZYJA, 0, 8 | 2, 0, 1, C(8E2A26), 0, 0.2f},
  {"Wełniany szalik", "Pod płaszcz, kiedy wieje od jeziora.", "szalik", UM_SZYJA, 1, 8 | 2, 0, 2, C(5E564A), 0, 0.1f},
  {"Biały jedwabny szal", "Pod wieczorowy płaszcz.", "szalik", UM_SZYJA, 4, 4, 0, 12, C(E8E4DA), 0, 0},
  {"Szara kamizelka", "Porządna, nawet bez marynarki.", "kam", UM_KAMIZELKA, 1, 8 | 2, 1, 5, C(4A4844), 0, 0.2f},
  {"Czarna kamizelka", "Dla barmana, krupiera i kogoś, kto nie chce się wyróżniać.", "kam", UM_KAMIZELKA, 2, 1 | 2, 1, 6, C(1E1C20), 0, 0},
  {"Granatowa kamizelka", "Od garnituru, z tej samej beli.", "kam", UM_KAMIZELKA, 3, 1, 1, 14, C(2C3244), 0, 0},
  {"Brązowa kamizelka", "Tweed. Drapie tylko na początku.", "kam", UM_KAMIZELKA, 2, 1 | 2, 4, 7, C(5C4634), 0, 0},
  {"Popielata kamizelka", "Jasna wełna na większe okazje.", "kam", UM_KAMIZELKA, 3, 1 | 4, 1, 14, C(8A8A8C), 0, 0},
  {"Używana brązowa marynarka", "Po kimś wyższym. Łokcie jeszcze trzymają.", "mar", UM_MARYNARKA, 1, 8, 1, 9, C(5E4A38), 0, 0.55f},
  {"Szara marynarka", "Zwykła, biurowa, dobrze leży.", "mar", UM_MARYNARKA, 2, 2, 1, 16, C(54545A), 0, 0},
  {"Marynarka w jodełkę", "Na jesień i na spacery nad rzeką.", "mar", UM_MARYNARKA, 2, 1 | 2, 3, 19, C(5A5044), 0, 0},
  {"Granatowa marynarka", "Dobra wełna, dobry krój. Tak wchodzi się do banku.", "mar", UM_MARYNARKA, 3, 1, 1, 34, C(2C3244), 0, 0},
  {"Czarna marynarka", "Na pogrzeby, chrzciny i na wszystko pomiędzy.", "mar", UM_MARYNARKA, 3, 1, 1, 32, C(1C1B20), 0, 0},
  {"Kremowa lniana marynarka", "Na lato, które kiedyś w końcu przyjdzie.", "mar", UM_MARYNARKA, 3, 4, 5, 38, C(D8CCB0), 0, 0},
  {"Dwurzędowa w prążek", "Szara, włoski krój. Ludzie ustępują miejsca.", "mar2", UM_MARYNARKA, 3, 1 | 4, 2, 52, C(3A3A42), 0, 0},
  {"Dwurzędowa granatowa", "Szerokie klapy i sześć guzików.", "mar2", UM_MARYNARKA, 4, 1 | 4, 1, 60, C(222A40), 0, 0},
  {"Marynarka od smokingu", "Do opery, do kasyna i na własny jubileusz.", "mar", UM_MARYNARKA, 4, 4, 1, 110, C(141418), 0, 0},
  {"Prochowiec z paskiem", "Na deszcz i na kłopoty.", "plaszczp", UM_PLASZCZ, 2, 1 | 2, 1, 26, C(9A8458), 0, 0},
  {"Czarny płaszcz", "Ciężka wełna do kolan.", "plaszcz", UM_PLASZCZ, 3, 1 | 2, 1, 44, C(1E1D22), 0, 0},
  {"Płaszcz z wielbłądziej wełny", "Miękki, ciepły i widać z daleka, że drogi.", "plaszcz", UM_PLASZCZ, 4, 4, 1, 120, C(A8865A), 0, 0},
  {"Szary płaszcz w jodełkę", "Jak z witryny na State Street.", "plaszcz", UM_PLASZCZ, 3, 1 | 4, 3, 58, C(5C5A5A), 0, 0},
  {"Marynarska bosmanka", "Krótka, gruba, z postawionym kołnierzem.", "bosmanka", UM_PLASZCZ, 1, 8 | 2, 1, 12, C(232A3C), 0, 0.2f},
  {"Spodnie robocze", "Drelich, dwie głębokie kieszenie.", "", UM_SPODNIE, 0, 8 | 2, 1, 2, C(4A4038), 0, 0.6f},
  {"Spodnie drelichowe", "Niebieskie, sztywne, nie do zdarcia.", "", UM_SPODNIE, 0, 8 | 2, 6, 3, C(3A4A66), 0, 0.4f},
  {"Ogrodniczki", "Dla mechanika. Na piersi mieści się klucz i kanapka.", "ogr", UM_SPODNIE, 0, 8, 6, 4, C(3E4E6A), 0, 0.5f},
  {"Brązowe spodnie", "Od niejednego garnituru.", "", UM_SPODNIE, 1, 8 | 2, 1, 5, C(5E4A38), 0, 0.2f},
  {"Szare flanelowe spodnie", "Miękkie, z ostrym kantem.", "", UM_SPODNIE, 2, 1 | 2, 1, 8, C(5A5A60), 0, 0},
  {"Granatowe spodnie", "Do granatowej marynarki albo do niczego.", "", UM_SPODNIE, 3, 1, 1, 14, C(2C3244), 0, 0},
  {"Czarne spodnie", "Do smokingu i do czarnej marynarki.", "", UM_SPODNIE, 3, 1 | 4, 1, 14, C(1A191E), 0, 0},
  {"Spodnie w prążek", "Dolna połowa włoskiego garnituru.", "", UM_SPODNIE, 3, 1 | 4, 2, 20, C(3A3A42), 0, 0},
  {"Kremowe lniane spodnie", "Na pokład jachtu. Własnego albo cudzego.", "", UM_SPODNIE, 3, 4, 5, 18, C(D2C6AA), 0, 0},
  {"Czarne szelki", "Trzymają lepiej niż niejedna obietnica.", "szelki", UM_PAS, 0, 8 | 2 | 1, 0, 1, C(1E1A18), 0, 0},
  {"Bordowe szelki", "Skórzane końcówki, mosiężne klamry.", "szelki", UM_PAS, 2, 1 | 2, 0, 3, C(5E1F26), 0, 0},
  {"Skórzany pasek", "Z mosiężną klamrą.", "pas", UM_PAS, 1, 8 | 2 | 1, 0, 2, C(2A1C14), 0, 0},
  {"Robocze buty", "Grube podeszwy, blacha na czubku.", "", UM_BUTY, 0, 8 | 2, 0, 3, C(4A3222), 0, 0.6f},
  {"Czarne półbuty", "Wypastowane tak, że widać w nich sufit.", "", UM_BUTY, 2, 1 | 2, 0, 6, C(1C1A1E), 0, 0},
  {"Brązowe półbuty", "Miękka skóra, szyte ręcznie.", "", UM_BUTY, 3, 1 | 2, 0, 9, C(5A331E), 0, 0},
  {"Lakierki", "Do tańca i do żyrandoli.", "", UM_BUTY, 4, 4, 0, 18, C(0E0D10), 0, 0},
  {"Szary kaszkiet", "Nosi go pół miasta, więc nikt cię nie zapamięta.", "c", UM_GLOWA, 0, 8 | 2, 1, 1, C(5E584E), C(3C362E), 0.3f},
  {"Brązowy kaszkiet w jodełkę", "Porządny, z podszewką.", "c", UM_GLOWA, 1, 8 | 2, 3, 2, C(5A4634), C(3A2C20), 0},
  {"Szary kapelusz", "Fedora z czarną wstążką.", "f", UM_GLOWA, 2, 1 | 2, 1, 7, C(6A6868), C(1C1A1E), 0},
  {"Brązowy kapelusz", "Filc z zajęczej sierści.", "f", UM_GLOWA, 2, 1 | 2 | 8, 1, 6, C(4A3A2E), C(241A14), 0.1f},
  {"Czarny kapelusz", "Rondo rzuca akurat tyle cienia, ile trzeba.", "f", UM_GLOWA, 3, 1 | 2 | 4, 1, 11, C(17161A), C(08080A), 0},
  {"Kremowy kapelusz", "Do lnu i dobrego humoru.", "f", UM_GLOWA, 4, 4 | 2, 5, 15, C(DACDB0), C(3A2A20), 0},
  {"Biała poszetka", "Rożek jedwabiu w kieszonce marynarki.", "posz", UM_DODATEK, 3, 1 | 4, 0, 1, C(F2EFE8), 0, 0},
  {"Zegarek z dewizką", "Złoty łańcuszek na kamizelce. Chodzi co do minuty.", "dewizka", UM_DODATEK, 3, 1 | 4, 0, 24, C(DDB65C), 0, 0},
  {"Białe getry", "Na półbuty. Moda, która nie chce umrzeć.", "getry", UM_DODATEK, 4, 4, 0, 5, C(F2EFE8), 0, 0},
};
#undef C
#define NU ((int)(sizeof U / sizeof U[0]))
typedef struct { short m[UM_N]; int styl; } Noszone; /* rzecz + 1, 0 = nic */
static const char *const MN[UM_N] = {"Głowa", "Koszula", "Szyja", "Kamizelka", "Marynarka", "Płaszcz", "Spodnie", "Szelki, pasek", "Buty", "Dodatek"}, *const VN[UM_N] = {"UB_GLOWA", "UB_KOSZULA", "UB_SZYJA", "UB_KAMIZELKA", "UB_MARYNARKA", "UB_PLASZCZ", "UB_SPODNIE", "UB_PAS", "UB_BUTY", "UB_DODATEK"};

static int *var(const char *n) { /* szafa zagląda tu co klatkę, więc pamięta, gdzie leży każda zmienna */
  static struct { const char *n; int v; } P[24]; static int np, zero; int k = 0; while (k < np && P[k].n != n) k++;
  if (k == np) { if (np == 24) return &zero; P[np].n = n; P[np++].v = -1; }
  if (P[k].v < 0 || strcmp(S.varnames[P[k].v], n)) P[k].v = var_find(n, 1); return P[k].v >= 0 ? &H.vars[P[k].v] : &zero;
}
static int *mamv(int k) { static const char *const N[4] = {"UB_MAM0", "UB_MAM1", "UB_MAM2", "UB_MAM3"}; return var(N[k / 24 & 3]); }
static int mam(int k) { return *mamv(k) >> (k % 24) & 1; }
static void daj(int k) { *mamv(k) |= 1 << (k % 24); }
static int znajdz(const char *n) { for (int i = 0; i < NU; i++) if (!strcmp(U[i].nazwa, n)) return i; return -1; }
static const Ubr *co(const Noszone *n, int m) { return n->m[m] > 0 && n->m[m] <= NU ? &U[n->m[m] - 1] : NULL; }
static int jest(const Ubr *u, const char *cz) { return u && !strcmp(u->cz, cz); }
static void czytaj(Noszone *n) { for (int i = 0; i < UM_N; i++) { int v = *var(VN[i]); n->m[i] = (short)(v > 0 && v <= NU && U[v - 1].m == i ? v : 0); } n->styl = *var("UB_STYL"); }
static void pisz(const Noszone *n) { for (int i = 0; i < UM_N; i++) *var(VN[i]) = n->m[i]; *var("UB_STYL") = n->styl; }

/* to, co się wyklucza, znika: golf bez krawata, podwinięte rękawy bez marynarki, poszetka tylko w kieszonce */
static void zgodne(Noszone *n) {
  const Ubr *ks = co(n, UM_KOSZULA), *sp = co(n, UM_SPODNIE), *d; int ogr = jest(sp, "ogr");
  if (ogr) n->m[UM_KAMIZELKA] = n->m[UM_MARYNARKA] = n->m[UM_PLASZCZ] = n->m[UM_PAS] = 0;
  if (jest(ks, "golf")) { n->styl &= ~(US_KOLNIERZ | US_REKAWY); n->m[UM_SZYJA] = 0; }
  if (n->m[UM_MARYNARKA] || n->m[UM_PLASZCZ]) n->styl &= ~US_REKAWY;
  if (!jest(co(n, UM_MARYNARKA), "mar") || n->m[UM_PLASZCZ]) n->styl &= ~US_MARYNARKA;
  if (n->styl & US_KOLNIERZ || (jest(co(n, UM_SZYJA), "szalik") && !n->m[UM_PLASZCZ])) n->m[UM_SZYJA] = 0;
  d = co(n, UM_DODATEK);
  if ((jest(d, "posz") && (!n->m[UM_MARYNARKA] || n->m[UM_PLASZCZ] || n->styl & US_MARYNARKA)) || (jest(d, "dewizka") && (!n->m[UM_KAMIZELKA] || n->m[UM_MARYNARKA] || n->m[UM_PLASZCZ])) || (jest(d, "getry") && ogr)) n->m[UM_DODATEK] = 0;
}
/* czemu tej rzeczy nie da się teraz włożyć; NULL = można */
static const char *przeszkoda(const Noszone *n, const Ubr *u) {
  if (jest(co(n, UM_SPODNIE), "ogr") && (u->m == UM_KAMIZELKA || u->m == UM_MARYNARKA || u->m == UM_PLASZCZ || u->m == UM_PAS)) return "Nie na ogrodniczki";
  if (u->m == UM_SZYJA && jest(co(n, UM_KOSZULA), "golf")) return "Golf nie potrzebuje niczego pod szyją";
  if (jest(u, "szalik") && !n->m[UM_PLASZCZ]) return "Szalik nosi się do płaszcza";
  if (jest(u, "posz") && (!n->m[UM_MARYNARKA] || n->m[UM_PLASZCZ])) return "Potrzebna kieszonka marynarki";
  if (jest(u, "dewizka") && (!n->m[UM_KAMIZELKA] || n->m[UM_MARYNARKA] || n->m[UM_PLASZCZ])) return "Łańcuszek widać tylko na samej kamizelce";
  return NULL;
}
static void wloz(Noszone *n, int m, int rzecz) { /* rzecz + 1 albo 0; ostatni wybór ma pierwszeństwo przed guzikami */
  n->m[m] = (short)rzecz; if (rzecz && m == UM_SZYJA) n->styl &= ~US_KOLNIERZ; if (rzecz && jest(&U[rzecz - 1], "posz")) n->styl &= ~US_MARYNARKA; zgodne(n);
}
static void przepis(const Noszone *n, HumanStroj *s, char key[64]) {
  const Ubr *q[UM_N]; for (int i = 0; i < UM_N; i++) q[i] = co(n, i); const Ubr *mr = q[UM_MARYNARKA], *pl = q[UM_PLASZCZ], *km = q[UM_KAMIZELKA], *ks = q[UM_KOSZULA], *sp = q[UM_SPODNIE], *gl = q[UM_GLOWA];
  int st = n->styl; memset(s, 0, sizeof *s);
  snprintf(key, 64, "m1=%s", !ks || strcmp(ks->cz, "golf") ? st & US_REKAWY ? st & US_KOLNIERZ ? "koszro" : "koszr" : st & US_KOLNIERZ ? mr && !pl ? "koszn" : "koszo" : "kosz" : "golf");
#define PLUS(u) if ((u) && (u)->cz[0]) { size_t l = strlen(key); snprintf(key + l, 64 - l, "+%s", (u)->cz); }
  PLUS(q[UM_SZYJA]) PLUS(q[UM_PAS]) if (jest(sp, "ogr")) PLUS(sp) PLUS(km) if (mr) { size_t l = strlen(key); snprintf(key + l, 64 - l, "+%s", st & US_MARYNARKA ? "marr" : mr->cz); } PLUS(pl) PLUS(q[UM_DODATEK])
#undef PLUS
  uint32_t ck = ks ? ks->c : 0xFFE8E4DA, cp = sp ? sp->c : 0xFF4A4038;
  s->key = key; s->top = pl ? TOP_COAT : mr ? TOP_SUIT : km ? TOP_VEST : TOP_SHIRT; s->shirt = ck; s->pants = cp; s->topc = mr ? mr->c : pl ? cp : km ? km->c : ck; s->top2 = s->topc;
  s->coat = pl ? pl->c : 0; s->vest = km ? km->c : jest(q[UM_PAS], "szelki") ? q[UM_PAS]->c : 0; s->tie = q[UM_SZYJA] ? q[UM_SZYJA]->c : 0xFF141216; s->shoes = q[UM_BUTY] ? q[UM_BUTY]->c : 0xFF3A2218;
  s->hat = gl ? gl->cz[0] : 'n'; s->hatc = gl ? gl->c : 0xFF3A3430; s->band = gl ? gl->c2 : 0xFF161210; s->cloth = 1; s->denim = sp && sp->wz == 6;
  s->wz[0] = mr ? mr->wz : 1; s->wz[1] = km ? km->wz : 1; s->wz[2] = sp && sp->wz < 6 ? sp->wz : 1; s->wz[3] = pl ? pl->wz : 1;
  float w = 0, k = 0; for (int i = 0; i < UM_N; i++) if (q[i] && i != UM_DODATEK && i != UM_SZYJA) { w += q[i]->wear; k++; } s->wear = k > 0 ? w / k : 0; s->dirt = 0.5f * s->wear;
}
/* za kogo biorą człowieka: liczy się to, co na wierzchu, ale dziurawe spodnie i robocze buty psują najlepszy płaszcz */
static int klasa(const Noszone *n) {
  const Ubr *w = co(n, UM_PLASZCZ), *m = co(n, UM_MARYNARKA), *k = co(n, UM_KAMIZELKA), *s = co(n, UM_SPODNIE), *b = co(n, UM_BUTY), *o = w && m ? (w->kl > m->kl ? w : m) : w ? w : m; if (!n->m[UM_KOSZULA]) return 3;
  int r = o ? o->kl : k ? k->kl < 2 ? k->kl : 1 : 0; if (s && s->kl + 1 < r) r = s->kl + 1; if (b && b->kl + 1 < r) r = b->kl + 1; if (r > 2 && !n->m[UM_SZYJA] && !jest(co(n, UM_KOSZULA), "golf")) r--; return r;
}
static void stare(void);
int stroj_klasa(void) { Noszone n; stare(); czytaj(&n); return klasa(&n); }

/* ---------------------------------------------------------------- gotowe komplety (fabuła i próby) */
static const struct { const char *nazwa, *cz[UM_N]; int styl; } KP[] = {
  {"Koszula robocza i kaszkiet", {"Szara koszula robocza", "Spodnie robocze", "Czarne szelki", "Robocze buty", "Szary kaszkiet"}, US_REKAWY},
  {"Kamizelka i podwinięte rękawy", {"Kremowa koszula", "Szara kamizelka", "Spodnie robocze", "Robocze buty", "Brązowy kaszkiet w jodełkę"}, US_REKAWY | US_KOLNIERZ},
  {"Używany garnitur", {"Kremowa koszula", "Zielony krawat", "Używana brązowa marynarka", "Brązowe spodnie", "Robocze buty", "Brązowy kapelusz"}, 0},
  {"Prochowiec z paskiem", {"Biała koszula", "Granatowy krawat", "Prochowiec z paskiem", "Szare flanelowe spodnie", "Czarne półbuty", "Szary kapelusz"}, 0},
  {"Granatowy garnitur z kamizelką", {"Kremowa koszula", "Bordowy krawat", "Granatowa kamizelka", "Granatowa marynarka", "Granatowe spodnie", "Czarne półbuty", "Brązowy kapelusz", "Biała poszetka"}, 0},
  {"Dwurzędowy w prążek", {"Biała koszula", "Bordowy krawat", "Dwurzędowa w prążek", "Spodnie w prążek", "Czarne półbuty", "Szary kapelusz", "Biała poszetka"}, 0},
  {"Płaszcz z wielbłądziej wełny", {"Biała koszula", "Bordowy krawat", "Granatowa marynarka", "Płaszcz z wielbłądziej wełny", "Granatowe spodnie", "Brązowe półbuty", "Brązowy kapelusz"}, 0},
  {"Czarny smoking", {"Jedwabna koszula", "Czarna muszka", "Czarna kamizelka", "Marynarka od smokingu", "Czarne spodnie", "Lakierki", "Czarny kapelusz", "Biała poszetka"}, 0},
};
#define NKP ((int)(sizeof KP / sizeof KP[0]))
int stroj_ile(void) { return NKP; }
const char *stroj_nazwa(int k) { return k >= 0 && k < NKP ? KP[k].nazwa : ""; }
static void komplet(int k, Noszone *n) { memset(n, 0, sizeof *n); n->styl = KP[k].styl; for (int i = 0; i < UM_N && KP[k].cz[i]; i++) { int u = znajdz(KP[k].cz[i]); if (u >= 0) n->m[U[u].m] = (short)(u + 1); else fprintf(stderr, "brak ubrania %s\n", KP[k].cz[i]); } zgodne(n); }
int stroj_mam(int k) { if (k < 0 || k >= NKP) return 0; Noszone n; komplet(k, &n); for (int i = 0; i < UM_N; i++) if (n.m[i] && !mam(n.m[i] - 1)) return 0; return 1; }
void stroj_daj(int k) { if (k < 0 || k >= NKP) return; Noszone n; komplet(k, &n); for (int i = 0; i < UM_N; i++) if (n.m[i]) daj(n.m[i] - 1); }
void stroj_zaloz(int k) { if (k < 0 || k >= NKP) return; stroj_daj(k); Noszone n; komplet(k, &n); pisz(&n); }

static Noszone teraz; static int znane; /* to, co postać ma na sobie w tej chwili */
static float wrap_pi(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static void ubierz(const Noszone *n) {
  char key[64]; HumanStroj s; int h = human_find("vincenzo");
  if (g_render) { if (n->m[UM_KOSZULA]) { przepis(n, &s, key); human_dress(h, &s); } else human_dress(h, NULL); }
  teraz = *n; znane = 1;
}
static void stare(void) { /* zapis sprzed szafy z częściami: STROJ i STROJE_MAM to całe komplety */
  int *m = var("STROJE_MAM"), *w = var("STROJ"); if (!*m && !*w) return; for (int i = 0; i < NKP; i++) if (*m >> i & 1) stroj_daj(i); if (*w > 0) stroj_zaloz(*w - 1); *m = *w = 0;
}
void stroj_update(void) { /* wygląd nadąża za zmiennymi (wczytanie zapisu, skrypt) */
  stare(); if (!g_render || g_mode == MODE_FIT) return; Noszone n; czytaj(&n); if (znane && !memcmp(&n, &teraz, sizeof n)) return; if (!znane && !n.m[UM_KOSZULA]) { teraz = n; znane = 1; return; } ubierz(&n); weapons_dress();
}

/* ---------------------------------------------------------------- przymierzalnia */
#define PX 36
#define PY 40
#define PW 452
#define RY(k) (PY + 108 + (k) * 30 + ((k) >= UM_N ? 12 : 0))
static struct {
  Noszone byl, n; int gdzie, row, t, zle, pelny; char kto[48], uwaga[96]; float x, y, z, kier, odl, wol, obrot, chce, zoom, fy, fh; HumanAnim an; int lx, ly, drag; HairState hs;
} F;
#define KAM 2.5f /* kamera stoi zawsze tak samo daleko i patrzy wąsko, więc sylwetka ma swoje proporcje; ściana albo mebel po drodze znika przed bliską płaszczyzną */
static int oferta(int k) { return mam(k) || (F.gdzie & 16 ? U[k].m == UM_GLOWA && U[k].gdzie & 7 : (U[k].gdzie & F.gdzie) != 0); } /* 16 = kapelusznik: same nakrycia głowy */
static int moze_puste(int m) { return m != UM_KOSZULA && m != UM_SPODNIE && m != UM_BUTY; }
static int do_zaplaty(void) { int s = 0; for (int i = 0; i < UM_N; i++) if (F.n.m[i] && !mam(F.n.m[i] - 1)) s += U[F.n.m[i] - 1].cena; return s; }
static float wolne(float yaw) { /* ile miejsca przed postacią w tym kierunku */
  const float D = KAM, K = g_spaceK; float best = D, dx = sinf(yaw) * K, dz = cosf(yaw) * K; /* w dawnych wnętrzach kafel jest większy niż metr: odległości w poziomie mnożą się przez K */ for (int k = 0; k < 9; k++) { KxRayHit h; float s = (k % 3 - 1) * 0.17f, y = F.y + 0.25f + 0.33f * (k / 3); V3 a = v3(F.x + dz * s, y, F.z - dx * s), b = v3(a.x + dx * D, y, a.z + dz * D); memset(&h, 0, sizeof h); h.t = 1; if (city_ray(a, b, &h) > 0) best = fminf(best, h.t * D); }
  return best;
}
static void otworz(const char *kto, int gdzie) {
  if (g_autoplay) return; Noszone n; czytaj(&n);
  if (!n.m[UM_KOSZULA]) { stroj_zaloz(4); czytaj(&n); } /* pierwszy raz: to, w czym chodził do tej pory */
  memset(&F, 0, sizeof F); F.byl = F.n = n; F.gdzie = gdzie; F.row = gdzie & 16 ? UM_GLOWA : gdzie & 8 ? UM_KOSZULA : gdzie ? UM_MARYNARKA : UM_KOSZULA; snprintf(F.kto, sizeof F.kto, "%s", kto); F.x = W.px; F.z = W.pz; F.y = world_ground_at(W.px, W.gy, W.pz);
  float bq = -9, os = 0; F.odl = KAM; F.wol = 1; int sciany = lok_os(&os); /* najchętniej prosto na ścianę: cały mur między kamerą a postacią znika równo. Za plecami ma być głębia, nie goły mur */
  for (int k = 0; k < 32; k++) { float a = (sciany ? os : 0) + k * PI_F / 16, w = wolne(a), t = wolne(a + PI_F), q = fminf(w, 1.7f) + 0.35f * fminf(t, 2.0f) - 0.06f * fabsf(wrap_pi(a - W.yaw)) + (k % 8 ? 0 : 0.45f); if (q > bq) { bq = q; F.kier = a; F.wol = fmaxf(w - 0.06f, 0.34f); } }
  F.zoom = 1; F.fy = 0.48f; F.fh = 1.12f; ubierz(&F.n); game_set_mode(MODE_FIT); sfx_play(SFX_SLIDE);
}
void stroj_szafa(void) { otworz("Szafa", 0); }
void stroj_sklep(const char *kto, const char *co_, int gdzie) { otworz(kto, gdzie); snprintf(F.uwaga, sizeof F.uwaga, "%s", co_); }
static void zmiana(void) {
  if (!memcmp(&F.n, &teraz, sizeof F.n)) return; ubierz(&F.n); sfx_play(SFX_SLIDE);
  int g = F.row == UM_GLOWA ? human_clip("hat_fix") : F.row == UM_SZYJA ? human_clip("fix_tie") : -1; if (g >= 0) human_gesture(&F.an, g, 1);
}
static void obok(int d) { /* następna rzecz w rzędzie */
  F.uwaga[0] = 0;
  if (F.row >= UM_N) { int b = 1 << (F.row - UM_N); Noszone p = F.n; p.styl ^= b; if (b == US_KOLNIERZ && p.styl & b && !jest(co(&p, UM_SZYJA), "szalik")) p.m[UM_SZYJA] = 0; zgodne(&p);
    if ((p.styl & b) == (F.n.styl & b)) { snprintf(F.uwaga, sizeof F.uwaga, b == US_REKAWY ? "Rękawy podwija się bez marynarki" : b == US_KOLNIERZ ? "Golf nie ma guzików" : "Rozpiąć można tylko jednorzędową, bez płaszcza"); F.zle = 14; sfx_play(SFX_CANCEL); return; } F.n = p; zmiana(); return; }
  int k = F.n.m[F.row]; const char *why = NULL;
  for (int i = 0; i <= NU; i++) { k += d; if (k < 0) k = NU; if (k > NU) k = 0; if (!k) { if (moze_puste(F.row)) break; continue; } if (U[k - 1].m != F.row || !oferta(k - 1)) continue; const char *w = przeszkoda(&F.n, &U[k - 1]); if (w) { why = w; continue; } break; }
  if (k == F.n.m[F.row] || (k && U[k - 1].m != F.row)) { snprintf(F.uwaga, sizeof F.uwaga, "%s", why ? why : F.gdzie ? "Tu nic więcej z tego nie mają" : "Nic więcej z tego nie masz w szafie"); F.zle = 14; sfx_play(SFX_CANCEL); return; }
  if (why && !k) snprintf(F.uwaga, sizeof F.uwaga, "%s", why);
  wloz(&F.n, F.row, k); zmiana();
}
static void zamknij(void) { weapons_dress(); g_autofade = 1; game_set_mode(MODE_WORLD); }
static void biore(void) {
  int d = do_zaplaty(), drogie = 0; if (d > H.gold) { snprintf(F.uwaga, sizeof F.uwaga, "Brakuje $%d", d - H.gold); F.zle = 20; sfx_play(SFX_CANCEL); return; }
  for (int i = 0; i < UM_N; i++) if (F.n.m[i] && !mam(F.n.m[i] - 1)) { daj(F.n.m[i] - 1); if (i == UM_MARYNARKA || i == UM_PLASZCZ) drogie = 2; else if (!drogie) drogie = 1; }
  H.gold -= d; int inny = F.n.m[UM_MARYNARKA] != F.byl.m[UM_MARYNARKA] || F.n.m[UM_PLASZCZ] != F.byl.m[UM_PLASZCZ] || F.n.m[UM_GLOWA] != F.byl.m[UM_GLOWA]; pisz(&F.n); sfx_play(d ? SFX_CHEST : SFX_OK);
  if (d) { char b[64]; snprintf(b, sizeof b, "Zapłacone: $%d", d); ui_toast(b); if (inny && law_stars() && law_stars() <= (drogie > 1 ? 4 : 2)) { law_clear(); wyrok_evaded(); ui_toast("W lustrze stoi ktoś inny. Policja straciła trop"); } autosave_request(); }
  zamknij();
}
void fit_update(void) {
  F.t++; if (F.zle > 0) F.zle--;
  if (g_autoplay || in.pressed[BTN_B] || in.pressed[BTN_TAB]) { ubierz(&F.byl); sfx_play(SFX_CANCEL); zamknij(); return; }
  if (in.rep[BTN_UP]) { F.row = (F.row + NROW - 1) % NROW; F.uwaga[0] = 0; sfx_play(SFX_BLIP); }
  if (in.rep[BTN_DOWN]) { F.row = (F.row + 1) % NROW; F.uwaga[0] = 0; sfx_play(SFX_BLIP); }
  if (in.rep[BTN_LEFT]) obok(-1);
  if (in.rep[BTN_RIGHT]) obok(1);
  if (in.pressed[BTN_JUMP]) F.chce += PI_F / 2;
  if (in.pressed[BTN_RUN]) F.pelny = !F.pelny;
  int wpan = in.mx >= PX && in.mx < PX + PW; static int bylo;
  if (wpan && (in.mx != F.lx || in.my != F.ly || in.click)) for (int k = 0; k < NROW; k++) if (in.my >= RY(k) && in.my < RY(k) + 29) {
    if (k != F.row) { F.row = k; F.uwaga[0] = 0; sfx_play(SFX_BLIP); }
    if (in.click) obok(in.mx < PX + 170 ? -1 : 1);
  }
  if (in.held[BTN_FIRE] && !wpan) { if (bylo) F.chce += (in.mx - F.lx) * 0.011f; bylo = 1; } else bylo = 0;
  if (in.wheel) F.zoom = CLAMP(F.zoom - in.wheel * 0.10f, 0.45f, 1.25f);
  F.lx = in.mx; F.ly = in.my; F.obrot += (F.chce - F.obrot) * 0.16f;
  /* kadr idzie za wybranym rzędem: głowa, tułów, nogi albo cała postać */
  static const float FY[NROW] = {0.84f, 0.64f, 0.72f, 0.61f, 0.60f, 0.48f, 0.30f, 0.52f, 0.085f, 0.58f, 0.72f, 0.56f, 0.60f}, FH[NROW] = {0.36f, 0.66f, 0.42f, 0.62f, 0.72f, 1.14f, 0.78f, 0.52f, 0.36f, 0.66f, 0.44f, 0.66f, 0.72f};
  float ty = F.pelny ? 0.455f : FY[F.row], th = F.pelny ? 1.20f : FH[F.row]; F.fy += (ty - F.fy) * 0.09f; F.fh += (th - F.fh) * 0.09f;
  if (in.pressed[BTN_A]) biore();
}
int fit_oko(V3 *oko) { if (g_mode != MODE_FIT) return 0; *oko = v3(F.x, F.y + 0.6f, F.z); return 1; } /* które pokoje rysować: liczy się postać, bo kamera bywa za ścianą */
int fit_cam(RCam *cam) {
  static int czyste = 0; if (g_mode != MODE_FIT) { if (czyste) human_clear_view(0, 0, 0, 0, 0); czyste = 0; return 0; } czyste = 1; human_clear_view(F.x, F.z, F.x + sinf(F.kier) * F.odl * g_spaceK, F.z + cosf(F.kier) * F.odl * g_spaceK, 0.50f * g_spaceK);
  float s = sinf(F.kier), c = cosf(F.kier), h = 0.62f + 0.35f * (F.fy - 0.48f), v = 2 * atanf(F.fh * 0.5f * F.zoom / F.odl);
  cam->pos = v3(F.x + s * F.odl * g_spaceK, F.y + h, F.z + c * F.odl * g_spaceK); cam->pitch = atan2f(F.fy - h, F.odl); cam->fov = v * 57.29578f; cam->yaw = F.kier + PI_F;
  cam->shx = 2 * ((PX + PW + UI_W) * 0.5f * g_uiScale + g_uiOffX) / (float)g_winW - 1; /* środek wolnego miejsca obok panelu */
  if (F.wol < F.odl - 0.05f) cam->zn = F.odl - F.wol; return 1;
}
void fit_world_draw(int shadow) {
  if (g_mode != MODE_FIT) return; HumanPose p; memset(&p, 0, sizeof p); p.anim = AN_IDLE; p.t = g_time; p.st = &F.an; p.look = 1; p.lx = F.x + sinf(F.kier) * F.odl * g_spaceK; p.lz = F.z + cosf(F.kier) * F.odl * g_spaceK; p.ly = 0.35f * (F.fy - 0.48f) - 0.23f; (void)shadow; /* ly liczy się od oczu (0,85 nad podłogą): patrzy w obiektyw */
  human_studio(1); human_draw(human_find("vincenzo"), F.x, F.y, F.z, F.kier + F.obrot, &p, 0); human_studio(0);
}
void fit_light(void) { if (g_mode != MODE_FIT) return; float s = sinf(F.kier) * g_spaceK, c = cosf(F.kier) * g_spaceK; const float o = fminf(F.wol * 0.9f, 1.2f); r_light(F.x + s * o + c * 0.45f, F.y + 1.15f, F.z + c * o - s * 0.45f, 1.45f, 1.24f, 0.98f, 3.0f); r_light(F.x - s * 0.5f - c * 0.6f, F.y + 1.25f, F.z - c * 0.5f + s * 0.6f, 0.62f, 0.56f, 0.50f, 2.2f); }
void fit_draw(void) {
  float e = kxu_out(F.t / 22.0f); char b[128], ln[3][256]; const int d = do_zaplaty(); static const char *const KL[5] = {"robotnik", "rzemieślnik", "urzędnik", "człowiek z pozycją", "ktoś ważny"};
  extern int g_hudOff; if (g_hudOff) return;
  { float x0 = -g_uiOffX / g_uiScale, y0 = -g_uiOffY / g_uiScale, h = g_winH / g_uiScale; d2_rect(x0, y0, PX + PW * 0.6f - x0, h, kxu_a(0xD8060505, e)); d2_hgrad(PX + PW * 0.6f, y0, PW * 0.75f, h, kxu_a(0xD8060505, e), 0x00060505); } /* pokój za panelem gaśnie: wzrok zostaje na postaci */
  kxu_panel(PX, PY, PW, UI_H - 2 * PY, e); ui_header(PX + 22, PY + 14, F.kto, F.gdzie ? "Płacisz za to, w czym wyjdziesz" : "Wszystko, co masz");
  for (int k = 0; k < NROW; k++) {
    float y = RY(k), s = kxu_to(kxu_id("fit-r", k), F.row == k, 0, 14), x = PX + 14 + (F.row == k && F.zle ? sinf(F.zle * 1.4f) * 4 : 0); if (s > 0.01f) kxu_select(x - 4, y, PW - 20, 28, s * e);
    if (k == UM_N) kxu_rule(PX + 22, y - 7, PW - 44, 0.5f * e);
    uint32_t cl = kxu_a(kxu_mix(UI_GREY, UI_GOLD, s), e); const char *t; int cena = -1, on = 1;
    if (k < UM_N) { const Ubr *u = co(&F.n, k); t = u ? u->nazwa : "nic"; on = u != NULL; if (u && !mam(F.n.m[k] - 1)) cena = u->cena; kxu_caps(FONT_BOLD, 11.5f, x + 8, y + 8, MN[k], 0.12f, cl);
      if (u) { d2_rrect(x + 128, y + 6, 16, 16, 3, kxu_a(0xFF0C0A0A, e)); d2_rrect(x + 129.5f, y + 7.5f, 13, 13, 2, kxu_a(u->c, e)); } }
    else { static const char *const SN[3] = {"Kołnierzyk", "Rękawy", "Marynarka"}, *const SV[3][2] = {{"zapięty", "rozpięty"}, {"opuszczone", "podwinięte"}, {"zapięta", "rozpięta"}}; int q = k - UM_N; t = SV[q][F.n.styl >> q & 1]; kxu_caps(FONT_BOLD, 11.5f, x + 8, y + 8, SN[q], 0.12f, cl); on = q == 0 ? !jest(co(&F.n, UM_KOSZULA), "golf") : q == 1 ? !F.n.m[UM_MARYNARKA] && !F.n.m[UM_PLASZCZ] : jest(co(&F.n, UM_MARYNARKA), "mar") && !F.n.m[UM_PLASZCZ]; }
    d2_text(FONT_SANS, 17, x + 152, y + 4, t, kxu_a(!on ? UI_DIM : kxu_mix(UI_CREAM, 0xFFFFE6A8, s), e));
    if (s > 0.02f) { kxu_diamond(x + 116, y + 14, 4.5f, kxu_a(UI_GOLD, s * e), 0); kxu_diamond(PX + PW - 22, y + 14, 4.5f, kxu_a(UI_GOLD, s * e), 0); }
    if (cena >= 0) { snprintf(b, sizeof b, "$%d", cena); d2_text_r(FONT_COND, 17, PX + PW - 34, y + 4, b, kxu_a(0xFFB9CF8C, e)); }
  }
  float y = RY(NROW) + 8; kxu_rule(PX + 22, y, PW - 44, 0.6f * e); y += 10; const Ubr *u = F.row < UM_N ? co(&F.n, F.row) : NULL;
  const char *op = F.uwaga[0] ? F.uwaga : u ? u->opis : ""; int nl = d2_wrap(FONT_SANS, 16, op, PW - 52, ln, 2); for (int k = 0; k < nl; k++) d2_text(FONT_SANS, 16, PX + 24, y + k * 20, ln[k], kxu_a(F.uwaga[0] && F.zle ? 0xFFE8A890 : UI_CREAM, e));
  y += 46; snprintf(b, sizeof b, "Wyglądasz jak %s", KL[CLAMP(klasa(&F.n), 0, 4)]); d2_text(FONT_SANS, 15, PX + 24, y, b, kxu_a(UI_GREY, e));
  if (F.gdzie) { snprintf(b, sizeof b, d ? "$%d z $%d" : "$%d", d ? d : H.gold, H.gold); d2_text_r(FONT_BOLD, 19, PX + PW - 22, y - 3, b, kxu_a(d > H.gold ? UI_RED : 0xFFB9CF8C, e)); }
  kxu_hints_r(UI_W - 40, UI_H - 44, 16, d ? "W||S|część|A||D|zmień|Spacja|obróć|Shift|cała postać|E|kup i załóż|Esc|zostaw" : "W||S|część|A||D|zmień|Spacja|obróć|Shift|cała postać|E|załóż|Esc|zostaw", e);
}
/* `debug przymierz [gdzie]`, `debug komplet NR`, `debug wloz NAZWA`: próby bez sklepu */
void fit_debug(const char *a, int v) {
  if (!strcmp(a, "otworz")) otworz(v ? "Przymierzalnia" : "Szafa", v); else if (!strcmp(a, "komplet")) { stroj_zaloz(v); if (g_mode == MODE_FIT) { czytaj(&F.n); F.byl = F.n; ubierz(&F.n); } }
  else if (!strcmp(a, "rzad")) F.row = CLAMP(v, 0, NROW - 1); else if (!strcmp(a, "obrot")) F.chce = F.obrot = v * PI_F / 180; else if (!strcmp(a, "wszystko")) for (int i = 0; i < NU; i++) daj(i);
}
/* przegląd: każda rzecz w szafie i losowe zestawy muszą dać się złożyć; zwraca liczbę błędów */
int stroj_proba(int ile) {
  unsigned r = 12345; int bad = 0; for (int i = 0; i < NU; i++) for (int j = 0; j < i; j++) if (!strcmp(U[i].nazwa, U[j].nazwa)) { printf("[stroje] dwa razy: %s\n", U[i].nazwa); bad++; }
  for (int k = 0; k < NKP; k++) { Noszone n; komplet(k, &n); int c = 0, w = 0; for (int i = 0; i < UM_N; i++) { w += n.m[i] > 0; c += KP[k].cz[i] != NULL; } if (w != c) { printf("[stroje] komplet %s: %d z %d części\n", KP[k].nazwa, w, c); bad++; } }
  for (int t = 0; t < ile; t++) { Noszone n; memset(&n, 0, sizeof n); r = r * 1103515245u + 12345u; n.styl = r >> 16 & 7; for (int i = 0; i < UM_N; i++) for (int q = 0; q < 200; q++) { r = r * 1103515245u + 12345u; int k = (int)((r >> 16) % (unsigned)(NU + 1)); if (!k && moze_puste(i)) break; if (k && U[k - 1].m == i) { n.m[i] = (short)k; break; } }
    zgodne(&n); char key[64]; HumanStroj s; przepis(&n, &s, key); if (g_render && !human_dress(human_find("vincenzo"), &s)) { printf("[stroje] nie da się złożyć: %s\n", key); bad++; } }
  znane = 0; printf("[stroje] rzeczy: %d, kompletów: %d, prób: %d, źle: %d\n", NU, NKP, ile, bad); return bad;
}
