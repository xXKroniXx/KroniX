/* Urządzanie wnętrz: z rodzaju lokalu wynikają tapeta, podłoga, meble, rzeczy na ścianach i drobiazgi w kątach.
 * Mapa opisuje tylko to, co ważne dla fabuły; resztę pustej podłogi dekorator wypełnia raz po wczytaniu danych
 * (te same meble przy każdym uruchomieniu), pilnując przejść, drzwi, postaci i miejsc używanych przez skrypty. */
#include "town_int.h"

/* ---------------------------------------------------------------- meble jako kafle 128+ */
enum { PW = 1, PF = 2, PN = 4 /* tylko w pobliżu mebla `near` */, PT = 8 /* wysoki: nie na oknie */ };
static const DressDef DD[DR_COUNT - DR_FIRST] = {
#define D_(code, ...) [code - DR_FIRST] = {__VA_ARGS__}
  D_(DR_FILL, -1, 0.44f, 0, 0, 0),
  D_(DR_POOL, MD_POOL, 0.44f, 0, PF, 0), D_(DR_POOLV, MD_POOL, 0.44f, 0, PF, 0),
  D_(DR_COFFEE, MD_COFFEETABLE, 0.22f, 0, PF | PN, '4', 1), D_(DR_CARD, MD_CARDTABLE, 0.42f, 0, PF, 0, 1),
  D_(DR_KTABLE, MD_KTABLE, 0.42f, 0, PF, 0), D_(DR_PUB, MD_PUBTABLE, 0.42f, 0, PF, 0), D_(DR_TEA, MD_TEATABLE, 0.42f, 0, PF, 0), D_(DR_TABLE, MD_TABLE, 0.42f, 0, PF, 0),
  D_(DR_PALLET, MD_PALLET, 0.50f, 0, PF, 0), D_(DR_SACKS, MD_SACKS, 0.30f, 0.20f, PW, 0), D_(DR_HANDTRUCK, MD_HANDTRUCK, 0.45f, 0.24f, PW | PF, 0),
  D_(DR_TROLLEY, MD_TROLLEY, 0.46f, 0.30f, PW | PF, 0), D_(DR_SCREEN, MD_SCREEN3, 0.95f, 0.36f, PF | PT, 0), D_(DR_LUGGAGE, MD_LUGGAGE, 0.45f, 0.26f, PW | PF, 0),
  D_(DR_FRUIT, MD_DISPLAYF, 0.50f, 0.22f, PW | PF, 0), D_(DR_CANS, MD_DISPLAYC, 0.88f, 0, PF, 0), D_(DR_SHOWCASE, MD_SHOWCASE, 0.58f, 0.26f, PW | PF, 0),
  D_(DR_TYPEDESK, MD_TYPEDESK, 0.55f, 0, PF, 0), D_(DR_ENGINE, MD_ENGINESTAND, 0.48f, 0, PF, 0), D_(DR_TIRES, MD_TIRES, 0.45f, 0.24f, PW, 0),
  D_(DR_SEATS, MD_SEATSROW, 0.60f, 0.32f, PW, 0), D_(DR_ROPE, MD_ROPEPOST, 0.50f, 0, PF, 0), D_(DR_PUNCH, MD_PUNCHBAG, 0.95f, 0, PF, 0),
  D_(DR_SIDEBOARD, MD_SIDEBOARD, 0.50f, 0.345f, PW, 0), D_(DR_CLOCK, MD_CLOCKTALL, 1.05f, 0.40f, PW | PT, 0), D_(DR_PHONO, MD_PHONOCAB, 0.65f, 0.385f, PW, 0),
  D_(DR_SLOT, MD_SLOTM, 0.80f, 0.345f, PW, 0), D_(DR_CIG, MD_CIGM, 0.88f, 0.375f, PW | PT, 0), D_(DR_WORKBENCH, MD_WORKBENCH, 1.03f, 0.335f, PW | PT, 0),
  D_(DR_IRONSTOVE, MD_IRONSTOVE, 0.90f, 0.20f, PW | PT, 0), D_(DR_TUB, MD_BATHTUB, 0.35f, 0.27f, PW, 0), D_(DR_WC, MD_WC, 0.90f, 0.335f, PW | PT, 0),
  D_(DR_BASIN, MD_BASIN, 0.90f, 0.335f, PW | PT, 0), D_(DR_ICEBOX, MD_ICEBOX, 0.88f, 0.335f, PW | PT, 0), D_(DR_SEWING, MD_SEWING, 0.55f, 0.32f, PW, 0),
  D_(DR_NIGHT, MD_NIGHTSTAND, 0.45f, 0.36f, PW | PN, 'B'), D_(DR_BARRELRACK, MD_BARRELRACK, 0.88f, 0.285f, PW | PT, 0), D_(DR_TOOLCHEST, MD_TOOLCHEST, 0.52f, 0.355f, PW, 0),
  D_(DR_MAILBOX, MD_MAILBOXES, 0.40f, 0.345f, PW, 0), D_(DR_BOOTH, MD_PHONEBOOTH, 1.22f, 0.275f, PW | PT, 0), D_(DR_SAFE, MD_BIGSAFE, 0.74f, 0.305f, PW, 0),
  D_(DR_VITRINE, MD_VITRINE, 1.10f, 0.335f, PW | PT, 0), D_(DR_SCALE, MD_SCALE, 1.05f, 0.385f, PW | PT, 0), D_(DR_BREAD, MD_BREADRACK, 1.10f, 0.335f, PW | PT, 0),
  D_(DR_CANDLES, MD_CANDLESTAND, 0.55f, 0.36f, PW, 0), D_(DR_CONFESS, MD_CONFESSIONAL, 1.30f, 0.285f, PW | PT, 0), D_(DR_CABINET, MD_CABINET, 1.00f, 0.28f, PW | PT, 0),
  D_(DR_LOCKERS, MD_LOCKERS, 1.15f, 0.29f, PW | PT, 0), D_(DR_NEWSSTAND, MD_NEWSSTAND, 1.30f, 0.05f, PF | PT, 0), D_(DR_RADIO, MD_GRAMOPHONE, 0.90f, 0.20f, PW, 0),
  D_(DR_STUP, MD_CRATE, 1.45f, 0, 0, 0), D_(DR_STDN, MD_CRATE, 0.45f, 0, 0, 0), D_(DR_LIFT, MD_CRATE, 9, 0, 0, 0), D_(DR_BEDROLL, MD_BED, 0.30f, 0, 0, 0),
  D_(DR_BARS, MD_CELLBARS, 0.10f, 0, 0, 0), D_(DR_GATE, MD_CELLGATE, 0.10f, 0, 0, 0), D_(DR_BUNK, MD_BUNK, 0.80f, 0, 0, 0),
#undef D_
};
const DressDef *dress_def(int c) { return c >= DR_FIRST && c < DR_COUNT ? &DD[c - DR_FIRST] : NULL; }

/* ---------------------------------------------------------------- rodzaje wnętrz */
int room_theme(const MapDef *m) {
  static const struct { const char *id; int th; } T[] = {
    {"dom", TH_HOME}, {"mieszkanie", TH_HOME}, {"apartament", TH_RICH}, {"willa", TH_RICH}, {"op_hq", TH_RICH}, {"gabinet", TH_OFFICE}, {"bukmacher", TH_BOOKIE},
    {"melina", TH_BAR}, {"s_pub", TH_BAR}, {"klub", TH_CLUB}, {"kasyno", TH_CASINO}, {"trattoria", TH_RESTAURANT}, {"s_restauracja", TH_RESTAURANT},
    {"herbaciarnia", TH_TEA}, {"s_herbaciarnia", TH_TEA}, {"s_chopsuey", TH_TEA}, {"komenda", TH_POLICE}, {"archiwum", TH_ARCHIVE}, {"op_bank", TH_BANK},
    {"szpital", TH_HOSPITAL}, {"s_apteka", TH_PHARMACY}, {"s_delikatesy", TH_SHOP}, {"s_trafika", TH_TOBACCO}, {"sklep", TH_HARDWARE}, {"piekarnia", TH_BAKERY}, {"s_piekarnia", TH_BAKERY},
    {"s_lombard", TH_PAWN}, {"dworzec", TH_STATION}, {"s_stacja", TH_GASSHOP}, {"browar", TH_BREWERY}, {"op_magazyn", TH_WAREHOUSE}, {"huta", TH_FOUNDRY}, {"warsztat", TH_GARAGE},
    {"salon_aut", TH_SALON}, {"hala", TH_GYM}, {"kosciol", TH_CHURCH}, {"pracownia", TH_ATELIER}, {"cela", TH_JAIL}};
  if (!m->interior || m->city) return TH_NONE;
  if (m->theme) return m->theme;
  for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i].id, m->id)) return T[i].th;
  return TH_NONE;
}
int room_windows(const MapDef *m) {
  switch (room_theme(m)) { case TH_NONE: case TH_CLUB: case TH_CASINO: case TH_ARCHIVE: case TH_BREWERY: case TH_GYM: case TH_FOUNDRY: case TH_WAREHOUSE: case TH_CHURCH: case TH_BOOKIE: case TH_GARAGE: case TH_CINEMA: return 0; }
  return strcmp(m->id, "melina") != 0;
}
static uint32_t seed_of(const MapDef *m) { uint32_t h = 2166136261u; for (const char *s = m->id; *s; s++) h = (h ^ (u8)*s) * 16777619u; return h ^ (uint32_t)m->seed * 2654435761u; }

/* barwy i materiały: kilka zestawów na rodzaj, wybór według nazwy albo ziarna budynku */
RoomStyle room_style_of(int th, uint32_t h) {
  RoomStyle s; int k = (int)(h >> 7 & 3), q = (int)(h >> 11 & 3);
  static const uint32_t DARK = 0xFF3A2414, IVORY = 0xFFE8E0CC;
  static const uint32_t FLOOR[4] = {0xFFFFF2D4, 0xFFE6CDA4, 0xFFC49E74, 0xFFFFE4B8};
  s = (RoomStyle){0, 0xFFFFFFFF, 0, 0xFFFFFFFF, DARK, 0xFFD8CCB0, L_WOODFLOOR, FLOOR[q], 0, (int)(h >> 15 & 3)};
  switch (th) {
    case TH_HOME: { static const uint32_t C[4] = {0xFFE8DCC0, 0xFFB8C8CC, 0xFFC4CCAC, 0xFFE0BEB0}; s.wall = k & 1 ? L_WP_FLORAL : L_WP_STRIPE; s.wallC = C[k]; if (q & 1) { static const uint32_t W[4] = {0xFFD8CCB0, 0xFF8AA0A4, 0xFF8E9A78, 0xFFB89080}; s.wain = 2; s.wainC = W[k]; s.railC = IVORY; } break; }
    case TH_RICH: { static const uint32_t C[4] = {0xFF6E8A6C, 0xFF9A4A46, 0xFF56708E, 0xFFC8AC6C}; s.wall = L_WP_DAMASK; s.wallC = C[k]; s.fl = L_PARQUET; break; }
    case TH_BAR: { static const uint32_t C[4] = {0xFF8E7048, 0xFF6A7A54, 0xFF8A4E3E, 0xFF7A6A58}; s.wall = q & 1 ? L_PLASTER : L_WP_DAMASK; s.wallC = C[k]; s.floorC = 0xFFB08A68; break; }
    case TH_CLUB: case TH_CASINO: { static const uint32_t C[4] = {0xFF8A2E34, 0xFF3E4E7E, 0xFF7A2A4A, 0xFF9A7A3A}; s.wall = L_WP_DAMASK; s.wallC = C[k]; s.fl = L_PARQUET; break; }
    case TH_RESTAURANT: { static const uint32_t C[4] = {0xFFB85A4A, 0xFFD8B070, 0xFF8AA07A, 0xFFC89070}; s.wall = k & 1 ? L_WP_STRIPE : L_WP_DAMASK; s.wallC = C[k]; break; }
    case TH_TEA: s.wall = L_WP_DAMASK; s.wallC = k & 1 ? 0xFFB04038 : 0xFFC8A050; s.floorC = 0xFFB88A60; s.wainC = 0xFFE07A5A; break;
    case TH_OFFICE: case TH_BOOKIE: case TH_ATELIER: { static const uint32_t C[4] = {0xFFB8B890, 0xFFC8B48A, 0xFF9AAAA0, 0xFFC4A888}; s.wall = th == TH_BOOKIE ? L_PLASTER : L_WP_STRIPE; s.wallC = C[k]; if (th == TH_OFFICE) s.fl = L_PARQUET; break; }
    case TH_POLICE: case TH_ARCHIVE: s.wall = L_PLASTER; s.wallC = 0xFFE4E2C8; s.wain = 2; s.wainC = th == TH_POLICE ? 0xFF6E8A72 : 0xFF8A7A5E; s.railC = 0xFF3E4E42; break;
    case TH_BANK: case TH_LOBBY: case TH_HOTEL: s.wall = L_PLASTER; s.wallC = th == TH_BANK ? 0xFFF0E8D4 : k & 1 ? 0xFFE0C8A0 : 0xFFD8D4C0; s.wain = 3; s.wainC = k & 1 ? 0xFFD8C0A0 : 0xFFB8C4B8; { static const uint32_t L_[4] = {0xFF6A4A32, 0xFFE2DAC6, 0xFF54402E, 0xFF7E5C40}; s.railC = L_[q]; } if (th == TH_HOTEL) { s.wall = L_WP_DAMASK; s.wallC = k & 1 ? 0xFFB88A5A : 0xFF8A9A72; s.fl = L_PARQUET; } break;
    case TH_HOSPITAL: case TH_PHARMACY: s.wall = L_PLASTER; s.wallC = th == TH_HOSPITAL ? 0xFFE0F0E6 : 0xFFF4EEDC; s.wain = 1; s.railC = 0xFFDDE4DE; s.cornC = 0xFFF0F0E8; s.tile = L_HEXTILE; break;
    case TH_BAKERY: s.wall = L_PLASTER; s.wallC = 0xFFF2DEB4; s.wain = 1; s.railC = 0xFF8A5A34; s.tile = L_HEXTILE; break;
    case TH_SHOP: case TH_TOBACCO: case TH_HARDWARE: case TH_PAWN: case TH_GASSHOP: { static const uint32_t C[4] = {0xFFD8D8B4, 0xFFE8CC9C, 0xFFBCCEC8, 0xFFE0C0A8}; s.wall = k & 1 ? L_WP_STRIPE : L_PLASTER; s.wallC = C[k]; break; }
    case TH_STATION: s.wall = L_PLASTER; s.wallC = 0xFFEADCC0; s.wain = 3; s.wainC = 0xFFD0B898; s.railC = 0xFF6A5438; break;
    case TH_SALON: s.wall = L_PLASTER; s.wallC = 0xFFE8DCC4; s.wain = 3; s.wainC = 0xFFC8C4B8; s.railC = 0xFF6A4E38; break;
    case TH_STAIRS: { static const uint32_t C[4] = {0xFFE4D8BC, 0xFFD0D8C8, 0xFFE0CCB0, 0xFFCCD2D8}, W[4] = {0xFF6E4A30, 0xFF4E6A58, 0xFF7A3E34, 0xFF4A5A70}; s.wall = L_PLASTER; s.wallC = C[k]; s.wain = 2; s.wainC = W[(k + q) & 3]; s.railC = 0xFF4A3020; s.tile = q & 1 ? L_HEXTILE : 0; break; }
    case TH_JAIL: s.wall = L_PLASTER; s.wallC = 0xFFB0BCC0; s.wain = 2; s.wainC = 0xFF55686A; s.railC = 0xFF3A4440; s.cornC = 0xFFA8ACA2; break;
    case TH_CINEMA: s.wall = L_WP_DAMASK; s.wallC = 0xFF7A2428; s.railC = 0xFFB08A3A; break;
  }
  return s;
}
const RoomStyle *room_style(const MapDef *m) {
  static RoomStyle s; static const MapDef *last; static int lseed;
  if (last != m || lseed != m->seed) { last = m; lseed = m->seed; s = room_style_of(room_theme(m), seed_of(m)); }
  return &s;
}

/* ---------------------------------------------------------------- co gdzie stoi: kod kafla, waga, najwięcej sztuk na 100 kafli podłogi */
typedef struct { short code; u8 w, max; } Pick;
typedef struct { Pick p[18]; u8 wall, mid; /* jaka część ściany i środka ma być zajęta (%) */ } Dress;
static const Dress DRESS[TH_COUNT] = {
  [TH_HOME] = {{{DR_NIGHT, 30, 1}, {DR_COFFEE, 30, 1}, {DR_SIDEBOARD, 9, 1}, {DR_PHONO, 8, 1}, {DR_ICEBOX, 8, 1}, {DR_SEWING, 7, 1}, {DR_TUB, 6, 1}, {DR_BASIN, 5, 1}, {DR_VITRINE, 5, 1}, {DR_CLOCK, 4, 1}, {'6', 4, 1}, {'5', 5, 1}, {'u', 4, 1}}, 72, 34},
  [TH_RICH] = {{{DR_NIGHT, 30, 1}, {DR_COFFEE, 30, 2}, {DR_VITRINE, 9, 1}, {DR_CLOCK, 9, 1}, {DR_PHONO, 8, 1}, {DR_SIDEBOARD, 9, 1}, {DR_RADIO, 6, 1}, {'5', 9, 2}, {'4', 9, 2}, {'p', 7, 2}, {'7', 6, 2}, {DR_SAFE, 3, 1}, {DR_POOL, 5, 1}, {DR_CARD, 6, 1}, {'u', 8, 2}, {'f', 4, 1}, {DR_ICEBOX, 3, 1}}, 72, 27},
  [TH_BAR] = {{{DR_SLOT, 8, 2}, {DR_CIG, 8, 1}, {DR_BOOTH, 6, 1}, {DR_BARRELRACK, 9, 2}, {DR_IRONSTOVE, 6, 1}, {DR_PHONO, 5, 1}, {DR_PUB, 20, 5}, {DR_CARD, 9, 1}, {DR_POOL, 12, 1}, {'8', 5, 1}, {DR_SIDEBOARD, 4, 1}, {'e', 6, 1}}, 65, 44},
  [TH_CLUB] = {{{DR_TABLE, 20, 5}, {DR_CIG, 8, 1}, {DR_BOOTH, 6, 1}, {'4', 14, 3}, {'5', 6, 2}, {'p', 8, 2}, {DR_CARD, 6, 1}, {DR_ROPE, 3, 1}, {DR_VITRINE, 3, 1}, {'8', 4, 1}, {DR_COFFEE, 10, 2}}, 65, 51},
  [TH_CASINO] = {{{DR_SLOT, 26, 5}, {DR_CARD, 24, 5}, {DR_POOL, 10, 1}, {'4', 7, 1}, {'5', 5, 1}, {DR_CIG, 6, 1}, {DR_ROPE, 5, 1}, {DR_SAFE, 4, 1}, {DR_BOOTH, 4, 1}, {'p', 6, 1}, {DR_VITRINE, 3, 1}, {DR_COFFEE, 8, 1}}, 72, 57},
  [TH_RESTAURANT] = {{{DR_TABLE, 20, 3}, {DR_VITRINE, 8, 1}, {DR_SIDEBOARD, 10, 2}, {'8', 6, 1}, {'p', 8, 2}, {DR_CLOCK, 5, 1}, {DR_PHONO, 5, 1}, {DR_CIG, 5, 1}, {'5', 3, 1}, {DR_BARRELRACK, 5, 1}, {DR_BOOTH, 3, 1}, {'4', 3, 1}}, 65, 37},
  [TH_TEA] = {{{DR_TEA, 18, 4}, {DR_SCREEN, 10, 2}, {DR_VITRINE, 8, 1}, {DR_SIDEBOARD, 6, 1}, {'p', 10, 2}, {'6', 4, 1}, {DR_CIG, 3, 1}, {DR_CLOCK, 3, 1}, {'4', 5, 1}}, 61, 44},
  [TH_OFFICE] = {{{DR_COFFEE, 24, 1}, {DR_CABINET, 9, 2}, {'4', 9, 2}, {'5', 8, 2}, {DR_VITRINE, 6, 1}, {DR_SAFE, 6, 1}, {DR_CLOCK, 7, 1}, {DR_PHONO, 5, 1}, {DR_TYPEDESK, 9, 1}, {'8', 5, 1}, {'7', 5, 2}, {DR_SIDEBOARD, 6, 1}, {'p', 4, 1}, {DR_POOL, 4, 1}, {DR_CARD, 4, 1}}, 68, 30},
  [TH_POLICE] = {{{DR_CABINET, 14, 3}, {DR_TYPEDESK, 16, 2}, {'e', 8, 1}, {DR_LOCKERS, 8, 1}, {DR_BOOTH, 5, 1}, {DR_SAFE, 4, 1}, {DR_MAILBOX, 4, 1}, {'8', 4, 1}, {DR_WC, 6, 1}, {DR_IRONSTOVE, 4, 1}, {DR_BASIN, 4, 1}}, 68, 27},
  [TH_ARCHIVE] = {{{DR_CABINET, 20, 5}, {DR_TYPEDESK, 9, 2}, {'S', 14, 3}, {DR_HANDTRUCK, 5, 1}, {'u', 6, 1}, {DR_SAFE, 4, 1}, {DR_LOCKERS, 4, 1}, {'X', 5, 1}}, 72, 23},
  [TH_BANK] = {{{DR_TYPEDESK, 12, 2}, {DR_SAFE, 9, 1}, {DR_ROPE, 12, 2}, {'p', 10, 2}, {'4', 7, 1}, {DR_CLOCK, 6, 1}, {DR_BOOTH, 5, 1}, {DR_CABINET, 9, 1}, {'5', 5, 1}, {DR_COFFEE, 8, 1}, {'e', 4, 1}}, 55, 27},
  [TH_HOSPITAL] = {{{DR_NIGHT, 30, 3}, {DR_SCREEN, 12, 2}, {DR_TROLLEY, 14, 2}, {DR_BASIN, 9, 2}, {DR_CABINET, 7, 1}, {'e', 6, 1}, {DR_SCALE, 7, 1}, {DR_TYPEDESK, 6, 1}, {'p', 4, 1}, {DR_BOOTH, 3, 1}}, 68, 30},
  [TH_PHARMACY] = {{{DR_SCALE, 14, 1}, {DR_SHOWCASE, 12, 2}, {DR_VITRINE, 9, 1}, {DR_BOOTH, 6, 1}, {DR_CIG, 3, 1}, {DR_CANS, 8, 1}, {'e', 4, 1}}, 55, 37},
  [TH_SHOP] = {{{DR_FRUIT, 16, 3}, {DR_CANS, 14, 2}, {DR_SACKS, 9, 2}, {DR_ICEBOX, 7, 1}, {'k', 6, 1}, {DR_SCALE, 5, 1}, {DR_HANDTRUCK, 4, 1}, {DR_SHOWCASE, 4, 1}, {'X', 4, 1}}, 65, 44},
  [TH_TOBACCO] = {{{DR_CIG, 12, 1}, {DR_SHOWCASE, 10, 1}, {DR_VITRINE, 7, 1}, {DR_CANS, 5, 1}, {'5', 6, 1}, {DR_PHONO, 5, 1}, {DR_SCALE, 4, 1}}, 61, 40},
  [TH_HARDWARE] = {{{DR_WORKBENCH, 10, 1}, {DR_TOOLCHEST, 9, 1}, {'S', 10, 2}, {'k', 6, 1}, {DR_SACKS, 8, 1}, {DR_CANS, 8, 1}, {DR_SHOWCASE, 6, 1}, {DR_IRONSTOVE, 5, 1}, {DR_HANDTRUCK, 5, 1}, {'X', 4, 1}}, 72, 37},
  [TH_BAKERY] = {{{DR_BREAD, 22, 3}, {DR_SACKS, 13, 2}, {DR_KTABLE, 7, 1}, {DR_FRUIT, 5, 1}, {DR_SHOWCASE, 7, 1}, {DR_IRONSTOVE, 4, 1}, {'X', 4, 1}, {DR_SIDEBOARD, 4, 1}, {DR_BASIN, 4, 1}, {DR_TROLLEY, 3, 1}}, 72, 37},
  [TH_PAWN] = {{{DR_SHOWCASE, 12, 2}, {DR_CLOCK, 8, 2}, {DR_PHONO, 8, 1}, {DR_SEWING, 7, 1}, {DR_LUGGAGE, 9, 2}, {DR_RADIO, 7, 1}, {DR_SAFE, 6, 1}, {DR_VITRINE, 6, 1}, {'6', 4, 1}, {'5', 4, 1}}, 72, 44},
  [TH_STATION] = {{{DR_LUGGAGE, 16, 3}, {DR_BOOTH, 12, 2}, {DR_NEWSSTAND, 9, 1}, {DR_LOCKERS, 14, 2}, {DR_CIG, 5, 1}, {DR_SCALE, 5, 1}, {DR_ROPE, 7, 1}, {DR_HANDTRUCK, 7, 1}, {DR_MAILBOX, 5, 1}, {DR_FRUIT, 3, 1}, {'p', 6, 1}, {'e', 8, 1}}, 72, 22},
  [TH_GASSHOP] = {{{DR_TIRES, 14, 2}, {DR_CIG, 6, 1}, {DR_ICEBOX, 7, 1}, {DR_TOOLCHEST, 7, 1}, {DR_CANS, 9, 1}, {DR_IRONSTOVE, 5, 1}, {DR_SCALE, 4, 1}, {DR_WORKBENCH, 5, 1}}, 68, 34},
  [TH_BREWERY] = {{{DR_BARRELRACK, 22, 3}, {DR_PALLET, 14, 2}, {DR_SACKS, 10, 2}, {DR_HANDTRUCK, 7, 1}, {DR_WORKBENCH, 6, 1}, {DR_IRONSTOVE, 4, 1}, {DR_TOOLCHEST, 4, 1}, {'S', 5, 1}, {'V', 5, 1}, {DR_TYPEDESK, 2, 1}}, 65, 23},
  [TH_WAREHOUSE] = {{{DR_PALLET, 22, 3}, {DR_HANDTRUCK, 8, 1}, {DR_SACKS, 9, 2}, {'S', 12, 2}, {DR_WORKBENCH, 6, 1}, {DR_BARRELRACK, 6, 1}, {DR_TOOLCHEST, 4, 1}, {DR_TIRES, 4, 1}, {DR_TYPEDESK, 3, 1}, {DR_LOCKERS, 4, 1}}, 61, 22},
  [TH_FOUNDRY] = {{{DR_PALLET, 12, 2}, {DR_WORKBENCH, 11, 2}, {DR_ENGINE, 8, 1}, {DR_TOOLCHEST, 8, 1}, {DR_LOCKERS, 8, 1}, {DR_HANDTRUCK, 6, 1}, {DR_BARRELRACK, 3, 1}, {'m', 6, 1}, {DR_SACKS, 5, 1}}, 55, 18},
  [TH_GARAGE] = {{{DR_WORKBENCH, 14, 2}, {DR_TIRES, 13, 2}, {DR_TOOLCHEST, 11, 2}, {DR_ENGINE, 12, 1}, {DR_IRONSTOVE, 5, 1}, {DR_LOCKERS, 6, 1}, {DR_HANDTRUCK, 4, 1}, {'k', 5, 1}}, 72, 20},
  [TH_SALON] = {{{DR_TIRES, 5, 1}, {DR_ROPE, 9, 1}, {'4', 9, 2}, {'5', 8, 2}, {DR_COFFEE, 12, 1}, {DR_VITRINE, 6, 1}, {DR_TYPEDESK, 8, 1}, {'p', 8, 1}, {DR_CLOCK, 5, 1}, {DR_CABINET, 5, 1}, {DR_PHONO, 3, 1}, {DR_ENGINE, 5, 1}}, 58, 17},
  [TH_GYM] = {{{DR_PUNCH, 18, 2}, {DR_LOCKERS, 14, 2}, {'e', 10, 1}, {DR_SEATS, 12, 2}, {DR_BASIN, 4, 1}, {DR_SCALE, 6, 1}, {DR_TROLLEY, 3, 1}, {DR_WORKBENCH, 2, 1}, {DR_IRONSTOVE, 4, 1}}, 72, 20},
  [TH_CHURCH] = {{{DR_CANDLES, 16, 2}, {DR_CONFESS, 10, 1}, {'p', 7, 2}, {'e', 5, 1}}, 48, 0},
  [TH_BOOKIE] = {{{DR_TYPEDESK, 16, 2}, {DR_CABINET, 12, 2}, {DR_SAFE, 7, 1}, {DR_BOOTH, 10, 2}, {DR_CARD, 9, 1}, {'e', 9, 1}, {DR_PUB, 8, 1}, {DR_CIG, 5, 1}, {'8', 5, 1}, {DR_IRONSTOVE, 5, 1}, {DR_PHONO, 6, 1}, {'4', 4, 1}}, 72, 47},
  [TH_ATELIER] = {{{DR_WORKBENCH, 12, 1}, {DR_CLOCK, 18, 3}, {DR_SHOWCASE, 8, 1}, {DR_VITRINE, 6, 1}, {DR_NIGHT, 14, 1}, {DR_IRONSTOVE, 6, 1}, {DR_SAFE, 3, 1}, {'5', 4, 1}}, 72, 34},
  [TH_LOBBY] = {{{DR_MAILBOX, 14, 1}, {DR_BOOTH, 10, 1}, {'4', 9, 1}, {'5', 9, 2}, {DR_COFFEE, 14, 1}, {'p', 10, 2}, {DR_CIG, 6, 1}, {DR_CLOCK, 7, 1}, {'7', 5, 1}, {DR_TYPEDESK, 6, 1}, {DR_CABINET, 5, 1}, {DR_ROPE, 3, 1}, {'e', 5, 1}}, 68, 27},
  [TH_HOTEL] = {{{DR_LUGGAGE, 14, 2}, {'4', 12, 2}, {'5', 11, 2}, {DR_COFFEE, 18, 2}, {'p', 9, 2}, {DR_BOOTH, 8, 1}, {DR_CIG, 6, 1}, {DR_CLOCK, 7, 1}, {DR_PHONO, 4, 1}, {'7', 6, 2}, {DR_SIDEBOARD, 4, 1}, {DR_HANDTRUCK, 3, 1}, {'P', 2, 1}}, 71, 30},
  [TH_STAIRS] = {{{DR_MAILBOX, 12, 1}, {'e', 10, 1}, {DR_IRONSTOVE, 5, 1}, {'p', 8, 1}, {'8', 6, 1}, {DR_BOOTH, 4, 1}, {'6', 3, 1}, {DR_LUGGAGE, 3, 1}}, 26, 0},
  [TH_CINEMA] = {{{DR_SEATS, 10, 2}, {DR_CIG, 6, 1}, {DR_ROPE, 14, 2}, {'p', 8, 2}, {DR_BOOTH, 6, 1}, {DR_SCALE, 5, 1}, {DR_SHOWCASE, 7, 1}, {'5', 5, 1}}, 61, 27},
};
/* rzeczy na ścianach: model, waga, najwięcej na wnętrze */
typedef struct { short md; u8 w, max; } Hang;
#define H_HOME {MD_WPHOTOS, 12, 2}, {MD_WMIRROR, 8, 1}, {MD_WSHELF, 10, 2}, {MD_WPLATES, 8, 1}, {MD_WCROSS, 7, 1}, {MD_WCALENDAR, 7, 1}, {MD_WCLOCK, 7, 1}, {MD_WHOOKS, 9, 1}
static const Hang HANG[TH_COUNT][11] = {
  [TH_HOME] = {H_HOME}, [TH_RICH] = {{MD_WPHOTOS, 10, 3}, {MD_WMIRROR, 12, 2}, {MD_WPLATES, 7, 1}, {MD_WSHELF, 6, 1}, {MD_WCLOCK, 5, 1}, {MD_WPHONE, 4, 1}, {MD_WMAP, 3, 1}},
  [TH_BAR] = {{MD_WDART, 9, 1}, {MD_WBEER, 11, 2}, {MD_WPOSTER1, 8, 1}, {MD_WMIRROR, 6, 1}, {MD_WPHOTOS, 10, 2}, {MD_WPENNANTS, 7, 2}, {MD_WPHONE, 5, 1}, {MD_WHOOKS, 7, 1}, {MD_WCLOCK, 5, 1}, {MD_WMENU, 5, 1}},
  [TH_CLUB] = {{MD_WPOSTER1, 12, 3}, {MD_WMIRROR, 10, 3}, {MD_WPHOTOS, 12, 4}, {MD_WBEER, 4, 1}, {MD_WHOOKS, 4, 1}}, [TH_CASINO] = {{MD_WMIRROR, 12, 4}, {MD_WPHOTOS, 10, 3}, {MD_WCLOCK, 5, 1}, {MD_WPHONE, 4, 1}, {MD_WPOSTER1, 5, 1}, {MD_WMENU, 4, 1}},
  [TH_RESTAURANT] = {{MD_WPHOTOS, 12, 4}, {MD_WPLATES, 11, 3}, {MD_WMENU, 9, 2}, {MD_WMIRROR, 7, 1}, {MD_WHOOKS, 8, 1}, {MD_WCLOCK, 6, 1}, {MD_WSHELF, 6, 2}, {MD_WPHONE, 4, 1}},
  [TH_TEA] = {{MD_WPLATES, 14, 3}, {MD_WMENU, 8, 1}, {MD_WMIRROR, 6, 1}, {MD_WSHELF, 9, 2}, {MD_WPHOTOS, 6, 1}, {MD_WCALENDAR, 7, 1}},
  [TH_OFFICE] = {{MD_WPHOTOS, 12, 3}, {MD_WMAP, 9, 1}, {MD_WCLOCK, 7, 1}, {MD_WSHELF, 6, 1}, {MD_WMIRROR, 5, 1}, {MD_WCALENDAR, 7, 1}, {MD_WHOOKS, 6, 1}},
  [TH_POLICE] = {{MD_WNOTICE, 14, 3}, {MD_WMAP, 9, 1}, {MD_WCLOCK, 8, 1}, {MD_WHOOKS, 7, 2}, {MD_WPHONE, 6, 1}, {MD_WCALENDAR, 6, 1}, {MD_WEXT, 6, 1}, {MD_WPHOTOS, 5, 1}, {MD_WFUSE, 3, 1}},
  [TH_ARCHIVE] = {{MD_WNOTICE, 9, 2}, {MD_WMAP, 7, 2}, {MD_WCLOCK, 7, 2}, {MD_WPIPES, 7, 3}, {MD_WFUSE, 6, 2}, {MD_WEXT, 8, 3}, {MD_WCALENDAR, 6, 2}, {MD_WHOOKS, 5, 1}},
  [TH_BANK] = {{MD_WCLOCK, 9, 1}, {MD_WNOTICE, 7, 1}, {MD_WPHOTOS, 9, 2}, {MD_WMAP, 7, 1}, {MD_WPHONE, 5, 1}, {MD_WPOSTER3, 6, 1}, {MD_WCALENDAR, 5, 1}},
  [TH_HOSPITAL] = {{MD_WMEDCAB, 14, 3}, {MD_WCROSS, 9, 2}, {MD_WCLOCK, 7, 1}, {MD_WNOTICE, 8, 1}, {MD_WEXT, 6, 1}, {MD_WCALENDAR, 6, 1}, {MD_WPHONE, 5, 1}, {MD_WHOOKS, 4, 1}},
  [TH_PHARMACY] = {{MD_WMEDCAB, 14, 2}, {MD_WPOSTER3, 6, 1}, {MD_WCLOCK, 7, 1}, {MD_WMENU, 6, 1}, {MD_WCALENDAR, 6, 1}, {MD_WPHONE, 5, 1}, {MD_WMIRROR, 5, 1}},
  [TH_SHOP] = {{MD_WMENU, 10, 2}, {MD_WCALENDAR, 8, 1}, {MD_WCLOCK, 7, 1}, {MD_WPOSTER2, 7, 1}, {MD_WPOSTER3, 6, 1}, {MD_WSHELF, 9, 2}, {MD_WPHONE, 5, 1}, {MD_WNOTICE, 5, 1}},
  [TH_TOBACCO] = {{MD_WPOSTER1, 9, 1}, {MD_WPHOTOS, 8, 1}, {MD_WCLOCK, 8, 1}, {MD_WSHELF, 9, 1}, {MD_WMIRROR, 7, 1}, {MD_WPOSTER3, 6, 1}, {MD_WCALENDAR, 6, 1}},
  [TH_HARDWARE] = {{MD_WTOOLS, 16, 4}, {MD_WCALENDAR, 7, 1}, {MD_WCLOCK, 6, 1}, {MD_WPOSTER2, 5, 1}, {MD_WSHELF, 8, 1}, {MD_WFUSE, 4, 1}},
  [TH_BAKERY] = {{MD_WMENU, 11, 2}, {MD_WCROSS, 7, 1}, {MD_WCLOCK, 8, 1}, {MD_WSHELF, 10, 2}, {MD_WPHOTOS, 7, 1}, {MD_WCALENDAR, 7, 1}, {MD_WPLATES, 6, 1}, {MD_WHOOKS, 5, 1}},
  [TH_PAWN] = {{MD_WPHOTOS, 10, 2}, {MD_WMIRROR, 10, 2}, {MD_WCLOCK, 12, 3}, {MD_WSHELF, 9, 2}, {MD_WPLATES, 7, 1}, {MD_WTOOLS, 5, 1}, {MD_WMENU, 4, 1}},
  [TH_STATION] = {{MD_WCLOCK, 9, 3}, {MD_WMAP, 10, 3}, {MD_WNOTICE, 9, 3}, {MD_WPOSTER1, 8, 2}, {MD_WPOSTER2, 8, 2}, {MD_WPOSTER3, 9, 3}, {MD_WPHONE, 5, 2}, {MD_WEXT, 4, 2}, {MD_WMENU, 4, 1}},
  [TH_GASSHOP] = {{MD_WTOOLS, 9, 1}, {MD_WMAP, 10, 1}, {MD_WCALENDAR, 8, 1}, {MD_WPOSTER3, 6, 1}, {MD_WCLOCK, 6, 1}, {MD_WEXT, 6, 1}, {MD_WPHONE, 5, 1}, {MD_WPENNANTS, 5, 1}},
  [TH_BREWERY] = {{MD_WPIPES, 18, 8}, {MD_WFUSE, 7, 3}, {MD_WEXT, 7, 3}, {MD_WTOOLS, 7, 2}, {MD_WCALENDAR, 3, 1}, {MD_WNOTICE, 4, 1}, {MD_WCLOCK, 3, 1}, {MD_WHOOKS, 4, 1}},
  [TH_WAREHOUSE] = {{MD_WPIPES, 12, 6}, {MD_WFUSE, 8, 3}, {MD_WEXT, 9, 4}, {MD_WTOOLS, 6, 2}, {MD_WNOTICE, 6, 2}, {MD_WCLOCK, 4, 1}, {MD_WPOSTER2, 5, 2}, {MD_WHOOKS, 4, 1}},
  [TH_FOUNDRY] = {{MD_WPIPES, 18, 10}, {MD_WFUSE, 9, 4}, {MD_WEXT, 8, 4}, {MD_WTOOLS, 9, 4}, {MD_WNOTICE, 6, 2}, {MD_WCLOCK, 5, 2}, {MD_WHOOKS, 5, 2}},
  [TH_GARAGE] = {{MD_WTOOLS, 18, 4}, {MD_WPOSTER3, 6, 1}, {MD_WCALENDAR, 8, 1}, {MD_WFUSE, 7, 1}, {MD_WEXT, 7, 1}, {MD_WCLOCK, 6, 1}, {MD_WPIPES, 6, 1}, {MD_WPENNANTS, 5, 1}, {MD_WMAP, 5, 1}},
  [TH_SALON] = {{MD_WPOSTER3, 9, 2}, {MD_WPHOTOS, 12, 4}, {MD_WCLOCK, 7, 1}, {MD_WPENNANTS, 10, 3}, {MD_WMAP, 6, 1}, {MD_WMIRROR, 6, 1}, {MD_WPHONE, 4, 1}},
  [TH_GYM] = {{MD_WPOSTER1, 8, 2}, {MD_WPHOTOS, 12, 4}, {MD_WPENNANTS, 10, 3}, {MD_WMIRROR, 9, 2}, {MD_WCLOCK, 6, 1}, {MD_WHOOKS, 8, 2}, {MD_WPIPES, 5, 2}, {MD_WNOTICE, 6, 1}, {MD_WPOSTER2, 5, 1}},
  [TH_CHURCH] = {{MD_WCROSS, 16, 6}, {MD_WNOTICE, 3, 1}},
  [TH_BOOKIE] = {{MD_WNOTICE, 12, 2}, {MD_WMENU, 13, 3}, {MD_WPHONE, 9, 2}, {MD_WCLOCK, 8, 1}, {MD_WMAP, 6, 1}, {MD_WPENNANTS, 7, 1}, {MD_WPHOTOS, 8, 1}, {MD_WCALENDAR, 6, 1}, {MD_WHOOKS, 6, 1}},
  [TH_ATELIER] = {{MD_WCLOCK, 24, 5}, {MD_WTOOLS, 9, 1}, {MD_WPHOTOS, 8, 1}, {MD_WSHELF, 9, 1}, {MD_WCALENDAR, 6, 1}, {MD_WHOOKS, 6, 1}},
  [TH_LOBBY] = {{MD_WNOTICE, 9, 1}, {MD_WMIRROR, 9, 1}, {MD_WPHOTOS, 8, 2}, {MD_WCLOCK, 8, 1}, {MD_WPHONE, 7, 1}, {MD_WMAP, 5, 1}, {MD_WEXT, 5, 1}, {MD_WHOOKS, 4, 1}},
  [TH_HOTEL] = {{MD_WMIRROR, 10, 2}, {MD_WPHOTOS, 10, 3}, {MD_WCLOCK, 8, 1}, {MD_WMAP, 5, 1}, {MD_WPHONE, 6, 1}, {MD_WPOSTER3, 5, 1}, {MD_WPLATES, 5, 1}},
  [TH_STAIRS] = {{MD_WNOTICE, 9, 1}, {MD_WHOOKS, 6, 1}, {MD_WFUSE, 7, 1}, {MD_WPIPES, 7, 1}, {MD_WPHONE, 6, 1}, {MD_WEXT, 5, 1}, {MD_WCROSS, 5, 1}, {MD_WPHOTOS, 4, 1}, {MD_WMIRROR, 4, 1}},
  [TH_CINEMA] = {{MD_WPOSTER1, 12, 3}, {MD_WPOSTER3, 10, 2}, {MD_WPHOTOS, 9, 3}, {MD_WMIRROR, 7, 1}, {MD_WMENU, 7, 1}, {MD_WCLOCK, 5, 1}},
};
/* drobiazgi w kątach i pod ścianami */
static const short SMALL[TH_COUNT][7] = {
  [TH_HOME] = {MD_BUCKET, MD_TOYS, MD_BOOKPILE, MD_PLANTSTAND, MD_UMBRELLAS, MD_BOXES}, [TH_RICH] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_BOOKPILE, MD_PLANTSTAND},
  [TH_BAR] = {MD_BOTTLECRATE, MD_SPITTOON, MD_BUCKET, MD_BOTTLECRATE, MD_UMBRELLAS}, [TH_CLUB] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_BOTTLECRATE}, [TH_CASINO] = {MD_SPITTOON, MD_PLANTSTAND, MD_UMBRELLAS},
  [TH_RESTAURANT] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_BOTTLECRATE}, [TH_TEA] = {MD_PLANTSTAND, MD_BOXES, MD_PLANTSTAND}, [TH_OFFICE] = {MD_BOOKPILE, MD_UMBRELLAS, MD_PLANTSTAND, MD_NEWSBUNDLE, MD_BOXES},
  [TH_POLICE] = {MD_BOXES, MD_NEWSBUNDLE, MD_SPITTOON, MD_UMBRELLAS, MD_BUCKET}, [TH_ARCHIVE] = {MD_BOXES, MD_BOOKPILE, MD_NEWSBUNDLE, MD_BUCKET}, [TH_BANK] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_SPITTOON},
  [TH_HOSPITAL] = {MD_BUCKET, MD_PLANTSTAND, MD_BOXES}, [TH_PHARMACY] = {MD_BOXES, MD_PLANTSTAND, MD_UMBRELLAS}, [TH_SHOP] = {MD_BOXES, MD_BOTTLECRATE, MD_NEWSBUNDLE, MD_BUCKET}, [TH_TOBACCO] = {MD_NEWSBUNDLE, MD_BOXES, MD_SPITTOON, MD_UMBRELLAS},
  [TH_HARDWARE] = {MD_BOXES, MD_BUCKET, MD_BOXES}, [TH_BAKERY] = {MD_BUCKET, MD_BOXES, MD_PLANTSTAND}, [TH_PAWN] = {MD_BOXES, MD_BOOKPILE, MD_UMBRELLAS, MD_TOYS}, [TH_STATION] = {MD_NEWSBUNDLE, MD_SPITTOON, MD_BOXES, MD_BUCKET},
  [TH_GASSHOP] = {MD_BOXES, MD_BUCKET, MD_BOTTLECRATE}, [TH_BREWERY] = {MD_BOTTLECRATE, MD_BUCKET, MD_BOTTLECRATE, MD_BOXES}, [TH_WAREHOUSE] = {MD_BOXES, MD_BUCKET, MD_NEWSBUNDLE}, [TH_FOUNDRY] = {MD_BUCKET, MD_BOXES}, [TH_GARAGE] = {MD_BUCKET, MD_BOXES, MD_BOTTLECRATE},
  [TH_SALON] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_BOOKPILE}, [TH_GYM] = {MD_BUCKET, MD_SPITTOON, MD_BOXES}, [TH_CHURCH] = {MD_PLANTSTAND, MD_BOOKPILE}, [TH_BOOKIE] = {MD_NEWSBUNDLE, MD_SPITTOON, MD_BOXES, MD_UMBRELLAS}, [TH_ATELIER] = {MD_BOXES, MD_BOOKPILE, MD_UMBRELLAS},
  [TH_LOBBY] = {MD_UMBRELLAS, MD_PLANTSTAND, MD_BUCKET, MD_NEWSBUNDLE}, [TH_HOTEL] = {MD_PLANTSTAND, MD_UMBRELLAS, MD_NEWSBUNDLE}, [TH_CINEMA] = {MD_PLANTSTAND, MD_SPITTOON}, [TH_STAIRS] = {MD_BICYCLE, MD_PRAM, MD_MILK, MD_UMBRELLAS, MD_BUCKET, MD_TOYS, MD_BOXES},
};
int room_hang_md(int th, uint32_t h) { /* co zwykle wisi na ścianie w takim wnętrzu */
  int tot = 0; for (int k = 0; k < 11; k++) tot += HANG[th][k].md ? HANG[th][k].w : 0; if (!tot) return -1;
  int r = (int)(h % (uint32_t)tot), k = 0; while (r >= (HANG[th][k].md ? HANG[th][k].w : 0)) r -= HANG[th][k++].w; return HANG[th][k].md;
}
int room_small_md(int th, uint32_t h) { int n = 0; while (n < 7 && SMALL[th][n]) n++; return n ? SMALL[th][h % (uint32_t)n] : -1; }

/* ---------------------------------------------------------------- miejsca zajęte: 1 = zostaw wolną podłogę, 2 = także bez drobiazgów */
#define RM 64
static u8 res[RM][RM];
static MapDef *M_;
static int in_map(int x, int z) { return x >= 0 && z >= 0 && x < M_->w && z < M_->h; }
static int tl(int x, int z) { return in_map(x, z) ? TL(M_, x, z) : 'x'; }
static int knd(int x, int z) { return tile_kind(tl(x, z)); }
static void rsv(int x, int z, int v) { if (in_map(x, z) && res[z][x] < v) res[z][x] = (u8)v; }
static const int D4[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
static int is_wall(int x, int z) { return knd(x, z) == K_BLOCK; }
/* ceglane ściany lokali handlowych: boazeria do wysokości lady, okna i listwy jak w pokojach (hale i warsztaty zostają surowe) */
int room_brick(const MapDef *m, int c) {
  int th = room_theme(m);
  return (c == 'R' || c == 'W') && (th == TH_BAKERY || th == TH_BAR || th == TH_PAWN || th == TH_GASSHOP || th == TH_SHOP);
}
int room_wall_window(const MapDef *m, int tx, int tz, int nx, int nz) { /* czy na tej ścianie jest okno na ulicę (te same reguły co w city.c) */
  uint32_t h = H32(tx, tz, nx * 3 + nz * 7);
  int c = TL(m, tx, tz);
  if (c != 'i' && c != 'j' && c != 'Q' && !room_brick(m, c)) return 0;
  return (tx == 0 || tz == 0 || tx == m->w - 1 || tz == m->h - 1) && ((tx + tz) & 1) && h % 5 != 1;
}
static void reserve(MapDef *m) {
  M_ = m; memset(res, 0, sizeof res);
  for (int z = 0; z < m->h; z++) for (int x = 0; x < m->w; x++) {
    int c = tl(x, z), k = knd(x, z);
    if (c == 'D') for (int q = 0; q < 4; q++) { /* przed drzwiami dwa kafle wolnego przejścia */
      int nx = x + D4[q][0], nz = z + D4[q][1];
      if (knd(nx, nz) != K_FLOOR) continue;
      rsv(nx, nz, 2); rsv(nx + D4[q][1], nz + D4[q][0], 2); rsv(nx - D4[q][1], nz - D4[q][0], 2); rsv(nx + D4[q][0], nz + D4[q][1], 1); rsv(nx + 2 * D4[q][0], nz + 2 * D4[q][1], 1);
    }
    if (k == K_PROP && c != 'X' && c != 'k' && c != 'V') for (int q = 0; q < 4; q++) rsv(x + D4[q][0], z + D4[q][1], 1); /* dostęp do mebli z mapy */
    if (c == 'y') rsv(x, z, 1);
    if (k == K_FLOOR && ((is_wall(x - 1, z) && is_wall(x + 1, z)) || (is_wall(x, z - 1) && is_wall(x, z + 1)))) for (int q = -1; q < 4; q++) rsv(x + (q < 0 ? 0 : D4[q][0]), z + (q < 0 ? 0 : D4[q][1]), 2); /* przejście między pokojami */
  }
  for (int i = 0; i < m->nents; i++) {
    const EntDef *e = &m->ents[i];
    rsv(e->x, e->y, 2);
    for (int q = 0; q < 4; q++) rsv(e->x + D4[q][0], e->y + D4[q][1], e->type == ENT_WARP ? 2 : 1);
    if (e->wander) for (int z = -1; z <= 1; z++) for (int x = -1; x <= 1; x++) rsv(e->x + x, e->y + z, 1);
  }
  static const struct { const char *id; float x, z, r; } CARS[] = {{"salon_aut", 9.5f, 5.6f, 3.2f}, {"salon_aut", 3.4f, 4.4f, 2.3f}, {"salon_aut", 15.6f, 4.4f, 2.3f}, {"warsztat", 7.5f, 5.2f, 3.1f}, {"hala", 9.5f, 5.5f, 2.6f}, {"kosciol", 7.5f, 6, 1.2f}};
  for (unsigned i = 0; i < sizeof CARS / sizeof *CARS; i++) if (!strcmp(m->id, CARS[i].id))
    for (int z = 0; z < m->h; z++) for (int x = 0; x < m->w; x++) { float dx = x + 0.5f - CARS[i].x, dz = z + 0.5f - CARS[i].z; if (dx * dx + dz * dz < CARS[i].r * CARS[i].r || (!strcmp(m->id, "kosciol") && fabsf(dx) < 1)) rsv(x, z, 1); }
  if (!strcmp(m->id, "klub")) for (int z = 4; z < 7; z++) for (int x = 5; x < 17; x++) rsv(x, z, 1); /* parkiet do tańca */
}
/* miejsca z poleceń skryptów: spawn WRÓG X Y (w lokalu, w którym akurat jest gracz) i walk */
static void reserve_scripts(MapDef *m, int mi) {
  for (int s = 0; s < S.nscripts; s++) {
    int start = S.scripts[s].start, end = start + S.scripts[s].len, here = 0, known = 0;
    for (int i = 0; i < m->nents; i++) if (m->ents[i].script == s && (m->ents[i].type == ENT_NPC || m->ents[i].type == ENT_OBJ || m->ents[i].type == ENT_EVENT)) here = 1;
    const char *who = NULL; int wx = 0, wz = 0;
    for (int i = start; i < end; i++) {
      const Cmd *c = &S.cmds[i];
      if (c->op == OP_WARP) { here = c->i[0] == mi; known = 1; if (here) rsv(c->i[1], c->i[2], 2); }
      if (c->op == OP_SPAWN) {
        int x = c->i[0], y = c->i[1];
        if (c->s[1]) { if (map_resolve(c->s[1], &x, &y) != mi) continue; }
        else if (known && !here) continue; /* nieznane miejsce wywołania: lepiej zostawić wolne w każdym lokalu */
        rsv(x, y, 2);
      }
      if (c->op == OP_WALK && c->s[0]) {
        if (!who || strcmp(who, c->s[0])) { who = NULL; for (int k = 0; k < m->nents; k++) if (!strcmp(m->ents[k].id, c->s[0])) { who = c->s[0]; wx = m->ents[k].x; wz = m->ents[k].y; } }
        static const int DX[4] = {0, -1, 1, 0}, DZ[4] = {1, 0, 0, -1};
        if (who) for (int k = 0; k < c->i[1]; k++) { wx += DX[c->i[0] & 3]; wz += DZ[c->i[0] & 3]; rsv(wx, wz, 2); }
      }
    }
  }
}
static int reachable(void) { /* ile wolnych kafli łączy się ze sobą (od pierwszego przy drzwiach albo dowolnego) */
  static u8 seen[RM][RM]; static short q[RM * RM][2]; int n = 0, r = 0, sx = -1, sz = 0;
  memset(seen, 0, sizeof seen);
  for (int z = 0; z < M_->h && sx < 0; z++) for (int x = 0; x < M_->w; x++) if (tl(x, z) == 'D') { for (int k = 0; k < 4; k++) if (!tile_solid(tl(x + D4[k][0], z + D4[k][1])) && in_map(x + D4[k][0], z + D4[k][1])) { sx = x + D4[k][0]; sz = z + D4[k][1]; } if (sx >= 0) break; }
  for (int z = 0; z < M_->h && sx < 0; z++) for (int x = 0; x < M_->w; x++) if (!tile_solid(tl(x, z))) { sx = x; sz = z; break; }
  if (sx < 0) return 0;
  seen[sz][sx] = 1; q[n][0] = (short)sx; q[n++][1] = (short)sz;
  while (r < n) { int x = q[r][0], z = q[r++][1]; for (int k = 0; k < 4; k++) { int a = x + D4[k][0], b = z + D4[k][1]; if (!in_map(a, b) || seen[b][a] || tile_solid(tl(a, b))) continue; seen[b][a] = 1; q[n][0] = (short)a; q[n++][1] = (short)b; } }
  return n;
}
static int near_tile(int x, int z, int code, int r) {
  for (int b = -r; b <= r; b++) for (int a = -r; a <= r; a++) { int c = tl(x + a, z + b); if (c == code || (code == '4' && c == '5')) return 1; }
  return 0;
}
static int place_of(int code) { const DressDef *d = dress_def(code); if (d) return d->place; return code == 'X' || code == 'k' || code == 'V' || code == 'm' ? PW | PF : code == '3' || code == 'S' || code == 'u' || code == 'f' ? PW | PT : PW; }
/* w mieszkaniach z kafelkami w kuchni i łazience ('q') rzeczy trzymają się swoich pomieszczeń */
static int wet_ok(int th, int code, int fl, int hasTile) {
  if (!hasTile || (th != TH_HOME && th != TH_RICH)) return 1;
  int wet = code == DR_TUB || code == DR_WC || code == DR_BASIN || code == DR_ICEBOX, both = code == DR_SIDEBOARD || code == DR_VITRINE || code == 'p';
  return fl == 'q' ? wet || both : !wet;
}
/* dekoracja jednego wnętrza */
void room_dress(MapDef *m, int mi) {
  int th = room_theme(m);
  if (th == TH_NONE || m->dressed || m->w > RM || m->h > RM) return;
  m->dressed = 1;
  const Dress *D = &DRESS[th];
  reserve(m);
  if (mi >= 0) reserve_scripts(m, mi);
  uint32_t seed = seed_of(m); int area = 0, wallN = 0, midN = 0, wins = room_windows(m);
  static struct { short x, z, wall; uint32_t k; } cand[RM * RM]; int nc = 0, cnt[256] = {0}, hasTile = 0;
  for (int z = 0; z < m->h; z++) for (int x = 0; x < m->w; x++) { int c = TL(m, x, z); if (c == 'q') hasTile = 1; if (c >= DR_FIRST) cnt[c]++; } /* co mapa już ma, liczy się do limitu */
  for (int z = 1; z < m->h - 1; z++) for (int x = 1; x < m->w - 1; x++) {
    if (knd(x, z) != K_FLOOR) continue;
    area++;
    int w = 0; for (int k = 0; k < 4; k++) if (is_wall(x - D4[k][0], z - D4[k][1]) && tl(x - D4[k][0], z - D4[k][1]) != 'D' && knd(x + D4[k][0], z + D4[k][1]) == K_FLOOR) w = 1;
    if (tl(x, z) == 'y' || res[z][x]) continue;
    if (w) wallN++; else midN++;
    cand[nc].x = (short)x; cand[nc].z = (short)z; cand[nc].wall = (short)w; cand[nc++].k = H32(x, z, (int)seed);
  }
  for (int i = 1; i < nc; i++) for (int j = i; j > 0 && cand[j].k < cand[j - 1].k; j--) { short a = cand[j].x, b = cand[j].z, c = cand[j].wall; uint32_t e = cand[j].k; cand[j] = cand[j - 1]; cand[j - 1].x = a; cand[j - 1].z = b; cand[j - 1].wall = c; cand[j - 1].k = e; }
  int wantW = wallN * D->wall / 100, wantF = midN * D->mid / 100, conn = reachable(), sc = 1 + area / 110;
  if (wantF < 1 && D->mid && midN > 2) wantF = 1;
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < nc; i++) { /* drugi przebieg: rzeczy zależne od już ustawionych (stolik przy sofie) */
    int x = cand[i].x, z = cand[i].z, wall = cand[i].wall, win = 0;
    if (res[z][x] || knd(x, z) != K_FLOOR || (wall ? wantW : wantF) <= 0) continue;
    if (!wall) { int ok = 1; for (int b = -1; b <= 1 && ok; b++) for (int a = -1; a <= 1; a++) if (knd(x + a, z + b) != K_FLOOR && knd(x + a, z + b) != K_BLOCK) { ok = 0; break; } if (!ok) continue; }
    if (wall) { int fr = 0; for (int k = 0; k < 4; k++) { int bx = x - D4[k][0], bz = z - D4[k][1]; if (!is_wall(bx, bz)) continue; if (knd(x + D4[k][0], z + D4[k][1]) == K_FLOOR) fr = 1; if (wins && in_map(bx, bz) && room_wall_window(m, bx, bz, D4[k][0], D4[k][1])) win = 1; } if (!fr) continue; }
    int tot = 0, w[18]; uint32_t h = H32(x, z, (int)(seed >> 3) + pass * 77);
    for (int k = 0; k < 18; k++) {
      int c = D->p[k].code, pl = c ? place_of(c) : 0; w[k] = 0;
      if (!c || !(pl & (wall ? PW : PF)) || cnt[c] >= D->p[k].max * sc + (D->p[k].max > 1 ? sc : 0) || (win && (pl & PT)) || !wet_ok(th, c, tl(x, z), hasTile)) continue;
      const DressDef *d = dress_def(c);
      if ((pl & PN) && !near_tile(x, z, d->near_, d->near_ == 'B' ? 1 : 2)) continue;
      if (c == DR_POOL && !(knd(x + 1, z) == K_FLOOR && knd(x + 2, z) == K_FLOOR && !res[z][x + 1] && knd(x + 1, z + 1) == K_FLOOR && knd(x + 1, z - 1) == K_FLOOR)) continue;
      w[k] = D->p[k].w; tot += w[k];
    }
    if (!tot) continue;
    int r = (int)(h % (uint32_t)tot), pk = 0; while (r >= w[pk]) r -= w[pk++];
    int c = D->p[pk].code, old = TL(m, x, z), old2 = 0, solid = c != 'X' && c != 'k';
    TL(m, x, z) = (u8)c;
    if (c == DR_POOL) { old2 = TL(m, x + 1, z); TL(m, x + 1, z) = DR_FILL; }
    int now = solid ? reachable() : conn, lost = tile_solid(c) ? (c == DR_POOL ? 2 : 1) : 0;
    if (solid && now != conn - lost) { TL(m, x, z) = (u8)old; if (old2) TL(m, x + 1, z) = (u8)old2; continue; }
    conn = now; cnt[c]++; if (wall) wantW--; else wantF--;
    for (int k = 0; k < 4; k++) if (!wall || knd(x + D4[k][0], z + D4[k][1]) != K_FLOOR || is_wall(x - D4[k][0], z - D4[k][1])) { rsv(x + D4[k][0], z + D4[k][1], 1); if (c == DR_POOL) rsv(x + 1 + D4[k][0], z + D4[k][1], 1); }
    if (!wall) for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) rsv(x + a, z + b, 1);
  }
}
void rooms_dress(void) { for (int i = 0; i < S.nmaps; i++) if (S.maps[i].interior && !S.maps[i].city) room_dress(&S.maps[i], i); }

/* ---------------------------------------------------------------- ściany i drobiazgi (przy budowie siatki) */
static u8 hung[MD_COUNT]; static int lastHang;
void room_decor_begin(MapDef *m) { memset(hung, 0, sizeof hung); lastHang = -1; if (m->w <= RM && m->h <= RM) { reserve(m); } M_ = m; }
void room_face_decor(MB *mb, const Face *f, int tx, int tz) {
  int th = room_theme(M_), ix = tx + (int)f->nx, iz = tz + (int)f->nz, c = tl(ix, iz); float hp = tile_prop_height(c);
  uint32_t h = H32(tx * 3 + (int)f->nx, tz * 5 + (int)f->nz, (int)seed_of(M_));
  if (th == TH_NONE || hp > 0.52f || h % 100 >= 72 || M_->lampStyle == 5) return;
  if (c == 'b' || c == 'K') return;
  int tot = 0, w[11]; float ch = M_->ceil;
  for (int k = 0; k < 11; k++) { const Hang *g = &HANG[th][k]; int low = g->md == MD_WPIPES || g->md == MD_WEXT || g->md == MD_WHOOKS || g->md == MD_WPHONE; w[k] = g->md && hung[g->md] < g->max && g->md != lastHang && !(low && hp > 0.05f) ? g->w : 0; tot += w[k]; }
  if (!tot) return;
  int r = (int)((h >> 8) % (uint32_t)tot), k = 0; while (r >= w[k]) r -= w[k++];
  int md = HANG[th][k].md; hung[md]++; lastHang = md;
  float yaw = atan2f(-f->nx, -f->nz); V3 p = fp(f, 0.5f, 0, md == MD_WPIPES || md == MD_WEXT || md == MD_WHOOKS ? 0.0f : 0.003f);
  float K = g_spaceK, wd = 0; for (int i = 0; i < MODEL_MB[md].n; i++) wd = fmaxf(wd, fabsf(MODEL_MB[md].v[i].p[0]));
  mb_append_tf(mb, &MODEL_MB[md], m4_mul(m4_translate(p.x, 0, p.z), m4_mul(m4_roty(yaw), m4_scale(wd * K > 0.49f ? 0.49f / wd : K, md == MD_WPIPES ? ch / 1.45f : 1, K)))); /* szersze niż kafel: zwęża się do niego */
  if (md == MD_WPIPES) return;
  if (md == MD_WFUSE && ch > 1.45f) { V3 q = fp(f, 0.5f, 0, 0.035f); mb_paint(0xFF5A6266, L_CARPAINT); mb_cyl(mb, v3(q.x, 1.4f, q.z), 0.014f * K, 0.014f * K, ch - 1.4f, 8, 0); }
  if (md == MD_WBEER) { V3 q = fp(f, 0.5f, 0.98f, 0.22f); addlight(q.x, q.y, q.z, 1.5f, 0.55f, 0.28f, 2.2f, 0); }
}
void room_clutter(MB *mb, KxColl *co) {
  int th = room_theme(M_), n = 0;
  if (th == TH_NONE || M_->w > RM || M_->h > RM) return;
  while (n < 7 && SMALL[th][n]) n++;
  uint32_t seed = seed_of(M_);
  for (int z = 1; z < M_->h - 1; z++) for (int x = 1; x < M_->w - 1; x++) {
    if (tl(x, z) == 'D') continue;
    if (knd(x, z) != K_FLOOR || res[z][x] >= 2 || tl(x, z) == 'y' || !n) continue;
    uint32_t h = H32(x, z, (int)seed + 9);
    int dx = is_wall(x - 1, z) ? -1 : is_wall(x + 1, z) ? 1 : 0, dz = is_wall(x, z - 1) ? -1 : is_wall(x, z + 1) ? 1 : 0;
    if (!dx && !dz) continue;
    int corner = dx && dz;
    if (h % 100 >= (corner ? 70u : 14u) || (corner && knd(x - dx, z - dz) != K_FLOOR)) continue;
    int md = SMALL[th][(h >> 9) % (uint32_t)n]; float ex = 0, ez = 0; for (int i = 0; i < MODEL_MB[md].n; i++) { const float *q = MODEL_MB[md].v[i].p; ex = fmaxf(ex, fabsf(q[0])); ez = fmaxf(ez, fabsf(q[2])); }
    float K = g_spaceK, X = x + 0.5f, Z = z + 0.5f, yaw = atan2f((float)dx, (float)dz) + ((h >> 14) % 7 - 3) * 0.06f;
    if (ex * K > 0.42f) { /* długie (rower, wózek): wzdłuż ściany, wchodzi na sąsiedni wolny kafel */
      int ax = dx ? 0 : 1, sx = ax ? (corner ? -dx : 1) : 0, sz = ax ? 0 : (corner ? -dz : 1); /* oś wzdłuż ściany */
      if (knd(x + sx, z + sz) != K_FLOOR || res[z + sz][x + sx] >= 2 || !is_wall(x + sx + (ax ? 0 : dx), z + sz + (ax ? dz : 0)) || tl(x + sx + (ax ? 0 : dx), z + sz + (ax ? dz : 0)) == 'D') continue;
      yaw = atan2f(ax ? 0 : (float)dx, ax ? (float)dz : 0) + ((h >> 14) & 1) * 3.14159f; float o = 0.47f - ez * K; X += (ax ? 0 : dx) * o + sx * 0.5f; Z += (ax ? dz : 0) * o + sz * 0.5f;
      for (int q = -1; q <= 1; q++) kxc_circle(co, X + (ax ? q * ex * K * 0.7f : 0), Z + (ax ? 0 : q * ex * K * 0.7f), 0.10f * K, KXC_SOLID);
      mb_append_tf(mb, &MODEL_MB[md], m4_mul(m4_translate(X, 0, Z), m4_mul(m4_roty(yaw), r_space()))); res[z + sz][x + sx] = 2; continue;
    }
    ex = fmaxf(ex, ez); float off = fmaxf(0.10f, 0.485f - ex * K); /* o ile od środka kafla: aż do ściany */
    X += dx * off; Z += dz * off;
    if (corner) yaw = atan2f((float)dx, 0) + ((h >> 14) % 7 - 3) * 0.05f; else { float s = ((h >> 17) % 5 - 2) * 0.09f; X += dz ? s : 0; Z += dx ? s : 0; }
    mb_append_tf(mb, &MODEL_MB[md], m4_mul(m4_translate(X, 0, Z), m4_mul(m4_roty(yaw), r_space())));
    kxc_circle(co, X, Z, (md == MD_BOXES || md == MD_BOTTLECRATE ? 0.15f : 0.08f) * K, KXC_SOLID);
  }
  /* wycieraczka przed drzwiami */
  for (int z = 0; z < M_->h; z++) for (int x = 0; x < M_->w; x++) if (tl(x, z) == 'D') for (int k = 0; k < 4; k++) {
    int a = x + D4[k][0], b = z + D4[k][1]; if (!in_map(a, b) || knd(a, b) != K_FLOOR) continue;
    float X = a + 0.5f - D4[k][0] * 0.21f, Z = b + 0.5f - D4[k][1] * 0.21f, hw = D4[k][0] ? 0.25f : 0.33f, hd = D4[k][0] ? 0.33f : 0.25f;
    mb_paint(0xFF5A4632, L_LINEN); P_.uvs = 3; mb_box(mb, v3(X - hw, 0, Z - hd), v3(X + hw, 0.008f, Z + hd)); mb_paint(0xFF2E241A, L_CLOTH); mb_box(mb, v3(X - hw - 0.012f, 0, Z - hd - 0.012f), v3(X + hw + 0.012f, 0.005f, Z + hd + 0.012f)); break;
  }
}
/* dywan z bordiurą i frędzlami: leży na podłodze, bez kolizji */
uint32_t room_rug_col(int k, uint32_t h) { /* barwa tła dywanu DYWAN_k: zestawy dobrane do jego ornamentu */
  static const uint32_t T[6][4] = {{0xFF8A2F2A, 0xFF2F4A5A, 0xFF43593F, 0xFF6E4A2E}, {0xFF8C3A3C, 0xFF2F4F4A, 0xFFB39A6E, 0xFF3C4A66}, {0xFF8A3626, 0xFF5E2C2C, 0xFF4A4A56, 0xFF9A6A40}, {0xFF2C5A62, 0xFF6E2E44, 0xFFC0A468, 0xFF3F5A44}, {0xFF8A8A80, 0xFF6E7A84, 0xFF8E7A62, 0xFF7E8A6E}, {0xFF9A6A3E, 0xFF55646C, 0xFFA59C86, 0xFF66765A}}; return T[k % 6][h & 3];
}
void room_rug2(MB *mb, float hw, float hd, int layer, uint32_t c) { /* cały dywan z tkanym szlakiem; bardzo długi powtarza środek, a końce zostają */
  int obr = hw > hd; float a = obr ? hd : hw, l = obr ? hw : hd, k = l / (a * 1.5f), q[12]; const float t = 0.007f; int n = 0; if (k < 1.35f) { q[0] = -l; q[1] = l; n = 1; } else { float e = a * 1.5f * 0.5f, m = 2 * l - 2 * e; int c2 = (int)(m / (e * 2) + 0.5f); if (c2 < 1) c2 = 1; if (c2 > 3) c2 = 3; q[0] = -l; n = 1; for (int i = 0; i <= c2; i++) q[n++] = -l + e + m * i / c2; q[n] = l; }
  mb_paint(c, layer); P_.dye = 0xFFBCBCBC;
  for (int i = 0; i < n; i++) { float y0 = q[i], y1 = q[i + 1], v0, v1; if (k < 1.35f) { v0 = 0; v1 = 1; } else if (i == 0) { v0 = 0; v1 = 0.25f; } else if (i == n - 1) { v0 = 0.75f; v1 = 1; } else { v0 = 0.25f; v1 = 0.75f; }
    V3 p[4] = {{-a, t, y1}, {a, t, y1}, {a, t, y0}, {-a, t, y0}}; if (obr) for (int j = 0; j < 4; j++) p[j] = v3(p[j].z, t, -p[j].x); mb_quad(mb, p[0], p[1], p[2], p[3], 0, v0, 1, v1); }
  float s = 0.008f; mb_paint(0xFF6E5E4A, L_CLOTH); for (int j = 0; j < 4; j++) { float x0 = j == 3 ? hw : -hw, x1 = j == 2 ? -hw : hw, z0 = j == 1 ? hd : -hd, z1 = j == 0 ? -hd : hd; (void)s; V3 A = v3(x0, 0, z0), B = v3(x1, 0, z1); if (j == 0 || j == 3) { V3 T_ = A; A = B; B = T_; } mb_quad_world(mb, A, B, v3(B.x, t, B.z), v3(A.x, t, A.z)); } /* brzeg na grubość runa */
  mb_paint(0xFFA89A7C, L_CLOTH); for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 24; i++) { float u = -a + (i + 0.5f) * a / 12, w = a / 12 * 0.41f, y0 = e > 0 ? l : -l - 0.020f, y1 = e > 0 ? l + 0.020f : -l; V3 p[4] = {{u - w, 0.003f, y1}, {u + w, 0.003f, y1}, {u + w, 0.003f, y0}, {u - w, 0.003f, y0}}; if (obr) for (int j = 0; j < 4; j++) p[j] = v3(p[j].z, 0.003f, -p[j].x); mb_quad_world(mb, p[0], p[1], p[2], p[3]); }
}
void room_rug(MB *mb, float x, float z, float hw, float hd, uint32_t h) { int n = mb->n, k = (int)(h % 5); k += k == 4; room_rug2(mb, hw, hd, L_DYWAN0 + k, room_rug_col(k, h >> 4)); for (int i = n; i < mb->n; i++) { mb->v[i].p[0] += x; mb->v[i].p[2] += z; } }
int room_table(const MapDef *m, uint32_t h) { /* zwykły stolik z mapy ('t') dobrany do lokalu */
  switch (room_theme(m)) { case TH_HOME: case TH_BAKERY: case TH_GASSHOP: case TH_ATELIER: case TH_SHOP: return MD_KTABLE; case TH_BAR: case TH_BOOKIE: return MD_PUBTABLE; case TH_TEA: return MD_TEATABLE; case TH_CASINO: return MD_CARDTABLE; case TH_CLUB: return h % 3 ? MD_TABLE : MD_PUBTABLE; }
  return MD_TABLE;
}
