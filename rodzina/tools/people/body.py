"""Ciało: siatka bazowa i kształty z zasobów MakeHuman (CC0), poza spoczynkowa gry, wagi 24 kości.

Korzystamy wyłącznie z danych CC0 (3dobjs, targets, rigs, eyes); kod MakeHuman nie jest tu użyty.
Jednostki gry: 1 = 1,9 m; +x = lewa strona postaci, +y góra, +z przód; stopy na y = 0.
"""
import functools
import json
import os

import numpy as np

MH = os.environ.get('MH_DATA', '/home/user/makehumancommunity/makehuman/makehuman/data/')
S = 0.1 / 1.9

ROOT, PELVIS, SPINE, HEAD, ARM_L, FORE_L, ARM_R, FORE_R, LEG_L, SHIN_L, LEG_R, SHIN_R, GUN, HAIR, SKIRT_L, SKIRT_R, \
    HAND_L, HAND_R, FOOT_L, FOOT_R, JAW, LID, CHEST, NECK = range(24)


@functools.lru_cache(None)
def base():
    v, vt, faces, fuv, grp, cur = [], [], [], [], [], ''
    for l in open(MH + '3dobjs/base.obj'):
        if l.startswith('v '):
            v.append([float(x) for x in l.split()[1:4]])
        elif l.startswith('vt '):
            vt.append([float(x) for x in l.split()[1:3]])
        elif l.startswith('g '):
            cur = l.split()[1]
        elif l.startswith('f '):
            q = [x.split('/') for x in l.split()[1:]]
            a = [int(x[0]) - 1 for x in q]
            t = [int(x[1]) - 1 for x in q]
            faces.append(a if len(a) == 4 else a + [a[2]])
            fuv.append(t if len(t) == 4 else t + [t[2]])
            grp.append(cur)
    return np.array(v), np.array(vt), np.array(faces), np.array(fuv), np.array(grp)


@functools.lru_cache(None)
def target(name):
    d = np.zeros((19158, 3))
    for l in open(MH + 'targets/' + name + '.target'):
        if l[0] in '#\n':
            continue
        a = l.split()
        d[int(a[0])] = [float(a[1]), float(a[2]), float(a[3])]
    return d


@functools.lru_cache(None)
def rig():
    sk = json.load(open(MH + 'rigs/default.mhskel'))
    w = json.load(open(MH + 'rigs/default_weights.mhw'))['weights']
    bones = list(sk['bones'])
    idx = {b: i for i, b in enumerate(bones)}
    W = np.zeros((19158, len(bones)))
    for b, l in w.items():
        for i, x in l:
            W[i, idx[b]] = x
    W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
    kids = {b: [] for b in bones}
    for b in bones:
        p = sk['bones'][b]['parent']
        if p:
            kids[p].append(b)

    def sub(b):
        r = [idx[b]]
        for k in kids[b]:
            r += sub(k)
        return r
    return sk, bones, idx, W, {b: sub(b) for b in bones}


def game_bone(n):
    s = n[-1] if n[-2:] in ('.L', '.R') else ''
    lr = lambda a, b: a if s == 'L' else b
    if n.startswith(('jaw', 'special04', 'tongue', 'oris01', 'oris02', 'oris06.', 'oris07')):
        return JAW
    if n.startswith('orbicularis03'):
        return LID
    if n.startswith(('head', 'special', 'oris', 'levator', 'oculi', 'orbicularis', 'temporalis', 'risorius', 'eye', 'neck03')):
        return HEAD
    if n.startswith('neck'):
        return NECK
    if n.startswith(('spine01', 'clavicle', 'shoulder', 'breast')):
        return CHEST
    if n.startswith(('spine02', 'spine03', 'spine04')):
        return SPINE
    if n.startswith('upperarm'):
        return lr(ARM_L, ARM_R)
    if n.startswith('lowerarm'):
        return lr(FORE_L, FORE_R)
    if n.startswith(('wrist', 'metacarpal', 'finger')):
        return lr(HAND_L, HAND_R)
    if n.startswith('upperleg'):
        return lr(LEG_L, LEG_R)
    if n.startswith('lowerleg'):
        return lr(SHIN_L, SHIN_R)
    if n.startswith(('foot', 'toe')):
        return lr(FOOT_L, FOOT_R)
    return PELVIS


CLAV_L, CLAV_R, NS = 24, 27, 28  # kolumny pełnych wag skóry: obojczyk z łopatką (w pliku numery 24 i 27)


def top4(G):
    """cztery najsilniejsze kości; odjęta piąta waga usuwa skok tam, gdzie zmienia się czwórka"""
    o = np.argsort(-G, 1)[:, :5]; g = np.take_along_axis(G, o, 1); w = np.maximum(g[:, :4] - g[:, 4:5] * 0.999, 0)
    return o[:, :4], w / np.maximum(w.sum(1, keepdims=True), 1e-9)


def rot_between(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), a @ b
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c + 1e-9)


def rot_axis(ax, ang):
    ax = ax / np.linalg.norm(ax)
    K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
    return np.eye(3) + np.sin(ang) * K + (1 - np.cos(ang)) * K @ K


def lerp_macro(sex, old, muscle, weight, race):
    """wagi plików macro: sex 0 kobieta..1 mężczyzna; old 0 młody, 1 stary, <0 dziecko; muscle, weight 0..1 (0,5 średnio)"""
    out = {}
    ages = {'child': -old, 'young': 1 + old} if old < 0 else {'young': 1 - old, 'old': old}
    tri = lambda x, a: {a[0]: max(0, 1 - 2 * x), a[1]: 1 - abs(2 * x - 1), a[2]: max(0, 2 * x - 1)}
    for sx, ws in (('female', 1 - sex), ('male', sex)):
        for ag, wa in ages.items():
            for r, wr in race.items():
                out[f'macrodetails/{r}-{sx}-{ag}'] = ws * wa * wr
            for m, wm in tri(muscle, ('minmuscle', 'averagemuscle', 'maxmuscle')).items():
                for w, ww in tri(weight, ('minweight', 'averageweight', 'maxweight')).items():
                    out[f'macrodetails/universal-{sx}-{ag}-{m}-{w}'] = ws * wa * wm * ww
    return {k: v for k, v in out.items() if v > 1e-4}


def chest_cap(P, ysh, k):
    """zastępuje szczyt piersi gładką czaszą dopasowaną do otoczenia (kwadryka z pierścienia wokół)"""
    P = P.copy()
    n = min(len(P), 13380)
    x, y, z = P[:n].T
    for s in (1, -1):
        m = (x * s > 0.018 * k) & (x * s < 0.075 * k) & (y < ysh - 0.055 * k) & (y > ysh - 0.150 * k)
        c = P[:n][m][np.argmax(z[m])]
        dx, dy = (x - c[0]) / k, (y - c[1]) / k
        r = np.hypot(dx, dy)
        near_ = (r < 0.026) & (np.abs(z - c[2]) < 0.040 * k)
        q = near_ & (r > 0.0115)
        f = lambda i: np.c_[np.ones(i.sum()), dx[i], dy[i], dx[i] ** 2, dy[i] ** 2, dx[i] * dy[i]]
        w = np.linalg.lstsq(f(q), z[q], rcond=None)[0]
        h = np.clip((0.0165 - r[near_]) / 0.0060, 0, 1); h = h * h * (3 - 2 * h)
        P[np.flatnonzero(near_), 2] += (f(near_) @ w - z[near_]) * h
    return P


class Body:
    """gotowe ciało w pozie spoczynkowej gry: ręce wzdłuż tułowia, stopy pod biodrami"""

    def __init__(self, sex=1, old=0.2, muscle=0.5, weight=0.5, race=None, detail=None, grip=0.0, height=None, pose=None):
        V = base()[0].copy()
        for k, w in lerp_macro(sex, old, muscle, weight, race or {'caucasian': 1}).items():
            V += w * target(k)
        for k, w in (detail or {}).items():
            for s in ('l-', 'r-') if k.split('/')[1].startswith('lr-') else ('',):
                V += w * target(k.replace('lr-', s))
        sk, bones, idx, W, sub = rig()
        J = lambda b, e='head': self.P[sk['joints'][sk['bones'][b][e]]].mean(0)
        self.P = V
        M = np.tile(np.eye(4), (len(bones), 1, 1))

        def turn(names, R, p, part=1.0):
            T = np.eye(4)
            if part < 1:
                ang = np.arccos(np.clip((np.trace(R) - 1) / 2, -1, 1)) * part
                ax = np.array([R[2, 1] - R[1, 2], R[0, 2] - R[2, 0], R[1, 0] - R[0, 1]])
                R = rot_axis(ax, ang) if np.linalg.norm(ax) > 1e-9 else np.eye(3)
            T[:3, :3] = R
            T[:3, 3] = p - R @ p
            for i in names:
                M[i] = T @ M[i]

        def pt(b, e='head'):  # bieżące położenie stawu
            q = J(b, e)
            m = M[idx[b]]
            return m[:3, :3] @ q + m[:3, 3]
        for s, sg in (('.L', 1), ('.R', -1)):
            # bark: część obrotu przejmuje obojczyk, żeby pacha się nie zapadła
            arm = sub['upperarm01' + s]
            goal = np.array([sg * np.sin(np.radians(6.5 if sex > 0.5 else 9.0)), -1, 0.01])
            R = rot_between(pt('lowerarm01' + s) - pt('upperarm01' + s), goal)
            turn(sub['shoulder01' + s], R, pt('shoulder01' + s), 0.16)
            R = rot_between(pt('lowerarm01' + s) - pt('upperarm01' + s), goal)
            half = [idx['upperarm01' + s]]
            turn(half, R, pt('upperarm01' + s), 0.86)
            turn([i for i in arm if i not in half], R, pt('upperarm01' + s))
            R = rot_between(pt('wrist' + s) - pt('lowerarm01' + s), np.array([sg * np.sin(np.radians(2 if sex > 0.5 else 3)), -1, 0.18]))
            turn(sub['lowerarm01' + s], R, pt('lowerarm01' + s))
            # dłoń w przedłużeniu przedramienia, kciuk do przodu
            hd = lambda: pt('finger3-1' + s) - pt('wrist' + s)
            turn(sub['wrist' + s], rot_between(hd(), np.array([-sg * 0.02, -1, 0.16])), pt('wrist' + s))
            ax = hd() / np.linalg.norm(hd())
            across = pt('finger2-1' + s) - pt('finger5-1' + s)
            across -= ax * (across @ ax)
            want = np.array([-sg * 0.25, 0, 1.0])
            want -= ax * (want @ ax)
            tw = rot_between(across, want)
            turn([idx['lowerarm02' + s]], tw, pt('wrist' + s), 0.5)
            turn(sub['wrist' + s], tw, pt('wrist' + s))
            # palce: lekko zgięte albo zaciśnięte na rękojeści
            ax = hd() / np.linalg.norm(hd())
            across = pt('finger2-1' + s) - pt('finger5-1' + s)
            fl = -across / np.linalg.norm(across) * sg
            relax = {1: (4, 14, 14), 2: (12, 22, 13), 3: (16, 27, 16), 4: (20, 31, 18), 5: (24, 34, 20)}
            hold = {1: (22, 25, 30), 2: (62, 78, 45), 3: (70, 82, 50), 4: (74, 84, 52), 5: (78, 84, 52)}
            if grip < 1:  # rozluźniona dłoń: palce obok siebie, a nie w wachlarz
                d3 = pt('finger3-1' + s, 'tail') - pt('finger3-1' + s); d3 /= np.linalg.norm(d3)
                b = 'finger1-1' + s  # kciuk przy dłoni
                d = pt(b, 'tail') - pt(b); d /= np.linalg.norm(d)
                turn(sub[b], rot_between(d, d * 0.5 + ax * 0.5), pt(b))
                for f in (2, 4, 5):
                    b = f'finger{f}-1{s}'
                    d = pt(b, 'tail') - pt(b); d /= np.linalg.norm(d)
                    turn(sub[b], rot_between(d, d * 0.35 + d3 * 0.65), pt(b))
            for f in range(1, 6):
                if pose:  # chwyt podany wprost: kierunki paliczków w bazie (oś dłoni, wnętrze, w poprzek)
                    ac = across / np.linalg.norm(across)
                    pn = np.cross(fl, ax); pn /= np.linalg.norm(pn)
                    for k, g in enumerate(pose[f]):
                        b = f'finger{f}-{k + 1}{s}'
                        turn(sub[b], rot_between(pt(b, 'tail') - pt(b), g[0] * ax + g[1] * pn + g[2] * ac), pt(b))
                    continue
                if grip > 1:  # pięść: paliczki ustawione wprost, kciuk w poprzek zgiętych palców
                    ac = across / np.linalg.norm(across)
                    pn = np.cross(fl, ax); pn /= np.linalg.norm(pn)
                    G = (0.70 * ax + 0.72 * pn, 0.62 * ax + 0.36 * pn - 0.55 * ac, 0.10 * ax - 1.0 * ac) if f == 1 else (0.16 * ax + pn, 0.22 * pn - ax, -0.45 * ax - 0.75 * pn)
                    for k, g in enumerate(G):
                        b = f'finger{f}-{k + 1}{s}'
                        turn(sub[b], rot_between(pt(b, 'tail') - pt(b), g), pt(b))
                    continue
                if grip > 0.99 and f == 1:  # chwyt broni: kciuk leży wzdłuż szkieletu, po wewnętrznej stronie dłoni
                    ac = across / np.linalg.norm(across)
                    pn = np.cross(fl, ax); pn /= np.linalg.norm(pn)
                    for k, g in enumerate((0.78 * ax + 0.60 * pn + 0.10 * ac, 1.0 * ax + 0.16 * pn - 0.10 * ac, 1.0 * ax - 0.10 * pn - 0.16 * ac)):
                        b = f'finger1-{k + 1}{s}'
                        turn(sub[b], rot_between(pt(b, 'tail') - pt(b), g), pt(b))
                    continue
                for k in range(3):
                    a = np.radians(relax[f][k] * max(1 - grip, 0) + hold[f][k] * min(grip, 1))
                    b = f'finger{f}-{k + 1}{s}'
                    axis = fl if f > 1 else np.cross(pt(b, 'tail') - pt(b), fl) * (0.7 if s == '.R' else -0.7) + fl * 0.6 * np.linalg.norm(pt(b, 'tail') - pt(b))
                    turn(sub[b], rot_axis(axis, a if f > 1 else a), pt(b))
            # nogi: stopy pod biodrami, palce lekko na zewnątrz
            hip = pt('upperleg01' + s)
            R = rot_between(pt('foot' + s) - hip, np.array([sg * -0.012, -1, -0.012]))
            turn([idx['upperleg01' + s]], R, hip, 0.8)
            turn([i for i in sub['upperleg01' + s] if i != idx['upperleg01' + s]], R, hip)
            f = pt('toe2-1' + s) - pt('foot' + s)
            f0 = J('toe2-1' + s) - J('foot' + s)
            g = np.array([sg * 0.13 * np.hypot(f0[0], f0[2]), f0[1], np.hypot(f0[0], f0[2])])
            turn(sub['foot' + s], rot_between(f, g), pt('foot' + s))
        Vh = np.c_[V, np.ones(len(V))]
        # pomocnicze siatki (oczy, zęby, rzęsy) mają swoje wagi; jeśli nie, idą za głową
        w = W.copy()
        w[w.sum(1) == 0, idx['head']] = 1
        P = np.einsum('vb,bij,vj->vi', w, M[:, :3, :], Vh, optimize=True)
        self.jt = {b: M[idx[b]][:3, :3] @ J(b) + M[idx[b]][:3, 3] for b in bones}
        self.jt.update({b + '>': M[idx[b]][:3, :3] @ J(b, 'tail') + M[idx[b]][:3, 3] for b in bones})
        nb = 13380
        off = np.array([0, -P[:nb, 1].min(), -(self.jt['upperleg01.L'][2] + self.jt['upperleg01.R'][2]) / 2])
        sc = S if height is None else height / (P[:nb, 1].max() + off[1])
        self.sc = sc
        self.P = (P + off) * sc
        self.jt = {k: (v + off) * sc for k, v in self.jt.items()}
        if sex < 0.5:
            self.P = chest_cap(self.P, (self.jt['upperarm01.L'][1] + self.jt['upperarm01.R'][1]) / 2, 1.0)
        self.R163 = M[:, :3, :3]
        gb = np.array([game_bone(b) for b in bones])
        G = np.zeros((len(P), 24))
        for i, b in enumerate(gb):
            G[:, b] += w[:, i]
        self.G = G  # pełne wagi 24 kości
        self.S = np.zeros((nb, NS))  # to samo z osobnym obojczykiem
        for i, b in enumerate(bones):
            self.S[:, (CLAV_L if b[-1] == 'L' else CLAV_R) if b.startswith(('clavicle', 'shoulder')) else gb[i]] += w[:nb, i]
        j = self.jt
        piv = np.zeros((24, 3))
        mid = lambda a: (j[a + '.L'] + j[a + '.R']) / 2
        piv[PELVIS] = [0, mid('upperleg01')[1] + 0.01, 0]
        piv[SPINE], piv[CHEST], piv[NECK], piv[HEAD] = j['spine04'], j['spine01'], j['neck01'], j['head']
        for s, a in (('.L', 0), ('.R', 1)):
            piv[(ARM_L, ARM_R)[a]] = j['upperarm01' + s]
            piv[(FORE_L, FORE_R)[a]] = j['lowerarm01' + s]
            piv[(HAND_L, HAND_R)[a]] = j['wrist' + s]
            piv[(LEG_L, LEG_R)[a]] = piv[(SKIRT_L, SKIRT_R)[a]] = j['upperleg01' + s]
            piv[(SHIN_L, SHIN_R)[a]] = j['lowerleg01' + s]
            piv[(FOOT_L, FOOT_R)[a]] = j['foot' + s]
        piv[GUN] = piv[HAND_R]
        piv[JAW] = j['jaw']
        piv[LID] = [0, mid('eye')[1], mid('eye')[2]]
        piv[HAIR] = j['head'] + np.array([0, 0.055, -0.03])
        self.piv = piv
        self._bark()

    def _bark(self, it=20):
        """Skóra barku i pachy: wagi klatki, obojczyka i ramienia rozchodzą się po powierzchni ciała, więc przy uniesionej ręce rozciąga się cały bark po trochu,
        a nie jeden pasek pod pachą. Szyja zostaje bez zmian (ten sam pierścień ma głowa)"""
        from scipy.sparse import coo_matrix
        F, g = base()[2], base()[4]; F = F[g == 'body']; F = np.r_[F[:, [0, 1, 2]], F[:, [0, 2, 3]]]; P, n = self.P[:13380], 13380
        E = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]); w = 1 / np.maximum(np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1), 1e-3)
        A = coo_matrix((np.r_[w, w], (np.r_[E[:, 0], E[:, 1]], np.r_[E[:, 1], E[:, 0]])), shape=(n, n)).tocsr(); d = np.maximum(np.asarray(A.sum(1)).ravel(), 1e-9)
        st = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); k = self.piv[ARM_L][0] / 0.0953; lam = np.zeros(n)
        for a in (ARM_L, ARM_R):
            lam = np.maximum(lam, st(0.135 * k, 0.085 * k, np.linalg.norm((P - self.piv[a] + [0, 0.030 * k, 0]) / [1, 1.15, 1], axis=1)))
        ny = self.piv[NECK][1]; szyja = st(ny - 0.042, ny - 0.020, P[:, 1]) * st(0.075, 0.060, np.abs(P[:, 0])); lam *= (d > 1e-6) * (1 - szyja)
        S = self.S
        for _ in range(it):
            S = S + (0.6 * lam)[:, None] * (A @ S / d[:, None] - S)
        S = S / np.maximum(S.sum(1, keepdims=True), 1e-9); S0 = np.zeros_like(S); S0[:, :24] = self.G[:n]
        self.S = S * (1 - szyja)[:, None] + S0 * szyja[:, None]; self.dS = self.S - S0
        m = (np.abs(P[:, 1] - self.piv[ARM_L][1]) < 0.24 * k) & (d > 1e-6); from scipy.spatial import cKDTree
        self.bt = np.flatnonzero(m), cKDTree(P[m])

    def bark(self, P, G):
        """wagi 24 kości punktów ubrania -> 28 kolumn: dochodzi do nich to, co na tym samym miejscu zmienia się w skórze pod spodem"""
        O = np.zeros((len(P), NS)); O[:, :G.shape[1]] = G; i0, t = self.bt; d, j = t.query(P, k=24, distance_upper_bound=0.12); r = np.flatnonzero(np.isfinite(d[:, 0]))
        if not len(r):
            return O
        d, j = d[r], np.minimum(j[r], len(i0) - 1); j = i0[j]
        w = np.where(np.isfinite(d), 1 / (np.minimum(d, 1) + 0.004) ** 2, 0) * (np.exp(-((self.G[j] - G[r][:, None, :24]) ** 2).sum(2) / 0.10) + 1e-6)  # sąsiad z drugiej strony pachy nie miesza się do rękawa
        O[r] += (self.dS[j] * (w / w.sum(1, keepdims=True))[..., None]).sum(1); O = np.maximum(O, 0)
        return O / np.maximum(O.sum(1, keepdims=True), 1e-9)

    def top4(self, idx):
        return top4(self.S[idx])

    def top2(self, idx=None):
        G = self.G if idx is None else self.G[idx]
        o = np.argsort(-G, 1)[:, :3]
        a, b, c = np.take_along_axis(G, o, 1).T
        a, b = a - c * 0.999, b - c  # bez trzeciej wagi nie ma skoku tam, gdzie zmienia się para kości
        w2 = np.where(a + b > 0, b / np.maximum(a + b, 1e-9), 0)
        return o[:, 0], o[:, 1], w2
