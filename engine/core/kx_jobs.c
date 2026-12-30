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

/* ---------------------------------------------------------------- praca w tle */
static KxTask *poczatek, *ogon; static int tlo; /* tlo: 0 jeszcze nie ma wątku, 1 jest, -1 bez wątku */
#ifdef _WIN32
static CRITICAL_SECTION zamek; static HANDLE dzwonek;
#define ZAMKNIJ EnterCriticalSection(&zamek)
#define OTWORZ LeaveCriticalSection(&zamek)
#else
static pthread_mutex_t zamek = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t dzwonek = PTHREAD_COND_INITIALIZER, gotowe = PTHREAD_COND_INITIALIZER;
#define ZAMKNIJ pthread_mutex_lock(&zamek)
#define OTWORZ pthread_mutex_unlock(&zamek)
#endif
static void petla(void) {
  for (;;) {
#ifdef _WIN32
    WaitForSingleObject(dzwonek, INFINITE); ZAMKNIJ;
#else
    ZAMKNIJ; while (!poczatek) pthread_cond_wait(&dzwonek, &zamek);
#endif
    KxTask *t = poczatek; if (t) { poczatek = t->next; if (!poczatek) ogon = NULL; } OTWORZ;
    if (!t) continue;
    t->fn(t->ctx); __atomic_store_n(&t->state, 2, __ATOMIC_RELEASE);
#ifndef _WIN32
    ZAMKNIJ; pthread_cond_broadcast(&gotowe); OTWORZ;
#endif
  }
}
#ifdef _WIN32
static DWORD WINAPI tlo_wejscie(LPVOID p) { (void)p; petla(); return 0; }
#else
static void *tlo_wejscie(void *p) { (void)p; petla(); return NULL; }
#endif
static int tlo_start(void) {
  if (kx_cores() < 2) return -1;
#ifdef _WIN32
  InitializeCriticalSection(&zamek); dzwonek = CreateSemaphoreA(NULL, 0, 1 << 20, NULL); if (!dzwonek) return -1;
  HANDLE h = CreateThread(NULL, 1 << 20, tlo_wejscie, NULL, 0, NULL); if (!h) return -1; SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(h); return 1;
#else
  pthread_t h; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 1 << 20); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  int ok = !pthread_create(&h, &a, tlo_wejscie, NULL); pthread_attr_destroy(&a); return ok ? 1 : -1;
#endif
}
void kx_task_start(KxTask *t, void (*fn)(void *ctx), void *ctx) {
  if (!tlo) tlo = tlo_start();
  t->fn = fn; t->ctx = ctx; t->next = NULL; t->state = 1;
  if (tlo < 0) { fn(ctx); t->state = 2; return; }
  ZAMKNIJ; if (ogon) ogon->next = t; else poczatek = t; ogon = t;
#ifdef _WIN32
  OTWORZ; ReleaseSemaphore(dzwonek, 1, NULL);
#else
  pthread_cond_signal(&dzwonek); OTWORZ;
#endif
}
int kx_task_done(const KxTask *t) { return __atomic_load_n(&t->state, __ATOMIC_ACQUIRE) != 1; }
void kx_task_wait(KxTask *t) {
#ifdef _WIN32
  while (!kx_task_done(t)) Sleep(0);
#else
  if (kx_task_done(t)) return;
  ZAMKNIJ; while (!kx_task_done(t)) pthread_cond_wait(&gotowe, &zamek); OTWORZ;
#endif
}
