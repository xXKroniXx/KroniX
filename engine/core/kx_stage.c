/* kx_stage — sztuki uliczne: opis w kx_stage.h */
#include "kx_stage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- tekst → kroki */
static int put(KxstBook *b, const char *s, int n) { /* te same napisy leżą w pamięci raz */
  for (int i = 0; i < b->ntxt;) { int l = (int)strlen(b->txt + i); if (l == n && !memcmp(b->txt + i, s, (size_t)n)) return i; i += l + 1; }
  if (b->ntxt + n + 1 > b->captxt) { int c = (b->ntxt + n + 1) * 2 + 1024; if (c > 32000) c = 32000; if (b->ntxt + n + 1 > c) return -1; char *q = realloc(b->txt, (size_t)c); if (!q) return -1; b->txt = q; b->captxt = c; }
  int o = b->ntxt; memcpy(b->txt + o, s, (size_t)n); b->txt[o + n] = 0; b->ntxt += n + 1; return o;
}
static void bad(KxstBook *b, int line, const char *what, const char *w, int n) {
  if (!b->errs++) snprintf(b->err, sizeof b->err, "sztuki, wiersz %d: %s '%.*s'", line, what, n > 60 ? 60 : n, w);
}
/* następne słowo: napis w cudzysłowie, średnik albo ciąg bez spacji */
static const char *word(const char **p, const char *e, int *n) {
  const char *s = *p; while (s < e && (*s == ' ' || *s == '\t')) s++;
  if (s >= e || *s == '#') { *p = e; *n = 0; return NULL; }
  if (*s == '"') { const char *q = ++s; while (q < e && *q != '"') q++; *n = (int)(q - s); *p = q < e ? q + 1 : e; return s; }
  if (*s == ';') { *p = s + 1; *n = 1; return s; }
  const char *q = s; while (q < e && *q != ' ' && *q != '\t' && *q != ';') q++;
  *n = (int)(q - s); *p = q; return s;
}
static int is(const char *w, int n, const char *k) { return (int)strlen(k) == n && !memcmp(w, k, (size_t)n); }
static float numv(const char *w, int n) { char t[32]; if (n > 31) n = 31; memcpy(t, w, (size_t)n); t[n] = 0; return (float)atof(t); }
#define GROW(arr, n) do { if (((n) & ((n) - 1)) == 0 || !(arr)) { void *q_ = realloc(arr, sizeof *(arr) * (size_t)((n) ? (n) * 2 : 1)); if (!q_) return b->errs + 1; (arr) = q_; } } while (0)

int kxst_parse(KxstBook *b, const char *text) {
  typedef struct { KxstStep s; uint8_t role; } Raw;
  Raw *raw = NULL; int nraw = 0, line = 0; KxstPlay *p = NULL;
  memset(b, 0, sizeof *b);
  for (const char *s = text; ; ) {
    const char *e = strchr(s, '\n'); if (!e) e = s + strlen(s);
    const char *q = s, *le = e > s && e[-1] == '\r' ? e - 1 : e; int n; line++;
    const char *w = word(&q, le, &n);
    int next = !*e || (w && is(w, n, "play")); /* koniec sztuki: kroki idą do wspólnej tablicy, po kolei rolami */
    if (next && p) {
      p->label = b->nlabel;
      for (int r = 0; r < p->nrole; r++) {
        p->first[r] = b->nstep;
        for (int i = 0; i < nraw; i++) if (raw[i].role == r) {
          if (raw[i].s.verb >= 0 && b->txt[raw[i].s.verb] == ':') { GROW(b->label, b->nlabel); b->label[b->nlabel++] = (KxstLabel){(short)put(b, b->txt + raw[i].s.verb + 1, (int)strlen(b->txt + raw[i].s.verb + 1)), b->nstep - p->first[r], (uint8_t)r}; continue; }
          GROW(b->step, b->nstep); b->step[b->nstep++] = raw[i].s;
        }
        p->count[r] = b->nstep - p->first[r];
      }
      p->nlabel = b->nlabel - p->label; nraw = 0;
      for (int r = 0; r < p->nrole; r++) for (int i = 0; i < p->count[r]; i++) { /* skoki muszą mieć dokąd */
        const KxstStep *st = &b->step[p->first[r] + i]; const char *v = kxst_str(b, st->verb); int a = !strcmp(v, "goto") ? 0 : !strcmp(v, "chance") || !strcmp(v, "if") ? 1 : -1, ok = a < 0;
        for (int l = 0; l < p->nlabel && !ok; l++) ok = b->label[p->label + l].role == r && b->label[p->label + l].name == st->arg[a];
        if (!ok) { const char *x = a < st->n ? kxst_str(b, st->arg[a]) : v; bad(b, line, "brak etykiety w roli", x, (int)strlen(x)); }
      }
    }
    if (w && is(w, n, "play")) {
      GROW(b->play, b->nplay); p = &b->play[b->nplay++]; memset(p, 0, sizeof *p); p->when = -1; p->weight = 10; p->h1 = 24;
      w = word(&q, le, &n); p->name = (short)put(b, w ? w : "?", w ? n : 1);
    } else if (w && !p) bad(b, line, "krok przed 'play'", w, n);
    else if (w && is(w, n, "weight")) { w = word(&q, le, &n); if (w) p->weight = numv(w, n); }
    else if (w && is(w, n, "hours")) { w = word(&q, le, &n); if (w) p->h0 = (uint8_t)numv(w, n); w = word(&q, le, &n); if (w) p->h1 = (uint8_t)numv(w, n); }
    else if (w && (is(w, n, "when") || is(w, n, "role"))) {
      int role = w[0] == 'r'; short name = -1;
      if (role) { w = word(&q, le, &n); if (!w || p->nrole >= KXST_ROLES) { bad(b, line, "zła rola", w ? w : "", w ? n : 0); goto eol; } name = (short)put(b, w, n); }
      while (q < le && (*q == ' ' || *q == '\t')) q++;
      const char *z = q; while (z < le && *z != '#') z++;
      while (z > q && (z[-1] == ' ' || z[-1] == '\t')) z--;
      short tg = (short)put(b, q, (int)(z - q));
      if (role) p->role[p->nrole++] = (KxstRole){name, tg}; else p->when = tg;
    } else if (w) {
      int r = -1; if (w[n - 1] == ':') for (int i = 0; i < p->nrole; i++) if (is(w, n - 1, kxst_str(b, p->role[i].name))) r = i;
      if (r < 0) { bad(b, line, "nieznana rola", w, n); goto eol; }
      KxstStep st; memset(&st, 0, sizeof st); st.verb = -1;
      for (;;) {
        const char *was = q; w = word(&q, le, &n); int quoted = w && w > was && w[-1] == '"';
        if (!w || (*w == ';' && n == 1 && !quoted)) { if (st.verb >= 0) { GROW(raw, nraw); raw[nraw].s = st; raw[nraw++].role = (uint8_t)r; } if (!w) break; memset(&st, 0, sizeof st); st.verb = -1; continue; }
        if (st.verb < 0) { if (is(w, n, "par")) st.par = 1; else st.verb = (short)put(b, w, n); }
        else if (st.n < KXST_ARGS) { st.num[st.n] = quoted ? 0 : numv(w, n); st.arg[st.n++] = (short)put(b, w, n); if (n > 1 && w[0] == '!') put(b, w + 1, n - 1); /* „if !znak”: sam znak też musi mieć nazwę */ }
        else bad(b, line, "za dużo słów w kroku", w, n);
      }
    }
  eol:
    if (!*e) break;
    s = e + 1;
  }
  free(raw);
  return b->errs;
}
void kxst_free(KxstBook *b) { free(b->txt); free(b->play); free(b->step); free(b->label); memset(b, 0, sizeof *b); }
int kxst_find(const KxstBook *b, const char *name) { for (int i = 0; i < b->nplay; i++) if (!strcmp(kxst_str(b, b->play[i].name), name)) return i; return -1; }
static const char *tag_at(const char *s, char *o, int n) { /* kolejne słowo z listy; NULL = koniec */
  while (*s == ' ') s++;
  if (!*s) return NULL;
  int k = 0; while (*s && *s != ' ') { if (k < n - 1) o[k++] = *s; s++; }
  o[k] = 0; return s;
}
int kxst_has(const KxstBook *b, const KxstPlay *p, int role, const char *tag) {
  char t[48]; for (const char *s = kxst_str(b, p->role[role].tags); (s = tag_at(s, t, sizeof t));) if (!strcmp(t, tag)) return 1;
  return 0;
}

/* ---------------------------------------------------------------- wybór i granie */
static uint32_t rnd32(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
int kxst_pick(const KxstBook *b, const KxstHost *h, void *u, float hour, const short *skip, int nskip, uint32_t seed) {
  uint32_t s = seed * 2654435761u + 77; int best = -1; float bk = 0;
  for (int i = 0; i < b->nplay; i++) {
    const KxstPlay *p = &b->play[i]; float rr = 1 + (float)(rnd32(&s) >> 12) / 1048576.0f * 999; int ok = p->weight > 0;
    for (int k = 0; k < nskip && ok; k++) ok = skip[k] != i;
    if (ok) ok = p->h0 <= p->h1 ? hour >= p->h0 && hour < p->h1 : hour >= p->h0 || hour < p->h1;
    if (ok && p->when >= 0 && h->cond) { char t[48]; for (const char *q = kxst_str(b, p->when); ok && (q = tag_at(q, t, sizeof t));) ok = t[0] == '!' ? !h->cond(u, -1, t + 1) : h->cond(u, -1, t); }
    float key = rr * p->weight; if (ok && key > bk) { bk = key; best = i; }
  }
  return best;
}
void kxst_start(KxstRun *r, const KxstBook *b, int play, unsigned roles, uint32_t seed) {
  memset(r, 0, sizeof *r); r->b = b; r->p = &b->play[play]; r->on = 1; r->rnd = seed | 1;
  for (int i = 0; i < r->p->nrole; i++) r->a[i].live = roles >> i & 1;
}
int kxst_signed(const KxstRun *r, const char *name) { for (int i = 0; i < r->nsign; i++) if (!strcmp(kxst_str(r->b, r->sign[i]), name)) return 1; return 0; }
void kxst_sign(KxstRun *r, const char *name) { /* znak, na który nikt w sztuce nie czeka, nie ma nazwy w tekście i niczego nie zmienia */
  if (!r->on || kxst_signed(r, name) || r->nsign >= KXST_SIGNS) return;
  for (int i = 0; i < r->b->ntxt;) { const char *s = r->b->txt + i; if (!strcmp(s, name)) { r->sign[r->nsign++] = (short)i; return; } i += (int)strlen(s) + 1; }
}
int kxst_jump(KxstRun *r, int role, const char *label) {
  if (!r->on || role < 0) return 0;
  for (int l = 0; l < r->p->nlabel; l++) { const KxstLabel *k = &r->b->label[r->p->label + l]; if (k->role == role && !strcmp(kxst_str(r->b, k->name), label)) { r->a[role].ip = k->step; r->a[role].t = 0; r->a[role].begun = 0; r->a[role].live = 1; return 1; } }
  return 0;
}
void kxst_leave(KxstRun *r, int role) { if (role >= 0) r->a[role].live = 0; }
int kxst_role(const KxstRun *r, const char *name) { for (int i = 0; r->p && i < r->p->nrole; i++) if (!strcmp(kxst_str(r->b, r->p->role[i].name), name)) return i; return -1; }
int kxst_tick(KxstRun *r, const KxstHost *h, void *u, float dt) {
  if (!r->on) return 0;
  r->t += dt; int live = 0; const KxstBook *b = r->b;
  for (int i = 0; i < r->p->nrole; i++) {
    for (int guard = 0; r->a[i].live && guard < 24; guard++) { /* kilka krótkich kroków w jednej klatce */
      if (r->a[i].ip >= r->p->count[i]) { r->a[i].live = 0; break; }
      const KxstStep *s = &b->step[r->p->first[i] + r->a[i].ip]; const char *v = kxst_str(b, s->verb), *a0 = s->n ? kxst_str(b, s->arg[0]) : ""; int done = 1, ip = r->a[i].ip; float t = r->a[i].t;
      if (!strcmp(v, "sign")) kxst_sign(r, a0);
      else if (!strcmp(v, "wait")) {
        if (a0[0] >= '0' && a0[0] <= '9') { if (!r->a[i].begun) { float hi = s->n > 1 ? s->num[1] : s->num[0]; r->a[i].lim = s->num[0] + (hi - s->num[0]) * (float)(rnd32(&r->rnd) & 1023) / 1023.0f; } done = t >= r->a[i].lim; }
        else done = kxst_signed(r, a0) || (s->n > 1 && t >= s->num[1]);
      } else if (!strcmp(v, "goto")) { kxst_jump(r, i, a0); continue; }
      else if (!strcmp(v, "chance")) { if ((float)(rnd32(&r->rnd) % 1000) < s->num[0] * 10 && kxst_jump(r, i, kxst_str(b, s->arg[1]))) continue; }
      else if (!strcmp(v, "if")) {
        int neg = a0[0] == '!'; const char *c = a0 + neg; int ok = kxst_signed(r, c) || (h->cond && h->cond(u, i, c));
        if (ok != neg && kxst_jump(r, i, kxst_str(b, s->arg[1]))) continue;
      } else if (!strcmp(v, "end")) { r->a[i].live = 0; break; }
      else done = h->step(u, i, s, r->a[i].begun ? (t > 0 ? t : 1e-6f) : 0, dt) || s->par;
      if (!r->on) return 0;
      if (r->a[i].ip != ip || !r->a[i].live) continue; /* gra w trakcie kroku przerzuciła aktora gdzie indziej */
      if (!done) { r->a[i].t += dt; r->a[i].begun = 1; break; }
      r->a[i].ip++; r->a[i].t = 0; r->a[i].begun = 0;
    }
    live += r->a[i].live;
  }
  if (!live) r->on = 0;
  return r->on;
}
