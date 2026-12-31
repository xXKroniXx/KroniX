"""Meble i rekwizyty ze skanów (Poly Haven, CC0): uproszczona siatka + wypalony kolor, normalne, szorstkość i cień.
python3 -I bake.py KATALOG_MODELI [podglad] [nazwy...] -> ../../assets/props/modele.bin, ../../assets/scans/mebel_NN_{c,n}.jpg
Jednostka gry = 1.9 m, przód mebli przy ścianie = -z."""
import os
import pickle
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'people')]
import fast_simplification
import numpy as np
import trimesh
import xatlas
from multiprocessing import Pool
from PIL import Image, ImageDraw

import gltf
import rt
import windows as W

SC, OUT = W.SC, os.path.join(HERE, '..', '..', 'assets', 'props')
R = 1024  # wypalamy w 1024, zapisujemy 512
TMP = os.path.join(W.SRC, '..', 'wypiek')  # gotowe warstwy
PI = np.pi


# ---------------------------------------------------------------- składanie
def tf(ms, yaw=0.0, s=(1, 1, 1), t=(0, 0, 0), pitch=0.0):
    c, q, cp, sp = np.cos(yaw), np.sin(yaw), np.cos(pitch), np.sin(pitch); s = np.broadcast_to(np.asarray(s, float), 3)
    M = np.array([[c, 0, q], [0, 1, 0], [-q, 0, c]]) @ np.array([[1, 0, 0], [0, cp, -sp], [0, sp, cp]]); out = []
    for m in ms:
        N = (m.N / s) @ M.T; out.append(gltf.Mesh((m.P * s) @ M.T + np.array(t, float), N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9), m.uv, m.F, m.mat, m.name))
    return out


def bb(ms):
    P = np.concatenate([m.P for m in ms]); return P.min(0), P.max(0)


def stand(ms, x=0, y=0, z=0, h=None, yaw=0.0):
    """postaw rzecz na (x, y, z) z zadaną wysokością (metry)"""
    ms = tf(ms, yaw); lo, hi = bb(ms); s = h / (hi[1] - lo[1]) if h else 1.0
    return tf(ms, 0, s, (x - (lo[0] + hi[0]) / 2 * s, y - lo[1] * s, z - (lo[2] + hi[2]) / 2 * s))


def paint(ms, fn):
    """przemalowanie: fn(barwa liniowa Nx3) -> barwa; nakładane przy wypalaniu"""
    out = []
    for m in ms:
        a = gltf.Mat(m.mat.name); a.__dict__.update(m.mat.__dict__); a.fn = fn; out.append(gltf.Mesh(m.P, m.N, m.uv, m.F, a, m.name))
    return out


def fabric(c, lo=0.16, hi=0.34):
    """jasne obicie dostaje kolor, ciemne drewno zostaje"""
    c = np.array(W.rgb(c))

    def fn(a):
        l = a @ [0.3, 0.59, 0.11]; k = np.clip((l - lo) / (hi - lo), 0, 1)[:, None]
        return a * (1 - k) + k * c * (l[:, None] / 0.55)
    return fn


def wood(c, k=1.0):
    c = np.array(W.rgb(c)) * k
    return lambda a: c * (a @ [0.3, 0.59, 0.11])[:, None] / 0.6


def leather(a):
    k = np.clip(2.2 - a[:, :1] / np.maximum(a[:, 2:], 1e-4), 0, 1); return a * (1 - k) + k * a * [2.4, 1.35, 0.9]  # czerń na brąz, drewno zostaje


def shut(m, hx, hz):
    """domknij uchylone drzwi: obrót wokół zawiasu aż skrzydło jest najcieńsze"""
    best = min(np.linspace(-1.2, 1.2, 97), key=lambda a: np.ptp((m.P[:, 0] - hx) * np.sin(a) * -1 + (m.P[:, 2] - hz) * np.cos(a)))
    g = tf([gltf.Mesh(m.P - [hx, 0, hz], m.N, m.uv, m.F, m.mat, m.name)], best)[0]
    g.P = g.P + [hx, 0, hz]
    if abs(g.P[:, 0].mean()) > abs(hx):  # obróciło się na zewnątrz
        g = tf([gltf.Mesh(m.P - [hx, 0, hz], m.N, m.uv, m.F, m.mat, m.name)], best + PI)[0]; g.P = g.P + [hx, 0, hz]
    return g


def sm(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


# maski barwienia: fn(barwa, położenie, nazwa materiału) -> udział części A (obicie, farba, drewno); reszta to część B (rama, okucia, szkło)
LUM = np.array([0.3, 0.59, 0.11])
ALL = lambda c, P, m: np.ones(len(c))
light = lambda a, b: lambda c, P, m: sm(c @ LUM, a, b)
dark = lambda a, b: lambda c, P, m: 1 - sm(c @ LUM, a, b)
blue = lambda c, P, m: sm((c[:, 2] - c[:, 0]) / (c[:, 2] + c[:, 0] + 1e-4), -0.12, 0.06)
green = lambda c, P, m: sm((c[:, 1] - c[:, 0]) / (c[:, 1] + c[:, 0] + 1e-4), -0.06, 0.03)
nie = lambda *t: lambda c, P, m: np.array([not any(q in x for q in t) for x in m], float)
tak = lambda *t: lambda c, P, m: np.array([any(q in x for q in t) for x in m], float)


def src(n, *keep, drop=()):
    return [m for m in W.model(n) if (not keep or any(k in m.name or k in m.mat.name for k in keep)) and not any(k in m.name for k in drop)]


def chair():
    return tf(paint(src('painted_wooden_chair_01'), wood(0x6A4226, 0.62)), PI)


def table():
    cl = W.mat((0.62, 0.57, 0.48), 0.92); n, s, h, r = 26, 96, 0.80, 0.575  # obrus w fałdach na okrągłym stole
    A = np.arange(s + 1) / s * 2 * PI; P = []
    for t in np.linspace(0, 1, n):
        d = max(0, t - 0.6) / 0.4; q = r * min(1, t / 0.6) + 0.015 * np.sin(min(1, d * 3) * PI / 2); f = d * 0.030 * np.sin(A * 11 + 1.3 * np.sin(A * 2))
        P.append(np.stack([(q + f) * np.cos(A), np.full(s + 1, h - 0.30 * d), (q + f) * np.sin(A)], -1))
    P = np.array(P); N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); N[0] = [0, 1, 0]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(s), indexing='ij'); k = (i * (s + 1) + j).ravel()
    ms = [gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), P.reshape(-1, 3)[:, [0, 2]], np.r_[np.c_[k, k + 1, k + s + 2], np.c_[k, k + s + 2, k + s + 1]], cl, 'obrus')]
    ms += tf(src('round_wooden_table_01'), 0, (0.62, 0.77, 0.62)); pl, ag = W.mat((0.80, 0.79, 0.75), 0.15), W.mat((0.55, 0.55, 0.55), 0.25)
    for a in (0.0, PI):
        x, z = 0.0, 0.33 * np.cos(a); ms += tf(W.lathe([(0.001, 0.006), (0.075, 0.006), (0.115, 0.018), (0.12, 0.016), (0.08, 0.001)][::-1], pl, 32), 0, 1, (x, h, z))
        for d in (-0.15, 0.15):
            ms += tf(W.box(-0.009, 0, -0.095, 0.009, 0.005, 0.095, ag), 0, 1, (x + d, h, z))
        ms += tf(W.lathe([(0.032, 0), (0.030, 0.005), (0.026, 0.02), (0.034, 0.10), (0.031, 0.10), (0.024, 0.03), (0.001, 0.028)], W.mat((0.42, 0.46, 0.46), 0.05), 20), 0, 1, (0.20 * np.cos(a), h, z * 0.45))
    ms += stand(W.bottle(0.30, 0.038, 0x1C3A1A, 0xE0D4B8, 1), -0.13, h, 0.05); ms += stand(src('brass_candleholders')[:0] or W.variants('brass_candleholders')[1], 0.02, h, 0.0, h=0.24)
    ms += tf(W.lathe([(0.001, 0.006), (0.040, 0.006), (0.048, 0.024), (0.055, 0.024), (0.050, 0)][::-1], W.mat(W.rgb(0x3A4A44), 0.2), 24), 0, 1, (0.20, h, -0.06))
    return ms


def crate():
    ms = []; s, t, b = 0.513, 0.030, 0.115; r = np.random.default_rng(4)

    def plank(p0, p1, k, br):
        m = W.mat(np.array([1.0, 0.82, 0.62]) * br, 0.8, scan='wood_planks_grey'); return W.box(*p0, *p1, m, 0.8)
    for ax in range(3):
        for sg in (-1, 1):
            a, c = [(1, 2), (0, 1), (0, 1)][ax] if ax else (2, 1); a, c = {0: (2, 1), 1: (0, 2), 2: (0, 1)}[ax]
            n = 6
            for i in range(n):  # poszycie
                lo, hi = np.zeros(3), np.zeros(3); u = -s + 2 * s * i / n; lo[c], hi[c] = u + 0.004, u + 2 * s / n - 0.004; lo[a], hi[a] = -s + 0.01, s - 0.01
                e = s - t - 0.012 * r.random(); lo[ax], hi[ax] = sorted((sg * (e - 0.02), sg * e)); ms += plank(lo, hi, 0, 1.25 + 0.5 * r.random())
            for q in (-1, 1):  # rama
                lo, hi = np.zeros(3), np.zeros(3); lo[c], hi[c] = sorted((q * s, q * (s - b))); lo[a], hi[a] = -s, s; lo[ax], hi[ax] = sorted((sg * (s - t), sg * s)); ms += plank(lo, hi, 0, 1.7 + 0.3 * r.random())
                lo, hi = np.zeros(3), np.zeros(3); lo[a], hi[a] = sorted((q * s, q * (s - b))); lo[c], hi[c] = -s + b + 0.003, s - b - 0.003; lo[ax], hi[ax] = sorted((sg * (s - t), sg * s * 0.999)); ms += plank(lo, hi, 0, 1.6 + 0.4 * r.random())
    return tf(ms, 0, 1, (0, s, 0))


def dresser():
    return tf(src('GothicCommode_01'), PI) + stand(src('antique_ceramic_vase_01'), -0.38, 1.205, 0.05, h=0.34) + stand(W.variants('mantel_clock_01')[0], 0.05, 1.205, 0.02, h=0.23, yaw=PI) + stand(W.variants('brass_candleholders')[0], 0.42, 1.205, 0.0, h=0.27)


def wardrobe():
    ms = []
    for m in src('GothicCabinet_01'):
        ms.append(shut(m, np.sign(m.P[:, 0].mean()) * 0.71, 0.43) if 'door' in m.name else m)
    return tf(ms, PI)


def lamp():
    ms = tf(src('hanging_industrial_lamp'), 0, 1)
    for m in ms:  # krótszy łańcuch
        y = m.P[:, 1]; m.P[:, 1] = np.where(y < -0.62, y + 0.42, y * 0.2 / 0.62)
    return ms


def hydrant():
    return [m for m in src('fire_hydrant') if m.P[:, 0].mean() < 0 and np.linalg.norm(np.ptp(m.P, 0)) > 0.14]  # bez łańcuszków


def trash():
    zi = W.mat((0.30, 0.31, 0.32), 0.45); lid = W.lathe([(0.30, 0.0), (0.305, 0.03), (0.29, 0.035), (0.20, 0.065), (0.06, 0.085), (0.001, 0.088)], zi, 44) + tf(W.lathe([(0.012, -0.07), (0.016, 0), (0.012, 0.07)], zi, 10), 0, 1, (0, 0.115, 0), PI / 2) + W.box(-0.012, 0.07, -0.075, 0.012, 0.115, -0.055, zi) + W.box(-0.012, 0.07, 0.055, 0.012, 0.115, 0.075, zi)
    can = [m for m in src('metal_trash_can') if 'rust' not in m.name and 'lid' not in m.name]; lo, hi = bb(can)
    return tf(can, 0, 1, (-(lo[0] + hi[0]) / 2, 0, 0)) + tf(lid, 0.4, 1, (0, hi[1] - 0.012, 0))


# ---------------------------------------------------------------- siatka
def fit(ms, d, hang):
    lo, hi = bb(ms); sz = hi - lo; k = {'w': 0, 'h': 1, 'd': 2}; s = [None] * 3
    for a, v in d.items():
        s[k[a]] = v / sz[k[a]]
    u = np.mean([x for x in s if x]); s = np.array([x or u for x in s])
    return tf(ms, 0, s, -np.array([(lo[0] + hi[0]) / 2, hi[1] if hang else lo[1], (lo[2] + hi[2]) / 2]) * s)


def as_low(ms):
    """gotowa siatka uproszczona z brył (nawinięcie wg normalnych)"""
    P, N = np.concatenate([m.P for m in ms]), np.concatenate([m.N for m in ms]); n = np.cumsum([0] + [len(m.P) for m in ms]); F = np.concatenate([m.F + k for m, k in zip(ms, n)])
    f = (np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * N[F].sum(1)).sum(1) < 0; F[f] = F[f][:, ::-1]
    _, i, inv = np.unique(np.round(P * 1e4).astype(np.int64), axis=0, return_index=True, return_inverse=True); return P[i], inv.ravel()[F]


def barrel_low(sc):
    """klepki i obręcze to osobne części, więc zamiast upraszczać: bryła obrotowa po obrysie, szczegóły w normalnych"""
    g = np.random.default_rng(3); T = sc.P[sc.F]; u, v = g.random((2, 6, len(T), 1)); k = u + v > 1; u, v = np.where(k, 1 - u, u), np.where(k, 1 - v, v)
    P = (T[:, 0] + u * (T[:, 1] - T[:, 0]) + v * (T[:, 2] - T[:, 0])).reshape(-1, 3); H = P[:, 1].max(); r = np.hypot(P[:, 0], P[:, 2]); y = np.array([0, .03, .12, .22, .36, .5, .64, .78, .88, .97, 1]) * H
    q = [(r[np.abs(P[:, 1] - v) < H * 0.03].max(), v) for v in y]; e = q[-1][0] * 0.90
    return as_low(W.lathe([(0.0015, 0.002)] + q + [(e, H), (e, H * 0.955), (0.0015, H * 0.955)], W.mat(), 22))


def drum_low(sc):
    """beczka stalowa: prosty walec z obręczami i zagłębionym wiekiem, resztę niosą normalne"""
    g = np.random.default_rng(3).dirichlet((1, 1, 1), (4, len(sc.F))); P = (sc.P[sc.F] * g[..., None]).sum(2).reshape(-1, 3); H = sc.P[:, 1].max(); r = np.hypot(P[:, 0], P[:, 2]); R0 = np.quantile(r[(P[:, 1] > H * 0.45) & (P[:, 1] < H * 0.55)], 0.9); R1 = np.hypot(sc.P[:, 0], sc.P[:, 2]).max()
    q = [(0.0015, 0.0), (R1 * 0.97, 0.0), (R1, H * 0.012), (R0, H * 0.03)]
    for y in (0.345, 0.655):
        q += [(R0, H * (y - 0.018)), (R1, H * y), (R0, H * (y + 0.018))]
    return as_low(W.lathe(q + [(R0, H * 0.972), (R1, H * 0.985), (R1, H), (R1 * 0.94, H), (R1 * 0.94, H * 0.972), (0.0015, H * 0.972)], W.mat(), 20))


def with_box(*b):
    """dokłada do uproszczonej siatki pełną skrzynię (korpus), żeby nie było prześwitów"""
    def fn(sc, P, F):
        p, f = as_low(W.box(*b, W.mat())); return np.r_[P, p], np.r_[F, f + len(P)]
    return fn


def sphere(n, rng):
    d = rng.normal(size=(n, 3)); return d / np.linalg.norm(d, axis=1, keepdims=True)


def decimate(P, F, target, tol=0.012):
    """kwadryki z zachowaniem brzegów i płaszczyzn; gdyby kształt odjechał, zostaje więcej trójkątów"""
    import pymeshlab
    from scipy.spatial import cKDTree
    r = np.random.default_rng(1); sz = np.ptp(P, axis=0).max()

    def pts(P, F, n=24000):
        T = P[F]; a = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1); i = r.choice(len(F), n, p=a / a.sum()); u, v = r.random((2, n, 1)); k = u + v > 1; u, v = np.where(k, 1 - u, u), np.where(k, 1 - v, v); return T[i, 0] + u * (T[i, 1] - T[i, 0]) + v * (T[i, 2] - T[i, 0])
    A = pts(P, F); t = target; szum = np.quantile(cKDTree(pts(P, F)).query(A)[0], 0.995); brzeg = True
    while 1:
        m = pymeshlab.MeshSet(verbose=False); m.add_mesh(pymeshlab.Mesh(P, F.astype(np.int32)))
        m.meshing_decimation_quadric_edge_collapse(targetfacenum=int(t), qualitythr=0.3, preserveboundary=brzeg, boundaryweight=1.5 if brzeg else 0.6, preservenormal=True, optimalplacement=True, planarquadric=True, planarweight=0.002, autoclean=True)
        q = m.current_mesh(); p, f = q.vertex_matrix(), q.face_matrix(); B = pts(p, f); e1, e2 = np.quantile(cKDTree(B).query(A)[0], 0.995), np.quantile(cKDTree(A).query(B)[0], 0.995)
        if brzeg and len(f) > t * 1.4:  # siatka z samych brzegów: trzeba je odpuścić
            brzeg = False; continue
        if max(e1, e2) < tol * sz + szum or t > min(len(F) * 0.9, target * 1.6):
            return p, f.astype(int)
        t *= 1.35


def simplify(ms, sc, target, hang, alpha, rng, tol=0.012):
    P, F = sc.P, sc.F
    # w plikach bywają ścianki nawinięte odwrotnie niż ich normalne
    f = (np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * sc.N[F].sum(1)).sum(1) < 0; F[f] = F[f][:, ::-1]; sc.m = trimesh.Trimesh(P, F, process=False)
    # trójkąty, których nie widać z zewnątrz, wypadają przed upraszczaniem
    see = np.zeros(len(F), bool); n = sc.m.face_normals; ds = [d for d in sphere(40, rng) if hang or d[1] > -0.15]
    ar = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1); big = ar > 2e-4  # duża ścianka bywa zasłonięta tylko w środku
    for b in [(1 / 3, 1 / 3, 1 / 3), (.9, .05, .05), (.05, .9, .05), (.05, .05, .9), (.48, .48, .04), (.04, .48, .48), (.48, .04, .48), (.65, .2, .15), (.15, .65, .2), (.2, .15, .65)]:
        c = (P[F] * np.array(b)[None, :, None]).sum(1)
        for d in ds:
            q = np.flatnonzero(~see & (big | (b[0] == b[1]))); s = np.sign((n[q] * d).sum(1)); s[s == 0] = 1
            if not alpha:  # tylko lewa strona ścianki się nie liczy
                q = q[s > 0]; s = s[s > 0]
            if len(q):
                see[q[~sc.blocked(c[q] + n[q] * s[:, None] * 1e-4 + d * 1e-4, np.tile(d, (len(q), 1)))]] = 1
    F = F[see]
    k = np.round(P * 1e5).astype(np.int64); _, i, inv = np.unique(k, axis=0, return_index=True, return_inverse=True)
    P, F = P[i], inv.ravel()[F]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
    if target and len(F) > target:
        if alpha:
            for ag in (1, 2, 3, 4, 5.5, 7):  # liście: łagodnie, póki się da
                P, F = fast_simplification.simplify(np.asarray(P, np.float32), np.asarray(F, np.int32), target_count=target, agg=ag)
                if len(F) < target * 1.12:
                    break
        else:
            P, F = decimate(P, F, target, tol)
    F = np.asarray(F, int); P = np.asarray(P, float)
    a = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1); F = F[a > 1e-9]
    u, inv = np.unique(F, return_inverse=True); return P[u], inv.reshape(-1, 3)


def half(low, sym):
    """symetryczny mebel: wypala się tylko prawa połowa (oś x, ewentualnie i z), gra dokłada odbicie; ta sama tekstura starcza na dwa razy gęstsze słoje"""
    P, F = low
    for ax in sym:
        k = 'xyz'.index(ax); n = np.zeros(3); n[k] = 1; P, F = trimesh.intersections.slice_faces_plane(P, F, n, np.zeros(3))[:2]; P[np.abs(P[:, k]) < 1e-5, k] = 0
        q = np.round(P * 1e6).astype(np.int64); _, i, inv = np.unique(q, axis=0, return_index=True, return_inverse=True); P, F = P[i], inv.ravel()[F]
        a = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1); F = F[a > 1e-9]; u, inv = np.unique(F, return_inverse=True); P, F = P[u], inv.reshape(-1, 3)
    return P, F


def seam(CN, P, F, sym):
    """na płaszczyźnie odbicia normalna leży w tej płaszczyźnie, więc szwu nie widać"""
    for ax in sym:
        k = 'xyz'.index(ax); on = (P[F][..., k] == 0) & (np.abs(CN[..., k]) < 0.6); CN[on, k] = 0
    return CN / np.maximum(np.linalg.norm(CN, axis=2, keepdims=True), 1e-9)


def corner_normals(P, F, ang=48):
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); un = fn / np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    adj = [[] for _ in range(len(P))]
    for f, t in enumerate(F):
        for v in t:
            adj[v].append(f)
    N = np.zeros((len(F), 3, 3)); ct = np.cos(np.radians(ang))
    for f, t in enumerate(F):
        for k, v in enumerate(t):
            g = np.array(adj[v]); g = g[un[g] @ un[f] > ct]; s = fn[g].sum(0); N[f, k] = s / max(np.linalg.norm(s), 1e-12)
    return N


def unwrap(parts):
    area = sum(np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1).sum() / 2 for P, F in parts)
    tpu = np.sqrt(R * R * 0.80 / area); co = xatlas.ChartOptions(); co.max_cost = 3.0; co.normal_deviation_weight = 1.6
    for _ in range(30):
        a = xatlas.Atlas()
        for P, F in parts:
            a.add_mesh(P.astype(np.float32), F.astype(np.uint32))
        po = xatlas.PackOptions(); po.resolution = R; po.padding = 5; po.texels_per_unit = float(tpu); po.bruteForce = len(parts[0][1]) < 1200; po.create_image = False
        a.generate(co, po)
        if a.atlas_count == 1 and a.width <= R and a.height <= R:
            break
        tpu *= 0.955
    out = []
    for i in range(len(parts)):
        vm, F, uv = a.get_mesh(i); out.append((vm.astype(int), F.astype(int), uv * [a.width / R, a.height / R]))
    return out, tpu


def raster(uv, F):
    """trójkąt i współrzędne barycentryczne dla każdego teksela (środki pikseli)"""
    tri, ba = np.full((R, R), -1), np.zeros((R, R, 3)); T = uv[F] * R
    for f, t in enumerate(T):
        lo, hi = np.floor(t.min(0) - 0.5).astype(int).clip(0, R - 1), np.ceil(t.max(0) + 0.5).astype(int).clip(0, R - 1)
        x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1)); p = np.stack([x + 0.5, y + 0.5], -1) - t[0]
        a, b = t[1] - t[0], t[2] - t[0]; de = a[0] * b[1] - a[1] * b[0]
        if abs(de) < 1e-9:
            continue
        v, w = (p[..., 0] * b[1] - p[..., 1] * b[0]) / de, (a[0] * p[..., 1] - a[1] * p[..., 0]) / de; k = (v >= -1e-3) & (w >= -1e-3) & (v + w <= 1.001)
        tri[y[k], x[k]] = f; ba[y[k], x[k]] = np.stack([1 - v[k] - w[k], v[k], w[k]], -1)
    return tri, ba


def attr(sc, tri, loc):
    col, N, ro, me, al = sc.attr(tri, loc)
    for k in np.unique(sc.mi[tri]):
        fn = getattr(sc.mats[k][0], 'fn', None)
        if fn:
            q = sc.mi[tri] == k; col[q] = fn(col[q])
    return col, N, ro, me, al


def fill(im, ok, it=10):
    """rozlewa brzegi wysp, żeby mipmapy nie łapały tła"""
    im = im.copy(); ok = ok.copy()
    for _ in range(it):
        s, w = np.zeros_like(im), np.zeros(ok.shape)
        for d in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            k = np.roll(ok, d, (0, 1)); s += np.roll(im, d, (0, 1)) * k[..., None]; w += k
        q = ~ok & (w > 0); im[q] = s[q] / w[q][:, None]; ok |= q
    im[~ok] = im[ok].mean(0); return im


def layer(a):
    li, spec = a, SPEC[a]; rng = np.random.default_rng(li); items = []
    for name, fn, dim, target, opt in spec:
        ms = fit(fn(), dim, opt.get('hang')) if dim else tf(fn(), 0, 1 / 1.9)
        if 'wall' in opt:  # rzecz wisząca na ścianie: tył w płaszczyźnie z = 0
            ms = tf(ms, 0, 1, (0, opt['wall'], -bb(ms)[1][2]))
        sc = rt.Scene().add(ms).done()
        if opt.get('alpha'):
            sc.any_alpha = True
        low = opt['low'](sc) if 'low' in opt else simplify(ms, sc, target, opt.get('hang'), opt.get('alpha'), rng, opt.get('tol', 0.012))
        items.append((name, sc, half(opt['extra'](sc, *low) if 'extra' in opt else low, opt.get('sym', '')), opt))
    at, tpu = unwrap([it[2] for it in items])
    C, NM, A, OK = np.zeros((R, R, 3)), np.tile([0.0, 0, 0.6], (R, R, 1)), np.ones((R, R)), np.zeros((R, R), bool); res = []
    for (name, sc, (P0, F0), opt), (vm, F, uv) in zip(items, at):
        P = P0[vm]; CN = seam(corner_normals(P0, vm[F]), P0, vm[F], opt.get('sym', ''))
        tri, ba = raster(uv, F); q = np.flatnonzero(tri.ravel() >= 0); t, b = tri.ravel()[q], ba.reshape(-1, 3)[q]
        X = (P[F[t]] * b[..., None]).sum(1); Ng = (CN[t] * b[..., None]).sum(1); Ng /= np.maximum(np.linalg.norm(Ng, axis=1, keepdims=True), 1e-9)
        sz = np.ptp(P, axis=0).max(); hit = np.full(len(q), -1); loc = X.copy()
        for off in (0.006, 0.02, 0.05):  # najpierw blisko, potem coraz dalej
            r = np.flatnonzero(hit < 0)
            if not len(r):
                break
            o = X[r] + Ng[r] * off * sz; l, i, h = sc.m.ray.intersects_location(o, -Ng[r], multiple_hits=False)
            k = np.linalg.norm(l - o[i], axis=1) < off * sz * 2.2; hit[r[i[k]]], loc[r[i[k]]] = h[k], l[k]
        r = np.flatnonzero(hit < 0)
        if len(r):
            from scipy.spatial import cKDTree
            c = sc.P[sc.F].mean(1); hit[r] = cKDTree(c).query(X[r])[1]; loc[r] = c[hit[r]]
        col, N, ro, me, al = attr(sc, hit, loc); s = (N * Ng).sum(1) < 0; N[s] = -N[s]
        col = np.where(me[:, None] > 0.5, col * 0.85 + 0.01, col)
        dye, tn = opt.get('dye'), None
        if dye:  # część A i B sprowadzone do średniej 0.5: barwę nadaje gra
            col = np.maximum(col, 1e-3); k = np.clip(dye(col, loc, np.array([sc.mats[i][0].name for i in sc.mi[hit]])), 0, 1); tn = []
            tgt = np.zeros_like(col)
            for w, raw in ((k, 0), (1 - k, opt.get('rawb', 0))):
                if raw or w.sum() < 40:
                    tn.append(np.full(3, 0.5)); g = col
                else:
                    mm = np.exp((np.log(col) * w[:, None]).sum(0) / w.sum()); mm = mm * ((col @ LUM * w).sum() / w.sum()) / (mm @ LUM); tn.append(np.clip(mm, 0, 1)); g = np.clip(col / mm, 0, 4) ** opt.get('kon', 0.9) * 0.5; g = g @ LUM[:, None] * 0.35 + g * 0.65
                tgt += g * w[:, None]
            col = np.clip(tgt, 0, 1); gl_ = 1 - np.clip(ro, 0, 1); al = k * (0.65 + 0.35 * gl_) + (1 - k) * 0.35 * (1 - gl_); ro = 1 - al
        # cień własny na siatce co drugi teksel
        yy, xx = np.divmod(q, R); h = (yy % 2 == 0) & (xx % 2 == 0); o = loc[h] + N[h] * 0.004; vis = np.zeros(h.sum()); ns = 28
        for _ in range(ns):
            d = rt.hemi(N[h], rng); v = ~sc.blocked(o, d)
            if not opt.get('hang'):  # podłoga pod meblem
                v &= ~((d[:, 1] < -1e-3) & (np.hypot(*(o + d * (o[:, 1:2] / np.maximum(-d[:, 1:2], 1e-3)))[:, [0, 2]].T) < sz * 0.6))
            vis += v
        ao = np.zeros((R // 2, R // 2)); okh = ao > 1; ao[yy[h] // 2, xx[h] // 2] = vis / ns; okh[yy[h] // 2, xx[h] // 2] = 1; ao = fill(ao[..., None], okh, 3)[..., 0]
        g = np.zeros_like(ao); w = np.zeros_like(ao)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                g += np.roll(ao * okh, (dy, dx), (0, 1)); w += np.roll(okh, (dy, dx), (0, 1))
        ao = np.where(w > 0, g / np.maximum(w, 1), ao)[yy // 2, xx // 2]
        col = col * (0.30 + 0.70 * np.clip(ao * 1.15, 0, 1) ** 0.8)[:, None]
        # baza styczna jak w silniku: gradienty u i v na trójkącie
        E1, E2 = P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]; d1, d2 = uv[F[:, 1]] - uv[F[:, 0]], uv[F[:, 2]] - uv[F[:, 0]]; de = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]; de = np.where(np.abs(de) < 1e-14, 1e-14, de)[:, None]
        T, B = ((E1 * d2[:, 1:] - E2 * d1[:, 1:]) / de)[t], ((E2 * d1[:, :1] - E1 * d2[:, :1]) / de)[t]
        for V in (T, B):
            V -= Ng * (V * Ng).sum(1, keepdims=True); V /= np.maximum(np.linalg.norm(V, axis=1, keepdims=True), 1e-12)
        nx, ny = (N * T).sum(1), -(N * B).sum(1); l = np.maximum(np.hypot(nx, ny) / 0.85, 1); nx, ny = nx / l, ny / l
        C.reshape(-1, 3)[q] = col; NM.reshape(-1, 3)[q] = np.stack([nx, ny, ro], -1); A.ravel()[q] = al; OK.ravel()[q] = 1
        # wierzchołki: (pozycja, normalna, uv, świecenie)
        em = np.zeros(len(F)); gl = opt.get('glow')
        if gl:
            hc = cKD(sc, P[F].mean(1))
            em = np.array([('lamp' in sc.mats[k][0].name and gl != 0.42) or 'lamps' in sc.mats[k][0].name for k in sc.mi[hc]], float) if isinstance(gl, str) else (attr(sc, hc, sc.P[sc.F[hc]].mean(1))[0].min(1) > 0.28) * gl
            if isinstance(gl, str):
                em = np.array([sc.mats[k][0].name.endswith(('_lamp', '_lamp_01', 'bulb', 'light')) or 'glass' in sc.mats[k][0].name for k in sc.mi[hc]], float)
                if gl.startswith('jasne:'): em = np.maximum(em, (attr(sc, hc, sc.P[sc.F[hc]].mean(1))[0].mean(1) > float(gl.split(':')[1])) * float(gl.split(':')[2]))  # 'jasne:0.3:0.6': jasne abażury na ciemnej ramie
                elif ':' in gl: em = np.where(np.array(['glass' in sc.mats[k][0].name for k in sc.mi[hc]]), float(gl.split(':')[1]), em)  # 'szklo:0.5': klosz słabiej niż żarówka
        v = np.concatenate([P[F].reshape(-1, 3), CN.reshape(-1, 3), uv[F].reshape(-1, 2), np.repeat(em, 3)[:, None]], 1); vu, inv = np.unique(np.round(v, 5), axis=0, return_inverse=True)
        sy = opt.get('sym', ''); res.append((name, li, vu, inv.reshape(-1, 3), (1 if opt.get('alpha') else 0) | (16 if dye else 0) | (4 if 'x' in sy else 0) | (32 if 'z' in sy else 0), tn))
    C = fill(C, OK); NM = fill(NM, OK); A = np.where(OK, A, 0)
    hf = lambda x: x.reshape(512, 2, 512, 2, -1).mean((1, 3))
    c, n, al = np.clip(hf(C), 0, 1) ** (1 / 2.2), hf(NM), hf(A[..., None])
    nn = np.concatenate([n[..., :2] * 0.5 + 0.5, 1 - al if any(s[4].get('alpha') for s in spec) else n[..., 2:]], 2)
    print('%-28s teksele/jedn. %4d  pokrycie %2d%%  %s' % ('+'.join(s[0] for s in spec), tpu / 2, OK.mean() * 100, ' '.join('%d tr %d w' % (len(r[3]), len(r[2])) for r in res)), flush=True)
    return li, c, nn, res


def cKD(sc, X):
    from scipy.spatial import cKDTree
    # gęsto rozsypane punkty powierzchni, nie same środki trójkątów: duża szyba ma jeden środek, a leży wszędzie
    A, B, C = (sc.P[sc.F[:, k]] for k in range(3)); ar = np.linalg.norm(np.cross(B - A, C - A), axis=1); n = np.maximum(1, np.minimum(400, ar / ar.sum() * 60000).astype(int)); f = np.repeat(np.arange(len(sc.F)), n)
    r = np.random.default_rng(3).random((len(f), 2)); u = np.sqrt(r[:, :1]); v = r[:, 1:]; first = np.r_[0, np.cumsum(n)[:-1]]; Q = A[f] * (1 - u) + B[f] * u * (1 - v) + C[f] * u * v; Q[first] = (A + B + C) / 3
    return f[cKDTree(Q).query(X)[1]]


# nazwa (MD_...), składanie, wymiary w jednostkach gry, trójkąty, opcje
G = dict
SPEC = [
    [('CHAIR', chair, G(h=0.52), 620, G(dye=ALL, sym='x'))],
    [('STOOL', lambda: tf(src('bar_chair_round_01'), PI), G(h=0.40), 1100, G(dye=lambda c, P, m: sm(P[:, 1], 0.325, 0.335), rawb=1))],
    [('TABLE', table, G(w=0.62, d=0.62, h=0.60), 1900, {})],
    [('ARMCHAIR', lambda: tf(src('ArmChair_01'), PI), G(h=0.53), 1500, G(dye=light(0.16, 0.34), sym='x'))],
    [('COUCH', lambda: tf(src('Sofa_01'), PI), G(w=0.96), 1700, G(dye=light(0.16, 0.34), sym='x'))],
    [('SOFA', lambda: tf(src('sofa_02'), PI), G(w=1.16), 1500, G(dye=lambda c, P, m: sm(2.2 - c[:, 0] / np.maximum(c[:, 2], 1e-4), 0.2, 0.8), sym='x'))],
    [('BED', lambda: src('GothicBed_01'), G(w=0.72, d=1.13, h=0.72), 2600, G(dye=dark(0.16, 0.34), rawb=1))],
    [('DRESSER', dresser, G(w=0.74, d=0.34), 2600, G(dye=lambda c, P, m: tak('Gothic')(c, P, m), rawb=1, extra=with_box(-0.318, 0.10, -0.135, 0.318, 0.70, 0.142)))],
    [('WARDROBE', wardrobe, G(h=1.24, w=0.84, d=0.38), 1800, G(dye=ALL))],
    [('CRATE', crate, G(w=0.54), 0, {})],
    [('BARREL', lambda: tf(src('wine_barrel_01'), PI), G(h=0.54, w=0.42, d=0.42), 0, G(low=barrel_low))],
    [('CHANDELIER', lambda: src('Chandelier_01'), G(h=0.44), 2600, G(hang=1, glow=0.42)), ('CEILLAMP', lamp, G(w=0.27), 900, G(hang=1, glow='_lamp_'))],
    [('PLANT', lambda: src('potted_plant_02'), G(h=0.52), 3600, G(alpha=1))],
    [('HYDRANT', hydrant, G(h=0.40), 1300, {}), ('TRASH', trash, G(h=0.47), 900, {})],
]


def job(a):
    try:
        return layer(a)
    except Exception:
        import traceback
        print(SPEC[a][0][0], traceback.format_exc()[-420:], flush=True)


def view(r):
    """dwa rzuty każdego modelu z wypalonymi teksturami"""
    li, c, n, ms = r; ims = []
    for name, _, v, F, fl, tn in ms:
        m = gltf.Mat(name); p = f'{TMP}/{li}.{name}.png'; x = c
        if fl & 16:
            al = 1 - n[..., 2:3]; ka = sm(al, 0.35, 0.65); x = np.clip(c ** 2.2 * 2 * (ka * tn[0] + (1 - ka) * tn[1]), 0, 1) ** (1 / 2.2)
        Image.fromarray((x * 255).astype(np.uint8)).save(p); m.col = p; m.rough = 0.6
        g = [gltf.Mesh(v[:, :3], v[:, 3:6], v[:, 6:8].copy(), F, m, name)]
        for bit, k in ((4, 0), (32, 2)):
            if fl & bit:
                e = np.ones(3); e[k] = -1; g += [gltf.Mesh(q.P * e, q.N * e, q.uv, q.F[:, ::-1], q.mat, name) for q in g]
        sc = rt.Scene().add(g).done(); lo, hi = bb(g); ce = (lo + hi) / 2; r = np.linalg.norm(hi - lo)
        for yaw in (0.6, 3.7):
            o, d = rt.camera(ce + r * 1.25 * np.array([np.sin(yaw), 0.42, -np.cos(yaw)]), ce, 42, 240, 240)
            x, _ = rt.shade(sc, o, d, [(ce + r * np.array([np.sin(yaw + 0.9), 1.4, -np.cos(yaw + 0.9)]) * 1.5, 0.05, np.full(3, 16.0 * r * r))], lambda q: np.full((len(q), 3), 0.9), 2, np.random.default_rng(0), 0, 0.25)
            im = Image.fromarray((rt.tone(x) * 255).astype(np.uint8).reshape(240, 240, 3)); ImageDraw.Draw(im).text((3, 2), f'{name} {len(F)}', fill=(255, 255, 120)); ims.append(np.asarray(im))
    return ims


def cached(i):
    """gotowa warstwa zostaje na dysku; przy zmianie jednego mebla liczy się tylko on"""
    f = f'{TMP}/{SPEC[i][0][0]}.pkl'
    if i in FORCE or not os.path.exists(f):
        r = job(i)
        if r is None:
            return None
        pickle.dump(r, open(f, 'wb'))
    r = pickle.load(open(f, 'rb')); return (i, r[1], r[2], [(m[0], i) + tuple(m[2:]) for m in r[3]])


if __name__ == '__main__':
    sys.modules['bake'] = sys.modules['__main__']
    import meble_spec
    SPEC += meble_spec.SPEC2
    import garaz_spec
    SPEC += garaz_spec.SPEC3
    only = [x for x in sys.argv[2:] if x.isupper()]; os.makedirs(TMP, exist_ok=True)
    FORCE = {i for i, s in enumerate(SPEC) if any(x[0] in only for x in s) or 'od-nowa' in sys.argv}
    with Pool(4) as p:
        res = [r for r in p.imap(cached, [i for i, s in enumerate(SPEC) if not only or i in FORCE], 1) if r]
    if 'podglad' in sys.argv:
        with Pool(4) as p:
            ims = [x for r in p.imap(view, res, 1) for x in r]
        w = 10; o = np.zeros((-(-len(ims) // w) * 240, w * 240, 3), np.uint8)
        for i, x in enumerate(ims):
            o[i // w * 240:i // w * 240 + 240, i % w * 240:i % w * 240 + 240] = x
        Image.fromarray(o).save(os.path.join(W.SRC, '..', 'bake.jpg'), quality=90)
    for li, c, n, _ in res:
        Image.fromarray((c * 255 + 0.5).astype(np.uint8)).save(f'{SC}/mebel_{li:02d}_c.jpg', quality=86, subsampling=0)
        Image.fromarray((n * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(f'{SC}/mebel_{li:02d}_n.jpg', quality=84, subsampling=0)
    if not only:
        os.makedirs(OUT, exist_ok=True); b = [struct.pack('<4sI', b'MOD1', sum(len(r[3]) for r in res))]
        for _, _, _, ms in res:
            for name, li, v, F, fl, tn in ms:
                b.append(struct.pack('<16sIIII', name.encode(), li, fl, len(v), F.size))
                if fl & 16:
                    b.append(bytes(int(round(x * 255)) for t in tn for x in [*np.clip(t, 0, 1) ** (1 / 2.2), 0]))
                b.append(np.round(v[:, :3] * 8192).astype('<i2').tobytes()); b.append(np.round(v[:, 3:6] * 127).astype('i1').tobytes())
                b.append(np.round(np.clip(v[:, 6:8], 0, 1) * 65535).astype('<u2').tobytes()); b.append(np.round(v[:, 8] * 255).astype('u1').tobytes()); b.append(F.astype('<u2').tobytes())
        raw = b''.join(b); open(f'{OUT}/modele.bin', 'wb').write(struct.pack('<I', len(raw)) + zlib.compress(raw, 9)); print('modele.bin', len(raw) // 1024, 'KB')
