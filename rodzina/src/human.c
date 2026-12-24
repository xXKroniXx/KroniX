/* Postacie 3D: low-poly ludzie z lat 30. budowani z parametrów (stroje, kapelusze, twarze),
 * sztywny szkielet 13 kości, animacje proceduralne, portrety renderowane do tekstur. */
#include "assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HAT_NONE, HAT_FEDORA, HAT_CAP, HAT_POLICE, HAT_TOQUE, HAT_CLOCHE, HAT_TOP, HAT_SCARF };
enum { TOP_SUIT, TOP_VEST, TOP_SHIRT, TOP_COAT, TOP_DRESS, TOP_APRON, TOP_UNIFORM, TOP_CASSOCK, TOP_BARE };

typedef struct {
  const char *name;
  uint32_t skin, hair; int hat; uint32_t hatc, band;
  int top; uint32_t topc, top2, tie, shirt;
  uint32_t pants, shoes;
  int mustache, beard, build, longhair, child;
} CharParam;

#define C(r, g, b) (0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define SK C(0xf0, 0xc8, 0xa0)
#define SK2 C(0xc8, 0x92, 0x68)
#define SK3 C(0xe0, 0xb8, 0x88)
#define BLK C(0x1c, 0x1a, 0x22)

static const CharParam CP[] = {
  /* name     skin hair         hat         hatc              band            top          topc              top2              tie               shirt             pants             shoes  must beard build long child */
  {"vincenzo",SK3, C(0x1c,0x16,0x14), HAT_FEDORA, C(0x3a,0x34,0x30), C(0x16,0x12,0x10), TOP_SUIT, C(0x2c,0x32,0x44), C(0x1e,0x22,0x30), C(0x7a,0x1e,0x28), C(0xee,0xea,0xe0), C(0x2c,0x32,0x44), BLK, 0,0,1,0,0},
  {"don",     SK3, C(0xc0,0xc0,0xc8), HAT_NONE, 0,0, TOP_SUIT, C(0x1e,0x1c,0x24), C(0x10,0x10,0x16), C(0x8a,0x1e,0x28), C(0xf0,0xf0,0xf0), C(0x1e,0x1c,0x24), BLK, 1,0,2,0,0},
  {"nico",    SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x3a,0x38,0x40), C(0x14,0x12,0x16), TOP_SUIT, C(0x6a,0x6a,0x72), C(0x4a,0x4a,0x52), C(0xd8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x5a,0x5a,0x62), BLK, 0,0,1,0,0},
  {"lucia",   SK, C(0x16,0x12,0x14), HAT_NONE, 0,0, TOP_DRESS, C(0xa8,0x1e,0x30), C(0x7a,0x14,0x22), 0, 0, C(0xa8,0x1e,0x30), BLK, 0,0,0,1,0},
  {"sean",    SK, C(0xc8,0x5a,0x2a), HAT_FEDORA, C(0x1e,0x40,0x2c), C(0x0e,0x20,0x16), TOP_SUIT, C(0x1e,0x44,0x2e), C(0x14,0x30,0x20), C(0xe8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x1e,0x44,0x2e), BLK, 0,0,1,0,0},
  {"paddy",   SK, C(0xc8,0x5a,0x2a), HAT_CAP,    C(0x2a,0x4a,0x30), C(0x1a,0x30,0x20), TOP_VEST, C(0x7a,0x7a,0x82), C(0x2a,0x2a,0x30), 0, C(0xd8,0xd0,0xc0), C(0x4a,0x4a,0x52), BLK, 1,0,2,0,0},
  {"doyle",   SK, C(0x5a,0x3a,0x28), HAT_POLICE, C(0x1c,0x24,0x4a), C(0xe8,0xb0,0x30), TOP_UNIFORM, C(0x22,0x2c,0x5a), C(0x16,0x1e,0x40), 0, C(0xe8,0xb0,0x30), C(0x16,0x1e,0x40), BLK, 1,0,2,0,0},
  {"walsh",   SK, C(0x5a,0x3a,0x28), HAT_FEDORA, C(0x6a,0x52,0x3a), C(0x2a,0x1e,0x14), TOP_COAT, C(0xb0,0x94,0x6a), C(0x8a,0x70,0x4e), C(0x5a,0x2a,0x2a), C(0xe0,0xe0,0xe0), C(0x4a,0x40,0x38), BLK, 0,0,1,0,0},
  {"gliniarz",SK, C(0x5a,0x3a,0x28), HAT_POLICE, C(0x1c,0x24,0x4a), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x26,0x32,0x66), C(0x1a,0x24,0x4c), 0, C(0xb8,0xb8,0xc0), C(0x1a,0x24,0x4c), BLK, 0,0,1,0,0},
  {"zbir",    SK, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x1a,0x18,0x20), C(0x0a,0x0a,0x0e), TOP_SUIT, C(0x2a,0x28,0x32), C(0x1c,0x1a,0x22), C(0x1c,0x1a,0x22), C(0xd8,0xd8,0xd8), C(0x2a,0x28,0x32), BLK, 0,0,1,0,0},
  {"zbir2",   SK, C(0xb8,0x6a,0x3a), HAT_CAP,    C(0x2a,0x4a,0x30), C(0x1a,0x30,0x20), TOP_VEST, C(0x8a,0x8a,0x92), C(0x3a,0x2e,0x24), 0, C(0xd8,0xd0,0xc0), C(0x4a,0x44,0x3e), BLK, 0,0,1,0,0},
  {"dokowiec",SK2, C(0x4a,0x30,0x20), HAT_CAP,   C(0x2a,0x3a,0x6a), C(0x1a,0x24,0x4a), TOP_SHIRT, C(0x9a,0x5a,0x3a), C(0x7a,0x44,0x2a), 0, 0, C(0x2a,0x32,0x5a), BLK, 0,1,2,0,0},
  {"bokser",  SK, C(0xc8,0x5a,0x2a), HAT_NONE, 0,0, TOP_BARE, SK, C(0xd8,0xa8,0x80), 0, 0, C(0x1e,0x6a,0x3a), BLK, 0,0,2,0,0},
  {"piekarz", SK, C(0x6a,0x44,0x2a), HAT_TOQUE,  C(0xf0,0xf0,0xf0), C(0xc8,0xc8,0xc8), TOP_APRON, C(0xf0,0xf0,0xf0), C(0xd8,0xd8,0xd8), 0, C(0xf0,0xf0,0xf0), C(0x4a,0x44,0x3e), BLK, 1,0,2,0,0},
  {"feliks",  SK3, C(0xb0,0xb0,0xb8), HAT_NONE, 0,0, TOP_VEST, C(0x5a,0x3a,0x28), C(0x3a,0x26,0x18), C(0x2a,0x36,0x6a), C(0xe8,0xe4,0xda), C(0x3a,0x3a,0x44), BLK, 1,0,0,0,0},
  {"santo",   SK3, C(0x2a,0x1c,0x14), HAT_CAP,    C(0x4a,0x44,0x3c), C(0x2a,0x26,0x22), TOP_VEST, C(0x3a,0x34,0x2e), C(0x2a,0x24,0x20), C(0x3a,0x5a,0x3a), C(0xe4,0xde,0xd0), C(0x3a,0x34,0x2e), BLK, 0,0,0,0,0},
  {"gazeciarz",SK, C(0x6a,0x44,0x2a), HAT_CAP,    C(0x6a,0x6a,0x72), C(0x4a,0x4a,0x52), TOP_SHIRT, C(0x3a,0x5a,0xa0), C(0x2a,0x40,0x7a), 0, 0, C(0x5a,0x3a,0x28), BLK, 0,0,0,0,1},
  {"fabrizio",SK3, C(0x9a,0x98,0x9c), HAT_NONE, 0,0, TOP_SUIT, C(0x26,0x24,0x2a), C(0x18,0x16,0x1c), C(0x4a,0x4a,0x56), C(0xf0,0xf0,0xf0), C(0x26,0x24,0x2a), BLK, 1,0,1,0,0},
  {"bosman",  SK2, C(0xa8,0xa4,0x9c), HAT_CAP, C(0x1a,0x22,0x3a), C(0x10,0x14,0x22), TOP_COAT, C(0x22,0x2a,0x40), C(0x14,0x18,0x28), 0, C(0xc8,0xc0,0xb0), C(0x1a,0x1a,0x22), BLK, 0,1,2,0,0},
  {"sedzia",  SK, C(0xd0,0xd0,0xd4), HAT_NONE, 0,0, TOP_VEST, C(0x2a,0x2a,0x32), C(0x1c,0x1a,0x22), C(0x6a,0x1e,0x28), C(0xf0,0xf0,0xf0), C(0x2a,0x2a,0x32), BLK, 1,0,1,0,0},
  {"mickey",  SK, C(0xb0,0xb0,0xb8), HAT_CAP,    C(0x8a,0x1e,0x28), C(0x5a,0x14,0x1a), TOP_SHIRT, C(0x8a,0x8a,0x92), C(0x6a,0x6a,0x72), 0, 0, C(0x3a,0x3a,0x44), BLK, 1,0,1,0,0},
  {"kelner",  SK3, C(0x1a,0x16,0x14), HAT_NONE, 0,0, TOP_VEST, C(0xf0,0xf0,0xf0), C(0x1c,0x1a,0x22), C(0x1c,0x1a,0x22), C(0xf0,0xf0,0xf0), C(0x1c,0x1a,0x22), BLK, 0,0,0,0,0},
  {"helena",  SK, C(0xd8,0xd8,0xe0), HAT_SCARF,  C(0x6a,0x2a,0x6a), C(0x4a,0x1a,0x4a), TOP_DRESS, C(0x4a,0x3a,0x5a), C(0x36,0x28,0x44), 0, 0, C(0x4a,0x3a,0x5a), BLK, 0,0,0,0,0},
  {"pan",     SK, C(0x5a,0x3a,0x28), HAT_FEDORA, C(0x6a,0x4a,0x30), C(0x3a,0x28,0x18), TOP_SUIT, C(0x7a,0x5a,0x3a), C(0x5a,0x42,0x2a), C(0x8a,0x1e,0x28), C(0xe8,0xe4,0xda), C(0x5a,0x42,0x2a), BLK, 0,0,1,0,0},
  {"pani",    SK, C(0x5a,0x3a,0x28), HAT_CLOCHE, C(0x3a,0x5a,0x9a), C(0xe8,0xe0,0xd8), TOP_DRESS, C(0x4a,0x7a,0xc0), C(0x36,0x5a,0x96), 0, 0, C(0x4a,0x7a,0xc0), BLK, 0,0,0,1,0},
  {"robotnik",SK2, C(0x1a,0x16,0x14), HAT_CAP,   C(0x5a,0x44,0x30), C(0x3a,0x2a,0x1e), TOP_SHIRT, C(0x3a,0x4a,0x6a), C(0x2a,0x36,0x4e), 0, 0, C(0x5a,0x44,0x30), BLK, 0,0,1,0,0},
  {"menel",   SK2, C(0x7a,0x7a,0x82), HAT_NONE, 0,0, TOP_COAT, C(0x5a,0x4a,0x3a), C(0x42,0x36,0x2a), 0, C(0x8a,0x8a,0x8a), C(0x3a,0x34,0x2e), BLK, 0,1,0,0,0},
  {"mafioso", SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x4a,0x4a,0x52), C(0x1a,0x1a,0x1e), TOP_SUIT, C(0x16,0x14,0x1a), C(0x0e,0x0c,0x12), C(0xf0,0xf0,0xf0), C(0x2a,0x2a,0x30), C(0x16,0x14,0x1a), BLK, 0,0,1,0,0},
  {"lucky",   SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x4a,0x2a,0x5a), C(0x1a,0x10,0x20), TOP_SUIT, C(0x5a,0x2e,0x6a), C(0x40,0x20,0x4c), C(0xe8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x40,0x20,0x4c), BLK, 1,0,1,0,0},
  {"bronek",  SK, C(0xb0,0xb0,0xb8), HAT_CAP,    C(0x6a,0x4a,0x30), C(0x4a,0x32,0x20), TOP_VEST, C(0x8a,0x6a,0x4a), C(0x5a,0x42,0x2a), 0, C(0xe8,0xe4,0xda), C(0x4a,0x40,0x38), BLK, 1,0,2,0,0},
  {"zoska",   SK, C(0xe8,0xc0,0x60), HAT_NONE, 0,0, TOP_APRON, C(0xa8,0x2a,0x36), C(0xf0,0xf0,0xf0), 0, 0, C(0xa8,0x2a,0x36), BLK, 0,0,1,1,0},
  {"ksiadz",  SK, C(0x5a,0x5a,0x62), HAT_NONE, 0,0, TOP_CASSOCK, C(0x16,0x14,0x1a), C(0x0e,0x0c,0x12), 0, C(0xf0,0xf0,0xf0), C(0x16,0x14,0x1a), BLK, 0,0,1,0,0},
  {"mama",    SK3, C(0x8a,0x86,0x88), HAT_NONE, 0,0, TOP_DRESS, C(0x22,0x20,0x28), C(0x14,0x12,0x18), 0, 0, C(0x22,0x20,0x28), BLK, 0,0,1,1,0},
  {"janek",   SK, C(0xe8,0xc0,0x60), HAT_CAP,    C(0x8a,0x6a,0x4a), C(0x5a,0x42,0x2a), TOP_SHIRT, C(0x6a,0xa8,0xe8), C(0x4a,0x80,0xc0), 0, 0, C(0x5a,0x44,0x30), BLK, 0,0,0,0,0},
  {"lee",     C(0xe8,0xc8,0x98), C(0x10,0x10,0x14), HAT_NONE, 0,0, TOP_COAT, C(0x1a,0x2a,0x3a), C(0xc8,0xa0,0x30), 0, C(0x10,0x10,0x14), C(0x1a,0x1a,0x22), BLK, 1,0,1,0,0},
  {"triada",  C(0xe8,0xc8,0x98), C(0x10,0x10,0x14), HAT_CAP, C(0x1a,0x1a,0x22), C(0x0a,0x0a,0x0e), TOP_SHIRT, C(0x1a,0x1a,0x22), C(0x10,0x10,0x16), 0, 0, C(0x1a,0x1a,0x22), BLK, 0,0,1,0,0},
  {"kane",    SK, C(0xd8,0xd8,0xe0), HAT_TOP,    C(0x10,0x10,0x14), C(0x5a,0x14,0x1a), TOP_SUIT, C(0xe8,0xe4,0xd8), C(0xc0,0xbc,0xb0), C(0x10,0x10,0x14), C(0xf0,0xf0,0xf0), C(0xe8,0xe4,0xd8), C(0x3a,0x1e,0x14), 1,0,2,0,0},
  {"ochroniarz", SK, C(0x3a,0x2a,0x20), HAT_FEDORA, C(0x5a,0x5a,0x62), C(0x2a,0x2a,0x30), TOP_COAT, C(0x3a,0x3a,0x44), C(0x2a,0x2a,0x32), C(0x1c,0x1a,0x22), C(0xd8,0xd8,0xd8), C(0x2a,0x2a,0x32), BLK, 0,0,2,0,0},
  {"russo",   SK3, C(0x2a,0x1a,0x10), HAT_FEDORA, C(0x5a,0x3a,0x22), C(0x2a,0x1a,0x10), TOP_SUIT, C(0x6a,0x46,0x2a), C(0x4a,0x30,0x1c), C(0xb0,0x30,0x30), C(0xe0,0xd8,0xc8), C(0x4a,0x30,0x1c), BLK, 0,0,1,0,0},
  {"agent",   SK, C(0x3a,0x2a,0x20), HAT_FEDORA, C(0x4a,0x4e,0x56), C(0x1a,0x1a,0x1e), TOP_SUIT, C(0x5a,0x60,0x6a), C(0x42,0x48,0x52), C(0x1c,0x24,0x4a), C(0xf0,0xf0,0xf0), C(0x42,0x48,0x52), BLK, 0,0,1,0,0},
  {"gino",    SK3, C(0x1a,0x16,0x14), HAT_CAP,   C(0x3a,0x3a,0x44), C(0x1a,0x1a,0x22), TOP_VEST, C(0xe0,0xd8,0xc8), C(0x3a,0x3a,0x44), 0, C(0xe0,0xd8,0xc8), C(0x3a,0x3a,0x44), BLK, 1,0,1,0,0},
  {"silvio",    SK3, C(0x8a,0x8a,0x92), HAT_NONE, 0,0, TOP_SUIT, C(0x2a,0x2a,0x3a), C(0x1a,0x1a,0x28), C(0x3a,0x5a,0x3a), C(0xf0,0xf0,0xf0), C(0x2a,0x2a,0x3a), BLK, 0,0,0,0,0},
  {"sal",     SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x2a,0x2a,0x30), C(0x8a,0x1e,0x28), TOP_SUIT, C(0x3a,0x2a,0x22), C(0x2a,0x1e,0x18), C(0x8a,0x1e,0x28), C(0xf0,0xf0,0xf0), C(0x3a,0x2a,0x22), BLK, 1,0,2,0,0},
  {"dolores", SK, C(0x14,0x10,0x10), HAT_NONE, 0,0, TOP_DRESS, C(0x6a,0x10,0x1a), C(0x4a,0x0a,0x12), 0, 0, C(0x6a,0x10,0x1a), BLK, 0,0,0,1,0},
  {"flapper", SK, C(0x2a,0x1a,0x10), HAT_CLOCHE, C(0x1a,0x6a,0x6a), C(0xe8,0xd0,0x60), TOP_DRESS, C(0xd8,0xb8,0x50), C(0xa8,0x88,0x30), 0, 0, C(0xd8,0xb8,0x50), BLK, 0,0,0,0,0},
  {"muzyk",   SK2, C(0x10,0x10,0x10), HAT_NONE, 0,0, TOP_SUIT, C(0x16,0x16,0x1c), C(0x0c,0x0c,0x10), C(0xe8,0xe8,0xe8), C(0xf0,0xf0,0xf0), C(0x16,0x16,0x1c), BLK, 1,0,1,0,0},
  {"barman",  SK, C(0x3a,0x2a,0x1a), HAT_NONE, 0,0, TOP_VEST, C(0x1c,0x1a,0x22), C(0x14,0x12,0x18), C(0x8a,0x1e,0x28), C(0xf0,0xf0,0xf0), C(0x1c,0x1a,0x22), BLK, 1,0,1,0,0},
  {"kessler", SK, C(0x4a,0x3a,0x2a), HAT_FEDORA, C(0x3a,0x3e,0x46), C(0x1a,0x1a,0x1e), TOP_COAT, C(0x4e,0x52,0x5a), C(0x3a,0x3e,0x46), C(0x1a,0x2a,0x4a), C(0xf0,0xf0,0xf0), C(0x2a,0x2e,0x36), BLK, 0,0,1,0,0},
  {"bokser2", SK2, C(0x1a,0x16,0x14), HAT_NONE, 0,0, TOP_BARE, SK2, C(0xb0,0x80,0x58), 0, 0, C(0x8a,0x1a,0x1a), BLK, 0,0,2,0,0},
  {"pan2",    SK, C(0x3a,0x2a,0x1c), HAT_FEDORA, C(0x5a,0x62,0x6e), C(0x22,0x26,0x2e), TOP_SUIT, C(0x5c,0x66,0x78), C(0x44,0x4c,0x5a), C(0x2a,0x4a,0x6a), C(0xf0,0xee,0xe8), C(0x5c,0x66,0x78), C(0x4a,0x2a,0x18), 1,0,2,0,0},
  {"pan3",    SK, C(0x4a,0x36,0x26), HAT_NONE, 0,0, TOP_VEST, C(0x6a,0x5e,0x44), C(0x4a,0x42,0x30), C(0x3a,0x5a,0x46), C(0xe8,0xe4,0xda), C(0x5a,0x50,0x3c), C(0x3a,0x22,0x16), 0,0,0,0,0},
  {"elegant", SK, C(0x9a,0x96,0x92), HAT_FEDORA, C(0x2a,0x28,0x2c), C(0x12,0x10,0x12), TOP_COAT, C(0xa8,0x86,0x5a), C(0x86,0x6a,0x46), C(0x5a,0x1e,0x2a), C(0xf2,0xf0,0xea), C(0x3a,0x3a,0x42), BLK, 1,0,1,0,0},
  {"pani2",   SK, C(0xd8,0xb0,0x68), HAT_NONE, 0,0, TOP_DRESS, C(0x3e,0x7a,0x5a), C(0x24,0x4a,0x36), 0, 0, C(0x3e,0x7a,0x5a), C(0x4a,0x2a,0x1a), 0,0,0,1,0},
  {"pani3",   SK3, C(0x1c,0x14,0x12), HAT_CLOCHE, C(0x6a,0x22,0x32), C(0xe0,0xc8,0xa8), TOP_DRESS, C(0xb8,0x8a,0x6a), C(0x6a,0x22,0x32), 0, 0, C(0xb8,0x8a,0x6a), C(0x5a,0x1e,0x28), 0,0,0,0,0},
  {"robotnik2",SK, C(0xa8,0x7a,0x44), HAT_CAP, C(0x6a,0x62,0x56), C(0x4a,0x42,0x38), TOP_SHIRT, C(0xb8,0xae,0x98), C(0x9a,0x90,0x7c), 0, 0, C(0x3a,0x4e,0x74), C(0x4a,0x30,0x1c), 0,0,2,0,0},
  {"marynarz",SK, C(0x5a,0x3a,0x28), HAT_CAP, C(0x1a,0x22,0x3a), C(0x10,0x14,0x22), TOP_COAT, C(0x1a,0x22,0x3a), C(0x10,0x14,0x22), 0, C(0xe8,0xe8,0xe8), C(0x1a,0x1a,0x22), BLK, 0,1,2,0,0},
};
#define NCP ((int)(sizeof(CP) / sizeof(CP[0])))

typedef struct { GMesh body, low; GMesh guns[4]; int face; float scale; unsigned portrait; } HType;
static HType HT[NCP];
static V3 PIV[NBONES]; /* punkty obrotu kości (pozycja spoczynkowa) */
static int PARENT[NBONES] = {-1, 0, 1, 2, 2, 4, 2, 6, 1, 8, 1, 10, 7, 3, 1, 1};

int human_count(void) { return NCP; }
const char *human_name(int i) { return i >= 0 && i < NCP ? CP[i].name : ""; }
int human_find(const char *name) {
  for (int i = 0; i < NCP; i++) if (!strcmp(CP[i].name, name)) return i;
  return -1;
}

static int face_for(const CharParam *p) {
  const char *n = p->name;
  if (p->child) return 14;
  if (!strcmp(n, "dolores") || !strcmp(n, "flapper")) return 11;
  if (p->top == TOP_DRESS || p->hat == HAT_CLOCHE || p->hat == HAT_SCARF || p->longhair) {
    uint32_t h = p->hair;
    return ((h >> 16) & 255) > 0x80 && ((h >> 16) & 255) - (h & 255) < 0x20 ? 5 : 4; /* siwizna = starsza twarz, blond nie */
  }
  if (!strcmp(n, "lee") || !strcmp(n, "triada")) return 7;
  if (!strcmp(n, "kane") || !strcmp(n, "lucky")) return 8;
  if (!strcmp(n, "russo")) return 10;
  if (!strcmp(n, "ksiadz")) return 12;
  if (!strncmp(n, "zbir", 4) || !strcmp(n, "sal") || !strcmp(n, "bokser")) return 9;
  int old = ((p->hair >> 16) & 255) > 0x80 && (int)((p->hair >> 16) & 255) - (int)(p->hair & 255) < 0x20;
  if (p->mustache) return old ? 3 : 1;
  if (p->beard) return 2;
  if (!strcmp(n, "vincenzo") || !strcmp(n, "janek") || !strcmp(n, "santo") || !strcmp(n, "mickey")) return 6;
  if (!strcmp(n, "silvio")) return 13;
  return old ? 3 : (n[0] + n[1]) % 2 ? 0 : 15;
}

/* ---------------------------------------------------------------- budowanie postaci
 * Sylwetka z pierścieni (mb_loft) i gładkich powierzchni (mb_surf). Każda postać ma dwie siatki:
 * dokładną (rzeźbiona twarz, palce, guziki, łańcuszki) i uproszczoną do dali oraz map cieni. */
static MB *B_;
static int LO; /* 1 = budujemy siatkę uproszczoną */
static int sg(int n) { return !LO ? n : n / 2 < 5 ? 5 : n / 2; }
static void rb(float x0, float y0, float z0, float x1, float y1, float z1, float e) { mb_rbox(B_, v3(x0, y0, z0), v3(x1, y1, z1), LO ? 0 : e); }
static void pen(uint32_t c, int layer, int bone) { mb_paint(c, layer); P_.bone = bone; if (layer == L_CLOTH) P_.uvs = 2.4f; }
static void pen_skin(uint32_t c, int bone) { mb_paint(c, L_FACES); P_.uvs = 0; P_.bone = bone; } /* gładki odcień z rogu atlasu twarzy: bez szwu na szyi i skroniach */
static float lum(uint32_t c) { return (((c >> 16) & 255) * 0.3f + ((c >> 8) & 255) * 0.59f + (c & 255) * 0.11f) / 255.0f; }
static uint32_t shade(uint32_t c, float k) {
  int v[3] = {(int)(((c >> 16) & 255) * k), (int)(((c >> 8) & 255) * k), (int)((c & 255) * k)};
  for (int i = 0; i < 3; i++) if (v[i] > 255) v[i] = 255;
  return 0xFF000000u | ((uint32_t)v[0] << 16) | ((uint32_t)v[1] << 8) | (uint32_t)v[2];
}
static uint32_t trimc(uint32_t c) { return lum(c) < 0.2f ? shade(c, 1.45f) : shade(c, 0.8f); } /* klapy: widoczne i na czarnym, i na jasnym */
static float gauss(float x, float s) { return expf(-(x * x) / (s * s)); }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float tabf(const float (*t)[2], int n, float x) { /* łamana x→y */
  if (x <= t[0][0]) return t[0][1];
  for (int i = 0; i + 1 < n; i++) if (x <= t[i + 1][0]) return mixf(t[i][1], t[i + 1][1], (x - t[i][0]) / (t[i + 1][0] - t[i][0]));
  return t[n - 1][1];
}
#define NR(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* elipsoida; przy P_.uvs == 0 bierze jednolity odcień */
typedef struct { V3 c, r; } BallC;
static V3 ball_f(float u, float v, const void *cc, float *uv) {
  const BallC *b = (const BallC *)cc;
  float a = u * 6.2831853f, t = (v - 0.5f) * 3.14159265f;
  (void)uv;
  return v3(b->c.x + b->r.x * cosf(t) * sinf(a), b->c.y + b->r.y * sinf(t), b->c.z + b->r.z * cosf(t) * cosf(a));
}
static void ball(float x, float y, float z, float rx, float ry, float rz, int seg) {
  BallC b = {v3(x, y, z), v3(rx, ry, rz)};
  int s = sg(seg), k = s / 2 < 3 ? 3 : s / 2;
  mb_surf(B_, s, k, ball_f, &b, 0, 0, P_.uvs * 6.28f * rx, P_.uvs * 3.14f * ry, SURF_CLOSED);
}
static void loft(const MbRing *r, int n, int seg, float sq, int caps) { mb_loft(B_, r, n, sg(seg), sq, caps); }
static void band(float cx, float cz, float y0, float y1, float rx, float rz, float sq, int seg) { /* opaska, pasek, mankiet */
  MbRing r[2] = {{y0, cx, cz, rx, rz}, {y1, cx, cz, rx, rz}};
  mb_loft(B_, r, 2, sg(seg), sq, 3);
}
/* wycinek pierścienia (kołnierz z tyłu szyi) */
typedef struct { MbRing r[2]; float a0, a1; } ArcC;
static V3 arc_f(float u, float v, const void *cc, float *uv) {
  const ArcC *a = (const ArcC *)cc;
  float an = mixf(a->a0, a->a1, u), rx = mixf(a->r[0].rx, a->r[1].rx, v), rz = mixf(a->r[0].rz, a->r[1].rz, v);
  uv[0] = u * 0.2f; uv[1] = v * 0.05f;
  return v3(sinf(an) * rx, mixf(a->r[0].y, a->r[1].y, v), mixf(a->r[0].cz, a->r[1].cz, v) + cosf(an) * rz);
}
static void collar_back(float y0, float y1, float r0, float r1, float open) {
  ArcC a = {{{y0, 0, -0.004f, r0, r0 * 0.93f}, {y1, 0, -0.003f, r1, r1}}, open, 6.2831853f - open};
  mb_surf(B_, sg(14), 1, arc_f, &a, 0, 0, 1, 1, SURF_TWOSIDED);
}

/* łaty przyklejone do powierzchni tułowia albo poły: koszula, klapy, krawat, kieszenie, paski */
static const MbRing *PR;
static int PN;
static float PSQ;
typedef struct { float x[4], y[4], off; int back; } PatchC;
static V3 patch_f(float u, float v, const void *cc, float *uv) {
  const PatchC *c = (const PatchC *)cc;
  float x = mixf(mixf(c->x[0], c->x[1], u), mixf(c->x[3], c->x[2], u), v), y = mixf(mixf(c->y[0], c->y[1], u), mixf(c->y[3], c->y[2], u), v);
  float z = mb_loft_z(PR, PN, PSQ, x, y, c->back);
  uv[0] = x * P_.uvs; uv[1] = -y * P_.uvs;
  return v3(x, y, c->back ? z - c->off : z + c->off);
}
static void patch(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float off, int back) {
  PatchC c = {{x0, x1, x2, x3}, {y0, y1, y2, y3}, off, back};
  float ar = 0;
  for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; ar += c.x[i] * c.y[j] - c.x[j] * c.y[i]; }
  float y0_ = fminf(fminf(y0, y1), fminf(y2, y3)), y1_ = fmaxf(fmaxf(y0, y1), fmaxf(y2, y3));
  int n = LO ? 2 : 4, nv = (int)((y1_ - y0_) / (LO ? 0.05f : 0.014f)) + 1; /* wysokie łaty gęściej: mają leżeć na załamaniach tułowia */
  nv = nv < 2 ? 2 : nv > 12 ? 12 : nv;
  mb_surf(B_, n, nv, patch_f, &c, 0, 0, 1, 1, (ar < 0) != (back != 0) ? SURF_FLIP : 0);
}
static void strip(float x0, float y0, float x1, float y1, float w, float off, int back) { patch(x0 - w, y0, x0 + w, y0, x1 + w, y1, x1 - w, y1, off, back); }
static void btn(float x, float y, float r) { if (!LO) ball(x, y, mb_loft_z(PR, PN, PSQ, x, y, 0) + 0.002f, r, r, r * 0.55f, 8); }

static V3 chest_f(float u, float v, const void *cc, float *uv) { /* mięśnie piersiowe i brzucha */
  float x = (2 * u - 1) * 0.0900f, y = mixf(0.5400f, 0.7250f, v), ax = fabsf(x);
  float fade = fminf(1, fminf((1 - fabsf(2 * u - 1)) * 5, fminf(v * 6, (1 - v) * 6)));
  float d = 0.0085f * gauss(ax - 0.0440f, 0.0340f) * (y > 0.668f ? gauss(y - 0.6800f, 0.0330f) : gauss(y - 0.6680f, 0.0110f) * 0.94f);
  if (y < 0.655f) d += 0.0032f * gauss(ax - 0.0200f, 0.0130f) * (0.5f + 0.5f * cosf((y - 0.6320f) / 0.0300f * 6.2832f));
  (void)cc; (void)uv;
  return v3(x, y, mb_loft_z(PR, PN, PSQ, x, y, 0) + 0.0012f * fade + d * fade);
}

/* spódnica, poły marynarki i płaszcza: góra na miednicy, dół na kościach idących za nogami */
typedef struct { const MbRing *r; int n; float sq, pleat; int np; } SkirtC;
static V3 skirt_f(float u, float v, const void *cc, float *uv) {
  const SkirtC *s = (const SkirtC *)cc;
  float y = mixf(s->r[0].y, s->r[s->n - 1].y, v), a = u * 6.2831853f;
  V3 p = mb_ring_pt(mb_ring_at(s->r, s->n, y), s->sq, a);
  if (s->np) { float k = 1 + s->pleat * cosf(a * s->np) * (1 - v); p.x *= k; p.z *= k; }
  uv[0] = u * 0.6f * P_.uvs; uv[1] = -y * P_.uvs;
  return p;
}
static void skirt(const MbRing *r, int n, float sq, float pleat, int np) {
  SkirtC s = {r, n, sq, pleat, np};
  int i0 = B_->n;
  P_.bone = B_PELVIS;
  mb_surf(B_, LO ? 10 : np ? np * 4 : 22, LO ? 3 : 7, skirt_f, &s, 0, 0, 1, 1, SURF_CLOSED | SURF_TWOSIDED);
  for (int i = i0; i < B_->n; i++) if (B_->v[i].p[1] < 0.452f) B_->v[i].bone = (uint8_t)(B_->v[i].p[0] >= 0 ? B_SKIRT_L : B_SKIRT_R);
}

/* --- głowa */
#define EYE_X 0.0219f
#define EYE_Y 0.8467f
static MbRing HD_[12];
static int HN;
static float noseK, faceU, faceV;
static float face_relief(float x, float y) {
  float ax = fabsf(x), d = 0, ny = (y - 0.8165f) / 0.0355f;
  if (ny > -0.2f && ny < 1.6f) {
    float pr = ny >= 0 ? mixf(0.0165f, 0.0030f, fminf(1, ny * (0.7f + 0.3f * ny))) : 0.0165f * fmaxf(0, 1 + ny / 0.2f);
    if (ny > 1) pr *= fmaxf(0, 1 - (ny - 1) / 0.6f);
    d += pr * noseK * gauss(x, mixf(0.0088f, 0.0050f, fmaxf(0, fminf(1, ny))));
  }
  d += 0.0042f * noseK * gauss(ax - 0.0082f, 0.0036f) * gauss(y - 0.8195f, 0.0050f);          /* skrzydełka */
  d += 0.0034f * gauss(y - 0.8615f, 0.0065f) * (ax < 0.030f ? 1 : gauss(ax - 0.030f, 0.010f)); /* łuk brwiowy */
  d -= 0.0052f * gauss(ax - EYE_X, 0.0115f) * gauss(y - EYE_Y, 0.0080f);                       /* oczodoły */
  d += 0.0026f * gauss(ax - 0.031f, 0.012f) * gauss(y - 0.829f, 0.011f);                       /* kości policzkowe */
  d += 0.0040f * gauss(x, 0.0125f) * gauss(y - 0.8020f, 0.0065f);                              /* usta */
  d -= 0.0020f * gauss(x, 0.012f) * gauss(y - 0.7925f, 0.0040f);
  d += 0.0050f * gauss(x, 0.0140f) * gauss(y - 0.7820f, 0.0075f);                              /* broda */
  return d;
}
static float face_z(float x, float y) { return mb_loft_z(HD_, HN, 2.5f, x, y, 0) + face_relief(x, y); }
static V3 face_f(float u, float v, const void *cc, float *uv) {
  float s = 2 * u - 1, y = mixf(0.7745f, 0.8930f, v);
  (void)cc;
  float w = fminf(0.052f, mb_ring_at(HD_, HN, y).rx * 0.86f), x = w * s * (0.62f + 0.38f * s * s);
  float fade = fminf(1, fminf((1 - fabsf(s)) * 6, fminf(v * 9, (1 - v) * 8)));
  uv[0] = faceU + (0.5f + x * 7.508f) * 0.25f;
  uv[1] = faceV + (14.4f + (0.889f - y) * 961.0f) / 128.0f * 0.25f;
  return v3(x, y, mb_loft_z(HD_, HN, 2.5f, x, y, 0) + face_relief(x, y) * fade + 0.0007f);
}
typedef struct { float s, cx, hU, hL, y0, y1, off; int iris; } EyeC; /* y0,y1: ułamek szpary powiek (0 dół, 1 góra) */
static V3 eye_f(float u, float v, const void *cc, float *uv) {
  const EyeC *e = (const EyeC *)cc;
  float t = 2 * u - 1, q = 1 - t * t, x = e->cx + t * 0.0118f, k = mixf(e->y0, e->y1, v);
  float y = EYE_Y + mixf(-e->hL, e->hU, k) * (q + 0.06f);
  uv[0] = (e->iris + 0.02f + 0.96f * u) * 0.25f;
  uv[1] = 0.25f * (0.02f + 0.96f * (1 - (mixf(-e->hL, e->hU, k) * q + e->hL) / (e->hU + e->hL)));
  return v3(x, y, face_z(e->cx, EYE_Y) * 0.35f + face_z(x, y) * 0.65f + 0.0010f + 0.0026f * q + e->off);
}
/* linia włosów: wysokość w zależności od kąta od czoła */
typedef struct { const float (*line)[2]; int n; float h, wave, part, y1; } HairC;
static V3 hair_f(float u, float v, const void *cc, float *uv) {
  const HairC *h = (const HairC *)cc;
  float a = (u * 2 - 1) * 3.14159265f, y0 = tabf(h->line, h->n, fabsf(a)), y = y0 + (h->y1 - y0) * sinf(v * 1.5707963f);
  MbRing r = mb_ring_at(HD_, HN, y);
  if (y < 0.822f) { MbRing j = mb_ring_at(HD_, HN, 0.822f); float k = h->wave > 0 ? 1.0f : 0.55f; r.rx = mixf(r.rx, j.rx, k); r.rz = mixf(r.rz, j.rz, k); r.cz = mixf(r.cz, j.cz, k); }
  V3 p = mb_ring_pt(r, 2.35f, a);
  float off = h->h * (1 - expf(-v * 7.0f)) + 0.0012f;
  if (h->wave > 0) off += h->wave * sinf(y * 260 + a * 1.5f) * (1 - v * 0.6f) + h->wave;
  if (h->part > 0) off -= h->part * gauss(a - 0.55f, 0.10f) * fminf(1, v * 3);
  float rr = sqrtf(p.x * p.x + (p.z - r.cz) * (p.z - r.cz)), k = v > 0.999f ? 0 : (rr + off) / (rr + 1e-6f);
  uv[0] = u * 1.0f; uv[1] = v * 0.4f;
  return v3(p.x * k, y + h->h * 0.9f * v, r.cz + (p.z - r.cz) * k);
}
/* „kurtyna” włosów z tyłu, na własnej kości */
typedef struct { float len, curl; } TailC;
static V3 tail_f(float u, float v, const void *cc, float *uv) {
  const TailC *t = (const TailC *)cc;
  float a = mixf(1.25f, 6.2831853f - 1.25f, u), d = 1 - v, w = 0.0745f + 0.0018f * sinf(d * 16) - 0.006f * d, y = 0.872f - t->len * d;
  float e = fabsf(u - 0.5f) * 2;
  w *= 1 - 0.18f * e * e * e * d;
  uv[0] = u * 0.9f; uv[1] = d * 0.5f;
  return v3(sinf(a) * w, y + 0.012f * e * e * d, -0.010f + cosf(a) * (w + t->curl * d * d) * 0.98f);
}
static V3 beard_f(float u, float v, const void *cc, float *uv) {
  static const float TOP[][2] = {{0, 0.7945f}, {0.35f, 0.7965f}, {0.55f, 0.812f}, {1.0f, 0.818f}, {1.35f, 0.838f}, {1.6f, 0.846f}};
  float a = (u * 2 - 1) * 1.55f, yt = tabf(TOP, 6, fabsf(a)), y = mixf(0.748f + 0.018f * fabsf(a) / 1.55f, yt, v);
  MbRing r = mb_ring_at(HD_, HN, y < 0.774f ? 0.774f : y);
  float k = 1 + 0.10f * sinf(v * 3.14159f) + 0.02f, low = y < 0.774f ? 1 - (0.774f - y) * 9 : 1;
  V3 p = mb_ring_pt(r, 2.4f, a);
  (void)cc;
  uv[0] = u * 0.8f; uv[1] = v * 0.3f;
  return v3(p.x * k * low, y, r.cz + (p.z - r.cz) * (k + 0.03f) * low);
}
static V3 torus_f(float u, float v, const void *cc, float *uv) { /* okulary: c = środek, r.x promień, r.y grubość */
  const BallC *b = (const BallC *)cc;
  float a = u * 6.2831853f, t = v * 6.2831853f, R = b->r.x + b->r.y * cosf(t);
  (void)uv;
  return v3(b->c.x + sinf(a) * R, b->c.y + cosf(a) * R * 0.94f, b->c.z + sinf(t) * b->r.y);
}

/* --- kapelusze */
#define HATY 0.8915f
typedef struct { float rx, rz, h, pinch, dent; } CrownC;
static V3 crown_f(float u, float v, const void *cc, float *uv) {
  const CrownC *c = (const CrownC *)cc;
  float a = u * 6.2831853f, wa = a > 3.14159265f ? a - 6.2831853f : a, sv = fminf(1, v / 0.62f), t = v > 0.62f ? (v - 0.62f) / 0.38f : 0;
  float k = 1 - 0.13f * sv * sv - 0.06f * fmaxf(0, sv - 0.8f) * 5, pin = 1 - c->pinch * gauss(fabsf(wa) - 0.6f, 0.30f) * sv * sv;
  float ro = k * pin * (1 - t);
  float x = sinf(a) * c->rx * ro, z = cosf(a) * c->rz * ro - 0.004f;
  float y = HATY + c->h * sv + 0.004f * cosf(a) * sv * (1 - t) + 0.004f * sinf(t * 3.14159f);
  if (t > 0) y -= c->dent * gauss(x, 0.019f) * (0.65f + 0.35f * (z > 0 ? 1 : 0.5f)) * fminf(1, t * 2.5f);
  uv[0] = u * 0.45f * P_.uvs; uv[1] = -y * P_.uvs;
  return v3(x, y, z);
}
typedef struct { float rx0, rz0, rx1, rz1, side, back, front, y; } BrimC;
static V3 brim_f(float u, float v, const void *cc, float *uv) {
  const BrimC *b = (const BrimC *)cc;
  float a = u * 6.2831853f, s = sinf(a), c = cosf(a), q = v * v;
  uv[0] = s * v * 0.12f * P_.uvs; uv[1] = c * v * 0.12f * P_.uvs;
  return v3(s * mixf(b->rx0, b->rx1, v), b->y + q * (b->side * s * s + (c > 0 ? b->front * c * c : b->back * c * c)), -0.004f + c * mixf(b->rz0, b->rz1, v));
}
static void brim(float r0, float r1, float side, float back, float front, float y) {
  BrimC b = {r0, r0 * 1.12f, r1, r1 * 1.05f, side, back, front, y};
  mb_surf(B_, sg(28), LO ? 2 : 4, brim_f, &b, 0, 0, 1, 1, SURF_CLOSED | SURF_TWOSIDED | SURF_FLIP);
}
typedef struct { float a, r0, r1, y, drop, up; } PeakC;
static V3 peak_f(float u, float v, const void *cc, float *uv) { /* daszek */
  const PeakC *p = (const PeakC *)cc;
  float s = 2 * u - 1, a = s * p->a, r = mixf(p->r0, p->r0 + (p->r1 - p->r0) * (1 - 0.55f * s * s * s * s), v);
  uv[0] = u * 0.2f; uv[1] = v * 0.1f;
  return v3(sinf(a) * r, p->y - p->drop * v * v + p->up * s * s * -1, cosf(a) * r * 1.06f);
}
static void peak(float a, float r0, float r1, float y, float drop, float down) {
  PeakC p = {a, r0, r1, y, drop, down};
  mb_surf(B_, sg(12), LO ? 1 : 4, peak_f, &p, 0, 0, 1, 1, SURF_TWOSIDED | SURF_FLIP);
}
typedef struct { float rx, ry, rz, y, z; int np; float puff; } PuffC;
static V3 puff_f(float u, float v, const void *cc, float *uv) { /* kaszkiet z klinów */
  const PuffC *p = (const PuffC *)cc;
  float a = u * 6.2831853f, t = (v - 0.32f) / 0.68f * 1.5707963f, c = cosf(t), k = 1 + p->puff * fabsf(cosf(a * p->np * 0.5f)) * c;
  if (v < 0.32f) c *= 1 - (0.32f - v) * 0.85f;
  uv[0] = u * 0.55f * P_.uvs; uv[1] = v * 0.12f * P_.uvs;
  return v3(sinf(a) * p->rx * c * k, p->y + p->ry * (t > 0 ? sinf(t) : t * 0.85f), p->z + cosf(a) * p->rz * c * k + 0.010f * c * (cosf(a) > 0 ? cosf(a) : 0));
}
static void tilt_from(int i0, float rz, float rx) { /* zawadiackie przekrzywienie kapelusza */
  M4 m = m4_mul(m4_translate(0, 0.895f, 0), m4_mul(m4_mul(m4_rotz(rz), m4_rotx(rx)), m4_translate(0, -0.895f, 0)));
  for (int i = i0; i < B_->n; i++) {
    Vert *v = &B_->v[i];
    V3 q = m4_point(m, v3(v->p[0], v->p[1], v->p[2])), n = m4_dir(m, v3(v->n[0], v->n[1], v->n[2]));
    v->p[0] = q.x; v->p[1] = q.y; v->p[2] = q.z; v->n[0] = n.x; v->n[1] = n.y; v->n[2] = n.z;
  }
}

static int one_of(const CharParam *p, const char *list) { /* " a b c " */
  char k[40];
  snprintf(k, sizeof k, " %s ", p->name);
  return strstr(list, k) != NULL;
}
static int CLOTH_L;
static float CLOTH_UV, CLOTH_K;
static void pen_cloth(uint32_t c, int bone) { pen(shade(c, CLOTH_K), CLOTH_L, bone); P_.uvs = CLOTH_UV; }

static void build_shoe(const CharParam *p, float lx, int bone, int heels) {
  pen(p->shoes, L_LEATHER, bone);
  if (heels) {
    ball(lx, 0.026f, 0.036f, 0.0205f, 0.017f, 0.040f, 12);
    ball(lx, 0.038f, -0.008f, 0.0190f, 0.020f, 0.026f, 10);
    rb(lx - 0.008f, 0, -0.030f, lx + 0.008f, 0.03f, -0.014f, 0.003f);
    if (!LO) band(lx, -0.002f, 0.046f, 0.052f, 0.0205f, 0.0225f, 2, 10);
    return;
  }
  ball(lx, 0.022f, 0.044f, 0.0275f, 0.0205f, 0.046f, 14);
  ball(lx, 0.031f, -0.006f, 0.0270f, 0.029f, 0.036f, 12);
  pen(0xFF14100E, L_LEATHER, bone);
  MbRing s[2] = {{0, lx, 0.022f, 0.0285f, 0.0690f}, {0.0085f, lx, 0.022f, 0.0290f, 0.0695f}};
  loft(s, 2, 14, 2.4f, 3);
  if (!LO) for (int k = 0; k < 3; k++) rb(lx - 0.009f, 0.039f - k * 0.004f, 0.020f + k * 0.010f, lx + 0.009f, 0.0415f - k * 0.004f, 0.0235f + k * 0.010f, 0.001f); /* sznurówki */
}

static void build_hand(const CharParam *p, float ax, int s, int bone, float k) {
  pen_skin(p->skin, bone);
  MbRing palm[] = {{0.3170f, ax, 0.0005f, 0.0090f * k, 0.0175f * k}, {0.3340f, ax, 0, 0.0108f * k, 0.0205f * k}, {0.3520f, ax, 0, 0.0112f * k, 0.0185f * k}, {0.3700f, ax, 0, 0.0115f * k, 0.0150f * k}};
  loft(palm, 4, 10, 2.6f, 3);
  if (LO) { MbRing f[2] = {{0.292f, ax - s * 0.006f, 0, 0.0055f * k, 0.0135f * k}, {0.318f, ax, 0, 0.0085f * k, 0.0170f * k}}; loft(f, 2, 8, 2.6f, 1); return; }
  static const float LEN[4] = {0.026f, 0.030f, 0.028f, 0.021f};
  for (int f = 0; f < 4; f++) {
    float z = (0.0132f - f * 0.0088f) * k, L = LEN[f];
    MbRing r[] = {{0.3200f - L, ax - s * 0.0085f, z * 0.92f, 0.0030f * k, 0.0030f * k}, {0.3200f - L * 0.85f, ax - s * 0.0070f, z * 0.94f, 0.0041f * k, 0.0040f * k},
                  {0.3200f - L * 0.45f, ax - s * 0.0025f, z, 0.0045f * k, 0.0044f * k}, {0.3220f, ax, z, 0.0050f * k, 0.0046f * k}};
    mb_loft(B_, r, 4, 6, 2, 1);
  }
  MbRing th[] = {{0.3140f, ax - s * 0.0070f, 0.0275f * k, 0.0032f, 0.0034f}, {0.3200f, ax - s * 0.0065f, 0.0270f * k, 0.0046f * k, 0.0050f * k},
                 {0.3340f, ax - s * 0.0040f, 0.0225f * k, 0.0050f * k, 0.0056f * k}, {0.3520f, ax - s * 0.0010f, 0.0110f * k, 0.0062f * k, 0.0070f * k}};
  mb_loft(B_, th, 4, 6, 2, 1);
}

static void build_head(const CharParam *p, int female, int hatless) {
  int fat = p->build == 2, kid = p->child;
  const MbRing H[] = {{0.7575f, 0, 0.020f, 0.012f, 0.020f}, {0.7620f, 0, 0.014f, female ? 0.026f : 0.031f, 0.040f},
    {0.7750f, 0, 0.0065f, female ? 0.0385f : fat ? 0.0495f : 0.0450f, 0.0545f}, {0.7950f, 0, 0.002f, female ? 0.0490f : fat ? 0.0585f : 0.0545f, 0.0620f},
    {0.8200f, 0, 0, female ? 0.0565f : fat ? 0.0620f : 0.0590f, 0.0655f}, {0.8500f, 0, 0, female ? 0.0590f : 0.0610f, 0.0660f}, {0.8750f, 0, -0.002f, female ? 0.0590f : 0.0605f, 0.0655f},
    {0.8950f, 0, -0.004f, 0.0530f, 0.0575f}, {0.9080f, 0, -0.006f, 0.0370f, 0.0410f}, {0.9135f, 0, -0.006f, 0.0120f, 0.0140f}};
  HN = NR(H);
  memcpy(HD_, H, sizeof H);
  noseK = kid ? 0.6f : female ? 0.72f : one_of(p, " silvio don sal bosman kane menel ") ? 1.28f : one_of(p, " lee triada bokser bokser2 ") ? 0.85f : 1;
  int fi = face_for(p);
  faceU = (fi % 4) * 0.25f; faceV = (fi / 4) * 0.25f;
  /* szyja */
  float nk = female ? 0.80f : fat ? 1.22f : 1;
  pen_skin(p->skin, B_HEAD);
  MbRing N1[] = {{0.7280f, 0, -0.005f, 0.0330f * nk, 0.0330f * nk}, {0.7450f, 0, -0.004f, 0.0290f * nk, 0.0300f * nk}, {0.7700f, 0, -0.004f, 0.0285f * nk, 0.0300f * nk}, {0.7900f, 0, -0.006f, 0.0320f * nk, 0.0330f * nk}};
  loft(N1, 4, 14, 2, 0);
  int i0 = B_->n;
  loft(HD_, HN, 22, 2.5f, 3);
  for (int i = i0; i < B_->n; i++) { float *q = B_->v[i].p; if (q[2] > 0.03f && fabsf(q[0]) < 0.042f && q[1] > 0.780f && q[1] < 0.890f) q[2] -= 0.012f; } /* pod rzeźbą twarzy: żeby czaszka nie wychodziła w oczodołach */
  for (int s = -1; s <= 1; s += 2) { /* uszy z małżowiną */
    ball(s * 0.0635f, 0.8370f, -0.004f, 0.0055f, 0.0165f, 0.0105f, 10);
    if (!LO) { ball(s * 0.0625f, 0.8250f, -0.001f, 0.0050f, 0.0070f, 0.0060f, 8); pen_skin(shade(p->skin, 0.74f), B_HEAD); ball(s * 0.0672f, 0.8375f, -0.002f, 0.0024f, 0.0090f, 0.0055f, 8); pen_skin(p->skin, B_HEAD); }
  }
  pen(p->skin, L_FACES, B_HEAD);
  mb_surf(B_, LO ? 6 : 18, LO ? 6 : 22, face_f, NULL, 0, 0, 1, 1, 0);
  if (!LO) {
    int asian = fi == 7;
    int iris = asian || p->skin == SK3 ? (one_of(p, " vincenzo lucia ") ? 0 : 3) : (p->name[1] + p->name[0]) % 3;
    for (int s = -1; s <= 1; s += 2) {
      EyeC e = {(float)s, s * EYE_X, asian ? 0.0036f : 0.0049f, asian ? 0.0026f : 0.0034f, 0, 1, 0, iris};
      pen(0xFFFAF6F0, L_EYES, B_HEAD);
      mb_surf(B_, 10, 3, eye_f, &e, 0, 0, 1, 1, 0);
      EyeC l = e; /* górna powieka z rzęsami */
      l.y0 = 0.90f; l.y1 = female ? 1.26f : 1.16f; l.off = 0.0011f;
      pen(0xFF1C1210, L_WHITE, B_HEAD);
      mb_surf(B_, 10, 1, eye_f, &l, 0, 0, 0, 0, 0);
    }
  }
  /* --- włosy */
  static const float MEN[][2] = {{0, 0.8845f}, {0.70f, 0.8835f}, {0.95f, 0.868f}, {1.10f, 0.845f}, {1.20f, 0.826f}, {1.42f, 0.824f}, {1.50f, 0.850f}, {1.85f, 0.850f}, {2.02f, 0.812f}, {2.40f, 0.788f}, {3.1416f, 0.783f}};
  static const float OLD[][2] = {{0, 0.8890f}, {0.30f, 0.8940f}, {0.55f, 0.9000f}, {0.85f, 0.886f}, {1.05f, 0.858f}, {1.20f, 0.830f}, {1.42f, 0.828f}, {1.50f, 0.850f}, {1.85f, 0.850f}, {2.02f, 0.812f}, {2.40f, 0.788f}, {3.1416f, 0.783f}};
  static const float WOM[][2] = {{0, 0.8850f}, {0.50f, 0.8800f}, {0.80f, 0.8620f}, {1.00f, 0.8180f}, {1.15f, 0.7820f}, {1.50f, 0.7720f}, {3.1416f, 0.7700f}};
  static const float BUN[][2] = {{0, 0.8870f}, {0.60f, 0.8840f}, {0.95f, 0.866f}, {1.15f, 0.848f}, {1.80f, 0.846f}, {2.10f, 0.806f}, {3.1416f, 0.785f}};
  int bun = one_of(p, " mama helena zoska ") && female, bald = one_of(p, " bosman bokser2 ");
  int old = one_of(p, " don fabrizio sedzia feliks silvio menel ksiadz kane bronek piekarz ");
  if (!bald || !hatless) {
    HairC h = {MEN, NR(MEN), hatless ? 0.0085f : 0.0045f, 0, hatless && !old ? 0.0045f : 0, 0.9135f};
    if (old) { h.line = OLD; h.n = NR(OLD); }
    if (female) { h.line = bun ? BUN : WOM; h.n = bun ? NR(BUN) : NR(WOM); h.h = hatless ? 0.0095f : 0.0055f; h.wave = bun ? 0.0006f : 0.0017f; h.part = hatless ? 0.0040f : 0; }
    pen(shade(p->hair, 1.18f), L_HAIR, B_HEAD);
    mb_surf(B_, LO ? 12 : 40, LO ? 3 : 7, hair_f, &h, 0, 0, 1, 1, SURF_CLOSED);
    if (bun && p->hat == HAT_NONE) ball(0, 0.8580f, -0.0830f, 0.0270f, 0.0250f, 0.0210f, 14);
    if (female && !bun) {
      TailC t = {p->longhair ? 0.150f : 0.100f, 0.016f};
      pen(shade(p->hair, 1.18f), L_HAIR, B_HAIR);
      mb_surf(B_, sg(18), LO ? 3 : 8, tail_f, &t, 0, 0, 1, 1, SURF_TWOSIDED);
    }
  }
  if (p->beard) { pen(shade(p->hair, 1.12f), L_HAIR, B_HEAD); mb_surf(B_, sg(18), LO ? 2 : 6, beard_f, NULL, 0, 0, 1, 1, SURF_TWOSIDED); }
  if ((p->mustache || p->beard) && !LO && fi != 7) {
    pen(shade(p->hair, 1.12f), L_HAIR, B_HEAD);
    for (int s = -1; s <= 1; s += 2) { ball(s * 0.0072f, 0.8095f, face_z(s * 0.0072f, 0.8095f), 0.0085f, 0.0034f, 0.0034f, 8); ball(s * 0.0145f, 0.8075f, face_z(s * 0.0145f, 0.8075f), 0.0060f, 0.0024f, 0.0026f, 8); }
  }
  if (one_of(p, " feliks sedzia pan3 ") && !LO) { /* okulary w drucianej oprawie */
    pen(0xFFD8B460, L_BRASS, B_HEAD);
    for (int s = -1; s <= 1; s += 2) {
      BallC t = {v3(s * 0.0225f, EYE_Y - 0.001f, 0.0705f), v3(0.0145f, 0.0011f, 0)};
      mb_surf(B_, 18, 4, torus_f, &t, 0, 0, 1, 1, SURF_CLOSED | SURF_FLIP);
      mb_beam(B_, v3(s * 0.0370f, EYE_Y + 0.002f, 0.0700f), v3(s * 0.0640f, EYE_Y + 0.001f, -0.004f), 0.0009f);
    }
    mb_beam(B_, v3(-0.0085f, EYE_Y + 0.002f, 0.0715f), v3(0.0085f, EYE_Y + 0.002f, 0.0715f), 0.0010f);
  }
  if (one_of(p, " sal kane russo ") && !LO) { /* cygaro w kąciku ust */
    pen(0xFF5A3A22, L_WOOD, B_HEAD); mb_cyl_z(B_, v3(0.0100f, 0.8010f, 0.0880f), 0.0042f, 0.040f, 8, 3);
    pen(0xFFFF7A30, L_WHITE, B_HEAD); P_.emis = 0.8f; mb_cyl_z(B_, v3(0.0100f, 0.8010f, 0.1085f), 0.0038f, 0.002f, 8, 3);
  }
  if (one_of(p, " lucia pani flapper dolores pani2 ") && !LO) { pen(0xFFE8D8A0, L_BRASS, B_HEAD); for (int s = -1; s <= 1; s += 2) ball(s * 0.0700f, 0.8060f, 0.010f, 0.0035f, 0.0055f, 0.0035f, 8); }
}

static void build_hat(const CharParam *p) {
  int i0 = B_->n;
  uint32_t bandc = p->band ? p->band : shade(p->hatc, 0.5f);
  switch (p->hat) {
    case HAT_FEDORA: { /* miękka główka z wgnieceniem i szczypnięciami, rondo opuszczone z przodu */
      CrownC c = {0.0690f, 0.0780f, 0.0680f, 0.20f, 0.0210f};
      pen(p->hatc, L_CLOTH, B_HEAD);
      mb_surf(B_, sg(32), LO ? 5 : 13, crown_f, &c, 0, 0, 1, 1, SURF_CLOSED);
      brim(0.0660f, 0.1180f, 0.0130f, 0.0120f, -0.0090f, HATY);
      band(0, -0.004f, HATY - 0.0130f, HATY + 0.001f, 0.0655f, 0.0735f, 2, 26); /* potnik: bez prześwitu pod rondem */
      pen(bandc, L_CLOTH, B_HEAD);
      MbRing b[] = {{HATY, 0, -0.004f, 0.0702f, 0.0793f}, {HATY + 0.0190f, 0, -0.004f, 0.0692f, 0.0782f}};
      loft(b, 2, 28, 2, 0);
      if (!LO) rb(0.0675f, HATY + 0.002f, -0.012f, 0.0735f, HATY + 0.0185f, 0.008f, 0.002f); /* kokardka */
      if (one_of(p, " vincenzo nico lucky russo sal mafioso ")) tilt_from(i0, one_of(p, " lucky sal ") ? 0.13f : 0.07f, 0.04f);
      break;
    }
    case HAT_CAP: {
      int navy = one_of(p, " bosman marynarz ");
      if (navy) { /* czapka marynarska: otok, denko, lakierowany daszek */
        pen(p->hatc, L_CLOTH, B_HEAD);
        MbRing c[] = {{0.8860f, 0, -0.004f, 0.0665f, 0.0745f}, {0.9080f, 0, -0.004f, 0.0680f, 0.0760f}, {0.9250f, 0, 0, 0.0830f, 0.0900f}, {0.9330f, 0, 0, 0.0800f, 0.0870f}};
        loft(c, 4, 24, 2, 2);
        pen(0xFF101014, L_LEATHER, B_HEAD); peak(0.95f, 0.0680f, 0.1010f, 0.8890f, 0.0130f, 0.004f);
        pen(0xFFD8B460, L_BRASS, B_HEAD); if (!LO) { ball(0, 0.9020f, 0.0760f, 0.0080f, 0.0080f, 0.0030f, 8); band(0, -0.004f, 0.8880f, 0.8915f, 0.0685f, 0.0765f, 2, 24); }
        break;
      }
      int hb = lum(p->hatc) > 0.12f;
      PuffC c = {0.0790f, 0.0300f, 0.0840f, 0.8960f, 0.0010f, 8, 0.05f};
      pen(shade(p->hatc, hb ? 1.12f : 1), hb ? L_HERRINGBONE : L_CLOTH, B_HEAD); P_.uvs = 2.6f;
      mb_surf(B_, LO ? 12 : 32, LO ? 4 : 8, puff_f, &c, 0, 0, 1, 1, SURF_CLOSED);
      band(0, -0.003f, 0.8790f, 0.8900f, 0.0655f, 0.0735f, 2, 22);
      peak(0.92f, 0.0660f, 0.1040f, 0.8860f, 0.0090f, 0.006f);
      if (!LO) ball(0, 0.9270f, 0.002f, 0.0075f, 0.0045f, 0.0075f, 8);
      if (one_of(p, " santo janek gazeciarz mickey ")) tilt_from(i0, -0.09f, -0.03f);
      break;
    }
    case HAT_POLICE: {
      pen(p->hatc, L_CLOTH, B_HEAD);
      MbRing c[] = {{0.8860f, 0, -0.004f, 0.0665f, 0.0745f}, {0.9050f, 0, -0.004f, 0.0680f, 0.0755f}, {0.9330f, 0, 0.002f, 0.0880f, 0.0950f}, {0.9430f, 0, 0.002f, 0.0850f, 0.0920f}, {0.9480f, 0, 0.002f, 0.0600f, 0.0650f}};
      mb_loft(B_, c, 5, LO ? 8 : 24, 2.3f, 2);
      pen(0xFF101014, L_LEATHER, B_HEAD);
      peak(1.0f, 0.0680f, 0.1040f, 0.8900f, 0.0180f, 0.004f);
      band(0, -0.004f, 0.8880f, 0.8950f, 0.0692f, 0.0768f, 2, 24);
      pen(p->band ? p->band : 0xFFD8B460, L_BRASS, B_HEAD);
      ball(0, 0.9160f, 0.0850f, 0.0120f, 0.0145f, 0.0035f, 8);
      break;
    }
    case HAT_TOQUE: {
      pen(0xFFF2F2F2, L_CLOTH, B_HEAD);
      MbRing c[] = {{0.8860f, 0, -0.004f, 0.0660f, 0.0735f}, {0.9380f, 0, -0.004f, 0.0680f, 0.0750f}};
      loft(c, 2, 24, 2, 0);
      PuffC f = {0.0860f, 0.0480f, 0.0900f, 0.9580f, -0.004f, 14, 0.09f};
      mb_surf(B_, LO ? 14 : 56, LO ? 4 : 9, puff_f, &f, 0, 0, 1, 1, SURF_CLOSED);
      break;
    }
    case HAT_CLOCHE: { /* dzwon: głęboka główka, krótkie rondo nad oczami, wstążka z kwiatem */
      pen(p->hatc, L_CLOTH, B_HEAD);
      MbRing c[] = {{0.8700f, 0, -0.008f, 0.0730f, 0.0790f}, {0.8950f, 0, -0.008f, 0.0725f, 0.0785f}, {0.9180f, 0, -0.009f, 0.0650f, 0.0710f}, {0.9350f, 0, -0.010f, 0.0480f, 0.0530f}, {0.9430f, 0, -0.010f, 0.0240f, 0.0270f}, {0.9450f, 0, -0.010f, 0.0030f, 0.0030f}};
      loft(c, 6, 26, 2, 2);
      brim(0.0720f, 0.0920f, -0.0100f, -0.0060f, -0.0040f, 0.8720f);
      pen(bandc, L_CLOTH, B_HEAD);
      MbRing b[] = {{0.8740f, 0, -0.008f, 0.0742f, 0.0802f}, {0.8900f, 0, -0.008f, 0.0738f, 0.0798f}};
      loft(b, 2, 24, 2, 0);
      if (!LO) { for (int k = 0; k < 5; k++) ball(0.0700f + 0.003f * cosf(k * 1.257f), 0.8840f + 0.009f * sinf(k * 1.257f), 0.0320f + 0.009f * cosf(k * 1.257f), 0.0050f, 0.0065f, 0.0065f, 6); pen(0xFFE8C860, L_CLOTH, B_HEAD); ball(0.0750f, 0.8840f, 0.0320f, 0.0045f, 0.0045f, 0.0045f, 6); }
      break;
    }
    case HAT_TOP: {
      pen(p->hatc, L_CLOTH, B_HEAD);
      MbRing c[] = {{HATY, 0, -0.004f, 0.0670f, 0.0750f}, {0.9400f, 0, -0.004f, 0.0640f, 0.0720f}, {1.0100f, 0, -0.004f, 0.0680f, 0.0760f}, {1.0220f, 0, -0.004f, 0.0700f, 0.0780f}, {1.0240f, 0, -0.004f, 0.0660f, 0.0740f}};
      loft(c, 5, 28, 2, 2);
      brim(0.0650f, 0.1040f, 0.0160f, 0.0020f, 0.0010f, HATY);
      pen(bandc, L_CLOTH, B_HEAD);
      MbRing b[] = {{HATY, 0, -0.004f, 0.0683f, 0.0763f}, {HATY + 0.0220f, 0, -0.004f, 0.0668f, 0.0748f}};
      loft(b, 2, 28, 2, 0);
      break;
    }
    case HAT_SCARF: {
      pen(p->hatc, L_CLOTH, B_HEAD);
      static const float LINE[][2] = {{0, 0.8800f}, {0.55f, 0.8760f}, {0.85f, 0.8500f}, {1.05f, 0.8000f}, {1.30f, 0.7750f}, {3.1416f, 0.7650f}};
      HairC h = {LINE, NR(LINE), 0.0120f, 0.0008f, 0, 0.9135f};
      mb_surf(B_, LO ? 12 : 30, LO ? 3 : 7, hair_f, &h, 0, 0, 1, 1, SURF_CLOSED | SURF_TWOSIDED);
      ball(0, 0.7560f, 0.0330f, 0.0120f, 0.0080f, 0.0080f, 8);
      for (int s = -1; s <= 1; s += 2) ball(s * 0.0110f, 0.7420f, 0.0370f, 0.0070f, 0.0150f, 0.0040f, 8);
      break;
    }
  }
}

static void build_type(int t, int lo) {
  const CharParam *p = &CP[t];
  MB m;
  mb_init(&m);
  B_ = &m;
  LO = lo;
  int suit = p->top == TOP_SUIT, coat = p->top == TOP_COAT, uni = p->top == TOP_UNIFORM, vest = p->top == TOP_VEST, shirt = p->top == TOP_SHIRT;
  int apron = p->top == TOP_APRON, dress = p->top == TOP_DRESS, cassock = p->top == TOP_CASSOCK, bare = p->top == TOP_BARE;
  int female = dress || p->longhair || p->hat == HAT_CLOCHE || p->hat == HAT_SCARF, jacket = suit || coat || uni;
  int robe = one_of(p, " lee "), sleeveless = one_of(p, " flapper dolores "), rolled = shirt || one_of(p, " paddy zbir2 gino bronek piekarz ");
  int bow = one_of(p, " kelner barman muzyk "), pea = one_of(p, " bosman marynarz ");
  float sw = p->build == 0 ? 0.095f : p->build == 2 ? 0.125f : 0.11f, dz = p->build == 2 ? 0.085f : 0.065f; /* pół szerokości barków, pół głębokości */
  float b = p->build == 2 && !bare && !female ? 0.018f : 0;
  float ax0 = female ? sw + 0.010f : sw + 0.022f; /* oś ramienia */
  CLOTH_L = L_CLOTH; CLOTH_UV = 2.4f; CLOTH_K = 1;
  if (one_of(p, " don mafioso lucky sal nico fabrizio ")) { CLOTH_L = L_PINSTRIPE; CLOTH_UV = 3; CLOTH_K = 1.45f; }
  if (one_of(p, " walsh santo pan russo paddy bronek elegant pan3 menel ")) { CLOTH_L = L_HERRINGBONE; CLOTH_UV = 2.6f; CLOTH_K = 1.12f; }
  uint32_t vestc = vest && lum(p->topc) > 0.62f ? p->top2 : p->topc, shirtc = p->shirt ? p->shirt : 0xFFE8E4DA;
  uint32_t sleeve = vest || apron ? (apron && female ? p->topc : shirtc) : p->topc;
  uint32_t belt = 0xFF241812;

  /* --- nogi */
  uint32_t legc = dress || (apron && female) ? shade(p->skin, 0.86f) : p->pants;
  float lk = female ? 0.78f : p->build == 2 ? 1.12f : p->build == 0 ? 0.94f : 1;
  for (int s = -1; s <= 1; s += 2) {
    float lx = s * (female ? 0.040f : 0.053f);
    int thigh = s > 0 ? B_LEG_L : B_LEG_R, shin = s > 0 ? B_SHIN_L : B_SHIN_R;
    int trousers = !dress && !(apron && female) && !bare;
    if (dress || (apron && female)) pen_skin(legc, thigh); else { pen_cloth(legc, thigh); if (vest || shirt || apron) pen(legc, L_CLOTH, thigh); }
    if (bare) { /* bokser: spodenki do pół uda, dalej skóra i wysokie buty */
      MbRing a[] = {{0.3300f, lx, 0, 0.0500f, 0.0500f}, {0.4000f, lx, 0, 0.0490f, 0.0500f}, {0.4900f, lx * 0.95f, 0, 0.0500f, 0.0560f}};
      loft(a, 3, 14, 2.2f, 1);
      pen(0xFFF0F0F0, L_CLOTH, thigh);
      rb(lx + s * 0.0480f - 0.002f, 0.3300f, -0.008f, lx + s * 0.0480f + 0.002f, 0.4700f, 0.008f, 0.001f);
      pen_skin(p->skin, thigh);
    }
    MbRing T[] = {{0.2500f, lx, 0, 0.0320f * lk, 0.0350f * lk}, {0.2700f, lx, 0, 0.0340f * lk, 0.0370f * lk}, {0.3600f, lx, 0, 0.0395f * lk, 0.0430f * lk}, {0.4400f, lx, 0, 0.0445f * lk, 0.0500f * lk}, {0.4900f, lx * 0.95f, 0, 0.0450f * lk, 0.0520f * lk}};
    loft(T, bare ? 3 : 5, 14, 2.2f, 1);
    P_.bone = shin;
    if (trousers) { /* szerokie nogawki z mankietem i kantem */
      MbRing S[] = {{0.0440f, lx, -0.002f, 0.0365f * lk, 0.0400f * lk}, {0.0600f, lx, -0.002f, 0.0360f * lk, 0.0395f * lk}, {0.0610f, lx, -0.002f, 0.0335f * lk, 0.0370f * lk}, {0.1600f, lx, -0.001f, 0.0340f * lk, 0.0370f * lk}, {0.2500f, lx, 0, 0.0335f * lk, 0.0365f * lk}, {0.2800f, lx, 0, 0.0300f * lk, 0.0330f * lk}};
      loft(S, 6, 14, 2.2f, 1);
    } else { /* łydka */
      MbRing S[] = {{0.0400f, lx, -0.006f, 0.0165f * lk * 1.2f, 0.0190f * lk * 1.2f}, {0.0900f, lx, -0.006f, 0.0185f * lk * 1.2f, 0.0215f * lk * 1.2f}, {0.1700f, lx, -0.007f, 0.0265f * lk * 1.2f, 0.0310f * lk * 1.2f}, {0.2400f, lx, 0, 0.0265f * lk * 1.2f, 0.0290f * lk * 1.2f}, {0.2800f, lx, 0, 0.0260f * lk * 1.2f, 0.0280f * lk * 1.2f}};
      loft(S, 5, 12, 2, 1);
      if (bare) { pen(p->shoes, L_LEATHER, shin); MbRing B[] = {{0.0300f, lx, -0.004f, 0.0260f, 0.0310f}, {0.0800f, lx, -0.006f, 0.0250f, 0.0285f}, {0.1500f, lx, -0.007f, 0.0325f, 0.0375f}}; loft(B, 3, 12, 2, 3); }
    }
    build_shoe(p, lx, shin, female);
    if (one_of(p, " kane lucky ") && !female) { pen(0xFFF0ECE4, L_CLOTH, shin); MbRing G[] = {{0.0260f, lx, 0.006f, 0.0290f, 0.0420f}, {0.0480f, lx, 0, 0.0285f, 0.0340f}, {0.0700f, lx, -0.002f, 0.0270f, 0.0290f}}; loft(G, 3, 12, 2.2f, 0); } /* białe getry */
  }

  /* --- miednica i poły */
  const MbRing PV[] = {{0.4150f, 0, 0, sw * 0.55f, dz * 0.62f}, {0.4400f, 0, 0, sw * 0.82f, dz * 0.94f}, {0.4900f, 0, b * 0.5f, sw * 0.86f, dz * 0.98f + b * 0.5f}, {0.5320f, 0, b * 0.5f, sw * 0.84f, dz * 0.93f + b * 0.5f}};
  if (dress || (apron && female)) pen(p->topc, L_CLOTH, B_PELVIS); else { pen_cloth(p->pants, B_PELVIS); if (vest || shirt || apron || bare) pen(p->pants, L_CLOTH, B_PELVIS); }
  if (!dress) loft(PV, 4, 18, 2.6f, 1);
  MbRing SK_[6];
  int nsk = 0;
  float ssq = 2.5f;
  if (jacket || cassock || dress || (apron && female)) {
    float hem = robe ? 0.0700f : coat ? (pea ? 0.3700f : one_of(p, " menel ") ? 0.2500f : 0.2150f) : cassock ? 0.0350f : dress || apron ? (one_of(p, " flapper ") ? 0.2150f : 0.1450f) : 0.4050f;
    if (dress || (apron && female)) { MbRing r[] = {{hem, 0, 0, 0.1080f, 0.1040f}, {hem + 0.12f, 0, 0, sw * 0.99f, dz * 1.36f}, {0.4300f, 0, -0.003f, sw * 0.96f, dz * 1.24f}, {0.4850f, 0, -0.002f, sw * 0.88f, dz * 1.08f}, {0.5400f, 0, 0, sw * 0.735f, dz * 0.89f}}; nsk = 5; memcpy(SK_, r, sizeof r); ssq = 2.15f; }
    else if (hem < 0.39f) { MbRing r[] = {{hem, 0, 0, fmaxf(0.1020f, sw * 0.98f), fmaxf(0.0900f, dz * 1.20f)}, {0.4000f, 0, b * 0.3f, sw * 0.96f, dz * 1.16f + b * 0.4f}, {0.4600f, 0, b * 0.5f, sw * 0.94f, dz * 1.10f + b * 0.5f}, {0.5450f, 0, b * 0.5f, sw * 0.90f, dz * 1.02f + b * 0.5f}}; nsk = 4; memcpy(SK_, r, sizeof r); }
    else { MbRing r[] = {{hem, 0, b * 0.2f, sw * 0.98f, dz * 1.18f + b * 0.3f}, {0.4500f, 0, b * 0.4f, sw * 0.955f, dz * 1.13f + b * 0.5f}, {0.5000f, 0, b * 0.5f, sw * 0.91f, dz * 1.06f + b * 0.5f}, {0.5450f, 0, b * 0.5f, sw * 0.895f, dz * 1.01f + b * 0.5f}}; nsk = 4; memcpy(SK_, r, sizeof r); }
    if (dress || apron) pen(p->topc, L_CLOTH, B_PELVIS); else pen_cloth(p->topc, B_PELVIS);
    skirt(SK_, nsk, ssq, dress ? (one_of(p, " mama helena ") ? 0.030f : 0.055f) : 0, dress ? 12 : 0);
    PR = SK_; PN = nsk; PSQ = ssq;
    if (jacket && !robe) { /* krawędź zapięcia, klapki kieszeni */
      pen(shade(p->topc, 0.45f), L_CLOTH, B_PELVIS); strip(0.0060f, 0.462f, 0.0040f, 0.540f, 0.0012f, 0.0016f, 0);
      if (!LO) for (int s = -1; s <= 1; s += 2) { pen(trimc(p->topc), L_CLOTH, B_PELVIS); patch(s * 0.040f, 0.4640f, s * 0.078f, 0.4660f, s * 0.078f, 0.4790f, s * 0.040f, 0.4780f, 0.0028f, 0); }
    }
  }

  /* --- tułów */
  int fit = jacket || cassock || vest;
  const MbRing TM[] = {{0.4950f, 0, b * 0.5f, sw * 0.850f, dz * 0.950f + b * 0.5f}, {0.5320f, 0, b * 0.5f, sw * 0.855f, dz * 0.960f + b * 0.5f}, {0.5800f, 0, b * 0.5f, sw * 0.895f, dz * 1.000f + b * 0.5f},
    {0.6400f, 0, b * 0.3f, sw * 0.985f, dz * 1.050f + b * 0.3f}, {0.6880f, 0, 0, sw * 1.050f, dz * 1.030f}, {0.7200f, 0, -0.002f, sw * 1.090f, dz * 0.880f}, {0.7350f, 0, -0.004f, sw * 0.960f, dz * 0.720f}, {0.7490f, 0, -0.005f, sw * 0.600f, dz * 0.620f}, {0.7590f, 0, -0.005f, 0.0340f, 0.0340f}};
  const MbRing TW[] = {{0.4950f, 0, 0, sw * 0.780f, dz * 0.900f}, {0.5320f, 0, 0, sw * 0.710f, dz * 0.840f}, {0.5800f, 0, 0.001f, sw * 0.760f, dz * 0.900f}, {0.6300f, 0, 0.005f, sw * 0.850f, dz * 1.050f},
    {0.6620f, 0, 0.009f, sw * 0.890f, dz * 1.160f}, {0.6980f, 0, 0.002f, sw * 0.940f, dz * 0.970f}, {0.7200f, 0, -0.003f, sw * 0.980f, dz * 0.800f}, {0.7350f, 0, -0.004f, sw * 0.800f, dz * 0.640f}, {0.7550f, 0, -0.005f, 0.0310f, 0.0310f}};
  MbRing TR[9];
  memcpy(TR, female ? TW : TM, sizeof TR);
  if (fit) for (int i = 0; i < 6; i++) { TR[i].rx += jacket ? 0.0045f : 0.0015f; TR[i].rz += jacket ? 0.0045f : 0.0015f; }
  float tsq = female ? 2.2f : 2.6f;
  if (bare) pen_skin(p->skin, B_SPINE);
  else if (vest) { pen_cloth(vestc, B_SPINE); }
  else if (jacket || cassock) pen_cloth(p->topc, B_SPINE);
  else if (apron && !female) pen(shirtc, L_CLOTH, B_SPINE);
  else pen(p->topc, L_CLOTH, B_SPINE);
  loft(TR, 9, 22, tsq, 3);
  PR = TR; PN = 9; PSQ = tsq;
  if (suit || (coat && !robe && !pea) || uni) {
    int closed = uni;
    if (!closed) {
      pen(shirtc, L_CLOTH, B_SPINE); patch(-0.0050f, 0.6100f, 0.0050f, 0.6100f, 0.0330f, 0.7520f, -0.0330f, 0.7520f, 0.0024f, 0);
      if (p->tie && !bow) {
        pen(p->tie, L_CLOTH, B_SPINE); patch(-0.0115f, 0.6060f, 0.0115f, 0.6060f, 0.0060f, 0.7420f, -0.0060f, 0.7420f, 0.0036f, 0);
        if (!LO) { pen(shade(p->tie, lum(p->tie) > 0.5f ? 0.6f : 1.7f), L_CLOTH, B_SPINE); for (int k = 0; k < 5; k++) patch(-0.0105f + k * 0.001f, 0.630f + k * 0.020f, 0.0100f - k * 0.0008f, 0.640f + k * 0.020f, 0.0100f - k * 0.0008f, 0.6435f + k * 0.020f, -0.0105f + k * 0.001f, 0.6335f + k * 0.020f, 0.0043f, 0); } /* ukośne prążki krawata */
        pen(p->tie, L_CLOTH, B_SPINE); ball(0, 0.7440f, mb_loft_z(TR, 9, tsq, 0, 0.7400f, 0) + 0.0040f, 0.0085f, 0.0085f, 0.0065f, 8);
        if (one_of(p, " don vincenzo kane ") && !LO) { pen(0xFFE8C860, L_BRASS, B_SPINE); strip(0, 0.6700f, 0, 0.6735f, 0.0100f, 0.0055f, 0); } /* spinka */
      }
      uint32_t lc = trimc(p->topc);
      for (int s = -1; s <= 1; s += 2) {
        float w = coat ? 1.18f : 1;
        pen(lc, L_CLOTH, B_SPINE);
        patch(s * 0.0010f, 0.6060f, s * 0.0610f * w, 0.6970f, s * 0.0470f * w, 0.7110f, s * 0.0265f, 0.7380f, 0.0056f, 0);
        patch(s * 0.0400f * w, 0.7120f, s * 0.0570f * w, 0.7230f, s * 0.0440f, 0.7520f, s * 0.0270f, 0.7440f, 0.0066f, 0);
        if (suit && !LO && s > 0) { /* butonierka / poszetka */
          pen(shade(p->topc, 0.55f), L_CLOTH, B_SPINE); patch(0.0480f, 0.6600f, 0.0740f, 0.6640f, 0.0740f, 0.6680f, 0.0480f, 0.6640f, 0.0030f, 0);
          if (p->build != 0 || one_of(p, " silvio ")) { pen(one_of(p, " vincenzo don nico lucky ") && p->tie ? shade(p->tie, 1.15f) : 0xFFF2EEE6, L_CLOTH, B_SPINE); patch(0.0510f, 0.6650f, 0.0710f, 0.6680f, 0.0670f, 0.6790f, 0.0560f, 0.6780f, 0.0034f, 0); }
          if (one_of(p, " don lucky ")) { pen(0xFFC02030, L_CLOTH, B_SPINE); ball(-0.0480f, 0.7000f, mb_loft_z(TR, 9, tsq, -0.048f, 0.700f, 0) + 0.0075f, 0.0070f, 0.0070f, 0.0040f, 8); }
        }
      }
      pen(lc, L_CLOTH, B_SPINE); collar_back(0.7360f, 0.7660f, coat ? 0.0580f : 0.0540f, 0.0400f, 0.95f);
    }
    pen(shade(p->topc, 0.45f), L_CLOTH, B_SPINE); strip(0.0040f, 0.5300f, 0.0010f, closed ? 0.7300f : 0.6080f, 0.0012f, 0.0014f, 0);
    if (coat) {
      pen(shade(p->topc, 0.4f), L_LEATHER, B_SPINE);
      for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) btn(s * 0.0300f, 0.5950f - k * 0.0f - k * 0.034f, 0.0062f);
      pen(trimc(p->topc), L_CLOTH, B_SPINE); /* pasek trencza z klamrą */
      band(0, b * 0.5f, 0.5250f, 0.5430f, sw * 0.870f + 0.0065f, dz * 0.965f + b * 0.5f + 0.0070f, 2.6f, 22);
      if (!LO) { pen(0xFFB08A48, L_BRASS, B_SPINE); float bz = mb_loft_z(TR, 9, tsq, 0, 0.534f, 0) + 0.0045f; rb(-0.0120f, 0.5230f, bz - 0.002f, 0.0120f, 0.5450f, bz + 0.0025f, 0.002f); }
    } else if (suit) {
      pen(lum(p->topc) > 0.5f ? 0xFF4A3420 : 0xFF14100E, L_LEATHER, B_SPINE);
      for (int k = 0; k < 2; k++) btn(0.0085f, 0.5930f - k * 0.036f, 0.0058f);
    }
  }
  if (uni) { /* mundur: stójka, dwa rzędy guzików, koalicyjka, odznaka, kabura, pałka */
    pen(p->topc, L_CLOTH, B_SPINE); band(0, -0.003f, 0.7380f, 0.7660f, 0.0370f, 0.0375f, 2, 16);
    pen(0xFFE0BC60, L_BRASS, B_SPINE);
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) btn(s * 0.0260f, 0.5750f + k * 0.0360f, 0.0062f);
    if (!LO) {
      float z = mb_loft_z(TR, 9, tsq, 0.052f, 0.690f, 0) + 0.003f; /* gwiazda na piersi */
      for (int k = 0; k < 5; k++) {
        float a = k * 1.2566f, c = a + 0.6283f, d = a - 0.6283f;
        V3 o = v3(0.052f, 0.690f, z + 0.003f), t0 = v3(0.052f + sinf(a) * 0.0170f, 0.690f + cosf(a) * 0.0170f, z), l = v3(0.052f + sinf(d) * 0.0070f, 0.690f + cosf(d) * 0.0070f, z), r = v3(0.052f + sinf(c) * 0.0070f, 0.690f + cosf(c) * 0.0070f, z);
        float q0[2] = {0, 0}, q1[2] = {0.1f, 0}, q2[2] = {0, 0.1f};
        mb_tri(B_, o, r, t0, q0, q1, q2); mb_tri(B_, o, t0, l, q0, q1, q2);
      }
    }
    pen(0xFF16100C, L_LEATHER, B_SPINE);
    band(0, b * 0.5f, 0.5220f, 0.5440f, sw * 0.870f + 0.0070f, dz * 0.965f + b * 0.5f + 0.0075f, 2.6f, 22);
    strip(-0.0550f, 0.5400f, 0.0640f, 0.7330f, 0.0065f, 0.0040f, 0); strip(-0.0550f, 0.5400f, 0.0640f, 0.7330f, 0.0065f, 0.0040f, 1);
    pen(0xFFE0BC60, L_BRASS, B_SPINE); { float bz = mb_loft_z(TR, 9, tsq, 0, 0.533f, 0) + 0.005f; rb(-0.0110f, 0.5210f, bz - 0.002f, 0.0110f, 0.5450f, bz + 0.0025f, 0.002f); }
    pen(0xFF1C1410, L_LEATHER, B_PELVIS); rb(-sw * 1.02f - 0.016f, 0.4300f, -0.014f, -sw * 0.98f + 0.004f, 0.5150f, 0.018f, 0.006f);
    pen(0xFF3A2416, L_WOOD, B_PELVIS); mb_cyl(B_, v3(sw * 1.04f, 0.3500f, -0.004f), 0.0070f, 0.0085f, 0.1650f, sg(8), 3);
  }
  if (coat && (pea || robe)) {
    if (pea) { /* kurtka marynarska i golf */
      pen(shirtc, L_CLOTH, B_SPINE); MbRing g[] = {{0.7320f, 0, -0.004f, 0.0460f, 0.0430f}, {0.7480f, 0, -0.004f, 0.0400f, 0.0400f}, {0.7680f, 0, -0.004f, 0.0385f, 0.0390f}}; loft(g, 3, 16, 2, 2);
      patch(-0.0040f, 0.6500f, 0.0040f, 0.6500f, 0.0320f, 0.7480f, -0.0320f, 0.7480f, 0.0020f, 0);
      for (int s = -1; s <= 1; s += 2) { pen(trimc(p->topc), L_CLOTH, B_SPINE); patch(s * 0.0020f, 0.6460f, s * 0.0700f, 0.7040f, s * 0.0560f, 0.7330f, s * 0.0280f, 0.7460f, 0.0060f, 0); pen(0xFFE0BC60, L_BRASS, B_SPINE); for (int k = 0; k < 3; k++) btn(s * 0.0290f, 0.6320f - k * 0.036f, 0.0065f); }
      pen(trimc(p->topc), L_CLOTH, B_SPINE); collar_back(0.7340f, 0.7640f, 0.0600f, 0.0440f, 0.9f);
    } else { /* długa szata: stójka, skośne zapięcie na pętelki */
      pen(p->top2, L_CLOTH, B_SPINE); band(0, -0.003f, 0.7380f, 0.7640f, 0.0350f, 0.0355f, 2, 16);
      strip(0, 0.7400f, -0.0620f, 0.6900f, 0.0030f, 0.0030f, 0); strip(-0.0700f, 0.5300f, -0.0640f, 0.6900f, 0.0030f, 0.0030f, 0);
      for (int k = 0; k < 4; k++) btn(-0.0660f - k * 0.001f, 0.6800f - k * 0.040f, 0.0060f);
      btn(-0.0300f, 0.7180f, 0.0055f);
    }
  }
  if (vest) {
    pen(shirtc, L_CLOTH, B_SPINE); patch(-0.0050f, 0.6300f, 0.0050f, 0.6300f, 0.0380f, 0.7500f, -0.0380f, 0.7500f, 0.0016f, 0);
    if (p->tie && !bow) { pen(p->tie, L_CLOTH, B_SPINE); patch(-0.0105f, 0.6240f, 0.0105f, 0.6240f, 0.0060f, 0.7420f, -0.0060f, 0.7420f, 0.0034f, 0); ball(0, 0.7440f, mb_loft_z(TR, 9, tsq, 0, 0.740f, 0) + 0.004f, 0.0085f, 0.0085f, 0.0065f, 8); }
    pen(trimc(vestc), L_CLOTH, B_SPINE);
    for (int s = -1; s <= 1; s += 2) {
      patch(s * 0.0015f, 0.6220f, s * 0.0100f, 0.6200f, s * 0.0460f, 0.7440f, s * 0.0360f, 0.7480f, 0.0040f, 0);
      if (!LO) { patch(s * 0.0360f, 0.5660f, s * 0.0640f, 0.5680f, s * 0.0640f, 0.5730f, s * 0.0360f, 0.5710f, 0.0030f, 0); }
      patch(s * 0.0010f, 0.4930f, s * 0.0400f, 0.5080f, s * 0.0400f, 0.5300f, s * 0.0010f, 0.5300f, 0.0040f, 0); /* spiczaste dolne rogi */
    }
    pen(0xFF16120E, L_LEATHER, B_SPINE); for (int k = 0; k < 5; k++) btn(0.0010f, 0.5360f + k * 0.0205f, 0.0048f);
    if (one_of(p, " paddy feliks bronek sedzia barman santo ") && !LO) { /* łańcuszek zegarka */
      pen(0xFFE8C860, L_BRASS, B_SPINE);
      for (int k = 0; k <= 11; k++) { float q = k / 11.0f, x = 0.0480f * q, y = 0.5770f - 0.0060f * q - 0.0180f * 4 * q * (1 - q); ball(x, y, mb_loft_z(TR, 9, tsq, x, y, 0) + 0.0040f, 0.0026f, 0.0026f, 0.0022f, 5); }
    }
  }
  if (bow) { pen(p->tie ? p->tie : 0xFF141216, L_CLOTH, B_SPINE); float z = mb_loft_z(TR, 9, tsq, 0, 0.740f, 0) + 0.005f; ball(0, 0.7430f, z, 0.0050f, 0.0055f, 0.0050f, 8); for (int s = -1; s <= 1; s += 2) ball(s * 0.0135f, 0.7430f, z - 0.001f, 0.0110f, 0.0085f, 0.0045f, 8); }
  if ((suit || (coat && !robe && !pea) || vest || (apron && !female)) && !one_of(p, " menel ")) { /* kołnierzyk koszuli */
    pen(shirtc, L_CLOTH, B_SPINE);
    MbRing c[] = {{0.7380f, 0, -0.004f, 0.0390f, 0.0385f}, {0.7640f, 0, -0.003f, 0.0325f, 0.0335f}};
    loft(c, 2, 18, 2, 0);
    for (int s = -1; s <= 1; s += 2) patch(s * 0.0060f, 0.7440f, s * 0.0240f, 0.7260f, s * 0.0330f, 0.7480f, s * 0.0180f, 0.7530f, 0.0050f, 0);
  }
  if (shirt) { /* robotnik: rozpięty kołnierz, guziki, szelki */
    pen_skin(p->skin, B_SPINE); patch(-0.0020f, 0.7060f, 0.0020f, 0.7060f, 0.0230f, 0.7520f, -0.0230f, 0.7520f, 0.0016f, 0);
    for (int s = -1; s <= 1; s += 2) { pen(trimc(p->topc), L_CLOTH, B_SPINE); patch(s * 0.0010f, 0.7000f, s * 0.0360f, 0.7180f, s * 0.0400f, 0.7480f, s * 0.0200f, 0.7520f, 0.0040f, 0); }
    pen(trimc(p->topc), L_CLOTH, B_SPINE); collar_back(0.7400f, 0.7620f, 0.0460f, 0.0370f, 0.9f);
    pen(shade(p->topc, 0.55f), L_CLOTH, B_SPINE); strip(0, 0.5300f, 0, 0.7040f, 0.0010f, 0.0014f, 0);
    pen(0xFFE8E0D0, L_PAINT, B_SPINE); for (int k = 0; k < 4; k++) btn(0.0050f, 0.5600f + k * 0.0370f, 0.0040f);
    if (one_of(p, " robotnik2 ")) { /* ogrodniczki */
      pen(p->pants, L_CLOTH, B_SPINE); patch(-0.0560f, 0.5000f, 0.0560f, 0.5000f, 0.0480f, 0.6700f, -0.0480f, 0.6700f, 0.0050f, 0); patch(0.0560f, 0.5000f, -0.0560f, 0.5000f, -0.0400f, 0.6200f, 0.0400f, 0.6200f, 0.0050f, 1);
      pen(shade(p->pants, 1.3f), L_CLOTH, B_SPINE); patch(-0.0240f, 0.6100f, 0.0240f, 0.6100f, 0.0240f, 0.6480f, -0.0240f, 0.6480f, 0.0065f, 0);
    }
    uint32_t sc = one_of(p, " robotnik2 ") ? p->pants : one_of(p, " triada ") ? 0 : 0xFF3A2418;
    if (sc) for (int s = -1; s <= 1; s += 2) {
      pen(sc, L_CLOTH, B_SPINE); strip(s * 0.0420f, 0.5200f, s * 0.0500f, 0.7400f, 0.0065f, 0.0042f, 0); strip(s * 0.0200f, 0.5200f, s * 0.0500f, 0.7400f, 0.0065f, 0.0042f, 1);
      if (!LO) { pen(0xFFE0BC60, L_BRASS, B_SPINE); float z = mb_loft_z(TR, 9, tsq, s * 0.044f, 0.575f, 0) + 0.0050f; rb(s * 0.0440f - 0.0085f, 0.5690f, z - 0.001f, s * 0.0440f + 0.0085f, 0.5800f, z + 0.0016f, 0.001f); }
    }
    if (one_of(p, " dokowiec mickey ")) { pen(0xFFA82A2A, L_CLOTH, B_SPINE); MbRing k[] = {{0.7360f, 0, -0.002f, 0.0480f, 0.0440f}, {0.7560f, 0, -0.002f, 0.0380f, 0.0390f}}; loft(k, 2, 16, 2, 2); patch(-0.0180f, 0.7440f, 0, 0.7060f, 0.0180f, 0.7440f, 0, 0.7520f, 0.0060f, 0); } /* apaszka */
  }
  if (!dress && !jacket && !cassock && !(apron && female) && !vest) { /* pasek w spodniach */
    pen(bare ? 0xFFF0F0F0 : belt, bare ? L_CLOTH : L_LEATHER, B_SPINE);
    band(0, b * 0.5f, 0.4960f, bare ? 0.5300f : 0.5150f, sw * 0.868f + 0.0060f, dz * 0.985f + b * 0.5f + 0.0070f, 2.6f, 20);
    if (!LO && !bare) { pen(0xFFD8B460, L_BRASS, B_SPINE); float z = b * 0.5f + dz * 0.985f + b * 0.5f + 0.0070f; rb(-0.0110f, 0.4945f, z - 0.002f, 0.0110f, 0.5165f, z + 0.0020f, 0.002f); }
  }
  if (apron) { /* fartuch: karczek, dół na kościach nóg, troczki */
    uint32_t ac = p->top2 == p->topc ? 0xFFF0F0F0 : p->top2;
    pen(ac, L_CLOTH, B_SPINE); patch(-sw * 0.66f, 0.5000f, sw * 0.66f, 0.5000f, sw * 0.52f, 0.6900f, -sw * 0.52f, 0.6900f, 0.0050f, 0);
    for (int s = -1; s <= 1; s += 2) strip(s * sw * 0.48f, 0.6860f, s * 0.0330f, 0.7500f, 0.0045f, 0.0045f, 0);
    band(0, b * 0.5f, 0.5250f, 0.5360f, (female ? sw * 0.715f : sw * 0.86f) + 0.0060f, dz * (female ? 0.85f : 0.965f) + b * 0.5f + 0.0060f, tsq, 20);
    MbRing r[] = {{0.2100f, 0, 0, fmaxf(0.098f, sw * 0.95f), 0.0960f + b}, {0.4400f, 0, b * 0.5f, sw * 0.97f, dz * 1.28f + b * 0.5f}, {0.5300f, 0, b * 0.5f, sw * 0.88f, dz * 1.02f + b * 0.5f}};
    PR = r; PN = 3; PSQ = 2.3f;
    int i0 = B_->n;
    for (int s = -1; s <= 1; s += 2) { pen(ac, L_CLOTH, B_PELVIS); patch(0, 0.2100f, s * sw * 0.72f, 0.2100f, s * sw * 0.70f, 0.4500f, 0, 0.4500f, 0.0060f, 0); }
    for (int i = i0; i < B_->n; i++) if (B_->v[i].p[1] < 0.44f) B_->v[i].bone = (uint8_t)(B_->v[i].p[0] >= 0 ? B_SKIRT_L : B_SKIRT_R);
    pen(ac, L_CLOTH, B_PELVIS); patch(-sw * 0.70f, 0.4490f, sw * 0.70f, 0.4490f, sw * 0.66f, 0.5320f, -sw * 0.66f, 0.5320f, 0.0060f, 0);
    if (!LO) { pen(shade(ac, 0.86f), L_CLOTH, B_PELVIS); patch(-0.0420f, 0.4540f, 0.0420f, 0.4540f, 0.0420f, 0.5000f, -0.0420f, 0.5000f, 0.0074f, 0); }
    PR = TR; PN = 9; PSQ = tsq;
  }
  if (cassock) { /* koloratka, rząd guzików, pas, krzyż */
    pen(p->topc, L_CLOTH, B_SPINE); band(0, -0.003f, 0.7380f, 0.7640f, 0.0350f, 0.0355f, 2, 16);
    pen(0xFFF4F2EC, L_CLOTH, B_SPINE); rb(-0.0110f, 0.7430f, 0.0290f, 0.0110f, 0.7620f, 0.0345f, 0.002f);
    pen(0xFF3A3640, L_LEATHER, B_SPINE); for (int k = 0; k < 7; k++) btn(0, 0.5650f + k * 0.0240f, 0.0045f);
    pen(shade(p->topc, 1.5f), L_CLOTH, B_SPINE); band(0, 0, 0.5220f, 0.5500f, sw * 0.872f + 0.0050f, dz * 0.970f + 0.0050f, 2.6f, 20);
    pen(0xFFE0C070, L_BRASS, B_SPINE); { float z = mb_loft_z(TR, 9, tsq, 0, 0.655f, 0) + 0.004f; rb(-0.0028f, 0.6300f, z, 0.0028f, 0.6700f, z + 0.003f, 0.0005f); rb(-0.0120f, 0.6530f, z, 0.0120f, 0.6585f, z + 0.003f, 0.0005f); }
    for (int s = -1; s <= 1; s += 2) strip(0, 0.6700f, s * 0.0300f, 0.7440f, 0.0008f, 0.0030f, 0);
  }
  if (dress || (apron && female)) {
    pen_skin(p->skin, B_SPINE);
    if (sleeveless) { patch(-0.0300f, 0.6900f, 0.0300f, 0.6900f, 0.0520f, 0.7520f, -0.0520f, 0.7520f, 0.0018f, 0); patch(-0.0200f, 0.6700f, 0.0200f, 0.6700f, 0.0520f, 0.7520f, -0.0520f, 0.7520f, 0.0018f, 1); }
    else if (!one_of(p, " mama helena ")) patch(-0.0050f, 0.7010f, 0.0050f, 0.7010f, 0.0340f, 0.7530f, -0.0340f, 0.7530f, 0.0016f, 0);
    if (dress) { /* pasek z klamerką, kołnierzyk */
      pen(p->top2, L_CLOTH, B_SPINE); band(0, 0, 0.5240f, 0.5410f, sw * 0.712f + 0.0045f, dz * 0.845f + 0.0045f, tsq, 20);
      if (!LO) { pen(0xFFE0BC60, L_BRASS, B_SPINE); float z = dz * 0.845f + 0.0045f; rb(-0.0090f, 0.5230f, z - 0.002f, 0.0090f, 0.5420f, z + 0.0025f, 0.002f); }
      if (!sleeveless) for (int s = -1; s <= 1; s += 2) { pen(one_of(p, " mama helena pani pani2 ") ? 0xFFF2EEE6 : trimc(p->topc), L_CLOTH, B_SPINE); patch(s * 0.0030f, one_of(p, " mama helena ") ? 0.7260f : 0.7000f, s * 0.0400f, 0.7170f, s * 0.0460f, 0.7440f, s * 0.0240f, 0.7520f, 0.0042f, 0); }
      if (one_of(p, " mama helena ") && !LO) { pen(0xFF8A1E2A, L_STAINED, B_SPINE); ball(0, 0.7330f, mb_loft_z(TR, 9, tsq, 0, 0.733f, 0) + 0.005f, 0.0060f, 0.0075f, 0.0030f, 10); }
      if (one_of(p, " flapper ")) { pen(shade(p->topc, 1.2f), L_BRASS, B_PELVIS); band(0, -0.002f, 0.4600f, 0.4700f, sw * 0.93f + 0.004f, dz * 1.17f + 0.004f, 2.15f, 22); }
    }
    if (one_of(p, " lucia dolores pani flapper pani2 ") && !LO) { /* perły */
      int lng = one_of(p, " flapper "); float dep = lng ? 0.0750f : 0.0230f;
      pen(0xFFF6F0E4, L_CHROME, B_SPINE);
      int np = lng ? 13 : 7;
      for (int k = -np; k <= np; k++) { float q = (float)k / np, x = 0.0340f * q * (lng ? 0.95f : 1), y = 0.7460f - dep * (1 - q * q); ball(x, y, mb_loft_z(TR, 9, tsq, x, y, 0) + 0.0030f, 0.0032f, 0.0032f, 0.0032f, 6); }
    }
  }
  if (bare) { /* klatka i brzuch: relief na skórze */
    pen_skin(p->skin, B_SPINE);
    mb_surf(B_, LO ? 6 : 18, LO ? 6 : 18, chest_f, NULL, 0, 0, 0, 0, 0);
    if (!LO) { pen_skin(shade(p->skin, 0.66f), B_SPINE); for (int s = -1; s <= 1; s += 2) ball(s * 0.0560f, 0.6700f, mb_loft_z(TR, 9, tsq, 0.056f, 0.670f, 0) + 0.0070f, 0.0045f, 0.0045f, 0.0012f, 8); }
  }

  /* --- ręce */
  float ak = female ? 0.80f : p->build == 2 ? 1.14f : 1, sk = jacket ? 1.06f : 1;
  int skinUp = bare || sleeveless, skinFore = skinUp || rolled || (female && !one_of(p, " mama helena "));
  for (int s = -1; s <= 1; s += 2) {
    float ax = s * ax0;
    int up = s > 0 ? B_ARM_L : B_ARM_R, fo = s > 0 ? B_FORE_L : B_FORE_R;
    if (skinUp) pen_skin(p->skin, up); else if (jacket || cassock) pen_cloth(sleeve, up); else pen(sleeve, L_CLOTH, up);
    float e = ak * sk, puffy = female && !skinUp && skinFore ? 1.16f : 1;
    MbRing U[] = {{0.5080f, ax, 0, 0.0235f * e, 0.0245f * e}, {0.5600f, ax, 0, 0.0270f * e, 0.0290f * e}, {0.6400f, ax, 0, 0.0300f * e, 0.0330f * e}, {0.6850f, ax, 0, 0.0312f * e * puffy, 0.0345f * e * puffy},
                  {0.7060f, ax - s * 0.0030f, 0, 0.0285f * e * puffy, 0.0320f * e * puffy}, {0.7220f, ax - s * 0.0110f, -0.001f, 0.0210f * e, 0.0240f * e}, {0.7300f, ax - s * 0.0190f, -0.002f, 0.0090f, 0.0110f}};
    loft(U, 7, 14, 2.1f, 3);
    if (one_of(p, " barman feliks kelner sedzia ") && !LO) { pen(0xFF1A1618, L_CLOTH, up); band(ax, 0, 0.5980f, 0.6080f, 0.0296f * e, 0.0320f * e, 2.1f, 14); } /* podwiązki na rękawach */
    /* przedramię */
    if (skinFore) pen_skin(p->skin, fo); else if (jacket || cassock) pen_cloth(sleeve, fo); else pen(sleeve, L_CLOTH, fo);
    float f = skinFore ? ak * 0.88f : e;
    MbRing F[] = {{skinFore ? 0.3560f : 0.3740f, ax, 0, (skinFore ? 0.0150f : 0.0222f) * f, (skinFore ? 0.0185f : 0.0235f) * f}, {0.4100f, ax, 0, (skinFore ? 0.0190f : 0.0230f) * f, (skinFore ? 0.0215f : 0.0245f) * f}, {0.4700f, ax, 0, 0.0250f * f, 0.0270f * f}, {0.5150f, ax, 0, 0.0246f * f, 0.0258f * f}, {0.5400f, ax, 0, 0.0200f * f, 0.0215f * f}};
    loft(F, 5, 12, 2.1f, 3);
    if (rolled && !skinUp) { pen(sleeve, L_CLOTH, fo); band(ax, 0, 0.4800f, 0.4980f, 0.0275f * e, 0.0292f * e, 2.1f, 12); MbRing R2[] = {{0.4980f, ax, 0, 0.0255f * e, 0.0270f * e}, {0.5400f, ax, 0, 0.0235f * e, 0.0245f * e}}; loft(R2, 2, 12, 2.1f, 2); }
    else if (female && skinFore && !skinUp) { pen(one_of(p, " pani pani2 ") ? 0xFFF2EEE6 : trimc(sleeve), L_CLOTH, up); band(ax, 0, 0.5140f, 0.5300f, 0.0262f * e, 0.0272f * e, 2.1f, 12); }
    if (!skinFore) { /* mankiet i spinka */
      uint32_t cc = jacket && !uni ? shirtc : cassock ? 0xFFF4F2EC : uni ? trimc(sleeve) : shade(sleeve, 0.94f);
      pen(cc, L_CLOTH, fo); band(ax, 0, vest ? 0.3640f : 0.3630f, vest ? 0.3820f : 0.3760f, (vest ? 0.0232f : 0.0200f) * e, (vest ? 0.0244f : 0.0212f) * e, 2.1f, 14);
      if (jacket && !LO) { pen(uni ? 0xFFE0BC60 : 0xFF16120E, uni ? L_BRASS : L_LEATHER, fo); for (int k = 0; k < 3; k++) ball(ax + s * 0.0212f * e, 0.3830f + k * 0.0100f, -0.010f, 0.0024f, 0.0032f, 0.0032f, 6); }
    }
    if (bare) { /* rękawice */
      pen(0xFF9A1E1E, L_LEATHER, fo); ball(ax, 0.3300f, 0.004f, 0.0330f, 0.0420f, 0.0370f, 16); ball(ax - s * 0.018f, 0.3400f, 0.030f, 0.0130f, 0.0220f, 0.0140f, 10); band(ax, 0, 0.3640f, 0.3960f, 0.0235f, 0.0255f, 2, 12);
    } else build_hand(p, ax, s, fo, female ? 0.82f : p->build == 2 ? 1.12f : 1);
    if (sleeveless && !LO) { pen(0xFFE8C860, L_BRASS, fo); band(ax, 0, 0.3760f, 0.3800f, 0.0152f, 0.0180f, 2, 12); band(ax, 0, 0.3840f, 0.3870f, 0.0156f, 0.0184f, 2, 12); }
    if (s > 0 && one_of(p, " vincenzo don fabrizio russo agent pan elegant ") && !LO) { pen(0xFFE8C860, L_BRASS, fo); ball(ax - s * 0.0f, 0.3200f - 0.004f, 0.0132f - 0.0088f * 2, 0.0060f, 0.0018f, 0.0058f, 8); } /* sygnet */
  }

  build_head(p, female, p->hat == HAT_NONE);
  build_hat(p);

  if (one_of(p, " fabrizio kane elegant ")) { /* laska ze srebrną gałką */
    float cx = -ax0;
    pen(0xFF1A1210, L_WOOD, B_FORE_R); mb_cyl(B_, v3(cx, 0.0f, 0.030f), 0.0055f, 0.0075f, 0.3300f, sg(8), 3);
    pen(0xFFE4E6EC, L_CHROME, B_FORE_R); ball(cx, 0.3380f, 0.030f, 0.0150f, 0.0150f, 0.0150f, 10);
  }
  if (lo) { HT[t].low = gm_upload(&m); mb_free(&m); return; }
  HT[t].body = gm_upload(&m);
  mb_free(&m);
  HT[t].face = face_for(p);
  HT[t].scale = p->child ? 0.75f : 1.0f;
  /* broń w prawej dłoni (w spoczynku skierowana w dół, wzdłuż przedramienia) */
  float hx = -ax0;
  for (int w = 1; w < 4; w++) {
    MB g;
    mb_init(&g);
    B_ = &g;
    mb_paint(0xFF1E2024, L_METAL); P_.bone = B_FORE_R;
    if (w == 1) {
      rb(hx - 0.012f, 0.3f, 0.0f, hx + 0.012f, 0.33f, 0.04f, 0.004f);
      rb(hx - 0.01f, 0.2f, 0.022f, hx + 0.01f, 0.33f, 0.045f, 0.004f);
    } else {
      float len = w == 2 ? 0.34f : 0.28f;
      mb_paint(0xFF4A2E1A, L_WOOD); P_.bone = B_FORE_R;
      rb(hx - 0.014f, 0.3f, -0.07f, hx + 0.014f, 0.36f, 0.03f, 0.006f);
      mb_paint(0xFF1E2024, L_METAL); P_.bone = B_FORE_R;
      rb(hx - 0.016f, 0.33f - len, 0.02f, hx + 0.016f, 0.34f, 0.05f, 0.005f);
      mb_cyl(B_, v3(hx, 0.33f - len - 0.02f, 0.035f), 0.009f, 0.009f, len * 0.6f, 6, 0);
      if (w == 3) { mb_cyl_x(B_, v3(hx, 0.24f, 0.07f), 0.045f, 0.035f, 12, 3); }
      else { mb_paint(0xFF4A2E1A, L_WOOD); P_.bone = B_FORE_R; rb(hx - 0.015f, 0.12f, 0.0f, hx + 0.015f, 0.2f, 0.03f, 0.006f); }
    }
    HT[t].guns[w] = gm_upload(&g);
    mb_free(&g);
  }
}

void humans_build(void) {
  PIV[B_ROOT] = v3(0, 0, 0);
  PIV[B_PELVIS] = v3(0, 0.48f, 0);
  PIV[B_SPINE] = v3(0, 0.52f, 0);
  PIV[B_HEAD] = v3(0, 0.75f, 0);
  PIV[B_ARM_L] = v3(0.12f, 0.725f, 0);
  PIV[B_FORE_L] = v3(0.13f, 0.53f, 0);
  PIV[B_ARM_R] = v3(-0.12f, 0.725f, 0);
  PIV[B_FORE_R] = v3(-0.13f, 0.53f, 0);
  PIV[B_LEG_L] = v3(0.055f, 0.47f, 0);
  PIV[B_SHIN_L] = v3(0.055f, 0.265f, 0);
  PIV[B_LEG_R] = v3(-0.055f, 0.47f, 0);
  PIV[B_SHIN_R] = v3(-0.055f, 0.265f, 0);
  PIV[B_GUN] = v3(-0.13f, 0.53f, 0);
  PIV[B_HAIR] = v3(0, 0.86f, -0.05f);
  PIV[B_SKIRT_L] = v3(0.045f, 0.47f, 0);
  PIV[B_SKIRT_R] = v3(-0.045f, 0.47f, 0);
  for (int t = 0; t < NCP; t++) { build_type(t, 0); build_type(t, 1); }
  mb_paint(0xFFFFFFFF, L_WHITE);
}

/* ---------------------------------------------------------------- animacja */
typedef struct { float rx[NBONES], ry[NBONES], rz[NBONES]; float lift, lean, fall; } Rot;

static void pose_rot(const HumanPose *p, Rot *r) {
  memset(r, 0, sizeof *r);
  float t = p->t;
  float armOut = 0.08f;
  r->rz[B_ARM_L] = armOut; r->rz[B_ARM_R] = -armOut;
  r->rx[B_SPINE] = 0.03f * sinf(t * 1.7f);
  switch (p->anim) {
    case AN_WALK: case AN_RUN: {
      /* cykl chodu: kolano zgina się przy przenoszeniu nogi, biodra i barki skręcają się
       * przeciwnie, ciało faluje dwa razy na cykl (najwyżej przy wyprostowanej nodze) */
      float run = p->anim == AN_RUN;
      float sp = run ? 9.2f : 5.8f, amp = run ? 0.78f : 0.48f;
      float ph = t * sp, s = sinf(ph), c = cosf(ph);
      r->rx[B_LEG_L] = -s * amp; r->rx[B_LEG_R] = s * amp;
      float knee = run ? 1.45f : 0.95f;
      r->rx[B_SHIN_L] = fmaxf(0, c) * knee * amp + 0.06f + fmaxf(0, -s) * 0.12f;
      r->rx[B_SHIN_R] = fmaxf(0, -c) * knee * amp + 0.06f + fmaxf(0, s) * 0.12f;
      r->rx[B_ARM_L] = s * amp * 0.75f; r->rx[B_ARM_R] = -s * amp * 0.75f;
      r->rx[B_FORE_L] = -0.18f - fmaxf(0, s) * 0.3f - run * 0.85f;
      r->rx[B_FORE_R] = -0.18f - fmaxf(0, -s) * 0.3f - run * 0.85f;
      r->rz[B_ARM_L] = 0.06f + run * 0.1f; r->rz[B_ARM_R] = -0.06f - run * 0.1f;
      r->lift = (0.5f + 0.5f * cosf(2 * ph)) * (run ? 0.03f : 0.014f) - (run ? 0.012f : 0.004f);
      r->ry[B_PELVIS] = s * (run ? 0.12f : 0.09f);
      r->rz[B_PELVIS] = c * (run ? 0.03f : 0.04f);
      r->ry[B_SPINE] = -s * (run ? 0.26f : 0.18f);
      r->rx[B_SPINE] = run ? 0.2f : 0.05f;
      r->ry[B_HEAD] = s * 0.08f;
      r->rx[B_HEAD] = run ? -0.12f : -0.02f;
      r->rx[B_HAIR] = -0.04f * fabsf(s) * (1 + run);
      break;
    }
    case AN_IDLE: {
      /* oddech, przenoszenie ciężaru, rozglądanie się */
      float w = sinf(t * 0.45f);
      r->rz[B_PELVIS] = w * 0.025f;
      r->rz[B_SPINE] = -w * 0.02f;
      r->rx[B_LEG_L] = w > 0 ? -0.03f : 0.02f; r->rx[B_SHIN_L] = w > 0 ? 0.08f : 0.0f;
      r->ry[B_HEAD] = sinf(t * 0.31f) * 0.22f * (0.5f + 0.5f * sinf(t * 0.13f));
      r->rx[B_HEAD] = sinf(t * 0.23f) * 0.05f;
      r->rx[B_FORE_L] = -0.12f + sinf(t * 0.7f) * 0.03f; r->rx[B_FORE_R] = -0.12f;
      break;
    }
    case AN_AIM: case AN_SHOOT: {
      float kick = p->anim == AN_SHOOT ? 0.18f : 0;
      float ap = p->aimPitch;
      if (p->weapon <= 1) {
        r->rx[B_ARM_R] = -1.5f - ap - kick; r->rz[B_ARM_R] = 0.15f;
        r->rx[B_ARM_L] = -1.3f - ap; r->rz[B_ARM_L] = -0.45f; r->rx[B_FORE_L] = -0.25f;
        if (p->weapon == 0) { r->rx[B_FORE_R] = -1.2f; r->rx[B_FORE_L] = -1.2f; r->rx[B_ARM_R] = -0.6f; r->rx[B_ARM_L] = -0.7f; r->rz[B_ARM_L] = 0.1f; }
      } else {
        r->rx[B_ARM_R] = -1.15f - ap * 0.8f - kick * 0.5f; r->rz[B_ARM_R] = 0.25f; r->rx[B_FORE_R] = -0.45f;
        r->rx[B_ARM_L] = -1.35f - ap; r->rz[B_ARM_L] = -0.55f; r->rx[B_FORE_L] = -0.4f;
        r->ry[B_SPINE] = 0.2f;
      }
      r->rx[B_HEAD] = -ap * 0.5f;
      r->rx[B_SPINE] += kick * -0.2f;
      r->rx[B_LEG_L] = -0.12f; r->rx[B_LEG_R] = 0.1f; r->rx[B_SHIN_L] = 0.15f;
      break;
    }
    case AN_TALK: {
      r->rx[B_FORE_R] = -0.9f + sinf(t * 3.1f) * 0.35f; r->rx[B_ARM_R] = -0.2f + sinf(t * 2.3f) * 0.12f;
      r->rx[B_FORE_L] = -0.5f + sinf(t * 2.6f + 1) * 0.25f;
      r->rx[B_HEAD] = sinf(t * 2.0f) * 0.06f; r->ry[B_HEAD] = sinf(t * 1.3f) * 0.12f;
      break;
    }
    case AN_SIT: {
      r->rx[B_LEG_L] = r->rx[B_LEG_R] = -1.5f;
      r->rx[B_SHIN_L] = r->rx[B_SHIN_R] = 1.5f;
      r->lift = -0.215f;
      r->rx[B_ARM_L] = r->rx[B_ARM_R] = -0.35f;
      r->rx[B_FORE_L] = r->rx[B_FORE_R] = -0.9f;
      r->rx[B_HEAD] = sinf(t * 0.7f) * 0.05f;
      break;
    }
    case AN_DANCE: {
      float s = sinf(t * 7.0f);
      r->rz[B_PELVIS] = s * 0.12f;
      r->rx[B_LEG_L] = -fmaxf(0, s) * 0.6f; r->rx[B_SHIN_L] = fmaxf(0, s) * 0.9f;
      r->rx[B_LEG_R] = -fmaxf(0, -s) * 0.6f; r->rx[B_SHIN_R] = fmaxf(0, -s) * 0.9f;
      float c = cosf(t * 3.5f);
      r->rx[B_ARM_L] = -0.5f + c * 0.35f; r->rx[B_ARM_R] = -0.5f - c * 0.35f;
      r->rz[B_ARM_L] = 0.25f; r->rz[B_ARM_R] = -0.25f;
      r->rx[B_FORE_L] = -1.3f; r->rx[B_FORE_R] = -1.3f;
      r->ry[B_SPINE] = c * 0.25f;
      r->rx[B_HEAD] = s * 0.06f;
      r->lift = fabsf(s) * 0.02f;
      break;
    }
    case AN_PLAY: {
      r->rx[B_ARM_L] = -0.9f; r->rx[B_ARM_R] = -0.9f;
      r->rx[B_FORE_L] = -0.6f + sinf(t * 8) * 0.08f; r->rx[B_FORE_R] = -0.6f + sinf(t * 8 + 2) * 0.08f;
      r->rz[B_ARM_L] = -0.3f; r->rz[B_ARM_R] = 0.3f;
      r->rx[B_HEAD] = 0.15f + sinf(t * 4) * 0.05f;
      break;
    }
    case AN_HIT: {
      r->rx[B_SPINE] = -0.35f; r->rx[B_HEAD] = -0.3f;
      r->rx[B_ARM_L] = -0.6f; r->rx[B_ARM_R] = -0.4f;
      break;
    }
    case AN_DEAD: {
      float d = p->deadT < 0 ? 0 : p->deadT > 1 ? 1 : p->deadT;
      float e = 1 - (1 - d) * (1 - d);
      r->fall = e;
      r->rx[B_SHIN_L] = 0.5f * e; r->rx[B_LEG_L] = -0.3f * e;
      r->rz[B_ARM_L] = 1.2f * e; r->rz[B_ARM_R] = -1.0f * e;
      r->rx[B_HEAD] = -0.4f * e; r->ry[B_HEAD] = 0.6f * e;
      break;
    }
    default: break;
  }
  if (p->hitT > 0 && p->anim != AN_DEAD) { r->rx[B_SPINE] -= p->hitT * 0.4f; r->rx[B_HEAD] -= p->hitT * 0.3f; }
  /* włosy: bezwładność podana przez wywołującego (sprężyna), plus ruch głowy */
  r->rx[B_HAIR] += p->hairX - r->rx[B_HEAD] * 0.5f;
  r->rz[B_HAIR] += p->hairZ;
  /* spódnica i poły idą za udami, ale spokojniej; na siedząco leżą na kolanach */
  float sf = p->anim == AN_SIT ? 0.96f : 0.72f;
  r->rx[B_SKIRT_L] = r->rx[B_LEG_L] * sf; r->rx[B_SKIRT_R] = r->rx[B_LEG_R] * sf;
}

void human_hair_step(HairState *h, float speed, float turn, float dt) {
  if (dt <= 0 || dt > 0.1f) dt = 1.0f / 60;
  /* przy szybkim ruchu włosy odchylają się do tyłu, przy skręcie na bok; sprężyna z tłumieniem daje bujanie */
  float tx = -fminf(speed, 4.0f) * 0.12f, tz = fmaxf(-0.6f, fminf(0.6f, -turn * 0.12f));
  const float k = 70.0f, damp = 7.0f;
  h->vx += ((tx - h->ax) * k - h->vx * damp) * dt;
  h->vz += ((tz - h->az) * k - h->vz * damp) * dt;
  h->ax += h->vx * dt;
  h->az += h->vz * dt;
}

static void compute_bones(const HumanPose *p, M4 *out) {
  Rot r;
  pose_rot(p, &r);
  M4 local[NBONES];
  for (int b = 0; b < NBONES; b++) {
    V3 pv = PIV[b];
    M4 R = m4_mul(m4_roty(r.ry[b]), m4_mul(m4_rotx(r.rx[b]), m4_rotz(r.rz[b])));
    local[b] = m4_mul(m4_translate(pv.x, pv.y, pv.z), m4_mul(R, m4_translate(-pv.x, -pv.y, -pv.z)));
  }
  /* korzeń: podskok i upadek na plecy (obrót wokół stóp) */
  M4 root = m4_translate(0, r.lift, 0);
  if (r.fall > 0) root = m4_mul(m4_translate(0, 0.04f * r.fall, -0.05f * r.fall), m4_rotx(-1.5f * r.fall));
  local[B_ROOT] = root;
  for (int b = 0; b < NBONES; b++) {
    if (b > B_SKIRT_R) { out[b] = m4_identity(); continue; }
    out[b] = PARENT[b] < 0 ? local[b] : m4_mul(out[PARENT[b]], local[b]);
  }
}

static int portraitPass;
void human_draw(int type, float x, float y, float z, float yaw, const HumanPose *pose, uint32_t tint) {
  if (type < 0 || type >= NCP) return;
  M4 bones[NBONES];
  compute_bones(pose, bones);
  float s = HT[type].scale;
  M4 model = m4_mul(m4_translate(x, y, z), m4_mul(m4_roty(yaw), m4_scale(s, s, s)));
  float dx = x - g_camPos.x, dy = y + 0.5f - g_camPos.y, dz = z - g_camPos.z;
  int far_ = !portraitPass && (r_shadow_active() || dx * dx + dy * dy + dz * dz > 11.0f * 11.0f);
  r_draw_bones(far_ ? &HT[type].low : &HT[type].body, &model, bones, NBONES, tint);
  if (pose->weapon > 0 && pose->weapon < 4 && (pose->anim == AN_AIM || pose->anim == AN_SHOOT || pose->anim == AN_WALK || pose->anim == AN_RUN || pose->anim == AN_IDLE))
    r_draw_bones(&HT[type].guns[pose->weapon], &model, bones, NBONES, tint);
}

/* ---------------------------------------------------------------- portrety */
void humans_portraits_build(void) {
  portraitPass = 1;
  for (int t = 0; t < NCP; t++) {
    RTarget rt = rt_create(256, 256);
    HumanPose p;
    memset(&p, 0, sizeof p);
    p.anim = AN_IDLE;
    r_portrait_begin(&rt, v3(0.07f, 0.86f, 0.5f), v3(0, 0.825f, 0), 26.0f);
    human_draw(t, 0, 0, 0, 0.18f, &p, 0);
    r_portrait_end();
    HT[t].portrait = rt.tex;
  }
  portraitPass = 0;
}
unsigned human_portrait(int type) { return type >= 0 && type < NCP ? HT[type].portrait : 0; }
