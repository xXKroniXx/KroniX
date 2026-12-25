/* KroniX Engine — Ładowanie wskaźników funkcji OpenGL. */
#include "glapi.h"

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
