/* Plany wnętrz (domy.c). Kafle jak w mapach, a do tego znaki mebli dekoratora i miejsc:
 * @ drzwi wyjściowe, ! drzwi (mieszkania, sale), ^ schody w górę, % schody w dół, ~ winda, & człowiek z obsługi */
static const struct { char c; short t; } LEG[] = {
  {'a', DR_TUB}, {'c', DR_COFFEE}, {'C', DR_CLOCK}, {'E', DR_ICEBOX}, {'G', DR_SAFE}, {'H', DR_CABINET}, {'J', DR_TYPEDESK}, {'l', DR_LOCKERS}, {'L', DR_MAILBOX}, {'N', DR_RADIO},
  {'O', DR_BASIN}, {'s', DR_SEWING}, {'T', DR_KTABLE}, {'U', DR_SIDEBOARD}, {'v', DR_VITRINE}, {'w', DR_WC}, {'Z', DR_SEATS}, {'0', DR_BOOTH}, {'9', DR_WORKBENCH}, {':', DR_TABLE},
  {';', DR_SHOWCASE}, {'*', DR_POOL}, {'+', DR_FILL}, {'^', DR_STUP}, {'%', DR_STDN}, {'~', DR_LIFT}, {'$', DR_PHONO}, {'?', DR_BREAD}};

/* ---------------- mieszkania */
static const char *const FL0[] = { /* kawalerka */
  "QQQQQQQQQ", "QB_3_12EQ", "Q_______Q", "Q6__T__5Q", "Qu___rr_Q", "Q8___rr7Q", "QQQQ@QQQQ", 0};
static const char *const FL1[] = { /* pokój, kuchnia, łazienka */
  "QQQQQQQQQQQQ", "QB__3Qq1q2qQ", "Q____QqqqqqQ", "Q6___QqqTqEQ", "QQQQ_QqqqqqQ", "QOqQ____QQQQ", "Qwq__rr___5Q", "QaqQ_rr4__7Q", "QQQQQQ@QQQQQ", 0};
static const char *const FL2[] = { /* rodzinne: dwie sypialnie */
  "QQQQQQQQQQQQQQQ", "QB__3QB__BQq12Q", "Q____Q____QqqqQ", "Q6___Q6___QqqEQ", "QQQ_QQQ_QQQqqqQ", "Q_________qqTqQ", "Q_rrr____8QqqqQ", "Qurrr_____QQqQQ", "Q_________QaqwQ", "Q74_5_____QqqOQ", "QQQQQQ@QQQQQQQQ", 0};
static const char *const FL3[] = { /* pracownia z pianinem */
  "QQQQQQQQQQQ", "QB_3Q_P___Q", "Q___Q____uQ", "Q6____rr_uQ", "QQQQ__rr_5Q", "QOqQ_____7Q", "Qwq____T__Q", "QaqQ1_2E__Q", "QQQQQQQQ@QQ", 0};
static const char *const FL4[] = { /* w amfiladzie, łazienka na korytarzu */
  "QQQQQQQQ", "QB__3_BQ", "Q______Q", "Q6_____Q", "QQQ__QQQ", "Qq1q2qEQ", "QqqqqqqQ", "QqqTqqqQ", "QQQ__QQQ", "Q4_rr_5Q", "Q__rr_7Q", "Qu____8Q", "QQQ@QQQQ", 0};
static const char *const FL5[] = { /* większe: salon z kominkiem */
  "QQQQQQQQQQQQQQ", "QB___3QuuPu_fQ", "Q_____Q______Q", "Q6____Q_rrrr5Q", "QQQ_QQQ_rrrr_Q", "Q__________4_Q", "Q8_______QQ_QQ", "QQ_QQ____Q1q2Q", "QaqwQ_:__qqqqQ", "QOqqQ____QqqEQ", "QQQQQQ@QQQQQQQ", 0};
static const char *const FL6[] = { /* dwa pokoje z krawcową */
  "QQQQQQQQQQQ", "Q1q2EQB__3Q", "QqqqqQ____Q", "QqTqqQ6___Q", "QQqqQQQQ_QQ", "Q_________Q", "Qs_rrr___5Q", "Q__rrr___7Q", "Q4______8uQ", "QQQQQ@QQQQQ", 0};
static const char *const D0[] = { /* bungalow */
  "QQQQQQQQQQQQQQ", "QB__3QB_BQq12Q", "Q____Q___QqqqQ", "Q6___Q6__QqqEQ", "QQQ_QQQ_QQqqqQ", "Q_______8QqTqQ", "QQ_QQ____QqqqQ", "QaqwQ_____qqqQ", "QOqqQrrrr_QQQQ", "QQQQQrrrr__5_Q", "Qu_7_rrrr4___Q", "Qf___________Q", "QQQQQQ@QQQQQQQ", 0};
static const char *const W0[] = { /* willa */
  "QQQQQQQQQQQQQQQQQQQQ", "QB___3QuuGuu_QB___3Q", "Q_____Q______Q_____Q", "Q6____Q__d___Q6____Q", "QQQ_QQQQ_QQQQQQ_QQQQ", "Q__________________Q", "QQ_QQ__rrrrrr__QQ_QQ", "QaqwQ__rrrrrr__QqqqQ", "QOqqQ__________QqTqQ",
  "QQQQQ__________qqqqQ", "QuP___rrrr_____Qq12Q", "Qf____rrrr__:__QqqEQ", "Q7_5_4____5____QqqqQ", "QQQQQQQQQ@QQQQQQQQQQ", 0};
/* ---------------- klatki schodowe, hole, piętra */
static const char *const K4[] = {"QQQQQQQQQQQQQQQ", "Q_%%%_____^^^_Q", "Q_____________Q", "!_____________!", "Q_____________Q", "QQQ!QQQ@QQQ!QQQ", 0};
static const char *const K1[] = {"QQQQQQQQQQQ", "Q_%%%_^^^_Q", "Q_________Q", "!_________Q", "QQQQQ@QQQQQ", 0};
static const char *const HOL[] = {"QQ~QQQQQ~QQQQQ", "Q____________Q", "Q___________pQ", "Q_________&__Q", "Q________KKK_Q", "Q4___________Q", "Q5_______0___Q", "Qp___________Q", "QQQQQQ@QQQQQQQ", 0};
static const char *const BIU[] = {"QQQQQQQQ~QQQQQQQQQ", "QH____________HHHQ", "Q________________Q", "Q__J__J__J__QQ_QQQ", "Q___________Qu___Q", "Q__J__J__J__Q_d__Q", "Q___________Q___GQ", "Q__J__J__J__Qu__5Q", "QH__________QQQQQQ", "QQQQQQQQQQQQQQQQQQ", 0};
static const char *const HTL[] = {"QQQQQ~QQQ~QQQQQQQQQ", "Qp_____________&_SQ", "Q___________KKKKKSQ", "Q_________________Q", "Q__rrrrrrrrr______Q", "Q__r4r5r4r5r____0_Q", "Q__rrrrrrrrr______Q", "Q__r5r4r5r4r______Q", "Q__rrrrrrrrr____P_Q", "Q________________pQ", "QQQQQQQQQ@QQQQQQQQQ", 0};
static const char *const HPI[] = {"QQ!QQ!QQ~QQ!QQ!QQQQ", "Q_________________Q", "QrrrrrrrrrrrrrrrrrQ", "Q_________________Q", "QQ!QQ!QQQQQ!QQ!QQQQ", 0};
static const char *const P0[] = {"QQQQQQQQQQ", "QB__3_QaqQ", "Q_rr__QqwQ", "Q_rr__QqOQ", "Q______qqQ", "Q6__5_QQQQ", "QQQ@QQQQQQ", 0};
static const char *const P1[] = {"QQQQQQQQQQQQ", "QaqwQB__B_3Q", "QqqOQ______Q", "QQqQQ_rrrr_Q", "Q_____rrrr6Q", "Q7_5T5____uQ", "QQQQQQQ@QQQQ", 0};
static const char *const KIN[] = {"QQQQ!QQQQQQQ!QQQQ", "Q_______________Q", "Q_rrrrrrrrrrrrr_Q", "Q_rrrrrrrrrrrrr_Q", "Q____________KKKQ", "Q4___________K&_Q", "Q5___________K__Q", "Q_______________Q", "Qp_____________pQ", "QQQQQQQ@QQQQQQQQQ", 0};
static const char *const SAL[] = {"QQQQQQQQQQQQQQQQQQ", "QyyyyyyyyyyyyyyyyQ", "Q________________Q", "QrhhhhhhrrhhhhhhrQ", "QrrrrrrrrrrrrrrrrQ", "QrhhhhhhrrhhhhhhrQ", "QrrrrrrrrrrrrrrrrQ", "QrhhhhhhrrhhhhhhrQ", "QrrrrrrrrrrrrrrrrQ", "QrhhhhhhrrhhhhhhrQ", "QrrrrrrrrrrrrrrrrQ", "QrrrrrrrrrrrrrrrrQ", "QQQQQQQQ@QQQQQQQQQ", 0};
/* ---------------- hale */
static const char *const FAB[] = {"MMMMMMMMMMMMMMMMMMMMMM", "MooooooooooooooooMooGM", "MoommoommoommoooooooHM", "MooooooooooooooooModoM", "MooooooooooooooooMoooM", "MoommoommoommooooMMMMM", "MooooooooooooooooooooM", "MooooooooooooooooXXooM", "MooVooVooVoooooooXXooM", "MooooooooooooooooooooM",
  "MooooooooooooooooooooM", "M99oo99oooooooooookkoM", "MMMMMMMMMM@MMMMMMMMMMM", 0};
static const char *const HAL[] = {"MMMMMMMMMMMMMMMMMMMM", "MXXooXXXooXXXooMooGM", "MXXooXXXooXXXoooodoM", "MooooooooooooooMoooM", "MooooooooooooooMMMMM", "MXXooXXXooXXXooooooM", "MXXooXXXooXXXooookkM", "MooooooooooooooooooM", "MooooooooooooooooooM", "MXXooXXXooXXXooookkM", "MXooooXXooXXooooooXM", "MooooooooooooooooooM", "MMMMMMMMM@MMMMMMMMMM", 0};
static const char *const SZO[] = {"MMMMMMMMMMM", "M99ooookkXM", "MooooooooXM", "MoooooooooM", "MXooooooooM", "MXXoooooo9M", "MoooooooodM", "MMMMM@MMMMM", 0};
/* ---------------- sklepy */
static const char *const S0[] = {"QQQQQQQQQQQQ", "QSSS_&__SSSQ", "Q_KKKKKKKK_Q", "Q__________Q", "QS___;;___SQ", "QS________SQ", "Q__________Q", "Qp________8Q", "QQQQQQ@QQQQQ", 0};
static const char *const S1[] = {"QQQQQQQQQQQQ", "QO_O_O__SSSQ", "Q5_5_5_____Q", "Q___&______Q", "Q__________Q", "Q________K_Q", "QZ_Z______8Q", "QQQQQQ@QQQQQ", 0};
static const char *const S2[] = {"QQQQQQQQQQQQQQ", "QSS1_&_2_E_SSQ", "Q____________Q", "Q_bbbbbbbbbb_Q", "Q____________Q", "Q_T__T__T__T_Q", "Q____________Q", "Q8__________pQ", "QQQQQQQ@QQQQQQ", 0};
static const char *const S3[] = {"QQQQQQQQQQQQQQQQ", "QSSSS_&_SSS____Q", "Q______________Q", "Q_bbbbbbbb_____Q", "Q______________Q", "Q__*+___*+___T_Q", "Q______________Q", "Q__*+___*+___T_Q", "Q8____________pQ", "QQQQQQQQ@QQQQQQQ", 0};
static const char *const S4[] = {"QQQQQQQQQQQ", "Qs__&__S_SQ", "Q_________Q", "Q_KKKKKK__Q", "Q_________Q", "QS___;___5Q", "Qu_______8Q", "QQQQQ@QQQQQ", 0};
