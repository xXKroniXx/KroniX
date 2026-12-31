/* Co można robić we wnętrzach nowego miasta: rozmowy i zakupy, zamawianie i jedzenie przy stoliku, siadanie, sen, przeszukiwanie, radio, światło, automaty, auta w salonie.
 * Na każdy krok jest jeden cel przed graczem (cel): podpowiedź i klawisz E mówią o tym samym. */
#include "lokale_int.h"
#include "engine.h"
#include "assets.h"
#include "kx_ui.h"

enum { CE_NIC, CE_OSOBA, CE_SIAD, CE_LOZKO, CE_LUP, CE_SCHOWEK, CE_SZAFA, CE_RADIO, CE_LAMPA, CE_AUTOMAT, CE_BILARD, CE_AUTO, CE_DRZWI, CE_LODOWKA, CE_WINDA, CE_PODNOSNIK };
static struct { int co, nr, room; Pietro *F; long kl; } C;          /* nr: człowiek, mebel, miejsce albo auto */
static struct { Pietro *F; int sit, room, st, danie, kesy, kelner; float t, x, y, z; float bx; } J; /* przy stoliku; st: 0 nic, 1 kuchnia robi, 2 kelner niesie, 3 na stole */
static struct { Pietro *F; int it; float t; } Sz;                    /* przeszukiwanie */
static struct { int b, n, car[7], typ[7], kol[7], it[7]; } Sal = {.b = -1}; /* auta wystawione w salonie */
static int huk, zbrodnia, radio;
static struct { int kto, sign, room, prog; Pietro *F; } R;           /* z kim trwa rozmowa */

static void inv_add(const char *id, int n) { int i = item_find(id); if (i >= 0) H.inv[i] = CLAMP(H.inv[i] + n, 0, 99); }
static int var_of(const char *n) { int v = var_find(n, 0); return v >= 0 ? H.vars[v] : 0; }
static Pietro *tu(int *room) { /* piętro i pokój, w którym stoi gracz */
  if (Lk.in < 0) return NULL; for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (F && F->D == &Lk.dom[Lk.in] && F->f == Lk.inf && F->gotowe) { float x, z; lok_lok(F->D, W.px, W.pz, &x, &z); if (room) *room = kxho_at(&F->P, x, z); return F; } } return NULL;
}
void lok_strzal(void) { huk = 12; }
int lok_huk(void) { return huk; }
void lok_przestepstwo(void) { if (zbrodnia) return; zbrodnia = 1; law_report(CR_BURGLARY, 7); }

/* ---------------------------------------------------------------- sklepy i usługi */
enum { EF_NONE, EF_HIDE, EF_LOCK, EF_QUIET, EF_FENCE, EF_MUSIC, EF_STROJ1, EF_STROJ2, EF_STROJ3, EF_STROJ4, EF_LEKARZ };
typedef struct { signed char sign; const char *name, *say, *it[8], *svc; short cena; u8 eff; } Skl;
static const Skl SK[] = {
  {-1, "Sklep spożywczy", "Świeży chleb, konserwy, papierosy. Co podać?", {"chleb", "kanapka", "ciastka", "kawa", "bandaz"}, 0, 0, 0}, {0, "Piekarnia", "Z pieca, jeszcze parują. Bułki, chleb, pączki.", {"chleb", "paczek", "ciastka"}, 0, 0, 0}, {1, "Delikatesy", "Pastrami krojone na oczach klienta. I ogórek gratis.", {"kanapka", "chleb", "ciastka", "kawa"}, 0, 0, 0},
  {2, "Fryzjer", "Siadaj pan. Golenie, strzyżenie, a plotki gratis.", {0}, "Golenie i strzyżenie", 2, EF_HIDE}, {3, "Lombard", "Kupuję, sprzedaję, zastawiam. O pochodzenie nie pytam.", {"zegarek", "lom", "wytrychy", "naboje_p"}, "Sprzedaj kosztowności", 0, EF_FENCE},
  {4, "Artykuły żelazne", "Gwoździe na funty, zamki na sztuki. Czego trzeba?", {"narzedzia", "kanister", "wytrychy", "lom"}, 0, 0, 0}, {5, "Pralnia", "Krochmalimy, prasujemy i nie pytamy, skąd te plamy. Mam też rzeczy, po które nikt nie wrócił.", {0}, "Ubrania z drugiej ręki", 0, EF_STROJ4},
  {6, "Trafika", "Hawańskie, wirginijskie, gazeta poranna. Co dla pana?", {"cygaro", "kawa"}, 0, 0, 0}, {7, "Apteka", "Bandaże, jodyna, krople na nerwy. W tym mieście schodzą najlepiej.", {"apteczka", "bandaz"}, "Opatrzenie ran na miejscu", 45, EF_LEKARZ},
  {11, "Krawiec", "Dla pana dwurzędowy, prążek? Na jutro? Na zaraz, jeśli trzeba.", {"kamizelka"}, "Garnitury na miarę", 0, EF_STROJ1}, {12, "Sklep spożywczy", "Mąka, kawa, nafta. Wszystko na półkach, proszę wybierać.", {"chleb", "kanapka", "ciastka", "kawa", "bandaz"}, 0, 0, 0}, {15, "Narzędzia", "Klucze, młotki, łomy. Do remontu, rozumie się.", {"narzedzia", "wytrychy", "lom", "kanister"}, 0, 0, 0},
  {21, "Kwiaciarnia", "Róże, goździki, chryzantemy. Na wesele czy na pogrzeb?", {"kwiaty"}, 0, 0, 0}, {22, "Księgarnia", "Proszę szukać do woli. Niektórych tytułów nie trzymam na widoku.", {0}, "Podręcznik ślusarza (zamki ustępują łatwiej)", 18, EF_LOCK}, {23, "Jubiler", "Złoto, srebro, zegarki. Kupuję też od osób prywatnych, bez świadectw.", {0}, "Sprzedaj kosztowności", 0, EF_FENCE},
  {24, "Szewc", "Obcasy, zelówki, sznurowadła. Pół godziny i chodzi pan jak nowy.", {0}, "Miękkie zelówki (cichszy krok)", 6, EF_QUIET}, {25, "Sklep muzyczny", "Trąbka, saksofon, płyty prosto z Nowego Orleanu.", {0}, "Posłuchaj nowej płyty", 1, EF_MUSIC}, {38, "Odzież i kapelusze", "Gotowe, od ręki, na każdą kieszeń. Przymierzalnia w rogu.", {0}, "Ubrania", 0, EF_STROJ2},
  {39, "Rzeźnik", "Świeże, z samych Stockyards. Kiełbasa jeszcze ciepła.", {"stek", "kanapka"}, 0, 0, 0}, {40, "Targ rybny", "Sieja z jeziora, dorsz z lodu. Zupy też gotujemy.", {"zupa"}, 0, 0, 0}, {41, "Radio", "Superheterodyna! Łapie Nowy Jork jak lokalną.", {0}, "Posłuchaj audycji", 1, EF_MUSIC},
  {42, "Atelier fotograficzne", "Portret, ślub, komunia. Do dokumentów też robię, różnych dokumentów.", {0}, "Nowe papiery na nowe nazwisko", 60, EF_HIDE}, {44, "Zabawki", "Kolejka na sprężynę, lalki z porcelany. Dla syna czy dla siebie?", {"kwiaty"}, 0, 0, 0}, {45, "Dom mody", "Witamy szanownego pana. Szampan, zanim zaczniemy?", {0}, "Kolekcja męska", 0, EF_STROJ3},
  {SG_HATS, "Kapelusze", "Fedora, homburg, panama. Głowa bez kapelusza to pół głowy.", {0}, "Przymierz kapelusze", 0, EF_STROJ2}, {SG_MENSWEAR, "Moda męska", "Witam! Marynarki po lewej, płaszcze po prawej, kredyt nigdzie.", {"kamizelka"}, "Ubrania", 0, EF_STROJ2}, {SG_GOWNS, "Dom mody", "Dla pani czy dla pana? Panów ubieramy na piętrze, ale dla pana zrobimy wyjątek.", {"kwiaty"}, "Kolekcja męska", 0, EF_STROJ3},
  {SG_FURS, "Futra", "Norki, lisy, wielbłądzia wełna. Dotykać wolno, wynosić nie.", {0}, "Płaszcze i smokingi", 0, EF_STROJ3}, {SG_DEPARTMENT, "Dom towarowy", "Dział męski prosto, reszta świata schodami w górę.", {"zegarek", "ciastka", "kwiaty"}, "Dział męski", 0, EF_STROJ2}, {SG_DIME, "Wszystko po pięć i dziesięć", "Guziki, lusterka, cukierki. Wszystko po dziesięć centów, prawie wszystko.", {"ciastka", "bandaz", "narzedzia", "kawa"}, 0, 0, 0},
  {SG_DRUGS, "Drogeria", "Leki, mydło, woda sodowa. Recepta na whisky? Tylko od doktora.", {"apteczka", "bandaz", "kawa", "ciastka"}, "Opatrzenie ran na miejscu", 45, EF_LEKARZ}, {SG_BUTCHER, "Rzeźnik", "Schab, żeberka, kiełbasa. Nóż ostry, waga uczciwa.", {"stek", "kanapka"}, 0, 0, 0}, {SG_FISH, "Targ rybny", "Sieja jeszcze się rusza. No, prawie.", {"zupa"}, 0, 0, 0},
  {SG_CANDY, "Cukiernia", "Karmelki, czekolada, landrynki na funty.", {"ciastka", "paczek"}, 0, 0, 0}, {SG_RADIO, "Radio", "Superheterodyna! Łapie Nowy Jork jak lokalną.", {0}, "Posłuchaj audycji", 1, EF_MUSIC}, {SG_FURNITURE, "Meble", "Łóżka, kredensy, dogodne raty. Dowóz w cenie.", {"narzedzia"}, 0, 0, 0}, {SG_PHOTO, "Atelier fotograficzne", "Portret, ślub, komunia. Do dokumentów też robię, różnych dokumentów.", {0}, "Nowe papiery na nowe nazwisko", 60, EF_HIDE},
  {SG_LOANS, "Lombard", "Zastaw albo sprzedaj. Pytań nie zadaję, paragonów nie daję.", {"zegarek", "lom", "wytrychy", "naboje_p"}, "Sprzedaj kosztowności", 0, EF_FENCE}, {SG_FUNERAL, "Dom pogrzebowy", "Wyrazy współczucia. W tym mieście interes idzie, niestety, doskonale.", {"kwiaty"}, 0, 0, 0}, {SG_BICYCLES, "Rowery", "Szprychy, dętki, dzwonki. Rower to przyszłość, mówię panu.", {"narzedzia", "lom"}, 0, 0, 0},
  {SG_LOCKSMITH, "Ślusarz", "Klucze dorabiam. Do własnych drzwi, ma się rozumieć.", {"wytrychy", "narzedzia"}, "Lekcja ślusarstwa (zamki ustępują łatwiej)", 25, EF_LOCK}, {SG_GUNSMITH, "Rusznikarz", "Do polowania czy do ochrony? Zresztą proszę nie mówić.", {"pistolet", "strzelba", "naboje_p", "naboje_s", "naboje_t", "kamizelka"}, 0, 0, 0}, {SG_CIGARS, "Cygara", "Liść z Hawany, zwijane na miejscu.", {"cygaro", "kawa"}, 0, 0, 0}, {SG_NEWS, "Prasa", "„Daily Herald”, „Tribune Racing Form”, wszystko dzisiejsze.", {"cygaro", "ciastka"}, 0, 0, 0},
  {SG_PAINT, "Farby i lakiery", "Biel ołowiowa, lakier do karoserii, pędzle.", {"narzedzia"}, 0, 0, 0}, {SG_PLUMBER, "Hydraulik", "Rury, kolanka, kociołki miedziane. Do czego kociołki? Nie pytam.", {"narzedzia", "lom"}, 0, 0, 0}, {SG_FEED, "Pasze i nasiona", "Owies, kukurydza, sznurek. U nas na wsi wszystko na funty.", {"chleb", "kanister", "narzedzia"}, 0, 0, 0},
  {SG_GENERAL, "Sklep wielobranżowy", "Mam wszystko. Jak czegoś nie mam, to znaczy, że nie jest potrzebne.", {"chleb", "kanapka", "kawa", "bandaz", "kanister", "narzedzia"}, "Ubrania robocze", 0, EF_STROJ4}, {SG_AUTOPARTS, "Części samochodowe", "Świece, paski, kanistry. Co panu odpadło?", {"narzedzia", "kanister", "lom"}, 0, 0, 0}, {SG_TOYS, "Zabawki", "Kolejka na sprężynę, lalki z porcelany. Dla syna czy dla siebie?", {"kwiaty"}, 0, 0, 0}, {SG_OPTICIAN, "Optyk", "Proszę przeczytać dolny rząd. Nie? To mamy klienta.", {0}, "Ciemne okulary i nowy kapelusz", 25, EF_HIDE},
};
static const Skl *skl(int s) { for (unsigned i = 0; i < sizeof SK / sizeof *SK; i++) if (SK[i].sign == s) return &SK[i]; return &SK[0]; }
static int lup_wart(void) { int v = 0; for (int i = 0; i < S.nitems; i++) if (!strncmp(S.items[i].id, "lup_", 4)) v += H.inv[i] * S.items[i].price; return v; }
static void usluga(const Skl *s) {
  if (s->eff != EF_FENCE) H.gold -= s->cena; int v;
  switch (s->eff) {
    case EF_HIDE: if (law_stars() && law_stars() <= (s->cena >= 25 ? 4 : 2)) { law_clear(); wyrok_evaded(); ui_toast("W lustrze stoi ktoś inny. Policja straciła trop"); } else ui_toast("Od razu lepiej. Prezencja to połowa sukcesu"); H.hp = CLAMP(H.hp + 6, 0, H.mhp); H.clock += 20; break;
    case EF_LOCK: if ((v = var_find("ZAMKI_NAUKA", 1)) >= 0) H.vars[v] = 1; ui_toast("Rozdział czwarty: zapadki sprężynowe. Zamki będą łatwiejsze"); break;
    case EF_QUIET: if ((v = var_find("CICHE_BUTY", 1)) >= 0) H.vars[v] = 1; ui_toast("Miękka skóra. Twoje kroki słychać mniej"); break;
    case EF_FENCE: { int w = lup_wart() * (s->sign == 23 ? 100 : 80) / 100; for (int i = 0; i < S.nitems; i++) if (!strncmp(S.items[i].id, "lup_", 4)) H.inv[i] = 0; H.gold += w; char b[80]; snprintf(b, sizeof b, "Sprzedałeś kosztowności za $%d", w); ui_toast(b); sfx_play(SFX_OK); break; }
    case EF_MUSIC: music_play("bar"); radio = 1; ui_toast("Trzaski, szum, a potem trąbka. Dobra płyta"); break;
    case EF_LEKARZ: H.hp = H.mhp; H.clock += 15; sfx_play(SFX_HEAL); ui_toast("Opatrzone. Proszę przez tydzień nie dźwigać"); break;
    case EF_STROJ1: stroj_sklep(s->name, "Ręce szeroko. Metr nie gryzie.", 1); break; case EF_STROJ2: if (s->sign == SG_HATS) stroj_sklep(s->name, "Kapelusz robi połowę człowieka.", 16); else stroj_sklep(s->name, "Rozmiar mam, kolor się znajdzie.", 2); break; case EF_STROJ3: stroj_sklep(s->name, "Ten krój noszą w tym sezonie w Paryżu.", 4); break; case EF_STROJ4: stroj_sklep(s->name, "Czyste, wyprasowane. Właściciel się nie upomni.", 8); break;
    default: break;
  }
}
static int sklep_ubrania(const Skl *s) { return s->svc && s->it[0] && (s->eff == EF_STROJ1 || s->eff == EF_STROJ2 || s->eff == EF_STROJ3); } /* w odzieżowym najpierw ubrania, potem drobiazgi */
static void sklep_cb(int k) { const Skl *s = skl(R.sign); int n = 0, ub = sklep_ubrania(s); while (n < 8 && s->it[n]) n++; if (n && k == ub) { static const char *it[8]; memcpy(it, s->it, sizeof it); ui_open_shop(it, n); ui_shop_title(s->name); return; } if (s->svc && k == (n > 0 && !ub)) usluga(s); }
static void sprzedawca(const char *nm) {
  const Skl *s = skl(R.sign); static char a[96]; const char *o[3]; int n = 0, ub = sklep_ubrania(s); unsigned on = 0; if (s->it[0] && !ub) { o[n] = "Pokaż, co masz"; on |= 1u << n++; }
  if (s->svc) { if (s->eff == EF_FENCE) snprintf(a, sizeof a, "%s ($%d)", s->svc, lup_wart() * (s->sign == 23 ? 100 : 80) / 100); else if (s->cena) snprintf(a, sizeof a, "%s ($%d)", s->svc, s->cena); else snprintf(a, sizeof a, "%s", s->svc); o[n] = a; if (s->eff == EF_FENCE ? lup_wart() > 0 : H.gold >= s->cena && !(s->eff == EF_LOCK && var_of("ZAMKI_NAUKA")) && !(s->eff == EF_QUIET && var_of("CICHE_BUTY")) && !(s->eff == EF_LEKARZ && H.hp >= H.mhp)) on |= 1u << n; n++; }
  if (ub) { o[n] = "Pokaż, co jeszcze masz"; on |= 1u << n++; }
  o[n] = "Tylko oglądam"; on |= 1u << n++; script_ask(nm, -1, s->say, o, on, n, sklep_cb);
}

/* ---------------------------------------------------------------- karta dań */
enum { NA_ZUPA, NA_MAKARON, NA_STEK, NA_KANAPKA, NA_CIASTO, NA_KAWA, NA_WHISKY, NA_PIWO, NA_RYZ, NA_RYBA, NA_PIEROGI, NA_N };
enum { LK_WLOSKA = 1, LK_BAR = 2, LK_CHINSKA = 4, LK_KAWIARNIA = 8, LK_DINER = 16, LK_STEK = 32, LK_POLSKA = 64 };
static const struct { const char *n; short cena, hp; u8 na; u8 gdzie; } DN[] = {
  {"Zupa minestrone", 3, 18, NA_ZUPA, LK_WLOSKA}, {"Spaghetti z klopsikami", 6, 35, NA_MAKARON, LK_WLOSKA}, {"Pasta alla Norma", 7, 38, NA_MAKARON, LK_WLOSKA}, {"Zupa dnia", 2, 16, NA_ZUPA, LK_DINER | LK_STEK | LK_BAR}, {"Kanapka z pastrami", 4, 22, NA_KANAPKA, LK_DINER | LK_BAR}, {"Stek z ziemniakami", 9, 50, NA_STEK, LK_DINER | LK_STEK | LK_BAR}, {"Stek z polędwicy, krwisty", 16, 80, NA_STEK, LK_STEK}, {"Sieja z jeziora, z masłem", 11, 55, NA_RYBA, LK_STEK | LK_WLOSKA},
  {"Chop suey z wieprzowiną", 5, 32, NA_RYZ, LK_CHINSKA}, {"Zupa z makaronem ryżowym", 3, 20, NA_ZUPA, LK_CHINSKA}, {"Placek z wiśniami", 2, 12, NA_CIASTO, LK_DINER | LK_KAWIARNIA}, {"Tort czekoladowy", 3, 14, NA_CIASTO, LK_KAWIARNIA | LK_STEK}, {"Cannoli", 2, 12, NA_CIASTO, LK_WLOSKA}, {"Kawa", 1, 8, NA_KAWA, LK_WLOSKA | LK_DINER | LK_KAWIARNIA | LK_STEK}, {"Herbata", 1, 8, NA_KAWA, LK_CHINSKA | LK_KAWIARNIA}, {"Pierogi z kapustą i grzybami", 4, 30, NA_PIEROGI, LK_POLSKA}, {"Barszcz czerwony", 2, 16, NA_ZUPA, LK_POLSKA}, {"Schabowy z ziemniakami", 7, 45, NA_STEK, LK_POLSKA}, {"Kawa", 1, 8, NA_KAWA, LK_POLSKA}, {"Lody waniliowe", 1, 10, NA_CIASTO, LK_KAWIARNIA}, {"Piwo spod lady", 2, 8, NA_PIWO, LK_BAR}, {"Whisky w filiżance", 4, 14, NA_WHISKY, LK_BAR | LK_WLOSKA},
};
#define NDN ((int)(sizeof DN / sizeof DN[0]))
static int lokal_rodzaj(const Pietro *F, int room) { int s = F->sign[room], t = F->P.r[room].type; if (s == SG_RISTORANTE) return LK_WLOSKA; if (s == SG_CAFE || s == SG_ICECREAM) return LK_KAWIARNIA; if (s == SG_CAFETERIA || s == SG_LUNCH) return LK_DINER; if (s == SG_STEAK || s == SG_OYSTER || s == SG_WINEBAR) return LK_STEK; if (s == SG_PIEROGI) return LK_POLSKA; if (F->D->prog == PR_HOTEL) return LK_STEK; if (s == 8) return LK_WLOSKA; if (s == 13) return LK_CHINSKA; if (s == 14 || s == 43) return LK_KAWIARNIA; if (s == 20) return LK_DINER; if (t == PK_BAR || t == PK_BILARD || s == 9) return LK_BAR; return F->kl >= 3 ? LK_STEK : LK_DINER; }
static int karta[ASK_MAX], nkarta;
static void danie_cb(int k) {
  if (k < 0 || k >= nkarta || !J.F) return; const int d = karta[k]; if (H.gold < DN[d].cena) return; H.gold -= DN[d].cena; J.danie = d; J.st = 1; J.t = DN[d].na == NA_KAWA || DN[d].na >= NA_WHISKY ? 2.5f : 5.5f; J.kelner = lok_sprzedawca(J.F, J.room); sfx_play(SFX_CHEST); if (J.kelner >= 0) lok_osoba_mowi(J.kelner, "Już się robi, proszę chwilę poczekać.");
}
static void zamow(void) {
  static char t[ASK_MAX][96]; const char *o[ASK_MAX]; unsigned on = 0; int g = lokal_rodzaj(J.F, J.room); nkarta = 0; char nm[64] = "Kelner"; int s = lok_sprzedawca(J.F, J.room); if (s < 0 || lok_osoba_stan(s)) { ui_toast("Nie ma komu przyjąć zamówienia"); return; } lok_osoba_nazwa(s, nm, sizeof nm);
  if (g == LK_STEK && stroj_klasa() < 2) { static const char *const X[1] = {"Trudno"}; nkarta = 0; script_ask(nm, -1, "Proszę wybaczyć, ale w takim stroju nie podajemy. Marynarka obowiązuje.", X, 1, 1, danie_cb); return; }
  for (int i = 0; i < NDN && nkarta < ASK_MAX - 1; i++) if (DN[i].gdzie & g) { snprintf(t[nkarta], sizeof t[0], "%s ($%d)", DN[i].n, DN[i].cena); o[nkarta] = t[nkarta]; if (H.gold >= DN[i].cena) on |= 1u << nkarta; karta[nkarta++] = i; }
  o[nkarta] = "Jeszcze się zastanowię"; on |= 1u << nkarta; static const char *const PY[7] = {"Benvenuto! Makaron dziś taki, że mama by płakała.", "Co podać? Do picia mamy „herbatę”, rozumie się.", "Witamy. Danie dnia gotowe od ręki.", "Wszystko własnego wypieku. Na co ma pan ochotę?", "Kawa, stek, placek z wiśniami. Dolewka za darmo, skarbie.", "Dobry wieczór. Poleciłbym polędwicę.", "Siadaj, jedz, chudy jesteś. Pierogi czy schabowy?"}; int q = 0; while (g >> q != 1) q++; script_ask(nm, -1, PY[q], o, on, nkarta + 1, danie_cb);
}
static void jedzenie(float dt) {
  if (!J.F) return; if (!J.F->D || !J.F->gotowe) { memset(&J, 0, sizeof J); return; } if (J.bx > 0) J.bx -= dt;
  if (J.st == 1 && (J.t -= dt) <= 0) { J.st = 2; J.t = 9; const LokSit *w = &J.F->sit[J.sit]; float x = w->x + cosf(w->yaw) * 0.42f, z = w->z - sinf(w->yaw) * 0.42f; if (J.kelner < 0 || (!lok_idz_do(J.kelner, x, z) && !lok_idz_do(J.kelner, w->x - cosf(w->yaw) * 0.42f, w->z + sinf(w->yaw) * 0.42f))) J.t = 0.5f; }
  else if (J.st == 2 && ((J.t -= dt) <= 0 || (J.t < 8 && J.kelner >= 0 && lok_wrocil(J.kelner)))) { J.st = 3; J.kesy = 5; J.t = 0; sfx_play(SFX_BLOCK); if (J.kelner >= 0 && !lok_osoba_stan(J.kelner)) { lok_osoba_mowi(J.kelner, DN[J.danie].na == NA_KAWA || DN[J.danie].na == NA_WHISKY || DN[J.danie].na == NA_PIWO ? "Proszę bardzo." : "Smacznego!"); lok_wracaj(J.kelner); } }
}
static void kes(void) { if (J.bx > 0 || J.kesy <= 0) return; J.bx = 0.55f; J.kesy--; int p = DN[J.danie].na; sfx_play(p == NA_KAWA || p >= NA_WHISKY && p <= NA_PIWO ? SFX_SPLASH : SFX_CHIP); H.hp = CLAMP(H.hp + (DN[J.danie].hp + 4) / 5, 0, H.mhp); if (!J.kesy) { J.st = 0; H.clock += 12; sfx_play(SFX_HEAL); ui_toast("Smakowało. Od razu więcej sił"); } }

/* ---------------------------------------------------------------- przeszukiwanie */
static unsigned szkey(const Pietro *F, int it) { return lok_h((unsigned)F->D->b * 613u + (unsigned)F->f, (unsigned)it * 31u + (unsigned)H.day) | 1; }
static int szbyl(const Pietro *F, int it) { return lok_okradzione(F, it, 0); }
static int jak(int md) { /* nowe meble zachowują się jak ich starsze odpowiedniki */
  switch (md) { case MD_SOFA3: case MD_LEZANKA: case MD_LAWA_MAL: return MD_COUCH; case MD_FOTEL_L: case MD_BUJAK: case MD_TRON: case MD_FRYZJER: return MD_ARMCHAIR; case MD_KRZESLO_T: case MD_KRZESLO_B: case MD_KRZESLO_R: return MD_CHAIR; case MD_LOZKO_Z: case MD_LOZKO_ZD: case MD_LOZKO_F: case MD_LOZKO_FD: return MD_BED;
    case MD_SZUFLADY: case MD_KREDENS_N: case MD_KOMODA_C: return MD_DRESSER; case MD_KREDENS_D: case MD_KREDENS_W: case MD_SZAFKA_C: return MD_SIDEBOARD; case MD_BIURKO_P: return MD_DESK; } return md;
}
static const char *szname(int md) { switch (jak(md)) { case MD_DRESSER: return "komodę"; case MD_WARDROBE: return "szafę"; case MD_DESK: return "biurko"; case -5: return "kasę"; case MD_CABINET: return "szafkę na akta"; case MD_ICEBOX: return "lodówkę"; case MD_SIDEBOARD: return "kredens"; default: return "mebel"; } }
static void lup(Pietro *F, int it) {
  int md = F->it[it].md, bog = F->kl >= 3 ? 3 : F->kl >= 2 ? 2 : 1, cash = 0; unsigned r = lok_h(szkey(F, it), 9); const char *co = NULL; char b[128]; int q = (int)(r % 100); lok_okradzione(F, it, 1); sfx_play(SFX_CHEST);
  md = jak(md); switch (md) {
    case MD_DRESSER: if (q < 55) cash = 2 + (int)(r >> 8) % 9; else if (q < 80) co = (r >> 12) % 3 == 0 ? "lup_zegarek" : (r >> 12) % 3 == 1 ? "lup_bizuteria" : "lup_srebra"; break; case MD_WARDROBE: if (q < 25) cash = 3 + (int)(r >> 8) % 12; else if (q < 25 + 8 * bog) co = "lup_futro"; break;
    case MD_DESK: if (q < 65) cash = 4 + (int)(r >> 8) % 16; else if (q < 75) co = "lup_zegarek"; break; case -5: cash = 14 + (int)(r >> 8) % 40; break; case MD_CABINET: if (q < 20) cash = 5 + (int)(r >> 8) % 10; break; case MD_ICEBOX: co = q < 45 ? "kanapka" : q < 70 ? "piwo" : NULL; break; case MD_SIDEBOARD: if (q < 50) co = "lup_srebra"; else if (q < 80) co = "whisky"; break;
    case MD_SAFE: case MD_BIGSAFE: cash = (md == MD_BIGSAFE ? 400 : 60) + (int)(r >> 8) % 140; co = q < 50 ? "lup_bizuteria" : NULL; break;
  }
  cash *= bog; if (!cash && !co) { ui_toast("Nic wartościowego"); return; } H.gold += cash; if (co) inv_add(co, 1); int d = co ? item_find(co) : -1;
  if (cash && d >= 0) snprintf(b, sizeof b, "Znalazłeś $%d i: %s", cash, S.items[d].name); else if (cash) snprintf(b, sizeof b, "Znalazłeś $%d", cash); else snprintf(b, sizeof b, "Zabierasz: %s", d >= 0 ? S.items[d].name : "?"); ui_toast(b);
}
void lok_sejf_otwarty(Pietro *F, int it) { lup(F, it); }

/* ---------------------------------------------------------------- co jest przed graczem */
static int rodzaj(const Pietro *F, const LokIt *q) {
  if (q->md == RZ_RECZNE) { int j = mz_jak(q->tint); if (j == MD_ICEBOX) return lok_moje(F->D, F->f, lok_nr(F, q->room)) ? CE_LODOWKA : CE_LUP; return 0; }
  int t = F->P.r[q->room].type, nr = lok_nr(F, q->room), m = lok_moje(F->D, F->f, nr);
  switch (jak(q->md)) {
    case MD_CHAIR: case MD_STOOL: case MD_COUCH: case MD_ARMCHAIR: case MD_PEW: case MD_BENCH: case MD_SEATSROW: return CE_SIAD; case MD_BED: case MD_BUNK: return CE_LOZKO;
    case MD_DRESSER: return t == PK_FRYZJER ? 0 : m == 1 ? CE_SCHOWEK : m ? 0 : CE_LUP; case MD_WARDROBE: return m == 1 ? CE_SZAFA : m ? 0 : CE_LUP; case MD_ICEBOX: return m ? CE_LODOWKA : CE_LUP; case MD_DESK: case MD_CABINET: case MD_SIDEBOARD: case MD_SAFE: case MD_BIGSAFE: case -5: return m ? 0 : CE_LUP;
    case MD_RADIO: case MD_GRAMOPHONE: case MD_PHONOCAB: return CE_RADIO; case MD_FLOORLAMP: return CE_LAMPA; case MD_SLOTM: return CE_AUTOMAT; case MD_POOL: return CE_BILARD;
  }
  return 0;
}
static int wolne_miejsce(const Pietro *F, float x, float z, float lx, float lz) { int b = -1; float bd = 9; for (int i = 0; i < F->nsit; i++) { const LokSit *w = &F->sit[i]; if ((w->kind != SI_KRZESLO && w->kind != SI_KANAPA) || lok_miejsce_zajete(F, i) || hypotf(w->x - x, w->z - z) > 0.50f) continue; float d = hypotf(w->x - lx, w->z - lz); if (d < bd) { bd = d; b = i; } } return b; }
static void cel(void) {
  if (C.kl == g_frame) return; C.kl = g_frame; C.co = CE_NIC; int room = -1; Pietro *F = tu(&room); C.F = F; C.room = room; if (!Mi || car_player() >= 0 || W.ride) return; int os = -1, op = 0; if (F) { Pietro *G2; os = lok_osoba(1.30f, NULL, NULL, NULL, &G2, &op); if (os >= 0 && G2 != F) os = -1; }
  if (os >= 0) { C.co = CE_OSOBA; C.nr = os; C.room = op; return; } int dr = lok_door();
  { int wn; if (winda_cel(&wn) && !(wn == 1 && dr)) { C.co = CE_WINDA; C.nr = wn; return; } }
  if (F) {
    for (int i = 0; i < Sal.n; i++) { CarInfo c; if (Sal.b != F->D->b || !cars_info(Sal.car[i], &c)) continue; float dx = c.x - W.px, dz = c.z - W.pz, d = hypotf(dx, dz); if (d < 1.9f && dx * sinf(W.yaw) + dz * cosf(W.yaw) > 0.4f * d) { C.co = CE_AUTO; C.nr = i; return; } }
    float px, pz, qx, qz; lok_lok(F->D, W.px, W.pz, &px, &pz); lok_lok(F->D, W.px + sinf(W.yaw), W.pz + cosf(W.yaw), &qx, &qz); qx -= px; qz -= pz; int bi = -1, bk = 0; float bt = 9;
    if (rk_podnosnik(F, px + qx * 0.45f, pz + qz * 0.45f)) { C.co = CE_PODNOSNIK; C.nr = 0; return; }
    for (int i = 0; i < F->nit; i++) { const LokIt *q = &F->it[i]; if (q->room != room || fabsf(q->x - px) > 1.9f || fabsf(q->z - pz) > 1.9f) continue; int k = rodzaj(F, q); if (!k) continue; static const float KB[4] = {-0.16f, -0.14f, 0.16f, 0.14f}; const float *b = q->md >= 0 ? model_bb(q->md) : KB; float c = cosf(q->yaw), s = sinf(q->yaw);
      for (float t = 0.12f; t < 0.98f && t < bt; t += 0.14f) { float dx = px + qx * t - q->x, dz = pz + qz * t - q->z, u = dx * c - dz * s, v = dx * s + dz * c; if (u > b[0] - 0.09f && u < b[2] + 0.09f && v > b[1] - 0.09f && v < b[3] + 0.09f) { bt = t; bi = i; bk = k; } } }
    if (bk == CE_SIAD) { const LokIt *q = &F->it[bi]; int s = wolne_miejsce(F, q->x, q->z, px, pz); if (s < 0) bk = 0; else bi = s; } if (bk && !(dr && bt > 0.55f)) { C.co = bk; C.nr = bi; return; }
  }
  if (dr) { int k; Pietro *G2 = lok_drzwi_teraz(&k); C.co = CE_DRZWI; C.nr = G2 ? k + (G2->f + 1) * 1000 : k; }
}
int lok_lozko(float *x, float *z, float *yaw, float *h) { /* dla sen.c: łóżko, przy którym stoi gracz */
  Pietro *F = tu(NULL); if (!F) return 0; float px, pz; lok_lok(F->D, W.px, W.pz, &px, &pz); int b = -1; float bd = 2.1f; for (int i = 0; i < F->nsit; i++) if (F->sit[i].kind == SI_LOZKO) { float d = hypotf(F->sit[i].x - px, F->sit[i].z - pz); if (d < bd) { bd = d; b = i; } } if (b < 0) return 0; lok_wsp(F->D, F->sit[b].x, F->sit[b].z, x, z); *yaw = lok_b(F->D)->yaw + F->sit[b].yaw; *h = F->sit[b].h; return 1;
}

/* ---------------------------------------------------------------- rozmowy */
static void hotel_cb(int k) { if (k) return; if (lok_hotel(R.F)) H.gold -= 4; else ui_toast("Komplet gości. Proszę spróbować jutro"); }
static void bilet_cb(int k) { if (k) return; H.gold -= 1; int v = var_find("BILET", 1); if (v >= 0) H.vars[v] = H.day + 1; ui_toast("Bilet jest. Wejdź na salę i usiądź"); sfx_play(SFX_OK); }
static void lekarz_cb(int k) { if (k) return; H.gold -= 30; H.hp = H.mhp; H.clock += 40; sfx_play(SFX_HEAL); ui_toast("Rany opatrzone. Zdrowie jak nowe"); }
static void rozmowa(void) {
  static const char *const GOSC[5] = {"Rozgościć się proszę. Kawa zaraz będzie.", "Czynsz znowu w górę, a pensja w dół. I jak tu żyć?", "Sąsiedzi z góry tańczą do północy. Mówię panu, sufit chodzi.", "Dziecko kaszle od tygodnia. W tym mieście nawet powietrze jest brudne.", "Mój szwagier też był taki elegancki. Teraz siedzi w Joliet."};
  static const char *const ROB[4] = {"Uważaj pan pod nogi, tu się pracuje.", "Majster patrzy. Pogadamy po szychcie.", "Skrzynie na lewo, beczki na prawo. I nie pytaj, co w środku.", "Dziesięć godzin dziennie, a w piątek i tak brakuje do pierwszego."}, *const BIU[4] = {"Pan umówiony? Prezes przyjmuje po trzeciej.", "Proszę nie dotykać akt.", "Od rana dzwonią wierzyciele. Mamy mówić, że nikogo nie ma.", "Winda staje między piętrami. Radzę schody."};
  static const char *const MOD[3] = {"Cicho, synu. Tu się rozmawia szeptem.", "Módl się za to miasto. I za siebie też.", "Bóg widzi wszystko. Nawet to, czego policja nie chce widzieć."}, *const KIN[3] = {"Ćśś! Zaraz będzie najlepsze.", "Zdejmij pan kapelusz, nic nie widzę!", "Ona się w nim zakocha, mówię panu."}, *const JED[4] = {"Polecam stek. Ziemniaki trochę gorsze.", "Kelner chodzi, jakby liczył deski w podłodze.", "Przychodzę tu co tydzień. Od rozwodu nawet częściej.", "Jak pan szuka czegoś mocniejszego, proszę zapytać o „herbatę”."}, *const SZP[2] = {"Boli, jak oddycham. Ale oddycham.", "Siostro! Znowu mi zabrali poduszkę."}, *const POL[3] = {"Skargi na piśmie, okienko do trzeciej.", "Dziś spokój. Jeszcze.", "Nie widziałem pana gdzieś na liście gończym?"}, *const SZK[2] = {"Pani mówi, że Lincoln był wysoki. Tak jak pan!", "Nie odrobiłem rachunków. Nie powie pan?"};
  int i = C.nr, rola, stan, room; Osoba o; Pietro *F; if (lok_osoba(1.30f, &rola, &stan, &o, &F, &room) != i || !F) return; int t = F->P.r[room].type; char nm[64]; lok_osoba_nazwa(i, nm, sizeof nm); R.kto = i; R.F = F; R.room = room; R.sign = F->sign[room]; unsigned h = lok_h(o.seed, (unsigned)(H.clock / 5));
  if (stan == 1) { ui_toast("Śpi jak kamień"); return; } if (stan == 2) { int c = lok_osoba_portfel(i); if (!c) { lok_osoba_mowi(i, "Nie mam już nic. Przysięgam!"); return; } if (rola == 1) c = c * 3 + 12; H.gold += c; char b[64]; snprintf(b, sizeof b, rola == 1 ? "Oddaje utarg: $%d" : "Oddaje portfel: $%d", c); ui_toast(b); sfx_play(SFX_CHEST); lok_przestepstwo(); return; } if (stan == 3) { lok_osoba_mowi(i, "Zostaw mnie! Policja! Pomocy!"); return; }
  lok_osoba_patrz(i, 9);
  if (rola == 1) switch (t) {
    case PK_SKLEP: case PK_ODZIEZ: case PK_FRYZJER: case PK_PRALNIA: case PK_TARG: if (t == PK_FRYZJER) R.sign = 2; if (t == PK_PRALNIA) R.sign = 5; if (t == PK_TARG) R.sign = 40; if (t == PK_ODZIEZ && skl(R.sign)->eff < EF_STROJ1) R.sign = 38; if (t == PK_SKLEP && R.sign < 0) R.sign = -1; sprzedawca(nm); return;
    case PK_RESTAURACJA: case PK_BAR: case PK_BILARD: lok_osoba_mowi(i, t == PK_RESTAURACJA ? "Proszę zająć stolik, zaraz podejdę." : "Siadaj pan, zaraz naleję."); return;
    case PK_RECEPCJA: { static const char *const w[2] = {"Pokój na dobę ($4)", "Rozglądam się"}; script_ask(nm, -1, "Witamy. Pokój z łazienką i widokiem na ulicę?", w, (unsigned)(H.gold >= 4) | 2u, 2, hotel_cb); return; }
    case PK_POCZEKALNIA: if (F->D->prog == PR_SZPITAL) { static const char *const w[2] = {"Proszę mnie opatrzyć ($30)", "Nic mi nie jest"}; script_ask(nm, -1, "Rana kłuta, cięta czy „spadł ze schodów”?", w, (unsigned)(H.gold >= 30 && H.hp < H.mhp) | 2u, 2, lekarz_cb); return; } if (F->D->prog == PR_HALA) { static const char *const w[2] = {"Jeden bilet ($1)", "Innym razem"}; script_ask(nm, -1, "Dziś „Noc nad jeziorem”. Dźwiękowy, z orkiestrą! Zostało kilka miejsc.", w, (unsigned)(H.gold >= 1) | 2u, 2, bilet_cb); return; } lok_osoba_mowi(i, "Wniosek w dwóch egzemplarzach i proszę czekać."); return;
    case PK_AUTA: lok_osoba_mowi(i, "Proszę się nie krępować, podejść, pukać w blachę. Prawdziwa stal!"); return; case PK_BANK: lok_osoba_mowi(i, "Wpłata czy wypłata? Skarbiec zamknięty dla zwiedzających."); return;
    default: break; }
  const char *ln = t == PK_NAWA ? MOD[h % 3] : t == PK_WIDOWNIA ? KIN[h % 3] : t == PK_RESTAURACJA || t == PK_BAR ? JED[h % 4] : t == PK_CHORYCH ? SZP[h % 2] : rola == 2 ? POL[h % 3] : t == PK_KLASA && o.job == J_KID ? SZK[h % 2] : (t == PK_MAGAZYN || t == PK_FABRYKA || t == PK_WARSZTAT || t == PK_STODOLA) ? ROB[h % 4] : (t == PK_BIURO || t == PK_ARCHIWUM || t == PK_LOBBY) ? BIU[h % 4] : lok_nr(F, room) && h % 5 < 4 && o.job != J_KID ? GOSC[h % 5] : people_line(&o, (unsigned)(H.clock / 7)); lok_osoba_mowi(i, ln);
}

/* ---------------------------------------------------------------- salon samochodowy */
static const int OFERTA[12] = {VT_TUDOR, VT_SEDAN, VT_COUPE, VT_ROADSTER, VT_PICKUP, VT_WAGON, VT_AERO, VT_PHAETON, VT_SPECIAL, VT_LIMO, VT_SPEEDSTER, VT_VAN};
static void salon_postaw(int i, const Pietro *F) { /* auto stoi tam, gdzie plan zostawił miejsce */
  const LokIt *q = &F->it[Sal.it[i]]; float x, z; lok_wsp(F->D, q->x, q->z, &x, &z); Sal.car[i] = cars_place(Sal.typ[i], Sal.kol[i], x, z, lok_b(F->D)->yaw + q->yaw - PI_F * 0.5f, 1); if (Sal.car[i] >= 0) cars_set(Sal.car[i], 0, 100, 1);
}
static void salon(void) {
  const Pietro *F = NULL; for (int i = 0; i < NPIE && !F; i++) { const Pietro *q = Lk.pie[i]; if (q && q->D && q->gotowe && !q->f) for (int k = 0; k < q->nit; k++) if (q->it[k].md == -13) { F = q; break; } }
  if (Sal.b >= 0 && F && F->D->b == Sal.b) for (int i = 0; i < Sal.n; i++) { CarInfo c; const LokIt *q = &F->it[Sal.it[i]]; float x, z; lok_wsp(F->D, q->x, q->z, &x, &z); if (Sal.car[i] >= 0 && (!cars_info(Sal.car[i], &c) || c.type != Sal.typ[i] || hypotf(c.x - x, c.z - z) > 1.5f)) { Sal.b = -1; Sal.n = 0; break; } } /* mapa wczytana od nowa: lista aut jest pusta */
  if (Sal.b >= 0 && (!F || F->D->b != Sal.b)) { for (int i = 0; i < Sal.n; i++) cars_remove(Sal.car[i]); Sal.b = -1; Sal.n = 0; } if (!F || Sal.b >= 0) return; Sal.b = F->D->b; Sal.n = 0; int uz = lok_b(F->D)->sign == SG_USEDCARS || F->kl <= 1; unsigned h = lok_h(F->D->h, (unsigned)(H.day / 3));
  for (int k = 0; k < F->nit && Sal.n < 7; k++) if (F->it[k].md == -13) { int i = Sal.n++; Sal.it[i] = k; Sal.typ[i] = uz ? OFERTA[(h + (unsigned)i * 2u) % 6] : OFERTA[(h + (unsigned)i * (F->kl >= 3 ? 5u : 7u)) % 12]; Sal.kol[i] = (int)(lok_h(h, (unsigned)i) % 8); salon_postaw(i, F); }
}
static int autoNr; static void auto_menu(void);
static void auto_cb(int k) { int i = autoNr; if (i >= Sal.n) return; if (k == 0) { if (garage_kup(Sal.typ[i], Sal.kol[i])) sfx_play(SFX_LEVEL); return; } if (k == 1 || k == 2) { if (k == 1) Sal.kol[i] = (Sal.kol[i] + 1) % 8; else { int q = 0; while (q < 12 && OFERTA[q] != Sal.typ[i]) q++; Sal.typ[i] = OFERTA[(q + 1) % 12]; } cars_remove(Sal.car[i]); Pietro *F = tu(NULL); if (F) salon_postaw(i, F); auto_menu(); } }
static void auto_menu(void) { static char a[96], t[160]; VehInfo v; int i = autoNr; if (!cars_spec(Sal.typ[i], &v)) return; snprintf(a, sizeof a, "Biorę ($%d)", v.price); snprintf(t, sizeof t, "%s. Cena %d dolarów, pełny bak w prezencie. Będzie tylko pański.", v.name, v.price); const char *o[4] = {a, "Pokaż inny lakier", "Pokaż inny model", "Rozejrzę się jeszcze"}; script_ask("Sprzedawca aut", -1, t, o, (unsigned)(H.gold >= v.price) | 14u, 4, auto_cb); }

/* ---------------------------------------------------------------- E, R i podpowiedź */
static void usiadz(Pietro *F, int s) { const LokSit *w = &F->sit[s]; combat_schowaj(); W.standX = W.px; W.standZ = W.pz; float x, z; lok_wsp(F->D, w->x, w->z, &x, &z); W.px = W.ppx = x; W.pz = W.ppz = z; W.yaw = lok_b(F->D)->yaw + w->yaw; W.pitch = 0; W.vx = W.vz = 0; W.seatEye = w->h + 0.36f; W.seated = 1; memset(&J, 0, sizeof J); J.F = F; J.sit = s; J.room = w->room; J.kelner = -1;
  float d = 0.8f; J.x = w->x + sinf(w->yaw) * 0.32f; J.z = w->z + cosf(w->yaw) * 0.32f; J.y = F->P.y + (w->h > 0.35f ? 0.60f : 0.42f); for (int i = 0; i < F->nit; i++) { const LokIt *q = &F->it[i]; if (q->room != w->room || q->md != -11) continue; float e = hypotf(q->x - w->x, q->z - w->z); if (e < d) { d = e; J.x = q->x + (w->x - q->x) * 0.42f; J.z = q->z + (w->z - q->z) * 0.42f; J.y = q->y; } } }
static int gastro(void) { return J.F && (J.F->P.r[J.room].type == PK_RESTAURACJA || J.F->P.r[J.room].type == PK_BAR || J.F->P.r[J.room].type == PK_BILARD); }
static int filmCena; static void film_cb(int k) { if (k) return; H.gold -= filmCena; clock_sleep_until((clock_hour() + 2) % 24); H.hp = CLAMP(H.hp + H.mhp / 5, 0, H.mhp); int v = var_find("BILET", 1); if (v >= 0) H.vars[v] = 0; g_fade = 255; g_autofade = 1; ui_toast("Dwie godziny w innym świecie. Od razu lżej na duszy"); }
int lok_siedzi(void) { /* gracz siedzi: 1 = klawisz zużyty */
  if (!Mi || !J.F) return 0; if (in.pressed[BTN_A] && J.st == 3) { kes(); return 1; }
  if (in.pressed[BTN_RELOAD]) { in.pressed[BTN_RELOAD] = 0; if (gastro() && !J.st) { zamow(); return 1; } if (J.F->P.r[J.room].type == PK_WIDOWNIA) { const int ma = var_of("BILET") == H.day + 1; const char *o[2] = {ma ? "Obejrzyj cały seans (2 godziny)" : "Kup bilet i obejrzyj cały seans ($1, 2 godziny)", "Jeszcze posiedzę"}; filmCena = ma ? 0 : 1; script_ask("Seans", -1, "Światła gasną, orkiestra milknie. „Noc nad jeziorem”.", o, (unsigned)(H.gold >= filmCena) | 2u, 2, film_cb); return 1; } } return 0;
}
int lok_use(void) {
  cel(); Pietro *F = C.F; if (world_enemies_alive() || W.trans) return 0; char b[96];
  switch (C.co) {
    case CE_OSOBA: rozmowa(); return 1; case CE_SIAD: usiadz(F, C.nr); return 1; case CE_LOZKO: if (!lok_moje(F->D, F->f, lok_nr(F, C.room))) { ui_toast("To nie twoje łóżko"); return 1; } sen_use(1); return 1;
    case CE_SCHOWEK: return lok_schowek(); case CE_SZAFA: lok_szafa(); return 1; case CE_AUTO: autoNr = C.nr; auto_menu(); return 1;
    case CE_LODOWKA: { int d = H.day * 4 + clock_hour() / 6; static int ost = -1; if (ost == d) { ui_toast("Lodówka na razie pusta. Zajrzyj później"); return 1; } ost = d; H.hp = CLAMP(H.hp + 15, 0, H.mhp); sfx_play(SFX_HEAL); ui_toast("Zimne mleko i kawałek kiełbasy. Od razu lepiej"); return 1; }
    case CE_LUP: { if (szbyl(F, C.nr)) { ui_toast("Już przeszukane"); return 1; } int obcy = lok_intruz(F, 0), sp = lok_sprzedawca(F, F->it[C.nr].room); if (sp >= 0 ? lok_osoba_stan(sp) != 2 && lok_osoba_stan(sp) != 3 : !obcy && lok_domownicy(F, lok_nr(F, F->it[C.nr].room), NULL)) { ui_toast("Nie przy ludziach"); return 1; } if (F->it[C.nr].md == MD_SAFE || F->it[C.nr].md == MD_BIGSAFE) { lok_sejf(F, C.nr); return 1; } Sz.F = F; Sz.it = C.nr; Sz.t = 0.001f; W.vx = W.vz = 0; sfx_play(SFX_SLIDE); return 1; }
    case CE_RADIO: radio = !radio; if (radio) music_play("bar"); else music_play(S.maps[W.map].music); sfx_play(SFX_TICK); return 1;
    case CE_LAMPA: { int r = F->it[C.nr].room; F->zapal[r] = F->zapal[r] == 1 ? 2 : F->zapal[r] == 2 ? 1 : g_nightK > 0.35f ? 2 : 1; F->swiatlo = 0; sfx_play(SFX_TICK); return 1; }
    case CE_AUTOMAT: { if (H.gold < 1) { ui_toast("Nie masz drobnych"); return 1; } H.gold--; int a = rand() % 100, w = a < 2 ? 40 : a < 8 ? 10 : a < 28 ? 2 : 0; H.gold += w; sfx_play(w ? SFX_LEVEL : SFX_TICK); if (w) snprintf(b, sizeof b, "%s Wygrałeś $%d", w == 40 ? "Trzy siódemki!" : w == 10 ? "Trzy dzwonki!" : "Dwie wisienki.", w); else snprintf(b, sizeof b, "Cytryna, śliwka, cytryna. Nic"); ui_toast(b); return 1; }
    case CE_BILARD: { if (H.gold < 5) { ui_toast("Stawka to pięć dolarów"); return 1; } H.clock += 20; if (rand() % 100 < 47) { H.gold += 5; ui_toast("Ósemka do łuzy! Wygrałeś $5"); sfx_play(SFX_LEVEL); } else { H.gold -= 5; ui_toast("Bila zatańczyła na krawędzi. Przegrałeś $5"); sfx_play(SFX_CANCEL); } return 1; }
    case CE_PODNOSNIK: rk_podn_przelacz(); return 1; case CE_WINDA: winda_uzyj(C.nr); return 1;
    case CE_DRZWI: return lok_door_use();
  }
  return 0;
}
const char *lok_prompt(void) {
  static char b[200]; if (!Mi) return NULL; if (W.seated) { if (!J.F) return NULL; if (J.st == 1 || J.st == 2) return "Czekasz na zamówienie"; if (J.st == 3) { snprintf(b, sizeof b, "%s  \xe2\x80\x94  %s", DN[J.danie].na == NA_KAWA || DN[J.danie].na == NA_WHISKY || DN[J.danie].na == NA_PIWO ? "Pij" : "Jedz", DN[J.danie].n); return b; } return gastro() ? "Wstań   (R: zamów)" : J.F->P.r[J.room].type == PK_WIDOWNIA ? "Wstań   (R: seans)" : "Wstań"; }
  cel(); Pietro *F = C.F;
  switch (C.co) {
    case CE_OSOBA: { int s = lok_osoba_stan(C.nr), rola = 0; lok_osoba(1.30f, &rola, NULL, NULL, NULL, NULL); if (s == 1) return ""; if (s == 2) return rola == 1 ? "Zabierz utarg" : "Zabierz portfel"; char n[64]; lok_osoba_nazwa(C.nr, n, sizeof n); int t = F->P.r[C.room].type; const char *kto = rola != 1 ? n : t == PK_RECEPCJA ? "recepcja" : t == PK_RESTAURACJA ? "kelner" : t == PK_BAR ? "barman" : t == PK_SKLEP || t == PK_ODZIEZ || t == PK_TARG ? "sprzedawca" : t == PK_AUTA ? "sprzedawca aut" : t == PK_FRYZJER ? "fryzjer" : n; snprintf(b, sizeof b, "Rozmawiaj  \xe2\x80\x94  %s", kto); return b; }
    case CE_SIAD: return "Usiądź"; case CE_LOZKO: return lok_moje(F->D, F->f, lok_nr(F, C.room)) ? "Idź spać" : ""; case CE_SCHOWEK: return "Schowek"; case CE_SZAFA: return "Szafa  \xe2\x80\x94  ubrania, wystrój, sprzedaż"; case CE_LODOWKA: return "Zjedz coś";
    case CE_LUP: if (szbyl(F, C.nr)) return ""; if (F->it[C.nr].md == MD_SAFE || F->it[C.nr].md == MD_BIGSAFE) return "Otwórz sejf"; { int sp = lok_sprzedawca(F, F->it[C.nr].room); if (!lok_intruz(F, 0) && !(sp >= 0 && lok_osoba_stan(sp) >= 2) && (sp >= 0 || lok_domownicy(F, lok_nr(F, F->it[C.nr].room), NULL))) return ""; } snprintf(b, sizeof b, "Przeszukaj %s", szname(F->it[C.nr].md)); return b;
    case CE_WINDA: return winda_opis(C.nr); case CE_PODNOSNIK: return rk_podn_stan() ? "Opuść auto" : "Podnieś auto";
    case CE_RADIO: return radio ? "Wyłącz muzykę" : "Włącz muzykę"; case CE_LAMPA: return "Zapal albo zgaś światło"; case CE_AUTOMAT: return "Zagraj  \xe2\x80\x94  $1"; case CE_BILARD: return "Partia bilardu  \xe2\x80\x94  $5";
    case CE_AUTO: { VehInfo v; if (!cars_spec(Sal.typ[C.nr], &v)) return ""; snprintf(b, sizeof b, "%s  \xe2\x80\x94  $%d", v.name, v.price); return b; }
    case CE_DRZWI: { int s = lok_door(); if (s == 3) { int k; Pietro *Q = lok_drzwi_teraz(&k); return Q ? lok_opis(Q, k) : "Zamknięte"; } { int k; Pietro *Q = lok_drzwi_teraz(&k); if (Q && mz_regal(Q, k)) return s == 2 ? "Zasuń regał" : "Odsuń regał"; } return s == 2 ? "Zamknij drzwi" : "Otwórz drzwi"; }
  }
  return NULL;
}
int lok_klawisz_r(void) { if (!Mi || Z_zajety() || world_enemies_alive()) return 0; if (lok_door() != 3) return 0; int k; Pietro *F = lok_drzwi_teraz(&k); return F ? lok_wlam(F, k) : 0; }
int lok_busy(void) { return Z_zajety() || Sz.t > 0 || winda_zajeta(); }
int Z_zajety(void) { return lok_wlam_trwa(); }

/* ---------------------------------------------------------------- co krok i obraz */
void lok_akcje_update(void) {
  const float dt = 1 / 60.0f; stroj_update(); lok_dom_update(dt); if (!Mi) return; if (huk > 0) huk--; if (Lk.in < 0) { zbrodnia = 0; if (radio) { radio = 0; music_play(S.maps[W.map].music); } }
  if (Lk.in >= 0 && !radio && g_frame % 30 == 0) { const CBld *b = lok_b(&Lk.dom[Lk.in]); if (b->style == BS_RESORT && b->sign == SG_DANCE && lok_otwarte(PK_SALA, PR_HALA, NULL, NULL)) { radio = 1; music_play("bar"); } } /* orkiestra gra na żywo */
  lok_ludzie_update(dt); if (g_frame % 16 == 0) salon(); if (J.F && !W.seated) memset(&J, 0, sizeof J); jedzenie(dt);
  if (Sz.t > 0) { if (in.pressed[BTN_B] || !Sz.F->D) { Sz.t = 0; return; } if ((Sz.t += dt / 1.7f) >= 1) { Sz.t = 0; lup(Sz.F, Sz.it); } }
}
void lok_akcje_hud(void) { lok_wlam_hud(); winda_hud(); if (Sz.t > 0) { float w = 240, x = UI_W / 2 - w / 2, y = UI_H - 190; kxu_caps_c(FONT_BOLD, 13, UI_W / 2, y - 24, "Przeszukujesz", 0.16f, UI_CREAM); d2_rrect(x, y, w, 12, 6, 0xB0000000); d2_rrect_grad(x + 2, y + 2, (w - 4) * Sz.t, 8, 4, 0xFFF0C868, 0xFFB0802C); } }
void lok_akcje_reset(void) { for (int i = 0; i < Sal.n; i++) cars_remove(Sal.car[i]); Sal.b = -1; Sal.n = 0; memset(&J, 0, sizeof J); memset(&C, 0, sizeof C); C.kl = -1; Sz.t = 0; radio = 0; lok_ludzie_reset(); }

static GMesh nacz[NA_N], tresc[NA_N], tab; static int gotowe_;
static void buduj(void) {
  gotowe_ = 1; static MB m; const uint32_t BI = 0xFFF4F0E8;
#define TAL(R1) mb_paint(BI, L_PAINT); mb_cyl(&m, v3(0, 0, 0), (R1) * 0.62f, R1, 0.010f, 20, 3); mb_paint(0xFF8A2028, L_PAINT); mb_cyl(&m, v3(0, 0.0095f, 0), (R1) * 0.99f, (R1) * 0.99f, 0.001f, 20, 2); mb_paint(BI, L_PAINT); mb_cyl(&m, v3(0, 0.0100f, 0), (R1) * 0.93f, (R1) * 0.93f, 0.001f, 20, 2)
#define SZTU mb_paint(0xFFD0D0D0, L_METAL); mb_beam(&m, v3(-0.105f, 0.003f, -0.045f), v3(-0.105f, 0.003f, 0.05f), 0.0035f); mb_beam(&m, v3(0.105f, 0.003f, -0.045f), v3(0.105f, 0.003f, 0.05f), 0.0035f)
  for (int k = 0; k < NA_N; k++) {
    m.n = 0; float y = 0.011f;
    if (k == NA_ZUPA || k == NA_RYZ) { mb_paint(BI, L_PAINT); mb_cyl(&m, v3(0, 0, 0), 0.035f, 0.075f, 0.040f, 20, 1); SZTU; } else if (k == NA_KAWA || k == NA_WHISKY) { TAL(0.058f); mb_paint(BI, L_PAINT); mb_cyl(&m, v3(0, 0.010f, 0), 0.020f, 0.032f, 0.038f, 14, 1); mb_beam(&m, v3(0.030f, 0.036f, 0), v3(0.046f, 0.028f, 0), 0.004f); mb_beam(&m, v3(0.046f, 0.028f, 0), v3(0.028f, 0.018f, 0), 0.004f); } else if (k == NA_PIWO) { mb_paint(0xFFB8C8C0, L_PAINT); mb_cyl(&m, v3(0, 0, 0), 0.036f, 0.038f, 0.008f, 14, 3); for (int i = 0; i < 10; i++) { float a = i * 0.6283f; mb_beam(&m, v3(cosf(a) * 0.036f, 0, sinf(a) * 0.036f), v3(cosf(a) * 0.036f, 0.098f, sinf(a) * 0.036f), 0.003f); } mb_beam(&m, v3(0.038f, 0.08f, 0), v3(0.066f, 0.07f, 0), 0.006f); mb_beam(&m, v3(0.066f, 0.07f, 0), v3(0.062f, 0.026f, 0), 0.006f); mb_beam(&m, v3(0.062f, 0.026f, 0), v3(0.038f, 0.022f, 0), 0.006f); } else { TAL(k == NA_CIASTO ? 0.068f : 0.085f); SZTU; }
    nacz[k] = gm_upload(&m); m.n = 0;
    switch (k) {
      case NA_ZUPA: mb_paint(0xFFB8562A, L_PAINT); mb_cyl(&m, v3(0, 0.012f, 0), 0.045f, 0.066f, 0.020f, 18, 2); mb_paint(0xFF5A7A34, L_PAINT); for (int i = 0; i < 6; i++) mb_sphere(&m, v3(cosf(i * 1.1f) * 0.036f, 0.032f, sinf(i * 1.7f) * 0.036f), 0.006f, 0.003f, 0.006f, 6); break;
      case NA_MAKARON: mb_paint(0xFFE8C878, L_PAINT); for (int i = 0; i < 16; i++) { float a = i * 0.7f, r = 0.018f + (i % 4) * 0.010f; mb_beam(&m, v3(cosf(a) * r, y + 0.006f + (i % 3) * 0.006f, sinf(a) * r), v3(cosf(a + 1.6f) * r, y + 0.010f + (i % 2) * 0.008f, sinf(a + 1.6f) * r), 0.0042f); } mb_sphere(&m, v3(0, y, 0), 0.048f, 0.018f, 0.048f, 12); mb_paint(0xFFA82A1C, L_PAINT); mb_sphere(&m, v3(0, y + 0.012f, 0), 0.030f, 0.012f, 0.028f, 10); mb_paint(0xFF5A3420, L_PAINT); for (int i = 0; i < 3; i++) mb_sphere(&m, v3(cosf(i * 2.1f) * 0.018f, y + 0.024f, sinf(i * 2.1f) * 0.018f), 0.011f, 0.010f, 0.011f, 8); break;
      case NA_STEK: mb_paint(0xFF5A2E1C, L_PAINT); mb_sphere(&m, v3(-0.018f, y + 0.004f, 0.006f), 0.042f, 0.012f, 0.030f, 12); mb_paint(0xFF3A1C12, L_PAINT); for (int i = -1; i <= 1; i++) mb_beam(&m, v3(-0.045f, y + 0.0145f, i * 0.012f), v3(0.010f, y + 0.0145f, i * 0.012f + 0.010f), 0.002f); mb_paint(0xFFE8D088, L_PAINT); for (int i = 0; i < 4; i++) mb_sphere(&m, v3(0.042f + (i & 1) * 0.012f, y + 0.007f, -0.024f + i * 0.015f), 0.011f, 0.010f, 0.010f, 8); mb_paint(0xFF4A7A30, L_PAINT); for (int i = 0; i < 5; i++) mb_sphere(&m, v3(-0.02f + i * 0.011f, y + 0.005f, -0.042f), 0.007f, 0.007f, 0.007f, 6); break;
      case NA_KANAPKA: mb_paint(0xFFD8A860, L_PAINT); mb_rbox(&m, v3(-0.045f, y, -0.035f), v3(0.045f, y + 0.012f, 0.035f), 0.004f); mb_paint(0xFF9A3A34, L_PAINT); mb_box(&m, v3(-0.044f, y + 0.012f, -0.037f), v3(0.046f, y + 0.026f, 0.036f)); mb_paint(0xFF5A8A3A, L_PAINT); mb_box(&m, v3(-0.048f, y + 0.026f, -0.038f), v3(0.047f, y + 0.029f, 0.038f)); mb_paint(0xFFD8A860, L_PAINT); mb_rbox(&m, v3(-0.045f, y + 0.029f, -0.035f), v3(0.045f, y + 0.043f, 0.035f), 0.004f); break;
      case NA_CIASTO: mb_paint(0xFFE0B070, L_PAINT); mb_box(&m, v3(-0.034f, y, -0.024f), v3(0.030f, y + 0.012f, 0.024f)); mb_paint(0xFF8A1C28, L_PAINT); mb_box(&m, v3(-0.033f, y + 0.012f, -0.023f), v3(0.029f, y + 0.026f, 0.023f)); mb_paint(0xFFF8F0E0, L_PAINT); mb_box(&m, v3(-0.034f, y + 0.026f, -0.024f), v3(0.030f, y + 0.034f, 0.024f)); mb_paint(0xFFC02030, L_PAINT); mb_sphere(&m, v3(0, y + 0.040f, 0), 0.008f, 0.008f, 0.008f, 8); break;
      case NA_KAWA: mb_paint(0xFF3A2214, L_PAINT); mb_cyl(&m, v3(0, 0.014f, 0), 0.022f, 0.029f, 0.026f, 14, 2); break; case NA_WHISKY: mb_paint(0xFFB8702A, L_PAINT); mb_cyl(&m, v3(0, 0.014f, 0), 0.022f, 0.028f, 0.022f, 14, 2); break;
      case NA_PIWO: mb_paint(0xFFD89A2A, L_PAINT); mb_cyl(&m, v3(0, 0.008f, 0), 0.033f, 0.033f, 0.070f, 14, 0); mb_paint(0xFFF8F4E8, L_PAINT); mb_cyl(&m, v3(0, 0.078f, 0), 0.034f, 0.036f, 0.022f, 14, 2); break;
      case NA_RYZ: mb_paint(0xFFF4F0E4, L_PAINT); mb_sphere(&m, v3(0, 0.024f, 0), 0.062f, 0.026f, 0.062f, 14); mb_paint(0xFF8A4A24, L_PAINT); for (int i = 0; i < 6; i++) mb_sphere(&m, v3(cosf(i * 1.3f) * 0.028f, 0.046f, sinf(i * 1.9f) * 0.028f), 0.012f, 0.008f, 0.010f, 7); mb_paint(0xFF4A8A3A, L_PAINT); for (int i = 0; i < 5; i++) mb_sphere(&m, v3(cosf(i * 2.3f) * 0.036f, 0.043f, sinf(i * 1.4f) * 0.034f), 0.009f, 0.006f, 0.007f, 6); break;
      case NA_PIEROGI: for (int i = 0; i < 7; i++) { float a = i * 0.898f, q = i ? 0.045f : 0; mb_paint(0xFFF0DCB0, L_PAINT); mb_sphere(&m, v3(cosf(a) * q, y + 0.006f, sinf(a) * q), 0.021f, 0.011f, 0.014f, 8); mb_paint(0xFFB87838, L_PAINT); mb_sphere(&m, v3(cosf(a) * q, y + 0.016f, sinf(a) * q), 0.007f, 0.003f, 0.006f, 6); } break;
      case NA_RYBA: mb_paint(0xFFC8B088, L_PAINT); mb_sphere(&m, v3(0, y + 0.006f, 0.004f), 0.060f, 0.013f, 0.020f, 12); mb_box(&m, v3(0.052f, y + 0.002f, -0.012f), v3(0.074f, y + 0.008f, 0.020f)); mb_paint(0xFFE8D040, L_PAINT); mb_sphere(&m, v3(-0.02f, y + 0.008f, -0.036f), 0.014f, 0.006f, 0.012f, 8); break;
    }
    tresc[k] = gm_upload(&m);
  }
#undef TAL
#undef SZTU
  m.n = 0; mb_paint(0xFFF0E8D8, L_WOOD); mb_box(&m, v3(-0.33f, 0, -0.02f), v3(-0.29f, 1.02f, 0.02f)); mb_box(&m, v3(0.29f, 0, -0.02f), v3(0.33f, 1.02f, 0.02f)); mb_paint(0xFF24402E, L_PLASTER); P_.uvs = 0.6f; mb_box(&m, v3(-0.29f, 0.52f, -0.012f), v3(0.29f, 0.96f, 0.012f)); { int L; float uv[4]; if (street_sign_uv("FOR SALE", &L, uv)) { const float um = (uv[0] + uv[2]) * 0.5f; mb_paint(0xFFFFFFFF, L); for (int s = -1; s <= 1; s += 2) mb_quad(&m, v3(-0.27f * s, 0.68f, 0.014f * s), v3(0.27f * s, 0.68f, 0.014f * s), v3(0.27f * s, 0.81f, 0.014f * s), v3(-0.27f * s, 0.81f, 0.014f * s), um - 0.13f, uv[1], um + 0.13f, uv[3]); } } tab = gm_upload(&m);
}
void lok_akcje_draw(void) {
  if (!Mi) return; if (!gotowe_) buduj(); int cien = r_shadow_active();
  if (J.st == 3 && J.F && J.F->D && !cien) { float x, z; lok_wsp(J.F->D, J.x, J.z, &x, &z); int na = DN[J.danie].na; r_rooms_use(1); M4 m = m4_mul(m4_translate(x, lok_b(J.F->D)->y + J.y + 0.002f, z), m4_roty(lok_b(J.F->D)->yaw + J.F->sit[J.sit].yaw + PI_F)); r_draw(&nacz[na], &m, 0); float k = J.kesy / 5.0f, sk = 0.35f + 0.65f * k, q = na == NA_PIWO ? 1 : na == NA_ZUPA ? (0.034f + 0.032f * sk) / 0.0675f : na == NA_KAWA || na == NA_WHISKY ? 0.74f + 0.26f * sk : 0.45f + 0.55f * k; /* w miseczce im niżej, tym węziej */ if (J.kesy > 0) { M4 t = m4_mul(m, m4_scale(q, na == NA_PIWO || na == NA_ZUPA || na == NA_KAWA || na == NA_WHISKY ? sk : 0.6f + 0.4f * k, q)); r_draw(&tresc[na], &t, 0); } r_rooms_use(0); }
  for (int k = 0; k < NDOM; k++) { const Dom *D = &Lk.dom[k]; float x, z, y; if (!D->on || !lok_tablica(D, &x, &z, &y)) continue; M4 m = m4_mul(m4_translate(x, mi_ground(x, lok_b(D)->y + 1, z) - 0.03f, z), m4_roty(y)); r_draw(&tab, &m, 0); }
}
float lok_kes(void) { return J.bx > 0 ? sinf((0.55f - J.bx) / 0.55f * PI_F) : 0; } /* ukłon głowy przy jedzeniu */

/* ---------------------------------------------------------------- do testów: stań przed n-tym celem danego rodzaju w tym domu */
int lok_do(const char *co, int n, int typ) { /* typ: tylko w pokoju tego rodzaju albo -1 */
  static const char *const N[] = {"nic", "osoba", "siedzenie", "lozko", "lup", "schowek", "szafa", "radio", "lampa", "automat", "bilard", "auto", "drzwi", "lodowka"}; int k = -1, miesz = !strcmp(co, "mieszkanie"), obs = !strcmp(co, "obsluga"); for (int i = 0; i < 14; i++) if (!strcmp(N[i], miesz ? "drzwi" : obs ? "osoba" : co)) k = i; if (k < 0) return 0;
  float px = W.px, pz = W.pz, gy = W.gy, yaw = W.yaw; int byl[64], nb = 0;
  for (int e = 0; e < NPIE; e++) { Pietro *F = Lk.pie[e]; if (!F || !F->D || F->D != &Lk.dom[Lk.in < 0 ? 0 : Lk.in] || F->f != Lk.inf) continue;
    float x0 = F->P.x0, z0 = F->P.z0, x1 = F->P.x1, z1 = F->P.z1; for (float z = z0 + 0.25f; z < z1; z += 0.22f) for (float x = x0 + 0.25f; x < x1; x += 0.22f) {
      if (typ >= 0) { int r = kxho_at(&F->P, x, z); if (r < 0 || F->P.r[r].type != typ) continue; }
      float wx, wz, ax, az; lok_wsp(F->D, x, z, &wx, &wz); ax = wx; az = wz; float y = lok_b(F->D)->y + F->P.y; if (lok_resolve(&ax, &az, y, 0.21f), fabsf(ax - wx) + fabsf(az - wz) > 0.01f) continue; float g; if (!lok_ground(wx, y + 0.1f, wz, &g) || fabsf(g - y) > 0.06f) continue;
      for (int a = 0; a < 8; a++) { W.px = W.ppx = wx; W.pz = W.ppz = wz; W.gy = y; W.yaw = lok_b(F->D)->yaw + a * PI_F * 0.25f; C.kl = -1; cel(); if (C.co != k || (miesz && lok_door() != 3)) continue; if (obs) { int rola = 0; lok_osoba(1.30f, &rola, NULL, NULL, NULL, NULL); if (rola != 1) continue; } int jest = 0; for (int q = 0; q < nb; q++) jest |= byl[q] == C.nr; if (jest) continue; if (nb == n) { W.pitch = -0.1f; W.vx = W.vz = W.jumpY = 0; fprintf(stderr, "cel %s %d: pokoj %d\n", co, n, C.room); return 1; } if (nb < 64) byl[nb++] = C.nr; } } }
  W.px = W.ppx = px; W.pz = W.ppz = pz; W.gy = gy; W.yaw = yaw; fprintf(stderr, "BŁĄD: nie ma celu %s %d (znalezione %d)\n", co, n, nb); return 0;
}

int lok_var(const char *n, int *v) { if (winda_var(n, v)) return 1; /* dla testów: cel przed graczem, stolik, zamek, mieszkania */
  if (!strcmp(n, "cel")) { C.kl = -1; cel(); *v = C.co; return 1; }
  if (!strcmp(n, "stolik")) { *v = J.F ? 10 + J.st : 0; return 1; }
  if (!strcmp(n, "zamek")) { *v = lok_door(); return 1; }
  if (!strcmp(n, "wlasne")) { *v = garage_ile(); return 1; }
  if (!strcmp(n, "klucz_hotel")) { *v = lok_hotel_mam(); return 1; }
  if (!strcmp(n, "mieszkan")) { *v = lok_dom_ile(); return 1; }
  if (!strcmp(n, "pietro")) { *v = Lk.in < 0 ? -1 : Lk.inf; return 1; }
  if (!strcmp(n, "pokoj")) { int r = -1, k = lok_room(W.px, W.gy + 0.5f, W.pz, &r); *v = k >= 0 && r >= 0 ? Lk.pie[k]->P.r[r].type : -1; return 1; } /* rodzaj pokoju, w którym stoi gracz (PK_*) */
  if (!strcmp(n, "wytrych_trwa")) { *v = lok_wlam_trwa(); return 1; }
  return 0;
}
