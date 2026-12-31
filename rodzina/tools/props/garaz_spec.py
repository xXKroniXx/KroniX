"""Wyposażenie warsztatów samochodowych: trzeci zestaw dla bake.py (skany Poly Haven, CC0). Przód = -z, wymiary składanek w metrach."""
import numpy as np

import bake as B
import gltf
import windows as W
from bake import ALL, G, PI, src, tf

M = dict
U = 1.9
L = lambda a: a @ B.LUM


def back(n, *k, **o):
    return lambda: tf(src(n, *k, **o), PI)


def flat(ms, x, y, z, yaw=0.0, roll=0.0, pitch=0.0, s=1.0):
    """rzecz o środku obrysu w (x, y, z): najpierw przechył (pitch), potem obrót w płaszczyźnie ściany (roll), na końcu wokół pionu"""
    ms = tf(ms, 0, s, (0, 0, 0), pitch); c, q = np.cos(roll), np.sin(roll); R = np.array([[c, -q, 0], [q, c, 0], [0, 0, 1]])
    ms = [gltf.Mesh(m.P @ R.T, m.N @ R.T, m.uv, m.F, m.mat, m.name) for m in ms]; ms = tf(ms, yaw); lo, hi = B.bb(ms); return tf(ms, 0, 1, (x - (lo[0] + hi[0]) / 2, y - (lo[1] + hi[1]) / 2, z - (lo[2] + hi[2]) / 2))


def on(ms, x, y, z, yaw=0.0, s=1.0, pitch=0.0):
    """rzecz stoi spodem na wysokości y"""
    ms = tf(tf(ms, 0, s, (0, 0, 0), pitch), yaw); lo, hi = B.bb(ms); return tf(ms, 0, 1, (x - (lo[0] + hi[0]) / 2, y - lo[1], z - (lo[2] + hi[2]) / 2))


class Zlozony:
    """kilka rzeczy na jednym modelu: każda upraszcza się osobno, więc drobne nie giną przy dużych"""
    def __init__(self, parts):
        self.parts = parts

    def __call__(self):
        return [m for ms, _ in self.parts() for m in ms]

    def low(self, wall=None):
        def fn(sc):
            P, F, n = [], [], 0; rng = np.random.default_rng(3); al = [ms for ms, _ in self.parts()]; hi = B.bb([m for ms in al for m in ms])[1][2] / U if wall is not None else 0
            for ms, t in self.parts():
                ms = tf(ms, 0, 1 / U, (0, wall or 0, -hi)); s = B.rt.Scene().add(ms).done(); p, f = B.simplify(ms, s, t, 0, 0, rng, 0.05); P.append(p); F.append(f + n); n += len(p)
            return np.concatenate(P), np.concatenate(F)
        return fn


DESKA = W.mat((0.82, 0.70, 0.56), 0.8, scan='wood_planks_grey'); DESKA.name = 'deska'
BLAT = W.mat((0.70, 0.56, 0.42), 0.7, scan='old_wooden_floor_02'); BLAT.name = 'blat'
STAL = W.mat((0.20, 0.20, 0.20), 0.45, 0.8); STAL.name = 'stal'


def bez_etykiety(ms, c):
    """jasny nadruk (współczesne ostrzeżenia) znika pod farbą"""
    c = np.array(c)

    def fn(a):
        k = B.sm(L(a), 0.22, 0.42)[:, None]; return a * (1 - k) + c * k
    return B.paint(ms, fn)


def tablica():
    z = -0.030; q = [(W.box(-0.80, 0, -0.022, 0.80, 0.86, 0.0, DESKA, 0.9) + W.box(-0.82, -0.02, -0.034, 0.82, 0.02, 0.0, DESKA, 0.9) + W.box(-0.82, 0.84, -0.034, 0.82, 0.88, 0.0, DESKA, 0.9), 0)]
    wr = src('combination_wrench')
    for i in range(7):  # klucze od największego
        s = 1.05 - i * 0.095; q.append((flat(wr, -0.70 + i * 0.075, 0.80 - 0.17 * s, z - 0.012, pitch=-PI / 2, s=s), 44)); q.append((W.box(-0.703 + i * 0.075, 0.775, -0.05, -0.697 + i * 0.075, 0.782, -0.02, STAL), 0))
    q.append((flat(src('adjustable_wrench'), -0.10, 0.62, z - 0.02, s=1.1), 90)); q.append((flat(src('pipe_wrench'), 0.04, 0.60, z - 0.022), 60)); q.append((flat(src('cross_pein_hammer'), 0.17, 0.62, z - 0.014, s=1.05), 80)); q.append((flat(src('cross_pein_hammer'), 0.30, 0.65, z - 0.014, s=0.8), 70))
    q.append((flat(src('handsaw_wood'), 0.60, 0.68, z - 0.02, yaw=PI / 2, roll=-0.06, s=0.62), 90)); q.append((flat(src('vintage_hand_drill'), 0.70, 0.30, z - 0.05, s=0.95), 220)); q.append((flat(src('crowbar_01'), 0.52, 0.29, z - 0.03, yaw=PI / 2, s=0.86), 70))
    for i, (n, s) in enumerate((('flathead_screwdriver', 1.0), ('screwdriver', 1.15), ('flathead_screwdriver', 0.8), ('screwdriver', 0.9), ('flathead_screwdriver', 0.65))):
        q.append((flat(src(n), -0.02 + i * 0.075, 0.27, z - 0.018, roll=PI, s=s), 44))
    q.append((W.box(-0.06, 0.255, -0.062, 0.33, 0.272, -0.022, DESKA, 0.9), 0))
    for i in range(3):
        q.append((on(src('leather_cleaner_can') if i == 1 else src('oil_tin'), -0.66 + i * 0.14, 0.165, z - 0.055, 0.3 * i, 0.72), 60))
    q.append((W.box(-0.76, 0.145, -0.150, -0.28, 0.165, -0.022, DESKA, 0.9), 0)); g = W.mat((0.10, 0.09, 0.08), 0.6)
    for i in range(3):  # paski klinowe na kołku
        for r, x in ((0.10 - i * 0.012, -0.17),):
            a = np.linspace(0, 2 * PI, 15); p = np.stack([x + np.cos(a) * r * 0.62, 0.36 - 0.10 + np.sin(a) * r * 1.2, np.full(15, -0.034 - i * 0.012)], -1); from meble_spec import tube; q.append((tube(p, 0.005, g, 4), 0))
    return q


def stol():
    h = 0.86; q = [(sum((W.box(-1.0, h - 0.055, -0.36 + i * 0.1425, 1.0, h, -0.36 + i * 0.1425 + 0.139, BLAT, 0.8) for i in range(5)), []), 0)]; f = []
    for x in (-0.93, 0.83):
        for z in (-0.32, 0.24):
            f += W.box(x, 0, z, x + 0.10, h - 0.055, z + 0.10, DESKA, 0.9)
    f += W.box(-0.93, h - 0.17, -0.315, 0.93, h - 0.055, -0.285, DESKA, 0.9) + W.box(-0.93, h - 0.17, 0.30, 0.93, h - 0.055, 0.33, DESKA, 0.9) + W.box(-0.95, 0.20, -0.32, 0.95, 0.235, 0.34, DESKA, 0.9) + W.box(-0.50, h - 0.20, -0.335, 0.02, h - 0.055, -0.30, BLAT, 1.2) + W.box(-0.28, h - 0.135, -0.352, -0.20, h - 0.115, -0.33, STAL); q.append((f, 0))
    q.append((on(src('bench_vice_01'), 0.66, h, -0.26, PI, 0.95), 260)); q.append((on(src('vintage_hand_drill'), 0.12, h, 0.10, 0.5, 0.95, pitch=PI / 2), 200)); q.append((on(src('combination_wrench'), -0.10, h, -0.18, 1.1), 80)); q.append((on(src('combination_wrench'), -0.02, h, -0.12, 0.7, 0.8), 80))
    q.append((on(src('pipe_wrench'), -0.42, h, -0.10, 0.4, 1.0, pitch=PI / 2), 100)); q.append((on(src('can_rusted'), -0.78, h, 0.16, 0.5), 60)); q.append((on(src('leather_cleaner_can'), -0.62, h, 0.22, 1.2), 44)); q.append((on(bez_etykiety(src('small_oil_can_01'), (0.16, 0.02, 0.015)), -0.70, h, -0.10, 2.4), 200)); q.append((on(src('brass_blowtorch'), 0.40, h, 0.16, 2.2), 260))
    q.append((on(src('metal_toolbox'), -0.52, 0.235, 0.0, PI + 0.1, 1.15), 260)); q.append((on(src('oil_tin'), 0.10, 0.235, 0.05, 0.3), 60)); q.append((on(src('oil_tin'), 0.27, 0.235, 0.10, -0.2), 60)); q.append((on(src('wooden_crate_02'), 0.62, 0.235, 0.0, 0.05, 0.55), 220))
    return q


def lezaca():
    return on(src('old_tyre'), 0, 0, 0, 0.3, 1.0, pitch=PI / 2)


_t, _s = Zlozony(tablica), Zlozony(stol)
SPEC3 = [
    [('WIERTARKA', back('old_drill_press', drop=('cable',)), G(h=0.553), 1500, M(tol=0.03)), ('BUTLE', back('portable_welding_cart'), G(h=0.82), 1900, M(tol=0.03))],
    [('SPREZARKA', lambda: tf(src('old_military_compressor'), PI / 2), G(h=0.60), 2100, M(tol=0.04)), ('MIOTLA', lambda: src('wooden_broom'), G(h=0.76), 260, {})],
    [('WOZEK_N', back('tool_cart'), G(w=0.62, h=0.50), 1900, M(sym='x', dye=lambda c, P, m: B.sm(c[:, 1] - c[:, 0], 0.02, 0.10), rawb=1)), ('REGAL_M', back('worn_metal_rack'), G(h=1.02, w=0.62, d=0.30), 1500, M(sym='xz')), ('TABORET_S', lambda: src('folding_wooden_stool'), G(h=0.235), 420, {})],
    [('BECZKA_S', lambda: src('barrel_03'), G(h=0.485), 0, M(dye=ALL, low=B.drum_low)), ('BECZKA_R', lambda: src('barrel_stove'), G(h=0.455), 0, M(low=B.drum_low)), ('OPONA', lezaca, G(w=0.36, h=0.082), 520, {}), ('BANKA', back('oil_tin'), G(h=0.12), 260, {})],
    [('TABLICA_N', _t, None, 0, M(wall=0.60, low=_t.low(0.60)))],
    [('STOL_W', _s, None, 0, M(low=_s.low()))],
]
