/* Parser pliku fabuły (story.txt) i walidacja.
 * Format: sekcje "@typ id", w skryptach jedna komenda na linię,
 * linia zaczynająca się od cudzysłowu = kwestia aktualnego mówcy, ":etykieta" = etykieta. */
#include "engine.h"
#include "kx_weather.h"
#include "kx_director.h"
#include <ctype.h>

Story S;

static int curLine;
static char errbuf[256];

/* pliki danych sklejone przez tools/embed.py: znaczniki '#@file nazwa' → nazwa pliku i linia w nim */
static struct { int start; char name[64]; } dfiles[48];
static int ndfiles;
static char errText[1024];
static const char *where_line(int line, int *outLine) {
  for (int i = ndfiles - 1; i >= 0; i--)
    if (line > dfiles[i].start) { *outLine = line - dfiles[i].start; return dfiles[i].name; }
  *outLine = line;
  return "story.txt";
}
const char *story_errors_text(void) { return errText; }
static void err(const char *fmt, const char *a) {
  snprintf(errbuf, sizeof errbuf, fmt, a ? a : "");
  int ln;
  const char *f = where_line(curLine, &ln);
  fprintf(stderr, "%s:%d: %s\n", f, ln, errbuf);
  if (S.errors < 8) {
    size_t n = strlen(errText);
    snprintf(errText + n, sizeof errText - n, "%s, linia %d: %s\n", f, ln, errbuf);
  }
  S.errors++;
}
static void warn(const char *fmt, const char *a) {
  char b[256];
  snprintf(b, sizeof b, fmt, a ? a : "");
  int ln;
  const char *f = where_line(curLine, &ln);
  fprintf(stderr, "%s:%d: uwaga: %s\n", f, ln, b);
}

/* ---------------------------------------------------------------- wyszukiwanie */
int region_find(const char *id) { for (int i = 0; i < S.nregions; i++) if (!strcmp(S.regions[i].id, id)) return i; return -1; }
int map_find(const char *id) {
  for (int i = 0; i < S.nmaps; i++) if (!strcmp(S.maps[i].id, id)) return i;
  int r = region_find(id);
  return r >= 0 ? S.regions[r].map : -1;
}
int map_resolve(const char *id, int *x, int *y) {
  for (int i = 0; i < S.nmaps; i++) if (!strcmp(S.maps[i].id, id)) return i;
  int r = region_find(id);
  if (r < 0) return -1;
  if (x) *x += S.regions[r].x;
  if (y) *y += S.regions[r].y;
  return S.regions[r].map;
}
int region_at(int map, float x, float z) {
  for (int i = 0; i < S.nregions; i++) {
    Region *g = &S.regions[i];
    if (g->map == map && x >= g->x && z >= g->y && x < g->x + g->w && z < g->y + g->h) return i;
  }
  return -1;
}
int item_find(const char *id) { for (int i = 0; i < S.nitems; i++) if (!strcmp(S.items[i].id, id)) return i; return -1; }
int enemy_find(const char *id) { for (int i = 0; i < S.nenemies; i++) if (!strcmp(S.enemies[i].id, id)) return i; return -1; }
int script_find(const char *n) { for (int i = 0; i < S.nscripts; i++) if (!strcmp(S.scripts[i].name, n)) return i; return -1; }
int speaker_find(const char *id) { for (int i = 0; i < S.nspeakers; i++) if (!strcmp(S.speakers[i].id, id)) return i; return -1; }
int var_find(const char *name, int create) {
  for (int i = 0; i < S.nvars; i++) if (!strcmp(S.varnames[i], name)) return i;
  if (!create || S.nvars >= MAX_VARS) return -1;
  snprintf(S.varnames[S.nvars], 32, "%s", name);
  return S.nvars++;
}

static int dir_parse(const char *s) {
  if (!s) return DIR_DOWN;
  if (!strcmp(s, "up") || !strcmp(s, "gora")) return DIR_UP;
  if (!strcmp(s, "left") || !strcmp(s, "lewo")) return DIR_LEFT;
  if (!strcmp(s, "right") || !strcmp(s, "prawo")) return DIR_RIGHT;
  return DIR_DOWN;
}

/* ---------------------------------------------------------------- tokenizer */
#define MAXTOK 24
static char *tok[MAXTOK];
static int ntok;

static void unescape(char *s) {
  char *w = s;
  for (char *r = s; *r; r++) {
    if (*r == '\\' && r[1]) {
      r++;
      *w++ = *r == 'n' ? '\n' : *r;
    } else *w++ = *r;
  }
  *w = 0;
}

static void tokenize(char *line) {
  ntok = 0;
  char *p = line;
  while (*p && ntok < MAXTOK) {
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#') break;
    if (*p == '"') {
      char *start = ++p;
      while (*p && !(*p == '"' && p[-1] != '\\')) p++;
      if (*p) *p++ = 0;
      unescape(start);
      tok[ntok++] = start;
    } else {
      tok[ntok++] = p;
      while (*p && *p != ' ' && *p != '\t') p++;
      if (*p) *p++ = 0;
    }
  }
}

static int ival(int i, int def) { return i < ntok ? atoi(tok[i]) : def; }
static const char *sval(int i) { return i < ntok ? tok[i] : NULL; }

/* ---------------------------------------------------------------- etykiety */
typedef struct { char name[40]; int cmd; } Label;
typedef struct { char name[40]; int *target; int line; } Fixup;
static Label labels[256]; static int nlabels;
static Fixup fixups[512]; static int nfixups;
typedef struct { int cmd; char name[40]; int line; } CallFix;
static CallFix callfix[512]; static int ncallfix;

static void need_label(const char *name, int *target) {
  if (!name) { err("brak nazwy etykiety", NULL); return; }
  if (nfixups >= 512) return;
  snprintf(fixups[nfixups].name, 40, "%s", name);
  fixups[nfixups].target = target;
  fixups[nfixups].line = curLine;
  nfixups++;
}

static void resolve_labels(void) {
  for (int i = 0; i < nfixups; i++) {
    int found = -1;
    for (int k = 0; k < nlabels; k++) if (!strcmp(labels[k].name, fixups[i].name)) found = labels[k].cmd;
    if (found < 0) { int l = curLine; curLine = fixups[i].line; err("nieznana etykieta '%s'", fixups[i].name); curLine = l; }
    *fixups[i].target = found < 0 ? 0 : found;
  }
  nlabels = 0; nfixups = 0;
}

/* ---------------------------------------------------------------- sekcje */
enum { SEC_NONE, SEC_GAME, SEC_ITEM, SEC_ENEMY, SEC_MAP, SEC_TILES, SEC_SCRIPT, SEC_MENU, SEC_EVENT, SEC_PLAY };
static char *plays; static int nplays, capplays;
static void play_line(const char *s) { /* scenki uliczne: treść czyta kx_stage */
  int n = (int)strlen(s); if (nplays + n + 2 > capplays) { capplays = (nplays + n + 2) * 2 + 4096; plays = realloc(plays, (size_t)capplays); }
  memcpy(plays + nplays, s, (size_t)n); nplays += n; plays[nplays++] = '\n'; plays[nplays] = 0;
}
const char *story_plays(void) { return plays ? plays : ""; }
static int sec;
static int curScript = -1;
static MapDef *curMap;
static int curMapRows;
static ItemDef *curItem;
static EnemyDef *curEnemy;
static int menuCmd = -1;

static Cmd *emit(int op) {
  if (S.ncmds >= MAX_CMDS) { err("za dużo komend", NULL); return &S.cmds[MAX_CMDS - 1]; }
  Cmd *c = &S.cmds[S.ncmds++];
  memset(c, 0, sizeof *c);
  c->op = op;
  c->line = curLine;
  return c;
}

static void end_script(void) {
  if (curScript >= 0) {
    emit(OP_END);
    resolve_labels();
    S.scripts[curScript].len = S.ncmds - S.scripts[curScript].start;
  }
  curScript = -1;
}

static void close_section(void) {
  if (sec == SEC_MENU) { err("brak 'endmenu'", NULL); sec = SEC_SCRIPT; }
  if (sec == SEC_SCRIPT) end_script();
  if (sec == SEC_TILES) err("brak 'endtiles'", NULL);
  sec = SEC_NONE;
}

static void parse_cond_ent(EntDef *e, int from) {
  e->condVar[0] = e->condVar[1] = e->condVar[2] = -1;
  int k = 0;
  for (int i = from; i < ntok; i++) {
    if (!strcmp(tok[i], "sit")) e->pose = AN_SIT;
    else if (!strcmp(tok[i], "dance")) e->pose = AN_DANCE;
    else if (!strcmp(tok[i], "play")) e->pose = AN_PLAY;
    else if ((!strcmp(tok[i], "if") || !strcmp(tok[i], "ifnot")) && k < 3) {
      if (i + 1 >= ntok) { err("brak zmiennej po '%s'", tok[i]); break; }
      e->condNeg[k] = !strcmp(tok[i], "ifnot");
      e->condVar[k] = var_find(tok[i + 1], 1);
      S.varReads[e->condVar[k]]++;
      k++;
      i++;
    } else if (!strcmp(tok[i], "wander")) e->wander = 1;
    else if (!strcmp(tok[i], "once")) e->once = 1;
  }
}

/* warunek opcji menu: zwraca liczbę zjedzonych tokenów */
static int parse_cond(int i, int *type, int *a, int *b) {
  *type = CND_NONE; *a = *b = 0;
  if (i >= ntok) return 0;
  const char *t = tok[i];
  if (!strcmp(t, "if") || !strcmp(t, "ifnot")) {
    *type = !strcmp(t, "if") ? CND_IF : CND_IFNOT;
    *a = var_find(sval(i + 1) ? sval(i + 1) : "?", 1); S.varReads[*a]++;
    return 2;
  }
  if (!strcmp(t, "ifge") || !strcmp(t, "iflt")) {
    *type = !strcmp(t, "ifge") ? CND_GE : CND_LT;
    *a = var_find(sval(i + 1) ? sval(i + 1) : "?", 1); S.varReads[*a]++;
    *b = ival(i + 2, 0);
    return 3;
  }
  if (!strcmp(t, "ifgold")) { *type = CND_GOLD; *a = ival(i + 1, 0); return 2; }
  if (!strcmp(t, "ifhas")) {
    *type = CND_HAS;
    *a = item_find(sval(i + 1) ? sval(i + 1) : "");
    if (*a < 0) err("nieznany przedmiot '%s'", sval(i + 1));
    *b = 1;
    return 2;
  }
  return 0;
}

/* polecenia misji (mission.c) */
static int veh_find(const char *s) {
  static const char *VN[VT_N] = {"sedan", "coupe", "roadster", "limo", "taxi", "police", "van", "pickup", "truck", "coal", "tanker", "boxtruck", "tudor", "wagon", "aero", "speedster", "special", "phaeton", "hearse", "ambulance"};
  for (int i = 0; s && i < VT_N; i++) if (!strcmp(s, VN[i])) return i;
  err("nieznane auto '%s'", s ? s : "");
  return 0;
}
static const char *at_map(int i) { /* @mapa albo @dzielnica; bez niej współrzędne miasta */
  if (sval(i) && sval(i)[0] == '@') return sval(i) + 1;
  err("oczekiwano @miejsca, jest '%s'", sval(i) ? sval(i) : "");
  return "miasto";
}
static int cval(int i) { return sval(i) ? (int)lround(atof(sval(i)) * 100) : 0; }
static int parse_mission(const char *c) {
  int t = 0;
  while (t < MI_COUNT && strcmp(MI_NAMES[t], c)) t++;
  if (t >= MI_COUNT) return 0;
  Cmd *k = emit(OP_MISSION);
  k->n = t;
  k->i[9] = -1;
  switch (t) {
    case MI_REACH: case MI_PARK: /* reach "cel" @miejsce X Y [promień]  albo  reach "cel" @npc [promień] */
      k->s[0] = sval(1); k->s[1] = at_map(2);
      if (ntok >= 5) { k->i[0] = ival(3, 0); k->i[1] = ival(4, 0); k->i[2] = sval(5) ? cval(5) / 10 : t == MI_PARK ? 40 : 25; }
      else { k->i[3] = 1; k->i[2] = sval(3) ? cval(3) / 10 : 25; }
      break;
    case MI_BOARD: case MI_LOSECOPS: case MI_FAILED: k->s[0] = sval(1); break;
    case MI_MCAR: /* mcar TYP KOLOR @miejsce X Y */
      k->i[0] = veh_find(sval(1)); k->i[1] = ival(2, 0); k->s[1] = at_map(3); k->i[2] = ival(4, 0); k->i[3] = ival(5, 0); break;
    case MI_NPCCAR: /* npccar TYP KOLOR @skąd X Y @dokąd X Y [prędkość%] [flee] */
      k->i[0] = veh_find(sval(1)); k->i[1] = ival(2, 0); k->s[1] = at_map(3); k->i[2] = ival(4, 0); k->i[3] = ival(5, 0);
      k->s[2] = at_map(6); k->i[4] = ival(7, 0); k->i[5] = ival(8, 0); k->i[6] = ival(9, 100); k->i[7] = sval(10) ? !strcmp(sval(10), "flee") ? 1 : !strcmp(sval(10), "roam") ? 2 : 0 : 0; break; /* roam: ucieka i kluczy po mieście, aż ktoś go zgubi */
    case MI_TAIL: k->s[0] = sval(1); k->i[0] = ival(2, 34); need_label(sval(3), &k->i[9]); break;
    case MI_WRECK: k->s[0] = sval(1); need_label(sval(2), &k->i[9]); break;
    case MI_WANTED: k->i[0] = ival(1, 1); break;
    case MI_TIMER: k->i[0] = ival(1, 0); if (k->i[0] > 0) need_label(sval(2), &k->i[9]); break;
    case MI_GUARD: { /* guard WRÓG [@miejsce] X Y KIERUNEK [wander | patrol X2 Y2] */
      int at = sval(2) && sval(2)[0] == '@';
      k->s[0] = sval(1) ? sval(1) : ""; if (at) k->s[1] = sval(2) + 1;
      if (enemy_find(k->s[0]) < 0) err("nieznany wróg '%s'", k->s[0]);
      k->i[0] = ival(2 + at, 0); k->i[1] = ival(3 + at, 0); k->i[2] = dir_parse(sval(4 + at)); k->i[3] = sval(5 + at) && !strcmp(sval(5 + at), "wander");
      if (sval(5 + at) && !strcmp(sval(5 + at), "patrol")) { k->i[4] = ival(6 + at, 0); k->i[5] = ival(7 + at, 0); k->i[6] = 1; } /* patrol X2 Y2 */
      break;
    }
    case MI_STEALTH: k->i[0] = strcmp(sval(1) ? sval(1) : "off", "off") != 0; if (k->i[0]) need_label(sval(1), &k->i[9]); break;
    case MI_SUB:
      k->s[0] = sval(2) ? sval(2) : ""; k->i[0] = speaker_find(sval(1) ? sval(1) : "");
      if (k->i[0] < 0) err("nieznany mówca '%s'", sval(1));
      break;
    case MI_TITLE: k->s[0] = sval(1) ? sval(1) : ""; k->s[1] = sval(2) ? sval(2) : ""; break;
    case MI_TIME: k->i[0] = ival(1, 12); k->i[1] = ival(2, 0); break;
    case MI_WEATHER: /* weather auto | 0 | clear fair overcast fog drizzle rain storm snow blizzard */
      k->i[0] = !sval(1) || !strcmp(sval(1), "auto") ? -1 : !strcmp(sval(1), "0") ? KXW_FAIR : kxw_find(sval(1));
      if (k->i[0] < 0 && sval(1) && strcmp(sval(1), "auto")) err("nieznana pogoda '%s'", sval(1));
      break;
    case MI_RIDE: k->s[0] = sval(1) ? sval(1) : ""; k->s[1] = sval(2) ? sval(2) : ""; break;
    case MI_CAM: { /* cam orbit X Y promień wysokość stopnie/s kąt | cam shot X Y H CX CY CH [X2 Y2 H2] | cam off */
      const char *m = sval(1) ? sval(1) : "off";
      k->i[9] = !strcmp(m, "orbit") ? 1 : !strcmp(m, "shot") ? 2 : 0;
      if (!k->i[9] && strcmp(m, "off")) err("nieznana kamera '%s'", m);
      for (int i = 0; i < 9; i++) k->i[i] = cval(2 + i);
      break;
    }
    case MI_SHOT: { /* shot CEL [bliski|sredni|szeroki|plecy|gora] [low|eye|high] [push|pull|orbit|crane|hold] [sekundy] ["podpis"]; CEL: hero, postać, car, target, enemies, @miejsce X Y */
      int a = 2; k->s[0] = sval(1) ? sval(1) : "hero"; k->i[2] = 2; k->i[3] = 1; k->i[4] = KXD_PUSH; k->i[5] = 25;
      if (k->s[0][0] == '@') { k->s[1] = k->s[0] + 1; k->i[0] = ival(2, 0); k->i[1] = ival(3, 0); a = 4; }
      for (; a < ntok; a++) {
        static const char *const SZ[] = {"-", "bliski", "sredni", "szeroki", "plecy", "gora"}, *const LV[] = {"low", "eye", "high"}, *const MV[] = {"hold", "push", "pull", "orbit", "crane"};
        int hit = 0;
        for (int i = 1; i < 6; i++) if (!strcmp(tok[a], SZ[i])) { k->i[2] = i; hit = 1; }
        for (int i = 0; i < 3; i++) if (!strcmp(tok[a], LV[i])) { k->i[3] = i; hit = 1; }
        for (int i = 0; i < 5; i++) if (!strcmp(tok[a], MV[i])) { k->i[4] = i; hit = 1; }
        if (!hit && isdigit((unsigned char)tok[a][0])) { k->i[5] = (int)lround(atof(tok[a]) * 10); hit = 1; }
        if (!hit) k->s[2] = tok[a];
      }
      break;
    }
    case MI_ACTOR: /* actor ID MÓWCA [@miejsce] X Y KIERUNEK [klip] [door]: postać tylko na czas sceny */
    case MI_PLACE: /* place ID|hero [@miejsce] X Y KIERUNEK */
    case MI_GO: { /* go ID [@miejsce] X Y [run] | go ID to ID2 [run]; ruch w tle, waitgo czeka na dojście */
      int a = t == MI_ACTOR ? 3 : 2;
      k->s[0] = sval(1) ? sval(1) : "";
      if (t == MI_ACTOR) { k->i[9] = speaker_find(sval(2) ? sval(2) : ""); if (k->i[9] < 0) err("nieznany mówca '%s'", sval(2)); }
      if (t == MI_GO && sval(2) && !strcmp(sval(2), "to")) { k->s[2] = sval(3) ? sval(3) : ""; k->i[4] = sval(4) != NULL; break; }
      if (sval(a) && sval(a)[0] == '@') k->s[1] = sval(a++) + 1;
      k->i[0] = cval(a); k->i[1] = cval(a + 1);
      if (t == MI_GO) { k->i[4] = sval(a + 2) && !strcmp(sval(a + 2), "run"); break; }
      k->i[2] = dir_parse(sval(a + 2));
      if (t == MI_ACTOR) for (int q = a + 3; q < ntok; q++) { if (!strcmp(tok[q], "door")) k->i[3] = 1; else k->s[2] = tok[q]; }
      break;
    }
    case MI_EXIT: k->s[0] = sval(1) ? sval(1) : ""; break;
    case MI_ACT: /* act ID KLIP|off [once] [rzecz w dłoni: papers cig cane cup bottle case] */
      k->s[0] = sval(1) ? sval(1) : ""; k->s[2] = sval(2) ? sval(2) : "off";
      for (int a = 3; a < ntok; a++) {
        static const struct { const char *n; int p; } PR[] = {{"paper", PR_PAPER}, {"cig", PR_CIG}, {"umbrella", PR_UMBRELLA}, {"case", PR_CASE}, {"papers", PR_PAPERS}, {"bottle", PR_BOTTLE}, {"cup", PR_CUP}, {"cane", PR_CANE}, {"bag", PR_BAG}, {"clipboard", PR_CLIPBOARD}, {"crate", PR_CRATE}, {"letter", PR_LETTER}, {"handbag", PR_HANDBAG}};
        int hit = !strcmp(tok[a], "once"); if (hit) k->i[0] = 1;
        for (unsigned i = 0; i < sizeof PR / sizeof PR[0]; i++) if (!strcmp(tok[a], PR[i].n)) { k->i[1] = PR[i].p; hit = 1; }
        if (!hit) err("act: nieznane '%s'", tok[a]);
      }
      break;
    case MI_TURN: /* turn ID ID2 | turn ID left|right|up|down */
      k->s[0] = sval(1) ? sval(1) : ""; k->s[2] = sval(2);
      if (sval(2) && (!strcmp(sval(2), "left") || !strcmp(sval(2), "right") || !strcmp(sval(2), "up") || !strcmp(sval(2), "down"))) { k->i[2] = dir_parse(sval(2)); k->s[2] = NULL; }
      break;
    case MI_CHAPTER: case MI_PASSED: k->s[0] = sval(1) ? sval(1) : ""; k->s[2] = sval(2) ? sval(2) : ""; break;
    case MI_SAFE: k->i[0] = ival(1, 3); need_label(sval(2), &k->i[9]); break;
    case MI_SETCLOCK: k->i[0] = ival(1, 12); k->i[1] = ival(2, 0); k->s[0] = sval(3); break;
    case MI_SURVIVE: k->i[0] = ival(1, 30); k->s[0] = sval(2); break;
    case MI_CREW: k->s[0] = sval(1) ? sval(1) : ""; if (enemy_find(k->s[0]) < 0) err("nieznany wróg '%s'", k->s[0]); k->i[0] = ival(2, 2); break;
    default: break;
  }
  return 1;
}

static void parse_script_line(char *line) {
  if (line[0] == ':') { /* etykieta */
    char *n = line + 1;
    while (*n == ' ') n++;
    char *e = n;
    while (*e && *e != ' ' && *e != '\r') e++;
    *e = 0;
    if (nlabels < 256) { snprintf(labels[nlabels].name, 40, "%s", n); labels[nlabels].cmd = S.ncmds; nlabels++; }
    return;
  }
  int quoted = line[0] == '"';
  tokenize(line);
  if (!ntok) return;
  const char *c = tok[0];

  if (sec == SEC_MENU) {
    if (!strcmp(c, "opt")) {
      if (S.nopts >= MAX_OPTS) { err("za dużo opcji", NULL); return; }
      MenuOpt *o = &S.opts[S.nopts++];
      o->text = sval(1) ? sval(1) : "?";
      need_label(sval(2), &o->target);
      parse_cond(3, &o->condType, &o->condA, &o->condB);
      S.cmds[menuCmd].i[1]++;
    } else if (!strcmp(c, "endmenu")) {
      if (S.cmds[menuCmd].i[1] == 0) err("puste menu", NULL);
      sec = SEC_SCRIPT;
    } else err("w menu dozwolone tylko 'opt' i 'endmenu', jest '%s'", c);
    return;
  }

  if (quoted) { /* kwestia aktualnego mówcy */
    Cmd *k = emit(OP_SAY);
    k->s[0] = tok[0];
    k->i[0] = -2;
    return;
  }

  if (!strcmp(c, "say")) {
    Cmd *k = emit(OP_SAY);
    int sp = speaker_find(sval(1) ? sval(1) : "");
    if (sp < 0 && strcmp(sval(1) ? sval(1) : "", "-")) err("nieznany mówca '%s'", sval(1));
    k->i[0] = sp;
    k->s[0] = sval(2) ? sval(2) : "";
  } else if (!strcmp(c, "as")) {
    Cmd *k = emit(OP_AS);
    k->i[0] = -1;
    if (sval(1) && strcmp(sval(1), "-")) {
      k->i[0] = speaker_find(sval(1));
      if (k->i[0] < 0) err("nieznany mówca '%s'", sval(1));
    }
    k->i[1] = sval(2) ? !strcmp(sval(2), "phone") ? -2 : speaker_find(sval(2)) : -1; /* as KTO DO_KOGO | as KTO phone: sam głos w słuchawce */
    if (sval(2) && k->i[1] == -1) err("nieznany mówca '%s'", sval(2));
  } else if (!strcmp(c, "menu")) {
    Cmd *k = emit(OP_MENU);
    k->i[0] = S.nopts;
    k->i[1] = 0;
    menuCmd = (int)(k - S.cmds);
    sec = SEC_MENU;
  } else if (!strcmp(c, "goto")) {
    Cmd *k = emit(OP_GOTO);
    need_label(sval(1), &k->i[0]);
  } else if (!strcmp(c, "if") || !strcmp(c, "ifnot") || !strcmp(c, "ifge") || !strcmp(c, "iflt") ||
             !strcmp(c, "ifgold") || !strcmp(c, "ifhas")) {
    Cmd *k = emit(OP_IF);
    int used = parse_cond(0, &k->i[0], &k->i[1], &k->i[2]);
    need_label(sval(used), &k->i[3]);
  } else if (!strcmp(c, "set") || !strcmp(c, "clear")) {
    Cmd *k = emit(OP_SET);
    if (!sval(1)) { err("brak zmiennej", NULL); return; }
    k->i[0] = var_find(sval(1), 1);
    S.varWrites[k->i[0]]++;
    k->i[1] = !strcmp(c, "clear") ? 0 : ival(2, 1);
  } else if (!strcmp(c, "add")) {
    Cmd *k = emit(OP_ADD);
    if (!sval(1)) { err("brak zmiennej", NULL); return; }
    k->i[0] = var_find(sval(1), 1);
    S.varWrites[k->i[0]]++;
    k->i[1] = ival(2, 1);
  } else if (!strcmp(c, "give") || !strcmp(c, "take") || !strcmp(c, "equip")) {
    Cmd *k = emit(!strcmp(c, "give") ? OP_GIVE : !strcmp(c, "take") ? OP_TAKE : OP_EQUIP);
    k->i[0] = item_find(sval(1) ? sval(1) : "");
    if (k->i[0] < 0) err("nieznany przedmiot '%s'", sval(1));
    k->i[1] = ival(2, 1);
  } else if (!strcmp(c, "cash")) {
    emit(OP_CASH)->i[0] = ival(1, 0);
  } else if (!strcmp(c, "law")) { /* policja: free (puszczają), jail (areszt), hospital (szpital), dealer (salon aut), garage (warsztat) */
    static const char *LK[] = {"free", "jail", "hospital", "dealer", "garage"};
    Cmd *k = emit(OP_LAW);
    k->i[0] = -1;
    for (int i = 0; i < 5; i++) if (sval(1) && !strcmp(sval(1), LK[i])) { k->i[0] = i; k->s[0] = LK[i]; }
    if (k->i[0] < 0) err("nieznane polecenie law '%s'", sval(1) ? sval(1) : "");
  } else if (!strcmp(c, "dom")) { /* mieszkania i włamania (domy.c): dom sprzedaj | sejf */
    emit(OP_DOM)->s[0] = sval(1) ? sval(1) : "";
  } else if (!strcmp(c, "sleep")) {
    emit(OP_SLEEP)->i[0] = ival(1, 7); /* śpij do godziny H:00 (pełne zdrowie, zapis) */
  } else if (!strcmp(c, "heal")) {
    emit(OP_HEAL);
  } else if (!strcmp(c, "xp")) {
    emit(OP_XP)->i[0] = ival(1, 10);
  } else if (!strcmp(c, "hurt")) {
    emit(OP_HURT)->i[0] = ival(1, 1);
  } else if (!strcmp(c, "spawn")) {
    /* spawn WRÓG X Y [ally] */
    Cmd *k = emit(OP_SPAWN);
    k->s[0] = sval(1) ? sval(1) : "";
    if (enemy_find(k->s[0]) < 0) err("nieznany wróg '%s'", k->s[0]);
    int at = sval(2) && sval(2)[0] == '@';
    if (at) k->s[1] = sval(2) + 1;
    k->i[0] = ival(2 + at, 0); k->i[1] = ival(3 + at, 0);
    k->i[2] = sval(4 + at) && !strcmp(sval(4 + at), "ally");
  } else if (!strcmp(c, "waitkill")) {
    emit(OP_WAITKILL);
  } else if (!strcmp(c, "killall")) {
    emit(OP_KILLALL);
  } else if (!strcmp(c, "ranny")) { /* ranny MÓWCA ETYKIETA: kwestie mówcy wypowie ranny z ostatniej walki, a gdy nikt nie dycha, skok; ranny opatrz|ucieka|gasnie|zostaw */
    Cmd *k = emit(OP_RANNY); const char *a = sval(1) ? sval(1) : "";
    if (sval(2)) { k->n = 1; k->i[0] = speaker_find(a); if (k->i[0] < 0) err("nieznany mówca '%s'", a); need_label(sval(2), &k->i[1]); }
    else { k->s[0] = a; if (strcmp(a, "opatrz") && strcmp(a, "ucieka") && strcmp(a, "gasnie") && strcmp(a, "siada") && strcmp(a, "zostaw")) err("ranny: nieznane '%s'", a); }
  } else if (!strcmp(c, "weapon")) {
    Cmd *k = emit(OP_WEAPON);
    const char *w = sval(1) ? sval(1) : "";
    k->i[0] = !strcmp(w, "fists") ? WPN_FISTS : !strcmp(w, "pistol") ? WPN_PISTOL : !strcmp(w, "shotgun") ? WPN_SHOTGUN : !strcmp(w, "tommy") ? WPN_TOMMY : -1;
    if (k->i[0] < 0) err("nieznana broń '%s'", w);
    k->i[1] = ival(2, 0);
  } else if (!strcmp(c, "objective")) {
    Cmd *k = emit(OP_OBJECTIVE);
    k->s[0] = sval(1) ? sval(1) : "";
    /* opcjonalny znacznik celu: @id_npc albo @mapa X Y */
    k->s[1] = NULL; k->i[0] = k->i[1] = 0;
    if (sval(2) && sval(2)[0] == '@') {
      k->s[1] = sval(2) + 1;
      if (ntok > 4) { k->i[0] = ival(3, 0); k->i[1] = ival(4, 0); k->i[2] = 1; }
    }
  } else if (!strcmp(c, "tycoon")) {
    Cmd *k = emit(OP_TYCOON);
    k->s[0] = sval(1) ? sval(1) : "start";
    static const char *TK[] = {"start", "open", "respect", "heat", "invest", "soldiers", "booze", "politician", "rel", "war", "truce",
                               "ally", "infl", "loyal", "remove", "capo", "hurt", "spawn", "log"};
    int okk = 0;
    for (unsigned q = 0; q < sizeof TK / sizeof TK[0]; q++) if (!strcmp(k->s[0], TK[q])) okk = 1;
    if (!okk) err("nieznane polecenie tycoon '%s'", k->s[0]);
    k->s[1] = sval(2);
    k->i[0] = ival(3, 0);
  } else if (!strcmp(c, "armor")) {
    Cmd *k = emit(OP_EQUIP);
    k->i[0] = -1; k->i[1] = ival(1, 50);
  } else if (!strcmp(c, "battle")) {
    err("komenda 'battle' nie istnieje w wersji 3D (użyj spawn + waitkill)", NULL);
  } else if (!strcmp(c, "warp")) {
    Cmd *k = emit(OP_WARP);
    k->s[0] = sval(1) ? sval(1) : "";
    k->i[1] = ival(2, 0); k->i[2] = ival(3, 0); k->i[3] = dir_parse(sval(4));
    k->i[0] = -1; /* rozwiązywane po wczytaniu wszystkich map */
  } else if (!strcmp(c, "fade")) {
    emit(OP_FADE)->i[0] = sval(1) && !strcmp(sval(1), "out");
  } else if (!strcmp(c, "wait")) {
    emit(OP_WAIT)->i[0] = ival(1, 30);
  } else if (!strcmp(c, "sfx")) {
    Cmd *k = emit(OP_SFX);
    k->i[0] = sfx_find(sval(1) ? sval(1) : "");
    if (k->i[0] < 0) err("nieznany dźwięk '%s'", sval(1));
  } else if (!strcmp(c, "music")) {
    Cmd *k = emit(OP_MUSIC);
    k->s[0] = sval(1) ? sval(1) : "";
    if (strcmp(k->s[0], "-") && !music_exists(k->s[0])) err("nieznana muzyka '%s'", k->s[0]);
  } else if (!strcmp(c, "shake")) {
    emit(OP_SHAKE)->i[0] = ival(1, 6);
  } else if (!strcmp(c, "quest")) {
    Cmd *k = emit(OP_QUEST);
    k->s[0] = sval(1) ? sval(1) : "";
    k->s[1] = sval(2) ? sval(2) : "";
  } else if (!strcmp(c, "done")) {
    emit(OP_DONE)->s[0] = sval(1) ? sval(1) : "";
  } else if (!strcmp(c, "shop")) {
    Cmd *k = emit(OP_SHOP);
    for (int i = 1; i < ntok && k->n < MAX_ARGS; i++) {
      int it = item_find(tok[i]);
      if (it < 0) err("nieznany przedmiot '%s'", tok[i]);
      k->i[k->n++] = it < 0 ? 0 : it;
    }
  } else if (!strcmp(c, "save")) {
    emit(OP_SAVE);
  } else if (!strcmp(c, "ending")) {
    Cmd *k = emit(OP_ENDING);
    k->s[0] = sval(1) ? sval(1) : "KONIEC";
    k->s[1] = sval(2) ? sval(2) : "";
  } else if (!strcmp(c, "face") || !strcmp(c, "walk")) {
    Cmd *k = emit(!strcmp(c, "face") ? OP_FACE : OP_WALK);
    k->s[0] = sval(1) ? sval(1) : "hero";
    k->i[0] = dir_parse(sval(2));
    k->i[1] = ival(3, 1);
  } else if (!strcmp(c, "call") || !strcmp(c, "next")) {
    Cmd *k = emit(OP_CALL);
    k->i[1] = !strcmp(c, "next");
    if (ncallfix < 512) { callfix[ncallfix].cmd = (int)(k - S.cmds); snprintf(callfix[ncallfix].name, 40, "%s", sval(1) ? sval(1) : ""); callfix[ncallfix].line = curLine; ncallfix++; }
  } else if (!strcmp(c, "toast")) {
    emit(OP_TOAST)->s[0] = sval(1) ? sval(1) : "";
  } else if (!strcmp(c, "chance")) {
    Cmd *k = emit(OP_CHANCE);
    k->i[0] = ival(1, 50);
    need_label(sval(2), &k->i[1]);
  } else if (parse_mission(c)) {
  } else if (!strcmp(c, "end")) {
    emit(OP_END);
  } else {
    err("nieznana komenda '%s'", c);
  }
}

/* opis dużego miasta (generator tools/miasto.py) */
static float fval(int i) { return sval(i) ? (float)atof(sval(i)) : 0.0f; }
static const char *DECO_NAMES[DK_COUNT] = {"chimney", "gasholder", "watertower", "stockgate", "cattle", "boxcar", "tankcar", "locomotive", "silo", "crane",
  "fountain", "statue", "bandstand", "gazebo", "lighthouse", "boat", "freighter", "cabin", "woodpile", "lookout", "radiomast", "lumber", "coal", "stall",
  "gasstation", "parkrow", "parkbooth", "terminal", "hangar", "trimotor", "biplane", "windsock", "racetrack", "grandstand", "whitecity", "ferriswheel", "carousel", "tent", "loadbay", "truckspot"};
static int parse_city_line(MapDef *m, const char *c) {
  static const char *KW[] = {"street", "path", "pt", "node", "edge", "b", "rail", "station", "deco", "fence", "area", "hmap", "h"};
  int k = -1;
  for (int i = 0; i < 13; i++) if (!strcmp(c, KW[i])) k = i;
  if (k < 0) return 0;
  if (!m->city) {
    CityDef *n = m->city = (CityDef *)calloc(1, sizeof(CityDef));
#define CAP(f, N) n->f = calloc(N, sizeof *n->f)
    CAP(st, CM_STREET); CAP(pt, CM_PT); CAP(path, CM_PATH); CAP(node, CM_NODE); CAP(edge, CM_EDGE); CAP(b, CM_BLD); CAP(rail, CM_RAIL); CAP(sta, CM_STATION); CAP(deco, CM_DECO); CAP(fence, CM_FENCE);
#undef CAP
  }
  CityDef *g = m->city;
#define ROOM(n, cap) if (g->n >= (cap)) { err("za dużo wpisów '%s'", c); return 1; }
  switch (k) {
    case 0: {
      ROOM(nst, CM_STREET)
      CStreet *s = &g->st[g->nst++];
      s->ns = sval(1) && !strcmp(sval(1), "NS");
      s->typ = (u8)(sval(2) ? sval(2)[0] : 'S');
      s->sw = s->typ == 'N' ? 1 : s->typ == 'B' ? 3 : 2;
      s->rw = s->typ == 'M' ? 5 : s->typ == 'B' ? 7 : 3;
      s->pos = (short)ival(3, 0); s->a = (short)ival(4, 0); s->b = (short)ival(5, 0);
      snprintf(s->name, sizeof s->name, "%s", sval(6) ? sval(6) : "");
      break;
    }
    case 1: { ROOM(npath, CM_PATH) CPath *p = &g->path[g->npath++]; p->typ = sval(1) ? sval(1)[0] : 'R'; p->p0 = (short)g->npt; p->n = (short)ival(2, 0); break; }
    case 2: { ROOM(npt, CM_PT) CPt *p = &g->pt[g->npt++]; p->x = fval(1); p->z = fval(2); p->h = fval(3); break; }
    case 3: { ROOM(nnode, CM_NODE) CNode *n = &g->node[g->nnode++]; n->x = fval(1); n->z = fval(2); n->hx = fval(3); n->hz = fval(4); n->light = (u8)ival(5, 0); break; }
    case 4: { ROOM(nedge, CM_EDGE) CEdge *e = &g->edge[g->nedge++]; e->a = (short)ival(1, 0); e->b = (short)ival(2, 0); e->typ = sval(3) ? sval(3)[0] : 'S'; e->path = (short)ival(4, -1); break; }
    case 5: {
      ROOM(nb, CM_BLD)
      CBld *b = &g->b[g->nb++];
      b->x = (short)ival(1, 0); b->z = (short)ival(2, 0); b->w = (short)ival(3, 1); b->d = (short)ival(4, 1);
      b->floors = (u8)ival(5, 1); b->style = (u8)ival(6, 0); b->front = (u8)ival(7, 0); b->sign = (signed char)ival(8, -1); b->seed = (short)ival(9, 0);
      break;
    }
    case 6: { ROOM(nrail, CM_RAIL) CRail *r = &g->rail[g->nrail++]; r->p0 = (short)g->npt; r->n = (short)ival(1, 0); break; }
    case 7: { ROOM(nsta, CM_STATION) CStation *t = &g->sta[g->nsta++]; t->x = fval(1); t->z = fval(2); t->rail = (u8)ival(3, 0); snprintf(t->name, sizeof t->name, "%s", sval(4) ? sval(4) : ""); break; }
    case 8: {
      ROOM(ndeco, CM_DECO)
      CDeco *d = &g->deco[g->ndeco++];
      int kd = -1;
      for (int i = 0; i < DK_COUNT; i++) if (sval(1) && !strcmp(sval(1), DECO_NAMES[i])) kd = i;
      if (kd < 0) { err("nieznany obiekt miasta '%s'", sval(1)); kd = 0; }
      d->kind = (u8)kd; d->x = fval(2); d->z = fval(3); d->yaw = fval(4); d->s = fval(5) > 0 ? fval(5) : 1;
      break;
    }
    case 9: { ROOM(nfence, CM_FENCE) CFence *f = &g->fence[g->nfence++]; f->x0 = (short)ival(1, 0); f->z0 = (short)ival(2, 0); f->x1 = (short)ival(3, 0); f->z1 = (short)ival(4, 0); f->kind = (u8)ival(5, 0); break; }
    case 10: break; /* area: opisowo */
    case 11:
      g->hx = ival(1, 0); g->hz = ival(2, 0); g->hw = ival(3, 0); g->hh = ival(4, 0); g->hn = 0;
      g->hm = (unsigned short *)calloc((size_t)(g->hw * g->hh + 1), sizeof(unsigned short));
      break;
    case 12: {
      static const char A[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz()";
      const char *s = sval(1);
      while (s && s[0] && s[1] && g->hn < g->hw * g->hh) {
        const char *p = strchr(A, s[0]), *q = strchr(A, s[1]);
        g->hm[g->hn++] = (unsigned short)(((p ? p - A : 0) << 6) | (q ? q - A : 0));
        s += 2;
      }
      break;
    }
  }
#undef ROOM
  return 1;
}

static void parse_map_line(char *line) {
  tokenize(line);
  if (!ntok) return;
  const char *c = tok[0];
  MapDef *m = curMap;
  if (!strcmp(c, "name")) snprintf(m->name, sizeof m->name, "%s", sval(1) ? sval(1) : "");
  else if (!strcmp(c, "music")) { snprintf(m->music, sizeof m->music, "%s", sval(1) ? sval(1) : ""); if (!music_exists(m->music)) err("nieznana muzyka '%s'", m->music); }
  else if (!strcmp(c, "bg")) snprintf(m->bg, sizeof m->bg, "%s", sval(1) ? sval(1) : "");
  else if (!strcmp(c, "night")) m->night = ival(1, 120);
  else if (!strcmp(c, "rain")) m->rain = ival(1, 1);
  else if (!strcmp(c, "interior")) { m->interior = 1; m->ceil = sval(1) ? (float)atof(sval(1)) : 1.6f; }
  else if (!strcmp(c, "nocleg")) m->sen = 1;
  else if (!strcmp(c, "floors")) m->floors = ival(1, 3);
  else if (!strcmp(c, "ceiling")) { const char *v = sval(1) ? sval(1) : ""; m->ceilStyle = !strcmp(v, "tin") ? 1 : !strcmp(v, "plaster") ? 2 : !strcmp(v, "beams") ? 3 : !strcmp(v, "dark") ? 4 : 0; }
  else if (!strcmp(c, "lamps")) { const char *v = sval(1) ? sval(1) : ""; m->lampStyle = !strcmp(v, "ceillamp") ? 1 : !strcmp(v, "lantern") ? 2 : !strcmp(v, "globe") ? 3 : 0; }
  else if (!strcmp(c, "tint") && sval(3)) { m->tint[0] = (float)atof(sval(1)); m->tint[1] = (float)atof(sval(2)); m->tint[2] = (float)atof(sval(3)); }
  else if (!strcmp(c, "ambient")) {
    static const char *AN[] = {"-", "street", "harbor", "room", "crowd", "office", "church", "warehouse"};
    m->ambient = -1;
    for (int k = 0; k < 8; k++) if (sval(1) && !strcmp(sval(1), AN[k])) m->ambient = k;
    if (m->ambient < 0) { err("nieznany ambient '%s'", sval(1)); m->ambient = 0; }
  }
  else if (!strcmp(c, "district")) m->district = ival(1, 0);
  else if (!strcmp(c, "region")) {
    /* region ID X Y W H "NAZWA" MUZYKA DZIELNICA AMBIENT WEJŚCIE_X WEJŚCIE_Y KIERUNEK */
    if (S.nregions >= MAX_REGIONS) { err("za dużo regionów", NULL); return; }
    Region *g = &S.regions[S.nregions++];
    memset(g, 0, sizeof *g);
    snprintf(g->id, sizeof g->id, "%s", sval(1) ? sval(1) : "?");
    g->map = (int)(m - S.maps);
    g->x = ival(2, 0); g->y = ival(3, 0); g->w = ival(4, 1); g->h = ival(5, 1);
    snprintf(g->name, sizeof g->name, "%s", sval(6) ? sval(6) : "");
    snprintf(g->music, sizeof g->music, "%s", sval(7) ? sval(7) : "");
    if (g->music[0] && !music_exists(g->music)) err("nieznana muzyka '%s'", g->music);
    g->district = ival(8, 0);
    static const char *AN[] = {"-", "street", "harbor", "room", "crowd", "office", "church", "warehouse"};
    for (int k = 0; k < 8; k++) if (sval(9) && !strcmp(sval(9), AN[k])) g->ambient = k;
    g->ex = ival(10, g->x); g->ey = ival(11, g->y); g->edir = dir_parse(sval(12));
  }
  else if (parse_city_line(m, c)) {}
  else if (!strcmp(c, "entry")) { m->ex = ival(1, 0); m->ey = ival(2, 0); m->edir = dir_parse(sval(3)); }
  else if (!strcmp(c, "tiles")) { sec = SEC_TILES; curMapRows = 0; }
  else if (!strcmp(c, "npc") || !strcmp(c, "obj") || !strcmp(c, "warp") || !strcmp(c, "event") || !strcmp(c, "mob")) {
    if (m->nents >= MAX_ENTS) { err("za dużo obiektów na mapie", NULL); return; }
    EntDef *e = &m->ents[m->nents++];
    memset(e, 0, sizeof *e);
    e->script = -1;
    e->toMap = -1;
    if (!strcmp(c, "npc") || !strcmp(c, "obj")) {
      /* npc ID X Y SPRITE DIR SKRYPT [wander] [if X] */
      e->type = !strcmp(c, "npc") ? ENT_NPC : ENT_OBJ;
      snprintf(e->id, sizeof e->id, "%s", sval(1) ? sval(1) : "?");
      e->x = ival(2, 0); e->y = ival(3, 0);
      snprintf(e->sprite, sizeof e->sprite, "%s", sval(4) ? sval(4) : "");
      if (!art_exists(e->sprite)) err("nieznany sprite '%s'", e->sprite);
      e->dir = dir_parse(sval(5));
      /* nazwa skryptu rozwiązywana później — trzymamy w enemies[] tymczasowo */
      snprintf(e->enemies, sizeof e->enemies, "%s", sval(6) ? sval(6) : "-");
      parse_cond_ent(e, 7);
    } else if (!strcmp(c, "warp")) {
      /* warp X Y MAPA TX TY [dir] [if X] */
      e->type = ENT_WARP;
      e->x = ival(1, 0); e->y = ival(2, 0);
      snprintf(e->sprite, sizeof e->sprite, "%s", sval(3) ? sval(3) : "");
      e->toX = ival(4, 0); e->toY = ival(5, 0); e->toDir = dir_parse(sval(6));
      parse_cond_ent(e, 7);
    } else if (!strcmp(c, "event")) {
      /* event X Y SKRYPT [once] [if X] */
      e->type = ENT_EVENT;
      e->x = ival(1, 0); e->y = ival(2, 0);
      snprintf(e->enemies, sizeof e->enemies, "%s", sval(3) ? sval(3) : "-");
      snprintf(e->id, sizeof e->id, "ev%d_%d", e->x, e->y);
      parse_cond_ent(e, 4);
    } else {
      /* mob X Y SPRITE WROGOWIE [if X] */
      e->type = ENT_MOB;
      e->x = ival(1, 0); e->y = ival(2, 0);
      snprintf(e->sprite, sizeof e->sprite, "%s", sval(3) ? sval(3) : "");
      if (!art_exists(e->sprite)) err("nieznany sprite '%s'", e->sprite);
      snprintf(e->enemies, sizeof e->enemies, "%s", sval(4) ? sval(4) : "");
      char tmp[64];
      snprintf(tmp, sizeof tmp, "%s", e->enemies);
      for (char *x = strtok(tmp, ","); x; x = strtok(NULL, ","))
        if (enemy_find(x) < 0) err("nieznany wróg '%s'", x);
      snprintf(e->id, sizeof e->id, "mob%d_%d", e->x, e->y);
      e->wander = 1;
      parse_cond_ent(e, 5);
      for (int i = 5; i < ntok; i++) if (!strcmp(tok[i], "ally")) e->ally = 1;
      if (e->enemies[0] && enemy_find(e->enemies) < 0) err("nieznany wróg '%s'", e->enemies);
    }
  } else err("nieznana właściwość mapy '%s'", c);
}

static void parse_tiles_line(char *line) {
  int L = (int)strlen(line);
  while (L > 0 && (line[L - 1] == '\r' || line[L - 1] == '\n')) line[--L] = 0;
  if (!strcmp(line, "endtiles")) {
    curMap->h = curMapRows;
    sec = SEC_MAP;
    return;
  }
  if (curMapRows >= MAX_MAP_H) { err("mapa za wysoka", NULL); return; }
  if (L > MAX_MAP_W) { err("mapa za szeroka", NULL); L = MAX_MAP_W; }
  if (curMapRows == 0) curMap->w = L;
  else if (L != curMap->w) {
    char b[32];
    snprintf(b, sizeof b, "%d", L);
    err("wiersz mapy ma inną szerokość (%s)", b);
  }
  for (int x = 0; x < L && x < MAX_MAP_W; x++) {
    if (!tile_valid(line[x])) { char b[2] = {line[x], 0}; err("nieznany kafelek '%s'", b); }
    TL(curMap, x, curMapRows) = (u8)line[x];
  }
  curMapRows++;
}

static void parse_kv(char *line) {
  tokenize(line);
  if (!ntok) return;
  const char *k = tok[0];
  if (sec == SEC_GAME) {
    if (!strcmp(k, "title")) snprintf(S.title, sizeof S.title, "%s", sval(1) ? sval(1) : "");
    else if (!strcmp(k, "start")) {
      snprintf(S.startMap, sizeof S.startMap, "%s", sval(1) ? sval(1) : "");
      S.startX = ival(2, 0); S.startY = ival(3, 0); S.startDir = dir_parse(sval(4));
      snprintf(S.startScript, sizeof S.startScript, "%s", sval(5) ? sval(5) : "");
    } else if (!strcmp(k, "hq")) {
      snprintf(S.hqMap, sizeof S.hqMap, "%s", sval(1) ? sval(1) : "");
      S.hqX = ival(2, 0); S.hqY = ival(3, 0); S.hqDir = dir_parse(sval(4));
    } else if (!strcmp(k, "stat")) {
      if (S.nstats < MAX_STATS) {
        snprintf(S.stats[S.nstats].var, 32, "%s", sval(1) ? sval(1) : "");
        snprintf(S.stats[S.nstats].label, 40, "%s", sval(2) ? sval(2) : "");
        int v = var_find(S.stats[S.nstats].var, 1);
        S.varReads[v]++;
        S.nstats++;
      }
    } else if (!strcmp(k, "speaker")) {
      if (S.nspeakers < MAX_SPEAKERS) {
        Speaker *s = &S.speakers[S.nspeakers++];
        snprintf(s->id, sizeof s->id, "%s", sval(1) ? sval(1) : "");
        snprintf(s->name, sizeof s->name, "%s", sval(2) ? sval(2) : "");
        snprintf(s->sprite, sizeof s->sprite, "%s", sval(3) ? sval(3) : "");
        if (s->sprite[0] && strcmp(s->sprite, "-") && !art_exists(s->sprite)) err("nieznany sprite '%s'", s->sprite);
      }
    } else err("nieznany klucz '%s'", k);
  } else if (sec == SEC_ITEM) {
    ItemDef *it = curItem;
    if (!strcmp(k, "name")) snprintf(it->name, sizeof it->name, "%s", sval(1) ? sval(1) : "");
    else if (!strcmp(k, "desc")) snprintf(it->desc, sizeof it->desc, "%s", sval(1) ? sval(1) : "");
    else if (!strcmp(k, "power")) it->power = ival(1, 0);
    else if (!strcmp(k, "price")) it->price = ival(1, 0);
    else if (!strcmp(k, "type")) {
      const char *t = sval(1) ? sval(1) : "";
      it->type = !strcmp(t, "heal") ? IT_HEAL : !strcmp(t, "mana") ? IT_MANA : !strcmp(t, "elixir") ? IT_ELIXIR :
                 !strcmp(t, "weapon") ? IT_WEAPON : !strcmp(t, "armor") ? IT_ARMOR : !strcmp(t, "charm") ? IT_CHARM : !strcmp(t, "ammo") ? IT_AMMO : IT_KEY;
    } else err("nieznany klucz przedmiotu '%s'", k);
  } else if (sec == SEC_ENEMY) {
    EnemyDef *e = curEnemy;
    if (!strcmp(k, "name")) snprintf(e->name, sizeof e->name, "%s", sval(1) ? sval(1) : "");
    else if (!strcmp(k, "sprite")) { snprintf(e->sprite, sizeof e->sprite, "%s", sval(1) ? sval(1) : ""); if (!art_exists(e->sprite)) err("nieznany sprite '%s'", e->sprite); }
    else if (!strcmp(k, "stats")) {
      /* stats HP OBRAŻENIA CELNOŚĆ% SZYBKOŚĆ KASA */
      e->hp = ival(1, 30); e->dmg = ival(2, 8); e->acc = ival(3, 40); e->speed = ival(4, 10); e->cash = ival(5, 0);
    } else if (!strcmp(k, "weapon")) {
      const char *w = sval(1) ? sval(1) : "";
      e->weapon = !strcmp(w, "fists") ? WPN_FISTS : !strcmp(w, "shotgun") ? WPN_SHOTGUN : !strcmp(w, "tommy") ? WPN_TOMMY : WPN_PISTOL;
    } else if (!strcmp(k, "boss")) e->boss = ival(1, 1);
    else err("nieznany klucz wroga '%s'", k);
  }
}

/* wydarzenie miejskie: script, npc SPRITE [SPRITE2 SPRITE3], call "tekst", hours OD DO, weight N, region ID, once, if/ifnot ZMIENNA */
static void parse_event_line(char *line) {
  tokenize(line);
  if (!ntok) return;
  const char *k = tok[0];
  EventDef *d = &S.events[S.nevents - 1];
  if (!strcmp(k, "script")) snprintf(d->scriptName, sizeof d->scriptName, "%s", sval(1) ? sval(1) : "");
  else if (!strcmp(k, "npc")) { for (int i = 0; i < 3 && sval(i + 1); i++) { snprintf(d->sprite[i], sizeof d->sprite[i], "%s", sval(i + 1)); if (!art_exists(d->sprite[i])) err("nieznany sprite '%s'", d->sprite[i]); } }
  else if (!strcmp(k, "call")) snprintf(d->call, sizeof d->call, "%s", sval(1) ? sval(1) : "");
  else if (!strcmp(k, "hours")) { d->h0 = ival(1, 0); d->h1 = ival(2, 24); }
  else if (!strcmp(k, "weight")) d->weight = ival(1, 10);
  else if (!strcmp(k, "region")) snprintf(d->regionName, sizeof d->regionName, "%s", sval(1) ? sval(1) : "");
  else if (!strcmp(k, "once")) d->once = 1;
  else if (!strcmp(k, "if") || !strcmp(k, "ifnot")) {
    int q = 0; while (q < 2 && d->condVar[q] >= 0) q++;
    d->condVar[q] = var_find(sval(1) ? sval(1) : "?", 1); d->condNeg[q] = !strcmp(k, "ifnot"); S.varReads[d->condVar[q]]++;
  } else err("nieznany klucz wydarzenia '%s'", k);
}

static void begin_section(char *line) {
  close_section();
  tokenize(line + 1);
  const char *t = ntok ? tok[0] : "";
  const char *id = ntok > 1 ? tok[1] : "";
  if (!strcmp(t, "game")) sec = SEC_GAME;
  else if (!strcmp(t, "item")) {
    if (S.nitems >= MAX_ITEMS) { err("za dużo przedmiotów", NULL); return; }
    curItem = &S.items[S.nitems++];
    memset(curItem, 0, sizeof *curItem);
    snprintf(curItem->id, sizeof curItem->id, "%s", id);
    curItem->type = IT_KEY;
    sec = SEC_ITEM;
  } else if (!strcmp(t, "enemy")) {
    if (S.nenemies >= MAX_ENEMIES) { err("za dużo wrogów", NULL); return; }
    curEnemy = &S.enemies[S.nenemies++];
    memset(curEnemy, 0, sizeof *curEnemy);
    snprintf(curEnemy->id, sizeof curEnemy->id, "%s", id);
    curEnemy->weapon = WPN_PISTOL;
    sec = SEC_ENEMY;
  } else if (!strcmp(t, "map")) {
    if (S.nmaps >= MAX_MAPS) { err("za dużo map", NULL); return; }
    curMap = &S.maps[S.nmaps++];
    memset(curMap, 0, sizeof *curMap);
    snprintf(curMap->id, sizeof curMap->id, "%s", id);
    snprintf(curMap->bg, sizeof curMap->bg, "street");
    curMap->floors = 3;
    curMap->ex = curMap->ey = -1;
    curMap->ceil = 1.6f;
    sec = SEC_MAP;
  } else if (!strcmp(t, "script")) {
    if (S.nscripts >= MAX_SCRIPTS) { err("za dużo skryptów", NULL); return; }
    if (script_find(id) >= 0) err("powtórzona nazwa skryptu '%s'", id);
    curScript = S.nscripts++;
    snprintf(S.scripts[curScript].name, sizeof S.scripts[curScript].name, "%s", id);
    S.scripts[curScript].start = S.ncmds;
    nlabels = 0; nfixups = 0;
    sec = SEC_SCRIPT;
  } else if (!strcmp(t, "event")) {
    if (S.nevents >= MAX_EVENTS) { err("za dużo wydarzeń", NULL); return; }
    EventDef *d = &S.events[S.nevents++];
    memset(d, 0, sizeof *d);
    snprintf(d->id, sizeof d->id, "%s", id);
    d->h1 = 24; d->weight = 10; d->region = -1; d->line = curLine;
    d->condVar[0] = d->condVar[1] = d->condVar[2] = -1;
    char vn[40]; snprintf(vn, sizeof vn, "_zd_%s", id); d->doneVar = var_find(vn, 1);
    sec = SEC_EVENT;
  } else if (!strcmp(t, "scenka")) {
    char q[80]; snprintf(q, sizeof q, "play %s", id); play_line(q); sec = SEC_PLAY;
  } else if (!strcmp(t, "end")) {
    sec = SEC_NONE;
  } else err("nieznana sekcja '@%s'", t);
}

int cond_check(int type, int a, int b) {
  switch (type) {
    case CND_IF: return H.vars[a] != 0;
    case CND_IFNOT: return H.vars[a] == 0;
    case CND_GE: return H.vars[a] >= b;
    case CND_LT: return H.vars[a] < b;
    case CND_GOLD: return H.gold >= a;
    case CND_HAS: return a >= 0 && H.inv[a] >= b;
    default: return 1;
  }
}

int story_load(const char *text) {
  memset(&S, 0, sizeof S);
  sec = SEC_NONE; curScript = -1; nlabels = nfixups = ncallfix = 0; nplays = 0;
  size_t n = strlen(text);
  char *buf = (char *)malloc(n + 1); /* celowo nie zwalniany — komendy wskazują do środka */
  memcpy(buf, text, n + 1);
  char *p = buf;
  curLine = 0;
  ndfiles = 0;
  errText[0] = 0;
  while (p && *p) {
    char *nl = strchr(p, '\n');
    if (nl) *nl = 0;
    curLine++;
    char *line = p;
    p = nl ? nl + 1 : NULL;
    int L = (int)strlen(line);
    while (L > 0 && line[L - 1] == '\r') line[--L] = 0;
    if (!strncmp(line, "#@file ", 7)) { /* początek kolejnego pliku danych */
      if (sec == SEC_TILES) err("brak 'endtiles'", NULL);
      if (ndfiles < 48) { dfiles[ndfiles].start = curLine; snprintf(dfiles[ndfiles].name, sizeof dfiles[0].name, "%s", line + 7); ndfiles++; }
      continue;
    }
    if (sec == SEC_TILES) { parse_tiles_line(line); continue; }
    char *t = line;
    while (*t == ' ' || *t == '\t') t++;
    if (!*t || *t == '#') continue;
    if (*t == '@') { begin_section(t); continue; }
    switch (sec) {
      case SEC_SCRIPT: case SEC_MENU: parse_script_line(t); break;
      case SEC_MAP: parse_map_line(t); break;
      case SEC_EVENT: parse_event_line(t); break;
      case SEC_PLAY: play_line(t); break;
      case SEC_GAME: case SEC_ITEM: case SEC_ENEMY: parse_kv(t); break;
      default: err("tekst poza sekcją", NULL);
    }
  }
  close_section();
  { int e = scenki_load(story_plays()); if (e) err("%s", scenki_err()); }

  /* rozwiązywanie odwołań między sekcjami */
  for (int i = 0; i < ncallfix; i++) {
    curLine = callfix[i].line;
    int s = script_find(callfix[i].name);
    if (s < 0) err("nieznany skrypt '%s'", callfix[i].name);
    S.cmds[callfix[i].cmd].i[0] = s < 0 ? 0 : s;
  }
  for (int i = 0; i < S.ncmds; i++) {
    Cmd *c = &S.cmds[i];
    curLine = c->line;
    if (c->op == OP_WARP) {
      c->i[0] = map_resolve(c->s[0], &c->i[1], &c->i[2]);
      if (c->i[0] < 0) err("nieznana mapa '%s'", c->s[0]);
    }
    int rel = (c->n == MI_ACTOR || c->n == MI_PLACE || c->n == MI_GO) && c->s[1] && (!strcmp(c->s[1], "hero") || !strcmp(c->s[1], "target")); /* położenie względem bohatera albo auta celu */
    if (c->op == OP_MISSION && c->s[1] && c->n != MI_TITLE && c->n != MI_RIDE && !rel) { /* miejsca w poleceniach misji */
      if ((c->n == MI_REACH || c->n == MI_PARK) && c->i[3]) {
        int ok = 0;
        for (int m = 0; m < S.nmaps && !ok; m++) for (int q = 0; q < S.maps[m].nents; q++) if (!strcmp(S.maps[m].ents[q].id, c->s[1])) { ok = 1; break; }
        if (!ok && strcmp(c->s[1], "ranny")) err("reach: brak postaci '%s'", c->s[1]);
      } else {
        int x = c->n == MI_MCAR || c->n == MI_NPCCAR ? c->i[2] : c->i[0], y = c->n == MI_MCAR || c->n == MI_NPCCAR ? c->i[3] : c->i[1];
        if (c->n == MI_ACTOR || c->n == MI_PLACE || c->n == MI_GO) { x /= 100; y /= 100; } /* sceny: położenie z ułamkiem kafla */
        int m = map_resolve(c->s[1], &x, &y);
        if (m < 0) err("nieznane miejsce '%s'", c->s[1]);
        else if (x < 0 || y < 0 || x >= S.maps[m].w || y >= S.maps[m].h) err("miejsce poza mapą '%s'", c->s[1]);
        else if ((c->n == MI_REACH || c->n == MI_ACTOR || c->n == MI_PLACE || c->n == MI_GO) && tile_solid(TL(&S.maps[m], x, y))) warn("cel misji albo aktor na ścianie: %s", c->s[1]);
        if (c->s[2] && c->n == MI_NPCCAR) { x = c->i[4]; y = c->i[5]; if (map_resolve(c->s[2], &x, &y) < 0) err("nieznane miejsce '%s'", c->s[2]); }
      }
    }
  }
  for (int i = 0; i < S.nevents; i++) {
    EventDef *d = &S.events[i];
    curLine = d->line;
    d->script = script_find(d->scriptName);
    if (d->script < 0) err("nieznany skrypt '%s'", d->scriptName);
    if (d->regionName[0] && (d->region = region_find(d->regionName)) < 0) err("nieznana dzielnica '%s'", d->regionName);
  }
  for (int m = 0; m < S.nmaps; m++) {
    MapDef *md = &S.maps[m];
    curLine = 0;
    if (md->w == 0 || md->h == 0) err("mapa '%s' nie ma kafelków", md->id);
    for (int k = 0; k < md->nents; k++) {
      EntDef *e = &md->ents[k];
      char where[80];
      snprintf(where, sizeof where, "%s (%d,%d)", md->id, e->x, e->y);
      if (e->x < 0 || e->y < 0 || e->x >= md->w || e->y >= md->h) err("obiekt poza mapą: %s", where);
      if (e->type == ENT_NPC || e->type == ENT_OBJ || e->type == ENT_EVENT) {
        if (strcmp(e->enemies, "-")) {
          e->script = script_find(e->enemies);
          if (e->script < 0) { char b[120]; snprintf(b, sizeof b, "%s w %s", e->enemies, where); err("nieznany skrypt '%s'", b); }
        }
        e->enemies[0] = 0;
      }
      if (e->type == ENT_WARP && !strcmp(e->sprite, "@powrot")) e->toMap = WARP_BACK;
      else if (e->type == ENT_WARP) {
        e->toMap = map_resolve(e->sprite, &e->toX, &e->toY);
        if (e->toMap < 0) { char b[120]; snprintf(b, sizeof b, "%s z %s", e->sprite, where); err("nieznana mapa docelowa '%s'", b); }
        else {
          MapDef *t = &S.maps[e->toMap];
          if (e->toX < 0 || e->toY < 0 || e->toX >= t->w || e->toY >= t->h || tile_solid(TL(t, e->toX, e->toY))) {
            char b[120]; snprintf(b, sizeof b, "%s -> %s (%d,%d)", where, t->id, e->toX, e->toY);
            err("cel przejścia na ścianie/poza mapą: %s", b);
          }
        }
      }
      if ((e->type == ENT_NPC || e->type == ENT_MOB) && e->x < md->w && e->y < md->h && tile_solid(TL(md, e->x, e->y)))
        warn("postać stoi na ścianie: %s", where);
    }
  }
  if (!S.errors) { rooms_dress(); domy_init(); }
  if (map_find(S.startMap) < 0) err("nieznana mapa startowa '%s'", S.startMap);
  if (S.hqMap[0] && map_find(S.hqMap) < 0) err("nieznana mapa kwatery '%s'", S.hqMap);
  if (S.startScript[0] && script_find(S.startScript) < 0) err("nieznany skrypt startowy '%s'", S.startScript);
  for (int v = 0; v < S.nvars; v++)
    if (S.varReads[v] && !S.varWrites[v] && S.varnames[v][0] != '_') { curLine = 0; warn("zmienna '%s' jest sprawdzana, ale nigdy ustawiana", S.varnames[v]); }
  return S.errors;
}
