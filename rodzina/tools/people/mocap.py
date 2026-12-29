#!/usr/bin/env python3
"""Baza animacji postaci z nagrań ruchu (CMU Graphics Lab Motion Capture Database, konwersja BVH: cgspeed).

Użycie:  python3 mocap.py KATALOG_Z_NAGRANIAMI [nazwa klipu...]   (podanie nazw = tylko podgląd liczb, bez zapisu)
         python3 mocap.py KATALOG + nazwa...                       (podmienia albo dopisuje tylko te klipy w gotowym pliku)
Wynik:   assets/people/ruch.bin (format opisany w engine/anim/kx_anim.h)

Dane CMU: „free for use in research and commercial projects worldwide”; podziękowanie jest w README.
Każdy plik BVH zaczyna się pozą T przodem do +z; obrót kości względem tej pozy przenosimy na szkielet gry,
którego poza spoczynkowa ma opuszczone ręce. Stopy ustawia kinematyka odwrotna, więc nie ślizgają się i nie wpadają w ziemię."""
import sys, os, struct, zlib
from concurrent.futures import ProcessPoolExecutor
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FPS0 = 120
(ROOT, PELVIS, SPINE, HEAD, ARM_L, FORE_L, ARM_R, FORE_R, LEG_L, SHIN_L, LEG_R, SHIN_R, GUN, HAIR, SKIRT_L, SKIRT_R,
 HAND_L, HAND_R, FOOT_L, FOOT_R, JAW, LID, CHEST, NECK) = range(24)
BONES = [PELVIS, SPINE, CHEST, NECK, HEAD, ARM_L, FORE_L, HAND_L, ARM_R, FORE_R, HAND_R, LEG_L, SHIN_L, FOOT_L, LEG_R, SHIN_R, FOOT_R]
PARENT = {PELVIS: -1, SPINE: PELVIS, CHEST: SPINE, NECK: CHEST, HEAD: NECK, ARM_L: CHEST, FORE_L: ARM_L, HAND_L: FORE_L, ARM_R: CHEST, FORE_R: ARM_R,
          HAND_R: FORE_R, LEG_L: PELVIS, SHIN_L: LEG_L, FOOT_L: SHIN_L, LEG_R: PELVIS, SHIN_R: LEG_R, FOOT_R: SHIN_R}
MIRROR = {ARM_L: ARM_R, FORE_L: FORE_R, HAND_L: HAND_R, LEG_L: LEG_R, SHIN_L: SHIN_R, FOOT_L: FOOT_R}
MIRROR.update({v: k for k, v in list(MIRROR.items())})
SEAT = -0.215  # o tyle niżej jest miednica na krześle gry


# ---------------------------------------------------------------- obroty
def rotx(a): c, s = np.cos(a), np.sin(a); o, l = np.zeros_like(a), np.ones_like(a); return np.stack([np.stack([l, o, o], -1), np.stack([o, c, -s], -1), np.stack([o, s, c], -1)], -2)
def roty(a): c, s = np.cos(a), np.sin(a); o, l = np.zeros_like(a), np.ones_like(a); return np.stack([np.stack([c, o, s], -1), np.stack([o, l, o], -1), np.stack([-s, o, c], -1)], -2)
def rotz(a): c, s = np.cos(a), np.sin(a); o, l = np.zeros_like(a), np.ones_like(a); return np.stack([np.stack([c, -s, o], -1), np.stack([s, c, o], -1), np.stack([o, o, l], -1)], -2)
T = lambda m: np.swapaxes(m, -1, -2)
norm = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def between(a, b):
    """najkrótszy obrót a -> b (tablice wektorów)"""
    a, b = np.broadcast_arrays(norm(np.asarray(a, float)), norm(np.asarray(b, float)))
    v = np.cross(a, b); c = (a * b).sum(-1)
    K = np.zeros(v.shape + (3,))
    K[..., 0, 1], K[..., 0, 2], K[..., 1, 0], K[..., 1, 2], K[..., 2, 0], K[..., 2, 1] = -v[..., 2], v[..., 1], v[..., 2], -v[..., 0], -v[..., 1], v[..., 0]
    return np.eye(3) + K + K @ K / (1 + c + 1e-6)[..., None, None]


def m2q(m):
    """macierz -> kwaternion (x, y, z, w)"""
    t = m[..., 0, 0] + m[..., 1, 1] + m[..., 2, 2]
    c = np.stack([m[..., 0, 0], m[..., 1, 1], m[..., 2, 2], t], -1); k = c.argmax(-1)
    q = np.empty(m.shape[:-2] + (4,))
    for i in range(4):
        s = k == i
        if not s.any(): continue
        w = m[s]
        if i == 3: q[s] = np.stack([w[:, 2, 1] - w[:, 1, 2], w[:, 0, 2] - w[:, 2, 0], w[:, 1, 0] - w[:, 0, 1], 1 + t[s]], -1)
        else:
            a, b = (i + 1) % 3, (i + 2) % 3
            r = np.empty((len(w), 4)); r[:, i] = 1 + w[:, i, i] - w[:, a, a] - w[:, b, b]; r[:, a] = w[:, a, i] + w[:, i, a]; r[:, b] = w[:, b, i] + w[:, i, b]; r[:, 3] = w[:, b, a] - w[:, a, b]
            q[s] = r
    return norm(q)


def q2m(q):
    x, y, z, w = np.moveaxis(q, -1, 0)
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], -1), np.stack([2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], -1),
                     np.stack([2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1)], -2)


def qmul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0); bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def cont(q):  # ciągłość znaku w czasie
    q = q.copy()
    for i in range(1, len(q)): q[i] *= np.where((q[i] * q[i - 1]).sum(-1, keepdims=True) < 0, -1, 1)
    return q


def smooth(x, sg):
    """rozmycie Gaussa wzdłuż czasu (oś 0), brzegi powielone"""
    if sg <= 0.05: return x
    r = int(np.ceil(sg * 3)); k = np.exp(-0.5 * (np.arange(-r, r + 1) / sg) ** 2); k /= k.sum()
    y = np.concatenate([np.repeat(x[:1], r, 0), x, np.repeat(x[-1:], r, 0)])
    return np.stack([np.tensordot(k, y[i:i + 2 * r + 1], (0, 0)) for i in range(len(x))])


def rsmooth(m, sg): return q2m(norm(smooth(cont(m2q(m)), sg)))


def rlerp(a, b, t):
    qa, qb = m2q(a), m2q(b)
    qb = np.where((qa * qb).sum(-1, keepdims=True) < 0, -qb, qb)
    return q2m(norm(qa * (1 - t) + qb * t))


# ---------------------------------------------------------------- nagranie
class Bvh:
    """położenia stawów pos[klatka, staw] i obroty D[klatka, staw] względem pozy T (klatka 0)"""
    def __init__(self, path):
        head, mot = open(path, encoding='latin-1').read().split('MOTION')
        self.names, self.par, self.off, self.ends = [], [], [], {}
        st, cur, end = [], -1, False
        for l in head.splitlines():
            t = l.split()
            if not t: continue
            if t[0] in ('ROOT', 'JOINT'): self.names.append(t[1]); self.par.append(cur); self.off.append(None); cur = len(self.names) - 1; st.append(cur)
            elif t[0] == 'End': end = True
            elif t[0] == 'OFFSET':
                v = [float(x) for x in t[1:4]]
                if end: self.ends[len(self.ends)] = (cur, v)
                else: self.off[cur] = v
            elif t[0] == '}':
                if end: end = False
                else: st.pop(); cur = st[-1] if st else -1
        data = np.array(' '.join(mot.strip().splitlines()[2:]).split(), dtype=np.float32).reshape(-1, 3 + 3 * len(self.names))
        F, J = len(data), len(self.names)
        self.off = np.array(self.off, dtype=np.float64)
        ang = np.radians(data[:, 3:].reshape(F, J, 3).astype(np.float64))
        L = rotz(ang[..., 0]) @ roty(ang[..., 1]) @ rotx(ang[..., 2])
        G = np.empty_like(L); P = np.empty((F, J, 3))
        for j, p in enumerate(self.par):
            if p < 0: G[:, j] = L[:, j]; P[:, j] = data[:, :3]
            else: G[:, j] = G[:, p] @ L[:, j]; P[:, j] = P[:, p] + (G[:, p] @ self.off[j])
        self.G, self.pos = G, P
        self.D = G @ T(G[:1])
        self.ix = {n: i for i, n in enumerate(self.names)}
        self.h = P[0, self.ix['Hips'], 1] - P[0, :, 1].min()


# ---------------------------------------------------------------- szkielet gry
class Skel:
    def __init__(self, sex=1):
        from body import Body
        b = Body(sex=sex)
        self.piv = b.piv
        y = b.P[:13380]
        sole = []
        for f in (FOOT_L, FOOT_R):  # punkty podeszwy: pięta i palce
            s = (np.sign(y[:, 0]) == np.sign(b.piv[f][0])) & (y[:, 1] < 0.02)
            z0, z1 = y[s, 2].min(), y[s, 2].max()
            sole.append(np.array([[b.piv[f][0], 0, z0 + 0.008], [y[s & (y[:, 2] > z1 - 0.03), 0].mean(), 0, z1 - 0.022]]))
        self.sole = np.array(sole)
        # punkty, które nie mogą wejść w ziemię podczas upadku: (kość, punkt spoczynkowy, promień)
        p = b.piv
        self.body = [(HEAD, p[HEAD] + [0, 0.07, 0.0], 0.062), (CHEST, p[CHEST], 0.070), (PELVIS, p[PELVIS] - [0, 0.02, 0], 0.075), (SPINE, (p[SPINE] + p[CHEST]) / 2, 0.068),
                     (FORE_L, p[FORE_L], 0.028), (FORE_R, p[FORE_R], 0.028), (HAND_L, p[HAND_L] - [0, 0.04, 0], 0.018), (HAND_R, p[HAND_R] - [0, 0.04, 0], 0.018),
                     (SHIN_L, p[SHIN_L], 0.036), (SHIN_R, p[SHIN_R], 0.036), (FOOT_L, p[FOOT_L], 0.02), (FOOT_R, p[FOOT_R], 0.02)]

    def fk(self, M, root):
        """M[klatka, kość 24] globalne obroty; zwraca macierze przesunięć: punkt spoczynkowy x kości b -> M_b (x - piv_b) + pos_b"""
        pos = np.zeros((len(M), 24, 3)); pos[:, PELVIS] = self.piv[PELVIS] + root
        for b in BONES[1:]:
            p = PARENT[b]; pos[:, b] = pos[:, p] + (M[:, p] @ (self.piv[b] - self.piv[p]))
        return pos

    def pt(self, M, pos, b, x): return pos[:, b] + (M[:, b] @ (np.asarray(x) - self.piv[b]))


SRC = {PELVIS: 'Hips', SPINE: 'LowerBack', CHEST: 'Spine1', NECK: 'Neck1', HEAD: 'Head', ARM_L: 'LeftArm', FORE_L: 'LeftForeArm', HAND_L: 'LeftHand', ARM_R: 'RightArm', FORE_R: 'RightForeArm',
       HAND_R: 'RightHand', LEG_L: 'LeftUpLeg', SHIN_L: 'LeftLeg', FOOT_L: 'LeftFoot', LEG_R: 'RightUpLeg', SHIN_R: 'RightLeg', FOOT_R: 'RightFoot'}
TIPS = {ARM_L: 'LeftForeArm', FORE_L: 'LeftHand', HAND_L: 'LeftHandIndex1', ARM_R: 'RightForeArm', FORE_R: 'RightHand', HAND_R: 'RightHandIndex1', LEG_L: 'LeftLeg', SHIN_L: 'LeftFoot', LEG_R: 'RightLeg', SHIN_R: 'RightFoot'}


def twist_half(Mf, Mh, ax):
    """połowę skrętu dłoni wokół osi przedramienia przejmuje przedramię (nadgarstek nie skręca się jak śruba)"""
    q = m2q(T(Mf) @ Mh); tw = 2 * np.arctan2((q[..., :3] * ax).sum(-1), q[..., 3])
    tw = (tw + np.pi) % (2 * np.pi) - np.pi
    a = tw * 0.55
    K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
    R = np.eye(3) + np.sin(a)[..., None, None] * K + (1 - np.cos(a))[..., None, None] * (K @ K)
    return Mf @ R


class Clip: pass


def soft(x, m):  # łagodne ograniczenie do +-m
    return m * np.tanh(x / m)


def upright(sk, M, lim):
    """tułów pochylony mocniej niż lim stopni prostuje się (łagodnie, bez skoku); ręce idą za barkami, głowa oddaje tylko część, więc wzrok zostaje na wprost"""
    p = sk.piv; v = M[:, PELVIS] @ (p[SPINE] - p[PELVIS]) + M[:, SPINE] @ (p[CHEST] - p[SPINE]) + M[:, CHEST] @ (p[NECK] - p[CHEST])
    u = norm(v); a = np.arccos(np.clip(u[:, 1], -1, 1)); m = np.radians(lim); m0 = m * 0.55
    to = np.where(a > m0, m0 + (m - m0) * np.tanh((a - m0) / (m - m0)), a)
    ax = np.stack([-u[:, 2], np.zeros(len(u)), u[:, 0]], -1); ax = ax / np.maximum(np.linalg.norm(ax, axis=-1, keepdims=True), 1e-6)  # u x góra: obrót o dodatni kąt podnosi tułów
    def rot(t):
        K = np.zeros((len(u), 3, 3)); K[:, 0, 1], K[:, 0, 2], K[:, 1, 0], K[:, 1, 2], K[:, 2, 0], K[:, 2, 1] = -ax[:, 2], ax[:, 1], ax[:, 2], -ax[:, 0], -ax[:, 1], ax[:, 0]
        return np.eye(3) + np.sin(t)[:, None, None] * K + (1 - np.cos(t))[:, None, None] * (K @ K)
    R, H = rot(a - to), rot((a - to) * 0.45)
    for bn in (PELVIS, SPINE, CHEST, NECK, ARM_L, FORE_L, HAND_L, ARM_R, FORE_R, HAND_R): M[:, bn] = R @ M[:, bn]
    M[:, HEAD] = H @ M[:, HEAD]


LEAN = {'walk_old': 21, 'walk_elder': 17, 'walk_drunk': 19, 'walk_macho': 13, 'idle_old': 20, 'idle_shiver': 17, 'idle_sad': 15, 'idle_scared': 15, 'idle_drunk': 19, 'laugh': 22, 'cheer': 18, 'rake': 26, 'box_idle': 21, 'box_idle2': 19, 'box_combo': 24}
def lean_of(name):  # dopuszczalny skłon według rodzaju klipu; praca, wstawanie i upadki zostają jak w nagraniu
    if name in LEAN: return LEAN[name]
    if name in ('sit_down', 'sit_down2', 'stand_up', 'stand_up2'): return 0
    for k, v in (('walk', 12), ('run', 17), ('idle', 11), ('talk', 12), ('laugh', 15), ('sit', 20), ('dance', 17), ('traffic', 10), ('punch', 26)):
        if name.startswith(k): return v
    return 0


def rvec(q):
    q = np.where(q[..., 3:] < 0, -q, q); s = np.linalg.norm(q[..., :3], axis=-1, keepdims=True); return q[..., :3] / np.maximum(s, 1e-6) * 2 * np.arctan2(s, q[..., 3:])
def rq(v): a = np.linalg.norm(v, axis=-1, keepdims=True); return np.concatenate([v / np.maximum(a, 1e-6) * np.sin(a / 2), np.cos(a / 2)], -1)
def between01(x, lo, hi):  # łagodne ograniczenie do [lo, hi]: do 70% zakresu bez zmian, dalej coraz trudniej
    for m, s in ((hi, 1), (-lo, -1)): k = m * 0.7; y = x * s; x = np.where(y > k, (k + (m - k) * np.tanh((y - k) / (m - k))) * s, x)
    return x
# zakresy stawów człowieka [stopnie]: (x-, x+, y, z); x+ = zgięcie w przód, a w kostce palce w dół
JOINTS = {FOOT_L: (-34, 58, 32, 24), FOOT_R: (-34, 58, 32, 24), HAND_L: (-68, 68, 60, 45), HAND_R: (-68, 68, 60, 45), NECK: (-34, 38, 40, 24), HEAD: (-34, 38, 46, 26)}
def joints(q, feet=True):
    """lokalne obroty mieszczą się w zakresach stawów; zgięcie tułowia dzieli się na lędźwie i klatkę, zamiast łamać się w jednym miejscu"""
    i, c = BONES.index(SPINE), BONES.index(CHEST); a = np.linalg.norm(rvec(q[:, i]), axis=-1); w = np.clip((a - np.radians(22)) / np.radians(20), 0, 1)[:, None]
    tot = rvec(qmul(q[:, i], q[:, c])); S = rq(tot * 0.55); q[:, i] = norm(q[:, i] * np.where((q[:, i] * S).sum(-1, keepdims=True) < 0, -1, 1) * (1 - w) + S * w)
    q[:, c] = qmul(rq(-rvec(q[:, i])), rq(tot))
    for b, (x0, x1, y, z) in JOINTS.items():
        if b in (FOOT_L, FOOT_R) and not feet: continue
        k = BONES.index(b); v = rvec(q[:, k]); flip = v[:, 0] < np.radians(-110); v = np.where(flip[:, None], v * (1 - 2 * np.pi / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-6)), v)
        r = np.radians; q[:, k] = rq(np.stack([between01(v[:, 0], r(x0), r(x1)), between01(v[:, 1], r(-y), r(y)), between01(v[:, 2], r(-z), r(z))], -1))
    return q


def convert(b, sk, a, e, loco=False, seat=False, floor=None, head=0.0, ref='mean', lie=False, keep=0.0, arms=None, heading=None, lean=0, stand=0.0, stance=(0.02, 0.016, 10, 12), kr=0.0, turn=0.0):
    """okno [a, e) sekund nagrania -> obroty globalne M[klatka 120/s, kość], przesunięcie miednicy root[klatka, 3], przebyta droga"""
    i0, i1 = 1 + int(a * FPS0), min(len(b.pos), 1 + int(e * FPS0))
    ix = b.ix; P = b.pos[i0:i1]; D = b.D[i0:i1]; F = len(P)
    P0 = b.pos[0]
    piv = sk.piv
    # kierunek postaci
    f = D[:, ix['Hips']] @ np.array([0, 0, 1.0]) + D[:, ix['Spine1']] @ np.array([0, 0, 1.0])
    yaw = np.unwrap(np.arctan2(f[:, 0], f[:, 2]))
    hip = P[:, ix['Hips']]
    if heading is not None: yaw = np.full(F, yaw[int(heading * FPS0)])
    elif loco: yaw = smooth(yaw[:, None], 0.45 * FPS0)[:, 0]
    elif lie: yaw = np.full(F, yaw[:60].mean())
    elif stand: yaw = yaw - soft(yaw - smooth(yaw[:, None], stand * FPS0)[:, 0], 0.26)
    elif keep: yaw = smooth(yaw[:, None], keep * FPS0)[:, 0]
    else: yaw = np.full(F, yaw.mean())
    yaw = yaw + np.radians(turn); H = roty(-yaw)
    leg = np.linalg.norm(piv[SHIN_L] - piv[LEG_L]) + np.linalg.norm(piv[FOOT_L] - piv[SHIN_L])
    sl = np.linalg.norm(P0[ix['LeftLeg']] - P0[ix['LeftUpLeg']]) + np.linalg.norm(P0[ix['LeftFoot']] - P0[ix['LeftLeg']])
    s = leg / sl
    # obroty globalne
    M = np.tile(np.eye(3), (F, 24, 1, 1))
    for bn, n in SRC.items():
        d = D[:, ix[n]]
        if bn == SPINE: d = rlerp(d, D[:, ix['Spine']], 0.5)
        A = np.eye(3)
        if bn in TIPS:
            tip = {ARM_L: FORE_L, FORE_L: HAND_L, ARM_R: FORE_R, FORE_R: HAND_R, LEG_L: SHIN_L, SHIN_L: FOOT_L, LEG_R: SHIN_R, SHIN_R: FOOT_R}.get(bn)
            sg = 1 if bn in (HAND_L, FORE_L, ARM_L) else -1
            rest = piv[tip] - piv[bn] if tip is not None else np.array([-sg * 0.02, -1, 0.16])
            A = between(rest, P0[ix[TIPS[bn]]] - P0[ix[n]])
        M[:, bn] = H @ d @ A
    for fo, ha in ((FORE_L, HAND_L), (FORE_R, HAND_R)):
        ax = piv[ha] - piv[fo]; M[:, fo] = twist_half(M[:, fo], M[:, ha], ax / np.linalg.norm(ax))
    if head: M[:, HEAD] = M[:, HEAD] @ rotx(np.array(head)); M[:, NECK] = M[:, NECK] @ rotx(np.array(head * 0.5))
    if lean: upright(sk, M, lean)
    # położenia źródła w układzie postaci i skali gry
    fl = floor
    if fl is None:
        q = b.pos[1:]; fl = np.percentile(np.minimum(q[:, ix['LeftToeBase'], 1], q[:, ix['RightToeBase'], 1]), 4)
    dh = np.diff(hip, axis=0, prepend=hip[:1])
    if loco:
        v = np.einsum('fij,fj->fi', H, dh * [1, 0, 1]); path = np.cumsum(v, 0)
        t = np.arange(F) / F; tr = np.stack([np.zeros(F), np.zeros(F), np.linspace(path[0, 2], path[-1, 2], F)], -1)
        # prędkość wygładzona oknem jednego cyklu: usuwa trend także przy zmianach tempa
        base = path - (smooth(path, 0.5 * FPS0) if F > 3 * FPS0 else tr)
        dist = (smooth(path, 0.5 * FPS0)[:, 2] if F > 3 * FPS0 else tr[:, 2]) * s
        base[:, 1] = hip[:, 1] - fl
    else:
        kk = stand or kr or keep * 1.5
        r0 = {'mean': hip.mean(0), 'end': hip[-30:].mean(0), 'start': hip[:20].mean(0)}[ref] if not kk else smooth(hip, kk * FPS0)
        d = (hip - r0) * [1, 0, 1]; base = np.einsum('fij,fj->fi', H, d); base[:, 1] = hip[:, 1] - fl; dist = np.zeros(F)
    rel = np.einsum('fij,fkj->fki', H, P - hip[:, None]) + base[:, None]  # stawy względem postaci, y od podłogi
    rel = rel * s
    # stopy: wysokość podeszwy w nagraniu (palce i pięta), porównana ze stopą gry
    ft = []
    toeh = P0[ix['LeftToeBase'], 1] - min(P0[ix['LeftToeBase'], 1], P0[ix['LeftFoot'], 1])
    for k, (fb, an, to) in enumerate(((FOOT_L, 'LeftFoot', 'LeftToeBase'), (FOOT_R, 'RightFoot', 'RightToeBase'))):
        c = rel[:, ix[an]]
        sole = np.stack([c + M[:, fb] @ (sk.sole[k][i] - piv[fb]) for i in (0, 1)], 1)
        ft.append(sole[:, :, 1].min(1))
    ft = np.array(ft)  # [stopa, klatka]
    q = np.sort(ft.min(0)); g = q[int(len(q) * 0.10)] if not lie else 0
    ft = ft - g; ft = np.maximum(ft, 0)
    # miednica tak, żeby stojąca stopa trafiła tam, gdzie w nagraniu
    root = np.zeros((F, 3)); pos = sk.fk(M, root)
    num = np.zeros((F, 3)); den = np.zeros((F, 1))
    for k, (fb, an) in enumerate(((FOOT_L, 'LeftFoot'), (FOOT_R, 'RightFoot'))):
        my = pos[:, fb]; sole = np.stack([sk.pt(M, pos, fb, sk.sole[k][i]) for i in (0, 1)], 1)[:, :, 1].min(1)
        w = np.exp(-(ft[k] / 0.022) ** 2)[:, None] + 1e-3
        d = rel[:, ix[an]] - my; d[:, 1] = ft[k] - sole
        num += w * d; den += w
    root = num / den
    if seat:
        sway = root - root.mean(0); root = sway * [1, 0.5, 1] + [0, SEAT, 0]
        shift = rel[:, ix['Hips']] - rel[:, ix['Hips']].mean(0)
    if stand:  # stoi w miejscu: stopy przyklejone w naturalnym rozkroku, miednica kołysze się nad nimi
        dz, w, yl, yr = stance; fix = []
        for k, (fb, sg, yw) in enumerate(((FOOT_L, 1, yl), (FOOT_R, -1, yr))):
            M[:, fb] = roty(np.radians(np.full(F, sg * yw))); fix.append(piv[fb] + [sg * w, 0, dz if k == 0 else -dz])
        h = base * s; sway = soft((h - h.mean(0))[:, [0, 2]], 0.030); drop = np.clip(np.percentile(h[:, 1], 85) - h[:, 1], 0, 0.2)
        root = np.zeros((F, 3)); root[:, [0, 2]] = sway; pos = sk.fk(M, root); top = np.full(F, 9.0)
        for (hb, sb, fb), an in zip(((LEG_L, SHIN_L, FOOT_L), (LEG_R, SHIN_R, FOOT_R)), fix):
            l = np.linalg.norm(piv[sb] - piv[hb]) + np.linalg.norm(piv[fb] - piv[sb]); hz = ((pos[:, hb] - an)[:, [0, 2]] ** 2).sum(-1)
            top = np.minimum(top, an[1] + np.sqrt((0.9965 * l) ** 2 - hz) - pos[:, hb, 1])
        root[:, 1] = top - drop * 0.8
    root = smooth(root, 0.03 * FPS0)
    # kinematyka odwrotna nóg: kostka dokładnie nad miejscem z nagrania
    for it in range(2):
        pos = sk.fk(M, root)
        for k, (hb, sb, fb, an, kn) in enumerate(((LEG_L, SHIN_L, FOOT_L, 'LeftFoot', 'LeftLeg'), (LEG_R, SHIN_R, FOOT_R, 'RightFoot', 'RightLeg'))):
            tg = rel[:, ix[an]].copy()
            if seat: tg[:, [0, 2]] += (root - rel[:, ix['Hips']])[:, [0, 2]] + [piv[PELVIS][0], piv[PELVIS][2]]
            solo = np.stack([(M[:, fb] @ (sk.sole[k][i] - piv[fb]))[:, 1] for i in (0, 1)], 1).min(1)
            tg[:, 1] = ft[k] - solo
            if stand: tg = np.tile(fix[k], (F, 1))
            Hp = pos[:, hb]; l1 = np.linalg.norm(piv[sb] - piv[hb]); l2 = np.linalg.norm(piv[fb] - piv[sb])
            d = tg - Hp; L = np.linalg.norm(d, axis=-1); mx = (l1 + l2) * 0.9985
            Lc = np.clip(L, 0.05, mx); u = d / L[:, None]; tg = Hp + u * Lc[:, None]
            kp = pos[:, sb] - Hp; kp = kp - u * (kp * u).sum(-1, keepdims=True); kw = np.linalg.norm(kp, axis=-1, keepdims=True)
            fwd = M[:, hb] @ np.array([0, 0, 1.0]); fwd = fwd - u * (fwd * u).sum(-1, keepdims=True)
            nf = norm(fwd); kf = (kp * nf).sum(-1, keepdims=True); kp = kp - nf * np.minimum(kf, 0)  # kolano nigdy nie zgina się do przodu
            pole = norm(kp * np.clip(kw / 0.05, 0, 1) + nf * 0.03)
            if stand:  # stoi: kolano patrzy między czubek buta a przód miednicy, a udo i łydka nie skręcają się wokół własnej osi
                from pozy import limb
                limb(sk, M, pos, hb, sb, fb, tg, norm(M[:, fb] @ np.array([0, 0, 1.0]) + M[:, PELVIS] @ np.array([0, 0, 1.0]) * [1, 0, 1] * 0.8), False); continue
            ca = np.clip((l1 * l1 + Lc * Lc - l2 * l2) / (2 * l1 * Lc), -1, 1); sa = np.sqrt(1 - ca * ca)
            K = Hp + u * (l1 * ca)[:, None] + pole * (l1 * sa)[:, None]
            M[:, hb] = between(M[:, hb] @ (piv[sb] - piv[hb]), K - Hp) @ M[:, hb]
            M[:, sb] = between(M[:, sb] @ (piv[fb] - piv[sb]), tg - K) @ M[:, sb]
    if lie:  # ciało nie wchodzi w ziemię
        pos = sk.fk(M, root)
        low = np.min([sk.pt(M, pos, bn, x)[:, 1] - r for bn, x, r in sk.body], 0)
        root[:, 1] += smooth(np.maximum(0, -low)[:, None], 3)[:, 0]
    return M, root, dist, yaw


def local(M):
    """globalne -> lokalne kwaterniony 17 kości"""
    return np.stack([m2q(M[:, b] if PARENT[b] < 0 else T(M[:, PARENT[b]]) @ M[:, b]) for b in BONES], 1)


def feat(sk, M, root):
    pos = sk.fk(M, root); p = pos[:, [HEAD, CHEST, FORE_L, HAND_L, FORE_R, HAND_R, SHIN_L, FOOT_L, SHIN_R, FOOT_R]].reshape(len(M), -1)
    return p, np.gradient(p, axis=0) * FPS0


def close(q, root, k=None):
    """domyka pętlę: różnica między końcem a początkiem rozłożona na ostatnie k klatek"""
    n = len(q) - 1; k = k or n
    qe = np.where((q[0] * q[n]).sum(-1, keepdims=True) < 0, -q[n], q[n])
    d = qmul(q[0], qe * [-1, -1, -1, 1])  # przenosi koniec na początek
    dr = root[0] - root[n]
    for i in range(n + 1):
        x = max(0.0, (i - (n - k)) / k); x = x * x * (3 - 2 * x)
        dq = norm(np.array([0, 0, 0, 1.0]) * (1 - x) + np.where(d[..., 3:] < 0, -d, d) * x)
        q[i] = norm(qmul(dq, q[i])); root[i] = root[i] + dr * x
    return q[:n], root[:n]


def resample(q, root, t):
    q = cont(q); i = np.clip(t.astype(int), 0, len(q) - 2); f = (t - i)[:, None]
    return norm(q[i] * (1 - f[..., None]) + q[i + 1] * f[..., None]), root[i] * (1 - f) + root[i + 1] * f


# ---------------------------------------------------------------- spis klipów
# nazwa: (rodzaj, nagranie, początek, koniec, opcje); rodzaj: W chód (cykl liczony z przebytej drogi), L pętla, O jednorazowy
CLIPS = {}
def C(kind, name, src, a, e, **o): CLIPS[name] = (kind, src, a, e, o)
exec(open(os.path.join(HERE, 'ruchy.py'), encoding='utf-8').read())


def make(job):
    root_dir, name = job
    sk = make.sk = getattr(make, 'sk', None) or Skel()
    if name not in CLIPS:
        import pozy; return pozy.build(name, sk)
    kind, src, a, e, o = CLIPS[name]
    o = dict(o)
    cache = make.cache = getattr(make, 'cache', {})
    if src not in cache:
        if len(cache) > 6: cache.clear()
        cache[src] = Bvh(f'{root_dir}/{src.split("_")[0].zfill(3)}/{src}.bvh')
    b = cache[src]
    fps = o.pop('fps', 20 if kind == 'O' else 15); n = o.pop('n', 1); sm = o.pop('sm', 0.018); mir = o.pop('mirror', False); frames = o.pop('frames', 28); spd = o.pop('speed', 1.0)
    fix = o.pop('fix', None); tmin = o.pop('tmin', 0.55); up = o.pop('up', 0)
    M, root, dist, yaw = convert(b, sk, a, e, loco=kind == 'W', **{'lean': lean_of(name), **o})
    if up:  # góra ciała względem miednicy ustawionej prosto; nogi da klip podstawowy
        M[:, PELVIS] = np.eye(3); root = root * 0
        for bn in (LEG_L, SHIN_L, FOOT_L, LEG_R, SHIN_R, FOOT_R): M[:, bn] = np.eye(3)
    r = Clip(); r.up = up; r.name, r.kind, r.stride, r.fps, r.n, r.err = name, kind, 0.0, fps, n, 0.0
    M = np.stack([rsmooth(M[:, k], sm * FPS0) if k in BONES else M[:, k] for k in range(24)], 1)
    q = local(M)
    if fix: q, root = fix(q, root)
    q = joints(q)
    if kind == 'W':
        pos = sk.fk(M, root); d = pos[:, FOOT_L, 2] - pos[:, FOOT_R, 2]; d = smooth(d[:, None], 0.03 * FPS0)[:, 0]
        # okres z autokorelacji, potem najlepiej pasująca para klatek (początek, początek + n okresów); faza 0 = lewa stopa najdalej z przodu
        go = np.gradient(dist) * FPS0; act = go > 0.6 * np.percentile(go, 80)  # tylko tam, gdzie postać naprawdę idzie
        x = (d - d.mean()) * act; lag = np.arange(int(tmin * FPS0), min(int(2.4 * FPS0), len(d) - 20)); ac = np.array([(x[:-l] * x[l:]).mean() / np.sqrt((x[:-l] ** 2).mean() * (x[l:] ** 2).mean() + 1e-12) for l in lag])
        top = [i for i in range(1, len(ac) - 1) if ac[i] >= ac[i - 1] and ac[i] >= ac[i + 1] and ac[i] > 0.8 * ac.max()]
        per = lag[top[0] if top else ac.argmax()]
        p, v = feat(sk, M, root); best = None; lo, hi = int(n * per * 0.94), int(n * per * 1.06) + 1
        for l in range(lo, min(hi, len(p) - 8), 2):
            m = np.arange(4, len(p) - l - 4, 3)
            if not len(m): continue
            c = np.abs(p[m] - p[m + l]).mean(-1) + 0.02 * np.abs(v[m] - v[m + l]).mean(-1)
            go = dist[m + l] - dist[m]; c = c + 0.04 * (1 - go / max(np.percentile(dist[per:] - dist[:-per], 85) * n, 1e-3)).clip(0) + 0.02 * np.abs(yaw[m + l] - yaw[m]); k = c.argmin()  # prosto i równym tempem
            if best is None or c[k] < best[0]: best = (c[k], m[k], m[k] + l)
        if best is None: raise SystemExit(f'{name}: brak pełnego cyklu, okres {per / 120:.2f} s')
        r.err, i, j = best; r.stride = float(dist[j] - dist[i]); r.dur = (j - i) / FPS0
        k = frames * n
        dd = np.interp(np.linspace(i, j, k + 1)[:-1], np.arange(len(d)), d)
        q, root = resample(q, root, np.linspace(i, j, k + 1)); q, root = close(cont(q), root); r.fps = k / r.dur
        sh = int(dd.argmax()); q, root = np.roll(q, -sh, 0), np.roll(root, -sh, 0)
    elif kind == 'L':
        p, v = feat(sk, M, root); W = min(int(1.2 * FPS0), len(p) // 4); m = np.arange(0, W, 6); k = np.arange(len(p) - W, len(p), 6)
        c = np.abs(p[m][:, None] - p[k][None]).mean(-1) + 0.05 * np.abs(v[m][:, None] - v[k][None]).mean(-1)
        i, j = np.unravel_index(c.argmin(), c.shape); r.err = float(c.min()); i, j = m[i], k[j]
        r.dur = (j - i) / FPS0; k = max(2, round(r.dur * fps)); q, root = resample(q, root, np.linspace(i, j, k + 1)); q, root = close(cont(q), root, min(k, max(2, int(0.9 * fps)))); r.fps = k / r.dur
    else:
        r.dur = (len(q) - 1) / FPS0; k = max(2, round(r.dur * fps)); q, root = resample(q, root, np.linspace(0, len(q) - 1.001, k + 1)); r.fps = k / r.dur
    if mir:
        qi = q.copy()
        for i, bn in enumerate(BONES): qi[:, BONES.index(MIRROR.get(bn, bn))] = q[:, i] * [1, -1, -1, 1]
        q, root = qi, root * [-1, 1, 1]
    r.fps *= spd; r.dur /= spd
    q = norm(q); q = np.where(q[..., 3:] < 0, -q, q)
    r.q, r.root = q, root
    return r


def ints(r): return np.concatenate([np.round(r.q[..., :3].reshape(len(r.q), -1) * 32000), np.round(r.root * 16000)], 1).astype(np.int32)
def flags(r): return (1 if r.kind != 'O' else 0) | (2 if r.kind == 'W' else 0) | (4 if r.up else 0) | r.n << 8


def pack(clips, sk):
    """clips: (nazwa, fps, flagi, krok, liczby całkowite)"""
    hip = sk.piv[PELVIS][1]
    out = [b'KXA1', struct.pack('<IIf', len(clips), len(BONES), hip), bytes(BONES), bytes(MIRROR.get(b, b) for b in BONES)]
    for name, fps, fl, stride, a in clips: out.append(struct.pack('<24sIfIf', name.encode(), len(a), fps, fl, stride))
    for name, fps, fl, stride, a in clips:  # kolumnami i różnicami: dobrze się pakuje
        d = np.diff(a, axis=0, prepend=np.zeros((1, a.shape[1]), np.int32)).astype(np.int16)
        u = d.T.reshape(-1).view(np.uint16); out.append((u & 255).astype(np.uint8).tobytes() + (u >> 8).astype(np.uint8).tobytes())
    raw = b''.join(out)
    return struct.pack('<I', len(raw)) + zlib.compress(raw, 9), len(raw)


def unpack(data):
    raw = zlib.decompress(data[4:]); n, nb, _ = struct.unpack_from('<IIf', raw, 4); o = 16 + 2 * nb; h = []; out = []
    for i in range(n): h.append(struct.unpack_from('<24sIfIf', raw, o)); o += 40
    for nm, f, fps, fl, stride in h:
        k = f * (nb * 3 + 3); lo = np.frombuffer(raw, np.uint8, k, o); hi = np.frombuffer(raw, np.uint8, k, o + k); o += 2 * k
        d = (lo.astype(np.uint16) | hi.astype(np.uint16) << 8).view(np.int16).reshape(-1, f).T
        out.append((nm.rstrip(b'\0').decode(), fps, fl, stride, np.cumsum(d, 0, dtype=np.int32).astype(np.int16).astype(np.int32)))
    return out


if __name__ == '__main__':
    sys.path.insert(0, HERE)
    src = sys.argv[1]; add = '+' in sys.argv; only = [a for a in sys.argv[2:] if a != '+']
    import pozy
    names = only or list(CLIPS) + list(pozy.CL); order = sorted(names, key=lambda n: CLIPS[n][1] if n in CLIPS else '~')
    with ProcessPoolExecutor(4) as ex: res = {r.name: r for r in ex.map(make, [(src, n) for n in order], chunksize=4)}
    clips = [res[n] for n in names]; tot = 0
    for r in clips:
        tot += r.dur
        print(f'{r.name:16s} {r.kind} {r.dur:6.2f} s {len(r.q):4d} kl. {"krok %.3f  prędkość %.2f" % (r.stride / r.n, r.stride / r.dur) if r.kind == "W" else ""}  błąd {r.err:.4f}')
    if not only or add:
        path = os.path.join(HERE, '../../assets/people/ruch.bin'); packed = [(r.name, r.fps, flags(r), r.stride, ints(r)) for r in clips]
        if add: new = {p[0]: p for p in packed}; old = unpack(open(path, 'rb').read()); packed = [new.pop(p[0], p) for p in old] + list(new.values())
        data, raw = pack(packed, Skel()); open(path, 'wb').write(data)
        print(f'{len(packed)} klipów, {raw / 1e6:.2f} MB -> {len(data) / 1e6:.2f} MB')
