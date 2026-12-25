/* KroniX Engine — dekodowanie JPG z pamięci (stb_image, domena publiczna). */
#ifndef KX_IMG_H
#define KX_IMG_H
unsigned char *kx_jpg(const unsigned char *data, int len, int *w, int *h, int comp); /* zwolnij przez kx_jpg_free */
void kx_jpg_free(unsigned char *p);
unsigned char *kx_inflate(const unsigned char *data, int len, int hint, int *outLen); /* strumień zlib; hint = spodziewany rozmiar; zwolnij przez kx_jpg_free */
#endif
