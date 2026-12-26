/* KroniX Engine — paczka zasobów (tekstury, siatki) wtopiona w .exe dyrektywą .incbin.
 * Plik build/assets.pak tworzy skrypt gry (np. rodzina/tools/pack.py), a kompilacja
 * odbywa się z katalogu gry. Gra bez zasobów po prostu nie dołącza tego pliku ($KX_PAK). */
#include "kx_pak.h"
#include <string.h>
#ifdef __APPLE__
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef __APPLE__ /* aplikacja ma dwie architektury w jednym pliku: zasoby leżą raz, obok (Contents/Resources) */
static const unsigned char *kx_pak_data = (const unsigned char *)"\0\0\0\0\0\0\0", *kx_pak_end;
#else
#ifdef _WIN32
#define KX_RO ".section .rdata,\"dr\"\n"
#else
#define KX_RO ".section .rodata\n"
#endif
__asm__(KX_RO ".balign 16\n.globl kx_pak_data\nkx_pak_data:\n.incbin \"build/assets.pak\"\n.globl kx_pak_end\nkx_pak_end:\n.byte 0\n.text\n");
extern const unsigned char kx_pak_data[], kx_pak_end[];
#endif

static unsigned rd32(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24; }

int kx_asset_count(void) { return memcmp(kx_pak_data, "KXPK", 4) ? 0 : (int)rd32(kx_pak_data + 4); }

const unsigned char *kx_asset(const char *name, int *len) {
  int lo = 0, hi = kx_asset_count() - 1;
  /* nazwy są posortowane w obrębie katalogu, ale nie całej paczki, więc szukamy po kolei (kilkadziesiąt wpisów) */
  for (int i = lo; i <= hi; i++) {
    const unsigned char *e = kx_pak_data + 8 + 56 * i;
    if (strncmp((const char *)e, name, 48)) continue;
    unsigned off = rd32(e + 48), n = rd32(e + 52);
    if ((size_t)off + n > (size_t)(kx_pak_end - kx_pak_data)) return NULL;
    if (len) *len = (int)n;
    return kx_pak_data + off;
  }
  return NULL;
}

#ifdef __APPLE__
int kx_pak_open(const char *path) {
  int fd = open(path, O_RDONLY); struct stat st; if (fd < 0) return 0;
  void *m = fstat(fd, &st) || st.st_size < 16 ? MAP_FAILED : mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); close(fd);
  if (m == MAP_FAILED) return 0;
  if (memcmp(m, "KXPK", 4)) { munmap(m, (size_t)st.st_size); return 0; }
  kx_pak_data = (const unsigned char *)m; kx_pak_end = kx_pak_data + st.st_size; return 1;
}
#else
int kx_pak_open(const char *path) { (void)path; return 1; }
#endif
