/* Zasoby proceduralne: warstwy tekstur, modele rekwizytów, postacie 3D. */
#ifndef ASSETS_H
#define ASSETS_H
#include "kx_board.h"
#include "render.h"
#include "kx_ray.h"
#include "kx_anim.h"
#include "kx_face.h"

enum {
  L_WHITE, L_CLOTH, L_SKIN, L_ASPHALT, L_SIDEWALK, L_COBBLE, L_BRICK, L_BRICK_DARK, L_STONE, L_PLASTER,
  L_WALLPAPER_RED, L_WALLPAPER_GREEN, L_WOODFLOOR, L_PARQUET, L_CHECKER, L_CARPET, L_CONCRETE, L_ROOF,
  L_WINDOW, L_DOOR, L_AWNING, L_WOOD, L_WOOD_LIGHT, L_METAL, L_BRASS, L_CRATE, L_BARREL,
  L_CORRUGATED, L_WATER, L_POSTER1, L_POSTER2, L_POSTER3, L_SIGNS, L_NEON, L_TABLECLOTH, L_LEATHER,
  L_VELVET, L_BOOKS, L_STAINED, L_GRASS, L_TIN_CEILING, L_WAINSCOT, L_TILE_WHITE, L_FOLIAGE,
  L_FENCE, L_GRATE, L_SKYLINE, L_NEWSPAPER, L_MAPWALL, L_MARBLE, L_BOTTLES, L_PAINTING, L_FIRE, L_GRAVEL,
  L_PAINT, L_CHROME, L_TIRE, L_CARPAINT /* lakier samochodowy (MK_COAT) */,
  /* duże miasto */
  L_GRANITE, L_SAND, L_DIRT, L_ROCK, L_WILDGRASS, L_SIDING, L_SHINGLE, L_TERRACOTTA, L_RIVET, L_MULLION, L_GARAGE,
  L_SIGNS2, L_HAIR, L_PINSTRIPE, L_HERRINGBONE, L_EYES, L_GHOST, L_STREETS, L_FAR_BRICK, L_FAR_STONE, L_FAR_DECO,
  L_BARK, L_TWEED, L_LINEN, L_LEAF, L_FIR, L_PRISM, L_VIEW_DAY, L_VIEW_NIGHT,
  L_SHOPWIN, L_SHOPWIN_LAST = L_SHOPWIN + 15, /* 16 wystaw sklepowych (MK_DISPLAY), po jednej na branżę */
  L_RAMA, L_RAMA_LAST = L_RAMA + 2, /* ramy okien: 1, 2 i 3x2 szyby w skrzydle */
  L_OKNO, L_OKNO_LAST = L_OKNO + 9, /* okna z pokojem w głębi: 5 po ciemku, 5 z lampą */
  L_PROP0, L_PROP_LAST = L_PROP0 + 13, /* wypalone tekstury mebli i rekwizytów ze skanów (tools/props/bake.py) */
  L_SIGNS3, L_WP_FLORAL, L_WP_DAMASK, L_WP_STRIPE, L_HEXTILE, /* jasne tapety i mozaika podłogowa: barwę nadaje styl wnętrza (wnetrze.c) */
  L_GUN0, L_GUN_LAST = L_GUN0 + 5, L_HAND, /* broń, pistolet dystrybutora i dłonie z widoku z oczu (tools/props/bron.py, tools/people/dlonie.py) */
  L_STREETS2, L_STREETS3, /* dalsze nazwy ulic; dolna ćwiartka trzeciej warstwy: znaki drogowe */
  L_LIVERY, /* napisy na burtach, tablice rejestracyjne, boki skrzyń (car_signs, praca.c) */
  L_DIAL, L_DIAL_LAST = L_DIAL + 4, L_ENGTURN, L_LEATHER_PALE, /* jasna skóra: barwę dają odcienie w modelach (kanapy aut) */ /* tarcze zegarów, cyfry i tabliczki na deskach aut; blacha giloszowana (kokpit.c) */
  L_FACE0, L_FACE_LAST = L_FACE0 + 14, /* twarze: 5 męskich, 3 kobiece, dziecko, 3 męskie, 3 kobiece */ L_FWR, /* zmarszczki od mimiki */
  L_SIGNS4, L_SIGNS_LAST = L_SIGNS4 + 3, /* szyldy nowego miasta */
  L_PLANKS, /* zwietrzałe deski bez farby: perony kolei, pomosty */
  L_DENIM, L_TIE, /* dżins; jedwab krawatów w drobny rzut */
  L_LIGUSTR, /* żywopłot: u wzdłuż, v 0..0.70 gęsta ściana liści, 0.72..1 gałązki nad wierzchem (wycięte) */
  L_KWIATY, /* chryzantemy w kępach, cztery ćwiartki: kremowe, żółte, rdzawe, bordowe */
  L_AFISZE, /* afisze na murach: 5 druków 170x256 (3 kolumny, 2 rzędy), w szóstej kratce tarcza zegara 170x170 i dwie tabliczki 170x43; wycinane */
  L_MEB0, L_MEB_LAST = L_MEB0 + 43, /* dalszy ciąg L_PROP0: meble i drobiazgi do mieszkań (tools/props/meble_spec.py), sprzęt warsztatów (garaz_spec.py) */
  L_DESKI, L_DESKI_C, L_DESKI_S, L_KLEPKA, /* podłogi: dębowe deseczki, ciemne i wytarte, surowe z czynszówki, klepka w cegiełkę */ L_LINO, L_LINO2, L_LASTRYKO, L_POSADZKA, /* linoleum (barwione), lastryko, marmurowa szachownica */
  L_TYNK, L_TYNK_ZLY, /* gładki i odłażący tynk wewnętrzny */
  L_TAP0, L_TAP_LAST = L_TAP0 + 7, /* tapety barwione: TAP_* (tools/props/tapety.py) */
  L_DYWAN0, L_DYWAN_LAST = L_DYWAN0 + 5, /* całe dywany, tło barwione */ L_FIRANKA,
  L_BIELONA, /* cegła malowana wapnem albo farbą olejną: barwę daje odcień */ L_MLECZNE, /* mleczne szkło ze żłobkami: alfa = ile zasłania */ L_FABULA, /* szyldy i tablice miejsc z fabuły (t_fabula): prostokąty FAB_* */
  L_WINDA, /* windy: cyfry, brązowe drzwi, intarsja, tabliczki (t_winda): prostokąty WND_* */
  L_OBRAZY, /* płótna olejne, ikona i fotografia (obrazy.c): prostokąty OBR_* */
  L_POKLAD, /* pokład okrętowy: wąskie klepki tekowe uszczelnione smołą, wzdłuż u */
  L_COUNT
};
enum { OBR_ZATOKA, OBR_ZAGIEL, OBR_DROGA, OBR_IKONA, OBR_RODZINA, OBR_N };
extern const short OBR_RC[OBR_N][4];
#define OBR_UV(k) OBR_RC[k][0] / 512.0f, OBR_RC[k][1] / 512.0f, (OBR_RC[k][0] + OBR_RC[k][2]) / 512.0f, (OBR_RC[k][1] + OBR_RC[k][3]) / 512.0f
void t_obrazy(void);

enum { WND_CYFRY /* 0..9 i P, jedenaście komórek w rzędzie */, WND_DRZWI, WND_INTARSJA, WND_FIRMA, WND_GUZIK, WND_KARTA, WND_KROK, WND_N };
extern const short WND_RC[WND_N][4];
#define WND_UV(k) WND_RC[k][0] / 512.0f, WND_RC[k][1] / 512.0f, (WND_RC[k][0] + WND_RC[k][2]) / 512.0f, (WND_RC[k][1] + WND_RC[k][3]) / 512.0f
int prop_layer(int li);                     /* numer warstwy wypieku (bake.py) -> warstwa tekstur */
int prop_layer_flags(int L);                /* flagi modeli na tej warstwie: 1 liście z alfą, 16 barwione (MK_DYE); -1 = to nie warstwa mebli */
int street_sign_row(const char *name);
int street_sign_uv(const char *name, int *layer, float uv[4]); /* tabliczka z nazwą ulicy: warstwa i prostokąt u0 v0 u1 v1 */
void kokpit_tex(int k); /* tarcze zegarów (kokpit.c) */
void tex_generate(void);          /* tworzy tablicę tekstur i ustawia ją w rendererze */
/* szyldy: 0..47 stara numeracja, od 48 dalszy ciąg spisu z planu miasta (tools/mapa/dzielnice.py: numer + 16) */
enum { SG_STEAK = 48, SG_CAFE, SG_OYSTER, SG_CAFETERIA, SG_LUNCH, SG_PIEROGI, SG_RISTORANTE, SG_HATS, SG_MENSWEAR, SG_GOWNS, SG_FURS, SG_DIME, SG_DRUGS, SG_BUTCHER, SG_FISH, SG_CANDY,
       SG_RADIO, SG_FURNITURE, SG_PHOTO, SG_LOANS, SG_DENTIST, SG_FUNERAL, SG_DANCE, SG_BOWLING, SG_CINEMA, SG_RIALTO, SG_GRAND, SG_LAKESIDE, SG_ROOMS, SG_ICECREAM, SG_BICYCLES, SG_LOCKSMITH,
       SG_GUNSMITH, SG_CIGARS, SG_NEWS, SG_PAINT, SG_PLUMBER, SG_SALOON, SG_WINEBAR, SG_GYM, SG_POST, SG_FIRE, SG_SCHOOL, SG_UNION, SG_DEPOT, SG_FEED, SG_GENERAL, SG_ROADHOUSE,
       SG_AUTOPARTS, SG_AUTOSALON, SG_USEDCARS, SG_DEPARTMENT, SG_OPERA, SG_MUSEUM, SG_LIBRARY, SG_CITYHALL, SG_COURT, SG_EXCHANGE, SG_BREWERY, SG_LUMBER, SG_PIER, SG_CASKET, SG_TOYS, SG_OPTICIAN, NSIGNS };
enum { FAB_SZYLD, FAB_CENNIK, FAB_TABLICA, FAB_KARTY, FAB_NIE_PALIC, FAB_RZECZY, FAB_BIURO, FAB_OLEJ, FAB_OPONY, FAB_PASY, FAB_STATEK, FAB_NABRZEZE, FAB_ASTOR, FAB_N };
extern const short FAB_RC[FAB_N][4]; /* piksele w warstwie L_FABULA: x0 y0 szer. wys. */
#define FAB_UV(k) FAB_RC[k][0] / 512.0f, FAB_RC[k][1] / 512.0f, (FAB_RC[k][0] + FAB_RC[k][2]) / 512.0f, (FAB_RC[k][1] + FAB_RC[k][3]) / 512.0f
extern const char *SIGN_TEXT[NSIGNS]; /* szyldy (po 8 rzędów x 2 w warstwach L_SIGNS, L_SIGNS2, L_SIGNS3 i L_SIGNS4..7) */
int street_sign_row(const char *name); /* wiersz tabliczki z nazwą ulicy w L_STREETS (32 wiersze) albo -1 */

enum { TAP_ROZE, TAP_GAZKI, TAP_ADAM, TAP_WACHL, TAP_PASY, TAP_WIERZ, TAP_DECO, TAP_MEDAL };
/* meble i drobiazgi ze skanów (tools/props/meble_spec.py): MD_nazwa to model o tej nazwie w modele.bin */
#define MEBLE_SKANY(X) \
  X(SOFA3) X(FOTEL_L) X(KRZESLO_T) X(KRZESLO_B) X(TABORET) X(STOLEK) X(BUJAK) X(PUFA) X(LEZANKA) X(LAWA_MAL) X(FRYZJER) X(TRON) X(KRZESLO_R) X(STOL_F) \
  X(KWIETNIK) X(TABORET_R) X(STOL_O) X(STOL_C) X(LAWA_G) X(LAWA_C) X(LAWA_K) X(KONSOLA) X(BIURKO_P) X(STOL_K) X(STOL_T) X(SZAFN_M) X(SZAFN_K) X(KREDENS_D) \
  X(KREDENS_N) X(POLKA_S) X(LAWKA) X(KREDENS_W) X(SZAFKA_C) X(KOMODA_C) X(SZUFLADY) X(REGAL_P) X(ZEGAR_ST) X(ZEGAR_KOM) X(LOZKO_Z) X(LOZKO_ZD) \
  X(LOZKO_F) X(LOZKO_FD) X(POSC_S) X(POSC_D) X(POSC_Z) X(POSC_P) X(OBRUS_K) X(OBRUS_O) X(OBRUS_F) X(SERWIS) X(DZBANEK) X(CZAJNIK) X(GAR) X(RONDEL) \
  X(POPIERSIE) X(KON) X(WAZA) X(SWIECZNIK) X(BUDZIK) X(SZACHY) X(ENCYKLOP) X(RAMKA_S) X(WAZON1) X(WAZON2) X(WAZON3) X(APARAT) X(SLON) X(WALIZKA) \
  X(WIADRO) X(BALIA) X(KOSZ_W) X(LATARNIA) X(KUFER) X(OWOCE) X(BANANY) X(TORT) X(ROGAL) X(BULKA) X(CEBULA) X(SER) X(JABLKO) X(PARAWAN_C) X(KASA) \
  X(ZYR_K) X(ZYR_L) X(ZYR_S) X(PAPROC) X(KALATEA) X(ROSLINKA) X(LUSTRO_O) X(POJ_NARZ) X(SKRZ_NARZ) X(DRABINA) X(WOZEK_R) X(PODUSZKI) X(KOLO_R) \
  X(WIERTARKA) X(BUTLE) X(SPREZARKA) X(MIOTLA) X(WOZEK_N) X(REGAL_M) X(TABORET_S) X(BECZKA_S) X(BECZKA_R) X(OPONA) X(BANKA) X(TABLICA_N) X(STOL_W)

/* modele rekwizytów */
enum {
  MD_LAMP, MD_HYDRANT, MD_TRASH, MD_BENCH, MD_NEWSSTAND, MD_TABLE, MD_CHAIR, MD_BAR, MD_STOOL, MD_SHELF,
  MD_PIANO, MD_DESK, MD_BOOKCASE, MD_FIREPLACE, MD_CRATE, MD_CRATES, MD_BARREL, MD_VAT, MD_PEW, MD_ALTAR,
  MD_BED, MD_FENCE, MD_BARS, MD_MACHINE, MD_TREE, MD_PLANT, MD_CAR, MD_TRUCK, MD_CHANDELIER, MD_CANDLE,
  MD_MAILBOX, MD_PHONE, MD_RADIO, MD_GRAMOPHONE, MD_COUNTER, MD_SAFE, MD_RING, MD_TANK, MD_CEILLAMP,
  MD_SOFA, MD_BOAT, MD_LEDGER, MD_PHOTO, MD_MONEY, MD_BOTTLE, MD_BRIEFCASE, MD_SCONCE,
  MD_UPBASS, MD_DRUMKIT, MD_MIC, MD_BOXRING, MD_ROULETTE, MD_CHALKBOARD, MD_SAX, MD_CLOCK, MD_LOCKERS,
  MD_STOVE, MD_SINK, MD_WARDROBE, MD_COUCH, MD_ARMCHAIR, MD_DRESSER, MD_FLOORLAMP, MD_COATRACK, MD_CABINET,
  /* meble.c: wyspy na środek pokoju */
  MD_COFFEETABLE, MD_KTABLE, MD_CARDTABLE, MD_PUBTABLE, MD_TEATABLE, MD_POOL, MD_PALLET, MD_SACKS, MD_HANDTRUCK, MD_TROLLEY, MD_SCREEN3, MD_LUGGAGE,
  MD_DISPLAYF, MD_DISPLAYC, MD_SHOWCASE, MD_TYPEDESK, MD_ENGINESTAND, MD_TIRES, MD_SEATSROW, MD_ROPEPOST, MD_PUNCHBAG,
  /* pod ścianę */
  MD_SIDEBOARD, MD_CLOCKTALL, MD_PHONOCAB, MD_SLOTM, MD_CIGM, MD_WORKBENCH, MD_IRONSTOVE, MD_BATHTUB, MD_WC, MD_BASIN, MD_ICEBOX, MD_SEWING, MD_NIGHTSTAND,
  MD_BARRELRACK, MD_TOOLCHEST, MD_MAILBOXES, MD_PHONEBOOTH, MD_BIGSAFE, MD_VITRINE, MD_RADIATOR, MD_SCALE, MD_BREADRACK, MD_CANDLESTAND, MD_CONFESSIONAL,
  /* drobiazgi w kątach */
  MD_SPITTOON, MD_UMBRELLAS, MD_BUCKET, MD_BOXES, MD_NEWSBUNDLE, MD_BOTTLECRATE, MD_BOOKPILE, MD_TOYS, MD_PLANTSTAND, MD_BICYCLE, MD_PRAM, MD_MILK, MD_CELLBARS, MD_CELLGATE, MD_BUNK,
  /* na ścianę: ściana w z = 0, rzecz wystaje ku -z */
  MD_WPHOTOS, MD_WCLOCK, MD_WMIRROR, MD_WCALENDAR, MD_WSHELF, MD_WHOOKS, MD_WPOSTER1, MD_WPOSTER2, MD_WPOSTER3, MD_WNOTICE, MD_WPIPES, MD_WFUSE,
  MD_WDART, MD_WBEER, MD_WMENU, MD_WCROSS, MD_WPHONE, MD_WTOOLS, MD_WEXT, MD_WPLATES, MD_WMAP, MD_WPENNANTS, MD_WMEDCAB,
#define X(n) MD_##n,
  MEBLE_SKANY(X)
#undef X
  MD_COUNT, MD_SKAN0 = MD_SOFA3
};
extern float g_windK; /* 0..1: wiatr działający na ubrania (0 we wnętrzu) */
extern GMesh MODELS[MD_COUNT];
void models_build(void);
void model_add(MB *dst, int model, float x, float y, float z, float yaw, float scale, uint32_t tint);
extern MB MODEL_MB[MD_COUNT]; /* geometria CPU (do wtapiania w statyczną siatkę mapy) */
int objmodel_find(const char *name); /* model przedmiotu dla obiektu na mapie (np. "ledger") */

void furniture_build(int md, MB *out); /* furniture.c: meble mieszkań (MD_STOVE..MD_COATRACK) */
void cash_register(MB *out, M4 tf); /* kasa na ladę (meble.c) */
void meble_tarcza(MB *o, float y, float z, float r); /* tarcza zegara stojącego: blacha, cyferblat, indeksy, wskazówki, księżyc nad nią */
void meble_build(int md, MB *out);     /* meble.c: wyposażenie lokali i drobiazgi (MD_COFFEETABLE..MD_WMEDCAB) */
/* towar na regałach i ladach (goods.c) */
enum { GD_SPOZYWCZE, GD_ALKOHOL, GD_AKTA, GD_APTEKA, GD_PIEKARNIA, GD_NARZEDZIA, GD_ZEGARY, GD_HERBATA, GD_LOMBARD, GD_TYTON, GD_KSIAZKI, GD_BAR, GD_KAPELUSZE, GD_BUTY, GD_ZABAWKI, GD_TKANINY, GD_KWIATY, GD_RADIA, GD_BIZUTERIA, GD_MIESO, GD_KOSMETYKI, GD_COUNT };
int goods_kind(const char *map);
void goods_shelf(MB *dst, int kind, uint32_t seed, M4 tf);   /* regał MD_SHELF: front w stronę -z */
void goods_bar(MB *dst, int kind, uint32_t seed, M4 tf);     /* na barze, y = 0 na blacie */
int goods_bookcase(const char *map, int kind);               /* co stoi w biblioteczce */
void goods_counter(MB *dst, int kind, uint32_t seed, M4 tf); /* pod szkłem lady, y = 0 na blacie */

/* postacie */
#define NBONES 24 /* kości ciała w animacjach; palce i skręty stawów dokłada human.c */
enum { B_ROOT, B_PELVIS, B_SPINE, B_HEAD, B_ARM_L, B_FORE_L, B_ARM_R, B_FORE_R, B_LEG_L, B_SHIN_L, B_LEG_R, B_SHIN_R, B_GUN, B_HAIR, B_SKIRT_L, B_SKIRT_R,
  B_HAND_L, B_HAND_R, B_FOOT_L, B_FOOT_R, B_JAW, B_LID, B_CHEST, B_NECK };
enum { AN_IDLE, AN_WALK, AN_RUN, AN_AIM, AN_SHOOT, AN_HIT, AN_DEAD, AN_TALK, AN_SIT, AN_DANCE, AN_PLAY, AN_DRIVE /* patrz human_drive */, AN_CLIP /* dowolny klip z bazy: pole clip */, AN_BODY /* ustawienie z kx_board: patrz human_body */ };
/* styl ruchu postaci: numery klipów z bazy (assets/people/ruch.bin), dobrane do wieku, budowy i zawodu */
typedef struct { short walk, run, idle[2], talk[2], sit; float rate; uint8_t mirror, group; } HumanStyle;
/* pamięć animacji jednej postaci (wystarczy wyzerować): przejścia między klipami, faza kroku z drogi, spojrzenie, szmaciana lalka */
typedef struct { KxAnimator a; float ly, lp, lw, stopT, wph, lean; float kick, hit, ft[4]; /* odrzut, unoszenie stóp przy obrocie */ V3 elb[2]; float elbT; /* łokcie przy uchwytach */ float cl[2][3], cv[2][3], cyaw; /* sprężynująca tkanina: poły i spódnica */ short rag; float ha[2][21], haT; /* kąty palców (kx_skel) */ KxFace face; float faceT; /* mimika */ } HumanAnim;
typedef struct {
  int anim;
  float t;          /* czas animacji */
  float aimPitch;
  int weapon;       /* 0 pięści, 1 pistolet, 2 strzelba, 3 tommy */
  float deadT;      /* 0..1 upadek */
  float hitT;
  float talk;       /* 0..1 poruszanie ustami (AN_TALK robi to sam) */
  HumanAnim *st;    /* NULL = sama poza, bez przejść */
  const HumanStyle *style; /* NULL = styl typu postaci */
  int clip;         /* AN_CLIP: human_clip(nazwa) */
  float rate;       /* tempo klipu (0 = 1) */
  int look; float lx, ly, lz; /* patrzy na punkt świata */
  int mirror;       /* AN_CLIP w odbiciu lustrzanym */
  int prop;         /* rzecz w dłoniach: PR_* (reka.c) */
  float propK, propYaw; V3 propAt; /* PR_CRATE: 0 = w rękach, 1 = stoi w punkcie świata propAt; dłonie trzymają ją cały czas */
  float clipT;      /* AN_CLIP: czas klipu narzucony z gry (> 0) */
  float fade;       /* AN_CLIP: czas przejścia w sekundach (0 = zwykły) */
  int lie;          /* leży na wznak z głową przeciwnie do yaw */
  float seed;       /* wypełnia human_draw: przesunięcie mrugania */
  const KxStance *body; /* AN_BODY */
  float hairX, hairZ; /* wychylenie włosów (bezwładność, human_hair_step) */
  int mood; float moodK; /* mina KXF_* i jej siła; 0 = dobrana do animacji, -1 = martwy (szmaciana lalka) */
  const char *say; float sayAt; /* wypowiadany tekst i miejsce w nim [znaki]: usta układają się do liter */
} HumanPose;
/* bezwładność włosów: sprężyna z tłumieniem; speed = prędkość postaci, turn = prędkość obrotu [rad/s] */
typedef struct { float ax, vx, az, vz; } HairState;
void human_hair_step(HairState *h, float speed, float turn, float dt);
/* przechodzień złożony z części (głowa × strój × barwy); to samo ziarno = ta sama osoba. Zwraca typ dla human_draw;
 * po odejściu postaci human_variant_free oddaje miejsce. cold: ubranie na chłód */
enum { VK_GENT, VK_CLERK, VK_RICH, VK_WORKER, VK_THUG, VK_BUM, VK_LADY, VK_LADYRICH, VK_MATRON, VK_BOY, VK_GIRL, VK_N };
enum { TOP_SUIT, TOP_VEST, TOP_SHIRT, TOP_COAT, TOP_DRESS, TOP_APRON, TOP_UNIFORM, TOP_CASSOCK, TOP_BARE };
typedef struct { const char *key; int top; uint32_t topc, top2, pants, shirt, tie, shoes, hatc, band; char hat; unsigned char cloth; float wear, dirt; uint32_t coat, vest; unsigned char wz[4], denim; } HumanStroj; /* coat, vest: barwa płaszcza i kamizelki (0 = topc, top2); wz: wzór marynarki, kamizelki, spodni, płaszcza */ /* hat: 'f' kapelusz, 'c' kaszkiet, 'n' nic; wear, dirt 0..1: wytarcie i brud */
int human_dress(int type, const HumanStroj *s);            /* postać fabularna w innym ubraniu; NULL = jak w obsadzie */
uint32_t human_hat_color(int type, uint32_t *band); /* barwa kapelusza, 0 = goła głowa */
int human_variant(int kind, unsigned seed, int cold);
int human_variant_room(void); /* ile wyglądów w pamięci jest wolnych */
int human_variant_share(int type); /* oddaje własny wygląd tej postaci i pożycza jej podobny; zwraca nowy typ (ten sam, gdy nie ma od kogo) */
int human_variant_far(int kind, unsigned seed, int cold); /* wygląd z daleka: pożyczony od podobnej, już wczytanej postaci */
void human_variant_free(int type);
int human_is_variant(int type);
int human_clip(const char *name);                          /* -1, gdy brak */
float human_clip_dur(int clip);
void human_style(int type, unsigned seed, HumanStyle *o);  /* styl dla typu; seed wybiera wariant (0 = stały styl postaci) */
float human_walk_speed(int type, const HumanStyle *s, int run); /* naturalna prędkość klipu [jedn./s] */
/* rzeczy trzymane w dłoniach */
enum { PR_NONE, PR_PAPER, PR_CIG, PR_UMBRELLA, PR_CASE, PR_BROOM, PR_BAG, PR_VIOLIN, PR_PAPERS, PR_BOTTLE, PR_SPONGE, PR_CUP, PR_CANE, PR_HANDBAG, PR_CLIPBOARD, PR_CRATE, PR_LETTER, PR_BATON, PR_TORCH, PR_WHISTLE, PR_HAT, PR_FLOWERS, PR_APPLE, PR_WEDKA, PR_PALKA, PR_KIJ, PR_COUNT };
extern uint32_t g_hatTint; /* PR_HAT: barwa trzymanego kapelusza */
void hand_props_build(void);
extern V3 g_cane_tip; /* PR_CANE: koniec laski w świecie */
enum { PH_NONE, PH_BAR /* zaciśnięta na pręcie */, PH_DIAG /* jak pręt, ale skosem przez dłoń */, PH_PINCH /* dwoma palcami */, PH_TAKE /* tak samo, ale dłoń idzie do punktu p */, PH_CRADLE /* leży na dłoni */, PH_CIG };
typedef struct { int pose; V3 p, y; float r, own; } PropHold; /* punkt i kierunek pręta (ku kciukowi), promień; own > 0: rzecz idzie za tą dłonią, a kierunek jest życzeniem tej siły */
typedef struct { V3 palm[2], pinch[2], dir[2], neck, head, cig, cigD, tip; } PropAt; /* [0] lewa, [1] prawa: środek dłoni, szczypce palców, kierunek przedramienia; tip: koniec laski */
void hand_prop_place(int prop, const PropAt *a, PropHold *h, M4 *m);
void hand_prop_draw(int prop, const M4 *model, const M4 *m, uint32_t tint);
/* gest na górę ciała (np. "wave", "shrug", "hat_fix"); pętla trwa do human_gesture(st, -1, 0) */
void human_gesture(HumanAnim *st, int clip, int armsOnly);
/* śmierć albo potrącenie: ciało przejmuje fizyka; vel = prędkość postaci, hit = punkt trafienia, push = pęd uderzenia [jedn./s] */
void human_drop(HumanAnim *st, int type, float x, float y, float z, float yaw, V3 vel, V3 hit, V3 push);
enum { HC_BODY, HC_HEAD, HC_ARM, HC_LEG };
typedef struct { V3 a, b; float r; int part; } HumCap; /* kapsuła: część ciała do trafiania */
#define HUMCAPS 16
int human_caps(const HumanAnim *st, int type, float yaw, HumCap *o); /* 0 = brak pozy (testy bez grafiki) */
int human_dropped(const HumanAnim *st, float *x, float *y, float *z, int *faceUp, float *yaw); /* 0 = nie leży, 1 = w ruchu, 2 = znieruchomiała */
int human_rest(HumanAnim *st, int type, int clip, float *x, float *z, float *yaw); /* leżący przechodzi w klip clip: nowe położenie postaci (-1 = nie ma pozy) */
int human_head_at(const HumanAnim *st, int type, float x, float z, float yaw, V3 *o); /* głowa w świecie; 0 = nie wiadomo */
int human_rise(HumanAnim *st, int type, float *x, float *z, float *yaw); /* koniec lalki: nowe położenie postaci i klip wstawania dla AN_CLIP (-1 = nie leżała) */
void humans_physics(float dt);
void humans_physics_reset(void);                           /* nowa mapa */
int human_find(const char *name);
int human_count(void);
const char *human_name(int i);
void humans_build(void);
void human_anim_qa(int type);
int human_joint_qa(int all); /* przegląd stawów: ile ustawień poza zakresem ruchu (0 = wszystko w normie); all = wypisz też dobre */
int human_wear_qa(const char *only); /* przebicia warstw ubrań w ruchu */
void human_joint_watch(int on); /* to samo na żywo, z tego, co gra właśnie rysuje */
const char *human_clip_name(int clip); /* NULL = nie ma takiego klipu */
uint32_t tex_mean(int layer);
int human_lod(float d2); /* kwadrat odległości od kamery -> siatka 0, 1, 2 */
void human_clear_view(float ax, float az, float bx, float bz, float r); /* ludzi w tym pasie nie widać; r = 0 wyłącza */
void human_draw(int type, float x, float y, float z, float yaw, const HumanPose *pose, uint32_t tint);
/* Człowiek w układzie pojazdu (kx_board): siedzi, prowadzi, wsiada albo wysiada. car: macierz auta (y = 0 pod kołami), pre: dodatkowe przekształcenie
 * świata albo NULL; st: przejście z poprzedniej animacji (NULL = sama poza); talk 0..1; eye: widok z oczu (bez głowy), head: macierz głowy w świecie albo NULL */
enum { HS_TORSO, HS_HEAD, HS_ARM, HS_HAND, HS_THIGH, HS_SHIN, HS_FOOT, HS_N, HS_BONE = 16 };
int human_skin_scan(int type, const KxStance *b, const M4 *car, int step, void (*cb)(void *u, V3 axis, V3 p, int part), void *u); /* każdy step-ty wierzchołek ciała z najbliższym punktem kości; na końcu same kości (part | HS_BONE) */
void human_body(int type, const KxStance *b, const M4 *car, const M4 *pre, HumanAnim *st, float talk, int lod, int eye, M4 *head);
void human_body_drop(int type, const KxStance *b, const M4 *car, HumanAnim *st, V3 vel, V3 fall); /* bezwładny upadek z tej pozy */
void ruch_drop_pose(HumanAnim *st, int type, const M4 *bones, const M4 *root, V3 vel, V3 fall);
void human_figure(int type, KxFigure *f); /* wymiary postaci dla kx_board */
void human_studio(int on); /* postać oglądana z bliska w świecie (przymierzalnia): najdokładniejsza siatka */
void human_flat(int on);   /* wokół human_draw w r_portrait_*: poza światem, zawsze najdokładniejsza siatka */
unsigned human_portrait(int type); /* tekstura 256x256 z głową postaci */
void humans_portraits_build(void);
void human_sleeve_mesh(int type, int left, int fist, float scale, MB *out); /* rękaw (z zaciśniętą pięścią, gdy fist), środek dłoni w (0,0,0), palce ku -z, kciuk ku +y */
float human_elbow_at(int type, float scale); /* gdzie w tej siatce jest łokieć (z) */
int hand_part(MB *out, uint8_t **skin4); int weapon_part(const char *name, MB *out); /* część broni (COLT, COLT_S zamek, COLT_M magazynek, WIN, WIN_P czółenko, TOMMY, TOMMY_B rączka zamka, TOMMY_D bęben) albo dłoń DLON (siatka z kośćmi, pozy w chwyty.h) */

/* broń w widoku FPP */
void weapons_build(void);
void weapon_model(int weapon, MB *out); /* sama broń: chwyt w (0,0,0), lufa ku -z; +16 = uproszczona do rąk postaci z daleka */
typedef struct {
  int weapon, flash;
  float bob, kick, swap;
  float reload;     /* 0 = nie, inaczej klatka trwającego przeładowania (płynnie, z ułamkiem) */
  int rounds, empty; /* ile naboi trafi do strzelby; komora była pusta, więc na koniec trzeba przeładować */
  float since;  /* klatki od ostatniego strzału (ruch zamka, czółenka) */
  int clip;     /* naboje w magazynku: pusty Colt stoi z otwartym zamkiem */
  float raise;  /* pięści: 0 schowane, 1 uniesione */
  float guard;  /* garda (PPM) */
  float block;  /* odrzut po przyjęciu ciosu na gardę */
  float punch;  /* 0..1 wyprost ręki, ujemne = zamach */
  int hand, hook; /* bijąca ręka: 0 prawa, 1 lewa; sierpowy zamiast prostego */
  float aim;    /* celowanie przez przyrządy */
  float up;     /* puste dłonie w górze (poddanie się) */
} WeaponView;
void weapon_draw_fpp(const WeaponView *v);
int weapon_reload_frames(int w, int rounds, int empty); /* ile trwa przeładowanie */
/* pistolet dystrybutora: pose = położenie w świecie; cam i hand (podstawa dłoni) mogą być NULL = bez ręki; squeeze 0..1 = spust */
void wheel_hands_draw(const M4 *wheel, float r, float angle, const M4 *eye, float wall); /* dłonie na kierownicy z oczu kierowcy; angle: obrót wieńca, eye: oczy w układzie auta (x przód), wall: tyle w bok do drzwi */
extern int g_body_noarms;
void nozzle_draw(const M4 *pose, const M4 *cam, const M4 *hand, float grip, float squeeze, float pitch);
int weapon_reload_event(int w, int frame, int rounds, int empty); /* dźwięk w tej klatce albo -1; SFX_MAGIN i SFX_SHELL = naboje są już w broni */
int weapon_reload_shell(int frame); /* który z kolei nabój do strzelby jest w ręku (od 1) */
void weapon_mag_drop(int w); /* pusty magazynek upada na ziemię */
void weapon_tune(int w, int what, const float *v); /* testy: 0 biodro, 1 ustawienie broni przy przeładowaniu (po 6 liczb) */
void casings_update(void); /* łuski */
void casings_draw(void);

/* karoserie z auta.bin. part: 1 lakier, 2 reszta, 4 szyby; mask: które części ruchome (bit CP_*); 0 = nieruchome nadwozie */
enum { CP_BODY, CP_HOODL, CP_HOODR, CP_DOORL, CP_DOORR, CP_LID, CP_ENGINE, CP_BAY, CP_BUMPF, CP_BUMPR, CP_GLF, CP_GLL, CP_GLR, CP_GLB, CP_LID2, CP_FUEL, CP_N };
#define CP_ALL 0xFFFFu
#define CP_CLOSED (CP_ALL & ~(1u << CP_ENGINE | 1u << CP_BAY)) /* zamknięte auto: wnętrza maski i bagażnika nie widać */
void crate_draw(const M4 *m, int kind, uint32_t tint); /* praca.c: skrzynia 0,30 x 0,20 x 0,22, początek w środku dna */
int car_part(const char *name, int part, uint32_t paint, unsigned mask, MB *out);
void car_signs(const char *name, int kind, int variant, MB *out); /* tablice rejestracyjne i malowane napisy na polach burt; kind: 0 same tablice, 1 furgon, 2 ciężarówka meblowa, 3 cysterna */

#endif
