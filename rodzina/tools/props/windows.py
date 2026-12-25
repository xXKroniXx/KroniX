"""Witryny sklepowe: 16 wystaw ułożonych z modeli 3D (Poly Haven, CC0) i prostych brył, wypalonych śledzeniem promieni.
python3 -I windows.py KATALOG_MODELI [podglad] [numery...] -> ../../assets/scans/wit_NN_{c,n}.jpg (512 x 512, 1 okno = 1.4 x 1.4 m)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'people')]
import numpy as np
from multiprocessing import Pool
from PIL import Image

import gltf
import rt

SRC = sys.argv[1] if len(sys.argv) > 1 else ''
SC = os.path.join(HERE, '..', '..', 'assets', 'scans')
W, D = 1.44, 0.62  # szerokość okna i głębokość wystawy w metrach


def mat(col=(1, 1, 1), rough=0.6, metal=0.0, scan=None):
    m = gltf.Mat('m'); m.factor = np.array([*col, 1.0], float); m.rough, m.metal = rough, metal
    if scan:
        m.col, m.nrm, m.rgb_rough = f'{SC}/{scan}_c.jpg', f'{SC}/{scan}_n.jpg', 1
    return m


def rgb(h, k=1.0):
    return tuple((np.array([h >> 16 & 255, h >> 8 & 255, h & 255]) / 255) ** 2.2 * k)


def box(x0, y0, z0, x1, y1, z1, m, uv=1.0):
    P, N, U, F = [], [], [], []
    for ax in range(3):
        for s in (0, 1):
            a, b = [(1, 2), (2, 0), (0, 1)][ax]
            lo, hi = np.array([x0, y0, z0]), np.array([x1, y1, z1]); q = []
            for i, j in ((0, 0), (1, 0), (1, 1), (0, 1)):
                p = lo.copy(); p[ax] = (hi if s else lo)[ax]; p[a] = (hi if i else lo)[a]; p[b] = (hi if j else lo)[b]; q.append(p)
            n = np.zeros(3); n[ax] = 1 if s else -1; k = len(P) * 1
            P += q; N += [n] * 4; U += [((p[a] if ax != 0 else p[2]) * uv, (p[b] if ax != 2 else p[1]) * uv) if ax != 0 else (p[2] * uv, p[1] * uv) for p in q]
            F += [[k, k + 1, k + 2], [k, k + 2, k + 3]] if s else [[k, k + 2, k + 1], [k, k + 3, k + 2]]
    return [gltf.Mesh(np.array(P, float), np.array(N, float), np.array(U, float), np.array(F), m, 'b')]


def lathe(prof, m, seg=40, uv=(1, 1), wob=0.0, seed=0):
    """bryła obrotowa z profilu [(promień, wysokość)...]"""
    pr = np.array(prof, float); n = len(pr); a = np.arange(seg + 1) / seg * 2 * np.pi
    r = pr[:, 0][:, None] * (1 + wob * (np.sin(a * 3 + seed) * 0.5 + np.sin(a * 5 + seed * 2 + pr[:, 1][:, None] * 30) * 0.5))
    P = np.stack([r * np.cos(a), np.repeat(pr[:, 1][:, None], seg + 1, 1), r * np.sin(a)], -1)
    t = np.gradient(pr, axis=0); nn = np.stack([t[:, 1], -t[:, 0]], 1); nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
    N = np.stack([nn[:, :1] * np.cos(a), np.repeat(nn[:, 1:], seg + 1, 1), nn[:, :1] * np.sin(a)], -1)
    U = np.stack(np.broadcast_arrays(a / 6.2832 * uv[0], np.linspace(1, 0, n)[:, None] * uv[1]), -1)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(seg), indexing='ij'); k = (i * (seg + 1) + j).ravel()
    F = np.r_[np.c_[k, k + seg + 1, k + seg + 2], np.c_[k, k + seg + 2, k + 1]]
    return [gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2), F, m, 'l')]


def ball(rx, ry, rz, m, n=20):
    a = np.linspace(-np.pi / 2, np.pi / 2, n)
    q = lathe(np.c_[np.cos(a) + 1e-4, np.sin(a)], m, 28)
    for g in q:
        g.P = g.P * [rx, ry, rz] + [0, ry, 0]; g.N = g.N / [rx, ry, rz]; g.N /= np.linalg.norm(g.N, axis=1, keepdims=True)
    return q


_c = {}


def model(name):
    if name not in _c:
        _c[name] = gltf.load(f'{SRC}/{name}')
    return _c[name]


def variants(name):
    """rozdziela plik z kilkoma egzemplarzami ułożonymi obok siebie (rozłączne w rzucie z góry)"""
    k = ('v', name)
    if k not in _c:
        g = []
        for m in model(name):
            lo, hi = m.P.min(0)[[0, 2]], m.P.max(0)[[0, 2]]; hit = [q for q in g if (lo < q[1] + 0.002).all() and (hi > q[0] - 0.002).all()]
            for q in hit:
                lo, hi = np.minimum(lo, q[0]), np.maximum(hi, q[1])
            g = [q for q in g if not any(q is h for h in hit)]
            g.append((lo, hi, sum((q[2] for q in hit), []) + [m]))
        _c[k] = [q[2] for q in sorted(g, key=lambda q: (q[0][0], q[0][1]))]
    return _c[k]


class Win:
    def __init__(self, seed, floor='oak_veneer_01', back=(0.10, 0.03, 0.03), kind='zaslona', fl=(1, 1, 1)):
        self.sc, self.rng = rt.Scene(), np.random.default_rng(seed)
        self.add(box(-W, -0.05, -D - 0.1, W, 0, 0.0, mat(fl, 0.5, scan=floor), 1.2))
        side = mat(rgb(0x5A4030), 0.6, scan='wood_table_001')
        self.add(box(-W / 2 - 0.06, 0, -D - 0.1, -W / 2, W, 0, side)); self.add(box(W / 2, 0, -D - 0.1, W / 2 + 0.06, W, 0, side))
        self.add(box(-W, W, -D - 0.1, W, W + 0.05, 0, side))
        if kind == 'zaslona':  # aksamit w fałdach
            x = np.linspace(-W / 2, W / 2, 260); y = np.linspace(0, W, 12); X, Y = np.meshgrid(x, y)
            ph = X * 44 + 1.3 * np.sin(X * 9 + seed); Z = -D + 0.035 * np.sin(ph) * (0.75 + 0.35 * (1 - Y / W)) + 0.012 * np.sin(X * 97)
            P = np.stack([X, Y, Z], -1); dx, dy = np.gradient(P, axis=1), np.gradient(P, axis=0); N = np.cross(dx, dy); N /= np.linalg.norm(N, axis=2, keepdims=True)
            i, j = np.meshgrid(np.arange(11), np.arange(259), indexing='ij'); k = (i * 260 + j).ravel()
            self.add([gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.stack([X * 2, Y * 2], -1).reshape(-1, 2), np.r_[np.c_[k, k + 1, k + 261], np.c_[k, k + 261, k + 260]], mat(back, 0.85), 'z')])
        else:
            self.add(box(-W, 0, -D - 0.05, W, W, -D, mat(back, 0.7, scan=kind if kind != 'plyta' else 'oak_veneer_01'), 0.9))
        lamp = np.array([1, 0.84, 0.62])
        self.lights = [((-0.42, W - 0.06, -0.04), 0.05, lamp * 1.7), ((0.42, W - 0.06, -0.04), 0.05, lamp * 1.7), ((0, 0.75, 0.55), 0.20, lamp * 0.55)]
        self.amb = np.array([0.92, 0.95, 1.0]) * 0.95

    def add(self, ms, x=0, y=0, z=0, yaw=0, s=1.0, tint=(1, 1, 1), pitch=0, roll=0, base=False, tilt=None):
        """base: środek w rzucie na (x,z), spód na y (dla modeli z plików)"""
        cy, sy, cp, sp, cr, sr = np.cos(yaw), np.sin(yaw), np.cos(pitch), np.sin(pitch), np.cos(roll), np.sin(roll)
        R = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]]) @ np.array([[cr, -sr, 0], [sr, cr, 0], [0, 0, 1]])
        M = np.eye(4); M[:3, :3] = R * np.array(s)
        t = np.array([x, y, z], float)
        if base:
            P = np.concatenate([m.P for m in ms]); P0 = (P.min(0) + P.max(0)) / 2
            Q = (P - P0) @ M[:3, :3].T; t = t - M[:3, :3] @ P0 + [0, -Q[:, 1].min(), 0]
        zm = max((m.P @ M[:3, :3].T)[:, 2].max() for m in ms) + t[2]
        if base and zm > -0.012:  # nic nie wystaje przez szybę
            t[2] -= zm + 0.012
        M[:3, 3] = t
        self.sc.add(ms, M, tint)
        return self

    def put(self, name, x, z, y=0.0, yaw=0.0, s=1.0, v=None, h=None, **k):
        """model z pliku; h = zadana wysokość w metrach; v = numer egzemplarza"""
        ms = model(name) if v is None else variants(name)[v % len(variants(name))]
        if h:
            P = np.concatenate([m.P for m in ms]); s = h / np.ptp(P[:, 1])
        return self.add(ms, x, y, z, yaw, s, base=True, **k)

    def shelf(self, y, z0=-D, z1=-0.22, glass=False, th=0.022, x0=-W / 2, x1=W / 2):
        return self.add(box(x0, y - th, z0, x1, y, z1, mat((0.75, 0.80, 0.78), 0.08) if glass else mat((0.8, 0.7, 0.6), 0.5, scan='wood_table_001'), 1.4))

    def step(self, x0, x1, y, z0, z1, m):
        return self.add(box(x0, 0, z0, x1, y, z1, m, 2))

    def render(self, n, passes, seed):
        """obraz i głębia (0 szyba .. 1 tło) widziane oczami przechodnia: z 2.35 m, 16 cm nad środkiem okna"""
        sc = self.sc.done(); rng = np.random.default_rng(seed); acc = {k: np.zeros((n * n, 3)) for k in 'canp'}
        eye = np.array([0, W / 2 + 0.16, 2.35]); amb = self.amb
        sky = lambda d: np.where(d[:, 2:3] > 0, amb * (0.75 + 0.5 * np.abs(d[:, 1:2])), amb * 0.05)
        for i in range(passes + 1):
            j = rng.random((n, n, 2)) if i else np.full((n, n, 2), 0.5)  # przebieg zerowy: głębia ze środków pikseli
            X = ((np.arange(n)[None] + j[..., 0]) / n - 0.5) * W; Y = (1 - (np.arange(n)[:, None] + j[..., 1]) / n) * W
            d = np.stack([X, Y, np.zeros_like(X)], -1).reshape(-1, 3) - eye; o = eye + d * 0.999; d /= np.linalg.norm(d, axis=1, keepdims=True)
            aux = {}; c, _ = rt.shade(sc, o, d, self.lights, sky, 1, rng, 1, 0.0, aux)
            if i == 0:
                z = np.clip(-aux['p'][:, 2] / D, 0, 1).reshape(n, n); continue
            acc['c'] += np.minimum(c, 5); acc['a'] += aux['a']; acc['n'] += aux['n']
        c, a, nn = (acc[k].reshape(n, n, 3) / passes for k in 'can')
        return rt.denoise(c, a, nn, z), z


# ---------------------------------------------------------------- bryły towaru
def bottle(h, r, glass, label=None, kind=0, cap=0x2A1A10):
    p = [(0.001, 0), (r * 0.92, 0), (r, h * 0.03), (r, h * (0.62 if kind == 0 else 0.74)), (r * 0.72, h * (0.70 if kind == 0 else 0.79)), (r * 0.34, h * (0.78 if kind == 0 else 0.84)), (r * 0.30, h * 0.94), (r * 0.36, h * 0.945), (r * 0.36, h * 0.965)]
    q = []
    for a, b in zip(p[:-1], p[1:]):  # ostre załamania profilu
        q += [a, tuple(np.array(a) * 0.97 + np.array(b) * 0.03), tuple(np.array(a) * 0.03 + np.array(b) * 0.97)]
    ms = lathe(q + [p[-1]], mat(rgb(glass), 0.10), 28) + lathe([(0.001, h), (r * 0.33, h * 0.998), (r * 0.33, h * 0.955)][::-1], mat(rgb(cap), 0.6), 18)
    if label is not None:
        ms += lathe([(r * 1.012, h * 0.17), (r * 1.012, h * 0.50)], mat(rgb(label), 0.75), 28) + lathe([(r * 1.016, h * 0.40), (r * 1.016, h * 0.44)], mat(rgb(0x7A2018), 0.7), 28) + lathe([(r * 1.016, h * 0.22), (r * 1.016, h * 0.235)], mat(rgb(0x2A2018), 0.7), 28)
    return ms


def can(h, r, col, band=0xE8DCC0, lid=0.35):
    return lathe([(r, 0), (r, h)], mat(rgb(col), 0.38), 28) + lathe([(r * 1.004, h * 0.3), (r * 1.004, h * 0.68)], mat(rgb(band), 0.45), 28) + lathe([(r * 1.004, h * 0.45), (r * 1.008, h * 0.53)], mat(rgb(col, 0.7), 0.45), 28) + lathe([(r * 1.02, h * 0.985), (r * 1.02, h), (r * 0.9, h), (0.001, h * 0.99)], mat((0.7, 0.68, 0.62), lid, 1.0), 28)


def jar(h, r, col, lid=0xC8A860):
    return lathe([(0.001, 0), (r, 0.002), (r, h * 0.78), (r * 0.8, h * 0.86)], mat(rgb(col), 0.12), 26) + lathe([(r * 0.86, h * 0.84), (r * 0.86, h), (0.001, h)], mat(rgb(lid), 0.35, 0.6), 26)


def loaf(l, r, seed=0, col=0xB87A3C):
    """bochenek: spieczona skórka z nacięciami"""
    n, s = 40, 30; u = np.linspace(-1, 1, n); a = np.linspace(0, 2 * np.pi, s + 1); rng = np.random.default_rng(seed)
    pr = np.sqrt(np.clip(1 - np.abs(u) ** 2.6, 0, 1)); U, A = np.meshgrid(u, a, indexing='ij'); R = r * pr[:, None] * (1 + 0.04 * np.sin(A * 3 + seed + U * 4))
    cut = np.exp(-((((U * 3.2 + np.sin(A) * 0.5 + seed) % 1) - 0.5) / 0.13) ** 2) * (np.sin(A) > 0.35); R = R * (1 - 0.10 * cut)
    P = np.stack([U * l / 2, np.maximum(np.sin(A) * R * 0.85, -r * 0.35) + r * 0.35, np.cos(A) * R], -1); out = []
    dx, da = np.gradient(P, axis=0), np.gradient(P, axis=1); N = np.cross(da, dx); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); N *= np.sign((N * (P - [0, r * 0.35, 0])).sum(2, keepdims=True) + 1e-9)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(s), indexing='ij'); c = cut[:-1, :-1].ravel(); k = (i * (s + 1) + j).ravel(); F = np.r_[np.c_[k, k + 1, k + s + 2], np.c_[k, k + s + 2, k + s + 1]]; cc = np.r_[c, c]
    for m, q in ((mat(rgb(col), 0.62, scan='brown_leather'), cc < 0.4), (mat(rgb(0xE8C890), 0.85), cc >= 0.4)):
        if m.col:
            m.factor[:3] *= 9
        out.append(gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.stack([U * 1.5, A / 6.28 * 1.5], -1).reshape(-1, 2), F[q], m, 'loaf'))
    return out


def salami(l, r, seed, col=0x7A2A20):
    y = np.linspace(0, 1, 24); return lathe(np.c_[r * np.sqrt(np.clip(1 - np.abs(y * 2 - 1) ** 5, 0.01, 1)), y * l], mat(rgb(col), 0.45), 18, wob=0.05, seed=seed) + lathe([(0.004, l), (0.004, l + 0.12)], mat(rgb(0xC8B890), 0.8), 6)


def book(w, h, t, col):
    return box(-t / 2, 0, -w, t / 2, h, 0, mat(rgb(col), 0.55)) + box(-t / 2 * 0.86, 0.004, -w + 0.004, t / 2 * 0.86, h + 0.0005 - 0.004, -0.004, mat(rgb(0xE0D4B8), 0.9)) + sum((box(-t / 2 * 1.01, h * q, -0.001, t / 2 * 1.01, h * q + 0.006, 0.0012, mat(rgb(0xC8A050), 0.35, 0.8)) for q in (0.12, 0.2, 0.8)), [])


def flat_book(w, h, t, col):
    return box(-h / 2, 0, -w / 2, h / 2, t, w / 2, mat(rgb(col), 0.55)) + box(-h / 2 + 0.003, t * 0.1, -w / 2 + 0.003, h / 2 - 0.003, t * 0.9, w / 2 + 0.0008, mat(rgb(0xE0D4B8), 0.9))


def cakestand(r, h, m=None):
    m = m or mat((0.82, 0.82, 0.80), 0.15); return lathe([(r * 0.5, 0), (r * 0.42, 0.012), (r * 0.09, 0.03), (r * 0.09, h - 0.03), (r * 0.3, h - 0.012), (r, h - 0.008), (r * 1.01, h), (0.001, h - 0.002)], m, 36)


def dummy(kind, cols, **kw):
    """manekin krawiecki: strój z tools/people bez głowy, na toczonym stojaku"""
    import tailor as T
    from body import Body
    sex = 0 if kind == 'dress' else 1
    b = Body(sex=sex, old=0.3, muscle=0.55, weight=0.42); t = T.Tailor(b, female=not sex); getattr(T, kind)(t, **kw); o = t.o.done(); F = o.F[0]
    lo = 0.20 if kind == 'dress' else 0.40; y = o.P[F][..., 1]; slot = o.slot[F[:, 0]]; keep = (y.max(1) > lo) & ~np.isin(slot, [T.PANTS, T.SHOES, T.SK])
    dy = -0.14 if kind == 'dress' else -0.28; ms = []
    for s in np.unique(slot[keep]):
        c = cols.get(int(s), cols[-1]); ms.append(gltf.Mesh(o.P * 1.9 + [0, dy, 0], o.N, o.P[:, :2] * 9 + o.P[:, 2:] * 5, F[keep & (slot == s)], mat(rgb(c), 0.85) if isinstance(c, int) else c, 'd'))
    top = max(m.P[m.F].max((0, 1))[1] for m in ms); g = mat(rgb(0x6A3C20), 0.35, scan='oak_veneer_01')
    ms += lathe([(0.001, 0), (0.15, 0.004), (0.14, 0.03), (0.03, 0.05), (0.022, 0.10), (0.022, lo * 1.9 + dy + 0.12)], g, 30) + [gltf.Mesh(q.P + [0, top - 0.02, 0.0], q.N, q.uv, q.F, q.mat, 'n') for q in lathe([(0.052, -0.10), (0.050, 0.0), (0.040, 0.012), (0.012, 0.02), (0.02, 0.035), (0.016, 0.05), (0.001, 0.056)], g, 24)]
    return ms


def hat(col, band=0x1A1412, r=0.155):
    f = mat(rgb(col), 0.9)
    q = lathe([(r * 1.0, 0.012), (r * 0.94, 0.004), (r * 0.60, 0.0), (r * 0.57, 0.01), (r * 0.55, 0.06), (r * 0.50, 0.098), (r * 0.38, 0.112), (r * 0.16, 0.098), (0.001, 0.092)], f, 44) + lathe([(r * 0.575, 0.008), (r * 0.562, 0.035)], mat(rgb(band), 0.5), 44)
    for m in q:
        m.P = m.P * [0.86, 1, 1.05]; m.P[:, 1] += 0.10 * m.P[:, 0] ** 2 * 6 * 0.1
    return q


def shoe(col, seed=0):
    """półbut: przekroje wzdłuż stopy"""
    n, s = 34, 26; u = np.linspace(0, 1, n); a = np.linspace(0, 2 * np.pi, s + 1)
    w = np.interp(u, [0, 0.08, 0.3, 0.45, 0.7, 0.88, 0.97, 1], [0.012, 0.030, 0.033, 0.031, 0.044, 0.040, 0.022, 0.002]); h = np.interp(u, [0, 0.05, 0.28, 0.42, 0.55, 0.75, 0.93, 1], [0.050, 0.088, 0.092, 0.080, 0.060, 0.042, 0.032, 0.010])
    U, A = np.meshgrid(u, a, indexing='ij'); P = np.stack([np.cos(A) * w[:, None], np.maximum(np.sin(A), -0.02) * h[:, None] + 0.012, U * 0.29 - 0.145], -1)
    du, da = np.gradient(P, axis=0), np.gradient(P, axis=1); N = np.cross(da, du); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); N *= np.sign((N * (P - np.stack([0 * U, 0 * U + 0.02, U * 0.29 - 0.145], -1))).sum(2, keepdims=True) + 1e-9)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(s), indexing='ij'); k = (i * (s + 1) + j).ravel(); F = np.r_[np.c_[k, k + 1, k + s + 2], np.c_[k, k + s + 2, k + s + 1]]
    hole = (P.reshape(-1, 3)[F].mean(1)[:, 2] < -0.03) & (P.reshape(-1, 3)[F].mean(1)[:, 1] > 0.085)
    ms = [gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.zeros((P.size // 3, 2)), F[~hole], mat(rgb(col), 0.16), 's'), gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.zeros((P.size // 3, 2)), F[hole], mat((0.02, 0.015, 0.012), 0.9), 's')]
    ms += box(-0.030, 0, -0.140, 0.030, 0.022, -0.075, mat((0.02, 0.015, 0.01), 0.5))
    for q in range(4):
        ms += box(-0.014, 0.0, -0.002, 0.014, 0.003, 0.002, mat((0.02, 0.02, 0.02), 0.6)); m = ms[-1]; m.P = m.P + [0, np.interp(0.40 + q * 0.05, u, h) + 0.0125, 0.29 * (0.40 + q * 0.05) - 0.145]
    return ms


# ---------------------------------------------------------------- wystawy
def konfekcja():
    w = Win(1, back=rgb(0x3A2A22), fl=(0.9, 0.7, 0.55), floor='herringbone_parquet')
    gr, nv, wh = 0x4A4E58, 0x20283A, 0xE8E4DA
    w.add(dummy('suit', {-1: gr, 4: 0x6A1A1E, 5: wh, 8: 0x141414}, three=True), -0.36, 0, -0.32, 0.30)
    w.add(dummy('dress', {-1: 0x5A1C2A, 5: 0xE8D8C0, 8: 0x141414}), 0.40, 0, -0.32, -0.25)
    w.add(hat(0x5A5248), -0.02, 0.30, -0.24, 0.4, pitch=0.35); w.step(-0.13, 0.11, 0.29, -0.36, -0.12, mat(rgb(0x4A2A1A), 0.4, scan='oak_veneer_01'))
    w.add(shoe(0x3A1A0E), -0.10, 0, -0.07, 0.5); w.add(shoe(0x3A1A0E), 0.02, 0, -0.06, 0.4); w.add(hat(0x8A7A5E, 0x3A2A1A), 0.62, 0.0, -0.12, 0.3, pitch=0.2)
    for i, c in enumerate((0x7A8A9A, 0xC8B890, 0x8A3A38)):
        w.add(box(-0.12, 0, -0.09, 0.12, 0.035, 0.09, mat(rgb(c), 0.85)), -0.60, i * 0.036, -0.11, 0.1 * i)
    return w


def delikatesy():
    w = Win(2, back=rgb(0xD8D0BC), kind='white_stucco', floor='marble_01', fl=(1.2, 1.2, 1.2)); r = w.rng
    w.add(box(-W / 2, W - 0.085, -0.36, W / 2, W - 0.07, -0.345, mat((0.7, 0.7, 0.7), 0.3, 1)))
    for k in range(9):
        w.add(salami(0.26 + 0.14 * r.random(), 0.026 + 0.014 * r.random(), k, [0x6A2018, 0x8A3A2A, 0xA8603A, 0x5A1814][k % 4]), -0.62 + k * 0.155, W - 0.60 + 0.06 * r.random(), -0.35)
    w.shelf(0.56, z1=-0.26)
    for k in range(5):
        w.add(jar(0.17, 0.05, [0x8A9A3A, 0xA83A20, 0xC8A030, 0x5A6A2A, 0xD87830][k]), -0.60 + k * 0.125, 0.56, -0.38)
    for i in range(6):
        for j in range(2 - (i % 2 == 9)):
            w.add(can(0.11, 0.038, [0xA8281E, 0x1E4A38, 0xC89020][(i + j) % 3]), 0.10 + i * 0.085, 0.56 + j * 0.111, -0.36, i)
    w.add(lathe([(0.001, 0), (0.17, 0.004), (0.18, 0.05), (0.17, 0.095), (0.001, 0.10)], mat(rgb(0xD8A840), 0.4), 48), -0.44, 0.0, -0.34).add(lathe([(0.001, 0), (0.13, 0.004), (0.135, 0.04), (0.13, 0.075), (0.001, 0.08)], mat(rgb(0xC8A060), 0.45), 48), -0.44, 0.10, -0.34)
    for x, f, n in ((-0.10, 'food_apple_01', 13), (0.24, 'food_pears_asian_01', 0), (0.55, 'lemon', 15)):
        w.put('wicker_basket_01', x, -0.20, s=0.86)
        for k in range(n or 5):
            a = k * 2.4; q = 0.026 * np.sqrt(k); w.put(f, x + np.cos(a) * q * 1.25, -0.20 + np.sin(a) * q, 0.035 + 0.045 * max(0, 1 - k / 9), a, s=1.0 if n else 0.62)
    w.put('bananas', -0.62, -0.13, 0.0, 0.4, v=0, s=1.0); w.put('yellow_onion', -0.30, -0.08, s=1.1); w.put('yellow_onion', -0.23, -0.12, s=1.0, yaw=2)
    return w


def butelki():
    w = Win(3, back=rgb(0x3A4A42), kind='plyta', floor='marble_01'); r = w.rng; G = [0x20401C, 0x4A2408, 0x162A44, 0x6A7A72, 0x40160E, 0x7A5010, 0x2A4A44]
    for y, z in ((0.0, -0.16), (0.42, -0.34), (0.84, -0.44)):
        if y:
            w.shelf(y, z1=z + 0.12)
        for row in range(2 if y == 0 else 1):
            x = -0.64 + row * 0.05
            while x < 0.66:
                h, rr = 0.20 + 0.12 * r.random(), 0.030 + 0.014 * r.random(); g = G[r.integers(7)]
                w.add(bottle(h, rr, g, [0xE8DCC0, 0xD8C8A0, None, 0xE0E0D8][r.integers(4)], r.integers(2), [0x2A1A10, 0x8A7030, 0x6A1A18][r.integers(3)]), x + rr, y, z - row * 0.13 + 0.02 * r.random(), r.random()); x += rr * 2 + 0.018 + 0.03 * r.random()
    w.put('jug_01', 0.45, -0.05, h=0.17); w.put('brass_pot_01', -0.45, -0.06, s=0.5)
    return w


def lombard():
    w = Win(4, back=rgb(0x3A1418), floor='rough_linen', fl=(0.25, 0.05, 0.05)); r = w.rng; st = mat(rgb(0x5A1A20), 0.9)
    w.step(-W / 2, W / 2, 0.18, -D, -0.36, st)
    w.put('Ukulele_01', -0.52, -0.42, 0.18, 0.2, s=1.25, pitch=-0.12); w.put('vintage_radio_transceiver', -0.10, -0.46, 0.18, 0.1, s=0.62); w.put('mantel_clock_01', 0.28, -0.46, 0.18, -0.15, v=0); w.put('brass_vase_01', 0.58, -0.46, 0.18, h=0.52)
    w.put('vintage_suitcase', 0.42, -0.24, 0, -0.2, v=0, s=0.62); w.put('Camera_01', -0.02, -0.20, 0, 0.2, h=0.13); w.put('vintage_binocular', -0.26, -0.20, 0, 0.6, h=0.10)
    w.put('marble_bust_01', -0.56, -0.20, 0, 0.35, h=0.30); w.put('brass_candleholders', 0.13, -0.27, 0, 0, v=1, h=0.26)
    for k in range(4):
        w.put('vintage_pocket_watch', -0.30 + k * 0.12, -0.07, 0.004, 0.3 * k, pitch=-1.35, s=0.8)
    w.shelf(0.92, z1=-0.36); w.put('vintage_oil_lamp', -0.42, -0.48, 0.92, h=0.42); w.put('antique_ceramic_vase_01', 0.0, -0.48, 0.92, h=0.34); w.put('horse_statue_01', 0.42, -0.48, 0.92, 1.2, h=0.30)
    return w


def kwiaty():
    w = Win(5, back=rgb(0x9AA890), kind='grey_plaster', floor='marble_01'); w.step(-W / 2, W / 2, 0.24, -D, -0.34, mat(rgb(0x6A5A44), 0.6, scan='wood_planks_grey'))
    w.put('potted_plant_01', -0.46, -0.46, 0.24, 0.4, h=0.95); w.put('potted_plant_02', 0.02, -0.46, 0.24, 1.0, h=0.62); w.put('calathea_orbifolia_01', 0.48, -0.46, 0.24, 2.0, h=0.66)
    w.put('anthurium_botany_01', -0.24, -0.18, 0, 1.0, h=0.42); w.put('potted_plant_04', 0.10, -0.14, 0, h=0.25); w.put('potted_plant_02', 0.56, -0.16, 0, 3.0, h=0.40)
    w.put('potted_plant_04', -0.60, -0.12, 0, 2, h=0.22)
    for x, c in ((0.33, 0xD83040), (-0.42, 0xF0D048)):  # bukiety
        w.add(lathe([(0.001, 0), (0.05, 0), (0.06, 0.10), (0.045, 0.19), (0.052, 0.21)], mat(rgb(0x8AA0A8), 0.15), 28), x, 0, -0.13)
        for k in range(22):
            a, q = k * 2.4, 0.024 * np.sqrt(k); w.add(ball(0.026, 0.021, 0.026, mat(rgb(c, 0.8 + 0.3 * w.rng.random()), 0.7), 9), x + np.cos(a) * q, 0.27 - q * q * 5 + 0.02 * w.rng.random(), -0.13 + np.sin(a) * q)
            w.add(ball(0.030, 0.006, 0.014, mat(rgb(0x2A5A24), 0.6), 7), x + np.cos(a) * q * 1.5, 0.225 - q * 0.6, -0.13 + np.sin(a) * q * 1.5, a)
    return w


def ksiazki():
    w = Win(6, back=rgb(0x2A3428), kind='plyta', floor='oak_veneer_01'); r = w.rng; C = [0x5A1A1A, 0x1E3A2A, 0x22304E, 0x6A4A1E, 0x3A2A1E, 0x7A6A4A, 0x4A1E38, 0x2A4A50]
    for y in (0.46, 0.86):
        w.shelf(y, z1=-0.30); x = -0.68
        while x < 0.62:
            if r.random() < 0.10:
                x += 0.07; continue
            t = 0.020 + 0.030 * r.random(); w.add(book(0.15, 0.19 + 0.09 * r.random(), t, C[r.integers(8)]), x + t / 2, y, -0.34 - 0.012 * r.random(), 0, roll=0); x += t + 0.002
    w.put('book_encyclopedia_set_01', -0.36, -0.36, 0, 0.0, s=1.1); w.put('marble_bust_01', 0.12, -0.40, 0, -0.3, h=0.40)
    for x, n in ((0.44, 6), (-0.10, 3), (0.62, 2)):
        y = 0
        for k in range(n):
            t = 0.024 + 0.022 * r.random(); w.add(flat_book(0.15, 0.22, t, C[r.integers(8)]), x, y, -0.24 + (0.10 if n < 6 else 0), 0.5 * r.random() - 0.25); y += t
        if n == 6:
            w.put('round_spectacles', x, -0.22, y, 0.5)
    for k in range(3):  # nowości na podstawkach
        w.add(flat_book(0.17, 0.24, 0.03, C[(k * 3) % 8]), -0.52 + k * 0.24, 0.02, -0.10, 0, pitch=1.15, roll=1.5708 * 0)
    return w


def jubiler():
    w = Win(7, back=rgb(0x14182A), floor='rough_linen', fl=(0.05, 0.055, 0.10)); vel = mat(rgb(0x20263E), 0.95); go, si = mat((1.0, 0.70, 0.28), 0.18, 1.0), mat((0.92, 0.92, 0.94), 0.12, 1.0)
    w.step(-W / 2, W / 2, 0.20, -D, -0.40, vel); w.lights.append(((0, 0.95, -0.05), 0.03, np.array([1, 0.9, 0.78]) * 0.55))
    for i, x in enumerate((-0.48, 0.0, 0.48)):  # popiersia z naszyjnikami
        n = np.array([(0.001, 0), (0.10, 0), (0.105, 0.05), (0.13, 0.13), (0.12, 0.19), (0.05, 0.25), (0.042, 0.33), (0.001, 0.335)])
        q = lathe(np.c_[np.interp(np.linspace(0, 7, 40), np.arange(8), n[:, 0]), np.interp(np.linspace(0, 7, 40), np.arange(8), n[:, 1])], vel, 32)
        for m in q:
            m.P = m.P * [1, 1, 0.62]
        w.add(q, x, 0.20, -0.50)
        for k in range(30):
            a = (k / 29 - 0.5) * 2.5; w.add(ball(0.0085, 0.0085, 0.0085, [si, go, mat((0.85, 0.80, 0.74), 0.15)][i], 8), x + np.sin(a) * 0.105, 0.20 + 0.215 - np.cos(a) * 0.115, -0.50 + 0.045 + np.cos(a) * 0.045)
        w.add(ball(0.014, 0.018, 0.010, mat(rgb([0xB01020, 0x1030A0, 0x108040][i]), 0.05), 10), x, 0.20 + 0.075, -0.50 + 0.098)
    for k in range(6):  # pierścionki w pudełkach
        x = -0.55 + k * 0.22; w.add(box(-0.045, 0, -0.045, 0.045, 0.035, 0.045, vel), x, 0, -0.26, 0.1 * k)
        a = np.linspace(0, 6.2832, 25)
        for t in a[:-1]:
            w.add(ball(0.0035, 0.0035, 0.0035, go if k % 2 else si, 6), x + np.cos(t) * 0.014, 0.045 + np.sin(t) * 0.014, -0.26)
        w.add(ball(0.006, 0.006, 0.006, mat((0.9, 0.95, 1.0), 0.03, 1.0), 6), x, 0.056, -0.26)
    for k in range(5):
        w.put('vintage_pocket_watch' if k % 2 else 'pocket_watch', -0.44 + k * 0.22, -0.10, 0.004, 0.2, pitch=-1.2, s=0.85)
    w.put('mantel_clock_01', 0.0, -0.36, 0, 0, v=0, s=0.85); w.put('brass_goblets', -0.56, -0.40, 0.0, v=0, h=0.16); w.put('brass_goblets', 0.56, -0.40, 0.0, v=1, h=0.16)
    return w


def narzedzia():
    w = Win(8, back=rgb(0x8A7250), kind='wood_planks_grey', floor='wood_planks_grey', fl=(0.8, 0.7, 0.6)); z = -D + 0.03; H = dict(z=z)
    w.put('handsaw_wood', -0.40, z, 0.98, 1.5708, s=0.95); w.put('hatchet', 0.10, z, 0.86, 0, h=0.36); w.put('cross_pein_hammer', 0.32, z, 0.90, 0, h=0.32); w.put('pipe_wrench', 0.54, z, 0.86, 0, h=0.38)
    w.put('adjustable_wrench', -0.12, z, 0.92, 0, h=0.26)
    w.shelf(0.60, z1=-0.32); w.put('bench_vice_01', -0.44, -0.44, 0.60, 0.5, h=0.20); w.put('hand_plane_no4', -0.08, -0.44, 0.60, 0.9, s=1.0); w.put('vintage_hand_drill', 0.24, -0.46, 0.60, 0.4, h=0.26); w.put('brass_blowtorch', 0.54, -0.44, 0.60, 0.5, h=0.22)
    for k in range(7):
        w.add(can(0.12, 0.05, [0x1E3A6A, 0xA02818, 0x2A5A38][k % 3]), -0.60 + (k % 4) * 0.115 + (0.0575 if k > 3 else 0), 0.121 if k > 3 else 0, -0.32)
    w.put('measuring_tape_01', 0.10, -0.12, 0, 0.6, s=1.2); w.put('leather_cleaner_can', 0.0, -0.32, 0, 0.3, h=0.15); w.put('screwdriver', 0.02, -0.08, 0, 0.8); w.put('oil_tin', 0.24, -0.28, 0, 0.3, h=0.24)
    w.put('wooden_crate_01', 0.52, -0.26, 0, 0.1, s=0.42)
    return w


def piekarnia():
    w = Win(9, back=rgb(0xE0D0B0), floor='marble_01', fl=(1.2, 1.2, 1.2)); r = w.rng
    w.shelf(0.40, z1=-0.30).shelf(0.80, z1=-0.38)
    for k in range(6):
        w.add(loaf(0.30, 0.060, k, [0xB87A3C, 0x9A5A28, 0xC88A48][k % 3]), -0.58 + k * 0.232, 0.80, -0.49, 1.35 + 0.2 * r.random())
    for k in range(9):
        a, b = k % 5, k // 5; w.put('croissant', -0.58 + a * 0.155 + b * 0.075, -0.42 + 0.02 * r.random(), 0.40 + b * 0.055, 0.3 + 0.4 * r.random(), s=0.88)
    for k in range(8):
        a, b = k % 5, k // 5; w.put('hamburger_buns', 0.24 + a * 0.098 + b * 0.05, -0.42, 0.40 + b * 0.05, k, v=k % 3, s=0.95)
    w.add(cakestand(0.16, 0.14), -0.44, 0, -0.26).put('carrot_cake', -0.44, -0.26, 0.14, s=1.12); w.add(cakestand(0.155, 0.20), 0.02, 0, -0.32).put('strawberry_chocolate_cake', 0.02, -0.32, 0.20, s=1.1)
    w.put('wicker_basket_01', 0.46, -0.24, 0, 0.1, s=1.15)
    for k in range(7):
        w.add(loaf(0.36, 0.034, 20 + k, 0xC08040), 0.34 + k * 0.042, 0.07 + 0.012 * (k % 2), -0.25, 1.5 + 0.12 * r.random(), pitch=0, roll=0.10)
    for k in range(4):
        w.put('croissant', -0.24 + 0.14 * k if k < 2 else 0.12 + 0.12 * (k - 2), -0.08, 0, 0.5 * k, s=0.85)
    return w


def szewc():
    w = Win(10, back=rgb(0x4A2E1E), kind='plyta', floor='oak_veneer_01'); C = [0x2A120A, 0x0E0C0C, 0x5A2A12, 0x7A4420]
    for y, z in ((0.0, -0.14), (0.34, -0.34), (0.70, -0.44)):
        if y:
            w.shelf(y, z1=z + 0.17)
        for k in range(4):
            c = C[(k + int(y * 3)) % 4]
            for s in (-1, 1):
                w.add(shoe(c), -0.52 + k * 0.35 + s * 0.055, y, z, 0.45 + 0.08 * s, s=1.0)
    w.put('leather_cleaner_can', -0.18, -0.10, 0, 0.4, h=0.10); w.put('leather_cleaner_can', 0.17, -0.12, 0, 0.1, h=0.10)
    w.shelf(1.08, z1=-0.36)
    for k in range(6):
        w.add(box(-0.10, 0, -0.14, 0.10, 0.11, 0.10, mat(rgb([0xB89A68, 0x7A2A24, 0x3A4A5A, 0xC8B890][k % 4]), 0.85)), -0.58 + k * 0.23, 1.08, -0.50); k % 2 and w.add(box(-0.10, 0, -0.14, 0.10, 0.11, 0.10, mat(rgb([0x3A4A5A, 0xB89A68, 0x7A2A24][k % 3]), 0.85)), -0.60 + k * 0.23, 1.191, -0.50, 0.06)
    return w


def muzyka():
    w = Win(11, back=rgb(0x2A1A30)); go = mat((1.0, 0.72, 0.32), 0.2, 1.0); wd = mat(rgb(0x8A4A22, 1.3), 0.25, scan='oak_veneer_01')
    # gramofon: skrzynka, płyta, tuba
    w.add(box(-0.19, 0, -0.19, 0.19, 0.17, 0.19, wd, 3), -0.38, 0, -0.32, 0.25); w.add(lathe([(0.001, 0.004), (0.155, 0.004), (0.155, 0)], mat((0.012, 0.012, 0.014), 0.25), 44), -0.38, 0.175, -0.32); w.add(lathe([(0.001, 0.001), (0.045, 0.001), (0.045, 0)], mat(rgb(0xA02018), 0.5), 30), -0.38, 0.180, -0.32)
    y = np.linspace(0, 1, 30); w.add(lathe(np.c_[0.016 + 0.24 * y ** 3.2, y * 0.42], go, 46), -0.42, 0.34, -0.46, 0.45, pitch=0.95); w.add(lathe([(0.013, 0), (0.013, 0.24)], go, 12), -0.42, 0.16, -0.47)
    w.put('Ukulele_01', 0.14, -0.46, 0, 0.15, s=1.55, pitch=-0.10, tint=(1.1, 0.8, 0.55)); w.put('Ukulele_01', 0.50, -0.46, 0, -0.15, s=1.45, pitch=-0.10, tint=(0.55, 0.25, 0.14))
    # trąbka na stojaku i płyty w kopertach
    w.add(lathe(np.c_[0.007 + 0.058 * y ** 5, y * 0.42], go, 30), 0.04, 0.20, -0.20, 1.2, roll=1.3); w.add(lathe([(0.06, 0), (0.006, 0.01), (0.006, 0.19)], go, 16), 0.18, 0, -0.20)
    for k in range(5):
        w.add(box(-0.15, 0, -0.002, 0.15, 0.30, 0.002, mat(rgb([0xC8B080, 0x7A2A24, 0x2A4A5A, 0xD8D0B8, 0x3A2A4A][k]), 0.8)), 0.34 + k * 0.055, 0, -0.10 - 0.035 * k, -0.25, pitch=-0.2); w.add(lathe([(0.045, 0.0), (0.001, 0.0)], mat((0.02, 0.02, 0.02), 0.3), 30), 0.34 + k * 0.055, 0.155, -0.093 - 0.035 * k, -0.25, pitch=1.37)
    for k in range(3):
        w.add(box(-0.105, 0, -0.001, 0.105, 0.28, 0.001, mat(rgb(0xE8DCC0), 0.9)), -0.60 + k * 0.03, 0, -0.10 - 0.03 * k, 0.15, pitch=-0.25)
    return w


def fryzjer():
    w = Win(12, back=rgb(0xC8CCC0), kind='white_stucco', floor='marble_01'); w.put('BarberShopChair_01', -0.30, -0.36, 0, 0.55, h=1.12)
    w.put('ornate_mirror_01', 0.40, -D + 0.04, 0.66, 0, h=0.62); w.shelf(0.56, x0=0.08, x1=0.70, z1=-0.40)
    for k in range(7):
        w.add(bottle(0.13 + 0.05 * (k % 3), 0.024, [0x2A6A4A, 0x6A3A10, 0x20407A, 0x8A8A7A][k % 4], 0xE8E0D0 if k % 2 else None, 1, 0xB89040), 0.15 + k * 0.082, 0.56, -0.48)
    n, s = 80, 48; h = np.linspace(0, 0.62, n); A = np.arange(s + 1) / s * 6.2832; P = np.stack(np.broadcast_arrays(0.055 * np.cos(A), h[:, None], 0.055 * np.sin(A)), -1); N = np.stack(np.broadcast_arrays(np.cos(A), 0 * h[:, None], np.sin(A)), -1)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(s), indexing='ij'); k = (i * (s + 1) + j).ravel(); F = np.r_[np.c_[k, k + s + 1, k + s + 2], np.c_[k, k + s + 2, k + 1]]; ph = ((i / (n - 1) * 2.6 + j / s) % 1).ravel(); ph = np.r_[ph, ph]
    for lo, hi, c in ((0, 0.22, 0xB01818), (0.22, 0.5, 0xE8E8E4), (0.5, 0.72, 0x183080), (0.72, 1, 0xE8E8E4)):
        w.add([gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.zeros((n * (s + 1), 2)), F[(ph >= lo) & (ph < hi)], mat(rgb(c), 0.12), 'slup')], 0.56, 0.12, -0.16)
    cr = mat((0.85, 0.86, 0.88), 0.10, 1.0); w.add(lathe([(0.075, 0), (0.075, 0.06), (0.06, 0.12)], cr, 36), 0.56, 0, -0.16); w.add(lathe([(0.06, 0), (0.072, 0.03), (0.06, 0.09), (0.02, 0.12), (0.001, 0.125)], cr, 36), 0.56, 0.735, -0.16)
    w.add(box(-0.13, 0, -0.09, 0.13, 0.028, 0.09, mat((0.85, 0.85, 0.82), 0.95)), 0.24, 0, -0.18, 0.1).add(box(-0.12, 0, -0.085, 0.12, 0.028, 0.085, mat((0.80, 0.84, 0.86), 0.95)), 0.24, 0.029, -0.18, 0.2)
    return w


def pralnia():
    w = Win(13, back=rgb(0xB8C4C4), kind='white_stucco', floor='marble_01'); r = w.rng; w.shelf(0.44, z1=-0.28).shelf(0.86, z1=-0.38, x0=0.05)
    w.add(dummy('shirt', {-1: 0xECEAE2, 8: 0x202020}, sleeves='long', sus=False), -0.36, 0, -0.30, 0.2)
    for x in (0.18, 0.46):
        for y0 in (0.44, 0.86):
            for k in range(5):
                w.add(box(-0.115, 0, -0.09, 0.115, 0.026, 0.09, mat(rgb([0xF0EEE8, 0xB8C8D8, 0xE8E0D0, 0xD8B8B0][r.integers(4)]), 0.95)), x + 0.01 * r.random(), y0 + k * 0.027, -0.42, 0.08 * r.random())
    for k, (x, z) in enumerate(((0.16, -0.24), (0.44, -0.26), (0.30, -0.12))):  # paczki w szarym papierze
        w.add(box(-0.13, 0, -0.10, 0.13, 0.09, 0.10, mat(rgb(0xA07A4A), 0.9)) + box(-0.131, 0, -0.004, 0.131, 0.0915, 0.004, mat(rgb(0xE8E0C8), 0.9)) + box(-0.004, 0, -0.101, 0.004, 0.0915, 0.101, mat(rgb(0xE8E0C8), 0.9)), x, 0, z, 0.2 * k)
    w.put('wicker_basket_02', -0.02, -0.30, 0, 0.3, v=0, h=0.26); w.add(jar(0.2, 0.055, 0xE0E4E8), -0.62, 0, -0.12)
    return w


def trafika():
    w = Win(14, back=rgb(0x3A2416), kind='plyta', floor='oak_veneer_01'); r = w.rng; w.shelf(0.40, z1=-0.30).shelf(0.80, z1=-0.38)
    P = [0xB02A1E, 0x1E4A2E, 0xD8C8A0, 0x20386A, 0xC89028]
    for y, z in ((0.80, -0.46), (0.40, -0.40)):
        for k in range(11):
            for j in range(1 + r.integers(1, 5)):
                c = P[(k + int(y * 10)) % 5]; w.add(box(-0.045, 0, -0.03, 0.045, 0.042, 0.03, mat(rgb(c), 0.6)) + box(-0.0455, 0.014, -0.0305, 0.0455, 0.028, 0.0305, mat(rgb(0xF0E8D0), 0.6)), -0.60 + k * 0.12, y + j * 0.043, z, 0.05 * r.random())
    for k in range(3):
        w.put('CheeseBox_01', -0.44 + k * 0.03, -0.26, k * 0.112, 0.1 * k, s=1.0)
    for i, (x, rr) in enumerate(((0.0, 0.055), (0.15, 0.05), (0.30, 0.055))):
        w.add(jar(0.20, rr, [0x4A2410, 0x5A3418, 0x3A1C0C][i]), x, 0, -0.30)
    w.put('cigarette_pack', -0.06, -0.10, 0, 0.3, s=1.4); w.put('cigarette_pack', 0.05, -0.08, 0, -0.2, s=1.4); w.put('cigarette_case', 0.20, -0.10, 0, 0.3, s=1.3); w.put('vintage_lighter', 0.34, -0.10, 0, 0.4, s=1.6)
    for k in range(8):  # cygara w otwartym pudełku
        w.add(lathe([(0.001, 0), (0.007, 0.004), (0.0085, 0.03), (0.0085, 0.11), (0.005, 0.13), (0.001, 0.131)], mat(rgb(0x5A2E14), 0.7), 12), 0.50 + k * 0.018, 0.035, -0.08, 0, pitch=-1.5708)
    w.add(box(-0.09, 0, -0.08, 0.09, 0.03, 0.08, mat(rgb(0x9A6A3A), 0.6, scan='oak_veneer_01'), 4), 0.56, 0, -0.145)
    for k in range(4):
        w.add(box(-0.12, 0, -0.08, 0.12, 0.006, 0.08, mat(rgb(0xD8D0BC), 0.95)), -0.55, k * 0.0065, -0.11, 0.05 * k)
    return w


def herbata():
    w = Win(15, back=rgb(0x4A3A24)); r = w.rng; T = [0x8A1E1A, 0x1E3A2E, 0x20202A, 0xB08A30, 0x2A3A6A]
    w.shelf(0.62, z1=-0.36); w.step(-W / 2, W / 2, 0.16, -D, -0.34, mat(rgb(0x6A2018), 0.8))
    for k in range(7):
        w.add(lathe([(0.001, 0), (0.062, 0.001), (0.062, 0.15), (0.05, 0.165), (0.04, 0.17), (0.04, 0.19), (0.001, 0.193)], mat(rgb(T[k % 5]), 0.30), 32) + lathe([(0.0628, 0.045), (0.0628, 0.115)], mat(rgb(0xD8B860), 0.4, 0.5), 32), -0.58 + k * 0.193, 0.62, -0.49)
    w.put('antique_ceramic_vase_01', -0.50, -0.46, 0.16, h=0.40); w.put('ceramic_vase_01', -0.16, -0.46, 0.16, h=0.32, tint=(0.35, 0.6, 0.5)); w.put('vintage_electric_kettle', 0.18, -0.46, 0.16, 0.4, h=0.30); w.put('brass_vase_04', 0.52, -0.46, 0.16, h=0.34)
    w.put('tea_set_01', 0.0, -0.16, 0, 0, s=1.18)
    for x in (-0.52, 0.52):
        w.put('wicker_basket_02', x, -0.26, 0, 0.5, v=0, h=0.15)
    return w


def jadalnia():
    w = Win(16, back=rgb(0x3A1412), floor='herringbone_parquet'); cl = mat((0.74, 0.70, 0.62), 0.9)
    n, s = 30, 160; A = np.arange(s + 1) / s * 6.2832; q = np.linspace(0, 1, n); P = []  # obrus spływający fałdami
    for t in q:
        dr = max(0, t - 0.55) / 0.45; rr = 0.36 * min(1, t / 0.55) + 0.02 * np.sin(min(1, dr * 3) * 1.57); f = dr * 0.030 * np.sin(A * 14 + np.sin(A * 3)); P.append(np.stack([(rr + f) * np.cos(A), np.full(s + 1, 0.50 - 0.46 * dr * (dr > 0)), (rr + f) * 0.66 * np.sin(A)], -1))
    P = np.array(P); dx, da = np.gradient(P, axis=0), np.gradient(P, axis=1); N = np.cross(da, dx); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); i, j = np.meshgrid(np.arange(n - 1), np.arange(s), indexing='ij'); k = (i * (s + 1) + j).ravel()
    w.add([gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), P.reshape(-1, 3)[:, [0, 2]] * 3 + P.reshape(-1, 3)[:, 1:2] * 2, np.r_[np.c_[k, k + 1, k + s + 2], np.c_[k, k + s + 2, k + s + 1]], cl, 'obrus')], -0.16, 0, -0.32)
    pl = mat((0.85, 0.85, 0.82), 0.12); ag = mat((0.9, 0.9, 0.9), 0.15, 1.0); y = 0.502
    for x, z in ((-0.36, -0.28), (0.04, -0.28)):
        w.add(lathe([(0.001, 0.004), (0.06, 0.004), (0.095, 0.014), (0.10, 0.016)][::-1], pl, 36), x, y, z)
        for d in (-0.125, 0.125):
            w.add(box(-0.005, 0, -0.08, 0.005, 0.003, 0.08, ag), x + d, y, z)
        w.add(lathe([(0.032, 0), (0.004, 0.006), (0.004, 0.07), (0.03, 0.10), (0.036, 0.15), (0.032, 0.17)], mat((0.55, 0.60, 0.60), 0.04), 26), x + 0.09, y, z - 0.12)
    w.put('wine_bottles_01', -0.16, -0.40, y, 0.4, v=2); w.put('brass_candleholders', -0.05, -0.34, y, 0.2, v=1, h=0.30); w.put('food_apple_01', -0.20, -0.22, y, s=0.9)
    w.put('painted_wooden_chair_01', 0.36, -0.40, 0, -1.25, h=0.90, tint=(0.24, 0.12, 0.06))
    w.put('standing_chalkboard_01', 0.56, -0.12, 0, -0.35, h=0.62); w.put('potted_plant_04', -0.62, -0.12, 0, h=0.28)
    return w


KINDS = [konfekcja, delikatesy, butelki, lombard, kwiaty, ksiazki, jubiler, narzedzia, piekarnia, szewc, muzyka, fryzjer, pralnia, trafika, herbata, jadalnia]


def job(a):
    try:
        return job1(a)
    except Exception:
        import traceback
        print(KINDS[a[0]].__name__, traceback.format_exc()[-420:], flush=True); return np.zeros((a[1], a[1], 3)), np.zeros((a[1], a[1]))


def job1(a):
    i, n, ps = a
    im, z = KINDS[i]().render(n, ps, i)
    im = rt.tone(im, 1.0); l = im @ [0.3, 0.59, 0.11]
    return l[..., None] + (im - l[..., None]) * 0.84, z  # barwniki z epoki, nie plastik


if __name__ == '__main__':
    pv = 'podglad' in sys.argv; ids = [int(x) for x in sys.argv[2:] if x.isdigit()] or range(16)
    with Pool(4) as p:
        res = p.map(job, [(i, 256 if pv else 512, 4 if pv else 10) for i in ids], 1)
    if pv:
        o = Image.new('RGB', (4 * 300, -(-len(res) // 4) * 300))
        for k, (im, z) in enumerate(res):
            o.paste(Image.fromarray((im * 255).astype(np.uint8)).resize((296, 296)), (k % 4 * 300, k // 4 * 300))
        o.save(os.path.join(SRC, '..', 'win.jpg'), quality=90)
    else:
        for i, (im, z) in zip(ids, res):  # w B leży odwrócona głębia: silnik (MK_DISPLAY) liczy z niej paralaksę
            nr = np.zeros((512, 512, 3)); nr[..., :2] = 0.5; nr[..., 2] = 1 - z
            Image.fromarray((im * 255 + 0.5).astype(np.uint8)).save(f'{SC}/wit_{i:02d}_c.jpg', quality=90, subsampling=0)
            Image.fromarray((nr * 255 + 0.5).astype(np.uint8)).save(f'{SC}/wit_{i:02d}_n.jpg', quality=92, subsampling=0)
