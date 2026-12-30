"""KroniX Engine: układanie tkaniny na postaci przed wydaniem gry (patrz kx_cloth.c). Wynik to zwykła siatka, gra nie liczy już nic.

    from kx_cloth import Sdf, drape
    s = Sdf(punkty, normalne)              # ciało jako gęsta chmura punktów z normalnymi
    P = drape(P0, T, s, osnowa, lv=1.05)   # siatka trójkątów, 5% naddatku długości
"""
import ctypes
import os
import subprocess
import tempfile

import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

_L = None


def _lib():
    global _L
    if _L is None:
        src = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kx_cloth.c')
        so = os.path.join(tempfile.gettempdir(), f'kx_cloth_{int(os.path.getmtime(src))}_{os.getuid()}.so')
        if not os.path.exists(so):
            tmp = f'{so}.{os.getpid()}'
            subprocess.check_call(['gcc', '-O3', '-march=native', '-ffast-math', '-shared', '-fPIC', src, '-o', tmp, '-lm'])
            os.replace(tmp, so)
        _L = ctypes.CDLL(so)
    return _L


class Sdf:
    """pole odległości od powierzchni; ujemne w środku. Chmura musi być gęstsza niż komórka h."""

    def __init__(self, Q, N, h=0.0035, pad=0.026, near=5, soft=0.7, far=0.032):
        lo, hi = Q.min(0) - pad, Q.max(0) + pad
        self.n = np.ceil((hi - lo) / h).astype(int) + 1
        self.o, self.h = lo, h
        # tylko komórki blisko powierzchni: reszta i tak nie dotyka tkaniny
        c = np.zeros(self.n, bool)
        c[tuple(np.clip(np.round((Q - lo) / h).astype(int), 0, self.n - 1).T)] = True
        band = np.flatnonzero(distance_transform_edt(~c) * h < far)
        X = np.stack(np.unravel_index(band, self.n), 1) * h + lo
        d, i = cKDTree(Q).query(X, k=near)
        w = 1 / (d + 0.0015) ** 2
        s = (((X[:, None] - Q[i]) * N[i]).sum(2) * w).sum(1) / w.sum(1)  # odległość od płaszczyzn stycznych, uśredniona
        D = np.full(int(np.prod(self.n)), far * 1.5)
        D[band] = np.sign(s) * np.maximum(np.abs(s), np.where(d[:, 0] > 0.012, d[:, 0] * 0.97, 0))
        self.d = np.ascontiguousarray(gaussian_filter(D.reshape(self.n), soft), np.float32)
        self.g = [np.gradient(self.d, h, axis=k) for k in range(3)]

    def _at(self, a, P):
        P = np.asarray(P, float)
        return map_coordinates(a, ((P - self.o) / self.h).reshape(-1, 3).T, order=1, mode='nearest').reshape(P.shape[:-1])

    def wrap(self, P, off, k=1.0, it=12, inside=False):
        """przykłada punkty do ciała na odstęp off; k: udział 0..1 na punkt; inside: tylko wypycha te, które są za blisko"""
        P = np.array(P, float)
        k = np.broadcast_to(np.asarray(k, float), P.shape[:-1])
        for _ in range(it):
            G = np.stack([self._at(g, P) for g in self.g], -1)
            G /= np.maximum(np.linalg.norm(G, axis=-1, keepdims=True), 1e-6)
            e = off - self(P)
            P += G * (np.maximum(e, 0) if inside else np.clip(e, -0.02, 0.02) * k)[..., None] * 0.7
        return P

    def __call__(self, P):
        return self._at(self.d, P)



def edges(T):
    """krawędzie siatki trójkątów i pary punktów leżących po obu stronach wspólnej krawędzi"""
    E = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    opp = np.concatenate([T[:, 2], T[:, 0], T[:, 1]])
    E = np.sort(E, 1)
    o = np.lexsort((E[:, 1], E[:, 0]))
    E, opp = E[o], opp[o]
    same = (E[1:] == E[:-1]).all(1)
    return E[np.r_[True, ~same]], np.c_[opp[:-1][same], opp[1:][same]]


def drape(P, T, sdf, axis, lu=1.0, lv=1.0, thick=0.0016, pin=None, anc=0.0, g=5.16, stretch=2e-9, bend=4e-7, mu=0.30, damp=0.004, dt=1 / 1500, time=0.6, noise=0.0003, seed=0, floor=-1.0, sdf2=None, sel=None):
    """P: kształt napiętej tkaniny (n, 3), T: trójkąty; axis: kierunek nitki osnowy na punkt; lu, lv: naddatek w poprzek i wzdłuż nitki;
    pin: True = punkt przypięty; anc: siła, z jaką podkład trzyma kształt początkowy (na sekundę), thick: odstęp od ciała;
    sel: punkty, które zderzają się z polem sdf2 zamiast sdf (np. poły płaszcza nie zaczepiają o ręce)"""
    n = len(P)
    full = lambda a: np.broadcast_to(np.asarray(a, float), (n,))
    lu, lv, anc, thick = full(lu), full(lv), full(anc), full(thick)
    E, B = edges(T)

    def rest(E):
        d = P[E[:, 1]] - P[E[:, 0]]
        ax = axis[E].mean(1); ax /= np.maximum(np.linalg.norm(ax, axis=1, keepdims=True), 1e-9)
        a = (d * ax).sum(1)
        c = np.sqrt(np.maximum((d ** 2).sum(1) - a ** 2, 0))
        return np.hypot(a * lv[E].mean(1), c * lu[E].mean(1))
    r = np.random.default_rng(seed)
    o = np.lexsort((P[:, 2], P[:, 0], -P[:, 1]))  # punkty obok siebie leżą obok siebie w pamięci
    inv = np.empty(n, int); inv[o] = np.arange(n)
    f = lambda a: np.ascontiguousarray(a, np.float32)
    ii = lambda a: np.ascontiguousarray(a, np.int32)
    LE, LB = rest(E), rest(B)
    E, B = inv[E], inv[B]
    e, b = np.argsort(E.min(1), kind='stable'), np.argsort(B.min(1), kind='stable')
    fr = np.ones(n) if pin is None else 1.0 - np.asarray(pin, float)
    j = np.zeros((n, 3))
    for _ in range(6):  # szum o fali kilku centymetrów: od niego zaczynają się fałdy
        k = r.normal(size=3); k *= r.uniform(120, 260) / np.linalg.norm(k)
        j += np.sin(P @ k + r.uniform(0, 6.28))[:, None] * r.normal(size=3)
    X = f((P + j * noise * fr[:, None])[o])
    prm = f([g, stretch, bend, mu, damp, dt, int(time / dt), floor])
    pf = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_float))
    pi = lambda a: a.ctypes.data_as(ctypes.POINTER(ctypes.c_int))
    a = [ii(E[e]), f(LE[e]), ii(B[b]), f(LB[b]), f(fr[o]), f((1 - np.exp(-anc * dt))[o]), f(thick[o])]
    q = np.zeros(n, np.uint8) if sel is None else np.ascontiguousarray(np.asarray(sel)[o], np.uint8)
    sd = [(x.d, ii(x.d.shape), f([*x.o, x.h])) for x in (sdf, sdf2 or sdf)]
    _lib().kx_cloth(n, pf(X), len(e), pi(a[0]), pf(a[1]), len(b), pi(a[2]), pf(a[3]), pf(a[4]), pf(a[5]), pf(a[6]),
                    pf(sd[0][0]), pi(sd[0][1]), pf(sd[0][2]), pf(sd[1][0]), pi(sd[1][1]), pf(sd[1][2]), q.ctypes.data_as(ctypes.c_void_p), pf(prm))
    R = np.empty((n, 3)); R[o] = X
    return R
