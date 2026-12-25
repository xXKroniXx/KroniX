/* KroniX Engine — zasoby wtopione w plik wykonywalny (patrz kx_pak.c). */
#ifndef KX_PAK_H
#define KX_PAK_H
const unsigned char *kx_asset(const char *name, int *len); /* NULL, gdy nie ma takiego pliku */
int kx_asset_count(void);
#endif
