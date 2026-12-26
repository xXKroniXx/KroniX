/* KroniX Engine — Ładowanie wskaźników funkcji OpenGL. */
#include "glapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLDEF(ret, name, args) PFN_##name name;
GL_FUNCS(GLDEF)
GL_FUNCS_OPT(GLDEF)
#undef GLDEF

int gl_load(void *(*getproc)(const char *), const char **missing) {
#define GLLOAD(ret, name, args) \
  name = (PFN_##name)getproc(#name); \
  if (!name) { if (missing) *missing = #name; return 1; }
  GL_FUNCS(GLLOAD)
#undef GLLOAD
#define GLOPT(ret, name, args) name = (PFN_##name)getproc(#name);
  GL_FUNCS_OPT(GLOPT)
#undef GLOPT
  return 0;
}

/* Pomiar samego CPU: rysowanie i czyszczenie nic nie robi, stan i bufory zostają (headless: KX_BENCH=cpu). */
static void GLAPIENTRY nullClear(GLbitfield m) { (void)m; }
static void GLAPIENTRY nullArrays(GLenum m, GLint f, GLsizei n) { (void)m; (void)f; (void)n; }
static void GLAPIENTRY nullElements(GLenum m, GLsizei n, GLenum t, const void *p) { (void)m; (void)n; (void)t; (void)p; }
static void GLAPIENTRY nullInst(GLenum m, GLint f, GLsizei n, GLsizei k) { (void)m; (void)f; (void)n; (void)k; }
static void GLAPIENTRY nullBlit(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum q) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)m; (void)q; }
static void GLAPIENTRY nullMip(GLenum t) { (void)t; }
void gl_null_draws(void) { glDrawArraysInstanced = nullInst; glBlitFramebuffer = nullBlit; glGenerateMipmap = nullMip; glClear = nullClear; glDrawArrays = nullArrays; glDrawElements = nullElements; }

/* Kontrola zgodności: różne rodzaje próbników na jednej jednostce, niekompletny bufor, zły stan. Każdy błąd raz. */
static PFN_glDrawArrays realArrays; static PFN_glDrawElements realElements; static PFN_glDrawArraysInstanced realInst;
static long chkN; static int chkBad;
static void chk_end(void) { fprintf(stderr, "GL: sprawdzono %ld rysowań, różnych błędów: %d\n", chkN, chkBad); }
static void chk_say(const char *what, int code, const char *log) {
  static char seen[64][96]; static int n; char k[96]; GLint p = 0; glGetIntegerv(0x8B8D /* GL_CURRENT_PROGRAM */, &p);
  snprintf(k, sizeof k, "%s %d %x %.40s", what, p, code, log ? log : ""); for (int i = 0; i < n; i++) if (!strcmp(seen[i], k)) return;
  if (n < 64) strcpy(seen[n++], k);
  chkBad++; fprintf(stderr, "GL: %s: program %d, kod 0x%x %s\n", what, p, code, log ? log : "");
}
static void chk_before(void) {
  chkN++;
  GLint p = 0, ok = 1; GLenum e = glGetError(); if (e) chk_say("błąd przed rysowaniem", (int)e, NULL);
  glGetIntegerv(0x8B8D, &p); e = glCheckFramebufferStatus(GL_FRAMEBUFFER); if (e != GL_FRAMEBUFFER_COMPLETE) chk_say("bufor niekompletny", (int)e, NULL);
  if (!p) { chk_say("brak programu", 0, NULL); return; }
  if (!glValidateProgram) return;
  glValidateProgram((GLuint)p); glGetProgramiv((GLuint)p, 0x8B83 /* GL_VALIDATE_STATUS */, &ok); if (!ok) { char l[400] = ""; glGetProgramInfoLog((GLuint)p, sizeof l, NULL, l); chk_say("program niezgodny ze stanem", 0, l); }
}
static void chk_after(const char *w) { GLenum e = glGetError(); if (e) chk_say(w, (int)e, NULL); }
static void GLAPIENTRY chkArrays(GLenum m, GLint f, GLsizei n) { chk_before(); realArrays(m, f, n); chk_after("glDrawArrays"); }
static void GLAPIENTRY chkElements(GLenum m, GLsizei n, GLenum t, const void *p) { chk_before(); realElements(m, n, t, p); chk_after("glDrawElements"); }
static void GLAPIENTRY chkInst(GLenum m, GLint f, GLsizei n, GLsizei k) { chk_before(); realInst(m, f, n, k); chk_after("glDrawArraysInstanced"); }
void gl_check_draws(void) { if (realArrays) return; atexit(chk_end); realArrays = glDrawArrays; realElements = glDrawElements; realInst = glDrawArraysInstanced; glDrawArrays = chkArrays; glDrawElements = chkElements; glDrawArraysInstanced = chkInst; }
