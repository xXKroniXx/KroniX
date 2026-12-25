"""Samochody z lat 30.: karoserie z gładkich powierzchni (przekroje i obrysy), z cieniem zapieczonym w wierzchołkach.
python3 -I auta.py [podglad NAZWA...] -> ../../assets/props/auta.bin; nazwa + '_L' = wersja uproszczona na dal.
Barwę i materiał nadaje gra według numeru części (SLOT), więc jedna siatka służy wszystkim kolorom. Przód = +x, 1 jednostka = 1.9 m."""
import os
import struct
import sys
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', '..', 'assets', 'props', 'auta.bin')
LAK, BLO, CHR, SZY, GUM, CIE, WNE, REF, TYL, DRE, BIA, DAC, KLO, CZE, TAP, ZEG = range(16)
# lakier, błotniki, chrom, szyby, guma, cień (podwozie), wnętrze (skóra), reflektor, światło tylne, drewno, biel, dach, klosz taxi, czerwona lampa, sukno wnętrza, tarcze zegarów


class Car:
    def __init__(self, q):
        self.q, self.P, self.N, self.F, self.S, self.n = q, [], [], [], [], 0

    def add(self, P, N, F, slot):
        P, N, F = np.asarray(P, float).reshape(-1, 3), np.asarray(N, float).reshape(-1, 3), np.asarray(F)
        self.P.append(P); self.N.append(N); self.F.append(F + self.n); self.S.append(np.full(len(P), slot)); self.n += len(P)

    def surf(self, G, slot, flip=False, wrap=False, N=None):
        """płat z siatki punktów (n, m, 3) z gładkimi normalnymi"""
        G = np.asarray(G, float); n, m = G.shape[:2]
        if N is None:
            if wrap:
                E = np.concatenate([G[:, -2:-1], G, G[:, 1:2]], 1); dv = np.gradient(E, axis=1)[:, 1:-1]
            else:
                dv = np.gradient(G, axis=1)
            du = np.gradient(G, axis=0); N = np.cross(du, dv); l = np.linalg.norm(N, axis=2, keepdims=True); N = N / np.maximum(l, 1e-12)
            bad = l[..., 0] < 1e-10  # zbiegające się wiersze (bieguny): normalna od sąsiada
            for _ in range(3):
                if bad.any():
                    A = np.roll(N, 1, 0); B = np.roll(N, -1, 0); C = A + B; C /= np.maximum(np.linalg.norm(C, axis=2, keepdims=True), 1e-9); N = np.where(bad[..., None], C, N)
        i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij'); k = (i * m + j).ravel(); F = np.r_[np.c_[k, k + m, k + m + 1], np.c_[k, k + m + 1, k + 1]]
        if flip:
            N, F = -N, F[:, ::-1]
        a = G.reshape(-1, 3)[F]; ok = np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1) > 1e-9
        self.add(G, N, F[ok], slot)

    def both(self, G, slot):
        G = np.asarray(G, float); self.surf(G, slot); self.surf(G, slot, flip=True)

    def quad(self, a, b, c, d, slot):
        a, b, c, d = (np.array(v, float) for v in (a, b, c, d)); n = np.cross(b - a, d - a); n /= max(np.linalg.norm(n), 1e-12); self.add([a, b, c, d], [n] * 4, [[0, 1, 2], [0, 2, 3]], slot)

    def box(self, x0, y0, z0, x1, y1, z1, slot):
        p = lambda i, j, k: ((x0, x1)[i], (y0, y1)[j], (z0, z1)[k])
        for a, b, c, d in (((0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)), ((1, 0, 0), (0, 0, 0), (0, 1, 0), (1, 1, 0)), ((1, 0, 1), (1, 0, 0), (1, 1, 0), (1, 1, 1)), ((0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)), ((0, 1, 1), (1, 1, 1), (1, 1, 0), (0, 1, 0)), ((0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1))):
            self.quad(p(*a), p(*b), p(*c), p(*d), slot)

    def lathe(self, prof, slot, c=(0, 0, 0), ax='x', seg=20, a0=0.0, a1=2 * np.pi, out=0):
        """bryła obrotowa: profil [(położenie na osi, promień)...]"""
        seg = max(6, int(seg * (1 if self.q else 0.45))); pr = np.array(prof, float); a = np.linspace(a0, a1, seg + 1); u, r = pr[:, 0][:, None], pr[:, 1][:, None]; C, S = r * np.cos(a), r * np.sin(a); O = np.broadcast_to(u, C.shape)
        G = np.stack({'x': (O, C, S), 'y': (S, O, C), 'z': (C, S, O)}[ax], -1); w = a1 - a0 > 6.28; du, dv = np.gradient(G, axis=0), np.gradient(G, axis=1); self.surf(G + np.array(c, float), slot, flip=((np.cross(du, dv) * G).sum() if not out else np.cross(du, dv)[..., 'xyz'.index(ax)].sum() * out) < 0, wrap=w)  # ścianki zawsze na zewnątrz

    def tube(self, path, r, slot, seg=8):
        seg = seg if self.q else 4; p = np.array(path, float); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); up = np.array([0.0, 1, 0]) if abs(t[:, 1]).mean() < 0.8 else np.array([1.0, 0, 0])
        b = np.cross(t, up); b /= np.linalg.norm(b, axis=1, keepdims=True); n = np.cross(b, t); a = np.linspace(0, 2 * np.pi, seg + 1); r = np.broadcast_to(np.asarray(r, float), (len(p),))
        self.surf(p[:, None] + r[:, None, None] * (np.cos(a)[None, :, None] * b[:, None] + np.sin(a)[None, :, None] * n[:, None]), slot, wrap=True)

    def done(self):
        return np.concatenate(self.P), np.concatenate(self.N), np.concatenate(self.F), np.concatenate(self.S)


def spline(pts, n):
    """krzywa Catmulla-Roma przez punkty (dowolny wymiar)"""
    p = np.array(pts, float); p = np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]]); t = np.linspace(0, len(pts) - 1 - 1e-6, n); i = t.astype(int); f = (t - i)[:, None]; a, b, c, d = p[i], p[i + 1], p[i + 2], p[i + 3]
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3)


def mirror(c, fn):
    fn(1); fn(-1)


class Cab:
    """nadbudowa: obrys w planie (zaokrąglony prostokąt) wsuwany do środka na kolejnych wysokościach; okna = całe pola siatki"""
    def __init__(s, x0, x1, hw, ybot, belt, sh, top, wins, rr=0.13, rf=0.05, tuck=0.035, lean=0.6, cap=0.14, wind=0.26, rear=0.17):
        s.__dict__.update(locals()); s.hp = lambda y: np.interp(y, [ybot, ybot + (belt - ybot) * 0.65, belt, sh], [tuck, 0.004, 0.0, 0.026])

    def outline(s, d, U):
        """punkty obrysu (połowa +z: od środka przodu, przez bok, do środka tyłu) dla wsunięcia d"""
        hw = s.hw - d; x0, x1 = s.x0 + d * 0.9, s.x1 - d * s.lean; rf, rr = max(s.rf - d * 0.4, 0.004), max(s.rr - d * 0.5, 0.004); rf, rr = min(rf, hw), min(rr, hw); o = []
        for kind, v in U:
            if kind == 'f': o.append((x1, v * (hw - rf)))
            elif kind == 'cf': a = v * np.pi / 2; o.append((x1 - rf + rf * np.cos(a), hw - rf + rf * np.sin(a)))
            elif kind == 's': o.append((min(max(v, x0 + rr), x1 - rf), hw))
            elif kind == 'cr': a = v * np.pi / 2; o.append((x0 + rr - rr * np.sin(a), hw - rr + rr * np.cos(a)))
            else: o.append((x0, v * (hw - rr)))
        return np.array(o)

    def build(s, c, slot=LAK, roof=None, inner=True):
        q = c.q; nc = 5 if q else 2; hw = s.hw; wf, wr = s.wind / (hw - s.rf), s.rear / (hw - s.rr)
        U = [('f', 0), ('f', wf * 0.5), ('f', wf), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)]; xs = [s.x1 - s.rf]
        for a, b in s.wins: xs += [b, a]
        xs.append(s.x0 + s.rr); fine = []
        for a, b in zip(xs[:-1], xs[1:]): m = max(1, int(np.ceil(abs(a - b) / 0.16))) if q else 1; fine += list(np.linspace(a, b, m + 1)[:-1])
        fine.append(xs[-1]); U += [('s', v) for v in fine] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', wr)] + [('r', wr * 0.5), ('r', 0)]
        ys = list(np.linspace(s.ybot, s.belt, 6 if q else 3)) + [s.belt + 0.012, s.sh - 0.012, s.sh]; ds = [float(s.hp(y)) for y in ys]; T = np.linspace(0, 1, 9 if q else 4)[1:]
        for t in T: ds.append(0.026 + t ** 1.35 * (hw - 0.027)); ys.append(s.sh + (s.top - s.sh) * (1 - (1 - min(1, (ds[-1] - 0.026) / s.cap)) ** 2.4) ** 0.5 * 0.94 + (s.top - s.sh) * 0.06 * t)
        G = np.stack([np.c_[o[:, 0], np.full(len(o), y), o[:, 1]] for y, o in ((y, s.outline(d, U)) for y, d in zip(ys, ds))]); nv0 = 6 if q else 3; v0, v1 = nv0, nv0 + 1  # wiersze okna
        kinds = [k for k, _ in U]; sp = [(i, i + 1) for i in range(len(U) - 1)]; isw = np.zeros(len(sp), int)
        for i, (a, b) in enumerate(sp):
            if s.wind and kinds[a] == 'f' and U[b][1] <= wf + 1e-6 and kinds[b] == 'f': isw[i] = 1
            if s.rear and kinds[b] == 'r' and kinds[a] == 'r' and U[a][1] <= wr + 1e-6: isw[i] = 2
            if kinds[a] == 's' and kinds[b] == 's':
                m = (U[a][1] + U[b][1]) / 2
                for k, (l, r) in enumerate(s.wins):
                    if l < m < r: isw[i] = 3 + k
        for sd in (1, -1):
            H = G * [1, 1, sd]; du, dv = np.gradient(H, axis=0), np.gradient(H, axis=1); N = np.cross(du, dv) * sd; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12); N[-1] = [0, 1, 0]
            N[:, 0, 2] = 0; N[:, -1, 2] = 0; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)  # szew na osi symetrii
            if (N[2, len(U) // 2] * [0, 0, sd]).sum() < 0: N = -N
            n, m = H.shape[:2]; F = {slot: [], (roof if roof is not None else slot): []}
            for i in range(n - 1):
                for j in range(m - 1):
                    if i == v0 and isw[j]: continue
                    k = i * m + j; F[roof if roof is not None and i > v1 + (3 if q else 1) else slot] += [[k, k + m, k + m + 1], [k, k + m + 1, k + 1]]
            for sl, f in F.items():
                if not f: continue
                f = np.array(f); A = H.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); keep = np.linalg.norm(g, axis=1) > 1e-10; w = (g * N.reshape(-1, 3)[f].mean(1)).sum(1) < 0; f[w] = f[w][:, ::-1]; c.add(H, N, f[keep], sl)
            if inner:  # druga strona ścian: sukno od progu po podsufitkę, z otworami na okna
                I = H - N * 0.013; f = np.array([t for i in range(n - 1) for j in range(m - 1) if not (i == v0 and isw[j]) for t in ([i * m + j, i * m + j + m, i * m + j + m + 1], [i * m + j, i * m + j + m + 1, i * m + j + 1])]); A = I.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); keep = np.linalg.norm(g, axis=1) > 1e-10; w = (g * N.reshape(-1, 3)[f].mean(1)).sum(1) > 0; f[w] = f[w][:, ::-1]; c.add(I, -N, f[keep], TAP)
            for w in sorted(set(isw) - {0}):  # szyby cofnięte za ramkę
                js = np.flatnonzero(isw == w); a, b = js[0], js[-1] + 1; R = H[v0:v1 + 1, a:b + 1]; M = N[v0:v1 + 1, a:b + 1]; I = R - M * 0.011; f = []; k = b - a + 1
                for j in range(k - 1): f += [[j, j + k, j + k + 1], [j, j + k + 1, j + 1]]
                f = np.array(f); A = I.reshape(-1, 3)[f]; g = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); w2 = (g * M.reshape(-1, 3)[f].mean(1)).sum(1) < 0; f[w2] = f[w2][:, ::-1]; c.add(I, M, f, SZY)
                loop = [(0, j) for j in range(k)] + ([(1, k - 1)] if not (w == 2) else []); loop2 = [(1, j) for j in range(k - 1, -1, -1)] + ([(0, 0)] if not (w == 1) else [])
                for lp in (loop, loop2):
                    for p, r in zip(lp[:-1], lp[1:]):
                        a_, b_, c_, d_ = R[p], R[r], I[r], I[p]; ctr = I.reshape(-1, 3).mean(0); n_ = np.cross(b_ - a_, d_ - a_); c.quad(*((a_, b_, c_, d_) if (n_ * (ctr - a_)).sum() > 0 else (d_, c_, b_, a_)), CHR if w == 1 else CIE)
        return s

    def z(s, y): return s.hw - float(s.hp(y))

    def line(s, c, pts, w=0.0045, slot=CIE, off=0.0012):
        """cienka szczelina drzwi po boku nadwozia: łamana (x, y)"""
        for sd in (1, -1):
            for (xa, ya), (xb, yb) in zip(pts[:-1], pts[1:]):
                n = 5 if ya != yb else 2; t = np.linspace(0, 1, n); x, y = xa + (xb - xa) * t, ya + (yb - ya) * t; dx, dy = (w / 2, 0) if abs(yb - ya) > abs(xb - xa) else (0, w / 2)
                G = np.stack([np.stack([x + e * dx, y + e * dy, sd * (np.array([s.z(v) for v in y + e * dy]) + off)], -1) for e in (-1, 1)]); g = np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0]); c.surf(G, slot, flip=g[2] * sd < 0)

    def band(s, c, y0, y1, slot, off=0.005, d=0.0):
        """listwa dookoła nadwozia"""
        nc = 5 if c.q else 2; U = [('f', 0), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)] + [('s', s.x1 - s.rf), ('s', s.x0 + s.rr)] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', 0)]
        rows = [(y0, 0.0), (y0 + 0.002, -off), (y1 - 0.002, -off), (y1, 0.0)]; G = np.stack([np.c_[o[:, 0], np.full(len(o), y), o[:, 1]] for y, o in ((y, s.outline(float(s.hp(y)) + e, U)) for y, e in rows)])
        for sd in (1, -1): c.surf(G * [1, 1, sd], slot, flip=sd < 0)


def hood(c, xa, xb, ha, hb, ya, yb, y0=0.20, louvers=True):
    """maska od kabiny (xa) do chłodnicy (xb): półszerokości ha -> hb, wysokości ya -> yb"""
    n = 10 if c.q else 4; T = np.linspace(0, 1, n); S = np.linspace(0, 1, 9 if c.q else 4); rows = []
    for t in T:
        h = ha + (hb - ha) * t ** 0.9; yt = ya + (yb - ya) * t; r = 0.085; row = [(h * 0.97, y0)] + [(h, y0 + (yt - r - y0) * k) for k in (0.35, 1.0)]
        for a in S[1:]: th = a * np.pi / 2; row.append((h * np.cos(th) ** 0.75 if a < 1 else 0, yt - r + r * np.sin(th) ** 0.9))
        rows.append([(xa + (xb - xa) * t, y, z) for z, y in row])
    G = np.array(rows)
    for sd in (1, -1): c.surf(G * [1, 1, sd], LAK, flip=sd < 0)
    e = np.r_[G[0], G[0][::-1] * [1, 1, -1]] + [0.001, 0, 0]; m = np.tile([xa + 0.001, y0, 0.0], (len(e), 1)); c.both(np.stack([m, e]), LAK)  # gródź: zza szyby nie widać wnętrza maski
    if not c.q: return
    c.tube([(xa, ya + 0.001, 0), (xb, yb + 0.001, 0)], 0.0035, CHR, 6)
    if louvers:
        L = xb - xa
        for k in range(15):
            t = 0.16 + 0.70 * k / 14; x = xa + L * t; h = ha + (hb - ha) * t ** 0.9; s = (hb - ha) / L; yt = ya + (yb - ya) * t
            for sd in (1, -1):
                y0_, y1_ = y0 + 0.09, yt - 0.115; p = lambda dx, y, o: (x + dx, y, sd * (h + s * dx + o)); a, b, d, e = p(-0.008, y0_, 0.0005), p(0.006, y0_, 0.0075), p(0.006, y1_, 0.0075), p(-0.008, y1_, 0.0005)
                c.quad(*((a, b, d, e) if sd > 0 else (b, a, e, d)), LAK); a, b, d, e = p(0.006, y0_, 0.0075), p(0.0065, y0_, 0.0), p(0.0065, y1_, 0.0), p(0.006, y1_, 0.0075); c.quad(*((a, b, d, e) if sd > 0 else (b, a, e, d)), CIE)
    for x, w in ((xa + 0.004, 0.004),):
        t = (x - xa) / (xb - xa); c.both(np.stack([(G[0] + (G[1] - G[0]) * t * (n - 1)) * [1, 1, 1] + [e, 0.0012, 0.0012] for e in (-w, w)]), CIE); c.both(np.stack([(G[0] + (G[1] - G[0]) * t * (n - 1)) * [1, 1, -1] + [e, 0.0012, -0.0012] for e in (-w, w)]), CIE)


def radiator(c, x, hw, y0, y1, arch=0.03, bars=15, orn=True):
    """chłodnica: chromowana skorupa z łukiem u góry, pionowe żebra, korek z figurką"""
    n = 40 if c.q else 14; r = 0.045

    def out(d, X):
        w, b, t = hw - d, y0 + d, y1 - d; pts = []
        for a in np.linspace(0, 1, n):  # od środka dołu przez bok do środka góry
            L1, L2, L3 = w - r, t - r - b - r, w - r; A = r * np.pi / 2; tot = L1 + A + L2 + A + L3; s = a * tot
            if s < L1: z, y = s, b
            elif s < L1 + A: th = (s - L1) / r; z, y = w - r + r * np.sin(th), b + r - r * np.cos(th)
            elif s < L1 + A + L2: z, y = w, b + r + (s - L1 - A)
            elif s < L1 + 2 * A + L2: th = (s - L1 - A - L2) / r; z, y = w - r + r * np.cos(th), t - r + r * np.sin(th)
            else: z, y = max(0, w - r - (s - L1 - 2 * A - L2)), t
            pts.append((X, y + arch * max(0, (y - (y0 + y1) / 2) / ((y1 - y0) / 2)) * (1 - (z / hw) ** 2), z))
        return pts
    prof = [(-0.05, 0.034), (-0.05, 0.0), (0.022, 0.0), (0.034, 0.004), (0.040, 0.013), (0.040, 0.024), (0.034, 0.030), (0.014, 0.032)]
    G = np.array([out(d, x + X) for X, d in prof])
    for sd in (1, -1): c.surf(G * [1, 1, sd], CHR, flip=sd < 0)
    e = np.array(out(0.030, x + 0.012)); m = e.copy(); m[:, 2] = 0
    c.both(np.stack([m, e]), CIE); c.both(np.stack([m, e]) * [1, 1, -1], CIE)
    if c.q:
        for k in range(bars):
            z = (hw - 0.034) * (2 * (k + 0.5) / bars - 1); y = y1 - 0.032 + arch * (1 - (z / hw) ** 2); c.box(x + 0.016, y0 + 0.028, z - 0.0032, x + 0.026, y, z + 0.0032, CHR)
        c.lathe([(0, 0.022), (0.012, 0.022), (0.018, 0.014), (0.024, 0.012), (0.026, 0.001)], CHR, (x + 0.005, y1 + arch - 0.002, 0), 'y', 14)
        if orn:  # figurka: skrzydło w locie
            G = np.array([[(x + 0.022 - 0.085 * t, y1 + arch + 0.022 + 0.040 * t ** 0.7 * h + 0.012 * t, 0.012 * np.sin(t * 3.1) * (0.3 + t) * w) for h in (0.0, 0.5, 1.0)] for t in np.linspace(0, 1, 8) for w in (1,)])
            c.both(G + [0, 0, 0.004], CHR); c.both(G * [1, 1, -1] - [0, 0, 0.004], CHR)


def fender(c, path, zi, zo, slot=BLO, drop=0.085, thick=0.006):
    """błotnik: grzbiet biegnie po krzywej (x, y), przekrój opada łagodnie ku zewnętrznej krawędzi"""
    n = 34 if c.q else 12; m = 11 if c.q else 5; p = spline(path, n); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); nn = np.c_[-t[:, 1], t[:, 0]]; nn *= np.sign(nn[n // 2, 1]); u = np.linspace(0, 1, n); a, b = (np.interp(u, np.linspace(0, 1, len(v)), v) for v in (zi, zo)); s = np.linspace(0, 1, m)
    z = a[:, None] + (b - a)[:, None] * (1 - (1 - s) ** 1.9); o = 0.016 * np.sin(s * np.pi * 0.8) - drop * s ** 4.2; k = np.clip(np.minimum(u, 1 - u) * 5.5, 0.10, 1)[:, None]; G = np.stack([p[:, :1] + nn[:, :1] * o * k, p[:, 1:] + nn[:, 1:] * o * k, z], -1)
    fl = np.cross(G[n // 2 + 1, 2] - G[n // 2, 2], G[n // 2, 3] - G[n // 2, 2])[1] < 0; I = G - np.stack([nn[:, :1] * thick + 0 * z, nn[:, 1:] * thick + 0 * z, 0 * z], -1)
    for sd in (1, -1):
        f = fl if sd > 0 else not fl; c.surf(G * [1, 1, sd], slot, flip=f); c.surf(I * [1, 1, sd], CIE, flip=not f); e = np.stack([G[:, -1], I[:, -1] + [0, 0, -0.004]], 1); c.both(e * [1, 1, sd], slot)


def bumper(c, x, W, sg, ys=(0.185, 0.232)):
    n = 21 if c.q else 7; z = np.linspace(-1, 1, n)
    for y in ys:
        px = x - sg * 0.075 * np.abs(z) ** 2.6; h, d = 0.017, 0.012; prof = [(-d, -h), (0.4 * d, -h), (d, -h * 0.5), (d * 1.15, 0), (d, h * 0.5), (0.4 * d, h), (-d, h), (-d, -h)]
        G = np.array([[(px[i] + sg * a, y + b, z[i] * W) for a, b in prof] for i in range(n)]); c.surf(G, CHR, flip=sg > 0, wrap=True)
        for e in (0, n - 1): c.surf(np.stack([G[e], np.tile(G[e].mean(0), (len(prof), 1))]), CHR, flip=(e == 0) == (sg < 0))
    for sd in (1, -1):
        c.box(*(min(x - sg * 0.18, x), ys[0] - 0.01, sd * 0.24 - 0.012, max(x - sg * 0.18, x), ys[-1] + 0.006, sd * 0.24 + 0.012), CIE)
        c.lathe([(-0.004, 0.0), (-0.002, 0.012), (0.012, 0.012), (0.016, 0.006), (0.0165, 0.0)] if sg > 0 else [(-0.0165, 0.0), (-0.016, 0.006), (-0.012, 0.012), (0.002, 0.012), (0.004, 0.0)], CHR, (x + sg * 0.012, ys[0] + 0.024, sd * 0.24), 'x', 10)


def lamps(c, x, y, z, r=0.064, bar=True, xr=None):
    for sd in (1, -1):
        c.lathe([(-0.115, 0.001), (-0.108, r * 0.30), (-0.085, r * 0.62), (-0.05, r * 0.88), (-0.012, r * 0.99), (0.0, r), (0.010, r * 1.06), (0.018, r * 1.02), (0.020, r * 0.93)], CHR, (x, y, sd * z), 'x', 24)
        c.lathe([(0.0185, r * 0.965), (0.022, r * 0.70), (0.026, r * 0.35), (0.027, 0.001)], REF, (x, y, sd * z), 'x', 24); c.tube([(x - 0.05, y - r * 0.8, sd * z), (x - 0.055, y - 0.17, sd * (z + 0.01))], 0.009, CHR, 8)
    if bar: c.tube([(x - 0.05, y - 0.055 - 0.02 * abs(t), t * z) for t in np.linspace(-1, 1, 9)], 0.0075, CHR, 8)


def tails(c, x, y, z):
    for sd in (1, -1):
        c.lathe([(-0.030, 0.001), (-0.028, 0.012), (-0.022, 0.020), (-0.016, 0.022)], TYL, (x, y, sd * z), 'x', 14); c.lathe([(-0.018, 0.0235), (0.0, 0.024), (0.02, 0.014), (0.035, 0.001)], CHR, (x, y, sd * z), 'x', 14); c.tube([(x + 0.01, y - 0.015, sd * z), (x + 0.06, y - 0.08, sd * z)], 0.006, CIE, 6)


def board(c, xa, xb, zi, zo):
    for sd in (1, -1):
        a, b = sorted((sd * zi, sd * zo)); c.box(xa, 0.138, a, xb, 0.150, b, CIE)
        for k in range(7 if c.q else 1):
            w = (zo - zi) / (7 if c.q else 1); a, b = sorted((sd * (zi + w * k + 0.0015), sd * (zi + w * (k + 1) - 0.0015))); c.box(xa, 0.149, a, xb, 0.1545, b, GUM)
        a, b = sorted((sd * zo, sd * (zo + 0.006))); c.box(xa, 0.136, a, xb, 0.156, b, CHR)


def under(c, xa, xb, hw, y0=0.12, y1=0.23): c.box(xa, y0, -hw, xb, y1, hw, CIE)


def tyre(c, o, r, ax='z', w=0.05, wire=True, white=True, spokes=26):
    """koło: opona z bieżnikiem i białym bokiem, obręcz, szprychy druciane, kołpak"""
    lo = c.q
    prof = [(-w * 0.70, 0.66), (-w * 0.86, 0.72), (-w, 0.82), (-w * 0.94, 0.92), (-w * 0.72, 0.985), (-w * 0.35, 1.0), (w * 0.35, 1.0), (w * 0.72, 0.985), (w * 0.94, 0.92), (w, 0.82), (w * 0.86, 0.72), (w * 0.70, 0.66)]
    c.lathe([(a, b * r) for a, b in prof], GUM, o, ax, 34)
    for s in (1, -1):
        def P(pr): return [(s * a, b * r) for a, b in (pr if s > 0 else pr[::-1])]
        if white: c.lathe(P([(w * 1.012, 0.845), (w * 1.005, 0.80), (w * 0.88, 0.715)]), BIA, o, ax, 34, out=s)
        c.lathe(P([(w * 0.72, 0.68), (w * 0.80, 0.655), (w * 0.74, 0.63), (w * 0.42, 0.60), (w * 0.25, 0.60)]), CHR if wire else BLO, o, ax, 30, out=s)
        c.lathe(P([(w * 0.74, 0.17), (w * 0.95, 0.165), (w * 1.12, 0.13), (w * 1.20, 0.06), (w * 1.21, 0.001)]), CHR, o, ax, 18, out=s)
        if not lo or not wire: c.lathe(P([(w * 0.30, 0.61), (w * 0.52, 0.45), (w * 0.62, 0.28), (w * 0.80, 0.15)]), BLO if not wire else CIE, o, ax, 24, out=s)
        elif wire:
            for k in range(spokes):
                a = 2 * np.pi * k / spokes; b = a + (0.32 if k % 2 else -0.32); p0, p1 = np.array([np.cos(a) * 0.15 * r, np.sin(a) * 0.15 * r, s * w * 0.72]), np.array([np.cos(b) * 0.61 * r, np.sin(b) * 0.61 * r, s * w * (0.10 if k % 2 else 0.34)])
                if ax == 'x': p0, p1 = p0[[2, 0, 1]], p1[[2, 0, 1]]
                d = p1 - p0; d /= np.linalg.norm(d); up = np.array([0, 0, 1.0]) if ax == 'z' else np.array([1.0, 0, 0]); q = np.cross(d, up) * 0.0022; v = up * 0.0022 * s
                for e, g in ((q, v), (-q, v)):  # szprycha o przekroju trójkąta
                    A = [p0 + e, p1 + e, p1 + g, p0 + g]; A = [np.array(o) + t for t in A]; n = np.cross(A[1] - A[0], A[3] - A[0]); c.quad(*(A if (n * v).sum() > 0 else A[::-1]), CHR)
    if wire and lo: c.lathe([(-w * 0.70, r * 0.155), (w * 0.70, r * 0.155)], CIE, o, ax, 16)
    if wire and lo: [c.lathe([(e * 0.004, r * 0.42), (e * 0.004, r * 0.16)], CIE, o, ax, 24, out=e) for e in (1, -1)]


def base(c, L, W, wr, wf, wrx, cab, hoodx, xr, hr, yh=0.575, yr=0.555, rear=True, side_spare=False):
    """wspólny przód i spód: maska, chłodnica, błotniki, stopnie, lampy, zderzaki"""
    hood(c, cab.x1 - 0.004, xr, cab.hw - 0.012, hr, yh, yr); radiator(c, xr, hr + 0.012, 0.175, yr + 0.008)
    b = cab.hw - 0.02; w = wf; r = wr / 0.17
    fender(c, [(w + 0.300, 0.185), (w + 0.292, 0.270), (w + 0.235, 0.365 * r), (w + 0.10, 0.425 * r), (w - 0.05, 0.425 * r), (w - 0.19, 0.350 * r), (w - 0.30, 0.245), (w - 0.40, 0.172), (w - 0.50, 0.153)], [hr + 0.03, hr - 0.01, hr - 0.01, hr + 0.02, hr + 0.06, b, b], [W - 0.07, W - 0.005, W + 0.012, W + 0.014, W + 0.014, W + 0.012, W + 0.010])
    w = wrx; fender(c, [(w + 0.46, 0.153), (w + 0.37, 0.172), (w + 0.28, 0.245), (w + 0.18, 0.345 * r), (w + 0.04, 0.418 * r), (w - 0.11, 0.405 * r), (w - 0.23, 0.330 * r), (w - 0.300, 0.235), (w - 0.325, 0.170)], [b, b, b, b - 0.02, b - 0.05, b - 0.08], [W + 0.010, W + 0.012, W + 0.014, W + 0.014, W + 0.006, W - 0.03])
    board(c, wrx + 0.44, wf - 0.48, b - 0.01, W + 0.008); under(c, -L * 0.86, xr - 0.03, hr); under(c, wrx + 0.30, wf - 0.34, cab.hw - 0.03, 0.12, 0.24)
    c.surf(np.array([[(x, y, z) for z in np.linspace(-hr, hr, 5)] for x, y in ((xr + 0.02, 0.20), (xr + 0.05, 0.165), (L * 0.96, 0.150))]), BLO, flip=True)  # osłona pod chłodnicą
    lamps(c, xr + 0.035, 0.455, W - 0.135); bumper(c, L + 0.045, W + 0.005, 1)
    if rear: bumper(c, -L - 0.035, W + 0.005, -1); tails(c, wrx - 0.33, 0.335, W - 0.08)
    if side_spare:
        for sd in (1, -1): tyre(c, (wf - 0.255, 0.37, sd * (W - 0.045)), wr * 0.96, 'z', 0.045, spokes=20)
    c.box(L + 0.045, 0.255, -0.055, L + 0.050, 0.300, 0.055, BIA)


def doors(c, cab, xs, y0=0.225, handle=0.085):
    """szczeliny drzwi i klamki; xs = lista (tył, przód, strona klamki)"""
    if not c.q: return
    for a, b, h in xs:
        cab.line(c, [(a, y0), (a, cab.sh + 0.005)]); cab.line(c, [(b, y0), (b, cab.sh + 0.005)]); cab.line(c, [(a, y0), (b, y0)]); x = a + 0.035 if h < 0 else b - 0.035; y = cab.belt - 0.045
        for sd in (1, -1):
            z = sd * (cab.z(y) + 0.012); c.tube([(x - 0.028, y, z), (x, y + 0.002, z + sd * 0.002), (x + 0.028, y, z)], 0.0045, CHR, 8); c.tube([(x + 0.02 * h * -1, y, sd * cab.z(y)), (x + 0.02 * h * -1, y, z)], 0.006, CHR, 8)
        for y in (y0 + 0.05, cab.belt - 0.03, cab.sh - 0.05):  # zawiasy
            xh = b if h < 0 else a
            for sd in (1, -1): c.tube([(xh, y - 0.012, sd * (cab.z(y) + 0.003)), (xh, y + 0.012, sd * (cab.z(y) + 0.003))], 0.004, LAK, 6)


def tank(c, x0, x1, hw, y0, y1):
    n = 8 if c.q else 4; a = np.linspace(0, np.pi / 2, n); prof = [(x1, y1)] + [(x0 + (1 - np.sin(t)) * (x1 - x0) * 0.0 + (1 - np.sin(t)) * 0.06, y1 - (1 - np.cos(t)) * (y1 - y0)) for t in a]; z = np.linspace(-hw, hw, 5); c.surf(np.array([[(x, y, w) for w in z] for x, y in prof]), BLO, flip=False)


def deck(c, cab, xe, y1, y0=0.20, hw1=0.24):
    """opadający tył (coupe, roadster): od kabiny do zderzaka"""
    n = 14 if c.q else 5; m = 13 if c.q else 5; xs = cab.x0 + cab.rr * 0.9; rows = []; y_ = cab.belt + 0.005 if y1 is None else y1
    for t in np.linspace(0, 1, n):
        x = xs + (xe - xs) * np.sin(t * np.pi / 2) ** 0.95; yt = y0 + (y_ - y0) * (1 - t ** 2.3) ** 0.62; h = cab.hw - 0.004 + (hw1 - cab.hw) * t ** 2.0; r = min(0.10, (yt - y0) * 0.9 + 0.002); row = [(h * 0.95, y0), (h, y0 + (yt - r - y0) * 0.5), (h, yt - r)]
        for a in np.linspace(0, 1, m)[1:]: th = a * np.pi / 2; row.append((h * np.cos(th) ** 0.62 if a < 1 else 0, yt - r + r * np.sin(th) ** 0.85))
        rows.append([(x, y, z) for z, y in row])
    G = np.array(rows)
    for sd in (1, -1): c.surf(G * [1, 1, sd], LAK, flip=sd > 0)
    if c.q:  # klapa
        for f in (0.62,):
            for sd in (1, -1):
                k = int((G.shape[1] - 3) * f) + 3; l = G[1:-2, k] * [1, 1, sd]; o = np.array([0, 0.0015, 0]); c.surf(np.stack([l + o - [0, 0, 0.002], l + o + [0, 0, 0.002]]), CIE, flip=True)
        c.tube([(G[-5, -1, 0], G[-5, -1, 1] + 0.012, z) for z in np.linspace(-0.035, 0.035, 4)], 0.005, CHR)


def pad(c, prof, zc, h, slot, n=15, r=0.022, tuft=0.004, pl=0):
    """poducha: zamknięty wypukły profil (x, y) wzdłuż z, zaokrąglone końce, przeszycia co pl"""
    p = np.array(prof, float); k = 3 if c.q else 2; p = np.concatenate([spline(np.array([p[i - 1], p[i], p[(i + 1) % len(p)], p[(i + 2) % len(p)]]), 3 * k + 1)[k:2 * k] for i in range(len(p))]) if c.q else p; p = np.r_[p, p[:1]]; m = p[:-1].mean(0)
    e = np.linspace(0, 1, 4 if c.q else 2); z = np.r_[-h + r * (1 - np.cos(e * np.pi / 2)), np.linspace(-h + r, h - r, n if c.q else 2)[1:-1], h - r * (1 - np.cos(e[::-1] * np.pi / 2))]; q = np.r_[np.sin(e * np.pi / 2), np.ones((n if c.q else 2) - 2), np.sin(e[::-1] * np.pi / 2)]
    s = 1 - 0.13 * (1 - q); w = np.abs(np.sin((z / pl) * np.pi)) ** 0.5 if pl and c.q else np.ones(len(z)); d = p - m; l = np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
    G = np.array([np.c_[m + d * s[i] - d / l * tuft * (1 - w[i]), np.full(len(p), zc + z[i])] for i in range(len(z))]); du, dv = np.gradient(G, axis=0), np.gradient(G, axis=1); f = (np.cross(du, dv)[..., :2] * (G[..., :2] - m)).sum() < 0; c.surf(G, slot, flip=f, wrap=True)
    for i, sg in ((0, -1), (-1, 1)): N = np.tile([0, 0, float(sg)], (2, len(p), 1)); E = np.stack([np.tile([m[0], m[1], G[i, 0, 2]], (len(p), 1)), G[i]]); g = np.cross(E[1, 0] - E[0, 0], E[1, 1] - E[0, 0])[2]; F = [[0, len(p) + j, len(p) + j + 1] if g * sg > 0 else [0, len(p) + j + 1, len(p) + j] for j in range(len(p) - 1)]; c.add(E, N, F, slot)


def bench(c, b, h, yb, yf=0.246, ys=0.325, slot=WNE, zc=0.0):
    """kanapa: siedzisko i oparcie (b = położenie oparcia, yb = jego góra)"""
    pad(c, [(b - 0.01, yf + 0.015), (b + 0.195, yf + 0.015), (b + 0.215, yf + 0.045), (b + 0.200, ys), (b + 0.10, ys + 0.004), (b, ys - 0.008)], zc, h, slot, pl=0.0833)
    pad(c, [(b + 0.020, ys - 0.015), (b + 0.012, ys + 0.07), (b - 0.014, yb - 0.02), (b - 0.040, yb), (b - 0.066, yb - 0.025), (b - 0.058, ys), (b - 0.050, yf), (b - 0.01, yf)], zc, h, slot, pl=0.0833)


def inside(c, cab, benches, xw, slot=WNE, zd=-0.15, crank=()):
    """kabina: podłoga, kanapy, deska z zegarami, kolumna kierownicy, pedały, dźwignie, lusterko; kierowca po lewej (z < 0)"""
    hw, x1, bl = cab.hw - 0.03, cab.x1 - 0.013, cab.belt; c.box(cab.x0 + 0.03, 0.236, -hw, x1 + 0.004, 0.246, hw, GUM)
    for b in benches: bench(c, b, hw - 0.012, min(bl + 0.055, 0.61), slot=slot)
    zs = np.linspace(-hw + 0.004, hw - 0.004, 5); P = [(x1, bl + 0.006), (x1 - 0.035, bl + 0.004), (x1 - 0.060, bl - 0.012), (x1 - 0.066, bl - 0.040), (x1 - 0.060, bl - 0.105), (x1 - 0.045, bl - 0.118), (x1, bl - 0.118)]; P = spline(P, 19) if c.q else P
    c.surf(np.array([[(x, y, z) for z in zs] for x, y in P]), DRE, flip=False); c.tube([(xw + 0.004, 0.0 + s_wheel(cab), zd), (x1 - 0.002, s_wheel(cab) - 0.082, zd)], 0.008, CIE, 8)
    if not c.q: return
    xd, yd = x1 - 0.0665, bl - 0.055; c.surf(np.array([[(xd + 0.0005 - 0.004 * (1 - (a / 1.0) ** 6), yd + 0.036 * v, w * 0.115) for a, w in ((v, u) for u in np.linspace(-1, 1, 13))] for v in np.linspace(-1, 1, 7)]), CHR, flip=True)
    for z, r in ((-0.072, 0.027), (0.0, 0.030), (0.072, 0.027)):
        c.lathe([(0.004, r * 1.14), (-0.006, r * 1.12), (-0.009, r * 1.04), (-0.006, r * 0.97)], CHR, (xd, yd, z), 'x', 22, out=-1); c.lathe([(-0.0065, r * 0.99), (-0.0065, 0.0005)], ZEG, (xd, yd, z), 'x', 22, out=-1); a = 2.2 if z < 0 else 0.7 if z > 0 else -2.4; d = np.array([0, np.sin(a), np.cos(a)]); o = np.array([xd - 0.0078, yd, z]); q = np.array([0, d[2], -d[1]]) * 0.0014
        A = [o - d * r * 0.2 + q, o + d * r * 0.78 + q * 0.3, o + d * r * 0.78 - q * 0.3, o - d * r * 0.2 - q]; g = np.cross(A[1] - A[0], A[3] - A[0])[0]; c.quad(*(A if g < 0 else A[::-1]), CZE)
        for k in range(10): a = -0.7 + k * 0.51; d = np.array([0, np.sin(a), np.cos(a)]); q = np.array([0, d[2], -d[1]]) * 0.0007; A = [o + d * r * 0.76 + q, o + d * r * 0.92 + q, o + d * r * 0.92 - q, o + d * r * 0.76 - q]; g = np.cross(A[1] - A[0], A[3] - A[0])[0]; c.quad(*(A if g < 0 else A[::-1]), CIE)
    for y0, y1, z0, z1 in ((bl - 0.092, bl - 0.022, 0.135, 0.272),):  # schowek
        for a, b in (((y0, z0), (y0, z1)), ((y1, z0), (y1, z1)), ((y0, z0), (y1, z0)), ((y0, z1), (y1, z1))): c.tube([(xd + 0.001, a[0], a[1]), (xd + 0.001, b[0], b[1])], 0.0014, CIE, 5)
    for z in (0.203, -0.235, -0.205): c.lathe([(0.004, 0.004), (-0.010, 0.0045), (-0.013, 0.007), (-0.018, 0.0065), (-0.020, 0.001)], CHR, (xd, bl - 0.032, z), 'x', 12, out=-1)
    for z in (-0.055, 0.0, 0.055): c.box(x1 - 0.055, 0.268, zd + z - 0.013, x1 - 0.049, 0.300, zd + z + 0.013, GUM); c.tube([(x1 - 0.05, 0.284, zd + z), (x1 - 0.005, 0.300, zd + z)], 0.004, CIE, 6)
    c.tube(spline([(xw - 0.015, 0.246, 0.0), (xw - 0.035, 0.34, -0.004), (xw - 0.085, 0.425, -0.022)], 8), 0.0045, CHR, 8); c.lathe([(-0.013, 0.001), (-0.010, 0.009), (0.0, 0.0125), (0.010, 0.009), (0.013, 0.001)], BLO, (xw - 0.088, 0.436, -0.024), 'y', 14); c.lathe([(0, 0.026), (0.010, 0.022), (0.026, 0.008), (0.03, 0.005)], GUM, (xw - 0.015, 0.246, 0), 'y', 14)
    c.tube([(xw - 0.0, 0.246, 0.045), (xw - 0.07, 0.375, 0.05)], 0.004, CHR, 6)  # hamulec ręczny
    if cab.wind: c.box(x1 - 0.034, cab.sh - 0.040, -0.052, x1 - 0.026, cab.sh - 0.014, 0.052, BLO); c.quad((x1 - 0.0345, cab.sh - 0.038, -0.050), (x1 - 0.0345, cab.sh - 0.038, 0.050), (x1 - 0.0345, cab.sh - 0.016, 0.050), (x1 - 0.0345, cab.sh - 0.016, -0.050), CHR); c.tube([(x1 - 0.026, cab.sh - 0.024, 0), (x1 - 0.004, cab.sh - 0.004, 0)], 0.0035, CHR, 6)
    for x in crank:  # korbki szyb, podłokietniki
        for sd in (1, -1):
            z = sd * (cab.z(bl - 0.06) - 0.014); c.lathe([(0, 0.009), (sd * -0.005, 0.009), (sd * -0.007, 0.004)], CHR, (x, bl - 0.055, z), 'z', 12, out=-sd); c.tube([(x, bl - 0.055, z - sd * 0.006), (x - 0.030, bl - 0.070, z - sd * 0.010)], 0.0028, CHR, 6); c.tube([(x - 0.030, bl - 0.070, z - sd * 0.008), (x - 0.030, bl - 0.070, z - sd * 0.024)], 0.004, BLO, 8)
            c.box(x - 0.17, bl - 0.115, min(z, z - sd * 0.030), x - 0.02, bl - 0.098, max(z, z - sd * 0.030), slot)


def s_wheel(cab): return cab.belt - 0.005


def steering(c):
    """sama kierownica: oś +x (w grze pochylana i obracana), promień 0.088"""
    a = np.linspace(0, 2 * np.pi, 41 if c.q else 13); R = 0.088; c.tube([(0, R * np.sin(t), R * np.cos(t)) for t in a], 0.0062, BLO, 9)
    for k in range(4): t = k * np.pi / 2 + 0.785; c.tube([(0.004, 0.012 * np.sin(t), 0.012 * np.cos(t)), (0, R * np.sin(t), R * np.cos(t))], 0.0032, CHR, 6)
    c.lathe([(0.016, 0.010), (0.004, 0.017), (-0.006, 0.016), (-0.012, 0.008), (-0.013, 0.001)], BLO, (0, 0, 0), 'x', 16); c.lathe([(-0.0125, 0.009), (-0.0145, 0.006), (-0.015, 0.001)], CHR, (0, 0, 0), 'x', 12)


def sedan(c, kind='sedan'):
    L, W = 1.05, 0.42; cab = Cab(-0.84, 0.30, 0.345, 0.19, 0.535, 0.735, 0.835, [(-0.02, 0.215), (-0.36, -0.075), (-0.63, -0.42)]).build(c, LAK, DAC if kind != 'police' else None); base(c, L, W, 0.17, 0.62, -0.62, cab, 0.30, 0.90, 0.175)
    cab.band(c, 0.520, 0.533, BLO); cab.band(c, 0.745, 0.752, LAK, 0.006); doors(c, cab, [(-0.045, 0.245, -1), (-0.39, -0.055, -1)]); tank(c, -0.97, -0.70, 0.30, 0.16, 0.24); tyre(c, (-0.93, 0.40, 0), 0.155, 'x', 0.045)
    inside(c, cab, [-0.12, -0.70], 0.20, crank=(0.13, -0.20))
    if c.q: c.tube([(0.315, 0.80, 0.05), (0.32, 0.60, 0.16)], 0.0018, CIE, 5); c.box(0.30, 0.745, -0.30, 0.345, 0.760, 0.30, DAC)
    if kind == 'taxi':
        if c.q: c.box(0.225, 0.545, 0.05, 0.262, 0.600, 0.115, CHR); c.quad((0.2245, 0.560, 0.057), (0.2245, 0.560, 0.108), (0.2245, 0.592, 0.108), (0.2245, 0.592, 0.057), ZEG)  # taksometr
        n = 26
        for r in range(2):
            for k in range(n):
                xa, xb = -0.72 + 0.985 * k / n, -0.72 + 0.985 * (k + 1) / n; y0, y1 = 0.448 + r * 0.030, 0.478 + r * 0.030
                for sd in (1, -1):
                    z0, z1 = sd * (cab.z(y0) + 0.002), sd * (cab.z(y1) + 0.002); q = [(xa, y0, z0), (xb, y0, z0), (xb, y1, z1), (xa, y1, z1)]; c.quad(*(q if sd > 0 else q[::-1]), CIE if (k + r) & 1 else BIA)
        c.surf(np.array([[(-0.16 + 0.085 * a, 0.826 + 0.075 * h, 0.17 * z) for a, h in ((-1, 0), (-0.96, 0.85), (-0.7, 1), (0.7, 1), (0.96, 0.85), (1, 0))] for z in (-1, -0.97, 0.97, 1)]), KLO, flip=False)
        for z in (-0.17, 0.17): p = [(-0.245, 0.826, z), (-0.075, 0.826, z), (-0.0784, 0.8898, z), (-0.1005, 0.901, z)]; q = [(-0.245, 0.826, z), (-0.1005, 0.901, z), (-0.2195, 0.901, z), (-0.2416, 0.8898, z)]; c.quad(*(p if z > 0 else p[::-1]), KLO); c.quad(*(q if z > 0 else q[::-1]), KLO)
    if kind == 'police':
        for xa, xb in ((-0.040, 0.240), (-0.385, -0.060)):  # białe drzwi
            ys = np.linspace(0.23, 0.515, 6)
            for sd in (1, -1): c.surf(np.array([[(x, y, sd * (cab.z(y) + 0.0022)) for x in (xa, xb)] for y in ys]), BIA, flip=sd > 0)
        a = np.arange(11) * np.pi / 5 + np.pi / 2; r = np.where(np.arange(11) % 2, 0.022, 0.052)
        for sd in (1, -1): e = np.stack([0.10 + np.cos(a) * r, 0.385 + np.sin(a) * r, np.full(11, sd * (cab.z(0.385) + 0.006))], -1); m = np.tile([0.10, 0.385, sd * (cab.z(0.385) + 0.012)], (11, 1)); c.surf(np.stack([m, e]), CHR, flip=sd < 0)
        c.lathe([(0.0, 0.045), (0.012, 0.045), (0.014, 0.036)], CHR, (-0.10, 0.830, 0), 'y', 18); c.lathe([(0.012, 0.036), (0.05, 0.034), (0.072, 0.024), (0.082, 0.001)], CZE, (-0.10, 0.830, 0), 'y', 18)
        c.lathe([(-0.09, 0.001), (-0.085, 0.022), (-0.02, 0.030), (0.03, 0.036), (0.034, 0.030), (0.02, 0.012), (0.022, 0.001)], CHR, (0.70, 0.475, 0.335), 'x', 16)


def coupe(c):
    cab = Cab(-0.36, 0.27, 0.335, 0.19, 0.525, 0.715, 0.800, [(-0.075, 0.185)], rr=0.12, cap=0.15).build(c, LAK, DAC); base(c, 0.98, 0.41, 0.17, 0.58, -0.58, cab, 0.27, 0.85, 0.170, 0.565, 0.548); deck(c, cab, -0.93, 0.535); inside(c, cab, [-0.19], 0.13, crank=(0.10,))
    cab.band(c, 0.510, 0.523, BLO); doors(c, cab, [(-0.11, 0.215, -1)]); c.box(0.27, 0.722, -0.29, 0.31, 0.736, 0.29, DAC) if c.q else None
    if c.q: [c.tube([(-0.20, 0.555, sd * 0.336), (-0.30, 0.665, sd * 0.330)], 0.006, CHR, 6) for sd in (1, -1)]; tyre(c, (0.58 - 0.245, 0.345, 0.375), 0.158, 'z', 0.042, spokes=20)


def roadster(c):
    cab = Cab(-0.40, 0.24, 0.325, 0.19, 0.500, 0.515, 0.520, [], rr=0.13, wind=0, rear=0); base(c, 0.95, 0.40, 0.18, 0.57, -0.57, cab, 0.24, 0.83, 0.165, 0.555, 0.545); q = c.q
    nc = 5 if q else 2; U = [('f', 0), ('f', 1)] + [('cf', k / nc) for k in range(1, nc)] + [('s', v) for v in (0.19, 0.05, -0.1, -0.26)] + [('cr', k / nc) for k in range(1, nc)] + [('r', 1), ('r', 0)]
    ys = [0.19, 0.27, 0.36, 0.44, 0.50, 0.512, 0.505, 0.40, 0.28]; ds = [0.030, 0.010, 0.0, 0.0, 0.004, 0.016, 0.030, 0.034, 0.036]; dip = lambda x, y: y - (0.045 * np.exp(-((x + 0.02) / 0.14) ** 4) if y > 0.45 else 0)
    G = np.stack([np.array([(x, dip(x, y), z) for x, z in cab.outline(d, U)]) for y, d in zip(ys, ds)])
    for sd in (1, -1): c.surf(G[:6] * [1, 1, sd], LAK, flip=sd < 0); c.surf(G[5:] * [1, 1, sd], WNE, flip=sd < 0)
    c.box(-0.40, 0.24, -0.29, 0.22, 0.27, 0.29, WNE); deck(c, cab, -0.90, 0.505)
    inside(c, cab, [-0.225], 0.095)
    # szyba w chromie, złożony dach
    for sd in (1, -1): c.tube([(0.225, 0.50, sd * 0.275), (0.185, 0.725, sd * 0.262)], 0.009, CHR)
    c.tube([(0.185, 0.725, z) for z in np.linspace(-0.262, 0.262, 5)], 0.007, CHR); c.tube([(0.217, 0.545, z) for z in np.linspace(-0.27, 0.27, 5)], 0.007, CHR)
    g = [(0.217, 0.548, -0.266), (0.217, 0.548, 0.266), (0.187, 0.720, 0.258), (0.187, 0.720, -0.258)]; c.quad(*[(x + 0.0025, y, z) for x, y, z in g], SZY); c.quad(*[(x - 0.0025, y, z) for x, y, z in g[::-1]], SZY)
    for k, (dy, r) in enumerate(((0.0, 0.040), (0.045, 0.032), (0.078, 0.022))): c.tube([(-0.40 - 0.022 * k - 0.05 * (abs(z) / 0.30) ** 3 * -1, 0.535 + dy - 0.03 * (abs(z) / 0.30) ** 4, z) for z in np.linspace(-0.30, 0.30, 13 if q else 5)], r * np.r_[0.55, np.ones(11 if q else 3), 0.55], DAC, 10)
    doors(c, type('D', (), dict(line=cab.line, z=cab.z, belt=0.47, sh=0.445))(), [(-0.10, 0.17, -1)]); tyre(c, (0.57 - 0.255, 0.355, 0.368), 0.166, 'z', 0.042, spokes=20) if q else None


def limo(c):
    cab = Cab(-1.12, 0.42, 0.370, 0.19, 0.555, 0.765, 0.875, [(0.09, 0.33), (-0.35, -0.03), (-0.66, -0.41), (-0.92, -0.72)], rr=0.15, wind=0.28, rear=0.15).build(c, LAK, DAC); base(c, 1.36, 0.45, 0.18, 0.88, -0.82, cab, 0.42, 1.20, 0.190, 0.60, 0.585, side_spare=True)
    cab.band(c, 0.540, 0.553, CHR); cab.band(c, 0.775, 0.782, LAK, 0.006); doors(c, cab, [(0.04, 0.36, -1), (-0.38, -0.01, 1)]); tank(c, -1.29, -0.95, 0.32, 0.16, 0.24)
    inside(c, cab, [0.0, -0.95], 0.32, crank=(0.24, -0.16)); c.box(-1.30, 0.26, -0.27, -1.135, 0.50, 0.27, LAK)  # kufer
    if c.q:
        for z in (-0.16, 0.16): c.box(-1.304, 0.255, z - 0.014, -1.13, 0.506, z + 0.014, WNE)
        c.box(-1.308, 0.40, -0.02, -1.298, 0.43, 0.02, CHR); c.box(0.42, 0.778, -0.32, 0.465, 0.792, 0.32, DAC)
        for sd in (1, -1): c.lathe([(-0.02, 0.001), (-0.015, 0.02), (0.02, 0.026), (0.024, 0.02), (0.022, 0.001)], CHR, (0.36, 0.60, sd * 0.395), 'x', 14)


def van(c):
    cab = Cab(-0.10, 0.36, 0.375, 0.19, 0.560, 0.800, 0.900, [(0.04, 0.275)], rr=0.02, wind=0.29, rear=0).build(c, LAK); base(c, 1.15, 0.47, 0.19, 0.72, -0.68, cab, 0.36, 1.00, 0.185, 0.60, 0.575)
    inside(c, cab, [-0.030], 0.27, crank=(0.20,))
    b = Cab(-1.10, 0.02, 0.425, 0.20, 0.50, 0.900, 1.010, [], rr=0.05, rf=0.05, tuck=0.0, lean=0.9, cap=0.10, wind=0, rear=0).build(c, LAK, DAC, inner=False); b.band(c, 0.445, 0.455, BLO); b.band(c, 0.905, 0.917, BLO); doors(c, cab, [(0.00, 0.31, -1)])
    for sd in (1, -1):  # jasne pole na szyld
        z = lambda y: sd * (b.z(y) + 0.003); c.surf(np.array([[(x, y, z(y)) for x in (-0.98, -0.10)] for y in (0.53, 0.67, 0.82)]), BIA, flip=sd > 0)
        if c.q: [c.tube([(x0, y0_, z(y0_)), (x1, y1_, z(y1_))], 0.004, BLO, 6) for x0, y0_, x1, y1_ in ((-0.98, 0.53, -0.10, 0.53), (-0.98, 0.82, -0.10, 0.82), (-0.98, 0.53, -0.98, 0.82), (-0.10, 0.53, -0.10, 0.82))]
    x = -1.10 - 0.002
    if c.q:
        c.box(x - 0.002, 0.24, -0.003, x, 0.90, 0.003, CIE); c.box(x - 0.012, 0.50, 0.02, x, 0.52, 0.09, CHR)
        for sd in (1, -1): c.box(x - 0.004, 0.62, min(sd * 0.09, sd * 0.27), x + 0.004, 0.82, max(sd * 0.09, sd * 0.27), BLO); [c.box(x - 0.010, y, sd * 0.36 - 0.02, x, y + 0.02, sd * 0.36 + 0.04, CIE) for y in (0.32, 0.58, 0.84)]


def pickup(c):
    cab = Cab(-0.20, 0.30, 0.355, 0.19, 0.545, 0.755, 0.850, [(0.0, 0.215)], rr=0.06, wind=0.27, rear=0.20).build(c, LAK, DAC); base(c, 1.12, 0.44, 0.18, 0.70, -0.66, cab, 0.30, 0.97, 0.180, 0.585, 0.565); cab.band(c, 0.530, 0.543, BLO); doors(c, cab, [(-0.035, 0.245, -1)])
    inside(c, cab, [-0.115], 0.205, crank=(0.14,)); x0, x1, h = -1.10, -0.215, 0.385
    for k in range(9 if c.q else 1): w = 2 * h / (9 if c.q else 1); c.box(x0, 0.415, -h + w * k + 0.0015, x1, 0.432, -h + w * (k + 1) - 0.0015, DRE)
    c.box(x0, 0.36, -h, x1, 0.413, h, CIE)
    for sd in (1, -1):
        c.box(x0, 0.40, min(sd * h, sd * (h + 0.014)), x1, 0.585, max(sd * h, sd * (h + 0.014)), LAK); c.tube([(x0, 0.590, sd * (h + 0.007)), (x1, 0.590, sd * (h + 0.007))], 0.013, LAK, 8)
        for x in np.linspace(x0 + 0.06, x1 - 0.06, 5): c.box(x - 0.012, 0.40, min(sd * (h + 0.014), sd * (h + 0.024)), x + 0.012, 0.58, max(sd * (h + 0.014), sd * (h + 0.024)), LAK)
    c.box(x0 - 0.014, 0.40, -h, x0, 0.585, h, LAK); c.box(x1, 0.40, -h, x1 + 0.014, 0.60, h, LAK)
    for x, z, s, hh in ((-0.88, -0.20, 0.13, 0.21), (-0.88, 0.12, 0.12, 0.17), (-0.52, 0.16, 0.14, 0.23)):  # skrzynki
        for k in range(4): c.box(x - s, 0.432 + hh * k / 4 + 0.003, z - s, x + s, 0.432 + hh * (k + 1) / 4 - 0.003, z + s, DRE)
        for a in (-1, 1): c.box(x + a * s * 0.72 - 0.012, 0.432, z - s - 0.005, x + a * s * 0.72 + 0.012, 0.432 + hh, z + s + 0.005, DRE)
    c.lathe([(0.0, 0.001), (0.0, 0.085), (0.05, 0.098), (0.14, 0.104), (0.23, 0.098), (0.28, 0.085), (0.2805, 0.083), (0.276, 0.080), (0.275, 0.001)], DRE, (-0.42, 0.432, -0.18), 'y', 20)
    [c.lathe([(y, r), (y + 0.022, r)], CIE, (-0.42, 0.432, -0.18), 'y', 20) for y, r in ((0.035, 0.099), (0.21, 0.102))]


MODELS = {'SEDAN': sedan, 'COUPE': coupe, 'ROADSTER': roadster, 'LIMO': limo, 'TAXI': lambda c: sedan(c, 'taxi'), 'POLICE': lambda c: sedan(c, 'police'), 'VAN': van, 'PICKUP': pickup, 'KIER': steering, 'KOLO': lambda c: tyre(c, (0, 0, 0), 0.17), 'KOLO2': lambda c: tyre(c, (0, 0, 0), 0.17, wire=False, white=False)}
DIM = {'SEDAN': (0.42, 0.17, 0.62, -0.62), 'COUPE': (0.41, 0.17, 0.58, -0.58), 'ROADSTER': (0.40, 0.18, 0.57, -0.57), 'LIMO': (0.45, 0.18, 0.88, -0.82), 'TAXI': (0.42, 0.17, 0.62, -0.62), 'POLICE': (0.42, 0.17, 0.62, -0.62), 'VAN': (0.47, 0.19, 0.72, -0.68), 'PICKUP': (0.44, 0.18, 0.70, -0.66)}


def ao(P, N, F, wheels, rays=56, far=0.55):
    """zacienienie otoczenia w wierzchołkach (z ziemią i kołami)"""
    import trimesh
    V, T = [P], [F]; n = len(P)
    for w in wheels: V.append(w[0]); T.append(w[1] + n); n += len(w[0])
    V.append(np.array([[-4, 0, -4], [4, 0, -4], [4, 0, 4], [-4, 0, 4]], float)); T.append(np.array([[0, 1, 2], [0, 2, 3]]) + n); m = trimesh.Trimesh(np.concatenate(V), np.concatenate(T), process=False)
    i = np.arange(rays) + 0.5; ph, ct = i * 2.399963, np.sqrt(1 - i / rays); st = np.sqrt(1 - ct ** 2); a = np.where(np.abs(N[:, :1]) > 0.7, [[0, 1.0, 0]], [[1.0, 0, 0]]); t = np.cross(N, a); t /= np.linalg.norm(t, axis=1, keepdims=True); b = np.cross(N, t); o = np.zeros(len(P))
    for k in range(rays):
        d = t * st[k] * np.cos(ph[k]) + b * st[k] * np.sin(ph[k]) + N * ct[k]; l, r, _ = m.ray.intersects_location(P + N * 0.0025, d, multiple_hits=False); h = np.full(len(P), 9.0); h[r] = np.linalg.norm(l - P[r], axis=1); o += np.clip(h / far, 0, 1)
    return o / rays


def make(name, q):
    c = Car(q); MODELS[name](c); P, N, F, S = c.done(); wh = []; b = ~(np.linalg.norm(N, axis=1) > 0.5)
    if b.any():  # środki wachlarzy: normalna z przyległej ścianki
        g = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12); M = np.zeros_like(P); [np.add.at(M, F[:, k], g) for k in range(3)]; M /= np.maximum(np.linalg.norm(M, axis=1, keepdims=True), 1e-9); N[b] = np.where(np.linalg.norm(M[b], axis=1, keepdims=True) > 0.5, M[b], [0, 1.0, 0])
    if name in DIM:
        W, wr, wf, wrx = DIM[name]; t = np.linspace(0, 2 * np.pi, 17); g = [(np.cos(a) * wr, np.sin(a) * wr) for a in t]; Q = np.array([(x, y, z) for z in (-0.05, 0.05) for x, y in g]); f = np.array([[k, k + 1, k + 18] for k in range(16)] + [[k, k + 18, k + 17] for k in range(16)])
        wh = [(Q + [x, wr, z], f) for x in (wf, wrx) for z in (W - 0.04, 0.04 - W)]
        A = ao(P, N, F[S[F[:, 0]] != SZY], wh)
    else: A = np.ones(len(P)) if name == 'KIER' else ao(P, N, F, []) * 0.5 + 0.5
    A = np.where(S == BIA, np.maximum(A, 0.7), A)  # pola na szyldy: narożniki leżą pod listwą
    K = np.round(np.c_[P * 8192, N * 100, S, A * 60]).astype(int); _, i, inv = np.unique(K, axis=0, return_index=True, return_inverse=True); inv = inv.ravel(); F = inv[F]; F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
    return name + ('' if q else '_L'), P[i], N[i], F, S[i], A[i]


def job(a): return make(*a)


KAB = -0.03


def preview(ms, out):
    """szybki podgląd: rzut z buforem głębi, słońce + niebo"""
    from PIL import Image
    COL = {LAK: (0.10, 0.02, 0.025), BLO: (0.012, 0.012, 0.014), CHR: (0.55, 0.57, 0.6), SZY: (0.02, 0.03, 0.04), GUM: (0.02, 0.02, 0.02), CIE: (0.01, 0.01, 0.01), WNE: (0.12, 0.05, 0.02), REF: (0.8, 0.75, 0.6), TYL: (0.4, 0.01, 0.01), DRE: (0.25, 0.13, 0.05), BIA: (0.6, 0.58, 0.5), DAC: (0.02, 0.02, 0.022), KLO: (0.9, 0.7, 0.3), CZE: (0.6, 0.02, 0.02), TAP: (0.28, 0.23, 0.17), ZEG: (0.75, 0.72, 0.6)}
    import trimesh
    w, h = 760, 430; sheet = Image.new('RGB', (w * 2, h * -(-len(ms) // 1)))
    for r, (nm, P, N, F, S, A) in enumerate(ms):
        F = F[S[F[:, 0]] != SZY]; P = P.copy(); V, T, NN, SS, AA = [P], [F], [N], [S], [A]; n = len(P)
        if nm.split('_')[0] in DIM:
            W, wr, wf, wrx = DIM[nm.split('_')[0]]; _, p2, n2, f2, s2, a2 = make('KOLO2' if nm[:3] in ('VAN', 'PIC') else 'KOLO', True)
            for x in (wf, wrx):
                for z in (W - 0.04, 0.04 - W): V.append(p2 * [wr / 0.17, wr / 0.17, 1] + [x, wr, z]); T.append(f2 + n); NN.append(n2); SS.append(s2); AA.append(a2); n += len(p2)
        V.append(np.array([[-4, 0, -4], [-4, 0, 4], [4, 0, 4], [4, 0, -4]], float)); T.append(np.array([[0, 1, 2], [0, 2, 3]]) + n); NN.append(np.tile([0, 1.0, 0], (4, 1))); SS.append(np.full(4, 99)); AA.append(np.ones(4)); V, T, NN, SS, AA = (np.concatenate(v) for v in (V, T, NN, SS, AA)); m = trimesh.Trimesh(V, T, process=False)
        for v, eye in enumerate(((-1.1, 1.25, -1.6), (KAB, 0.655, -0.13))):
            eye = np.array(eye); f = -eye + [0, 0.35, 0] if v == 0 else np.array([1, -0.28, 0.13]); f /= np.linalg.norm(f); rt = np.cross(f, [0, 1, 0]); rt /= np.linalg.norm(rt); up = np.cross(rt, f); x, y = np.meshgrid((np.arange(w) + 0.5) / w * 2 - 1, 1 - (np.arange(h) + 0.5) / h * 2); k = 0.42 if v == 0 else 0.95; d = f + rt * (x[..., None] * k) + up * (y[..., None] * k * h / w); d = d.reshape(-1, 3); d /= np.linalg.norm(d, axis=1, keepdims=True)
            sky = lambda q: np.where(q[:, 1:2] > 0.02, np.array([0.42, 0.50, 0.62]) + 0.45 * np.exp(-np.abs(q[:, 1:2]) * 4), np.array([0.10, 0.095, 0.09])); img = sky(d); l, ri, ti = m.ray.intersects_location(np.tile(eye, (len(d), 1)), d, multiple_hits=False); tr = T[ti]; a, b, c_ = V[tr[:, 0]], V[tr[:, 1]], V[tr[:, 2]]; bc = trimesh.triangles.points_to_barycentric(np.stack([a, b, c_], 1), l)
            nn = (NN[tr] * bc[..., None]).sum(1); nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9); o = (AA[tr] * bc).sum(1)[:, None]; s = SS[tr[:, 0]]; al = np.array([COL.get(int(q), (0.12, 0.12, 0.12)) for q in s]); sun = np.array([0.45, 0.75, 0.5]); sun = sun / np.linalg.norm(sun); sh = ~m.ray.intersects_any(l + nn * 0.003, np.tile(sun, (len(l), 1))); V_ = -d[ri]; back = (nn * V_).sum(1) < -0.05
            E = (0.5 + 0.5 * nn[:, 1:2]) * o * 0.9 + (np.clip((nn * sun).sum(1), 0, 1) * sh)[:, None] * 2.2; R = 2 * (nn * V_).sum(1, keepdims=True) * nn - V_; fr = 0.04 + 0.96 * (1 - np.clip((nn * V_).sum(1), 0, 1))[:, None] ** 5; metal = (s == CHR)[:, None]; gl = np.isin(s, [LAK, BLO, CHR, SZY, KLO, REF])[:, None]; kr = np.where(metal, 0.75, fr * gl); col = al * E * ~metal + sky(R) * kr * (0.3 + 0.7 * o); col[back] = (1, 0, 1); img[ri] = col
            sheet.paste(Image.fromarray((np.clip(img / (img + 0.55) * 1.35, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8).reshape(h, w, 3)), (v * w, r * h))
    sheet.save(out, quality=90)


if __name__ == '__main__':
    from multiprocessing import Pool
    if 'podglad' in sys.argv:
        k = sys.argv.index('podglad'); ns = sys.argv[k + 2:]; ms = [make(n.replace('_L', ''), not n.endswith('_L')) for n in ns]
        for m in ms: print(m[0], len(m[3]), 'tr', len(m[1]), 'w', np.round(m[1].min(0), 3), np.round(m[1].max(0), 3))
        preview(ms, sys.argv[k + 1]); sys.exit()
    with Pool(4) as p: ms = p.map(job, [(n, q) for n in MODELS for q in (True, False)], 1)
    b = [struct.pack('<4sI', b'AUT1', sum(len(m[3]) for m in ms))]
    for nm, P, N, F, S, A in ms:
        assert len(P) < 65536; b += [nm.encode().ljust(16, b'\0'), struct.pack('<IIII', 0, 0, len(P), F.size), np.round(P * 8192).astype('<i2').tobytes(), np.round(N * 127).astype('i1').tobytes(), np.round(np.clip(A, 0, 1) * 255).astype('u1').tobytes(), S.astype('u1').tobytes(), F.astype('<u2').tobytes()]; print(nm, len(F), 'tr', len(P), 'w')
    b = b''.join(b); open(OUT, 'wb').write(struct.pack('<I', len(b)) + zlib.compress(b, 9)); print('auta.bin', os.path.getsize(OUT) // 1024, 'KB')
