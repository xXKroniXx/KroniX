/* KroniX Engine — praca równoległa na czas ładowania: jeden licznik zadań, każdy wątek bierze następne wolne. */
#define _GNU_SOURCE
#define _DARWIN_C_SOURCE
#include "kx_jobs.h"
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif
enum { MAXT = 8 };
typedef struct { void (*fn)(int, int, void *); void *ctx; int n, next; } Rob;
typedef struct { Rob *r; int w; } Watek;

int kx_cores(void) {
  static int c; if (c) return c;
  int n = 1; const char *e = getenv("KX_THREADS");
  if (e && atoi(e) > 0) n = atoi(e);
#ifdef _WIN32
  else { SYSTEM_INFO si; GetSystemInfo(&si); n = (int)si.dwNumberOfProcessors; }
#else
  else n = (int)sysconf(_SC_NPROCESSORS_ONLN);
#endif
  return c = n < 1 ? 1 : n > MAXT ? MAXT : n;
}
static void pracuj(Rob *r, int w) { int i; while ((i = __atomic_fetch_add(&r->next, 1, __ATOMIC_RELAXED)) < r->n) r->fn(i, w, r->ctx); }
#ifdef _WIN32
static DWORD WINAPI wejscie(LPVOID p) { Watek *t = (Watek *)p; pracuj(t->r, t->w); return 0; }
#else
static void *wejscie(void *p) { Watek *t = (Watek *)p; pracuj(t->r, t->w); return NULL; }
#endif
void kx_parallel(int n, void (*fn)(int i, int worker, void *ctx), void *ctx) {
  Rob r = {fn, ctx, n, 0}; Watek t[MAXT]; int k = kx_cores(); if (k > n) k = n;
#ifdef _WIN32
  HANDLE h[MAXT]; for (int i = 1; i < k; i++) { t[i] = (Watek){&r, i}; h[i] = CreateThread(NULL, 1 << 20, wejscie, &t[i], 0, NULL); }
  pracuj(&r, 0);
  for (int i = 1; i < k; i++) if (h[i]) { WaitForSingleObject(h[i], INFINITE); CloseHandle(h[i]); }
#else
  pthread_t h[MAXT]; int ok[MAXT] = {0}; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20); /* domyślne 512 KB na Macu to za mało na większe bufory lokalne */
  for (int i = 1; i < k; i++) { t[i] = (Watek){&r, i}; ok[i] = !pthread_create(&h[i], &a, wejscie, &t[i]); }
  pthread_attr_destroy(&a); pracuj(&r, 0);
  for (int i = 1; i < k; i++) if (ok[i]) pthread_join(h[i], NULL);
#endif
}
