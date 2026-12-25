"""Broń: bryły z prawdziwych przekrojów (milimetry), wypalone krawędzie, przetarcia oksydy, słoje drewna i cień własny.
python3 -I bron.py KATALOG_ROBOCZY [NAZWA...] -> ../../assets/props/bron.bin, ../../assets/scans/bron_N_{c,n}.jpg
Układ modelu: a = do przodu (lufa), b = w górę, x = w prawo, oś lufy w a-b = 0; w pliku lufa ku -z, środek pięści w (0,0,0)."""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE]
import fast_simplification
import manifold3d as m3
import numpy as np
import trimesh
import xatlas
from multiprocessing import Pool
from PIL import Image
from scipy.spatial import cKDTree

import rt

SC, OUT = os.path.join(HERE, '..', '..', 'assets', 'scans'), os.path.join(HERE, '..', '..', 'assets', 'props')
WORK = sys.argv[1] if len(sys.argv) > 1 else '.'
R, K = 1024, 1.75 / 1900  # wypalanie; milimetry -> jednostki widoku z oczu
pi = np.pi


# ---------------------------------------------------------------- bryły
def rp(pts, n=5):
    """wielokąt z zaokrąglonymi narożami: (x, y[, promień])"""
    P = [np.array(p[:2], float) for p in pts]; out = []
    for i, p in enumerate(pts):
        r = p[2] if len(p) > 2 else 0; c = P[i]
        if r <= 0:
            out.append(c); continue
        u, v = P[i - 1] - c, P[(i + 1) % len(P)] - c; lu, lv = np.linalg.norm(u), np.linalg.norm(v); u /= lu; v /= lv
        an = np.arccos(np.clip(u @ v, -1, 1)); t = min(r / np.tan(an / 2), lu * 0.499, lv * 0.499); r = t * np.tan(an / 2)
        h = u + v; h /= max(np.linalg.norm(h), 1e-9); o = c + h * (r / np.sin(an / 2)); s, e = c + u * t - o, c + v * t - o
        a0, a1 = np.arctan2(s[1], s[0]), np.arctan2(e[1], e[0]); d = (a1 - a0 + pi) % (2 * pi) - pi
        m = max(2, int(np.ceil(abs(d) / (pi / 2) * n)))
        out += [o + r * np.array([np.cos(a0 + d * k / m), np.sin(a0 + d * k / m)]) for k in range(m + 1)]
    A = np.array(out); x, y = A[:, 0], A[:, 1]
    return A if (x * np.roll(y, -1) - np.roll(x, -1) * y).sum() > 0 else A[::-1]


def cs(p):
    return p if isinstance(p, m3.CrossSection) else m3.CrossSection([np.asarray(p, float)])


def T(m, M):
    return m.transform(np.asarray(M, float))


def ext(p, w, x=0.0):
    """obrys boczny (a, b) o grubości w"""
    return T(cs(p).extrude(w), [[0, 0, 1, x - w / 2], [0, 1, 0, 0], [-1, 0, 0, 0]])


def sec(p, a0, a1):
    """przekrój poprzeczny (x, b) ciągnięty od a0 do a1"""
    return T(cs((np.asarray(p) * [-1, 1])[::-1] if not isinstance(p, m3.CrossSection) else p).extrude(a1 - a0), [[-1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, -a0]])


def circ(r, n, c=(0, 0)):
    t = (np.arange(n) + 0.5) / n * 2 * pi; return np.stack([c[0] + r * np.cos(t), c[1] + r * np.sin(t)], 1)


def lathe(prof, n=20, b=0.0, x=0.0, axis='a', at=0.0):
    """bryła obrotowa: prof = [(położenie, promień)] wzdłuż osi lufy (axis a) albo osi poprzecznej (axis x)"""
    p = np.array(prof, float); t = (np.arange(n) + 0.5) / n * 2 * pi; V, F = [], []
    for s, r in p:
        V += [(s, r * np.cos(u), r * np.sin(u)) for u in t]
    for i in range(len(p) - 1):
        for k in range(n):
            q, w = i * n + k, i * n + (k + 1) % n; F += [(q, q + n, w), (w, q + n, w + n)]
    c0, c1 = len(V), len(V) + 1; V += [(p[0, 0], 0, 0), (p[-1, 0], 0, 0)]; e = (len(p) - 1) * n
    F += [(c0, k, (k + 1) % n) for k in range(n)] + [(c1, e + (k + 1) % n, e + k) for k in range(n)]
    V = np.array(V); V = np.stack([V[:, 1] + x, V[:, 2] + b, -V[:, 0]], 1) if axis == 'a' else np.stack([V[:, 0] + x, V[:, 1] + b, V[:, 2] - at], 1)
    return solid(V, np.array(F))


def solid(V, F):
    if (np.einsum('ij,ij->i', V[F[:, 0]], np.cross(V[F[:, 1]], V[F[:, 2]]))).sum() < 0:
        F = F[:, ::-1]
    m = m3.Manifold(m3.Mesh(np.asarray(V, np.float32), np.asarray(F, np.uint32)))
    assert m.status() == m3.Error.NoError and m.volume() > 0, (m.status(), m.volume()); return m


def cyl(a0, a1, r, b=0.0, x=0.0, r2=None, n=20):
    return lathe([(a0, r), (a1, r if r2 is None else r2)], n, b, x)


def cylx(a, b, r, w, x=0.0, n=16):
    return lathe([(-w / 2, r), (w / 2, r)], n, b, x, 'x', a)


def cyly(a, b0, b1, r, x=0.0, r2=None, n=16):
    m = lathe([(b0, r), (b1, r if r2 is None else r2)], n)
    return T(m, [[1, 0, 0, x], [0, 0, -1, 0], [0, 1, 0, -a]])


def box(a0, a1, b0, b1, x0, x1):
    return m3.Manifold.cube((x1 - x0, b1 - b0, a1 - a0)).translate((x0, b0, -a1))


def loft(rows, axis='a', n=20, sq=2.4):
    """przekroje superelips: (położenie, środek, pół wysokości, pół szerokości[, wykładnik]) wzdłuż a (kolba) albo b (chwyt)"""
    t = (np.arange(n) + 0.5) / n * 2 * pi; V, F = [], []
    for r in rows:
        e = 2 / (r[4] if len(r) > 4 else sq); c, s = np.cos(t), np.sin(t); x = r[3] * np.sign(c) * abs(c) ** e; h = r[1] + r[2] * np.sign(s) * abs(s) ** e
        V.append(np.stack([x, h, np.full(n, -r[0])], 1) if axis == 'a' else np.stack([x, np.full(n, r[0]), -h], 1))
    m = len(rows)
    for i in range(m - 1):
        for k in range(n):
            q, w = i * n + k, i * n + (k + 1) % n; F += [(q, q + n, w), (w, q + n, w + n)]
    V = np.concatenate(V + [V[0].mean(0)[None], V[-1].mean(0)[None]]); e = (m - 1) * n
    F += [(m * n, k, (k + 1) % n) for k in range(n)] + [(m * n + 1, e + (k + 1) % n, e + k) for k in range(n)]
    return solid(V, np.array(F))


def cr(rows, k=4):
    """gładka krzywa Catmulla-Roma przez przekroje"""
    q = np.array([(*r, 2.4)[:5] for r in rows], float); out = []
    for i in range(len(q) - 1):
        a, b, c, d = q[max(i - 1, 0)], q[i], q[i + 1], q[min(i + 2, len(q) - 1)]
        for j in range(k):
            t = j / k; out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [q[-1]]


def screw(a, b, r, x, w=1.2, ang=0.5):
    """wkręt z nacięciem na boku x (znak = strona)"""
    s = np.sign(x); m = cylx(a, b, r, w, x + s * w / 2, 14)
    c, d = np.cos(ang), np.sin(ang); q = np.array([(-r * 1.2, -0.45), (r * 1.2, -0.45), (r * 1.2, 0.45), (-r * 1.2, 0.45)]) @ [[c, d], [-d, c]] + [a, b]
    return m - ext(q, w, x + s * w * 1.1)


# ---------------------------------------------------------------- modele: lista (część, materiał, bryła)
def colt():
    main = rp([(-11.6, -10.6), (11.6, -10.6), (11.6, 12.5, 8.5), (-11.6, 12.5, 8.5)])
    front = rp([(-8.8, -20.8, 8), (8.8, -20.8, 8), (8.8, -9, 1), (11.6, -5, 1), (11.6, 12.5, 8.5), (-11.6, 12.5, 8.5), (-11.6, -5, 1), (-8.8, -9, 1)])
    side = rp([(0, -10.7), (150, -10.7), (152, -21), (183, -21, 4), (186, -12, 4), (186, 12.6, 2), (1.5, 12.6, 2), (0, 9, 1)])
    s = (sec(main, 0, 154) + sec(front, 153.9, 186)) ^ ext(side, 40)
    for k in range(19):
        a = 7 + k * 1.75
        for x in (-1, 1):
            s -= box(a, a + 0.9, -9.3, 5.5, *sorted((x * 10.9, x * 14)))
    s -= box(88, 122, 0.5, 20, -2.5, 20); s -= cyl(150, 190, 8.95, n=24); s -= cyl(150, 190, 5.6, -13.2, n=16)
    s -= ext(rp([(54, -11), (60, -11), (59, -7.6, 1), (55, -7.6, 1)]), 6, -12)
    s += ext(rp([(7, 11), (21, 11), (19.5, 16.8, 1), (9, 17.2, 1)]), 13.5) - box(0, 30, 14.3, 20, -1.6, 1.6)
    s += ext(rp([(166, 12), (179, 12), (177.5, 16.2, 3), (171, 17.0, 2)]), 2.7)
    s -= sec(rp([(-5.2, -9), (5.2, -9), (5.2, 7, 4), (-5.2, 7, 4)]), -1, 0.8); s += cyl(-0.3, 0.9, 1.7, 1.5, n=10)
    br = cyl(84, 189, 7.35, n=24) + box(84, 121, 0, 9.4, -8.5, 9.0) - cyl(120, 200, 5.72, n=20)
    bu = cyl(181, 188.2, 8.9, n=24) - cyl(180, 190, 7.4, n=24) + (cyl(170, 187.6, 5.5, -13.2, n=16) - cyl(184, 190, 3.4, -13.2, n=12))
    up = sec(rp([(-10.8, -10.8), (10.8, -10.8), (10.4, -15, 1), (9.2, -21.3, 6), (-9.2, -21.3, 6), (-10.4, -15, 1)]), 40, 150.5)
    up += ext(rp([(-1, -10.8), (70, -10.8), (70, -30), (8, -36, 8), (-7, -26, 3), (-9, -19, 3), (-1, -14, 2)]), 20.5)
    gr = ext(rp([(61, -20), (57, -42, 6), (39.5, -115, 2.5), (-9.5, -110, 3), (-3, -72, 40), (10.5, -42, 25), (3, -20)]), 20.6)
    gr = gr ^ sec(np.array([(-10.3, -130), (10.3, -130), (10.3, 0), (-10.3, 0)]), -30, 100)
    gu = ext(rp([(108, -20.5, 1), (106, -31, 8), (101, -47.2, 10), (67, -48.5, 10), (54, -42, 3), (54, -20.5)]), 11.5) - ext(rp([(61.5, -22, 3), (101.5, -22, 6), (98, -43.7, 9), (69, -45, 9), (60, -35, 5)]), 30)
    ta = ext(rp([(8, -17), (10, -30, 6), (-8, -26.5, 3), (-14.5, -21.5, 3), (-12, -17.5, 3)]), 15)
    fr = up + gr + gu + ta
    fr -= box(57, 80, -21.8, -10, -3.6, 3.6)
    fr += ext(rp([(-9, -109, 2), (40, -114, 1), (40.6, -117.5, 1.5), (-10, -112.5, 2)]), 19) + (ext(circ(4.2, 14, (-9, -108)), 3.0) - ext(circ(2.6, 12, (-9.5, -108.5)), 9))
    sm = ext(rp([(55, -11.7, 1), (96, -12.6, 2.5), (97, -18.5, 2.5), (74, -16.5, 2), (55, -17.6, 1)]), 2.2, -11.6) + ext(rp([(55, -11.7, 1), (66, -11.9, 1), (65, -17.0, 1), (55, -17.6, 1)]), 4.4, -12.6)
    sm += ext(rp([(-1, -13, 1.5), (27, -12.8, 1), (27.5, -16.0, 1.5), (12, -17, 2), (6, -23, 3), (-1, -21, 2)]), 2.4, -11.4) + ext(rp([(10, -12.7, 1), (27, -12.8, 1), (27.5, -15.8, 1), (11, -16, 1)]), 5.0, -12.9)
    sm += cylx(91, -15.4, 3.1, 1.2, 11.2) + cylx(58, -37.5, 4.3, 3.4, -11.4) + cylx(58, -37.5, 4.0, 1.4, 10.8)
    for k in range(5):
        sm -= box(56 + k * 1.9, 56.9 + k * 1.9, -18, -11, -16, -14.0)
    ha = ext(rp([(2, -14), (10, -14), (8, 0, 4), (2, 7.5, 4), (-9, 11.6, 1.5), (-14.5, 11.2, 1.5), (-14, 8, 1.5), (-6, 4.5, 3), (-2.5, -4, 3)]), 6.8)
    for k in range(4):
        ha -= box(-13.6 + k * 1.8, -12.8 + k * 1.8, 10.7, 14, -5, 5)
    tr = ext(rp([(72, -21), (78.5, -21), (76.5, -33, 12), (79, -41.5, 1.5), (75.5, -42.5, 1.5), (71.3, -33, 14)]), 6.8)
    pn = rp([(50.5, -33.5, 5), (37.8, -107, 4), (-5, -102, 4), (4.5, -66, 30), (17, -38, 14), (26, -31.5, 6)])
    pa = m3.Manifold.batch_hull([ext(pn, 24), ext(np.asarray(cs(pn).offset(-3.4, m3.JoinType.Round).to_polygons()[0]), 31.5)])
    sc_ = m3.Manifold()
    for x in (-15.4, 15.4):
        for a, b in ((36.5, -42), (18.5, -94)):
            pa -= cylx(a, b, 4.4, 3, x, 16); sc_ += screw(a, b, 3.9, x - np.sign(x) * 0.9, 1.1, 0.7 + a)
    mg = ext(rp([(37.5, -112.5, 1), (-7, -108, 1), (12, -28, 2), (50, -31, 6)]), 13.6)
    bl = m3.Manifold()
    for k in range(2):
        bl += T(lathe([(0, 5.6), (20, 5.7), (22, 5.6), (27, 4.8), (31, 2.6), (32, 0.6)], 14), [[1, 0, 0, 0], [0, 1, 0, -25.5 - 11 * k], [0, 0, 1, -17 + 3.4 * k]])
    return dict(name='COLT', fist=(27, -64), up=16.9, group=0, parts=[
        ('COLT_S', 'blue', s), ('COLT', 'bright', br), ('COLT_S', 'blue', bu), ('COLT', 'blue', fr), ('COLT', 'black', sm), ('COLT', 'black', ha), ('COLT', 'bright', tr), ('COLT', 'black', sc_), ('COLT', 'grip', pa),
        ('COLT_M', 'blue', mg + ext(rp([(-9, -109, 2), (40, -114, 1), (40.6, -117.5, 1.5), (-10, -112.5, 2)]), 19)), ('COLT_M', 'brass', bl)])


def win():
    body = ext(rp([(205, -43, 2), (205, 17.2, 1), (44, 17.6, 14), (6, 5, 12), (-10, -12, 8), (-10, -38, 8), (16, -46.5, 10)], 6), 40) ^ sec(rp([(-16.8, -49, 3), (16.8, -49, 3), (16.8, 17.6, 10), (-16.8, 17.6, 10)], 6), -30, 206)
    body -= ext(rp([(100, -8, 3), (170, -8, 3), (170, 11, 4), (100, 11, 4)]), 14, 17); body -= box(84, 188, -60, -34, -11, 11); body -= box(-30, 22, -4, 30, -4.2, 4.2)
    bolt = ext(rp([(80, -9), (166, -9), (166, 10.5), (80, 10.5)]), 22, 0.4) - ext(rp([(150, -3), (168, -3), (168, 4), (150, 4)]), 5, 11) + ext(rp([(92, -36), (184, -40), (184, -37), (92, -31)]), 19)
    gu = ext(rp([(92, -42), (90, -50, 6), (74, -67.5, 14), (26, -67.5, 16), (10, -52, 9), (2, -44), (2, -40), (92, -40)], 6), 13) - ext(rp([(82, -45.5, 3), (72, -63.5, 11), (29, -63.5, 12), (16, -51, 7), (18, -45.5, 3)], 6), 30)
    tr = ext(rp([(43, -40), (51, -40), (47.5, -52, 14), (51.5, -60.5, 1.5), (47.5, -61.8, 1.5), (42, -51, 14)]), 7)
    ha = ext(rp([(2, -10), (16, -8), (13, 6, 7), (0, 13.5, 6), (-16, 15.4, 2), (-21.5, 13.6, 2), (-13, 8.5, 6), (-4, 0, 6)]), 7.6)
    for k in range(5):
        ha -= box(-19.5 + k * 2.0, -18.6 + k * 2.0, 14.2, 30, -6, 6)
    sm = m3.Manifold()
    for x in (-16.8, 16.8):
        for a, b, r in ((22, -30, 4.2), (76, -28, 3.4), (150, -24, 3.4), (190, -30, 3.0)):
            sm += screw(a, b, r, x, 0.7, a * 0.7 + x)
    ba = lathe([(200, 13.6), (222, 13.6), (224, 11.9), (330, 11.0), (520, 10.3), (713, 10.0), (715, 9.4)], 24) - cyl(690, 730, 8.6, n=20)
    tu = lathe([(200, 12.2), (556, 12.2), (557, 13.4), (569, 13.4), (571, 11.5)], 20, -27.5)
    bd = sec(m3.CrossSection.batch_hull([cs(circ(12.7, 24)), cs(circ(14.8, 24, (0, -27.5)))]), 532, 545) + cylx(538.5, -13.8, 3.2, 27)
    arm = box(196, 338, -33, -22.5, -16.6, -13.8) + box(196, 338, -33, -22.5, 13.8, 16.6)
    p = [(322, 13.5), (323, 17.4), (327, 19.6)]
    for k in range(15):
        a = 331 + k * 8.4; p += [(a, 20.2), (a + 5.4, 20.2), (a + 6.0, 18.6), (a + 7.8, 18.6)]
    pump = lathe(p + [(458, 20.0), (463, 18.0), (464, 13.5)], 20, -27.5)
    st = cr([(6, -20, 21.5, 15.8, 3), (-22, -21.5, 19, 15.6), (-55, -27, 18.6, 15.2), (-88, -34, 21, 15.8), (-125, -40, 27, 17.4), (-175, -47, 38, 19.4), (-240, -55, 49, 20.8), (-310, -63, 58, 21.4), (-346, -67, 62, 21.2)], 3)
    st = loft(st, n=22)
    bp = loft([(-345.5, -67, 62.2, 21.4), (-351, -67.5, 61.8, 21.0), (-353, -67.6, 59, 19)], n=22)
    bead = m3.Manifold.sphere(2.7, 12).translate((0, 17.2, -707)) + cyly(707, 8, 16, 1.7)
    return dict(name='WIN', fist=(-36, -30), up=16.1, group=1, parts=[
        ('WIN', 'blue', body), ('WIN', 'bright', bolt), ('WIN', 'blue', gu), ('WIN', 'bright', tr), ('WIN', 'black', ha), ('WIN', 'black', sm), ('WIN', 'blue', ba - cyl(700, 730, 8.6, n=20)), ('WIN', 'blue', tu), ('WIN', 'blue', bd),
        ('WIN', 'brass', bead), ('WIN', 'wood', st), ('WIN', 'black', bp), ('WIN_P', 'wood', pump), ('WIN_P', 'blue', arm)])


def tommy():
    rec = ext(rp([(-4, -14), (268, -14), (268, 19), (6, 19, 8), (-4, 9, 6)]), 60) ^ sec(rp([(-18.6, -14), (18.6, -14), (18.6, 19, 6), (-18.6, 19, 6)]), -10, 270)
    rec -= box(92, 226, 15.5, 30, -3.6, 3.6); rec -= ext(rp([(138, 1, 3), (186, 1, 3), (186, 24), (138, 24)]), 16, 16.5); rec -= box(171, 214, -20, 2, -17, 17)
    rec += ext(rp([(258, -16), (274, -16), (274, 17), (258, 17)]), 34)
    fr = ext(rp([(-24, -13.8), (166, -13.8), (166, -30, 2), (124, -32, 4), (60, -35, 2), (34, -46, 6), (-12, -46, 5), (-24, -38, 4)]), 29)
    gu = ext(rp([(122, -30), (120, -46, 9), (108, -60, 12), (74, -62, 12), (60, -52, 6), (60, -30)], 6), 11.5) - ext(rp([(116, -34, 3), (114.5, -46, 8), (106, -56, 9), (77, -58, 9), (66.5, -48, 6), (67, -34, 3)], 6), 30)
    tr = ext(rp([(86, -30), (93, -30), (90.5, -42, 12), (94, -52, 1.5), (90.3, -53, 1.5), (85, -42, 13)]), 7)
    kn = cyly(196, 18.5, 25, 5.5) + cyly(196, 24.5, 34, 9.6, n=20) - box(180, 212, 28.5, 40, -2.6, 2.6)
    for k in range(20):
        t = k / 20 * 2 * pi; kn -= cyly(196 + 10.2 * np.cos(t), 24, 36, 0.9, 10.2 * np.sin(t), n=6)
    si = ext(rp([(6, 18), (38, 18), (36, 23.5, 1.5), (8, 23.5, 1.5)]), 15)
    for x in (-6.4, 6.4):
        si += ext(rp([(8, 22), (31, 22), (27, 33.5, 4), (12, 33.5, 4)]), 2.0, x)
    si += ext(rp([(14, 23), (17, 23), (17, 31), (14, 31)]), 9.6) - ext(circ(1.5, 12, (0, 0)), 1).translate((0, 27.5, 0)) - box(10, 20, 28.2, 34, -1.5, 1.5)
    fin = [(268, 15.5), (273, 15.5)]
    for k in range(20):
        a, r = 274 + k * 4.9, 16.6 - k * 0.11; fin += [(a, 11.4), (a + 2.3, 11.4), (a + 2.35, r), (a + 4.8, r)]
    fin += [(373, 11.4), (378, 9.7), (500, 9.0)]
    ba = lathe(fin, 18)
    co = lathe([(498, 11.2), (500, 12.0), (560, 12.0), (564, 11.4), (570, 9.6)], 22) - cyl(560, 580, 6.4, n=16)
    for k in range(4):
        co -= box(516 + k * 9, 520.5 + k * 9, 4, 20, -14, 14)
    co += ext(rp([(546, 8), (567, 8), (563, 20, 2), (556, 28.4, 1.5), (552, 28.4, 1)]), 2.6)
    mo = ext(rp([(262, -21), (300, -21), (372, -21, 3), (372, -12, 2), (330, -13), (262, -13)]), 15) + sec(m3.CrossSection.batch_hull([cs(circ(12.6, 20)), cs(rp([(-7.5, -21), (7.5, -21), (7.5, -10), (-7.5, -10)]))]), 374, 384) - cyl(370, 390, 9.2)
    dr = [(-26, 13), (-25, 16), (-22.6, 17), (-22.6, 58), (-24.2, 60), (-24.2, 71), (-21.5, 78.5), (-18, 80.2), (18, 80.2), (21.5, 78.5), (24.2, 71), (24.2, 60), (22.6, 58), (22.6, 17), (25, 16), (26, 13)]
    # naboje leżą równolegle do lufy: oś bębna idzie wzdłuż broni, tarcze patrzą w przód i w tył, z boku widać wąską krawędź
    DA, DB = 193, -91
    drum = lathe([(DA + q, r) for q, r in dr], 44, DB)
    for k in range(6):  # tłoczone żebra na obu tarczach
        t = k / 6 * 2 * pi + 0.52; c, s = np.cos(t), np.sin(t)
        q = np.array([(20, -3.0), (56, -4.6), (56, 4.6), (20, 3.0)]) @ [[c, s], [-s, c]] + [0, DB]; drum += sec(q, DA - 24.5, DA + 24.5)
    drum += sec(rp([(-22, DB - 2.6, 2), (22, DB - 2.6, 2), (22, DB + 2.6, 2), (-22, DB + 2.6, 2)]), DA + 24, DA + 29) + cyl(DA + 22, DA + 30.5, 7, DB)  # klucz do nakręcania z przodu
    drum += ext(rp([(174, -30), (212, -30), (212, -8), (174, -8)]), 33) + box(171.5, 214.5, -22, -18.5, -21, 21)  # szyjka i prowadnice wsuwane z boku w komorę
    rv = m3.Manifold()
    for e in (DA - 24.9, DA + 23.5):
        for k in range(8):
            t = k / 8 * 2 * pi; rv += cyl(e, e + 1.4, 2.1, DB + 65.5 * np.sin(t), 65.5 * np.cos(t), n=8)
    sm = m3.Manifold()
    for a, b, l in ((50, -26, -0.5), (104, -24, 0.35)):
        c, s = np.cos(l), np.sin(l); sm += cylx(a, b, 5.0, 3.2, -15.6) + ext(rp([(-3, -2.6, 2), (21, -1.8, 1.5), (21, 1.8, 1.5), (-3, 2.6, 2)]) @ [[c, s], [-s, c]] + [a, b], 2.4, -17.4)
    sm += ext(rp([(150, -20, 2), (170, -18, 2), (170, -26, 2), (128, -30, 2), (128, -26, 2)]), 3, -15.4)
    for x in (-14.6, 14.6):
        for a, b in ((6, -28), (150, -22)):
            sm += screw(a, b, 3.4, x, 0.8, a)
    g1 = loft(cr([(-34, 50, 23, 14.6, 3), (-48, 47, 20, 15.2), (-60, 47, 22.5, 15.8), (-74, 43, 19.5, 15.8), (-87, 43, 22, 16.2), (-101, 38.5, 19.5, 16.2), (-115, 38, 23, 17), (-132, 34, 24.5, 17.6), (-139, 33, 21, 14)], 3), 'b', 20)
    g2 = loft(cr([(-19, 352, 19, 12.5, 3), (-31, 351, 18, 14.6), (-42, 351, 20.5, 15.4), (-55, 349, 17.4, 15.2), (-67, 349, 20, 15.8), (-80, 347, 17.4, 15.6), (-92, 347, 20.5, 16.4), (-108, 346, 22.5, 17.2), (-116, 346, 19, 13.5)], 3), 'b', 20)
    st = loft(cr([(-8, -29, 13.5, 12, 3), (-30, -30.5, 16.5, 14.6), (-70, -37, 18.5, 16.6), (-120, -48, 25, 18.8), (-180, -63, 38, 20.8), (-250, -80, 52, 22), (-306, -94, 60, 21.8)], 3), n=22)
    ta = ext(rp([(-34, -14), (0, -14), (0, -45, 3), (-34, -40, 6)]), 12); bp = loft([(-305.5, -94, 60.4, 22), (-311, -95, 60, 21.4), (-313, -95.2, 57, 19)], n=22)
    return dict(name='TOMMY', fist=(43, -86), up=30.5, group=2, parts=[
        ('TOMMY', 'blue', rec), ('TOMMY', 'blue', fr + ta), ('TOMMY', 'blue', gu), ('TOMMY', 'bright', tr), ('TOMMY', 'black', si), ('TOMMY', 'black', sm), ('TOMMY', 'blue', mo), ('TOMMY', 'black', bp), ('TOMMY', 'wood', g1), ('TOMMY', 'wood', g2),
        ('TOMMY', 'wood', st), ('TOMMY_B', 'black', kn), ('TOMMY', 'blue2', ba), ('TOMMY', 'blue2', co), ('TOMMY_D', 'blue2', drum), ('TOMMY_D', 'black2', rv)])


def nalewak():
    """pistolet dystrybutora z lat 30.: mosiężny korpus z komorą zaworu, dźwignia w kabłąku, wylewka ze sprężyną"""
    bo = loft(cr([(-66, 0, 13.5, 13.5, 2), (-58, 0, 13.2, 13.2, 2), (-30, 0.5, 13.6, 13.0, 2), (10, 1, 14.6, 13.4, 2), (36, 0.5, 16.5, 15.5, 2), (54, 0, 21, 19.5, 2), (72, 0, 22.5, 21, 2), (88, 0, 20, 19, 2), (100, 0, 14.5, 14.5, 2), (108, 0, 13.5, 13.5, 2)], 4), n=28)
    bo += cyly(68, 14, 31, 16.5, n=28) + cyly(68, -23, -12, 9.5, n=20)
    cap = cyly(68, 30, 35, 18.2, n=28) + cyly(68, 34, 42, 10.5, n=6)
    st = cyly(68, -30, -18, 4.2, n=14) + cylx(68, -27, 4.4, 15, n=14)
    nu = T(cs(circ(18.6, 6)).extrude(17), [[-1, 0, 0, 0], [0, 1, 0, 0], [0, 0, -1, 82]]) + cyl(-100, -80, 15.2, n=24) + cyl(-68, -62, 15.6, n=24)  # przegub i nakrętka węża
    for k in range(4):
        nu += lathe([(-99 + k * 4.4, 15.2), (-97.6 + k * 4.4, 16.3), (-96.4 + k * 4.4, 16.3), (-95 + k * 4.4, 15.2)], 24)
    gu = ext(rp([(-58, -8), (-58, -50, 16), (-40, -67, 12), (60, -67, 18), (88, -44, 14), (90, -10), (82, -10), (81, -41, 9), (57, -60, 13), (-37, -60, 8), (-50.5, -47, 10), (-50.5, -8)], 7), 13) ^ sec(rp([(-6.5, -80, 2.4), (6.5, -80, 2.4), (6.5, 0), (-6.5, 0)]), -70, 100)
    le = ext(rp([(78, -19, 4), (78, -28, 4), (52, -31, 10), (20, -35, 30), (-26, -34.5, 14), (-42, -30, 3.5), (-41, -24.5, 3.0), (-24, -27.5, 14), (20, -28, 30), (52, -23.5, 10)], 6), 14) ^ sec(rp([(-7, -40, 3), (7, -40, 3), (7, -16, 2.5), (-7, -16, 2.5)]), -60, 100)
    pa = [(100, 0), (150, -1), (196, -6), (236, -18), (268, -35), (292, -53)]  # oś wylewki
    q = np.array(cr([(*p, 0, 0) for p in pa], 5))[:, :2]; V, F = [], []; n = 20; t = np.arange(n) / n * 2 * pi; m = len(q); tg = np.gradient(q, axis=0); tg /= np.linalg.norm(tg, axis=1, keepdims=True)
    def tube(r0, r1, e=0.0):
        V, F = [], []
        for i in range(m):
            r = r0 + (r1 - r0) * i / (m - 1); c = q[i] + tg[i] * (e if i == m - 1 else 0); u = np.array([-tg[i, 1], tg[i, 0]]); V += [(r * np.cos(a), c[1] + u[1] * r * np.sin(a), -(c[0] + u[0] * r * np.sin(a))) for a in t]
        F = [f for i in range(m - 1) for k in range(n) for f in ((i * n + k, i * n + n + k, i * n + (k + 1) % n), (i * n + (k + 1) % n, i * n + n + k, i * n + n + (k + 1) % n))]; a, b = len(V), len(V) + 1; V += [(0, q[0, 1], -q[0, 0]), (0, q[-1, 1] + tg[-1, 1] * e, -(q[-1, 0] + tg[-1, 0] * e))]; z = (m - 1) * n
        return solid(np.array(V), np.array(F + [(a, k, (k + 1) % n) for k in range(n)] + [(b, z + (k + 1) % n, z + k) for k in range(n)]))
    sp = tube(11.6, 10.2) - tube(9.2, 8.4, 3) + cyl(98, 118, 15.0, n=24)
    co = m3.Manifold()
    for k in range(9):
        a = 119 + k * 5.0; co += lathe([(a, 11.0), (a + 0.8, 14.0), (a + 2.2, 15.0), (a + 3.6, 14.0), (a + 4.4, 11.0)], 20).translate((0, -0.4 * (k / 8), 0))
    return dict(name='PIST', fist=(5, -8), up=43, group=3, parts=[('PIST', 'brass', bo), ('PIST', 'bright', cap), ('PIST', 'bright', st), ('PIST', 'bright', nu), ('PIST', 'brass', gu), ('PIST_D', 'bright', le), ('PIST', 'bright', sp), ('PIST', 'black', co)])


# warstwy: metal Colta; metal Winchestera; Thompson komora; Thompson bęben i lufa; drewno; pistolet dystrybutora
LAYER = {('COLT', 0): 0, ('WIN', 0): 1, ('TOMMY', 0): 2, ('TOMMY', 1): 3, 'wood': 4, ('PIST', 0): 5}
WOODS = ('wood', 'grip')


def lay(gun, mat):
    return LAYER['wood'] if mat in WOODS else LAYER[(gun, 1 if mat.endswith('2') else 0)]


# ---------------------------------------------------------------- szum i materiały
def h3(i):
    n = (i[:, 0] * 374761393 + i[:, 1] * 668265263 + i[:, 2] * 1274126177) & 0xFFFFFFFF; n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def vn(P, f, s=0):
    p = P * f + s; i = np.floor(p).astype(np.int64); q = p - i; q = q * q * (3 - 2 * q); o = np.zeros(len(P))
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1]); o += h3(i + d) * np.prod(np.where(d, q, 1 - q), 1)
    return o


def fbm(P, f, n=4, s=0):
    o, a, t = 0, 1.0, 0
    for k in range(n):
        o = o + a * vn(P, f * 2 ** k, s + 17 * k); t += a; a *= 0.5
    return o / t


def scan(name, u, v):
    im = np.asarray(Image.open(f'{SC}/{name}.jpg').convert('RGB'), float) / 255; h, w = im.shape[:2]
    x, y = (u % 1) * w - 0.5, (v % 1) * h - 0.5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); fx, fy = (x - i)[:, None], (y - j)[:, None]
    g = lambda a, b: im[b % h, a % w]; return (g(i, j) * (1 - fx) + g(i + 1, j) * fx) * (1 - fy) + (g(i, j + 1) * (1 - fx) + g(i + 1, j + 1) * fx) * fy


def material(mat, P, N, ao, wear, cav):
    """P w milimetrach (x, b, -a); zwraca barwę liniową i szorstkość"""
    mat = mat.rstrip('2'); A = np.stack([P[:, 0], P[:, 1], P[:, 2]], 1); n = len(P)
    big, mid, fine = fbm(A, 1 / 38.0, 3, 5), fbm(A, 1 / 7.0, 4, 9), fbm(A * [1, 1, 0.22], 1 / 0.9, 3, 3)
    if mat in WOODS:
        side = np.abs(N[:, 0]) > np.maximum(np.abs(N[:, 1]), 0.35); v = np.where(side, P[:, 1], P[:, 0] + 60) + 3.0 * (vn(A, 1 / 45.0) - 0.5)
        if mat == 'grip':
            c = scan('dark_wood_c', (P[:, 1] + 0.3 * P[:, 2]) / 260, (P[:, 2] - 0.3 * P[:, 1]) / 170) ** 2.2
        else:
            c = scan('rosewood_veneer1_c', v / 230, P[:, 2] / 620 + 0.13) ** 2.2
        l = c @ [0.3, 0.59, 0.11]; l = l / l.mean(); gr = np.clip(l, 0.3, 1.9) ** 0.85
        base = np.array([0.250, 0.140, 0.070]) if mat == "wood" else np.array([0.215, 0.122, 0.064]); c = base * gr[:, None] * (0.75 + 0.5 * big)[:, None]
        w = np.clip(wear * 1.25 - 0.25 + 0.5 * (mid - 0.5), 0, 1)[:, None] * 0.7; c = c * (1 - w) + w * np.array([0.38, 0.235, 0.125]) * gr[:, None] ** 0.5
        ro = 0.40 + 0.20 * (1 - np.clip(gr, 0, 1.4) / 1.4) + 0.12 * (mid - 0.5) + 0.16 * w[:, 0]
        dirt = np.clip((1 - ao) * 1.3 + cav * 0.8 - 0.2, 0, 1)[:, None]; c = c * (1 - 0.62 * dirt); return c, ro + 0.15 * dirt[:, 0]
    base = {'blue': (0.205, 0.210, 0.226), 'black': (0.135, 0.135, 0.142), 'bright': (0.50, 0.49, 0.47), 'brass': (0.60, 0.455, 0.250)}[mat]
    c = np.array(base) * (0.82 + 0.36 * big)[:, None]; ro = {'blue': 0.33, 'black': 0.42, 'bright': 0.30, 'brass': 0.34}[mat] + 0.20 * (mid - 0.45) + 0.10 * (fine - 0.5)
    if mat in ('blue', 'black'):
        c = c * (1 + np.stack([0.20 * (mid - 0.5), 0.05 * (mid - 0.5), -0.15 * (mid - 0.5)], 1))  # oksyda miejscami brązowieje
        w = np.clip(wear * 1.7 - 0.42 + 0.95 * (mid - 0.5) + 0.5 * (fine - 0.5), 0, 1) ** 1.2
        t = np.floor(P[:, 1] * 1.3 + 0.35 * P[:, 2] * np.where(vn(A, 1 / 30.0, 2) > 0.5, 0.1, -0.06)); sc = (h3(np.stack([t.astype(np.int64), np.floor(P[:, 2] / 26).astype(np.int64), np.floor(P[:, 0] / 12).astype(np.int64)], 1)) > 0.972) * (vn(A, 1 / 5.0, 8) > 0.52)
        w = np.clip(w + 0.35 * sc * ao, 0, 1)[:, None]; c = c * (1 - w) + w * np.array([0.54, 0.52, 0.495]); ro = ro * (1 - 0.35 * w[:, 0])
    d = np.clip((1 - ao) * 1.25 + cav * 0.7 - 0.25 + 0.5 * (mid - 0.5), 0, 1)[:, None]  # kurz i smar w zakamarkach
    c = c * (1 - 0.72 * d) + d * np.array([0.020, 0.016, 0.012]); ro = ro + 0.32 * d[:, 0]
    return c, np.clip(ro, 0.16, 0.9)


def bump(mat, P):
    """drobna rzeźba w milimetrach: kratka okładzin"""
    if mat != 'grip':
        return None
    u, v = (P[:, 1] + 0.55 * P[:, 2]) / 2.3, (P[:, 1] - 1.05 * P[:, 2]) / 2.3; f = lambda t: 1 - np.abs((t % 1) * 2 - 1); h = np.minimum(f(u), f(v)) * 0.62
    k = np.minimum(np.hypot(P[:, 1] + 42, P[:, 2] + 36.5), np.hypot(P[:, 1] + 94, P[:, 2] + 18.5)); e = np.clip((k - 7.2) * 1.2, 0, 1); return h * e + 0.45 * (1 - e)


# ---------------------------------------------------------------- wypalanie
def tri_of(m, tol=0.004):
    g = m.to_mesh(); V, F = np.asarray(g.vert_properties[:, :3], float), np.asarray(g.tri_verts, int)
    V, i = np.unique(np.round(V / tol), axis=0, return_inverse=True); V = V * tol; F = i.reshape(-1)[F]
    return V, F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]


def crease(P, F, deg=38):
    """normalna w każdym narożu: średnia ścian sąsiednich odchylonych mniej niż deg"""
    fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); ar = np.linalg.norm(fn, axis=1); fu = fn / np.maximum(ar, 1e-12)[:, None]
    from collections import defaultdict
    at = defaultdict(list)
    for f, t in enumerate(F):
        for v in t:
            at[v].append(f)
    N = np.zeros((len(F), 3, 3)); c = np.cos(np.radians(deg))
    for f, t in enumerate(F):
        for k, v in enumerate(t):
            q = np.array(at[v]); q = q[fu[q] @ fu[f] > c]; s = fn[q].sum(0) if len(q) else fu[f]; l = np.linalg.norm(s); N[f, k] = s / l if l > 1e-12 else fu[f]
    return N, fu, ar / 2


def raster(uv, F):
    tri, ba = np.full((R, R), -1), np.zeros((R, R, 3)); U = uv[F] * R
    for f, t in enumerate(U):
        lo, hi = np.floor(t.min(0) - 0.5).astype(int).clip(0, R - 1), np.ceil(t.max(0) + 0.5).astype(int).clip(0, R - 1)
        x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1)); p = np.stack([x + 0.5, y + 0.5], -1) - t[0]; a, b = t[1] - t[0], t[2] - t[0]; de = a[0] * b[1] - a[1] * b[0]
        if abs(de) < 1e-9:
            continue
        v, w = (p[..., 0] * b[1] - p[..., 1] * b[0]) / de, (a[0] * p[..., 1] - a[1] * p[..., 0]) / de; k = (v >= -1e-3) & (w >= -1e-3) & (v + w <= 1.001)
        tri[y[k], x[k]] = f; ba[y[k], x[k]] = np.stack([1 - v[k] - w[k], v[k], w[k]], -1)
    return tri, ba


def fill(im, ok, it=12):
    im = im.copy(); ok = ok.copy()
    for _ in range(it):
        s, w = np.zeros_like(im), np.zeros(ok.shape)
        for d in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            k = np.roll(ok, d, (0, 1)); s += np.roll(im, d, (0, 1)) * k[..., None]; w += k
        q = ~ok & (w > 0); im[q] = s[q] / w[q][:, None]; ok |= q
    im[~ok] = im[ok].mean(0); return im


GUNS = [colt, win, tommy, nalewak]


def prepare(fn):
    """część po części: trójkąty widoczne z zewnątrz, normalne naroży"""
    g = fn(); rng = np.random.default_rng(1); allt = []
    for part, mat, m in g['parts']:
        P, F = tri_of(m); allt.append((part, mat, P, F))
    # przy zasłanianiu nie liczą się części wymienne (magazynek w chwycie) ani te, które odjeżdżają (zamek)
    def occ(part):
        s = [(P, F) for q, _, P, F in allt if (q == part or not (q.endswith('_M') or part.endswith('_M') or {q, part} <= {'COLT', 'COLT_S'} and part == 'COLT'))]
        o, V, T_ = 0, [], []
        for P, F in s:
            V.append(P); T_.append(F + o); o += len(P)
        return trimesh.Trimesh(np.concatenate(V), np.concatenate(T_), process=False)
    oc = {p: occ(p) for p in {t[0] for t in allt}}; out = []
    for part, mat, P, F in allt:
        N, fu, ar = crease(P, F); vis = np.zeros(len(F), bool)
        for _ in range(40):
            r = np.sqrt(rng.random(len(F)))[:, None]; s = rng.random(len(F))[:, None]; X = P[F[:, 0]] * (1 - r) + P[F[:, 1]] * r * (1 - s) + P[F[:, 2]] * r * s
            vis |= ~oc[part].ray.intersects_any(X + fu * 0.05, rt.hemi(fu, rng))
        k = vis & (ar > 1e-5)
        if k.any():
            out.append((part, mat, P, F[k], N[k]))
        print(f'  {part:8s} {mat:7s} {len(F):5d} -> {k.sum():5d} trójkątów', flush=True)
    return g, out, oc


def job(li):
    rng = np.random.default_rng(li); items = []
    for fn in GUNS:
        nm = {'colt': 'COLT', 'win': 'WIN', 'tommy': 'TOMMY', 'nalewak': 'PIST'}[fn.__name__]
        if li != LAYER['wood'] and LAYER.get((nm, 0)) != li and LAYER.get((nm, 1)) != li:
            continue
        g, ps, oc = prepare(fn); items += [(g, oc[p], p, mat, P, F, N) for p, mat, P, F, N in ps if lay(nm, mat) == li]
    area = sum(np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1).sum() / 2 for _, _, _, _, P, F, _ in items); tpu = np.sqrt(R * R * 0.82 / area)
    co = xatlas.ChartOptions(); co.max_cost = 2.4; co.normal_deviation_weight = 1.4
    for _ in range(40):
        a = xatlas.Atlas()
        for _, _, _, _, P, F, N in items:  # rozcięcie na ostrych krawędziach: jedna normalna na wierzchołek
            a.add_mesh(P[F].reshape(-1, 3).astype(np.float32), np.arange(F.size).reshape(-1, 3).astype(np.uint32), N.reshape(-1, 3).astype(np.float32))
        po = xatlas.PackOptions(); po.resolution = R; po.padding = 5; po.texels_per_unit = float(tpu); po.bruteForce = False; po.create_image = False; a.generate(co, po)
        if a.atlas_count == 1 and a.width <= R and a.height <= R:
            break
        tpu *= 0.96
    C, NM, OK = np.zeros((R, R, 3)), np.tile([0.0, 0, 0.6], (R, R, 1)), np.zeros((R, R), bool); res = []
    for n, (g, oc, part, mat, P0, F0, N0) in enumerate(items):
        vm, F, uv = a.get_mesh(n); vm = vm.astype(int); F = F.astype(int); uv = uv * [a.width / R, a.height / R]; P, NV = P0[F0].reshape(-1, 3)[vm], N0.reshape(-1, 3)[vm]
        tri, ba = raster(uv, F); q = np.flatnonzero(tri.ravel() >= 0); t, b = tri.ravel()[q], ba.reshape(-1, 3)[q]
        X = (P[F[t]] * b[..., None]).sum(1); Ng = (NV[F[t]] * b[..., None]).sum(1); Ng /= np.maximum(np.linalg.norm(Ng, axis=1, keepdims=True), 1e-9)
        # zaokrąglone krawędzie: średnia normalna próbek powierzchni w małym promieniu
        ar = np.linalg.norm(np.cross(P0[F0[:, 1]] - P0[F0[:, 0]], P0[F0[:, 2]] - P0[F0[:, 0]]), axis=1) / 2; ns = int(min(max(ar.sum() * 14, 4000), 700000)); f = rng.choice(len(F0), ns, p=ar / ar.sum())
        r, s = np.sqrt(rng.random(ns))[:, None], rng.random(ns)[:, None]; w = np.concatenate([1 - r, r * (1 - s), r * s], 1); S = (P0[F0[f]] * w[..., None]).sum(1); SN = (N0[f] * w[..., None]).sum(1); SN /= np.linalg.norm(SN, axis=1, keepdims=True)
        rad = 1.5 if mat in WOODS else 0.95; D, I = cKDTree(S).query(X, 40, workers=1); W_ = np.clip(1 - (D / rad) ** 2, 0, 1) * np.clip((SN[I] * Ng[:, None]).sum(2) + 0.75, 0, 1); W_[:, 0] += 0.05
        Nr = (SN[I] * W_[..., None]).sum(1); Nr /= np.maximum(np.linalg.norm(Nr, axis=1, keepdims=True), 1e-9)
        D2, I2 = cKDTree(S[::4]).query(X, 48, workers=1); S4 = S[::4]; hh = ((S4[I2] - X[:, None]) * Ng[:, None]).sum(2); rr = np.maximum(D2[:, -1:], 0.6); cv = -(hh / rr).mean(1) * 2.6; wear, cav = np.clip(cv, 0, 1), np.clip(-cv, 0, 1)
        h = bump(mat, X)
        if h is not None:
            e = 0.25; tx = np.cross(Nr, [0, 1.0, 0]); tx /= np.maximum(np.linalg.norm(tx, axis=1, keepdims=True), 1e-6); ty = np.cross(Nr, tx); Nr = Nr - tx * ((bump(mat, X + tx * e) - h) / e)[:, None] - ty * ((bump(mat, X + ty * e) - h) / e)[:, None]; Nr /= np.linalg.norm(Nr, axis=1, keepdims=True)
        vis = np.zeros(len(q)); o = X + Ng * 0.06; nr = 40
        for _ in range(nr):
            vis += ~oc.ray.intersects_any(o, rt.hemi(Ng, rng))
        im, ok = np.zeros((R, R, 1)), np.zeros((R, R), bool); im.reshape(-1)[q] = vis / nr; ok.ravel()[q] = 1; g2, w2 = np.zeros((R, R, 1)), np.zeros((R, R))
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                g2 += np.roll(im, (dy, dx), (0, 1)) * np.roll(ok, (dy, dx), (0, 1))[..., None]; w2 += np.roll(ok, (dy, dx), (0, 1))
        ao = (g2[..., 0] / np.maximum(w2, 1)).ravel()[q]; col, ro = material(mat, X, Ng, np.clip(ao * 1.2, 0, 1), wear, cav); col = col * (0.25 + 0.75 * np.clip(ao * 1.2, 0, 1))[:, None]
        if mat == 'grip':
            col = col * (0.62 + 0.6 * h)[:, None]
        E1, E2 = P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]; d1, d2 = uv[F[:, 1]] - uv[F[:, 0]], uv[F[:, 2]] - uv[F[:, 0]]; de = d1[:, 0] * d2[:, 1] - d2[:, 0] * d1[:, 1]; de = np.where(np.abs(de) < 1e-14, 1e-14, de)[:, None]
        Tn, Bn = ((E1 * d2[:, 1:] - E2 * d1[:, 1:]) / de)[t], ((E2 * d1[:, :1] - E1 * d2[:, :1]) / de)[t]
        for V in (Tn, Bn):
            V -= Ng * (V * Ng).sum(1, keepdims=True); V /= np.maximum(np.linalg.norm(V, axis=1, keepdims=True), 1e-12)
        nx, ny = (Nr * Tn).sum(1), -(Nr * Bn).sum(1); l = np.maximum(np.hypot(nx, ny) / 0.85, 1); C.reshape(-1, 3)[q] = col; NM.reshape(-1, 3)[q] = np.stack([nx / l, ny / l, ro], -1); OK.ravel()[q] = 1
        fa, fb = g['fist']; G = np.stack([P[:, 0], P[:, 1] - fb, P[:, 2] + fa], 1) * K
        v = np.concatenate([G, NV, uv, np.zeros((len(uv), 1))], 1); vu, inv = np.unique(np.round(v, 5), axis=0, return_inverse=True); res.append((part, li, vu, inv.reshape(-1)[F], 0))
    C, NM = fill(C, OK), fill(NM, OK); hf = lambda x: x.reshape(512, 2, 512, 2, -1).mean((1, 3)); c, n = np.clip(hf(C), 0, 1) ** (1 / 2.2), hf(NM)
    print('warstwa %d: teksele/mm %.2f, pokrycie %d%%, %d trójkątów' % (li, tpu / 2, OK.mean() * 100, sum(len(r[3]) for r in res)), flush=True)
    return li, c, np.concatenate([n[..., :2] * 0.5 + 0.5, n[..., 2:]], 2), res


def lods():
    """uproszczone sylwetki do rąk postaci: jednolity kolor części (warstwa 254 = metal, 255 = drewno)"""
    out = []
    for fn, tg in zip(GUNS, (260, 420, 620, 220)):
        g = fn(); fa, fb = g['fist']; sets = {}
        for part, mat, m in g['parts']:
            if part.endswith('_M') or mat == 'brass':
                continue
            P, F = tri_of(m); sets.setdefault(mat in WOODS, []).append((P, F, mat))
        area = {k: sum(np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1).sum() for P, F, _ in v) for k, v in sets.items()}
        for wood, v in sets.items():
            o, V, T_ = 0, [], []
            for P, F, _ in v:
                V.append(P); T_.append(F + o); o += len(P)
            V, T_ = np.concatenate(V), np.concatenate(T_); n = int(tg * area[wood] / sum(area.values()))
            V, T_ = fast_simplification.simplify(V.astype(np.float32), T_.astype(np.int32), target_count=max(n, 60), agg=6); V = np.asarray(V, float); T_ = np.asarray(T_, int); N, fu, ar = crease(V, T_, 50); k = ar > 1e-4; T_, N = T_[k], N[k]
            G = np.stack([V[:, 0], V[:, 1] - fb, V[:, 2] + fa], 1) * K; v9 = np.concatenate([G[T_].reshape(-1, 3), N.reshape(-1, 3), np.zeros((T_.size, 3))], 1); vu, inv = np.unique(np.round(v9, 5), axis=0, return_inverse=True)
            out.append((g['name'] + '_L', 255 if wood else 254, vu, inv.reshape(-1, 3), 0))
    return out


def preview(res, path):
    """gotowe modele z wypalonymi teksturami, oświetlone jak w grze"""
    import gltf
    ims = []; byg = {}
    for li, c, n, ms in res:
        p, q = f'{path}.{li}_c.png', f'{path}.{li}_n.png'; Image.fromarray((c * 255).astype(np.uint8)).save(p); Image.fromarray((n * 255).clip(0, 255).astype(np.uint8)).save(q)
        for name, _, v, F, _ in ms:
            m = gltf.Mat(name); m.col, m.nrm, m.rgb_rough, m.metal = p, q, 1, 0.0 if li == LAYER['wood'] else 1.0
            if not name.endswith('_M'):
                byg.setdefault(name.split('_')[0], []).append(gltf.Mesh(v[:, :3], v[:, 3:6], v[:, 6:8].copy(), F, m, name))
    for g, ms in byg.items():
        sc = rt.Scene().add(ms).done(); P = np.concatenate([m.P for m in ms]); lo, hi = P.min(0), P.max(0); ce = (lo + hi) / 2; r = np.linalg.norm(hi - lo)
        for yaw, pit, z in ((-1.45, 0.12, 0.80), (1.35, 0.25, 0.80), (-0.60, 0.45, 0.74)):  # lewy bok, prawy bok, z tyłu z góry
            o, d = rt.camera(ce + r * z * np.array([np.sin(yaw), pit, np.cos(yaw)]), ce, 48, 760, 400)
            sky = lambda q: np.where(q[:, 1:2] > 0, np.array([0.75, 0.80, 0.88]) * (0.35 + 0.9 * q[:, 1:2]) + 2.2 * (np.abs(q[:, :1] + 0.4) < 0.16) * (q[:, 1:2] > 0.35), np.array([0.16, 0.15, 0.14]))
            x, _ = rt.shade(sc, o, d, [(ce + r * np.array([np.sin(yaw + 0.8), 1.5, np.cos(yaw + 0.8)]) * 1.6, 0.04, np.full(3, 7.0 * r * r))], sky, 6, np.random.default_rng(0), 1, 0.30); ims.append(rt.tone(x, 1.0).reshape(400, 760, 3))
    o = np.concatenate([np.concatenate(ims[i:i + 3], 1) for i in range(0, len(ims), 3)], 0); Image.fromarray((o * 255).astype(np.uint8)).save(path, quality=92)


if __name__ == '__main__':
    only = [int(x) for x in sys.argv[2:]]
    with Pool(4) as p:
        lo = p.apply_async(lods); res = p.map(job, only or range(6), 1); lo = lo.get()
    preview(res, os.path.join(WORK, 'bron.jpg'))
    if not only:
        for li, c, n, _ in res:
            Image.fromarray((c * 255 + 0.5).astype(np.uint8)).save(f'{SC}/bron_{li}_c.jpg', quality=91, subsampling=0); Image.fromarray((n * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(f'{SC}/bron_{li}_n.jpg', quality=91, subsampling=0)
        ms = [m for r in res for m in r[3]] + lo; b = [struct.pack('<4sI', b'MOD1', sum(len(m[3]) for m in ms))]
        for name, li, v, F, fl in ms:
            b.append(struct.pack('<16sIIII', name.encode(), li, fl, len(v), F.size)); b.append(np.round(v[:, :3] * 8192).astype('<i2').tobytes()); b.append(np.round(v[:, 3:6] * 127).astype('i1').tobytes())
            b.append(np.round(np.clip(v[:, 6:8], 0, 1) * 65535).astype('<u2').tobytes()); b.append(np.round(v[:, 8] * 255).astype('u1').tobytes()); b.append(F.astype('<u2').tobytes())
        raw = b''.join(b); open(f'{OUT}/bron.bin', 'wb').write(struct.pack('<I', len(raw)) + zlib.compress(raw, 9)); print('bron.bin', len(raw) // 1024, 'KB')
