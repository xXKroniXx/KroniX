"""Tapety, linoleum, dywany i firanka rysowane od zera (własne wzory w duchu lat 20. i 30.).
python3 -I tapety.py [podgląd.jpg] [NAZWA...] -> ../../assets/scans/NAZWA_{c,n}.jpg (512x512)

Większość wzorów jest barwiona w grze (MK_DYE): alfa mówi, co jest tłem (część A, barwa tła), a co ornamentem (część B, ornament ma własne kolory
i dostaje tylko ton). Dlatego jeden wzór daje tyle ścian, ile par barw. Tapeta: kafel 53 x 53 cm (raport rolki); dywan: cały na jednej warstwie."""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(HERE, '..', '..', 'assets', 'scans')
S, TAU = 2048, 2 * np.pi


def blur(a, r):
    f = np.fft.fftfreq(a.shape[0])[:, None]; g = np.fft.fftfreq(a.shape[1])[None]; k = np.exp(-2 * (np.pi * r) ** 2 * (f ** 2 + g ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(a, axes=(0, 1)) * (k if a.ndim == 2 else k[..., None]), axes=(0, 1)))


def noise(n, r, seed):
    a = blur(np.random.default_rng(seed).normal(size=(n, n)), r) if r else np.random.default_rng(seed).normal(size=(n, n)); return a / a.std()


def hx(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def mix(a, b, t): return tuple(int(x + (y - x) * t) for x, y in zip(a, b))
def ton(c, k): return tuple(int(min(255, max(0, x * k))) for x in c)


class Pl:
    """płótno zawijane na brzegach: col = kolor, wz = ornament (1) czy tło (0), wy = wysokość do reliefu"""
    def __init__(s, tlo=(188, 188, 188), wrap=True):
        s.c = Image.new('RGB', (S, S), tlo); s.w = Image.new('L', (S, S), 0); s.h = Image.new('L', (S, S), 0); s.dc, s.dw, s.dh = ImageDraw.Draw(s.c), ImageDraw.Draw(s.w), ImageDraw.Draw(s.h); s.wrap = wrap; s.mir = 0

    def _rep(s, P):
        P = np.asarray(P, float); W = [P]
        if s.mir & 1: W += [np.stack([1 - q[:, 0], q[:, 1]], 1) for q in W]
        if s.mir & 2: W += [np.stack([q[:, 0], 1 - q[:, 1]], 1) for q in W]
        for q in W:
            if not s.wrap: yield q; continue
            lo, hi = q.min(0) - 0.03, q.max(0) + 0.03
            for i in range(int(np.floor(-hi[0])) + 0, 2):
                for j in range(int(np.floor(-hi[1])) + 0, 2):
                    if hi[0] + i > 0 and lo[0] + i < 1 and hi[1] + j > 0 and lo[1] + j < 1: yield q + [i, j]

    def poly(s, P, col, h=200, w=255):
        for q in s._rep(P):
            t = [tuple(x) for x in q * S]
            if col is not None: s.dc.polygon(t, fill=col)
            if w is not None: s.dw.polygon(t, fill=w)
            if h is not None: s.dh.polygon(t, fill=h)

    def line(s, P, r, col, h=150, w=255, r1=None):
        """linia o grubości r (ułamek kafla), zwężająca się do r1"""
        P = np.asarray(P, float); t = np.gradient(P, axis=0); t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9); n = np.stack([-t[:, 1], t[:, 0]], 1); k = np.linspace(r, r if r1 is None else r1, len(P))[:, None]
        s.poly(np.r_[P + n * k, (P - n * k)[::-1]], col, h, w)
        if r1 is None: s.disc(P[0], r, col, h, w); s.disc(P[-1], r, col, h, w)

    def disc(s, p, r, col, h=200, w=255, ry=None, ang=0.0):
        a = np.linspace(0, TAU, 40, endpoint=False); x, y = np.cos(a) * r, np.sin(a) * (ry or r); c, q = np.cos(ang), np.sin(ang); s.poly(np.stack([p[0] + x * c - y * q, p[1] + x * q + y * c], 1), col, h, w)


def bez(*p, n=40):
    t = np.linspace(0, 1, n)[:, None]; p = [np.asarray(q, float) for q in p]
    while len(p) > 1: p = [a * (1 - t) + b * t for a, b in zip(p, p[1:])]
    return p[0]


def pol(p, a, r): return np.array([p[0] + np.cos(a) * r, p[1] + np.sin(a) * r])


def leaf(o, p, ang, L, W, col, zyl=True, wyg=0.0, zab=0):
    """liść z nerwem; wyg: wygięcie, zab: ząbki brzegu"""
    t = np.linspace(0, 1, 34); w = np.sin(np.pi * t ** 0.8) ** 0.9 * W * (1 + (0.16 * np.abs(np.sin(t * np.pi * zab)) if zab else 0)); cx, cy = t * L, wyg * L * np.sin(np.pi * t * 0.9)
    c, s = np.cos(ang), np.sin(ang); tr = lambda x, y: np.stack([p[0] + x * c - y * s, p[1] + x * s + y * c], 1)
    o.poly(np.r_[tr(cx, cy + w), tr(cx, cy)[::-1]], ton(col, 0.84)); o.poly(np.r_[tr(cx, cy - w), tr(cx, cy)[::-1]], ton(col, 1.06))
    if zyl:
        o.line(tr(cx, cy)[1:-3], W * 0.07, ton(col, 1.45), 120, r1=W * 0.02)
        for k in (0.28, 0.45, 0.62, 0.77):
            i = int(k * 33)
            for q in (-1, 1): o.line(bez(tr(cx[i:i + 1], cy[i:i + 1])[0], tr(cx[i:i + 1] + L * 0.10, cy[i:i + 1] + q * w[i] * 0.75)[0], n=6), W * 0.035, ton(col, 1.3), 140, r1=W * 0.012)


def rose(o, p, r, col, seed=0, ang=0.0):
    """róża: trzy kręgi płatków z cieniem u nasady i jasnym brzegiem"""
    g = np.random.default_rng(seed); ciem, jas = ton(col, 0.62), mix(col, (255, 246, 238), 0.45)
    for k, (R, n, w) in enumerate(((1.0, 6, 0.56), (0.66, 5, 0.46), (0.36, 3, 0.34))):
        for i in range(n):
            a = ang + i * TAU / n + k * 0.7 + g.uniform(-0.1, 0.1); q = pol(p, a, r * R * 0.52)
            o.disc(q, r * w * 0.98, ton(col, 0.72 - 0.07 * k), 190, ry=r * w * 0.86, ang=a); o.disc(pol(q, a, r * 0.03), r * w * 0.90, jas, 220, ry=r * w * 0.76, ang=a); o.disc(pol(q, a + np.pi, r * 0.055), r * w * 0.80, mix(col, jas, 0.16 + 0.1 * k), 215, ry=r * w * 0.68, ang=a)
            o.disc(pol(q, a + np.pi, r * 0.17), r * w * 0.50, mix(col, ciem, 0.5), 180, ry=r * w * 0.46, ang=a)
    o.disc(p, r * 0.17, ciem, 160); o.line(bez(pol(p, ang, r * 0.12), pol(p, ang + 1.2, r * 0.2), pol(p, ang + 2.6, r * 0.10), n=10), r * 0.03, jas, 200)


def daisy(o, p, r, col, sr, n=8, ang=0.0):
    for i in range(n): a = ang + i * TAU / n; o.disc(pol(p, a, r * 0.58), r * 0.44, ton(col, 0.86), 200, ry=r * 0.24, ang=a); o.disc(pol(p, a, r * 0.62), r * 0.36, col, 220, ry=r * 0.17, ang=a)
    o.disc(p, r * 0.27, ton(sr, 0.7), 230); o.disc(p, r * 0.20, sr, 240)


def palm(o, p, ang, r, col, n=9, roz=2.2):
    """palmeta: wachlarz listków"""
    for i in range(n):
        t = i / (n - 1) * 2 - 1; a = ang + t * roz * 0.5 * (1.15 if abs(t) > 0.8 else 1); L = r * (1 - 0.42 * abs(t) ** 1.6); leaf(o, pol(p, a, r * 0.12), a, L, r * 0.085, col, False, 0.10 * np.sign(t) * abs(t))
        o.disc(pol(p, a, L * 1.10), r * 0.036, ton(col, 1.12))
    o.disc(p, r * 0.15, ton(col, 0.8)); o.disc(p, r * 0.09, ton(col, 1.2))


def scroll(o, p, ang, L, r, col, k=1, listki=5):
    """wić zakończona ślimakiem"""
    a = np.linspace(0, 1, 60); ph = ang + k * (a ** 1.7) * 5.2; st = L / 60 * (1.55 - 1.2 * a); q = np.c_[p[0] + np.cumsum(np.cos(ph) * st), p[1] + np.cumsum(np.sin(ph) * st)]
    for i in np.linspace(6, 40, listki).astype(int): leaf(o, q[i], ph[i] - k * 0.75, L * 0.26 * (1 - i / 80), L * 0.055, col, False, -0.15 * k)
    o.line(q, r, col, 190, r1=r * 0.45); o.disc(q[-1], r * 1.5, ton(col, 1.1)); return q


# ---------------------------------------------------------------- tapety
ZIEL, ZIEL2, ROZ, KREM, ZLOTO, NIEB = hx('6f8458'), hx('8c9a62'), hx('c76f72'), hx('efe3c8'), hx('c9a253'), hx('6d8aa6')


def t_roze():
    """kratka z listków i bukiety róż"""
    o = Pl()
    for i in range(2):
        for d in (-1, 1):
            P = bez((i * 0.5, 0), (i * 0.5 + d * 0.13, 0.17), (i * 0.5 + d * 0.12, 0.33), (i * 0.5 + d * 0.25, 0.5), n=60); P = np.r_[P, (P * [-1, 1] + [2 * (i * 0.5 + d * 0.25), 0.5])[1:]] if False else np.r_[P, np.stack([2 * P[-1, 0] - P[::-1, 0], 1 - P[::-1, 1]], 1)[1:]]
            o.line(P, 0.0032, mix(ZIEL2, KREM, 0.25), 90)
            for k in range(6, len(P) - 6, 7): t = P[k + 1] - P[k - 1]; a = np.arctan2(t[1], t[0]); leaf(o, P[k], a + (0.8 if k % 2 else -0.8), 0.030, 0.0085, ton(ZIEL2, 1.05), False)
    for (x, y, s) in ((0.25, 0.25, 1), (0.75, 0.75, 1), (0.75, 0.25, 0.62), (0.25, 0.75, 0.62)):
        g = np.random.default_rng(int(x * 100 + y * 10))
        for i in range(9): a = i * TAU / 9 + 0.2; leaf(o, pol((x, y), a, 0.035 * s), a, 0.092 * s * g.uniform(0.85, 1.15), 0.024 * s, ZIEL if i % 2 else ZIEL2, True, 0.12, 5)
        if s == 1:
            for a, r, c in ((0.6, 0.052, ROZ), (2.7, 0.047, mix(ROZ, KREM, 0.45)), (4.6, 0.044, mix(ROZ, KREM, 0.2))): rose(o, pol((x, y), a, 0.042), r, c, int(a * 10), a)
            for a in (1.6, 3.7, 5.7): daisy(o, pol((x, y), a, 0.078), 0.018, KREM, ZLOTO, 6, a)
        else: rose(o, (x, y), 0.040, mix(ROZ, KREM, 0.3), 7, 1.0)
    return o


def t_gazki():
    """drobne gałązki na groszkach (kuchnie, pokoje dzieci)"""
    o = Pl()
    for i in range(4):
        for j in range(4):
            x, y = (i + 0.5 * (j % 2)) / 4 + 0.06, j / 4 + 0.10; f = 1 if (i + j) % 2 else -1; b = (x - f * 0.035, y + 0.062); P = bez(b, (x - f * 0.005, y + 0.02), (x + f * 0.012, y - 0.03), n=20); o.line(P, 0.0026, ZIEL, 110)
            for k, q in ((5, 1), (9, -1), (13, 1)): leaf(o, P[k], np.arctan2(-1, 0.4 * f) + q * 0.95, 0.040, 0.0105, ZIEL2 if k == 9 else ZIEL, False)
            c = (ROZ, NIEB, mix(ROZ, KREM, 0.4), ZLOTO)[(i + 2 * j) % 4]; daisy(o, P[-1], 0.027, mix(c, KREM, 0.25), ZLOTO, 7, i); daisy(o, P[14] + [f * 0.028, 0.002], 0.015, c, KREM, 5, j)
            for q in ((0.115, 0.03), (0.105, -0.075), (0.14, -0.022)): o.disc((x + q[0], y + q[1]), 0.0042, mix(KREM, ZIEL2, 0.4), 120)
    return o


def t_adamaszek():
    """adamaszek: ostrołukowa siatka i palmety, półraport przesunięty"""
    o = Pl(); C, D = (216, 208, 194), (188, 178, 160); o.mir = 1
    for y0, x0 in ((-0.25, 0.5), (0.25, 1.0)):
        P = bez((x0, y0 + 0.02), (x0 + 0.02, y0 + 0.17), (x0 + 0.50, y0 + 0.20), (x0 + 0.475, y0 + 0.50), n=80); P = np.r_[P, bez((x0 + 0.475, y0 + 0.50), (x0 + 0.45, y0 + 0.80), (x0 + 0.02, y0 + 0.80), (x0, y0 + 0.98), n=80)[1:]]
        for k in range(10, 150, 8): t = P[k + 1] - P[k - 1]; a = np.arctan2(t[1], t[0]); leaf(o, P[k], a + 0.95, 0.075, 0.017, D, False, 0.14); leaf(o, P[k], a - 0.95, 0.060, 0.015, C, False, -0.14)
        o.line(P, 0.0125, C, 200); o.line(P, 0.0030, (150, 140, 124), 60); c = (x0, y0 + 0.50)
        palm(o, (c[0], c[1] + 0.10), -np.pi / 2, 0.30, C, 13, 2.9); palm(o, (c[0], c[1] + 0.13), np.pi / 2, 0.155, D, 9, 2.4); palm(o, (c[0], c[1] - 0.02), -np.pi / 2, 0.12, D, 7, 2.2)
        for a, L in ((-0.15, 0.30), (0.65, 0.26)): scroll(o, (c[0] + 0.02, c[1] + 0.13), a, L, 0.0085, C, -1 if a < 0 else 1, 6)
        palm(o, (c[0], y0 + 0.985), -np.pi / 2, 0.095, C, 7, 2.6)
        for k in (52, 106): palm(o, P[k] + [-0.055, 0], np.pi, 0.075, D, 5, 1.8)
    o.mir = 0; return o


def t_wachlarze():
    """art déco: łuski z promieniami"""
    o = Pl(); G, G2 = hx('d8b566'), hx('a98a4a'); n = 4; r = 1 / n * 0.5
    for j in range(n * 2, -3, -1):
        for i in range(-1, n + 1):
            c = ((i + 0.5 * (j % 2)) / n + 0.125 * 0, (j + 1) / (n * 2)); a = np.linspace(np.pi, TAU, 50); arc = lambda q: np.stack([c[0] + np.cos(a) * q, c[1] + np.sin(a) * q], 1)
            o.wrap = False; o.poly(np.r_[arc(r), [[c[0], c[1]]]], (188, 188, 188), 40, 0)
            for q, w in ((r * 0.975, 0.0036), (r * 0.80, 0.0018), (r * 0.74, 0.0018), (r * 0.34, 0.0024)): o.line(arc(q), w, G, 200)
            for k in range(11):
                t = np.pi + (k + 0.5) / 11 * np.pi; o.line(np.array([pol(c, t, r * 0.36), pol(c, t, r * 0.72)]), 0.0012, G2, 160, r1=0.0034); o.disc(pol(c, t, r * 0.875), 0.0042, G, 200)
            o.poly(np.r_[arc(r * 0.24), [[c[0], c[1]]]], mix(G, KREM, 0.3), 190)
    return o


def t_pasy():
    """pasy z girlandą"""
    o = Pl(); J = (206, 200, 186)
    for i in range(3):
        x = (i + 0.5) / 3; o.poly([(x - 0.085, -0.1), (x + 0.085, -0.1), (x + 0.085, 1.1), (x - 0.085, 1.1)], J, 70)
        for d in (-1, 1): o.poly([(x + d * 0.100 - 0.0035, -0.1), (x + d * 0.100 + 0.0035, -0.1), (x + d * 0.100 + 0.0035, 1.1), (x + d * 0.100 - 0.0035, 1.1)], ZLOTO, 110); o.poly([(x + d * 0.112 - 0.0014, -0.1), (x + d * 0.112 + 0.0014, -0.1), (x + d * 0.112 + 0.0014, 1.1), (x + d * 0.112 - 0.0014, 1.1)], ton(ZLOTO, 0.8), 110)
        t = np.linspace(-0.05, 1.05, 240); P = np.stack([x + 0.030 * np.sin(t * TAU * 2 + i * 1.1), t], 1); o.line(P, 0.0028, ZIEL, 110)
        for k in range(4, 236, 9): d = 1 if k // 9 % 2 else -1; a = np.arctan2(*(P[k + 1] - P[k - 1])[::-1]); leaf(o, P[k], a + d * 0.9, 0.050, 0.0135, ZIEL if d > 0 else ZIEL2, True, 0.1 * d)
        for q in range(4): yy = (q + 0.5 + i / 3) / 4 % 1; xx = x + 0.030 * np.sin(yy * TAU * 2 + i * 1.1); (rose(o, (xx, yy), 0.030, mix(ROZ, KREM, 0.12 + 0.3 * (q % 2)), q, q) if q % 2 == 0 else daisy(o, (xx, yy), 0.024, KREM, ZLOTO, 7, q))
    return o


def t_wierzba():
    """gęste gałęzie wąskich liści"""
    o = Pl(); g = np.random.default_rng(4)
    for w in range(2):
        for i in range(6):
            x = (i + 0.5 * w) / 6; f = 1 if (i + w) % 2 else -1; am = 0.055 + 0.02 * w; t = np.linspace(-0.12, 1.12, 150); P = np.stack([x + f * am * np.sin(t * TAU + w * 2.0 + i), t], 1); kol = [ton(ZIEL, 0.70), ton(ZIEL2, 0.98)][w]; o.line(P, 0.0032, ton(kol, 0.72), 90)
            for k in range(3, 148, 5):
                d = 1 if k // 5 % 2 else -1; a = np.arctan2(*(P[k] - P[k - 2])[::-1]) + np.pi; h = np.sin(P[k, 1] * TAU * 3 + i) * 0.12; leaf(o, P[k], a + d * (0.55 + h), 0.092, 0.0115, mix(kol, ZLOTO, 0.16 * ((k // 5) % 3 == 0)), True, -0.14 * d)
    for i in range(5):
        for j in range(3): daisy(o, ((i + 0.4 * j) / 5 + 0.05, (j + 0.31 * (i % 3)) / 3 + 0.05), 0.017, mix(ROZ, KREM, 0.55), ZLOTO, 5, i + j)
    return o


def t_deco():
    """art déco: pionowe schodki i słońca"""
    o = Pl(); G, B, J = hx('cda65a'), hx('3c4650'), hx('ddd2ba'); n = 3
    for i in range(n):
        for j in range(2):
            x, y = (i + 0.5) / n, (j + 0.5 * (i % 2 if n % 2 == 0 else 0)) / 2 + 0.25; w = 0.5 / n
            for k, (a, b, c) in enumerate(((0.94, 0.245, None), (0.90, 0.238, G), (0.86, 0.231, None), (0.66, 0.231, J), (0.62, 0.225, None), (0.40, 0.231, G), (0.35, 0.225, B), (0.14, 0.231, G), (0.10, 0.225, J))):
                yo = 0.02 * (k // 2); P = [(x - w * a, y - b + yo * 2), (x - w * a + 0.012, y - b + yo * 1.2), (x + w * a - 0.012, y - b + yo * 1.2), (x + w * a, y - b + yo * 2), (x + w * a, y + b - yo * 0.4), (x - w * a, y + b - yo * 0.4)]
                o.poly(P, c or (188, 188, 188), 160 if c else 40, 255 if c else 0)
            c = (x, y + 0.155); a = np.linspace(np.pi, TAU, 40)
            for k in range(9): t = np.pi + (k + 0.5) / 9 * np.pi; o.poly([pol(c, t - 0.10, w * 0.30), pol(c, t - 0.055, w * 0.78), pol(c, t + 0.055, w * 0.78), pol(c, t + 0.10, w * 0.30)], G if k % 2 else J, 200)
            o.poly(np.stack([c[0] + np.cos(a) * w * 0.26, c[1] + np.sin(a) * w * 0.26], 1), hx('b4583c'), 220); o.poly([(x - w * 0.84, c[1]), (x + w * 0.84, c[1]), (x + w * 0.84, c[1] + 0.010), (x - w * 0.84, c[1] + 0.010)], G, 200)
    return o


def t_medal():
    """mała siateczka z medalionami (hole, korytarze, hotele)"""
    o = Pl(); C, D = (214, 204, 186), (170, 158, 136)
    for j in range(8):
        for i in range(4):
            c = ((i + 0.5 * (j % 2)) / 4, j / 8)
            for k in range(4): a = k * np.pi / 2; q = pol(c, a, 0.040); leaf(o, pol(c, a, 0.012), a, 0.050, 0.013, C, False); o.disc(q + (pol((0, 0), a, 0.024)), 0.0045, ZLOTO); leaf(o, pol(c, a + np.pi / 4, 0.010), a + np.pi / 4, 0.032, 0.008, D, False)
            for k in range(2): s = 1 if k else -1; o.line(bez((c[0] + 0.070, c[1]), (c[0] + 0.10, c[1] + s * 0.02), (c[0] + 0.125 - 0.018, c[1] + s * 0.125 - s * 0.05), n=14), 0.0022, D, 140); o.line(bez((c[0] - 0.070, c[1]), (c[0] - 0.10, c[1] + s * 0.02), (c[0] - 0.125 + 0.018, c[1] + s * 0.125 - s * 0.05), n=14), 0.0022, D, 140)
            daisy(o, c, 0.016, mix(ROZ, C, 0.2), ZLOTO, 6)
    return o


# ---------------------------------------------------------------- linoleum
def lino(kind):
    o = Pl(); n = 4 if kind == 0 else 6
    if kind == 0:  # szachownica 23 cm z wąską listwą
        for i in range(n):
            for j in range(n):
                if (i + j) % 2: o.poly([(i / n, j / n), ((i + 1) / n, j / n), ((i + 1) / n, (j + 1) / n), (i / n, (j + 1) / n)], (206, 206, 206), 128)
        for i in range(n):
            for j in range(n): c = (i / n, j / n); o.poly([pol(c, k * np.pi / 2, 0.030) for k in range(4)], (74, 66, 58), 128)
    elif kind == 1:  # ośmiokąty z kwadracikami
        for i in range(n):
            for j in range(n):
                c = ((i + 0.5) / n, (j + 0.5) / n); o.poly([pol(c, np.pi / 8 + k * np.pi / 4, 0.0885) for k in range(8)], (206, 206, 206), 140); o.poly([pol(c, np.pi / 8 + k * np.pi / 4, 0.060) for k in range(8)], (180, 180, 180), 140)
                o.poly([pol((i / n, j / n), k * np.pi / 2, 0.036) for k in range(4)], (92, 80, 68), 140, 255)
    return o


# ---------------------------------------------------------------- dywany (cały dywan na warstwie; x: krótszy bok)
def dywan(k):
    PAL = {'granat': hx('27304a'), 'kosc': hx('e2d6ba'), 'roz': hx('b86a5e'), 'ziel': hx('5d6f52'), 'zloto': hx('c09a55'), 'blek': hx('7f97a8'), 'braz': hx('4a2f22'), 'czer': hx('7a2620')}; A = 1.5  # długość / szerokość
    class D(Pl):
        def _rep(s, P):  # rysowane w jednostkach szerokości: x 0..1, y 0..A; odbicie w obu osiach
            P = np.asarray(P, float); W = [P]
            if s.mir & 1: W += [np.stack([1 - q[:, 0], q[:, 1]], 1) for q in W]
            if s.mir & 2: W += [np.stack([q[:, 0], A - q[:, 1]], 1) for q in W]
            return [q / [1, A] for q in W]
    o = D(wrap=False); R = lambda x0, y0, x1, y1, c, w=255: o.poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], c, 128, w); P = PAL
    def rama(m, c, w=255): o.mir = 0; R(m, m, 1 - m, A - m, c, w); o.mir = 3
    def szlak(m, sz, tlo, mot, n1, n2):
        rama(m, tlo)
        for i in range(n1 // 2 + 1): mot((m + sz / 2 + (1 - 2 * m - sz) * i / n1, m + sz / 2), i)
        for j in range(1, n2 // 2 + 1): mot((m + sz / 2, m + sz / 2 + (A - 2 * m - sz) * j / n2), j)
    def drobne(m, c1, c2, n=60):
        rama(m, c1)
        for i in range(n // 2 + 1): o.disc((m + 0.009 + (1 - 2 * m - 0.018) * i / n, m + 0.009), 0.0045, c2)
        for j in range(int(n * A) // 2 + 1): o.disc((m + 0.009, m + 0.009 + (A - 2 * m - 0.018) * j / int(n * A)), 0.0045, c2)
    if k == 0:  # medalion geometryczny
        def mot(p, i): c = (P['roz'], P['blek'], P['zloto'])[i % 3]; o.poly([pol(p, q * TAU / 8, 0.036 if q % 2 == 0 else 0.024) for q in range(8)], P['kosc']); o.poly([pol(p, q * TAU / 8, 0.028 if q % 2 == 0 else 0.018) for q in range(8)], c); o.disc(p, 0.008, P['granat'])
        rama(0, P['granat']); drobne(0.018, P['kosc'], P['czer']); szlak(0.040, 0.10, P['granat'], mot, 10, 16); drobne(0.140, P['zloto'], P['granat']); rama(0.160, P['kosc'], 255); rama(0.166, (188,) * 3, 0)
        q = [(0.166, 0.166), (0.40, 0.166), (0.40, 0.20), (0.35, 0.20), (0.35, 0.25), (0.29, 0.25), (0.29, 0.31), (0.23, 0.31), (0.23, 0.38), (0.19, 0.38), (0.19, 0.46), (0.166, 0.46)]; o.poly(q, P['kosc']); o.poly([(x - 0.008 if x > 0.17 else x, y - 0.010 if y > 0.17 else y) for x, y in q], P['blek'])
        c = (0.5, A / 2)
        for r, col in ((0.33, 'kosc'), (0.318, 'granat'), (0.225, 'kosc'), (0.215, 'roz'), (0.13, 'kosc'), (0.122, 'blek'), (0.06, 'zloto'), (0.03, 'granat')):
            g = []; n = 4
            for s in range(n + 1): g += [(c[0] - r * (1 - s / n) * 0.92 - r * 0.04, c[1] - r * 1.15 * (s / n)), (c[0] - r * (1 - s / n) * 0.92 - r * 0.04, c[1] - r * 1.15 * min(1, (s + 0.75) / n))]
            o.poly(g + [(c[0], c[1] - r * 1.15), c], P[col])
        for i in range(5):
            for j in range(9):
                p = (0.20 + i * 0.064, 0.20 + j * 0.066)
                if (abs(p[0] - 0.5) / 0.34 + abs(p[1] - A / 2) / 0.42 > 1.1) and p[0] / 0.40 + p[1] / 0.50 > 1.25 and (i + j) % 2: daisy(o, p, 0.017, (P['kosc'], P['blek'], P['zloto'])[(i + j // 2) % 3], P['granat'], 4, np.pi / 4)
        for i in range(8): a = np.pi + i * 0.2; p = (c[0] - 0.27 * np.cos(i * 0.2) * 0.86, c[1] - 0.27 * np.sin(i * 0.2)); daisy(o, p, 0.015, P['zloto'] if i % 2 else P['kosc'], P['roz'], 5, i)
    elif k == 1:  # różane bukiety, granatowy szlak
        def mot(p, i): (rose(o, p, 0.030, P['roz'], i, i) if i % 2 == 0 else daisy(o, p, 0.026, P['kosc'], P['zloto'], 8)); [leaf(o, pol(p, a, 0.026), a, 0.036, 0.010, P['ziel'], False) for a in (0.7, 2.4, 3.9, 5.5)]
        rama(0, P['granat']); drobne(0.014, P['roz'], P['kosc']); szlak(0.034, 0.112, P['granat'], mot, 9, 14); drobne(0.146, P['roz'], P['kosc']); rama(0.166, P['granat'], 255); rama(0.172, (188,) * 3, 0)
        def buk(p, s, a0, n):
            for i in range(n): a = a0 + i * TAU / n; q = bez(p, pol(p, a + 0.4, 0.07 * s), pol(p, a, 0.13 * s), n=14); o.line(q, 0.0035 * s, P['ziel'], 140); leaf(o, q[7], a + 0.9, 0.055 * s, 0.013 * s, ton(P['ziel'], 1.1), False, 0.1); leaf(o, q[9], a - 0.8, 0.05 * s, 0.013 * s, P['ziel'], False, -0.1); (rose(o, q[-1], 0.034 * s, (P['roz'], P['blek'], P['kosc'])[i % 3], i, a) if i % 2 == 0 else daisy(o, q[-1], 0.028 * s, P['kosc'], P['zloto'], 7, a))
            rose(o, p, 0.048 * s, mix(P['roz'], P['kosc'], 0.3), 3, a0)
        buk((0.5, A / 2), 1.25, 0.3, 8); buk((0.29, 0.33), 0.85, 0.5, 6); buk((0.5, 0.34), 0.6, 0.2, 5); buk((0.25, A / 2), 0.62, 0.1, 5)
    elif k == 2:  # rzędy ośmiokątnych róż pustynnych
        def mot(p, i): o.poly([pol(p, np.pi / 8 + q * np.pi / 4, 0.026) for q in range(8)], P['kosc']); o.poly([pol(p, np.pi / 8 + q * np.pi / 4, 0.019) for q in range(8)], P['czer']); o.disc(p, 0.008, P['granat'])
        rama(0, P['braz']); drobne(0.016, P['kosc'], P['braz']); szlak(0.036, 0.066, P['czer'], mot, 16, 25); drobne(0.102, P['kosc'], P['braz']); rama(0.122, P['braz'], 255); rama(0.128, (188,) * 3, 0); o.mir = 0
        for j in range(8):
            for i in range(4):
                p = (0.128 + 0.744 * (i + 0.5) / 4, 0.128 + (A - 0.256) * (j + 0.5) / 8)
                for r, c in ((0.074, P['granat']), (0.069, P['kosc']), (0.055, P['czer'])): o.poly([(p[0] + r * 1.12 * np.cos(np.pi / 8 + q * np.pi / 4), p[1] + r * 0.88 * np.sin(np.pi / 8 + q * np.pi / 4)) for q in range(8)], c)
                for q in range(4): a = q * np.pi / 2; o.poly([p, (p[0] + 0.055 * np.cos(a - 0.35), p[1] + 0.044 * np.sin(a - 0.35)), (p[0] + 0.055 * np.cos(a + 0.35), p[1] + 0.044 * np.sin(a + 0.35))], P['granat'] if q % 2 else P['zloto'])
                o.poly([(p[0] + 0.022 * np.cos(q * np.pi / 4), p[1] + 0.018 * np.sin(q * np.pi / 4)) for q in range(8)], P['kosc']); o.disc(p, 0.009, P['czer'])
                if i < 3 and j < 7: q = (p[0] + 0.093, p[1] + 0.078); o.poly([pol(q, t * np.pi / 2, 0.026) for t in range(4)], P['granat']); o.poly([pol(q, t * np.pi / 2, 0.018) for t in range(4)], P['kosc']); o.poly([pol(q, t * np.pi / 2, 0.009) for t in range(4)], P['czer'])
    elif k == 3:  # chiński déco: gładkie tło, gałęzie w rogach
        o.mir = 0; R(0, 0, 1, A, P['granat']); R(0.055, 0.055, 0.945, A - 0.055, P['zloto']); R(0.062, 0.062, 0.938, A - 0.062, (188,) * 3, 0)
        def galaz(p, a0, s, f):
            q = bez(p, pol(p, a0 - 0.3 * f, 0.20 * s), pol(p, a0 + 0.25 * f, 0.40 * s), pol(p, a0 + 0.1 * f, 0.62 * s), n=50); o.line(q, 0.008 * s, P['braz'], 160, r1=0.002)
            for i, d in ((10, 1), (18, -1), (27, 1), (35, -1), (42, 1)):
                b = bez(q[i], pol(q[i], a0 + d * 0.9, 0.08 * s), pol(q[i], a0 + d * 0.6, 0.15 * s), n=14); o.line(b, 0.004 * s, P['braz'], 150, r1=0.0015)
                for u in (5, 9, 12): leaf(o, b[u], a0 + d * (1.3 - 0.1 * u), 0.055 * s, 0.014 * s, P['ziel'], True, 0.1 * d)
                daisy(o, b[-1], 0.036 * s, mix(P['roz'], P['kosc'], 0.4 if i % 2 else 0.75), P['zloto'], 5, i); daisy(o, q[i] + [0.012, 0.008], 0.026 * s, P['kosc'], P['zloto'], 5, i + 1)
        galaz((0.0, A - 0.06), -1.05, 1.15, 1); galaz((1.0, 0.10), 2.15, 0.95, 1); galaz((0.93, A - 0.02), -1.9, 0.5, -1)
        for p, s in (((0.60, 0.42), 1), ((0.40, 1.02), 0.8)):
            for d in (-1, 1): leaf(o, p, -np.pi / 2 + d * 0.9, 0.045 * s, 0.017 * s, P['zloto'], True); leaf(o, p, np.pi / 2 - d * 1.0, 0.028 * s, 0.011 * s, P['blek'], False)
            o.line([p, (p[0], p[1] + 0.03 * s)], 0.003 * s, P['braz'])
    elif k == 4:  # chodnik ze szmatek: poprzeczne pasy
        g = np.random.default_rng(8); o.mir = 0; y = 0.0; K = ['czer', 'granat', 'kosc', 'ziel', 'zloto', 'blek', 'roz', 'braz', None]
        while y < A:
            h = g.uniform(0.010, 0.05); c = K[g.integers(len(K))]; R(0, y, 1, y + h + 0.001, P[c] if c else (188,) * 3, 255 if c else 0)
            for i in range(int(g.integers(0, 7))): x = g.uniform(0, 1); R(x, y, x + g.uniform(0.04, 0.2), y + h, ton(P[c] if c else (188,) * 3, g.uniform(0.8, 1.25)), 255 if c else 0)
            y += h
    elif k == 5:  # kwadraty déco
        o.mir = 0; R(0, 0, 1, A, P['braz']); R(0.03, 0.03, 0.97, A - 0.03, P['zloto']); R(0.04, 0.04, 0.96, A - 0.04, (188,) * 3, 0); g = np.random.default_rng(3)
        for x0, y0, x1, y1, c in ((0.10, 0.10, 0.55, 0.62, 'blek'), (0.30, 0.38, 0.90, 0.80, 'kosc'), (0.10, 0.88, 0.62, 1.40, 'roz'), (0.48, 0.70, 0.90, 1.22, 'granat')): R(x0, y0, x1, y1, P[c]); R(x0 + 0.02, y0 + 0.02, x1 - 0.02, y0 + 0.026, P['kosc'] if c != 'kosc' else P['braz'])
        for q in range(7): R(0.12 + q * 0.026, 0.66, 0.128 + q * 0.026, 1.36, P['zloto']); R(0.70, 0.16 + q * 0.026, 0.92, 0.167 + q * 0.026, P['braz'])
        for r, c in ((0.15, 'czer'), (0.11, 'zloto'), (0.105, 'czer'), (0.05, 'kosc')): o.disc((0.66, 0.60), r, P[c])
    return o


# ---------------------------------------------------------------- zapis
def half(a): return a.reshape(512, S // 512, 512, S // 512, -1).mean((1, 3))


def zapis(name, o, tlo=0.86, orn=0.80, k=3.0, faktura='papier', seed=1):
    """tlo, orn: chropowatość części; k: siła reliefu ornamentu"""
    c = np.asarray(o.c, float) / 255; w = np.asarray(o.w, float)[..., None] / 255; h = np.asarray(o.h, float) / 255
    c = half(c); w = np.clip(half(w), 0, 1); h = half(h)[..., 0]; n = np.random.default_rng(seed)
    if faktura == 'papier': c = c * (1 + 0.018 * noise(512, 0.7, seed)[..., None] + 0.022 * noise(512, 40, seed + 1)[..., None]); hh = h * k + 0.030 * noise(512, 1.0, seed + 2)
    elif faktura == 'lino': c = c * (1 + 0.032 * noise(512, 2.5, seed)[..., None] + 0.030 * noise(512, 9, seed + 1)[..., None] + 0.02 * noise(512, 0.6, seed + 5)[..., None]); hh = 0.02 * noise(512, 3, seed + 2) + h * 0
    else:  # wełna: rządki węzłów, pasma barwienia, starcie
        y = np.arange(512)[:, None]; band = noise(512, 1, seed + 3)[:, :1]; band = np.real(np.fft.ifft(np.fft.fft(band[:, 0]) * np.exp(-2 * (np.pi * 9 * np.fft.fftfreq(512)) ** 2))); band = band / band.std()
        c = c * (1 + 0.035 * band[:, None, None] + 0.075 * noise(512, 0.55, seed)[..., None] + 0.05 * noise(512, 28, seed + 1)[..., None] + 0.03 * np.sin(y * np.pi * 0.98)[..., None]); hh = 0.16 * noise(512, 0.6, seed + 2) + 0.05 * np.sin(y * np.pi * 0.98)
    if faktura != 'welna': gx, gy = np.roll(hh, 1, 1) - np.roll(hh, -1, 1), np.roll(hh, -1, 0) - np.roll(hh, 1, 0)
    else: gx, gy = np.gradient(-hh, axis=1), np.gradient(hh, axis=0)
    ro = tlo * (1 - w[..., 0]) + orn * w[..., 0]; gl = 1 - ro; al = (1 - w[..., 0]) * (0.65 + 0.35 * gl) + w[..., 0] * 0.35 * (1 - gl)  # MK_DYE: tło = część A
    N = np.stack([np.clip(gx, -0.8, 0.8) * 0.5 + 0.5, np.clip(gy, -0.8, 0.8) * 0.5 + 0.5, 1 - al], -1)
    Image.fromarray((np.clip(c, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/{name}_c.jpg', quality=88, subsampling=0); Image.fromarray((np.clip(N, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/{name}_n.jpg', quality=86, subsampling=0)
    return c, w


def firanka():
    """siatka z haftem: alfa = nitki"""
    o = Pl(wrap=True); g = 64
    for i in range(g): o.dw.line([(i * S / g, 0), (i * S / g, S)], fill=150, width=9); o.dw.line([(0, i * S / g), (S, i * S / g)], fill=150, width=9)
    for x, y, s in ((0.25, 0.22, 1), (0.75, 0.72, 1)):
        for i in range(8): leaf(o, pol((x, y), i * TAU / 8, 0.05), i * TAU / 8, 0.12, 0.030, (255,) * 3, False, 0.12)
        rose(o, (x, y), 0.075, (255,) * 3, 1); [daisy(o, pol((x, y), a, 0.19), 0.032, (255,) * 3, (255,) * 3, 6, a) for a in (0.4, 1.9, 3.5, 5.0)]
    for x in (0.0, 0.5): t = np.linspace(-0.1, 1.1, 200); P = np.stack([x + 0.03 * np.sin(t * TAU * 2), t], 1); o.line(P, 0.008, (255,) * 3); [leaf(o, P[k], 1.57 + (0.8 if k // 8 % 2 else -0.8), 0.06, 0.016, (255,) * 3, False) for k in range(2, 198, 8)]
    a = half(np.asarray(o.w, float)[..., None] / 255)[..., 0]; c = 0.93 - 0.06 * np.clip(noise(512, 1, 3), -1, 1)[..., None] * np.ones(3)
    Image.fromarray((np.clip(c, 0, 1) * [250, 244, 230]).astype(np.uint8)).save(f'{SC}/firanka_c.jpg', quality=80); N = np.stack([np.full_like(a, 0.5), np.full_like(a, 0.5), 1 - np.clip(a, 0, 1)], -1); Image.fromarray((N * 255 + 0.5).astype(np.uint8)).save(f'{SC}/firanka_n.jpg', quality=88, subsampling=0)
    return c, np.clip(a, 0, 1)[..., None]


def tynk_zly():
    """odłażąca farba ze skanu: farba = część A (barwi ją gra), goły tynk i pęknięcia zostają sobą"""
    c = np.asarray(Image.open(f'{HERE}/zrodla/peeling_painted_wall_c.jpg').convert('RGB'), float) / 255; n = np.asarray(Image.open(f'{HERE}/zrodla/peeling_painted_wall_n.jpg').convert('RGB'), float) / 255; sat = c[..., 0] - c[..., 2]; m = 1 - np.clip((blur(sat, 0.8) - 0.045) / 0.05, 0, 1); lum = c.mean(-1); pf = np.median(lum[m < 0.1])
    c = np.where(m[..., None] < 0.5, (lum / pf * 0.737)[..., None], c * 1.12); ro = 0.55 + 0.35 * n[..., 2]; gl = 1 - ro; al = (1 - m) * (0.65 + 0.35 * gl) + m * 0.35 * (1 - gl); n[..., 2] = 1 - al
    # większość rys zaszpachlowana: zostają cienkie włoski, a wyraźnie pęka tylko w kilku miejscach, więc ściana jest zniszczona, a nie cała w siatce
    sila = np.clip(noise(512, 55, 77) * 0.5 - 0.15, 0.10, 0.62)[..., None]; rysa = np.clip((0.700 - c) / 0.05, 0, 1) * (m[..., None] < 0.5); c = c + (0.722 - c) * rysa * (1 - sila); k = (rysa.max(-1) * (1 - sila[..., 0]))[..., None]; n[..., :2] = 0.5 + (n[..., :2] - 0.5) * (1 - 0.75 * np.clip(blur(k[..., 0], 1.2), 0, 1)[..., None])
    Image.fromarray((np.clip(c, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/tynk_zly_c.jpg', quality=88, subsampling=0); Image.fromarray((np.clip(n, 0, 1) * 255 + 0.5).astype(np.uint8)).save(f'{SC}/tynk_zly_n.jpg', quality=86, subsampling=0)
    return c, m[..., None]


SPIS = {'tynk_zly': (None, {}), 'tap_roze': (t_roze, {}), 'tap_gazki': (t_gazki, {}), 'tap_adam': (t_adamaszek, dict(tlo=0.90, orn=0.62, k=1.6)), 'tap_wachl': (t_wachlarze, dict(tlo=0.80, orn=0.45, k=1.6)), 'tap_pasy': (t_pasy, {}), 'tap_wierz': (t_wierzba, {}),
        'tap_deco': (t_deco, dict(tlo=0.78, orn=0.55, k=1.2)), 'tap_medal': (t_medal, dict(tlo=0.84, orn=0.6)), 'lino_0': (lambda: lino(0), dict(tlo=0.42, orn=0.42, faktura='lino')), 'lino_1': (lambda: lino(1), dict(tlo=0.42, orn=0.42, faktura='lino', seed=9)),
        **{f'dywan_{i}': ((lambda i=i: dywan(i)), dict(tlo=0.97, orn=0.97, faktura='welna', seed=20 + i)) for i in range(6)}, 'firanka': (None, {})}


def robota(n):
    f, k = SPIS[n]; return n, *(firanka() if n == 'firanka' else tynk_zly() if n == 'tynk_zly' else zapis(n, f(), **k))


def main():
    from concurrent.futures import ProcessPoolExecutor
    pod = next((a for a in sys.argv[1:] if a.endswith('.jpg')), None); L = [a for a in sys.argv[1:] if a in SPIS] or list(SPIS)
    with ProcessPoolExecutor(4) as p: R = list(p.map(robota, L))
    if pod:
        T = ['a8b49a', 'd9c9a6', 'b9c4b0', '7a3a34', '2f4a48', 'd8cdb8', '39483c', 'c2b49a', 'a89a80', 'd9cba6', '7e9a86', '8a2f2a', '8c3a3c', '8a3626', '2c5a62', '8a8a80', '9a6a3e', '8090a0']; k = 6; W = 440; o = Image.new('RGB', (k * W, (len(R) + k - 1) // k * W))
        for i, (n, c, w) in enumerate(R):
            t = np.array(hx(T[list(SPIS).index(n)])) / 255; lin = lambda q: q ** 2.2; im = (2 * lin(c) * (lin(t) * (1 - w) + 0.5 * w)) ** (1 / 2.2) if n != 'firanka' else c * w + t * (1 - w)
            im = Image.fromarray((np.clip(im, 0, 1) * 255).astype(np.uint8)); im = im.resize((int(W / 1.5), W), 3) if 'dywan' in n else im.resize((W, W), 3); o.paste(im, (i % k * W, i // k * W))
        o.save(pod, quality=90)
    print(len(R), 'wzorów')


if __name__ == '__main__':
    main()
