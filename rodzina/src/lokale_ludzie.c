/* Ludzie we wnętrzach: domownicy, sprzedawcy, goście, urzędnicy, robotnicy. Meble wystawiają miejsca (LokSit), godzina i rodzaj pokoju mówią, kto na nich jest.
 * Postacie to te same ciała co na ulicy (ludzie.c), tu dostają miejsce, drogę po piętrze (kxho_path) i odruchy. */
#include "lokale_int.h"
#include "engine.h"
#include "assets.h"

enum { NG = 44 };
enum { RO_DOM, RO_LADA, RO_GOSC, RO_PRACA, RO_CHORY, RO_GLINA };
enum { GS_JEST, GS_IDZIE, GS_SPI, GS_STRACH /* ręce w górze */, GS_KRZYK, GS_KULI };
typedef struct { int ped; Dom *D; int f; Osoba o; u8 st, rola, dano, wolal, nog; short sit, cel; float t, x, z, y, yaw, halas, czeka, patrzy; float pt[28][2]; int np, ip; const char *mowi; } Gosc;
static Gosc gs[NG]; static int ngs;
/* obsada piętra, które właśnie się zapełnia */
typedef struct { Osoba o; short sit; u8 rola, hat; const char *typ; } Rola;
static struct { Dom *D; int f, b, godz, n, i; Rola r[40]; } Ob[NPIE];

static Pietro *pietro(const Dom *D, int f) { for (int i = 0; i < NPIE; i++) if (Lk.pie[i] && Lk.pie[i]->D == D && Lk.pie[i]->f == f) return Lk.pie[i]; return NULL; }
static int godz(void) { return clock_hour(); }
static int miedzy(int h, int a, int b) { return a <= b ? h >= a && h < b : h >= a || h < b; }

/* ---------------------------------------------------------------- kto tu mieszka i pracuje */
static int zawod(unsigned h, int sex) { static const u8 K[6] = {J_HOUSEWIFE, J_CLERK, J_SHOP, J_HOUSEWIFE, J_PENSIONER, J_ARTIST}, M[7] = {J_WORKER, J_CLERK, J_SHOP, J_WORKER, J_PENSIONER, J_WORKER, J_ARTIST}; return sex ? K[h % 6] : M[h % 7]; }
int lok_rodzina(const Dom *D, int f, int flat, Osoba *o) { /* mieszkańcy lokalu, zawsze ci sami; 0 = pustostan */
  if (D->prog == PR_DOM || D->prog == PR_PARTER) f = 0; unsigned s = lok_klucz(D, f, flat); int n = 0, kl = lok_b(D)->kl; if (lok_pusty(D, f, flat) || mz_gospodarz(D, f, flat)) return 0;
  Osoba r[24]; int m = people_home(D->b, r, 24), nf = D->nfl * 2; for (int i = 0; i < m && n < 2; i++) if ((i * 5 + (int)(lok_h((unsigned)D->b, 4) % (unsigned)nf)) % nf == (f * 2 + (flat > 1)) % nf) o[n++] = r[i];
  if (D->prog == PR_HOTEL) { s ^= (unsigned)(H.day / 2) * 7919u; if (lok_h(s, 1) % 5 < 2) return 0; people_make(s, lok_h(s, 2) & 1 ? J_BOSS : J_NIGHT, -1, &o[0]); n = 1; if (lok_h(s, 3) % 3 == 0) people_make(s + 9, J_NIGHT, !o[0].sex, &o[n++]); return n; }
  if (!n) { int sx = (int)(lok_h(s, 11) & 1); people_make(s, kl >= 3 && !sx ? J_BOSS : zawod(lok_h(s, 12), sx), sx, &o[n++]); }
  if (o[0].job == J_KID || o[0].job == J_BUM) { Osoba k = o[0]; int sx = (int)(lok_h(s, 11) & 1); people_make(s + 1, zawod(lok_h(s, 12), sx), sx, &o[0]); if (k.job == J_KID) { o[1] = k; n = 2; } }
  if (n < 3 && o[0].job != J_THUG && lok_h(s, 5) % 5 < 3) { int sx = !o[0].sex; people_make(s + 31, zawod(lok_h(s, 6), sx), sx, &o[n++]); }
  int dz = (int)(lok_h(s, 7) % 4) - 1; if (n < 2 || o[0].job == J_PENSIONER) dz = 0; while (dz-- > 0 && n < 5) { people_make(s + 57u * (unsigned)n, J_KID, -1, &o[n]); n++; }
  for (int i = 0; i < n; i++) o[i].sur = o[0].seed; return n;
}
static Osoba ktos(unsigned h, int kl, int rob) { /* przygodny człowiek; kl: 0 biednie .. 4 bogato; rob: 1 przy pracy fizycznej, 2 za biurkiem, 3 dziecko */
  static const u8 K[5][8] = {{VK_WORKER, VK_WORKER, VK_BUM, VK_MATRON, VK_LADY, VK_WORKER, VK_CLERK, VK_MATRON}, {VK_WORKER, VK_CLERK, VK_MATRON, VK_LADY, VK_WORKER, VK_GENT, VK_LADY, VK_CLERK}, {VK_CLERK, VK_GENT, VK_LADY, VK_LADY, VK_CLERK, VK_WORKER, VK_GENT, VK_MATRON}, {VK_GENT, VK_LADYRICH, VK_CLERK, VK_LADY, VK_RICH, VK_GENT, VK_LADYRICH, VK_CLERK}, {VK_RICH, VK_LADYRICH, VK_GENT, VK_LADYRICH, VK_RICH, VK_GENT, VK_CLERK, VK_LADYRICH}};
  Osoba o; int k = rob == 1 ? VK_WORKER : rob == 2 ? (h % 3 ? VK_CLERK : VK_LADY) : rob == 3 ? (h & 1 ? VK_BOY : VK_GIRL) : K[kl < 0 ? 0 : kl > 4 ? 4 : kl][h >> 3 & 7]; int sx = k == VK_LADY || k == VK_LADYRICH || k == VK_MATRON || k == VK_GIRL;
  people_make(h | 1, rob == 1 ? J_WORKER : rob == 2 ? J_CLERK : rob == 3 ? J_KID : k == VK_RICH ? J_BOSS : k == VK_BUM ? J_BUM : -1, sx, &o); o.kind = (u8)k; o.sex = (u8)sx; return o;
}

/* ---------------------------------------------------------------- godziny otwarcia */
int lok_otwarte(int t, int prog, int *od, int *do_) { /* pokój publiczny danego rodzaju; 1 = teraz czynny */
  int a = 0, b = 24;
  switch (t) {
    case PK_SKLEP: case PK_TARG: a = 8; b = 20; break; case PK_ODZIEZ: a = 9; b = 19; break; case PK_RESTAURACJA: a = 7; b = 24; break; case PK_BAR: a = 11; b = 3; break; case PK_BILARD: a = 12; b = 3; break;
    case PK_FRYZJER: a = 8; b = 19; break; case PK_PRALNIA: a = 7; b = 19; break; case PK_AUTA: a = 9; b = 19; break; case PK_WARSZTAT: a = 7; b = 19; break; case PK_BANK: a = 9; b = 16; break; case PK_WIDOWNIA: a = 13; b = 1; break; case PK_SALA: a = 16; b = 2; break; case PK_NAWA: a = 6; b = 21; break;
    case PK_MAGAZYN: case PK_FABRYKA: a = 6; b = 18; break; case PK_BIURO: case PK_ARCHIWUM: a = 8; b = 18; break; case PK_RECEPCJA: if (prog != PR_HOTEL && prog != PR_SZPITAL && prog != PR_POLICJA) { a = 8; b = 18; } break; case PK_KLASA: a = 7; b = 16; break; case PK_STODOLA: a = 5; b = 20; break; case PK_PALMY: a = 9; b = 18; break;
    case PK_LOBBY: if (prog != PR_HOTEL && prog != PR_SZPITAL && prog != PR_POLICJA) { a = 7; b = 20; } break; default: break;
  }
  if (od) *od = a; if (do_) *do_ = b % 24; return a == 0 && b == 24 ? 1 : miedzy(godz(), a, b % 24 ? b % 24 : 24);
}

/* ---------------------------------------------------------------- obsada */
static int wolne(const Pietro *F, const Rola *r, int n, int sit) { for (int i = 0; i < n; i++) if (r[i].sit == sit) return 0; (void)F; return 1; }
static int obsada(Pietro *F, Rola *R, int max) {
  Dom *D = F->D; int n = 0, h = godz(), dz = H.day, kl = F->kl; unsigned z = lok_h(D->h, (unsigned)(dz * 24 + h) + (unsigned)F->f * 7u);
#define DODAJ(OS, S, RO, HA, TY) do { if (n < max) { R[n].o = (OS); R[n].sit = (short)(S); R[n].rola = (RO); R[n].hat = (HA); R[n].typ = (TY); n++; } } while (0)
  if (D->prog <= PR_KAMIENICA || D->prog == PR_HOTEL) { /* mieszkania: domownicy według planu dnia */
    u8 byl[128] = {0};
    for (int q = 0; q < F->P.nr; q++) { int fl = lok_nr(F, q); if (!fl || fl >= 128 || byl[fl] || lok_moje(D, F->f, fl)) continue; byl[fl] = 1; Osoba o[6]; int m = lok_rodzina(D, F->f, fl, o);
      for (int i = 0; i < m; i++) { if (people_at(&o[i]) != AT_HOME) continue; int spi = people_asleep(&o[i]), best = -1, bs = -1; unsigned u = lok_h(o[i].seed, (unsigned)(dz * 24 + h));
        if (D->prog == PR_DOM && D->nfl > 1) { int gora = spi ? 1 + i % (D->nfl - 1) : u % 4 == 0 ? 1 : 0; if (gora != F->f) continue; } /* śpią na górze, żyją na dole */
        for (int s = 0; s < F->nsit; s++) { const LokSit *w = &F->sit[s]; if (lok_nr(F, w->room) != fl || !wolne(F, R, n, s)) continue; int k = (int)(lok_h(u, (unsigned)s) % 100); if (spi) { if (w->kind != SI_LOZKO) continue; k += (o[i].job == J_KID) == (F->P.r[w->room].type == PK_DZIECI) ? 200 : 0; } else { if (w->kind == SI_LOZKO || w->kind == SI_LADA) continue; if (w->kind == SI_KUCHARZ) k += o[i].sex && o[i].job != J_KID && (h == 7 || h == 12 || h == 18) ? 300 : o[i].sex && o[i].job != J_KID ? 0 : -400; } if (k > bs) { bs = k; best = s; } }
        if (best >= 0 && bs >= 0) DODAJ(o[i], best, RO_DOM, 0, NULL); } }
    if (D->prog != PR_HOTEL && !D->wieza) return n; /* w wieżowcu na dole siedzi portier */
  }
  int tlok = miedzy(h, 11, 14) || miedzy(h, 17, 22) ? 60 : 28;
  for (int e = 0; e < 2; e++) for (int s = 0; s < F->nsit && n < max; s++) { /* najpierw obsługa, potem goście: przy pełnej sali nie może zabraknąć kelnera */
    const LokSit *w = &F->sit[s]; if ((w->kind == SI_LADA || w->kind == SI_KUCHARZ) != !e) continue; int t = F->P.r[w->room].type, op = lok_otwarte(t, D->prog, NULL, NULL); unsigned q = lok_h(z, (unsigned)s * 3u + 5u), st = lok_h(D->h, (unsigned)s * 5u + (unsigned)F->f * 131u); int p = (int)(q % 100); if (lok_nr(F, w->room) && (D->prog <= PR_KAMIENICA || (D->prog == PR_HOTEL && t == PK_HOTELOWY))) continue; if (!op) continue;
    switch (t) {
      case PK_SKLEP: case PK_ODZIEZ: case PK_PRALNIA: case PK_TARG:
        if (w->kind == SI_LADA) { if (!w->grp || F->P.r[w->room].x1 - F->P.r[w->room].x0 > 6) DODAJ(ktos(st, 2, t == PK_PRALNIA || (st & 1) ? 2 : 0), s, RO_LADA, 0, F->towar[w->room] == GD_PIEKARNIA + 1 && !w->grp ? "piekarz" : NULL); } else if (p < (w->kind == SI_STOI ? 34 : 16)) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 1, NULL); break;
      case PK_FRYZJER: if (w->kind == SI_LADA || w->kind == SI_STOI) { if (w->kind == SI_LADA || p < 60) DODAJ(ktos(st, 2, 2), s, RO_LADA, 0, NULL); } else if (p < 45) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 0, NULL); break;
      case PK_SALA: if (w->grp >= 0x5000 && w->grp < 0x5100) { static const char *const OR_[5] = {"flapper", "muzyk", "muzyk", "muzyk", "muzyk"}; if (w->grp < 0x5005) DODAJ(ktos(st, 3, 2), s, RO_LADA, 0, OR_[w->grp - 0x5000]); break; } if (w->grp >= 0x5100) { if ((int)(lok_h(z, (unsigned)w->grp) % 100) < tlok + 15) DODAJ(ktos((q & ~1u) | (unsigned)(s & 1), 3, 0), s, RO_GOSC, 0, NULL); break; } /* fallthrough */
      case PK_RESTAURACJA: case PK_BAR: case PK_BILARD:
        if (w->kind == SI_LADA) DODAJ(ktos(st, 3, 2), s, RO_LADA, 0, "kelner"); else if (w->kind == SI_KUCHARZ) DODAJ(ktos(st, 1, 1), s, RO_PRACA, 0, "piekarz"); else if ((int)(lok_h(z, (unsigned)w->grp + 77u) % 100) < tlok + (t == PK_BAR ? 10 : 0) && p < 72) { Osoba o = ktos(q, kl, 0); if (o.job == J_KID) break; DODAJ(o, s, RO_GOSC, t != PK_RESTAURACJA, NULL); } break;
      case PK_BIURO: case PK_ARCHIWUM: case PK_BANK: if (w->kind == SI_LADA || p < 72) DODAJ(ktos(w->kind == SI_STOI ? q : st, kl, w->kind == SI_STOI ? 0 : 2), s, w->kind == SI_STOI ? RO_GOSC : RO_PRACA, w->kind == SI_STOI, NULL); break;
      case PK_LOBBY: case PK_RECEPCJA: case PK_POCZEKALNIA: if (w->kind == SI_LADA) DODAJ(ktos(st, 2, 2), s, RO_LADA, D->wieza, D->prog == PR_POLICJA ? "gliniarz" : D->wieza ? "konduktor" : NULL); else if (p < 34) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 1, NULL); break;
      case PK_KLASA: if (h < 14 || w->kind == SI_LADA) DODAJ(ktos(st, 1, w->kind == SI_LADA ? 2 : 3), s, w->kind == SI_LADA ? RO_PRACA : RO_GOSC, 0, NULL); break;
      case PK_CHORYCH: if (w->kind == SI_LOZKO) { if (st % 100 < 60) DODAJ(ktos(st ^ (unsigned)(dz / 4), 1, 0), s, RO_CHORY, 0, NULL); } else if (p < 45) DODAJ(ktos(q, 1, 0), s, RO_GOSC, 0, NULL); break;
      case PK_ZABIEGOWY: if (w->kind != SI_LOZKO && p < 60) DODAJ(ktos(st, 2, 2), s, RO_PRACA, 0, NULL); break;
      case PK_KOMISARIAT: if (p < 70) { static const char *const G4[4] = {"gliniarz", "gliniarz2", "gliniarz3", "gliniarz4"}; DODAJ(ktos(st, 2, 2), s, RO_GLINA, 0, G4[st >> 5 & 3]); } break;
      case PK_CELA: if (st % 100 < 40) DODAJ(ktos(st ^ (unsigned)dz, 0, 1), s, RO_GOSC, 0, NULL); break;
      case PK_NAWA: if (w->kind == SI_LADA ? p < 40 : p < 14) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 0, NULL); break;
      case PK_WIDOWNIA: if (p < 40) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 0, NULL); break;
      case PK_AUTA: DODAJ(ktos(w->kind == SI_KANAPA ? q : st, 3, w->kind == SI_KANAPA ? 0 : 2), s, w->kind == SI_KANAPA ? RO_GOSC : RO_LADA, 0, NULL); break;
      case PK_FABRYKA: case PK_MAGAZYN: case PK_WARSZTAT: case PK_STODOLA: if (p < 78) DODAJ(ktos(st, 1, 1), s, RO_PRACA, 1, NULL); break;
      default: if (w->kind != SI_LOZKO && p < 30) DODAJ(ktos(q, kl, 0), s, RO_GOSC, 1, NULL); break;
    }
  }
#undef DODAJ
  return n;
}

/* ---------------------------------------------------------------- poza przy meblu */
static void poza(Gosc *g, const Pietro *F) {
  const LokSit *w = &F->sit[g->sit]; int t = F->P.r[w->room].type, k = -1, pr = PR_NONE; unsigned u = lok_h(g->o.seed, (unsigned)(H.clock / 45) + (unsigned)g->sit);
#define KL(N) human_clip(N)
  g->st = GS_JEST; if (w->kind == SI_LOZKO) { g->st = GS_SPI; people_in_act(g->ped, -1, PR_NONE, 1); return; }
  if (w->kind == SI_KRZESLO || w->kind == SI_KANAPA) {
    if (t == PK_RESTAURACJA || t == PK_JADALNIA || t == PK_KUCHNIA) k = u % 4 == 0 ? KL("sit_drink") : u % 4 == 1 ? KL("sit_talk") : u % 4 == 2 ? KL("sit_look") : KL("sit_idle");
    else if (t == PK_BIURO || t == PK_ARCHIWUM || t == PK_KOMISARIAT || t == PK_BANK) k = u % 2 ? KL("type") : KL("sit_lean");
    else if (t == PK_BAR) k = u % 3 == 0 ? KL("sit_drink") : u % 3 == 1 ? KL("sit_talk") : KL("sit_chin");
    else if (u % 5 == 0 && g->o.job != J_KID) { k = KL("read_paper"); pr = PR_PAPER; } else if (u % 5 == 1 && !g->o.sex && g->o.job != J_KID) { k = KL("smoke"); pr = PR_CIG; } else k = u % 5 == 2 ? KL("sit_cross") : u % 5 == 3 ? KL("sit_relax") : KL("sit_rest");
    people_in_act(g->ped, k, pr, 2); return;
  }
  if (t == PK_SALA && w->grp >= 0x5000) { static const char *const TA[5] = {"dance1", "dance2", "dance3", "dance4", "dance5"}; k = w->grp == 0x5001 ? KL("piano") : w->grp == 0x5000 ? KL("happy") : w->grp < 0x5100 ? KL("violin") : human_clip(TA[(w->grp + (int)(u % 2)) % 5]); people_in_act(g->ped, k, w->grp > 0x5001 && w->grp < 0x5100 ? PR_VIOLIN : PR_NONE, 0); return; }
  if (w->kind == SI_KUCHARZ) k = u & 1 ? KL("soup") : KL("brew");
  else if (w->kind == SI_LADA) { if (t == PK_BAR || t == PK_RESTAURACJA || t == PK_SALA) k = KL("barkeep"); else if (t == PK_KLASA) k = KL("talk_teach"); else if (t == PK_NAWA) k = KL("pray"); else k = u % 3 == 0 ? KL("arms_cross") : u % 3 == 1 ? KL("idle_wait") : KL("hands_back"); }
  else if (t == PK_FABRYKA || t == PK_WARSZTAT) k = u % 3 == 0 ? KL("wrench") : u % 3 == 1 ? KL("hammer") : KL("bend_work");
  else if (t == PK_MAGAZYN || t == PK_STODOLA) { if (u % 3 == 0) { k = KL("clipboard"); pr = PR_CLIPBOARD; } else if (u % 3 == 1) { k = KL("broom"); pr = PR_BROOM; } else k = KL("idle_strong"); }
  else if (t == PK_FRYZJER) k = KL("shave"); else if (t == PK_BILARD) k = u & 1 ? KL("idle_hip") : KL("lean_rail"); else k = u % 4 == 0 ? KL("chin_think") : u % 4 == 1 ? KL("idle_look") : u % 4 == 2 ? KL("idle_wait2") : KL("hands_back");
  people_in_act(g->ped, k, pr, 0);
}
static void postaw(Gosc *g, const Pietro *F, int skok) { /* położenie z mebla do świata */
  const LokSit *w = &F->sit[g->sit]; const CBld *b = lok_b(F->D); int si = w->kind == SI_KRZESLO || w->kind == SI_KANAPA; g->x = w->x; g->z = w->z; g->yaw = w->yaw;
  float x, z; lok_wsp(F->D, w->x, w->z, &x, &z); g->y = b->y + F->P.y + (si ? w->h - 0.24f : w->kind == SI_LOZKO || w->kind == SI_LADA ? w->h : 0); people_rail_set(g->ped, v3(x, g->y, z), b->yaw + w->yaw, si ? 2 : 0, skok);
}
static void zwolnij(Gosc *g) { if (g->ped >= 0 && people_rail_ok(g->ped)) people_rail_free(g->ped, 0); g->ped = -1; g->D = NULL; }
static int zajete(const Dom *D, int f, int sit) { for (int i = 0; i < ngs; i++) if (gs[i].D == D && gs[i].f == f && (gs[i].st == GS_IDZIE ? gs[i].cel : gs[i].sit) == sit) return 1; return 0; }
static int nowy(Pietro *F, const Rola *r) {
  int i = 0; while (i < ngs && gs[i].D) i++; if (i >= NG) return 0; int p = people_in_new(&r->o, r->hat, r->typ); if (p < 0) return 0; if (i == ngs) ngs++;
  if (r->rola == RO_LADA && r->sit >= 0) { int t = F->P.r[F->sit[r->sit].room].type, s = people_in_sex(p), pr = F->D->prog; const char *q = t == PK_RESTAURACJA ? s ? "kelnerka" : "kelner" : t == PK_BAR || t == PK_BILARD ? s ? "barmanka" : "barman" : t == PK_FRYZJER ? s ? "fryzjerka" : "fryzjer" : t == PK_PRALNIA ? s ? "praczka" : "pralnik" : t == PK_RECEPCJA || t == PK_LOBBY ? s ? "recepcjonistka" : "recepcjonista" : t == PK_BANK ? s ? "kasjerka" : "kasjer" : t == PK_KOMISARIAT ? "dyżurny" : t == PK_POCZEKALNIA ? pr == PR_SZPITAL ? s ? "pielęgniarka" : "lekarz" : pr == PR_HALA ? s ? "bileterka" : "bileter" : s ? "urzędniczka" : "urzędnik" : t == PK_AUTA ? s ? "sprzedawczyni aut" : "sprzedawca aut" : s ? "sprzedawczyni" : "sprzedawca"; people_in_role(p, q); }
  Gosc *g = &gs[i]; memset(g, 0, sizeof *g); g->ped = p; g->D = F->D; g->f = F->f; g->o = r->o; g->rola = r->rola; g->sit = g->cel = r->sit; g->t = 14 + (float)(lok_h(r->o.seed, (unsigned)W.time) % 500) * 0.1f; postaw(g, F, 1); poza(g, F); return 1;
}
static void na_lok(const Dom *D, float wx, float wz, float *x, float *z) { lok_lok(D, wx, wz, x, z); }

/* ---------------------------------------------------------------- chodzenie po piętrze */
static int rusz(Gosc *g, const Pietro *F, int cel) { /* cel: miejsce albo -2 = wyjście na ulicę */
  float x, z; if (cel >= 0) { const LokSit *w = &F->sit[cel]; float d = w->kind == SI_STOI || w->kind == SI_LADA || w->kind == SI_KUCHARZ ? 0 : 0.30f; x = w->x + sinf(w->yaw) * d; z = w->z + cosf(w->yaw) * d; }
  else { const Dom *D = F->D; int k = -1; for (int i = 0; i < F->P.no; i++) if (F->opk[i] >= 0 && F->P.o[i].kind == KXHO_DOOR && F->P.o[i].side == KXHO_FRONT && (k < 0 || fabsf(F->P.o[i].a - g->x) < fabsf(F->P.o[k].a - g->x))) k = i; if (k < 0 || F->f) return 0; x = (F->P.o[k].a + F->P.o[k].b) * 0.5f; z = F->P.z1 - 0.12f; (void)D; }
  const LokSit *w0 = &F->sit[g->sit]; float ax = g->x, az = g->z; if (w0->kind == SI_KRZESLO || w0->kind == SI_KANAPA || w0->kind == SI_LOZKO) { ax += sinf(w0->yaw) * 0.30f; az += cosf(w0->yaw) * 0.30f; }
  int n = kxho_path(&F->P, ax, az, x, z, 0.13f, g->pt, 24); if (n < 1) return 0;
  if (cel < 0) { g->pt[n][0] = x; g->pt[n][1] = F->P.z1 + 0.55f; n++; g->pt[n][0] = x; g->pt[n][1] = F->P.z1 + 1.6f; n++; } g->np = n; g->ip = 0; g->cel = (short)cel; g->st = GS_IDZIE; g->czeka = 0; people_in_act(g->ped, -1, PR_NONE, 0); return 1;
}
static void drzwi_npc(Pietro *F, float x, float z, float ax, float az) { /* skrzydło otwiera się przed idącym i zamyka za nim */
  for (int k = 0; k < F->P.no; k++) { const KxhoHole *o = &F->P.o[k]; if (o->kind != KXHO_DOOR || k == F->win || o->r0 < 0 || (o->r1 < 0 && F->opk[k] < 0)) continue; float m = (o->a + o->b) * 0.5f, dx = (o->side < 2 ? m : o->p) - x, dz = (o->side < 2 ? o->p : m) - z; if (dx * dx + dz * dz > 0.45f || dx * ax + dz * az < -0.1f || F->tgt[k] != 0) continue;
    float q = o->side < 2 ? -dz : -dx, out = o->side & 1 ? 1.0f : -1.0f; F->tgt[k] = q * out > 0 ? 1.45f : -1.45f; F->samo[k] = 110; float wx, wz; lok_wsp(F->D, x, z, &wx, &wz); float d = hypotf(wx - W.px, wz - W.pz); if (d < 9) sfx_play_at(SFX_DOOR, d); }
}
static void idz(Gosc *g, Pietro *F, float dt) {
  float v = people_rail_speed(g->ped) * (g->wolal ? 1.5f : 0.82f), px, pz; na_lok(F->D, W.px, W.pz, &px, &pz); const float *c = g->pt[g->ip]; float dx = c[0] - g->x, dz = c[1] - g->z, d = sqrtf(dx * dx + dz * dz);
  if (d < 0.07f) { if (++g->ip >= g->np) { if (g->cel < 0) { people_rail_free(g->ped, 1); g->ped = -1; g->D = NULL; return; } g->sit = g->cel; postaw(g, F, 0); poza(g, F); g->t = 18 + (float)(lok_h(g->o.seed, (unsigned)W.time) % 600) * 0.1f; } return; }
  dx /= d; dz /= d; float gx = px - g->x, gz = pz - g->z, gd = sqrtf(gx * gx + gz * gz); int stop = gd < 0.46f && gx * dx + gz * dz > 0 && fabsf(W.gy - g->y) < 0.6f && Lk.in >= 0;
  for (int i = 0; i < ngs && !stop; i++) { const Gosc *q = &gs[i]; if (q == g || q->D != g->D || q->f != g->f || q->st != GS_IDZIE) continue; float ex = q->x - g->x, ez = q->z - g->z; if (ex * ex + ez * ez < 0.16f && ex * dx + ez * dz > 0 && q < g) stop = 1; }
  float want = atan2f(dx, dz), da = want - g->yaw; while (da > PI_F) da -= 2 * PI_F; while (da < -PI_F) da += 2 * PI_F; g->yaw += CLAMP(da, -6 * dt, 6 * dt);
  if (stop) { g->czeka += dt; if (g->czeka > 1.6f && !g->mowi) { static const char *const PR[4] = {"Przepraszam, przejdę.", "Można?", "Stoi pan w przejściu.", "Pan pozwoli..."}; people_in_say(g->ped, g->mowi = PR[g->o.seed & 3]); } } else { g->mowi = NULL; g->czeka = 0; float k = fabsf(da) > 1.0f ? 0.25f : 1, s = fminf(v * dt * k, d); g->x += dx * s; g->z += dz * s; drzwi_npc(F, g->x, g->z, dx, dz); }
  float wx, wz; const CBld *b = lok_b(F->D); lok_wsp(F->D, g->x, g->z, &wx, &wz); g->y = b->y + F->P.y; if (g->z > F->P.z1 + 0.1f) g->y = fminf(g->y, world_ground(wx, wz)); people_rail_set(g->ped, v3(wx, g->y, wz), b->yaw + g->yaw, stop ? 0 : 1, 0);
}

/* ---------------------------------------------------------------- odruchy */
static void wstan(Gosc *g, const Pietro *F) { const LokSit *w = &F->sit[g->sit]; if (g->st != GS_IDZIE && (w->kind == SI_KRZESLO || w->kind == SI_KANAPA || w->kind == SI_LOZKO)) { g->x += sinf(w->yaw) * 0.32f; g->z += cosf(w->yaw) * 0.32f; } }
static void stoi(Gosc *g, const Pietro *F, const char *klip) { /* staje przodem do gracza w podanej pozie */
  float x, z; const CBld *b = lok_b(F->D); wstan(g, F); lok_wsp(F->D, g->x, g->z, &x, &z); g->y = b->y + F->P.y; g->yaw = atan2f(W.px - x, W.pz - z) - b->yaw; people_in_act(g->ped, human_clip(klip), PR_NONE, 0); people_rail_set(g->ped, v3(x, g->y, z), b->yaw + g->yaw, 0, 0);
}
static void alarm_(Gosc *g, const Pietro *F, const char *co) { if (g->st >= GS_STRACH) return; stoi(g, F, "cower"); g->st = GS_KRZYK; g->t = 6; people_in_say(g->ped, co); sfx_play(SFX_ENCOUNTER); }
static void odruch(Gosc *g, Pietro *F, float dt) {
  float x, z; lok_wsp(F->D, g->x, g->z, &x, &z); float dx = x - W.px, dz = z - W.pz, d = sqrtf(dx * dx + dz * dz), dot = d > 0.01f ? (dx * sinf(W.yaw) + dz * cosf(W.yaw)) / d : 1; int tu = Lk.in >= 0 && &Lk.dom[Lk.in] == g->D && Lk.inf == g->f, gun = H.weapon > 0 && combat_aim() > 0.5f, widzi = tu && d < 9 && world_los(x, z, W.px, W.pz);
  int strzal = lok_huk() > 0 && tu, obcy = lok_intruz(F, 0);
  if (g->rola == RO_GLINA && gun && widzi) { law_crime(CR_SHOT, W.px, W.pz); }
  if (strzal && g->st < GS_STRACH) { alarm_(g, F, g->o.sex ? "Matko Boska! Strzelają!" : "Strzela! Na ziemię!"); return; }
  if (gun && widzi && dot > 0.93f && d < 6 && g->o.job != J_KID && g->st != GS_STRACH && g->st != GS_SPI) { stoi(g, F, "hands_up"); g->st = GS_STRACH; g->t = 12; people_in_say(g->ped, g->rola == RO_LADA ? "Spokojnie! Kasa jest pańska, tylko bez strzelania!" : "Nie strzelaj! Mam rodzinę!"); lok_przestepstwo(); return; }
  float sp = sqrtf(W.vx * W.vx + W.vz * W.vz) * 60, halas = sp < 0.3f ? 0 : in.held[BTN_RUN] ? 1.5f : W.crouch > 0.5f ? 0.10f : 0.55f;
  switch (g->st) {
    case GS_SPI: if (g->rola == RO_CHORY || !obcy) break; g->halas = tu && d < 4.5f ? g->halas + dt * halas * (1 - d / 5.5f) : fmaxf(0, g->halas - dt * 0.05f); if (g->halas > 1.6f) alarm_(g, F, "Kto tu jest?! Złodziej!"); break;
    case GS_JEST: case GS_IDZIE: if (obcy && widzi) { g->halas += dt * (W.crouch > 0.5f ? 0.5f : 1.3f); if (g->halas > 0.7f) alarm_(g, F, g->rola == RO_DOM ? "Złodziej! Policja! Ratunku!" : "Hej! Tu nie wolno! Policja!"); } break;
    case GS_KRZYK: if ((g->t -= dt) <= 0) { g->st = GS_KULI; g->t = 25; if (d < 40) { law_crime(CR_BURGLARY, W.px, W.pz); ui_toast("Ktoś wezwał policję"); } } break;
    case GS_STRACH: if (gun && dot > 0.9f && widzi) g->t = 9; else if ((g->t -= dt) <= 0) { g->st = GS_KULI; g->t = 20; people_in_act(g->ped, human_clip("cower"), PR_NONE, 0); } break;
    case GS_KULI: if ((g->t -= dt) <= 0 && !obcy) { g->st = GS_JEST; g->halas = 0; if (!rusz(g, F, g->sit)) { postaw(g, F, 0); poza(g, F); } } break;
  }
}

/* ---------------------------------------------------------------- co krok */
static int widac(const Dom *D, int f) { return (Lk.in >= 0 && &Lk.dom[Lk.in] == D && Lk.inf == f) || (f == 0 && D->dist < 19); }
/* Limit ludzi jest wspólny dla wszystkich domów w pobliżu. Pełna restauracja po drugiej stronie ulicy nie może zabrać recepcjonisty z hotelu, w którym stoi gracz:
 * miejsce zwalnia ktoś z dalszego domu, w pierwszej kolejności gość, którego i tak nie widać. Wraca na swoją listę, więc zjawi się tam znowu, gdy będzie wolne miejsce */
static int ustap(const Dom *D, int tu) {
  int best = -1; float bs = 0;
  for (int k = 0; k < ngs; k++) {
    const Gosc *g = &gs[k]; if (!g->D || g->D == D || g->st >= GS_STRACH || (!tu && g->D->dist < D->dist + 4)) continue; float x, z; lok_wsp(g->D, g->x, g->z, &x, &z);
    int wid = mi_na_oczach(x, z, 0); if (wid && !tu) continue; float s = 1000 + g->D->dist * 4 - (g->rola == RO_LADA ? 200 : 0) - (wid ? 500 : 0); if (s > bs) { bs = s; best = k; }
  }
  if (best < 0) return 0; Gosc *g = &gs[best];
  for (int j = 0; j < NPIE; j++) if (Ob[j].D == g->D && Ob[j].f == g->f) for (int q = 0; q < Ob[j].i; q++) if (Ob[j].r[q].o.seed == g->o.seed && Ob[j].r[q].rola == g->rola) { Rola r = Ob[j].r[q]; Ob[j].r[q] = Ob[j].r[--Ob[j].i]; Ob[j].r[Ob[j].i] = r; break; }
  zwolnij(g); return 1;
}
void lok_ludzie_update(float dt) {
  int zyje = 0; for (int i = 0; i < ngs; i++) zyje += gs[i].D != NULL; int limit = g_pedBudget / 2; if (Lk.in >= 0) limit = g_pedBudget * 4 / 5; /* gracz w środku: ulica oddaje ludzi sali */ if (limit > NG) limit = NG; if (limit < 8) limit = 8; static int krok_; krok_++;
  for (int i = 0; i < NPIE; i++) { /* zapełnianie pięter */
    Pietro *F = Lk.pie[i]; if (!F) continue; int ok = F->D && F->gotowe && widac(F->D, F->f);
    if (!ok) { if (Ob[i].D && (!F->D || !F->gotowe || Ob[i].D != F->D || Ob[i].b != F->D->b || F->D->dist > 27 || (Lk.in >= 0 && &Lk.dom[Lk.in] != F->D))) { for (int k = 0; k < ngs; k++) if (gs[k].D == Ob[i].D && gs[k].f == Ob[i].f) zwolnij(&gs[k]); Ob[i].D = NULL; } continue; }
    if (Ob[i].D != F->D || Ob[i].f != F->f || Ob[i].b != F->D->b) { if (Ob[i].D) for (int k = 0; k < ngs; k++) if (gs[k].D == Ob[i].D && gs[k].f == Ob[i].f) zwolnij(&gs[k]); Ob[i].D = F->D; Ob[i].f = F->f; Ob[i].b = F->D->b; Ob[i].godz = godz(); Ob[i].i = 0; Ob[i].n = obsada(F, Ob[i].r, 40); }
    if (Ob[i].i < Ob[i].n && zyje >= limit) { int tu = Lk.in >= 0 && &Lk.dom[Lk.in] == F->D && Lk.inf == F->f; while (ustap(F->D, tu)) { zyje--; if (!g_headless || limit - zyje >= Ob[i].n - Ob[i].i) break; } }
    if (Ob[i].i < Ob[i].n && zyje < limit && (g_headless || krok_ % 3 == 0)) { do { if (!nowy(F, &Ob[i].r[Ob[i].i])) break; /* brak miejsca: spróbuje później, nikt nie wypada z listy */ Ob[i].i++; zyje++; } while (g_headless && Ob[i].i < Ob[i].n && zyje < limit); }
    if (Ob[i].godz != godz() && Ob[i].i >= Ob[i].n) { /* nowa godzina: kto ma wyjść, wychodzi, na wolne miejsca przychodzą inni */
      Ob[i].godz = godz(); static Rola R[40]; int n = obsada(F, R, 40), tu = Lk.in >= 0 && &Lk.dom[Lk.in] == F->D;
      if (!tu) { for (int k = 0; k < ngs; k++) if (gs[k].D == F->D && gs[k].f == F->f) zwolnij(&gs[k]); memcpy(Ob[i].r, R, sizeof R); Ob[i].n = n; Ob[i].i = 0; }
      else for (int k = 0; k < ngs; k++) { Gosc *g = &gs[k]; if (g->D != F->D || g->f != F->f || g->st > GS_SPI) continue; int cel = -2; for (int q = 0; q < n; q++) if (R[q].o.seed == g->o.seed || (R[q].sit == g->sit && R[q].rola == RO_LADA && g->rola == RO_LADA)) cel = R[q].sit; if (cel == g->sit) continue; if (cel >= 0 && zajete(F->D, F->f, cel)) continue; if (cel == -2 && g->rola == RO_DOM) continue; g->t = 0.5f + (k & 7) * 1.3f; g->cel = (short)cel; g->nog = 1; }
    }
  }
  int drogi = 0;
  for (int i = 0; i < ngs; i++) {
    Gosc *g = &gs[i]; if (!g->D) continue; Pietro *F = pietro(g->D, g->f); if (!people_rail_ok(g->ped)) { g->D = NULL; g->ped = -1; continue; } if (!F || !F->gotowe) { zwolnij(g); continue; }
    odruch(g, F, dt); if (!g->D || g->st >= GS_STRACH) continue;
    if (g->st == GS_IDZIE) { idz(g, F, dt); continue; }
    { const LokSit *w = &F->sit[g->sit]; V3 at; float y0; /* kto stoi, odwraca się do rozmówcy, a potem wraca do swojego zajęcia */
      if (g->st == GS_JEST && w->kind != SI_KRZESLO && w->kind != SI_KANAPA && w->kind != SI_LOZKO && people_rail_at(g->ped, &at, &y0)) { float cel = g->patrzy > 0 ? atan2f(W.px - at.x, W.pz - at.z) : lok_b(F->D)->yaw + w->yaw, d = cel - y0; while (d > 3.14159265f) d -= 2 * 3.14159265f; while (d < -3.14159265f) d += 2 * 3.14159265f; if (fabsf(d) > 0.01f) people_rail_set(g->ped, at, y0 + d * fminf(1, dt * 5), 0, 0); } }
    if (g->patrzy > 0) { g->patrzy -= dt; continue; }
    if ((g->t -= dt) > 0 || drogi) continue; g->t = 25 + (float)(lok_h(g->o.seed, (unsigned)W.time) % 500) * 0.1f;
    if (g->nog) { g->nog = 0; drogi = 1; if (rusz(g, F, g->cel)) continue; }
    if (g->st == GS_SPI || g->rola == RO_LADA || g->rola == RO_CHORY || g->rola == RO_GLINA) { if (g->rola == RO_LADA) poza(g, F); continue; }
    const LokSit *w = &F->sit[g->sit]; int t = F->P.r[w->room].type; unsigned u = lok_h(g->o.seed, (unsigned)W.time); if (t == PK_WIDOWNIA || t == PK_NAWA || t == PK_KLASA || t == PK_CELA) continue; if (w->grp >= 0x5100 && t == PK_SALA && u % 3) continue; if (u % 3 == 0) { poza(g, F); continue; }
    if (g->rola == RO_GOSC && u % 5 == 1 && t != PK_RESTAURACJA) { drogi = 1; if (rusz(g, F, -2)) continue; }
    int c = -1, m = 0; for (int s = 0; s < F->nsit; s++) { const LokSit *q = &F->sit[s]; if (s == g->sit || lok_nr(F, q->room) != lok_nr(F, w->room) || q->kind == SI_LOZKO || q->kind == SI_LADA || (q->kind == SI_KUCHARZ && (!g->o.sex || g->o.job == J_KID)) || zajete(F->D, F->f, s)) continue; if (g->rola != RO_DOM && q->room != w->room) continue; if (g->rola == RO_PRACA && q->kind != w->kind) continue; if (lok_h(u, (unsigned)s) % (unsigned)++m == 0) c = s; }
    if (c >= 0) { drogi = 1; rusz(g, F, c); }
  }
  /* skrzydła otwarte przez ludzi same się domykają */
  for (int i = 0; i < NPIE; i++) { Pietro *F = Lk.pie[i]; if (!F || !F->D || !F->gotowe) continue; for (int k = 0; k < F->P.no; k++) if (F->samo[k] && --F->samo[k] == 0) { const KxhoHole *o = &F->P.o[k]; float m = (o->a + o->b) * 0.5f, x = o->side < 2 ? m : o->p, z = o->side < 2 ? o->p : m, px, pz; lok_lok(F->D, W.px, W.pz, &px, &pz); int kto = hypotf(px - x, pz - z) < 0.6f; for (int q = 0; q < ngs && !kto; q++) if (gs[q].D == F->D && gs[q].f == F->f && hypotf(gs[q].x - x, gs[q].z - z) < 0.5f) kto = 1; if (kto) F->samo[k] = 30; else F->tgt[k] = 0; } }
}
void lok_ludzie_reset(void) { for (int i = 0; i < ngs; i++) if (gs[i].D) zwolnij(&gs[i]); memset(Ob, 0, sizeof Ob); ngs = 0; }
void lok_ludzie_widac(void) { for (int i = 0; i < ngs; i++) { Gosc *g = &gs[i]; if (!g->D || !people_rail_ok(g->ped)) continue; const Pietro *F = pietro(g->D, g->f); if (!F || !F->gotowe) continue; int r = kxho_at(&F->P, g->x, g->z); people_in_hid(g->ped, r >= 0 && !F->vis[r]); } }
int lok_people_push(float *x, float *z, float y, float r) { int hit = 0; for (int i = 0; i < ngs; i++) { const Gosc *g = &gs[i]; if (!g->D || g->st == GS_SPI || !people_rail_ok(g->ped)) continue; V3 w; float yw; if (!people_rail_at(g->ped, &w, &yw) || fabsf(w.y - y) > 0.6f) continue; float dx = *x - w.x, dz = *z - w.z, d = sqrtf(dx * dx + dz * dz), R = r + 0.13f; if (d >= R || d < 1e-4f) continue; *x += dx / d * (R - d); *z += dz / d * (R - d); hit = 1; } return hit; }

/* ---------------------------------------------------------------- dla czynności */
int lok_osoba(float zas, int *rola, int *stan, Osoba *o, Pietro **F, int *pok) { /* ktoś przed graczem; numer albo -1 */
  int p = people_in_front(zas); if (p < 0) return -1; for (int i = 0; i < ngs; i++) if (gs[i].D && gs[i].ped == p) { Gosc *g = &gs[i]; { float gx, gz; lok_wsp(g->D, g->x, g->z, &gx, &gz); if (!world_los(gx, gz, W.px, W.pz)) return -1; } /* nie przez ścianę */ if (rola) *rola = g->rola == RO_LADA ? 1 : g->rola == RO_GLINA ? 2 : 0; if (stan) *stan = g->st == GS_SPI ? 1 : g->st == GS_STRACH ? 2 : g->st >= GS_KRZYK ? 3 : 0; if (o) *o = g->o; if (F) *F = pietro(g->D, g->f); if (pok && g->sit >= 0) { const Pietro *q = pietro(g->D, g->f); *pok = q ? q->sit[g->sit].room : 0; } return i; }
  return -1;
}
void lok_osoba_mowi(int i, const char *co) { if (i < 0 || i >= ngs || !gs[i].D) return; people_in_say(gs[i].ped, co); if (gs[i].st == GS_JEST) gs[i].patrzy = 3; }
void lok_osoba_patrz(int i, float t) { if (i < 0 || i >= ngs || !gs[i].D) return; people_in_look(gs[i].ped, t); if (gs[i].st == GS_JEST && gs[i].patrzy < t) gs[i].patrzy = t; }
void lok_osoba_nazwa(int i, char *b, int n) { people_in_name(gs[i].ped, b, n); }
int lok_osoba_portfel(int i) { if (gs[i].dano) return 0; gs[i].dano = 1; return 2 + (int)(lok_h(gs[i].o.seed, (unsigned)H.day) % 14); }
int lok_sprzedawca(const Pietro *F, int room) { for (int i = 0; i < ngs; i++) { const Gosc *g = &gs[i]; if (g->D == F->D && g->f == F->f && g->rola == RO_LADA && F->sit[g->sit].room == room && g->st != GS_SPI) return i; } return -1; }
int lok_osoba_stan(int i) { return gs[i].st == GS_STRACH ? 2 : gs[i].st >= GS_KRZYK ? 3 : gs[i].st == GS_SPI ? 1 : 0; }
int lok_domownicy(const Pietro *F, int flat, int *nieSpi) { int n = 0; if (nieSpi) *nieSpi = -1; for (int i = 0; i < ngs; i++) { const Gosc *g = &gs[i]; if (g->D != F->D || g->f != F->f || g->sit < 0 || lok_nr(F, F->sit[g->sit].room) != flat) continue; n++; if (nieSpi && g->st == GS_JEST && g->o.job != J_KID) *nieSpi = i; } return n; }
int lok_miejsce_zajete(const Pietro *F, int sit) { return zajete(F->D, F->f, sit); }
int lok_idz_do(int i, float x, float z) { /* kelner podchodzi do stolika */
  Gosc *g = &gs[i]; Pietro *F = pietro(g->D, g->f); if (!F || g->st != GS_JEST) return 0; int n = kxho_path(&F->P, g->x, g->z, x, z, 0.13f, g->pt, 24); if (n < 1) return 0; g->np = n; g->ip = 0; g->cel = g->sit; g->st = GS_IDZIE; people_in_act(g->ped, -1, PR_NONE, 0); return 1;
}
int lok_wrocil(int i) { return i < 0 || !gs[i].D || gs[i].st != GS_IDZIE; }
void lok_wracaj(int i) { Gosc *g = &gs[i]; Pietro *F = g->D ? pietro(g->D, g->f) : NULL; if (F && g->st == GS_JEST) rusz(g, F, g->sit); }
void lok_ludzie_debug(void) { int n = 0; for (int i = 0; i < ngs; i++) if (gs[i].D) { n++; const Pietro *F = pietro(gs[i].D, gs[i].f); fprintf(stderr, "ludz %d: dom %d pietro %d st %d rola %d miejsce %d (pokoj %d) %.2f %.2f\n", i, gs[i].D->b, gs[i].f, gs[i].st, gs[i].rola, gs[i].sit, F && gs[i].sit >= 0 ? F->P.r[F->sit[gs[i].sit].room].type : -1, gs[i].x, gs[i].z); } fprintf(stderr, "ludzie w domach: %d\n", n); }
