/* Postacie 3D: anatomiczne siatki z pliku (głowy, stroje z lat 30., fryzury, kapelusze). Szkielet: 24 kości ciała, 30 kości palców oraz
 * półobroty stawów i skręt przedramion, żeby skóra i rękawy zginały się jak na prawdziwych stawach (kx_skel); do czterech kości na wierzchołek,
 * animacje proceduralne (chód wg krzywych biomechanicznych, mruganie, mowa), portrety renderowane do tekstur. */
#include "assets.h"
#include "ruch.h"
#include "kx_pak.h"
#include "kx_img.h"
#include "kx_skel.h"
#include "kx_wear.h"
#include "chwyty.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HAT_NONE, HAT_FEDORA, HAT_CAP, HAT_POLICE, HAT_TOQUE, HAT_CLOCHE, HAT_TOP, HAT_SCARF };

typedef struct {
  const char *name;
  uint32_t skin, hair; int hat; uint32_t hatc, band;
  int top; uint32_t topc, top2, tie, shirt;
  uint32_t pants, shoes;
  int mustache, beard, build, longhair, child;
  uint32_t tint; int cloth, group; float wear, dirt; /* przechodnie składani w grze: odcień skóry (mnożnik), wzór tkaniny 1..5, grupa ruchu */
  uint32_t coat, vest; uint8_t wz[4], denim; /* strój bohatera: osobna barwa płaszcza i kamizelki, wzór marynarki, kamizelki, spodni i płaszcza (0 = cloth) */
} CharParam;

#define C(r, g, b) (0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b))
#define SK C(0xf0, 0xc8, 0xa0)
#define SK2 C(0xc8, 0x92, 0x68)
#define SK3 C(0xe0, 0xb8, 0x88)
#define BLK C(0x1c, 0x1a, 0x22)

static const CharParam CP[] = {
  /* name     skin hair         hat         hatc              band            top          topc              top2              tie               shirt             pants             shoes  must beard build long child */
  {"vincenzo",SK3, C(0x1c,0x16,0x14), HAT_FEDORA, C(0x3a,0x34,0x30), C(0x16,0x12,0x10), TOP_SUIT, C(0x2c,0x32,0x44), C(0x1e,0x22,0x30), C(0x7a,0x1e,0x28), C(0xee,0xea,0xe0), C(0x2c,0x32,0x44), BLK, 0,0,1,0,0},
  {"don",     SK3, C(0x46,0x42,0x42), HAT_NONE, 0,0, TOP_SUIT, C(0x24,0x24,0x2a), C(0x18,0x18,0x1c), C(0x6a,0x16,0x20), C(0xf0,0xee,0xe8), C(0x24,0x24,0x2a), BLK, 0,0,2,0,0},
  {"nico",    SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x3a,0x38,0x40), C(0x14,0x12,0x16), TOP_SUIT, C(0x6a,0x6a,0x72), C(0x4a,0x4a,0x52), C(0xd8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x5a,0x5a,0x62), BLK, 0,0,1,0,0},
  {"lucia",   SK, C(0x16,0x12,0x14), HAT_NONE, 0,0, TOP_DRESS, C(0xa8,0x1e,0x30), C(0x7a,0x14,0x22), 0, 0, C(0xa8,0x1e,0x30), BLK, 0,0,0,1,0},
  {"sean",    SK, C(0xc8,0x5a,0x2a), HAT_FEDORA, C(0x1e,0x40,0x2c), C(0x0e,0x20,0x16), TOP_SUIT, C(0x1e,0x44,0x2e), C(0x14,0x30,0x20), C(0xe8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x1e,0x44,0x2e), BLK, 0,0,1,0,0},
  {"paddy",   SK, C(0xc8,0x5a,0x2a), HAT_CAP,    C(0x2a,0x4a,0x30), C(0x1a,0x30,0x20), TOP_VEST, C(0x7a,0x7a,0x82), C(0x2a,0x2a,0x30), 0, C(0xd8,0xd0,0xc0), C(0x4a,0x4a,0x52), BLK, 1,0,2,0,0},
  {"doyle",   SK, C(0x5a,0x3a,0x28), HAT_POLICE, C(0x18,0x1c,0x2c), C(0xe8,0xb0,0x30), TOP_UNIFORM, C(0x1c,0x21,0x34), C(0x16,0x1a,0x2a), 0, C(0xe8,0xb0,0x30), C(0x16,0x1e,0x40), BLK, 1,0,2,0,0},
  {"walsh",   SK, C(0x5a,0x3a,0x28), HAT_FEDORA, C(0x6a,0x52,0x3a), C(0x2a,0x1e,0x14), TOP_COAT, C(0xb0,0x94,0x6a), C(0x8a,0x70,0x4e), C(0x5a,0x2a,0x2a), C(0xe0,0xe0,0xe0), C(0x4a,0x40,0x38), BLK, 0,0,1,0,0},
  {"gliniarz",SK, C(0x5a,0x3a,0x28), HAT_POLICE, C(0x18,0x1c,0x2c), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x1e,0x24,0x38), C(0x18,0x1d,0x2e), 0, C(0xb8,0xb8,0xc0), C(0x1b,0x20,0x32), BLK, 0,0,1,0,0},
  {"gliniarz2",SK, C(0x3a,0x30,0x2a), HAT_POLICE, C(0x18,0x1c,0x2c), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x1e,0x24,0x38), C(0x18,0x1d,0x2e), 0, C(0xb8,0xb8,0xc0), C(0x1b,0x20,0x32), BLK, 0,0,1,0,0},
  {"gliniarz3",SK, C(0x2a,0x1c,0x14), HAT_POLICE, C(0x18,0x1c,0x2c), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x1e,0x24,0x38), C(0x18,0x1d,0x2e), 0, C(0xb8,0xb8,0xc0), C(0x1b,0x20,0x32), BLK, 0,0,1,0,0},
  {"gliniarz4",SK, C(0x8a,0x5a,0x30), HAT_POLICE, C(0x18,0x1c,0x2c), C(0xb8,0xb8,0xc0), TOP_UNIFORM, C(0x1e,0x24,0x38), C(0x18,0x1d,0x2e), 0, C(0xb8,0xb8,0xc0), C(0x1b,0x20,0x32), BLK, 0,0,1,0,0},
  {"motorniczy",SK, C(0x6a,0x60,0x58), HAT_POLICE, C(0x20,0x25,0x25), C(0xd8,0xb0,0x58), TOP_UNIFORM, C(0x25,0x2b,0x2b), C(0x1e,0x23,0x23), 0, C(0xd8,0xb0,0x58), C(0x20,0x25,0x26), BLK, 1,0,2,0,0},
  {"konduktor",SK, C(0x3a,0x28,0x1e), HAT_POLICE, C(0x20,0x25,0x25), C(0xd8,0xb0,0x58), TOP_UNIFORM, C(0x25,0x2b,0x2b), C(0x1e,0x23,0x23), 0, C(0xd8,0xb0,0x58), C(0x20,0x25,0x26), BLK, 0,0,1,0,0},
  {"konduktor2",SK, C(0x2a,0x20,0x18), HAT_POLICE, C(0x20,0x25,0x25), C(0xd8,0xb0,0x58), TOP_UNIFORM, C(0x25,0x2b,0x2b), C(0x1e,0x23,0x23), 0, C(0xd8,0xb0,0x58), C(0x20,0x25,0x26), BLK, 0,0,1,0,0},
  {"zbir",    SK, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x1a,0x18,0x20), C(0x0a,0x0a,0x0e), TOP_SUIT, C(0x2a,0x28,0x32), C(0x1c,0x1a,0x22), C(0x1c,0x1a,0x22), C(0xd8,0xd8,0xd8), C(0x2a,0x28,0x32), BLK, 0,0,1,0,0},
  {"zbir2",   SK, C(0x4a,0x3c,0x32), HAT_NONE, 0,0, TOP_SUIT, C(0x46,0x36,0x2a), C(0x34,0x28,0x20), 0, C(0xe4,0xde,0xd0), C(0x26,0x24,0x24), C(0x3a,0x22,0x16), 0,0,1,0,0, .cloth = 1},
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
  {"pan",     SK, C(0x3a,0x2c,0x22), HAT_FEDORA, C(0x86,0x80,0x76), C(0x24,0x20,0x1e), TOP_SUIT, C(0x84,0x7c,0x70), C(0x6a,0x64,0x5a), C(0x4a,0x40,0x38), C(0xec,0xe8,0xde), C(0x84,0x7c,0x70), C(0x3a,0x26,0x1a), 0,0,1,0,0},
  {"pani",    SK, C(0x5a,0x36,0x26), HAT_CLOCHE, C(0x54,0x1c,0x26), C(0x30,0x12,0x18), TOP_DRESS, C(0x6a,0x20,0x2e), C(0x5a,0x1a,0x26), 0, 0, C(0x6a,0x20,0x2e), C(0x24,0x16,0x16), 0,0,0,1,0},
  {"robotnik",SK2, C(0x1a,0x16,0x14), HAT_CAP,   C(0x4c,0x44,0x3c), C(0x3a,0x2a,0x1e), TOP_SHIRT, C(0x8a,0x82,0x70), C(0x2a,0x36,0x4e), 0, 0, C(0x3c,0x46,0x58), C(0x3a,0x28,0x1c), 0,0,2,0,0, .cloth = 5},
  {"menel",   SK2, C(0x7a,0x7a,0x82), HAT_NONE, 0,0, TOP_COAT, C(0x5a,0x4a,0x3a), C(0x42,0x36,0x2a), 0, C(0x8a,0x8a,0x8a), C(0x3a,0x34,0x2e), BLK, 0,1,0,0,0},
  {"mafioso", SK3, C(0x1e,0x18,0x15), HAT_CAP, C(0x4a,0x46,0x40), C(0x34,0x30,0x2c), TOP_SUIT, C(0x46,0x3e,0x36), C(0x34,0x2e,0x28), C(0x2a,0x26,0x24), C(0xe8,0xe4,0xda), C(0x46,0x3e,0x36), C(0x32,0x20,0x16), 0,0,1,0,0},
  {"lucky",   SK3, C(0x1a,0x16,0x14), HAT_FEDORA, C(0x4a,0x2a,0x5a), C(0x1a,0x10,0x20), TOP_SUIT, C(0x5a,0x2e,0x6a), C(0x40,0x20,0x4c), C(0xe8,0xb0,0x30), C(0xf0,0xf0,0xf0), C(0x40,0x20,0x4c), BLK, 1,0,1,0,0},
  {"bronek",  SK, C(0x8a,0x62,0x3c), HAT_CAP,    C(0x5a,0x4e,0x42), C(0x3a,0x32,0x2a), TOP_VEST, C(0x4e,0x46,0x3a), C(0x3a,0x32,0x2a), 0, C(0xc8,0xc0,0xae), C(0x3e,0x38,0x32), C(0x3a,0x28,0x1c), 0,0,2,0,0},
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
  {"barman",  SK, C(0x24,0x1a,0x14), HAT_NONE, 0,0, TOP_VEST, C(0x1c,0x1a,0x1e), C(0x14,0x12,0x16), C(0x12,0x10,0x12), C(0xf0,0xee,0xe8), C(0x1c,0x1a,0x1e), BLK, 1,0,1,0,0},
  {"kessler", SK, C(0x4a,0x3a,0x2a), HAT_FEDORA, C(0x3a,0x3e,0x46), C(0x1a,0x1a,0x1e), TOP_COAT, C(0x4e,0x52,0x5a), C(0x3a,0x3e,0x46), C(0x1a,0x2a,0x4a), C(0xf0,0xf0,0xf0), C(0x2a,0x2e,0x36), BLK, 0,0,1,0,0},
  {"bokser2", SK2, C(0x1a,0x16,0x14), HAT_NONE, 0,0, TOP_BARE, SK2, C(0xb0,0x80,0x58), 0, 0, C(0x8a,0x1a,0x1a), BLK, 0,0,2,0,0},
  {"pan2",    SK, C(0x3a,0x2a,0x1c), HAT_FEDORA, C(0x5a,0x62,0x6e), C(0x22,0x26,0x2e), TOP_SUIT, C(0x5c,0x66,0x78), C(0x44,0x4c,0x5a), C(0x2a,0x4a,0x6a), C(0xf0,0xee,0xe8), C(0x5c,0x66,0x78), C(0x4a,0x2a,0x18), 1,0,2,0,0},
  {"pan3",    SK, C(0x4a,0x36,0x26), HAT_NONE, 0,0, TOP_VEST, C(0x6a,0x5e,0x44), C(0x4a,0x42,0x30), C(0x3a,0x5a,0x46), C(0xe8,0xe4,0xda), C(0x5a,0x50,0x3c), C(0x3a,0x22,0x16), 0,0,0,0,0},
  {"elegant", SK, C(0x9a,0x96,0x92), HAT_FEDORA, C(0x2a,0x28,0x2c), C(0x12,0x10,0x12), TOP_COAT, C(0xa8,0x86,0x5a), C(0x86,0x6a,0x46), C(0x5a,0x1e,0x2a), C(0xf2,0xf0,0xea), C(0x3a,0x3a,0x42), BLK, 1,0,1,0,0},
  {"pani2",   SK, C(0xd8,0xb0,0x68), HAT_NONE, 0,0, TOP_DRESS, C(0x3e,0x7a,0x5a), C(0x24,0x4a,0x36), 0, 0, C(0x3e,0x7a,0x5a), C(0x4a,0x2a,0x1a), 0,0,0,1,0},
  {"pani3",   SK3, C(0x1c,0x14,0x12), HAT_CLOCHE, C(0x2e,0x3a,0x40), C(0x1c,0x24,0x28), TOP_DRESS, C(0x34,0x46,0x4c), C(0xd8,0xd0,0xc0), 0, 0, C(0x34,0x46,0x4c), C(0x2a,0x1c,0x18), 0,0,0,0,0},
  {"robotnik2",SK, C(0x5a,0x44,0x32), HAT_CAP, C(0x50,0x4a,0x44), C(0x3a,0x34,0x30), TOP_SHIRT, C(0x7c,0x7c,0x78), C(0x5a,0x5a,0x58), 0, 0, C(0x3a,0x4a,0x66), C(0x3a,0x28,0x1c), 0,0,1,0,0, .cloth = 5},
  {"marynarz",SK, C(0x5a,0x3a,0x28), HAT_CAP, C(0x1a,0x22,0x3a), C(0x10,0x14,0x22), TOP_COAT, C(0x1a,0x22,0x3a), C(0x10,0x14,0x22), 0, C(0xe8,0xe8,0xe8), C(0x1a,0x1a,0x22), BLK, 0,1,2,0,0},
  /* nowa fabuła */
  {"wujek",   SK3, C(0x46,0x3e,0x3a), HAT_FEDORA, C(0x4a,0x3a,0x2e), C(0x24,0x1a,0x14), TOP_COAT, C(0x6e,0x56,0x3e), C(0x52,0x40,0x2e), C(0x6a,0x1a,0x24), C(0xf0,0xec,0xe2), C(0x34,0x30,0x32), C(0x3a,0x20,0x14), 1,0,1,0,0, .cloth = 3},
  {"wujek_w", SK3, C(0x46,0x3e,0x3a), HAT_NONE, 0,0, TOP_VEST, C(0x4a,0x3c,0x30), C(0x36,0x2c,0x24), C(0x4e,0x1c,0x20), C(0xe8,0xe2,0xd4), C(0x42,0x38,0x30), C(0x3a,0x20,0x14), 1,0,1,0,0, .cloth = 4},
  {"tessa",   SK, C(0x3a,0x26,0x1c), HAT_NONE, 0,0, TOP_DRESS, C(0x4a,0x5c,0x52), C(0xd8,0xd2,0xc4), 0, 0, C(0x4a,0x5c,0x52), C(0x3a,0x24,0x1a), 0,0,0,1,0},
  {"sandro",  SK3, C(0x18,0x14,0x12), HAT_NONE, 0,0, TOP_SUIT, C(0x36,0x3e,0x4e), C(0x26,0x2c,0x38), C(0x7a,0x24,0x2a), C(0xf0,0xee,0xe8), C(0x36,0x3e,0x4e), C(0x6a,0x34,0x1a), 0,0,0,0,0, .cloth = 2},
  {"tom",     SK, C(0x7a,0x58,0x36), HAT_NONE, 0,0, TOP_SUIT, C(0x4c,0x4a,0x3a), C(0x38,0x36,0x2a), 0, C(0xd0,0xc8,0xb4), C(0x3a,0x34,0x2c), C(0x3a,0x28,0x1c), 0,0,1,0,0, .cloth = 4},
  {"hale",    SK, C(0x4a,0x46,0x46), HAT_FEDORA, C(0x20,0x22,0x28), C(0x10,0x10,0x12), TOP_COAT, C(0x22,0x26,0x30), C(0x18,0x1a,0x20), C(0x46,0x48,0x50), C(0xf2,0xf0,0xec), C(0x26,0x26,0x2a), BLK, 0,0,1,0,0, .cloth = 1},
  {"polityk", SK, C(0x2e,0x24,0x1e), HAT_NONE, 0,0, TOP_SUIT, C(0x40,0x34,0x2c), C(0x30,0x26,0x20), C(0x5e,0x2a,0x1e), C(0xee,0xea,0xe0), C(0x40,0x34,0x2c), C(0x2a,0x1a,0x12), 1,0,1,0,0, .cloth = 1},
};
#define NCP ((int)(sizeof(CP) / sizeof(CP[0])))
#define NVAR 96              /* tylu różnych przechodniów naraz w pamięci karty */
#define NTYPES (NCP + NVAR)
static CharParam VP[NVAR];
static CharParam DP; static int dressT = -1; /* przebrana postać */
static const CharParam *cparam(int t) { return t == dressT ? &DP : t < NCP ? &CP[t] : &VP[t - NCP]; }

/* ---------------------------------------------------------------- modele z assets/people/ludzie.bin
 * Plik tworzy tools/people/people.py z anatomicznej siatki MakeHuman (CC0): głowa każdej postaci osobno, stroje wspólne dla
 * tej samej budowy ciała. Wierzchołek niesie numer SLOTU (skóra, marynarka, krawat...), a barwy daje tabela CP.
 * Zapis: u32 rozmiar, potem zlib: "LUD1", u32 nH, nStroje, nPostacie; kolumny różnicowe (u16 najpierw młodsze bajty). */
#define PQ (1.0f / 24000.0f)
typedef struct { int nv; int16_t *pos, *uv; int8_t *nrm; uint8_t *slot, *fab, *lay, *sh, *b0, *b1, *b2, *w2, *ed, *s4; uint16_t *ix[3]; int ni[3]; } Part; /* b0: kość z pliku (wybór części), s4: trzecia i czwarta kość z wagami */
typedef struct { char key[64]; V3 piv[NBONES]; Part p; float boot, bootW, lap; unsigned ma; uint8_t *part; int poly; /* ma poły albo spódnicę: 1 tak, -1 nie, 0 niesprawdzone */ } Outfit; /* ma: z jakich części szafy złożony (WM_*), part: numer części na wierzchołek */
/* kości skóry: 24 ciała, półobroty 12 stawów (u rąk zamiast pierwszego: obojczyk z łopatką), skręt przedramion (w połowie i przy nadgarstku), gałki oczne,
 * wachlarze barków (po 5, kx_skel), palce lewe i prawe (15 kości i 15 półobrotów) */
enum { B_HALF = NBONES, B_TWIST = 36, B_EYE_L = 40, B_EYE_R, B_FAN = 42, B_FING_L = B_FAN + 2 * KXSK_FAN, B_FING_R = B_FING_L + 30, NSKIN = B_FING_R + 30 }; /* w pliku palce zaczynają się od 40 (bez oczu i wachlarzy) */
#define B_CLAV(k) (B_HALF + (k) * 3)
#define FMM (1 / 1900.0f) /* milimetr w jednostkach ciała */
/* dłoń danej budowy ciała: opis stawów (prawa, układ ciała w spoczynku), środek pięści, chwyty prętów o różnej grubości i wieńca kierownicy */
typedef struct { char key[9]; V3 gc; float f[203], size; KxHandRig g; KxBarGrip bar[2][26], wheel; uint8_t barOk[2][26]; V3 pinch, cig, cigD; } Hand; /* pinch: między kciukiem a wskazującym, cig: między wskazującym a środkowym */
typedef struct { GMesh lod[3]; V3 piv[NBONES]; int outfit, face, hand, cane; float scale, blink, eyeX; unsigned portrait, seed; Part acc; int16_t *hpos; int8_t *hnrm; uint8_t *hsh; } HType;
static HType HT[sizeof(CP) / sizeof(CP[0]) + NVAR];
/* głowy mieszkańców (x_<budowa>_<nr><rasa><wiek><kapelusz>): nie są postaciami, tylko materiałem dla human_variant */
#define NXH 128
typedef struct { HType b; char body[3], race, hat, girl, home; int nr, age; } XHead; /* home: wersja bez kapelusza, do mieszkań */
static XHead XH[NXH];
static int nXH;
static Outfit *OUTF;
static Hand HD[8];
static int nOutf, nHand, nHV;
/* szafa budowy ciała: męskie ubrania jako osobne, całe części; strój "m1=kosz+krawat+mar" składa się z nich przy pierwszym użyciu (kx_wear) */
typedef struct { char key[9]; V3 piv[NBONES]; Part *p; KxWardrobe w; } Szafa;
static Szafa SZ[8]; static int nSz;
enum { WM_KOSZULA = 1, WM_KRAWAT = 2, WM_KAMIZELKA = 4, WM_MARYNARKA = 8, WM_PLASZCZ = 16, WM_OGR = 32, WM_SZALIK = 64, WM_ROZPIETA = 128, WM_SZELKI = 256, WM_SZATA = 512 };
static uint16_t *HRING; static int nHR; /* pierścień szyi: te same punkty ma skóra tułowia */
static float *HUV;
static uint8_t *HB1, *HB2, *HW2;
static uint16_t *HIX[3];
static int HNI[3];

static int portraitPass, studio; /* portret: osobna tekstura bez świata; studio: ktoś oglądany z bliska w świecie (najdokładniejsza siatka, zawsze widoczny) */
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
  p->lay = (uint8_t *)malloc((size_t)n + 1); for (int i = 0; i < n; i++) { p->lay[i] = p->fab[i] >> 4; p->fab[i] &= 15; } /* starszy półbajt: kolejność warstwy ubrania */
  p->b1 = (uint8_t *)rd8(n, 1); p->b2 = (uint8_t *)rd8(n, 1); p->w2 = (uint8_t *)rd8(n, 1); p->ed = (uint8_t *)rd8(n, 1);
  p->s4 = (uint8_t *)rd8(n, 4); p->b0 = (uint8_t *)malloc((size_t)n + 1); memcpy(p->b0, p->b1, (size_t)n);
  for (int i = 0; i < n; i++) { uint8_t *s = p->s4 + i * 4; const int o = B_FING_L - 40; if (p->b1[i] >= 40) p->b1[i] += o; if (p->b2[i] >= 40) p->b2[i] += o; if (s[2] && s[0] >= 40) s[0] += o; if (s[3] && s[1] >= 40) s[1] += o; }
  for (int k = 0; k < 3; k++) { p->ni[k] = (int)rd32(); p->ix[k] = (uint16_t *)rd16(p->ni[k], 1); }
}
/* rodzic, górna, dolna, końcowa kość każdej kończyny; ten sam układ mają półobroty: B_HALF + kończyna * 3 + staw */
static const uint8_t LIMB[4][4] = {{B_CHEST, B_ARM_L, B_FORE_L, B_HAND_L}, {B_CHEST, B_ARM_R, B_FORE_R, B_HAND_R}, {B_PELVIS, B_LEG_L, B_SHIN_L, B_FOOT_L}, {B_PELVIS, B_LEG_R, B_SHIN_R, B_FOOT_R}};
static const KxArmBones ARMB[2] = {{B_CHEST, B_ARM_L, B_FORE_L, B_HAND_L, B_NECK}, {B_CHEST, B_ARM_R, B_FORE_R, B_HAND_R, B_NECK}};
enum { FB_SKIN, FB_MAIN, FB_PLAIN, FB_LEATHER, FB_METAL, FB_HAIR, FB_EYE, FB_FACE, FB_FINE };
/* skóra i materiał na stawach: zamiast mieszać dwie kości wprost (staw się wtedy zapada) wierzchołek przechodzi przez półobrót, a przedramię skręca się wzdłuż */
static void skin_joints(Part *p, const V3 *piv) {
  for (int i = 0; i < p->nv; i++) {
    if (p->fab[i] != FB_SKIN) for (int k = 0; k < 2; k++) { /* cień wypalony pod pachą pasuje tylko do opuszczonych rąk; po podniesieniu ręki byłby czarną plamą, więc zostaje z niego lekki półcień */
      V3 a = piv[k ? B_ARM_R : B_ARM_L]; float d = v3len(v3(p->pos[i * 3] * PQ - a.x, p->pos[i * 3 + 1] * PQ + 0.035f - a.y, p->pos[i * 3 + 2] * PQ - a.z)), m = 215 * fmaxf(0, fminf(1, (0.17f - d) / 0.06f));
      if (p->sh[i] < m) p->sh[i] = (uint8_t)m;
    }
    uint8_t *s = p->s4 + i * 4; if (!s[2] && !s[3] && (s[0] || s[1])) continue; /* zarost, brwi, rzęsy: zamiast kości numer kształtu mimiki */
    int b[4] = {p->b1[i], p->b2[i], s[0], s[1]}; float w[4] = {(float)(255 - p->w2[i] - s[2] - s[3]), p->w2[i], s[2], s[3]};
    int id[24], n = 0; float ww[24]; V3 at = v3(p->pos[i * 3] * PQ, p->pos[i * 3 + 1] * PQ, p->pos[i * 3 + 2] * PQ);
#define PUT(B, W_) do { float w_ = (W_); int b_ = (B), k_ = 0; if (w_ > 0.01f) { while (k_ < n && id[k_] != b_) k_++; if (k_ == n) { id[n] = b_; ww[n++] = 0; } ww[k_] += w_; } } while (0)
    for (int k = 0; k < 4; k++) for (int m = k + 1; m < 4; m++) if (w[k] > 0 && w[m] > 0 && b[k] < NBONES && b[m] < NBONES) for (int l = 0; l < 4; l++) for (int j = 0; j < 3; j++) {
      int pk = LIMB[l][j], ch = LIMB[l][j + 1], x = b[k] == pk && b[m] == ch ? k : b[k] == ch && b[m] == pk ? m : -1; if (x < 0 || (l < 2 && !j)) continue; /* bark ma własny wachlarz kości, niżej */
      int y = x == k ? m : k; float sum = w[x] + w[y], t = w[y] / sum, h = t < 0.5f ? 2 * t : 2 - 2 * t; w[x] = t < 0.5f ? sum * (1 - 2 * t) : 0; w[y] = t < 0.5f ? 0 : sum * (2 * t - 1); PUT(B_HALF + l * 3 + j, sum * h);
    }
    { float a[2] = {0, 0}, c[2] = {0, 0}, ch = 0; int ic = -1; for (int k = 0; k < 4; k++) if (w[k] > 0) { if (b[k] == B_CHEST) { ch += w[k]; ic = k; } for (int q = 0; q < 2; q++) { if (b[k] == ARMB[q].arm) { a[q] += w[k]; w[k] = 0; } if (b[k] == B_CLAV(q)) { c[q] += w[k]; w[k] = 0; } } }
      float all = a[0] + c[0] + a[1] + c[1]; if (all > 0) { if (ic >= 0) w[ic] = 0; for (int q = 0; q < 2; q++) if (a[q] + c[q] > 0) { float o[KXSK_FAN + 3]; kxsk_shoulder_weights(piv, ARMB[q], at, ch * (a[q] + c[q]) / all, c[q], a[q], o); PUT(B_CHEST, o[0]); PUT(B_CLAV(q), o[1]); for (int f = 0; f < KXSK_FAN; f++) PUT(B_FAN + q * KXSK_FAN + f, o[2 + f]); PUT(ARMB[q].arm, o[KXSK_FAN + 2]); } }
    }
    for (int k = 0; k < 4; k++) {
      if (b[k] != B_FORE_L && b[k] != B_FORE_R) { PUT(b[k], w[k]); continue; }
      int r = b[k] == B_FORE_R, tw = B_TWIST + r * 2; V3 e = piv[b[k]], d = v3sub(piv[r ? B_HAND_R : B_HAND_L], e);
      float u = 2 * v3dot(v3sub(at, e), d) / v3dot(d, d); u = u < 0 ? 0 : u > 2 ? 2 : u;
      if (u < 1) { PUT(b[k], w[k] * (1 - u)); PUT(tw, w[k] * u); } else { PUT(tw, w[k] * (2 - u)); PUT(tw + 1, w[k] * (u - 1)); }
    }
#undef PUT
    for (int k = 0; k < 5 && k < n; k++) for (int m = k + 1; m < n; m++) if (ww[m] > ww[k]) { float t = ww[k]; int q = id[k]; ww[k] = ww[m]; id[k] = id[m]; ww[m] = t; id[m] = q; }
    if (n > 4) { float t = ww[4] * 0.999f; for (int k = 0; k < 4; k++) ww[k] -= t; } /* odjęta piąta waga: tam, gdzie czwórka kości się zmienia, skóra nie ma uskoku */
    float sum = 0; int v[4] = {0}; for (int k = 0; k < 4 && k < n; k++) sum += ww[k];
    for (int k = 1; k < 4 && k < n; k++) v[k] = (int)(ww[k] * 255 / sum + 0.5f);
    p->b1[i] = (uint8_t)id[0]; p->b2[i] = (uint8_t)(v[1] ? id[1] : id[0]); p->w2[i] = (uint8_t)v[1]; s[0] = (uint8_t)(v[2] ? id[2] : 0); s[1] = (uint8_t)(v[3] ? id[3] : 0); s[2] = (uint8_t)v[2]; s[3] = (uint8_t)v[3];
  }
}
/* szafa: części z trzema poziomami, układy pod spodem zapisane jako różnice, pary (spodnia, wierzchnia) z zasłoniętymi trójkątami i cieniem */
static void rd_szafa(Szafa *z) {
  memcpy(z->key, rd, 8); rd += 8; rdV3(z->piv, NBONES); int n = z->w.nparts = (int)rd32(); z->p = (Part *)calloc((size_t)n, sizeof(Part)); KxWearPart *w = z->w.part = (KxWearPart *)calloc((size_t)n, sizeof(KxWearPart));
  for (int i = 0; i < n; i++, w++) {
    memcpy(w->name, rd, 12); rd += 12; w->place = rd[0]; w->order = rd[1]; w->states = rd[2]; w->press = rd[3]; rd += 4; Part *p = &z->p[i]; rd_part(p); skin_joints(p, z->piv);
    w->nv = p->nv; w->shade = p->sh; w->pos[0] = p->pos; w->nrm[0] = p->nrm; for (int k = 0; k < 3; k++) { w->ix[k] = p->ix[k]; w->ni[k] = p->ni[k]; }
    for (int u = 1; u < w->states; u++) {
      int16_t *a = (int16_t *)rd16(p->nv, 3), *b = (int16_t *)rd16(p->nv, 3); int8_t *c = (int8_t *)malloc((size_t)p->nv * 3 + 1);
      for (int k = 0; k < p->nv * 3; k++) { a[k] = (int16_t)(a[k] + p->pos[k]); c[k] = (int8_t)(b[k] + p->nrm[k]); } free(b); w->pos[u] = a; w->nrm[u] = c;
    }
  }
  z->w.npairs = (int)rd32(); z->w.pair = (KxWearPair *)calloc((size_t)z->w.npairs + 1, sizeof(KxWearPair));
  for (int i = 0; i < z->w.npairs; i++) { KxWearPair *q = &z->w.pair[i]; q->in = rd[0]; q->out = rd[1]; rd += 2; const KxWearPart *p = &z->w.part[q->in]; for (int k = 0; k < 3; k++) { size_t b = (size_t)(p->ni[k] / 3 + 7) / 8; uint8_t *h = (uint8_t *)malloc(b + 1); memcpy(h, rd, b); rd += b; q->hide[k] = h; } q->shade = (uint8_t *)rd8(p->nv, 1); }
}
static int szafaCala; /* 1 = strój bez wycinania zasłoniętych miejsc (tylko dla sprawdzianu dziur) */
static int szafa_zloz(Outfit *o, const char *key) { /* "m1=kosz+krawat+mar" -> gotowy strój */
  const char *e = strchr(key, '='); int s = 0; if (!e) return 0; while (s < nSz && (strlen(SZ[s].key) != (size_t)(e - key) || strncmp(SZ[s].key, key, (size_t)(e - key)))) s++; if (s == nSz) return 0;
  Szafa *z = &SZ[s]; uint8_t sel[KXWE_MAX]; int n = kxwe_parse(&z->w, "skora+buty+spodnie", e + 1, sel); KxWorn w; if (n < 0 || !(szafaCala ? kxwe_compose_all : kxwe_compose)(&z->w, sel, n, &w)) return 0;
  memset(o, 0, sizeof *o); snprintf(o->key, sizeof o->key, "%s", key); memcpy(o->piv, z->piv, sizeof o->piv); Part *p = &o->p; size_t nv = (size_t)(p->nv = w.nv);
  p->pos = (int16_t *)malloc(nv * 6); p->uv = (int16_t *)malloc(nv * 4); p->nrm = (int8_t *)malloc(nv * 3); p->s4 = (uint8_t *)malloc(nv * 4); uint8_t **c[] = {&p->slot, &p->fab, &p->lay, &p->b0, &p->b1, &p->b2, &p->w2, &p->ed}; for (int k = 0; k < 8; k++) *c[k] = (uint8_t *)malloc(nv);
  for (int i = 0; i < w.nv; i++) {
    const Part *q = &z->p[w.part[i]]; const KxWearPart *r = &z->w.part[w.part[i]]; int v = w.src[i], u = w.state[i]; memcpy(p->pos + i * 3, r->pos[u] + v * 3, 6); memcpy(p->nrm + i * 3, r->nrm[u] + v * 3, 3); memcpy(p->uv + i * 2, q->uv + v * 2, 4); memcpy(p->s4 + i * 4, q->s4 + v * 4, 4);
    p->slot[i] = q->slot[v]; p->fab[i] = q->fab[v]; p->lay[i] = q->lay[v]; p->b0[i] = q->b0[v]; p->b1[i] = q->b1[v]; p->b2[i] = q->b2[v]; p->w2[i] = q->w2[v]; p->ed[i] = q->ed[v];
  }
  p->sh = w.shade; for (int k = 0; k < 3; k++) { p->ix[k] = w.ix[k]; p->ni[k] = w.ni[k]; } o->part = w.part; free(w.state); free(w.src);
  for (int i = 0; i < n; i++) { const char *a = z->w.part[sel[i]].name; int m = z->w.part[sel[i]].place;
    o->ma |= m == 3 ? WM_KOSZULA : m == 6 ? WM_KAMIZELKA : m == 7 ? WM_MARYNARKA : m == 9 ? WM_PLASZCZ : 0; if (!strcmp(a, "krawat")) o->ma |= WM_KRAWAT; if (!strcmp(a, "ogr")) o->ma |= WM_OGR; if (!strcmp(a, "szalik")) o->ma |= WM_SZALIK; if (!strcmp(a, "marr")) o->ma |= WM_ROZPIETA; if (!strcmp(a, "szelki")) o->ma |= WM_SZELKI; if (!strcmp(a, "szata")) o->ma |= WM_SZATA; }
  return 1;
}
static void outfit_free(Outfit *o) { Part *p = &o->p; void *q[] = {p->pos, p->uv, p->nrm, p->s4, p->slot, p->fab, p->lay, p->b0, p->b1, p->b2, p->w2, p->ed, p->sh, p->ix[0], p->ix[1], p->ix[2], o->part}; for (unsigned i = 0; i < sizeof q / sizeof q[0]; i++) free(q[i]); memset(o, 0, sizeof *o); }
#define MAXOUTF 256
static int heroOutf = -1; /* strój składany w przymierzalni: jedno miejsce, wymieniane przy każdej zmianie */
static int outfit_find(const char *key) {
  for (int i = 0; i < nOutf; i++) if (i != heroOutf && !strcmp(OUTF[i].key, key)) return i;
  if (nOutf < MAXOUTF && szafa_zloz(&OUTF[nOutf], key)) return nOutf++;
  return -1;
}
/* opis dłoni z pliku jest w układzie chwytu (palce ku -z, kciuk ku +y, wnętrze ku -x), tu przechodzi do układu ciała */
static V3 grip2body(V3 d) { return v3(-d.x, d.z, d.y); }
static void rd_hand(Hand *h) {
  memcpy(h->key, rd, 8); rd += 8; float in[210]; memcpy(in, rd, sizeof in); rd += sizeof in; h->gc = v3(in[0], in[1], in[2]); float *o = h->f;
  for (int i = 0; i < 17 * 3 + 4; i++) { const float *q = in + 3 + i * 3; V3 v = grip2body(v3(q[0], q[1], q[2])); if (i < 34) v = v3add(v, h->gc); o[i * 3] = v.x; o[i * 3 + 1] = v.y; o[i * 3 + 2] = v.z; } /* stawy, końce kości, osie zginania, cztery osie dłoni */
  h->g = (KxHandRig){HAND_NB, HAND_PAR, (const float (*)[3])o, (const float (*)[3])(o + 51), (const float (*)[3])(o + 102), o + 153, o + 156, o + 159, o + 162, o + 165, o + 186, in[209]};
  memcpy(o + 165, in + 171, 38 * sizeof(float));
  h->size = v3len(v3sub(v3(o[24], o[25], o[26]), v3(o[3], o[4], o[5]))) / (v3len(v3(HAND_PIV[8][0] - HAND_PIV[1][0], HAND_PIV[8][1] - HAND_PIV[1][1], HAND_PIV[8][2] - HAND_PIV[1][2])) / 1.75f);
  const KxHandPose *w = &HAND_POSE[HP_KOLO]; float q[4] = {-w->r[0], -w->r[1], -w->r[2], w->r[3]}; /* wieniec: środek rury i jej kierunek widziane z dłoni */
  h->wheel.c = v3add(h->gc, grip2body(v3mul(kxq_rot(q, v3(-w->p[0], -w->p[1], -w->p[2])), h->size / 1.75f))); h->wheel.y = grip2body(kxq_rot(q, v3(0, 1, 0))); memcpy(h->wheel.a, HAND_ANG[HP_KOLO], sizeof h->wheel.a);
}
static const KxBarGrip *bar_grip(Hand *h, float r, int diag) { /* chwyt pręta: palce policzone z dotyku raz na grubość; diag = po skosie przez dłoń */
  int k = (int)(r * 1000 / 0.8f + 0.5f); k = k < 1 ? 1 : k > 25 ? 25 : k;
  if (!h->barOk[diag][k]) { h->barOk[diag][k] = 1; kxsk_bar(&h->g, k * 0.0008f, 0.0084f * h->size, diag ? 0.55f : 0, &h->bar[diag][k]); }
  return &h->bar[diag][k];
}
#define RD(x) ((x) * 0.01745329f)
static const float CIG[KXSK_ANG] = {RD(6), RD(-12), RD(-12), RD(10), RD(16), RD(2), RD(22), RD(20), RD(10), RD(-1), RD(26), RD(24), RD(12), RD(-2), RD(40), RD(48), RD(26), RD(-4), RD(44), RD(52), RD(28)};
static void hand_points(Hand *h) {
  KxHandPose p; memset(&p, 0, sizeof p); M4 b[30], I = m4_identity(); const KxHandRig *g = &h->g;
#define AT(bone, t) m4_point(b[(bone) - 2], v3(g->piv[bone][0] * (1 - (t)) + g->tail[bone][0] * (t), g->piv[bone][1] * (1 - (t)) + g->tail[bone][1] * (t), g->piv[bone][2] * (1 - (t)) + g->tail[bone][2] * (t)))
  kxsk_pose(g, KXSK_PINCH, &p); kxsk_fingers(g, &p, &I, 0, b); h->pinch = v3mul(v3add(AT(4, 0.75f), AT(7, 0.75f)), 0.5f);
  kxsk_pose(g, CIG, &p); kxsk_fingers(g, &p, &I, 0, b); h->cig = v3mul(v3add(AT(6, 0.8f), AT(9, 0.7f)), 0.5f); h->cigD = v3norm(v3add(m4_dir(b[4], v3(-g->pn[0], -g->pn[1], -g->pn[2])), m4_dir(b[7], v3(-g->pn[0], -g->pn[1], -g->pn[2]))));
#undef AT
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
enum { SL_SKIN, SL_HAIR, SL_TOP, SL_TOP2, SL_TIE, SL_SHIRT, SL_PANTS, SL_SHOES, SL_BLACK, SL_METAL, SL_EYE, SL_TEETH, SL_WHITE, SL_HAT, SL_BAND, SL_EMBER, SL_WOOD, SL_RED, SL_COAT, SL_N };
typedef struct { uint32_t col[SL_N]; uint32_t skin; float hairTone; int cloth; float clothUv, clothK; struct { int l; float uv, k; } cl[4]; /* tkanina marynarki, kamizelki, spodni, płaszcza */ int tie, denim, glove; /* krawat we wzorek, dżins, rękawiczki */ float wear, dirt; unsigned wseed; /* wytarcie i brud ubrania 0..1 */ } Pal;
/* barwniki sprzed wojny: im czystszy kolor w palecie, tym mocniej schodzi w stronę ciemnej, ciepłej wełny; biel zostaje bielą */
static uint32_t dye(uint32_t c, float k) {
  float r = (float)((c >> 16) & 255), g = (float)((c >> 8) & 255), b = (float)(c & 255), l = r * 0.35f + g * 0.45f + b * 0.20f;
  float mx = fmaxf(r, fmaxf(g, b)), sat = mx > 1 ? (mx - fminf(r, fminf(g, b))) / mx : 0, q = fminf(0.85f, k + sat * 0.34f), d = 1 - 0.30f * fminf(1, sat * 1.6f) * k * 2;
  r = (r + (l - r) * q) * d; g = (g + (l - g) * q) * d * 0.985f; b = (b + (l - b) * q) * d * 0.95f;
  return 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
}

static void palette(const CharParam *p, const Outfit *of, Pal *o) {
  unsigned ma = of ? of->ma : 0;
  int vest = p->top == TOP_VEST, shirt = p->top == TOP_SHIRT, female = p->top == TOP_DRESS || (p->top == TOP_APRON && p->longhair);
  uint32_t *c = o->col;
  /* odcień skóry mnoży teksturę twarzy (ta ma barwę jasnej cery) */
  o->skin = p->skin == SK2 ? 0xFFB2A08C : p->skin == SK3 ? 0xFFDADACC : p->skin == SK ? 0xFFE6F0F0 : 0xFFE4E6D2;
  if (p->tint) o->skin = p->tint;
  c[SL_SKIN] = o->skin; { uint32_t h = p->hair; int g = (int)(lum(h) * 255); float q = 0.34f; /* włosy mają mało nasyconą barwę: ryży to miedź, nie pomarańcza */
    c[SL_HAIR] = 0xFF000000u | (uint32_t)(((h >> 16) & 255) * (1 - q) + g * q * 1.10f) << 16 | (uint32_t)(((h >> 8) & 255) * (1 - q) + g * q) << 8 | (uint32_t)((h & 255) * (1 - q) + g * q * 0.86f); }
  c[SL_TOP] = vest && lum(p->topc) > 0.62f ? p->top2 : p->topc;
  c[SL_TOP2] = p->top == TOP_SUIT ? shade(p->topc, 0.92f) : p->top == TOP_UNIFORM ? shade(p->topc, 0.8f) : p->top == TOP_CASSOCK ? 0xFF2A2030 : shirt ? 0xFF3A2418 : p->top == TOP_BARE ? 0xFFF0F0F0 : p->top2;
  if (p->top == TOP_APRON && !female) c[SL_TOP] = 0xFFECE8E0;
  if (one_of(p, " mama helena ")) c[SL_TOP2] = 0xFFEDE8DE;
  c[SL_TIE] = p->tie ? p->tie : shirt ? 0xFFA82A2A : p->top == TOP_BARE ? 0xFF8A1A1A : 0xFF141216;
  c[SL_SHIRT] = p->shirt ? p->shirt : 0xFFE8E4DA;
  c[SL_PANTS] = p->pants; c[SL_SHOES] = p->shoes == BLK ? 0xFF1E1816 : p->shoes;
  c[SL_BLACK] = 0xFF17130F; c[SL_METAL] = one_of(p, " gliniarz gliniarz2 gliniarz3 gliniarz4 ") ? 0xFFA2A4AA : 0xFFDDB65C; c[SL_EYE] = 0xFFFFFFFF; c[SL_TEETH] = 0xFFD8CCB4;
  c[SL_WHITE] = 0xFFF2EFE8; c[SL_HAT] = p->hat == HAT_TOQUE ? 0xFFF2F2F2 : p->hatc; c[SL_BAND] = p->band ? p->band : shade(p->hatc, 0.5f);
  c[SL_EMBER] = 0xFFFF7A30; c[SL_WOOD] = 0xFF4A2C1A; c[SL_RED] = 0xFF8A3A34;
  c[SL_COAT] = p->topc;
  if (ma) { /* strój z części: każda ma własną barwę */
    if (shirt) c[SL_SHIRT] = p->topc;
    if (vest) c[SL_TOP2] = c[SL_TOP];
    if (ma & WM_PLASZCZ) c[SL_TOP] = p->pants;
    if (ma & WM_SZALIK && !p->tie) c[SL_TIE] = 0xFF5E564A;
    if (p->coat) { c[SL_COAT] = p->coat; c[SL_TOP] = p->topc; }
    if (p->vest) c[SL_TOP2] = p->vest;
  }
  { static const uint8_t S[] = {SL_TOP, SL_TOP2, SL_PANTS, SL_HAT, SL_BAND, SL_TIE, SL_COAT};
    for (int i = 0; i < 7; i++) c[S[i]] = dye(c[S[i]], S[i] == SL_TIE ? 0.34f : female ? 0.34f : 0.42f); if (ma) c[SL_SHIRT] = dye(c[SL_SHIRT], 0.34f); }
  int r = (int)((p->hair >> 16) & 255), b = (int)(p->hair & 255);
  float l = lum(p->hair); if (l > 0.5f) c[SL_HAIR] = shade(c[SL_HAIR], 1 - 0.55f * (l - 0.5f)); /* siwizna, nie biała farba */
  o->hairTone = r - b > 0x28 ? fminf(0.5f, 0.08f + l * 0.75f) : l < 0.25f ? 0.04f : 0.5f + fminf(0.42f, l * 0.42f);
  o->cloth = L_CLOTH; o->clothUv = 6; o->clothK = 1.05f;
  if (female) { o->cloth = L_LINEN; o->clothUv = 8; }
  if (p->top == TOP_UNIFORM || p->top == TOP_CASSOCK) { o->cloth = L_LINEN; o->clothUv = 9; o->clothK = 0.95f; } /* gładka, gęsta wełna mundurowa */
  if (one_of(p, " don zbir lucky sal nico fabrizio kane ")) { o->cloth = L_PINSTRIPE; o->clothUv = 3.6f; o->clothK = 1.35f; }
  if (one_of(p, " walsh santo russo paddy elegant pan3 menel sean ")) { o->cloth = L_HERRINGBONE; o->clothUv = 5; o->clothK = 1.15f; }
  if (one_of(p, " feliks pan2 gino agent mafioso bronek pan ")) { o->cloth = L_TWEED; o->clothUv = 5; o->clothK = 1.15f; }
  if (p->cloth) {
    static const struct { int l; float uv, k; } W[6] = {{0}, {L_CLOTH, 6, 1.05f}, {L_PINSTRIPE, 3.6f, 1.35f}, {L_HERRINGBONE, 5, 1.15f}, {L_TWEED, 5, 1.15f}, {L_LINEN, 8, 1.05f}};
    o->cloth = W[p->cloth].l; o->clothUv = W[p->cloth].uv; o->clothK = W[p->cloth].k;
    for (int i = 0; i < 4; i++) { int w = p->wz[i] ? p->wz[i] : p->cloth; o->cl[i].l = W[w].l; o->cl[i].uv = W[w].uv; o->cl[i].k = W[w].k; }
  } else for (int i = 0; i < 4; i++) { o->cl[i].l = o->cloth; o->cl[i].uv = o->clothUv; o->cl[i].k = o->clothK; }
  o->tie = lum(c[SL_TIE]) > 0.085f && ((c[SL_TIE] >> 9 ^ c[SL_TIE] >> 2 ^ c[SL_TIE] >> 17) & 3) != 0 && p->top != TOP_BARE; /* co czwarty gładki, czarny zawsze */
  o->denim = p->denim; o->glove = one_of(p, " hale "); o->wear = p->wear; o->dirt = p->dirt; o->wseed = (p->topc * 2654435761u) ^ (p->hair * 40503u) ^ p->pants;
  if (one_of(p, " robotnik robotnik2 dokowiec bronek paddy gino mickey ")) { o->wear = 0.6f; o->dirt = 0.6f; }
  if (one_of(p, " menel ")) { o->wear = 1; o->dirt = 0.9f; }
  if (one_of(p, " zbir2 tom wujek_w bosman marynarz triada gazeciarz janek ")) { o->wear = 0.6f; o->dirt = 0.25f; }
}

/* ślady noszenia: kurz na nogawkach i butach, smar na brzuchu i udach, jaśniejsze, wytarte kolana, łokcie i brzegi rękawów */
static float blot(V3 p, float f, unsigned s) { float a = (float)(s & 255) * 0.31f, b = (float)(s >> 8 & 255) * 0.17f; return 0.5f + 0.25f * sinf(p.x * f + a + 2.1f * sinf(p.y * f * 0.7f + b)) + 0.25f * sinf(p.y * f * 1.3f + b + 1.7f * sinf(p.z * f * 0.9f + a)); }
static uint32_t worn(uint32_t c, V3 q, int bone, int s, const Pal *pal) {
  if (s != SL_TOP && s != SL_PANTS && s != SL_SHOES && s != SL_SHIRT && s != SL_TOP2 && s != SL_HAT && s != SL_COAT) return c;
  float n = blot(q, 34, pal->wseed), m = blot(q, 78, pal->wseed >> 5), leg = fminf(1, fmaxf(0, (0.17f - q.y) / 0.15f)), d = pal->dirt, w = pal->wear;
  float dust = d * leg * (0.35f + 0.65f * n), grease = s == SL_HAT ? 0 : fminf(0.34f, d * fmaxf(0, n * m - 0.40f) * 1.5f * (s == SL_TOP ? 0.55f : 1) * (q.y > 0.26f && q.y < 0.62f ? 1 : 0.4f)), rub = 0;
  { float kn = 1 - fabsf(q.y - 0.265f) / 0.045f; if ((bone == B_SHIN_L || bone == B_SHIN_R || bone == B_LEG_L || bone == B_LEG_R) && q.z > 0.0f && kn > 0) rub = kn; }
  if (bone == B_FORE_L || bone == B_FORE_R) rub = fmaxf(rub, 0.6f * m);
  float k = 1 + 0.42f * w * rub - 0.07f * w * (n - 0.5f) - 0.55f * grease; float r = (float)((c >> 16) & 255) * k, g = (float)((c >> 8) & 255) * k, b = (float)(c & 255) * k, u = fminf(0.62f, dust * 0.62f + 0.05f * w * m);
  r += (118 - r) * u; g += (106 - g) * u; b += (88 - b) * u; /* kurz drogi */
  return 0xFF000000u | (uint32_t)fminf(255, fmaxf(0, r)) << 16 | (uint32_t)fminf(255, fmaxf(0, g)) << 8 | (uint32_t)fminf(255, fmaxf(0, b));
}

static void put_vert(Vert *v, const Part *p, int i, const Pal *pal) {
  int s = p->slot[i], f = p->fab[i];
  uint32_t c = pal->col[s < SL_N ? s : 0];
  float k = p->sh[i] / 255.0f, uvs = 1;
  int L = L_CLOTH;
  switch (f) {
    case FB_SKIN: L = L_SKIN; k = 0.30f + 0.70f * k; /* tak samo jak głowa: jedna skóra */ if (pal->glove && (p->b1[i] == B_HAND_L || p->b1[i] == B_HAND_R || p->b1[i] >= B_FING_L)) { L = L_LEATHER; uvs = 9; c = 0xFF3A2E28; k *= 1.4f; } break;
    case FB_MAIN: if (pal->denim && s == SL_PANTS) { L = L_DENIM; uvs = 7; k *= 1.25f; break; } L = s == SL_HAT ? ((lum(c) > 0.12f || pal->cloth == L_LINEN) && pal->cloth != L_PINSTRIPE ? pal->cloth : L_CLOTH) : pal->cl[s == SL_TOP2 ? 1 : s == SL_PANTS ? 2 : s == SL_COAT ? 3 : 0].l; if (lum(c) > 0.62f) { L = L_LINEN; uvs = 7; k *= 1.05f; break; } { int q = s == SL_TOP2 ? 1 : s == SL_PANTS ? 2 : s == SL_COAT ? 3 : 0; uvs = L == L_CLOTH ? 6 : pal->cl[q].uv; k *= L == L_CLOTH ? 1.05f : pal->cl[q].k; } break;
    case FB_PLAIN: uvs = 6; if (lum(c) > 0.62f) { L = L_LINEN; uvs = 7; } break;
    case FB_FINE: L = L_LINEN; uvs = 9; k *= 1.06f; if (s == SL_TIE && pal->tie) { L = L_TIE; k *= 1.15f; } break;
    case FB_LEATHER: L = L_LEATHER; uvs = 9; if (s == SL_SHOES || s == SL_BLACK) k *= s == SL_BLACK ? 0.72f : 1.6f; if (s == SL_WHITE) L = L_WHITE; break;
    case FB_METAL: L = ((c >> 16) & 255) < (c & 255) + 24 ? L_CHROME : L_BRASS; break;
    case FB_HAIR: L = L_HAIR; k *= 1.15f; break;
    case FB_EYE: L = L_EYES; break;
  }
  if (s == SL_TEETH || s == SL_EMBER || s == SL_RED) L = L_WHITE;
  if (pal->wear + pal->dirt > 0 && (f == FB_MAIN || f == FB_PLAIN || f == FB_LEATHER || f == FB_FINE)) c = worn(c, v3(p->pos[i * 3] * PQ, p->pos[i * 3 + 1] * PQ, p->pos[i * 3 + 2] * PQ), p->b0[i], s, pal);
  c = shade(c, k);
  for (int a = 0; a < 3; a++) { v->p[a] = p->pos[i * 3 + a] * PQ; v->n[a] = p->nrm[i * 3 + a] / 127.0f; }
  v->uv[0] = p->uv[i * 2] / 4096.0f * uvs; v->uv[1] = p->uv[i * 2 + 1] / 4096.0f * uvs * (f >= FB_HAIR && f <= FB_FACE ? 1 : -1); v->uv[2] = VERT_LAYER(L, p->lay[i]);
  v->c[0] = (uint8_t)(c >> 16); v->c[1] = (uint8_t)(c >> 8); v->c[2] = (uint8_t)c;
  v->c[3] = s == SL_EMBER ? 200 : f == FB_HAIR ? p->ed[i] : 0; /* włosy: próg rozcinający brzeg na kosmyki */
  v->bone = p->b1[i]; v->bone2 = p->b2[i]; v->w2 = p->w2[i]; v->flags = 0;
}

static void build_type(int t) {
  HType *h = &HT[t];
  const Part *o = &OUTF[h->outfit].p, *a = &h->acc;
  Pal pal;
  palette(cparam(t), &OUTF[h->outfit], &pal); pal.denim = (OUTF[h->outfit].ma & WM_OGR) != 0;
  int nv = nHV + o->nv + a->nv;
  Vert *v = (Vert *)malloc(sizeof(Vert) * (size_t)nv); uint8_t *s4 = (uint8_t *)calloc((size_t)nv, 4); memcpy(s4 + nHV * 4, o->s4, (size_t)o->nv * 4); memcpy(s4 + (nHV + o->nv) * 4, a->s4, (size_t)a->nv * 4);
  for (int i = 0; i < nHV; i++) { s4[i * 4] = (uint8_t)((i + 1) & 255); s4[i * 4 + 1] = (uint8_t)((i + 1) >> 8); } /* numer kształtu mimiki (r_face) */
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
  for (int r = 0; r < nHR; r++) { const int16_t *hp = h->hpos + HRING[r] * 3; for (int i = 0; i < o->nv; i++) if (o->fab[i] == FB_SKIN && o->pos[i * 3] == hp[0] && o->pos[i * 3 + 1] == hp[1] && o->pos[i * 3 + 2] == hp[2]) { /* szew szyi: barwa i światło wprost z tułowia, także po zmianie stroju */
    Vert *q = &v[HRING[r]], *s = &v[nHV + i]; memcpy(q->c, s->c, 3); memcpy(q->n, s->n, sizeof q->n); q->bone = s->bone; q->bone2 = s->bone2; q->w2 = s->w2; break; } }
  uint16_t *ix[3];
  int ni[3];
  for (int k = 0; k < 3; k++) {
    ni[k] = HNI[k] + o->ni[k] + a->ni[k];
    uint16_t *q = ix[k] = (uint16_t *)malloc(2 * (size_t)ni[k]);
    memcpy(q, HIX[k], 2 * (size_t)HNI[k]); q += HNI[k];
    for (int i = 0; i < o->ni[k]; i++) *q++ = (uint16_t)(o->ix[k][i] + nHV);
    for (int i = 0; i < a->ni[k]; i++) *q++ = (uint16_t)(a->ix[k][i] + nHV + o->nv);
  }
  gm_upload_lods(h->lod, 3, v, nv, (const uint16_t *const *)ix, ni, s4);
  for (int k = 0; k < 3; k++) free(ix[k]);
  free(v); free(s4);
}

/* rękaw: trójkąty części przypięte do podanych kości, przekształcone macierzą (ręce w widoku z oczu) */
static void part_tris(MB *out, const Part *p, const Pal *pal, int lod, unsigned mask, float minY, int setBone, M4 tf, int mirror) {
  for (int i = 0; i + 2 < p->ni[lod]; i += 3) {
    int a[3], ok = 1;
    for (int k = 0; k < 3; k++) {
      a[k] = p->ix[lod][i + (mirror ? 2 - k : k)];
      int b = p->b0[a[k]];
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
/* skóra dłoni i przedramienia w pozie kości, liczona procesorem (ikona pięści); lewej dłoni nie ma: to odbicie prawej */
static void hand_tris(MB *out, const Part *p, const Pal *pal, const M4 *bones, M4 tf) {
  for (int i = 0; i + 2 < p->ni[0]; i += 3) {
    int ok = 1; for (int k = 0; k < 3; k++) { int v = p->ix[0][i + k], b = p->b0[v]; if (p->fab[v] != FB_SKIN || !(b == B_HAND_R || b == B_FORE_R || b == B_HALF + 5 || b >= B_FING_R)) ok = 0; }
    if (!ok) continue;
    Vert *v = mb_push(out, 3);
    for (int k = 0; k < 3; k++) {
      int a = p->ix[0][i + k]; put_vert(&v[k], p, a, pal); const uint8_t *s = p->s4 + a * 4; int b[4] = {p->b1[a], p->b2[a], s[0], s[1]}; float w[4] = {(float)(255 - p->w2[a] - s[2] - s[3]), p->w2[a], s[2], s[3]};
      V3 q = v3(v[k].p[0], v[k].p[1], v[k].p[2]), n = v3(v[k].n[0], v[k].n[1], v[k].n[2]), Q = v3(0, 0, 0), N = Q; for (int m = 0; m < 4; m++) if (w[m] > 0) { Q = v3add(Q, v3mul(m4_point(bones[b[m]], q), w[m] / 255)); N = v3add(N, v3mul(m4_dir(bones[b[m]], n), w[m])); }
      Q = m4_point(tf, Q); N = v3norm(m4_dir(tf, N)); v[k].p[0] = Q.x; v[k].p[1] = Q.y; v[k].p[2] = Q.z; v[k].n[0] = N.x; v[k].n[1] = N.y; v[k].n[2] = N.z; v[k].bone = v[k].bone2 = v[k].w2 = 0;
    }
  }
}
/* rękaw postaci w układzie chwytu: środek dłoni w (0,0,0), palce ku -z, kciuk ku +y; left: odbity. fist: do tego zaciśnięta dłoń (prawa) */
void human_sleeve_mesh(int type, int left, int fist, float scale, MB *out) {
  if (type < 0 || type >= NTYPES || !OUTF) return;
  HType *h = &HT[type]; const Hand *d = &HD[h->hand]; const Part *o = &OUTF[h->outfit].p;
  Pal pal;
  palette(cparam(type), &OUTF[h->outfit], &pal);
  /* spoczynek: ramię w dół (-y) -> przód (-z), kciuk z przodu (+z) -> +y, prawa strona postaci (-x) -> prawa kamery */
  M4 flip = m4_mul(m4_scale(scale, scale, scale), m4_mul(m4_mul(m4_rotx(1.5707963f), m4_roty(3.1415927f)), m4_translate(left ? d->gc.x : -d->gc.x, -d->gc.y, -d->gc.z)));
  if (fist && !left) {
    M4 b[NSKIN]; KxHandPose p; memset(&p, 0, sizeof p); for (int i = 0; i < NSKIN; i++) b[i] = m4_identity();
    kxsk_pose(&d->g, KXSK_FIST, &p); kxsk_fingers(&d->g, &p, &b[0], 0, &b[B_FING_R]); hand_tris(out, o, &pal, b, flip);
  }
  /* cały rękaw aż pod bark: przy wyprostowanej ręce nie widać uciętego końca */
  part_tris(out, o, &pal, 0, 1u << B_ARM_R | 1u << B_FORE_R | 1u << B_HAND_R, h->piv[B_ARM_R].y - 0.03f, 0, flip, left);
}

float human_elbow_at(int type, float scale) { return (HT[type].piv[B_FORE_R].y - HD[HT[type].hand].gc.y) * scale; } /* łokieć w siatce rękawa (oś z) */

/* broń w dłoniach postaci: model z widoku z oczu w prawdziwej skali, układ broni */
static GMesh GUNM[4][2];
static const GMesh *gun_mesh(int w, int lo) {
  GMesh *g = &GUNM[w][lo]; if (g->vao) return g;
  MB m, t; mb_init(&m); mb_init(&t); weapon_model(lo ? w | 16 : w, &m); mb_append_tf(&t, &m, m4_scale(1 / 1.75f, 1 / 1.75f, 1 / 1.75f)); *g = gm_upload(&t); mb_free(&m); mb_free(&t); return g;
}
static void mirror_x(M4 *m) { m->m[1] = -m->m[1]; m->m[2] = -m->m[2]; m->m[4] = -m->m[4]; m->m[8] = -m->m[8]; m->m[12] = -m->m[12]; }
static M4 rigid_inv(const M4 *a) {
  const float *m = a->m; M4 r = m4_identity(); for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) r.m[c * 4 + k] = m[k * 4 + c];
  for (int k = 0; k < 3; k++) r.m[12 + k] = -(m[k * 4] * m[12] + m[k * 4 + 1] * m[13] + m[k * 4 + 2] * m[14]);
  return r;
}
/* kość dłoni względem broni dla chwytu hp z chwyty.h (układ broni w jednostkach ciała) */
static M4 hold_mat(const Hand *h, int hp, int left) {
  const KxHandPose *q = &HAND_POSE[hp]; M4 b = m4_identity(), r = kxq_mat(q->r, v3(0, 0, 0)); b.m[0] = -1; b.m[5] = b.m[10] = 0; b.m[6] = 1; b.m[9] = 1;
  for (int k = 0; k < 3; k++) r.m[12 + k] = q->p[k] / 1.75f;
  r = m4_mul(r, m4_mul(b, m4_translate(-h->gc.x, -h->gc.y, -h->gc.z))); if (left) mirror_x(&r);
  return r;
}
/* wszystkie kości skóry z 24 kości ciała i kątów palców; bez palców (NULL = dłoń rozluźniona) zwraca B_FING_L */
static int skin_bones(const HType *h, M4 *b, const float (*ang)[KXSK_ANG]) {
  const V3 *pv = h->piv; const Hand *H = &HD[h->hand];
  for (int k = 0; k < 2; k++) { const KxArmBones *a = &ARMB[k]; kxsk_arm_plane(b, pv, *a); kxsk_shoulder_skin(b, pv, *a, &b[B_CLAV(k)], &b[B_FAN + k * KXSK_FAN]); kxsk_twist(&b[a->fore], &b[a->hand], pv[a->fore], pv[a->hand], &b[B_TWIST + 2 * k], &b[B_TWIST + 2 * k + 1]); }
  for (int l = 0; l < 4; l++) for (int j = l < 2; j < 3; j++) { int c = LIMB[l][j + 1]; b[B_HALF + l * 3 + j] = kxsk_half(l < 2 && j == 2 ? &b[B_TWIST + 2 * l + 1] : &b[LIMB[l][j]], &b[c], pv[c]); }
  b[B_EYE_L] = b[B_EYE_R] = b[B_HEAD];
  if (!ang) return B_FING_L;
  for (int k = 0; k < 2; k++) { KxHandPose p; kxsk_pose(&H->g, ang[k], &p); kxsk_fingers(&H->g, &p, &b[ARMB[k].hand], !k, &b[k ? B_FING_R : B_FING_L]); }
  return NSKIN;
}
/* kończyna l (0, 1 ręce, 2, 3 nogi) razem z palcami i półobrotami idzie za jedną macierzą: chowa się w tułowiu */
static void hide_limb(M4 *b, int l, const M4 *m) {
  for (int j = 0; j < 3; j++) b[LIMB[l][j + 1]] = b[B_HALF + l * 3 + j] = *m;
  if (l < 2) { b[B_CLAV(l)] = b[B_CHEST]; for (int i = 0; i < KXSK_FAN; i++) b[B_FAN + l * KXSK_FAN + i] = *m; b[B_TWIST + 2 * l] = b[B_TWIST + 2 * l + 1] = *m; for (int i = 0; i < 30; i++) b[(l ? B_FING_R : B_FING_L) + i] = *m; }
}
static void draw_skin(const GMesh *g, const M4 *model, const M4 *b, int nb, uint32_t tint) { r_draw_skin(g, model, b, nb, B_FING_R, B_HAND_L, B_HAND_R, tint); }
/* palce dochodzą do pozy w czasie; zwraca, czy różnią się od rozluźnionych na tyle, żeby je w ogóle liczyć */
static int fingers(HumanAnim *st, float (*a)[KXSK_ANG]) {
  if (st) {
    float dt = g_time + 1 - st->haT; if (st->haT <= 0 || dt < 0 || dt > 0.5f) memcpy(st->ha, a, sizeof st->ha); else for (int k = 0; k < 2; k++) kxsk_follow(st->ha[k], a[k], dt, 17);
    st->haT = g_time + 1; memcpy(a, st->ha, sizeof st->ha);
  }
  for (int k = 0; k < 2; k++) for (int i = 0; i < KXSK_ANG; i++) if (fabsf(a[k][i] - KXSK_RELAX[i]) > 0.02f) return 1;
  return 0;
}

/* grupa ruchu: z niej losowany jest chód, postawa i gesty */
#include "twarz.h"
int human_group(int t) {
  static const char *const G[HG_COUNT] = {"", " zbir zbir2 mafioso ochroniarz triada dokowiec bokser bokser2 marynarz bosman gino sean ", " don kane lucky sal russo silvio walsh kessler ", " feliks fabrizio sedzia mickey bronek ",
    " lucia pani pani2 pani3 dolores flapper zoska ", " helena mama ", " gazeciarz ", "", " doyle gliniarz gliniarz2 gliniarz3 gliniarz4 agent ", " robotnik robotnik2 piekarz kelner barman santo janek paddy ", " menel "};
  if (t >= NCP) return VP[t - NCP].group;
  char k[32]; snprintf(k, sizeof k, " %s ", CP[t].name);
  for (int g = 1; g < HG_COUNT; g++) if (strstr(G[g], k)) return g;
  return CP[t].child ? HG_KID : CP[t].top == TOP_DRESS ? HG_LADY : CP[t].build >= 2 ? HG_FAT : HG_MAN;
}
const V3 *human_pivots(int type, float *scale) { if (scale) *scale = HT[type].scale; return HT[type].piv; }

static Part HERO_ACC[2]; static int heroAcc; /* ta sama głowa bohatera w kaszkiecie i bez nakrycia */
static int hand_of(int outfit) { const char *k = OUTF[outfit].key; for (int g = 0; g < nHand; g++) { size_t n = strlen(HD[g].key); if (!strncmp(k, HD[g].key, n) && (k[n] == '_' || k[n] == '=')) return g; } return 0; }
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
  nHR = (int)rd32(); HRING = (uint16_t *)rd16(nHR, 1);
  OUTF = (Outfit *)calloc((size_t)(nOutf > MAXOUTF ? nOutf : MAXOUTF), sizeof(Outfit));
  for (int i = 0; i < nOutf; i++) { memcpy(OUTF[i].key, rd, 48); rd += 48; rdV3(OUTF[i].piv, NBONES); rd_part(&OUTF[i].p); skin_joints(&OUTF[i].p, OUTF[i].piv); }
  int ns = (int)rd32(); for (int i = 0; i < ns && nSz < 8; i++) rd_szafa(&SZ[nSz++]);
  int nz = (int)rd32(); const char *zest = (const char *)rd; rd += nz * 64;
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
    h->outfit = !(of >> 16) ? of : t >= 0 ? outfit_find(zest + (of & 0xFFFF) * 64) : 0; h->face = face;
    if (h->outfit < 0) { fprintf(stderr, "%s: nieznany strój %s\n", nm, zest + (of & 0xFFFF) * 64); h->outfit = 0; }
    rdV3(h->piv, NBONES);
    h->hpos = (int16_t *)rd16(nHV, 3); h->hnrm = (int8_t *)rd8(nHV, 3); h->hsh = (uint8_t *)rd8(nHV, 1);
    rd_part(&h->acc); skin_joints(&h->acc, h->piv);
    if (t < 0 && !strncmp(nm, "vincenzo_", 9)) { int k = nm[9] == 'n'; HERO_ACC[k] = h->acc; heroAcc |= 1 << k; }
    { float ex = 0; int en = 0; Part *q = &h->acc; for (int v = 0; v < q->nv; v++) if (q->fab[v] == FB_EYE) { int r = q->pos[v * 3] < 0; q->b1[v] = q->b2[v] = (uint8_t)(r ? B_EYE_R : B_EYE_L); q->w2[v] = 0; ex += fabsf(q->pos[v * 3] * PQ); en++; } h->eyeX = en ? ex / en : 0.0159f; }
    uint32_t hs = 2166136261u;
    for (const char *q = nm; *q; q++) hs = (hs ^ (uint8_t)*q) * 16777619u;
    h->scale = 0.985f + ((hs >> 8) & 255) / 255.0f * 0.035f; /* wzrost: każdy trochę inny */
    if (!strcmp(nm, "vincenzo")) h->scale = 1;
    h->blink = (hs & 1023) / 1023.0f * 7; h->seed = hs >> 3; h->cane = !strcmp(nm, "fabrizio") || !strcmp(nm, "kane") || !strcmp(nm, "elegant");
  }
  nHand = (int)rd32();
  for (int i = 0; i < nHand && i < 8; i++) { rd_hand(&HD[i]); hand_points(&HD[i]); }
  if (rd != rdEnd) fprintf(stderr, "ludzie.bin: niezgodny rozmiar\n");
  kx_jpg_free(b); face_load();
  for (int t = 0; t < NCP; t++) {
    if (!HT[t].hpos) { fprintf(stderr, "ludzie.bin: brak postaci %s\n", CP[t].name); continue; }
    HT[t].hand = hand_of(HT[t].outfit);
    build_type(t);
  }
}

/* ---------------------------------------------------------------- przechodnie składani z części
 * głowa mieszkańca + strój tej samej budowy + barwy z epoki; ziarno zawsze daje tę samą osobę */
#define KB(k) (1u << (k))
static const struct { const char *key; int top; unsigned kinds; int cold; } VO[] = { /* cold: 1 tylko na chłód, -1 tylko na ciepło; mężczyźni i chłopcy: zestaw części z szafy */
  {"m1=kosz+krawat+mar+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m1=kosz+krawat+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_THUG), 0}, {"m1=kosz+krawat+mar2+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_THUG), 0},
  {"m1=kosz+krawat+kam+mar+posz", TOP_SUIT, KB(VK_RICH) | KB(VK_CLERK), 0}, {"m1=kosz+krawat+kam+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_GENT) | KB(VK_CLERK), 0}, {"m1=kosz+krawat+kam+mar+poszk", TOP_SUIT, KB(VK_RICH), 0},
  {"m1=kosz+krawat+marr+pas", TOP_SUIT, KB(VK_CLERK) | KB(VK_GENT) | KB(VK_THUG), 0}, {"m1=kosz+krawat+kam+marr", TOP_SUIT, KB(VK_THUG) | KB(VK_CLERK), 0}, {"m1=koszo+marr+pas", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER), 0},
  {"m1=koszn+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER), 0}, {"m1=koszo+kam+marr", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 0}, {"m1=kosz+muszka+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0},
  {"m1=kosz+krawat+plaszcz", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_CLERK) | KB(VK_THUG), 1}, {"m1=kosz+krawat+plaszczp", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_THUG), 1}, {"m1=kosz+szalik+plaszcz", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_WORKER), 1},
  {"m1=golf+bosmanka", TOP_COAT, KB(VK_WORKER), 1}, {"m1=koszo+bosmanka", TOP_COAT, KB(VK_WORKER) | KB(VK_THUG), 1}, {"m1=golf+mar", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 1},
  {"m1=kosz+krawat+kam+dewizka", TOP_VEST, KB(VK_CLERK), -1}, {"m1=kosz+muszka+kam", TOP_VEST, KB(VK_CLERK), -1}, {"m1=koszro+kam", TOP_VEST, KB(VK_WORKER) | KB(VK_THUG), 0},
  {"m1=koszr+krawat+kam", TOP_VEST, KB(VK_CLERK) | KB(VK_THUG), -1}, {"m1=koszr+szelki", TOP_SHIRT, KB(VK_WORKER), 0}, {"m1=koszro+szelki", TOP_SHIRT, KB(VK_WORKER), -1},
  {"m1=kosz+pas", TOP_SHIRT, KB(VK_WORKER), 0}, {"m1=koszo+szelki", TOP_SHIRT, KB(VK_WORKER), -1}, {"m1=koszr+chustka+szelki", TOP_SHIRT, KB(VK_WORKER), 0},
  {"m1=koszr+ogr", TOP_SHIRT, KB(VK_WORKER), 0}, {"m1=koszr+krawat+szelki", TOP_SHIRT, KB(VK_CLERK), -1}, {"m1=golf+ogr", TOP_SHIRT, KB(VK_WORKER), 1},
  {"m2=kosz+krawat+mar+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m2=kosz+krawat+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK) | KB(VK_THUG), 0}, {"m2=kosz+krawat+mar2+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_RICH), 0},
  {"m2=kosz+krawat+kam+mar+posz", TOP_SUIT, KB(VK_RICH) | KB(VK_CLERK), 0}, {"m2=kosz+krawat+kam+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_GENT) | KB(VK_CLERK), 0}, {"m2=kosz+krawat+kam+mar+poszk", TOP_SUIT, KB(VK_RICH), 0},
  {"m2=kosz+krawat+marr+pas", TOP_SUIT, KB(VK_CLERK) | KB(VK_GENT) | KB(VK_THUG), 0}, {"m2=kosz+krawat+kam+marr", TOP_SUIT, KB(VK_THUG) | KB(VK_CLERK), 0}, {"m2=koszo+marr+pas", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER), 0},
  {"m2=koszn+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER), 0}, {"m2=koszo+kam+marr", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 0}, {"m2=kosz+muszka+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0},
  {"m2=kosz+krawat+plaszcz", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_CLERK) | KB(VK_THUG), 1}, {"m2=kosz+krawat+plaszczp", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK), 1}, {"m2=kosz+szalik+plaszcz", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_WORKER), 1},
  {"m2=golf+bosmanka", TOP_COAT, KB(VK_WORKER), 1}, {"m2=koszo+bosmanka", TOP_COAT, KB(VK_WORKER) | KB(VK_THUG), 1}, {"m2=golf+mar", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 1},
  {"m2=kosz+krawat+kam+dewizka", TOP_VEST, KB(VK_CLERK), -1}, {"m2=kosz+muszka+kam", TOP_VEST, KB(VK_CLERK), -1}, {"m2=koszro+kam", TOP_VEST, KB(VK_WORKER) | KB(VK_THUG), 0},
  {"m2=koszr+krawat+kam", TOP_VEST, KB(VK_CLERK) | KB(VK_THUG), -1}, {"m2=koszr+szelki", TOP_SHIRT, KB(VK_WORKER), 0}, {"m2=koszro+szelki", TOP_SHIRT, KB(VK_WORKER), -1},
  {"m2=kosz+pas", TOP_SHIRT, KB(VK_WORKER), 0}, {"m2=koszo+szelki", TOP_SHIRT, KB(VK_WORKER), -1}, {"m2=koszr+chustka+szelki", TOP_SHIRT, KB(VK_WORKER), 0},
  {"m2=koszr+ogr", TOP_SHIRT, KB(VK_WORKER), 0}, {"m2=koszr+krawat+szelki", TOP_SHIRT, KB(VK_CLERK), -1}, {"m2=golf+ogr", TOP_SHIRT, KB(VK_WORKER), 1},
  {"m0=kosz+krawat+mar+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m0=kosz+krawat+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0}, {"m0=kosz+krawat+mar2+posz", TOP_SUIT, KB(VK_GENT) | KB(VK_RICH), 0},
  {"m0=kosz+krawat+kam+mar+posz", TOP_SUIT, KB(VK_RICH) | KB(VK_CLERK), 0}, {"m0=kosz+krawat+kam+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_GENT) | KB(VK_CLERK), 0}, {"m0=kosz+krawat+kam+mar+poszk", TOP_SUIT, KB(VK_RICH), 0},
  {"m0=kosz+krawat+marr+pas", TOP_SUIT, KB(VK_CLERK) | KB(VK_GENT) | KB(VK_THUG), 0}, {"m0=kosz+krawat+kam+marr", TOP_SUIT, KB(VK_THUG) | KB(VK_CLERK), 0}, {"m0=koszo+marr+pas", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER), 0},
  {"m0=koszn+mar", TOP_SUIT, KB(VK_THUG) | KB(VK_WORKER) | KB(VK_BUM), 0}, {"m0=koszo+kam+marr", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 0}, {"m0=kosz+muszka+mar", TOP_SUIT, KB(VK_GENT) | KB(VK_CLERK), 0},
  {"m0=kosz+krawat+plaszcz", TOP_COAT, KB(VK_GENT) | KB(VK_RICH) | KB(VK_CLERK), 1}, {"m0=kosz+krawat+plaszczp", TOP_COAT, KB(VK_GENT) | KB(VK_CLERK), 1}, {"m0=kosz+szalik+plaszcz", TOP_COAT, KB(VK_BUM) | KB(VK_WORKER), 0},
  {"m0=golf+bosmanka", TOP_COAT, KB(VK_WORKER), 1}, {"m0=koszo+bosmanka", TOP_COAT, KB(VK_WORKER) | KB(VK_THUG), 1}, {"m0=golf+mar", TOP_SUIT, KB(VK_WORKER) | KB(VK_THUG), 1},
  {"m0=kosz+krawat+kam+dewizka", TOP_VEST, KB(VK_CLERK), -1}, {"m0=kosz+muszka+kam", TOP_VEST, KB(VK_CLERK), -1}, {"m0=koszro+kam", TOP_VEST, KB(VK_WORKER) | KB(VK_THUG), 0},
  {"m0=koszr+krawat+kam", TOP_VEST, KB(VK_CLERK) | KB(VK_THUG), -1}, {"m0=koszr+szelki", TOP_SHIRT, KB(VK_WORKER), 0}, {"m0=koszro+szelki", TOP_SHIRT, KB(VK_WORKER), -1},
  {"m0=kosz+pas", TOP_SHIRT, KB(VK_WORKER), 0}, {"m0=koszo+szelki", TOP_SHIRT, KB(VK_WORKER), -1}, {"m0=koszr+chustka+szelki", TOP_SHIRT, KB(VK_WORKER), 0},
  {"m0=koszr+ogr", TOP_SHIRT, KB(VK_WORKER), 0}, {"m0=koszr+krawat+szelki", TOP_SHIRT, KB(VK_CLERK), -1}, {"m0=golf+ogr", TOP_SHIRT, KB(VK_WORKER), 1},
  {"d=kosz+szelki", TOP_SHIRT, KB(VK_BOY), 0}, {"d=koszr+szelki", TOP_SHIRT, KB(VK_BOY), -1}, {"d=koszro+kam", TOP_VEST, KB(VK_BOY), 0},
  {"d=kosz+krawat+mar", TOP_SUIT, KB(VK_BOY), 0}, {"d=kosz+szalik+plaszcz", TOP_COAT, KB(VK_BOY), 1}, {"d=golf+bosmanka", TOP_COAT, KB(VK_BOY), 1},
  {"f1_dress_", TOP_DRESS, KB(VK_LADY), -1}, {"f1_dress_beads0.02", TOP_DRESS, KB(VK_LADY) | KB(VK_LADYRICH), -1}, {"f1_dress_sleeveslong", TOP_DRESS, KB(VK_LADY), 0},
  {"f1_dress_longTrue_sleeveslong", TOP_DRESS, KB(VK_LADYRICH), 0}, {"f1_wcoat_", TOP_COAT, KB(VK_LADYRICH) | KB(VK_LADY), 1}, {"f1_wcoat_furFalse", TOP_COAT, KB(VK_LADY), 1},
  {"f2_dress_", TOP_DRESS, KB(VK_MATRON), -1}, {"f2_dress_sleeveslong", TOP_DRESS, KB(VK_MATRON), 0}, {"f2_wcoat_", TOP_COAT, KB(VK_MATRON), 1},
  {"f1_dress_wrapTrue", TOP_DRESS, KB(VK_LADY) | KB(VK_LADYRICH), -1}, {"f1_dress_sleeveslong_wrapTrue", TOP_DRESS, KB(VK_LADY) | KB(VK_LADYRICH), 0}, {"f2_dress_wrapTrue", TOP_DRESS, KB(VK_MATRON), -1},
  {"d_dress_", TOP_DRESS, KB(VK_GIRL), 0},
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
static int vs_borrow(int kind, unsigned seed, int ck) { /* wygląd pożyczony od kogoś tego samego rodzaju, najlepiej od takiego, którego nikt teraz nie nosi; -1 = nie ma od kogo */
  int c[NVAR], n = 0, m = 1 << 30; for (int i = 0; i < NVAR; i++) if (VS[i].used && VS[i].kind == kind && VS[i].cold == ck) { if (VS[i].ref < m) { m = VS[i].ref; n = 0; } if (VS[i].ref == m) c[n++] = i; }
  if (!n) return -1; const int b = c[(seed >> 3) % (unsigned)n]; VS[b].ref++; VS[b].used = ++vclock; return NCP + b;
}
int human_variant(int kind, unsigned seed, int cold) {
  static const char *const FB[VK_N] = {"pan", "pan3", "elegant", "robotnik", "zbir", "menel", "pani", "pani2", "mama", "gazeciarz", "gazeciarz"};
  if (kind < 0 || kind >= VK_N) kind = 0;
  int home = cold < 0, bare = !home && cold & 4; cold = home ? 2 : (cold & 3) ? 1 : 0; /* < 0: po domowemu, bez kapelusza i płaszcza; bit 4: goła głowa, ubranie bez zmian */
  int ck = cold | (bare ? 4 : 0);
  int k = -1, old = -1;
  for (int i = 0; i < NVAR; i++) {
    if (VS[i].used && VS[i].seed == seed && VS[i].kind == kind && VS[i].cold == ck) { VS[i].ref++; VS[i].used = ++vclock; return NCP + i; }
    if (!VS[i].used) { if (k < 0) k = i; }
    else if (!VS[i].ref && (old < 0 || VS[i].used < VS[old].used)) old = i;
  }
  if (k < 0) k = old;
  if (k < 0 && nXH) { k = vs_borrow(kind, seed, ck); if (k >= 0) return k; } /* komplet w pamięci: lepiej czyjś wygląd niż ten sam zapasowy dla wszystkich */
  if (k < 0 || !nXH) return human_find(FB[kind]);
  unsigned h = seed * 2654435761u + (unsigned)kind * 977u;
  int c[NXH > NVO ? NXH : NVO], n = 0;
  for (int i = 0; i < nXH; i++) if (!XH[i].home && head_fits(&XH[i], kind)) c[n++] = i;
  if (!n) return human_find(FB[kind]);
  const XHead *x = &XH[c[vh(&h) % (unsigned)n]];
  char hat0 = x->hat;
  if ((home || bare) && x->hat != 'n') { /* ta sama twarz bez nakrycia, a jak jej nie ma, to najbardziej podobna */
    const XHead *bx = NULL; int bs = 1 << 20;
    for (int i = 0; i < nXH; i++) { const XHead *y = &XH[i]; if (y->hat != 'n' || strcmp(y->body, x->body) || y->girl != x->girl) continue; int sc = (y->home && y->nr == x->nr ? 0 : 1000) + (y->race != x->race) * 400 + abs(y->age - x->age) * 5 + (int)(vh(&h) % 60); if (sc < bs) { bs = sc; bx = y; } }
    if (bx) x = bx;
  }
  if (home) cold = 0;
  n = 0;
  for (int pass = 0; pass < 2 && !n; pass++)
    for (int i = 0; i < NVO; i++) {
      if (!(VO[i].kinds & KB(kind)) || strncmp(VO[i].key, x->body, strlen(x->body)) || (VO[i].key[strlen(x->body)] != '_' && VO[i].key[strlen(x->body)] != '=')) continue;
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
  *t = x->b;
  t->outfit = of;
  t->scale = (x->body[0] == 'd' ? 0.90f : 0.955f) + (vh(&h) & 255) / 255.0f * (x->body[0] == 'd' ? 0.20f : 0.085f);
  t->blink = (vh(&h) & 1023) / 1023.0f * 7;
  t->portrait = 0;
  t->hand = hand_of(of);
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
  int coat = p->top == TOP_COAT, open = p->top == TOP_SUIT && !strstr(VO[vo].key, "krawat") && !strstr(VO[vo].key, "muszka"), bib = strstr(VO[vo].key, "ogr") != NULL;
  switch (kind) {
    case VK_WORKER: case VK_BOY: p->topc = p->top == TOP_SHIRT ? PICK(WORK) : w; p->pants = PICK(PANT); p->top2 = shade(p->pants, 0.8f); if (p->top == TOP_VEST) p->shirt = PICK(WORK); p->cloth = (coat || p->top == TOP_VEST || p->top == TOP_SUIT) ? 3 + (int)(vh(&h) & 1) : 5;
      if (bib) { static const uint32_t DEN[] = {0xFF3A4A66, 0xFF46566E, 0xFF2E3A50, 0xFF4A4E58, 0xFF5A5040}; p->pants = PICK(DEN); } break;
    case VK_LADY: case VK_LADYRICH: case VK_GIRL: p->topc = coat ? PICK(WCOA) : PICK(DRES); p->top2 = coat ? PICK(FUR) : (vh(&h) & 1) ? 0xFFEDE6DA : shade(p->topc, 0.62f); p->pants = p->topc; p->cloth = coat ? 1 + (int)(vh(&h) % 4 == 0) * 2 : 5; break;
    case VK_MATRON: p->topc = coat ? PICK(WCOA) : PICK(DARKD); p->top2 = coat ? PICK(FUR) : 0xFFE4DDD0; p->pants = p->topc; p->cloth = coat ? 1 : 5; break;
    default: p->topc = w; p->pants = coat || open ? PICK(PANT) : p->top == TOP_VEST ? PICK(PANT) : w; p->top2 = shade(w, 0.75f);
      p->cloth = kind == VK_RICH || kind == VK_THUG ? 1 + (int)(vh(&h) & 1) : 1 + (int)(vh(&h) % 4); break;
  }
  { float q = (vh(&h) & 255) / 255.0f; /* bogaty chodzi w czystym, robotnik w tym, w czym pracuje */
    p->wear = kind == VK_BUM ? 0.8f + 0.2f * q : kind == VK_WORKER || kind == VK_BOY ? 0.35f + 0.5f * q : kind == VK_THUG || kind == VK_MATRON ? 0.35f * q : kind == VK_GENT || kind == VK_CLERK || kind == VK_LADY || kind == VK_GIRL ? 0.25f * q : 0;
    p->dirt = kind == VK_BUM ? 0.7f + 0.3f * q : kind == VK_WORKER ? 0.3f + 0.5f * q : kind == VK_BOY ? 0.45f * q : 0; }
  switch (bare ? hat0 : x->hat) {
    case 'f': case 'b': p->hatc = hat0 == 'b' ? ((vh(&h) & 3) ? 0xFF1C1A1E : 0xFF4A3628) : (vh(&h) & 1) ? shade(p->topc, 0.85f) : PICK(FELT); p->band = shade(p->hatc, 0.42f); break;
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
  VS[k].seed = seed; VS[k].kind = kind; VS[k].cold = ck; VS[k].ref = 1; VS[k].used = ++vclock;
  build_type(NCP + k);
  ruch_forget(NCP + k);
  return NCP + k;
}
uint32_t human_hat_color(int type, uint32_t *band) { const CharParam *p = type >= NCP && type < NCP + NVAR ? &VP[type - NCP] : NULL; if (!p || p->hat == HAT_NONE) return 0; if (band) *band = p->band; return p->hatc; }
static int outfit_hero(const char *key) {
  for (int i = 0; i < nOutf; i++) if (!strcmp(OUTF[i].key, key)) return i;
  Outfit o; if (!szafa_zloz(&o, key)) return -1;
  if (heroOutf < 0) { if (nOutf >= MAXOUTF) return -1; heroOutf = nOutf++; }
  else outfit_free(&OUTF[heroOutf]);
  OUTF[heroOutf] = o; return heroOutf;
}
int human_dress(int type, const HumanStroj *s) {
  static Part acc0; static int out0; if (type < 0 || type >= NCP || !HT[type].hpos || !nXH) return 0; HType *h = &HT[type]; /* acc0, out0: to, co postać miała z obsady */
  if (dressT < 0) { acc0 = h->acc; out0 = h->outfit; } else if (dressT != type) return 0;
  h->acc = acc0; h->outfit = out0; dressT = type; DP = CP[type];
  if (s) {
    DP.wear = s->wear; DP.dirt = s->dirt; int of = outfit_hero(s->key); if (of < 0) { fprintf(stderr, "brak stroju %s\n", s->key); return 0; } h->outfit = of; DP.top = s->top; DP.topc = s->topc; DP.top2 = s->top2; DP.pants = s->pants; DP.shirt = s->shirt; DP.tie = s->tie; DP.shoes = s->shoes; DP.hatc = s->hatc; DP.band = s->band; DP.cloth = s->cloth; DP.coat = s->coat; DP.vest = s->vest; memcpy(DP.wz, s->wz, 4); DP.denim = s->denim;
    if (s->hat != 'f') { int k = s->hat == 'n'; if (heroAcc >> k & 1 && type == human_find("vincenzo")) h->acc = HERO_ACC[k]; } /* ta sama twarz, inne nakrycie */
  }
  for (int i = 0; i < 3; i++) if (h->lod[i].vao) gm_free(&h->lod[i]);
  h->hand = hand_of(h->outfit); build_type(type); ruch_forget(type); return 1;
}
int human_variant_far(int kind, unsigned seed, int cold) { /* ktoś w głębi ulicy: własny wygląd, gdy jest na niego miejsce i nie robi się ich zbyt wiele naraz, a jak nie, pożyczony od takiego, którego nikt teraz nie nosi */
  static float at; cold = cold > 0; int free_ = 0, b = -1; for (int i = 0; i < NVAR; i++) { if (VS[i].used && VS[i].seed == seed && VS[i].kind == kind && VS[i].cold == cold) return human_variant(kind, seed, cold); free_ += !VS[i].ref; }
  if (free_ > 12 && fabsf(g_time - at) > 0.2f) { at = g_time; return human_variant(kind, seed, cold); } /* zapas miejsc dla ludzi z bliska i z wnętrz */
  b = vs_borrow(kind, seed, cold); return b >= 0 ? b : human_variant(kind, seed, cold);
}
int human_variant_room(void) { int n = 0; for (int i = 0; i < NVAR; i++) n += !VS[i].ref; return n; }
int human_variant_share(int type) { /* tylko wygląd noszony przez jedną osobę: dopiero wtedy zwalnia się miejsce */
  const int k = type - NCP; if (k < 0 || k >= NVAR || VS[k].ref != 1) return type; const unsigned u = VS[k].used; VS[k].used = 0; const int b = vs_borrow(VS[k].kind, VS[k].seed, VS[k].cold); VS[k].used = u; if (b >= 0) VS[k].ref = 0; return b >= 0 ? b : type;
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

static void compute_bones(int type, const HumanPose *p, float x, float z, float yaw, M4 *out) {
  ruch_bones(type, p, HT[type].piv, HT[type].scale, x, z, yaw, out); for (int k = 0; k < 2; k++) kxsk_shoulder_fk(out, HT[type].piv, ARMB[k]); out[B_GUN] = out[B_FORE_R];
}

/* ---------------------------------------------------------------- człowiek w układzie pojazdu */
static M4 fist_mat(V3 P, V3 X, V3 Y, V3 Z) { M4 q = m4_identity(); q.m[0] = X.x; q.m[1] = X.y; q.m[2] = X.z; q.m[4] = Y.x; q.m[5] = Y.y; q.m[6] = Y.z; q.m[8] = Z.x; q.m[9] = Z.y; q.m[10] = Z.z; q.m[12] = P.x; q.m[13] = P.y; q.m[14] = P.z; return q; }
static V3 m_dirT(const M4 *m, V3 d) { return v3(d.x * m->m[0] + d.y * m->m[1] + d.z * m->m[2], d.x * m->m[4] + d.y * m->m[5] + d.z * m->m[6], d.x * m->m[8] + d.y * m->m[9] + d.z * m->m[10]); }
static M4 m_rel(const M4 *a, const M4 *b) { /* a^-1 * b dla samych obrotów */
  M4 r = m4_identity(); for (int c = 0; c < 3; c++) { V3 v = m_dirT(a, v3(b->m[c * 4], b->m[c * 4 + 1], b->m[c * 4 + 2])); r.m[c * 4] = v.x; r.m[c * 4 + 1] = v.y; r.m[c * 4 + 2] = v.z; } return r;
}
static V3 to_model(const M4 *rot, const M4 *car, V3 hw, float s, float hy, V3 p) { V3 q = m_dirT(rot, v3sub(m4_point(*car, p), hw)); return v3(q.x / s, q.y / s + hy, q.z / s); }
#define SEAT_K 0.92f /* siedzący jest odrobinę mniejszy: kabiny są ciasne */
static float hip_y(const HType *h) { return (h->piv[B_LEG_L].y + h->piv[B_LEG_R].y) * 0.5f; }
static void outfit_measure(Outfit *o) { /* but: od kostki do czubka i pół szerokości; lap: ile ubrania jest nad kością uda (spodnie, płaszcz, spódnica) tam, gdzie siedzący kładzie dłoń */
  if (o->boot <= 0) { const Part *p = &o->p; o->boot = 1e-4f; for (int i = 0; i < p->nv; i++) if (p->b1[i] == B_FOOT_L || p->b1[i] == B_FOOT_R) { V3 a = o->piv[p->b1[i]]; o->boot = fmaxf(o->boot, p->pos[i * 3 + 2] * PQ - a.z); o->bootW = fmaxf(o->bootW, fabsf(p->pos[i * 3] * PQ - a.x)); }
  { V3 a = o->piv[B_LEG_L], k = o->piv[B_SHIN_L]; float y = a.y + (k.y - a.y) * 0.67f, x = a.x + (k.x - a.x) * 0.67f, z = a.z + (k.z - a.z) * 0.67f; o->lap = 0.036f; for (int i = 0; i < p->nv; i++) if (fabsf(p->pos[i * 3 + 1] * PQ - y) < 0.030f && fabsf(p->pos[i * 3] * PQ - x) < 0.034f && p->b1[i] != B_HAND_L && p->b1[i] < B_FING_L) o->lap = fmaxf(o->lap, p->pos[i * 3 + 2] * PQ - z); if (o->lap > 0.11f) o->lap = 0.11f; } }
}
void human_figure(int type, KxFigure *f) {
  static KxFigure def = {0.47f, 0.045f, 0.052f, 0.46f, 0.095f, 0.026f, 0.40f, {{0.30f, -0.12f, -0.07f}, {0.30f, -0.12f, 0.07f}}, {0.012f, 0.242f, 0.095f}, 0.313f};
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) { *f = def; return; }
  const HType *h = &HT[type]; const V3 *p = h->piv; float s = h->scale, hy = hip_y(h), k = s * SEAT_K;
  { Outfit *o = (Outfit *)&OUTF[h->outfit]; outfit_measure(o); f->toe = o->boot * k; f->bootW = o->bootW * k; f->leg = (v3len(v3sub(p[B_SHIN_L], p[B_LEG_L])) + v3len(v3sub(p[B_FOOT_L], p[B_SHIN_L]))) * k; } f->hipH = hy * s; f->ankH = p[B_FOOT_L].y * s; f->hipW = fabsf(p[B_FOOT_L].x) * s; f->torso = (0.925f - hy) * s;
  { f->sho = v3(p[B_ARM_R].z * s, (p[B_ARM_R].y - hy) * s, fabsf(p[B_ARM_R].x) * s); f->arm = (v3len(v3sub(p[B_FORE_R], p[B_ARM_R])) + v3len(v3sub(p[B_HAND_R], p[B_FORE_R])) + p[B_HAND_R].y - HD[h->hand].gc.y) * s; }
  KxStance b; memset(&b, 0, sizeof b); b.seat = 1; b.wheelW = 1; HumanPose ps; memset(&ps, 0, sizeof ps); ps.anim = AN_BODY; ps.body = &b;
  M4 m[NBONES]; ruch_bones(type, &ps, p, s, 0, 0, 0, m);
  for (int i = 0; i < 2; i++) { V3 a = m4_point(m[i ? B_FOOT_R : B_FOOT_L], p[i ? B_FOOT_R : B_FOOT_L]); f->sit[i] = v3(a.z * k, (a.y - hy) * k, -a.x * k); }
}
typedef struct { M4 model, root; float ang[2][KXSK_ANG]; } BodyOut;
static void body_solve(int type, const KxStance *b, const M4 *car, HumanAnim *st, float talk, M4 *bones, BodyOut *o) {
  HType *h = &HT[type]; const V3 *piv = h->piv;
  /* postawa: stojący trzyma pion, siedzący pochyla się razem z autem */
  V3 hw = m4_point(*car, b->hip), cf = v3(car->m[0], car->m[1], car->m[2]), cu = v3(car->m[4], car->m[5], car->m[6]);
  V3 U = v3norm(v3add(v3mul(v3(0, 1, 0), 1 - b->seat), v3mul(cu, b->seat))), F = v3norm(v3sub(cf, v3mul(U, v3dot(cf, U)))), R = v3cross(F, U);
  float cy = cosf(b->yaw), sy = sinf(b->yaw);
  V3 fz = v3add(v3mul(F, cy), v3mul(R, sy)), fx = v3cross(U, fz); /* przód postaci i jej lewa strona */
  float s = h->scale * (1 - (1 - SEAT_K) * b->seat), hy = hip_y(h);
  M4 rot = fist_mat(hw, fx, U, fz), model = m4_mul(rot, m4_mul(m4_scale(s, s, s), m4_translate(0, -hy, 0)));
  o->model = model; o->root = m4_mul(rot, m4_translate(0, -hy * s, 0));
  HumanPose ps; memset(&ps, 0, sizeof ps); ps.anim = AN_BODY; ps.body = b; ps.seed = h->blink; ps.talk = talk; ps.st = st; ps.t = g_time;
  compute_bones(type, &ps, hw.x, hw.z, atan2f(fz.x, fz.z), bones);
  /* nogi: stopa w celu, płasko, kolano do przodu (u siedzącego także w górę) */
  static const int LG[2][4] = {{B_LEG_L, B_SHIN_L, B_FOOT_L, B_SKIRT_L}, {B_LEG_R, B_SHIN_R, B_FOOT_R, B_SKIRT_R}};
  for (int k = 0; k < 2 && b->footW > 0; k++) {
    const int *g = LG[k]; float sg = k ? -1.0f : 1.0f; V3 T = to_model(&rot, car, hw, s, hy, b->foot[k]), A = m4_point(bones[g[2]], piv[g[2]]); T = v3add(v3mul(A, 1 - b->footW), v3mul(T, b->footW));
    float rise = fminf(1, fmaxf(0, (T.y - piv[g[2]].y) * 3.0f));
    kxb_limb(bones, piv, B_PELVIS, g[0], g[1], g[2], T, v3(sg * (0.10f + 0.10f * b->seat + b->knee[k]), 0.15f + 0.9f * fmaxf(b->seat, rise * 0.6f), 1), v3(0, 0, 1));
    V3 e = m4_point(bones[g[1]], piv[g[2]]); float ry = -(b->footYaw[k] - b->yaw) + sg * 0.10f, rx = b->footPitch[k];
    bones[g[2]] = m4_mul(m4_translate(e.x, e.y, e.z), m4_mul(m4_roty(ry), m4_mul(m4_rotx(rx), m4_translate(-piv[g[2]].x, -piv[g[2]].y, -piv[g[2]].z))));
    M4 rel = m_rel(&bones[B_PELVIS], &bones[g[0]]); float q[4]; static const float I[4] = {0, 0, 0, 1}; kxsk_quat(&rel, q); if (q[3] < 0) for (int i = 0; i < 4; i++) q[i] = -q[i];
    kxq_nlerp(I, q, 0.82f + 0.15f * b->seat, q); float zs = 1 - 0.10f * b->seat, xs = zs, ys = 1 - 0.25f * b->seat; V3 pv = piv[g[3]]; /* spódnica siedzącej osoby opada na uda i podciąga się do kolan */
    bones[g[3]] = m4_mul(bones[B_PELVIS], m4_mul(kxq_mat(q, pv), m4_mul(m4_translate(pv.x * (1 - xs), pv.y * (1 - ys), pv.z * (1 - zs)), m4_scale(xs, ys, zs))));
  }
  /* ręce: palce zamykają się na drążku, dłoń przetacza się po nim tak, żeby nadgarstek był prosto, łokieć nisko i szeroko */
  Hand *H = &HD[h->hand]; float edt = st ? g_time - st->elbT : 0; if (st) { if (edt < 0) edt = 1; st->elbT = g_time; }
  for (int k = 0; k < 2; k++) {
    float *a = o->ang[k], w = b->handW[k]; memcpy(a, KXSK_RELAX, sizeof o->ang[k]); if (b->seat > 0.5f) kxsk_mix(a, KXSK_FLAT, 0.6f);
    if (w <= 0.001f && b->seat > 0.9f) { /* wolna dłoń siedzącego leży na jego udzie */
      V3 h0 = m4_point(bones[LG[k][0]], piv[LG[k][0]]), h1 = m4_point(bones[LG[k][0]], piv[LG[k][1]]), d = v3norm(v3sub(h1, h0)), n = v3norm(v3sub(v3(0, 1, 0), v3mul(d, d.y))); float e = (b->seat - 0.9f) * 10;
      if (st) st->elb[k] = v3(0, 0, 0);
      kxsk_arm_palm(bones, piv, ARMB[k], &H->g, !k, v3add(v3add(h0, v3mul(v3sub(h1, h0), 0.70f - 0.06f * k)), v3mul(n, OUTF[h->outfit].lap + 0.004f)), v3mul(n, -1), v3add(d, v3(-(k ? -1.0f : 1.0f) * 0.30f, 0, 0)), v3mul(v3((k ? -1.0f : 1.0f) * (0.8f - 0.65f * b->tight), -0.55f, -0.5f), 1 + 8 * b->tight), e); kxsk_mix(a, KXSK_RELAX, 0.35f); continue;
    }
    if (w <= 0.001f) { if (st) st->elb[k] = v3(0, 0, 0); kxsk_wrist_fix(bones, piv, ARMB[k], &H->g, !k); continue; }
    const KxArmBones *g = &ARMB[k]; float sg = k ? -1.0f : 1.0f; float ww = b->rim >> k & 1 ? 1 : fmaxf(0, fminf(1, b->wheelW * 2 - 0.5f)); int wheel = ww > 0.5f; KxBarGrip mg; const KxBarGrip *bg = ww > 0 ? &H->wheel : bar_grip(H, 0.0056f, 0);
    if (ww > 0 && ww < 1) { mg = *bar_grip(H, 0.0056f, 0); mg.c = v3add(v3mul(mg.c, 1 - ww), v3mul(bg->c, ww)); mg.y = v3norm(v3add(v3mul(mg.y, 1 - ww), v3mul(bg->y, ww))); kxsk_mix(mg.a, bg->a, ww); bg = &mg; } /* z klamki na wieniec: chwyt przechodzi płynnie */
    V3 P = to_model(&rot, car, hw, s, hy, b->hand[k]), Y = v3norm(m_dirT(&rot, m4_dir(*car, b->bar[k]))); if (Y.y < -0.02f && !wheel) Y = v3mul(Y, -1); /* na wieńcu kciuk zostaje po swojej stronie */
    V3 A = m4_point(bones[g->hand], piv[g->hand]), O = m4_point(bones[B_CHEST], piv[g->arm]), T = v3add(P, v3mul(v3norm(v3sub(O, P)), 0.05f));
    V3 E0 = m4_point(bones[g->fore], piv[g->fore]), mid = v3mul(v3add(A, O), 0.5f), p0 = v3norm(v3sub(E0, mid)), p1 = v3(sg * (0.75f - 0.75f * b->tight), -0.8f, -0.2f - 0.25f * b->tight);
    V3 Tw = v3add(v3mul(A, 1 - w), v3mul(T, w)), pl = v3add(v3mul(p0, 1 - w), v3mul(p1, w)); if (st) pl = kxb_pole(&st->elb[k], O, Tw, pl, edt * (w < 0.3f ? 1 + 5 * (1 - w / 0.3f) : 1)); /* puszczany uchwyt oddaje łokieć ręce */
    kxsk_arm_bar(bones, piv, *g, &H->g, !k, P, Y, bg, wheel ? 0.95f : 1.2f, b->tight > 0 ? v3mul(v3norm(pl), 1 + 12 * b->tight) : pl, w);
    if (b->grip[k] > 0.5f) kxsk_mix(a, bg->a, fminf(1, w * 1.2f)); else kxsk_mix(a, KXSK_OPEN, fminf(1, w * 2.5f)); /* w drodze dłoń jest otwarta */
  }
}
/* rysuje postać w pozie policzonej przez silnik (kx_board); eye = własne ciało widziane z oczu: bez głowy i bez tego, co tuż przy kamerze */
int g_body_noarms; /* 1 = następne ciało z oczu bez rąk (rysuje je kabina) */
/* ---------------------------------------------------------------- przegląd stawów: `expect stawy 0`
 * Każdy klip, każda rzecz i broń na pięciu budowach ciała: nadgarstek w owalu zakresu, skręt przedramienia, łokieć, palce i rozciąganie skóry dłoni. */
#define QH 400
static struct { int on; float wrist, bend, dev, twist, elbow, finger, reach; int hist[QH], n, bh[QH], bn; } QA; /* reach: ile ramię wychodzi poza zakres barku; bh: rozciąganie skóry i ubrania na barkach */
static void qa_add(const HType *h, const M4 *b, int nb, float (*ang)[KXSK_ANG]) {
  const V3 *pv = h->piv; const KxHandRig *g = &HD[h->hand].g;
  for (int k = 0; k < 2; k++) {
    const KxArmBones *a = &ARMB[k]; V3 S = m4_point(b[a->arm], pv[a->arm]), E = m4_point(b[a->fore], pv[a->fore]), T = m4_point(b[a->hand], pv[a->hand]), e = v3norm(v3sub(E, T)), d = m_dirT(&b[a->hand], e); if (!k) d.x = -d.x;
    float f, v, s; kxsk_wrist_get(g, v3norm(d), &f, &v); s = kxsk_wrist_strain(f, v); if (s > QA.wrist) { QA.wrist = s; QA.bend = f; QA.dev = v; }
    M4 r = m_rel(&b[a->fore], &b[B_TWIST + 2 * k + 1]); s = acosf(fmaxf(-1, fminf(1, (r.m[0] + r.m[5] + r.m[10] - 1) * 0.5f))); if (s > QA.twist) QA.twist = s;
    s = acosf(fmaxf(-1, fminf(1, v3dot(v3norm(v3sub(S, E)), v3mul(e, -1))))); if (s < QA.elbow) QA.elbow = s;
    { V3 u = v3norm(m_dirT(&b[a->chest], v3sub(E, S))); s = acosf(fmaxf(-1, fminf(1, -u.y))) - kxsk_arm_reach(u, !k); if (s > QA.reach) QA.reach = s; }
    for (int i = 0; i < KXSK_ANG; i++) QA.finger = fmaxf(QA.finger, fmaxf(ang[k][i] - KXSK_HI[i], KXSK_LO[i] - ang[k][i]));
  }
  const Part *p = &OUTF[h->outfit].p; static V3 q[65536]; static uint8_t ok[65536]; memset(ok, 0, (size_t)p->nv);
#define QB(x) ((x) < nb ? (x) : (x) < B_FING_R ? B_HAND_L : B_HAND_R)
  for (int i = 0; i + 2 < p->ni[0]; i += 3) {
    const uint16_t *t = &p->ix[0][i]; int in = 0; for (int c = 0; c < 3; c++) in += p->fab[t[c]] == FB_SKIN && (p->b1[t[c]] >= B_FING_L || p->b1[t[c]] == B_HAND_L || p->b1[t[c]] == B_HAND_R);
    int ba = 0; { V3 v = v3(p->pos[t[0] * 3] * PQ, p->pos[t[0] * 3 + 1] * PQ + 0.02f, p->pos[t[0] * 3 + 2] * PQ); for (int k = 0; k < 2; k++) ba |= v3len(v3sub(v, pv[ARMB[k].arm])) < 0.10f; } if (in < 2 && !ba) continue;
    for (int c = 0; c < 3; c++) { int j = t[c]; if (ok[j]) continue; ok[j] = 1; const uint8_t *s = p->s4 + j * 4; V3 v = v3(p->pos[j * 3] * PQ, p->pos[j * 3 + 1] * PQ, p->pos[j * 3 + 2] * PQ); int id[4] = {p->b1[j], p->b2[j], s[0], s[1]}, w[4] = {255 - p->w2[j] - s[2] - s[3], p->w2[j], s[2], s[3]};
      q[j] = v3(0, 0, 0); for (int m = 0; m < 4; m++) if (w[m]) q[j] = v3add(q[j], v3mul(m4_point(b[QB(id[m])], v), w[m] / 255.0f)); }
    for (int c = 0; c < 3; c++) { int x = t[c], y = t[(c + 1) % 3]; float l0 = v3len(v3((p->pos[x * 3] - p->pos[y * 3]) * PQ, (p->pos[x * 3 + 1] - p->pos[y * 3 + 1]) * PQ, (p->pos[x * 3 + 2] - p->pos[y * 3 + 2]) * PQ)); if (l0 < (ba ? 0.003f : 0.0009f)) continue; int z = (int)(v3len(v3sub(q[x], q[y])) / l0 * 100); z = z < QH ? z : QH - 1; if (ba) { QA.bh[z]++; QA.bn++; } else { QA.hist[z]++; QA.n++; } }
  }
#undef QB
}
/* prześwity: ubrana postać w pozie, rysowana programowo z ośmiu stron; liczy punkty obrazu, w których spodnia część wychodzi przez wierzchnią (kx_wear) */
typedef struct { float q[65536 * 3]; uint8_t ord[65536], loose[65536], limb[65536]; } WqBuf;
static struct { int on, nr, gora; KxPoke k, dz; Outfit cala; WqBuf *b[2]; } WQ;
static int outfit_skirt(Outfit *o) {
  if (!o->poly) { o->poly = -1; const Part *p = &o->p; for (int i = 0; i < p->nv; i++) if (p->b1[i] == B_SKIRT_L || p->b1[i] == B_SKIRT_R) { o->poly = 1; break; } }
  return o->poly > 0;
}
/* nogi pod połami i spódnicą (kx_wear): spodnie są grubsze niż gołe nogi */
static void drape_of(const Outfit *o, const V3 *piv, const M4 *b, KxDrape *d) {
  static const int L[4][3] = {{B_LEG_L, B_LEG_L, B_SHIN_L}, {B_LEG_R, B_LEG_R, B_SHIN_R}, {B_SHIN_L, B_SHIN_L, B_FOOT_L}, {B_SHIN_R, B_SHIN_R, B_FOOT_R}}; static const float R[2][3] = {{0.062f, 0.047f, 0.036f}, {0.063f, 0.057f, 0.051f}};
  const float *r = R[o->part != NULL]; d->first = B_SKIRT_L; d->last = B_SKIRT_R; d->n = 4; d->cz = piv[B_LEG_L].z;
  for (int i = 0; i < 4; i++) { V3 p = m4_point(b[L[i][0]], piv[L[i][1]]), q = m4_point(b[L[i][0]], piv[L[i][2]]); float A[4] = {p.x, p.y, p.z, r[i / 2]}, B[4] = {q.x, q.y, q.z, r[i / 2 + 1]}; memcpy(d->a[i], A, 16); memcpy(d->b[i], B, 16); }
}
static int wq_pose(const Outfit *o, const M4 *b, int nb, WqBuf *w_, KxPokeIn *in) {
  const Part *p = &o->p; if (nb < B_FING_L) return 0; const Szafa *z = SZ; while (o->part && z < SZ + nSz && (strncmp(z->key, o->key, strlen(z->key)) || o->key[strlen(z->key)] != '=')) z++; if (z == SZ + nSz) return 0;
  static uint8_t cz[65536]; if (!o->part) for (int i = 0; i < p->nv; i++) cz[i] = p->fab[i] != FB_SKIN; /* suknia, mundur: strój uszyty w całości ma dwie części, skórę i materiał */
  KxDrape dr; drape_of(o, o->piv, b, &dr);
  float *q = w_->q; uint8_t *ord = w_->ord, *loose = w_->loose, *limb = w_->limb;
  for (int i = 0; i < p->nv; i++) {
    const uint8_t *s = p->s4 + i * 4; V3 v = v3(p->pos[i * 3] * PQ, p->pos[i * 3 + 1] * PQ, p->pos[i * 3 + 2] * PQ), r = v3(0, 0, 0); int id[4] = {p->b1[i], p->b2[i], s[0], s[1]}, w[4] = {255 - p->w2[i] - s[2] - s[3], p->w2[i], s[2], s[3]};
    for (int k = 0; k < 4; k++) if (w[k]) r = v3add(r, v3mul(m4_point(b[id[k] < nb ? id[k] : id[k] < B_FING_R ? B_HAND_L : B_HAND_R], v), w[k] / 255.0f)); q[i * 3] = r.x; q[i * 3 + 1] = r.y; q[i * 3 + 2] = r.z;
    { float sk = 0; for (int k = 0; k < 4; k++) if (id[k] == B_SKIRT_L || id[k] == B_SKIRT_R) sk += w[k] / 255.0f; if (sk > 0) { V3 e = v3(0, 0, 0), z0 = v3(0, 0, 0), dd = v3(v.x, 0, v.z - dr.cz); for (int k = 0; k < 4; k++) if (w[k]) e = v3add(e, v3mul(v3sub(m4_point(b[id[k]], dd), m4_point(b[id[k]], z0)), w[k] / 255.0f)); float D[3] = {e.x, e.y, e.z}; kxwe_drape(&dr, D, sk, q + i * 3); } }
    static const KxWearPart CAL[2] = {{.name = "skóra", .order = 0}, {.name = "materiał", .order = 1}}; const KxWearPart *a = o->part ? &z->w.part[o->part[i]] : &CAL[cz[i]]; ord[i] = a->order; { int m = p->b0[i]; limb[i] = m == B_HAND_L || m == B_FORE_L || (m == B_ARM_L && v.y < o->piv[B_ARM_L].y - 0.05f) ? 1 : m == B_HAND_R || m == B_FORE_R || (m == B_ARM_R && v.y < o->piv[B_ARM_R].y - 0.05f) ? 2 : 0; }
    if (!o->part) { int m = p->b0[i]; if (WQ.gora) limb[i] = 0; /* ręce w górze: nic nie leży na boku, więc rękaw porównuje się z całym ramieniem */ if (v.y < 0.21f && m != B_SKIRT_L && m != B_SKIRT_R) limb[i] = v.x > 0 == o->piv[B_LEG_L].x > 0 ? 3 : 4; if (v.y < 0.10f && !cz[i]) { loose[i] = 1; continue; } } /* łydka za łydką i stopa w pantoflu to nie przebicie */
    loose[i] = a->place == 1 || (a->place == 4 && v.y > 0.765f) || (a->place == 3 && p->lay[i] >= 9) || (p->fab[i] == FB_SKIN && (p->b1[i] >= B_FING_L || p->b1[i] == B_HAND_L || p->b1[i] == B_HAND_R)); /* kołnierz, dłonie i but wysunięty z nogawki leżą na wierzchu celowo */
  }
  *in = (KxPokeIn){q, p->nv, p->ix[0], p->ni[0], o->part ? o->part : cz, ord, p->lay, loose, limb, KX_LAYER_STEP, 9 * FMM}; return 1;
}
static void wq_add(const Outfit *o, const M4 *b, int nb) {
  for (int i = 0; i < 2; i++) if (!WQ.b[i]) WQ.b[i] = (WqBuf *)malloc(sizeof(WqBuf));
  KxPokeIn in, all; if (!wq_pose(o, b, nb, WQ.b[0], &in)) return;
  for (int k = 0; k < 6; k++) { float a = k * 1.0471976f, d[3] = {sinf(a), k & 1 ? 0.30f : -0.05f, cosf(a)}; kxwe_poke(&in, d, 3.2f * FMM, &WQ.k); }
  if (!o->part || WQ.nr++ & 1) return; /* dziury w co drugiej pozie wystarczą: miejsca wycina się raz, dla wszystkich póz */
  if (strcmp(WQ.cala.key, o->key)) { outfit_free(&WQ.cala); szafaCala = 1; szafa_zloz(&WQ.cala, o->key); szafaCala = 0; }
  if (!wq_pose(&WQ.cala, b, nb, WQ.b[1], &all)) return; all.deep = 22 * FMM;
  for (int k = 0; k < 4; k++) { float a = 0.4f + k * 1.5707963f, d[3] = {sinf(a), 0.12f, cosf(a)}; kxwe_gap(&all, &in, d, 4 * FMM, &WQ.dz); }
}
static int qa_row(const char *who, const char *what, int all) { /* 1 = coś poza zakresem */
  if (!QA.n) { printf("[stawy] ŹLE %-9s %-16s brak danych (nic nie narysowano z palcami)\n", who, what); return 1; }
  int c = 0, z = QH - 1, y = QH - 1; while (z > 0 && c < QA.n / 200) c += QA.hist[z--]; /* 99,5% krawędzi skóry */ c = 0; while (y > 0 && c < QA.bn / 200) c += QA.bh[y--];
  int bad = QA.wrist > 1.005f || QA.twist > RD(88) || QA.elbow < RD(24) || QA.finger > 0.001f || z > 175 || y > 390 || QA.reach > RD(25);
  if (bad || all) printf("[stawy] %s %-9s %-16s nadgarstek %.2f (%.0f, %.0f) skręt %.0f łokieć %.0f palce %.3f skóra %.2f bark %.2f ponad zakres %.0f\n", bad ? "ŹLE" : "ok ", who, what, QA.wrist, QA.bend * 57.3f, QA.dev * 57.3f, QA.twist * 57.3f, QA.elbow * 57.3f, QA.finger, z / 100.0f, y / 100.0f, QA.reach * 57.3f);
  memset(&QA, 0, sizeof QA); QA.on = 1; QA.elbow = 9; return bad;
}
void human_body(int type, const KxStance *b, const M4 *car, const M4 *pre, HumanAnim *st, float talk, int lod, int eye, M4 *headM) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  HType *h = &HT[type]; const V3 *piv = h->piv; M4 bones[NSKIN]; BodyOut o; body_solve(type, b, car, st, talk, bones, &o); M4 model = o.model;
  if (st && !pre && !r_shadow_active()) { V3 hw = m4_point(*car, b->hip); ruch_watch_body(type, b, st, piv, hw.x, hw.z, atan2f(model.m[8], model.m[10]), bones); }
  if (headM) *headM = m4_mul(model, m4_mul(bones[B_HEAD], m4_translate(piv[B_HEAD].x, piv[B_HEAD].y, piv[B_HEAD].z)));
  int nb = skin_bones(h, bones, fingers(st, o.ang) && lod < 2 ? (const float (*)[KXSK_ANG])o.ang : NULL); M4 chestZ = bones[B_CHEST];
  if (eye > 1) { /* same ręce: ani krawat, ani kolana nie wchodzą w kadr (drzwi) */
    V3 q = piv[B_PELVIS]; M4 z = m4_mul(m4_translate(q.x, q.y, q.z), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z)));
    z = m4_mul(bones[B_PELVIS], z); bones[B_PELVIS] = bones[B_SKIRT_L] = bones[B_SKIRT_R] = z; hide_limb(bones, 2, &z); hide_limb(bones, 3, &z);
    chestZ = m4_mul(bones[B_CHEST], m4_mul(m4_translate(0, -0.02f, -0.11f), m4_scale(1, 1, 0.35f))); /* spłaszczony i cofnięty za oczy: rękawy zostają całe */
  }
  if (eye) { /* głowa znika w kołnierzu */
    V3 q = piv[B_NECK];
    M4 z = m4_mul(m4_translate(q.x, q.y - 0.03f, q.z - 0.02f), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z)));
    static const int HB[] = {B_NECK, B_HEAD, B_HAIR, B_JAW, B_LID, B_EYE_L, B_EYE_R};
    for (unsigned i = 0; i < sizeof HB / sizeof HB[0]; i++) bones[HB[i]] = m4_mul(bones[B_CHEST], z);
    if (eye > 1) bones[B_CHEST] = chestZ;
    else if (g_body_noarms) bones[B_CHEST] = m4_mul(bones[B_CHEST], m4_mul(m4_translate(0, -0.02f, -0.11f), m4_scale(1, 1, 0.35f))); /* w aucie tak samo: kieszonka i klapy nie wiszą przed oczami */
  }
  int noarm = eye && g_body_noarms; g_body_noarms = 0;
  if (noarm) for (int k = 0; k < 2; k++) { V3 q = piv[ARMB[k].arm]; M4 z = m4_mul(bones[B_CHEST], m4_mul(m4_translate(q.x * 0.8f, q.y - 0.05f, q.z - 0.03f), m4_mul(m4_scale(0.001f, 0.001f, 0.001f), m4_translate(-q.x, -q.y, -q.z)))); hide_limb(bones, k, &z); }
  if (pre) model = m4_mul(*pre, model);
  if (eye) r_near_cut(0.115f);
  if (QA.on && !noarm && nb > B_FING_L) qa_add(h, bones, nb, o.ang);
  if (!eye) { HumanPose fp; memset(&fp, 0, sizeof fp); fp.anim = AN_BODY; fp.talk = talk; fp.st = st; V3 c = m4_point(model, piv[B_HEAD]), dd = v3sub(c, g_camPos); face_apply(h, &fp, st, bones, &model, 0, v3dot(dd, dd)); }
  r_skin_layers(!eye && lod < 2); draw_skin(&h->lod[lod], &model, bones, nb, 0);
  if (eye) r_near_cut(0);
}
/* Wszystkie wierzchołki ubranego ciała w danym ustawieniu: punkt na osi kości, wierzchołek i część ciała (HS_*). Tym mierzy się, czy ktoś nie wchodzi w kabinę auta albo mebel. */
int human_skin_scan(int type, const KxStance *b, const M4 *car, int step, void (*cb)(void *u, V3 axis, V3 p, int part), void *u) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return 0;
  HType *h = &HT[type]; const V3 *pv = h->piv; M4 bn[NSKIN]; BodyOut o; body_solve(type, b, car, NULL, 0, bn, &o); int nb = skin_bones(h, bn, (const float (*)[KXSK_ANG])o.ang), n = 0; const Part *p = &OUTF[h->outfit].p;
  static const struct { signed char a, b, part; } SG[NBONES] = {[B_ROOT] = {B_PELVIS, B_SPINE, HS_TORSO}, [B_PELVIS] = {B_PELVIS, B_SPINE, HS_TORSO}, [B_SPINE] = {B_SPINE, B_CHEST, HS_TORSO}, [B_CHEST] = {B_CHEST, B_NECK, HS_TORSO}, [B_NECK] = {B_NECK, B_HEAD, HS_HEAD}, [B_HEAD] = {B_HEAD, -1, HS_HEAD}, [B_HAIR] = {B_HEAD, -1, HS_HEAD}, [B_JAW] = {B_HEAD, -1, HS_HEAD}, [B_LID] = {B_HEAD, -1, HS_HEAD}, [B_GUN] = {B_HAND_R, B_HAND_R, HS_HAND},
    [B_ARM_L] = {B_ARM_L, B_FORE_L, HS_ARM}, [B_ARM_R] = {B_ARM_R, B_FORE_R, HS_ARM}, [B_FORE_L] = {B_FORE_L, B_HAND_L, HS_ARM}, [B_FORE_R] = {B_FORE_R, B_HAND_R, HS_ARM}, [B_HAND_L] = {B_HAND_L, B_HAND_L, HS_HAND}, [B_HAND_R] = {B_HAND_R, B_HAND_R, HS_HAND},
    [B_LEG_L] = {B_LEG_L, B_SHIN_L, HS_THIGH}, [B_LEG_R] = {B_LEG_R, B_SHIN_R, HS_THIGH}, [B_SKIRT_L] = {B_LEG_L, B_SHIN_L, HS_THIGH}, [B_SKIRT_R] = {B_LEG_R, B_SHIN_R, HS_THIGH}, [B_SHIN_L] = {B_SHIN_L, B_FOOT_L, HS_SHIN}, [B_SHIN_R] = {B_SHIN_R, B_FOOT_R, HS_SHIN}, [B_FOOT_L] = {B_FOOT_L, B_FOOT_L, HS_FOOT}, [B_FOOT_R] = {B_FOOT_R, B_FOOT_R, HS_FOOT}};
  V3 J[NBONES]; for (int i = 0; i < NBONES; i++) J[i] = m4_point(o.model, m4_point(bn[i], pv[i])); V3 top = m4_point(o.model, m4_point(bn[B_HEAD], v3add(pv[B_HEAD], v3(0, 0.055f, 0.01f))));
  for (int i = 0; i < p->nv; i += step) {
    const uint8_t *s = p->s4 + i * 4; V3 v = v3(p->pos[i * 3] * PQ, p->pos[i * 3 + 1] * PQ, p->pos[i * 3 + 2] * PQ), q = v3(0, 0, 0); int id[4] = {p->b1[i], p->b2[i], s[0], s[1]}, w[4] = {255 - p->w2[i] - s[2] - s[3], p->w2[i], s[2], s[3]}, m = 0;
    for (int k = 0; k < 4; k++) { if (w[k] > w[m]) m = k; if (w[k]) q = v3add(q, v3mul(m4_point(bn[id[k] < nb ? id[k] : id[k] < B_FING_R ? B_HAND_L : B_HAND_R], v), w[k] / 255.0f)); }
    q = m4_point(o.model, q); int j = id[m]; if (j >= B_FING_R) j = B_HAND_R; else if (j >= B_FING_L) j = B_HAND_L; else if (j >= B_TWIST) j = j >= B_FAN ? j - B_FAN < KXSK_FAN ? B_ARM_L : B_ARM_R : j - B_TWIST < 2 ? B_FORE_L : B_FORE_R; else if (j == B_CLAV(0) || j == B_CLAV(1)) j = B_CHEST; else if (j >= NBONES) { int l = (j - B_HALF) / 3, e = (j - B_HALF) % 3; j = LIMB[l][e < 2 ? e + 1 : 2]; }
    V3 A = J[SG[j].a], B = SG[j].b < 0 ? top : J[SG[j].b], d = v3sub(B, A); float l2 = v3dot(d, d), t = l2 > 1e-9f ? fmaxf(0, fminf(1, v3dot(v3sub(q, A), d) / l2)) : 0; cb(u, v3add(A, v3mul(d, t)), q, SG[j].part); n++;
  }
  static const signed char BN[][3] = {{B_PELVIS, B_SPINE, HS_TORSO}, {B_SPINE, B_CHEST, HS_TORSO}, {B_CHEST, B_NECK, HS_TORSO}, {B_NECK, B_HEAD, HS_HEAD}, {B_CHEST, B_ARM_L, HS_TORSO}, {B_CHEST, B_ARM_R, HS_TORSO}, {B_ARM_L, B_FORE_L, HS_ARM}, {B_ARM_R, B_FORE_R, HS_ARM}, {B_FORE_L, B_HAND_L, HS_ARM}, {B_FORE_R, B_HAND_R, HS_ARM}, {B_PELVIS, B_LEG_L, HS_TORSO}, {B_PELVIS, B_LEG_R, HS_TORSO}, {B_LEG_L, B_SHIN_L, HS_THIGH}, {B_LEG_R, B_SHIN_R, HS_THIGH}, {B_SHIN_L, B_FOOT_L, HS_SHIN}, {B_SHIN_R, B_FOOT_R, HS_SHIN}};
  for (unsigned i = 0; i < sizeof BN / sizeof BN[0]; i++) cb(u, J[BN[i][0]], J[BN[i][1]], BN[i][2] | HS_BONE); /* sama kość nie może przechodzić przez żadną ściankę */
  return n;
}
/* z tej pozy ciało bezwładnie leci na ziemię */
void human_body_drop(int type, const KxStance *b, const M4 *car, HumanAnim *st, V3 vel, V3 fall) {
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  M4 bones[NBONES]; BodyOut o; body_solve(type, b, car, NULL, 0, bones, &o); ruch_drop_pose(st, type, bones, &o.root, vel, fall);
}

/* palce, gdy dłoń niczego nie trzyma: w spoczynku lekko zgięte, w biegu na wpół zaciśnięte, w rozmowie żywsze, przy fortepianie grają */
static void hand_rest(const HumanPose *p, int rag, float (*a)[KXSK_ANG]) {
  int f = rag ? 0 : ruch_fists(p); float t = (p->st ? g_time : p->t) + p->seed * 3;
  for (int k = 0; k < 2; k++) {
    memcpy(a[k], KXSK_RELAX, sizeof a[k]); if (rag) continue;
    float w = sinf(t * 0.9f + k * 2.1f) * 0.5f + 0.5f;
    if (f >> k & 1) memcpy(a[k], KXSK_FIST, sizeof a[k]);
    else if (p->anim == AN_RUN) kxsk_mix(a[k], KXSK_FIST, 0.52f);
    else if (p->anim == AN_WALK) kxsk_mix(a[k], KXSK_FIST, 0.10f + 0.06f * w);
    else if (p->anim == AN_TALK) kxsk_mix(a[k], KXSK_OPEN, 0.15f + 0.55f * w);
    else if (p->anim == AN_SIT) kxsk_mix(a[k], KXSK_FLAT, 0.55f);
    else if (p->anim == AN_PLAY) {
      memcpy(a[k], KXSK_CRADLE, sizeof a[k]);
      for (int i = 2; i <= 5; i++) { float s = sinf(t * (5.1f + k * 1.3f) + i * 1.9f + sinf(t * 1.7f + i) * 1.5f); a[k][KXSK_FINGER(i) + 1] += 0.24f * s * fabsf(s); a[k][KXSK_FINGER(i) + 2] += 0.10f * s; }
    } else kxsk_mix(a[k], KXSK_OPEN, 0.10f * w);
  }
}
void human_joint_watch(int on) { /* to samo na żywo: 1 = zbieraj ze wszystkich widocznych postaci, 0 = wypisz wynik */
  if (!on && QA.on) qa_row("gra", "na żywo", 1);
  memset(&QA, 0, sizeof QA); QA.on = on ? 2 : 0; QA.elbow = 9;
}
int human_joint_qa(int all) {
  if (!HT[human_find("vincenzo")].lod[0].vao) { printf("[stawy] pominięto: postacie nie są wczytane (potrzebne --render)\n"); return -1; }
  static const char *const WHO[] = {"vincenzo", "lucia", "kane", "helena", "gazeciarz"}; int bad = 0, rows = 0; char nm[24]; memset(&QA, 0, sizeof QA); QA.on = 1; QA.elbow = 9;
  for (unsigned w = 0; w < sizeof WHO / sizeof WHO[0]; w++) {
    int ty = human_find(WHO[w]); if (ty < 0) continue; HumanPose p; const char *cn;
#define QD(N, DT) for (int i = 0; i < (N); i++) { p.t = (DT); human_draw(ty, g_camPos.x, g_camPos.y - 0.5f, g_camPos.z, 0, &p, 0); }
    for (int c = 0; (cn = human_clip_name(c)); c++) { memset(&p, 0, sizeof p); p.anim = AN_CLIP; p.clip = c; float d = human_clip_dur(c); QD(10, d * (i + 0.5f) / 10) bad += qa_row(WHO[w], cn, all); rows++; }
    for (int a = 0; a < 5; a++) for (int g = 0; g < 4; g++) { memset(&p, 0, sizeof p); p.anim = a == 0 ? AN_IDLE : a == 1 ? AN_WALK : a == 2 ? AN_RUN : a == 3 ? AN_AIM : AN_SHOOT; p.weapon = g; QD(12, i * 0.17f) snprintf(nm, sizeof nm, "broń %d ruch %d", g, a); bad += qa_row(WHO[w], nm, all); rows++; }
    for (int r = 1; r <= PR_CRATE + 3; r++) for (int a = 0; a < 2; a++) { if (r == PR_CRATE) continue; memset(&p, 0, sizeof p); p.anim = a ? AN_WALK : AN_IDLE; p.prop = r; QD(8, i * 0.21f) snprintf(nm, sizeof nm, "rzecz %d ruch %d", r, a); bad += qa_row(WHO[w], nm, all); rows++; }
    static const struct { int prop; const char *clip; } PC[] = {{PR_PAPER, "read_paper"}, {PR_CIG, "smoke"}, {PR_BROOM, "broom"}, {PR_VIOLIN, "violin"}, {PR_TORCH, "torch"}, {PR_CUP, "coffee"}, {PR_BOTTLE, "drink"}, {PR_CLIPBOARD, "clipboard"}, {PR_CRATE, "crate_hold"}, {PR_PAPERS, "sell_paper"}};
    for (unsigned r = 0; r < sizeof PC / sizeof PC[0]; r++) { int c = human_clip(PC[r].clip); if (c < 0) continue; memset(&p, 0, sizeof p); p.anim = AN_CLIP; p.clip = c; p.prop = PC[r].prop; float d = human_clip_dur(c); QD(14, d * (i + 0.5f) / 14) snprintf(nm, sizeof nm, "+%s", PC[r].clip); bad += qa_row(WHO[w], nm, all); rows++; }
#undef QD
  }
  for (int i = 0; i < nOutf + nSz * 32; i++) { /* para numerów kości bez wag znaczy „punkt twarzy”: w ubraniu i skórze to błąd krawca, taki punkt ruszałby się z mimiką */
    const Part *q = i < nOutf ? &OUTF[i].p : (i - nOutf) % 32 < SZ[(i - nOutf) / 32].w.nparts ? &SZ[(i - nOutf) / 32].p[(i - nOutf) % 32] : NULL; int zle = 0; if (!q) continue;
    for (int v = 0; v < q->nv; v++) { const uint8_t *k = q->s4 + v * 4; zle += !k[2] && !k[3] && (k[0] || k[1]); } if (zle) printf("[stawy] ŹLE mimika w ubraniu: %d punktów, część %d\n", zle, i), bad++;
  }
  QA.on = 0; printf("[stawy] poza zakresem: %d z %d\n", bad, rows); return bad;
}
/* `debug przeswity [zestaw|wszystko]`: każdy zestaw ubrań w kilkunastu pozach; wynik = punkty obrazu z przebiciem na milion */
int human_wear_qa(const char *only) {
  static const struct { const char *bd, *who; } BD[] = {{"m1", "vincenzo"}, {"m2", "pan2"}, {"m0", "silvio"}, {"d", "gazeciarz"}};
  if (!HT[human_find("vincenzo")].lod[0].vao) { printf("[przeswity] pominięto: postacie nie są wczytane (potrzebne --render)\n"); return -1; }
  static const struct { int anim, weapon; float t; const char *clip; } PZ[] = {{AN_IDLE, 0, 0.5f, 0}, {AN_WALK, 0, 0.1f, 0}, {AN_WALK, 0, 0.35f, 0}, {AN_WALK, 0, 0.6f, 0}, {AN_RUN, 0, 0.1f, 0}, {AN_RUN, 0, 0.35f, 0}, {AN_AIM, 1, 0.3f, 0}, {AN_AIM, 2, 0.3f, 0}, {AN_SIT, 0, 0.5f, 0}, {AN_CLIP, 0, 0.5f, "wave"}, {AN_CLIP, 0, 0.4f, "bend_work"}, {AN_CLIP, 0, 0.5f, "cheer"}, {AN_CLIP, 0, 0.3f, "hammer"}, {AN_CLIP, 0, 0.5f, "smoke"}, {AN_CLIP, 0, 0.6f, "hands_up"}, {AN_CLIP, 0, 0.5f, "kneel"}, {AN_CLIP, 0, 0.5f, "cower"}, {AN_CLIP, 0, 0.5f, "hat_fix"}};
  double all = 0, seen = 0; int rows = 0, bad = 0, bd = only && !strchr(only, '=') && strcmp(only, "calosc") && !strchr(only, '_'), jeden = only && strchr(only, '=') != NULL; WQ.on = 1; /* sama nazwa budowy: jej zestawy; pełny klucz: jeden zestaw, pozy osobno */
  static const char *const DOD[] = {"kosz+krawat+mar+plaszcz", "kosz+krawat+kam+mar+plaszczp", "kosz+krawat+mar2+plaszcz", "golf+mar+plaszcz", "koszr+krawat+kam+dewizka", "kosz+krawat+szelki+kam+mar+posz", "koszo+bosmanka", "kosz+szalik+kam+mar+plaszcz", "koszr+pas"}; /* zestawy z przymierzalni, których nie nosi nikt z obsady */
  for (int b = 0; b < nSz; b++) if (!strncmp(SZ[b].key, "m1", 2)) for (unsigned i = 0; i < sizeof DOD / sizeof DOD[0]; i++) { char k[64]; snprintf(k, sizeof k, "%s=%s", SZ[b].key, DOD[i]); outfit_find(k); }
  int klucze[MAXOUTF], n = 0; for (int i = 0; i < NVO; i++) if (strchr(VO[i].key, '=')) { int o = outfit_find(VO[i].key); if (o < 0) printf("[przeswity] ŹLE nieznany zestaw %s\n", VO[i].key), bad++; }
  if (jeden && outfit_find(only) < 0) { printf("[przeswity] nieznany zestaw %s\n", only); WQ.on = 0; return 1; }
  for (int i = 0; i < nOutf; i++) if (OUTF[i].part && (!only || (bd ? !strncmp(OUTF[i].key, only, strlen(only)) && OUTF[i].key[strlen(only)] == '=' : !strcmp(OUTF[i].key, only)))) klucze[n++] = i;
  for (int i = 0; i < n; i++) {
    const Outfit *o = &OUTF[klucze[i]]; int ty = -1; for (unsigned b = 0; b < sizeof BD / sizeof BD[0]; b++) if (!strncmp(o->key, BD[b].bd, strlen(BD[b].bd)) && o->key[strlen(BD[b].bd)] == '=') ty = human_find(BD[b].who); if (ty < 0) continue;
    int was = HT[ty].outfit, wp = -1; double pk = 0, sn = 0; KxPoke w, dz; memset(&w, 0, sizeof w); w.in = -1; dz = w; int dp = -1; double dn = 0, ds = 0; HT[ty].outfit = klucze[i]; const Szafa *z = SZ; while (strncmp(z->key, o->key, strlen(z->key)) || o->key[strlen(z->key)] != '=') z++;
    for (unsigned a = 0; a < sizeof PZ / sizeof PZ[0]; a++) {
      HumanPose p; memset(&p, 0, sizeof p); p.anim = PZ[a].anim; p.weapon = PZ[a].weapon; p.t = PZ[a].t; if (PZ[a].clip) { p.clip = human_clip(PZ[a].clip); if (p.clip < 0) continue; p.t *= human_clip_dur(p.clip); }
      memset(&WQ.k, 0, sizeof WQ.k); WQ.k.in = -1; WQ.dz = WQ.k; human_draw(ty, g_camPos.x, g_camPos.y - 0.5f, g_camPos.z, 0, &p, 0); pk += WQ.k.poke; sn += WQ.k.seen; if (jeden && WQ.k.poke) printf("[przeswity]   poza %2u: %5d pkt, %s spod %s o %.1f mm przy %.3f %.3f %.3f\n", a, WQ.k.poke, z->w.part[WQ.k.in].name, z->w.part[WQ.k.out].name, WQ.k.over / FMM, WQ.k.at[0], WQ.k.at[1], WQ.k.at[2]);
      if (WQ.k.poke > w.poke) { w = WQ.k; wp = (int)a; }
      dn += WQ.dz.poke; ds += WQ.dz.seen; if (WQ.dz.poke > dz.poke) { dz = WQ.dz; dp = (int)a; }
    }
    { double g = ds > 0 ? dn / ds * 1e6 : 0; if (g > 600) bad++; if (g > 600 || only) printf("[przeswity] %s %-34s %6.0f/mln dziur, najgorzej poza %d: %d pkt, brak %s, w głębi %s (%.1f mm) przy %.3f %.3f %.3f\n", g > 600 ? "ŹLE" : "ok ", o->key, g, dp, dz.poke, dz.in < 0 ? "-" : z->w.part[dz.in].name, dz.out == -1 ? "tło" : dz.out < 0 ? "lewa strona" : z->w.part[dz.out].name, dz.over / FMM, dz.at[0], dz.at[1], dz.at[2]); }
    HT[ty].outfit = was; all += pk; seen += sn; rows++; double r = sn > 0 ? pk / sn * 1e6 : 0; if (r > 600) bad++;
    if (r > 600 || only) printf("[przeswity] %s %-34s %6.0f/mln, najgorzej poza %d: %d pkt, %s spod %s o %.1f mm przy %.3f %.3f %.3f\n", r > 600 ? "ŹLE" : "ok ", o->key, r, wp, w.poke, w.in < 0 ? "-" : z->w.part[w.in].name, w.in < 0 ? "-" : z->w.part[w.out].name, w.over / FMM, w.at[0], w.at[1], w.at[2]);
  }
  for (int ty = 0; ty < NTYPES; ty++) { /* stroje uszyte w całości: każdy raz, na pierwszej postaci, która go nosi */
    const Outfit *o = &OUTF[HT[ty].outfit]; int byl = o->part != NULL || (only && strcmp(only, "calosc") && strcmp(only, o->key)); for (int k = 0; k < ty && !byl; k++) byl = HT[k].outfit == HT[ty].outfit; if (byl) continue;
    double pk = 0, sn = 0; KxPoke w; memset(&w, 0, sizeof w); int wp = -1;
    for (unsigned a = 0; a < sizeof PZ / sizeof PZ[0]; a++) {
      HumanPose p; memset(&p, 0, sizeof p); p.anim = PZ[a].anim; p.weapon = PZ[a].weapon; p.t = PZ[a].t; if (PZ[a].clip) { p.clip = human_clip(PZ[a].clip); if (p.clip < 0) continue; p.t *= human_clip_dur(p.clip); }
      memset(&WQ.k, 0, sizeof WQ.k); WQ.k.in = -1; WQ.gora = PZ[a].clip && strstr("cheer hands_up kneel cower hat_fix", PZ[a].clip) != NULL; human_draw(ty, g_camPos.x, g_camPos.y - 0.5f, g_camPos.z, 0, &p, 0); pk += WQ.k.poke; sn += WQ.k.seen; if (WQ.k.poke > w.poke) { w = WQ.k; wp = (int)a; }
      if (only && WQ.k.poke) printf("[przeswity]   poza %2u: %5d pkt o %.1f mm przy %.3f %.3f %.3f\n", a, WQ.k.poke, WQ.k.over / FMM, WQ.k.at[0], WQ.k.at[1], WQ.k.at[2]);
    }
    double r = sn > 0 ? pk / sn * 1e6 : 0; all += pk; seen += sn; rows++; if (r > 600) bad++;
    if (r > 600 || only) printf("[przeswity] %s %-34s %6.0f/mln, najgorzej poza %d: %d pkt, skóra spod materiału o %.1f mm przy %.3f %.3f %.3f\n", r > 600 ? "ŹLE" : "ok ", o->key, r, wp, w.poke, w.over / FMM, w.at[0], w.at[1], w.at[2]);
  }
  outfit_free(&WQ.cala); for (int i = 0; i < 2; i++) { free(WQ.b[i]); WQ.b[i] = NULL; }
  WQ.on = WQ.gora = 0; printf("[przeswity] zestawów: %d, źle: %d, średnio %.0f/mln\n", rows, bad, seen > 0 ? all / seen * 1e6 : 0); return bad;
}
/* szczegół według wielkości na ekranie (uwzględnia przybliżenie kamery): 0 = do ok. 5 m, 1 = do ok. 22 m, dalej sylwetka */
int human_lod(float d2) {
  float z = 1.43f / fmaxf(0.5f, g_proj.m[5]), k = g_cfg.detail > 0 ? g_cfg.detail : 1, l = r_shadow_active() ? d2 / (k * k) : d2 * z * z / (k * k);
  return r_shadow_active() ? (l < 16 ? 1 : 2) : l < 2.7f * 2.7f ? 0 : l < 12 * 12 ? 1 : 2;
}
/* wolny widok: ludzi stojących w pasie a-b (szerokość r) nie widać, bo zasłanialiby to, na co patrzy kamera (przymierzalnia, scenki) */
static float wolA[2], wolB[2], wolR;
void human_clear_view(float ax, float az, float bx, float bz, float r) { wolA[0] = ax; wolA[1] = az; wolB[0] = bx; wolB[1] = bz; wolR = r; }
static int zaslania(float x, float z) {
  float dx = wolB[0] - wolA[0], dz = wolB[1] - wolA[1], l = dx * dx + dz * dz, t = l > 1e-6f ? ((x - wolA[0]) * dx + (z - wolA[1]) * dz) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
  dx = x - wolA[0] - dx * t; dz = z - wolA[1] - dz * t; return dx * dx + dz * dz < wolR * wolR;
}
void human_draw(int type, float x, float y, float z, float yaw, const HumanPose *pose, uint32_t tint) {
  if (wolR > 0 && !portraitPass && !studio && zaslania(x, z)) return;
  if (type < 0 || type >= NTYPES || !HT[type].lod[0].vao) return;
  HType *h = &HT[type];
  M4 bones[NSKIN], model;
  HumanPose ps = *pose; Hand *H = &HD[h->hand]; const V3 *piv = h->piv; float ang[2][KXSK_ANG];
  ps.seed = h->blink;
  float s = h->scale;
  int rag = pose->st && ruch_rag_bones(pose->st, type, h->piv, &ps, &model, bones);
  if (rag) for (int k = 0; k < 2; k++) kxsk_shoulder_fk(bones, piv, ARMB[k]);
  if (!rag) {
    float sk = portraitPass ? 1 : g_spaceK;
    compute_bones(type, &ps, x / sk, z / sk, yaw, bones);
    model = m4_mul(m4_translate(x, y, z), m4_mul(m4_scale(sk, 1, sk), m4_mul(m4_roty(yaw), m4_scale(s, s, s))));
    if (ps.lie) model = m4_mul(model, m4_mul(m4_translate(0, 0.066f, 0.46f), m4_mul(m4_scale(1, 0.84f, 1), m4_rotx(-1.5707963f)))); /* na wznak, środek ciała w punkcie x,z, głowa za plecami (yaw = od wezgłowia) */
  }
  float dx = x - g_camPos.x, dy = y + 0.5f - g_camPos.y, dz = z - g_camPos.z, d2 = dx * dx + dy * dy + dz * dz;
  int lod = portraitPass || studio ? 0 : human_lod(d2);
  int w = pose->weapon, armed = !rag && w > 0 && w < 4 && (pose->anim == AN_AIM || pose->anim == AN_SHOOT || pose->anim == AN_WALK || pose->anim == AN_RUN || pose->anim == AN_IDLE);
  hand_rest(&ps, rag, ang);
  if (!rag && lod < 2) for (int k = 0; k < 2; k++) kxsk_wrist_fix(bones, piv, ARMB[k], &H->g, !k);
  M4 gun = m4_identity();
  if (armed) { /* broń leży w dłoni tak jak w widoku z oczu: te same chwyty, tylko dłoń tej postaci */
    static const uint8_t HPR[4] = {0, HP_COLT_R, HP_WIN_R, HP_TOM_R}, HPL[4] = {0, HP_COLT_L, HP_WIN_L, HP_TOM_L};
    int aim = pose->anim == AN_AIM || pose->anim == AN_SHOOT; M4 hr = hold_mat(H, HPR[w], 0), ir = rigid_inv(&hr);
    if (aim || w > 1) { /* broń ma własne położenie (lufa dokładnie w stronę celu), a ręce sięgają do niej */
      float kick = pose->anim == AN_SHOOT ? 1 : 0, ap = aim ? pose->aimPitch : 0;
      V3 S = m4_point(bones[B_CHEST], piv[B_ARM_R]);
      M4 R = m4_rotx(-1.5707963f - ap - kick * (w > 1 ? 0.10f : 0.22f));
      V3 g = w == 1 ? v3(S.x * 0.45f, S.y + 0.018f + 0.30f * sinf(ap), S.z + 0.300f - 0.02f * kick) : v3(S.x * 0.72f, S.y - 0.045f, S.z + 0.115f - 0.03f * kick);
      if (!aim) { /* w ruchu broń długa niesiona przed piersią, lufą w dół i w bok */
        R = m4_mul(m4_roty(0.75f), m4_rotx(-1.5707963f + 0.45f));
        g = v3(S.x * 0.75f, S.y - 0.135f, S.z + 0.095f);
      }
      gun = m4_mul(m4_translate(g.x, g.y, g.z), m4_mul(R, m4_mul(m4_roty(3.1415927f), m4_rotx(-1.5707963f))));
      M4 t = m4_mul(gun, hr); kxsk_arm(bones, piv, ARMB[1], &H->g, 0, &t, g, v3(-0.7f, -0.8f, -0.25f));
    }
    gun = m4_mul(bones[B_HAND_R], ir); kxsk_mix(ang[1], HAND_ANG[HPR[w]], 1);
    if (w > 1) { M4 hl = hold_mat(H, HPL[w], 1), t = m4_mul(gun, hl); kxsk_arm(bones, piv, ARMB[0], &H->g, 1, &t, m4_point(t, v3(-H->gc.x, H->gc.y, H->gc.z)), v3(0.7f, -0.8f, -0.2f)); kxsk_mix(ang[0], HAND_ANG[HPL[w]], 1); }
  }
  if (h->cane && !ps.prop && !w && (ps.anim == AN_IDLE || ps.anim == AN_WALK || ps.anim == AN_TALK)) ps.prop = PR_CANE;
  if (ps.prop == PR_CANE && (rag || !(ps.anim == AN_IDLE || ps.anim == AN_WALK || ps.anim == AN_TALK))) ps.prop = PR_NONE; /* siedzi albo robi co innego: laska odstawiona */
  int crate = !rag && ps.prop == PR_CRATE;
  if (crate) { /* skrzynia między dłońmi (albo jeszcze na stosie), dłonie leżą płasko na jej bokach */
    float sk = portraitPass ? 1 : g_spaceK, cy = cosf(yaw), sy = sinf(yaw), k = ps.propK, cwy, da = ps.propYaw - yaw;
    while (da > 3.1416f) da -= 6.2831853f;
    while (da < -3.1416f) da += 6.2831853f;
    if (da > 1.5708f) da -= 3.1415927f; else if (da < -1.5708f) da += 3.1415927f; /* skrzynia jest symetryczna */
    V3 a = m4_point(bones[B_HAND_L], piv[B_HAND_L]), b = m4_point(bones[B_HAND_R], piv[B_HAND_R]), c = v3((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 0.050f, (a.z + b.z) * 0.5f + 0.030f);
    float dx = (ps.propAt.x - x) / (s * sk), dz = (ps.propAt.z - z) / (s * sk); V3 r = v3(dx * cy - dz * sy, (ps.propAt.y - y) / s, dx * sy + dz * cy);
    if (k > 0) c = v3add(v3mul(c, 1 - k), v3mul(r, k));
    cwy = da * k; float cc = cosf(cwy), cs = sinf(cwy);
    for (int e = -1; e <= 1; e += 2) {
      float gx = e * 0.1525f / s, gz = -0.004f; V3 T = v3(c.x + gx * cc + gz * cs, c.y + 0.050f, c.z - gx * cs + gz * cc); int hk = e < 0;
      kxsk_arm_palm(bones, piv, ARMB[hk], &H->g, !hk, T, v3(-e * cc, 0, e * cs), v3(cs, -0.30f, cc), v3(e * 0.75f, -0.45f, -0.75f), 1); kxsk_mix(ang[hk], KXSK_FLAT, 1);
    }
    V3 w = m4_point(model, c); M4 m = m4_mul(m4_translate(w.x, w.y, w.z), m4_mul(m4_scale(sk, 1, sk), m4_roty(yaw + cwy)));
    crate_draw(&m, 0, tint);
  }
  int prop = !rag && ps.prop && !crate && lod < 2; M4 pm[2];
  if (prop) { /* rzecz ustala, gdzie i jak dłoń ją trzyma; ręka dostosowuje się do niej, a palce zamykają na jej grubości */
    PropAt P; memset(&P, 0, sizeof P); PropHold hd[2]; memset(hd, 0, sizeof hd); const V3 q = bar_grip(H, 0.008f, 0)->c;
    for (int k = 0; k < 2; k++) {
      const M4 *m = &bones[ARMB[k].hand]; float sg = k ? 1.0f : -1.0f;
      P.palm[k] = m4_point(*m, v3(q.x * sg, q.y, q.z)); P.pinch[k] = m4_point(*m, v3(H->pinch.x * sg, H->pinch.y, H->pinch.z)); P.dir[k] = v3norm(v3sub(m4_point(*m, piv[ARMB[k].hand]), m4_point(bones[ARMB[k].fore], piv[ARMB[k].fore])));
    }
    P.neck = m4_point(bones[B_NECK], piv[B_NECK]); P.head = m4_point(bones[B_HEAD], piv[B_HEAD]); P.cig = m4_point(bones[B_HAND_R], H->cig); P.cigD = m4_dir(bones[B_HAND_R], H->cigD);
    if (ps.prop == PR_CANE) { ruch_cane(&ps, piv, &P.tip, &P.palm[1]); g_cane_tip = m4_point(model, P.tip); }
    hand_prop_place(ps.prop, &P, hd, pm);
    for (int k = 0; k < 2; k++) {
      const KxArmBones *a = &ARMB[k]; if (hd[k].pose == PH_PINCH) { kxsk_mix(ang[k], KXSK_PINCH, 1); continue; } if (hd[k].pose == PH_CRADLE) { kxsk_mix(ang[k], KXSK_CRADLE, 1); continue; } if (hd[k].pose == PH_CIG) { kxsk_mix(ang[k], CIG, 1); continue; }
      if (hd[k].pose == PH_NONE) continue;
      const KxBarGrip *bg = hd[k].pose == PH_TAKE ? NULL : bar_grip(H, hd[k].r, hd[k].pose == PH_DIAG); V3 O = m4_point(bones[B_CHEST], piv[a->arm]), E = m4_point(bones[a->fore], piv[a->fore]), W0 = m4_point(bones[a->hand], piv[a->hand]), pl = v3sub(E, v3mul(v3add(O, W0), 0.5f));
      pl = v3dot(pl, pl) > 1e-5f ? v3norm(pl) : v3(0, -0.4f, -1); if (ps.prop == PR_CANE) pl = v3(-0.35f, -0.25f, -1);
      if (!bg) { M4 t = bones[a->hand]; V3 d = v3sub(hd[k].p, P.pinch[k]); t.m[12] += d.x; t.m[13] += d.y; t.m[14] += d.z; kxsk_arm(bones, piv, *a, &H->g, !k, &t, hd[k].p, pl); kxsk_mix(ang[k], KXSK_PINCH, 1); continue; }
      V3 c = bg->c, yy = bg->y, Y = hd[k].y; if (!k) { c.x = -c.x; yy.x = -yy.x; }
      if (hd[k].own > 0) { V3 n = m4_dir(bones[a->hand], yy); if (v3dot(n, Y) > 0) Y = v3norm(v3add(v3mul(Y, hd[k].own), v3mul(n, 1 - hd[k].own))); }
      kxsk_arm_bar(bones, piv, *a, &H->g, !k, hd[k].p, Y, bg, 1.2f, pl, 1); kxsk_mix(ang[k], bg->a, 1);
      if (hd[k].own > 0) { /* rzecz trzymana tylko tą ręką układa się dokładnie wzdłuż dłoni */
        pm[0] = m4_mul(kxb_aim(v3norm(hd[k].y), v3norm(m4_dir(bones[a->hand], yy)), hd[k].p, m4_point(bones[a->hand], c)), pm[0]);
      }
    }
  }
  int nb = skin_bones(h, bones, fingers(portraitPass ? NULL : pose->st, ang) && (lod < 1 || (lod < 2 && (armed || crate || prop || ps.anim == AN_CLIP || ps.anim == AN_AIM))) ? (const float (*)[KXSK_ANG])ang : NULL);
  if (WQ.on) { wq_add(&OUTF[h->outfit], bones, nb); return; }
  if (QA.on == 1 || (QA.on && nb > B_FING_L)) qa_add(h, bones, nb, ang); /* dłoń w spoczynku ma krótszą drogę bez kości palców */
  if (QA.on == 1) return;
  if (lod < 2 || portraitPass) face_apply(h, &ps, pose->st, bones, &model, rag, d2);
  if (lod < 2) r_skin_layers(!lod || d2 < 25); /* lewa strona ubrań: dalej niż parę kroków nie da się jej zobaczyć */
  if (lod < 2 && outfit_skirt(&OUTF[h->outfit])) { KxDrape d; drape_of(&OUTF[h->outfit], piv, bones, &d); r_drape(&d); }
  draw_skin(&h->lod[lod], &model, bones, nb, tint);
  if (armed) { M4 g = m4_mul(model, gun); r_draw(gun_mesh(w, lod > 0), &g, tint); }
  if (prop) hand_prop_draw(ps.prop, &model, pm, tint);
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
void human_studio(int on) { studio = on; } /* postać oglądana z bliska (przymierzalnia): zawsze najdokładniejsza siatka */
void human_flat(int on) { portraitPass = on; } /* rysowanie do tekstury, poza światem */
unsigned human_portrait(int type) { return type >= 0 && type < NTYPES ? HT[type].portrait : 0; }
