/* Mimika postaci (dołączane przez human.c): wczytuje wspólny zestaw kształtów twarzy (assets/people/miny.bin z tools/people/miny.py),
 * dobiera nastrój do tego, co postać robi, i podaje silnikowi (engine/anim/kx_face) wzrok, mowę i emocje. */
#define FACE_FAR 9.0f /* dalej niż tyle [jedn.] twarz to kilka pikseli: zostaje samo mruganie i żuchwa z pose_extras */
int g_faceTest = -1, g_faceTalk;      /* debug mina NAZWA: wszystkim ta sama mina */
static int faceN;                 /* wierzchołków w zestawie kształtów (skóra głowy i rzęsy) */
static int8_t clipMood[512]; static float clipAmt[512];
static float eyeCanon = 0.0159f;  /* połowa rozstawu oczu głowy wzorcowej */
static void face_load(void) {
  int len = 0, raw = 0; const unsigned char *d = kx_asset("miny.bin", &len); if (!d) return;
  uint32_t want = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24; unsigned char *b = kx_inflate(d + 4, len - 4, (int)want + 64, &raw);
  if (!b || raw != (int)want || memcmp(b, "MIN1", 4)) { kx_jpg_free(b); fprintf(stderr, "miny.bin: zły plik\n"); return; }
  rd = b + 4; int nv = (int)rd32(), nc = (int)rd32(); float sc[2]; memcpy(sc, rd, 8); rd += 8;
  int16_t *all = (int16_t *)malloc((size_t)nv * (size_t)nc * 12);
  if (all && nc == KXF_CH) { for (int c = 0; c < nc; c++) { int16_t *q = (int16_t *)rd16(nv, 6); memcpy(all + (size_t)c * (size_t)nv * 6, q, (size_t)nv * 12); free(q); } r_face_shapes(all, nv, nc, sc[0], sc[1]); faceN = nv; r_face_layers(L_FWR, L_SKIN); }
  else fprintf(stderr, "miny.bin: inna liczba kształtów niż w silniku (%d, a nie %d)\n", nc, KXF_CH);
  free(all); kx_jpg_free(b);
  /* mina do każdej animacji: pierwsza pasująca nazwa wygrywa */
  static const struct { const char *n; int m; float a; } T[] = {
    {"laugh", KXF_LAUGHING, 1}, {"cheer", KXF_LAUGHING, 0.8f}, {"happy", KXF_HAPPY, 1}, {"dance", KXF_HAPPY, 0.7f}, {"wave", KXF_HAPPY, 0.6f}, {"tip_hat", KXF_HAPPY, 0.6f}, {"handshake", KXF_HAPPY, 0.6f}, {"oswiad", KXF_HAPPY, 0.7f},
    {"run_panic", KXF_FEAR, 1}, {"walk_scared", KXF_FEAR, 0.9f}, {"idle_scared", KXF_FEAR, 0.9f}, {"cower", KXF_FEAR, 1}, {"hands_up", KXF_FEAR, 0.75f}, {"duck", KXF_FEAR, 0.9f}, {"kneel", KXF_FEAR, 0.4f},
    {"cry", KXF_SAD, 1}, {"idle_sad", KXF_SAD, 0.9f}, {"walk_sad", KXF_SAD, 0.8f}, {"pray", KXF_ASLEEP, 0.0f}, {"cross_self", KXF_SAD, 0.4f}, {"talk_upset", KXF_SAD, 0.7f}, {"idle_shiver", KXF_PAIN, 0.35f}, {"idle_cold", KXF_PAIN, 0.3f},
    {"ranny", KXF_PAIN, 1}, {"walk_limp", KXF_PAIN, 0.7f}, {"walk_belly", KXF_PAIN, 0.8f}, {"swat", KXF_DISGUST, 0.7f}, {"fall_slip", KXF_SURPRISE, 1}, {"stumble", KXF_SURPRISE, 0.8f}, {"shoved", KXF_SURPRISE, 0.8f}, {"getup", KXF_PAIN, 0.6f},
    {"talk_angry", KXF_ANGRY, 1}, {"talk_argue", KXF_ANGRY, 0.75f}, {"baton_hit", KXF_ANGRY, 0.9f}, {"collar_grab", KXF_ANGRY, 0.9f}, {"kick_low", KXF_ANGRY, 0.8f}, {"punch", KXF_ANGRY, 0.9f}, {"box_", KXF_ANGRY, 0.7f}, {"throw", KXF_EFFORT, 0.7f},
    {"tug_", KXF_EFFORT, 1}, {"car_drag", KXF_EFFORT, 0.8f}, {"car_smash", KXF_EFFORT, 0.8f}, {"crate", KXF_EFFORT, 0.45f}, {"pick_box", KXF_EFFORT, 0.6f}, {"run_", KXF_EFFORT, 0.55f}, {"hammer", KXF_EFFORT, 0.35f}, {"chop_wood", KXF_EFFORT, 0.6f}, {"dig", KXF_EFFORT, 0.5f}, {"saw", KXF_EFFORT, 0.4f}, {"walk_drag", KXF_EFFORT, 0.6f}, {"walk_heavy", KXF_EFFORT, 0.3f},
    {"idle_drunk", KXF_DRUNK, 1}, {"walk_drunk", KXF_DRUNK, 1}, {"walk_old", KXF_TIRED, 0.4f}, {"walk_elder", KXF_TIRED, 0.4f}, {"idle_old", KXF_TIRED, 0.35f}, {"stretch", KXF_TIRED, 0.8f}, {"sit_lean", KXF_TIRED, 0.4f}, {"sit_ground", KXF_TIRED, 0.6f}, {"walk_slow", KXF_TIRED, 0.3f},
    {"shrug", KXF_DOUBT, 0.9f}, {"chin_think", KXF_DOUBT, 0.7f}, {"sit_chin", KXF_DOUBT, 0.5f}, {"check_watch", KXF_DOUBT, 0.5f}, {"idle_wait", KXF_DOUBT, 0.3f}, {"arms_cross", KXF_DOUBT, 0.4f}, {"clipboard", KXF_DOUBT, 0.3f}, {"walk_macho", KXF_SMUG, 0.6f}, {"walk_cool", KXF_SMUG, 0.6f}, {"walk_jaunty", KXF_HAPPY, 0.5f}, {"idle_boss", KXF_SMUG, 0.7f}, {"walk_proud", KXF_SMUG, 0.5f}, {"cards", KXF_SMUG, 0.4f}};
  for (int c = 0; c < 512; c++) { const char *n = human_clip_name(c); clipMood[c] = 0; if (!n) continue; for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strncmp(n, T[i].n, strlen(T[i].n))) { clipMood[c] = (int8_t)T[i].m; clipAmt[c] = T[i].a; if (T[i].a <= 0) clipMood[c] = 0; break; } }
}
/* nastrój: ten, który podała gra, a bez niego wynikający z animacji */
static int face_mood(const HumanPose *p, int rag, float *k) {
  *k = 1; if (p->mood > 0) { *k = p->moodK > 0 ? p->moodK : 1; return p->mood; }
  if (rag) { *k = 1; return p->mood < 0 ? KXF_DEAD : KXF_PAIN; }
  int c = p->anim == AN_CLIP ? p->clip : -1; if (p->st && p->st->a.over > 0 && p->st->a.ow > 0.3f) c = p->st->a.over - 1; /* gest nałożony na ruch */
  if (c >= 0 && c < 512 && clipMood[c]) { *k = clipAmt[c]; return clipMood[c]; }
  switch (p->anim) { case AN_HIT: return KXF_PAIN; case AN_DEAD: return KXF_DEAD; case AN_AIM: case AN_SHOOT: *k = 0.7f; return KXF_ANGRY; case AN_RUN: *k = 0.5f; return KXF_EFFORT; case AN_DANCE: *k = 0.7f; return KXF_HAPPY; }
  if (p->style && p->st) { int w = p->anim == AN_WALK ? p->style->walk : p->anim == AN_IDLE ? p->style->idle[0] : -1; if (w >= 0 && w < 512 && clipMood[w]) { *k = clipAmt[w]; return clipMood[w]; } }
  return 0;
}
/* powieki, żuchwa, oczy i kształty twarzy na karcie; wołane tuż przed draw_skin. Zwraca 1, gdy mimika działa. */
static int face_apply(const HType *h, const HumanPose *p, HumanAnim *st, M4 *bones, const M4 *model, int rag, float d2) {
  const V3 *pv = h->piv; bones[B_EYE_L] = bones[B_EYE_R] = bones[B_HEAD];
  if (!faceN || !r_face_ready() || (!portraitPass && d2 > FACE_FAR * FACE_FAR)) return 0;
  static KxFace tmp; KxFace *f = st && !portraitPass ? &st->face : &tmp; if (f == &tmp) memset(&tmp, 0, sizeof tmp);
  KxFaceIn in; memset(&in, 0, sizeof in); KxFaceOut o; memset(&o, 0, sizeof o);
  in.seed = h->seed; in.now = g_time; in.dt = st && !portraitPass ? g_time - st->faceT : 0; if (st) st->faceT = g_time; if (in.dt < 0 || in.dt > 0.5f) in.dt = in.dt < 0 ? 0 : 0.5f;
  in.mood = face_mood(p, rag, &in.amount); in.talk = p->talk > 0 ? p->talk : p->anim == AN_TALK ? 1 : 0; in.say = p->say; in.at = p->sayAt;
  /* cel wzroku w układzie głowy: punkt podany przez grę albo gracz, na którego ktoś zerka, gdy ten stoi blisko */
  V3 eye = m4_point(*model, m4_point(bones[B_HEAD], v3(0, pv[B_LID].y, pv[B_LID].z))), at = v3(0, 0, 0); int look = 0;
  if (p->look) { at = v3(p->lx, eye.y + p->ly, p->lz); look = 1; }
  else if (!portraitPass && st && d2 < 3.2f * 3.2f && in.mood < KXF_ASLEEP) { float w = fmodf(g_time * 0.23f + (float)(h->seed & 1023) * 0.017f, 1.0f); if (w < 0.36f || d2 < 1.2f) { at = g_camPos; look = 2; } }
  if (portraitPass) { at = g_camPos; look = 1; }
  if (look) { M4 m = m4_mul(*model, bones[B_HEAD]); V3 d = v3sub(at, eye), q = v3(d.x * m.m[0] + d.y * m.m[1] + d.z * m.m[2], d.x * m.m[4] + d.y * m.m[5] + d.z * m.m[6], d.x * m.m[8] + d.y * m.m[9] + d.z * m.m[10]); float l = v3len(q);
    if (l > 1e-4f && q.z > -0.2f * l) { float yw = atan2f(q.x, q.z), pt = asinf(fmaxf(-1, fminf(1, q.y / l))); if (look == 1 || fabsf(yw) < 0.9f) { in.look = 1; in.yaw = yw; in.pitch = pt; } } }
  if (g_faceTest >= 0) { in.mood = g_faceTest; in.amount = 1; } if (g_faceTalk) in.talk = 1;
  if (p->hitT > 0.8f) kxf_flinch(f, KXF_PAIN, 1);
  kxf_step(f, &in, &o);
  if (portraitPass) for (int i = 0; i < 2; i++) o.lid[i] = fminf(o.lid[i], 0.12f);
  float q[4], lid = -0.085f + 0.585f * o.lid[0], jaw = -0.016f + 0.34f * o.jaw;
  kxq_euler(lid, 0, 0, q); bones[B_LID] = m4_mul(bones[B_HEAD], kxq_mat(q, pv[B_LID])); kxq_euler(jaw, 0, 0, q); bones[B_JAW] = m4_mul(bones[B_HEAD], kxq_mat(q, pv[B_JAW]));
  for (int e = 0; e < 2; e++) { V3 c = v3(e ? -h->eyeX : h->eyeX, pv[B_LID].y, pv[B_LID].z); kxq_euler(-o.pitch, o.yaw[e], 0, q); bones[e ? B_EYE_R : B_EYE_L] = m4_mul(bones[B_HEAD], kxq_mat(q, c)); }
  r_face(&o.w[0].ch, o.n, o.wrinkle, o.flush, h->eyeX / eyeCanon);
  return 1;
}
