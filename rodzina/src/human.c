/* Postacie 3D: anatomiczne siatki z pliku (głowy, stroje z lat 30., fryzury, kapelusze), 24 kości z miękkim skinningiem,
 * animacje proceduralne (chód wg krzywych biomechanicznych, mruganie, mowa), portrety renderowane do tekstur. */
#include "assets.h"
#include "ruch.h"
#include "kx_pak.h"
#include "kx_img.h"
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
  uint32_t tint; int cloth, group; /* przechodnie składani w grze: odcień skóry (mnożnik), wzór tkaniny 1..5, grupa ruchu */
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
  {"gliniarz2",SK, C(0x3a,0x30,0x2a), HAT_POLICE, C(0x1c,0x24,0x4a), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x26,0x32,0x66), C(0x1a,0x24,0x4c), 0, C(0xb8,0xb8,0xc0), C(0x1a,0x24,0x4c), BLK, 0,0,1,0,0},
  {"gliniarz3",SK, C(0x2a,0x1c,0x14), HAT_POLICE, C(0x1c,0x24,0x4a), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x26,0x32,0x66), C(0x1a,0x24,0x4c), 0, C(0xb8,0xb8,0xc0), C(0x1a,0x24,0x4c), BLK, 0,0,1,0,0},
  {"gliniarz4",SK, C(0x8a,0x5a,0x30), HAT_POLICE, C(0x1c,0x24,0x4a), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x26,0x32,0x66), C(0x1a,0x24,0x4c), 0, C(0xb8,0xb8,0xc0), C(0x1a,0x24,0x4c), BLK, 0,0,1,0,0},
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
  {"mickey",  SK, C(0xb8,0x62,0x30), HAT_CAP,    C(0x4a,0x52,0x46), C(0x2e,0x34,0x2c), TOP_SHIRT, C(0x9a,0x92,0x84), C(0x74,0x6c,0x60), 0, 0, C(0x3a,0x38,0x3c), BLK, 0,0,1,0,0},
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
#define NVAR 68              /* tylu różnych przechodniów naraz w pamięci karty */
#define NTYPES (NCP + NVAR)
static CharParam VP[NVAR];
static const CharParam *cparam(int t) { return t < NCP ? &CP[t] : &VP[t - NCP]; }

/* ---------------------------------------------------------------- modele z assets/people/ludzie.bin
 * Plik tworzy tools/people/people.py z anatomicznej siatki MakeHuman (CC0): głowa każdej postaci osobno, stroje wspólne dla
 * tej samej budowy ciała. Wierzchołek niesie numer SLOTU (skóra, marynarka, krawat...), a barwy daje tabela CP.
 * Zapis: u32 rozmiar, potem zlib: "LUD1", u32 nH, nStroje, nPostacie; kolumny różnicowe (u16 najpierw młodsze bajty). */
#define PQ (1.0f / 24000.0f)
typedef struct { int nv; int16_t *pos, *uv; int8_t *nrm; uint8_t *slot, *fab, *sh, *b1, *b2, *w2, *ed; uint16_t *ix[3]; int ni[3]; } Part;
typedef struct { char key[49]; V3 piv[NBONES]; Part p; } Outfit;
typedef struct { char key[9]; V3 piv[NBONES], c; Part p; } Grip;
typedef struct { GMesh lod[3]; GMesh guns[4][2], fist[2], bare[2]; V3 piv[NBONES]; int outfit, face, grip, cane; float scale, blink; unsigned portrait; Part acc; int16_t *hpos; int8_t *hnrm; uint8_t *hsh; } HType;
static HType HT[sizeof(CP) / sizeof(CP[0]) + NVAR];
/* głowy mieszkańców (x_<budowa>_<nr><rasa><wiek><kapelusz>): nie są postaciami, tylko materiałem dla human_variant */
#define NXH 128
typedef struct { HType b; char body[3], race, hat, girl, home; int nr, age; } XHead; /* home: wersja bez kapelusza, do mieszkań */
static XHead XH[NXH];
static int nXH;
static Outfit *OUTF;
static Grip GRIP[8];
static int nOutf, nGrip, nHV;
static float *HUV;
static uint8_t *HB1, *HB2, *HW2;
static uint16_t *HIX[3];
static int HNI[3];

static const uint8_t *rd, *rdEnd;
static uint32_t rd32(void) { uint32_t v = rd[0] | rd[1] << 8 | rd[2] << 16 | (uint32_t)rd[3] << 24; rd += 4; return v; }
static void rdV3(V3 *v, int n) { memcpy(v, rd, sizeof(V3) * (size_t)n); rd += sizeof(V3) * (size_t)n; }
static void *rd16(int n, int cols) { /* kolumny obok siebie, wynik przepleciony */
  uint16_t *o = (uint16_t *)malloc(2 * (size_t)(n * cols + 1));
  for (int c = 0; c < cols; c++) { uint16_t a = 0; for (int i = 0; i < n; i++) { int k = c * n + i; a = (uint16_t)(a + (rd[k] | rd[k + n * cols] << 8)); o[i * cols + c] = a; } }
  rd += 2 * (size_t)n * cols;
  return o;
}
static void *rd8(int n, int cols) {
  uint8_t *o = (uint8_t *)malloc((size_t)(n * cols + 1));
  for (int c = 0; c < cols; c++) { uint8_t a = 0; for (int i = 0; i < n; i++) { a = (uint8_t)(a + rd[c * n + i]); o[i * cols + c] = a; } }
  rd += (size_t)n * cols;
  return o;
}
static void rd_part(Part *p) {
  int n = p->nv = (int)rd32();
  p->pos = (int16_t *)rd16(n, 3); p->nrm = (int8_t *)rd8(n, 3); p->uv = (int16_t *)rd16(n, 2);
  p->slot = (uint8_t *)rd8(n, 1); p->fab = (uint8_t *)rd8(n, 1); p->sh = (uint8_t *)rd8(n, 1);
  p->b1 = (uint8_t *)rd8(n, 1); p->b2 = (uint8_t *)rd8(n, 1); p->w2 = (uint8_t *)rd8(n, 1); p->ed = (uint8_t *)rd8(n, 1);
  for (int k = 0; k < 3; k++) { p->ni[k] = (int)rd32(); p->ix[k] = (uint16_t *)rd16(p->ni[k], 1); }
}

int human_count(void) { return NCP; }
const char *human_name(int i) { return i >= 0 && i < NCP ? CP[i].name : ""; }
int human_find(const char *name) {
  for (int i = 0; i < NCP; i++) if (!strcmp(CP[i].name, name)) return i;
  return -1;
}
static float lum(uint32_t c) { return (((c >> 16) & 255) * 0.3f + ((c >> 8) & 255) * 0.59f + (c & 255) * 0.11f) / 255.0f; }
static uint32_t shade(uint32_t c, float k) {
  int v[3] = {(int)(((c >> 16) & 255) * k), (int)(((c >> 8) & 255) * k), (int)((c & 255) * k)};
  for (int i = 0; i < 3; i++) if (v[i] > 255) v[i] = 255;
  return 0xFF000000u | ((uint32_t)v[0] << 16) | ((uint32_t)v[1] << 8) | (uint32_t)v[2];
}
static int one_of(const CharParam *p, const char *list) { /* " a b c " */
  char k[40];
  snprintf(k, sizeof k, " %s ", p->name);
  return strstr(list, k) != NULL;
}

/* paleta postaci: barwa, warstwa tekstury i zagęszczenie uv na slot */
enum { SL_SKIN, SL_HAIR, SL_TOP, SL_TOP2, SL_TIE, SL_SHIRT, SL_PANTS, SL_SHOES, SL_BLACK, SL_METAL, SL_EYE, SL_TEETH, SL_WHITE, SL_HAT, SL_BAND, SL_EMBER, SL_WOOD, SL_RED, SL_N };
enum { FB_SKIN, FB_MAIN, FB_PLAIN, FB_LEATHER, FB_METAL, FB_HAIR, FB_EYE, FB_FACE, FB_FINE };
typedef struct { uint32_t col[SL_N]; uint32_t skin; float hairTone; int cloth; float clothUv, clothK; } Pal;
/* barwniki sprzed wojny: wełna i filc są przygaszone, jaskrawe kolory z palety schodzą w stronę szarości */
static uint32_t dye(uint32_t c, float k) {
  float r = (float)((c >> 16) & 255), g = (float)((c >> 8) & 255), b = (float)(c & 255), l = r * 0.35f + g * 0.45f + b * 0.20f;
  return 0xFF000000u | (uint32_t)(r + (l - r) * k) << 16 | (uint32_t)(g + (l - g) * k) << 8 | (uint32_t)(b + (l - b) * k);
}

static void palette(const CharParam *p, Pal *o) {
  int vest = p->top == TOP_VEST, shirt = p->top == TOP_SHIRT, female = p->top == TOP_DRESS || (p->top == TOP_APRON && p->longhair);
  uint32_t *c = o->col;
  /* odcień skóry mnoży teksturę twarzy (ta ma barwę jasnej cery) */
  o->skin = p->skin == SK2 ? 0xFFB2A08C : p->skin == SK3 ? 0xFFDADACC : p->skin == SK ? 0xFFE6F0F0 : 0xFFE4E6D2;
  if (p->tint) o->skin = p->tint;
  c[SL_SKIN] = o->skin; c[SL_HAIR] = p->hair;
  c[SL_TOP] = vest && lum(p->topc) > 0.62f ? p->top2 : p->topc;
  c[SL_TOP2] = p->top == TOP_SUIT ? shade(p->topc, 0.92f) : p->top == TOP_UNIFORM ? shade(p->topc, 0.8f) : p->top == TOP_CASSOCK ? 0xFF2A2030 : shirt ? 0xFF3A2418 : p->top == TOP_BARE ? 0xFFF0F0F0 : p->top2;
  if (p->top == TOP_APRON && !female) c[SL_TOP] = 0xFFECE8E0;
  if (one_of(p, " mama helena ")) c[SL_TOP2] = 0xFFEDE8DE;
  c[SL_TIE] = p->tie ? p->tie : shirt ? 0xFFA82A2A : p->top == TOP_BARE ? 0xFF8A1A1A : 0xFF141216;
  c[SL_SHIRT] = p->shirt ? p->shirt : 0xFFE8E4DA;
  c[SL_PANTS] = p->pants; c[SL_SHOES] = p->shoes == BLK ? 0xFF1E1816 : p->shoes;
  c[SL_BLACK] = 0xFF17130F; c[SL_METAL] = one_of(p, " gliniarz gliniarz2 gliniarz3 gliniarz4 ") ? 0xFFC8CAD0 : 0xFFDDB65C; c[SL_EYE] = 0xFFFFFFFF; c[SL_TEETH] = 0xFFD8CCB4;
  c[SL_WHITE] = 0xFFF2EFE8; c[SL_HAT] = p->hat == HAT_TOQUE ? 0xFFF2F2F2 : p->hatc; c[SL_BAND] = p->band ? p->band : shade(p->hatc, 0.5f);
  c[SL_EMBER] = 0xFFFF7A30; c[SL_WOOD] = 0xFF4A2C1A; c[SL_RED] = 0xFF8A3A34;
  { static const uint8_t S[] = {SL_TOP, SL_TOP2, SL_PANTS, SL_HAT, SL_BAND, SL_TIE};
    for (int i = 0; i < 6; i++) c[S[i]] = dye(c[S[i]], S[i] == SL_TIE ? 0.14f : 0.36f); }
  int r = (int)((p->hair >> 16) & 255), b = (int)(p->hair & 255);
  float l = lum(p->hair);
  o->hairTone = r - b > 0x28 ? fminf(0.5f, 0.08f + l * 0.75f) : l < 0.25f ? 0.04f : 0.5f + fminf(0.5f, l * 0.55f);
  o->cloth = L_CLOTH; o->clothUv = 3.4f; o->clothK = 1.05f;
  if (female) { o->cloth = L_LINEN; o->clothUv = 8; }
  if (one_of(p, " don mafioso lucky sal nico fabrizio kane ")) { o->cloth = L_PINSTRIPE; o->clothUv = 3; o->clothK = 1.35f; }
  if (one_of(p, " walsh santo pan russo paddy bronek elegant pan3 menel sean ")) { o->cloth = L_HERRINGBONE; o->clothUv = 2.6f; o->clothK = 1.15f; }
  if (one_of(p, " feliks pan2 gino zbir2 agent robotnik ")) { o->cloth = L_TWEED; o->clothUv = 2.6f; o->clothK = 1.15f; }
  if (p->cloth) {
    static const struct { int l; float uv, k; } W[6] = {{0}, {L_CLOTH, 3.4f, 1.05f}, {L_PINSTRIPE, 3, 1.35f}, {L_HERRINGBONE, 2.6f, 1.15f}, {L_TWEED, 2.6f, 1.15f}, {L_LINEN, 8, 1.05f}};
    o->cloth = W[p->cloth].l; o->clothUv = W[p->cloth].uv; o->clothK = W[p->cloth].k;
  }
}

static void put_vert(Vert *v, const Part *p, int i, const Pal *pal) {
  int s = p->slot[i], f = p->fab[i];
  uint32_t c = pal->col[s < SL_N ? s : 0];
  float k = p->sh[i] / 255.0f, uvs = 1;
  int L = L_CLOTH;
  switch (f) {
    case FB_SKIN: L = L_SKIN; break;
    case FB_MAIN: L = s == SL_HAT ? (lum(c) > 0.12f && pal->cloth != L_PINSTRIPE ? pal->cloth : L_CLOTH) : pal->cloth; if (lum(c) > 0.62f) { L = L_LINEN; uvs = 7; k *= 1.05f; break; } uvs = L == L_CLOTH ? 3.4f : pal->clothUv; k *= L == L_CLOTH ? 1.05f : pal->clothK; break;
    case FB_PLAIN: uvs = 3.4f; if (lum(c) > 0.62f) { L = L_LINEN; uvs = 7; } break;
    case FB_FINE: L = L_LINEN; uvs = 9; k *= 1.06f; break;
    case FB_LEATHER: L = L_LEATHER; uvs = 2; if (s == SL_SHOES || s == SL_BLACK) k *= 1.7f; if (s == SL_WHITE) L = L_WHITE; break;
    case FB_METAL: L = L_BRASS; break;
    case FB_HAIR: L = L_HAIR; k *= 1.15f; break;
    case FB_EYE: L = L_EYES; break;
  }
  if (s == SL_TEETH || s == SL_EMBER || s == SL_RED) L = L_WHITE;
  c = shade(c, k);
  for (int a = 0; a < 3; a++) { v->p[a] = p->pos[i * 3 + a] * PQ; v->n[a] = p->nrm[i * 3 + a] / 127.0f; }
  v->uv[0] = p->uv[i * 2] / 4096.0f * uvs; v->uv[1] = p->uv[i * 2 + 1] / 4096.0f * uvs * (f >= FB_HAIR && f <= FB_FACE ? 1 : -1); v->uv[2] = (float)L;
  v->c[0] = (uint8_t)(c >> 16); v->c[1] = (uint8_t)(c >> 8); v->c[2] = (uint8_t)c;
  v->c[3] = s == SL_EMBER ? 200 : f == FB_HAIR ? p->ed[i] : 0; /* włosy: próg rozcinający brzeg na kosmyki */
  v->bone = p->b1[i]; v->bone2 = p->b2[i]; v->w2 = p->w2[i]; v->flags = 0;
}

static void build_type(int t) {
  HType *h = &HT[t];
  const Part *o = &OUTF[h->outfit].p, *a = &h->acc;
  Pal pal;
  palette(cparam(t), &pal);
  int nv = nHV + o->nv + a->nv;
  Vert *v = (Vert *)malloc(sizeof(Vert) * (size_t)nv);
  uint8_t tone = (uint8_t)(pal.hairTone * 255);
  for (int i = 0; i < nHV; i++) {
    Vert *q = &v[i];
    for (int k = 0; k < 3; k++) { q->p[k] = h->hpos[i * 3 + k] * PQ; q->n[k] = h->hnrm[i * 3 + k] / 127.0f; }
    q->uv[0] = HUV[i * 2]; q->uv[1] = HUV[i * 2 + 1]; q->uv[2] = (float)(L_FACE0 + h->face);
    uint32_t c = shade(pal.skin, 0.30f + 0.70f * h->hsh[i] / 255.0f);
    q->c[0] = (uint8_t)(c >> 16); q->c[1] = (uint8_t)(c >> 8); q->c[2] = (uint8_t)c; q->c[3] = tone;
    q->bone = HB1[i]; q->bone2 = HB2[i]; q->w2 = HW2[i]; q->flags = 0;
  }
  for (int i = 0; i < o->nv; i++) put_vert(&v[nHV + i], o, i, &pal);
  for (int i = 0; i < a->nv; i++) put_vert(&v[nHV + o->nv + i], a, i, &pal);
  uint16_t *ix[3];
  int ni[3];
  for (int k = 0; k < 3; k++) {
    ni[k] = HNI[k] + o->ni[k] + a->ni[k];
    uint16_t *q = ix[k] = (uint16_t *)malloc(2 * (size_t)ni[k]);
    memcpy(q, HIX[k], 2 * (size_t)HNI[k]); q += HNI[k];
    for (int i = 0; i < o->ni[k]; i++) *q++ = (uint16_t)(o->ix[k][i] + nHV);
    for (int i = 0; i < a->ni[k]; i++) *q++ = (uint16_t)(a->ix[k][i] + nHV + o->nv);
  }
  gm_upload_lods(h->lod, 3, v, nv, (const uint16_t *const *)ix, ni);
  for (int k = 0; k < 3; k++) free(ix[k]);
  free(v);
}

/* trójkąty części spełniające warunek kości, przekształcone macierzą (broń z dłonią, ręce w widoku z oczu) */
static void part_tris(MB *out, const Part *p, const Pal *pal, int lod, unsigned mask, float minY, int setBone, M4 tf, int mirror) {
  for (int i = 0; i + 2 < p->ni[lod]; i += 3) {
    int a[3], ok = 1;
    for (int k = 0; k < 3; k++) {
      a[k] = p->ix[lod][i + (mirror ? 2 - k : k)];
      int b = p->b1[a[k]];
      if (mask && (!(mask >> b & 1) || p->fab[a[k]] == FB_SKIN)) ok = 0;
      if (p->pos[a[k] * 3 + 1] * PQ > minY) ok = 0; /* wybór po kościach = sam rękaw, bez rozluźnionej dłoni */
    }
    if (!ok) continue;
    Vert *v = mb_push(out, 3);
    for (int k = 0; k < 3; k++) {
      put_vert(&v[k], p, a[k], pal);
      V3 q = v3(v[k].p[0], v[k].p[1], v[k].p[2]), n = v3(v[k].n[0], v[k].n[1], v[k].n[2]);
      if (mirror) { q.x = -q.x; n.x = -n.x; }
      q = m4_point(tf, q); n = v3norm(m4_dir(tf, n));
      v[k].p[0] = q.x; v[k].p[1] = q.y; v[k].p[2] = q.z; v[k].n[0] = n.x; v[k].n[1] = n.y; v[k].n[2] = n.z;
      v[k].bone = v[k].bone2 = (uint8_t)setBone; v[k].w2 = 0;
    }
  }
}
/* dłoń z rękawem postaci w układzie chwytu: środek pięści w (0,0,0), palce ku -z, kciuk ku +y; hand: 1 = lustrzana (lewa), 2 = zwinięta pięść */
void human_hand_mesh(int type, int hand, float scale, MB *out) {
  int left = hand & 1;
  if (type < 0 || type >= NTYPES || !OUTF) return;
  HType *h = &HT[type];
  Grip *g = &GRIP[h->grip];
  if (hand & 2) for (int i = 0; i < 8; i++) if (GRIP[i].key[0] == '#' && !strcmp(GRIP[i].key + 1, g->key)) { g = &GRIP[i]; break; }
  Pal pal;
  palette(cparam(type), &pal);
  /* spoczynek: ramię w dół (-y) -> przód (-z), kciuk z przodu (+z) -> +y, prawa strona postaci (-x) -> prawa kamery */
  M4 flip = m4_mul(m4_scale(scale, scale, scale), m4_mul(m4_mul(m4_rotx(1.5707963f), m4_roty(3.1415927f)), m4_translate(left ? g->c.x : -g->c.x, -g->c.y, -g->c.z)));
  if (!(hand & 4)) part_tris(out, &g->p, &pal, 0, 0, 9, 0, flip, left);
  /* cały rękaw aż pod bark: przy wyprostowanej ręce nie widać uciętego końca */
  part_tris(out, &OUTF[h->outfit].p, &pal, 0, 1u << B_ARM_R | 1u << B_FORE_R | 1u << B_HAND_R, h->piv[B_ARM_R].y - 0.03f, 0, flip, left);
}

float human_elbow_at(int type, float scale) { return (HT[type].piv[B_FORE_R].y - GRIP[HT[type].grip].c.y) * scale; } /* łokieć w siatce rękawa z human_hand_mesh (oś z) */

static void build_gun(int t, int w) {
  HType *h = &HT[t];
  Grip *g = &GRIP[h->grip];
  Pal pal;
  palette(cparam(t), &pal);
  for (int lo = 0; lo < 2; lo++) {
    MB m;
    mb_init(&m);
    /* model broni z widoku z oczu, w prawdziwej skali, w zaciśniętej pięści */
    MB gm;
    mb_init(&gm);
    weapon_model(lo ? w | 16 : w, &gm);
    float k = 0.56f;
    M4 tf = m4_mul(m4_translate(g->c.x, g->c.y, g->c.z), m4_mul(m4_mul(m4_roty(3.1415927f), m4_rotx(-1.5707963f)), m4_scale(k, k, k)));
    mb_append_tf(&m, &gm, tf);
    mb_free(&gm);
    for (int i = 0; i < m.n; i++) m.v[i].bone = m.v[i].bone2 = B_GUN;
    part_tris(&m, &g->p, &pal, lo ? 2 : 0, 0, 9, B_GUN, m4_identity(), 0);
    h->guns[w][lo] = gm_upload(&m);
    mb_free(&m);
  }
}

/* grupa ruchu: z niej losowany jest chód, postawa i gesty */
int human_group(int t) {
  static const char *const G[HG_COUNT] = {"", " zbir zbir2 mafioso ochroniarz triada dokowiec bokser bokser2 marynarz bosman gino sean ", " don kane lucky sal russo silvio walsh kessler ", " feliks fabrizio sedzia mickey bronek ",
    " lucia pani pani2 pani3 dolores flapper zoska ", " helena mama ", " gazeciarz ", "", " doyle gliniarz gliniarz2 gliniarz3 gliniarz4 agent ", " robotnik robotnik2 piekarz kelner barman santo janek paddy ", " menel "};
  if (t >= NCP) return VP[t - NCP].group;
  char k[32]; snprintf(k, sizeof k, " %s ", CP[t].name);
  for (int g = 1; g < HG_COUNT; g++) if (strstr(G[g], k)) return g;
  return CP[t].child ? HG_KID : CP[t].top == TOP_DRESS ? HG_LADY : CP[t].build >= 2 ? HG_FAT : HG_MAN;
}
const V3 *human_pivots(int type, float *scale) { if (scale) *scale = HT[type].scale; return HT[type].piv; }

void humans_build(void) {
  ruch_init();
  int len = 0, raw = 0;
  const unsigned char *d = kx_asset("ludzie.bin", &len);
  if (!d) return;
  uint32_t want = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24;
  unsigned char *b = kx_inflate(d + 4, len - 4, (int)want + 64, &raw);
  if (!b || raw != (int)want || memcmp(b, "LUD1", 4)) { kx_jpg_free(b); return; }
  rd = b + 4; rdEnd = b + raw;
  nHV = (int)rd32(); nOutf = (int)rd32();
  int nc = (int)rd32();
  int16_t *uv = (int16_t *)rd16(nHV, 2);
  HUV = (float *)malloc(sizeof(float) * 2 * (size_t)nHV);
  for (int i = 0; i < nHV * 2; i++) HUV[i] = uv[i] / 16384.0f;
  free(uv);
  HB1 = (uint8_t *)rd8(nHV, 1); HB2 = (uint8_t *)rd8(nHV, 1); HW2 = (uint8_t *)rd8(nHV, 1);
  for (int k = 0; k < 3; k++) { HNI[k] = (int)rd32(); HIX[k] = (uint16_t *)rd16(HNI[k], 1); }
  OUTF = (Outfit *)calloc((size_t)nOutf, sizeof(Outfit));
  for (int i = 0; i < nOutf; i++) { memcpy(OUTF[i].key, rd, 48); rd += 48; rdV3(OUTF[i].piv, NBONES); rd_part(&OUTF[i].p); }
  for (int i = 0; i < nc; i++) {
    char nm[25] = {0};
    memcpy(nm, rd, 24); rd += 24;
    int t = human_find(nm), of = (int)rd32(), face = (int)rd32();
    HType tmp, *h = t >= 0 ? &HT[t] : &tmp;
    memset(&tmp, 0, sizeof tmp);
    if (t < 0 && nm[0] == 'x' && nm[1] == '_' && nXH < NXH) {
      XHead *x = &XH[nXH++];
      const char *q = strchr(nm + 2, '_');
      memcpy(x->body, nm + 2, (size_t)(q - nm - 2) > 2 ? 2 : (size_t)(q - nm - 2));
      x->race = q[3]; x->age = (q[4] - '0') * 10 + q[5] - '0'; x->hat = q[6]; x->girl = q[7] == 'g'; x->home = q[7] == 'h'; x->nr = (q[1] - '0') * 10 + q[2] - '0';
      h = &x->b;
    }
    h->outfit = of; h->face = face;
    rdV3(h->piv, NBONES);
    h->hpos = (int16_t *)rd16(nHV, 3); h->hnrm = (int8_t *)rd8(nHV, 3); h->hsh = (uint8_t *)rd8(nHV, 1);
    rd_part(&h->acc);
    uint32_t hs = 2166136261u;
    for (const char *q = nm; *q; q++) hs = (hs ^ (uint8_t)*q) * 16777619u;
    h->scale = 0.985f + ((hs >> 8) & 255) / 255.0f * 0.035f; /* wzrost: każdy trochę inny */
    if (!strcmp(nm, "vincenzo")) h->scale = 1;
    h->blink = (hs & 1023) / 1023.0f * 7; h->cane = !strcmp(nm, "fabrizio") || !strcmp(nm, "kane") || !strcmp(nm, "elegant");
  }
  nGrip = (int)rd32();
  for (int i = 0; i < nGrip && i < 8; i++) { memcpy(GRIP[i].key, rd, 8); rd += 8; rdV3(GRIP[i].piv, NBONES); rdV3(&GRIP[i].c, 1); rd_part(&GRIP[i].p); }
  if (rd != rdEnd) fprintf(stderr, "ludzie.bin: niezgodny rozmiar\n");
  kx_jpg_free(b);
  for (int t = 0; t < NCP; t++) {
    if (!HT[t].hpos) { fprintf(stderr, "ludzie.bin: brak postaci %s\n", CP[t].name); continue; }
    for (int g = 0; g < nGrip; g++) if (!strncmp(OUTF[HT[t].outfit].key, GRIP[g].key, strlen(GRIP[g].key)) && OUTF[HT[t].outfit].key[strlen(GRIP[g].key)] == '_') HT[t].grip = g;
    build_type(t);
  }
}

/* ---------------------------------------------------------------- przechodnie składani z części
 * głowa mieszkańca + strój tej samej budowy + barwy z epoki; ziarno zawsze daje tę samą osobę */
#define KB(k) (1u << (k))
static const struct { const char *key; int top; unsigned kinds; int cold; } VO[] = { /* cold: 1 tylko na chłód, -1 tylko na ciepło */
  {"m1_suit_", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m1_suit_dblTrue", TOP_SUIT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_THUG), 0}, {"m1_suit_threeTrue", TOP_SUIT, KB(VK_RICH) | KB(VK_CLERK), 0},
  {"m1_coat_", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_CLERK) | KB(VK_THUG), 1}, {"m1_coat_beltedTrue", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_THUG), 1}, {"m1_vest_watchTrue", TOP_VEST, KB(VK_CLERK), -1},
  {"m1_shirt_", TOP_SHIRT, KB(VK_WORKER), 0}, {"m1_vest_sleevesrolled_tiedFalse", TOP_VEST, KB(VK_WORKER) | KB(VK_THUG), 0}, {"m1_shirt_kerchiefTrue", TOP_SHIRT, KB(VK_WORKER), 0},
  {"m1_shirt_overallsTrue_susFalse", TOP_SHIRT, KB(VK_WORKER), 0}, {"m1_shirt_sleeveslong", TOP_SHIRT, KB(VK_WORKER), 0},
  {"m2_suit_", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_THUG), 0}, {"m2_suit_dblTrue", TOP_SUIT, KB(VK_GENT) | KB(VK_RICH), 0}, {"m2_suit_threeTrue", TOP_SUIT, KB(VK_RICH), 0}, {"m2_coat_", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_THUG), 1},
  {"m2_coat_beltedTrue", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK), 1}, {"m2_vest_watchTrue", TOP_VEST, KB(VK_CLERK), -1}, {"m2_vest_sleevesrolled_tiedFalse", TOP_VEST, KB(VK_WORKER) | KB(VK_THUG), 0},
  {"m2_shirt_kerchiefTrue", TOP_SHIRT, KB(VK_WORKER), 0}, {"m2_shirt_overallsTrue_susFalse", TOP_SHIRT, KB(VK_WORKER), 0}, {"m2_peacoat_", TOP_COAT, KB(VK_WORKER), 1},
  {"m0_suit_", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m0_suit_dblTrue", TOP_SUIT, KB(VK_GENT), 0}, {"m0_suit_threeTrue", TOP_SUIT, KB(VK_RICH) | KB(VK_CLERK), 0}, {"m0_coat_", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_RICH), 1},
  {"m0_vest_", TOP_VEST, KB(VK_CLERK), -1}, {"m0_shirt_sleeveslong", TOP_SHIRT, KB(VK_WORKER), 0}, {"m0_coat_shabbyTrue_tiedFalse", TOP_COAT, KB(VK_BUM), 0},
  {"f1_dress_", TOP_DRESS, KB(VK_LADY), -1}, {"f1_dress_beads0.02", TOP_DRESS, KB(VK_LADY) | KB(VK_LADYRICH), -1}, {"f1_dress_sleeveslong", TOP_DRESS, KB(VK_LADY), 0}, {"f1_dress_longTrue_sleeveslong", TOP_DRESS, KB(VK_LADYRICH), 0},
  {"f1_wcoat_", TOP_COAT, KB(VK_LADYRICH) | KB(VK_LADY), 1}, {"f1_wcoat_furFalse", TOP_COAT, KB(VK_LADY), 1},
  {"f2_dress_", TOP_DRESS, KB(VK_MATRON), -1}, {"f2_dress_sleeveslong", TOP_DRESS, KB(VK_MATRON), 0}, {"f2_wcoat_", TOP_COAT, KB(VK_MATRON), 1},
  {"d_shirt_sleeveslong", TOP_SHIRT, KB(VK_BOY), 0}, {"d_coat_shabbyTrue_tiedFalse", TOP_COAT, KB(VK_BOY), 1}, {"d_dress_", TOP_DRESS, KB(VK_GIRL), 0},
};
#define NVO ((int)(sizeof VO / sizeof VO[0]))
static struct { unsigned seed; int kind, cold, ref; unsigned used; } VS[NVAR];
static unsigned vclock;
static unsigned vh(unsigned *h) { *h = *h * 1664525u + 1013904223u; unsigned x = *h; x ^= x >> 16; x *= 0x7feb352du; return x ^ x >> 15; }
static uint32_t vpick(const uint32_t *c, int n, unsigned *h) { /* barwa z palety, lekko przesunięta */
  uint32_t x = c[vh(h) % (unsigned)n];
  float k = 0.86f + (vh(h) & 255) / 255.0f * 0.28f;
  return shade(x, k);
}
#define PICK(a) vpick(a, (int)(sizeof a / sizeof a[0]), &h)
static int head_fits(const XHead *x, int kind) {
  int man = x->body[0] == 'm', kid = x->body[0] == 'd';
  switch (kind) {
    case VK_GENT: return man && x->hat != 'c' && x->age < 75;
    case VK_CLERK: return man && x->hat != 'c' && x->age < 62;
    case VK_RICH: return man && (x->hat == 'f' || x->hat == 'b') && x->age > 34;
    case VK_WORKER: return man && (x->hat == 'c' || x->hat == 'n') && x->age < 66;
    case VK_THUG: return man && (x->hat == 'c' || x->hat == 'f') && x->age < 52 && x->age > 12;
    case VK_BUM: return !strcmp(x->body, "m0") && x->hat != 'b' && x->hat != 's';
    case VK_LADY: return !strcmp(x->body, "f1") && x->age < 80;
    case VK_LADYRICH: return !strcmp(x->body, "f1") && x->hat != 't';
    case VK_MATRON: return !strcmp(x->body, "f2");
    case VK_BOY: return kid && !x->girl;
    case VK_GIRL: return kid && x->girl;
  }
  return 0;
}
static int outfit_find(const char *key) { for (int i = 0; i < nOutf; i++) if (!strcmp(OUTF[i].key, key)) return i; return -1; }
int human_variant(int kind, unsigned seed, int cold) {
  static const char *const FB[VK_N] = {"pan", "pan3", "elegant", "robotnik", "zbir", "menel", "pani", "pani2", "mama", "gazeciarz", "gazeciarz"};
  if (kind < 0 || kind >= VK_N) kind = 0;
  int home = cold < 0; cold = home ? 2 : cold > 0; /* < 0: po domowemu, bez kapelusza i płaszcza */
  int k = -1, old = -1;
  for (int i = 0; i < NVAR; i++) {
    if (VS[i].used && VS[i].seed == seed && VS[i].kind == kind && VS[i].cold == cold) { VS[i].ref++; VS[i].used = ++vclock; return NCP + i; }
    if (!VS[i].used) { if (k < 0) k = i; }
    else if (!VS[i].ref && (old < 0 || VS[i].used < VS[old].used)) old = i;
  }
  if (k < 0) k = old;
  if (k < 0 || !nXH) return human_find(FB[kind]);
  unsigned h = seed * 2654435761u + (unsigned)kind * 977u;
  int c[NXH > NVO ? NXH : NVO], n = 0;
  for (int i = 0; i < nXH; i++) if (!XH[i].home && head_fits(&XH[i], kind)) c[n++] = i;
  if (!n) return human_find(FB[kind]);
  const XHead *x = &XH[c[vh(&h) % (unsigned)n]];
  if (home && x->hat != 'n') { /* ta sama twarz bez nakrycia, a jak jej nie ma, to najbardziej podobna */
    const XHead *bx = NULL; int bs = 1 << 20;
    for (int i = 0; i < nXH; i++) { const XHead *y = &XH[i]; if (y->hat != 'n' || strcmp(y->body, x->body) || y->girl != x->girl) continue; int sc = (y->home && y->nr == x->nr ? 0 : 1000) + (y->race != x->race) * 400 + abs(y->age - x->age) * 5 + (int)(vh(&h) % 60); if (sc < bs) { bs = sc; bx = y; } }
    if (bx) x = bx;
  }
  if (home) cold = 0;
  n = 0;
  for (int pass = 0; pass < 2 && !n; pass++)
    for (int i = 0; i < NVO; i++) {
      if (!(VO[i].kinds & KB(kind)) || strncmp(VO[i].key, x->body, strlen(x->body)) || VO[i].key[strlen(x->body)] != '_') continue;
      if (!pass && (cold ? VO[i].cold < 0 : VO[i].cold > 0)) continue;
      int w = cold && VO[i].cold > 0 ? 4 : 1; /* w chłód najczęściej płaszcz */
      while (w-- && n < (int)(sizeof c / sizeof c[0])) c[n++] = i;
    }
  if (!n) return human_find(FB[kind]);
  int vo = c[vh(&h) % (unsigned)n], of = outfit_find(VO[vo].key);
  if (of < 0) return human_find(FB[kind]);

  static const uint32_t WOOL[] = {0xFF34363C, 0xFF2A3246, 0xFF4E4136, 0xFF5E6066, 0xFF4A4A3A, 0xFF33463C, 0xFF48566A, 0xFF8A7656, 0xFF5A3A32, 0xFF1E1E24, 0xFF6E6A62, 0xFF7C6C5C};
  static const uint32_t RICHW[] = {0xFF1C1C22, 0xFF242C40, 0xFF3A3A42, 0xFF54483E, 0xFFB0A68E, 0xFF5C6470};
  static const uint32_t THUGW[] = {0xFF1A1A20, 0xFF2A2830, 0xFF3A2E2A, 0xFF22303A, 0xFF44444C};
  static const uint32_t WORK[] = {0xFF4A5C7C, 0xFF6E7078, 0xFF8A7E62, 0xFFB4AC98, 0xFF7A3A34, 0xFF6A5442, 0xFF4E6250, 0xFF90A0B0};
  static const uint32_t PANT[] = {0xFF4A4038, 0xFF3A3A44, 0xFF5A4E3E, 0xFF2E3442, 0xFF585850};
  static const uint32_t DRES[] = {0xFF4E74A8, 0xFF6E8E6E, 0xFF7A2836, 0xFF9A7A9A, 0xFFC8B898, 0xFF2A2830, 0xFFB08A40, 0xFF4A6A72, 0xFFA85A4A, 0xFF8AA0B8, 0xFFB89AA0, 0xFF3E4A7A};
  static const uint32_t DARKD[] = {0xFF2A2830, 0xFF3A3248, 0xFF38424A, 0xFF4A3630, 0xFF2E3A34};
  static const uint32_t WCOA[] = {0xFFA8865E, 0xFF26242A, 0xFF6A222C, 0xFF2E4A3A, 0xFF6C6C74, 0xFF3A4668, 0xFF7A5A44, 0xFFB8AC98};
  static const uint32_t FUR[] = {0xFF4A3424, 0xFF6E665E, 0xFF1E1A1A, 0xFFB8A488, 0xFF7A5434};
  static const uint32_t TIES[] = {0xFF7A1E28, 0xFF24345A, 0xFF2E4A36, 0xFF6A5A2A, 0xFF1C1A20, 0xFF5A2A4A, 0xFF8A5A2A, 0xFF4A5A6A};
  static const uint32_t FELT[] = {0xFF3A3632, 0xFF55504A, 0xFF6A5240, 0xFF24242A, 0xFF7A7468, 0xFF3C4650};
  static const uint32_t CAPS[] = {0xFF5E584E, 0xFF4A3E34, 0xFF3C4250, 0xFF6E6A60, 0xFF54483C};
  static const uint32_t HYOUNG[] = {0xFF1A1614, 0xFF1C1512, 0xFF2E2018, 0xFF4A3222, 0xFF5E4028, 0xFF7A5230, 0xFFA8783E, 0xFFC8A05C, 0xFFB8562A};
  static const uint32_t HGREY[] = {0xFF8E8A88, 0xFFB4B2B4, 0xFFD2D2D6, 0xFF6E6664};
  static const uint32_t SKW[] = {0xFFE6F0F0, 0xFFE4E6D2, 0xFFF0EEEA, 0xFFDADACC, 0xFFD2CCBA, 0xFFEEE2DA};
  static const uint32_t SKA[] = {0xFF92806F, 0xFF7C6A5B, 0xFF665648, 0xFFA8917E, 0xFF55463A};
  static const uint32_t SHOE[] = {0xFF1C1A22, 0xFF1C1A22, 0xFF4A2A1A, 0xFF3A2218, 0xFF5A3A24};
  HType *t = &HT[NCP + k];
  if (t->lod[0].vao) for (int i = 0; i < 3; i++) gm_free(&t->lod[i]);
  for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) if (t->guns[i][j].vao) gm_free(&t->guns[i][j]);
  for (int j = 0; j < 2; j++) { if (t->fist[j].vao) gm_free(&t->fist[j]); if (t->bare[j].vao) gm_free(&t->bare[j]); }
  *t = x->b;
  t->outfit = of;
  t->scale = (x->body[0] == 'd' ? 0.90f : 0.955f) + (vh(&h) & 255) / 255.0f * (x->body[0] == 'd' ? 0.20f : 0.085f);
  t->blink = (vh(&h) & 1023) / 1023.0f * 7;
  t->portrait = 0;
  for (int g = 0; g < nGrip; g++) if (!strncmp(OUTF[of].key, GRIP[g].key, strlen(GRIP[g].key)) && OUTF[of].key[strlen(GRIP[g].key)] == '_') t->grip = g;
  CharParam *p = &VP[k];
  memset(p, 0, sizeof *p);
  p->name = "#"; p->top = VO[vo].top;
  p->skin = SK; p->tint = x->race == 'a' ? PICK(SKA) : x->race == 's' ? 0xFFEADCC0 : SKW[vh(&h) % 6];
  int grey = x->age > 55 ? 1 : x->age > 40 ? (vh(&h) & 1) : 0;
  p->hair = grey ? HGREY[vh(&h) % 4] : x->race != 'w' ? 0xFF161214 : PICK(HYOUNG);
  p->shoes = SHOE[vh(&h) % 5]; p->tie = PICK(TIES);
  static const uint32_t SHI[] = {0xFFF0EEE8, 0xFFE8E4DA, 0xFFD8DEE8, 0xFFE8DCC8};
  p->shirt = SHI[vh(&h) & 3];
  uint32_t w = kind == VK_RICH ? PICK(RICHW) : kind == VK_THUG ? PICK(THUGW) : kind == VK_BUM ? shade(PICK(WOOL), 0.8f) : PICK(WOOL);
  int coat = p->top == TOP_COAT;
  switch (kind) {
    case VK_WORKER: case VK_BOY: p->topc = p->top == TOP_SHIRT ? PICK(WORK) : w; p->pants = PICK(PANT); p->top2 = shade(p->pants, 0.8f); if (p->top == TOP_VEST) p->shirt = PICK(WORK); p->cloth = (coat || p->top == TOP_VEST) ? 3 + (int)(vh(&h) & 1) : 5; break;
    case VK_LADY: case VK_LADYRICH: case VK_GIRL: p->topc = coat ? PICK(WCOA) : PICK(DRES); p->top2 = coat ? PICK(FUR) : (vh(&h) & 1) ? 0xFFEDE6DA : shade(p->topc, 0.62f); p->pants = p->topc; p->cloth = coat ? 1 + (int)(vh(&h) % 4 == 0) * 2 : 5; break;
    case VK_MATRON: p->topc = coat ? PICK(WCOA) : PICK(DARKD); p->top2 = coat ? PICK(FUR) : 0xFFE4DDD0; p->pants = p->topc; p->cloth = coat ? 1 : 5; break;
    default: p->topc = w; p->pants = coat ? PICK(PANT) : p->top == TOP_VEST ? PICK(PANT) : w; p->top2 = shade(w, 0.75f);
      p->cloth = kind == VK_RICH || kind == VK_THUG ? 1 + (int)(vh(&h) & 1) : 1 + (int)(vh(&h) % 4); break;
  }
  switch (x->hat) {
    case 'f': case 'b': p->hatc = x->hat == 'b' ? ((vh(&h) & 3) ? 0xFF1C1A1E : 0xFF4A3628) : (vh(&h) & 1) ? shade(p->topc, 0.85f) : PICK(FELT); p->band = shade(p->hatc, 0.42f); break;
    case 's': p->hatc = 0xFFD8C08A; p->band = PICK(TIES); break;
    case 'c': p->hatc = PICK(CAPS); p->band = shade(p->hatc, 0.6f); break;
    default: p->hatc = (vh(&h) & 1) ? shade(p->topc, 0.8f) : PICK(WCOA); p->band = (vh(&h) & 1) ? 0xFFE4DACA : shade(p->hatc, 0.45f); break;
  }
  p->hat = x->hat == 'n' ? HAT_NONE : HAT_FEDORA;
  p->build = !strcmp(x->body, "m2") ? 2 : 1; p->child = x->body[0] == 'd'; p->longhair = x->body[0] == 'f' || x->girl;
  static const uint8_t VG[VK_N] = {HG_MAN, HG_MAN, HG_BOSS, HG_WORKER, HG_TOUGH, HG_BUM, HG_LADY, HG_LADY, HG_OLDLADY, HG_KID, HG_KID};
  p->group = VG[kind];
  if (x->body[0] == 'm' && x->age > 66) p->group = HG_OLD;
  else if (p->group == HG_MAN && p->build == 2 && (vh(&h) & 1)) p->group = HG_FAT;
  if (kind == VK_MATRON && x->age < 50) p->group = HG_LADY;
  VS[k].seed = seed; VS[k].kind = kind; VS[k].cold = home ? 2 : cold; VS[k].ref = 1; VS[k].used = ++vclock;
  build_type(NCP + k);
  ruch_forget(NCP + k);
  return NCP + k;
}
void human_variant_free(int type) { if (type >= NCP && type < NTYPES && VS[type - NCP].ref > 0) VS[type - NCP].ref--; }
int human_is_variant(int type) { return type >= NCP; }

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

static void compute_bones(int type, const HumanPose *p, float x, float z, float yaw, M4 *out) { ruch_bones(type, p, HT[type].piv, HT[type].scale, x, z, yaw, out); }

/* ręka sięga do celu T (łokieć idzie w stronę pole) */
static void reach(M4 *bones, const V3 *piv, int arm, int fore, int hand, V3 T, V3 pole) { kxb_limb(bones, piv, B_CHEST, arm, fore, hand, T, pole, v3(0, 0, 0)); }

/* ---------------------------------------------------------------- człowiek w układzie pojazdu */
static M4 fist_mat(V3 P, V3 X, V3 Y, V3 Z) { M4 q = m4_identity(); q.m[0] = X.x; q.m[1] = X.y; q.m[2] = X.z; q.m[4] = Y.x; q.m[5] = Y.y; q.m[6] = Y.z; q.m[8] = Z.x; q.m[9] = Z.y; q.m[10] = Z.z; q.m[12] = P.x; q.m[13] = P.y; q.m[14] = P.z; return q; }
static void m_quat(const M4 *m, float *q) { /* sam obrót */
  float a = m->m[0], b = m->m[5], c = m->m[10], t = a + b + c;
  if (t > 0) { float s = sqrtf(t + 1) * 2; q[3] = 0.25f * s; q[0] = (m->m[6] - m->m[9]) / s; q[1] = (m->m[8] - m->m[2]) / s; q[2] = (m->m[1] - m->m[4]) / s; }
  else if (a > b && a > c) { float s = sqrtf(1 + a - b - c) * 2; q[3] = (m->m[6] - m->m[9]) / s; q[0] = 0.25f * s; q[1] = (m->m[1] + m->m[4]) / s; q[2] = (m->m[8] + m->m[2]) / s; }
  else if (b > c) { float s = sqrtf(1 + b - a - c) * 2; q[3] = (m->m[8] - m->m[2]) / s; q[0] = (m->m[1] + m->m[4]) / s; q[1] = 0.25f * s; q[2] = (m->m[6] + m->m[9]) / s; }
  else { float s = sqrtf(1 + c - a - b) * 2; q[3] = (m->m[1] - m->m[4]) / s; q[0] = (m->m[8] + m->m[2]) / s; q[1] = (m->m[6] + m->m[9]) / s; q[2] = 0.25f * s; }
}
static V3 m_dirT(const M4 *m, V3 d) { return v3(d.x * m->m[0] + d.y * m->m[1] + d.z * m->m[2], d.x * m->m[4] + d.y * m->m[5] + d.z * m->m[6], d.x * m->m[8] + d.y * m->m[9] + d.z * m->m[10]); }
static V3 m_dir(const M4 *m, V3 d) { return v3(d.x * m->m[0] + d.y * m->m[4] + d.z * m->m[8], d.x * m->m[1] + d.y * m->m[5] + d.z * m->m[9], d.x * m->m[2] + d.y * m->m[6] + d.z * m->m[10]); }
static M4 m_rel(const M4 *a, const M4 *b) { /* a^-1 * b dla samych obrotów */
  M4 r = m4_identity(); for (int c = 0; c < 3; c++) { V3 v = m_dirT(a, v3(b->m[c * 4], b->m[c * 4 + 1], b->m[c * 4 + 2])); r.m[c * 4] = v.x; r.m[c * 4 + 1] = v.y; r.m[c * 4 + 2] = v.z; } return r;
}
static V3 to_model(const M4 *rot, const M4 *car, V3 hw, float s, float hy, V3 p) { V3 q = m_dirT(rot, v3sub(m4_point(*car, p), hw)); return v3(q.x / s, q.y / s + hy, q.z / s); }
#define SEAT_K 0.92f /* siedzący jest odrobinę mniejszy: kabiny są ciasne */
static float hip_y(const HType *h) { return (h->piv[B_LEG_L].y + h->piv[B_LEG_R].y) * 0.5f; }
void human_figure(int type, KxFigure *f) {
  static KxFigure def = {0.47f, 0.045f, 0.052f, 0.46f, {{0.30f, -0.12f, -0.07f}, {0.30f, -0.12f, 0.07f}}, {0.012f, 0.242f, 0.095f}, 0.313f};
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) { *f = def; return; }
  const HType *h = &HT[type]; const V3 *p = h->piv; float s = h->scale, hy = hip_y(h), k = s * SEAT_K;
  f->hipH = hy * s; f->ankH = p[B_FOOT_L].y * s; f->hipW = fabsf(p[B_FOOT_L].x) * s; f->torso = (0.925f - hy) * s;
  { const Grip *g = &GRIP[h->grip]; f->sho = v3(p[B_ARM_R].z * s, (p[B_ARM_R].y - hy) * s, fabsf(p[B_ARM_R].x) * s); f->arm = (v3len(v3sub(p[B_FORE_R], p[B_ARM_R])) + v3len(v3sub(p[B_HAND_R], p[B_FORE_R])) + g->piv[B_HAND_R].y - g->c.y) * s; }
  KxStance b; memset(&b, 0, sizeof b); b.seat = 1; b.wheelW = 1; HumanPose ps; memset(&ps, 0, sizeof ps); ps.anim = AN_BODY; ps.body = &b;
  M4 m[NBONES]; ruch_bones(type, &ps, p, s, 0, 0, 0, m);
  for (int i = 0; i < 2; i++) { V3 a = m4_point(m[i ? B_FOOT_R : B_FOOT_L], p[i ? B_FOOT_R : B_FOOT_L]); f->sit[i] = v3(a.z * k, (a.y - hy) * k, -a.x * k); }
}
typedef struct { M4 model, root, fist[2]; int grip[2]; float s; } BodyOut;
static void body_solve(int type, const KxStance *b, const M4 *car, HumanAnim *st, float talk, M4 *bones, BodyOut *o) {
  HType *h = &HT[type]; const V3 *piv = h->piv;
  /* postawa: stojący trzyma pion, siedzący pochyla się razem z autem */
  V3 hw = m4_point(*car, b->hip), cf = v3(car->m[0], car->m[1], car->m[2]), cu = v3(car->m[4], car->m[5], car->m[6]);
  V3 U = v3norm(v3add(v3mul(v3(0, 1, 0), 1 - b->seat), v3mul(cu, b->seat))), F = v3norm(v3sub(cf, v3mul(U, v3dot(cf, U)))), R = v3cross(F, U);
  float cy = cosf(b->yaw), sy = sinf(b->yaw);
  V3 fz = v3add(v3mul(F, cy), v3mul(R, sy)), fx = v3cross(U, fz); /* przód postaci i jej lewa strona */
  float s = h->scale * (1 - (1 - SEAT_K) * b->seat), hy = hip_y(h);
  M4 rot = fist_mat(hw, fx, U, fz), model = m4_mul(rot, m4_mul(m4_scale(s, s, s), m4_translate(0, -hy, 0)));
  o->model = model; o->root = m4_mul(rot, m4_translate(0, -hy * s, 0)); o->s = s;
  HumanPose ps; memset(&ps, 0, sizeof ps); ps.anim = AN_BODY; ps.body = b; ps.seed = h->blink; ps.talk = talk; ps.st = st; ps.t = g_time;
  compute_bones(type, &ps, hw.x, hw.z, atan2f(fz.x, fz.z), bones);
  /* nogi: stopa w celu, płasko, kolano do przodu (u siedzącego także w górę) */
  static const int LG[2][4] = {{B_LEG_L, B_SHIN_L, B_FOOT_L, B_SKIRT_L}, {B_LEG_R, B_SHIN_R, B_FOOT_R, B_SKIRT_R}};
  for (int k = 0; k < 2 && b->footW > 0; k++) {
    const int *g = LG[k]; float sg = k ? -1.0f : 1.0f; V3 T = to_model(&rot, car, hw, s, hy, b->foot[k]), A = m4_point(bones[g[2]], piv[g[2]]); T = v3add(v3mul(A, 1 - b->footW), v3mul(T, b->footW));
    float rise = fminf(1, fmaxf(0, (T.y - piv[g[2]].y) * 3.0f));
    kxb_limb(bones, piv, B_PELVIS, g[0], g[1], g[2], T, v3(sg * (0.10f + 0.10f * b->seat), 0.15f + 0.9f * fmaxf(b->seat, rise * 0.6f), 1), v3(0, 0, 1));
    V3 e = m4_point(bones[g[1]], piv[g[2]]); float ry = -(b->footYaw[k] - b->yaw) + sg * 0.10f, rx = b->footPitch[k] - 0.42f * b->seat;
    bones[g[2]] = m4_mul(m4_translate(e.x, e.y, e.z), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_translate(-piv[g[2]].x, -piv[g[2]].y, -piv[g[2]].z))));
    M4 rel = m_rel(&bones[B_PELVIS], &bones[g[0]]); float q[4]; static const float I[4] = {0, 0, 0, 1}; m_quat(&rel, q); if (q[3] < 0) for (int i = 0; i < 4; i++) q[i] = -q[i];
    kxq_nlerp(I, q, 0.82f + 0.15f * b->seat, q); bones[g[3]] = m4_mul(bones[B_PELVIS], kxq_mat(q, piv[g[3]]));
  }
  /* ręce: nadgarstek za trzymanym drążkiem, łokieć nisko i szeroko */
  static const int AR[2][3] = {{B_ARM_L, B_FORE_L, B_HAND_L}, {B_ARM_R, B_FORE_R, B_HAND_R}}; const Grip *gr = &GRIP[h->grip]; float wd = gr->piv[B_HAND_R].y - gr->c.y; o->grip[0] = o->grip[1] = 0;
  float edt = st ? g_time - st->elbT : 0; if (st) { if (edt < 0) edt = 1; st->elbT = g_time; }
  for (int k = 0; k < 2; k++) if (b->handW[k] <= 0.001f) { if (st) st->elb[k] = v3(0, 0, 0); } else {
    const int *g = AR[k]; float sg = k ? -1.0f : 1.0f, w = b->handW[k];
    V3 P = to_model(&rot, car, hw, s, hy, b->hand[k]), Y = v3norm(m_dirT(&rot, m_dir(car, b->bar[k]))); if (Y.y < -0.02f && b->wheelW < 0.5f) Y = v3mul(Y, -1); /* na wieńcu kciuk zostaje po swojej stronie */
    V3 S = m4_point(bones[B_CHEST], piv[g[0]]); S.y -= 0.27f; S.x *= 1.35f;
    V3 Fw = v3norm(v3sub(P, S)); Fw = v3norm(v3sub(Fw, v3mul(Y, v3dot(Fw, Y))));
    V3 Z = v3mul(Fw, -1), X = v3cross(Y, Z), T = v3add(P, v3mul(Z, wd)), A = m4_point(bones[g[2]], piv[g[2]]);
    o->grip[k] = b->grip[k] > 0.5f && w > 0.8f; o->fist[k] = fist_mat(P, X, Y, Z);
    V3 E0 = m4_point(bones[g[1]], piv[g[1]]), mid = v3mul(v3add(A, m4_point(bones[B_CHEST], piv[g[0]])), 0.5f), p0 = v3norm(v3sub(E0, mid)), p1 = v3(sg * 0.75f, -0.8f, -0.2f);
    V3 Tw = v3add(v3mul(A, 1 - w), v3mul(T, w)), pl = v3add(v3mul(p0, 1 - w), v3mul(p1, w)); if (st) pl = kxb_pole(&st->elb[k], m4_point(bones[B_CHEST], piv[g[0]]), Tw, pl, edt * (w < 0.3f ? 1 + 5 * (1 - w / 0.3f) : 1)); /* puszczany uchwyt oddaje łokieć ręce */
    reach(bones, piv, g[0], g[1], g[2], Tw, pl);
  }
}
/* rysuje postać w pozie policzonej przez silnik (kx_board); eye = własne ciało widziane z oczu: bez głowy i bez tego, co tuż przy kamerze */
int g_body_noarms; /* 1 = następne ciało z oczu bez rąk (rysuje je kabina) */
void human_body(int type, const KxStance *b, const M4 *car, const M4 *pre, HumanAnim *st, float talk, int lod, int eye, M4 *headM) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  HType *h = &HT[type]; const V3 *piv = h->piv; const Grip *gr = &GRIP[h->grip]; M4 bones[NBONES]; BodyOut o; body_solve(type, b, car, st, talk, bones, &o); M4 model = o.model;
  if (st && !pre && !r_shadow_active()) { V3 hw = m4_point(*car, b->hip); ruch_watch_body(type, b, st, piv, hw.x, hw.z, atan2f(model.m[8], model.m[10]), bones); }
  if (headM) *headM = m4_mul(model, m4_mul(bones[B_HEAD], m4_translate(piv[B_HEAD].x, piv[B_HEAD].y, piv[B_HEAD].z)));
  M4 chestZ = bones[B_CHEST];
  if (eye > 1) { /* same ręce: ani krawat, ani kolana nie wchodzą w kadr (drzwi) */
    static const int LB[] = {B_PELVIS, B_LEG_L, B_SHIN_L, B_FOOT_L, B_SKIRT_L, B_LEG_R, B_SHIN_R, B_FOOT_R, B_SKIRT_R}; V3 q = piv[B_PELVIS]; M4 z = m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z)));
    for (unsigned i = 0; i < sizeof LB / sizeof LB[0]; i++) bones[LB[i]] = m4_mul(bones[B_PELVIS], z);
    chestZ = m4_mul(bones[B_CHEST], m4_mul(m4_translate(0, -0.02f, -0.11f), m4_scale(1, 1, 0.35f))); /* spłaszczony i cofnięty za oczy: rękawy zostają całe */
  }
  if (eye) { /* głowa znika w kołnierzu */
    V3 q = piv[B_NECK];
    M4 z = m4_mul(m4_translate(q.x, q.y - 0.03f, q.z - 0.02f), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z)));
    static const int HB[] = {B_NECK, B_HEAD, B_HAIR, B_JAW, B_LID};
    for (unsigned i = 0; i < sizeof HB / sizeof HB[0]; i++) bones[HB[i]] = m4_mul(bones[B_CHEST], z);
    if (eye > 1) bones[B_CHEST] = chestZ;
    else if (g_body_noarms) bones[B_CHEST] = m4_mul(bones[B_CHEST], m4_mul(m4_translate(0, -0.02f, -0.11f), m4_scale(1, 1, 0.35f))); /* w aucie tak samo: kieszonka i klapy nie wiszą przed oczami */
  }
  int noarm = eye && g_body_noarms; g_body_noarms = 0;
  if (noarm) { static const int AB[2][3] = {{B_ARM_L, B_FORE_L, B_HAND_L}, {B_ARM_R, B_FORE_R, B_HAND_R}}; for (int k = 0; k < 2; k++) { V3 q = piv[AB[k][0]]; M4 z = m4_mul(m4_translate(q.x * 0.8f, q.y - 0.05f, q.z - 0.03f), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z))); for (int i = 0; i < 3; i++) bones[AB[k][i]] = m4_mul(bones[B_CHEST], z); } }
  if (pre) model = m4_mul(*pre, model);
  for (int k = 0; k < 2; k++) if (o.grip[k] && lod < 2 && !noarm) { /* rozluźniona dłoń znika w mankiecie, drążek trzyma pięść */
    int lf = !k;
    if (!h->fist[lf].vao) {
      Pal pal; palette(cparam(type), &pal);
      M4 flip = m4_mul(m4_mul(m4_rotx(1.5707963f), m4_roty(3.1415927f)), m4_translate(lf ? gr->c.x : -gr->c.x, -gr->c.y, -gr->c.z));
      MB m; mb_init(&m); part_tris(&m, &gr->p, &pal, 0, 0, 9, 0, flip, lf); h->fist[lf] = gm_upload(&m); mb_free(&m);
    }
    int hb = (k ? B_HAND_R : B_HAND_L); V3 q = piv[hb];
    bones[hb] = m4_mul(bones[hb], m4_mul(m4_translate(q.x, q.y + 0.012f, q.z), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z))));
    M4 f = m4_mul(model, o.fist[k]); r_draw(&h->fist[lf], &f, 0);
  }
  if (eye) r_near_cut(0.115f);
  r_draw_bones(&h->lod[lod], &model, bones, NBONES, 0);
  if (eye) r_near_cut(0);
}
/* z tej pozy ciało bezwładnie leci na ziemię */
void human_body_drop(int type, const KxStance *b, const M4 *car, HumanAnim *st, V3 vel, V3 fall) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  M4 bones[NBONES]; BodyOut o; body_solve(type, b, car, NULL, 0, bones, &o); ruch_drop_pose(st, type, bones, &o.root, vel, fall);
}

/* sama zaciśnięta pięść zamiast rozluźnionej dłoni: siedzi na nadgarstku, kciuk tam, gdzie miała go dłoń */
static void bare_fist(HType *h, int type, const M4 *model, M4 *bones, int right, uint32_t tint) {
  Grip *g = &GRIP[h->grip]; for (int i = 0; i < 8; i++) if (GRIP[i].key[0] == '#' && !strcmp(GRIP[i].key + 1, g->key)) { g = &GRIP[i]; break; }
  int lf = !right, hb = right ? B_HAND_R : B_HAND_L, fb = right ? B_FORE_R : B_FORE_L;
  if (!h->bare[lf].vao) {
    Pal pal; palette(cparam(type), &pal);
    M4 flip = m4_mul(m4_mul(m4_rotx(1.5707963f), m4_roty(3.1415927f)), m4_translate(lf ? g->c.x : -g->c.x, -g->c.y, -g->c.z));
    MB m; mb_init(&m); part_tris(&m, &g->p, &pal, 0, 0, 9, 0, flip, lf); h->bare[lf] = gm_upload(&m); mb_free(&m);
  }
  V3 q = h->piv[hb], W0 = m4_point(bones[hb], q), Fw = v3norm(v3add(v3norm(v3sub(W0, m4_point(bones[fb], h->piv[fb]))), v3mul(m_dir(&bones[hb], v3(0, -1, 0)), 0.8f)));
  V3 Y = m_dir(&bones[hb], v3(0, 0, 1)); Y = v3norm(v3sub(Y, v3mul(Fw, v3dot(Y, Fw)))); V3 Z = v3mul(Fw, -1), X = v3cross(Y, Z);
  float wd = g->piv[B_HAND_R].y - g->c.y; M4 f = m4_mul(*model, fist_mat(v3add(W0, v3mul(Fw, wd)), X, Y, Z)); r_draw(&h->bare[lf], &f, tint);
  bones[hb] = m4_mul(bones[hb], m4_mul(m4_translate(q.x, q.y + 0.012f, q.z), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z))));
}
static int portraitPass;
void human_draw(int type, float x, float y, float z, float yaw, const HumanPose *pose, uint32_t tint) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  HType *h = &HT[type];
  M4 bones[NBONES], model;
  HumanPose ps = *pose;
  ps.seed = h->blink;
  float s = h->scale;
  int rag = pose->st && ruch_rag_bones(pose->st, type, h->piv, &ps, &model, bones);
  if (!rag) {
    float sk = portraitPass ? 1 : g_spaceK;
    compute_bones(type, &ps, x / sk, z / sk, yaw, bones);
    model = m4_mul(m4_translate(x, y, z), m4_mul(m4_scale(sk, 1, sk), m4_mul(m4_roty(yaw), m4_scale(s, s, s))));
    if (ps.lie) model = m4_mul(model, m4_mul(m4_translate(0, 0.066f, 0.46f), m4_mul(m4_scale(1, 0.84f, 1), m4_rotx(-1.5707963f)))); /* na wznak, środek ciała w punkcie x,z, głowa za plecami (yaw = od wezgłowia) */
  }
  float dx = x - g_camPos.x, dy = y + 0.5f - g_camPos.y, dz = z - g_camPos.z, d2 = dx * dx + dy * dy + dz * dz;
  float ld = d2 / (g_cfg.detail * g_cfg.detail); /* jakość przesuwa progi szczegółu */
  int lod = portraitPass ? 0 : r_shadow_active() ? (ld < 16 ? 1 : 2) : ld < 4.2f * 4.2f ? 0 : ld < 15 * 15 ? 1 : 2;
  int w = pose->weapon, armed = !rag && w > 0 && w < 4 && (pose->anim == AN_AIM || pose->anim == AN_SHOOT || pose->anim == AN_WALK || pose->anim == AN_RUN || pose->anim == AN_IDLE);
  if (armed) {
    if (!h->guns[w][0].vao) build_gun(type, w);
    /* broń ma własne położenie (lufa dokładnie w stronę celu), a ręce sięgają do niej */
    int aim = pose->anim == AN_AIM || pose->anim == AN_SHOOT;
    if (aim || w > 1) {
      float kick = pose->anim == AN_SHOOT ? 1 : 0, ap = aim ? pose->aimPitch : 0;
      V3 gc = GRIP[h->grip].c, S = m4_point(bones[B_CHEST], h->piv[B_ARM_R]);
      M4 R = m4_rotx(-1.5707963f - ap - kick * (w > 1 ? 0.10f : 0.22f));
      V3 g = w == 1 ? v3(S.x * 0.45f, S.y + 0.018f + 0.30f * sinf(ap), S.z + 0.300f - 0.02f * kick) : v3(S.x * 0.72f, S.y - 0.045f, S.z + 0.115f - 0.03f * kick);
      if (!aim) { /* w ruchu broń długa niesiona przed piersią, lufą w dół i w bok */
        R = m4_mul(m4_roty(0.75f), m4_rotx(-1.5707963f + 0.45f));
        g = v3(S.x * 0.75f, S.y - 0.135f, S.z + 0.095f);
      }
      bones[B_GUN] = m4_mul(m4_translate(g.x, g.y, g.z), m4_mul(R, m4_translate(-gc.x, -gc.y, -gc.z)));
      reach(bones, h->piv, B_ARM_R, B_FORE_R, B_HAND_R, m4_point(bones[B_GUN], h->piv[B_HAND_R]), v3(-0.7f, -0.8f, -0.25f));
      if (w > 1) reach(bones, h->piv, B_ARM_L, B_FORE_L, B_HAND_L, m4_point(bones[B_GUN], v3(gc.x + 0.014f, gc.y - (w == 2 ? 0.165f : 0.128f), gc.z - 0.006f)), v3(0.7f, -0.8f, -0.2f));
    }
    V3 q = h->piv[B_HAND_R]; /* rozluźniona dłoń znika w mankiecie, w jej miejscu jest pięść zaciśnięta na broni */
    bones[B_HAND_R] = m4_mul(bones[B_HAND_R], m4_mul(m4_translate(q.x, q.y + 0.012f, q.z), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z))));
  }
  if (h->cane && !ps.prop && !w && (ps.anim == AN_IDLE || ps.anim == AN_WALK || ps.anim == AN_TALK)) ps.prop = PR_CANE;
  int cane = !rag && ps.prop == PR_CANE && (ps.anim == AN_IDLE || ps.anim == AN_WALK || ps.anim == AN_TALK); V3 canePalm = v3(0, 0, 0);
  if (ps.prop == PR_CANE && !cane) ps.prop = PR_NONE; /* siedzi albo robi co innego: laska odstawiona */
  if (cane && lod < 2) {
    V3 tip; ruch_cane(&ps, h->piv, &tip, &canePalm); g_cane_tip = m4_point(model, tip);
    reach(bones, h->piv, B_ARM_R, B_FORE_R, B_HAND_R, v3(canePalm.x, canePalm.y + 0.034f, canePalm.z - 0.022f), v3(-0.35f, -0.25f, -1));
  }
  int crate = !rag && ps.prop == PR_CRATE;
  if (crate) { /* skrzynia między dłońmi (albo jeszcze na stosie), ręce sięgają do jej boków */
    float sk = portraitPass ? 1 : g_spaceK, cy = cosf(yaw), sy = sinf(yaw), k = ps.propK, cwy, da = ps.propYaw - yaw;
    while (da > 3.1416f) da -= 6.2831853f;
    while (da < -3.1416f) da += 6.2831853f;
    if (da > 1.5708f) da -= 3.1415927f; else if (da < -1.5708f) da += 3.1415927f; /* skrzynia jest symetryczna */
    V3 a = m4_point(bones[B_HAND_L], h->piv[B_HAND_L]), b = m4_point(bones[B_HAND_R], h->piv[B_HAND_R]), c = v3((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 0.050f, (a.z + b.z) * 0.5f + 0.030f);
    float dx = (ps.propAt.x - x) / (s * sk), dz = (ps.propAt.z - z) / (s * sk); V3 r = v3(dx * cy - dz * sy, (ps.propAt.y - y) / s, dx * sy + dz * cy);
    if (k > 0) c = v3add(v3mul(c, 1 - k), v3mul(r, k));
    cwy = da * k; float cc = cosf(cwy), cs = sinf(cwy);
    for (int e = -1; e <= 1; e += 2) { /* nadgarstek za uchwytem, palce wzdłuż boku ku przodowi */
      float gx = e * 0.166f / s, gz = -0.036f; V3 T = v3(c.x + gx * cc + gz * cs, c.y + 0.052f, c.z - gx * cs + gz * cc);
      if (e > 0) reach(bones, h->piv, B_ARM_L, B_FORE_L, B_HAND_L, T, v3(0.75f, -0.45f, -0.75f)); else reach(bones, h->piv, B_ARM_R, B_FORE_R, B_HAND_R, T, v3(-0.75f, -0.45f, -0.75f));
    }
    V3 w = m4_point(model, c); M4 m = m4_mul(m4_translate(w.x, w.y, w.z), m4_mul(m4_scale(sk, 1, sk), m4_roty(yaw + cwy)));
    crate_draw(&m, 0, tint);
  }
  if (!rag && !armed && !crate && lod < 2) { int fm = ruch_fists(&ps) | (cane ? 2 : 0); if (fm & 1) bare_fist(h, type, &model, bones, 0, tint); if (fm & 2) bare_fist(h, type, &model, bones, 1, tint); }
  r_draw_bones(&h->lod[lod], &model, bones, NBONES, tint);
  if (armed) r_draw_bones(&h->guns[w][lod > 0], &model, bones, NBONES, tint);
  if (ps.prop && ps.prop != PR_CRATE && lod < 2) {
    V3 P[6]; static const int BI[6] = {B_HAND_L, B_FORE_L, B_HAND_R, B_FORE_R, B_NECK, B_HEAD};
    for (int i = 0; i < 6; i++) P[i] = m4_point(model, m4_point(bones[BI[i]], h->piv[BI[i]]));
    V3 dl = v3norm(v3sub(P[0], P[1])), dr = v3norm(v3sub(P[2], P[3]));
    hand_prop_draw(ps.prop, v3add(P[0], v3mul(dl, 0.042f * h->scale)), cane ? m4_point(model, canePalm) : v3add(P[2], v3mul(dr, 0.042f * h->scale)), dl, dr, P[4], P[5], yaw, y, h->scale, tint);
  }
}

/* ---------------------------------------------------------------- portrety */
void humans_portraits_build(void) {
  portraitPass = 1;
  for (int t = 0; t < NCP; t++) {
    RTarget rt = rt_create(256, 256);
    HumanPose p;
    memset(&p, 0, sizeof p);
    p.anim = AN_IDLE;
    r_portrait_begin(&rt, v3(0.07f, 0.88f, 0.54f), v3(0, 0.845f, 0), 27.0f);
    r_portrait_light(v3(-0.6f, 0.55f, 0.75f), v3(1.45f, 1.22f, 0.98f), v3(0.27f, 0.26f, 0.29f), v3(0.14f, 0.10f, 0.09f));
    human_draw(t, 0, 0, 0, 0.18f, &p, 0);
    r_portrait_end();
    rt_mipmaps(&rt);
    HT[t].portrait = rt.tex;
  }
  portraitPass = 0;
}
void human_studio(int on) { portraitPass = on; } /* rysowanie do tekstury: zawsze najdokładniejsza siatka */
unsigned human_portrait(int type) { return type >= 0 && type < NTYPES ? HT[type].portrait : 0; }
