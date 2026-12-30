"""Głowy: twarze obsady z kształtów MakeHuman (CC0), oczy, zęby, brwi, fryzury, zarost, kapelusze i drobiazgi."""
import functools
import zlib

import numpy as np
import trimesh
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

from siatka import decimate
from body import HAIR, HAND_R, HEAD, JAW, LID, NECK, Body, base
from tailor import (BLACK, EYE, F_EYE, F_FACE, F_FINE, F_HAIR, F_LEATHER, F_MAIN, F_METAL, F_PLAIN, F_SKIN, HR, METAL, SHOES, SK, TAU,
                    TEETH, WHITE, Out, gauss, grid_faces, grid_normals, smooth, top2, vnormals)

HATC, BANDC, EMBER, WOODB, RED = 13, 14, 15, 16, 17


def tris(q):
    t = np.r_[q[:, :3], q[:, [0, 2, 3]]]
    return t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]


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
    lash = np.unique(F[np.char.find(g, '-eyelashes-') > 0])
    q = P[np.unique(F[g == 'helper-l-eye'])]
    # pierścień, w którym głowa schodzi się z tułowiem: te same punkty należą do obu siatek
    E = np.sort(np.concatenate([hf[:, [k, (k + 1) % 4]] for k in range(4)]), 1)
    u, n = np.unique(E, axis=0, return_counts=True)
    near = {}
    for a, e in u[n == 1]:
        near.setdefault(int(a), []).append(int(e)); near.setdefault(int(e), []).append(int(a))
    ring = [min(near)]
    while len(ring) < len(near):
        ring.append(next(q for q in near[ring[-1]] if q not in ring[-2:] and (q != ring[0])))
    ring = np.array(ring)
    # szew tekstury z tyłu głowy: punkty na osi podwójne (u = 1 z jednej strony, 0 z drugiej)
    dup = np.flatnonzero((np.abs(P[idx][:, 0]) < 1e-5) & (P[idx][:, 2] < 0.012))
    return dict(ring=ring, dup=dup, rep=np.r_[np.arange(len(idx)), dup], hidx=np.r_[idx, idx[dup]], lash=lash, eye=(q.min(0) + q.max(0)) / 2, b=b, P=P, F=hf, idx=idx, ycut=ycut, ye=ye, ear=ear, zc=float(P[idx][np.abs(P[idx][:, 0]) < 0.004][:, 2].mean()))


def rozetnij(T):
    """ściany głowy (numery w canon()['idx']) z podwójnymi punktami szwu po stronie x < 0"""
    c = canon(); n = len(c['idx']); m = np.arange(n); m[c['dup']] = n + np.arange(len(c['dup']))
    s = c['P'][c['idx']][T][..., 0].mean(1) < 0
    return np.where(s[:, None], m[T], T)


def zejscie(y0=None):
    """o ile skóra karku schodzi pod ramiona ubrania (dla każdego punktu ciała): jedna funkcja dla głowy i dla tułowia, żeby szew się nie rozszedł"""
    c = canon(); x, y = np.abs(c['P'][:, 0]), c['P'][:, 1]
    return 0.016 * smooth(0.024, 0.036, x) * smooth(c['ycut'] + 0.026, c['ycut'] + 0.010, y) * smooth(c['ycut'] - 0.060, c['ycut'] - 0.030, y)


@functools.lru_cache(None)
def bodytris():
    F, g = base()[2], base()[4]
    return tris(F[g == 'body'])


def szew(b, pod):
    """pierścień szyi budowy b: położenia i normalne wspólne dla głowy i skóry tułowia; pod: skóra schowana pod ubraniem"""
    P = b.P.copy()
    if pod:
        P[:, 1] -= zejscie()
    return P[canon()['ring']], vnormals(P, bodytris())[canon()['ring']]


def rzadki(n=12):
    """pierścień na daleki poziom szczegółu: (wszystkie punkty, do którego z n zostawionych się zlepiają)"""
    r = canon()['ring']; k = np.round(np.arange(n) * len(r) / n).astype(int); i = np.arange(len(r))
    d = np.abs(i[:, None] - k); d = np.minimum(d, len(r) - d)
    return r, r[k[d.argmin(1)]]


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
    low = {'men': [(0, .0368), (.16, .0374), (.32, .0405), (.46, .0425), (.57, .0395), (.64, .0300), (.68, .0170), (.705, .0040), (.725, -.0070), (.76, -.0165), (.84, -.0200)],
           'peak': [(0, .0335), (.12, .0365), (.28, .0440), (.45, .0480), (.58, .0430), (.65, .0310), (.685, .0170), (.71, .0040), (.73, -.0070), (.765, -.0165), (.84, -.0200)],
           'old': [(0, .0430), (.16, .0455), (.34, .0530), (.52, .0550), (.63, .0470), (.69, .0300), (.72, .0140), (.74, .0000), (.77, -.0120), (.84, -.0175)],
           'women': [(0, .0350), (.33, .0338), (.50, .0290), (.60, .0180), (.66, .0025), (.72, -.0135), (.78, -.0185)]}
    low['bald'] = [(0, .0700), (.74, .0700), (.79, -.0050), (.86, -.0125)]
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


PAIR = {'incr': 'decr', 'up': 'down', 'in': 'out', 'forward': 'backward', 'forward_': 'x', 'compress': 'uncompress', 'concave': 'convex'}
NEG = {v: k for k, v in PAIR.items()}

# męska twarz epoki: ciężki łuk brwiowy tuż nad okiem, długi prosty nos, wydatne kości policzkowe, mocna żuchwa, wąskie usta
MAN = {'eyes/lr-eye-scale-decr': .30, 'eyes/lr-eye-height1-decr': .20, 'eyes/lr-eye-height2-decr': .28, 'eyes/lr-eye-height3-decr': .16, 'eyes/lr-eye-eyefold-down': .45,
       'eyebrows/eyebrows-trans-down': .50, 'eyebrows/eyebrows-trans-forward': .55, 'forehead/forehead-scale-vert-decr': .25, 'forehead/forehead-nubian-incr': .15,
       'nose/nose-scale-vert-incr': .42, 'nose/nose-scale-depth-incr': .30, 'nose/nose-hump-incr': .15, 'nose/nose-point-down': .08, 'nose/nose-width1-decr': .10,
       'chin/chin-bones-incr': .45, 'chin/chin-width-incr': .25, 'chin/chin-prominent-incr': .32, 'chin/chin-height-incr': .16,
       'cheek/lr-cheek-bones-incr': .50, 'cheek/lr-cheek-inner-decr': .22, 'cheek/lr-cheek-volume-decr': .22,
       'mouth/mouth-upperlip-volume-decr': .28, 'mouth/mouth-lowerlip-volume-decr': .10, 'mouth/mouth-scale-horiz-incr': .12, 'neck/neck-scale-horiz-incr': .25, 'neck/neck-scale-depth-incr': .20}


def blend_shapes(det, add, k=1.0):
    """dodaje kształty ze znakiem: „szerzej” i „węziej” tej samej cechy znoszą się zamiast nakładać"""
    for q, w in add.items():
        stem, e = q.rsplit('-', 1)
        o = PAIR.get(e, NEG.get(e))
        v = det.pop(q, 0) - det.pop(f'{stem}-{o}', 0) + w * k
        if abs(v) > 1e-3:
            det[q if v > 0 else f'{stem}-{o}'] = abs(v)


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
        if look['sex'] > 0.5 and look['old'] > -0.2:
            det['mouth/mouth-angles-up'] = det.get('mouth/mouth-angles-up', 0) * 0.45  # twarz w spoczynku nie uśmiecha się sama
            blend_shapes(det, MAN, look.get('man', 1.0))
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
        w[c['ring']] = 0
        k = look.get('headscale', 1.0)
        src = (self.b.P - self.b.piv[NECK]) * k + self.b.piv[NECK] + d
        self.P = cb.P * (1 - w) + src * w
        self.d = d
        if look.get('pod'):  # dolny brzeg szyi chowa się pod ramionami ubrania
            self.P[:, 1] -= zejscie()
        A = cb.P.copy(); A[c['idx']] = self.P[c['idx']]  # normalne z całym tułowiem: przy szwie światło płynie bez progu
        self.N = vnormals(A, bodytris()); self.N[c['ring']] = szew(cb, look.get('pod'))[1]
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
    def follow(self, K):
        """numer (+1) najbliższego wierzchołka głowy wzorcowej: brwi i zarost idą za mimiką skóry"""
        i = self.c['idx']
        return cKDTree(self.c['P'][i]).query(K)[1] + 1

    def lashes(self, up=1.0, low=0.5, slot=BLACK):
        """rzęsy z siatki pomocniczej: każda ma własny numer w mimice, więc zamyka się razem z powieką"""
        F, g, first = base()[2], base()[4], len(self.c['hidx'])
        for side in 'lr':
            for k, amt in ((1, low), (2, up)):
                if amt <= 0:
                    continue
                f = F[g == f'helper-{side}-eyelashes-{k}']
                i, inv = np.unique(f, return_inverse=True)
                T = tris(inv.reshape(-1, 4))
                K, P = self.c['P'][i], self.P[i]
                d = cKDTree(self.c['P'][self.c['idx']]).query(K)[0]
                t = np.clip((d - np.percentile(d, 12)) / (np.percentile(d, 97) - np.percentile(d, 12)), 0, 1)
                an = np.arctan2(K[:, 0] * (1 if side == 'l' else -1) - self.c['eye'][0], K[:, 2] - self.c['eye'][2])
                uv = np.c_[an * 0.42 + 0.13 * k, t * 0.10 + 0.3 * k]
                N = vnormals(P, T)
                W = one(len(P), LID if k == 2 else HEAD)
                fid = first + np.searchsorted(self.c['lash'], i) + 1
                for q, n, fl in ((P, N, T), (P - N * 0.0002, -N, T[:, ::-1])):
                    self.o.add(q, uv, slot, F_HAIR, W, [fl, None, None], 0.8, n, ed=0.42 + (1.35 - 0.55 * amt) * t ** 1.2 - 0.25 * amt, face=fid)

    def brows(self, bushy=1.0, female=False, sh=0.80):
        """brwi z włosków: cienka powłoka nad łukiem brwi z pasmami ułożonymi jak prawdziwe włoski"""
        from skin import brow_arc
        ye = self.c['ye']
        X, Y, W = brow_arc(female)
        Wd = lambda x: np.interp(x, X, W) * bushy * 1.15

        def dist(K):
            x, y = np.abs(K[:, 0]), K[:, 1] - ye
            return x, (1 - np.abs(y - np.interp(x, X, Y)) / np.maximum(Wd(x), 1e-5))

        def field(K):
            x, d = dist(K)
            m = (x > 0.0038) & (x < 0.0312) & (K[:, 2] > 0.03) & (np.abs(K[:, 1] - ye - 0.012) < 0.012)
            return np.where(m & (d > -0.55), 0.00055 + 0.0007 * np.clip(d, 0, 1) * bushy, -0.003)

        def uvf(K):
            x, y = np.abs(K[:, 0]), K[:, 1] - ye
            a = np.interp(x, [0.006, 0.014, 0.03], [1.15, 0.45, -0.35])
            return np.c_[(-x * np.sin(a) + y * np.cos(a)) * 34, (x * np.cos(a) + y * np.sin(a)) * 6]

        def ed(K, t):
            x, d = dist(K)
            e = np.minimum(np.clip(d + 0.45, 0, 1.45), np.minimum((x - 0.0040) / 0.0030, (0.0308 - x) / 0.0030))
            return 1.05 - 0.78 * np.clip(e, 0, 1)
        self.shell(field, uvf, sub=2, lods=(None, None, None), ed=ed, sh=lambda K, t: np.full(len(K), sh), face=True)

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

    def shell(self, field, uvf, slot=HR, fab=F_HAIR, sub=1, lods=(None, 700, 160), bone=None, sh=None, disp=None, ed=None, plain=False, face=False):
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
        self.o.add(Q, uvf(k), slot, fab, one(len(Q), HEAD) if bone is None else bone(k), F_, 1.0 if sh is None else sh(k, t), vnormals(Q, T), ed=ed and ed(k, t), face=self.follow(k) if face else None)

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
        """UV wzdłuż pasm: bieguny schowane pod małżowinami uszu, więc włosy biegną od czoła do karku i opływają ucho; sweep obraca czesanie na bok"""
        E = self.c['P'][self.c['ear']]
        o = np.array([0, E[:, 1].mean() + 0.003, E[:, 2].mean() + 0.003])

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
                   ed=lambda K, t: np.maximum(0.44, 1.10 - D(K) / (fade * 1.3)), plain=True)

    def skull(self, na=144, nt=96):
        """gładka czaszka bez małżowin: odległość od środka głowy w funkcji kierunku (azymut, kąt od pionu)"""
        q = self.P[self.c['idx']]
        q = q[np.abs(q[:, 1] - self.eye[1] - 0.012) < 0.008]
        O = np.array([0, self.eye[1] + 0.012, (q[:, 2].min() + q[:, 2].max()) / 2 - 0.004])
        a, t = np.linspace(-np.pi, np.pi, na, endpoint=False), np.linspace(0, np.pi * 0.80, nt)
        A, H = np.meshgrid(a, t)
        d = np.stack([np.sin(H) * np.sin(A), np.cos(H), np.sin(H) * np.cos(A)], 2).reshape(-1, 3)
        loc, ray, _ = trimesh.Trimesh(self.P, tris(self.c['F']), process=False).ray.intersects_location(np.tile(O, (len(d), 1)), d, multiple_hits=False)
        r = np.full(len(d), np.nan); r[ray] = np.linalg.norm(loc - O, axis=1)
        r = r.reshape(H.shape)
        for i in range(1, nt):
            r[i] = np.where(np.isnan(r[i]), r[i - 1], r[i])
        r = gaussian_filter(r, (1.4, 1.4), mode=('nearest', 'wrap'))
        r[:2] = r[:2].mean()

        def f(d):
            aa, h = np.arctan2(d[..., 0], d[..., 2]), np.arccos(np.clip(d[..., 1], -1, 1))
            return map_coordinates(r, [h / t[1], (aa + np.pi) / (a[1] - a[0])], order=1, mode='grid-wrap' if False else 'wrap')
        return O, f

    def hairline(self):
        """kierunkowo: punkty linii włosów od środka czoła do ucha (strona x > 0) na tej głowie"""
        T = [(0, .0312), (.16, .0314), (.33, .0294), (.50, .0236), (.58, .0138), (.64, .0030), (.69, -.0090)]
        a, h = np.array(T).T
        K = np.c_[0.043 * np.sin(a), h + self.c['ye'], 0.012 + 0.043 * np.cos(a)]
        i = self.c['idx']
        _, n = cKDTree(self.c['P'][i]).query(K)
        return self.P[i][n] + (K - self.c['P'][i][n]) * [1, 1, 0.3]

    def hair_women(self, style='bob', hem=None, under_hat=False, part=0.016, wave=1.0):
        """fale z lat 30.: jedna powierzchnia od przedziałka po końce, pasma układają się w „S”, a na niej luźne kosmyki"""
        rng, ye = self.rng, self.eye[1]
        hem = hem or {'bob': -0.050, 'long': -0.074, 'short': -0.036, 'bun': -0.028}[style]
        O, rad = self.skull()
        unit = lambda v: v / np.linalg.norm(v, axis=-1, keepdims=True)
        HL = self.hairline()
        both = np.r_[HL[:0:-1] * [-1, 1, 1], HL]
        # przedziałek: od linii włosów do wiru na ciemieniu; pasma odchodzą od niego na boki po hiperbolach
        F = unit(np.array([np.interp(part, both[:, 0], both[:, k]) for k in range(3)]) - O)
        C = unit(np.array([part * 0.55 / 0.05, np.cos(0.62), -np.sin(0.62)]))
        T = unit(F + C)
        c = np.arccos(F @ C) / 2
        ez = unit(F - T * (F @ T)); ex = np.cross(T, ez); ex = ex * np.sign(ex[0])
        n1, n2, nu = 22, 15, 61
        nv_ = n1 + n2
        nuv = np.linspace(0.004, TAU - 0.004, nu)
        lines = {}
        for sg in (1, -1):  # kąt linii włosów w funkcji odległości od środka przedziałka
            HD = np.array([np.interp(np.linspace(0, len(HL) - 1, 61), np.arange(len(HL)), HL[:, k]) for k in range(3)]).T  # gęsto, żeby włosy przy przedziałku szły dokładnie po linii włosów
            q = unit(HD * [sg, 1, 1] - O)
            r_, a_ = np.arccos(np.clip(q @ T, -1, 1)), np.arctan2(q @ ex, q @ ez) * sg
            q2 = unit(HL[1:4][::-1] * [-sg, 1, 1] - O)
            m = np.argsort(r_)
            r_, a_ = r_[m], np.maximum.accumulate(np.maximum(a_[m], 0))
            k = r_ > c + 0.004
            lines[sg] = np.r_[0, c, r_[k], r_[k][-1] + 0.5], np.r_[0, 0, a_[k], a_[k][-1] + 0.10]
        P, S_, E = np.zeros((nv_, nu, 3)), np.zeros((nv_, nu)), np.zeros((nv_, nu))
        exr = self.earpos()
        vol = 0.0032 if under_hat else 0.0088 if style != 'bun' else 0.0062
        lam = 0.0235  # długość fali
        for j, v in enumerate(nuv):
            sg = 1 if v < np.pi else -1
            w = v if sg > 0 else v - TAU
            r0 = c * abs(np.cos(w))
            rr = r0 + (2.35 - r0) * np.linspace(0, 1, 90) ** 1.25
            sh = np.sqrt(np.maximum((rr / c) ** 2 - np.cos(w) ** 2, 0))
            al = np.abs(np.arctan2(sh * np.sin(w), np.sqrt(1 + sh ** 2) * np.cos(w)))
            am = np.interp(rr, *lines[sg])
            am = am * (1 - (0.30 if sg * part < 0 else 0.20) * (0 if under_hat else 1) * np.exp(-((rr - r0 - 0.42) / 0.26) ** 2))  # fala opada na czoło
            al = sg * (am + al * (1 - am / np.pi))
            d = np.cos(rr)[:, None] * T + np.sin(rr)[:, None] * (np.cos(al)[:, None] * ez + np.sin(al)[:, None] * ex)
            stop = np.argmax(d[:, 1] < -0.10) or 89
            d = d[:stop + 1]
            Q = O + d * rad(d)[:, None]
            s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]
            g = s[-1] * np.linspace(0, 1, n1) ** 1.15
            Q = np.stack([np.interp(g, s, Q[:, k]) for k in range(3)], 1)
            dd = unit(Q - O)
            m_ = min(v, TAU - v)  # przy linii włosów włosy wyrastają wprost ze skóry
            t = -0.0006 + 0.0022 * smooth(0.0, 0.10, m_) + vol * (0.10 + 0.55 * smooth(0.0, 0.22, m_) + 0.35 * smooth(0.1, 0.9, m_)) * (1 - np.exp(-g / 0.013)) * (1 if not under_hat else smooth(ye + 0.012, ye - 0.012, Q[:, 1]) * 0.85 + 0.15)
            P[:n1, j] = Q + dd * t[:, None]
            # poniżej ucha pasma spadają swobodnie; końce podwinięte
            e = P[n1 - 1, j]
            az, re = np.arctan2(e[0], e[2] - O[2]), np.hypot(e[0], e[2] - O[2])
            p = np.arange(1, n2 + 1) / n2
            if style == 'bun':  # wszystko zaczesane do koka: pasma zbiegają się na karku
                b0 = unit(np.array([0.010 * sg * abs(np.sin(az)), exr[2] - 0.014, self.back(exr[2] - 0.014)]) - O)
                d0 = unit(e - O)
                D = unit(d0 * (1 - p[:, None]) + b0 * p[:, None] + np.array([0, -0.10, 0]) * np.sin(np.pi * p)[:, None])
                lift = np.linalg.norm(e - O) - rad(d0[None])[0]
                P[n1:, j] = O + D * (rad(D) + lift * (1 - 0.45 * p))[:, None]
                S_[:, j] = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P[:, j], axis=0), axis=1))]
                continue
            y1 = ye + hem + 0.006 * np.cos(az)  # z tyłu odrobinę dłużej
            back = smooth(1.9, 2.8, abs(az))
            nape = np.array([max(O[2] - self.back(max(y, self.c['ycut'] + 0.004)), 0.02) for y in e[1] + (y1 - e[1]) * p]) + 0.0075
            tuck = (0.011 if style == 'long' else 0.013) * smooth(0.25, 1.0, p)
            r2 = re * (1 - 0.06 * p) + 0.0035 * np.sin(np.pi * np.clip(p * 1.15, 0, 1)) - tuck
            r2 = np.maximum(r2, (exr[0] + 0.0030) / max(abs(np.sin(az)), 0.62) * smooth(1.25, 1.0, abs(abs(az) - 1.57)) * (e[1] + (y1 - e[1]) * p > exr[2] - 0.012))
            r2 = r2 * (1 - back) + np.minimum(r2, np.maximum(nape, re - 0.030 * p)) * back
            roll = np.clip((p - 0.72) / 0.28, 0, 1) * np.pi * 0.9  # zawinięcie do środka
            rc = 0.0065
            r2 = r2 - rc * (1 - np.cos(roll)) * 0.9
            y2 = e[1] + (y1 - e[1]) * np.minimum(p, 0.72) / 0.72 - rc * np.sin(roll)
            a2 = az + 0.05 * np.sin(p * 5 + sg) * smooth(0, 0.3, p)
            P[n1:, j] = np.c_[np.sin(a2) * r2, y2, O[2] + np.cos(a2) * r2]
            S_[:, j] = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P[:, j], axis=0), axis=1))]
        if style != 'bun':  # przednie pasmo nie odstaje jak ściana: spływa po skroni i policzku, falą do przodu i z powrotem
            md = np.minimum(nuv, TAU - nuv)[None]
            f = np.r_[np.zeros(n1 - 4), np.linspace(0, 1, n2 + 4)][:, None]
            az = np.arctan2(P[..., 0], P[..., 2] - O[2])
            wv = (0.13 * np.sin(np.pi * np.clip(f * 1.25, 0, 1)) - 0.16 * smooth(0.65, 1.0, f)) * (1 - smooth(0.0, 0.60, md))
            rh = np.hypot(P[..., 0], P[..., 2] - O[2]); a2 = az - np.sign(az) * wv
            Q = np.stack([np.sin(a2) * rh, P[..., 1], O[2] + np.cos(a2) * rh], 2)
            v_ = Q - O; l_ = np.linalg.norm(v_, axis=2); u_ = v_ / l_[..., None]
            near = rad(u_) + 0.0016 + 0.0070 * smooth(0.02, 0.45, md)
            k = (1 - smooth(0.12, 0.62, md)) * smooth(0.0, 0.25, f) * smooth(ye - 0.060, ye - 0.042, Q[..., 1])
            P = O + u_ * (l_ * (1 - k) + np.minimum(l_, near) * k)[..., None]
        # grzbiety fal biegną w poprzek pasm, równo dookoła głowy
        for _ in range(2):
            P[:, 1:-1] = P[:, 1:-1] * 0.5 + (P[:, 2:] + P[:, :-2]) * 0.25
        N = grid_normals(P, False)
        if (N * (P - O)).sum() < 0:
            N = -N
        sgn = np.where(nuv < np.pi, 1, -1)[None]
        mid = np.minimum(nuv, TAU - nuv)[None]
        phase = TAU * (S_ + 0.0045 * np.sin(mid * 1.7)) / lam
        amp = smooth(0.010, 0.026, S_) * smooth(0.02, 0.35, mid) * (0.45 if style == 'bun' else 1.0) * wave * (smooth(ye + 0.006, ye - 0.010, P[..., 1]) if under_hat else 1)
        P = P + N * (0.0021 * amp * (np.abs(np.sin(phase / 2)) ** 0.8 * 2 - 1.1))[..., None]
        N = grid_normals(P, False)
        if (N * (P - O)).sum() < 0:
            N = -N
        if under_hat:  # pod kapeluszem włosy leżą płasko i nie wychodzą poza główkę
            ha, hb, hz = self.hatfit(ye + 0.026)
            r = np.hypot(P[..., 0] / (ha + 0.0070), (P[..., 2] - hz + 0.002) / (hb + 0.0065))
            q = 1 + (np.minimum(1 / np.maximum(r, 1e-6), 1) - 1) * smooth(ye - 0.012, ye + 0.006, P[..., 1])
            P[..., 0] *= q; P[..., 2] = hz - 0.002 + (P[..., 2] - hz + 0.002) * q
            N = grid_normals(P, False)
            N = N if (N * (P - O)).sum() > 0 else -N
        # włosy nigdy nie schodzą pod skórę głowy, także w dolinach fal
        v_ = P - O; l_ = np.linalg.norm(v_, axis=2); u_ = v_ / l_[..., None]
        need = (rad(u_) + 0.0021 * smooth(0.05, 0.30, mid) * smooth(0.0, 0.010, S_) - 0.0002 - l_) * (np.arange(nv_) < n1 + (n2 if style == 'bun' else 3))[:, None]
        P = P + u_ * np.maximum(need, 0)[..., None]
        lat = 0.0062 * amp * np.cos(phase / 2) * sgn
        U = nuv[None] * 0.060 * 9 * np.interp(S_, [0, 0.02, 0.06], [0.55, 0.85, 1.0]) + lat * 9
        V = S_ * 3.1
        low = np.r_[np.zeros(n1), smooth(0, 1, np.arange(1, n2 + 1) / n2)]
        W = np.zeros((nv_ * nu, 24)); W[:, HAIR] = np.repeat(low * 0.85, nu); W[:, HEAD] = 1 - W[:, HAIR]
        lock = 0.5 + 0.5 * np.sin(nuv * 23 + 1.3) * np.sin(nuv * 9.1)
        line = 1.15 - 1.45 * smooth(0.0, 0.17, mid) * np.ones((nv_, 1))
        end = np.r_[np.zeros(n1), np.arange(1, n2 + 1) / n2][:, None]
        ed = np.maximum(line, smooth(0.86, 1.05, end + 0.10 * lock[None]) * (0 if style == 'bun' else 1.2))
        ed[0], ed[1] = 1.0, np.maximum(ed[1], 0.10)
        # wgłębienia fal są ciemniejsze, grzbiety łapią światło
        sh = 0.86 + 0.16 * (np.abs(np.sin(phase / 2)) - 0.5) * amp * 1.6 - 0.10 * low[:, None]
        uv = np.stack([U, V], 2)
        self.sheet(P, HR, F_HAIR, uv=uv, W=top2(W), closed=False, sh=sh.ravel(), ed=ed.ravel(), up=None)
        k = n1 - 5  # od spodu widać wnętrze loków
        Pi = P[k:] - N[k:] * 0.0014
        self.sheet(Pi[:, ::-1], HR, F_HAIR, uv=uv[k:, ::-1], W=top2(W.reshape(nv_, nu, 24)[k:, ::-1].reshape(-1, 24)), closed=False, sh=0.42, ed=ed[k:, ::-1].ravel(), up=(nv_ - k - 6, 0), lod=((1, 1), (2, 2), None), inside=O)
        # luźne kosmyki nad powierzchnią: rozbijają gładki obrys
        G = np.concatenate([P, N, uv, W.reshape(nv_, nu, 24)[..., [HAIR]], sh[..., None]], 2)
        for q in range(0 if under_hat and style == 'short' else 40):
            v0 = rng.uniform(0.25, TAU - 0.25); wd = rng.uniform(0.045, 0.11)
            q0, q1 = rng.uniform(0.02, 0.45), rng.uniform(0.82, 1.0)
            nr = 13
            rows = (q0 + (q1 - q0) * np.linspace(0, 1, nr)) * (nv_ - 1)
            cols = np.interp(v0 + wd * np.array([-1, 0, 1]), nuv, np.arange(nu))
            R_, C_ = np.meshgrid(rows, cols, indexing='ij')
            X = np.stack([map_coordinates(G[..., m], [R_, C_], order=1, mode='nearest') for m in range(G.shape[2])], 2)
            t = np.linspace(0, 1, nr)[:, None]
            lift = (rng.uniform(0.0006, 0.0018) * np.sin(np.pi * np.clip(t * 1.05, 0, 1)) ** 0.6 + 0.0003) * np.array([0.55, 1.0, 0.55])
            Pc = X[..., :3] + X[..., 3:6] * lift[..., None]
            Wc = np.zeros((nr * 3, 24)); Wc[:, HAIR] = X[..., 8].ravel(); Wc[:, HEAD] = 1 - Wc[:, HAIR]
            e = np.maximum(np.array([1.05, 0.30, 1.05])[None] * np.ones((nr, 1)), 1.15 * np.maximum(1 - t / 0.10, (t - 0.86) / 0.14))
            self.sheet(Pc, HR, F_HAIR, uv=X[..., 6:8] * [1.0, 1.0] + [rng.random(), rng.random()], W=top2(Wc), closed=False, sh=np.clip(X[..., 9] * rng.uniform(0.92, 1.16), 0, 1.2).ravel(), ed=e.ravel(), lod=((1, 1), None, None), inside=O, out=True)
        if style == 'bun':  # kok nisko na karku
            ey = exr[2]
            b = np.array([0, ey - 0.012, self.back(ey - 0.012) - 0.010])
            th, v = np.linspace(0, TAU, 25)[None, :], np.linspace(-np.pi / 2, np.pi / 2, 13)[:, None]
            for g, e in ((1.0, 0.0), (1.05, 0.55)):
                r = g * (1 + 0.04 * np.sin(6 * th + 5 * v))
                Q = np.stack([b[0] + 0.027 * r * np.cos(v) * np.sin(th), b[1] + 0.024 * r * np.sin(v) * np.ones_like(th), b[2] + 0.021 * r * np.cos(v) * np.cos(th)], 2)
                self.sheet(Q, HR, F_HAIR, uv=np.stack([v * np.ones_like(th) * 0.42 + th * 0.10 + e, th * np.ones_like(v) * 0.12], 2), ed=e, lod=((1, 1), (2, 2), (4, 4)) if not e else ((1, 1), None, None))

    def earpos(self):
        e = self.P[self.c['ear']]
        return float(np.abs(e[:, 0]).max()), float(e[:, 2].mean()), float(e[:, 1].mean())

    def back(self, y):
        q = self.P[self.c['idx']]
        q = q[np.abs(q[:, 0]) < 0.02]
        d = np.abs(q[:, 1] - y)
        return float(q[d < max(0.009, d.min() + 0.006), 2].min())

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
        """wąsy: od nosa do wargi, cienkie na brzegach, rozchodzą się na pojedyncze włosy; włos rośnie w dół i na boki"""
        ym, _ = self.lipline()
        # pół szerokości, góra i dół pośrodku, opadanie góry i dołu przy końcach, grubość
        w, top, bot, ft, fb, th = {'chevron': (0.0190, 0.0112, 0.0036, 0.0088, 0.0046, 0.0019), 'pencil': (0.0165, 0.0064, 0.0042, 0.0040, 0.0024, 0.0009),
                                   'walrus': (0.0215, 0.0118, 0.0014, 0.0112, 0.0082, 0.0030), 'handle': (0.0215, 0.0106, 0.0044, 0.0064, 0.0018, 0.0019)}[style]

        def q_(K):
            x, y = np.abs(K[:, 0]), K[:, 1] - ym
            e = x / w
            hi, lo = top - ft * e ** 1.7 - 0.0016 * gauss(x, 0.0022), bot - fb * e ** 2.0
            mid = np.maximum((hi - lo) / 2, 0.0004)
            q = np.minimum(hi - y, y - lo) / mid
            return np.minimum(q, (1 - e) * 4) - 0.42 * gauss(x, 0.0008)

        def field(K):
            q = q_(K)
            return np.where((K[:, 2] > 0.04) & (np.abs(K[:, 0]) < w + 0.004), np.where(q > -0.25, 0.0002 + th * smooth(0.0, 0.9, q) ** 0.8, -0.004), -0.004)

        def uvf(K):
            x, y = np.abs(K[:, 0]), K[:, 1] - ym
            c, s = np.cos(0.55), np.sin(0.55)
            return np.c_[(x * c + y * s) * 9, (x * s - y * c) * 4 + 0.13 * (K[:, 0] > 0)]
        self.shell(field, uvf, sub=2, lods=(None, 160, None), bone=lambda K: one(len(K), HEAD), face=True,  # wąsy należą do górnej wargi
                   ed=lambda K, t: 1.0 - (0.95 if style == 'pencil' else 1.25) * smooth(-0.1, 0.75, q_(K)), sh=lambda K, t: 0.80 + 0.20 * smooth(0, 0.7, q_(K)))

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
        self.shell(field, uvf, sub=0, lods=(None, 260, 60), bone=bone, face=True, sh=lambda K, t: 0.75 + 0.25 * smooth(0, 0.004, t), ed=lambda K, t: 1 - t / 0.0032,
                   disp=lambda Q, k, n, t: Q + np.c_[0 * t, -0.35 * np.clip(t, 0, 1), 0 * t])

    # ---- siatki pomocnicze
    def sheet(self, P, slot, fab, uv=None, W=None, closed=True, twosided=False, sh=1.0, up=None, lod=((1, 1), (2, 2), (4, 4)), bone=HEAD, ed=None, inside=None, out=False):
        nv, nu = P.shape[:2]
        N = grid_normals(P, closed)
        c = P[:, :-1].mean((0, 1))
        ref = (N * (P - inside)).sum() * (1 if out else -1) if inside is not None else (N * (P - c)).sum() if up is None else (N[up[0]] * [0, up[1], 0]).sum()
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

    def cover(self, P, y0, m=0.0065):
        """odsuwa główkę czapki od czaszki i włosów (każda głowa jest inna, a włosy nie mogą przebijać materiału)"""
        O, rad = self.skull()
        v = P - O
        d = np.linalg.norm(v, axis=2, keepdims=True)
        u = v / d
        miss = np.clip(rad(u) + m - d[..., 0], 0, 0.03) * smooth(y0 + 0.002, y0 + 0.016, P[..., 1])
        top = miss[-1].max()  # denko zostaje gładkie
        return P + u * miss[..., None] * 0.35 + np.array([0, 1.0, 0]) * np.maximum(miss * 0.8, top * smooth(y0 + 0.003, y0 + 0.026, P[..., 1]))[..., None]

    def hat(self, kind, tilt=(0.0, 0.0), navy=False):
        ye = self.eye[1]
        yl = ye + 0.0325
        a, b, cz = self.hatfit(yl)
        yf = lambda c: ye + 0.0250 + 0.0030 * c - 0.0045 * np.clip(-c, 0, 1)  # kapelusz siedzi nisko: z przodu tuż nad brwiami, z tyłu niżej, na potylicy
        a, b = a + 0.0046, b + 0.0046
        n0 = self.o.n
        th = np.linspace(0, TAU, 49)
        S, C = np.sin(th), np.cos(th)
        ring = lambda k, y, dx=0.0, dz=0.0: np.stack([S * (a * k + dx), np.broadcast_to(y, S.shape), cz + C * (b * k + dz)], 1)
        if kind == 'fedora':
            H = 0.0535
            yl = yf(C)
            v = np.r_[np.linspace(0, 0.80, 9), 0.88, 0.94, 0.985, 1.0]
            taper = lambda q: 1.0 - 0.055 * q - 0.115 * q ** 2.2
            rows = [ring(taper(q), yl + H * q) for q in v]
            last = rows[-1]
            for q in (0.93, 0.80, 0.60, 0.35, 0.02):  # denko
                r = last.copy(); r[:, 0] *= q; r[:, 2] = cz + (r[:, 2] - cz) * q
                r[:, 1] = r[:, 1] * q ** 0.5 + r[:, 1].mean() * (1 - q ** 0.5) + 0.0045 * np.sqrt(max(0, 1 - q ** 2))
                rows.append(r)
            P = np.array(rows)
            x, z = P[..., 0], P[..., 2] - cz
            hh = P[..., 1] - yl
            up = smooth(0.018, H, hh)
            P[..., 1] -= 0.0165 * gauss(x, 0.015) * smooth(-0.075, -0.02, z) * up * (0.75 + 0.35 * smooth(-0.02, 0.05, z))  # wgniecenie wzdłuż
            P[..., 1] += 0.0050 * smooth(0.0, 0.06, z) * up
            pin = gauss(z - 0.043, 0.022) * smooth(0.020, 0.048, hh)  # szczypnięcia z przodu
            P[..., 0] *= 1 - 0.30 * pin
            P = self.cover(P, yl - 0.002, 0.0055)
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)), uv=np.stack([th * 0.07 * np.ones((len(P), 1)), P[..., 1] + 0 * th], 2))
            w = np.r_[-0.03, np.linspace(0, 1, 7), 1.02]
            Lb = 0.0255 + 0.0030 * np.abs(S) + 0.0015 * np.clip(C, 0, 1)
            Y = lambda q: yl + 0.0005 + (0.0085 * np.abs(S) ** 2.2 - 0.0115 * np.clip(C, 0, 1) ** 1.6 + 0.0075 * np.clip(-C, 0, 1) ** 2) * np.clip(q, 0, 1) ** 1.35
            up_ = np.array([np.stack([S * (a + Lb * q), Y(q) + 0.0011 * (0 if q > 1 else 1), cz + C * (b + Lb * q)], 1) for q in w])
            dn = np.array([np.stack([S * (a + Lb * q), Y(q) - 0.0011 * (0 if q > 1 else 1), cz + C * (b + Lb * q)], 1) for q in w[::-1]])
            self.sheet(up_, HATC, F_MAIN, up=(4, 1), lod=((1, 1), (2, 2), (3, 6)))
            self.sheet(dn, HATC, F_MAIN, up=(4, -1), lod=((1, 1), (2, 2), (3, 6)), sh=0.62)
            bd = np.array([ring(taper(q / H), yl + q, 0.0016, 0.0016) for q in (0.0006, 0.0010, 0.0150, 0.0154)])
            bd[0] = ring(1.0, yl + 0.0006); bd[3] = ring(taper(0.0154 / H), yl + 0.0154)
            self.sheet(bd, BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            yl = float(yf(0.0))
            xk = a + 0.0022  # kokardka z lewej
            for d in (1, -1):
                self.ball((xk, yl + 0.009, cz - 0.004 + d * 0.0075), (0.0026, 0.0070, 0.0078), BANDC, F_FINE, 8)
        elif kind == 'cap':
            if navy:
                R = [(1.0, 0), (1.015, 0.020), (1.23, 0.030), (1.25, 0.034), (1.16, 0.0385), (0.8, 0.0405), (0.02, 0.0415)]
                self.sheet(self.cover(np.array([ring(k, yl - 0.002 + y) for k, y in R]), yl), HATC, F_MAIN, lod=((1, 1), (1, 2), (2, 6)))
                self.visor(a, b, cz, yl - 0.001, 0.030, 0.0145, BLACK, F_LEATHER)
                self.sheet(np.array([ring(1.0, yl - 0.001 + y, 0.0012, 0.0012) for y in (0, 0.0035)]), METAL, F_METAL, lod=((1, 1), None, None))
                self.ball((0, yl + 0.013, cz + b + 0.0018), (0.0075, 0.0080, 0.0022), METAL, F_METAL, 10)
            else:  # kaszkiet z ośmiu klinów, miękko opadający na daszek
                v = np.linspace(0, 1, 14)
                rows = []
                for q in v:
                    ph = q * np.pi * 0.5
                    if q < 0.26:
                        e = q / 0.26
                        k, y = 1.0 + 0.205 * np.sin(e * np.pi / 2), 0.010 * e ** 1.5
                    else:
                        e = (q - 0.26) / 0.74 * np.pi / 2
                        k, y = 1.205 * max(0.0, np.cos(e)) ** 0.80 + 0.004, 0.010 + 0.0205 * np.sin(e) ** 0.9
                    k = k * (1 - 0.020 * np.exp(-((((th * 4 / np.pi + 0.5) % 1) - 0.5) / 0.09) ** 2) * min(1, q * 3))  # szwy klinów
                    k = k + 0.012 * np.sin(3 * th + 1.1 + 2 * q) * np.sin(np.pi * q) + 0.008 * np.sin(7 * th + 5 * q) * np.sin(np.pi * q)  # miękkie załamania
                    r = np.stack([S * a * k, np.full_like(S, yl - 0.004 + y), cz + C * b * k], 1)
                    rows.append(r)
                    del ph
                P = np.array(rows)
                z = P[..., 2] - cz
                lift = smooth(yl, yl + 0.02, P[..., 1])
                P[..., 2] += 0.013 * lift * smooth(-0.05, 0.07, z)  # główka zsuwa się na daszek
                P[..., 1] -= (0.0120 * smooth(0.02, 0.085, z) + 0.005 * smooth(0.02, 0.08, np.abs(P[..., 0]))) * lift
                P = self.cover(P, yl, 0.0040)
                low = lambda z: 0.0070 * smooth(0.0, -0.075, z) + 0.0030  # z tyłu niżej, na potylicy
                P[..., 1] -= low(P[..., 2] - cz) * (1 - 0.6 * lift)
                self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
                self.sheet(np.array([ring(1.0, yl - 0.0075 + y - low(C * b), 0.0008, 0.0008) for y in (0, 0.0085)]), HATC, F_MAIN, lod=((1, 1), (1, 2), None), sh=0.85)
                self.visor(a, b, cz, yl - 0.0070, 0.030, 0.0100, HATC, F_MAIN)
                self.ball((0, P[-1, :, 1].mean() - 0.0002, P[-1, :, 2].mean()), (0.0048, 0.0026, 0.0048), HATC, F_MAIN, 8)
        elif kind == 'police':
            R = [(1.0, 0), (1.004, 0.0100), (1.09, 0.0132), (1.25, 0.0190), (1.285, 0.0212), (1.265, 0.0236), (1.12, 0.0252), (0.80, 0.0262), (0.02, 0.0266)]  # otok, szeroki talerz i miękko napięty wierzch
            P = np.array([ring(k, yl - 0.002 + y) for k, y in R])
            P[2:, :, 1] += 0.0100 * smooth(-0.05, 0.09, P[2:, :, 2] - cz)
            P = self.cover(P, yl, 0.0045)
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (1, 2), (2, 6)))
            self.visor(a, b, cz, yl - 0.001, 0.029, 0.0175, BLACK, F_LEATHER)
            self.sheet(np.array([ring(1.0, yl - 0.001 + y, 0.0014, 0.0014) for y in (0, 0.0045)]), BLACK, F_LEATHER, lod=((1, 1), None, None))
            z = cz + b
            star = []
            an = np.linspace(0, TAU, 17)
            rr = 0.0088 * (0.90 + 0.10 * np.cos(an * 6))
            for f, o in ((1.0, 0.0006), (0.9, 0.0030), (0.5, 0.0040), (0.0, 0.0048)):
                star.append(np.stack([np.sin(an) * rr * f, yl + 0.0150 + np.cos(an) * rr * 1.18 * f, z + o + 0.0045 + 0.0062 * np.cos(an) * f], 1))
            self.sheet(np.array(star), METAL, F_METAL, lod=((1, 1), (1, 2), None))
        elif kind == 'kolej':  # czapka tramwajarza: prosty otok, płaski wierzch lekko pochylony do przodu, daszek i blaszka z numerem
            R = [(1.0, 0), (1.004, 0.0100), (0.995, 0.0200), (0.985, 0.0285), (1.005, 0.0302), (0.985, 0.0318), (0.80, 0.0326), (0.02, 0.0328)]
            P = np.array([ring(k, yl - 0.002 + y) for k, y in R])
            P[2:, :, 1] -= 0.0055 * smooth(-0.05, 0.09, P[2:, :, 2] - cz)
            P = self.cover(P, yl, 0.0045)
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (1, 2), (2, 6)))
            self.visor(a, b, cz, yl - 0.001, 0.027, 0.0150, BLACK, F_LEATHER)
            self.sheet(np.array([ring(1.0, yl - 0.001 + y, 0.0014, 0.0014) for y in (0, 0.0040)]), BANDC, F_METAL, lod=((1, 1), None, None))
            z, x, y = cz + b, np.linspace(-1, 1, 7) * 0.0125, yl + 0.0125
            pl = [np.stack([x * f, np.full_like(x, y + s * 0.0045 * f), z + o + 0.0040 - (x * f) ** 2 * 6.5], 1) for s, f, o in ((-1, 1, 0.0002), (-1, 0.96, 0.0016), (1, 0.96, 0.0016), (1, 1, 0.0002))]
            self.sheet(np.array(pl), METAL, F_METAL, lod=((1, 1), (1, 2), None))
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
            yl2 = ye + 0.020
            a2, b2, cz2 = self.hatfit(ye + 0.026)
            a2, b2, cz2 = a2 + 0.0085, b2 + 0.0080, cz2 - 0.002
            sl = lambda S_, C_: 0.0040 * C_ - 0.0085 * S_  # przekrzywiony na jedną stronę, jak nosiło się w 1933
            rows = []
            for q in np.linspace(0, 1, 15):
                e = q * np.pi / 2
                k = np.cos(e) ** 0.62 + 0.003
                fold = 1 - 0.030 * np.sin(2 * e) * gauss(th - 1.1, 0.35) + 0.016 * np.sin(2 * e) * gauss(th - 1.75, 0.30)  # miękka fałda filcu
                rows.append(np.stack([S * a2 * k * fold - 0.004 * np.sin(e), yl2 + sl(S, C) * (1 - q * q) + 0.0500 * np.sin(e) ** 1.05, cz2 - 0.004 * np.sin(e) + C * b2 * k * fold], 1))
            self.sheet(np.array(rows), HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
            w = np.linspace(0, 1, 6)
            fl = 0.0085 + 0.0060 * np.clip(C, 0, 1) - 0.0045 * np.clip(-C, 0, 1) + 0.0030 * np.clip(-S, 0, 1)
            rim = np.array([np.stack([S * (a2 + fl * q), yl2 + sl(S, C) - (0.0065 + 0.0025 * C) * q ** 1.3, cz2 + C * (b2 + fl * q)], 1) for q in w])
            self.sheet(rim, HATC, F_MAIN, up=(3, 1), lod=((1, 1), (1, 2), (5, 6)))
            self.sheet(rim - [0, 0.0012, 0], HATC, F_MAIN, up=(3, -1), lod=((1, 1), (1, 2), None), sh=0.6)
            bd = np.array([np.stack([S * (a2 + d), yl2 + sl(S, C) + y, cz2 + C * (b2 + d)], 1) for y, d in ((0.0005, 0.0002), (0.0015, 0.0016), (0.0125, 0.0010), (0.0135, -0.0004))])
            self.sheet(bd, BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            yk = yl2 + 0.008 + sl(0.93, 0.38)
            for k in range(5):  # kwiat przy wstążce
                an = k * TAU / 5
                self.ball((a2 * 0.93 + 0.003, yk + 0.0058 * np.sin(an), cz2 + b2 * 0.38 + 0.0058 * np.cos(an)), (0.0030, 0.0043, 0.0043), BANDC, F_FINE, 6)
            self.ball((a2 * 0.93 + 0.0062, yk, cz2 + b2 * 0.38), 0.0030, METAL, F_FINE, 6)
        elif kind in ('bowler', 'brim'):  # melonik; damski kapelusz z rondem
            H, wide, rd = (0.050, 0.0185, 5.0) if kind == 'bowler' else (0.043, 0.0290, 3.2)
            rows = []
            for q in np.linspace(0, 1, 15):
                e = q * np.pi / 2
                rows.append(np.stack([S * a * (1.0 + 0.012 * np.sin(q * np.pi)) * (max(0.0, 1 - np.sin(e) ** rd) ** 0.42 + 0.004), np.full_like(S, yl + H * np.sin(e) ** 1.15), cz + C * b * (max(0.0, 1 - np.sin(e) ** rd) ** 0.42 + 0.004)], 1))
            P = np.array(rows)
            if kind == 'brim':
                f = smooth(yl + 0.012, yl + 0.040, P[..., 1])  # miękki filc: niska, okrągła główka z jedną fałdą, zsunięta na bok
                P[..., 0] -= 0.005 * f
                P[..., 1] -= (0.0045 * gauss(P[..., 0] - 0.020, 0.020) + 0.0030 * np.sin(2 * th + 0.6) * smooth(1.0, 0.5, f)) * f
            self.sheet(P, HATC, F_MAIN, lod=((1, 1), (2, 2), (4, 6)))
            w = np.r_[-0.03, np.linspace(0, 1, 7), 1.02]
            if kind == 'bowler':
                Y = lambda q: yl + 0.0005 + (0.0125 * np.abs(S) ** 2.0 - 0.0040 * np.abs(C) ** 1.5) * np.clip(q, 0, 1) ** 1.8
            else:
                Y = lambda q: yl + 0.0005 + (0.0115 * smooth(-0.1, 0.9, S) - 0.0085 * smooth(0.0, 1.0, -S) - 0.0030 * np.clip(C, 0, 1) + 0.0060 * np.clip(-C, 0, 1) + 0.0016 * np.sin(5 * th + 0.8)) * np.clip(q, 0, 1) ** 1.7  # rondo zawinięte nad kwiatem, opuszczone po drugiej stronie
            up_ = np.array([np.stack([S * (a + wide * q), Y(q) + 0.0011 * (0 if q > 1 else 1), cz + C * (b + wide * q)], 1) for q in w])
            dn = np.array([np.stack([S * (a + wide * q), Y(q) - 0.0011 * (0 if q > 1 else 1), cz + C * (b + wide * q)], 1) for q in w[::-1]])
            self.sheet(up_, HATC, F_MAIN, up=(4, 1), lod=((1, 1), (2, 2), (3, 6)))
            self.sheet(dn, HATC, F_MAIN, up=(4, -1), lod=((1, 1), (2, 2), (3, 6)), sh=0.62)
            self.sheet(np.array([ring(1.004, yl + y, d, d) for y, d in ((0.0006, 0.0002), (0.0012, 0.0016), (0.0130, 0.0016), (0.0138, 0.0002))]), BANDC, F_FINE, lod=((1, 1), (1, 2), (3, 6)))
            if kind == 'brim':
                for q, (an, h, s) in enumerate(((0.98, 0.0135, 1.0), (1.26, 0.0105, 0.85), (0.74, 0.0085, 0.72))):  # róże z filcu przy wstążce
                    c0 = np.array([np.sin(an) * (a + 0.0045), yl + h, cz + np.cos(an) * (b + 0.0045)])
                    o = np.array([np.sin(an), 0.25, np.cos(an)]); o /= np.linalg.norm(o)
                    u = np.cross([0, 1, 0], o); u /= np.linalg.norm(u); w_ = np.cross(o, u)
                    for n_, R_, z_, pet in ((6, 0.0062, 0.0, 0.0044), (4, 0.0032, 0.0022, 0.0036)):
                        for k in range(n_):
                            x = k * TAU / n_ + q + z_ * 200
                            self.ball(c0 + (u * np.cos(x) + w_ * np.sin(x)) * R_ * s + o * z_ * s, pet * s, BANDC, F_FINE, 6, sh=0.85 + 0.15 * (k & 1))
                    self.ball(c0 + o * 0.0044 * s, 0.0026 * s, BANDC, F_FINE, 6, sh=0.7)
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
