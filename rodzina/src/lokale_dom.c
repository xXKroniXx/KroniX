/* Własne i cudze mieszkania w nowym mieście: pustostany na sprzedaż i wynajem, klucze, godziny otwarcia, pukanie, wytrych i łom, czynsze, hotel, zapis. */
#include "lokale_int.h"
#include "engine.h"
#include "assets.h"
#include "kx_ui.h"

enum { MAXM = 12, NPAM = 96 };
typedef struct { int b; short f, flat; u8 rent, lux, let; int price; unsigned styl; float x, y, z; char adr[48]; CarTrunk box; } Mie; /* rent: czynsz dzienny (0 = własność); let: dochód od lokatorów */
static Mie mie[MAXM]; static int nmie;
static struct { unsigned key; int day; u8 r; } pam[NPAM]; static int ipam; /* r: 1 wpuszczeni, 2 odmowa, 3 dosyć na dziś, 4 obrobione */
static struct { int b, f, flat, day; } hotel = {-1, 0, 0, 0};
static struct { int tryb, pk, pins; float sus, kt; LockGame lk; Pietro *F; int k; unsigned key; } Z; /* tryb: 1 wytrych, 2 jeszcze nie wiadomo, 3 łom, 4 sejf */
static struct { Pietro *F; int k, f, flat, kto; Osoba o[6]; int n; } K; /* drzwi, pod którymi stoimy */
static int dzien;

static int inv(const char *id) { int i = item_find(id); return i >= 0 ? H.inv[i] : 0; }
static void inv_add(const char *id, int n) { int i = item_find(id); if (i >= 0) H.inv[i] = CLAMP(H.inv[i] + n, 0, 99); }
static int var_of(const char *n) { int v = var_find(n, 0); return v >= 0 ? H.vars[v] : 0; }
static int noc(void) { int h = clock_hour(); return h >= 22 || h < 6; }
static void pamietaj(unsigned key, int r) { for (int i = 0; i < NPAM; i++) if (pam[i].key == key) { pam[i].day = H.day; pam[i].r = (u8)r; return; } pam[ipam].key = key; pam[ipam].day = H.day; pam[ipam].r = (u8)r; ipam = (ipam + 1) % NPAM; }
static int pamiec(unsigned key) { for (int i = 0; i < NPAM; i++) if (pam[i].key == key && (pam[i].r == 4 ? H.day - pam[i].day < 5 : pam[i].day == H.day)) return pam[i].r; return 0; }

/* ---------------------------------------------------------------- numery mieszkań: dom to jedno mieszkanie na wszystkich piętrach, pokój hotelowy jest osobny */
int lok_nr(const Pietro *F, int room) {
  if (room < 0) return 0; int p = F->D->prog; if (p == PR_DOM || p == PR_PARTER) return 1; if (p == PR_KAMIENICA) return F->flat[room];
  if (p == PR_HOTEL && F->P.r[room].type == PK_HOTELOWY) { int n = 0; for (int r = 0; r <= room; r++) n += F->P.r[r].type == PK_HOTELOWY; return n; } return 0;
}
static int pf(const Dom *D, int f) { return D->prog == PR_DOM || D->prog == PR_PARTER ? 0 : f; }
unsigned lok_klucz(const Dom *D, int f, int flat) { return lok_h(0x7a11u + (unsigned)D->b * 131u, (unsigned)(pf(D, f) * 32 + flat) + 3u) | 1; }
static int moje(int b, int f, int flat) { for (int i = 0; i < nmie; i++) if (mie[i].b == b && mie[i].f == f && mie[i].flat == flat) return i; return -1; }
int lok_moje(const Dom *D, int f, int flat) { if (flat && mz_matki(D, f, flat)) return 1; int i = flat ? moje(D->b, pf(D, f), flat) : -1; if (i >= 0) return !mie[i].let; return hotel.b == D->b && hotel.f == f && hotel.flat == flat && flat && (H.day < hotel.day || (H.day == hotel.day && clock_hour() < 12)) ? 2 : 0; }
static int na_sprzedaz(const Dom *D) { static const char *const M[] = {"willa_a", "willa_b", "apartament", "domek_jezioro", "bungalow", "dom_beverly", "czynszowka", "drewniak"}; int p = lok_b(D)->place; if (p < 0 || !Mi || p >= Mi->npl) return 0; const char *id = Mi->txt + Mi->pl[p].id; for (unsigned i = 0; i < sizeof M / sizeof *M; i++) if (!strcmp(id, M[i])) return 1; return 0; }
int lok_pusty(const Dom *D, int f, int flat) { /* wolne: nikt nie mieszka, można kupić albo wynająć */
  if (!flat || D->prog == PR_HOTEL || D->prog > PR_KAMIENICA) return 0; if (moje(D->b, pf(D, f), flat) >= 0) return 1; if (mz_gospodarz(D, f, flat)) return 0; if (na_sprzedaz(D)) return D->prog != PR_KAMIENICA || (D->wieza ? f == 5 && flat == 24 /* narożnik z widokiem na wodę */ : flat == 1); unsigned h = lok_h(lok_klucz(D, f, flat), 77) % 1000; return h < (D->prog == PR_KAMIENICA ? 90u : 45u);
}
static int moj_lok(const Pietro *F, int flat) { int i = flat ? moje(F->D->b, pf(F->D, F->f), flat) : -1; return i >= 0 && !mie[i].let ? i : -1; }
static int cena(const Dom *D) { /* rodzaj domu razy dzielnica */
  static const float KL[5] = {0.55f, 0.80f, 1.25f, 2.1f, 3.4f}; int st = lok_b(D)->style, kl = lok_b(D)->kl; float b = st == BS_MANSION ? 5200 : st == BS_VILLA ? 3400 : st == BS_CABIN ? 420 : st == BS_COTTAGE ? 760 : st == BS_FARMHOUSE ? 1200 : st == BS_BUNGALOW ? 1150 : st == BS_ROWHOUSE ? 1500 : D->wieza ? 880 : D->prog == PR_KAMIENICA ? 330 : 1500; return (int)(b * KL[kl > 4 ? 4 : kl] / 10) * 10 + (int)(D->h % 9) * 10;
}
static int czynsz(int c) { return CLAMP(c / 110, 2, 90); }
void lok_adres(const Dom *D, char *o, int n) { const CBld *b = lok_b(D); float x, z; lok_wsp(D, D->dx, b->fd * 0.5f + 2.5f, &x, &z); const char *s = mi_street(x, z, 0); int nr = (int)(fabsf(sinf(b->yaw)) > 0.7f ? b->cz : b->cx) * 2 + (b->yaw > 0.1f ? 1 : 0); if (s) snprintf(o, (size_t)n, "%d %s", nr, s); else snprintf(o, (size_t)n, "%s", mi_zone_name(x, z) ? mi_zone_name(x, z) : "Chicago"); }
static const char *rodzaj(const Dom *D) { switch (lok_b(D)->style) { case BS_MANSION: return "Rezydencja"; case BS_VILLA: return "Willa"; case BS_CABIN: return "Chata"; case BS_COTTAGE: return "Domek"; case BS_FARMHOUSE: return "Dom na wsi"; case BS_BUNGALOW: return "Bungalow"; case BS_ROWHOUSE: return "Kamieniczka"; default: return D->prog == PR_KAMIENICA ? "Mieszkanie" : "Dom"; } }
void lok_wystroj(const Dom *D, int f, int *kl, unsigned *h) { for (int i = 0; i < nmie; i++) if (mie[i].b == D->b && mie[i].f == pf(D, f)) { if (mie[i].lux && *kl < 3) *kl = 3; *h ^= mie[i].styl * 7919u; return; } }

/* ---------------------------------------------------------------- drzwi: którego mieszkania pilnują i czy są na klucz */
static int drzwi_nr(const Pietro *F, int k) {
  const KxhoHole *o = &F->P.o[k]; int p = F->D->prog; if (F->wej[k]) return F->wej[k]; if (o->r1 < 0) return p == PR_DOM || p == PR_PARTER ? 1 : 0;
  if (p == PR_HOTEL) { int a = F->P.r[o->r0].type == PK_HOTELOWY, b = F->P.r[o->r1].type == PK_HOTELOWY; if (a != b) return lok_nr(F, a ? o->r0 : o->r1); } return 0;
}
static int publiczne(const Pietro *F, int k) { return F->P.o[k].r1 < 0 && F->D->prog >= PR_SKLEPY ? F->P.r[F->P.o[k].r0].type : 0; }
static int na_klucz(const Pietro *F, int k) { /* 1 zamknięte dla nas, 0 otwarte */
  int fl = drzwi_nr(F, k), t; if (fl) return !(lok_moje(F->D, F->f, fl) || (pamiec(lok_klucz(F->D, F->f, fl)) == 1)); t = publiczne(F, k); if (t) return !lok_otwarte(t, F->D->prog, NULL, NULL);
  const KxhoHole *o = &F->P.o[k]; if (o->r1 >= 0) { int a = F->P.r[o->r0].type, b = F->P.r[o->r1].type; if (a == PK_CELA || b == PK_CELA || a == PK_SKARBIEC || b == PK_SKARBIEC) return 1; } return 0;
}
static int po_srodku(const Pietro *F, int k) { /* gracz stoi po zamkniętej stronie, więc sam sobie otworzy */
  const KxhoHole *o = &F->P.o[k]; float lx, lz; lok_lok(F->D, W.px, W.pz, &lx, &lz); int r = kxho_at(&F->P, lx, lz); if (o->r1 < 0) return r >= 0; int fl = drzwi_nr(F, k); if (fl) return r >= 0 && lok_nr(F, r) == fl; int t = r >= 0 ? F->P.r[r].type : 0; return t == PK_CELA || t == PK_SKARBIEC;
}
void lok_zamki(Pietro *F) { for (int k = 0; k < F->P.no; k++) { if (F->P.o[k].kind != KXHO_DOOR || F->klucz[k] == 2) continue; int z = na_klucz(F, k); if (z && !F->klucz[k] && F->tgt[k] == 0) F->klucz[k] = 1; else if (z && !F->klucz[k] && publiczne(F, k) && Lk.in < 0) { F->tgt[k] = 0; } else if (!z) F->klucz[k] = 0; } }
int lok_zamkniete(Pietro *F, int k) { return F->klucz[k] == 1 && !po_srodku(F, k); }
int lok_intruz(const Pietro *F, int flat) { /* gracz jest tam, gdzie go nie proszono */
  if (Lk.in < 0 || &Lk.dom[Lk.in] != F->D || Lk.inf != F->f) return 0; float lx, lz; lok_lok(F->D, W.px, W.pz, &lx, &lz); int r = kxho_at(&F->P, lx, lz); if (r < 0) return 0; int nr = lok_nr(F, r); (void)flat;
  if (nr) return !lok_moje(F->D, F->f, nr) && !lok_pusty(F->D, F->f, nr) && pamiec(lok_klucz(F->D, F->f, nr)) != 1; int t = F->P.r[r].type; if (t == PK_CELA || t == PK_SKARBIEC) return 1; if (F->D->prog >= PR_SKLEPY && t >= PK_SKLEP) return !lok_otwarte(t == PK_ZAPLECZE || t == PK_WC ? F->P.r[0].type : t, F->D->prog, NULL, NULL); return 0;
}
int lok_okradzione(const Pietro *F, int it, int teraz) { unsigned k = lok_h((unsigned)F->D->b * 97u + (unsigned)F->f, (unsigned)it + 501u) | 1; if (teraz) pamietaj(k, 4); return teraz || pamiec(k) == 4; }

/* ---------------------------------------------------------------- pukanie, oglądanie, kupno */
static void nazwisko(const Osoba *o, char *b, int n) { const char *a, *c; people_names(o, &a, &c); snprintf(b, (size_t)n, "%s %s", a, c); }
static void zza_drzwi(const Osoba *o, const char *ln) { char b[64]; nazwisko(o, b, sizeof b); people_say(b, ln); }
static void wpusc(void) { K.F->klucz[K.k] = 0; pamietaj(lok_klucz(K.F->D, K.f, K.flat), 1); lok_door_use(); }
static int dodaj(int rent, int price) {
  if (nmie >= MAXM) { ui_toast("Masz już dość adresów"); return 0; } const Dom *D = K.F->D; Mie *m = &mie[nmie++]; memset(m, 0, sizeof *m); m->b = D->b; m->f = (short)pf(D, K.f); m->flat = (short)K.flat; m->rent = (u8)rent; m->price = price; m->lux = lok_b(D)->kl >= 3; lok_wsp(D, D->dx, lok_b(D)->fd * 0.5f + 0.8f, &m->x, &m->z); m->y = lok_b(D)->y; lok_adres(D, m->adr, sizeof m->adr);
  K.F->klucz[K.k] = 0; sfx_play(SFX_LEVEL); autosave_request(); return 1;
}
static void oferta_cb(int k) { int c = cena(K.F->D), r = czynsz(c); if (k == 0) { ui_toast("Dozorca otwiera. Proszę się rozejrzeć"); K.F->klucz[K.k] = 0; pamietaj(lok_klucz(K.F->D, K.f, K.flat), 1); lok_door_use(); } if (k == 1 && dodaj(r, c)) { H.gold -= r; ui_toast("Wynajęte. Czynsz schodzi co rano, klucze są twoje"); lok_door_use(); } if (k == 2 && dodaj(0, c)) { H.gold -= c; ui_toast("Kupione! Klucze są twoje"); lok_door_use(); } }
static void oferta(void) {
  static char a[64], b[64], t[220], adr[64]; const Dom *D = K.F->D; int c = cena(D), r = czynsz(c); lok_adres(D, adr, sizeof adr); static const char *const OK[5] = {"Skromnie, ale sucho i ciepło.", "Czysto, cicha klatka, dobrzy sąsiedzi.", "Porządna okolica, przystanek dwa kroki stąd.", "Dębowe parkiety, marmur w łazience, ogród.", "Najlepszy adres w mieście. Takich się nie ogłasza w gazecie."};
  snprintf(a, sizeof a, "Wynajmij ($%d dziennie)", r); snprintf(b, sizeof b, "Kup na własność ($%d)", c); snprintf(t, sizeof t, "%s, %s. %s", rodzaj(D), adr, OK[lok_b(D)->kl > 4 ? 4 : lok_b(D)->kl]); const char *o[4] = {"Obejrzyj", a, b, "Odejdź"};
  script_ask("Pośrednik", -1, t, o, 1u | (unsigned)(H.gold >= r) << 1 | (unsigned)(H.gold >= c) << 2 | 8u, 4, oferta_cb);
}
static void prog_cb(int k) { /* 0 gość, 1 butelka, 2 kwiaty, 3 pomyłka */
  const Osoba *o = &K.o[K.kto]; unsigned key = lok_klucz(K.F->D, K.f, K.flat), h = lok_h(o->seed, (unsigned)H.day * 3u + 1u); int slawa = tycoon_active() ? tycoon_fame() : 0, st = stroj_klasa(), kl = K.F->kl; int sz = 24 + slawa / 2 + (st - kl) * 12;
  if (k == 0) { if ((int)(h % 100) < sz && !noc()) { zza_drzwi(o, slawa > 40 ? "Panie Vitale! Proszę, proszę do środka." : "No dobrze, proszę wejść. Tylko buty wytrzeć."); wpusc(); } else { pamietaj(key, 2); zza_drzwi(o, noc() ? "O tej porze? Proszę przyjść za dnia." : st + 1 < kl ? "Wejście dla dostawców jest z tyłu. Do widzenia." : "Obcych nie wpuszczam. Do widzenia."); sfx_play(SFX_DOORSHUT); } }
  else if (k == 1) { const char *it = inv("whisky") ? "whisky" : "gin"; int d = item_find(it), pr = d >= 0 ? S.items[d].price * 3 / 2 + (int)(h % 4) : 0; if (o->job != J_PENSIONER && h % 100 < 62) { inv_add(it, -1); H.gold += pr; char b[80]; snprintf(b, sizeof b, "Sprzedałeś butelkę za $%d", pr); ui_toast(b); sfx_play(SFX_OK); zza_drzwi(o, "Ciszej! Dawaj pan, i nikt nic nie widział."); } else { zza_drzwi(o, "Alkohol?! W tym domu? Zaraz zawołam policjanta!"); if (h % 3 == 0) law_report(CR_BURGLARY, 6); } pamietaj(key, 3); }
  else if (k == 2) { inv_add("kwiaty", -1); zza_drzwi(o, "Och, kwiaty? Od lat nikt... Proszę wejść, zaraz nastawię kawę."); wpusc(); }
}
int lok_pukaj(Pietro *F, int k) { /* E na zamkniętych drzwiach */
  int fl = drzwi_nr(F, k), t = publiczne(F, k); K.F = F; K.k = k; K.f = F->f; K.flat = fl;
  if (t) { int a, b; lok_otwarte(t, F->D->prog, &a, &b); char q[96]; snprintf(q, sizeof q, "Zamknięte. Otwarte %d:00–%d:00", a, b); ui_toast(q); sfx_play(SFX_LOCK); return 1; }
  if (!fl) { ui_toast("Zamknięte na klucz"); sfx_play(SFX_LOCK); return 1; }
  if (F->D->prog == PR_HOTEL) { ui_toast(lok_rodzina(F->D, F->f, fl, K.o) ? "„Nie przeszkadzać”. Klucze ma recepcja" : "Pokój wolny. Klucze ma recepcja"); sfx_play(SFX_BLOCK); return 1; }
  if (lok_pusty(F->D, F->f, fl)) { int i = moje(F->D->b, pf(F->D, F->f), fl); if (i >= 0) { ui_toast("Mieszkają tu twoi lokatorzy"); return 1; } oferta(); return 1; }
  sfx_play(SFX_BLOCK); K.n = lok_rodzina(F->D, F->f, fl, K.o); int dom = 0, up = -1; for (int i = 0; i < K.n; i++) if (people_at(&K.o[i]) == AT_HOME) { dom++; if (up < 0 && !people_asleep(&K.o[i]) && K.o[i].job != J_KID) up = i; }
  if (!dom) { ui_toast("Cisza. Nikogo nie ma w domu"); return 1; } int r = pamiec(lok_klucz(F->D, F->f, fl)); if (up < 0) { zza_drzwi(&K.o[0], "Kto tam?! Ludzie śpią! Idź pan, bo zawołam policję."); return 1; }
  if (r == 2 || r == 3) { zza_drzwi(&K.o[up], r == 2 ? K.o[up].sex ? "Już mówiłam: nie." : "Już mówiłem: nie." : "Dziś już wystarczy. Proszę iść."); return 1; }
  K.kto = up; char nm[64]; nazwisko(&K.o[up], nm, sizeof nm); static const char *const HI[4] = {"Słucham? Pan do kogo?", "Tak? Jeśli z opłatą za węgiel, to jutro.", "Kto tam? Aha. Czego pan szuka?", "Nic nie kupuję, nic nie podpisuję."};
  const char *o[4] = {"Mogę wejść na chwilę?", "Mam coś mocniejszego na sprzedaż.", "Proszę, to dla pani domu. (kwiaty)", "Pomyłka, przepraszam."}; script_ask(nm, -1, HI[lok_h(K.o[up].seed, (unsigned)H.clock) % 4], o, 1u | (unsigned)(inv("whisky") || inv("gin")) << 1 | (unsigned)(inv("kwiaty") > 0) << 2 | 8u, 4, prog_cb); return 1;
}
const char *lok_opis(Pietro *F, int k) { /* podpis pod drzwiami */
  static char b[190]; int fl = drzwi_nr(F, k), t = publiczne(F, k); char a[64]; const char *hint = inv("lom") > 0 ? "   (R: wytrych, przytrzymaj: łom)" : "   (R: wytrych)";
  if (t) { int o, c; lok_otwarte(t, F->D->prog, &o, &c); snprintf(b, sizeof b, "Zamknięte  \xe2\x80\x94  otwarte %d:00–%d:00%s", o, c, hint); return b; } if (!fl) { snprintf(b, sizeof b, "Zamknięte na klucz%s", hint); return b; }
  if (F->D->prog == PR_HOTEL) { snprintf(b, sizeof b, "Pokój %d%02d%s", F->f + 1, fl, hint); return b; } if (lok_pusty(F->D, F->f, fl) && moje(F->D->b, pf(F->D, F->f), fl) < 0) { snprintf(b, sizeof b, "%s do wzięcia  \xe2\x80\x94  $%d albo $%d dziennie", rodzaj(F->D), cena(F->D), czynsz(cena(F->D))); return b; }
  Osoba o[6]; int n = lok_rodzina(F->D, F->f, fl, o); const char *sn = "", *fn = ""; if (n) people_names(&o[0], &fn, &sn); if (mz_gospodarz(F->D, F->f, fl)) sn = mz_gospodarz(F->D, F->f, fl); lok_adres(F->D, a, sizeof a); if (F->D->prog == PR_KAMIENICA) snprintf(b, sizeof b, "Zapukaj  \xe2\x80\x94  mieszkanie %d, %s%s", F->f * 2 + fl - (fl > 2 ? F->f * 2 : 0), sn, hint); else snprintf(b, sizeof b, "Zapukaj  \xe2\x80\x94  %s, %s%s", sn, a, hint); return b;
}

/* ---------------------------------------------------------------- wytrych, łom, sejf */
static int szczebli(const Pietro *F, int k) { int t = publiczne(F, k); if (t) return t == PK_BANK ? 5 : 4; if (!drzwi_nr(F, k)) return 5; return F->kl >= 3 ? 4 : F->D->prog == PR_KAMIENICA ? 2 + (int)(F->D->h % 2) : 3; }
static void wytrych(int pins, const char *co) { lock_begin(&Z.lk, pins, inv("wytrychy") > 0 || var_of("ZAMKI_NAUKA"), co); if (var_of("ZAMKI_NAUKA")) Z.lk.sp *= 0.85f; W.vx = W.vz = 0; }
int lok_wlam(Pietro *F, int k) { if (Z.tryb || g_autoplay || F->klucz[k] != 1) return 0; Z.F = F; Z.k = k; Z.pins = szczebli(F, k); Z.sus = 0; Z.kt = 0; W.vx = W.vz = 0; if (inv("lom") > 0) Z.tryb = 2; else { Z.tryb = 1; wytrych(Z.pins, "Zamek w drzwiach"); } return 1; }
void lok_sejf(Pietro *F, int it) { if (Z.tryb || g_autoplay) return; Z.F = F; Z.k = it; Z.sus = 0; Z.tryb = 4; wytrych(5, "Sejf"); }
static int uszy(void) { Osoba o[6]; int h = 0, fl = drzwi_nr(Z.F, Z.k), n = fl ? lok_rodzina(Z.F->D, Z.F->f, fl, o) : 0; for (int i = 0; i < n; i++) if (people_at(&o[i]) == AT_HOME) h += people_asleep(&o[i]) ? 1 : 3; return h; }
static int przylapany(void) { if (Z.sus < 1) return 0; ui_toast(Z.tryb == 3 ? "Ktoś zobaczył, jak wyważasz drzwi!" : "Ktoś cię zauważył przy zamku!"); law_crime(CR_BURGLARY, W.px, W.pz); if (Z.tryb == 3) while (lom_step(1, 0) >= 0) {} Z.tryb = 0; return 1; }
static void puscilo(void) { int t = Z.tryb; Z.tryb = 0; if (t == 4) { lok_sejf_otwarty(Z.F, Z.k); return; } Z.F->klucz[Z.k] = 2; if (t == 3) { Z.F->tgt[Z.k] = 1.45f; sfx_play(SFX_BURST); lok_strzal(); } else { sfx_play(SFX_LOCKOK); lok_door_use(); } }
int lok_wlam_trwa(void) { return Z.tryb; }
static void wlam_krok(float dt) {
  if (!Z.F->D || !Z.F->gotowe) { Z.tryb = 0; return; } int ulica = Lk.in < 0; static float t; static int widzi;
  if (Z.tryb == 2) { if (!in.held[BTN_RELOAD]) { Z.tryb = 1; wytrych(Z.pins, "Zamek w drzwiach"); } else if ((Z.kt += dt) > 0.24f) { Z.tryb = 3; if (!lom_begin(Z.pins <= 2 ? 2 : Z.pins <= 4 ? 3 : 4)) { Z.tryb = 1; wytrych(Z.pins, "Zamek w drzwiach"); } } return; }
  if (Z.tryb == 3) { int r = lom_step(dt, in.held[BTN_RELOAD] && !in.pressed[BTN_B]); if (r < 0) { Z.tryb = 0; return; } if (r >= 1) Z.sus = fminf(1, Z.sus + (ulica ? (streetlife_witness(W.px, W.pz, g_nightK > 0.5f ? 9.0f : 14.0f) ? 0.34f : 0) : 0.07f * uszy())); if (przylapany()) return; if (r == 2) puscilo(); return; }
  int r = lock_step(&Z.lk, dt); if (Z.tryb == 4) { if (r == LOCK_QUIT) Z.tryb = 0; if (r == LOCK_OPEN) puscilo(); return; }
  if (ulica) { if ((t -= dt) <= 0) { t = 0.4f; widzi = streetlife_witness(W.px, W.pz, g_nightK > 0.5f ? 6.0f : 9.0f); } Z.sus = CLAMP(Z.sus + (widzi ? dt * 0.09f : -dt * 0.05f) + (r == LOCK_SLIP ? 0.04f : 0), 0, 1); } else if (r == LOCK_SLIP) Z.sus = fminf(1, Z.sus + 0.05f * uszy());
  if (przylapany()) return; if (r == LOCK_QUIT) Z.tryb = 0; if (r == LOCK_OPEN) puscilo();
}
void lok_wlam_hud(void) {
  if (!Z.tryb) return; float x = UI_W / 2 - 110, y = UI_H - 336; if (Z.sus > 0.02f) { d2_rrect(x, y, 220, 10, 5, 0xB0000000); d2_rrect(x + 2, y + 2, 216 * Z.sus, 6, 3, kxu_mix(UI_GOLD, 0xFFD03A2A, Z.sus)); kxu_caps_c(FONT_BOLD, 11, UI_W / 2, y - 14, Lk.in < 0 ? "Podejrzenia" : "Hałas", 0.16f, UI_CREAM); } if (Z.tryb == 1 || Z.tryb == 4) lock_hud(&Z.lk, "E|zablokuj zapadkę|Esc|odejdź");
}

/* ---------------------------------------------------------------- gospodarstwo: szafa we własnym mieszkaniu */
static int tu(void) { if (Lk.in < 0) return -1; float lx, lz; Pietro *F = NULL; for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D == &Lk.dom[Lk.in] && Lk.pie[i]->f == Lk.inf) F = Lk.pie[i]; if (!F) return -1; lok_lok(F->D, W.px, W.pz, &lx, &lz); return moj_lok(F, lok_nr(F, kxho_at(&F->P, lx, lz))); }
int lok_dom_tu(void) { return tu() + 1; }
static void od_nowa(void) { /* pokoje na nowo; gracz staje przy drzwiach, bo w dawnym miejscu mógł stanąć mebel */
  const int b = Lk.in >= 0 ? Lk.dom[Lk.in].b : -1, f = Lk.inf; float x = W.px, z = W.pz; g_fade = 255; g_autofade = 1; lok_reset(); lok_sync(x, z);
  for (int i = 0; i < NPIE; i++) { const Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe || F->D->b != b || F->f != f) continue; int best = -1; float bd = 1e9f, lx, lz; lok_lok(F->D, x, z, &lx, &lz); int q0 = -1;
    for (int k = 0; k < F->P.no; k++) { const KxhoHole *o = &F->P.o[k]; if (o->kind != KXHO_DOOR || o->r0 < 0) continue; float m = (o->a + o->b) * 0.5f, dx = o->side < 2 ? m : o->p, dz = o->side < 2 ? o->p : m; for (int s = -1; s <= 1; s += 2) { float ex = dx + (o->side < 2 ? 0 : s * 0.42f), ez = dz + (o->side < 2 ? s * 0.42f : 0); int r = kxho_at(&F->P, ex, ez); if (r < 0 || !lok_moje(F->D, f, lok_nr(F, r))) continue; float d = hypotf(ex - lx, ez - lz); if (d < bd) { bd = d; best = k; q0 = s; } } }
    if (best >= 0) { const KxhoHole *o = &F->P.o[best]; float m = (o->a + o->b) * 0.5f; lok_wsp(F->D, o->side < 2 ? m : o->p + q0 * 0.42f, o->side < 2 ? o->p + q0 * 0.42f : m, &x, &z); W.px = W.ppx = x; W.pz = W.ppz = z; W.vx = W.vz = 0; } }
}
static void szafa_cb(int k) {
  int i = tu(); if (i < 0) return; Mie *m = &mie[i]; int zw = m->price * 7 / 10, inc = CLAMP(m->price / 90, 2, 120);
  if (k == 0) stroj_szafa(); else if (k == 1) { H.gold -= 40; m->styl++; od_nowa(); ui_toast("Nowe tapety i meble"); } else if (k == 2) { H.gold -= 350; m->lux = 1; m->styl++; od_nowa(); ui_toast("Parkiet, jedwabne tapety, mahoń. Tak się mieszka"); }
  else if (k == 3) { m->let = (u8)inc; ui_toast("Lokatorzy wprowadzą się jutro. Czynsz przychodzi co rano"); }
  else if (k == 4) { if (!m->rent) H.gold += zw; for (int q = 0; q < TRUNK_N; q++) if (m->box.it[q].n > 0 && m->box.it[q].id >= 0) H.inv[m->box.it[q].id] = CLAMP(H.inv[m->box.it[q].id] + m->box.it[q].n, 0, 99); H.gold += m->box.cash; for (int q = 1; q < WPN_COUNT; q++) if (m->box.wpn[q]) { H.hasWpn[q] = 1; H.ammo[q] += m->box.ammo[q]; } ui_toast(m->rent ? "Umowa rozwiązana" : "Sprzedane. Rzeczy ze schowka masz przy sobie"); memmove(m, m + 1, sizeof *m * (size_t)(nmie - i - 1)); nmie--; autosave_request(); }
}
void lok_szafa(void) {
  int i = tu(); if (i < 0) return; Mie *m = &mie[i]; static char b[64], c[64], d[64], t[180]; snprintf(b, sizeof b, "%s", m->lux ? "Najlepszy standard już jest" : "Urządź na bogato ($350)"); snprintf(c, sizeof c, "Wpuść lokatorów (+$%d dziennie)", CLAMP(m->price / 90, 2, 120)); snprintf(d, sizeof d, m->rent ? "Wypowiedz umowę" : "Sprzedaj (+$%d)", m->price * 7 / 10); snprintf(t, sizeof t, "%s. %s", m->adr, m->rent ? "Wynajmowane, czynsz schodzi co rano." : "Twoja własność.");
  const char *o[6] = {"Przebierz się", "Zmień wystrój ($40)", b, c, d, "Nic nie zmieniaj"}; script_ask("Gospodarstwo", -1, t, o, 1u | (unsigned)(H.gold >= 40) << 1 | (unsigned)(H.gold >= 350 && !m->lux) << 2 | (unsigned)!m->rent << 3 | 48u, 6, szafa_cb);
}
int lok_schowek(void) { int i = tu(); if (i < 0) return 0; stash_open(&mie[i].box, "Schowek w komodzie"); return 1; }

/* ---------------------------------------------------------------- hotel */
int lok_hotel(const Pietro *F) { /* wynajmuje pierwszy wolny pokój; 0 = komplet */
  static Pietro Q; static Dom D; memcpy(&D, F->D, sizeof D); Osoba o[6]; for (int f = 1; f < D.nfl && f < 8; f++) { memset(Q.flat, 0, sizeof Q.flat); if (!lok_plan(&D, &Q, f)) continue; Q.D = &D; Q.f = f; for (int r = 0; r < Q.P.nr; r++) if (Q.P.r[r].type == PK_HOTELOWY) { int nr = lok_nr(&Q, r); if (lok_rodzina(&D, f, nr, o)) continue; hotel.b = D.b; hotel.f = f; hotel.flat = nr; hotel.day = H.day + 1; char b[110]; snprintf(b, sizeof b, "Klucz do pokoju %d%02d: piętro %d. Doba kończy się jutro w południe", f + 1, nr, f); ui_toast(b); sfx_play(SFX_LOCKOK); return 1; } } return 0;
}
int lok_hotel_mam(void) { return hotel.day > 0 && hotel.day >= H.day; }

/* ---------------------------------------------------------------- co krok */
static void nowy_dzien(void) {
  int pay = 0, inc = 0; char b[128]; for (int i = 0; i < nmie; i++) { if (mie[i].let) inc += mie[i].let; if (!mie[i].rent) continue; if (H.gold >= mie[i].rent) { H.gold -= mie[i].rent; pay += mie[i].rent; continue; } if (tu() == i) continue; snprintf(b, sizeof b, "Zaległy czynsz: %s. Dozorca wymienił zamki", mie[i].adr); ui_toast(b); memmove(&mie[i], &mie[i + 1], sizeof *mie * (size_t)(nmie - i - 1)); nmie--; i--; }
  H.gold += inc; if ((inc || pay) && !wyrok_active()) { if (inc && pay) snprintf(b, sizeof b, "Mieszkania: lokatorzy +$%d, czynsze -$%d", inc, pay); else snprintf(b, sizeof b, inc ? "Lokatorzy zapłacili czynsz: +$%d" : "Zapłacony czynsz za mieszkania: -$%d", inc ? inc : pay); ui_toast(b); }
}
void lok_dom_update(float dt) {
  if (dzien != H.day) { if (dzien && H.day > dzien) for (int k = dzien; k < H.day && k < dzien + 3; k++) nowy_dzien(); dzien = H.day; } if (Z.tryb) wlam_krok(dt);
  if (!Mi) return; static int t; if (t++ % 20 == 0) for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D && Lk.pie[i]->gotowe) lok_zamki(Lk.pie[i]);
}
/* tabliczka przed domem na sprzedaż: przy ścieżce, po stronie bez drzwi */
int lok_tablica(const Dom *D, float *x, float *z, float *yaw) { if ((D->prog != PR_DOM && D->prog != PR_PARTER) || !lok_pusty(D, 0, 1) || moje(D->b, 0, 1) >= 0) return 0; const CBld *b = lok_b(D); lok_wsp(D, D->dx + 0.85f, b->fd * 0.5f + 1.35f, x, z); *yaw = b->yaw; return 1; }

/* ---------------------------------------------------------------- zapis */
void lok_dom_new(void) { nmie = 0; memset(mie, 0, sizeof mie); memset(pam, 0, sizeof pam); memset(&Z, 0, sizeof Z); hotel.b = -1; dzien = 0; }
void lok_dom_save(FILE *f) {
  for (int i = 0; i < nmie; i++) { const Mie *m = &mie[i]; fprintf(f, "mieszk %d %d %d %d %d %d %d %u %.2f %.2f %.2f %d %s\n", m->b, m->f, m->flat, m->rent, m->lux, m->let, m->price, m->styl, m->x, m->y, m->z, m->box.cash, m->adr); for (int k = 0; k < TRUNK_N; k++) if (m->box.it[k].n > 0) fprintf(f, "mieszkit %d %s %d\n", i, S.items[m->box.it[k].id].id, m->box.it[k].n); for (int k = 1; k < WPN_COUNT; k++) if (m->box.wpn[k]) fprintf(f, "mieszkwpn %d %d %d\n", i, k, m->box.ammo[k]); }
  for (int i = 0; i < NPAM; i++) if (pam[i].key && H.day - pam[i].day < 5) fprintf(f, "pamiec %u %d %d\n", pam[i].key, pam[i].day, pam[i].r); if (hotel.b >= 0 && H.day <= hotel.day) fprintf(f, "pokoj %d %d %d %d\n", hotel.b, hotel.f, hotel.flat, hotel.day);
}
int lok_dom_load(const char *l) {
  int a, b, c, d, e, g, p, cash, off = 0; unsigned s; float x, y, z; char id[32];
  if (!strncmp(l, "mieszk ", 7)) { if (nmie < MAXM && sscanf(l + 7, "%d %d %d %d %d %d %d %u %f %f %f %d %n", &a, &b, &c, &d, &e, &g, &p, &s, &x, &y, &z, &cash, &off) >= 12) { Mie *m = &mie[nmie++]; memset(m, 0, sizeof *m); m->b = a; m->f = (short)b; m->flat = (short)c; m->rent = (u8)d; m->lux = (u8)e; m->let = (u8)g; m->price = p; m->styl = s; m->x = x; m->y = y; m->z = z; m->box.cash = cash; if (off) { snprintf(m->adr, sizeof m->adr, "%s", l + 7 + off); m->adr[strcspn(m->adr, "\r\n")] = 0; } } return 1; }
  if (!strncmp(l, "mieszkit ", 9)) { if (sscanf(l + 9, "%d %31s %d", &a, id, &b) == 3 && a >= 0 && a < nmie && (c = item_find(id)) >= 0) for (int k = 0; k < TRUNK_N; k++) if (mie[a].box.it[k].n <= 0) { mie[a].box.it[k].id = (short)c; mie[a].box.it[k].n = (short)b; break; } return 1; }
  if (!strncmp(l, "mieszkwpn ", 10)) { if (sscanf(l + 10, "%d %d %d", &a, &b, &c) == 3 && a >= 0 && a < nmie && b > 0 && b < WPN_COUNT) { mie[a].box.wpn[b] = 1; mie[a].box.ammo[b] = (short)c; } return 1; }
  if (!strncmp(l, "pamiec ", 7)) { if (sscanf(l + 7, "%u %d %d", &s, &a, &b) == 3) { pam[ipam].key = s; pam[ipam].day = a; pam[ipam].r = (u8)b; ipam = (ipam + 1) % NPAM; } return 1; }
  if (!strncmp(l, "pokoj ", 6)) { if (sscanf(l + 6, "%d %d %d %d", &a, &b, &c, &d) == 4) { hotel.b = a; hotel.f = b; hotel.flat = c; hotel.day = d; } return 1; }
  return 0;
}
int lok_dom_flats(int i, float *x, float *z, const char **label) { if (i < 0 || i >= nmie) return 0; *x = mie[i].x; *z = mie[i].z; *label = mie[i].let ? "Wynajęte lokatorom" : "Twoje mieszkanie"; return 1; }
int lok_dom_ile(void) { return nmie; }
void lok_dom_daj(Pietro *F, int k, int rent) { K.F = F; K.k = k; K.f = F->f; K.flat = drzwi_nr(F, k) ? drzwi_nr(F, k) : 1; dodaj(rent, cena(F->D)); }
