"""Głowy: twarze obsady z kształtów MakeHuman (CC0), oczy, zęby, brwi, fryzury, zarost, kapelusze i drobiazgi."""
import functools
import zlib

import fast_simplification
import numpy as np
import trimesh
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

from body import HAIR, HAND_R, HEAD, JAW, LID, NECK, Body, base
from tailor import (BLACK, EYE, F_EYE, F_FACE, F_FINE, F_HAIR, F_LEATHER, F_MAIN, F_METAL, F_PLAIN, F_SKIN, HR, METAL, SHOES, SK, TAU,
                    TEETH, WHITE, Out, gauss, grid_faces, grid_normals, smooth, top2, vnormals)

HATC, BANDC, EMBER, WOODB, RED = 13, 14, 15, 16, 17


def tris(q):
    t = np.r_[q[:, :3], q[:, [0, 2, 3]]]
    return t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]


def decimate(P, F, n):
    """uproszczenie do ok. n trójkątów na TYCH SAMYCH wierzchołkach (poziomy szczegółu dzielą jeden bufor)"""
    if len(F) <= n:
        return F
    p, f = fast_simplification.simplify(P.astype(np.float32), F.astype(np.int32), target_reduction=1 - n / len(F), agg=5)
    i = cKDTree(P).query(p)[1][f]
    i = i[(i[:, 0] != i[:, 1]) & (i[:, 1] != i[:, 2]) & (i[:, 0] != i[:, 2])]
    return np.unique(i, axis=0)


@functools.lru_cache(None)
def canon():
    """wzorcowa głowa: z niej biorą się UV, maski włosów i zarostu oraz lista ścian wspólna dla wszystkich"""
    b = Body(sex=1, old=0.3, muscle=0.5, weight=0.5)
    v, vt, F, Fu, g = base()
    P = b.P
    ycut = b.piv[NECK][1] - 0.012
    hf = F[(g == 'body') & (P[F].min(1)[:, 1] > ycut) & (np.abs(P[F][..., 0]).max(1) < 0.078)]
    # tylko spójny kawałek z twarzą (bez skrawków barków)
    idx = np.unique(hf)
    ye = b.piv[LID][1]
    ear = np.zeros(len(P), bool)
    uvm = vt[Fu[g == 'body']].mean(1)
    fb = F[g == 'body']
    for cy in (0.625, 0.343):  # małżowiny: gęste okręgi na wyspie głowy
        ear[np.unique(fb[np.hypot(uvm[:, 0] - 0.845, uvm[:, 1] - cy) < 0.030])] = True
    return dict(b=b, P=P, F=hf, idx=idx, ycut=ycut, ye=ye, ear=ear, zc=float(P[idx][np.abs(P[idx][:, 0]) < 0.004][:, 2].mean()))


def head_uv(P):
    """walec z przewagą przodu: twarz dostaje ok. 70% szerokości tekstury"""
    c = canon()
    a = np.arctan2(P[:, 0], P[:, 2] - 0.012)
    k = np.abs(a) / np.pi
    u = 0.5 + 0.5 * np.sign(a) * (1 - (1 - k) ** 2.3)
    y0, y1 = c['ycut'] - 0.002, c['P'][c['idx']][:, 1].max() + 0.002
    g = np.linspace(0, 1, 257)  # w pionie: najgęściej od brody po brwi
    w = np.cumsum(1 + 1.2 * np.exp(-((g - 0.43) / 0.21) ** 2)); w = (w - w[0]) / (w[-1] - w[0])
    return np.c_[u, 1 - np.interp((P[:, 1] - y0) / (y1 - y0), g, w)]


@functools.lru_cache(None)
def eye_rim(n=241, half=0.0145):
    """odległość od brzegu powiek (ujemna w szparze oka), liczona rzutem od przodu na głowę wzorcową:
    rzęsy i brzegi powiek są malowane dokładnie tam, gdzie leżą na siatce"""
    c = canon()
    P = c['P']
    q = P[np.unique(base()[2][base()[4] == 'helper-l-eye'])]
    ec, er = (q.min(0) + q.max(0)) / 2, np.ptp(q[:, 0]) / 2
    g = np.linspace(-half, half, n)
    X, Y = np.meshgrid(g, g)
    o = np.c_[X.ravel() + ec[0], Y.ravel() + ec[1], np.ones(n * n)]
    loc, ray, _ = trimesh.Trimesh(P, tris(c['F']), process=False).ray.intersects_location(o, np.tile([0, 0, -1.0], (n * n, 1)), multiple_hits=False)
    z = np.full(n * n, -9.0); z[ray] = loc[:, 2]
    ball = ec[2] + np.sqrt(np.maximum((er * 0.985) ** 2 - X.ravel() ** 2 - Y.ravel() ** 2, 0))
    op = ((ball > z) & (np.hypot(X, Y).ravel() < er * 0.98)).reshape(n, n)
    st = g[1] - g[0]
    d = (distance_transform_edt(~op) - distance_transform_edt(op)) * st
    return ec, g, d, op


@functools.lru_cache(None)
def hair_region(kind):
    """odległość od brzegu owłosienia (dodatnia wewnątrz) na rozwinięciu głowy wzorcowej: linia włosów, bokobrody i obrys ucha"""
    c = canon()
    ye, R = c['ye'], 0.043
    low = {'men': [(0, .0390), (.30, .0395), (.46, .0385), (.56, .0325), (.61, .0190), (.65, .0050), (.70, -.0090), (.76, -.0140)],
           'peak': [(0, .0365), (.14, .0385), (.36, .0440), (.52, .0400), (.61, .0230), (.66, .0060), (.71, -.0090), (.76, -.0140)],
           'old': [(0, .0430), (.16, .0445), (.38, .0510), (.54, .0470), (.65, .0290), (.70, .0070), (.75, -.0090), (.79, -.0125)],
           'women': [(0, .0380), (.33, .0375), (.50, .0345), (.60, .0240), (.66, .0060), (.72, -.0120), (.78, -.0185)]}
    low['bald'] = [(0, .0700), (.70, .0700), (.74, -.0050), (.79, -.0105)]
    nape = [(1.44, -.0150), (1.50, -.0215), (1.75, -.0305), (2.10, -.0385), (2.50, -.0425), (3.1416, -.0435)]
    T = np.array(low[kind] + nape)
    h = 0.0005
    a = np.arange(0, np.pi + 0.3, h / R)
    y = np.arange(-0.095, 0.075, h)
    A, Y = np.meshgrid(a, y)
    m = Y > np.interp(np.minimum(A, 2 * np.pi - A), T[:, 0], T[:, 1])
    if kind == 'bald':
        m &= Y < 0.0185 + 0.013 * smooth(0.9, 2.2, A)
    K = c['P'][c['ear'] & (c['P'][:, 0] > 0)] if c['ear'].dtype == bool else c['P'][c['ear'] > 0]
    q = np.c_[np.arctan2(K[:, 0], K[:, 2] - 0.012) * R, K[:, 1] - ye]
    d, _ = cKDTree(q).query(np.c_[A.ravel() * R, Y.ravel()])
    m &= (d.reshape(A.shape) > 0.0021)
    D = gaussian_filter((distance_transform_edt(m) - distance_transform_edt(~m)) * h, 1.5)

    def f(P):
        aa = np.abs(np.arctan2(P[:, 0], P[:, 2] - 0.012))
        return map_coordinates(D, [(P[:, 1] - ye - y[0]) / h, aa * R / h], order=1, mode='nearest')
    return f


class Head:
    def __init__(self, cls_body, name, look):
        c = canon()
        self.c, self.name, self.look = c, name, look
        rng = np.random.default_rng(zlib.crc32(name.encode()))
        self.rng = rng
        det = {}
        mix = [('nose/nose-hump', 'incr', 'decr'), ('nose/nose-scale-horiz', 'incr', 'decr'), ('nose/nose-scale-vert', 'incr', 'decr'), ('nose/nose-volume', 'incr', 'decr'), ('nose/nose-point-width', 'incr', 'decr'), ('nose/nose-point', 'up', 'down'), ('nose/nose-width2', 'incr', 'decr'), ('nose/nose-scale-depth', 'incr', 'decr'),
               ('mouth/mouth-scale-horiz', 'incr', 'decr'), ('mouth/mouth-lowerlip-volume', 'incr', 'decr'), ('mouth/mouth-upperlip-volume', 'incr', 'decr'), ('mouth/mouth-angles', 'up', 'down'), ('mouth/mouth-trans', 'up', 'down'),
               ('chin/chin-width', 'incr', 'decr'), ('chin/chin-prominent', 'incr', 'decr'), ('chin/chin-height', 'incr', 'decr'), ('chin/chin-bones', 'incr', 'decr'), ('chin/chin-cleft', 'incr', 'decr'),
               ('cheek/lr-cheek-bones', 'incr', 'decr'), ('cheek/lr-cheek-volume', 'incr', 'decr'), ('cheek/lr-cheek-inner', 'incr', 'decr'), ('eyebrows/eyebrows-angle', 'up', 'down'), ('eyebrows/eyebrows-trans', 'up', 'down'), ('eyebrows/eyebrows-trans', 'forward', 'backward'),
               ('eyes/lr-eye-trans', 'in', 'out'), ('eyes/lr-eye-height2', 'incr', 'decr'), ('eyes/lr-eye-corner2', 'up', 'down'), ('eyes/lr-eye-bag', 'incr', 'decr'), ('forehead/forehead-scale-vert', 'incr', 'decr'), ('forehead/forehead-nubian', 'incr', 'decr'),
               ('ears/lr-ear-wing', 'incr', 'decr'), ('ears/lr-ear-scale', 'incr', 'decr'), ('head/head-scale-horiz', 'incr', 'decr'), ('head/head-scale-vert', 'incr', 'decr')]
        amp = look.get('amp', 0.42)
        for t, p, m in mix:
            x = float(np.clip(rng.normal(0, amp * 0.8), -0.9, 0.9)) * (0.45 if t.startswith(('ears', 'eyes', 'head', 'mouth')) else 1)
            det[t + '-' + (p if x > 0 else m)] = abs(x)
        shape = rng.choice(['oval', 'square', 'rectangular', 'triangular', 'round', 'invertedtriangular', 'diamond'])
        det['head/head-' + shape] = rng.uniform(0.15, 0.5)
        for q in ('eyes/lr-eye-height1', 'eyes/lr-eye-height2', 'eyes/lr-eye-height3'):  # powieki lekko opuszczone, bez wytrzeszczu
            det.pop(q + '-decr', None)
            det[q + '-incr'] = det.get(q + '-incr', 0) * 0.35 + (0.04 if look['sex'] > 0.5 else 0.14)
        det['mouth/mouth-angles-up'] = det.pop('mouth/mouth-angles-down', 0) * 0.2 + max(det.get('mouth/mouth-angles-up', 0), 0.24)  # spokojne, nie opadające kąciki
        x = det.pop('mouth/mouth-scale-horiz-incr', 0) - det.pop('mouth/mouth-scale-horiz-decr', 0) - 0.18  # węższe usta
        det['mouth/mouth-scale-horiz-' + ('incr' if x > 0 else 'decr')] = abs(x)
        for k, w in look.get('detail', {}).items():
            stem = k.rsplit('-', 1)[0]
            for q in [q for q in det if q.rsplit('-', 1)[0] == stem]:
                del det[q]
            det[k] = w
        self.b = Body(sex=look['sex'], old=look['old'], muscle=look.get('muscle', 0.5), weight=look['weight'], race=look.get('race'), detail=det, height=None)
        cb = cls_body
        d = cb.piv[NECK] - self.b.piv[NECK]
        d[0] = 0
        y = c['P'][:, 1]
        w = smooth(c['ycut'] + 0.004, c['ycut'] + 0.040, y)[:, None]
        k = look.get('headscale', 1.0)
        src = (self.b.P - self.b.piv[NECK]) * k + self.b.piv[NECK] + d
        self.P = cb.P * (1 - w) + src * w
        self.d = d
        T = tris(c['F'])
        self.N = np.zeros_like(self.P)
        fn = np.cross(self.P[T[:, 1]] - self.P[T[:, 0]], self.P[T[:, 2]] - self.P[T[:, 0]])
        for j in range(3):
            np.add.at(self.N, T[:, j], fn)
        self.N /= np.maximum(np.linalg.norm(self.N, axis=1, keepdims=True), 1e-12)
        self.o = Out()
        eye = np.unique(base()[2][base()[4] == 'helper-l-eye'])
        q = self.P[eye]
        self.eye = (q.min(0) + q.max(0)) / 2
        self.er = float(q[:, 0].max() - q[:, 0].min()) / 2
        piv = cb.piv.copy()
        piv[HEAD] = self.b.piv[HEAD] + d
        piv[JAW] = self.b.piv[JAW] + d
        piv[LID] = [0, self.eye[1], self.eye[2]]
        piv[HAIR] = [0, self.eye[1] + 0.02, piv[HEAD][2] - 0.02]
        self.piv = piv
        self.top = self.P[c['idx']][:, 1].max()

    # ---- części wspólne
    def eyes(self, iris):
        """gałki oczne z wypukłą rogówką; UV = rzut od przodu w ćwiartce atlasu tęczówek"""
        nv, nu = 9, 17
        ph = np.linspace(0, 1.35, nv)[:, None]
        th = np.linspace(0, TAU, nu)[None, :]
        r = self.er * 0.985
        x, y, z = np.sin(ph) * np.cos(th), np.sin(ph) * np.sin(th), np.cos(ph) * np.ones_like(th)
        bulge = 1 + 0.045 * np.exp(-(ph / 0.42) ** 4)
        ox, oy = (iris % 2) * 0.5, (iris // 2) * 0.5
        for s in (1, -1):
            c = self.eye * [s, 1, 1]
            yaw = -0.035 * s  # osie oczu zbiegają się lekko
            X = x * np.cos(yaw) + z * np.sin(yaw)
            Z = -x * np.sin(yaw) + z * np.cos(yaw)
            P = np.stack([c[0] + r * bulge * X, c[1] + r * bulge * y, c[2] + r * bulge * Z], 2)
            uv = np.stack([ox + 0.25 + x * 0.235, oy + 0.25 - y * 0.235], 2)
            F = [grid_faces(nv, nu, *l) for l in ((1, 1), (2, 2), (4, 4))]
            N = np.stack([X, y * np.ones_like(X), Z], 2).reshape(-1, 3)
            n = P.reshape(-1, 3)
            a, b, d_ = n[F[0][:, 0]], n[F[0][:, 1]], n[F[0][:, 2]]
            if (np.cross(b - a, d_ - a) * N[F[0][:, 0]]).sum() < 0:
                F = [f[:, ::-1] for f in F]
            sh = 1 - 0.45 * smooth(0.55, 1.0, y).ravel() - 0.25 * smooth(0.7, 1.0, np.abs(x)).ravel()  # cień górnej powieki
            self.o.add(n, uv.reshape(-1, 2), EYE, F_EYE, one(len(n), HEAD), F, sh, N)

    def teeth(self):
        F, g = base()[2], base()[4]
        for grp, b, sh in (('helper-upper-teeth', HEAD, 0.42), ('helper-lower-teeth', JAW, 0.34), ('helper-tongue', JAW, 0.3)):
            f = F[g == grp]
            i, inv = np.unique(f, return_inverse=True)
            T = tris(inv.reshape(-1, 4))
            self.o.add(self.P[i], self.P[i][:, :2] * 4, TEETH if grp != 'helper-tongue' else RED, F_PLAIN, one(len(i), b), [T, None, None], sh, vnormals(self.P[i], T))

    def shell(self, field, uvf, slot=HR, fab=F_HAIR, sub=1, lods=(None, 700, 160), bone=None, sh=None, disp=None, ed=None, plain=False):
        """powłoka nad skórą: field(K) = grubość w punktach głowy wzorcowej (ujemna chowa brzeg pod skórą)"""
        c = self.c
        F = c['F']
        K, P, N = c['P'], self.P, self.N
        ear = c['ear'].astype(float)
        idx = np.unique(F)
        k, p, n, e = K[idx], P[idx], N[idx], ear[idx]
        f = np.searchsorted(idx, F)
        for _ in range(sub):
            f, m = subdivide(f, len(k))
            k, p, n, e = (np.concatenate([a, np.stack([a[j].mean(0) for j in m]) if a.ndim > 1 else np.array([a[j].mean() for j in m])]) if False else m @ a for a in (k, p, n, e))
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
        t = field(k)
        if not plain:
            t = np.where(e > 0.2, -0.004, t)
        keep = (t[f] > 0).any(1)
        f = f[keep]
        i, inv = np.unique(f, return_inverse=True)
        T = tris(inv.reshape(-1, 4))
        k, t = k[i], t[i]
        Q = p[i] + n[i] * t[:, None]
        if disp is not None:
            Q = disp(Q, k, n[i], t)
        if len(T) == 0:
            return
        F_ = [T] + [decimate(Q, T, x) if x else None for x in lods[1:]]
        self.o.add(Q, uvf(k), slot, fab, one(len(Q), HEAD) if bone is None else bone(k), F_, 1.0 if sh is None else sh(k, t), vnormals(Q, T), ed=ed and ed(k, t))

    # ---- fryzury
    def hair_men(self, kind='men', top=0.0075, side=0.0024, part=None, sweep=0.0, under_hat=False, quiff=0.003):
        ye = self.c['ye']
        rng = self.rng
        D = hair_region(kind)
        fr = rng.uniform(40, 120, 6); ph = rng.uniform(0, TAU, 6)
        uvf = self.strands(sweep)
        if under_hat:
            top, quiff = 0.0024, 0
        if kind == 'bald':
            top = side

        def thick(K):
            up = smooth(ye + 0.006, ye + 0.044, K[:, 1])
            t = side + (top - side) * up + quiff * gauss(K[:, 0], 0.030) * gauss(K[:, 1] - ye - 0.046, 0.012) * smooth(0.03, 0.06, K[:, 2])
            u = uvf(K)[:, 0]
            t = t * (1 + 0.07 * sum(np.sin(u * a * 1.2 + b) for a, b in zip(fr, ph)) / 2.4)
            t = t * (1 - 0.45 * smooth(ye - 0.012, ye - 0.040, K[:, 1]))  # przystrzyżony kark
            if part is not None and not under_hat:
                t = t - 0.0042 * gauss(K[:, 0] - part, 0.0020) * smooth(ye + 0.034, ye + 0.042, K[:, 1]) * smooth(-0.045, -0.01, K[:, 2])
            return t
        self.hair_shell(D, thick, uvf, rise=0.55, fade=0.0060)

    def strands(self, sweep=0.0, scale=9.0):
        """UV wzdłuż pasm: bieguny przy uszach, więc włosy biegną od czoła do karku; sweep obraca czesanie na bok"""
        ye = self.c['ye']
        o = np.array([0, ye + 0.004, 0.0])

        def f(K):
            d = K - o
            d = d / np.linalg.norm(d, axis=1, keepdims=True)
            c, s = np.cos(sweep), np.sin(sweep)
            x, z = d[:, 0] * c - d[:, 2] * s, d[:, 0] * s + d[:, 2] * c
            lat = np.arcsin(np.clip(x, -1, 1))
            lon = np.arctan2(d[:, 1], z)
            return np.c_[lat * 0.060 * scale, lon * 0.060 * scale * 0.35]
        return f

    def hair_shell(self, D, thick, uvf, rise=0.5, fade=0.006, outer=0.0011):
        """czapa włosów: dolna warstwa pełna, wierzchnia z samych pasm; brzeg rozchodzi się na pojedyncze kosmyki"""
        q = {}

        def field(K):
            d = D(K)
            q['d'] = d
            return np.where(d > -0.0022, np.minimum(thick(K), 0.0005 + rise * np.maximum(d, 0)), -0.004)
        self.shell(field, uvf, sub=1, lods=(None, 900, 170), sh=lambda K, t: 0.66 + 0.34 * smooth(0.0, 0.004, t), ed=lambda K, t: 1 - D(K) / fade, plain=True)
        self.shell(lambda K: np.where(D(K) > 0.0008, field(K) + outer, -0.004), lambda K: uvf(K) * [1.13, 1.0] + [0.37, 0.21], sub=1, lods=(None, None, None), sh=lambda K, t: 0.98 + 0 * t,
                   ed=lambda K, t: np.maximum(0.52, 1.10 - D(K) / (fade * 1.3)), plain=True)

    def hair_women(self, style='bob', hem=None, under_hat=False, waves=True):
        ye = self.c['ye']
        D = hair_region('women')
        uvf = self.strands(0.55 if style != 'bun' else 0.0)
        wv = (lambda y, a: np.sin(y * 330 + 1.9 * np.sin(a * 1.0 + 0.6) + 0.7 * np.sin(a * 3) + 0.5 * np.sin(a * 7 + 1))) if waves else (lambda y, a: 0 * y)
        top = 0.0035 if under_hat else 0.0095
        side = 0.0060 if style != 'bun' else 0.0055

        def thick(K):
            d = D(K)
            a = np.arctan2(K[:, 0], K[:, 2])
            t = side + (top - side) * smooth(ye + 0.01, ye + 0.045, K[:, 1])
            t = t + (0.0013 if not under_hat else 0.0005) * wv(K[:, 1] - ye, a) * smooth(0.0, 0.012, d)
            if not under_hat:
                t = t - 0.0045 * gauss(K[:, 0] - 0.017, 0.0020) * smooth(ye + 0.034, ye + 0.042, K[:, 1]) * smooth(-0.04, -0.005, K[:, 2])
            return t
        self.hair_shell(D, thick, uvf, rise=0.65)
        ex, ez, ey = self.earpos()
        if style == 'bun':  # kok nisko na karku
            c = np.array([0, ey - 0.012, self.back(ey - 0.012) - 0.010])
            th, v = np.linspace(0, TAU, 25)[None, :], np.linspace(-np.pi / 2, np.pi / 2, 13)[:, None]
            for g, e in ((1.0, 0.0), (1.05, 0.55)):
                r = g * (1 + 0.04 * np.sin(6 * th + 5 * v))
                P = np.stack([c[0] + 0.027 * r * np.cos(v) * np.sin(th), c[1] + 0.024 * r * np.sin(v) * np.ones_like(th), c[2] + 0.021 * r * np.cos(v) * np.cos(th)], 2)
                self.sheet(P, HR, F_HAIR, uv=np.stack([v * np.ones_like(th) * 0.42 + th * 0.10 + e, th * np.ones_like(v) * 0.12], 2), ed=e, lod=((1, 1), (2, 2), (4, 4)) if not e else ((1, 1), None, None))
            return
        # boki i tył: opływowa kurtyna z falami, zawinięta pod żuchwę
        ye = self.eye[1]
        hem = hem or {'bob': -0.052, 'long': -0.071, 'short': -0.034}[style]
        nv, nu = 26, 45
        v = np.linspace(0, 1, nv)
        ys = ye + 0.034 + (hem - 0.034) * v
        a0 = np.interp(ys - ye, [-0.085, -0.045, -0.02, 0.0, 0.034], [1.42, 1.26, 1.14, 1.10, 1.02])
        t = np.linspace(-1, 1, nu)
        A = np.pi + (np.pi - a0)[:, None] * t[None, :]
        cz = ez - 0.004
        rx = ex + 0.0035 + 0.0085 * np.sin(np.clip(v * 1.15, 0, 1) * np.pi) - (0.016 if style != 'long' else 0.005) * smooth(0.80, 1.0, v) - 0.016 * (1 - smooth(0, 0.34, v))
        rzb = (cz - self.back(ye - 0.005)) + 0.004 + 0.006 * np.sin(v * np.pi) - 0.022 * smooth(0.35, 1.0, v) * (1 if style != 'long' else 0.4) - 0.016 * (1 - smooth(0, 0.34, v))
        w = wv(ys[:, None] - ye, np.arctan2(np.sin(A), np.cos(A))) * smooth(0, 0.2, v)[:, None]
        low = smooth(0.25, 1.0, v)
        n = nv * nu
        G = np.zeros((n, 24)); G[:, HAIR] = np.repeat(low * 0.85, nu); G[:, HEAD] = 1 - G[:, HAIR]
        vv, tt = np.repeat(v[:, None], nu, 1), np.repeat(np.abs(t)[None], nv, 0)
        lock = 0.10 * np.sin(A * 23 + 1.3) + 0.08 * np.sin(A * 41)  # kosmyki różnej długości
        ed = np.maximum(smooth(0.80, 1.02, vv + lock * 0.35) * 1.25, (tt - 0.90) / 0.10 * 1.0)
        for g, o in ((1.0, 0.0), (1.022, 0.5)):
            k = (1 + 0.019 * w) * g
            edge = 1 - 0.20 * np.abs(t[None, :]) ** 9
            X = np.sin(A) * rx[:, None] * k * edge
            Z = cz + np.where(np.cos(A) < 0, np.cos(A) * rzb[:, None], np.cos(A) * 0.052) * k
            P = np.stack([X, np.repeat(ys[:, None], nu, 1) + 0.004 * np.abs(np.sin(A * 4 + 1)) * smooth(0.85, 1, v)[:, None], Z], 2)
            uv = np.stack([A * 0.060 * 9 * 0.9 + o, np.repeat(ys[:, None], nu, 1) * 3.2 + o], 2)
            self.sheet(P, HR, F_HAIR, uv=uv, W=top2(G), closed=False, twosided=not o, sh=np.repeat((0.96 if o else 0.74) + 0.22 * np.cos((v - 0.4) * 1.6), nu), ed=(np.maximum(ed, 0.54) if o else ed).ravel(), lod=((1, 1), None, None) if o else ((1, 1), (2, 2), (4, 4)))

    def earpos(self):
        e = self.P[self.c['ear']]
        return float(np.abs(e[:, 0]).max()), float(e[:, 2].mean()), float(e[:, 1].mean())

    def back(self, y):
        q = self.P[self.c['idx']]
        q = q[(np.abs(q[:, 1] - y) < 0.009) & (np.abs(q[:, 0]) < 0.02)]
        return float(q[:, 2].min())

    def front(self, x, y, r=0.004):
        q = self.P[self.c['idx']]
        m = (np.abs(q[:, 0] - x) < r) & (np.abs(q[:, 1] - y) < r)
        while not m.any():
            r *= 1.5
            m = (np.abs(q[:, 0] - x) < r) & (np.abs(q[:, 1] - y) < r)
        return float(q[m][:, 2].max())

    def lipline(self):
        """wysokość szpary ust i ich połowa szerokości na głowie wzorcowej"""
        ye = self.c['ye']
        return ye - 0.0372, 0.0150

    def mustache(self, style='chevron'):
        ym, _ = self.lipline()
        y0 = ym + 0.0052
        S = {'chevron': (0.0170, 0.0043, 0.0030, 0.0020), 'pencil': (0.0150, 0.0015, 0.0012, 0.0008), 'walrus': (0.0200, 0.0056, 0.0056, 0.0030), 'handle': (0.0230, 0.0036, 0.0014, 0.0024)}[style]

        def field(K):
            x = np.abs(K[:, 0])
            c = y0 - (S[2] + 0.002) * (x / S[0]) ** 2 + (0.0045 * smooth(0.013, 0.024, x) if style == 'handle' else 0) + (0.0012 if style == 'pencil' else 0)
            w = S[1] * np.sqrt(np.clip(1 - (x / S[0]) ** 3, 0.0, 1))
            q = (w - np.abs(K[:, 1] - c)) / S[1]
            q = np.where(x < 0.0010, q - 0.35, q)
            t = ramp(S[3], q * S[1], 0.95)
            return np.where((K[:, 2] > 0.04) & (x < S[0] + 0.004), t, -0.004)
        uvf = lambda K: np.c_[np.abs(K[:, 0]) * 5.0 + (K[:, 1] - y0) * 1.5, (K[:, 1] - y0) * 3.0 + np.abs(K[:, 0])]

        def bone(K):  # wąsy należą do górnej wargi
            return one(len(K), HEAD)
        self.shell(field, uvf, sub=1, lods=(None, 90, None), bone=bone, ed=lambda K, t: np.maximum(0.60 - t / (S[3] * 0.62), 0.38 if style == 'pencil' else -0.5))

    def beard(self, long=0.008):
        ye = self.c['ye']
        ym, hw = self.lipline()

        def field(K):
            x = np.abs(K[:, 0])
            a = np.abs(np.arctan2(K[:, 0], K[:, 2] - 0.012))
            top = np.interp(a, [0, 0.25, 0.42, 0.75, 1.05, 1.25], [ym - ye - 0.0085, ym - ye - 0.004, ym - ye + 0.004, -0.030, -0.014, -0.002]) + ye
            bot = np.interp(a, [0, 0.5, 1.0, 1.3], [-0.0700, -0.0680, -0.0560, -0.030]) + ye
            q = np.minimum(np.minimum(top - K[:, 1], K[:, 1] - bot), (1.27 - a) * 0.06)
            t = ramp(0.0026 + long * gauss(a, 0.75) * smooth(ye - 0.035, ye - 0.058, K[:, 1]), q, 0.60)
            return np.where(x < 0.08, t, -0.01)
        uvf = lambda K: np.c_[np.arctan2(K[:, 0], K[:, 2]) * 0.45, (K[:, 1] - ye) * 2.5]

        def bone(K):
            G = np.zeros((len(K), 24))
            j = self.c['b'].G[:, JAW]
            i = cKDTree(self.c['P'][:13380]).query(K)[1]
            G[:, JAW] = j[i]; G[:, HEAD] = 1 - j[i]
            return top2(G)
        self.shell(field, uvf, sub=0, lods=(None, 260, 60), bone=bone, sh=lambda K, t: 0.75 + 0.25 * smooth(0, 0.004, t), ed=lambda K, t: 1 - t / 0.0032,
                   disp=lambda Q, k, n, t: Q + np.c_[0 * t, -0.35 * np.clip(t, 0, 1), 0 * t])

    # ---- siatki pomocnicze
    def sheet(self, P, slot, fab, uv=None, W=None, closed=True, twosided=False, sh=1.0, up=None, lod=((1, 1), (2, 2), (4, 4)), bone=HEAD, ed=None):
        nv, nu = P.shape[:2]
        N = grid_normals(P, closed)
        c = P[:, :-1].mean((0, 1))
        ref = (N * (P - c)).sum() if up is None else (N[up[0]] * [0, up[1], 0]).sum()
        flip = ref < 0
        if flip:
            N = -N
        s = np.cumsum(np.c_[np.zeros(nv), np.linalg.norm(np.diff(P, axis=1), axis=2)], 1)
        t = np.cumsum(np.r_[np.zeros((1, nu)), np.linalg.norm(np.diff(P, axis=0), axis=2)], 0)
        U = np.stack([s, t], 2) if uv is None else np.broadcast_to(uv, (nv, nu, 2))
        W = W or one(nv * nu, bone)
        F = [grid_faces(nv, nu, *l, flip) if l else None for l in lod]
        q, u = P.reshape(-1, 3), U.reshape(-1, 2)
        self.o.add(q, u, slot, fab, W, F, sh, N.reshape(-1, 3), ed=ed)
        if twosided:
            self.o.add(q - N.reshape(-1, 3) * 0.0012, u, slot, fab, W, [f[:, ::-1] if f is not None else None for f in F], np.asarray(sh) * 0.6, -N.reshape(-1, 3), ed=ed)

    def beam(self, pts, r, slot, fab, n=6, bone=HEAD, lod=((1, 1), None, None), taper=None, sh=1.0):
        pts = np.asarray(pts, float)
        T = np.gradient(pts, axis=0)
        T /= np.linalg.norm(T, axis=1, keepdims=True)
        ref = np.array([0.0, 1, 0]) if np.abs(T[:, 1]).max() < 0.9 else np.array([1.0, 0, 0])
        A = np.cross(T, ref); A /= np.linalg.norm(A, axis=1, keepdims=True)
        B = np.cross(T, A)
        th = np.linspace(0, TAU, n + 1)
        rr = np.full(len(pts), r) if taper is None else r * np.asarray(taper)
        P = pts[:, None] + (np.cos(th)[None, :, None] * A[:, None] + np.sin(th)[None, :, None] * B[:, None]) * rr[:, None, None]
        N = P - pts[:, None]
        F = grid_faces(len(pts), n + 1, 1, 1)
        q = P.reshape(-1, 3)
        nn = N.reshape(-1, 3) / max(r, 1e-9)
        if (np.cross(q[F[:, 1]] - q[F[:, 0]], q[F[:, 2]] - q[F[:, 0]]) * nn[F].mean(1)).sum() < 0:
            fl = True
        else:
            fl = False
        self.o.add(q, q[:, :2] * 3, slot, fab, one(len(q), bone), [grid_faces(len(pts), n + 1, *l, fl) if l else None for l in lod], sh, nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9))

    def ball(self, c, r, slot, fab, n=10, bone=HEAD, lod=((1, 1), None, None), sh=1.0):
        r = np.broadcast_to(r, 3)
        th, v = np.linspace(0, TAU, n + 1)[None, :], np.linspace(-np.pi / 2, np.pi / 2, n // 2 + 1)[:, None]
        P = np.stack([c[0] + r[0] * np.cos(v) * np.sin(th), c[1] + r[1] * np.sin(v) * np.ones_like(th), c[2] + r[2] * np.cos(v) * np.cos(th)], 2)
        self.sheet(P, slot, fab, bone=bone, lod=lod, sh=sh)

    # ---- kapelusze
    def hatfit(self, y):
        """półosie i środek obrysu czaszki na wysokości y"""
        q = self.P[self.c['idx']][~self.c['ear'][self.c['idx']]]
        q = q[np.abs(q[:, 1] - y) < 0.006]
        return float(np.abs(q[:, 0]).max()), float(q[:, 2].max() - q[:, 2].min()) / 2, float(q[:, 2].max() + q[:, 2].min()) / 2

    def hat(self, kind, tilt=(0.0, 0.0), navy=False):
        ye = self.eye[1]
        yl = ye + 0.0325
        a, b, cz = self.hatfit(yl)
        a, b = a + 0.0046, b + 0.0046
        n0 = self.o.n
        th = np.linspace(0, TAU, 49)
        S, C = np.sin(th), np.cos(th)
        ring = lambda k, y, dx=0.0, dz=0.0: np.stack([S * (a * k + dx), np.broadcast_to(y, S.shape), cz + C * (b * k + dz)], 1)
        if kind == 'fedora':
            H = 0.060
            v = np.r_[np.linspace(0, 0.80, 9), 0.88, 0.94, 0.985, 1.0]
            rows = []
            for q in v:
                k = 1.0 - 0.10 * q - 0.0 * q
                y = yl + H * q
                rows.append(ring(k, y))
            last = rows[-1]
            for q in (0.93, 0.80, 0.60, 0.35, 0.02):  # denko
                r = last.copy(); r[:, 0] *= q; r[:, 2] = cz + (r[:, 2] - cz) * q
                r[:, 1] += 0.0045 * np.sqrt(max(0, 1 - q ** 2))
                rows.append(r)
            P = np.array(rows)
            x, z = P[..., 0], P[..., 2] - cz
            up = smooth(yl + 0.020, yl + H, P[..., 1])
            P[..., 1] -= 0.0190 * gauss(x, 0.017) * smooth(-0.075, -0.02, z) * up * (0.75 + 0.35 * smooth(-0.02, 0.05, z))  # wgniecenie wzdłuż
            P[..., 1] += 0.0060 * smooth(0.0, 0.06, z) * up
            pin = gauss(z - 0.043, 0.020) * smooth(yl + 0.024, yl + 0.054, P[..., 1])  # szczypnięcia z przodu
            P[..., 0] *= 1 - 0.24 * pin
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)), uv=np.stack([th * 0.07 * np.ones((len(P), 1)), P[..., 1] + 0 * th], 2))
            w = np.r_[-0.03, np.linspace(0, 1, 7), 1.02]
            Lb = 0.0335 + 0.0025 * np.abs(S)
            Y = lambda q: yl + 0.0005 + (0.0130 * np.abs(S) ** 2.2 - 0.0100 * np.clip(C, 0, 1) ** 1.5 + 0.0080 * np.clip(-C, 0, 1) ** 2) * np.clip(q, 0, 1) ** 1.5
            up_ = np.array([np.stack([S * (a + Lb * q), Y(q) + 0.0011 * (0 if q > 1 else 1), cz + C * (b + Lb * q)], 1) for q in w])
            dn = np.array([np.stack([S * (a + Lb * q), Y(q) - 0.0011 * (0 if q > 1 else 1), cz + C * (b + Lb * q)], 1) for q in w[::-1]])
            self.sheet(up_, HATC, F_MAIN, up=(4, 1), lod=((1, 1), (2, 2), (3, 6)))
            self.sheet(dn, HATC, F_MAIN, up=(4, -1), lod=((1, 1), (2, 2), (3, 6)), sh=0.62)
            bd = np.array([ring(1.0 - 0.10 * q / H, yl + q, 0.0016, 0.0016) for q in (0.0006, 0.0010, 0.0170, 0.0174)])
            bd[0] = ring(1.0, yl + 0.0006); bd[3] = ring(1 - 0.10 * 0.0174 / H, yl + 0.0174)
            self.sheet(bd, BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            xk = a + 0.0022  # kokardka z lewej
            for d in (1, -1):
                self.ball((xk, yl + 0.009, cz - 0.004 + d * 0.0075), (0.0026, 0.0070, 0.0078), BANDC, F_FINE, 8)
        elif kind == 'cap':
            if navy:
                R = [(1.0, 0), (1.015, 0.020), (1.23, 0.030), (1.25, 0.034), (1.16, 0.0385), (0.8, 0.0405), (0.02, 0.0415)]
                self.sheet(np.array([ring(k, yl - 0.002 + y) for k, y in R]), HATC, F_MAIN, lod=((1, 1), (1, 2), (2, 6)))
                self.visor(a, b, cz, yl - 0.001, 0.030, 0.0145, BLACK, F_LEATHER)
                self.sheet(np.array([ring(1.0, yl - 0.001 + y, 0.0012, 0.0012) for y in (0, 0.0035)]), METAL, F_METAL, lod=((1, 1), None, None))
                self.ball((0, yl + 0.013, cz + b + 0.0018), (0.0075, 0.0080, 0.0022), METAL, F_METAL, 10)
            else:  # kaszkiet z ośmiu klinów, miękko opadający na daszek
                v = np.linspace(0, 1, 14)
                rows = []
                for q in v:
                    ph = q * np.pi * 0.5
                    if q < 0.22:
                        e = q / 0.22
                        k, y = 1.0 + 0.17 * e ** 0.6, 0.0 + 0.012 * e
                    else:
                        e = (q - 0.22) / 0.78 * np.pi / 2
                        k, y = 1.17 * max(0.0, np.cos(e)) ** 0.72 + 0.004, 0.012 + 0.0290 * np.sin(e)
                    k = k * (1 + 0.022 * np.abs(np.cos(th * 4)) * min(1, q * 3))
                    r = np.stack([S * a * k, np.full_like(S, yl - 0.004 + y), cz + C * b * k], 1)
                    rows.append(r)
                    del ph
                P = np.array(rows)
                z = P[..., 2] - cz
                lift = smooth(yl, yl + 0.02, P[..., 1])
                P[..., 2] += 0.010 * lift * smooth(-0.04, 0.07, z)
                P[..., 1] -= (0.0085 * smooth(0.02, 0.085, z) + 0.004 * smooth(0.02, 0.08, np.abs(P[..., 0]))) * lift
                self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
                self.sheet(np.array([ring(1.0, yl - 0.0075 + y, 0.0008, 0.0008) for y in (0, 0.0085)]), HATC, F_MAIN, lod=((1, 1), (1, 2), None), sh=0.85)
                self.visor(a, b, cz, yl - 0.0035, 0.029, 0.0095, HATC, F_MAIN)
                self.ball((0, yl + 0.0368, cz + 0.006), (0.0048, 0.0026, 0.0048), HATC, F_MAIN, 8)
        elif kind == 'police':
            R = [(1.0, 0), (1.01, 0.017), (1.07, 0.021), (1.235, 0.033), (1.25, 0.0360), (1.21, 0.0385), (0.86, 0.0400), (0.02, 0.0410)]
            P = np.array([ring(k, yl - 0.002 + y) for k, y in R])
            P[2:, :, 1] += 0.010 * smooth(-0.05, 0.09, P[2:, :, 2] - cz)
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (1, 2), (2, 6)))
            self.visor(a, b, cz, yl - 0.001, 0.029, 0.0175, BLACK, F_LEATHER)
            self.sheet(np.array([ring(1.0, yl - 0.001 + y, 0.0014, 0.0014) for y in (0, 0.0045)]), BLACK, F_LEATHER, lod=((1, 1), None, None))
            z = cz + b
            star = []
            an = np.linspace(0, TAU, 17)
            rr = 0.0118 * (0.86 + 0.14 * np.cos(an * 8))
            for f, o in ((1.0, 0.0006), (0.9, 0.0030), (0.5, 0.0040), (0.0, 0.0048)):
                star.append(np.stack([np.sin(an) * rr * f, yl + 0.0180 + np.cos(an) * rr * 1.12 * f, z + o + 0.0045 + 0.004 * np.cos(an) * f], 1))
            self.sheet(np.array(star), METAL, F_METAL, lod=((1, 1), (1, 2), None))
        elif kind == 'toque':
            R = [(1.0, -0.002), (1.02, 0.044), (1.04, 0.0445)]
            self.sheet(np.array([ring(k, yl + y) for k, y in R]), HATC, F_FINE, lod=((1, 1), (1, 2), (2, 6)))
            rows = []
            for q in np.linspace(0, 1, 12):
                e = q * np.pi / 2
                k = 1.04 + 0.26 * np.sin(min(1, q * 2.4) * np.pi / 2) if q < 0.42 else 1.30 * max(0.0, np.cos((q - 0.42) / 0.58 * np.pi / 2)) ** 0.7 + 0.003
                kk = k * (1 + 0.030 * np.cos(th * 12) * np.sin(min(1, q * 1.6) * np.pi / 2))
                rows.append(np.stack([S * a * kk, np.full_like(S, yl + 0.0445 + 0.040 * np.sin(e) ** 0.9), cz + C * b * kk], 1))
            self.sheet(np.array(rows), HATC, F_FINE, lod=((1, 1), (2, 2), (4, 6)))
        elif kind == 'cloche':
            yl2 = ye + 0.010
            a2, b2, cz2 = self.hatfit(ye + 0.022)
            a2, b2, cz2 = a2 + 0.0095, b2 + 0.0085, cz2 - 0.001
            rows = []
            for q in np.linspace(0, 1, 13):
                e = q * np.pi / 2
                k = max(0.0, np.cos(max(0, e - 0.35) / (np.pi / 2 - 0.35) * np.pi / 2)) ** 0.55 + 0.003
                rows.append(np.stack([S * a2 * k, yl2 + 0.0035 * C + 0.0590 * np.sin(e) ** 1.05, cz2 + C * b2 * k], 1))
            self.sheet(np.array(rows), HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
            w = np.linspace(0, 1, 6)
            fl = 0.0125 + 0.0050 * np.clip(C, 0, 1)
            up_ = np.array([np.stack([S * (a2 + fl * q), yl2 + 0.0035 * C - 0.0105 * q - 0.002 * np.abs(S) * q, cz2 + C * (b2 + fl * q)], 1) for q in w])
            self.sheet(up_, HATC, F_MAIN, up=(3, 1), lod=((1, 1), (1, 2), (5, 6)))
            self.sheet(up_ - [0, 0.0012, 0], HATC, F_MAIN, up=(3, -1), lod=((1, 1), (1, 2), None), sh=0.6)
            bd = np.array([np.stack([S * (a2 + d), yl2 + 0.0035 * C + y, cz2 + C * (b2 + d)], 1) for y, d in ((0.0005, 0.0002), (0.0015, 0.0016), (0.0125, 0.0014), (0.0135, 0.0002))])
            self.sheet(bd, BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            for k in range(5):  # kwiat przy wstążce
                an = k * TAU / 5
                self.ball((a2 * 0.93 + 0.004, yl2 + 0.009 + 0.0068 * np.sin(an), cz2 + b2 * 0.38 + 0.0068 * np.cos(an)), (0.0038, 0.0050, 0.0050), BANDC, F_FINE, 6)
            self.ball((a2 * 0.93 + 0.0075, yl2 + 0.009, cz2 + b2 * 0.38), 0.0036, METAL, F_FINE, 6)
        elif kind in ('bowler', 'brim'):  # melonik; damski kapelusz z rondem
            H, wide = (0.050, 0.0185) if kind == 'bowler' else (0.040, 0.0330)
            rows = []
            for q in np.linspace(0, 1, 15):
                e = q * np.pi / 2
                rows.append(np.stack([S * a * (1.0 + 0.012 * np.sin(q * np.pi)) * (max(0.0, 1 - np.sin(e) ** 5.0) ** 0.42 + 0.004), np.full_like(S, yl + H * np.sin(e) ** 1.15), cz + C * b * (max(0.0, 1 - np.sin(e) ** 5.0) ** 0.42 + 0.004)], 1))
            P = np.array(rows)
            if kind == 'brim':
                P[..., 1] -= 0.0100 * gauss(P[..., 0], 0.016) * smooth(yl + 0.025, yl + 0.040, P[..., 1])
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
            w = np.r_[-0.03, np.linspace(0, 1, 7), 1.02]
            if kind == 'bowler':
                Y = lambda q: yl + 0.0005 + (0.0125 * np.abs(S) ** 2.0 - 0.0040 * np.abs(C) ** 1.5) * np.clip(q, 0, 1) ** 1.8
            else:
                Y = lambda q: yl + 0.0005 + (0.0060 * np.clip(-S, 0, 1) - 0.0130 * np.clip(S, 0, 1) - 0.0075 * np.clip(C, 0, 1) + 0.004 * np.clip(-C, 0, 1)) * np.clip(q, 0, 1) ** 1.3
            up_ = np.array([np.stack([S * (a + wide * q), Y(q) + 0.0011 * (0 if q > 1 else 1), cz + C * (b + wide * q)], 1) for q in w])
            dn = np.array([np.stack([S * (a + wide * q), Y(q) - 0.0011 * (0 if q > 1 else 1), cz + C * (b + wide * q)], 1) for q in w[::-1]])
            self.sheet(up_, HATC, F_MAIN, up=(4, 1), lod=((1, 1), (2, 2), (3, 6)))
            self.sheet(dn, HATC, F_MAIN, up=(4, -1), lod=((1, 1), (2, 2), (3, 6)), sh=0.62)
            self.sheet(np.array([ring(1.004, yl + y, d, d) for y, d in ((0.0006, 0.0002), (0.0012, 0.0016), (0.0130, 0.0016), (0.0138, 0.0002))]), BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            if kind == 'brim':
                for d in (1, -1):
                    self.ball((a * 0.86, yl + 0.010, cz + b * 0.52 + d * 0.0095), (0.0040, 0.0085, 0.0098), BANDC, F_FINE, 8)
        elif kind == 'boater':  # słomkowy kanotier
            self.sheet(np.array([ring(k, yl + y) for k, y in ((1.0, 0), (1.0, 0.0285), (0.985, 0.0305), (0.5, 0.0310), (0.02, 0.0312))]), HATC, F_FINE, lod=((1, 1), (1, 2), (2, 6)))
            w = np.r_[-0.03, np.linspace(0, 1, 5), 1.01]
            up_ = np.array([np.stack([S * (a + 0.0270 * q), np.full_like(S, yl + 0.0020), cz + C * (b + 0.0270 * q)], 1) for q in w])
            up_[-1, :, 1] -= 0.0016
            self.sheet(up_, HATC, F_FINE, up=(3, 1), lod=((1, 1), (2, 2), (3, 6)))
            dn = up_[::-1].copy(); dn[1:, :, 1] = yl + 0.0002
            self.sheet(dn, HATC, F_FINE, up=(3, -1), lod=((1, 1), (2, 2), (3, 6)), sh=0.62)
            self.sheet(np.array([ring(1.0, yl + y, d, d) for y, d in ((0.0024, 0.0002), (0.0030, 0.0014), (0.0170, 0.0014), (0.0176, 0.0002))]), BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
        elif kind == 'beret':
            rows = []
            for q in np.linspace(0, 1, 13):
                k, y = (1.0 + 0.26 * (q / 0.3) ** 0.7, 0.010 * q / 0.3) if q < 0.3 else (1.26 * max(0.0, np.cos((q - 0.3) / 0.7 * np.pi / 2)) ** 0.62 + 0.004, 0.010 + 0.0190 * np.sin((q - 0.3) / 0.7 * np.pi / 2))
                r = np.stack([S * a * k * (1 + 0.012 * np.cos(th * 9)), np.full_like(S, yl + 0.002 + y), cz + C * b * k], 1)
                lf = smooth(0, 0.35, q)
                r[:, 0] += 0.0085 * lf; r[:, 2] -= 0.004 * lf
                r[:, 1] -= (0.17 * np.clip(r[:, 0], 0, 1) - 0.06 * np.clip(-r[:, 0], 0, 1)) * lf
                rows.append(r)
            self.sheet(np.array(rows), HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
            self.ball((0.0085, yl + 0.0315, cz - 0.004), (0.0016, 0.0050, 0.0016), HATC, F_MAIN, 6)
        elif kind == 'top':
            R = [(1.0, 0), (0.965, 0.045), (0.985, 0.090), (1.025, 0.108), (1.0, 0.1100), (0.5, 0.1105), (0.02, 0.1105)]
            self.sheet(np.array([ring(k, yl + y) for k, y in R]), HATC, F_FINE, lod=((1, 1), (1, 2), (2, 6)))
            w = np.linspace(-0.03, 1, 7)
            Y = lambda q: yl + (0.0110 * np.abs(S) ** 2 - 0.004 * np.abs(C)) * np.clip(q, 0, 1) ** 1.4
            up_ = np.array([np.stack([S * (a + 0.026 * q), Y(q) + 0.0011, cz + C * (b + 0.023 * q)], 1) for q in w])
            self.sheet(up_, HATC, F_FINE, up=(3, 1), lod=((1, 1), (2, 2), (6, 6)))
            self.sheet(up_ - [0, 0.0022, 0], HATC, F_FINE, up=(3, -1), lod=((1, 1), (2, 2), None), sh=0.6)
            self.sheet(np.array([ring(1.0 - 0.0008 * y * 1000 / 45 * 0.9, yl + y, 0.0014, 0.0014) for y in (0.001, 0.021)]), BANDC, F_FINE, lod=((1, 1), (1, 2), (1, 6)))
        elif kind == 'scarf':
            yb = self.c['ye']
            LT = np.array([(0, .0390), (.40, .0385), (.70, .0330), (.92, .0160), (1.05, -.0060), (1.18, -.0200), (1.45, -.0240), (2.08, -.0240), (2.45, -.0420), (3.1416, -.0460)])
            L = lambda K: yb + np.interp(np.abs(np.arctan2(K[:, 0], K[:, 2] - 0.012)), LT[:, 0], LT[:, 1])

            def field(K):
                s = K[:, 1] - np.minimum(L(K) + 0.001, yb + 0.034) + 0.008 * smooth(1.0, 1.6, np.abs(np.arctan2(K[:, 0], K[:, 2])))
                n_ = 0.0010 * np.sin(K[:, 1] * 300 + 3 * np.arctan2(K[:, 0], K[:, 2]))
                return ramp(0.0085 + n_, s, 1.3)
            ear = self.c['ear'].copy(); self.c['ear'] = np.zeros_like(ear)
            self.shell(field, lambda K: np.c_[np.arctan2(K[:, 0], K[:, 2]) * 0.07, K[:, 1]], slot=HATC, fab=F_FINE, sub=1, lods=(None, 700, 160))
            self.c['ear'] = ear
            yk = ye - 0.066
            z = self.front(0, yk + 0.006, 0.006) + 0.004
            self.ball((0, yk, z), (0.0085, 0.0065, 0.0060), HATC, F_FINE, 10)
            for s in (1, -1):
                self.ball((s * 0.0095, yk - 0.013, z + 0.003), (0.0058, 0.0135, 0.0030), HATC, F_FINE, 10)
                ex, ez, _ = self.earpos()
                pts = np.array([[s * (ex + 0.002), ye - 0.018, ez + 0.006], [s * (ex - 0.006), ye - 0.040, ez + 0.016], [s * (ex * 0.45), ye - 0.062, (ez + z) / 2 + 0.012], [0, yk, z]])
                tt = np.linspace(0, 1, 12)
                pts = np.stack([np.interp(tt, np.linspace(0, 1, 4), pts[:, k]) for k in range(3)], 1)
                self.beam(pts, 0.0075, HATC, F_FINE, 8, lod=((1, 1), (2, 2), None), taper=np.linspace(1.5, 0.7, 12))
        if tilt != (0.0, 0.0):  # zawadiackie przekrzywienie
            from body import rot_axis
            R = rot_axis(np.array([0, 0, 1.0]), tilt[0]) @ rot_axis(np.array([1.0, 0, 0]), tilt[1])
            p = np.array([0, yl + 0.02, cz])
            cnt = 0
            for i, q in enumerate(self.o.P):
                if cnt >= n0:
                    self.o.P[i] = (q - p) @ R.T + p
                    self.o.N[i] = self.o.N[i] @ R.T
                cnt += len(q)

    def visor(self, a, b, cz, y, L, drop, slot, fab):
        s = np.linspace(-1, 1, 21)
        an = s * 1.02
        w = np.linspace(-0.06, 1, 7)
        up_ = np.array([np.stack([np.sin(an) * (a + L * q * (1 - 0.6 * np.abs(s) ** 3)), y + 0.0010 - drop * np.clip(q, 0, 1) ** 1.6 * (1 - 0.35 * s ** 2) - 0.004 * s ** 2, cz + np.cos(an) * (b + L * q * (1 - 0.6 * np.abs(s) ** 3))], 1) for q in w])
        self.sheet(up_, slot, fab, up=(4, 1), closed=False, lod=((1, 1), (2, 2), (6, 5)))
        self.sheet(up_ - [0, 0.0016, 0], slot, fab, up=(4, -1), closed=False, lod=((1, 1), (2, 2), None), sh=0.55)

    # ---- drobiazgi
    def glasses(self):
        r = 0.0128
        zf = max(self.front(self.eye[0], self.eye[1] + 0.012), self.eye[2] + self.er) + 0.0045
        th = np.linspace(0, TAU, 25)
        for s in (1, -1):
            c = np.array([s * (self.eye[0] + 0.001), self.eye[1] - 0.001, zf])
            self.beam(np.stack([c[0] + np.cos(th) * r, c[1] + np.sin(th) * r * 0.95, c[2] - 0.004 * np.cos(th) * s], 1), 0.00062, METAL, F_METAL, 5)
            ex, ez, ey = self.earpos()
            self.beam([[c[0] + s * r, c[1] + 0.002, zf - 0.004], [s * (ex + 0.0005), c[1] + 0.003, (zf + ez) / 2], [s * (ex - 0.004), c[1] + 0.001, ez], [s * (ex - 0.008), c[1] - 0.008, ez - 0.006]], 0.0006, METAL, F_METAL, 5)
        x0 = self.eye[0] + 0.001 - r
        self.beam([[-x0, self.eye[1] + 0.001, zf + 0.001], [0, self.eye[1] + 0.0035, zf + 0.003], [x0, self.eye[1] + 0.001, zf + 0.001]], 0.0006, METAL, F_METAL, 5)

    def mouth(self):
        ym = self.c['ye'] - 0.0372
        i = cKDTree(self.c['P'][self.c['idx']]).query([0.0085, ym, self.c['P'][self.c['idx']][:, 2].max() - 0.012])[1]
        return self.P[self.c['idx'][i]]

    def cigar(self):
        m = self.mouth()
        d = np.array([0.35, -0.12, 0.92]); d /= np.linalg.norm(d)
        p = m + np.array([0.002, 0, 0.001])
        self.beam([p - d * 0.004, p + d * 0.004, p + d * 0.034, p + d * 0.0362], 0.0037, WOODB, F_PLAIN, 9, taper=[0.7, 1, 1, 0.75], lod=((1, 1), (1, 3), None))
        self.beam([p + d * 0.0355, p + d * 0.0375, p + d * 0.0380], 0.0032, EMBER, F_PLAIN, 8, taper=[1, 0.9, 0.1])

    def earrings(self):
        ex, ez, ey = self.earpos()
        q = self.P[self.c['ear']]
        for s in (1, -1):
            w = q[q[:, 0] * s > 0]
            low = w[w[:, 1].argmin()]
            self.ball((low[0] + s * 0.0015, low[1] - 0.0030, low[2] + 0.001), 0.0027, WHITE, F_LEATHER, 8)


def ramp(t, s, slope):
    """grubość rosnąca liniowo od brzegu (s = odległość od linii), pod skórą po drugiej stronie"""
    return np.maximum(np.minimum(t, s * slope), -0.005)


def one(n, b):
    return np.full(n, b), np.full(n, b), np.zeros(n)


def subdivide(f, n):
    """podział czworokątów na 4: zwraca nowe ściany i macierz średnich (rzadką)"""
    from scipy.sparse import coo_matrix
    e = np.sort(np.concatenate([f[:, [i, (i + 1) % 4]] for i in range(4)]), 1)
    ue, inv = np.unique(e, axis=0, return_inverse=True)
    inv = inv.ravel()
    m = len(f)
    ne = len(ue)
    ei = [inv[i * m:(i + 1) * m] + n for i in range(4)]
    ce = np.arange(m) + n + ne
    g = np.concatenate([np.stack([f[:, i], ei[i], ce, ei[(i + 3) % 4]], 1) for i in range(4)])
    r = np.concatenate([np.arange(n), np.repeat(np.arange(ne) + n, 2), np.repeat(ce, 4)])
    c = np.concatenate([np.arange(n), ue.ravel(), f.ravel()])
    w = np.concatenate([np.ones(n), np.full(2 * ne, 0.5), np.full(4 * m, 0.25)])
    return g, coo_matrix((w, (r, c)), shape=(n + ne + m, n)).tocsr()
