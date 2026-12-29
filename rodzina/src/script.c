/* Maszyna wirtualna skryptów fabularnych + okno dialogowe i menu wyborów.
 * Dialogi i wybory zatrzymują gracza; "waitkill" pozwala walczyć, a skrypt czeka. */
#include "engine.h"
#include "kx_ui.h"

enum { VS_IDLE, VS_RUN, VS_SAY, VS_MENU, VS_FADE, VS_WAIT, VS_WALK, VS_SHOP, VS_KILL, VS_TYCOON, VS_GOAL, VS_UI, VS_RANNY };
/* VS_GOAL: misja czeka na cel, a gracz działa swobodnie (rozmowa z kimś innym zawiesza misję na chwilę);
 * VS_UI: karta tytułowa, sejf, zegar — ekran misji blokuje gracza */

int g_forceChoice = -1;
int g_forceQ[64], g_forceN, g_forceI;

typedef struct {
  int state, pc, sp, stack[8], script;
  int speaker;
  Ent *self;
  int wait;
  char lines[32][256];
  int nlines, page, shown, pageChars, hasText;
  char name[40];
  unsigned portrait;
  float barT; /* animacja pasów kinowych */
  int to;     /* do kogo mówi (as KTO DO_KOGO), -1 = reżyser zgaduje */
  int mFirst, mCount, mCur;
  Ent *walkE;
  float walkX, walkZ;
  int fadeTarget;
  int steps;
} Vm;
static Vm V, bg; /* bg: misja zawieszona na czas rozmowy pobocznej */
static int hasBg;
static int skipping; static float skipT; /* przewijanie sceny: przytrzymany Esc */

#define DLG_X 150.0f
#define DLG_W 980.0f
#define DLG_Y 556.0f
#define DLG_H 162.0f
#define DLG_LINES 3
#define DLG_FS 25.0f

int script_running(void) { return V.state != VS_IDLE && V.state != VS_GOAL; }
float script_reading(void) { /* ~14 znaków na sekundę i chwila na decyzję */
  static int last = -1;
  if (V.state != VS_SAY && V.state != VS_MENU) return 0;
  if (V.pc * 8 + V.page == last) return 0;
  last = V.pc * 8 + V.page;
  return V.state == VS_MENU ? 4.0f : 0.7f + V.pageChars / 14.0f;
}
int script_has_bg(void) { return hasBg; }
int script_active(void) { return V.state != VS_IDLE || hasBg; }
Ent *script_self(void) { return V.state != VS_IDLE ? V.self : NULL; }
int script_blocking(void) {
  return V.state == VS_SAY || V.state == VS_MENU || V.state == VS_FADE || V.state == VS_WALK || V.state == VS_WAIT || V.state == VS_RUN || V.state == VS_UI || scena_busy();
}
/* rozmowy w sklepach zostają w oczach gracza: to szybkie sprawy, nie sceny */
static int cinematic(int pc) {
  static int last = -1, ok;
  int i = 0;
  if (pc < 0) return 0;
  while (i < S.nscripts && !(pc >= S.scripts[i].start && pc < S.scripts[i].start + S.scripts[i].len)) i++;
  if (i >= S.nscripts) return 0;
  if (i != last) { last = i; ok = 1; for (int k = S.scripts[i].start; k < S.scripts[i].start + S.scripts[i].len; k++) if (S.cmds[k].op == OP_SHOP) ok = 0; }
  return ok;
}

void script_stop(void) {
  V.state = VS_IDLE;
  V.self = NULL;
  V.sp = 0;
  V.hasText = 0;
  if (hasBg) { float b = V.barT; V = bg; V.barT = b; hasBg = 0; } /* wraca misja */
}
void script_abort(void) {
  hasBg = 0;
  script_stop();
  mission_reset();
}
/* punkt kontrolny: nazwa skryptu i miejsce w nim (względem początku, więc przetrwa zmiany w innych skryptach) */
int script_pos(char *name, int n, int *off) {
  const Vm *v = hasBg ? &bg : &V;
  if (v->state == VS_IDLE) return 0;
  for (int i = 0; i < S.nscripts; i++)
    if (v->pc >= S.scripts[i].start && v->pc < S.scripts[i].start + S.scripts[i].len) { snprintf(name, n, "%s", S.scripts[i].name); *off = v->pc - S.scripts[i].start; return 1; }
  return 0;
}
int script_resume(const char *name, int off) {
  int i = script_find(name);
  if (i < 0 || off < 0 || off >= S.scripts[i].len) return 0;
  script_start(i, NULL);
  V.pc = S.scripts[i].start + off;
  return 1;
}

void script_start(int idx, Ent *self) {
  if (idx < 0 || idx >= S.nscripts) return;
  if (V.state == VS_GOAL) { bg = V; hasBg = 1; }
  memset(&V, 0, sizeof V);
  V.pc = S.scripts[idx].start;
  V.speaker = V.to = -1;
  V.self = self;
  V.state = VS_RUN;
}

/* rozmowa ułożona w locie (domy.c): tekst, potem wybór z listy; wynik dostaje cb. on: bity dostępnych odpowiedzi */
static struct { void (*cb)(int); int n; char text[ASK_MAX][96]; } Ask;
static void say(const char *text, int sp);
void script_ask(const char *name, int type, const char *text, const char *const *opt, unsigned on, int n, void (*cb)(int)) {
  if (V.state == VS_GOAL) { bg = V; hasBg = 1; }
  float bar = V.barT;
  memset(&V, 0, sizeof V);
  V.barT = bar; V.pc = -1; V.speaker = -1;
  n = CLAMP(n, 0, ASK_MAX);
  Ask.cb = cb; Ask.n = n;
  for (int i = 0; i < n; i++) {
    snprintf(Ask.text[i], sizeof Ask.text[i], "%s", opt[i]);
    S.opts[MAX_OPTS + i] = (MenuOpt){Ask.text[i], -1, on >> i & 1 ? CND_NONE : CND_GOLD, 1 << 30, 0};
  }
  V.mFirst = MAX_OPTS; V.mCount = n;
  say(text, -1);
  if (name) snprintf(V.name, sizeof V.name, "%s", name);
  V.portrait = human_portrait(type);
}
static int menu_hit(int mx, int my);
static int opt_enabled(int i);
static int vis_len(const char *s) {
  int n = 0;
  const char *p = s;
  while (*p) {
    if (p[0] == '{' && p[1] && p[2] == '}') { p += 3; continue; }
    utf8_next(&p);
    n++;
  }
  return n;
}

static void page_setup(void) {
  V.shown = 0;
  V.pageChars = 0;
  for (int i = V.page * DLG_LINES; i < V.nlines && i < (V.page + 1) * DLG_LINES; i++) V.pageChars += vis_len(V.lines[i]);
}

static void say(const char *text, int sp) {
  V.name[0] = 0;
  V.portrait = 0;
  if (sp >= 0 && sp < S.nspeakers) {
    snprintf(V.name, sizeof V.name, "%s", S.speakers[sp].name);
    if (S.speakers[sp].sprite[0] && strcmp(S.speakers[sp].sprite, "-")) V.portrait = human_portrait(human_find(S.speakers[sp].sprite));
  }
  float width = DLG_W - 70;
  V.nlines = g_render ? d2_wrap(FONT_SANS, DLG_FS, text, width, V.lines, 32) : 1;
  if (!g_render) snprintf(V.lines[0], 256, "%s", text);
  if (V.nlines == 0) { V.nlines = 1; V.lines[0][0] = 0; }
  V.page = 0;
  V.hasText = 1;
  page_setup();
  V.state = VS_SAY;
}

static void toast_fmt(const char *fmt, const char *a, int n) {
  char b[160];
  snprintf(b, sizeof b, fmt, a, n);
  ui_toast(b);
}

static int is_stat(int var) {
  for (int i = 0; i < S.nstats; i++)
    if (!strcmp(S.stats[i].var, S.varnames[var])) return i;
  return -1;
}

static void exec(void) {
  V.steps = 0;
  while (V.state == VS_RUN) {
    if (++V.steps > 3000) {
      fprintf(stderr, "skrypt: za dużo kroków (pętla?) w linii %d\n", S.cmds[V.pc].line);
      script_stop();
      return;
    }
    if (V.pc < 0 || V.pc >= S.ncmds) { script_stop(); return; }
    Cmd *c = &S.cmds[V.pc++];
    switch (c->op) {
      case OP_SAY: {
        int sp = c->i[0] == -2 ? V.speaker : c->i[0];
        say(c->s[0], sp);
        if (cinematic(V.pc - 1)) scena_line(sp, c->i[0] == -2 ? V.to : -1, c->s[0], V.pageChars);
        break;
      }
      case OP_AS: V.speaker = c->i[0]; V.to = c->i[1]; break;
      case OP_MENU: {
        V.mFirst = c->i[0];
        V.mCount = c->i[1];
        V.mCur = 0;
        for (int i = 0; i < V.mCount; i++)
          if (cond_check(S.opts[V.mFirst + i].condType, S.opts[V.mFirst + i].condA, S.opts[V.mFirst + i].condB)) { V.mCur = i; break; }
        V.state = VS_MENU; skipping = 0;
        if (V.hasText) scena_menu();
        break;
      }
      case OP_GOTO: V.pc = c->i[0]; break;
      case OP_IF: if (cond_check(c->i[0], c->i[1], c->i[2])) V.pc = c->i[3]; break;
      case OP_SET: H.vars[c->i[0]] = c->i[1]; world_refresh_visibility(); break;
      case OP_ADD: {
        H.vars[c->i[0]] += c->i[1];
        world_refresh_visibility();
        int st = is_stat(c->i[0]);
        if (st >= 0 && c->i[1]) {
          char b[80];
          snprintf(b, sizeof b, "%s %+d", S.stats[st].label, c->i[1]);
          ui_toast(b);
        }
        break;
      }
      case OP_GIVE:
        H.inv[c->i[0]] += c->i[1];
        if (S.items[c->i[0]].type == IT_ARMOR) H.armor = H.armor + S.items[c->i[0]].power > 100 ? 100 : H.armor + S.items[c->i[0]].power;
        if (c->i[1] > 1) toast_fmt("Otrzymano: %s x%d", S.items[c->i[0]].name, c->i[1]);
        else toast_fmt("Otrzymano: %s", S.items[c->i[0]].name, 0);
        sfx_play(SFX_CHEST);
        break;
      case OP_TAKE:
        H.inv[c->i[0]] -= c->i[1];
        if (H.inv[c->i[0]] < 0) H.inv[c->i[0]] = 0;
        toast_fmt("Oddano: %s", S.items[c->i[0]].name, 0);
        break;
      case OP_EQUIP: /* "armor N": kamizelka */
        H.armor = c->i[1] > 100 ? 100 : c->i[1];
        ui_toast("Kamizelka kuloodporna");
        break;
      case OP_CASH: {
        H.gold += c->i[0];
        if (H.gold < 0) H.gold = 0;
        char b[40];
        snprintf(b, sizeof b, "%+d $", c->i[0]);
        ui_toast(b);
        if (c->i[0] > 0) sfx_play(SFX_CHEST);
        break;
      }
      case OP_HEAL: H.hp = H.mhp; sfx_play(SFX_HEAL); break;
      case OP_DOM: domy_script(c->s[0]); break;
      case OP_LAW:
        if (c->i[0] >= 3) { garage_open(c->i[0] == 3); if (g_mode == MODE_GARAGE) V.state = VS_SHOP; }
        else if (c->s[0]) { law_script(c->s[0]); if (g_mode == MODE_COURT) V.state = VS_SHOP; }
        break;
      case OP_SLEEP: {
        int mins = clock_sleep_until(c->i[0]);
        H.hp = H.mhp;
        char b[96];
        snprintf(b, sizeof b, "Przespałeś %d h %02d min. Jest %s.", mins / 60, mins % 60, clock_text());
        ui_toast(b);
        if (!g_autoplay && !g_testdrv) save_game();
        world_audio();
        break;
      }
      case OP_HURT: H.hp -= c->i[0]; if (H.hp < 1) H.hp = 1; W.hurtT = 18; sfx_play(SFX_HURT); break;
      case OP_WARP: if (c->i[0] >= 0) world_load_map(c->i[0], c->i[1], c->i[2], c->i[3]); break;
      case OP_FADE: V.fadeTarget = c->i[0] ? 255 : 0; V.state = VS_FADE; break;
      case OP_WAIT: V.wait = c->i[0]; V.state = VS_WAIT; break;
      case OP_SFX: sfx_play(c->i[0]); break;
      case OP_MUSIC: music_play(strcmp(c->s[0], "-") ? c->s[0] : NULL); break;
      case OP_SHAKE: gfx_shake(c->i[0]); break;
      case OP_QUEST: quest_set(c->s[0], c->s[1]); break;
      case OP_DONE: quest_done(c->s[0]); break;
      case OP_SHOP: {
        const char *ids[MAX_ARGS];
        for (int i = 0; i < c->n; i++) ids[i] = S.items[c->i[i]].id;
        ui_open_shop(ids, c->n);
        V.state = VS_SHOP;
        break;
      }
      case OP_SAVE: ui_toast(save_game() ? "Gra zapisana" : "Nie udało się zapisać!"); break;
      case OP_ENDING: script_abort(); ui_ending_start(c->s[0], c->s[1]); return;
      case OP_FACE: {
        if (!strcmp(c->s[0], "hero")) { W.yaw = c->i[0] == DIR_DOWN ? 0 : c->i[0] == DIR_UP ? PI_F : c->i[0] == DIR_RIGHT ? PI_F / 2 : -PI_F / 2; break; }
        Ent *e = world_find_ent(c->s[0]);
        if (e) e->ang = c->i[0] == DIR_DOWN ? 0 : c->i[0] == DIR_UP ? PI_F : c->i[0] == DIR_RIGHT ? PI_F / 2 : -PI_F / 2;
        break;
      }
      case OP_WALK: {
        Ent *e = world_find_ent(c->s[0]);
        if (!e) break;
        static const int DXs[4] = {0, -1, 1, 0}, DZs[4] = {1, 0, 0, -1};
        V.walkE = e;
        V.walkX = e->x + DXs[c->i[0]] * c->i[1];
        V.walkZ = e->z + DZs[c->i[0]] * c->i[1];
        V.state = VS_WALK;
        break;
      }
      case OP_CALL:
        if (c->i[1]) { if (g_fuzz) { script_stop(); return; } V.sp = 0; V.pc = S.scripts[c->i[0]].start; break; } /* next: kolejny rozdział, bez powrotu */
        if (V.sp < 8) { V.stack[V.sp++] = V.pc; V.pc = S.scripts[c->i[0]].start; }
        break;
      case OP_MISSION: {
        int r = mission_exec(c);
        if (V.state != VS_RUN) return; /* porażka: skrypt przerwany */
        if (r) V.state = r == 2 ? VS_UI : VS_GOAL;
        break;
      }
      case OP_TOAST: ui_toast(c->s[0]); break;
      case OP_CHANCE: if (rand() % 100 < c->i[0]) V.pc = c->i[1]; break;
      case OP_SPAWN: {
        /* współrzędne względem dzielnicy (regionu), w której jest gracz */
        int ox = W.region >= 0 ? S.regions[W.region].x : 0, oy = W.region >= 0 ? S.regions[W.region].y : 0;
        if (c->s[1]) { ox = oy = 0; map_resolve(c->s[1], &ox, &oy); } /* spawn WRÓG @dzielnica X Y */
        scena_takeover(world_spawn(c->s[0], c->i[0] + ox, c->i[1] + oy, c->i[2]));
        break;
      }
      case OP_WAITKILL: V.state = VS_KILL; scena_show_enemies(H.objective); break;
      case OP_KILLALL: world_kill_all(); break;
      case OP_RANNY:
        if (!c->n) { ranny_script(c->s[0]); break; }
        if (g_autoplay) { if (g_forceN <= 0 && rand() % 4 == 0) V.pc = c->i[1]; break; }
        { Ent *e = ranny_pick(S.speakers[c->i[0]].sprite[0] == '-' ? -1 : human_find(S.speakers[c->i[0]].sprite)); if (e) { scena_ranny(c->i[0]); V.state = VS_RANNY; V.wait = 270; } else V.pc = c->i[1]; }
        break;
      case OP_WEAPON:
        if (c->i[0] >= 0) {
          int w = c->i[0];
          if (!H.hasWpn[w]) toast_fmt("Nowa broń: %s", WPN_NAMES[w], 0);
          H.hasWpn[w] = 1;
          H.ammo[w] += c->i[1];
          combat_top_up(w);
          if (w > H.weapon || H.weapon == WPN_FISTS) H.weapon = w;
          sfx_play(SFX_RELOAD);
        }
        break;
      case OP_OBJECTIVE:
        snprintf(H.objective, sizeof H.objective, "%s", c->s[0]);
        if (c->s[1] && c->i[2]) { int x = c->i[0], y = c->i[1]; int mm = map_resolve(c->s[1], &x, &y); world_marker_set(mm, x, y, NULL); }
        else world_marker_set(-1, 0, 0, c->s[1]);
        if (c->s[0][0]) { ui_toast("Nowy cel"); autosave_request(); }
        break;
      case OP_TYCOON:
        if (!strcmp(c->s[0], "start")) {
          hasBg = 0;
          tycoon_start(H.vars[var_find("ZAUFANIE", 1)]);
          script_stop();
          world_refresh_visibility();
          if (!g_autoplay) save_game();
          tycoon_open();
          return;
        }
        if (!strcmp(c->s[0], "open")) { tycoon_open(); V.state = VS_TYCOON; }
        else tycoon_script_cmd(c->s[0], c->s[1], c->i[0]);
        break;
      case OP_END:
        if (V.sp > 0) V.pc = V.stack[--V.sp];
        else { script_stop(); world_refresh_visibility(); return; }
        break;
      default: break;
    }
  }
  world_refresh_visibility();
}

static int opt_enabled(int i) {
  MenuOpt *o = &S.opts[V.mFirst + i];
  return cond_check(o->condType, o->condA, o->condB);
}

/* Esc przytrzymany: scena przelatuje do najbliższego wyboru albo do końca */
static int skip_step(void) {
  int in_scene = V.pc >= 0 && (V.state == VS_SAY || V.state == VS_WAIT || V.state == VS_WALK || V.state == VS_FADE || scena_busy());
  if (!skipping) {
    skipT = in_scene && in.held[BTN_B] ? skipT + 1 / 60.0f : 0;
    if (skipT > 0.75f) { skipping = 1; skipT = 0; }
  } else if (!script_blocking() || V.state == VS_MENU || V.state == VS_UI) skipping = 0;
  return skipping;
}
void script_update(void) {
  if (skip_step()) { scena_finish_walks(); scena_cut_short(); }
  if (scena_busy()) return; /* trwa wstawka pokazująca cel */
  switch (V.state) {
    case VS_IDLE: return;
    case VS_RUN: break;
    case VS_GOAL: case VS_UI: {
      int r = mission_poll();
      if (!r) return;
      if (r == 2) V.pc = mission_jump();
      V.state = VS_RUN;
      break;
    }
    case VS_SAY:
      if (g_autoplay || skipping) { V.state = V.pc < 0 && V.mCount ? VS_MENU : VS_RUN; if (skipping) V.hasText = 0; break; }
      if (scena_arriving()) { V.shown = 0; if (in.pressed[BTN_B]) V.shown = V.pageChars; return; } /* rozmówca dopiero podchodzi */
      if (V.shown < V.pageChars) {
        int before = V.shown;
        V.shown += in.held[BTN_A] ? 3 : 1;
        if (V.shown / 3 != before / 3) sfx_play(SFX_TEXT);
        if (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.pressed[BTN_B] || in.click) V.shown = V.pageChars;
        return;
      }
      if (in.pressed[BTN_A] || in.pressed[BTN_JUMP] || in.pressed[BTN_B] || in.click) {
        if ((V.page + 1) * DLG_LINES < V.nlines) { V.page++; page_setup(); scena_page(V.pageChars); sfx_play(SFX_BLIP); return; }
        if (V.pc < 0 && V.mCount) { V.state = VS_MENU; return; }
        V.state = VS_RUN;
        if (V.pc < 0 || !(V.pc < S.ncmds && S.cmds[V.pc].op == OP_MENU)) V.hasText = 0;
        break;
      }
      return;
    case VS_MENU: {
      int chosen = -1;
      if (g_autoplay) {
        if (g_forceI < g_forceN) {
          g_forceChoice = g_forceQ[g_forceI++];
          if (g_forceChoice >= V.mCount || !opt_enabled(g_forceChoice))
            printf("[test] UWAGA: wybór %d niedostępny w menu (linia %d)\n", g_forceChoice, V.pc > 0 ? S.cmds[V.pc - 1].line : 0);
        }
        if (g_forceChoice >= 0 && g_forceChoice < V.mCount && opt_enabled(g_forceChoice)) chosen = g_forceChoice;
        else {
          int en[24], ne = 0;
          for (int i = 0; i < V.mCount && ne < 24; i++) if (opt_enabled(i)) en[ne++] = i;
          chosen = ne ? en[rand() % ne] : 0;
        }
        g_forceChoice = -1;
      } else {
        if (in.rep[BTN_UP]) { V.mCur = (V.mCur + V.mCount - 1) % V.mCount; sfx_play(SFX_BLIP); }
        if (in.rep[BTN_DOWN]) { V.mCur = (V.mCur + 1) % V.mCount; sfx_play(SFX_BLIP); }
        for (int k = 0; k < 4 && k < V.mCount; k++)
          if (in.pressed[BTN_W1 + k]) { V.mCur = k; if (opt_enabled(k)) { chosen = k; sfx_play(SFX_OK); } }
        int hov = menu_hit(in.mx, in.my);
        static int lmx, lmy;
        if (hov >= 0 && (in.mx != lmx || in.my != lmy)) V.mCur = hov;
        lmx = in.mx; lmy = in.my;
        if (in.click && hov >= 0) {
          V.mCur = hov;
          if (opt_enabled(V.mCur)) { chosen = V.mCur; sfx_play(SFX_OK); }
          else sfx_play(SFX_CANCEL);
        } else if (in.pressed[BTN_A]) {
          if (opt_enabled(V.mCur)) { chosen = V.mCur; sfx_play(SFX_OK); }
          else sfx_play(SFX_CANCEL);
        }
      }
      if (chosen >= 0 && V.mFirst == MAX_OPTS) { void (*cb)(int) = Ask.cb; script_stop(); if (cb) cb(chosen); return; }
      if (chosen >= 0) {
        V.pc = S.opts[V.mFirst + chosen].target;
        V.hasText = 0;
        V.state = VS_RUN;
        break;
      }
      return;
    }
    case VS_FADE:
      if (g_fade < V.fadeTarget) g_fade = g_fade + 17 > 255 ? 255 : g_fade + 17;
      else if (g_fade > V.fadeTarget) g_fade = g_fade - 17 < 0 ? 0 : g_fade - 17;
      if (g_fade == V.fadeTarget) V.state = VS_RUN;
      else return;
      break;
    case VS_WAIT:
      if (g_autoplay || skipping || --V.wait <= 0) V.state = VS_RUN;
      else return;
      break;
    case VS_WALK: {
      Ent *e = V.walkE;
      float dx = V.walkX - e->x, dz = V.walkZ - e->z;
      float d = sqrtf(dx * dx + dz * dz);
      if (d > 0.04f && !g_autoplay && !skipping) {
        e->ang = atan2f(dx, dz);
        e->x += dx / d * 0.03f * g_spaceK; e->z += dz / d * 0.03f * g_spaceK;
        e->moving = 1;
        return;
      }
      e->x = V.walkX; e->z = V.walkZ; e->moving = 0;
      V.state = VS_RUN;
      break;
    }
    case VS_SHOP:
      if (g_mode == MODE_SHOP) return;
      V.state = VS_RUN;
      break;
    case VS_TYCOON:
      if (g_mode == MODE_TYCOON) return;
      V.state = VS_RUN;
      break;
    case VS_RANNY: /* zanim ktoś się odezwie, ma już leżeć */
      if (ranny_pada() && --V.wait > 0) return;
      V.state = VS_RUN;
      break;
    case VS_KILL:
      if (world_enemies_alive() > 0) {
        if (g_autoplay) world_kill_all();
        else if (g_storyboard) { extern int g_ranny_pewny; g_ranny_pewny = 1; for (int i = 0; i < W.n; i++) if (W.ents[i].vis && W.ents[i].hostile && !W.ents[i].dead) { W.ents[i].spawnT = 0; combat_kill(&W.ents[i]); } g_ranny_pewny = 0; }
        return;
      }
      world_mercy_reset();
      V.state = VS_RUN;
      break;
  }
  exec();
}

int script_view(int *full) { *full = V.shown >= V.pageChars; return V.state == VS_IDLE ? 0 : V.state == VS_SAY ? 1 : V.state == VS_MENU ? 2 : V.state == VS_KILL ? 3 : 4; }

/* ---------------------------------------------------------------- rysowanie */
static void menu_layout(float *x, float *y, float *w, float *rowH) {
  *rowH = 46;
  *w = 620;
  for (int i = 0; i < V.mCount; i++) *w = fmaxf(*w, d2_text_w(FONT_SANS, 20, S.opts[V.mFirst + i].text) + 84); /* długa odpowiedź mieści się w ramce */
  *x = (UI_W - *w) / 2;
  float h = V.mCount * *rowH;
  *y = (V.hasText ? DLG_Y - 34 : UI_H - 90) - h;
}
static int menu_hit(int mx, int my) {
  if (V.state != VS_MENU || mx < 0) return -1;
  float x, y, w, rh;
  menu_layout(&x, &y, &w, &rh);
  for (int i = 0; i < V.mCount; i++)
    if (mx >= x && mx < x + w && my >= y + i * rh && my < y + i * rh + rh - 6) return i;
  return -1;
}

/* napisy filmowe: nazwisko kapitalikami, tekst wyśrodkowany na miękkim cieniu; litery pojawiają się w tempie mowy */
static void draw_dialog(int full) {
  int i0 = V.page * DLG_LINES, n = V.nlines - i0 < DLG_LINES ? V.nlines - i0 : DLG_LINES, remain = full ? 99999 : V.shown;
  float y = DLG_Y + (DLG_LINES - n) * 10.0f, a = kxu_out(V.barT * 1.2f);
  if (V.name[0]) {
    float w = kxu_caps_w(FONT_BOLD, 16, V.name, 0.22f);
    kxu_caps_c(FONT_BOLD, 16, UI_W / 2, y - 6, V.name, 0.22f, kxu_a(UI_GOLD, a));
    d2_hgrad(UI_W / 2 - w / 2 - 110, y + 5, 92, 1.3f, 0x00D8B26A, kxu_a(UI_GOLD, a)); d2_hgrad(UI_W / 2 + w / 2 + 18, y + 5, 92, 1.3f, kxu_a(UI_GOLD, a), 0x00D8B26A);
  }
  y += 22;
  for (int i = i0; i < i0 + n && remain > 0; i++) {
    int L = vis_len(V.lines[i]);
    d2_text_n(FONT_SANS, DLG_FS, UI_W / 2 - d2_text_w(FONT_SANS, DLG_FS, V.lines[i]) / 2, y, V.lines[i], kxu_a(0xFFFFF8EA, a), remain);
    remain -= L;
    y += 33;
  }
  if (V.state == VS_SAY && V.shown >= V.pageChars) {
    float p = 0.5f + 0.5f * sinf(g_time * 4);
    kxu_diamond(UI_W / 2, UI_H - 20 + 2 * p, 5, kxu_a(UI_GOLD, 0.5f + 0.5f * p), 1);
  }
}

void script_draw(void) {
  if (V.state == VS_UI) mission_overlay();
  int active = V.state == VS_SAY || V.state == VS_MENU || (scena_on() && g_fade < 200);
  V.barT = kxu_to(kxu_id("kaszeta", 0), active ? 1 : 0, 0, 9);
  if (V.barT > 0) { /* kaszeta filmowa i cień pod napisami */
    float bh = 62 * (1 - (1 - V.barT) * (1 - V.barT));
    d2_rect(-400, -200, UI_W + 800, 200 + bh, 0xFF000000);
    d2_grad(-400, UI_H - 260, UI_W + 800, 261 - bh, 0x00000000, kxu_a(0xE8000000, V.barT));
    d2_rect(-400, UI_H - bh, UI_W + 800, bh + 200, 0xFF000000);
  }
  scena_draw_ui();
  if (V.pc >= 0 && scena_on() && !g_autoplay) { /* przewijanie sceny */
    float k = kxu_to(kxu_id("pomin", 0), skipT > 0.05f || skipping ? 1 : 0.42f, 0.42f, 8) * V.barT;
    const char *t = "Przytrzymaj, aby pominąć scenę"; float w = d2_text_w(FONT_SANS, 15, t);
    kxu_key(UI_W - 46 - w - 44, 20, 22, "Esc", k); d2_text(FONT_SANS, 15, UI_W - 40 - w, 23, t, kxu_a(UI_GREY, k));
    if (skipT > 0.02f || skipping) d2_rect(UI_W - 40 - w, 46, w * (skipping ? 1 : CLAMP(skipT / 0.75f, 0, 1)), 2, UI_GOLD);
  }
  if (V.state == VS_SAY) draw_dialog(0);
  if (V.state == VS_MENU) {
    if (V.hasText) draw_dialog(1);
    float x, y, w, rh;
    menu_layout(&x, &y, &w, &rh);
    for (int i = 0; i < V.mCount; i++) {
      int en = opt_enabled(i);
      float yy = y + i * rh, k = kxu_to(kxu_id("opcja-d", i + V.mFirst * 16), i == V.mCur, 0, 15), e = kxu_out((kxu_age(kxu_id("opcja-w", i + V.mFirst * 16)) - i * 0.05f) / 0.3f);
      char num[8];
      snprintf(num, sizeof num, "%d", i + 1);
      kxu_chip(x - 20 * (1 - e), yy, w, rh - 6, e);
      kxu_select(x - 20 * (1 - e), yy, w, rh - 6, k * e);
      kxu_key(x + 12 + 6 * k, yy + 8, 24, num, e * (en ? 1 : 0.4f));
      d2_text_sh(FONT_SANS, 20, x + 52 + 8 * k, yy + 8, S.opts[V.mFirst + i].text, kxu_a(!en ? UI_DIM : kxu_mix(UI_CREAM, 0xFFFFF1CC, k), e));
    }
  }
}
