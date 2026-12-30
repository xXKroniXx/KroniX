"""Meble do mieszkań, biur i lokali: drugi zestaw dla bake.py. Barwę obicia, farby i drewna nadaje gra (dye), symetryczne wypala się w połowie (sym)."""
import os
import tempfile

import numpy as np
from PIL import Image

import bake as B
import cloth as T
import gltf
import windows as W
from bake import ALL, G, PI, blue, dark, green, light, nie, src, stand, tak, tf

U = 1.9  # metrów w jednostce gry
TMP = tempfile.mkdtemp()


def back(n, *k, **o):
    return lambda: tf(src(n, *k, **o), PI)


def tex(name, im, rough=0.85):
    p = f'{TMP}/{name}.png'
    if not os.path.exists(p):
        Image.fromarray((np.clip(im, 0, 1) * 255).astype(np.uint8)).save(p)
    m = gltf.Mat(name); m.col, m.rough, m.metal = p, rough, 0.0; return m


def tube(path, r, m, seg=9, name='rurka'):
    P = np.array(path, float); t = np.gradient(P, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9); u = np.cross(t, [0.0, 0, 1.0]); q = np.linalg.norm(u, axis=1) < 0.2; u[q] = np.cross(t[q], [1.0, 0, 0]); u /= np.linalg.norm(u, axis=1, keepdims=True); v = np.cross(t, u)
    a = np.arange(seg + 1) / seg * 2 * PI; N = u[:, None] * np.cos(a)[:, None] + v[:, None] * np.sin(a)[:, None]; X = P[:, None] + N * r; n = len(P); i, j = np.meshgrid(np.arange(n - 1), np.arange(seg), indexing='ij'); k = (i * (seg + 1) + j).ravel()
    L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; uv = np.stack(np.broadcast_arrays(L[:, None] * 3, a / 6.28 * 0.3), -1)
    return [gltf.Mesh(X.reshape(-1, 3), N.reshape(-1, 3), uv.reshape(-1, 2), np.r_[np.c_[k, k + 1, k + seg + 2], np.c_[k, k + seg + 2, k + seg + 1]], m, name)]


def plate(out, z0, z1, m, uv=1.2, turn=0, name='plyta'):
    """wypukły obrys w płaszczyźnie xy wyciągnięty wzdłuż z"""
    q = np.array(out, float); n = len(q); a = np.arange(n); r = np.roll(q, -1, 0); s = np.sign((q[:, 0] * r[:, 1] - q[:, 1] * r[:, 0]).sum()); q = q[::int(s)] if s < 0 else q; ms = []
    for z, sg in ((z1, 1), (z0, -1)):
        P = np.c_[q, np.full(n, z)]; f = np.c_[np.zeros(n - 2, int), a[1:-1], a[2:]]; t = q[:, ::-1] if turn else q; ms.append(gltf.Mesh(P, np.tile([0, 0, sg], (n, 1)), t * uv, f if sg > 0 else f[:, ::-1], m, name))
    e = np.roll(q, -1, 0) - q; L = np.linalg.norm(e, axis=1); no = np.c_[e[:, 1], -e[:, 0], np.zeros(n)] / np.maximum(L, 1e-9)[:, None]
    for i in range(n):
        p, r = q[i], q[(i + 1) % n]; pn = no[i]; ms.append(gltf.Mesh(np.array([[*p, z1], [*p, z0], [*r, z0], [*r, z1]]), np.tile(pn, (4, 1)), np.array([[0, 0], [0, (z1 - z0)], [L[i], (z1 - z0)], [L[i], 0]]) * uv, np.array([[0, 1, 2], [0, 2, 3]]), m, name))
    return ms


def arch(w, h0, h1, y0=0.0, n=18, p=2.6):
    """deska o łagodnie zaokrąglonym szczycie"""
    x = np.linspace(-1, 1, n); y = h0 + (h1 - h0) * np.maximum(1 - np.abs(x) ** p, 0) ** (1 / p); return [(-w / 2, y0), (w / 2, y0)] + [(-v * w / 2, u) for v, u in zip(x, y)]


ENAM, BRS = W.mat((0.50, 0.50, 0.48), 0.42), W.mat((0.62, 0.44, 0.16), 0.30, 1.0); BRS.name, ENAM.name = 'mosiadz', 'emalia'
FORN = W.mat((1, 1, 1), 0.45, scan='rosewood_veneer1'); FORN.name = 'fornir'


def iron_bed(w):
    ms = []; x = w / 2
    for z, h, k in ((-1.03, 1.16, 1), (1.03, 0.86, -1)):
        t = np.linspace(0, PI / 2, 9); r = 0.13; c = [(-x, 0.03)] + [(-x, y) for y in np.linspace(0.2, h - r, 6)] + [(-x + r - r * np.cos(a), h - r + r * np.sin(a)) for a in t] + [(v, h) for v in np.linspace(-x + r, x - r, 7)[1:-1]] + [(x - r + r * np.sin(a), h - r + r * np.cos(a)) for a in t] + [(x, y) for y in np.linspace(h - r, 0.2, 6)] + [(x, 0.03)]
        ms += tube([(a, b, z) for a, b in c], 0.019, ENAM, 10)
        for y in (0.34, h - 0.17):
            ms += tube([(v, y, z) for v in (-x, -x / 3, x / 3, x)], 0.011, ENAM, 7)
        nb = int(round(w / 0.15))
        for i in range(1, nb):
            u = -x + w * i / nb; ms += tube([(u, y, z) for y in (0.34, 0.5, h - 0.17)], 0.0075, ENAM, 6); ms += tf(W.lathe([(0.001, -0.022), (0.013, -0.014), (0.017, 0), (0.013, 0.014), (0.001, 0.022)], BRS, 9), 0, 1, (u, h - 0.17, z))
            if i < nb - 0 and i % 2 == nb // 2 % 2:
                ms += tube([(u, y, z) for y in (h - 0.17, h - 0.08, h - 0.005)], 0.0075, ENAM, 6)
        for s in (-1, 1):
            ms += tf(W.lathe([(0.001, 0), (0.024, 0.004), (0.026, 0.03), (0.019, 0.055)], ENAM, 10), 0, 1, (s * x, 0, z))
    for s in (-1, 1):
        ms += W.box(*sorted((s * x, s * (x - 0.006)))[:1], 0.33, -1.03, sorted((s * x, s * (x - 0.006)))[1], 0.38, 1.03, ENAM)
        ms += W.box(*sorted((s * (x - 0.045), s * x))[:1], 0.33, -1.03, sorted((s * (x - 0.045), s * x))[1], 0.336, 1.03, ENAM)
    return ms


def wood_bed(w):
    """fornirowane łóżko z lat trzydziestych: gięte szczyty"""
    ms = plate(arch(w + 0.08, 0.86, 1.06, 0.10), -1.075, -1.03, FORN, 0.9, 1) + plate(arch(w + 0.08, 0.56, 0.70, 0.10), 1.03, 1.075, FORN, 0.9, 1)
    for z, h in ((-1.03, 0.80), (1.03, 0.50)):  # listwa intarsji
        ms += W.box(-w / 2 + 0.06, h - 0.012, *sorted((z - 0.049, z + 0.003))[:1], w / 2 - 0.06, h, sorted((z - 0.049, z + 0.003))[1], W.mat((0.30, 0.20, 0.10), 0.4)) if 0 else []
    for s in (-1, 1):
        a, b = sorted((s * (w / 2 + 0.005), s * (w / 2 - 0.02))); ms += W.box(a, 0.26, -1.03, b, 0.44, 1.03, FORN, 0.8)
        for z in (-1.052, 1.052):
            ms += W.box(s * (w / 2 - 0.0) - 0.03, 0, z - 0.03, s * (w / 2) + 0.03, 0.10, z + 0.03, FORN, 1)
    return ms


def ticking():
    x = np.arange(256) / 256; s = (np.abs((x * 8) % 1 - 0.5) < 0.10) | (np.abs((x * 8 + 0.2) % 1 - 0.5) < 0.025); return np.where(s[None, :, None], [0.30, 0.36, 0.46], [0.80, 0.77, 0.69]) * np.ones((256, 1, 1))


def quilt():
    """narzuta zszyta ze skrawków"""
    r = np.random.default_rng(5); C = np.array([[.80, .30, .26], [.95, .86, .70], [.36, .46, .60], [.62, .66, .42], [.86, .62, .34], [.92, .90, .86], [.52, .30, .36]]); n = 512; im = np.zeros((n, n, 3)); y, x = np.mgrid[0:n, 0:n]; k = 64
    for i in range(8):
        for j in range(8):
            a, b = C[r.integers(7)], C[r.integers(7)]; u, v = (x[:k, :k] + .5) / k, (y[:k, :k] + .5) / k; t = (u + v < 1) if (i + j) & 1 else (np.abs(u - .5) + np.abs(v - .5) < .5); p = 0.5 + 0.5 * np.sin((u * (3 + i % 3) + v * (j % 4)) * 25); q = np.where(t[..., None], a * (0.86 + 0.14 * p[..., None]), b); e = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)); im[i * k:i * k + k, j * k:j * k + k] = q * (0.72 + 0.28 * np.clip(e / 0.05, 0, 1))[..., None]
    g = im.mean(2, keepdims=True); return (g + (im - g) * 0.62) * 0.80


WHITE = W.mat((0.74, 0.73, 0.69), 0.9); WHITE.name = 'plotno'


def bedding(w, kind, seed=1):
    """materac, prześcieradło, poduszki i koc, który naprawdę na nie opadł; głowa przy -z, wierzch materaca 0.55 m"""
    top, mh = 0.55, 0.17; mat = tex('drelich', ticking(), 0.9); mat.name = 'drelich'; x = w / 2 - 0.02; ms = []; box = T.rbox((0, top - mh / 2, 0), (x + 0.006, mh / 2 + 0.003, 0.991), 0.030)
    a = np.linspace(-PI, PI, 61); prof = np.linspace(-1, 1, 9)  # materac: zaokrąglona bryła z pikowanym brzegiem
    P = []
    for q in prof:
        k = np.sqrt(max(1 - abs(q) ** 6, 0)) * 0.045 + 0.0; ca, sa = np.cos(a), np.sin(a); e = 9; rr = (np.abs(ca) ** e + np.abs(sa) ** e) ** (-1 / e); P.append(np.stack([rr * ca * (x - 0.045 + k), np.full(61, top - mh / 2 + q * mh / 2), rr * sa * (0.985 - 0.045 + k)], -1))
    P = np.array(P); N = P - [0, top - mh / 2, 0]; N[..., 1] *= 0.6; N /= np.linalg.norm(N, axis=2, keepdims=True); i, j = np.meshgrid(np.arange(8), np.arange(60), indexing='ij'); k = (i * 61 + j).ravel(); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P[4], axis=0), axis=1))]
    ms.append(gltf.Mesh(P.reshape(-1, 3), N.reshape(-1, 3), np.stack(np.broadcast_arrays(L[None] * 3, prof[:, None] * 0.2), -1).reshape(-1, 2), np.r_[np.c_[k, k + 61, k + 62], np.c_[k, k + 62, k + 1]], mat, 'materac'))
    gx, gz = np.meshgrid(np.linspace(-x + 0.03, x - 0.03, 40), np.linspace(-0.96, 0.96, 60), indexing='ij'); rn = np.random.default_rng(seed); wr = sum(np.sin(gx * f + gz * g + h) * 0.0016 for f, g, h in rn.uniform(-26, 26, (7, 3)))
    ax, az = np.maximum(np.abs(gx) - (x - 0.12), 0), np.maximum(np.abs(gz) - 0.865, 0); f = np.minimum(0.09 / np.maximum(np.hypot(ax, az), 1e-6), 1); gx, gz = np.sign(gx) * (np.abs(gx) - ax * (1 - f)), np.sign(gz) * (np.abs(gz) - az * (1 - f))
    ms += T.mesh(np.stack([gx, top + 0.002 + wr, gz], -1), WHITE if kind != 'goly' else mat, uv=3.0)
    sd = [box]; np_ = 2 if w > 1.1 else 1
    for s in range(np_):
        px = (s - 0.5) * w * 0.46 if np_ == 2 else 0.0; tilt = {'schludna': 0.06, 'zmieta': 0.35, 'goly': -0.2}.get(kind, 0.1) * (1 if s == 0 else -0.6); pw, pd = (0.62, 0.42); pz = -0.71 + (0.05 if kind == 'zmieta' else 0)
        ms += tf(T.pillow(pw, pd, 0.17, WHITE, seed + s), tilt, 1, (px, top + 0.062, pz)); sd.append(T.rbox((px, top + 0.05, pz), (pw * 0.40, 0.055, pd * 0.36), 0.05))
    if kind == 'goly':
        return ms
    koc = W.mat((0.42, 0.42, 0.42), 0.95); koc.name = 'koc'; st = 0.021
    if kind == 'pikowana':
        koc = tex('patchwork', quilt(), 0.9); koc.name = 'patchwork'
    if kind == 'zmieta':
        X, Z = np.meshgrid(np.arange(-w * 0.66, w * 0.66, st), np.arange(-0.92, 0.92, st), indexing='ij'); sq = lambda P, t: P if t > 0.30 else P * [1, 1, 0.9984]
        c, s_ = np.cos(0.35), np.sin(0.35); Q = T.drape(X, Z, sd, top + 0.16, 380, 8, 0.35, 0.10, 0.35, 0.013, seed, noise=0.02, pull=sq)
        D = T.mesh(Q, koc, uv=1 / 1.3, thick=0.008); return ms + D
    X, Z = np.meshgrid(np.arange(-w / 2 - 0.30, w / 2 + 0.301, st), np.arange(-0.50, 1.24 if kind == 'schludna' else 1.02, st), indexing='ij')
    ft = [T.rbox((0, 0.5, 1.06), (w / 2 + 0.2, 0.6, 0.03), 0.02)] if kind == 'schludna' else []
    Q = T.drape(X, Z, sd + ft, top + 0.05, 420, 10, 0.55, 0.2, 0.55, 0.012, seed)
    ms += T.mesh(Q, koc, uv=1 / 1.3, thick=0.007)
    N = np.cross(np.gradient(Q, axis=1), np.gradient(Q, axis=0)); N /= np.linalg.norm(N, axis=2, keepdims=True); N *= np.sign(N[len(N) // 2, N.shape[1] // 2, 1]); k = 11  # prześcieradło wywinięte na koc
    F = Q[:, :k] + N[:, :k] * (0.007 + 0.004 * np.sin(np.arange(k) / (k - 1) * PI))[None, :, None]; ms += T.mesh(F, WHITE, uv=3, thick=0.004); return ms


def gingham():
    x = np.arange(256) / 256; s = ((x * 8) % 1 < 0.5).astype(float); v = 1 - 0.42 * s[None] - 0.42 * s[:, None]; g = 1 - 0.05 * ((np.arange(256)[None] + np.arange(256)[:, None]) % 4 < 2); return (v * g)[..., None] * np.array([0.86, 0.86, 0.86])


def tablecloth(w, d, h, hang, m, seed=2, round_=0):
    st = 0.018; R = w / 2 + hang; X, Z = np.meshgrid(np.arange(-R, R + 0.001, st), np.arange(-(d / 2 + hang), d / 2 + hang + 0.001, st), indexing='ij'); sd = [T.disc((0, h - 0.3, 0), w / 2, 0.6, 0.012)] if round_ else [T.rbox((0, h - 0.3, 0), (w / 2, 0.3, d / 2), 0.012)]
    Q = T.drape(X, Z, sd, h + 0.02, 420, 10, 0.5, 0.2, 0.4, 0.003, seed); return T.mesh(Q, m, uv=1 / 0.62, thick=0.003)


def oil():
    m = tex('ceratka', gingham(), 0.45); m.name = 'ceratka'; return m


def cloth_white():
    m = W.mat((0.6, 0.6, 0.6), 0.92); m.name = 'obrus'; return m


def alone(n, i, yaw=PI):
    return lambda: tf(W.variants(n)[i], yaw)


def clock():
    ms = tf(src('vintage_grandfather_clock_01', drop=()), PI); return ms


def pieces(n, *names):
    return lambda: tf([m for m in W.model(n) if any(k in m.name for k in names)], 0)


# nazwa, składanie, wymiary (None = metry / 1.9 bez przesuwania), trójkąty, opcje
M = dict
SPEC2 = [
    [('SOFA3', back('sofa_03', drop=('fringe',)), G(w=1.16, h=0.46), 1500, M(sym='x', dye=lambda c, P, m: B.sm(c[:, 0] / (c[:, 1] + 1e-4), 1.30, 1.52)))],
    [('FOTEL_L', back('GreenChair_01'), G(h=0.555), 1300, M(sym='x', dye=green)), ('KRZESLO_T', back('dining_chair_02'), G(h=0.51), 620, M(sym='x', dye=lambda c, P, m: B.sm(P[:, 1], 0.195, 0.205)))],
    [('KRZESLO_B', back('painted_wooden_chair_02'), G(h=0.49), 0, M(sym='x', dye=ALL)), ('TABORET', src('painted_wooden_stool') and (lambda: src('painted_wooden_stool')), G(h=0.25), 0, M(sym='x', dye=ALL)), ('STOLEK', lambda: src('chinese_stool'), G(h=0.26), 0, M(sym='xz', dye=ALL))],
    [('BUJAK', back('Rockingchair_01'), G(h=0.53), 1700, M(sym='x', dye=ALL)), ('PUFA', back('Ottoman_01'), G(w=0.36, h=0.22), 420, M(sym='x', dye=ALL))],
    [('LEZANKA', back('vintage_day_bed'), G(w=1.02, h=0.50), 1500, M(dye=lambda c, P, m: np.zeros(len(c)), rawb=1))],
    [('LAWA_MAL', back('painted_wooden_sofa'), G(w=1.10, h=0.52), 1500, M(sym='x', dye=blue))],
    [('FRYZJER', back('BarberShopChair_01'), G(h=0.74), 2400, M(sym='x', dye=dark(0.05, 0.16)))],
    [('TRON', back('chinese_armchair'), G(h=0.60), 1300, M(sym='x', dye=ALL)), ('KRZESLO_R', back('gallinera_chair'), G(h=0.56), 1700, M(sym='x', dye=ALL))],
    [('STOL_F', lambda: src('WoodenTable_01'), G(w=0.98, h=0.40, d=0.46), 0, M(sym='xz', dye=ALL)), ('KWIETNIK', lambda: src('side_table_tall_01'), G(h=0.40), 900, M(sym='x', dye=ALL)), ('TABORET_R', lambda: src('WoodenTable_02'), G(h=0.26), 600, M(sym='x', dye=ALL))],
    [('STOL_O', lambda: src('round_wooden_table_01'), G(w=0.68, h=0.40), 1100, M(dye=ALL)), ('STOL_C', lambda: src('round_wooden_table_02'), G(w=0.42, h=0.39), 900, M(sym='x', dye=ALL))],
    [('LAWA_G', lambda: src('gothic_coffee_table'), G(w=0.58, d=0.58, h=0.23), 1800, M(sym='xz', dye=ALL)), ('LAWA_C', lambda: src('chinese_tea_table'), G(w=0.44, h=0.24), 900, M(sym='xz', dye=ALL)), ('LAWA_K', back('CoffeeTable_01'), G(w=0.68, h=0.23), 1600, M(sym='x', dye=lambda c, P, m: B.sm((c[:, 2] - c[:, 0]) / (c[:, 2] + c[:, 0] + 1e-4), -0.1, 0.1)))],
    [('KONSOLA', back('ClassicConsole_01'), G(w=0.74, h=0.47), 1700, M(sym='x', dye=ALL)), ('BIURKO_P', back('small_wooden_table_01'), G(w=0.58, h=0.40), 900, M(sym='x', dye=ALL))],
    [('STOL_K', lambda: src('wooden_table_02'), G(w=0.60, h=0.40, d=0.40), 0, M(sym='x', dye=ALL)), ('STOL_T', lambda: src('painted_wooden_table'), G(w=1.10, h=0.40, d=0.50), 0, M(sym='x', dye=blue)), ('SZAFN_M', back('painted_wooden_nightstand'), G(w=0.25, h=0.31), 0, M(sym='x', dye=blue)), ('SZAFN_K', back('ClassicNightstand_01'), G(w=0.28, h=0.35), 900, M(sym='x', dye=ALL))],
    [('KREDENS_D', back('vintage_cabinet_01'), G(w=0.98, h=1.09, d=0.32), 2200, M(sym='x', dye=lambda c, P, m: nie('glass')(c, P, m) * (1 - B.sm(c @ B.LUM, 0.25, 0.5)), rawb=1))],
    [('KREDENS_N', back('painted_wooden_cabinet'), G(w=0.62, h=0.48), 0, M(dye=light(0.18, 0.42))), ('POLKA_S', back('painted_wooden_shelves'), G(h=0.50, w=0.25), 0, M(sym='x', dye=ALL, wall=0.66)), ('LAWKA', back('painted_wooden_bench'), G(w=0.60, h=0.45), 0, M(sym='x', dye=ALL))],
    [('KREDENS_W', back('painted_wooden_cabinet_02'), G(w=0.50, h=1.08, d=0.30), 0, M(dye=blue))],
    [('SZAFKA_C', back('chinese_cabinet'), G(w=0.52, h=1.10), 2200, M(dye=ALL))],
    [('KOMODA_C', back('chinese_commode'), G(w=1.04, h=0.47, d=0.27), 1700, M(sym='x', dye=ALL))],
    [('SZUFLADY', back('vintage_wooden_drawer_01'), G(w=0.74, h=0.46, d=0.36), 1500, M(dye=lambda c, P, m: B.sm(c[:, 0] / (c[:, 2] + 1e-4), 1.4, 2.2))), ('REGAL_P', back('wooden_bookshelf_worn'), G(w=0.66, h=1.06, d=0.22), 900, M(sym='x', dye=ALL))],
    [('ZEGAR_ST', clock, G(h=1.14), 1500, M(dye=lambda c, P, m: nie('glass')(c, P, m) * (1 - B.sm(c @ B.LUM, 0.32, 0.5)), rawb=1)), ('ZEGAR_KOM', back('mantel_clock_01', drop=('glass',)), G(w=0.20), 700, M(dye=lambda c, P, m: (P[:, 2] > -0.03) * 1.0, rawb=1))],
    [('LOZKO_Z', lambda: iron_bed(0.92), None, 0, M(sym='x', dye=nie('mosiadz'), rawb=1)), ('LOZKO_ZD', lambda: iron_bed(1.38), None, 0, M(sym='x', dye=nie('mosiadz'), rawb=1))],
    [('LOZKO_F', lambda: wood_bed(0.92), None, 0, M(sym='x', dye=ALL)), ('LOZKO_FD', lambda: wood_bed(1.38), None, 0, M(sym='x', dye=ALL))],
    [('POSC_S', lambda: bedding(0.90, 'schludna'), None, 1500, M(dye=tak('koc'), rawb=1))],
    [('POSC_D', lambda: bedding(1.36, 'schludna', 4), None, 1700, M(dye=tak('koc'), rawb=1))],
    [('POSC_Z', lambda: bedding(0.90, 'zmieta', 7), None, 1900, M(dye=tak('koc'), rawb=1))],
    [('POSC_P', lambda: bedding(1.36, 'pikowana', 9), None, 1700, M(dye=lambda c, P, m: np.zeros(len(c)), rawb=1))],
    [('OBRUS_K', lambda: tablecloth(0.60 * U, 0.40 * U, 0.40 * U + 0.004, 0.20, oil()), None, 900, M(dye=ALL, kon=1)), ('OBRUS_O', lambda: tablecloth(0.68 * U, 0.68 * U, 0.40 * U + 0.004, 0.26, cloth_white(), 5, 1), None, 1100, M(dye=ALL)), ('OBRUS_F', lambda: tablecloth(0.98 * U, 0.46 * U, 0.40 * U + 0.004, 0.24, cloth_white(), 6), None, 1000, M(dye=ALL))],
]


def bez(n, *mat, yaw=PI, swap=None):
    """model bez szyby (wypalona byłaby czarna); swap: (fragment nazwy materiału, nowy materiał)"""
    def f():
        ms = [m for m in src(n) if not any(k in m.mat.name for k in mat)]
        return tf([gltf.Mesh(m.P, m.N, m.uv, m.F, swap[1]() if swap and swap[0] in m.mat.name else m.mat, m.name) for m in ms], yaw)
    return f


def fotka():
    """stara fotografia portretowa: owal, popiersie, sepia"""
    from PIL import ImageDraw, ImageFilter
    im = Image.new('L', (256, 320), 205); d = ImageDraw.Draw(im); d.ellipse((38, 30, 218, 300), fill=150); d.ellipse((52, 205, 204, 420), fill=46); d.polygon([(108, 208), (148, 208), (128, 262)], fill=215); d.rectangle((114, 170, 142, 214), fill=168); d.ellipse((94, 92, 162, 188), fill=188); d.pieslice((88, 76, 168, 168), 175, 365, fill=38)
    for x in (112, 144):
        d.ellipse((x - 7, 128, x + 7, 135), fill=80)
    d.line((114, 163, 142, 163), fill=110, width=4); im = im.filter(ImageFilter.GaussianBlur(3)); a = np.asarray(im) / 255 + np.random.default_rng(1).normal(size=(320, 256)) * 0.02; y, x = np.mgrid[0:320, 0:256]; k = np.clip(1.35 - np.hypot((x - 128) / 90, (y - 165) / 135), 0, 1); a = 0.86 * (1 - k) + a * k
    return tex('fotografia', a[..., None] * [0.86, 0.74, 0.58], 0.5)


def donica(roslina, i, k, r=0.15, h=0.24, col=(0.42, 0.17, 0.09)):
    def f():
        g = W.mat(col, 0.8); z = W.mat((0.05, 0.035, 0.025), 0.95); ms = tf(W.lathe([(0.001, h * 0.86), (r * 0.9, h * 0.86)], z, 14) + W.lathe([(r * 0.90, h * 0.86), (r * 0.93, h), (r * 1.1, h), (r * 1.1, h * 0.84), (r * 0.99, h * 0.82), (r * 0.72, 0.0), (0.001, 0.0)], g, 18), 0, 1)
        o = W.variants(roslina)[i]; lo, hi = B.bb(o); return ms + tf(tf(o, 0, 1, (-(lo[0] + hi[0]) / 2, -lo[1], -(lo[2] + hi[2]) / 2)), 0, k, (0, h * 0.84, 0))
    return f


def one(n, i, yaw=PI):
    return lambda: tf(W.variants(n)[i], yaw)


def kosz(m0, *fr, r=0.085, y=0.045):
    """misa albo kosz z owocami ułożonymi w kopczyk"""
    def f():
        ms = tf(W.lathe([(0.001, 0.012), (0.07, 0.014), (0.135, 0.062), (0.150, 0.085), (0.158, 0.085), (0.142, 0.055), (0.075, 0.002), (0.001, 0.0)][::-1], W.mat((0.34, 0.20, 0.10), 0.5), 28), 0, 1); g = np.random.default_rng(3); k = 0
        for ring, (cnt, rr, yy) in enumerate(((6, r, y), (3, r * 0.42, y + 0.055))):
            for i in range(cnt):
                o = W.variants(fr[k % len(fr)])[k // len(fr) % len(W.variants(fr[k % len(fr)]))]; k += 1; lo, hi = B.bb(o); c = (lo + hi) / 2; a = i / cnt * 2 * PI + ring * 0.5
                ms = ms + tf(tf(o, 0, 1, -c), g.random() * 6.28, 0.98, (np.sin(a) * rr, yy + (hi - lo)[1] * 0.5, np.cos(a) * rr))
        return ms
    return f


R_ = dict  # rzeczy bez barwienia: własne kolory
SPEC2 += [
    [('SERWIS', lambda: src('tea_set_01'), G(w=0.46), 1500, {}), ('DZBANEK', lambda: src('jug_01'), G(h=0.105), 420, {}), ('CZAJNIK', back('vintage_electric_kettle'), G(h=0.14), 700, {}), ('GAR', lambda: src('ceramic_pot'), G(w=0.20, h=0.15), 500, {}), ('RONDEL', lambda: src('brass_pot_02'), G(w=0.19), 380, {})],
    [('POPIERSIE', back('marble_bust_01'), G(h=0.24), 1100, {}), ('KON', back('horse_statue_01'), G(h=0.17), 900, {}), ('WAZA', lambda: src('antique_ceramic_vase_01'), G(h=0.22), 420, {}), ('SWIECZNIK', one('brass_candleholders', 1), G(h=0.20), 600, {}), ('BUDZIK', bez('alarm_clock_01', 'Glass'), G(h=0.075), 420, {}), ('SZACHY', lambda: src('chess_set'), G(w=0.26), 1500, {})],
    [('ENCYKLOP', back('book_encyclopedia_set_01'), G(w=0.29), 700, {}), ('RAMKA_S', bez('standing_picture_frame_02', 'glass', yaw=PI / 2, swap=('artwork', fotka)), G(h=0.13), 60, {}), ('WAZON1', lambda: src('ceramic_vase_01'), G(h=0.16), 300, {}), ('WAZON2', lambda: src('ceramic_vase_04'), G(h=0.13), 300, {}), ('WAZON3', lambda: src('brass_vase_03'), G(h=0.17), 340, {}), ('APARAT', back('Camera_01', drop=('strap',)), G(w=0.085), 420, {}), ('SLON', back('carved_wooden_elephant'), G(h=0.10), 420, {})],
    [('WALIZKA', one('vintage_suitcase', 0), G(w=0.40), 420, {}), ('WIADRO', lambda: src('wooden_bucket_01'), G(h=0.28), 600, {}), ('BALIA', lambda: src('wooden_bucket_02'), G(w=0.34), 420, {}), ('KOSZ_W', lambda: src('wicker_basket_02'), G(h=0.21), 700, {}), ('LATARNIA', lambda: src('wooden_lantern_01'), G(h=0.28), 460, {}), ('KUFER', back('treasure_chest'), G(w=0.50, h=0.30, d=0.27), 700, {})],
    [('OWOCE', kosz('wooden_bowl_01', 'food_apple_01', 'food_pears_asian_01', 'lemon'), G(w=0.165), 900, {}), ('BANANY', one('bananas', 0), G(w=0.12), 420, {}), ('TORT', lambda: src('carrot_cake'), G(w=0.13), 420, {}), ('ROGAL', lambda: src('croissant'), G(w=0.10), 160, {}), ('BULKA', one('hamburger_buns', 0), G(w=0.065), 90, {}), ('CEBULA', lambda: src('yellow_onion'), G(h=0.046), 120, {}), ('SER', lambda: src('CheeseBox_01'), G(w=0.12), 100, {}), ('JABLKO', lambda: src('food_apple_01'), G(h=0.045), 120, {})],
    [('PARAWAN_C', back('chinese_screen_panels'), G(h=0.86, w=0.74), 0, {}), ('KASA', back('CashRegister_01'), G(w=0.27), 1700, {})],
    [('ZYR_K', lambda: src('Chandelier_02'), G(h=0.40), 3000, M(hang=1, glow='jasne:0.34:0.6')), ('ZYR_L', lambda: src('lantern_chandelier_01'), G(h=0.40), 2200, M(hang=1, glow='szklo:0.55'))],
    [('ZYR_S', lambda: src('Chandelier_03'), G(h=0.46), 2600, M(hang=1, glow='glas'))],
    [('PAPROC', donica('fern_02', 0, 0.95), None, 0, M(alpha=1)), ('KALATEA', donica('calathea_orbifolia_01', 4, 0.9, 0.13, 0.22, (0.30, 0.33, 0.30)), None, 0, M(alpha=1)), ('ROSLINKA', lambda: src('potted_plant_04'), G(h=0.17), 700, M(alpha=1))],
    [('LUSTRO_O', back('ornate_mirror_01'), G(h=0.42), 1400, M(wall=0)), ('POJ_NARZ', back('metal_tool_chest'), G(w=0.38, h=0.36), 900, {}), ('SKRZ_NARZ', back('metal_toolbox'), G(w=0.22), 700, {}), ('DRABINA', lambda: src('wooden_ladder'), G(h=0.70), 420, {}), ('WOZEK_R', back('hand_truck'), G(h=0.74), 1100, {})],
    [('PODUSZKI', back('throw_pillows_01'), None, 500, M(dye=ALL, kon=1)), ('KOLO_R', back('lifebuoy'), G(w=0.40), 700, M(dye=lambda c, P, m: B.sm(c[:, 0] - c[:, 1], 0.15, 0.3), rawb=1, wall=0))],
]
