/* Wspólne dla human.c (siatki, rysowanie) i ruch.c (animacja) */
#ifndef RUCH_H
#define RUCH_H
#include "assets.h"
enum { HG_MAN, HG_TOUGH, HG_BOSS, HG_OLD, HG_LADY, HG_OLDLADY, HG_KID, HG_FAT, HG_COP, HG_WORKER, HG_BUM, HG_COUNT };
int human_group(int type);
const V3 *human_pivots(int type, float *scale);
void ruch_init(void);
/* poza -> macierze skinowania w układzie modelu; x, z, yaw potrzebne do fazy kroku i spojrzenia */
void ruch_watch_body(int type, const KxStance *b, HumanAnim *st, const V3 *piv, float x, float z, float yaw, const M4 *m); /* KX_ANIMDBG */
void ruch_cane(const HumanPose *p, const V3 *piv, V3 *tip, V3 *grip);
void ruch_bones(int type, const HumanPose *p, const V3 *piv, float scale, float x, float z, float yaw, M4 *out);
int ruch_rag_bones(HumanAnim *st, int type, const V3 *piv, const HumanPose *p, M4 *model, M4 *out); /* 0 = brak lalki */
int ruch_fists(const HumanPose *p); /* które dłonie są zaciśnięte: 1 lewa, 2 prawa */
void ruch_forget(int type); /* typ dostał nową postać: zapomnij jej styl */
#endif
