/* KroniX Engine — dekodowanie JPG i rozpakowywanie zlib z pamięci. */
#include "kx_img.h"
#include <stddef.h>
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_SUPPORT_ZLIB
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../third_party/stb_image.h"
unsigned char *kx_jpg(const unsigned char *data, int len, int *w, int *h, int comp) {
  int n;
  return data ? stbi_load_from_memory(data, len, w, h, &n, comp) : NULL;
}
void kx_jpg_free(unsigned char *p) { stbi_image_free(p); }
unsigned char *kx_inflate(const unsigned char *data, int len, int hint, int *outLen) {
  return data ? (unsigned char *)stbi_zlib_decode_malloc_guesssize((const char *)data, len, hint > 0 ? hint : 65536, outLen) : NULL;
}
